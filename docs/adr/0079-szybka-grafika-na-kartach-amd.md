# 0079. Szybka grafika na kartach AMD: rodziny kart w pośredniku grafiki, native context amdgpu, radeonsi w strefie

- Status: Przyjęty; wdrożony w 0.14.8 (krok 5 planu 0.14.8)
- Data: 2026-12-04
- Dotyczy: ADR 0049 pkt 7 (szybka grafika — dotąd tylko i915: **korekta**), ADR 0077 (karty AMD do obrazu — węzła render
  nie dostawał nikt; karta ekranu), ADR 0063 (filmy kartą — bez zmian, tylko i965); plan `docs/archiwum/PLAN-0.14.8.txt`, krok 5,
  luki L20–L22, decyzje T12, T13

## Kontekst
Od 0.10.9 przełącznik „Szybka grafika” (Ustawienia → Przeglądarka) działa tylko na kartach Intela: nadzorca daje węzeł
render wyłącznie karcie i915 (`src/nadzorca/karta.c`), pośrednik grafiki zna tylko prośby i915 (`K1_POSR_PROSBY`), a Mesa
strefy ma tylko sterownik iris z mostem `intel-virtio`. Od kroku 3 (ADR 0077) jądro K1 ma amdgpu, ale węzła render karty
AMD nie dostaje nikt — Firefox na Zephyrusie (Radeon RX 6700S i Radeon 680M w procesorze) rysuje procesorem.

Z źródeł (Mesa 26.2.6, virglrenderer 1.3.0, jądro 7.3):
- Mesa ma stronę gościa dla amdgpu: opcja `amdgpu-virtio` (`src/amd/common/virtio`), sterownik radeonsi; capset DRM
  z `context_type` 2 (`VIRTGPU_DRM_CONTEXT_AMDGPU`); gość z capsetu czyta tylko `address32_hi`, `has_vm_always_valid`
  i `marketing_name` (`amdgpu_virtio.c`) — resztę wie z zapytań do karty.
- radeonsi w Mesie 26.2.6 wymaga libdrm_amdgpu od 2.4.133 (`meson.build`); Debian 13 i Ubuntu 24.04 mają starszą.
  radeonsi bez LLVM kompiluje shadery kompilatorem ACO.
- Protokół (wzór: `virglrenderer/src/drm/amdgpu`, nie biblioteka): 7 próśb — `QUERY_INFO`, `GEM_NEW`, `BO_VA_OP`,
  `CS_SUBMIT`, `SET_METADATA`, `BO_QUERY_INFO`, `CREATE_CTX`; pamięć wspólna `amdvgpu_shmem` (88 bajtów: numer, miejsce
  odpowiedzi, `async_error`, trzy liczniki pamięci).
- **Izolacja w amdgpu:** każde otwarcie węzła render to osobny plik DRM z własną przestrzenią adresów karty (VM —
  `amdgpu_driver_open_kms` → `amdgpu_vm_init`). radeonsi sam wybiera adresy swoich buforów (`BO_VA_OP` z adresem gościa),
  więc dwa procesy strefy w jednym pliku mogłyby sobie wejść w adresy.

## Decyzja
1. **Rodziny kart — jedna tabela (zasada 5).** `K1_RODZINY_KART` (`src/wspolne/k1_karty.h`): rodzina, nazwa sterownika
   w sysfs i siła — i915 (1), amdgpu (2). Nowa rodzina = wiersz tam, format jej próśb w `src/wspolne`, plik w
   `src/posrednik` i wiersz `struct rodzina` (`posrednik.h`: długość nagłówka pamięci wspólnej, sprawdzenie, wykonanie,
   koniec kontekstu gościa, zwolnienie zasobu, winny kontekst, zawieszony kontekst). i915 i amdgpu dzielą resztę
   pośrednika: okno, pamięć wspólną, tabelę obiektów, płoty, dma-bufy dla VMM-a.
2. **Karta szybkiej grafiki (T7).** Nadzorca bierze kartę **mocniejszą**: tylko znaną rodzinę, wyżej silniejsza rodzina,
   potem więcej własnej pamięci karty (`device/mem_info_vram_total` — Radeon osobny przed Radeonem w procesorze), potem
   niższy numer. Czysta reguła `k1_karta_grafiki` (test `test_karty`). Dekoder filmów dalej dostaje tylko kartę i915
   (`karta_render`).
3. **Pośrednik amdgpu (T12).** Warunki startu (inaczej „karta nie oddziela stref”): amdgpu 3.40 lub nowszy,
   `ACCEL_WORKING`, `DEV_INFO`. Pośrednik strefy dostaje węzeł render karty 9 razy: fd 4 (jego własny — bufory, z
   których robi dma-bufy dla VMM-a) i fd 5–12, po jednym dla każdego kontekstu gościa (proces strefy z otwartą kartą,
   do `K1_POSR_GOSCIE` = 8) — **każdy kontekst gościa ma własną przestrzeń adresów karty**. Bez tych plików —
   `K1_POSR_NIE_PLIKI`. Bufor powstaje w pliku kontekstu gościa, przechodzi do fd 4 (PRIME) i tam żyje; uchwyty w plikach
   kontekstów gości są robione na żądanie i znikają z buforem albo z kontekstem gościa.
4. **Prośby — mniej niż virglrenderer, każda pole po polu** (`src/wspolne/k1_posr_amd.c`, test `test_posrednik_amd`,
   fuzzing `fuzz_posrednik_amd`):
   - `QUERY_INFO` tylko z listy 20 zapytań (`K1_POSR_AMD_ZAPYTANIA`; rejestry: najwyżej 128, odpowiedź do 64 KiB);
   - `GEM_NEW`: najwyżej 512 MiB, domeny GTT i VRAM (albo sama OA do 16 bajtów — transform feedback GFX11), flagi
     z białej listy — **bez** `VM_ALWAYS_VALID` (capset mówi gościowi „nie”) i `ENCRYPTED`;
   - `BO_VA_OP`: mapowanie, odmapowanie, czyszczenie zakresu, zamiana; adresy, przesunięcia i długości w całych stronach;
     zakres rzadki (PRT) tylko bez bufora;
   - `CS_SUBMIT`: do 32 kawałków — IB (do 16; silnik GFX, obliczenia, SDMA; instancja 0), lista buforów (do 4096), płot
     użytkownika, zależności (razem do 64); kawałki składa od nowa pośrednik, płot wyjścia (syncobj → sync_file) daje
     sam — oś `ring_idx` gościa (do 64) jak w i915;
   - `SET_METADATA`, `BO_QUERY_INFO` (metadane do 256 bajtów), `CREATE_CTX` (priorytet najwyżej normalny);
   - prośby 8–10 (kolejki użytkownika, `AMD_USERQ`) — odmowa.
   Kontekst, który zawiesił kartę (`ECANCELED` i stan „winny”), kończy szybką grafikę strefy (T15 — jak i915); niewinny
   dostaje `async_error`, a radeonsi robi nowy.
5. **Komunikat** `POSR_AMD` (262): pośrednik → VMM zaraz po `POSR_UMIE`; a = górne 32 bity adresów 32-bitowych karty
   (`address32_hi`, liczone jak libdrm: `k1_posr_amd_adres32`). `POSR_UMIE` b = rodzina karty.
6. **VMM:** jeden capset DRM 592 bajtów (rozmiar z Mesy zbudowanej z amdgpu) dla obu rodzin; `context_type` 2 albo 3,
   dla amdgpu `address32_hi`, `has_vm_always_valid` = 0 i nazwa „AMD Radeon Graphics” (`most_amd`, `test_gpu_most`).
7. **Mesa strefy:** iris i radeonsi (`-Damdgpu-virtio=true`), bez LLVM w strefie. libdrm_amdgpu 2.4.134 (Debian, suma
   z podpisanego `.dsc`) budowana statycznie i wbudowana w Mesę; rdzeń libdrm zostaje libdrm2 strefy (libdrm_amdgpu woła
   z niego tylko stare funkcje). Mesa chce rdzenia w tej samej wersji co libdrm_amdgpu (zasada „jedna wersja”, nie
   potrzeba — funkcje rdzenia są te same od 2.4.124, `core-symbols.txt`), więc plik `.pc` rdzenia ma nasz numer, a nagłówki
   i biblioteka są z systemu budowy; `zbuduj-strefe.sh` przerywa, gdy Mesa woła funkcję, której nie ma w libdrm2 strefy. W obrazie bazowym dochodzi `libelf1t64` (radeonsi czyta nią swoje shadery).
8. **Filmy kartą AMD (T13) — „Później”:** dekoder filmów potrzebowałby sterownika VA z Mesy (radeonsi) w świecie
   natywnym — największej obcej biblioteki w K1. Film na Radeonie gra procesorem (Ryzen ma zapas).

## Bezpieczeństwo
- Jak dla i915: węzeł render ma tylko pośrednik strefy (własny UID, cgroup, klatka; nie ekran, aplikacja ani VMM), każda
  prośba skopiowana, potem sprawdzona, bufory tylko w jego pamięci.
- Strefy oddziela proces pośrednika i plik DRM (VM karty); procesy jednej strefy — pliki kontekstów gości (fd 5–12).
- **Ryzyka (`docs/RYZYKA.md`):** zawieszenie na amdgpu może zresetować całą kartę — przy jednej karcie (Radeon z ekranem)
  pulpit mignie i wróci, kontekst winny kończy szybką grafikę strefy; mapowania PRT kontekstu gościa, który się
  skończył, zostają w jego pliku do końca pośrednika (tylko ta sama strefa); amdgpu jest jednym z największych
  sterowników jądra, a teraz dostaje polecenia ze strefy (po sprawdzeniu).

## Rozważone i odrzucone
- **Jeden plik DRM na strefę** (jak i915 — tam konteksty i915 mają osobne PPGTT): radeonsi sam wybiera adresy — dwa
  procesy strefy kolidowałyby w jednej przestrzeni adresów.
- **virglrenderer jako biblioteka** — jak w ADR 0049: więcej kodu, niż potrzeba, bez sprawdzania pole po polu.
- **libdrm-amdgpu1 z Debiana „sid” w strefie** — robot odświeża tylko Debiana 13; dwie wersje libdrm w jednym obrazie.
- **LLVM w strefie** (radeonsi z LLVM) — ponad 100 MiB; ACO wystarcza.
- **Filmy kartą AMD teraz** — pkt 8.

## Konsekwencje
- Laptopy z kartą AMD, którą K1 obsługuje (ADR 0077: od Carrizo do RDNA 3.5), mają szybką grafikę w przeglądarce; laptop z Intelem i Radeonem —
  przez Radeona. X230 i IdeaPad — bez zmian (i915; X230 dalej bez szybkiej grafiki).
- Obraz bazowy stref: +libelf; Mesa strefy większa o radeonsi i ACO.
- Radeona sprawdza właściciel na Zephyrusie (Speedometer z przełącznikiem i bez, YouTube, Zasoby) — CI ma tylko silnik
  testowy pośrednika (i915).
