# Historia zmian K1

Format: każda wersja ma sekcje **Dodane**, **Zmienione**, **Naprawione**, **Usunięte** (tylko potrzebne).
Numeracja: [docs/ARCHITEKTURA.md](docs/ARCHITEKTURA.md#wersjonowanie). Tagi wersji K1: `k1-vX.Y.Z`.

## [0.18.1] — 2026-12-06

**Dźwięk i szybka grafika na Zephyrusie** (zgłoszenia właściciela z 2026-12-06). Dźwięk: z głośników nic, słuchawki
wpięte po starcie nie grają, wszystko działa tylko po starcie z wpiętymi słuchawkami. Kodek dźwięku zasypia teraz w ciszy
i budzi się przy następnym dźwięku, a przy wpięciu lub wypięciu słuchawek ustawia się od nowa — jak w każdym Linuksie
z serwerem dźwięku. Przy wpięciu słuchawek w trakcie grania dźwięk ma ok. 1,5 s przerwy. Przy okazji laptop oszczędza
prąd w ciszy. Szybka grafika na Radeonie działała, ale „strasznie cięła”: ekran K1 przy każdej klatce przeglądarki
zmuszał kartę do przeniesienia jej obrazu z pamięci karty do pamięci systemowej i z powrotem — już nie.

Opis w K1: Zephyrus G14: głośniki i słuchawki, płynniejsza przeglądarka z szybką grafiką.

### Naprawione
- **Głośniki i słuchawki na Zephyrusie G14 2022 (Realtek ALC289)**: sterownik Realteka w jądrze
  (`sound/hda/codecs/realtek/alc269.c`, `alc225_init`) włącza tor słuchawek tylko przy ustawianiu kodeka i tylko, gdy
  słuchawki są wtedy w gnieździe. K1 trzymał węzły karty otwarte cały czas, a kodek nie zasypiał wcale
  (`SND_HDA_POWER_SAVE_DEFAULT=0`), więc kodek ustawiał się tylko raz, przy starcie. Teraz:
  - **uśpienie kodeka** (`src/dzwiek/kodek.c`): po 5 s ciszy usługa dźwięku zamyka węzły PCM (odtwarzanie, nagrywanie;
    kontrolki zostają — zdarzenia gniazd), jądro usypia kodek po 1 s (`SND_HDA_POWER_SAVE_DEFAULT=1`), a przy następnym
    dźwięku albo słuchaczu mikrofonu usługa prosi nadzorcę o węzły (`DZWIEK_OBUDZ`, nowy komunikat 270; kanał dźwięku jest
    teraz dwukierunkowy) i jądro ustawia kodek od nowa, z tym, co jest w gniazdach;
  - **zmiana w gnieździe** przy otwartych węzłach: usługa je zamyka i prosi o nie znowu po 1,5 s, jeśli coś dalej gra.
  Potwierdzenie na sprzęcie — właściciel (DO_ZROBIENIA, punkt 4).
- **Cięcie przeglądarki z szybką grafiką na kartach AMD**: gdy okna strefy nie pokazuje warstwa karty, ekran składa je
  sam, czytając bufor karty procesorem. Przed odczytem wołał `DMA_BUF_IOCTL_SYNC` — amdgpu przenosi wtedy bufor z pamięci
  karty do GTT (`amdgpu_dma_buf_begin_cpu_access`; radeonsi kładzie okno przeglądarki w VRAM), a następna klatka strefy
  z powrotem: co klatkę dwa przeniesienia, czekanie na kartę i mapowanie ekranu od nowa, strona po stronie. Teraz na
  amdgpu ekran tylko czeka na koniec rysowania (`poll` na dma-bufie, najwyżej 50 ms — strefa, która nie kończy, psuje
  tylko swój obraz) i czyta wiersze ładowaniem strumieniowym (SSE4.1 `MOVNTDQA`, nowy `src/ekran/odczyt.c`) — pamięć
  karty nie jest dla procesora w pamięci podręcznej. Karta Intela bez zmian.

### Zmienione
- Węzły karty pokazuje się w logu raz (przy pierwszym przyjęciu), nie po każdym obudzeniu karty.
- Pomiar ekranu (co 10 s przy otwartym oknie strefy) ma drugą linię: ile klatek okna strefy pokazała warstwa karty, ile
  razy ekran czytał bufor karty procesorem i ile trwało czekanie na kartę i sam odczyt — do raportu z Ustawień.

### Testy
- `test_dzwiek`: `DZWIEK_OBUDZ` tylko od usługi do nadzorcy, same zera (NEGATYWNE: inny kierunek, niezerowe pola).
- `test-dzwiek.sh`: po ciszy węzły zamknięte („kodek może zasnąć”), próba z Ustawień budzi kartę, nadzorca nie odrzuca
  żadnej prośby usługi; sprawdzenie węzłów `/dev/snd` — nikt poza usługą (w ciszy — nikt).
- `test_odczyt` (nowy, na hoście): wiersz czytany ładowaniem strumieniowym = zwykła pętla, każdy początek w bloku 16 B
  i każda długość, aż do końca mapowania — nic poza nim (strona ochronna za mapowaniem).

### Ograniczenia
- QEMU nie ma gniazda słuchawek: przełączanie po zmianie w gnieździe sprawdza tylko właściciel na sprzęcie.
- QEMU nie ma karty AMD: płynność przeglądarki na Radeonie sprawdza właściciel; gdy dalej tnie — raport z linią
  „pomiar okien stref” (czy okno idzie warstwą karty, czy procesorem i jak długo). Wybór karty dla ekranu według jego
  własnej karty: laptop z ekranem na karcie Intela i szybką grafiką na karcie AMD czyta dalej po staremu.

## [0.18.0] — 2026-12-06

**Szybka grafika na Radeonie, okienko sieci, „Nowy folder” na pulpicie** (prośby właściciela z 2026-12-06). Przeglądarka
z szybką grafiką na kartach AMD (ASUS ROG Zephyrus G14, Radeon 680M) nie kończy się już przed pierwszą klatką — błąd
znalazł raport Gemini właściciela, potwierdziły go źródła Mesy i jądra. Ikona sieci na górnym pasku otwiera okienko jak
bateria i dźwięk: Wi-Fi czy kabel, stan, siła sygnału albo czas połączenia i przycisk „Ustawienia sieci”. Prawy przycisk
na pustym miejscu pulpitu ma „Nowy folder” — folder staje tam, gdzie był kursor (a gdy tam nie można, najbliżej obok).
Zbadana też awaria przeglądarki przy zmianie rozmiaru okna: jej najbardziej prawdopodobna przyczyna to ten sam błąd Mesy
(bufor okna, którego Mesa nie przydzieliła), który teraz kończy się zwykłym błędem zamiast awarii.

Opis w K1: Szybka grafika na kartach AMD, okienko sieci na górnym pasku, „Nowy folder” pod prawym przyciskiem na pulpicie.

### Naprawione
- **Szybka grafika na kartach AMD** (Radeon 680M w Zephyrusie): radeonsi na amdgpu-virtio uznawał, że jądro strefy nie zna
  modyfikatorów (sterownik virtio-gpu gościa mówi `DRM_CAP_ADDFB2_MODIFIERS` = 0), więc nie umiał przydzielić bufora okna
  w jedynym układzie, jaki daje kompozytor strefy (LINEAR) — Firefox kończył się sygnałem 11 przed pierwszą klatką.
  Łatka Mesy `02-amdgpu-virtio-modyfikatory.patch`: na virtio modyfikatory są zawsze (bufor przydziela karta K1 przez
  pośrednika, nie jądro strefy).
- **Mesa nie przydzieli bufora okna → błąd zamiast awarii** (łatka `03-egl-wayland-bez-bufora.patch`): EGL na Waylandzie
  zostawiał po nieudanym przydziale wskaźnik na pusty bufor, a następne `eglSwapBuffers` sięgało pod NULL. Teraz program
  dostaje `EGL_BAD_ALLOC` (Firefox przechodzi wtedy na rysowanie procesorem). Dotyczy też zmiany rozmiaru okna.

### Dodane
- **Okienko sieci** na górnym pasku (`src/gui/siec.c`; ikona sieci przeniesiona z `pasek_gorny.c`): tytuł („Wi-Fi”,
  „Sieć przewodowa”), symbol, stan, „Połączenie”, „Sygnał” (Wi-Fi) albo „Połączono od” (kabel), przycisk „Ustawienia
  sieci” — Ustawienia na sekcji Sieć (miejsce `SIEC` w `K1_UST_MIEJSCA`). Wszystko ze `SIEC_STAN`; nazwy sieci i adresu
  nie pokazuje.
- **„Nowy folder” w menu pulpitu** (gdy jest skarbiec): folder w Pulpicie („Nowy folder”, zajęta nazwa — „Nowy folder (2)”),
  ikona w komórce pod kursorem albo w najbliższej wolnej (`rozm_dodaj_blisko`). Skarbiec: pulpit może teraz założyć
  folder — tylko pusty, tylko w Pulpicie, tylko z pochodzeniem K1 (prawo `P_NOWY` w wierszu gui).
- **Pośrednik grafiki AMD loguje odmowy jądra** (same liczby, wiersz na 100: „jądro odmówiło: polecenie N, błąd E”) —
  kolejny raport z Zephyrusa pokaże, co karta odrzuca.
- **Testy**: `test_rozmieszczenie` (komórka pod kursorem, zajęta, poza siatką, pełna siatka), `test_dokumenty` (pulpit:
  nowy folder w Pulpicie; NEGATYWNE: plik, inny folder, folder w folderze, obce pochodzenie), `test-pliki.sh` („Nowy
  folder” z menu pulpitu w komórce 3,2), `test-siec.sh` (okienko sieci, „Ustawienia sieci” → sekcja Sieć); stanowisko
  `testy/stanowisko/rozmiar.py` — 111 zmian rozmiaru okna pod rząd (Firefox przeżywa, bez błędów ASan w kompozytorze);
  ekran stanowiska przyjmuje listę zmian (`K1_EKRAN_POTEM` „SZERxWYS@S[ms],…”).

### Porządki
- Ikona sieci i jej okienko w osobnym `src/gui/siec.c` (górny pasek: 446 → 374 wiersze); komórka pulpitu pod kursorem —
  jedna funkcja dla przeciągania i menu (`pulpit_komorka`).
- Rozwiązania tymczasowe: w kodzie nadal żadnego.
- Przed przeprowadzką: dokumentacja przechodzi wszystkie sprawdzenia; miejsca z adresem repozytorium spisane
  w `docs/PLAN-0.20.0.txt`.

### Ograniczenia
- Zmiany rozmiaru z szybką grafiką i Firefox na Radeonie trzeba sprawdzić na Zephyrusie — CI i stanowisko rysują
  procesorem.

## [0.17.5] — 2026-12-06

**Muzyka** (prośba właściciela z 2026-12-06; ADR 0084). Nowa aplikacja w menu Start: biblioteka muzyki z folderu Muzyka —
utwory ułożone według wykonawców i albumów z tagów pliku, z numerami, latami i czasem — i odtwarzacz na dole okna. Gra
MP3, FLAC, WAV i Ogg Vorbis. Przy utworach bezstratnych plakietka jak w Apple Music: „Lossless” (co najmniej 16 bitów)
albo „Hi-Res Lossless” (24 bity i ponad 48 kHz). Jakość dźwięku najpierw: muzyka idzie do usługi dźwięku w liczbach
zmiennoprzecinkowych, więc plik 24-bitowy dochodzi do karty w całości (gdy karta przyjmuje 24 bity), a plik 48 kHz —
bit w bit; inne częstotliwości (44,1, 96, 192 kHz…) przelicza filtr wysokiej jakości. Plik muzyki czyta osobny,
jednorazowy dekoder muzyki w klatce — Muzyka nie dotyka ani bajtu pliku.

Opis w K1: Nowa aplikacja Muzyka: biblioteka z folderu Muzyka, MP3, FLAC, WAV i Ogg, plakietki „Lossless” i „Hi-Res Lossless”.

### Dodane
- **Aplikacja Muzyka** (`src/aplikacje/muzyka/`, aplikacja 11, UID 210): biblioteka z folderu Muzyka (i folderów
  w nim) oraz z folderów plików otwartych w Muzyce, kolejność wykonawca → album → numer → tytuł, zastępcze nazwy dla plików
  bez tagów; odtwarzacz (⏮ ⏯ ⏭, pasek postępu z przewijaniem, następny utwór sam), klawisze (Spacja, ← →, Ctrl+← →,
  klawisze multimedialne, Ctrl+O), „Otwórz…”; domyślna aplikacja rodziny „muzyka” — podwójne kliknięcie pliku w Plikach
  otwiera Muzykę. Komunikaty po polsku przy pliku uszkodzonym, nieznanym, za długim (ponad 20 min) i za dużym.
- **Plakietki jakości** — tabela `K1_MUZ_JAKOSCI` (`src/wspolne/k1_muzyka.h`): „Hi-Res Lossless” i „Lossless”; opisują plik.
- **Dekoder muzyki** (`src/dekoder_muzyki/`, usługa na prośbę, UID 112): wzór dekodera obrazów (ADR 0032) — jeden proces
  na plik, klatka bez ścieżek, 896 MiB, 300 s procesora. Tryb OPIS (tagi ID3v2 2.2–2.4, ID3v1, komentarze Vorbis we FLAC-u
  i Ogg, LIST INFO w WAV; długość i jakość z nagłówków — nasz kod) i tryb GRAJ (próbki F32 48 kHz w częściach: 2 s, potem
  po 30 s). Biblioteki dr_mp3 0.7.4, dr_flac 0.13.4, dr_wav 0.14.6, stb_vorbis 1.25 (`src/zewnetrzne/muzyka/`, sumy SHA-256,
  bez funkcji plikowych). Przeliczanie częstotliwości: filtr wielofazowy z oknem Kaisera, 8–384 kHz → 48 kHz, 48 kHz bez
  zmian.
- **Typy plików** MP3, FLAC, WAV, Ogg Vorbis (rodzina „muzyka”) — skarbiec rozpoznaje je po treści; prawa Muzyki w skarbcu
  `Z_MUZYKA` (tylko lista i odczyt muzyki); klient „Muzyka” usługi dźwięku (pierścień F32); komunikaty `MUZYKA_DEKODER`,
  `MUZYKA_KANAL`, `DEKM_*`; kanał nadzorcy `KANAL_MUZYKI` (`src/nadzorca/muzyka.c`).
- **Testy**: `test_muzyka` (tagi, nagłówki, rekord opisu, plakietki, dekodowanie korpusu `testy/host/korpus-muzyka`,
  przeliczanie — długość co do ramki, nic ponad 24 kHz po 96 → 48 kHz, 48 kHz bit w bit), `test_muzyka_aplikacja`
  (kolejność, nazwy), `fuzz_muzyka`, komunikaty w `test_komunikat`, klatka i próba pamięci dekodera muzyki w systemie,
  `scripts/test-muzyka.sh` (QEMU: biblioteka po nazwach, uszkodzony plik, ton 24 bity / 96 kHz — w pliku WAV z karty
  1000 Hz przez 20 s, pauza i dalej).
- Dokumenty: ADR 0084, `docs/komponenty/dekoder_muzyki.md`, rozdział „Muzyka” w `docs/komponenty/aplikacje.md`, wygląd
  w `docs/WYGLAD.md`, ryzyka R129–R130.

### Zmienione
- Ustawienia → Aplikacje: wiersz „Muzyka (MP3, FLAC, WAV, Ogg Vorbis) — Muzyka” (nazwa rodzaju po pierwszym słowie typu —
  „Ogg Vorbis” w całości). Menu Start: wiersz „Muzyka” (nowe zrzuty wzorcowe po „OK” właściciela).

### Ograniczenia
- Pliki muzyki zapisane w skarbcu przed 0.17.5 zostają „Plikiem” — Muzyka widzi je po ponownym skopiowaniu.
- Usługa dźwięku gra 48 kHz: plik Hi-Res ponad 48 kHz jest przeliczany. Granie bez przeliczania — „Później”, osobny ADR.

## [0.17.0] — 2026-12-05

**Porządki przed przeprowadzką** (prośba właściciela z 2026-12-05). Okna przeglądarki i aplikacji ze Sklepu nie mają już
kolorowej linii pod paskiem tytułu — psuła jednolitość z oknami K1, a kolor sesji i tak jest w kropce przed jej nazwą.
Dokumentacja jest bezosobowa (właściciel, asystent, użytkownik zamiast „Ty” i „ja”), przewodnik dla asystentów jest jeden
(skill `kons-dev` i `AGENTS.md` mają tę samą treść, pilnuje tego test), a szybka grafika i Raptor Bridge mają pełne opisy:
cała droga, części, stany, awarie, diagnostyka i przepis na rozbudowę.

Opis w K1: Okna przeglądarki i aplikacji ze Sklepu bez kolorowej linii pod paskiem — kolor sesji tylko w kropce przed nazwą.

### Zmienione
- **Ramka okna strefy bez kolorowej linii** (ADR 0082, korekta ADR 0048): `src/ekran/strefy.c` i pasek K1 pełnego ekranu
  (`src/ekran/pelny.c`) nie rysują już 2-pikselowej linii w kolorze sesji pod paskiem tytułu; kolor sesji zostaje w kropce
  przed nazwą (i w pigułce pełnego ekranu). `test-strefa.sh` sprawdza tło okna pod paskiem i kropkę; nowe zrzuty wzorcowe
  ramki (jasny, ciemny) po „OK” właściciela.

### Dodane
- **`docs/komponenty/szybka-grafika.md`** — przewodnik po całej szybkiej grafice i filmach kartą: Mesa w strefie, urządzenie
  virtio-gpu z mostem w VMM-ie, pośrednik grafiki, wybór karty w nadzorcy, obraz okna na warstwie karty, kontekst filmów,
  przełącznik, co się dzieje przy awarii, diagnostyka, lista „sprawdzone, nie zachodzi”, „Później” i przepis na nową
  rodzinę kart.
- **Raptor Bridge — pełniejszy opis** (`docs/komponenty/raptor-bridge.md`): części i wątki, stany jednego połączenia
  z kodami SOCKS5, kredyt vsock, tabela „objaw → gdzie szukać”.
- **`scripts/sprawdz-czytelnosc.py`**: punkt 13 — `AGENTS.md` i skill `kons-dev` mają ten sam przewodnik od rozdziału 1;
  punkt 14 — żywe dokumenty bez zaimków drugiej osoby (poza cytatami z ekranów i wierszami „Opis w K1:”).

### Porządki
- **Dokumentacja bezosobowa** (ADR 0083, korekta SPEC §0): README, `docs/`, `AGENTS.md`, skill i wpisy CHANGELOG mówią
  o rolach — właściciel, asystent, użytkownik; teksty z ekranów K1 i „Opis w K1:” bez zmian; ADR-y i archiwum nietknięte.
- **Skill `kons-dev` zgodny ze stanem repo**: jedna treść z `AGENTS.md` (narzędzia `gh` i MCP, inni asystenci niż Claude
  i Codex, ramka bez linii, nowe przewodniki w tabeli dokumentów).
- `docs/komponenty/posrednik.md`: przestarzałe zdanie o „braku przełącznika” zastąpione opisem przełącznika.

## [0.16.5] — 2026-12-05

**Szybka grafika bez zawieszeń i zgubionych klatek** („Raport — analiza GPU Kons OS 0.15.7” właściciela). Przy dużym ruchu
(gra, przewijanie ciężkiej strony) przeglądarka z „Szybką grafiką i filmami” mogła stanąć na zawsze albo nagle przejść na
rysowanie procesorem: gdy kanał między pośrednikiem grafiki a strefą był chwilowo pełny, pośrednik gubił odpowiedź
„karta skończyła”, a strefa traktowała to jak koniec pośrednika. Teraz nic nie ginie — obie strony czekają na miejsce.
Do tego: płoty (sygnały „karta skończyła”) idą zawsze po kolei, pośrednik nie kończy się przy wielu naraz, na Radeonie
przechodzą zgłoszenia bez listy buforów i zwolnienie zmapowanego bufora nie psuje kontekstu, na Intelu bufor dostaje
właściwy tryb mapowania (poprawka w Mesie). Okno strefy trzyma więcej buforów karty naraz i wcześniej ich nie oddaje.
Z raportu nie robimy tego, co nie jest błędem w K1 albo wymaga sprzętu do sprawdzenia — lista w `docs/DO_ZROBIENIA.txt`.

Opis w K1: Szybka grafika w przeglądarce bez zawieszeń i nagłego przejścia na procesor przy dużym ruchu.

### Naprawione
- **Pełny kanał gubił odpowiedzi** (raport K1): pośrednik przy pełnym gnieździe (`EAGAIN`) wyrzucał komunikat — zgubione
  `POSR_PLOT_GOTOWY` zostawiało Mesę w strefie czekającą na płot bez końca. Teraz to, czego gniazdo nie przyjęło, czeka
  w kolejce pośrednika po kolei i idzie przy `POLLOUT` (`src/posrednik/wysylka.c`); pośrednik czyta do 16 komunikatów
  naraz (W2). VMM przy pełnym gnieździe czeka na miejsce i w tym czasie czyta pośrednika (`do_posrednika`,
  `gpu_lacze.c`) — dotąd uznawał to za koniec pośrednika i strefa rysowała procesorem do ponownego otwarcia.
- **Płoty** (raport K2, S3; `plot.c` od nowa): płot partii jest przenoszony, nie kopiowany (jak `drm_timeline`
  virglrenderera); odpowiedzi jednej osi idą w kolejności pytań — pytanie bez nowej partii czeka za poprzednimi (jądro
  gościa bierze odpowiedź za wszystkie wcześniejsze płoty tej osi); sprawdzany jest tylko pierwszy płot każdej osi.
  Za dużo pytań naraz: pośrednik czeka na najstarszy płot zamiast kończyć się („za dużo płotów naraz — koniec”). Klatka
  pośrednika ma 1024 deskryptory. amdgpu: gdy płotu nie da się wydać jako sync_file, pośrednik czeka na partię na miejscu
  (`SYNCOBJ_WAIT`) — dotąd płot tej partii przychodził za wcześnie.
- **Słowa pamięci wspólnej jednym zapisem** (P1, S4): numer ostatniej prośby (seqno), maska zablokowanych kontekstów
  i `async_error` amdgpu piszemy atomowo (`posr_zapisz32_naraz`, z `release`) — gość nie przeczyta połowy liczby.
- **amdgpu** (P2): pusta lista buforów w zgłoszeniu (radeonsi tak wysyła, gdy wszystkie bufory są „zawsze ważne”) jest
  przyjmowana — dotąd K1 odrzucał całe zgłoszenie; `BO_VA_OP` na buforze już zwolnionym przez strefę to odmowa bez
  `async_error` (jak virglrenderer — dotąd Mesa uznawała kontekst za utracony); do 128 kawałków zgłoszenia (jak
  virglrenderer).
- **Intel — tryb mapowania bufora** (łatka Mesy `src/zewnetrzne/mesa/latki/01-…`): Mesa wysyłała `GEM_SET_MMAP_MODE`
  w buforze próśb, więc docierał po mapowaniu i bufor dostawał domyślny tryb pamięci podręcznej; teraz wysyła go od razu
  (`vdrm_flush`). `scripts/zbuduj-mese.sh` nakłada łatki z `src/zewnetrzne/mesa/latki/`.
- **Okno strefy** (W3, S2 częściowo): do 6 buforów karty na okno (było 4 — piąty bufor wypychał jeden i każda klatka szła
  do ekranu od nowa); kompozytor strefy oddaje bufor przeglądarce dwie klatki po zastąpieniu (było: jedną), więc Mesa nie
  rysuje w buforze, który ekran K1 może jeszcze pokazywać. Klatka ekranu ma 128 deskryptorów.
- Logi końca pośrednika i mostu podają liczniki: czekania na miejsce w kanale, najwięcej w kolejce, płoty bez miejsca.

### Zmienione
- `gpu_lacze.c` podzielony: miejsca pamięci KVM, okno i konteksty filmów w `gpu_mapy.c` (bez zmian działania).
- Testy: `test_plot` (płoty: kolejność na osi, przeniesienie, koniec gościa, zawieszenie, więcej pytań niż miejsc),
  `test_posrednik_amd` (pusta lista buforów, druga lista, pół wpisu).

## [0.16.0] — 2026-12-05

**K1 w partycji przygotowanej dla niego i poprawki z audytu** (zgłoszenie właściciela „Nowy K” i „Raport — audyt całego
Kons OS” właściciela). Instalator widzi teraz partycję zrobioną w Windowsie dla K1 (np. „Nowy K”, 17 GB): w „Gdzie zainstalować K1?”
jest nowe miejsce **„W partycji przygotowanej dla K1”** — K1 zajmuje tę jedną partycję (po wpisaniu USUŃ), Windows i inne
partycje zostają. Dotąd K1 brał tylko miejsce nieprzydzielone, więc taka partycja była dla niego „częścią Windowsa”
i zostawał tylko „Cały dysk”. Z audytu poprawione wszystkie błędy krytyczne i wysokie, które dotyczą działającego K1
(skarbiec, ekran zabezpieczeń, zgoda USB, mikrofon, UEFI i instalacja obok Windowsa, strefy, Wi-Fi, CI) i część średnich;
reszta czeka w zgłoszeniu.

Opis w K1: Instalacja w partycji przygotowanej dla K1 (np. „Nowy K” z Windowsa) i poprawki bezpieczeństwa z audytu.

### Dodane
- **„W partycji przygotowanej dla K1”** (ADR 0081, korekta ADR 0076 pkt 1): trzecie miejsce w „Gdzie zainstalować K1?”.
  Pasuje partycja Windowsa (NTFS, FAT, exFAT) bez BitLockera, **nie pierwsza** z partycji Windowsa i **mniejsza od innej**
  (partycja z systemem nie pasuje nigdy), albo partycja danych Linuksa — razem z wolnym miejscem obok co najmniej 16 GB;
  okno proponuje najmniejszą taką. Potwierdzenie „Na pewno?” z wpisaniem USUŃ, czerwone „Wszystkie pliki z tej partycji
  znikną.”, przycisk „Usuń partycję i zainstaluj” (nigdy domyślny). Jedna reguła `k1_okno_partycja` dla okna, nadzorcy
  i programu zapisującego; okno zapisu obejmuje tylko tę partycję i wolne miejsce obok; z tablicy znika tylko jej wpis
  (`k1_gpt_usun_obcy` — zgodny z mapą co do sektora), pierwszy MiB dawnej partycji wyzerowany, K1-EFI i K1-DANE jak przy
  „Obok”. Podpowiedź przy za małym miejscu: „Zmniejsz wolumin (zostaw je nieprzydzielone)”.
- Testy: `test_gpt_obok` (dysk z „Nowym K” jak u właściciela: reguła, BitLocker, większe D:, okno, usunięcie wpisu, tablica
  z `sfdisk --verify`), `podglad_instalatora` (ekrany „partycja”, „partycja-potwierdz”), `test-obok.sh` faza 5
  „partycja” (Windows, EFI, MSR i odzyskiwanie bajt w bajt, K1-EFI w miejscu „Nowego K”, nazwa partycji nigdzie w logu).

### Naprawione (audyt)
- **Skarbiec — zmiana hasła mogła zamknąć dane na zawsze** (S1, krytyczny): nowa sól powstawała przed udanym Argon2id, a
  przy nieudanym zapisie nagłówka pamięć zostawała z nowym hasłem — następny zapis mógł połączyć nową sól ze starym
  kluczem. Teraz nowe owinięcie powstaje obok i wchodzi do magazynu dopiero całe; nieudany pierwszy zapis cofa pamięć do
  starego hasła (`naglowek.c`).
- **Skarbiec — kompaktowanie mogło pisać za końcem odcinka** (S2): głowa zaczynająca się nowym spisem ma mniej miejsca —
  `przenies` sprawdza miejsce jeszcze raz (`odcinki.c`). Do tego (S3–S6): VMM strefy nazywa tylko kawałki swojego dysku,
  nie małe obiekty właściciela (`strefy.c`); plików „do strefy” nie przybywa bez końca (`dostep.c`); naprawa wpisów przy
  starcie ma limit; Kosz po cofnięciu zegara nie daje czasu 0; skarbiec przyjmuje 32 klientów zamiast 16.
- **Ekran zabezpieczeń (Ctrl+Alt+Del)** (B1): strefa nie może już wejść w pełny ekran nad nim; przytrzymany przycisk,
  chwyt, zmiana rozmiaru i przeciąganie plików kończą się, gdy się pojawia; powtórzenia Delete i prawy Ctrl nie trafiają
  do okna.
- **Zgoda na urządzenie USB** (B3): „Pozwól” działa tylko na wciśnięcie i puszczenie na tym samym przycisku, nie w
  pierwszych 0,4 s okienka (urządzenie podpięte w chwili kliknięcia nie przejmie zgody); kliknięcie obok nie gubi pytania.
  Test `test-m5`.
- **Mikrofon** (B2): strefa nie może już włączyć nagrywania prośbą o sam poziom — tylko Ustawienia i program testowy;
  strefa słyszy wyłącznie przez swój przełącznik i wyciszenie sesji (`mikrofon.c`).
- **Awarie ekranu i Notatek** (B4, B5): zamknięcie strefy w trakcie zmiany rozmiaru jej okna kończyło ekran (SIGSEGV);
  notatka wyrzucona do Kosza przy otwartej innej mogła zakończyć Notatki (kursor poza tekstem). Do tego (B6): wyciek
  deskryptora przy schowku dla nieznanego okna, ikona pulpitu usunięta w trakcie przeciągania, dzielenie przez zero przy
  przewijaniu menu Start.
- **UEFI i instalacja obok Windowsa** (N1–N3): błąd odczytu `BootOrder` inny niż „brak zmiennej” nie czyści już kolejności
  startu (wpis Windowsa zostaje); wpis startowy z pełną ścieżką sprzętu (jak pisze go firmware) jest rozpoznawany; okno
  zapisu bierze mapę **tego** dysku po nazwie, a partycja, której jądro nie umie opisać, kończy zadanie odmową (zamiast
  ją pominąć).
- **Świeżość ogłoszenia i katalogu Sklepu** (N4): bez czasu serwera HTTPS ogłoszenie nie jest „świeże”, a podpis z
  przyszłości — też nie (zegar K1 mógł cofnąć ktoś w sieci).
- **Wiele urządzeń wejścia** (N5, Zephyrus): do 32 urządzeń (było 16 — G14 ma ich więcej); klawiatury i myszy dostają
  miejsce przed resztą.
- **Strefy — dysk i kolejki virtio** (V1, V2): gość z kolejką wyłączoną (`QUEUE_READY = 0`) nie może zakończyć VMM-a;
  status operacji dysku trafia zawsze do ostatniego bajtu do zapisu (nie w dane — ciche uszkodzenie dysku strefy).
- **Wi-Fi WPA2** (W1): podrobiona pierwsza ramka logowania nie podmienia już kluczy działającego połączenia (klucze
  tymczasowe, TPTK — jak w standardzie); zmiana klucza grupy i powtórzona trzecia ramka działają. Test `test_wpa`.
- **Mikrofon po przepełnieniu** (W2): nagrywanie startuje od razu po `EPIPE` (dotąd mogło zamilknąć).
- **Dekoder filmów** (W3): przyjmuje tylko bufor, którego nie da się skrócić (memfd z pieczęcią) albo dma-buf.
- **CI** (C1, C2): artefakt PR-a nie zawiera już niczego, co K1 przyjąłby jako aktualizację (paczka, ogłoszenia, katalog
  Sklepu — podpisane kluczem wydania); nieudane utworzenie wydania barwi budowę na czerwono; robot nie scala, gdy `main`
  zmienił się w trakcie jego testów, a tytuł z jego skryptu nie trafia do poleceń; zmiany w `strefy/`, `musl/`,
  `narzedzia/` uruchamiają CI.

### Porządki
- `docs/PLAN-0.20.0.txt`: pułapka przeprowadzki (M1) — zarchiwizowane repozytorium GitHuba nie uruchamia workflow i nie
  przyjmuje plików wydania, a harmonogram wyłącza się po 60 dniach; stare repozytorium zostaje niezarchiwizowane przez
  okno przejściowe, ogłoszenia wgrywa do niego nowe.
- Katalog Sklepu i ogłoszenie — jedna reguła świeżości (`k1_sklep.c` jak `k1_ogl_swieze`).
- `src/gui/pulpit.c` z powrotem w limicie 600 wierszy.
- Nie zrobione z audytu (średnie i niskie, bez wpływu na dzisiejsze laptopy) — w zgłoszeniu: łącznik i DNS (V3, V4),
  drobne błędy sieci, dźwięku i walidatora H.264 (W4), powtarzalność skryptów budowy (C3), błędy gładzika I2C (część N5).

## [0.15.7] — 2026-12-05

**Przeglądarka z szybką grafiką znów się otwiera** (zgłoszenie właściciela z IdeaPada i raport). W 0.15.5 okno przeglądarki
z włączoną „Szybką grafiką i filmami” zostawało na zawsze na „Uruchamiam… Przeglądarka”. To nie wykrywanie startu: Firefox
pierwszy raz naprawdę zapytał kartę (przez pośrednika grafiki), K1 odrzucił to pierwsze pytanie i nie dał żadnej
odpowiedzi — a Firefox czekał na nią bez końca. Teraz pytanie przechodzi, a gdyby K1 kiedyś coś odrzucił, program w strefie
dostaje odmowę i rysuje dalej (najwyżej procesorem), zamiast czekać.

Opis w K1: Przeglądarka z szybką grafiką znów się otwiera (poprawka 0.15.5).

### Naprawione
- **Pośrednik grafiki odrzucał prośby prawdziwej Mesy** (ADR 0080, korekta): Mesa 26.2.6 buduje prośby mostu na stosie
  i nie ustawia w nich pola `pad` (`QUERY`, `IOCTL`, `GEM_CREATE_EXT`, `BUSY` — `i915_virtio_ccmd.c`), a K1 żądał tam
  zera. Raport z IdeaPada: `prośba 208 (zasób 1) odrzucona: -3 po 0` — pierwsze zapytanie o kartę. `pad` próśb mostu nie
  jest już czytany (`K1_POSR_PAD`, `k1_posrednik.c`; jak w virglrendererze — nigdzie nie trafia do jądra); pola struktur
  jądra w prośbach sprawdzane jak dotąd. Program testowy strefy pisał prośby „jak Mesa”, ale zerował wszystko, a prawdziwa
  Mesa przed 0.15.5 nigdy nie dotarła do pośrednika — dlatego CI tego nie widziało.
- **Odmowa pośrednika była ciszą:** prośba odrzucona przez K1 dostaje teraz odmowę jak od jądra (i915 `EINVAL`, amdgpu
  `−EINVAL`) i swój numer w pamięci wspólnej, strumień idzie dalej (`posr_prosby`, `odmowa`, rodziny `odmowa_i915` i amdgpu).
  Mesa czeka na każdą prośbę z odpowiedzią — dotąd jedna odmowa zatrzymywała program strefy na zawsze. Log pośrednika
  podaje numer odrzuconego polecenia (liczby).
- Testy: `test_posrednik` — prośby z „śmieciami” tam, gdzie Mesa ich nie ustawia; `t_posrednik` i `test-strefa` (złośliwy
  gość) — odrzucona prośba dostaje `EINVAL` i swój numer.

## [0.15.6] — 2026-12-05

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Przeglądarka:** biblioteki z Debiana 13 — poprawki bezpieczeństwa (pakietów zmienionych: 2).

## [0.15.5] — 2026-12-05

**Szybka grafika naprawdę na karcie** (audyt właściciela „Raport Bug Hunting GPU Kons OS”; ADR 0080). Gra w przeglądarce
miała ok. 40 klatek na sekundę na każdym laptopie, a Zasoby pokazywały 0 % pracy karty: Firefox w strefie nie mógł otworzyć
karty i po cichu rysował procesorem. Teraz przeglądarka z włączoną „Szybką grafiką i filmami” rysuje kartą (IdeaPad,
Zephyrus), Zasoby mierzą kartę, której używają strefy, a na Radeonie okno strefy trafia na ekran bez kopiowania
procesorem. X230 (bez szybkiej grafiki) — bez zmian.

Opis w K1: Przeglądarka naprawdę rysuje kartą graficzną, Zasoby pokazują jej pracę, szybsze okna stref na Radeonie.

### Naprawione
- **Firefox w strefie nie mógł otworzyć karty** (audyt #1): jądro strefy nie ma udev, więc `devtmpfs` dawał węzłowi
  `/dev/dri/renderD128` właściciela root i prawa 0600 (`drivers/base/devtmpfs.c`; `drm_devnode()` podaje tylko nazwę).
  Firefox, Mesa w nim i nasz sterownik VA (użytkownik 1000) dostawały odmowę i przechodziły na procesor, nic nie mówiąc.
  Testy tego nie widziały — strefa próbna i kompozytor działają jako root. `gosc` przy szybkiej grafice daje teraz węzły
  render użytkownikowi sesji (`sesja_karta_dla_uzytkownika`, `src/strefa/gosc/sesja.c` — jak węzły dźwięku od 0.12.0);
  `card0` zostaje kompozytora. Test: tryb grafiki strefy próbnej otwiera węzeł jako użytkownik 1000 (`gosc/grafika.c`,
  `test-strefa.sh` — „po: otwarty”).
- **Zasoby → „Karta graficzna” mierzyły kartę ekranu, a nie kartę stref** (audyt #2): `karta_pomiar.c` mierzy teraz
  kartę szybkiej grafiki (`karta_grafiki` → `cardN` tego samego urządzenia PCI, `karta_nr_dla_render`); bez niej — kartę
  ekranu jak dotąd.

### Zmienione
- **Strefy rysują najpierw kartą ekranu** (korekta ADR 0079 pkt 2): z dwóch kart znanych rodzin `k1_karta_grafiki`
  wybiera tę, do której podłączony jest ekran (`k1_wezel_grafiki.ekranu`), potem jak dotąd mocniejszą. Na Zephyrusie
  strefy rysują Radeonem 680M zamiast RX 6700S: mniej mocy, ale bez kopiowania każdej ramki przez PCIe i z uśpioną kartą
  osobną (bateria). Przełącznik „tylko karta osobna” w BIOS-ie daje ekran i strefy Radeonowi osobnemu. Karta osobna dla
  gier przez PRIME — „Później”. Test: `test_karty` (Zephyrus z ekranem na 680M i z MUX, Intel + Radeon, ekran na nieznanej
  karcie).
- **Warstwa karty także na amdgpu** (audyt #4): okno strefy z buforem karty idzie na płaszczyznę ekranu bez kopii
  procesorem — dotąd tylko na i915. Sterowniki z warstwą to tabela `STEROWNIKI_WARSTWY` (`src/ekran/warstwa.c`); bufor,
  którego karta nie przyjmie, składa procesor jak dotąd, a odrzucone zatwierdzenie wyłącza warstwę na dobre.
- **Firefox z szybką grafiką ma wymuszone WebRender, Canvas 2D i WebGL na karcie** (audyt #6): strefa nie ma szyny PCI,
  więc lista blokad Firefoksa nie widziała karty; `user.js` (`gosc/przegladarka.c`) ustawia `gfx.webrender.all`,
  `gfx.canvas.accelerated`, `gfx.canvas.accelerated.force-enabled`, `webgl.force-enabled` (bez szybkiej grafiki — wyłączone).
- **Pośrednik grafiki kopiuje prośby jednym `memcpy`** (audyt #7, część): dotąd bajt po bajcie przez `volatile`; nadal
  każdy bajt okna czytany raz, sprawdzana jest tylko kopia.

### Porządki
- Testy QEMU: dwa komunikaty jądra z rzędu w środku linii K1 są usuwane razem (`WTRACENIE`, `testy/qemu/k1qemu.py`) —
  dotąd zostawał drugi i `test-pliki` odczytał położenie ikony jako „ns” (CI tego PR-a).
- Audyt #3 (`NO_CPU_ACCESS`) nie zachodzi — sprawdzone w Mesie 26.2.6 (bufory liniowe radeonsi są mapowalne); bez zmian.
- #5 (odświeżanie 120/144 Hz w strefie, kompozytor strefy bez czekania na płot karty), #6c (bufory kafelkowe w
  `linux-dmabuf`) i reszta #7 (test mostu amdgpu z prawdziwą Mesą) — „Później” w `docs/DO_ZROBIENIA.txt`, po pomiarze na
  sprzęcie (punkt 4, „Nowe w 0.15.5”).

## [0.15.0] — 2026-12-04

**Jednolity wygląd i rozmowy w Discordzie** (prośba właściciela z 2026-12-04; pierwsza wersja z 0.15–0.19 „Porządki
i usprawnienia”, ADR 0075 — bez planu, trzy poprawki). Napis „osobna maszyna” zniknął z okien i aplikacji — psuł
jednolitość wyglądu; że przeglądarka i aplikacje ze Sklepu działają w osobnych maszynach, mówią Ustawienia → Informacje
i dokumentacja. Rozmowy głosowe w Discordzie: port UDP strefy po błędzie wraca sam, a połączona karta Wi-Fi nie szuka już
sieci w tle co minutę. Okno Discorda nie pokazuje już własnego paska z przyciskami — przyciski okna ma tylko ramka K1.

Opis w K1: Bez napisu „osobna maszyna” w oknach, Discord bez drugiego paska, stabilniejsze rozmowy w Discordzie.

### Zmienione
- **Bez „osobna maszyna” w oknach i aplikacjach** (decyzja właściciela): pasek tytułu okna strefy — „<tytuł> · ● <sesja>”
  (strefa jednorazowa: „· zapomina”; bez sesji — Discord — kropka zaraz po tytule); wiersze menu Start „Strony
  internetowe” (Przeglądarka), „Czat i serwery” (Discord), „Aplikacje do zainstalowania” (Sklep); pusty Sklep — tytuł
  „Aplikacje do zainstalowania” i wiersz „Każda aplikacja ma dostęp tylko do tego, co pokazuje Sklep.”. Ta informacja
  zostaje w **Ustawieniach → Informacje** (nowy wiersz „Strefy: Przeglądarka i aplikacje ze Sklepu: osobne maszyny”)
  i w dokumentacji (WYGLAD, RYZYKA R50 i R80, SLOWNIK, ekran, aplikacje).
- **Ramka tylko od K1 dla okien z ramką Electrona** (prośba właściciela o Discorda bez własnych przycisków): kompozytor strefy
  podaje protokół `zxdg_decoration_manager_v1` (`src/strefa/kompozytor/dekoracje.c`, dwa wiersze `K1_INTERFEJSY`)
  i na każdą prośbę odpowiada „ramka po stronie serwera” — okno Electrona z ramką nie rysuje już szarego paska
  z minimalizuj, maksymalizuj, zamknij (sprawdzone na stanowisku z Electronem 37: prosi o tryb 2 i dostaje go). Firefox
  bez zmian.
- **Discord bez własnego paska z przyciskami** (decyzja właściciela B z 2026-12-04): od wersji 0.0.117 (grudzień 2025) Discord
  na Linuksie ma okno bez ramki i rysuje swój pasek (tytuł, skrzynka, pomoc, minimalizuj, maksymalizuj, zamknij) w treści
  strony, bez wyłącznika w ustawieniach. Teraz K1 go chowa: kompozytor strefy daje głównemu oknu Discorda wysokość ekranu
  strefy + 32 px i stawia je 32 px nad górną krawędzią — paska nie widać i nie da się go kliknąć, reszta okna jest tam,
  gdzie była; w pełnym ekranie (film, udostępniony ekran) okno jest zwykłe. Wysokość paska to nowa kolumna wiersza
  aplikacji (`K1_APL_STREFY`, `src/strefa/gosc/aplikacja.h`; gosc → `K1_UKRYJ_PASEK` → `kompozytor/xdg.c`), Discord nie
  podaje jej nigdzie — 32 px to wysokość przy domyślnej gęstości interfejsu; jeśli na zrzucie właściciela zostaje pasek albo
  brakuje kawałka okna, zmienia się jedną liczbę. Skrzynka i pomoc Discorda znikają razem z paskiem (zgoda właściciela).
  Sprawdzone na stanowisku (Electron bez ramki z paskiem 32 px, `testy/stanowisko/pasek.py`: okno 1024 × 732 na ekranie
  700, u góry strona, kliknięcie w pole trafia).
- **Karta Wi-Fi nie szuka sieci w tle, gdy jest połączona** (`src/nadzorca/wifi.c`): szukanie zjeżdża na chwilę z kanału
  sieci — rozmowa mogła tracić dźwięk co minutę. Połączona karta szuka tylko na prośbę Ustawień → Sieć; kreski sygnału
  na pasku są z ostatniego szukania.

### Naprawione
- **Rozmowy Discorda „Rozłączono”** (zgłoszenie właściciela): przekaźnik w strefie po jednym końcu portu UDP (zła ramka, RST)
  odmawiał każdemu datagramowi aż do zamknięcia Discorda — rozmowa rozłączała się i nie wracała. Teraz łączy się znowu po
  1 s (przerwa rośnie do 30 s, gdy port kończy się zaraz po połączeniu), a w przerwie datagramy giną jak w zatłoczonej
  sieci (`src/strefa/przekaznik/udp.c`). Przyczyny pierwszego rozłączenia nie odtworzyłem — Discord nie działa
  w środowisku testów (jego serwery są poza siecią środowiska); jeśli rozmowa dalej się rozłącza, raport ma teraz więcej:
  VMM co minutę rozmowy wypisuje liczniki (z liczbą połączeń portu), a zła ramka — swój typ i długość (bez adresów).

### Porządki
- Przekaźnik: usunięty stan „odmowa na zawsze” portu UDP (jedna reguła powrotu zamiast dwóch dróg końca).
- `docs/DO_ZROBIENIA.txt`: punkt 1 i lista testów „Nowe w 0.15.0”; opis rozmów w `raptor-bridge.md` (punkt 6), Wi-Fi
  w `siec.md`, kompozytor w `strefa.md`.

## [0.14.8] — 2026-12-04

**Uniwersalizm** (plan 0.14.8, prośba właściciela z 2026-11-29: „nauczymy K1 bycie dyskretnym”). K1 instaluje się **obok
Windowsa** w wolnym miejscu dysku i nie rusza Windowsa — pilnuje tego jądro. Działa na laptopach z **procesorem i kartą
AMD** (nowy laptop testowy właściciela — ASUS ROG Zephyrus G14): obraz przez Radeona, przy dwóch kartach pulpit na tej z ekranem, a przeglądarka na
mocniejszej, z **szybką grafiką**. Do tego gładziki I2C (prawie każdy laptop od ok. 2016 r., z rozpoznawaniem dłoni),
klawisze ASUS ROG i więcej kart Wi-Fi. Mapa dysków w Instalatorze i wpis „Kons K1” w menu startowym komputera przyszły
już z 0.14.4 (krok 1). ADR 0076, 0077, 0078, 0079. Przed instalacją K1 obok Windowsa: kopia ważnych plików i klucz
odzyskiwania BitLockera (DO_ZROBIENIA, punkt 4).

Opis w K1: Instalacja obok Windowsa, karty i procesory AMD z szybką grafiką, gładziki I2C i więcej kart Wi-Fi.

### Dodane
- **Instalacja obok innego systemu** (krok 2, ADR 0076; decyzje właściciela D1 „A”, D3 „A”, D4 „A”): na dysku z Windowsem albo
  Linuksem Instalator pyta „Gdzie zainstalować K1?” — „Obok innych systemów” (całe największe wolne miejsce, najmniej
  16 GB; za mało — opcja szara z podpowiedzią „Zarządzanie dyskami → Zmniejsz wolumin”) albo „Cały dysk”. Ekran „K1 obok
  innych systemów”: co się stanie, ostrzeżenie o kluczu BitLockera, przełącznik „Uruchamiaj K1 domyślnie” (wyłączony —
  komputer startuje jak dotąd, K1 z menu startowego). Na dysku z K1 obok Windowsa: „Od nowa w miejscu K1” i „Usuń K1
  z tego dysku” (tablica partycji wraca bajt w bajt, wpis „Kons K1” znika).
  - **Okno zapisu pilnowane przez jądro:** program zapisujący dostaje urządzenie device-mapper `k1-okno` (cel `linear`
    nad tablicą partycji bez sektora 0 i nad wybranym miejscem, `error` wszędzie indziej) — zapis do cudzej partycji kończy
    się błędem jądra; tablica czytana i pisana z `O_DIRECT`; zmieniane tylko wpisy K1, kopia tablicy przed główną.
  - Dwa dyski z K1: skarbiec bierze dane z dysku, z którego K1 wystartował.
- **Karty graficzne i procesory AMD** (krok 3, ADR 0077; decyzja właściciela D5 „A”): amdgpu z plikami od producenta dla
  Radeonów zintegrowanych (Carrizo, 2015 — Ryzen AI 300 / Strix Halo) i laptopowych (do RX 7700S) — 361 plików, 57 MiB;
  mikrokod AMD w jądrze, `amd_pstate`. **Karta ekranu** przy dwóch kartach — ta z ekranem laptopa (`k1_karta_ekranu`).
  **Usypianie urządzeń** (`PM=y`, bez usypiania komputera) — nieużywany Radeon śpi (z kodekiem HDMI AMD). Usługa dźwięku
  bierze kartę z kodekiem analogowym, nie HDMI karty graficznej (`k1_karta_dzwieku`). Zasoby → „Karta graficzna” na AMD:
  obciążenie i taktowanie.
- **Gładziki I2C, klawisze ASUS, Wi-Fi** (krok 4, ADR 0078): `I2C_HID`, `HID_MULTITOUCH`, kontrolery DesignWare przez
  Intel LPSS (od Skylake) i AMD; dłoń rozpoznana przez gładzik (`MT_TOOL_PALM`) nie rusza wskaźnikiem, nie przewija i nie
  klika (`tp_dlonie`); `HID_ASUS` — klawisze Fn ROG, wyciszenie mikrofonu; Wi-Fi MediaTek MT7922 / MT7902 / MT7925, Intel
  BE200, BE201, AX211 w Meteor Lake (`IWLMLD`), Realtek 8852AE / 8852CE / 8851BE / 8852BE-VT / 8922AE — 18 plików, 21 MiB.
- **Szybka grafika na kartach AMD** (krok 5, ADR 0079 — korekta ADR 0049 „tylko i915”): pośrednik grafiki zna dwie
  **rodziny kart** (tabela `K1_RODZINY_KART`; `struct rodzina` w pośredniku — i915 i amdgpu). Dla amdgpu native context
  jak w virglrendererze (wzór, nie biblioteka; mniej poleceń — 7, każde pole po polu: `src/wspolne/k1_posr_amd.c`), każdy
  proces strefy z kartą ma własny plik karty i własną przestrzeń adresów (fd 5–12), płot zgłoszenia przez `SYNCOBJ_OUT`.
  Nadzorca daje przeglądarce kartę **mocniejszą** (`k1_karta_grafiki`: rodzina, pamięć karty, numer). VMM: capset
  amdgpu (`context_type` 2, `address32_hi` od pośrednika — nowy komunikat `POSR_AMD` 262). Mesa strefy z radeonsi
  (`-Damdgpu-virtio=true`, ACO bez LLVM, libdrm_amdgpu 2.4.134 statycznie; 33 → 40 MiB); obraz bazowy + `libelf1t64`
  (obrazy stref w miejscu A/B 135 → 137 MiB).

### Zmienione
- `POSR_UMIE` b = rodzina karty (i915 1, amdgpu 2); powód `K1_POSR_NIE_PLIKI` (pośrednik amdgpu bez plików kontekstów).
- Pamięć: jądro z amdgpu i plikami kart większe o ok. 90 MiB (`k1.efi` 23,2 → ok. 38 MB, ISO 32 → ok. 47 MB; miejsce A/B
  768 MiB — zapas duży).
- README: tabela etapów, „Co już jest”, Zephyrus („SVM Mode”), instalacja obok Windowsa; AGENTS.md i skill kons-dev:
  Zephyrus, mapa kodu.

### Bezpieczeństwo
- Nowe ryzyka: R124 (K1 pisze na dysku z cudzym systemem — okno zapisu w jądrze i w kodzie), R125 (amdgpu i pliki kart),
  R126 („W+X mappings” na nowszych Intelach z Enhanced IBRS — błąd Linuksa, decyzja właściciela: na razie bez łatki;
  DO_ZROBIENIA, „Później → Jądro”), R127 (gładziki I2C i karty Wi-Fi — więcej sterowników czyta dane z zewnątrz),
  R128 (polecenia strefy w sterowniku amdgpu: zawieszenie może zresetować całą kartę — winny kontekst kończy szybką
  grafikę strefy).

### Testy
- Na hoście: `test_gpt_obok`, `fuzz_gpt`, `test_efi_wpis`, `test_inst_prawa`, `test_karty` (karta ekranu, dźwięku,
  grafiki), `test_karta_pomiar` (takt AMD), `test_touchpad` (dłonie), `test_urz_wejscia`, `test_posrednik_amd` +
  `fuzz_posrednik_amd` (nowe), `test_posrednik` (rodzina w `POSR_UMIE`, `POSR_AMD`), `test_gpu_most` (capset amdgpu).
- W systemie: `t_okno` (zapis poza oknem → EIO od jądra), `t_posrednik` (rodzina i915 w odpowiedzi).
- QEMU: `test-obok.sh` (nowy: instalacja obok udawanego Windowsa z BitLockerem — sektor 0 i partycje bajt w bajt, wpis,
  dwa dyski, „Usuń K1”), `test-m5f`, `test-m6`, `test-wifi`, `test-m5`, `test-dzwiek`, `test-posrednik` (i915, bez zmian),
  `test-wzorce` (nowe ekrany Instalatora — przyjęte przez właściciela). QEMU nie udaje kart AMD, gładzików I2C ani tych kart
  Wi-Fi — Zephyrusa sprawdza właściciel (DO_ZROBIENIA, punkt 4, „Nowe w 0.14.8”).

### Porządki
- Przegląd „Tymczasowe”: w kodzie żadnego rozwiązania tymczasowego (DO_ZROBIENIA, punkt 6). Plan 0.14.8 zamknięty →
  `docs/archiwum/PLAN-0.14.8.txt`; jego „Później” (obie karty w Zasobach, HDMI, CS35L41, ath11k/ath12k, filmy kartą AMD…)
  w DO_ZROBIENIA.

## [0.14.6] — 2026-12-03

**Bez czekania 20 minut** (decyzja właściciela z 2026-12-03: „zniesie wymóg czekania 20 min na aplikacje ze sklepu, bo to
idiotyczne, i doda przycisk »Zainstaluj teraz«… bo to wtedy decyzja świadoma użytkownika”). Aplikacje ze Sklepu instalują
się i aktualizują od razu. Nowa wersja K1 dalej czeka 20 minut, zanim K1 sam ją zaproponuje — ale w Ustawieniach →
Aktualizacje da się ją zainstalować od razu przyciskiem „Zainstaluj teraz”. ADR 0074.

Opis w K1: Aplikacje ze Sklepu instalują się od razu. Nową wersję K1 możesz zainstalować od razu w Ustawieniach.

### Zmienione
- Sklep: obraz aplikacji z przyjętego katalogu (podpis, świeżość, zgodny obraz bazowy — bez zmian) jest **od razu** do
  instalacji; nowy obraz zainstalowanej aplikacji od razu pobiera się w tle. Znika „Gotowa za N min” i ponowne sprawdzanie
  katalogu po 20 minutach (`k1_sklep_zwloka`, stan `CZEKA` — numer 1 w `SKLEP_STAN` odrzucany).
- Ustawienia → Aktualizacje: gdy pobrana wersja K1 jest w zwłoce — przycisk **„Zainstaluj teraz”** i zdanie, że instaluje od
  razu i uruchamia komputer ponownie (`K1_AKT_P_ZAINSTALUJ_TERAZ`, tylko z Ustawień; program zapisujący z
  `K1_INST_SIEC_TERAZ` przyjmuje wersję jeszcze niepotwierdzoną — skrót paczki, podpisy i próba A/B jak przy
  „Zainstaluj”). Okienko na pulpicie — dalej dopiero po zwłoce.

### Bezpieczeństwo
- Mniej zwłoki przy przejętym wydaniu: RYZYKA R123 (aplikacja zostaje w swojej strefie; wersję K1 w zwłoce instaluje tylko
  kliknięcie użytkownika).

### Testy
- `test_siec_instalatora`: „Zainstaluj teraz” w zwłoce zapisuje; NEGATYWNE: zmieniona paczka odrzucona także bez zwłoki,
  bez pobranej wersji nic. `test_komunikat`, `test_komunikat_strefy`: flaga tylko z `ZAINSTALUJ`, stan 1 Sklepu odrzucany.
- `test-sklep.sh`: obraz gotowy od razu po przyjęciu katalogu (serwer nie przesuwa już `Date`); `test-aktualizacja-siec.sh`:
  przebieg 4 — wersja w zwłoce, Ustawienia → „Zainstaluj teraz”, miejsce B, okienka na pulpicie nie ma.

## [0.14.5] — 2026-12-03

**Poprawka Discorda — część 1** (zgłoszenia właściciela z 2026-12-03: „wciąż nie ma swej prawdziwej ikony”, „otwiera się tak jak
przeglądarka, osobno”, „Program w strefie uległ awarii”). Discord ma prawdziwe logo i zachowuje się na pasku jak aplikacja
K1. Awarii jeszcze nie naprawia: z raportów właściciela wiadomo, że pada mały program startowy Discorda, zanim w ogóle uruchomi
właściwego Discorda (kod 139 — błąd dostępu do pamięci, po kilkunastu sekundach, z siecią i bez). Na stanowisku (bez
maszyny wirtualnej) ten sam program nie pada — także przy zmianie rozmiaru okna w trakcie startu. Od tej wersji raport mówi,
**który** program w strefie padł i jakim sygnałem.

Opis w K1: Discord ma swoje logo i jedną ikonę na pasku. Raport mówi, który program w strefie padł.

Numer 0.14.5 zajęła ta poprawka; plan „Uniwersalizm” przeniesiony na 0.14.8 (docs/PLAN-0.14.8.txt; prośba właściciela z
2026-12-03), numery 0.14.6 i 0.14.7 zostają na dalsze poprawki.

### Zmienione
- Pasek: aplikacja ze Sklepu (Discord) ma **jedną ikonę** — jej okno to kropka albo kreska akcentu pod ikoną, jak przy
  aplikacjach K1 (nikt nie otwiera dwóch Discordów naraz). Bez osobnej ikony okna po kresce i bez kropki koloru sesji, też
  w Alt+Tab. Kliknięcie otwiera, pokazuje albo minimalizuje okno; „Zamknij okno” w menu paska (`jedno_okno` w gui).
- Ikony aplikacji ze Sklepu są **kolorowe wszędzie** (szkic A, wybór właściciela): biały znak na kole w kolorze aplikacji — w Sklepie
  (zamiast kwadratu), menu Start, na pasku, pulpicie, w Alt+Tab i w Ustawieniach → Aplikacje (`k1_ikona_w_kole`,
  `ikona_pozycji`).
- Znak Discorda 1:1 z oficjalnego logo (trzy wielokąty: obrys i oczy).

### Dodane
- Strefy: jądro gościa z `print-fatal-signals=1`; VMM zapisuje nazwę pliku programu, który zakończył się sygnałem (np.
  SIGSEGV), i numer sygnału — `K1-STREFA: gość: jądro gościa zgłasza: program <plik> zakończony sygnałem <N>` (czyste
  `src/strefa/sygnal.c`, tylko litery, cyfry i `._+-`, najwyżej 4 razy na maszynę; test `test_sygnal`). Niezmiennik 8:
  słowa gościa dalej nie trafiają do logu.
- Stanowisko: `K1_EKRAN_POTEM=SZERxWYS@S` — zmiana rozmiaru ekranu sesji w trakcie (jak maksymalizacja okna zaraz po starcie).
- `test-sklep.sh`: pasek ma jeden element aplikacji, wybrany, gdy jej okno jest otwarte.

## [0.14.4] — 2026-12-03

**Poprawka Sklepu** (zgłoszenie właściciela z 2026-12-03: „nie ma przycisku zainstaluj… ucięty napis… nieintuicyjne”). Aplikacje
ze Sklepu nie zależą już od tego, czy na komputerze jest najnowsze wydanie K1, a okno Sklepu jest uporządkowane według szkicu A, wybranego przez
właściciela. Wydanie niesie też krok 1 planu 0.14.8: mapę dysków w Instalatorze, wpis „Kons K1” w menu startowym komputera
i spis sprzętu w raporcie (ADR 0072).

Opis w K1: Sklep działa z każdą wersją K1 i ma zawsze widoczny przycisk. Instalator pokazuje, co jest na dyskach.

Uwaga: K1 do 0.14.3 zobaczy w Sklepie jeszcze raz „Potrzebna nowsza wersja K1”. Po tej jednej aktualizacji to znika.

### Naprawione
- Sklep: „Potrzebna nowsza wersja K1” zamiast „Zainstaluj” na każdym K1 poza najnowszym. Katalog Sklepu porównywał skrót
  obrazu bazowego, który zmienia się przy każdym wydaniu (a robot wydaje co dzień). Teraz porównuje **zgodność bazy**:
  wydanie Debiana i nazwy pakietów obrazu bazowego (`scripts/zgodnosc-bazy.py`, `/rdzen/strefy/baza.zgodnosc`; format
  katalogu bez zmian). Wydania robota jej nie zmieniają (ADR 0073, korekta ADR 0066 T6).
- Sklep: opis aplikacji był ucięty do jednego wiersza. Teraz jest cały, zawijany.

### Zmienione
- Okno Sklepu (szkic A „dwa panele”): przycisk zawsze w tym samym miejscu pod nazwą. „Zainstaluj” jest wyszarzony, gdy
  trzeba poczekać, a pod nim jest napisane dlaczego. Pod przyciskiem jest też, ile się pobierze („Teraz 3 MB, przy
  pierwszym otwarciu ok. 100 MB”) i gdzie jest zainstalowana aplikacja. Pod kafelkiem jest stan („Do pobrania”,
  „Zainstalowana”…), a nie rozmiar. Wiersz strefy ma nową kolumnę: ile MB aplikacja pobiera sama przy pierwszym otwarciu.
- Instalator (krok 1 planu 0.14.8, ADR 0072): pokazuje mapę każdego dysku (pasek i legenda: Windows, wolne miejsce,
  BitLocker) i „co zniknie”. Po instalacji K1 dopisuje się do menu startowego komputera jako „Kons K1”. Raport na pendrive
  ma dział „Sprzęt” (model, procesor, karty, urządzenia; bez numerów seryjnych).
- Testy w QEMU klikają tylko przycisk, który nie jest wyszarzony (`k1qemu.py`).
- Numery ADR przewidziane w planach 0.14.8–0.18.0 przesunięte o jeden (nowy ADR 0073).

## [0.14.3] — 2026-12-03

**Poprawka** szybkiej grafiki w sesjach. Sesja przeglądarki albo Discord otwarte tuż po zamknięciu mogły ruszyć bez szybkiej
grafiki i filmów kartą: pośrednik grafiki poprzedniego uruchomienia jeszcze się kończył, a nadzorca odmawiał nowego.

Opis w K1: Poprawka: sesja przeglądarki albo Discord otwarte zaraz po zamknięciu mają znowu szybką grafikę i filmy kartą.

### Naprawione
- Nadzorca kończy i zbiera od razu (najwyżej 2 s) pośrednika grafiki poprzedniego uruchomienia strefy, gdy jej VMM już nie
  działa — zamiast odmawiać nowego (`posrednik.c`). Znalezione w CI PR-a #289 (`test-strefa`, tryb 24: gość bez zbioru
  możliwości filmów, „cap sets: 0”).

## [0.14.2] — 2026-12-03

**Porządki przed dużymi planami** (prośba właściciela z 2026-12-03: audyt długu technicznego przed 0.14.8 i dalej). Wydanie
niesie też cały temat „Aplikacje” (wpis 0.14.0 niżej) — 0.14.0 nie miała osobnego wydania, a numer 0.14.1 pominęliśmy.
Dla użytkownika nic się nie zmienia w wyglądzie: system ma mniej martwego kodu, a dokumenty mówią, jaki K1 jest dziś.

Opis w K1: Porządki w środku systemu: mniej starego kodu, pewniejsza budowa i testy — bez zmian w wyglądzie. Razem
z nimi przychodzi Sklep z Discordem (opis niżej).

### Naprawione
- Budowa: źródła Mesy 26.2.6 z archiwum Ubuntu — ten sam plik (ta sama suma SHA-256), którego Debian już nie trzyma; CI
  działało dotąd tylko dzięki pamięci podręcznej (#285).
- Test w systemie: przy błędzie „tylko przekazane deskryptory” opis mówi, co jest źle — liczony przed sprawdzeniem (#182).
- Obraz bez nadzorcy nie czeka już w nieskończoność (tryb z pierwszych etapów): to uszkodzony obraz, więc ekran awarii
  i ponowne uruchomienie, jak przy każdym innym braku w obrazie (zasada „zamknięte przy błędzie”).

### Porządki
- Martwy kod: dziewięć funkcji, których nikt nie wołał (karta dźwiękowa, nagrywanie, bufory okien stref, łącznik, odbiór
  plików w strefie, kompozytor strefy, odczyt nl80211), i nieużywane stałe — usunięte.
- Komentarze w kodzie, skryptach i testach bez historii („do 0.x”, „M3:”, „etap M4”): mówią, dlaczego jest tak, jak jest;
  nazwy sprawdzeń testów w systemie bez przedrostków etapów.
- Słownik (docs/SLOWNIK.md) i skill bez historii wersji (ADR 0067 obejmuje teraz też je); poprawione definicje, które
  zostały w tyle (format skarbca, przeciąganie, formaty dekodera, „Zablokuj”), scalone powtórzenie „pamięć na start”,
  usunięte „przejście na format 2”.
- docs/DO_ZROBIENIA.txt: zamknięte zgłoszenia i zrobione punkty „Później” usunięte, sprzeczne zapisy kolejności wersji
  scalone w jeden; opis init (docs/komponenty/init.md) bez historii.
- Przegląd rozwiązań tymczasowych: w kodzie nie ma żadnego.

## [0.14.0] — 2026-12-02 (bez osobnego wydania — wyszła w 0.14.2)

**Aplikacje** (wersja 0.14, ADR 0064; plan `docs/archiwum/PLAN-0.14.0.txt`). W menu Start jest **Sklep** — jedyna droga,
którą do K1 trafia obca aplikacja (bez pendrive'a, bez plików). Każda aplikacja ze Sklepu działa we własnej strefie
(osobnej mikro-maszynie) w ramce K1 i dostaje tylko to, co zapisano przy niej w K1 — Sklep pokazuje to przed
instalacją. Pierwsza aplikacja to **Discord**: logowanie zostaje po zamknięciu, pliki do i z Discorda idą jak
w przeglądarce, a **rozmowy głosowe** działają z mikrofonem K1 (znak „mikrofon włączony”, kliknięcie wycisza). Discorda
nie rozpowszechniamy: jego strefa pobiera go od twórców przy pierwszym uruchomieniu i potem każdą nową wersję. Nowe
wersje aplikacji K1 pobiera w tle, razem z aktualizacjami K1; zły nowy obraz nie psuje aplikacji — wraca stary.

Opis w K1: Sklep w menu Start: aplikacje we własnych maszynach, każda tylko z dostępem, który pokazuje Sklep. Pierwsza
to Discord, z rozmowami głosowymi przez mikrofon K1. Nowe wersje aplikacji K1 pobiera sam, razem z aktualizacjami.

### Dodane
- **Obraz bazowy i wiersz aplikacji** (krok 1a, PR #275, ADR 0066): każda strefa składa się ze wspólnego obrazu bazowego
  (biblioteki, nasze programy) i małej warstwy aplikacji (overlayfs w strefie); przeglądarka jest pierwszą warstwą. Zgody
  w wierszu strefy w kodzie K1 (internet, hosty wydań, głośniki, mikrofon; od kroku 4 rozmowy) — sprawdza je nadzorca
  i drugi raz VMM; obrazy stref czytane z pominięciem pamięci podręcznej K1 (bez podwójnej pamięci).
- **Obraz aplikacji w skarbcu** (krok 1b, PR #276): warstwa aplikacji ze Sklepu leży zaszyfrowana na K1-DANE, VMM
  sprawdza każdy jej blok drzewem skrótów (jak dm-verity) — zły blok kończy strefę, nadzorca usuwa obraz.
- **Sklep** (krok 2a, PR #277; D1 właściciela: A, D2: B, D3: A): podpisany katalog Sklepu w każdym wydaniu (zwłoka 20 minut jak
  wydania), okno „Sklep” z kafelkami, „Zainstaluj” → postęp → menu Start i dolny pasek, „Usuń” z pytaniem o dane;
  Ustawienia → Miejsce — część „Aplikacje”. Komunikaty K1 w wersji 2 (typ 16 bitów, PR #278).
- **Aktualizacje aplikacji** (krok 2b, PR #286): nowy obraz pobierany w tle do drugiego miejsca; pierwszy start z nim —
  dobry zostaje, zły albo awaria → powrót do starego bez okienka. Ustawienia → Aplikacje → „Ze Sklepu”: karta aplikacji
  (miejsce, dostęp, „Pamięta | Zapomina”, szybka grafika, „Usuń…”). Robot odświeża tabele pakietów aplikacji (błąd → Issue).
- **Discord** (krok 3, PR #287, ADR 0070; D4 właściciela: logo Discorda, pamięć na start 768 MiB): warstwa z bibliotekami
  Electrona, program startowy w strefie pobiera paczkę od producenta (wersja z adresu, własny czytnik tar.gz na Wuffs,
  pierwszy start bez sieci — „Discord potrzebuje internetu…”), Discord instaluje i aktualizuje się sam; HTTP CONNECT
  w przekaźniku strefy (instalator Discorda nie zna SOCKS5).
- **Rozmowy głosowe** (krok 4, PR #288, ADR 0071; D5 właściciela: mikrofon Discorda włączony po instalacji): zgoda „rozmowy”;
  strefa z nią ma kartę `k1udp`, przez którą przekaźnik przepuszcza tylko UDP (resztę kończy „nieosiągalny”); port UDP
  VMM-a z przepływami i limitami, gniazdo UDP od nadzorcy połączone z adresem (reguła D3); przełącznik „Mikrofon” na
  karcie aplikacji w Ustawieniach.
- Testy: `test-sklep` (instalacja, usuwanie, zły obraz, aktualizacja w tle, Ustawienia → Aplikacje), `test-discord` (poza
  kompletem — decyzja właściciela z 2026-12-02), faza UDP w `test-most`; na hoście `test_drzewo`, `test_sklep`, `test_rozpakuj`,
  `test_przekaznik_http`, `test_udp_strefy`, `test_pakiety` i ich fuzzery.

### Zmienione
- Jądro strefy: overlayfs (krok 1a), TUN (krok 4). Rozmowy na stronach w przeglądarce (Meet, Teams) — jeszcze nie: UDP ma
  tylko Discord (decyzja właściciela na później).
- RYZYKA: nowe R117 (obraz aplikacji z sieci), R118 (katalog Sklepu), R119 (Discord pobierany od producenta), R120 (UDP
  w Raptor Bridge).

### Naprawione
- Budowa wydania robota 0.13.6 na nowym runnerze (spis pakietów apt z pamięci podręcznej, PR #284).
- Program testowy mikrofonu trzyma kanał i ponawia prośbę o ton testowy (#272, krok 1a).

### Porządki
- `vsock.c`: port plików i port UDP to jedna funkcja nad tabelą portów (było: dwie kopie tego samego kodu).
- Słowa zgód („internetu, głośników…”) w jednym miejscu (`k1_zgody_slowa`) — dla Sklepu i Ustawień.
- Test mostu uruchamia przekaźnik wspólnym `sesja_uruchom`; `main()` przekaźnika podzielony (limit 80 wierszy).
- Rozwiązania tymczasowe tej wersji (kafelek „Wkrótce”, powierzchnia paska tylko na strefy z wydania) usunięte w jej
  krokach; przegląd: w kodzie nie ma żadnego rozwiązania tymczasowego.

## [0.13.6] — 2026-12-01

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Jądro Linux 7.3.7** — poprawki bezpieczeństwa i błędów (było 7.3.6).

## [0.13.5] — 2026-11-28

**Mikrofon** (krok tematów 0.12 Dźwięk i „Laptop”; prośba właściciela z 2026-11-28). Laptop ma mikrofon — wbudowany albo
w słuchawkach — i słyszy go tylko to, czemu użytkownik pozwoli: Ustawienia (próba „Powiedz coś” z paskiem poziomu) i sesja
przeglądarki z włączonym przełącznikiem „Mikrofon” (domyślnie wyłączony wszędzie). Gdy cokolwiek słucha, K1 rysuje
**znak „mikrofon włączony”** — terakotową pigułkę na górnym pasku i na pasku okna sesji; strona nie może go ukryć,
kliknięcie wycisza. Przy ekranie zabezpieczeń (Ctrl+Alt+Del) mikrofon milczy. Rozmowy na stronach (Meet, Teams) jeszcze
nie działają — potrzebują połączeń, które przeglądarka dostanie w 0.14; strona może już nagrywać (dyktowanie, test
mikrofonu). Przy okazji: gładzik wbudowany starszych MacBooków (mniej więcej 2008–2015) i Magic Trackpad na kablu działają
jak touchpad, a ikona ładowania pokazuje się także na laptopach, które ładowania nie zgłaszają (Lenovo Y700).

Opis w K1: Mikrofon: wbudowany albo w słuchawkach. Słyszą go tylko Ustawienia (Dźwięk, „Powiedz coś”) i sesja
przeglądarki z włączonym przełącznikiem „Mikrofon”. Gdy coś słucha, na pasku jest znak mikrofonu; kliknięcie go wycisza.
Działają też gładziki starszych MacBooków, a ikona ładowania baterii jest na większej liczbie laptopów.

### Dodane
- **Mikrofon w K1** (krok 1, PR #270, ADR 0065): nagrywa ta sama usługa dźwięku (jeden właściciel karty), tylko gdy ktoś
  słucha; Ustawienia → Dźwięk → Głośność: część „Mikrofon” — źródło (wbudowany / w słuchawkach, przełącza się samo),
  wyciszenie, poziom, „Powiedz coś” (D3 właściciela: A); znak „mikrofon włączony” na górnym pasku z okienkiem „Mikrofon” (kto
  słucha, „Wycisz mikrofon”; D2 właściciela: A), klawisz laptopa „wyłącz mikrofon”; K1 pamięta poziom i wyciszenie.
- **Mikrofon w przeglądarce** (krok 2, PR #271): Ustawienia → Przeglądarka — przełącznik „Mikrofon” przy każdej sesji
  (D1 właściciela: A); karta dźwiękowa strefy ma wejście tylko w sesji z przełącznikiem (bez niego gość nie wie o mikrofonie);
  znak mikrofonu na pasku okna sesji — kliknięcie wycisza mikrofon tej jednej sesji.
- **Gładziki Apple** (krok 3, PR #273): sterowniki jądra `bcm5974` (gładzik wbudowany starszych MacBooków) i
  `hid-magicmouse` (Magic Trackpad na kablu); K1 rozpoznaje je jak każdy touchpad (po cechach, nie po modelu).
- **Ładowanie, którego laptop nie zgłasza** (krok 3): gdy jądro mówi „nieznany” albo „nie ładuje”, a zasilacz jest
  podłączony i ładunek rośnie — K1 pokazuje ładowanie; zasilacz odłączony — na baterii; szum ±1 % nie rusza ikony,
  tryb oszczędzania baterii Lenovo zostaje „nie ładuje”.
- Testy: `test_mikrofon`, `fuzz_mikrofon`, `test_virtio_dzwiek` / `fuzz_virtio_dzwiek` z wejściem, `t_mikrofon` (kto
  nie może słuchać — testy negatywne), `test-dzwiek.sh` z drugim kodekiem QEMU z wejściem i tonem testowym, strefą próbną
  z mikrofonem i bez; reguła ładowania w `test_bateria`, gładzik MacBooka w `test_touchpad`, w `test-m5.sh` bateria ACPI
  z rosnącym ładunkiem; wzorce Ustawień → Dźwięk i → Przeglądarka (przyjęte po „OK” właściciela).

### Zmienione
- Komunikaty dźwięku: `DZWIEK_KOREKTOR` i `DZWIEK_SCENA` chodzą w obie strony kanału klienta, zwolnione numery to
  `DZWIEK_MIKROFON` i `DZWIEK_NAGRANO` (bez szerszego typu — ADR 0065, T3).
- RYZYKA: nowe — mikrofon jako podsłuch i strona w sesji z przełącznikiem; R18 — sterowniki gładzików Apple w jądrze.
- Plan 0.14.0: mikrofon jest już w 0.13.5; krok 4 (Discord z głosem) idzie tą samą drogą.

### Naprawione
- Test dźwięku: ton testowy przepadał, gdy usługa dźwięku w trakcie testu ruszała od nowa — program testowy daje go teraz
  każdemu nowemu procesowi usługi (znalezione w CI); dwa inne błędy stref z CI bez wyjaśnienia — #272.

### Porządki
- `src/dzwiek/main.c` podzielony przed rozbudową (`klienci.c`); przegląd „Tymczasowe”: w kodzie nie ma żadnego rozwiązania
  tymczasowego; pliki zmienione w wersji pod limitem 600 wierszy (najdłuższy `src/nadzorca/uslugi.c`, 596 — przed
  następną rozbudową do podziału).
- Plan 0.13.5 w `docs/archiwum/`; do „Później”: tłumienie echa i szumu, mikrofon USB i Bluetooth, gładziki SPI nowszych
  MacBooków, `hid-apple` (klawisz Fn MacBooka), szerszy typ komunikatu K1.

## [0.13.2] — 2026-11-28

**Filmy kartą** (krok tematu 0.10 Strefy; prośba właściciela z 2026-11-26). Film w przeglądarce — YouTube i inne strony —
rozpakowuje karta graficzna laptopa, nie procesor: płynniej, ciszej i dłużej na baterii. Działa w sesji z włączonym
przełącznikiem, który w Ustawieniach → Przeglądarka nazywa się teraz **„Szybka grafika i filmy”**; pod listą sesji jest
linia, co karta umie rozpakować. Strona dostaje wtedy prośbę o H.264 (to umie karta obu laptopów), więc YouTube daje
najwyżej 1080p. Strefa dalej nie steruje kartą: każdy kawałek filmu sprawdza dekoder filmów K1. Przy okazji przeglądarka
w ogóle zaczęła grać filmy H.264 (wcześniej nie grała ich wcale) — we wszystkich sesjach, procesorem albo kartą. X230:
filmy dalej rozpakowuje procesor (bez szybkiej grafiki Firefox nie używa karty do filmów).

Opis w K1: Filmy w przeglądarce rozpakowuje karta graficzna, nie procesor: płynniej i dłużej na baterii. Włączasz to
w Ustawieniach, Przeglądarka, przełącznikiem „Szybka grafika i filmy”. Filmy H.264 grają teraz w każdej sesji.

### Dodane
- **Filmy H.264 w przeglądarce** (krok 2, PR #263): nasz mały FFmpeg (tylko H.264, LGPL) i libva z Debiana w obrazie
  strefy.
- **Kontekst filmów** (krok 3, PR #264, ADR 0063): drugi rodzaj kontekstu karty w strefie z szybką grafiką; VMM przekazuje
  jego prośby dekoderowi filmów sesji, który rusza dopiero przy pierwszym filmie (mniej pamięci); klatka trafia prosto do
  bufora karty strefy.
- **Sterownik VA strefy** (krok 4, PR #265): nasz `virtio_gpu_drv_video.so` — Firefox rozpakowuje nim H.264 przez K1;
  prefy filmów kartą tylko w sesji z przełącznikiem; Ustawienia → Przeglądarka: „Szybka grafika i filmy” i linia o
  filmach (D1 właściciela: A).
- Testy: `test_va_strefy` (sterownik przez tabelę libva przeciw udawanemu K1, który sprawdza każdą prośbę jak dekoder),
  `fuzz_va_strefy`; strefa próbna w trybach 23 i 24 (uczciwy i złośliwy gość kontekstu filmów); wzorce Ustawień →
  Przeglądarka (przyjęte po „OK” właściciela).

### Zmienione
- ADR 0049 pkt 4–6 poprawione przez ADR 0063 (droga w strefie, klatka w buforze karty, dekoder na prośbę; bramka zysku:
  pomiar na IdeaPadzie to dowód, nie warunek — D3 właściciela: A; X230 bez filmów kartą — D4 ze źródeł).
- RYZYKA: R98 (prośby dekodera ze strefy), nowe R114 (FFmpeg i libva w strefie), R115 (nasz sterownik VA w procesie
  RDD Firefoksa).

### Naprawione
- Sesja zamknięta i od razu otwarta mogła stracić filmy kartą: dekoder zabity razem z poprzednią sesją, posprzątany po
  starcie nowej, liczył się jak awaria (krok 4; znalezione w CI).
- Test strefy próbnej (tryb 16) robił zrzut już po zamknięciu jej okna.

### Porządki
- Przegląd „Tymczasowe”: w kodzie nie ma żadnego rozwiązania tymczasowego. Pliki zmienione w wersji pod limitem
  600 wierszy (najdłuższy `gpu_lacze.c`, 551).
- Martwy pref `media.ffmpeg.vaapi.enabled` usunięty z ustawień przeglądarki (krok 2).
- Plan 0.13.2 w `docs/archiwum/`; do „Później”: robot dla FFmpeg strefy, filmy bez kopii (kafelki Y), HEVC/VP8,
  VP9/AV1 kartą, szerszy typ komunikatu K1.

## [0.13.1] — 2026-11-28

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Przeglądarka: Firefox ESR 153.8.0esr-1~deb13u1** i biblioteki z Debiana 13 — poprawki bezpieczeństwa (pakietów zmienionych: 2).

## [0.13.0] — 2026-11-27

**Bezpieczny start** (wersja 0.13, plan napisany z przeglądu bezpieczeństwa — zgłoszenia #230–#238). K1 jest odporny na
to, co dotąd najłatwiej by go złamało. Nowa wersja trafia do laptopa dopiero 20 minut po wydaniu — gdyby ktoś przejął
konto GitHub, jest czas, żeby ją zatrzymać. Starsza wersja z poprawioną dziurą nie otworzy danych (TPM 2.0), a dysk
z danymi cofnięty do starszej kopii K1 zauważy i zapyta. Gdy K1 nie wstaje, jest **tryb ratunkowy** (Esc przy starcie albo
sam po dwóch nieudanych startach): poprzednia wersja i raport na pendrive. Wydanie nie pisze już nic na port szeregowy,
a błąd krytyczny widać na ekranie. Nowa klawiatura albo mysz z USB czeka na „Pozwól”. **Ctrl+Alt+Del** zawsze prowadzi do
ekranu zabezpieczeń K1 — tylko tam ustawia się i zmienia hasło, więc żadna strona nie podrobi prośby K1 o hasło.

Opis w K1: Bezpieczny start: Ctrl+Alt+Del zawsze otwiera ekran K1 (tam hasło), nowa klawiatura z USB czeka na
Twoją zgodę, a gdy K1 nie wstaje, Esc przy starcie daje tryb ratunkowy z poprzednią wersją i raportem na pendrive.

### Dodane
- **Łańcuch wydań** (krok 1, PR #245, ADR 0056; decyzja właściciela D1: zwłoka 20 minut): laptop liczy zwłokę od pobrania
  i instaluje wydanie dopiero, gdy świeże ogłoszenie po 20 minutach je potwierdza; ogłoszenie formatu 2
  (`k1-ogloszenie2.bin`) ma czas podpisu i termin 7 dni, workflow „Ogłoszenie dnia” podpisuje je co dzień; terminy liczone
  według czasu z serwera HTTPS; Ustawienia → Aktualizacje mówią „Nie mogę sprawdzić…”, gdy ogłoszenie jest stare.
  K1 do 0.12.x czyta dalej stare ogłoszenie (format 1, bez zmian).
- **TPM i odwoływanie starszych wersji** (krok 2, PR #250, ADR 0057): generacja K1 w TPM 2.0 — wersja starsza niż zapisana
  generacja nie otwiera danych (okienko „Ta wersja K1 jest za stara”); stan magazynu w TPM — dane cofnięte do starszej
  kopii: okienko z „To moje dane”; sekcja `.sbat` w `k1.efi`. X230 (TPM 1.2) zostaje bez tych ochron.
- **Tryb ratunkowy** (krok 3, PR #251, ADR 0058; D2, D3: A): Esc w pierwszej sekundzie startu albo dwa starty bez obrazu
  → menu GRUB-a z trybem ratunkowym; ekran ratunkowy: „Uruchom K1 normalnie”, „Uruchom poprzednią wersję”, „Zapisz raport
  na pendrive” (FAT16/FAT32). GRUB zostaje (koniec „tymczasowego”).
- **Obraz wydania** (krok 4, PR #252, ADR 0059; D4: A, D5: A): `console=ttynull` — nic na porcie szeregowym, log w pamięci;
  ekran awarii (opis błędu krytycznego na ekranie, restart po 60 s); „Zapisz raport na pendrive” w Ustawieniach →
  Informacje; udawane karty Wi-Fi tylko w jądrze testów; testy QEMU biorą kopię testową (`k1-test.efi`, obrazy `-test`).
- **Dostęp fizyczny** (krok 5, PR #254, ADR 0060; D6: A, D7: A): klawiatura albo mysz z USB podłączona po pierwszym
  pulpicie czeka na „Pozwól” (nie odcina jedynej klawiatury); okienko „Ustaw hasło” przy pierwszym starcie bez hasła.
- **Zaufany ekran K1** (krok 6, PR #258, ADR 0061; D8: A): Ctrl+Alt+Del nie trafia do żadnego okna — ekran zabezpieczeń
  nad wszystkim (Zablokuj, Hasło, Uruchom ponownie, Wyłącz); hasło K1 ustawia się i zmienia tylko tam; Ustawienia → Hasło
  pokazują stan.
- Testy: `test-tpm` (swtpm), `test-ratunek`, `test-wydanie` (obraz wydania: port pusty, ekran awarii, raport), `test-m5`
  (zgoda USB), `test-m4` i `test-wzorce` (ekran zabezpieczeń); na hoście `test_tpm`, `test_raport`, `test_urz_wejscia`,
  `test_stopka`; fuzzing `fuzz_tpm`, `fuzz_raport`, `fuzz_stopka`; zgodność ogłoszenia formatu 1 z czytnikiem 0.12.3.

### Zmienione
- **Jądro** (krok 7, PR #260, ADR 0062 — decyzja, jądro bez zmian): RANDSTRUCT — nie (układ struktur publicznego,
  powtarzalnego wydania zna każdy); kCFI — w audycie 0.15; ochrona jądra przez hiperwizor — po 1.0. Jądro K1: TPM 2.0,
  `DRM_PANIC`, `NULL_TTY`.
- Akcje GitHuba przypięte skrótem commita (Dependabot). Kons Spatial Audio i korektor zachowują głośność (ADR 0055 pkt 21).
- PID 1 przy błędzie krytycznym kończy się, a jądro pokazuje ekran awarii (niezmiennik 5, ADR 0059).
- RYZYKA: R10, R11, R17, R21, R26, R33, R38, R40, R41, R44 i inne zmienione; nowe R111 (ogłoszenie dnia), R112 (TPM),
  R113 (tryb ratunkowy pisze na pendrive).

### Naprawione
- Robot nie wydawał (Issue #253): instalował narzędzia ze starego spisu pakietów runnera.

### Porządki
- Nadzorca: jedno otwarcie K1-EFI i jeden zapis grubenv (`k1efi_otworz`, `k1efi_zapisz_env` w `rozruch.c`) zamiast kopii
  w zatwierdzaniu wersji i trybie ratunkowym; obraz przeglądarki pyta o identyfikator wydania `rozruch.c` zamiast czytać
  go drugi raz.
- Przegląd „Tymczasowe”: GRUB — zamknięte decyzją (ADR 0058); w kodzie nie ma żadnego rozwiązania tymczasowego.
- Formularz hasła w jednym miejscu (gui) zamiast w Ustawieniach; Ustawienia podzielone przed rozbudową (`wyglad.c`), raport
  z nadzorcy wydzielony z trybu ratunkowego (`raport.c`), urządzenia wejścia z `urzadzenia.c` (`wejscia.c`).
- Plan 0.13.0 w `docs/archiwum/`; README i lista „co sprawdzić” na laptopach.

## [0.12.3] — 2026-11-26

**Dźwięk wysokiej jakości** (drugi plan tematu 0.12, ADR 0055; prośba właściciela z 2026-11-26). Dźwięk jest czystszy: K1 liczy
go z zapasem, cichy dźwięk nie ma już „ziarna”, głośne nakładające się dźwięki nie trzeszczą, a karta dostaje 24 bity,
gdy je przyjmuje. W Ustawieniach → Dźwięk jest **korektor** — dziesięć pasm i gotowe ustawienia (Więcej basu, Wyraźny głos,
Laptop…), osobno dla głośników i słuchawek. I znak firmowy K1: **Kons Spatial Audio** — dźwięk przestrzenny. Na scenie
widać głowę z góry i kolorowe pasma dźwięku (bas, niski środek, środek, góra): przeciąga się je, żeby zdecydować, skąd
słychać które częstotliwości, albo wybiera gotową scenę (Naturalny, Kino, Koncert, Pokój, Głos). „Posłuchaj” puszcza
szum po kolei w każdym paśmie, żeby usłyszeć, gdzie jest. W słuchawkach dźwięk naprawdę rozkłada się wokół głowy, na
głośnikach laptopa — szerzej. Przełącznik jest też w okienku „Dźwięk” na górnym pasku.

Opis w K1: Czystszy dźwięk, korektor w Ustawieniach (Dźwięk) i Kons Spatial Audio — dźwięk przestrzenny: przeciągasz
pasma dźwięku wokół głowy albo wybierasz gotową scenę, np. Kino. Najlepiej słychać w słuchawkach.

### Dodane
- **Tor najwyższej jakości** (krok 1, PR #229): usługa dźwięku liczy w liczbach zmiennoprzecinkowych, miękki ogranicznik
  zamiast przycinania, delikatny szum maskujący (dither) przy zamianie na format karty — przy 5 % głośności zniekształcenia
  45 dB pod dźwiękiem na karcie 16-bitowej i 94 dB na 24-bitowej (było 14 dB). Karta dostaje 24 bity, gdy je przyjmuje;
  przeglądarka oddaje dźwięk w swoim formacie (32 bity, liczby zmiennoprzecinkowe). Przy 100 % jeden dźwięk przechodzi przez
  K1 bez żadnej zmiany (test porównuje plik próbka w próbkę).
- **Korektor systemowy** (krok 2, PR #239; decyzje właściciela D1: A, D2: A): Ustawienia → Dźwięk → Korektor — 10 pasm
  (31 Hz … 16 kHz, ±12 dB), gotowe ustawienia (Płaski, Więcej basu, Wyraźny głos, Laptop, Słuchawki, Muzyka, Film), osobno
  dla głośników i słuchawek; nigdy głośniej niż 100 %; w okienku „Dźwięk” wiersz „Korektor”. K1 go pamięta.
- **Kons Spatial Audio** (krok 3, PR #240; D3: A, D5, D7: A): cztery pasma, każde w swoim miejscu wokół głowy — w słuchawkach
  model głowy (opóźnienie i cień między uszami), na głośnikach szerszy dźwięk; gotowe sceny Naturalny, Kino, Koncert, Pokój,
  Głos; scena nigdy nie gra głośniej niż 100 %; wyłączona nic nie liczy.
- **Scena do przeciągania** (krok 4, PR #241; D4: A, D6: A): widok z góry z głową i pasmami w kolorach, przeciąganie
  kierunku, odległości i szerokości (mysz, touchpad, klawiatura), kafelki scen, **„Własna”** (K1 pamięta jedną własną
  scenę dla głośników i jedną dla słuchawek — gotowa scena jej nie kasuje), **„Posłuchaj”**; w okienku „Dźwięk” przełącznik
  Kons Spatial Audio i nazwa sceny.
- Komunikaty `DZWIEK_KOREKTOR`, `DZWIEK_KOREKTOR_STAN`, `DZWIEK_SCENA`, `DZWIEK_SCENA_STAN` (także „Własna”),
  `POKAZ_USTAWIENIA`, `USTAWIENIA_MIEJSCE`; format pierścienia w `DZWIEK_OTWORZ`; pamięć dźwięku w gui — rekord „K1G4”.
- Testy: na hoście `test_dzw_tor`, `test_korektor`, `test_przestrzen` (pomiary z ADR 0055 jako granice), fuzzing
  `fuzz_korektor`, `fuzz_przestrzen`; `test-dzwiek` słucha pliku WAV z QEMU: przezroczystość, odpowiedź korektora, pasma
  sceny z lewej, „Posłuchaj” pasmo po paśmie, przeciąganie i powrót „Własnej”; `test-wzorce` — Ustawienia → Dźwięk,
  Korektor, Kons Spatial Audio, okienko „Dźwięk” (zatwierdzone przez właściciela).

### Zmienione
- Ustawienia → Dźwięk: zakładki „Głośność | Korektor | Kons Spatial Audio”; okienko „Dźwięk” wyższe (dwa nowe wiersze).
- Strefa: karta virtio-snd ogłasza też formaty 32-bitowe i zmiennoprzecinkowe; VMM przelicza je bez strat.
- RYZYKA: R108 i R77 uzupełnione o formaty od strefy, nowe R109 (korektor od klienta), R110 (scena od klienta).

### Porządki
- `BATERIA_POKAZ` i `AKT_POKAZ` to dziś wiersze tabeli miejsc Ustawień (`K1_UST_MIEJSCA`, jeden komunikat
  `USTAWIENIA_MIEJSCE`) — dwa numery komunikatów wolne.
- Okienko „Dźwięk”: oba wiersze prowadzące do Ustawień rysuje jedna funkcja; Ustawienia — jedna funkcja zakładek otwieranych
  przez nadzorcę zamiast dwóch.
- Liczenie dźwięku w osobnych, czystych plikach (`k1_dzw_tor.c`, `k1_korektor.c`, `k1_przestrzen.c`, `k1_prz_licz.c`,
  `k1_prz_proba.c`) zamiast w pętli usługi; kolory pasm — kolumna tabeli pasm.
- Przegląd „Tymczasowe”: w kodzie nie ma żadnego rozwiązania tymczasowego.

## [0.12.0] — 2026-11-26

**Dźwięk** (wersja 0.12, ADR 0054). Laptop gra. Na górnym pasku jest głośnik: kliknięcie otwiera okienko „Dźwięk”
z głośnością, wyciszeniem, „Odtwórz próbę” i listą „Grają teraz”. Klawisze głośności laptopa zmieniają głośność, a na
ekranie na chwilę pojawia się pigułka z poziomem — także nad przeglądarką na pełnym ekranie. Słuchawki w gnieździe
przejmują dźwięk same, głośniki milkną; każde wyjście ma swoją głośność, a K1 pamięta ją po wyłączeniu. Ustawienia mają
sekcję Dźwięk. Przeglądarka gra filmy i muzykę przez K1 — kartę dźwiękową ma tylko usługa dźwięku, nie strefa — a okno
sesji, która gra, ma na pasku mały głośnik: kliknięcie ją wycisza.

Opis w K1: Laptop gra. Głośnik na górnym pasku otwiera okienko z głośnością i listą tego, co gra. Klawisze głośności
działają, słuchawki przejmują dźwięk same, a przeglądarka gra filmy — sesję, która gra, wyciszasz głośnikiem na pasku
jej okna.

### Dodane
- **Usługa dźwięku** (krok 1, PR #223; ADR 0054): jedyny właściciel karty dźwiękowej (Intel HD Audio, sterownik w jądrze),
  w swojej klatce (UID 111, tylko ioctl ALSA — 14 numerów). Klienci piszą próbki do własnego pierścienia (zapieczętowany
  memfd), usługa miesza je, liczy głośność i pilnuje każdego pola komunikatu. Po 5 s ciszy zwalnia kartę.
- **Okienko „Dźwięk”** (krok 1, decyzja właściciela D2: B): głośnik na górnym pasku (ikona z poziomem), suwak, „Wycisz”,
  „Odtwórz próbę” (dwie nuty — jedyny dźwięk samego K1, D3: A); bez karty — „Ten komputer nie ma karty dźwiękowej.”
- **Klawisze głośności i pigułka** (krok 2, PR #225; D4: A): głośność o 5 %, wyciszenie; pigułkę rysuje ekran, więc
  widać ją nad pełnym ekranem; strona w przeglądarce klawiszy nie dostaje.
- **Słuchawki** (krok 2): gniazdo słuchawek z kontrolek karty — włożone przejmują dźwięk; osobna głośność dla głośników
  i słuchawek. **Pamięć głośności** (D5: A): po włączeniu komputera taka jak przed wyłączeniem.
- **Ustawienia → Dźwięk** (krok 2): wyjście, wyciszenie, suwak, „Odtwórz próbę”.
- **Dźwięk z przeglądarki** (krok 3, PR #226; D6: A): karta virtio-snd w każdej strefie (jeden strumień 48 kHz, 16 bitów,
  stereo — bez mikrofonu, D1: A), VMM oddaje próbki usłudze dźwięku; Firefox gra przez ALSA. Na pasku okna sesji, która
  gra, mały głośnik (kliknięcie — sesja cicha); w okienku „Dźwięk” lista „Grają teraz” z suwakiem każdej sesji.
- Komunikaty `DZWIEK_*`, `GLOSNOSC_POKAZ`, `DZWIEK_SESJA`, `STREFA_DZWIEK`, `STREFA_WYCISZ` (dokumenty kanałów).
- Testy: `test-dzwiek` (karta Intel HD Audio w QEMU zapisuje dźwięk do pliku WAV — próba, głośność, wyciszenie, klawisze,
  strefa próbna z tonem 480 Hz, wyciszenie sesji, gość złośliwy), na hoście `test_dzwiek`, `test_virtio_dzwiek`,
  fuzzing `fuzz_virtio_dzwiek` i komunikatów dźwięku; `test-wzorce` — okienko „Dźwięk” i Ustawienia (zatwierdzone przez
  właściciela).

### Zmienione
- Jądro K1: sterownik Intel HD Audio i kodeki laptopów; jądro strefy: `SND_VIRTIO`.
- Górny pasek: głośnik z poziomem głośności zamiast stałej ikony; okno sesji: głośnik na pasku, gdy gra.
- RYZYKA: R107 (sterownik karty osiągalny z usługi dźwięku), R108 (dźwięk strefy), R77 uzupełnione o virtio-snd.

### Porządki
- `k1_rysuj.c` podzielony (ikony do `k1_ikony.c`) przed nowymi ikonami głośnika; wspólny klient usługi dźwięku
  w przyborniku (`k1_dzwiek_klient.c`) zamiast osobnego w gui i Ustawieniach; suwak `k1_suwak` wspólny.
- Długie funkcje skrócone przed dopisaniem dźwięku (ekran: komunikaty od powłoki, sprawdzanie komunikatów ekranu).
- Przegląd „Tymczasowe”: w kodzie nie ma żadnego rozwiązania tymczasowego (dźwięk wszedł bez nich).
- README i dokumenty komponentów: dźwięk opisany, „czego jeszcze nie ma” bez dźwięku.

## [0.11.9] — 2026-11-25

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Jądro Linux 7.3.6** — poprawki bezpieczeństwa i błędów (było 7.3.5).
- **Przeglądarka:** biblioteki z Debiana 13 — poprawki bezpieczeństwa (pakietów zmienionych: 7).

## [0.11.8] — 2026-11-25

**Menu Start i górny pasek** (prośba właściciela z 2026-11-23, przed 0.12). Menu Start jest niższe i nie sięga już prawie do
górnej krawędzi ekranu: widać 7 aplikacji, a te, które się nie mieszczą, chowają się za górną krawędzią listy — dojeżdżasz
do nich kółkiem myszy albo dwoma palcami. Górny pasek wygląda spokojniej: znak K1 przed nazwą aplikacji, sieć, bateria
i dźwięk w jednej „pigułce”, godzina mocniej, data lżej. A kliknięcie baterii otwiera małe okienko: procent, co bateria
robi, ile czasu zostało (albo do pełna) i pobór mocy laptopa — te same liczby co w Zasobach.

Opis w K1: Menu Start jest niższe, a listę aplikacji przewijasz kółkiem albo dwoma palcami. Górny pasek ma nowy wygląd,
a kliknięcie baterii pokazuje, ile czasu zostało i ile prądu bierze laptop.

### Dodane
- **Okienko baterii** (krok 3, decyzja właściciela D4: szkic A; `gui/bateria.c`): kliknięcie baterii na górnym pasku → okienko
  pod nią: procent, stan, „Zostało” / „Do pełna” z czasem, „Pobór mocy” w watach, przycisk „Ustawienia baterii” (otwiera
  Ustawienia na sekcji Bateria). Liczby odświeżają się same; póki okienko jest otwarte, K1 czyta baterię co 5 s zamiast co
  15 s. Liczy je nadzorca — ten sam pomiar co dla Zasobów.
- Komunikaty `BATERIA_OKIENKO` (gui → nadzorca: okienko otwarte, zamknięte, „Ustawienia baterii”) i `BATERIA_POKAZ`
  (nadzorca → Ustawienia: pokaż sekcję Bateria); test na hoście `test_komunikat`.
- Testy: `test-m5` — okienko z liczbami wyliczonymi z tablicy ACPI (73 %, ładowanie, 9,0 W, do pełna 81 min), zamykanie,
  przycisk; `test-m1` — czas przy rozładowywaniu; `test-wzorce` — osobny przebieg z baterią, wzorce `okienko-baterii-*`
  (zatwierdzone przez właściciela).

### Zmienione
- **Menu Start niższe i przewijane** (krok 1, PR #218; D1: 7 wierszy, D2: reszta chowa się u góry): stała wysokość listy,
  przewijanie kółkiem (wiersz na ząbek) i dwoma palcami (płynnie), miękkie zanikanie przy krawędzi, cienki pasek
  przewijania; na niskim ekranie mniej wierszy (najmniej 3); każde otwarcie od końca listy.
- **Nowy górny pasek** (krok 2, PR #219; D3: „Spokojny”): pigułka z ikonami stanu (jedna tabela w `gui/pasek_gorny.c`),
  okienka pod swoimi ikonami (jedna tabela okienek paska, otwarte najwyżej jedno).
- `ZASOBY_BATERIA` nazywa się `BATERIA_POMIAR` — idzie też do gui (po zmianie, tylko do pulpitu, nie do ekranu hasła).

### Porządki
- `gui`: bateria w osobnym pliku `bateria.c` (zanim urosła o okienko); `odbierz_baterie` → `odbierz_od_nadzorcy` (obsługuje
  cały kanał od nadzorcy); stałe okienka dźwięku (`DZW_*`) zastąpiła tabela okienek paska.
- Dokumenty: ustalenia z kroku 2 (PR #220 scalił się pusty) odtworzone w planie; `robot.md` — ustawienie repozytorium,
  bez którego robot nie wydaje (Issue #216, #217).

## [0.11.5] — 2026-11-23

**„Wyloguj” to teraz „Zablokuj” — i tylko z hasłem** (prośba właściciela z 2026-11-23, przed 0.12). Konto w K1 jest jedno,
więc „wylogowanie” niczego nie zmieniało poza tym, że zamykało aplikacje i — gdy jest hasło — pokazywało ekran hasła.
Przycisk w menu Start nazywa się teraz „Zablokuj” i pokazuje się tylko wtedy, gdy jest ustawione hasło (Ustawienia →
Hasło); bez hasła go nie ma. Po ustawieniu albo wyłączeniu hasła menu Start zmienia się od razu, bez ponownego
uruchamiania.

Opis w K1: W menu Start „Wyloguj” zmienił nazwę na „Zablokuj” i jest tylko wtedy, gdy masz ustawione hasło.

### Zmienione
- **Menu Start: „Zablokuj” zamiast „Wyloguj”** (`gui/menu_start.c`): ta sama ikona kłódki i to samo działanie —
  aplikacje się zamykają, skarbiec zapomina klucz, wraca ekran hasła. Do 0.11.4 przycisk był w K1 zainstalowanym na
  dysku także bez hasła (wtedy tylko zamykał aplikacje i otwierał pulpit od nowa), a w sesji z pendrive'a nie było go
  wcale — teraz decyduje tylko hasło (także na pendrivie z K1-DANE z hasłem).
- **Komunikat `SESJA`** (nadzorca → gui, fd 5): a=1 znaczy teraz „magazyn otwarty i ma hasło” (`blokada_mozliwa()`
  z `SKARB_STAN` b), nie „K1 zainstalowany”. Skarbiec zgłasza stan nadzorcy także po ustawieniu i wyłączeniu hasła,
  więc menu Start zmienia się od razu. Nadzorca odrzuca `WYLACZ` a=2 (zablokowanie) bez hasła — „zablokowanie
  odrzucone: magazyn danych bez hasła”. Słownik: **zablokowanie**.
- Testy: `test-m4` — bez hasła nie ma „Zablokuj”, po ustawieniu hasła w Ustawieniach jest od razu, Start → Zablokuj
  daje ekran hasła; `test-m5f` — start z ISO, z dysku i z pendrive'a bez hasła: bez „Zablokuj”. Zrzut wzorcowy
  menu Start bez przycisku (wzorce testów nie mają hasła).

### Usunięte
- `zainstalowany()` w nadzorcy (jedynym powodem był dawny „Wyloguj”).

## [0.11.4] — 2026-11-23

**„Zapisz obraz jako…” w przeglądarce — okno zapisu się mieści, K1 pyta o każdy zapisany plik** (zgłoszenie właściciela
z 2026-11-23, przed 0.12). Okno zapisu Firefoksa bywało wyższe niż okno sesji na laptopie i jego góra wychodziła poza
ekran — trzeba było wcisnąć Enter na ślepo. Teraz okno zapisu zawsze mieści się w oknie sesji. A okienko K1 „Zapisz
w Pobranych” czasem się nie pokazywało: K1 patrzył tylko na folder pobranych przeglądarki, a w oknie zapisu można wybrać
inny folder (i przeglądarka potem otwiera je tam, gdzie poszedł ostatni zapis); piąty plik zapisany, zanim odpowiesz na
okienka, przepadał.

Opis w K1: Okno „Zapisz obraz jako…” w przeglądarce mieści się w oknie sesji; K1 pyta o każdy zapisany plik — także
zapisany w innym folderze niż Pobrane i kilka naraz.

### Naprawione
- **Okno zapisu ucięte u góry** (kompozytor strefy, `xdg.c`): okno dialogowe stało na środku ekranu sesji także wtedy,
  gdy było od niego wyższe — okno wyboru pliku GTK ma 1124×859 px, a okno sesji na laptopie 1366×768 ok. 640 px
  wysokości, więc ok. 70 px góry (nazwa pliku, tytuł) i 150 px dołu („Zapisz”) były poza ekranem. Teraz lewy górny róg okna
  dialogowego jest zawsze na ekranie, a większe niż ekran dostaje prośbę (`xdg_toplevel.configure`) o rozmiar ekranu —
  GTK zmniejsza się do niego (raz na rozmiar, gdy nie może mniej — zostaje przy swoim minimum). Sprawdzone na
  stanowisku z prawdziwym Firefoksem (`K1_EKRAN=1366x640 scripts/stanowisko.sh testy/stanowisko/zapis.py`).
- **Brak okienka „Zapisz w Pobranych”** (agent plików w strefie, nowy `agent/foldery.c`):
  - agent patrzy też na katalog domowy przeglądarki i jego foldery widoczne w oknie zapisu (do 3 poziomów, także
    założone później „Nowym folderem”; bez ukrytych, profilu i „Z K1”) — obraz zapisany poza Pobranymi też wywołuje
    okienko;
  - plik, któremu K1 odmówił, bo 4 inne czekają na odpowiedź użytkownika, agent zgłasza znowu, gdy któryś się skończy (albo
    po 5 s) — do 0.11.3 o nim zapominał;
  - plik zapisany w miejscu (bez `.part`) zgłasza dopiero po 0,7 s bez kolejnego zapisu — raz i w całości (program, który
    pisze plik w kilku podejściach, dawał rozmiar z pierwszego, a potem „nie udało się”);
  - po utraconych zdarzeniach jądra (przepełniona kolejka inotify) przegląda pliki zmienione w ostatnich 2 min; ten sam
    niezmieniony plik nigdy nie wraca drugi raz.
  Test na hoście `test_agent_foldery` (prawdziwe foldery i inotify: pobranie, zapis w domu, w nowym folderze, w kilku
  podejściach; negatywne: pliki sprzed startu, profil, ukryte, `.part`, plik usunięty przed zgłoszeniem, za głęboko,
  usunięty folder); stanowisko: prawdziwy agent obok Firefoksa zgłasza obraz zapisany w Pobranych i w katalogu domowym.
  W logu strefy agent podaje tylko rozmiar zgłaszanego pliku, nigdy nazwy.

### Zmienione
- Stanowisko (`scripts/stanowisko.sh`): `K1_EKRAN=SZERxWYS` — inny rozmiar ekranu sesji; obok kompozytora z ASan także
  nowy agent (`K1_AGENT`); scenariusz `testy/stanowisko/zapis.py`.

## [0.11.3] — 2026-11-22

**Przeglądarka na mocniejszych komputerach i dalsze przyspieszenia** (prośba właściciela z 2026-11-22, po 0.11.2: Speedometer
3.1 na IdeaPadzie — ten sam wynik co wcześniej, ale już taki sam z szybką grafiką i bez niej). Sesja przeglądarki bierze
teraz wszystkie procesory komputera (do 254 — granica sposobu, w jaki strefa poznaje swoje procesory), a na komputerach
z dużą pamięcią — do 256 GiB pamięci (wcześniej 64 GiB, a już od 32 GB szybka grafika by się nie uruchomiła). Do tego
w strefie: duże strony także w samej strefie, krótkie czekanie zamiast usypiania procesora i oszczędniejszy zegar.

Opis w K1: Przeglądarka bierze wszystkie procesory komputera i — na komputerach z dużą pamięcią — więcej pamięci;
strefa przeglądarki działa sprawniej (duże strony, krótsze budzenie procesorów, oszczędniejszy zegar).

### Zmienione
- **Wszystkie procesory komputera dla sesji przeglądarki** (do 0.11.2: najwyżej 4): wiersz `K1_STREFY` ma
  `K1_STREFA_PROCESORY_MAKS` (254 — strefa poznaje procesory z tablicy MP, gdzie każdy ma 8-bitowy identyfikator APIC;
  255 to „wszystkie”, jeden bierze kontroler przerwań), VMM daje tyle, ile ma komputer. Tablica MP przeniesiona spod
  ostatniego KiB pamięci (mieściła 37 procesorów) do `ST_MP_TABELA` — wskaźnik zostaje tam, gdzie szuka go Linux; jądro
  strefy z `NR_CPUS=256`; zapas pamięci klatki VMM-a rośnie o 1 MiB na procesor i 2 MiB na GiB pamięci gościa (tablice
  stron KVM).
- **Do 256 GiB pamięci dla sesji** (było 64 GiB; górna granica dalej: pamięć komputera minus rezerwa K1 — na laptopie z
  8 GB ok. 7 GiB, z 16 GB ok. 15 GiB). Naprawione przy okazji: okno szybkiej grafiki leżało na stałym adresie 32 GiB
  i nachodziło na pamięć gościa od 28 GiB — na komputerze z 32 GB i więcej sesja z szybką grafiką by nie ruszyła. Teraz
  okno idzie zaraz nad pamięć gościa (`most_okno_baza`, `test_gpu_most`), a VMM pilnuje, żeby całość zmieściła się
  w adresach, które procesor daje gościowi.
- **Duże strony w strefie** (jądro strefy `TRANSPARENT_HUGEPAGE`, zawsze): w 0.11.2 duże strony miała tylko pamięć
  strefy po stronie K1 — teraz także sterta JavaScriptu i bufory przeglądarki w samej strefie, więc procesor trzyma
  w TLB wpisy po 2 MiB zamiast 4 KiB.
- **Krótkie czekanie przed uśpieniem procesora strefy** (jądro strefy `HALTPOLL_CPUIDLE`, `cpuidle_haltpoll.force=1`):
  przeglądarka to wiele procesów i wątków, które co chwilę budzą się nawzajem — bezczynny procesor strefy czeka teraz
  chwilę czynnie (do 200 µs, sam dopasowuje czas), zamiast od razu wychodzić z gościa i czekać na obudzenie przez K1.
  Nie w emulacji QEMU (testy).
- **Zegar TSC-deadline dla procesorów strefy**: KVM go obsługuje, ale sam go nie zgłasza (QEMU włącza go jawnie) — jądro
  strefy nastawia teraz zegar jednym zapisem.

### Naprawione
- **Pełny ekran: prośba gościa mogła nie dojść do ekranu K1** (od 0.11.2, gdy powiadomienia od gościa obsługuje osobny
  wątek): kilka szybkich zmian gościa („proszę”, „wychodzę”…) VMM sklejał w ostatnią — ekran nie
  słyszał prośby (bezpieczeństwo bez zmian: wynik i tak „bez pełnego ekranu”, ale test negatywny tego nie widział).
  VMM wysyła teraz ekranowi każdą zmianę od razu, po kolei (`okno.c`; najwyżej 4 na sekundę, jak dotąd).



**Szybsza przeglądarka** (prośba właściciela z 2026-11-22: Speedometer 3.1 na IdeaPadzie — 5 bez szybkiej grafiki, 4 z nią).
Przeglądarka dostaje teraz tyle procesorów, ile ma komputer (do 4; do tej pory 2 z 4 wątków X230 i IdeaPada), jej pamięć
leży w dużych stronach, a strefa nie zatrzymuje się już na każdym znaku dla urządzeń (obraz, sieć, karta, dysk). Najwięcej
powinno to dać przy szybkiej grafice — obsługa karty zabierała do tej pory przeglądarce jeden z jej dwóch procesorów.

Opis w K1: Szybsza przeglądarka: sesja dostaje tyle procesorów, ile ma komputer (do 4), jej pamięć leży w dużych stronach,
a obraz, sieć i karta graficzna nie zatrzymują już jej procesorów. Najwięcej zyskuje szybka grafika.

### Zmienione
- **Do 4 procesorów dla sesji przeglądarki** (Ogólna, Bank, Prywatna; wcześniej 2): liczba w wierszu `K1_STREFY` to teraz
  najwięcej, ile strefa dostaje — VMM nigdy nie daje więcej, niż ma komputer (`KVM_CAP_NR_VCPUS`). Speedometer mierzy
  głównie wątek strony, ale obok niego pracują rysowanie (procesorem albo — przy szybkiej grafice — sterownik karty
  w strefie), kompilacja JavaScriptu i odśmiecanie pamięci; na dwóch procesorach odbierały czas stronie. Jądro strefy
  z `PARAVIRT_SPINLOCKS` (procesor czekający na blokadę wstrzymanego procesora tej samej strefy śpi zamiast się kręcić).
- **Powiadomienia kolejek bez wychodzenia z KVM** (`src/strefa/powiadomienia.c`): każde „w kolejce jest coś nowego” od
  gościa (klatka obrazu, polecenie karty, pakiet przeglądarki, odczyt obrazu strefy) zatrzymywało dotąd procesor gościa —
  wyjście do VMM (z ochronami procesora przy powrocie), czekanie na wspólny zamek urządzeń i cała praca urządzenia na
  wątku tego procesora. Teraz KVM sam sygnalizuje eventfd kolejki (`KVM_IOEVENTFD`), procesor od razu wraca do strony,
  a urządzeniem zajmuje się osobny wątek VMM-a — na innym, wolnym wątku procesora komputera. Sprawdzanie łańcuchów od
  gościa bez zmian (to samo `mmio_powiadomienie`, test `test_virtio`).
- **Duże strony dla pamięci strefy**: jądro K1 z `TRANSPARENT_HUGEPAGE` (tylko na prośbę — `MADVISE`, memfd
  `SHMEM_HUGE_ADVISE`), VMM prosi o nie dla pamięci gościa (`MADV_HUGEPAGE`, jak QEMU) — mniej chybień w TLB i krótsze
  przejścia tablic stron przy każdym dostępie strony do pamięci. Usługi K1 o nic nie proszą, więc dla nich bez zmian.

## [0.11.1] — 2026-11-22

**Poprawka po 0.11.0** (zgłoszenie właściciela z 2026-11-22). „Zapisz obraz jako…” (i każde inne okno zapisu pliku
w przeglądarce, np. Ctrl+S) zamykało sesję przeglądarki. Teraz okno zapisu się otwiera, a plik trafia do folderu pobranych
sesji — K1 pyta, jak przy pobraniu, „Zapisz w Pobranych”.

Opis w K1: Poprawka: „Zapisz obraz jako…” i inne okna zapisu pliku w przeglądarce nie zamykają już sesji przeglądarki.
Zapisany plik trafia do folderu pobranych sesji, a K1 pyta, czy zapisać go w Pobranych.

### Naprawione
- **Sesja przeglądarki zamykała się przy „Zapisz obraz jako…”** (zgłoszenie właściciela: Wikipedia, Grafika Google; IdeaPad,
  z szybką grafiką i bez niej): okno wyboru pliku Firefoksa (GTK) czyta swoje ustawienia przez GSettings, a obraz strefy
  miał ich opisy bez skompilowanego spisu (`gschemas.compiled` robi skrypt pakietu, a my rozpakowujemy pakiety bez
  skryptów) — GLib od razu kończył przeglądarkę, a za nią strefę. Budowa obrazu strefy kompiluje teraz spis programem
  z pakietu GLib (`scripts/zbuduj-strefe.sh`, powtarzalnie) i przerywa, gdy go brak; przeglądarka trzyma ustawienia GTK
  w pamięci (`GSETTINGS_BACKEND=memory` — w strefie nie ma D-Bus, dconf tylko pisał ostrzeżenia).
- Scenariusz stanowiska `testy/stanowisko/menu.py`: prawy przycisk na obrazach (w linku, przy krawędziach, po wklejeniu
  tekstu z K1), „Zapisz obraz jako…” i Enter — plik w folderze pobranych, Firefox żyje; bez poprawki pada na tym samym
  błędzie co u właściciela.
- **Testy w CI:** sprawdzenie „OTWARCIE W TRAKCIE ZAMYKANIA (D2)” w `test-strefa` czasem nie przechodziło (#159), choć
  nadzorca robił wszystko dobrze — ponownie otwarta strefa testowa żyje ok. 1,5 s, a program testowy patrzył na nią co
  3 s; teraz co 50 ms. `test-most` po awarii gościa czekał po 15 min na każdą brakującą fazę i CI ucinał cały krok testów
  bez wyniku — teraz wynik gościa albo koniec jego maszyny kończy czekanie. Sama awaria jądra gościa przy 48 połączeniach
  naraz: zgłoszenie #208.
- **CI: testy QEMU po kilka naraz, nie wszystkie** (decyzja właściciela, na stałe): `scripts/testy.sh` puszczał wszystkie 14
  testów z maszynami QEMU naraz na 4 procesorach runnera GitHuba — wszystko zwalniało kilkukrotnie (stąd losowe błędy
  stref), a dwa razy padł sam runner, bez logów. Teraz po tyle naraz, ile procesorów (`K1_TESTY_NARAZ`), najdłuższe
  pierwsze.

## [0.11.0] — 2026-11-22

**Pliki ze stref** (plan 0.11.0, kroki 1–5; ADR 0052). Pliki i tekst przechodzą między przeglądarką a K1 — zawsze przez
Pliki, zawsze jako kopia i zawsze za zgodą użytkownika wyrażoną w oknie, które rysuje K1 (strona tego nie podrobi). Pobrany plik
trafia do Plików → Pobrane, plik z Plików idzie do sesji „Wyślij do” albo przeciągnięciem na okno przeglądarki, zmieniony plik wraca do
oryginału tylko po „Zapisz”, a tekst da się kopiować i wklejać między Notatkami, polami K1 i przeglądarką. Do tego okno
przeglądarki sięga krawędzi ekranu i ma prawdziwy pełny ekran.

Opis w K1: Pliki przechodzą między przeglądarką a Plikami K1: pobrany plik zapiszesz w Pobranych, plik z Plików wyślesz
do sesji przeglądarki albo przeciągniesz na jej okno, a zmieniony wraca do oryginału tylko za Twoją zgodą. Działa schowek:
Ctrl+C i Ctrl+V w Notatkach, polach K1 i w przeglądarce. Okno przeglądarki sięga krawędzi ekranu i ma pełny ekran.

### Dodane
- **Pełny ekran i okno do krawędzi** (krok 1, decyzja właściciela D1 „A”): zmaksymalizowane okno przeglądarki wypełnia ekran
  między paskami co do piksela; F11 albo film „na cały ekran” zajmuje cały ekran, a K1 zawsze daje drogę powrotu (pigułka
  „pełny ekran: Esc, aby wyjść”, pasek K1 przy górnej krawędzi, Alt+Tab, klawisz Start).
- **Pliki ze strefy do Plików** (krok 2, D2 i D3 „A”): po zakończonym pobraniu okienko K1 „Zapisz w Pobranych” / „Zostaw
  w przeglądarce”; w szczegółach pliku pochodzenie „z przeglądarki · Ogólna” i data.
- **Pliki do strefy** (krok 3, D4 „A”): w menu pliku „Wyślij do” i sesje w „Otwórz za pomocą” (zamkniętą sesję K1
  otwiera); kopia trafia do folderu sesji „Z K1”; zmieniony plik wraca tylko po „Zapisać zmiany w oryginale?” („Zapisz” —
  stara wersja do Kosza, „Zapisz jako nowy plik”, „Nie”).
- **Przeciąganie między oknami** (krok 4, D6 „A”): z Plików na pulpit i z pulpitu do Plików (przenosi, **z Ctrl —
  kopiuje**, także w samych Plikach); na okno sesji przeglądarki — przy kursorze znak K1 „Kopia do sesji „Ogólna””, sesja
  dostaje kopię dopiero po puszczeniu, a strona — plik jak z menedżera plików (pole „Prześlij plik” się wypełnia).
- **Schowek** (krok 5, D5 „A”): Ctrl+C / Ctrl+X / Ctrl+V w Notatkach (zaznaczanie Shift ze strzałkami, Ctrl+A), Ctrl+V
  w polach (nazwa pliku w Plikach, hasło Wi-Fi, nazwa sesji); tekst między Notatkami a przeglądarką i między sesjami.
  Schowek trzyma ekran K1 tylko w pamięci; sesja dostaje tekst dopiero przy Ctrl+V użytkownika w jej oknie (strona nie
  przeczyta schowka sama), kopia z przeglądarki liczy się tylko tuż po kliknięciu użytkownika albo klawiszu w jej oknie; tekst
  z innej sesji — na ramce na chwilę „Wklejono z: Bank”.

### Zmienione
- Port plików strefy (ADR 0052) ma ramki upuszczenia i schowka; kompozytor strefy tworzy własne obiekty Wayland
  (`wl_data_offer`) do upuszczenia i zaznaczenia; przeciąganie zaczęte w strefie dalej jest od razu anulowane.
- Tabela przeciągania (`k1_przeciaganie`): cel „okno sesji”, kopiowanie z Ctrl; okienka pytań w osobnym pliku.

### Porządki
- Usunięte rozwiązanie tymczasowe z terminem 0.11.0: odczyt ustawień ekranu w starych formatach K1U1–K1U3 (od 0.10.0 każdy
  otwarty skarbiec zapisał je w K1U4; starsze — ustawienia domyślne). Tymczasowe zostaje tylko GRUB (0.12).
- Podzielone przed rozbudową / przy limicie: `k1_kom_ekran.c` (sprawdzanie powierzchni i komunikatów między oknami
  osobno), `k1_aplikacja.c` (komunikat ekranu w osobnej funkcji), `ekran/wskaznik.c` (klawisz do okna z fokusem),
  `k1_przeciaganie.c` → `k1_prz_okienko.c`; nowe części w osobnych plikach (`ekran/przeciaganie.c`, `ekran/schowek.c`,
  `pliki/kopia.c`, `notatki/schowek.c`, `strefa/schowek.c`, `kompozytor/dane.c`, `kompozytor/schowek.c`,
  `agent/schowek.c`). Pliki `.c` — żaden powyżej 600 wierszy (najbliżej: `gui/pulpit.c` 588, `kompozytor/wejscie.c` 578 —
  do podziału przed następną rozbudową). Plan 0.11.0 → `docs/archiwum/`.
- Okno wyboru pliku K1 dla stron (T7) — „Później”: wymagałoby D-Bus i portalu w strefie.

## [0.10.11] — 2026-11-21

**Szybsza grafika** (plan 0.10.11, kroki 1–3; ADR 0051). Przeglądarka z szybką grafiką zacina się mniej: gotowy obraz
strony nie jest już kopiowany procesorem po drodze z karty na ekran — gdy okno przeglądarki widać w całości, karta sama
pokazuje jej obraz jako osobną warstwę. Do tego K1 obsługuje nowsze karty zintegrowane Intela (laptopy mniej więcej
z lat 2017–2024, do Meteor / Arrow Lake) tak jak IdeaPad — **niesprawdzone na sprzęcie** (decyzja właściciela D5: takiego
laptopa w testach nie ma). Na X230 i IdeaPadzie poza płynnością przeglądarki nic się nie zmienia.

Opis w K1: Przeglądarka z szybką grafiką działa płynniej: obraz strony idzie z karty graficznej prosto na ekran, bez
kopiowania procesorem. K1 obsługuje też nowsze karty zintegrowane Intela, z laptopów z lat 2017–2024: oszczędzanie energii
obrazu, szybka grafika i Zasoby, zakładka Karta graficzna.

### Dodane
- **Obraz strefy bez kopii** (krok 2, ADR 0051, decyzja właściciela D4 „A”): w sesji z szybką grafiką bufor karty z gotową
  klatką strony idzie ze strefy do ekranu K1 bez kopiowania — strefa i VMM go nie kopiują, a gdy nic nie zasłania okna
  przeglądarki, karta pokazuje go jako warstwę (nakładkę) pod ramką K1, z kursorem na własnej płaszczyźnie. Gdy coś
  zasłania okno (inne okno, menu, panel, zmiana rozmiaru) — ekran składa okno z bufora sam. Strefa nigdy nie dostaje
  deskryptora bufora, ekran tylko pokazuje gotowy obraz (nie zleca karcie pracy).
- **Nowsze karty zintegrowane Intela** (krok 3, decyzje właściciela D5 i D6 „A”): w jądrze K1 pliki od producenta karty — DMC
  (oszczędzanie energii obrazu) od Apollo Lake po Meteor / Arrow Lake i GuC (bez niego i915 na Alder Lake P, Raptor Lake
  i Meteor / Arrow Lake uznaje kartę za zawieszoną: obraz działa, rysowanie nie). Pośrednik grafiki przyjmuje
  rozszerzenie „PAT” przy nowym buforze, które Mesa dodaje na Meteor / Arrow Lake (bez niego szybka grafika by tam nie
  wstała), i odczyt „protected content” kontekstu (iris po zawieszeniu karty). Zasoby → „Karta graficzna” czytają część
  graficzną karty (`gt/gt0`) — Meteor Lake ma drugą część (media). Tabela generacji: `docs/komponenty/jadro.md`.
  Najnowszych kart (Lunar Lake i nowsze, sterownik xe) dalej nie ma — pulpit działa na nich przez obraz z firmware.
- **Pomiar drogi obrazu** (krok 1, plan T1): co 10 s wiersze „pomiar strefy”, „pomiar VMM”, „pomiar ekranu” w logu
  (same liczby: średnia i 95. percentyl). Log K1 idzie tylko na port szeregowy — liczb z laptopa nie ma (decyzja właściciela
  D1 „B”: bez liczb w Zasobach); na laptopie ocena płynności według listy w `docs/TESTY.md`.

### Zmienione
- Kompozytor strefy nie kopiuje bufora karty przeglądarki do swojej pamięci — scena czyta go na miejscu (krok 1; jedna
  pełna kopia klatki mniej).
- Klatka (seccomp): warunki profilu na jedno wywołanie mogą być alternatywami (bazowe zostają bezwzględne); ekran może
  wołać `DMA_BUF_IOCTL_SYNC` (krok 2).
- Jądro K1 (k1.efi) większe o ok. 1,3 MB — pliki kart Intela.

### Naprawione
- Stanowisko (`scripts/stanowisko.sh`) znów się buduje (krok 1; brakowały dwie funkcje od 0.10.5).

### Porządki
- PATCH (porządki MINOR przy 0.11.0). Tymczasowe: bez zmian (K1U1–K1U3 — 0.11.0, GRUB — 0.12), nowych nie dodano.
  Pliki `.c` — żaden powyżej 600 wierszy. Plan 0.10.11 → `docs/archiwum/`.

## [0.10.10] — 2026-11-20

**Poprawka po 0.10.9** (zgłoszenie właściciela i prośba z 2026-11-20). Instalator umie zainstalować K1 od nowa na dysku, na
którym już jest K1 z danymi użytkownika — tego brakowało przy przejściu z 0.10.7 na nowy układ dysku. Zasoby mają zakładkę
„Karta graficzna”: obciążenie karty, taktowanie i pobór mocy karty oraz całego laptopa.

Opis w K1: Instalator z pendrive'a zainstaluje K1 od nowa także na dysku, na którym już jest K1, po wpisaniu USUŃ.
W Zasobach jest nowa zakładka Karta graficzna: obciążenie karty, taktowanie i pobór mocy karty oraz całego laptopa.

### Dodane
- **Zasoby → „Karta graficzna”** (krok 2, decyzje właściciela: zakładki z wykresami, pobór mocy karty i laptopa): u góry dwie
  zakładki; w nowej — obciążenie karty (liczba i wykres z ostatniej minuty: część czasu, w której karta nie spała),
  taktowanie („650 z 1050 MHz”), wykres poboru mocy z dwiema liniami — karta (licznik energii procesora, RAPL) i cały
  laptop (gdy działa na baterii) — i sesje, które rysują kartą. Dane czyta nadzorca (sterownik i915, RAPL); jądro K1
  dostało `POWERCAP` i `INTEL_RAPL`. W maszynie wirtualnej karta „nie podaje” — liczby są na laptopach.

### Naprawione
- **Nie dało się zainstalować K1 od nowa na dysku z K1** (krok 1, zgłoszenie właściciela): K1 uruchomiony z pendrive'a bierze
  dane z dysku, więc Instalator widział dysk jako „używany” i nie dawał przycisku, a K1 0.10.7 nie zaktualizuje się do
  nowego układu. Teraz przy pendrivie z K1 Instalator → dysk → „Zainstaluj od nowa” → „USUŃ” działa także dla takiego
  dysku: K1 zamyka sesje przeglądarki i dane z dysku (pulpit działa dalej, dane w pamięci), czyści cały dysk i instaluje
  się od zera. Bez pendrive'a Instalator mówi, żeby go podłączyć.

### Zmienione
- Zasoby: lista usług ma najwyżej 12 wierszy (było 14) — okno tej samej wysokości mieści zakładki.

### Porządki
- PATCH bez osobnego planu (dwa kroki w DO_ZROBIENIA). Tymczasowe: bez zmian (K1U1–K1U3 — 0.11.0, GRUB — 0.12), nowych
  nie dodano. Pliki `.c` — żaden powyżej 600 wierszy.

## [0.10.9] — 2026-11-20

**Szybka grafika** (plan 0.10.9 „Filmy i szybka grafika”, kroki 1–6; ADR 0049, 0050). Przy każdej sesji przeglądarki jest
przełącznik „Szybka grafika”: przeglądarka w tej sesji rysuje strony kartą graficzną — płynniej, z WebGL, przy mniejszym
zajęciu procesora — a strefa dalej nie steruje kartą: każdą jej prośbę sprawdza osobny proces K1 w klatce. Działa na
IdeaPadzie; karta X230 nie oddziela pracy stref, więc tam przełącznik jest wyciszony. Do tego: K1 ma sterownik karty
Intela z jądra, obraz przeglądarki leży obok systemu, nie w pamięci (ok. 109 MB więcej wolnej pamięci), a miejsce na
system jest większe. Filmy kartą wypadły z tej wersji (decyzja właściciela z 2026-11-20) — zostają w planie jako „może”.

Opis w K1: Na nowszych kartach Intela przeglądarka może rysować strony kartą graficzną: płynniej, z WebGL i mniejszym
zajęciem procesora. Przełącznik „Szybka grafika” znajdziesz przy każdej sesji w Ustawieniach, w sekcji Przeglądarka; w Ogólnej jest włączony.
K1 ma też więcej wolnej pamięci, bo obraz przeglądarki nie leży już w pamięci.

### Dodane
- **Szybka grafika** (kroki 5 i 6; decyzje właściciela D5, D7, D9): przełącznik przy każdej sesji w Ustawieniach →
  Przeglądarka, domyślnie włączony w Ogólnej, wyłączony w Banku i Prywatnej; działa od następnego otwarcia sesji.
  W sesji z przełącznikiem strefa ma prawdziwy sterownik karty (Mesa 26.2 z iris, w obrazie strefy), a jego prośby idą
  mostem „native context” do **pośrednika grafiki** — małej usługi K1 w klatce, osobnej dla każdej strefy, która sprawdza
  każdą prośbę pole po polu i dopiero wtedy daje ją karcie. Bufory karty strefa widzi w swojej pamięci (nigdy jako kod),
  pamięć karty sesji ma limit 768 MiB. Na ramce okna — znak „układ scalony” za nazwą sesji, póki sesja rysuje kartą.
  Gdy strona zawiesi kartę albo pośrednik się zakończy, tylko ta sesja wraca do rysowania procesorem; K1 i inne sesje
  działają. Na X230 przełącznik jest wyciszony z wyjaśnieniem („karta nie oddziela pracy stref”).
- **Sterownik karty Intela w jądrze** (krok 2): K1 rysuje pulpit przez i915 zamiast obrazu z firmware (X230 i IdeaPad
  — sprawdziłeś 2026-11-20). Ustawienia → Przeglądarka mówią, czy karta obsługuje szybką grafikę.
- **Dekoder filmów** (krok 2): usługa K1 w klatce, która umie rozpakowywać filmy H.264 kartą. W tej wersji tylko
  sprawdza przy starcie, co umie karta (log) — przeglądarka z niej nie korzysta (filmy kartą: „może”, punkt 3
  DO_ZROBIENIA).

### Zmienione
- **Obraz przeglądarki poza rdzeniem** (krok 4, ADR 0050): leży w miejscu A/B obok systemu i jest sprawdzany
  dm-verity, zamiast siedzieć w pamięci przez cały czas — K1 ma ok. 109 MB pamięci więcej (rdzeń 115 → 6 MB).
- **Większe miejsca na system** (krok 4b, decyzja właściciela D10 „A”): 768 MiB na wersję (było 128 MiB), K1-EFI 1600 MiB,
  na dysku 3 GiB z poczekalnią; dysk co najmniej 4 GB, pendrive co najmniej 2 GB. Obraz przeglądarki w zstd.
  **K1 zainstalowany wersją 0.10.7 albo starszą nie zaktualizuje się** — ani przez sieć, ani z pendrive'a (Ustawienia →
  Aktualizacje mówią „zainstaluj od nowa”); zainstaluj go od nowa z pendrive'a 0.10.9 — dane z dysku przepadną.
- **Format sesji K1Z2** (krok 6): sesja pamięta przełącznik szybkiej grafiki; sesje zapisane wcześniej (K1Z1) czyta bez
  zmian.
- **ISO** (krok 4): ok. 27 MB, bez przeglądarki — K1 nie ma napędu CD, więc w maszynie wirtualnej z ISO przeglądarki nie
  ma (pendrive i dysk — bez zmian).

### Naprawione
- **Ekran „Wyłączanie” nie pojawiał się na X230** bez otwartej przeglądarki (zgłoszenie właściciela z 2026-11-19, przy kroku
  4): nadzorca czeka teraz co najmniej jeden obieg kropek (1,5 s), zanim przekaże wyłączanie dalej.

### Porządki
- Filmy kartą (strona strefy dawnego kroku 3) — wypadły przed napisaniem kodu; dekoder filmów z kroku 2 zostaje uśpiony,
  linia o filmach zniknęła z Ustawień, przełącznik nazywa się „Szybka grafika”. Tymczasowe: robot w trybie próbnym
  (od kroku 4) — termin dotrzymany, od tego wydania znowu pełny tryb; K1U1–K1U3 — 0.11.0, GRUB — 0.12 bez zmian; nowych
  nie dodano. Pliki `.c` — żaden powyżej 600 wierszy. Plan 0.10.9 — w archiwum.

## [0.10.7] — 2026-11-19

**Wygląd** (plan 0.10.7, kroki 1–7; ADR 0048). Poprawki po przeglądzie wyglądu: krótsze napisy bez półpauz, Ustawienia
i Pliki ułożone porządniej, okno przeglądarki bez kolorowej obwódki, napisy pod ikonami pulpitu czytelne na każdej
tapecie, tapeta z matową krawędzią łuków. Do tego dwa błędy zgłoszone ze sprzętu: Ustawienia → Aktualizacje już nie
zamykają Ustawień, a „Wyłącz” pokazuje ekran „Wyłączanie” i zawsze dochodzi do końca.

Opis w K1: K1 wygląda spokojniej: krótsze napisy, porządniejsze Ustawienia i Pliki, okno przeglądarki z ramką jak
inne okna. Napisy pod ikonami pulpitu czytasz na każdej tapecie. Aktualizacje w Ustawieniach już się nie zamykają,
a po kliknięciu „Wyłącz” widzisz ekran „Wyłączanie”.

### Zmienione
- **Napisy** (krok 1, zasady właściciela Z2 i Z3, decyzja D2): bez podtytułów pod nazwami sekcji Ustawień i bez zdań, które
  opisują to, co widać; ok. 80 napisów bez półpauzy (dwa zdania, przecinek albo dwukropek). Opisy w menu Start, ostrzeżenie
  przy haśle i „Pliki są tylko w pamięci…” zostają. Półpauzę w napisie okna wyłapuje teraz `sprawdz-czytelnosc.py`.
- **Ustawienia** (krok 2, D3): Informacje jako wizytówka (znak, „Kons K1”, wersja, dane w kolumnie; wersja jądra z budowy,
  nie wpisana na sztywno — było „Linux 6.18”), Aplikacje wierszami, Hasło na jednej karcie, Ekran z trybami po trzy
  w rzędzie, Aktualizacje bez terakotowego kwadratu, Przeglądarka z przyciskami, ikona Sieci jako łuki Wi-Fi. Komputer
  bez baterii nie ma sekcji „Bateria”. Lista sekcji z lewej bez zmian (Z1).
- **Pliki** (krok 3, D4): stale widać tylko „Nowy folder” (w Koszu „Opróżnij Kosz”), „Otwórz”, „Zmień nazwę”, „Usuń”
  pojawiają się po zaznaczeniu; panel szczegółów tylko przy zaznaczonym pliku, napisy w nim zawijane, nie ucięte; pusty
  folder: szary znak „Warstwy”, „Ten folder jest pusty” i „Nowy folder”.
- **Okno przeglądarki** (krok 4, D1 — szkic A, ADR 0048): ramka jak okna K1, bez kolorowej obwódki; kolor sesji tylko
  w kropce przed nazwą sesji i w linii pod paskiem; sesja jednorazowa: „· zapomina”. Pasek dalej rysuje K1, poza obrazem
  strefy („osobna maszyna”).
- **Pulpit** (krok 7, D6 — szkic A): napis pod ikoną leży na miękkiej, ciemnej pigułce — czytelny na każdej tapecie
  i w obu motywach.
- **Tapeta** (krok 7, D5): łuki bez jasnej, „świecącej” linii na krawędzi; ciepła ścianka zostaje. Dotyczy wszystkich
  pięciu tapet.

### Dodane
- **Ekran „Wyłączanie”** (krok 6, D7 — szkic B „Kropki”): od kliknięcia „Wyłącz” albo „Uruchom ponownie” („Ponowne
  uruchamianie”) do końca; przykrywa pulpit i okno przeglądarki, kropki się ruszają, póki K1 czeka na zapis sesji.
  Rysuje go ekran K1 na prośbę nadzorcy (komunikat `WYLACZANIE`, tylko od nadzorcy). Wylogowanie bez zmian.

### Naprawione
- **Ustawienia → Aktualizacje zamykały Ustawienia** (krok 5, zgłoszenia właściciela z 2026-11-18): po ponownym otwarciu
  Ustawień i po „Sprawdź teraz”. Godzina „Sprawdzono o …” była liczona funkcją biblioteki C, która czyta plik strefy
  czasowej — klatka Ustawień tego zabrania. Teraz czas polski jak zegar na pasku; `sprawdz-czytelnosc.py` pilnuje, żeby
  takie funkcje nie wróciły; test w `test-aktualizacja-siec.sh` (otwórz, zamknij, otwórz, „Sprawdź teraz”).
- **Wyłączanie z otwartą przeglądarką nie wyłączało komputera** (krok 6, zgłoszenie właściciela z 2026-11-18): nadzorca co 5 s
  zapisuje w logu, na co czeka (najwyżej 30 s), a init po ostatecznym zatrzymaniu procesów czeka najwyżej okres łaski
  i i tak wyłącza. W QEMU błąd się nie powtórzył — wynik na X230 i IdeaPadzie sprawdza właściciel (punkt 4 DO_ZROBIENIA).

### Porządki
- Tapeta: usunięty nieużywany kolor „krawędzi” z palet. Pliki `.c` — żaden powyżej 560 wierszy (najdłuższy `k1_rysuj.c`,
  552). Tymczasowe: terminów na 0.10.7 nie było, nowych nie dodano (K1U1–K1U3 — 0.11.0, GRUB — 0.12 bez zmian). Plan
  0.10.7 — w archiwum.

## [0.10.5] — 2026-11-18

**Aktualizacje przez sieć** (plan 0.10.5, kroki 1–8; ADR 0046, 0047). K1 zainstalowany na dysku sam sprawdza wydania na
GitHubie, pobiera nową wersję i pyta, zanim ją zainstaluje; wszystko o wersjach jest w Ustawieniach → Aktualizacje.
Poprawki jądra i przeglądarki wydaje odtąd sam robot. Okno przeglądarki można powiększać i maksymalizować, Alt+Tab
przełącza okna, a Przeglądarka przypina się do paska jak inne aplikacje. System działa na jądrze Linux 7.3.

Opis w K1: K1 sam sprawdza, czy jest nowa wersja, pobiera ją i pyta, zanim ją zainstaluje. Wszystko o wersjach
znajdziesz w Ustawieniach, w sekcji Aktualizacje, także powrót do poprzedniej wersji. Okno przeglądarki możesz
powiększyć, zmniejszyć i zmaksymalizować, Alt+Tab przełącza okna, a Przeglądarkę możesz przypiąć do paska i położyć
na pulpicie. K1 działa na nowym jądrze Linux 7.3.

### Dodane
- **Aktualizacje przez sieć** (krok 2, ADR 0046; decyzje właściciela D4, D5, D7 — na razie według rekomendacji): K1 na dysku
  sprawdza 30 s po połączeniu z siecią i potem co 6 godzin („Sprawdzaj sam”, domyślnie włączone), nową wersję pobiera od
  razu i pokazuje okienko **„Jest nowa wersja K1”** z opisem; instaluje dopiero po „Zainstaluj”. W Ustawieniach →
  Aktualizacje: „Sprawdź teraz”, postęp, **„Wróć do poprzedniej wersji”**. Pobiera **strefa pobierania** — mikro-maszyna
  bez okna, która łączy się tylko z serwerami wydań GitHuba; K1 ufa podpisowi kluczem K1, nie GitHubowi. Każde wydanie ma
  teraz **ogłoszenie** (`k1-ogloszenie.bin`) i **paczkę** (`k1-<wersja>.k1a`); paczka czeka w poczekalni na dysku i jest
  sprawdzana przed zapisem. K1 z pendrive'a mówi tylko, że jest nowsza wersja — nagraj nowy pendrive.
- **Robot aktualizacji** (krok 3, ADR 0047, decyzja właściciela D6): raz dziennie sprawdza nowe jądro Linux (ta sama linia,
  nowsza linia długoterminowa po 7 dniach spokoju) i poprawione pakiety przeglądarki z Debiana, a przy zmianie sam robi
  wersję PATCH, puszcza pełne testy i po zielonych ją wydaje — z opisem „Ta aktualizacja zawiera istotne poprawki
  dotyczące bezpieczeństwa i jakości.”. Zmienia tylko numery i sumy w czterech plikach. Do tego wydania działał w trybie
  próbnym; pełny tryb — osobny PR zaraz po wydaniu.
- **Okno przeglądarki: rozmiar i maksymalizacja** (krok 4, decyzja właściciela D8): brzegi i rogi ramki K1 z kursorem
  strzałek, zarys z rozmiarem w trakcie, przeglądarka dopasowuje się po puszczeniu (najmniej 640 × 480); przycisk
  maksymalizacji i podwójne kliknięcie paska tytułu — okno między górnym a dolnym paskiem; rozmiar zapamiętany dla każdej
  sesji.
- **Alt+Tab** (krok 6, decyzja właściciela D11 — szkic A): przełącznik okien z kafelkami (także zminimalizowane okna i sesje
  przeglądarki), ostatnio używane najpierw; Shift+Tab wstecz, Esc anuluje. Strefa nie dostaje Tab ani Alt z tego skrótu.
- **Przeglądarka na pasku i pulpicie** (krok 6, decyzja właściciela D12 — szkic A): jedna ikona dla wszystkich sesji,
  kliknięcie pyta o sesję, kropka „uruchomiona”; przy nowej instalacji przypięta i na pulpicie, po aktualizacji pulpit
  użytkownika zostaje bez zmian.
- **Raptor Bridge** (krok 5, decyzja właściciela D9): most między strefami a internetem sprawdzony od środka strefy
  (`scripts/test-most.sh`: wiele połączeń naraz, półzamknięcia, odmowy, złośliwy gość vsock) i opisany
  (`docs/komponenty/raptor-bridge.md`).

### Zmienione
- **Ustawienia → Aktualizacje** (krok 1, decyzje właściciela D1–D3): kafel wersji z „Zweryfikowano”, aktualizacja z pendrive'a,
  nieudana próba nowej wersji; okno Ustawień 720 × 520. **Instalator tylko instaluje** (i włącza Secure Boot) — przy dysku
  z K1 odsyła do Ustawień. Nieudana próba nowej wersji pokazuje okienko także na pulpicie.
- **Jądro Linux 7.3.5** dla K1 i stref (krok 7, decyzja właściciela D14) — dotąd 6.18. Nowe nazwy opcji przeniesione,
  świadomie odrzucone opcje z powodem w `jadro/*-odrzucone.txt`; `k1.efi` 125 600 KiB (zapas w miejscu A/B ok. 5 MiB).
- Budowa: inna wersja jądra buduje się od zera, `k1.efi` podpisywane przy zatrzymanym zegarze (powtarzalność).

### Naprawione
- Czarne okno przeglądarki na X230 z 8 GB (od 0.10.1): obraz z pamięci strefy powyżej 3 GiB był czytany z innego miejsca
  (krok 1).
- Raptor Bridge: zgubione odpowiedzi i kredyt połączeń, półzamknięcia, miejsce trzymane przez klienta bez bajtu,
  połączenia po resecie urządzenia (krok 5).
- `test-m5`: komunikat jądra wpisany na porcie szeregowym w środek wiersza K1 dawał fałszywy błąd („start 2 z
  pendrive'a”, CI na PR-ze kroku 8) — skrypty w powłoce czytają log przez `log_k1` (`scripts/wspolne.sh`), jak `k1qemu.py`.

### Porządki
- **Przegląd dokumentacji** (krok 8, D10 — według rekomendacji): README (stan 0.10.5, rozmiar ISO, testy na PR-ze),
  ARCHITEKTURA (mapa repo — jeden wiersz na katalog z odesłaniem do opisu części, brakujące katalogi i skrypty, CI bez
  testów na `main`), TESTY (wszystkie fuzzery, `test-skarbiec` po usunięciu formatu 1, `t_opis`, `t_most`, CI), skill
  (stan wersji tylko w DO_ZROBIENIA, testy QEMU — odesłanie do TESTY), plany 0.10.7 i 0.10.9 (robot i wydania przez sieć:
  punkt 0 „Robot i wydania”, krok 4 planu 0.10.9 z wyłączonym robotem), AGENTS (scalony krok trafia do laptopów
  z wydaniem robota), RYZYKA R96. ADR-y, CHANGELOG i archiwum bez zmian (historia).
- `scripts/sprawdz-czytelnosc.py` pilnuje na stałe: ścieżek do plików repo w dokumentach, opisu każdego skryptu, testu
  na hoście i fuzzera, wersji w „Stan:” DO_ZROBIENIA i „Co już jest” README.
- Komunikaty `INST_*` po przeniesieniu aktualizacji do Ustawień — wszystkie w użyciu; pliki `.c` blisko limitu — żaden
  powyżej 560 wierszy. Tymczasowe: terminów na 0.10.5 w kodzie nie było, nowych nie dodano; tryb próbny robota kończy
  się z tym wydaniem. Plan 0.10.5 — w archiwum.

## [0.10.2] — 2026-11-17

**Testy** (plan 0.10.2, kroki 1–3; ADR 0045). Przeglądarka pokazuje „Uruchamiam…” aż do swojego okna i znika od razu po
zamknięciu, a sesja zapisuje się w tle — także przy wyłączaniu komputera. Testy pytają K1, co jest na ekranie, i klikają
po nazwach, a wygląd okien K1 pilnują zrzuty wzorcowe, które zatwierdza właściciel.

### Dodane
- **Zrzuty wzorcowe** (krok 3, decyzje właściciela D3 i D4): `scripts/test-wzorce.sh` porównuje co do piksela 38 obrazów
  w `testy/wzorce/` — dolny i górny pasek, ikony pulpitu, menu Start, okienko „Którą sesję otworzyć?”, każdą z 11 sekcji
  Ustawień, Pliki, Zasoby i Kalkulator, w jasnym i ciemnym motywie; ramkę strefy (2 obrazy) — `test-strefa.sh`. Różnica
  = błąd testu z obrazami „przed / po / różnica” (w CI: artefakt z logami). Zmianę wyglądu zatwierdza właściciel: wzorce zmienia
  `scripts/przyjmij-wzorce.sh` dopiero po „OK” właściciela.
- **Miejsca zmienne** (krok 3, uzupełnienie ADR 0045): to, co zmienia się samo (zegar i stan na górnym pasku, numer
  wersji, czas, liczby i wykresy Zasobów, miejsce na pliki, karty sieciowe), program zgłasza w opisie ekranu
  (`K1_EL_ZMIENNE`) — porównanie je pomija. Górny pasek jest panelem opisu („Pasek górny”, „Dźwięk”).
- **Opis ekranu dla testów** (krok 2, ADR 0045): w obrazie testowym ekran mówi programowi testowemu, jakie okna i panele są
  na ekranie, a w nich przyciski, wiersze menu, kafelki, ikony i zakładki — z nazwą i prostokątem (format `k1_opis.h`:
  memfd, każde pole sprawdzane, `test_opis`, `fuzz_opis`). Tylko rola `TEST` (program testowy); w obrazie, który
  instalujesz, nikt nie może zapytać (`t_opis`, `sprawdz-czytelnosc`). Bez tekstu użytkownika: pliki to „plik N”, sesje
  „sesja N”. `test-m4` klika po nazwach (`q.klik_w("Menu Start", "Notatki")`).

### Zmienione
- **Ekran startu przeglądarki** (krok 1, decyzja właściciela D1 — szkic A): „Uruchamiam: Przeglądarka · Ogólna…” z odcinkiem
  w kolorze sesji, który jeździ po pasku, zostaje, aż Firefox pokaże swoje okno (dotąd znikał po sekundzie, gdy strefa
  narysowała pierwsze tło); najwyżej 5 minut.
- **Zamykanie w tle** (krok 1, decyzja właściciela D2): po „zamknij” okno sesji znika od razu, a przeglądarka zapisuje sesję
  i maszyna kończy się w tle; kafelek sesji mówi wtedy „zamyka się…”, a otwarcie tej sesji w tym czasie K1 wykona sam,
  gdy poprzednia skończy.
- **Wyłączanie i ponowne uruchamianie** z pulpitu najpierw prosi każdą działającą sesję o zamknięcie i czeka na nią
  (najwyżej 30 s) — dotąd sesje kończyły się razem z nadzorcą, a przeglądarka nie zdążyła zapisać, że jesteś zalogowany.

### Porządki
- `test_odcinki.c` (599 wierszy, tuż pod limitem) podzielony: pełny magazyn, kroki kompaktowania, powiększanie
  i 70 000 obiektów — w `test_odcinki_pelny.c`.
- Położenia z logu w testach zostają tylko tam, gdzie opisu ekranu nie ma (listy plików i notatek, karty tapet, tryby
  ekranu, Kalkulator, przesuwanie okien, pasek okna strefy — `docs/TESTY.md`).
- Tymczasowe: terminów na 0.10.2 nie było; nowych rozwiązań tymczasowych nie dodano. Plan 0.10.2 — w archiwum.

## [0.10.1] — 2026-11-17

**Balon: pamięć strefy według potrzeby** (plan 0.10.1, kroki 1–5; ADR 0044). Przeglądarka nie wysypuje się już przy
przełączaniu kart ani po minimalizacji, bierze tyle pamięci, ile potrzebuje, i oddaje K1 to, czego nie używa; przy
otwieraniu wybiera się sesję, a kółko i dwa palce przewijają strony także po otwarciu nowej karty.

### Dodane
- **Balon** (krok 2, ADR 0044, decyzja właściciela D2): sesja przeglądarki bierze tyle pamięci, ile w tej chwili potrzebuje —
  najwyżej pamięć komputera minus rezerwa K1 (768 MB na 4 GB, 1 GB od 8 GB; IdeaPad ok. 2,9 GB, X230 ok. 6,6 GB; dotąd
  na sztywno 1,5 GB). Zwolniona pamięć (zamknięta karta) wraca do K1 sama w kilka sekund.
- **Pamięć komputera dla wszystkich** (krok 3, decyzja właściciela D3): gdy K1 brakuje pamięci, najpierw po cichu zabiera
  nieużywaną pamięć sesjom w tle (sesji, w której pracujesz — na końcu); gdy to nie wystarcza — okienko **„Mało
  pamięci”** z listą sesji, ich pamięcią i „Zamknij” przy każdej; w krytycznym braku K1 sam zamyka sesję w tle z największą
  pamięcią i mówi o tym. **Zasoby → „Sesje przeglądarki”**: pasek w kolorze sesji, „1,1 GB z 2,8 GB”. Na 4 GB zmieszczą się
  dwie lekkie sesje naraz.
- **Okienko „Którą sesję otworzyć?”** (krok 4, decyzja właściciela D4): Przeglądarka w menu Start pokazuje na środku ekranu
  kafelki sesji (kolor, nazwa, „pamięta / zapomina”, „otwarta”); otwarta sesja wychodzi na wierzch, nie startuje drugi raz.
- **Prawdziwy powód końca strefy** (krok 1): nowe zdanie „Strefa zużyła całą pamięć, którą K1 jej daje”; w logu liczniki
  strefy co 5 s (pamięć, zram, grafika, połączenia) i to, który program w strefie się skończył — same liczby.

### Zmienione
- **Ustawienia → Przeglądarka** (krok 4, decyzja właściciela D5): każda sesja w swojej karcie; nic już nie nachodzi na sąsiednią
  sesję; „Wyczyść dane…” pyta w okienku; uwagi (bez K1-DANE, bez wirtualizacji) — jedna spokojna linia nad listą.
- Pamięć sesji z wiersza `K1_STREFY` (1536 MiB) to teraz „pamięć na start” — ile musi być wolne, żeby sesja ruszyła;
  procesy VMM stref mają `oom_score_adj` (w tle 800, w oknie 500) — przy braku pamięci jądro zatrzyma przeglądarkę, nie
  usługę K1.

### Naprawione
- **Przeglądarka wysypywała się przy przełączaniu kart, po minimalizacji i „później, bez minimalizacji”** (krok 1, D1):
  przyczyną był nasz kompozytor w strefie, nie pamięć — odrzucał podgląd karty pokazany drugi raz (Firefox tworzy jego
  część od nowa na tym samym miejscu, protokół Wayland na to pozwala) i odłączał przeglądarkę.
- **Przewijanie po otwarciu nowej karty** (krok 5, D6 — IdeaPad): po nowej karcie dwa palce (i precyzyjne kółko) nie
  przewijały już niczego, w żadnej karcie, aż do zamknięcia przeglądarki. Kompozytor strefy nigdy nie kończył gestu palców
  (`axis_stop`), a Firefox wysyła dalsze ruchy niezakończonego gestu do strony, na której się zaczął; precyzyjne kółko
  (części ząbka) brał za palce. Teraz VMM oznacza ramki z touchpada, a gest kończy się po 200 ms bez ruchu palców albo od
  razu przed kółkiem, kliknięciem i zmianą okna pod kursorem.
- Statystyki pamięci gościa nie docierały do K1 (krok 3): sterownik balonu powiadamia przed `DRIVER_OK`, VMM to
  odrzucał.

### Porządki
- Martwego kodu stałej pamięci strefy nie ma — kolumna pamięci `K1_STREFY` zostaje jako „pamięć na start” (słownik);
  liczby w dokumentach (1,5 GB, „na 4 GB jedna sesja”) poprawione w README, `strefa.md` i słowniku.
- **Test przeglądarki usunięty z CI** (decyzja właściciela z 2026-11-17): `test-przegladarka.sh` przez wiele dni padał na
  zachowaniu Firefoksa w CI, a ważne błędy (przewijanie po nowej karcie) i tak znajdował właściciel na sprzęcie. Przeglądarkę
  sprawdza właściciel (lista w DO_ZROBIENIA), asystent odtwarza zgłoszenia na stanowisku. W CI zostają części K1 pod nią: strefa
  (`test-strefa`), łącznik i reguła sieci D3 (`test_lacznik`), dysk sesji, balon, kompozytor (`test_palce`). Limity CI
  wracają do 80 min (zadanie) i 45 min (krok testów); znika mechanizm „testów informacyjnych” (`testy.sh`) i etykieta
  `testy-przegladarka`.
- Tymczasowe: test przeglądarki informacyjny — zamknięty (test usunięty); K1U1–K1U3 — 0.11.0 bez zmian. Nowych rozwiązań
  tymczasowych 0.10.1 nie dodało.
- Nowe narzędzie: **stanowisko na hoście** (`scripts/stanowisko.sh`) — kompozytor strefy i prawdziwy Firefox z obrazu
  strefy bez maszyny wirtualnej; tak znaleziono oba błędy przeglądarki tej wersji.
- Blisko limitu 600 wierszy (dzielić przed następną rozbudową): `test_odcinki.c` (599), `k1_rysuj.c` (542), `uslugi.c`
  (540), `t_wifi_ap.c` (528), `powierzchnia.c` (527).

### Bezpieczeństwo
- Balon: każdy numer strony, blok i statystyka od gościa sprawdzane przed dotknięciem pamięci (`test_balon`,
  `fuzz_balon`); złośliwy gość kończy tylko swoją strefę; twarda granica pamięci w klatce VMM (memory.max). Nowe komunikaty
  stref sprawdzane pole po polu (`test_komunikat`, fuzzing). RYZYKA R88–R90.

## [0.10.0] — 2026-11-16

**Strefy: pierwsza strefa i przeglądarka** (plan 0.10.0, kroki 1–5; ADR 0042, 0043) — pierwsza wersja tematu 0.10 Strefy.
W menu Start jest **Przeglądarka**: prawdziwy Firefox w osobnej maszynie (strefie) z własnym jądrem Linux. Strona, która
zaatakuje przeglądarkę, zostaje w tej maszynie — nie dosięgnie plików użytkownika, haseł ani reszty K1. Na laptopie trzeba raz
włączyć wirtualizację w BIOS-ie (README, punkt 8).

### Dodane
- **Pierwsza strefa** (krok 1, ADR 0042): jądro K1 z KVM; nasz mały program „strefa” (VMM) prowadzi jedną mikro-maszynę
  w swojej klatce — pamięć maszyny nigdy nie jest wykonywalna w K1, każda prośba od maszyny sprawdzana pole po polu
  (złośliwa maszyna kończy tylko siebie). Drugie, małe jądro Linux dla wnętrza stref (`jadro/strefa.config`). Bez
  wirtualizacji (albo wyłączonej w BIOS-ie) — okienko „nie może ruszyć” z radą, co włączyć.
- **Przeglądarka w strefie** (krok 2, ADR 0043): Firefox ESR z Debiana 13 w obrazie strefy (pakiety sprawdzane podpisem
  Debiana i sumami), nasz kompozytor Wayland w strefie; do internetu strefa nie ma karty sieciowej — prosi K1 o każde
  połączenie, a K1 łączy ją tylko z internetem i routerem, nigdy z resztą sieci domowej (decyzja właściciela D3). W logach
  tylko liczby — nigdy adresy stron ani wpisany tekst. Trzy sesje (D2): **Ogólna**, **Bank**, **Prywatna**, każda z własnym
  kolorem ramki.
- **Zaufana ramka** (krok 3, szkic A wybrany przez właściciela): okno strefy ma pasek tytułu K1 w kolorze sesji („Przeglądarka · Ogólna ·
  osobna maszyna”, minimalizuj, zamknij; przesuwanie za pasek) i obwódkę — rysuje je K1, strona nie może ich podrobić
  ani zasłonić. Firefox nie rysuje już własnych przycisków okna.
- **Przewijanie** (krok 4, decyzja właściciela D8): kółko myszy i dwa palce na touchpadzie przewijają okno pod kursorem —
  strony w przeglądarce, listy w Plikach, Notatkach, Wyborze pliku, powiększone zdjęcie w Podglądzie; na touchpadzie
  kierunek naturalny. Touchpad ma teraz własny tryb (protokoły Synaptics, Elantech, ALPS): ruch, stuknięcia, przycisk.
- **Sesje, które pamiętają** (krok 5, ADR 0042 T11): Ogólna i Bank pamiętają zalogowania, zakładki i historię — po
  zamknięciu i po ponownym starcie K1; Prywatna zapomina wszystko. Dane sesji leżą zaszyfrowane w skarbcu (dysk strefy:
  2 GiB w kawałkach po 64 KiB); bez K1-DANE (dane tylko w pamięci) każda sesja zapomina. Inne sesje i aplikacje nie
  widzą danych sesji.
- **Ustawienia → Przeglądarka** (krok 5): przy każdej sesji kolor, nazwa, „Pamięta | Zapomina” (od następnego otwarcia),
  **„Zmień nazwę”**, **„Wyczyść dane”** (pyta dwa razy); na dole stan wirtualizacji. **Menu sesji**: prawy przycisk na
  Przeglądarce w menu Start — Ogólna, Bank, Prywatna. **Ustawienia → Miejsce**: część „Strefy” (ile zajmują sesje).

### Zmienione
- **Pamięć strefy** (krok 3): przeglądarka nie znika przy ciężkich stronach — pamięć kompresowana w strefie, strony
  oddają pamięć przed samą przeglądarką; gdy strefa skończy się sama, okienko mówi dlaczego (pamięć strefy, pamięć
  komputera, awaria, błąd). Pamięć według potrzeby (balon) — 0.10.1.
- Szybszy start przeglądarki (krok 3): obraz strefy rozpakowywany wprost do pamięci podręcznej i na każdym procesorze.
- Okno Ustawień: 680 × 480 (jedna sekcja więcej).
- Ustawienia ekranu zapisane dawno temu (formaty K1U1–K1U3) są przy pierwszym odczycie zapisywane od nowa (K1U4).

### Naprawione (przed wydaniem, CI)
- **Zamknięcie przeglądarki zapisuje sesję:** K1 zamyka okno Firefoksa jak krzyżyk (kompozytor strefy wysyła
  `xdg_toplevel.close`), Firefox kończy się sam i zapisuje ciasteczka i zalogowania; wcześniej dostawał SIGTERM, kończył się
  w 0,3 s bez zapisu i sesja zapominała ostatnie zmiany. SIGTERM dopiero po 15 s; bez pytań „Zamknąć karty?”.
- **Szybkie kręcenie kółkiem** przewija stronę do końca: kompozytor strefy wysyła każdy ząbek osobno (GTK robi z kilku
  ząbków w jednej porcji jeden krok).
- **Testy:** krótsze limity (test przeglądarki 35 min, krok testów 45 min — decyzja właściciela); test przeglądarki jest
  **informacyjny** — idzie zawsze, ale jego błąd nie blokuje wydania (decyzja właściciela; przeglądarkę sprawdza właściciel na sprzęcie;
  do 0.10.1).

### Porządki (zasada czytelności 2)
- **Usunięty format 1 skarbca** (0.5.6–0.8.1) i jego przejście na format 2 (termin 0.10.0, decyzja właściciela D7): `obszary.c`,
  `przejscie.c`, komunikat `START_POTWIERDZONY`, kompaktowanie przy otwarciu, `test_magazyn`, `test_przejscie`, tryby
  formatu 1 w `fuzz_magazyn`. Nośnik z takim magazynem K1 rozpoznaje i zostawia nietknięty (dane tylko w pamięci, rada:
  uruchom go raz z 0.9.1). Ogólne sprawdzenia (pusta partycja, obce dane, hasło) przeszły do `test_odcinki`.
- `test-skarbiec.sh`: zamiast scenariuszy formatu 1 — „stary” (magazyn formatu 1 nietknięty) i „wersje” (20 000 wersji
  jednego obiektu otwierają się od razu).
- Tymczasowe: format 1 skarbca — usunięty (termin dotrzymany); nowy termin: odczyt ustawień ekranu K1U1–K1U3 — 0.11.0.
  Komentarzy „M8/M11” w kodzie i konfiguracji jądra już nie ma.
- Statusy ADR 0020 (częściowo wdrożony), 0024 i 0025 (niewdrożone), 0042 (uzupełnienie T11); RYZYKA R26, R50, R54 —
  ramka K1 dla okien stref (R80), nowe R87 (dysk sesji).
- Blisko limitu 600 wierszy (dzielić przed następną rozbudową): `test_odcinki.c` (599), `k1_rysuj.c` (542),
  `uslugi.c` (534).

### Bezpieczeństwo
- Nowe ryzyka: R77–R80 (VMM, KVM, ataki procesora, okno udające K1), R81–R85 (obraz przeglądarki, stary Firefox,
  DNS bez szyfrowania, łącznik w VMM, router dostępny ze strefy), R86 (touchpad), R87 (dysk sesji).
- Nazwy sesji to tekst użytkownika — nigdy w logu (menu loguje „sesja N”).

## [0.9.1] — 2026-11-14

**Sieć: Wi-Fi** (plan 0.9.1, kroki 1–2; ADR 0041) — druga wersja tematu 0.9 Sieć. Laptop łączy się z domowym Wi-Fi:
Ustawienia pokazują listę sieci, po wybraniu sieci hasło wpisuje się raz — potem K1 łączy się sam przy każdym starcie.

### Dodane
- **Karta Wi-Fi i lista sieci** (krok 1): sterowniki kart Wi-Fi z jądra Linux (Intel, Qualcomm Atheros, Realtek,
  MediaTek — w laptopach na PCIe) i pliki od producentów kart wbudowane w podpisany K1 (decyzja właściciela D3: nikt nie może
  ich podmienić). Ustawienia → Sieć mają zakładki „Wi-Fi | Karty sieciowe” (wybór właściciela D1, szkic A): przełącznik Wi-Fi
  i listę sieci w pobliżu (siła sygnału, nazwa, kłódka przy sieci z hasłem). Nazwy z powietrza są pokazywane
  bezpiecznie („?” zamiast znaków sterujących i złych bajtów) i nigdy nie trafiają do logu. Na górnym pasku — ikona
  „Wachlarz” (wybór właściciela D1, szkic B). Gdy przełącznik w obudowie wyłącza radio — Ustawienia to mówią.
- **Łączenie z siecią z hasłem** (krok 2, decyzja właściciela D2): kliknięcie sieci rozwija jej wiersz z polem hasła
  i „Połącz”; złe hasło — „Złe hasło — spróbuj jeszcze raz.” pod polem. Działa z sieciami domowymi WPA2 i mieszanymi
  WPA2/WPA3 (tak działa większość routerów) oraz z sieciami otwartymi (kawiarnia, hotel) z napisem, że są
  niezabezpieczone. Logowanie (wymiana czterech wiadomości z routerem) robi usługa siec w swojej klatce; klucze do jądra
  wpisuje nadzorca. Hasło idzie z Ustawień prosto do usługi siec — nawet nadzorca go nie widzi — i nie jest nigdzie
  zapisywane: K1 pamięta tylko liczony z niego klucz sieci.
- **Zapamiętane sieci** (decyzja właściciela D4): sieć, która przyjęła hasło, jest zapamiętana w skarbcu (zaszyfrowana);
  przy starcie i po utracie zasięgu K1 łączy się sam z najsilniejszą zapamiętaną. „Zapomnij tę sieć” w Ustawieniach.
  Hasło nigdy nie jest pokazywane z powrotem. Przełącznik Wi-Fi z Ustawień też jest zapamiętany.
- **Ikona z siłą sygnału**: łączę — wachlarz z pomarańczową kropką; połączono — wypełniona część wachlarza to siła
  sygnału (1–4 kreski). Kabel i Wi-Fi naraz — używany jest kabel. Zegar z internetu działa też przez Wi-Fi.

### Zmienione
- **Jądro kompresowane zstd** (krok 1): z plikami kart Wi-Fi jądro z gzip miałoby 20 MB; zstd: 12,5 MB.
- Usługa siec ma też kanał do skarbca (zapamiętane sieci), a Ustawienia — kanał prosto do usługi siec (hasło Wi-Fi).
- Pliki kart Wi-Fi pobierane przy budowie także z lustra linux-firmware na gitlab.com, gdy kernel.org nie odpowiada
  (suma każdego pliku i tak jest sprawdzana).

### Bezpieczeństwo
- Kryptografia WPA2 (SHA-1, HMAC, PBKDF2, PRF 802.11, AES z zawijaniem klucza) — małe własne pliki sprawdzone
  oficjalnymi wektorami testowymi; każda ramka logowania sprawdzana pole po polu (test i fuzzing); ochrona przed
  powtórzeniem ramek i ponownym wpisaniem tego samego klucza (KRACK); router musi potwierdzić te same zabezpieczenia,
  które ogłosił (bez obniżania). Nowe ryzyka opisane: R74–R76.

## [0.9.0] — 2026-11-13

**Sieć: kabel** (plan 0.9.0, kroki 1–9 — w historii git; ADR 0038, 0039) — pierwsza wersja tematu 0.9 Sieć. K1 łączy
się z routerem kablem, pokazuje stan połączenia i sam ustawia zegar z internetu. Żadna aplikacja nie dostaje jeszcze
internetu (przyjdzie z przeglądarką w strefie, 0.10). Wi-Fi — w 0.9.1.

### Dodane
- **Kabel sieciowy i adres od routera.** Po włożeniu kabla K1 sam dostaje adres od routera (DHCP); po wyjęciu — oddaje
  go. Sterowniki kart z jądra Linux, włączone szeroko (decyzja właściciela D0, T6): karty przewodowe Intel (X230), Realtek
  (IdeaPad 110-15ISK), Broadcom, Qualcomm Atheros, Marvell, NVIDIA, JMicron, VIA, karty maszyn wirtualnych (QEMU,
  VMware, VirtualBox) i popularne przejściówki USB–Ethernet. Adres pobiera nowa usługa **siec** w swojej klatce (bez
  żadnych uprawnień: każdy pakiet z sieci sprawdzany pole po polu), a ustawia go nadzorca po sprawdzeniu.
- **Nic w K1 nie odpowiada z zewnątrz** (ADR 0039): bez adresu K1 wysyła do sieci tylko pytanie o adres; z adresem
  odpowiada wyłącznie „kto ma ten adres” (ARP) i „zamknięte” na próbę połączenia — żadnego pinga, żadnego ICMP, nic nie
  nasłuchuje. Tylko IPv4 (bez IPv6 i zapory). Żadna klatka nie może otworzyć gniazda sieciowego.
- **Ikona sieci na górnym pasku** (wybór właściciela D1: wtyczka sieciowa): jasna wtyczka z kablem — połączono; przygaszona
  z pomarańczową kropką — łączę (czekam na adres od routera); przygaszona z krzyżykiem — kabel odłączony; przekreślona —
  brak obsługiwanej karty.
- **Ustawienia → Sieć** (wybór właściciela D1: kafelki kart): kafelek na każdą kartę sieciową komputera z plakietką stanu
  (Połączono / Łączę… / Brak kabla / Brak sterownika / Później — Wi-Fi). Pod kafelkami — prośba właściciela — szczegóły karty
  przewodowej: sterownik z jądra, prędkość i dupleks łącza, adres karty (MAC), a gdy połączono — adres w sieci, maska
  i router. Karta, której K1 nie zna, pokazuje swój identyfikator (np. `10ec:8136`) — dopisanie sterownika to jedna
  linia w następnej wersji. Widać też kartę Wi-Fi (z identyfikatorem), choć Wi-Fi przyjdzie w 0.9.1.
- **Zegar z internetu** (T5): po połączeniu K1 pyta naraz do 6 serwerów czasu (te od routera i stałe adresy dwóch firm)
  i ustawia zegar tylko wtedy, gdy większość odpowiedzi się zgadza; nigdy na czas sprzed tego wydania. Ustawia też
  zegar sprzętowy — następny start ma dobrą godzinę bez sieci (dotąd po słabej bateryjce zegara bywał rok 2000).
  Skok zegara nie opróżnia Kosza: czas plików w Koszu przesuwa się o tyle samo. Ustawienia → Data i czas mówią, kiedy
  zegar przyszedł z internetu.
- **Aktualizacja wymienia też pliki startowe** (shim, GRUB, `grub.cfg` — ADR 0038): przy aktualizacji przez Instalator
  nowe pliki zapisują się obok starych, są sprawdzane z podpisanym manifestem i przełączane jednym zapisem; zanik prądu
  w środku zostawia stare albo nowe — komputer zawsze startuje.

### Zmienione
- **Nowsza biblioteka C** — własny, przypięty musl 1.2.5 z poprawką bezpieczeństwa CVE-2025-26519 i dodatkowa ochrona
  przed przepełnieniem pamięci w całym systemie (`_FORTIFY_SOURCE=3`, fortify-headers): przepełnienie zatrzymuje
  program zamiast cicho nadpisać pamięć.
- Odpowiedzi skarbca nigdy nie przepadają (dotąd przy bardzo dużym imporcie Pliki mogły „zapomnieć” o zmianie, R64).
- Aktualizacja wprost z 0.6.2–0.6.3 nie jest już możliwa (najpierw na 0.8.x); notatki z pendrive'a nagranego
  0.5.6–0.7.6 nie przechodzą do Plików (decyzja właściciela z 2026-11-12).

### Porządki
- Usługa systemowa to jeden wiersz w tabeli `K1_SYSTEM` (dotąd cztery miejsca w kodzie) — nowa usługa siec to wiersz,
  klatka i program; tabela właścicieli kanałów nie może się już zapełnić.
- Sprawdzanie komunikatów podzielone według kanałów (`k1_kom_*.c`), sieć dostała własny plik.
- Usunięte rozwiązania tymczasowe z terminem 0.9.0: manifest formatu 1 i przenoszenie starych notatek.
- Nadzorca: zapytania do jądra o sieć w osobnym pliku (`siec_jadro.c`), stan dla ekranu (`siec_stan.c`), zegar
  (`siec_zegar.c`).
- Pliki testów też mają limit 600 wierszy (zasada czytelności 1, `AGENTS.md`): `test_dokumenty.c` (1370 wierszy) i
  `test_komunikat.c` (789) podzielone na części, te same sprawdzenia. Ekran: `okna.c` podzielony (powierzchnie
  w `powierzchnie.c`) przed ramką stref w 0.10.
- CI (decyzja właściciela D4): przebiegi PR-ów (etykieta „testy”) budują jądro przyrostowo z kopii, którą zostawia build na
  `main` — ok. 7 min krócej; wydanie zawsze budowane od zera.
- „Tymczasowe”: terminy 0.9.0 załatwione; format 1 skarbca — dalej 0.10.0.

### Testy
- `test-siec.sh` (QEMU z „siecią testową” w Pythonie): z zewnątrz nic nie odpowiada, adres od routera, 5 złych
  odpowiedzi DHCP odrzuconych, kabel wyjęty i włożony; ikona w trzech stanach i Ustawienia → Sieć w jasnym i ciemnym
  motywie (zrzuty); zegar z 2001 r.: serwery milczą, odpowiadają źle, nie zgadzają się, podają czas sprzed wydania —
  zegar bez zmian; dobry czas — zegar ustawiony, Kosz przesunięty.
- Na hoście: `test_siec`, `test_czas` (pakiety czasu, zgodność źródeł), Kosz po przestawieniu zegara; fuzzing
  `fuzz_dhcp`, `fuzz_sntp`; w systemie: żadna klatka nie ustawi zegara ani adresu, nie otworzy gniazda sieciowego.

## [0.8.7] — 2026-11-13

### Zmienione
- **Zasoby: pobór mocy reaguje szybciej** (uwaga właściciela z X230 po 0.8.6: liczba spadała bardzo powoli). Nadzorca
  wygładza odczyt słabiej — bierze połowę każdego nowego odczytu zamiast 30 % — więc liczba dogania zmianę w ok.
  15 s zamiast 35 s. Może przez to trochę bardziej skakać; tak samo szacowany czas do rozładowania. Powolny spadek
  przez minutę i dłużej to już sama bateria (jej kontroler też uśrednia pobór) — tego K1 nie przyspieszy.

## [0.8.6] — 2026-11-13

**Audyt przed 0.9 Sieć** — przegląd porządku w kodzie, błędów i sprawności całego
systemu. Kod okazał się czysty (analizatory nie znalazły błędów pamięci), ale audyt znalazł jedną dużą rzecz dla
laptopa i kilka mniejszych; wszystko, co dało się poprawić bezpiecznie, jest w tej wersji, reszta w planie 0.9.

### Zmienione
- **Laptop: procesor oszczędza energię.** Do 0.8.5 jądro K1 nie miało żadnego zarządzania energią procesora:
  procesor budził się 250 razy na sekundę także bez pracy, spał tylko najpłycej i nie zmieniał częstotliwości —
  laptop grzał się i zużywał baterię bez potrzeby, a bez „turbo” był wolniejszy przy cięższej pracy. Teraz bezczynny
  procesor naprawdę śpi (głębokie stany uśpienia), częstotliwość dopasowuje się do pracy, a przy temperaturze
  krytycznej jądro samo wyłącza komputer. Na X230: Zasoby → pobór mocy na baterii powinien wyraźnie spaść
  (lista testów w `docs/DO_ZROBIENIA.txt`). W maszynie wirtualnej tego nie widać.
- **Płynniejszy obraz na X230:** ekran bez „page flip” (X230) składał ok. 50 klatek na sekundę zamiast 60 — zegar
  jądra miał dokładność 4 ms. Teraz zegary są dokładne.
- **Wyłączanie i restart szybsze o 3 sekundy:** po zatrzymaniu ostatniego programu system zawsze czekał jeszcze
  pełne 3 s (zmierzone: 3,1 s → 0,1 s).
- **Wyjęty pendrive znika z Plików od razu** (dotąd nawet po 10 s — nadzorca nie słuchał zdarzenia „usunięto dysk”).

### Naprawione
- **Historia baterii z ostatnich minut przed wyłączeniem** nie zapisywała się: przy wyłączaniu wszystkie programy
  dostawały sygnał naraz i magazyn danych znikał, zanim nadzorca zdążył zapisać (a nadzorca czekał na niego 1,5 s
  w pętli). Teraz najpierw kończy nadzorca — zapisuje i zatrzymuje usługi — potem reszta.
- Skarbiec albo ekran, których nie udało się uruchomić (brak pamięci na nowy proces), są uruchamiane ponownie po
  sekundzie; dotąd zostawały zatrzymane.

### Porządki
- Nadzorca: pięć funkcji i zmiennych używanych w jednym pliku nie jest już widocznych w pozostałych; tabela kanałów
  pętli bez zbędnej kolumny; pełna tabela właścicieli kanałów jest zgłaszana w logu (dotąd po cichu). Drobne:
  zbędna deklaracja w skarbcu, zmienna Plików bez deklaracji, wcięcie w składaniu obrazu.
- Dokumenty: kolejność wyłączania (`init.md`), zdarzenia dysków i historia baterii (`nadzorca.md`), zarządzanie
  energią (`jadro.md`), RYZYKA R63–R64; skill i `CLAUDE.md` — prawdziwy czas CI (ok. 30 min) i to, że w kontenerze
  Claude testy w tle idą tylko podczas czekania poleceniem.
- Do planu 0.9 (`docs/DO_ZROBIENIA.txt`): podział `k1_komunikat.c` przed komunikatami sieci, pliki testów ponad
  limit 600 wierszy, kolejka odpowiedzi skarbca, pamięć podręczna jądra w CI.

### Testy
- **Fuzzery biegną równolegle** (`make -j… fuzz`): 13 fuzzerów po kolei zajmowało 4–6,5 min każdego przebiegu testów,
  teraz ok. 1,5–2 min.
- `test-m5`: Start → Wyłącz na „laptopie” (bateria, dane na pendrivie): „historia baterii zapisana przed
  wyłączeniem”, potem wyłączenie (na 0.8.5 tego zapisu nie było).
- Analiza statyczna całego kodu K1 (gcc `-fanalyzer`, clang `--analyze`, dodatkowe ostrzeżenia): bez błędów —
  szczegóły w raporcie audytu.

## [0.8.5] — 2026-11-13

**Podgląd i Miejsce** (`docs/archiwum/PLAN-0.8.5.txt`, kroki 1–5) — poprawki tematu 0.8 Pliki przed 0.9 Sieć: okna
już nie zamarzają, Podgląd jest płynny, nowa sekcja Ustawienia → Miejsce, Secure Boot da się włączyć na K1
zainstalowanym na dysku. Wersji 0.8.4 nie ma (numer wybrałeś sam).

### Ważne przy aktualizacji
- **Secure Boot na zainstalowanym K1:** w 0.8.3 Instalator uruchomiony z dysku nie pokazywał linku „Secure Boot…”
  (zgłoszenie właściciela z X230). Zaktualizuj K1 na dysku do 0.8.5 przez Instalator z pendrive'a (dane zostają), uruchom
  z dysku bez pendrive'a → Instalator → **Secure Boot…** → **Przygotuj klucz K1** → dalej jak w README („Secure Boot
  z kluczem K1”).

### Dodane
- **Ustawienia → Miejsce** (krok 3; decyzje właściciela: szkic B, podział według folderów, miejsce na pliki): ile miejsca
  jest wolne, szeroki pasek w kolorach motywu (największy folder w kolorze akcentu) i legenda — Pulpit, Dokumenty,
  Obrazy, Muzyka, Wideo, Pobrane (z folderami użytkownika w środku), Kosz, „System”; „Zapas systemu” (zawsze wolny, żeby
  dało się zapisać zmiany) i liczba plików. Sekcja wie, czy K1 działa z pendrive'a, z dysku czy tylko z pamięci;
  przycisk **„Użyj całego pendrive'a na dane”** przeniósł się tu z Informacji. Odświeża się sama, gdy jest otwarta.

### Zmienione
- **Podgląd płynny** (krok 2): przybliżanie (− +, także szybkie klikanie) i przesuwanie przybliżonego zdjęcia liczą się
  raz na klatkę i w ruchu szybko — z mniejszej kopii zdjęcia (ok. 12 % dawnego czasu klatki); gdy zdjęcie stanie,
  w ułamku sekundy rysuje się ostro jak dotąd. Kolejne „+” w trakcie animacji idzie od ostatniego wybranego poziomu,
  wolna klatka przeskakuje zamiast wydłużać animację.
- **Każde okno rysuje tło szybciej** (krok 2): zaokrąglone prostokąty (tło okien, przyciski, karty) nie liczą już
  odległości od brzegu dla każdego piksela wnętrza — tło okna 8 × szybciej, wygląd co do piksela ten sam.
- Ustawienia → Informacje: wersja, ekran, jądro, gdzie są dane (miejsce na pliki — w sekcji Miejsce).

### Naprawione
- **Okna już nie zamarzają** (krok 1): gdy aplikacja chwilę liczyła, a mysz wysyłała dużo ruchów, ekran po cichu
  wyrzucał to, czego aplikacja nie zdążyła odebrać — także „klatka pokazana” (okno już nigdy się nie odświeżało:
  „zawieszony Podgląd”) i „puszczono przycisk” (przeciąganie się „przyklejało”). Teraz zaległe zdarzenia czekają
  w ekranie, ruchy myszy łączą się w jeden, a te ważne nigdy nie przepadają.
- **Secure Boot: „Przygotuj klucz K1”** (krok 4): Instalator pokazuje link „Secure Boot…” także wtedy, gdy K1 działa
  z dysku, na którym go zainstalowano (w 0.8.3 tylko przy starcie z pendrive'a). Klucz przygotowany wcześniej, a nie
  potwierdzony w MokManagerze: okno pokazuje „Uruchom ponownie” i mówi, co zrobić.

### Porządki
- Ustawienia: miejsce na pliki liczy i opisuje jeden moduł (`miejsce.c`) — Informacje nie mają już własnego paska ani
  własnego zapisu rozmiarów (rozmiary jak w Plikach: `k1_rozmiar_tekst`).
- Nowe części jako wiersze tabel: części miejsca (`K1_CZESCI` — z tabeli folderów + Kosz + rezerwa), sekcje Ustawień.
- „Tymczasowe” przejrzane, terminy bez zmian: stary manifest formatu 1 i przeniesienie starych notatek — 0.9.0;
  format 1 skarbca i przejście na format 2 — 0.10.0; GRUB — 0.12. Nic nowego tymczasowego w 0.8.5.

### Testy
- W systemie: klient, który przez chwilę nie odbiera (1500 ruchów myszy), dostaje potem „klatkę” i „puszczenie”, inny
  klient rysuje normalnie (na 0.8.3 test był czerwony: 278 odebranych, reszta przepadła). Host: kolejka zaległych
  ekranu, szybka droga Podglądu, zaokrąglone prostokąty bit w bit jak dawniej, podział miejsca (też NEGATYWNY: inna
  aplikacja nie dostaje liczb), nowe komunikaty skarbca. Pomiar Podglądu na hoście (`pomiar_podgladu`).
- `test-skarbiec`: najdłuższy krok przejścia na format 2 mierzony czasem procesora skarbca (praca kroku); czas zegarowy
  zostaje w logu — w CI wydania krok 0,01 s trwał raz 1,25 s, bo osiem maszyn naraz zapisywało duże obrazy na dysk.
- QEMU: Podgląd — 20 × „+” i 20 × „−” bez czekania i przeciąganie; Miejsce przed i po imporcie z pendrive'a (oba
  motywy), z pendrive'a (przycisk) i z dysku (bez przycisku); Secure Boot — K1 z dysku bez pendrive'a: link widać
  (na 0.8.3 czerwony), z kluczem wydania „Przygotuj klucz K1” zapisuje klucz dla MokManagera.

## [0.8.3] — 2026-11-12

**Pierwsze podpisane wydanie** — bez zmian w działaniu systemu. Od tej wersji wydania są podpisane kluczem właściciela
(sekret `K1_KLUCZ_PODPISU`, dodany 2026-11-12), więc działa Secure Boot z kluczem K1 (README → „Secure Boot z kluczem
K1”), a zainstalowany K1 przyjmuje już tylko wersje podpisane tym kluczem i nie starsze.

### Ważne przy aktualizacji
- 0.8.3 trzeba zainstalować na dysk albo zaktualizować nią system przez Instalator (dane zostają). Od tej chwili K1
  przyjmuje tylko wydania podpisane kluczem właściciela — sekret należy trzymać w menedżerze haseł.
- Secure Boot włącza się raz, ręcznie: Instalator → „Secure Boot…” → „Przygotuj klucz K1” → MokManager → BIOS (README).
  Pendrive'y z wersjami deweloperskimi (do 0.8.2) zawsze wymagają wyłączonego Secure Boot.

### Zmienione
- **Dokumentacja dogoniła stan 0.8.2:** README (co K1 już ma, czego jeszcze nie, pasek, miejsce na starym pendrivie,
  spis dokumentów), pełna tabela klatek wszystkich 17 usług i aplikacji w opisie nadzorcy (limity, deskryptory,
  seccomp — z `profile.c` i `kanaly[]`), mapa repo w `ARCHITEKTURA.md` (brakujące moduły, narzędzia, skrypty,
  workflowy), `TESTY.md` (kroki `test-m1`, spis plików i próby klatek dla każdej usługi, plik 17 MB już nie „za duży”,
  czas testów), opisy komponentów (stare ścieżki testów, limity, nazwy dawnych etapów; gniazda UNIX są — to kanały
  usług), `RYZYKA.md` (stan 0.8.2), spis ADR (0036 wykonany), przewodnik `kons-dev`.

### Testy
- Fuzzing zapisuje „wolne” i błędne przypadki libFuzzera w `build/`, nie w katalogu repozytorium.
- Droga z podpisem sprawdzona przed wydaniem lokalnie z jednorazowym kluczem testowym (`test-m6`: Instalator →
  Secure Boot → MokManager → Secure Boot włączony; `test-m5f`: aktualizacja podpisanej wersji).

## [0.8.2] — 2026-11-12

**Pliki — dopracowanie, część 2** (`docs/archiwum/PLAN-0.8.2.txt`, kroki 1–7; ADR 0036, 0037) — ostatnia wersja 0.8.
Skarbiec na lata (prawie cały pendrive na pliki, szybki start przy dużych danych), pendrive z telefonu w całości,
duże zdjęcia, aplikacja Podgląd, menu pod prawym przyciskiem w Plikach i przeciąganie plików. Następna: 0.9 Sieć.

### Ważne przy aktualizacji
- Dane z 0.5.6–0.8.1 **przechodzą same na nowy format skarbca** — w tle, gdy nowa wersja przepracuje 15 s (pulpit albo
  ekran hasła). Przerwa prądu w dowolnej chwili zostawia stary albo nowy magazyn, oba pełne. Jeśli danych jest więcej,
  niż mieści wolna połowa pendrive'a, przejście czeka (magazyn działa jak dotąd), aż zwolnisz miejsce albo użyjesz
  „Użyj całego pendrive'a na dane”. Po przejściu wersja 0.8.1 tych danych już nie odczyta.

### Dodane
- **Aplikacja Podgląd** (krok 4, ADR 0037; wygląd C — wybór właściciela): podwójne kliknięcie zdjęcia w Plikach albo na
  pulpicie otwiera je w osobnym oknie — zdjęcie na całe okno, na dole pływający pasek ‹ „3 z 27” › | − + | Otwórz…,
  Obróć, Ustaw jako tapetę, Do Kosza; w lewym górnym rogu nazwa, wymiary, rozmiar, data i pochodzenie.
  ← / → — poprzednie i następne zdjęcie z folderu (w kolejności Plików); − / + — przybliżanie z lekką animacją,
  przybliżone zdjęcie przesuwa się myszą; R — obrót widoku (pliku nie zmienia); Delete — do Kosza bez pytania (D2);
  Ctrl+O — okno wyboru pliku z samymi zdjęciami. Podgląd jest domyślną aplikacją zdjęć, także po aktualizacji.
  Widzi tylko zdjęcia folderów, z których coś w nim otwarto — i nic po zamknięciu.
- **Menu pod prawym przyciskiem w Plikach** (krok 5, D7) — to samo co na pulpicie: „Otwórz”, „Otwórz za pomocą ›”
  (obok lista aplikacji), „Zmień nazwę”, „Usuń”; w Koszu „Przywróć”, „Usuń na zawsze”; na pendrivie „Importuj”.
  Na pulpicie dodatkowo „Pokaż w Plikach”, a „Zmień nazwę” otwiera Pliki z gotowym polem nazwy.
- **Zaznaczanie wielu** w Plikach (krok 6): Ctrl+klik, Shift+klik, Ctrl+A; „Usuń”, „Przywróć”, „Usuń na zawsze”,
  „Importuj” i menu działają na wszystkie zaznaczone.
- **Przeciąganie plików** (krok 6, D6, D8) w Plikach — na folder, na miejsce z lewej, na Kosz; z Kosza na folder =
  przywróć tam; z pendrive'a na folder = import tam — i na pulpicie (plik na Kosz albo na folder). Przy kursorze
  karteczka z nazwą i liczbą oraz znak, co się stanie („Przenieś do…”, „Kopiuj do… (import)”, „Nie można…”).
  Przed Koszem pytanie, gdy elementów jest więcej niż jeden albo folder ma coś w środku; zajęta nazwa — „Zachowaj
  oba” / „Pomiń” / „Anuluj”. Przeciąganie między oknami — po 0.8.2, razem ze strefami.
- **Nowe formaty zdjęć** (krok 3): GIF (pierwsza klatka), BMP, WebP (stratny i bezstratny) — miniatura, Podgląd,
  tapeta; import z pendrive'a kładzie je do Obrazów.
- Pulpit: gdy plików na Pulpicie jest więcej niż miejsc, ostatnia wolna komórka pokazuje „Jeszcze n” (podwójne
  kliknięcie otwiera Pliki).

### Zmienione
- **Skarbiec w nowym formacie** (krok 1, ADR 0036): na pliki ok. 90 % K1-DANE zamiast połowy (pendrive 64 MiB
  z 0.8.1: 23 → 50 MiB); start nie zależy od ilości danych (magazyn z filmem 300 MB otwiera się od razu — ekran
  dostaje ustawienia od początku); porządkowanie danych (kompaktowanie) małymi porcjami w przerwach, skarbiec nie
  zastyga; sufit plików 256 GB (było ok. 64 GB).
- **Pendrive z telefonu w całości** (krok 2): działa też „mały” FAT32 (niektóre aparaty i karty); folder z tysiącami
  zdjęć widać cały (do 16 384 elementów), a „Importuj wszystkie” bierze wszystkie (było: pierwsze 1024).
- **Ponowny import nie robi kopii** (D3): już zaimportowane pliki są pomijane — „Pominięto n — już zaimportowane”;
  zaimportowany plik ma datę z pendrive'a, nie datę importu. Import przerywa się z jasnym powodem (brak miejsca, za
  dużo plików).
- **Nazwy plików nie mogą udawać innych**: znaki niewidoczne, zmieniające kierunek tekstu, nietypowe spacje na brzegach
  są zakazane albo poprawiane; „ą” zapisane jako „a” + ogonek (macOS) to to samo co „ą”; „Ä” i „ä” to ta sama nazwa.
  Pliki z takimi nazwami z wcześniejszych wersji dostają poprawioną nazwę przy starcie — nic nie ginie.
- **Duże zdjęcia** (krok 3): miniatura, Podgląd i tapeta do 100 Mpx (tryb 48/50 Mpx w telefonach; było 24) i plików
  do 128 MB (było 16); za duże zdjęcie mówi, ile ma („Zdjęcie ma 150 Mpx — K1 pokazuje do 100 Mpx”).
- **Podwójne kliknięcie zawsze coś robi** (krok 5): tekst → Notatki, zdjęcie → Podgląd, plik bez aplikacji (PDF,
  ZIP) → „K1 nie ma jeszcze aplikacji do tego typu pliku”. W Plikach przycisk „Otwórz” zamiast „Otwórz w…”.
- Ustawienia → Aplikacje pokazują wszystkie typy plików i ich aplikację.
- Panel po prawej w Plikach nazywa się „szczegóły”, zdjęcie w nim — „miniatura” (D1; „Podgląd” to teraz aplikacja).
- Zasoby: najwyżej 14 wierszy usług („… i jeszcze n”) — okno mieści się na ekranie 1024×768.

### Naprawione
- Plik z pendrive'a o nazwie „    .jpg” stawał się ukrytym „.jpg” — teraz „Plik.jpg”; bardzo długa nazwa z długą
  końcówką dostaje „ (2)” zamiast odmowy.
- Pliki zawisały przy zdjęciu, którego treści skarbiec nie oddał.

### Porządki (zasada czytelności 2; koniec tematu 0.8 „Pliki”)
- Wspólne części zamiast kopii: menu pod prawym przyciskiem (`k1_menu` — pulpit i Pliki), strona klienta dekodera
  (`k1_dekodowanie` — Pliki i Podgląd), przeciąganie (`k1_przeciaganie` — jedna tabela reguł), zaznaczanie
  (`k1_zaznaczenie`), nazwy plików (`k1_nazwy.c` — skarbiec i czytnik), kolejność plików (`k1_dok_przed` — Pliki,
  Wybór pliku, Podgląd), limity dekodera w jednej tabeli (`k1_dekoder.h`); tabele klientów dekodera i nadawców
  tapety zamiast warunków w kodzie.
- Podzielone przed rozbudową: skarbiec (`obszary.c`, `odcinki.c`, `spis.c`, `przerwy.c`, `przejscie.c`), Pliki
  (`wskaznik.c`, `menu.c`, `przeciaganie.c`, `zbiorczo.c`), nazwy (`k1_nazwy.c`).
- Usunięte: przycisk „Otwórz w…” z podmianą rzędu przycisków (Pliki), „Otwórz w: Pliki” na pulpicie, Pliki jako
  „aplikacja do otwierania”, nieużywana funkcja przeciągania (`k1_prz_rozmiar`); stare nazwy („podgląd” jako panel
  Plików, „Otwórz w…”) w komentarzach i dokumentach.
- Przegląd „Tymczasowe”: manifest formatu 1 i przeniesienie starych notatek — termin 0.9.0 bez zmian (przed siecią);
  nowy wpis: odczyt i przejście formatu 1 skarbca (`obszary.c`, `przejscie.c`) — do 0.10.0, gdy żaden magazyn
  z 0.5.6–0.8.1 nie zostanie.
- Plan: zamknięty plan 0.8.2 → `docs/archiwum/`; przed usługą sieci w 0.9 — jedna tabela usług systemowych
  (`DO_ZROBIENIA.txt`).

### Testy
- Host: nowe `test_odcinki`, `test_przejscie`, `test_podglad`, `test_menu`, `test_przeciaganie` (każda para
  źródło/cel); `test_dokumenty` (próby T1/2, T1/6, prawa Podglądu i pulpitu), `test_fat` („mały” FAT32, folder 3000
  plików), `test_dekoder` (GIF, BMP, WebP, 48/100 Mpx, odmowy), `test_komunikat`, `test_rozmieszczenie`; przerwa prądu
  po każdym zapisie formatu 2 i przejścia; fuzzing `fuzz_magazyn` (tryby 3–6), `fuzz_dekoder` (nowe formaty);
  `pomiar_magazynu` (ręcznie, wyniki w ADR 0036).
- QEMU: `test-skarbiec` (przejście 64 MiB z 0.8.1 i 190 MiB, treść sprawdzona bajt w bajt), `test-pendrive`
  (mały FAT32 z folderem 1100 zdjęć, ponowny import, 48/100 Mpx, GIF/BMP/WebP, Podgląd, przeciąganie z pendrive'a),
  `test-pliki` (menu, „Otwórz za pomocą”, zaznaczanie wielu, przeciąganie, pytanie przed Koszem, pulpit);
  `k1qemu`: `przeciagnij`, `klik_z`.

## [0.8.1] — 2026-11-11

**Pliki — dopracowanie, część 1** (`docs/PLAN-0.8.1.txt`, kroki 1–4; decyzja właściciela D9: wydanie teraz, reszta —
`docs/PLAN-0.8.2.txt`). Najważniejsze dla danych: nic nie ginie, mieści się dużo więcej, widać, ile miejsca zostało, a stary
pendrive można powiększyć bez utraty danych.

### Dodane
- **Ustawienia → Informacje: miejsce na pliki** (krok 3) — „zajęte X z Y” z paskiem i „Pliki i foldery: n z 16 384”;
  bez K1-DANE: ile zostało w pamięci do wyłączenia.
- **„Użyj całego pendrive'a na dane”** (krok 3, ADR 0033) — pendrive nagrany wersją 0.5.6–0.7.6 (ok. 30 MB na pliki)
  powiększa się jednym kliknięciem w Informacjach; pliki, notatki i ustawienia zostają na miejscu, przerwa prądu w
  trakcie niczego nie psuje (start dokańcza powiększenie).
- **Pliki do 4 GB** (krok 4, ADR 0034) — np. filmy z pendrive'a; plik idzie kawałkami po 1 MB, więc K1 nie potrzebuje
  na to więcej pamięci. Przy dużym pliku stopka pokazuje postęp („120 z 300 MB”); wyjęty w trakcie pendrive nie zostawia
  śmieci.
- Pliki mówią w stopce „Mało miejsca na pliki”, gdy zostało mniej niż 10 %.

### Znane ograniczenie
- Z dużą ilością danych start trwa dłużej (skarbiec sprawdza przy starcie wszystkie dane — ok. 30 s na 1 GB
  z pendrive'a USB 2.0). Pulpit nie czeka: ustawienia i tapeta ze zdjęcia pojawiają się, gdy skarbiec skończy.
  Poprawka formatu skarbca — pierwszy krok 0.8.2 (`docs/PLAN-0.8.2.txt`, RYZYKA R58).

### Zmienione
- **Dużo więcej plików** (krok 2, ADR 0034): do 16 384 plików i folderów (było 1024) i ok. 64 GB plików na dużym
  dysku (było ok. 4 GB).
- **Start nie zwalnia z czasem**: skarbiec porządkuje dziennik (kompaktowanie) przy starcie i w wolnej chwili, zanim
  urośnie.
- **Pełny dysk nie blokuje systemu**: pliki nie zajmą ostatnich 8 MB (albo 2 %) — ustawienia, pulpit, tapeta i historia
  baterii zapisują się dalej („Brak miejsca na pliki”).
- Notatki pokazują do 256 najnowszych notatek (było 64); aplikacja dostaje najwyżej 64 pliki naraz — 65. z komunikatem.
- Plik większy niż 16 MB z pendrive'a nie jest już pomijany; podgląd zdjęcia — dalej do 16 MB.

### Naprawione
- **Uszkodzony wpis pliku kasował plik przy starcie** (krok 1) — teraz skarbiec go naprawia („Odzyskany plik 123”,
  złe znaki nazwy → „_”), a treść zostaje cała; tak samo przy złej generacji treści.
- **Zły zegar komputera opróżniał Kosz** (słaba bateria zegara: rok 2000) albo blokował go na lata — Kosz nic nie usuwa,
  gdy zegar jest wcześniejszy niż czas zbudowania wersji albo najpóźniejszy widziany; daty plików się nie cofają.
- **Notatki mogły zgubić tekst**: notatka nie do odczytu jest tylko do odczytu (nie nadpisze oryginału pustą), a gdy
  jej plik trafi do Kosza w trakcie pisania, tekst zapisuje się jako kopia.
- Folder „Notatki” mnożył się („Notatki (2)”, „(3)”) — K1 pamięta go po numerze.
- Przywrócony plik, którego folder jest w Koszu, ląduje w Dokumentach — Pliki teraz to mówią.

### Testy
- Host: `test_dokumenty` (naprawa wpisów, zegar, 16 384 wpisy, rezerwa, zapis w toku i jego przerwania), nowe
  `test_notatki`, `test_indeks`; `test_magazyn` (65 536 obiektów, długi dziennik, kompaktowanie, **powiększenie z przerwą
  prądu po każdym zapisie**), `test_komunikat`, `test_fat` (odczyt od miejsca); fuzzing `fuzz_dokument`, `fuzz_fat`.
- QEMU: nowy `test-skarbiec.sh` (długi dziennik, pełna K1-DANE, powiększenie pełnego pendrive'a przyciskiem i import
  16 zdjęć 16/16, dokończenie przerwanego powiększenia); `test-pendrive.sh` (plik 17 MB i film 300 MB z pendrive'a).
- Ekran wypisuje linię stanu także po zmianie samej liczby odrzuconych zdarzeń — test złośliwych wiadomości
  (M1) nie zależy już od ruchu kursora.
- CI: instalacja narzędzi nie zależy od jednego serwera z pakietami (11.11 serwery Ubuntu w chmurze GitHuba nie
  odpowiadały i budowa 0.8.1 dwa razy kończyła się po 10 minutach): pomija serwer, który nie odpowiada; gdy nie
  odpowiada żaden serwer Ubuntu — bierze pakiety z ich kopii na kernel.org; gdy i ta zawiedzie — instaluje z kopii
  pakietów zapisanej przez poprzednią udaną budowę (pamięć podręczna GitHuba, nie limit artefaktów).

## [0.8.0] — 2026-11-10

**Pliki** — wspólne pliki i foldery w zaszyfrowanym skarbcu, jak w Windows; zdjęcia z pendrive'a, ich podgląd i tapeta
ze zdjęcia (ADR 0026, 0029–0033). Pięć kroków, jedno wydanie.

### Dodane
- **Aplikacja Pliki** (krok 1): z lewej Pulpit, Dokumenty, Obrazy, Muzyka, Wideo, Pobrane i Kosz; własne foldery
  w środku, „w górę” i ścieżka, „Nowy folder”, „Zmień nazwę” (F2), „Usuń” (Delete, do Kosza); z prawej szczegóły
  zaznaczonego pliku: typ rozpoznany z zawartości, rozmiar, daty, pochodzenie, początek tekstu.
- **Kosz**: „Przywróć”, „Usuń na zawsze”, „Opróżnij Kosz”; pliki znikają same po 30 dniach. Kosz i pliki z folderu
  Pulpit leżą na pulpicie jako ikony.
- **Otwieranie plików** (krok 2): podwójne kliknięcie otwiera plik w jego domyślnej aplikacji, „Otwórz w…” — w wybranej
  (Pliki i pulpit); domyślne aplikacje w Ustawienia → Aplikacje. Aplikacja dostaje dostęp tylko do tego jednego pliku.
- **Okno „Wybór pliku”** rysowane przez K1: aplikacja, która prosi o plik (Notatki: „Otwórz…”, Ctrl+O), dostaje tylko
  ten, który wskażesz — nigdy listę plików.
- **Notatki na plikach**: każda notatka to plik w Dokumenty › Notatki (nazwa z pierwszego wiersza), usuwana do Kosza;
  notatki z poprzednich wersji przenoszą się same przy pierwszym uruchomieniu.
- **Zdjęcia z pendrive'a** (krok 3): włożony pendrive (FAT12/16/32, np. z telefonu albo aparatu) to miejsce „Pendrive”
  w Plikach — tylko do odczytu; „Importuj” / „Importuj wszystkie”: zdjęcia do Obrazów, reszta do Dokumentów,
  pochodzenie „z pendrive'a”. Pendrive czyta mała usługa `czytnik` w klatce — jądro dalej nie dotyka obcego systemu
  plików. exFAT i NTFS — jeszcze nie (Pliki mówią to wprost).
- **Podgląd zdjęć** (krok 4): zaznaczone zdjęcie PNG albo JPEG widać w Plikach po prawej (obrócone tak, jak trzymałeś
  telefon). Zdjęcie odczytuje usługa `dekoder` — osobny, krótko żyjący proces w klatce dla każdego zdjęcia (biblioteka
  Wuffs, ADR 0032); uszkodzony plik: „Podgląd niedostępny”.
- **Tapeta ze zdjęcia**: pod podglądem przycisk „Ustaw jako tapetę” — zdjęcie wypełnia ekran przy każdej rozdzielczości,
  zostaje po wyłączeniu komputera (zaszyfrowane w skarbcu), a w Ustawienia → Wygląd pojawia się kafelek „Zdjęcie”.
- **Cały pendrive na dane** (krok 5, ADR 0033): K1 zapisany na pendrive większym niż obraz powiększa przy pierwszym
  starcie swoją pustą partycję danych do końca pendrive'a (było 64 MB na zawsze). Pendrive z danymi nie jest ruszany.

### Zmienione
- Skarbiec przechowuje do 4096 obiektów; pliki do 16 MB (w kawałkach po 1 MiB), z nazwą, typem, czasami i pochodzeniem.
- Pulpit zna pliki z folderu Pulpit i Kosz („Otwórz”, „Otwórz w: …”); ułożenie pulpitu w nowym formacie (stary dalej
  czytany).
- Ekran: miejsce na 16 klientów, zdjęcie na tapetę (do 2560×1600); klatka ekranu z większym limitem pamięci.
- Klatka usługi może mieć limit czasu procesora i przestrzeni adresowej (SPEC §7 — dekodery).

### Naprawione
- Obrazek nakładany na okno aplikacji (dziś: miniatura w Plikach) był przezroczysty — prześwitywała przez niego tapeta.

### Porządki (zasada czytelności 2)
- Spis usług systemu w budowie i w obrazie wynika z jednej listy `K1_SYSTEM` (`scripts/uslugi-systemu.sh`) — nowa
  usługa to o dwa miejsca mniej do zmiany.
- Podzielone przed rozbudową: nadzorca (`logi.c`), Pliki (`przyciski.c`), skarbiec (`obiekty.c`, `haslo.c`).
- Kanał Plików do nadzorcy (fd 6) obsługuje prośby o pendrive i o dekoder w jednym miejscu; wspólne skalowanie obrazów
  (`k1_skaluj`) dla dekodera i ekranu.
- Słownik: usunięty podwójny wpis „okno wyboru pliku”; nowe pojęcia: dekoder (usługa), podgląd, tapeta ze zdjęcia.
- Przegląd „Tymczasowe”: manifest formatu 1 zostaje do 0.9.0 — oprócz aktualizacji z 0.6.x sprawdza on przy
  instalacji pliki startowe (shim, GRUB), więc najpierw trzeba to sprawdzanie zastąpić. Przeniesienie starych notatek —
  do 0.9.0 (bez zmian).

### Testy
- Host: `test_dokumenty`, `test_fat`, `test_dekoder` (obrazy z Pillow, uszkodzone, EXIF), `test_instalator`
  (powiększanie GPT, sfdisk czyta wynik), `test_komunikat` (wszystkie nowe komunikaty); fuzzing `fuzz_dokument`,
  `fuzz_fat`, `fuzz_pendrive`, `fuzz_dekoder`.
- QEMU: `test-pliki.sh` (foldery, Kosz, Notatki na plikach, otwieranie, okno wyboru), `test-pendrive.sh` (wirtualny
  pendrive USB ze zdjęciami: import, podgląd JPEG/PNG, uszkodzony JPEG, tapeta na zrzucie i po ponownym starcie, wyjęcie,
  NTFS), `test-m5.sh` (obraz na większym pendrivie: K1-DANE 64 → 576 MiB przy pierwszym starcie, potem bez zmian).

## Wersje 0.1–0.7 — 2026-11-06 – 2026-11-09

Pierwsze wydania K1, w skrócie. Szczegóły i uzasadnienia — ADR 0001–0028 (`docs/adr/README.md`).

- **0.1–0.4 — podstawy:** jądro Linux z własną, minimalną konfiguracją (bez modułów, swapu i terminali; lockdown,
  Landlock, Yama), `k1-initramfs` i PID 1 (ADR 0001–0005); ekran (DRM/KMS) i wejście; nadzorca usług i klatka dla
  każdej usługi — własny UID, bez capabilities, seccomp, Landlock, cgroup, restart po awarii (ADR 0006, 0007); pulpit,
  okna, aplikacje Zegar, Notatki i Ustawienia, obraz ISO do maszyny wirtualnej (ADR 0008, 0009).
- **0.5 — dane i sprzęt:** przegląd bezpieczeństwa, wybór rozdzielczości, aplikacja Zasoby (ADR 0011, 0012); dyski
  SATA/NVMe i USB (ADR 0013, 0014); skarbiec — zaszyfrowane dane na partycji K1-DANE, obraz na pendrive z miejscem na
  dane (ADR 0015, 0016); hasło i ekran logowania (ADR 0017); Instalator na dysk (ADR 0018).
- **0.6 — fundament i podpisy:** zdarzenia jądra zamiast odpytywania, historia baterii (ADR 0019); podpisane wydania,
  rdzeń sprawdzany przez dm-verity, Instalator odmawia starszych i niepodpisanych wersji (ADR 0021).
- **0.7 — bezpieczne aktualizacje i pulpit:** miejsca A/B z wycofaniem nieudanej wersji, Secure Boot z kluczem K1
  (ADR 0022); porządki w kodzie (ADR 0023); Kalkulator; ikony na pulpicie, menu pod prawym przyciskiem, przypinanie
  na pasku (ADR 0026, 0028).
