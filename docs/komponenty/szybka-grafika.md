# Szybka grafika i filmy kartą — cała droga (przewodnik)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.10.9 — 0.16.5); PRZETESTOWANE na hoście i w QEMU z silnikiem testowym (CI nie ma karty Intela ani Radeona); na sprzęcie sprawdza właściciel (IdeaPad — Intel, Zephyrus — Radeon; X230 szybkiej grafiki nie ma) |
| **Czym jest ten dokument** | przewodnik po całości: od programu w strefie do płaszczyzny ekranu. Szczegóły każdej części są w jej opisie: `docs/komponenty/posrednik.md` (pośrednik grafiki), `docs/komponenty/strefa.md` („Szybka grafika”, „Filmy kartą”, „Sterownik VA strefy”), `docs/komponenty/filmy.md` (dekoder filmów), `docs/komponenty/ekran.md` (warstwa karty) |
| **Decyzje** | ADR 0049 (most native context, dekoder filmów, pośrednik), ADR 0051 (bufor karty jako obraz okna, warstwa karty), ADR 0063 (filmy kartą w strefie), ADR 0079 (karty AMD), ADR 0080 (karta ekranu dla stref, węzeł render dla programu sesji, warstwa na amdgpu) |
| **Ryzyka** | `docs/RYZYKA.md` R100 (i915 w zasięgu strefy), R128 (amdgpu w zasięgu strefy) |

## Po co i dlaczego tak
Przeglądarka i aplikacje ze Sklepu działają w strefach — mikro-maszynach bez dostępu do sprzętu. Bez karty graficznej
każda klatka strony, WebGL i każdy film liczy procesor. Szybka grafika daje strefie moc karty, **nie dając jej karty**:

- w strefie działa zwykły sterownik karty z Mesy (iris dla Intela, radeonsi dla Radeona) w trybie „virtio” — sam
  przygotowuje pracę dla karty (bufory, paczki poleceń, shadery), tak jak na zwykłym Linuksie;
- przez virtio-gpu do K1 idą tylko **proste prośby** o działania na karcie: utwórz bufor, zmapuj go, wykonaj paczkę
  pracy, powiedz, kiedy skończona (most „native context”);
- w K1 każdą prośbę sprawdza pole po polu mały proces w klatce — **pośrednik grafiki** strefy — i dopiero wtedy przekazuje
  ją sterownikowi karty w jądrze K1. Od pracy innych stref i ekranu oddziela ją sama karta (osobna przestrzeń adresów
  karty dla każdego klienta).

Odrzucone drogi (ADR 0049 pkt 7): most na poleceniach rysowania (virgl, Venus) — K1 musiałby rozumieć cały język grafiki
(OpenGL, Vulkan); oddanie karty strefie (VFIO) — laptop ma jedną kartę, a obraz musi zostać u `ekranu`. Wzorem (nie
biblioteką) jest virglrenderer 1.3.0: układ próśb jest bajt w bajt jego, bo pisze je Mesa, a K1 przepuszcza **mniej** niż on.

## Cała droga w jednym obrazku
```
 STREFA (obcy kod)                       K1 — VMM strefy (UID 300+nr)         K1 — pośrednik (410+nr)     jądro K1
 ─────────────────                       ────────────────────────────         ───────────────────────     ────────
 Firefox / Discord                                                                                        i915 /
   └ Mesa iris / radeonsi (virtio)                                                                        amdgpu
       └ /dev/dri/renderD128 (jądro strefy, virtio-gpu)
            │ CONTEXT_INIT (capset DRM), RESOURCE_CREATE_BLOB, MAP_BLOB, SUBMIT_3D (+płot)
            ▼
         kolejka virtio-gpu  ───────────►  gpu.c / gpu_most.c (sprawdza polecenia 3D)
                                           gpu_lacze.c (wątek mostu, kanał fd 10) ── POSR_* ──► main.c, prosby.c ──► ioctl DRM
                                           gpu_mapy.c (bufory karty jako pamięć KVM,  ◄── dma-buf ──  (amd.c, amd_cs.c)
                                                      nigdy wykonywalnie)          ◄── POSR_PLOT_GOTOWY ── plot.c (sync_file)
 kompozytor strefy (Wayland)
   dmabuf.c ← bufor karty od Firefoksa
   bezposredni.c + gosc/kms.c: SET_SCANOUT_BLOB ──► okno_bufor.c ── STREFA_BUFOR / STREFA_OBRAZ ──► ekran: strefa_bufor.c
                                                                                                    warstwa.c (płaszczyzna
                                                                                                    karty, bez kopii)
 sterownik VA strefy (gosc/va) ── kontekst filmów (capset K1_FILMY) ──► gpu_filmy.c, filmy_lacze.c ──► dekoder filmów
                                                                                                       (400+nr, i915)
```

## Części po kolei

### 1. Strefa: Mesa, kompozytor, przeglądarka
- **Mesa** (`scripts/zbuduj-mese.sh`, sumy źródeł `src/zewnetrzne/mesa/zrodla.txt`; Mesa 26.2.6 bez LLVM): iris
  z `intel-virtio-experimental`, radeonsi z `amdgpu-virtio` (libdrm_amdgpu 2.4.134 statycznie). Leży w obrazie bazowym
  stref — dostaje ją każda strefa, ale działa tylko z kanałem do pośrednika. **Nasze łatki** (`src/zewnetrzne/mesa/latki/`,
  opis każdej w `docs/ZALEZNOSCI.md`): 01 — tryb mapowania i915 przed mapowaniem; 02 (0.18.0) — radeonsi zna
  modyfikatory buforów, choć virtio-gpu strefy odpowiada `DRM_CAP_ADDFB2_MODIFIERS` = 0 (jego wyświetlacz ich nie ma,
  bufory są karty gospodarza). Bez 02 radeonsi nie miał `resource_create_with_modifiers`, EGL na Waylandzie szukał
  u kompozytora modyfikatora niejawnego (`DRM_FORMAT_MOD_INVALID`), którego K1 nie ogłasza (tylko liniowy), nie tworzył
  bufora okna i — przez błąd Mesy — Firefox kończył się sygnałem 11 przed pierwszą klatką (Zephyrus, Radeon 680M; iris
  ogłasza modyfikatory zawsze, więc Intel działał); 03 (0.18.0) — ten błąd Mesy: nieudany przydział bufora okna
  zostawiał wybrany bufor bez obrazu i następne `eglSwapBuffers` odwoływało się do pustego wskaźnika; teraz to czysty
  `EGL_BAD_ALLOC`.
- **Węzeł render dla programu sesji** (ADR 0080 pkt 1): jądro strefy nie ma udev i daje węzły `/dev/dri/*` tylko
  rootowi. Przy szybkiej grafice (`k1.grafika=1` w linii gościa) `gosc` oddaje `/dev/dri/renderD*` użytkownikowi sesji
  (`sesja_karta_dla_uzytkownika`, `src/strefa/gosc/sesja.c`); `card0` zostaje kompozytora. Do 0.15.5 Firefox dostawał
  tu EACCES i po cichu rysował procesorem.
- **Firefox** (`src/strefa/gosc/przegladarka.c`): `user.js` pisany przy każdym starcie, w obie strony. Z szybką grafiką:
  WebRender na karcie, `gfx.webrender.all`, `gfx.canvas.accelerated` (+ `.force-enabled`), `webgl.force-enabled` — strefa
  nie ma szyny PCI, więc lista blokad Firefoksa nie widzi karty i bez wymuszenia trzymałaby rysowanie na procesorze.
  Z filmami kartą (`k1.filmy=1`): dekodowanie VA-API włączone, VP9 i AV1 w MSE wyłączone (strony wysyłają H.264).
- **Kompozytor strefy** (`src/strefa/kompozytor/`): przyjmuje bufory karty przez `zwp_linux_dmabuf_v1` w wersji 4
  (`dmabuf.c`; tylko liniowe XRGB8888 i ARGB8888, tylko z `K1_GRAFIKA=1`), czeka, aż karta skończy (`VIRTGPU_WAIT`),
  nie kopiuje bufora (`zawartosc.c` — scena czyta go na miejscu, bufor wraca do przeglądarki przy następnym; dwa
  poprzednie trzymane jeszcze dwie klatki, bo ekran K1 może je pokazywać). Gdy na wierzchu jest bufor karty na cały
  wyświetlacz, sceny nie składa wcale (`bezposredni.c`): bufor przeglądarki staje się wyświetlaczem gościa (`gosc/kms.c`:
  framebuffer z dma-bufa, `SETCRTC`; jądro strefy wysyła `SET_SCANOUT_BLOB`). Rytm klatek: 16 ms (`KLATKA_MS`).

### 2. VMM strefy: urządzenie virtio-gpu z mostem
- **Start** (`src/strefa/gpu_lacze.c`): VMM dostaje od nadzorcy kanał do pośrednika na **fd 10**. Pierwsze słowo
  pośrednika `POSR_UMIE` (rodzina karty, numer karty PCI, rewizja, wersja sterownika; amdgpu — zaraz potem `POSR_AMD`
  z `address32_hi`). Dopiero wtedy urządzenie ogłasza cechy `VIRGL`, `RESOURCE_BLOB`, `CONTEXT_INIT`, zbiór możliwości
  DRM (capset 6, 592 bajty jak `virgl_renderer_capset_drm`) i obszar pamięci widocznej dla gościa: **1 GiB od 32 GiB**
  adresów gościa (`MOST_OKNO_BAZA`; przy pamięci gościa od 28 GiB — tuż nad nią, `most_okno_baza`). Pośrednik mówi „nie”
  albo milczy 10 s — urządzenie zostaje 2D, a strefa rysuje procesorem.
- **Polecenia 3D** (`src/strefa/gpu_most.c`, czyste — `test_gpu_most`, `fuzz_gpu_most`): konteksty z capsetem DRM
  (najwyżej `K1_POSR_GOSCIE` = 8 — każdy proces strefy z otwartą kartą to jeden), zasoby blob tylko z pamięci karty
  (≤ 512 MiB, całe strony; blob 0 = pamięć wspólna mostu kontekstu, 4 KiB…1 MiB), `MAP_BLOB` (tylko w obszarze, nigdy na
  innym mapowaniu), `SUBMIT_3D` (strumień ≤ 1 MiB do okna pośrednika), `UNMAP`, `UNREF`. Polecenia 3D virgl — błąd.
- **Mapowania** (`src/strefa/gpu_mapy.c`): bufor karty przychodzi od pośrednika jako dma-buf (`POSR_BUFOR`) i staje się
  miejscem pamięci KVM w obszarze gościa — do odczytu i zapisu, **nigdy wykonywalnie** (niezmiennik 1). Najwyżej 2048
  mapowań naraz (`MOST_MAPY_MAKS`).
- **Wątek mostu**: kolejkę sterującą virtio-gpu obsługuje osobny wątek — płot może czekać na kartę, a procesor gościa
  nie może stać. Odpowiedzi idą nie po kolei (virtio na to pozwala): `SUBMIT_3D` z płotem dostaje odpowiedź dopiero po
  `POSR_PLOT_GOTOWY`. Pełne gniazdo do pośrednika to nie koniec mostu: wątek czeka do 10 s i w tym czasie czyta
  odpowiedzi (`do_posrednika`, 0.16.5).
- **Obraz okna** (`src/strefa/okno_bufor.c`, ADR 0051): `SET_SCANOUT_BLOB` sprawdzony pole po polu (bufor tej strefy,
  XRGB8888/ARGB8888, jedna płaszczyzna, cały obraz w buforze, nie większy niż okno). VMM nic nie kopiuje: daje dma-buf
  ekranowi K1 raz (`STREFA_BUFOR`, numery 1…`K1_STREFA_BUFORY` = 6) i co klatkę mówi, który pokazać (`STREFA_OBRAZ`).
  `SET_SCANOUT` zwykłego zasobu 2D wraca do kopii przez procesor (droga 2D, `GPU_PAMIEC` 96 MiB).

### 3. Pośrednik grafiki (`src/posrednik/`, opis: `docs/komponenty/posrednik.md`)
- Jeden na strefę, UID 410 + numer strefy, własna cgroup; uruchamiany razem z VMM-em sesji z włączonym przełącznikiem,
  kończy się z nim. Bez `open`, `memfd_create`, `socket`; seccomp: tylko `ioctl` typu DRM. Węzeł render otwiera mu nadzorca.
- Strumień próśb z okna (memfd 1 MiB z pieczęciami, `K1_POSR_OKNO`) **najpierw kopiuje**, potem sprawdza
  (`k1_posr_sprawdz`, tabela `K1_POSR_PROSBY`, `src/wspolne/k1_posrednik.c`; amdgpu — `src/wspolne/k1_posr_amd.c`),
  potem wykonuje. Żadnego wskaźnika gościa nie używa: każdy wskaźnik dla jądra buduje sam z pól, które przeszły sprawdzenie.
- Przepuszcza mniej niż virglrenderer: bez relokacji, płotów i wskaźników gościa, `SECURE`, liczników wydajności,
  parametrów spoza listy; kontekst zawsze do zablokowania (`BANNABLE`). Odmowa K1 wraca do gościa jak odmowa jądra
  (`EINVAL`) — Mesa czeka na każdą prośbę z odpowiedzią, więc cisza zawiesiłaby program (0.15.7).
- Rodziny kart — tabela `struct rodzina` (`posrednik.h`): i915 w `prosby.c`, amdgpu w `amd.c` + `amd_cs.c` (każdy
  kontekst gościa z własnym plikiem węzła render — fd 5–12 — czyli własną przestrzenią adresów karty).
- **Płoty** (`plot.c`): każda paczka pracy daje sync_file; pośrednik trzyma ostatni na każdej osi, odpowiada
  `POSR_PLOT_GOTOWY` w kolejności pytań danej osi (jądro gościa bierze odpowiedź za wszystkie wcześniejsze), najwyżej
  `K1_POSR_PLOTY_MAKS` = 256 pytań naraz (ponad to czeka na najstarszy).
- **Kolejka do klienta** (`wysylka.c`, 1024 miejsca): komunikat, którego gniazdo nie przyjęło, czeka — nic nie ginie
  (zgubiony `POSR_PLOT_GOTOWY` zostawiał Mesę czekającą bez końca — do 0.16.5).
- **Pamięć**: wszystkie bufory strefy razem najwyżej `K1_POSR_PAMIEC` = 768 MiB, liczone przed utworzeniem bufora.

### 4. Nadzorca: która karta, kto dostaje węzeł
- **Pytanie przy starcie** (`src/nadzorca/posrednik.c`): kilka sekund po pulpicie nadzorca uruchamia pośrednika bez
  strefy (UID 110), ten sprawdza kartę (`src/posrednik/karta.c`: pełne PPGTT, izolacja kontekstów, przypięte adresy,
  płoty wyjścia) i kończy się z odpowiedzią „umie / nie umie”. Wynik idzie do Ustawień (`POSR_KARTA`).
- **Wybór karty** (`src/nadzorca/karta.c`, czysta reguła `k1_karta_grafiki` w `src/wspolne/k1_karty.c`, tabela
  `K1_RODZINY_KART`; ADR 0080): najpierw karta, do której podłączony jest ekran — jej bufor trafia na warstwę karty bez
  kopii przez PCIe; potem silniejsza rodzina, więcej własnej pamięci, niższy numer. Na Zephyrusie strefy rysują więc
  Radeonem 680M (z ekranem), nie RX 6700S; przełącznik BIOS-u „tylko karta osobna” daje ekran i strefy RX 6700S.
- **Kto ma węzeł render** (niezmiennik 7): tylko dekoder filmów (tylko i915) i pośrednik grafiki — nigdy ekran,
  aplikacja ani VMM. Węzeł `card` (obraz, DRM master) ma tylko `ekran`.
- **Pamięć** (`src/nadzorca/strefy_balon.c`): VMM z pośrednikiem dostaje limit większy o `K1_POSR_PAMIEC` (zmapowane
  bufory liczą się do jego cgroup), rozdzielacz dolicza pamięć pośrednika do strefy; przy braku pamięci jądro zabija
  pośrednika strefy przed usługą K1.
- **Zasoby** (`src/nadzorca/karta_pomiar.c`): „Karta graficzna” mierzy kartę szybkiej grafiki (bez niej — kartę ekranu).

### 5. Ekran K1: obraz okna z bufora karty
- `src/ekran/strefa_bufor.c`: bufor tylko od VMM-a tej strefy (rola `STREFA`), rozmiar i położenie obrazu sprawdzone
  (`lseek` na dma-buf), mapowany tylko do odczytu i tylko część z obrazem.
- `src/ekran/warstwa.c` (**warstwa karty**): obraz okna strefy idzie na osobną płaszczyznę karty — bez żadnej kopii.
  Sterowniki z warstwą — tabela `STEROWNIKI_WARSTWY` (i915, amdgpu). Nowy bufor na warstwie najpierw próbą (`TEST_ONLY`);
  bufor, którego karta nie przyjmie, składa procesor; zatwierdzenie odrzucone w biegu wyłącza warstwę na dobre (log raz).
- Składanie procesorem na amdgpu (od 0.18.1, `strefa_bufor.c`, `odczyt.c`): bez `DMA_BUF_IOCTL_SYNC` — amdgpu przenosiłby
  przy nim bufor z VRAM do GTT co klatkę (przeglądarka cięła); ekran czeka `poll` na koniec rysowania i czyta ładowaniem
  strumieniowym. Ile klatek idzie warstwą, a ile procesorem — linia „pomiar okien stref” w logu ekranu (co 10 s).
- Ramka okna (`src/ekran/strefy.c`) jest zawsze rysowana przez K1 poza prostokątem strefy; mały znak układu scalonego
  za nazwą sesji mówi, że strefa działa z pośrednikiem (`STREFY_GRAFIKA`).
- Kursor zostaje na swojej płaszczyźnie; ekran nigdy nie zleca karcie pracy.

### 6. Filmy kartą (ADR 0063, opis: `docs/komponenty/filmy.md`, `docs/komponenty/strefa.md`)
- Firefox rozpakowuje H.264 przez VA-API; w strefie libva ładuje nasz sterownik `virtio_gpu_drv_video.so`
  (`src/strefa/gosc/va/`) — nie mówi on z kartą, tylko wysyła prośby `k1_filmy` przez **kontekst filmów** urządzenia
  virtio-gpu (drugi capset, `K1_FILMY` = 20; najwyżej `K1_KF_KONTEKSTY` = 4).
- VMM (`gpu_filmy.c`, `filmy_lacze.c`) sprawdza polecenia pole po polu i przy pierwszym filmie prosi nadzorcę o **dekoder
  filmów strefy** (UID 400 + nr, `src/filmy/`, libva + i965 statycznie, tylko karty i915). Klatki NV12 trafiają prosto do
  bufora karty strefy (z pośrednika), więc film nie przechodzi przez procesor.
- Na Radeonie filmy rozpakowuje procesor strefy (dekoder AMD — „Później”).

## Przełącznik i ustawienia
- **„Szybka grafika i filmy”** — przy każdej sesji przeglądarki (Ustawienia → Przeglądarka, `przegladarka.c`) i każdej
  aplikacji ze Sklepu (Ustawienia → Aplikacje → „Ze Sklepu”, `aplikacje_sklep.c`), tylko gdy pytanie przy starcie dało
  „umie”. Domyślnie według kolumny `grafika` wiersza `K1_STREFY`: dziś włączony tylko w sesji Ogólna (D5 właściciela);
  Bank, Prywatna i Discord — wyłączone. Zapis w skarbcu (`sesje.c`, format `K1Z2`), działa od następnego otwarcia sesji.
- Pod listą sesji cicha linia o karcie: „obsługuje szybką grafikę”, „nie obsługuje: karta nie oddziela pracy stref”
  (X230), „Pośrednik grafiki nie uruchomił się (kod N)…”.

## Gdy coś pójdzie źle
| Zdarzenie | Co się dzieje | Co widać |
|---|---|---|
| Karta bez pełnego PPGTT, izolacji kontekstów, płotów (X230) | pośrednik odpowiada „nie umie” | brak przełącznika, linia w Ustawieniach; strefy rysują procesorem |
| Pośrednik nie odpowiada 10 s przy starcie strefy | urządzenie zostaje 2D | strona działa, wolniej; brak znaku na ramce |
| Prośba odrzucona przez K1 | odmowa `EINVAL` dla tej prośby, strumień idzie dalej | Mesa dostaje błąd, zwykle wraca do procesora; log pośrednika „prośba … odrzucona” |
| Kontekst strefy zawiesza kartę | i915 resetuje silnik i blokuje kontekst, pośrednik kończy się kodem 3 (`K1_POSR_KONIEC_ZAWIESZENIE`) | nadzorca: „kontekst strefy zawiesił kartę — koniec szybkiej grafiki tej strefy”; znak znika; strefa i K1 żyją, do następnego otwarcia sesji bez szybkiej grafiki |
| Awaria pośrednika | polecenia 3D dostają błąd, czekające płoty — od razu „gotowe”, mapowania zostają | Firefox rysuje dalej procesorem |
| Bufory ponad 768 MiB | `K1_POSR_BLAD_PAMIEC`, prośba odrzucona | Firefox wraca do procesora |
| Mesa nie przydzieli bufora okna (np. przy zmianie rozmiaru) | od 0.18.0 `EGL_BAD_ALLOC` (łatka 03), następna klatka próbuje znowu | wcześniej Firefox kończył się sygnałem 11 („Program w strefie uległ awarii”) |
| Karta odrzuca bufor na płaszczyźnie | obraz okna składa procesor ekranu | wolniej, bez błędów; log „warstwa karty: zatwierdzenie odrzucone” |
| amdgpu przy zawieszeniu resetuje całą kartę | pulpit może mignąć, inne strefy z szybką grafiką tracą konteksty | R128; sprawdza właściciel na Zephyrusie |

## Diagnostyka (same liczby — niezmiennik 8)
- Raport na pendrive (Ustawienia → Informacje): wiersze `szybka grafika: N węzłów render karty dla programu sesji` (gość),
  `warstwa karty (amdgpu|i915): płaszczyzna …`, `okno N na warstwie karty`, linia pytania przy starcie, powód końca pośrednika.
- VMM co 10 s: `pomiar VMM (10 s, średnio/95%): …; most N próśb, …; mapy karty WB …, UC …, WC …` i wiersz kompozytora
  `pomiar strefy … bufory karty …, pamięci …` (czy przeglądarka naprawdę rysuje kartą) — `docs/komponenty/strefa.md`,
  „Pomiar drogi obrazu”; jak mierzyć na laptopie — `docs/TESTY.md`.
- Na końcu strefy: `szybka grafika: polecenia 3D …, płoty …, mapowania …, czekania na miejsce w kanale …` i u pośrednika
  liczby kolejki (`płoty bez miejsca`); filmy — `filmy kartą: polecenia N (błędy M)`.
- W strefie: `about:support` w Firefoksie (sekcja „Grafika”: WebRender, „Compositing”; „Media”: dekodowanie sprzętowe).

## Sprawdzone i niezachodzące w K1 (nie szukać ponownie)
Z audytów 0.15.5 i 0.16.5 — każde sprawdzone w źródłach jądra 7.x, Mesy 26.2.6 i virglrenderera 1.3.0:
- płot wejścia dla ekranu — jądro samo czeka na pracę karty nad buforem (niejawna synchronizacja amdgpu_dm i i915);
- pola `pad` próśb amdgpu — Mesa je zeruje; pola `pad` próśb mostu i915 — nieczytane (jak w virglrendererze);
- kolejność rozszerzeń bufora i915 i `PAD_TO_SIZE` (K1 go nie przepuszcza);
- płot wejścia od gościa i błąd `SUBMIT_3D` — zachowanie jak w virglrendererze;
- `POLLERR` płotu — sync_file go nie daje;
- priorytet kontekstu i915 — iris ignoruje wynik;
- `NO_CPU_ACCESS` buforów radeonsi — kompozytor przyjmuje tylko bufory liniowe, a te są mapowalne (ADR 0080, #3).

## Później (`docs/DO_ZROBIENIA.txt`, punkt 3 „Strefy i przeglądarka”)
- karta osobna dla stref przez PRIME (bufor kopiowany przez kartę do pamięci wspólnej, nie przez procesor);
- bufory kafelkowe (modyfikatory) i potokowanie w kompozytorze strefy, odświeżanie ponad 60 Hz;
- filmy kartą na Radeonie (dekoder VA dla amdgpu);
- „opakowanie” (R100): lista numerów ioctl w seccomp zamiast całego typu DRM, limit czasu pracy karty na strefę,
  czyszczenie przestrzeni adresów po kontekście gościa (amdgpu), długi fuzzing.

## Jak dodać nową rodzinę kart
1. Wiersz w `K1_RODZINY_KART` (`src/wspolne/k1_karty.h`) — nazwa sterownika jądra i siła; test `test_karty`.
2. Format próśb rodziny w `src/wspolne/k1_posr_<rodzina>.{h,c}` (układ bajt w bajt z virglrenderera, `_Static_assert`),
   sprawdzanie pole po polu z białymi listami, test `testy/host/test_posrednik_<rodzina>.c`, fuzzing (lista `FUZZ`).
3. Wiersz `struct rodzina` w pośredniku (`posrednik.h`) i plik `src/posrednik/<rodzina>.c`: sprawdzenie, czy karta
   oddziela konteksty (inaczej „nie umie”), wykonanie próśb, płoty.
4. Capset dla gościa w `gpu_most.c` (jak `most_amd`), sterownik Mesy w `scripts/zbuduj-mese.sh`.
5. Sterownik w `STEROWNIKI_WARSTWY` (`src/ekran/warstwa.c`), jeśli jego płaszczyzny przyjmują dma-buf.
6. ADR (zmienia zasięg strefy w jądrze), wiersz w `docs/RYZYKA.md`, opcje jądra (`jadro/k1.config`), pliki od producenta
   (`jadro/oprogramowanie-kart.txt`), punkt „do sprawdzenia na sprzęcie” w `docs/DO_ZROBIENIA.txt`.

## Testy
| Gdzie | Co |
|---|---|
| host | `test_posrednik`, `test_posrednik_amd`, `test_plot`, `test_karty`, `test_gpu_most`, `test_filmy`, `test_va_strefy`, `test_tlo`, `test_edid`; fuzzing `fuzz_posrednik`, `fuzz_posrednik_amd`, `fuzz_gpu_most`, `fuzz_filmy`, `fuzz_va_strefy` |
| w systemie (QEMU) | `t_posrednik` (silnik testowy: klatka, prośby, złośliwe prośby, pamięć, zawieszenie), `t_proby` (klatki `posrednik-N`) |
| QEMU z zewnątrz | `scripts/test-strefa.sh` — strefa próbna w trybach 16 i 17 (most z silnikiem testowym, bufor jako obraz okna, węzeł render dla użytkownika 1000); `scripts/test-m4.sh` — linia w Ustawieniach |
| sprzęt | właściciel: `docs/DO_ZROBIENIA.txt`, punkt 4 (IdeaPad, Zephyrus; X230 — bez szybkiej grafiki) |

QEMU nie udaje karty Intela ani Radeona, więc CI sprawdza całą drogę z **silnikiem testowym** pośrednika
(`src/posrednik/testowy.c`: „karta Skylake”, bufory w memfd) — wszystko poza samą kartą.
