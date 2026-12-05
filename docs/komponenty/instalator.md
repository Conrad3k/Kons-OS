# Komponent: instalator (okno „Instalator”, Ustawienia → Aktualizacje + program zapisujący)

| | |
|---|---|
| **Status** | PRZETESTOWANE (w QEMU: instalacja na dysk SATA, start z dysku przez UEFI, aktualizacja z zachowaniem danych — 0.5.9; A/B, potwierdzenie i wycofanie, Secure Boot — 0.7.0; wymiana plików startowych — 0.9.0; aktualizacja z Ustawień → Aktualizacje — 0.10.5 krok 1, test-m5f) |
| **Pliki** | `src/aplikacje/instalacja/` (okno: `main.c` stan i komunikaty, `ekrany.c` rysowanie), `src/aplikacje/ustawienia/aktualizacje.c` (sekcja Aktualizacje, 0.10.5), `src/wspolne/k1_inst_teksty.h` (etapy i błędy — wspólne dla obu okien), `src/nadzorca/instalacja.c`, `inst_prawa.c` (co które okno może), `src/instalator/main.c` (zapis), `src/instalator/start.{c,h}` (wymiana plików startowych, 0.9.0), `src/instalator/gpt.{c,h}` (tablica partycji), `src/wspolne/k1_fat32.{c,h}` (drzewo plików K1-EFI i jego skrót), `src/nadzorca/dyski.{c,h}` (lista dysków); od 0.14.8 krok 2: `src/aplikacje/instalacja/obok.c` (ekrany „Gdzie zainstalować K1?”, „K1 obok innych systemów”), `src/instalator/obok.{c,h}` i `gpt_obok.{c,h}` (dopisanie i usunięcie wpisów K1), `src/wspolne/k1_okno_zapisu.{c,h}` (okno zapisu, wybór miejsca), `src/nadzorca/inst_okno.c` (urządzenie okna zapisu) |
| **Decyzje** | ADR 0018, 0021, 0022, 0038, 0072, 0076 |

## Cel
Zainstalować Kons K1 z pendrive'a na dysk komputera (system + zaszyfrowane dane na całym dysku)
i aktualizować go później z nowszego pendrive'a bez ruszania danych. Od 0.10.5 (krok 1, decyzja właściciela D3) okno
„Instalator” tylko instaluje (i włącza Secure Boot); aktualizacja K1 na dysku jest w **Ustawieniach → Aktualizacje**
(`docs/komponenty/aplikacje.md`) — ten sam program zapisujący, osobny kanał do nadzorcy.

## Granica zaufania
Okna: tylko komunikaty od nadzorcy (UID 0) i klawisze/mysz od ekranu. Program zapisujący: tylko
zadanie od nadzorcy (UID 0) i dwa urządzenia, które nadzorca otworzył. Nadzorca: prośby tylko od
UID 204 (Instalator: instalacja) i UID 202 (Ustawienia, osobny kanał: tylko aktualizacja — nigdy wyczyszczenie dysku;
`inst_prawa.c`), postęp tylko od UID 105 (program zapisujący); numer dysku odnosi się do listy, którą widziało to okno,
a dysk musi mieć ten sam rozmiar; zapis naraz najwyżej jeden (drugie okno: `K1_INST_BLAD_TRWA`).

## Uprawnienia
| Program | UID | seccomp (poza bazą) | Landlock | cgroup | urządzenia |
|---|---|---|---|---|---|
| okno `instalacja` | 204 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces | żadne |
| `instalator` | 105 | `pread64`, `pwrite64`, `fdatasync`, `getrandom` | brak ścieżek | 64 MiB, 1 proces, pliki do 16 KiB (memfd ogłoszenia) | fd 4: K1-EFI pendrive'a (odczyt) albo potok ze strefy pobierania (0.10.5), fd 5: cały dysk (instalacja) albo jego K1-EFI (aktualizacja), a przy instalacji obok innego systemu i „Usuń K1” — tylko urządzenie okna zapisu `k1-okno` (0.14.8), fd 6: memfd ogłoszenia (aktualizacja przez sieć) |

## Przebieg
1. Okno → `INST_DYSKI`; nadzorca skanuje sysfs (`dyski.c`: dyski nie-USB ≥ 1 GiB, sektor 512/4096;
   partycje „K1-EFI”/„K1-DANE”; źródło = jedyna „K1-EFI” na USB) → `INST_DYSK` × n + `INST_LISTA`. Od 0.14.4 (krok 1 planu 0.14.8,
   ADR 0072) przed listą dla okna Instalatora nadzorca prosi program zapisujący o **mapę dysków** (niżej) i za każdym
   `INST_DYSK` wysyła `INST_MAPA` (a = tabela `K1_MAPA_*`, b = liczba części, c = flagi: `KOPIA` — jedna kopia tabeli
   zła, `WIECEJ` — więcej niż 32 części) i części po kolei — `INST_CZESC` (a = rodzaj `K1_CZ_*`, b = początek w MiB,
   c = rozmiar w MiB, d = `K1_CZ_FL_BITLOCKER`, e = numer wpisu GPT albo 0 dla wolnego miejsca). Bez mapy (program nie
   odpowiedział, odpowiedź odrzucona) lista idzie jak dawniej.
2. Instalator: dysk bez K1 → „Zainstaluj” → wpisanie „USUŃ” → `INST_START(dysk, INSTALUJ)`. Dysk z K1 → karta
   „Aktualizacja jest teraz w Ustawieniach” z linkiem „Otwórz Ustawienia → Aktualizacje” (`OTWORZ_AKTUALIZACJE`) i
   „Zainstaluj od nowa” — od 0.10.10 (krok 1, decyzja właściciela z 2026-11-20) także wtedy, gdy na tym dysku są otwarte
   dane (K1 z pendrive'a przy K1 na dysku bierze dane z dysku — ADR 0018; K1 0.10.7 na dysku nie da się zaktualizować do
   nowego układu): potwierdzenie mówi, że zginą też pliki, hasło i sesje przeglądarki. Bez pendrive'a K1 (K1 z dysku):
   „Instalacja od nowa: podłącz pendrive z Kons K1 i otwórz Instalator jeszcze raz.” Ustawienia → Aktualizacje: pierwszy dysk z K1 starszym niż
   pendrive → „Zaktualizuj K1 na dysku do X” → `INST_START(dysk, AKTUALIZUJ)` (bez wpisywania — dane zostają).
3. Dysk z otwartymi danymi (0.10.10 krok 1, `nadzorca/od_nowa.c`): nadzorca kończy każdą strefę (VMM, dekoder filmów,
   pośrednik grafiki), puszcza obrazy stref (urządzenia dm-verity znikają z ostatnim VMM-em), prosi skarbiec o oddanie
   partycji (`SKARB_ZWOLNIJ` → `SKARB_ZWOLNIONO`; skarbiec zostaje, obiekty w pamięci — pulpit i okno Instalatora działają
   dalej) i od tej chwili nie daje skarbcowi żadnej K1-DANE; potem instalacja jak niżej, próbowana co 0,5 s, aż cały
   dysk otworzy się na wyłączność (najwyżej 30 s). Działający system jest w pamięci, więc to działa także z K1
   uruchomionym z tego dysku.
4. Nadzorca otwiera urządzenia (`O_EXCL` — zajęty dysk = odmowa), uruchamia `instalator`, wysyła
   `INST_ZADANIE(tryb, sektor)`. Postęp `INST_ETAP` → `INST_POSTEP` do okna; wynik `INST_GOTOWE` →
   `INST_WYNIK`. Koniec programu bez wyniku → „przerwane”. Raport na pendrive (`K1_INST_RAPORT`, 0.13.0 krok 3 — tryb
   ratunkowy; od kroku 4 także Ustawienia → Informacje, ADR 0059): log „raport: zapisany / nie zapisany”.
5. Najpierw pendrive: manifest miejsca A (system) i manifest plików startowych (0.9.0), podpisy, skróty — przed
   jakimkolwiek zapisem. Instalacja: zera w pierwszym i ostatnim MiB dysku i w pierwszym MiB „K1-DANE” → kopia K1-EFI
   bez miejsca B (1 MiB na raz) → `fdatasync` → odczyt i porównanie → grubenv od nowa, manifesty miejsca B zerami →
   skrót drzewa plików na dysku = manifest → GPT (wpisy zapasowe, nagłówek zapasowy, wpisy, nagłówek główny, ochronny
   MBR) → `fdatasync`. Aktualizacja: pliki startowe (gdy się różnią), potem miejsce A/B (niżej).
6. Po instalacji: „Wyłącz komputer”; po aktualizacji (Ustawienia): „Uruchom ponownie” — jedyne prośby o zasilanie,
   jakie nadzorca przyjmie od tych okien.

Bez pendrive'a K1 Instalator nie ma przycisku, tylko tekst: start z ISO — jak przygotować pendrive; dwa
pendrive'y K1 — który odłączyć; K1 zainstalowany na dysku — karta z linkiem do Ustawień → Aktualizacje (0.10.5; od 0.7.6
do 0.10.2 jedno zdanie „Aktualizacje są możliwe poprzez nośnik USB.”).

## Aktualizacja przez sieć (0.10.5 krok 2, ADR 0046)
Tryby `K1_INST_SIEC_*` (`INST_ZADANIE` a = 3…6; o każdy prosi tylko nadzorca, żadne okno — c = 1: test aktualizacji)
w `src/instalator/siec.c` i `siec_instaluj.c`. Program zapisujący to jedyne miejsce w K1, które czyta bajty z sieci.
- **Poczekalnia:** część partycji K1-EFI dysku za jej FAT32 (od `k1_pocz_od(fat)`; partycja 3 GiB, FAT 1600 MiB — od 0.10.9 krok 4b; wcześniej 512 i 280 MiB). Znak
  (4 KiB, `k1_paczka.h`) zerowany przed pobieraniem, zapisany po sprawdzeniu; za nim ogłoszenie, od 1 MiB paczka. Nic, co
  startuje, jej nie czyta. Pendrive jej nie ma (partycja = FAT) — K1 z pendrive'a przez sieć się nie aktualizuje.
- **`STAN`** (fd 4: ogłoszenie ze strefy albo nic, fd 6: pusty memfd) → `INST_SIEC`: a = wersja, która działa, b = czeka
  w poczekalni, c = nowsza do pobrania, d = `K1_SIEC_FL_*` (nowa linia jądra, ogłoszenie przyjęte / odrzucone, brak
  poczekalni, próba w toku; od 0.13.0 też zwłoka wydania i ogłoszenie za stare), e = poprzednia wersja w wolnym miejscu
  (dla „Wróć”). Ogłoszenie do pokazania → memfd. Od 0.13.0 (ADR 0056): za plikiem stopka strefy (czas serwera HTTPS —
  terminy liczone według niego, różnica ponad godzinę w logu); z sieci tylko format 2, podpisany najwyżej 7 dni temu
  (starsze: `K1_SIEC_FL_OGL_STARE`); to, co czeka, i świeże ogłoszenie tego samego wydania 20 minut po pobraniu —
  znak „potwierdzone”; ogłoszenie starszej wersji — wydanie wycofane, znak zerami.
- **`POBIERZ`** (fd 4: paczka ze strefy, fd 6: ogłoszenie z `STAN`): podpis ogłoszenia jeszcze raz; nagłówek paczki,
  podpisy obu manifestów, wersja i identyfikator wydania — **zanim cokolwiek zostanie zapisane**; potem strumieniem do
  poczekalni z SHA-256 całości i BLAKE2b systemu; za dużo albo za mało bajtów, brak stopki strefy po paczce (0.13.0) =
  `K1_INST_BLAD_SIEC`; odczyt i SHA-256 z dysku; na końcu ogłoszenie i znak (format 2: „widziane” = czas serwera).
- **`ZAINSTALUJ`**: tylko wersja po zwłoce (0.13.0: znak „potwierdzone”, inaczej `K1_INST_BLAD_MIEJSCE`, nic nie
  zapisane); wszystko jeszcze raz z dysku (znak, ogłoszenie, SHA-256, manifesty, skrót systemu, skrót plików
  startowych z przodu i tyłu paczki w pamięci) → pliki startowe obok starych (`start.c`) → system do wolnego miejsca
  (odczyt, porównanie) → manifesty → grubenv `k1_nowy` → znak zerami. `INST_GOTOWE` b = 1.
- **`WROC`** („Wróć do poprzedniej wersji”, D7): wolne miejsce ma starszą wersję — podpis i skrót sprawdzone → `k1_nowy`.
- Wersja do pobrania: nowsza od działającej i od tej w wolnym miejscu, gdy tamta jest nowsza (nie wystartowała albo z niej
  wrócono — nie wraca). Przy próbie w toku nic się nie pobiera ani nie instaluje.
- Podpis: z kluczem K1 — zawsze wymagany; wersja deweloperska (bez klucza) przyjmuje pliki bez podpisu tylko w teście
  aktualizacji (c = 1).
- Test: `test_siec_instalatora` (obrazy K1-EFI z mtools, `testy/host/obrazy_paczki.sh`, klucz testowy) — cała droga
  i 15 przypadków negatywnych.

**Katalog Sklepu (0.14.0 krok 2a, ADR 0066 pkt 5):** tryb `K1_INST_SIEC_SKLEP` — fd 4 katalog `k1-sklep.bin` ze strefy
pobierania (ze stopką), fd 5 `/dev/null` (bez dysku), fd 6 pusty memfd. Sprawdza format (`k1_sklep.h`), podpis kluczem
wydań (wersja deweloperska: bez podpisu, tylko w teście Sklepu) i świeżość według czasu serwera HTTPS (7 dni); przyjęty
— do memfd czas serwera (8 B) i bajty katalogu. Wynik `INST_GOTOWE` a: 0, `K1_INST_BLAD_ZRODLO` (zły format, niepełne
pobieranie), `_PODPIS`, `_STARSZA` (za stary). Opis całości: `docs/komponenty/sklep.md`.

## Mapa dysków (0.14.8 krok 1, ADR 0072)
Tabele partycji dysków to cudze dane — nadzorca ich nie czyta. Tryb `K1_INST_MAPA` (`INST_ZADANIE` a = 9, c = liczba
dysków 1…8; prosi tylko nadzorca, gdy okno Instalatora chce listy): fd 4 — memfd z pytaniem (`k1_mapa.h`: dla każdego
dysku rozmiar sektora i liczba sektorów), fd 5… — dyski z listy otwarte **tylko do odczytu** (jądro nie pozwoli na zapis).
Program (`mapa.c`, czytnik `gpt_czytaj.c` — czysty, `test_gpt`, `fuzz_gpt`) sprawdza nagłówek GPT jak firmware (podpis,
wersja, rozmiar, CRC nagłówka i wpisów, własne LBA, zakres użytkowy, wpisy poza częściami), przy złej kopii głównej bierze
zapasową (flaga `KOPIA`), rozpoznaje MBR i pusty dysk; tabela, której nie da się przeczytać pewnie (obie kopie złe,
nakładające się części, ochronny MBR bez GPT) → `USZKODZONA` — wtedy Instalator proponuje tylko cały dysk. Rodzaj części
z tabeli `K1_RODZAJE_CZESCI` (GUID → EFI, MSR, Windows, Odzyskiwanie Windows, dane, Linux, macOS); „partycja danych
Microsoft” to Windows, gdy na jej początku jest NTFS albo znak BitLockera (`-FVE-FS-` → flaga `BITLOCKER`); własne
„K1-EFI”, „K1-DANE” — po nazwie. Wolne miejsce od 1 MiB, wyrównane do MiB. **Żadna nazwa z dysku** nie trafia do mapy
ani do logu (log: rodzaj:MiB). Odpowiedź program pisze do tego samego memfd; nadzorca (`inst_mapa.c`) sprawdza ją pole po
polu (`k1_mapa_sprawdz`: kolejność, zakresy, numery wpisów, wyrównanie, zera w nieużywanych polach) — zła = brak mapy.

## Wpis startowy UEFI (0.14.8 krok 1, ADR 0072)
Po udanej instalacji nadzorca (`efi_wpis.c`, nie program zapisujący — ten nie ma efivarfs) zapisuje `Boot####` „Kons K1”
→ partycja K1-EFI nowego dysku po jej GUID-zie i `\EFI\BOOT\BOOTX64.EFI` (shim) i stawia go pierwszy w `BootOrder`;
okno mówi wtedy „Komputer uruchomi Kons K1 sam: K1 jest pierwszy na jego liście startu.” Firmware, które wpisu nie
przyjmie: „Wybierz K1 z menu startowego komputera (F12, Esc albo F8 przy starcie).” — ścieżka domyślna dalej działa na
dysku tylko z K1. Przy starcie z dysku zgubiony wpis wraca na koniec kolejności. Szczegóły: `docs/komponenty/nadzorca.md`.

## Instalacja obok innego systemu (0.14.8 krok 2, ADR 0076)
**Okno.** Dysk z innym systemem i całą, czystą mapą GPT → po „Zainstaluj” ekran **„Gdzie zainstalować K1?”** (pasek mapy,
opcje jedna pod drugą; `obok.c`): „Obok innych systemów” (największe wolne miejsce; poniżej 16 GB wyszarzone z podpowiedzią
„Zarządzanie dyskami → Zmniejsz wolumin”) albo „Cały dysk” (jak dotąd, z „USUŃ”). Na dysku, na którym K1 już jest obok
innego systemu: „Od nowa w miejscu K1”, „Usuń K1 z tego dysku” (potwierdzenie z „USUŃ”) albo „Cały dysk”. Dalej ekran
**„K1 obok innych systemów”**: co się stanie, ostrzeżenie „Najpierw zapisz klucz odzyskiwania BitLockera.” (gdy mapa ma
znak BitLockera) i przełącznik **„Uruchamiaj K1 domyślnie”** (wyłączony — decyzja D1) → „Zainstaluj” bez wpisywania (nic
cudzego nie znika). Mapa z flagą (`KOPIA`, `WIECEJ`), MBR, pusty albo uszkodzony dysk — tylko „Cały dysk”.
**Od 0.16.0 (ADR 0081)** trzecie miejsce: **„W partycji przygotowanej dla K1”** — partycja zrobiona w Windowsie dla K1
(np. „Nowy wolumin” z wolnego miejsca): rodzaj „Windows” bez BitLockera, nie pierwsza z partycji Windowsa i mniejsza od
innej (albo partycja danych Linuksa), z wolnym miejscem obok razem co najmniej 16 GB; okno proponuje najmniejszą taką
(`partycja_dla_k1`, reguła `k1_okno_partycja`). Potwierdzenie z „USUŃ” („Usuń partycję i zainstaluj”, czerwone
„Wszystkie pliki z tej partycji znikną.”), prośba `K1_INST_OBOK` z b = pierwszy MiB partycji.

**Prośba.** `INST_START` a = `K1_INST_OBOK` (10), b = pierwszy MiB miejsca, c = przełącznik; a = `K1_INST_USUN` (11). Tylko
okno Instalatora (`inst_prawa.c`). Nadzorca (`inst_okno.c`) bierze mapę, którą widziało okno, i wybiera miejsce tą samą
regułą co program zapisujący (`k1_okno_wybierz`: wolne miejsce wyrównane do MiB o tym początku, gdy na dysku nie ma K1;
miejsce K1 z wolnym obok — od nowa; przy usuwaniu — miejsce K1 bez wolnego; od 0.16.0 partycja przygotowana dla K1
o tym początku z wolnym miejscem obok — `zastap` = 2). Za małe miejsce → `K1_INST_BLAD_MALY`,
inne → `K1_INST_BLAD_TABLICA`.

**Okno zapisu.** Sektory, które zadanie może zmienić: od LBA 1 do pierwszej części mapy, wybrane miejsce, od końca
ostatniej części do końca dysku — LBA 0 (MBR) nigdy. Nadzorca sprawdza je z partycjami, które zna **jądro** (sysfs; żadna
w oknie poza samą K1-EFI i K1-DANE w miejscu K1 albo partycją przygotowaną dla K1 — co do sektora jak w mapie), i tworzy urządzenie device-mapper `k1-okno` tak duże jak dysk: `linear`
nad oknem, `error` poza nim. Program zapisujący dostaje to urządzenie (fd 5), nigdy dysk — sektor cudzej partycji to
błąd wejścia/wyjścia od jądra. Program liczy okno sam (z tablicy przeczytanej przez okno) i sprawdza każdy zapis
(`pisz_cel`). Gdy skarbiec ma K1-DANE tego dysku (K1 z pendrive'a przy K1 na dysku) — najpierw droga „od nowa” (pkt 3
przebiegu), tryb i miejsce zapamiętane.

**Zapis (`obok.c`, `gpt_obok.c`).** Obie kopie tablicy muszą być dobre i równe — inaczej nic nie jest zapisane. K1-EFI
3 GiB na początku miejsca, K1-DANE reszta (wyrównane do MiB): zera w pierwszym MiB K1-DANE, kopia K1-EFI z odczytem
i porównaniem, a na końcu tablica — dwa wpisy dopisane w pierwszych wolnych miejscach tablicy, **każdy inny bajt bez
zmian** (GUID dysku, cudze wpisy, nagłówki poza CRC); najpierw kopia (wpisy, nagłówek, `fdatasync`), potem główna.
„Od nowa w miejscu K1”: stare wpisy K1 zastąpione nowymi w tych samych miejscach tablicy. „Usuń K1”: zera w pierwszym MiB
K1-EFI i K1-DANE (klucz skarbca znika), oba wpisy wyzerowane — tablica jak przed instalacją, bajt w bajt.

**Po zapisie (nadzorca).** Urządzenie okna znika, jądro czyta nową tablicę (`BLKFLSBUF`, `BLKRRPART`), wpis startowy:
obok — „Kons K1” na końcu `BootOrder` (przełącznik wyłączony) albo pierwszy (włączony); usuń — wpisy „Kons K1” tej K1-EFI
skasowane i usunięte z `BootOrder`. Okno „Gotowe” mówi, jak uruchomić K1 (menu startowe F12, Esc albo F8, albo sam).

**K1 na dysku dzielonym.** Aktualizacja pisze tylko w K1-EFI — bez zmian. Dwa dyski wewnętrzne z K1-DANE: skarbiec dostaje
K1-DANE dysku, z którego K1 wystartował (`docs/komponenty/skarbiec.md`).

## Raport trybu ratunkowego (0.13.0 krok 3, ADR 0058)
Tryb `K1_INST_RAPORT` (`INST_ZADANIE` a = 7, c = bajty raportu 1…64 KiB; prosi tylko nadzorca — tryb ratunkowy i od 0.13.0
krok 4 Ustawienia → Informacje; od 0.14.4 (krok 1 planu 0.14.8) zaraz po trybie mapy, której wynik idzie do działu „Sprzęt” raportu): fd 4 —
memfd z raportem, fd 5 — cały pierwszy pendrive bez K1 (`O_EXCL`). `raport.c`: wolumin FAT16/FAT32 znajduje czytnik FAT
czytnika (`src/czytnik/fat.c`), jeden nowy plik `K1RAPORT.TXT` (zajęte — `K1RAPOR1.TXT` … `K1RAPOR9.TXT`) w katalogu
głównym, data i czas zapisu (UTC) z zegara; kolejność: dane → łańcuch w każdej kopii FAT → wpis katalogu → FSInfo
„nieznane”. `INST_GOTOWE` b = numer pliku. Błędy: `K1_INST_BLAD_FAT`, `K1_INST_BLAD_MALY`, `K1_INST_BLAD_ZAPIS`. Opis:
`docs/komponenty/ratunek.md`.

## Manifesty i podpis (0.6.2, ADR 0021; od 0.9.0 ADR 0038)
Przed zapisem program zapisujący czyta dwa manifesty z miejsca A pendrive'a (`k1_manifest.h`): **manifest miejsca**
(ostatni MiB miejsca: BLAKE2b-256 obrazu miejsca — FAT z `k1.efi` i obraz przeglądarki) i **manifest plików startowych** (zaraz za nim: skrót drzewa plików
K1-EFI bez grubenv i miejsc, `k1_fat32_skrot`); oba z tą samą wersją i identyfikatorem wydania. Gdy K1 ma wbudowany
klucz (`build/gen/k1_klucz.h` z sekretu CI) — wymaga ważnych podpisów EdDSA. Przy aktualizacji czyta manifest
działającego miejsca na dysku i odmawia starszej wersji (dysk bez bloku układu = 0). Manifest formatu 1 (47 MiB, dla
K1 0.6.2–0.6.3) zniknął w 0.9.0. Nadzorca czyta oba manifesty do listy (wersje w oknie: `INST_LISTA` c/d,
`INST_DYSK` c = `K1_INST_WERSJA`|wersja). Ustawienia → Aktualizacje nie pokazują przycisku, gdy na dysku jest nowsza
wersja; przy tej samej — „Zapisz K1 na dysku jeszcze raz”.

## A/B i Secure Boot (0.7.0, ADR 0022)
K1-EFI w formacie 2 (`k1_uklad.h`): FAT32 1600 MiB (do 0.10.9 krok 4 — 280 MiB), blok układu w zarezerwowanych sektorach,
grubenv, miejsca `/k1/a.img` i `/k1/b.img` (768 MiB, do kroku 4b 128 MiB — rozmiar w bloku układu: wewnętrzny FAT
z `k1.efi`, od 0.10.9 zaraz za nim obraz przeglądarki z drzewem dm-verity — kończy się z końcem obrazu miejsca, ADR 0050 —
+ manifest formatu 2 w ostatnim MiB miejsca). **Inny rozmiar miejsc na dysku niż w wydaniu** (K1 zainstalowany 0.10.7
lub starszym): aktualizacja z pendrive'a i przez sieć odmawia przed zapisem (`K1_INST_BLAD_UKLAD`, „zainstaluj od
nowa”; test `test_siec_instalatora`). Dysk do instalacji: co najmniej 4 GB (partycja K1-EFI 3 GiB + K1-DANE ≥ 256 MiB). Manifest obejmuje cały obraz
miejsca, więc instalacja, aktualizacja z pendrive'a i przez sieć kopiują obraz przeglądarki razem z systemem — bez zmian
w programie zapisującym (także w starszym, który instaluje nową wersję).
- **Instalacja:** sprawdza manifesty miejsca A i plików startowych, kopiuje FAT pendrive'a bez miejsca B, sprawdza
  skrót plików startowych na dysku, GPT na końcu.
- **Aktualizacja (dysk w formacie 2):** grubenv dysku → działające miejsce; najpierw **wymiana plików startowych**
  (0.9.0, niżej), potem system z miejsca A pendrive'a (wewnętrzny FAT + oba manifesty) do drugiego, odczyt
  i porównanie, potem grubenv `k1_nowy` (GRUB spróbuje raz).
  Wersja porównywana z manifestem działającego miejsca. `INST_GOTOWE` b = 1 → Ustawienia: „Gotowe. X czeka na dysku
  obok Y”.
- **Dysk bez bloku układu (K1 starszy niż 0.7.0) albo z nieczytelnym grubenv**: K1-EFI zapisana jak przy instalacji
  (bez tablicy partycji; dane nietknięte). Stary Instalator 0.6.2–0.6.3 odmówi pendrive'a 0.9.0 (nie ma już manifestu
  formatu 1) — taki komputer najpierw na 0.8.x.
- **Potwierdzenie** robi nadzorca po starcie (`rozruch.c`), **Secure Boot** — nadzorca na prośbę okna
  (`efi.c`, `SB_KLUCZ` → `SB_STAN`; po wpisaniu klucza okno może poprosić o restart).
- Ustawienia → Aktualizacje (0.10.5): wersja, która działa, i skąd (miejsce A/B na dysku, pendrive, bez instalacji),
  co jest w drugim miejscu, wiadomość o czekającej / nieudanej aktualizacji (do 0.10.2 w Instalatorze).
- Instalator: lista dysków z wersją zapasową (`INST_AB`), ekran „Secure Boot…” (stan, kroki właściciela, „Przygotuj klucz K1”, „Uruchom ponownie”). Link „Secure Boot…” jest
  na liście **zawsze, gdy nadzorca podał stan** — także bez systemu do skopiowania, czyli gdy K1 działa z dysku, na którym
  go zainstalowano (0.8.5 krok 4: do 0.8.3 link był rysowany tylko obok listy dysków, więc na dysku X230 go nie było —
  zgłoszenie właściciela). Klucz przygotowany przy wcześniejszym starcie, a MokManager się nie pojawił (`MokNew` czeka):
  okno pokazuje „Uruchom ponownie” i zdanie, co zrobić (z dysku, bez pendrive'a, klawisz na niebieskim ekranie w 10 s);
  nadzorca pozwala wtedy na ponowne uruchomienie z tego okna (`sb_czeka` także z odczytu stanu).

## Wymiana plików startowych (0.9.0, ADR 0038)
`src/instalator/start.c`, przy aktualizacji A/B, gdy blok układu dysku i pendrive'a mówi to samo (rozmiar FAT,
grubenv, miejsca):
1. Drzewo plików K1-EFI dysku (`k1_fat32`) i jego skrót — taki jak w manifeście → „pliki startowe na dysku aktualne”
   (zostawione przez przerwaną wymianę wpisy FAT klastrów, których nic nie używa, są przy tym zwalniane).
2. Pliki i foldery pendrive'a (poza grubenv i miejscami — te zostają w swoich klastrach) do klastrów, których drzewo
   dysku nie używa; numery klastrów w folderach przepisane; wpisy FAT nowych klastrów w obu kopiach FAT. Log: „pliki
   startowe: zapis obok starych (N KiB, M plików i folderów)”.
3. Nowe drzewo czytane z dysku: skrót = manifest, inaczej odmowa (`K1_INST_BLAD_SPRAWDZ`) — stare pliki działają.
4. Przełączenie: sektor startowy FAT32 wskazuje nowy folder główny (jeden zapis), potem jego kopia i FSInfo.
5. Wpisy FAT starych plików zwolnione.
Inny układ K1-EFI, nieczytelny FAT dysku albo za mało miejsca obok starych — „pliki startowe: zostają stare (powód)”,
aktualizacja systemu idzie dalej. Zanik prądu w trakcie: stare albo nowe pliki startowe, nigdy pomieszane (test
przed każdym zapisem w `test_start`).

## Obsługa błędów
Za mały dysk, zajęty dysk, brak pendrive'a K1 (start z ISO), błąd zapisu/odczytu, różnica przy
porównaniu — kod `K1_INST_BLAD_*`, opis w oknie, wpis w logu. Przerwanie przed zapisem tablicy
zostawia dysk bez tablicy partycji (nie startuje, instalację można powtórzyć). Obok innego systemu: przerwanie przed
nagłówkiem głównym zostawia główną tablicę jak dawniej (inny system startuje, K1 niewidoczny; firmware może naprawić kopię
z głównej), po nim — obie kopie nowe; instalację można powtórzyć.

## Powierzchnia ataku
Komunikaty 32 B (sprawdzane w całości), sysfs czytany przez nadzorcę (nazwy urządzeń tylko `[a-z0-9]`,
< 32 znaki). Program zapisujący kopiuje bajty, buduje GPT z liczb i — od 0.9.0 — czyta system plików FAT32 pendrive'a
i dysku (`k1_fat32.c`: każda liczba sprawdzana, łańcuchy klastrów z granicą, klaster tylko w jednym miejscu, najwyżej
128 plików; fuzzing `fuzz_fat32`, RYZYKA R65).

## Testy
| Test | Rodzaj |
|---|---|
| `test_instalator` (host, ASan/UBSan): GPT dla 512 i 4096 B, dyski 4 GiB … 3 TiB, sumy CRC, obie kopie, ochronny MBR; za mały dysk; obraz odczytany przez `sfdisk --verify`; lista dysków na sztucznym sysfs (SATA z K1, NVMe, pendrive K1, loop, dwa pendrive'y = brak źródła) | funkcjonalny + negatywny |
| `test_komunikat`: komunikaty `INST_*` (zakresy, kierunki) | negatywny |
| `test_gpt_obok` (host, 0.14.8 krok 2; od 0.16.0 dysk z „Nowym K” — reguła `k1_okno_partycja`, BitLocker, większe D:, `k1_gpt_usun_obcy`, K1-EFI we wpisie dawnej partycji): okno zapisu (części, LBA 0 poza nim, przez krawędź), wybór miejsca (`k1_okno_wybierz`), dopisanie dwóch wpisów do tablic z `sfdisk` (512 i 4096 B) — reszta bajt w bajt, `sfdisk --verify`; usunięcie → tablica jak przed; NEGATYWNE: K1 na Windowsie, drugi K1, usunięcie cudzego wpisu, za mało miejsca, zła kopia, kopie różne, nieznany rozmiar sektora | funkcjonalny + negatywny |
| `test-obok.sh` (QEMU, 0.14.8): mapa (Windows z BitLockerem, MBR, uszkodzona) i wpis startowy; krok 2: za mało miejsca — „Obok” wyszarzone; instalacja obok udawanego Windowsa (partycje wypełnione wzorem, sumy przed i po równe, LBA 0 równy, nowe partycje z `sfdisk`), przełącznik → wpis pierwszy; start z wpisu przy dwóch dyskach z K1 (K1-DANE dysku startu); odtworzenie wpisu; „Usuń K1 z tego dysku” z danymi otwartymi → tablica jak przed instalacją, sumy równe, bez wpisów „Kons K1” | funkcjonalny + negatywny |
| w systemie `t_okno` (0.14.8, `TEST_OKNO`): okno zapisu nad dyskiem testu — zapis w oknie wraca; LBA 0, sektor poza oknem, zapis przez krawędź → `EIO` od jądra | negatywny |
| `test_start` (host, 0.9.0; obrazy z mtools — `obrazy_efi.sh`): skrót drzewa niezależny od położenia; wymiana — pliki startowe pendrive'a na dysku, grubenv i miejsca dysku nietknięte, druga wymiana nic nie pisze; **przerwanie przed każdym zapisem po kolei** → stare albo nowe pliki, następne uruchomienie kończy z czystym FAT (obie kopie równe); NEGATYWNE: inny układ, brak miejsca, zepsuty FAT dysku (pętla, miejsce A ucięte) — nic nie zapisane; zapis odczytany inaczej — bez przełączenia; zepsute drzewa (pętla, wolny/zarezerwowany klaster w łańcuchu, za krótki łańcuch, klaster w dwóch plikach); wynik czytają mtools i `fsck.fat` | funkcjonalny + negatywny |
| `fuzz_fat32`: dowolna K1-EFI — drzewo, skrót, wymiana w pamięci (zapis tylko w granicach) | fuzzing |
| `test-m5f.sh` (QEMU): pendrive + pusty dysk → Instalator z menu → bez „USUŃ” nic się nie dzieje → instalacja (pliki startowe dysku = pendrive'a, `fsck.fat`) → GPT (sfdisk) → start z samego dysku → nowy magazyn → (0.9.0) „stare” pliki startowe na dysku (mtools): pendrive ze zmienionym `grub.cfg` → odmowa, K1-EFI dysku nietknięta; aktualizacja przerwana (QEMU wyłączone w trakcie zapisu plików startowych) → dysk startuje → pendrive + dysk: dane z dysku, aktualizacja A/B do miejsca B z wymianą plików startowych (pliki dysku = pendrive'a, starego pliku nie ma, `fsck.fat`) → start z dysku (OVMF z nowych plików startowych): B na próbę, potwierdzone, magazyn otwarty (dane przetrwały) → uszkodzone „nowe” miejsce A: GRUB wraca do B, K1 zgłasza → starsza wersja zablokowana | funkcjonalny + negatywny |
| `test-m6.sh` (QEMU, OVMF z Secure Boot): klucz K1 w MOK → pulpit; bez klucza / zmieniony `k1.efi` → odmowa z wyjaśnieniem; z kluczem wydania: „Przygotuj klucz K1” → MokManager → Secure Boot → K1 startuje | funkcjonalny + negatywny |
| `test-m6.sh` (0.8.5 krok 4): K1 z dysku SATA bez pendrive'a — „system do skopiowania: brak”, link „Secure Boot…” widać na zrzucie (kolor akcentu), otwiera ekran; z kluczem wydania — „Przygotuj klucz K1” zapisuje `MokNew` | funkcjonalny (na 0.8.3 czerwony) |
| `test_uklad`, `fuzz_uklad` (host): blok układu, grubenv (te same bajty co `grub-editenv`), decyzja A/B | jednostkowy + fuzzing |
| w systemie: klatki `instalator` i `instalacja` (próby), okno Instalatora w klatce, spis programów obrazu | negatywny |
