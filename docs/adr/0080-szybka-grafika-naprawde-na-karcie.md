# 0080. Szybka grafika naprawdę na karcie: węzeł render dla programu sesji, karta ekranu dla stref, warstwa na amdgpu

- Status: Przyjęty; wdrożony w 0.15.5, korekta w 0.15.6 (niżej)
- Data: 2026-12-05
- Dotyczy: ADR 0049 pkt 7 (szybka grafika), ADR 0051 (bufory karty jako obraz okna, warstwa karty — dotąd tylko i915:
  **korekta**), ADR 0079 pkt 2 (karta szybkiej grafiki — „mocniejsza”: **korekta**); audyt właściciela „Raport Bug
  Hunting GPU Kons OS” z 2026-12-04 (punkty #1–#7)

## Kontekst
Właściciel mierzył grę w przeglądarce (Canvas 2D) na trzech laptopach: Zephyrus G14 (Radeon RX 6700S i Radeon 680M),
IdeaPad 110 (Intel HD 520) i X230 (bez szybkiej grafiki) — wszędzie ok. 40 klatek na sekundę, a Zasoby pokazywały 0 %
pracy karty. Audyt znalazł przyczyny; sprawdzone tu ze źródeł:

- **#1 — węzeł render tylko dla roota (potwierdzone, jądro 7.3).** Jądro strefy nie ma udev: `devtmpfs` daje każdemu
  węzłowi właściciela root i prawa 0600, jeśli podsystem w `devnode()` nie powie inaczej (`drivers/base/devtmpfs.c`),
  a `drm_devnode()` (`drivers/gpu/drm/drm_sysfs.c`) podaje tylko nazwę. Firefox działa jako użytkownik 1000 — przy
  `open("/dev/dri/renderD128")` dostawał EACCES i po cichu rysował procesorem (tak samo Mesa w nim i nasz sterownik VA).
  Test strefy (`gosc/grafika.c`) i kompozytor działają jako root, więc nic tego nie pokazało. Dźwięk miał ten sam problem
  i od 0.12.0 ma `chown` węzłów `/dev/snd` (`sesja.c`).
- **#2 — Zasoby mierzą kartę ekranu (potwierdzone).** `karta_pomiar.c` czytał `card<karta_ekranu_nr>`, a pośrednik
  grafiki dostawał „mocniejszą” kartę (ADR 0079 pkt 2) — na Zephyrusie inną.
- **#3 — `NO_CPU_ACCESS` i `mmap` buforów (w większości nie zachodzi).** Mesa 26.2.6: radeonsi nadaje
  `RADEON_FLAG_NO_CPU_ACCESS` tylko teksturom kafelkowym i zasobom `PIPE_RESOURCE_FLAG_UNMAPPABLE`
  (`si_buffer.c: si_init_resource_fields`), a `amdgpu_virtio_bo.c` daje blobowi `USE_MAPPABLE` zawsze, gdy tej flagi
  nie ma. Kompozytor strefy przyjmuje tylko bufory liniowe (`dmabuf.c`), więc ramki Firefoksa są mapowalne — kompozytor
  i ekran mogą je czytać. Zmiana niepotrzebna.
- **#4 — warstwa karty tylko na i915 (potwierdzone).** `warstwa.c` sprawdzał nazwę sterownika „i915”. Na Radeonie ekran
  czytał każdą ramkę okna procesorem — a bufor „mocniejszej” karty leżał w jej pamięci po drugiej stronie PCIe; odczyt
  procesora z takiej pamięci (WC) to najwolniejsza droga (setki MB/s; ramka 2560 × 1600 to 16 MB).
- **#5 — 60 Hz i brak potokowania w kompozytorze strefy, #6c — tylko bufory liniowe, #7 — narzut mostu.** Do pomiaru na
  sprzęcie (niżej, „Później”); z #7 tylko kopia próśb w pośredniku bajt po bajcie (`volatile`).
- **#6a — ustawienia Firefoksa.** Strefa nie ma szyny PCI: GfxInfo Firefoksa nie widzi karty i jego lista blokad może
  trzymać WebRender, Canvas 2D i WebGL na procesorze mimo `gfx.webrender.software = false`.

## Decyzja
1. **Węzły render karty dla programu sesji.** `gosc` przy szybkiej grafice (`k1.grafika=1`) daje
   `/dev/dri/renderD*` użytkownikowi sesji (`sesja_karta_dla_uzytkownika`, `src/strefa/gosc/sesja.c`) — tylko węzły
   render; `card0` (wyświetlacz, DRM master) zostaje kompozytora. Bez szybkiej grafiki węzeł zostaje roota (program i tak
   rysuje procesorem). W strefie jest jeden użytkownik, więc to nie otwiera nic nowego: węzeł render w strefie to most do
   pośrednika K1, który sprawdza każdą prośbę (ADR 0049, 0079). Test: tryb grafiki strefy próbnej otwiera węzeł jako
   użytkownik 1000 przed i po (`gosc/grafika.c`, `test-strefa.sh`).
2. **Karta szybkiej grafiki — najpierw karta ekranu (korekta ADR 0079 pkt 2).** `k1_karta_grafiki` wybiera spośród
   znanych rodzin najpierw kartę, do której podłączony jest ekran (`k1_wezel_grafiki.ekranu` — to samo urządzenie PCI co
   `karta_ekranu_nr`), potem jak dotąd: silniejsza rodzina, więcej własnej pamięci, niższy numer. Powód: bufor karty
   ekranu idzie na warstwę karty bez kopii (pkt 4); bufor drugiej karty musiałby przejść przez PCIe (procesorem — dziś,
   albo przez PRIME do pamięci wspólnej — „Później”). Radeon osobny śpi (D5 planu 0.14.8: bateria). Na laptopie z jedną
   kartą nic się nie zmienia. Ekran na karcie nieznanej rodziny albo jeszcze nieznany — jak dotąd, mocniejsza. Przełącznik
   BIOS-u „tylko karta osobna” (MUX) daje ekran Radeonowi osobnemu — wtedy strefy dostają jego.
3. **Zasoby mierzą kartę szybkiej grafiki** (`karta_pomiar.c: mierzona()` → `karta_grafiki` → `cardN` tego samego
   urządzenia, `karta_nr_dla_render`); bez niej — kartę ekranu jak dotąd.
4. **Warstwa karty na amdgpu.** Sterowniki z warstwą — tabela `STEROWNIKI_WARSTWY` w `src/ekran/warstwa.c` (i915,
   amdgpu). Wszystkie zabezpieczenia zostają: bufor, którego karta nie przyjmie (`ADDFB2`, `TEST_ONLY`), składa procesor;
   zatwierdzenie odrzucone w biegu wyłącza warstwę na dobre (log raz).
5. **Firefox z szybką grafiką: WebRender, Canvas 2D i WebGL na karcie wymuszone** (`gfx.webrender.all`,
   `gfx.canvas.accelerated`, `gfx.canvas.accelerated.force-enabled`, `webgl.force-enabled` — wszystkie cztery są
   w `libxul.so` Firefoksa 153.8.0esr strefy); bez szybkiej grafiki — wyłączone. `user.js` pisany przy każdym starcie.
6. **Kopia próśb w pośredniku jednym `memcpy`** (`posr_prosby`): każdy bajt okna dalej czytany raz, sprawdzana i
   wykonywana tylko kopia.

## Konsekwencje
- Pierwszy raz Firefox naprawdę rysuje kartą (IdeaPad, Zephyrus) — także Mesa w strefie i most do pośrednika pracują
  pierwszy raz na prawdziwych prośbach Firefoksa. Testy CI tego nie pokażą (QEMU nie ma karty Intela ani Radeona;
  przeglądarki CI nie testuje — decyzja właściciela 2026-11-17): sprawdza właściciel na sprzęcie (`DO_ZROBIENIA.txt`,
  punkt 4, „Nowe w 0.15.5”) — `about:support`, Zasoby, raport. Gdyby karta zawiodła, przełącznik „Szybka grafika i filmy”
  (Ustawienia → Przeglądarka) wraca do procesora.
- Na Zephyrusie strefy rysują Radeonem 680M, nie RX 6700S: mniej mocy niż karta osobna, ale bez kopii ramki przez PCIe.
- `k1_wezel_grafiki` ma nowe pole; test `test_karty` (Zephyrus z ekranem na 680M i z MUX, Intel + Radeon, ekran na
  nieznanej karcie).

## Korekta 0.15.6 — pierwsze prawdziwe prośby Mesy (IdeaPad)
Na IdeaPadzie z 0.15.5 okno przeglądarki zostawało na zawsze na „Uruchamiam…”. Raport: `K1-POSREDNIK: prośba 208
(zasób 1) odrzucona: -3 po 0` — pierwsza prośba Firefoksa wymagająca odpowiedzi (zapytanie o kartę) odrzucona, a odmowa
była ciszą: Mesa czeka na każdą prośbę z odpowiedzią (`vdrm_send_req(…, sync)`), więc Firefox nie narysował pierwszego
obrazu. Przyczyna: pole `pad` próśb mostu, którego Mesa nie ustawia (buduje prośbę na stosie), a K1 żądał tam zera.
Program testowy strefy pisał prośby „jak Mesa”, ale zerował wszystko — prawdziwa Mesa nie rozmawiała z pośrednikiem
nigdy przed 0.15.5 (Firefox nie miał dostępu do karty).
1. **`pad` próśb mostu nieczytany** (`K1_POSR_PAD`: `IOCTL`, `QUERY`, `GEM_CREATE`, `GEM_CREATE_EXT`, `BUSY`) — tak jak
   w virglrendererze; nigdzie nie trafia do jądra. Pola struktur jądra w prośbach (Mesa je zeruje) sprawdzane jak dotąd.
2. **Odmowa K1 z odpowiedzią:** prośba odrzucona przez sprawdzenie albo przez pośrednika (nic z niej nie zrobiono) dostaje
   odmowę jak od jądra (i915 `ret` = `EINVAL`, amdgpu `−EINVAL`) i swój `seqno`; strumień idzie dalej. Zły nagłówek dalej
   zatrzymuje strumień. Każda przyszła niezgodność z Mesą da błąd w programie strefy (zwykle powrót do rysowania
   procesorem), nie wieczne czekanie; log pośrednika podaje numer polecenia.
3. Testy: `test_posrednik` — prośby z „śmieciami” tam, gdzie Mesa ich nie ustawia; `t_posrednik` i `test-strefa` —
   odrzucona prośba dostaje odmowę i swój numer.

## Później
- Test mostu i915 z prawdziwą Mesą (iris + intel-virtio) przeciw pośrednikowi na hoście albo w strefie próbnej — żeby
  różnicę między programem testowym a Mesą widział test, nie właściciel (0.15.6, ta sama luka co #7 dla amdgpu).
- Karta osobna dla stref przez PRIME: bufor Radeona osobnego w pamięci wspólnej (GTT), warstwa na karcie ekranu — dla
  gier, które potrzebują pełnej mocy; wybór karty w Ustawieniach.
- #5: odświeżanie ekranu K1 (120/144 Hz) do strefy (EDID, `wl_output`, `KLATKA_MS`), czekanie na płot karty bez
  zatrzymywania kompozytora (`VIRTGPU_WAIT` w `wl_surface.commit`), `wl_callback.done` według ramki K1; tapeta pod
  nieprzezroczystym oknem strefy bez kopii (`ekran/scena.c`) — po pomiarze na sprzęcie z #1.
- #6c: modyfikatory kafelków i DCC w `linux-dmabuf` (dziś tylko liniowe) — gdy warstwa na amdgpu działa.
- #7: test mostu amdgpu z prawdziwą Mesą radeonsi (dziś tylko format próśb na hoście) i jego narzut (4 wywołania
  `syncobj` na `CS_SUBMIT`) — po logach `K1-POSREDNIK` z Zephyrusa.
