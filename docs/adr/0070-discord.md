# 0070. Discord: program startowy w strefie, paczka od producenta, HTTP CONNECT w przekaźniku

- Status: Przyjęty; wdrożony w 0.14.0 (krok 3)
- Data: 2026-12-02
- Dotyczy: ADR 0064 (aplikacje ze Sklepu: pkt 5 — zamkniętych aplikacji nie rozpowszechniamy, pkt 7 — pamięć na start),
  ADR 0066 (wiersz aplikacji, obraz bazowy, warstwa w skarbcu, katalog Sklepu), ADR 0043 (przeglądarka w strefie,
  łącznik — Raptor Bridge), ADR 0032 (Wuffs), ADR 0020 (strefy); plan `docs/archiwum/PLAN-0.14.0.txt`, krok 3, luki L10–L13,
  decyzje D4, T7–T9

## Kontekst
Krok 3 planu 0.14.0: pierwsza prawdziwa aplikacja ze Sklepu — Discord. Plików Discorda nie wolno nam rozpowszechniać
(ADR 0064 pkt 5), więc warstwa aplikacji w Sklepie ma tylko biblioteki, a sam Discord pobiera nasz program w strefie od
producenta. Plan zakładał (NIEPEWNE), że paczka Linuksa to pełna aplikacja w tar.gz (~100 MB), a strefa musi ją
rozpakować i podmieniać przy każdej nowej wersji.

Co ustaliliśmy próbą (2026-12-02, kontener; hosty discord.com, updates.discord.com, stable.dl2.discordapp.net dodane do
środowiska na czas pracy):
- `https://discord.com/api/download?platform=linux&format=tar.gz` przekierowuje dwa razy:
  `…/api/downloads/distributions/app/installers/latest?…` → `https://stable.dl2.discordapp.net/distro/app/stable/linux/x64/<wersja>/Discord.tar.gz`
  (wersja w adresie, np. 1.0.171).
- Od wersji 1.0.x **paczka jest mała** (4,6 MB, 7 plików: program uruchamiający `discord`, `updater_bootstrap`,
  `launcher.conf`, ikona, skrypt i plik `.desktop`). Instalator Discorda (Rust) sam pobiera właściwą aplikację (Electron)
  z `updates.discord.com` do `~/.config/discord` i sam ją aktualizuje.
- Instalator ma własne okno („Discord Setup”, winit + wl_shm), potem okno startowe („Discord Updater”) i główne okno
  Discorda — wszystkie rysują się w naszym kompozytorze strefy (stanowisko: `scripts/stanowisko.sh` z
  `testy/stanowisko/discord.py`, zrzut ekranu logowania). Electron 37.6 z wydania na GitHubie (`testy/stanowisko/electron.py`):
  okno, kliknięcia, pisanie, menu kontekstowe (`xdg_popup`) — tymi samymi interfejsami, co Firefox.
- Instalator Discorda (reqwest) zna tylko proxy HTTP (CONNECT) — nie SOCKS5; Discord sam rozwiązuje nazwy (w strefie nie
  ma DNS — tylko przekaźnik).
- Discord łączy się z wieloma hostami: discord.com, updates.discord.com, *.discordapp.net, remote-auth-gateway.discord.gg
  (logowanie kodem QR), gateway, CDN, sentry.io…
- Pamięć (stanowisko, PSS procesów Discorda): instalator ok. 400 MiB, ekran logowania ok. 530 MiB.

## Decyzja
1. **T7 — program startowy aplikacji w strefie** (`src/strefa/gosc/aplikacja.c`, `aplikacja_paczka.c`): tabela
   `K1_APL_STREFY` (zasada czytelności 5; dziś jeden wiersz — Discord): obraz wiersza `K1_STREFY`, adres najnowszej paczki,
   hosty, na które mogą prowadzić przekierowania, nazwa pliku paczki, jej folder, program w niej, plik ustawień pisany raz,
   czas na zamknięcie. Którą aplikacją jest strefa, mówi VMM (`k1.aplikacja=<obraz>` z wiersza — nazwa z tabeli K1, nigdy
   od gościa). Przy każdym starcie, w sesji jak przeglądarki (`sesja.c`, `sesja_petla.c` — wydzielone z `przegladarka.c`):
   - **numer wersji z adresu**: przekierowania odpowiedzi śledzimy sami (curl przez przekaźnik, bez `-L`), każde
     sprawdzone — https, host z wiersza albo jego subdomena, znaki adresu; ostatni adres kończy się
     `/<wersja>/<plik>`, wersja to cyfry i kropki;
   - paczkę pobieramy **tylko, gdy wersja jest inna** niż na dysku strefy (Discord pamięta — dysk w skarbcu); bez
     odpowiedzi producenta — wersja z dysku; **pierwszy start bez sieci** — ekran startu K1 mówi „Discord potrzebuje
     internetu przy pierwszym uruchomieniu”, program pyta znowu co 10 s;
   - **czytnik paczki** (`rozpakuj.c`, `gzip.c`): gzip przez Wuffs (już w K1 — ADR 0032), tar czytany własnym, ostrym
     kodem: jeden folder na górze, tylko foldery i zwykłe pliki, nazwy bez `.`, `..` i `/` na początku, folder pliku musi
     przyjść wcześniej, bez powtórzeń, limity; najpierw sprawdzenie całości, potem zapis — z złej paczki nic nie trafia na
     dysk. Rozpakowana obok starej (`nowa`), zamiana jednym `rename`, plik `wersja` na końcu. Test `test_rozpakuj` (dobre
     i złe paczki, prawdziwa paczka Discorda przeczytana), fuzzing `fuzz_rozpakuj`.
   - Nowe wersje samego Discorda daje jego własny instalator (zostaje — ADR 0064 pkt 5: „swoje moduły Discord pobiera
     sam”); nasz program podmienia tylko paczkę z discord.com, gdy ta się zmieni. `SKIP_HOST_UPDATE` nie jest potrzebne.
   - Plik ustawień pisany raz: `MINIMIZE_TO_TRAY: false` — strefa nie ma zasobnika, więc zamknięte okno zostawiłoby
     Discorda działającego bez okna.
   - **Postęp rysuje K1**, nie gość: wiersze `etap pobieranie N` i `etap bez-sieci` do VMM-a; ekran startu strefy
     (`src/strefa/okno.c`) pokazuje „Pobieram: Discord… N %” z paskiem. Dalsze pobieranie (instalator Discorda) ma własne
     okno Discorda.
2. **T8 — kompozytor strefy bez zmian.** Electron i instalator Discorda nie potrzebują nic ponad `K1_INTERFEJSY`.
   Piaskownica Chromium działa w strefie (jądro strefy ma `USER_NS`, a `gosc` ustawia korzeń jak `switch_root` — dla jądra
   to nie chroot); na stanowisku (zwykły chroot) — `--no-sandbox`, tylko tam.
3. **T9 — internet, nie lista hostów** (zgoda `INTERNET`, jak sesja przeglądarki: reguła D3 — bez sieci lokalnej).
   Lista hostów Discorda jest długa i zmienna (bramka logowania QR, CDN, sentry, osadzone filmy, hCaptcha); lista
   zepsułaby logowanie i podglądy linków, a granicą i tak jest strefa (jak dla stron w przeglądarce).
4. **HTTP CONNECT w przekaźniku strefy** (`src/strefa/przekaznik/http.c`): przekaźnik słucha też na `127.0.0.1:1081`,
   czyta `CONNECT host:port HTTP/1.x` i wysyła dalej **to samo zapytanie SOCKS5**, co przeglądarka — łącznik K1 sprawdza
   je jak każde (strona K1 bez zmian, ta sama granica zaufania); po odpowiedzi łącznika klient dostaje „200 Connection
   established” albo 502. Discord dostaje `HTTPS_PROXY=http://127.0.0.1:1081` (Chromium bierze to samo ze środowiska).
   Czysty parser, `test_przekaznik_http`, `fuzz_przekaznik_http` (pierwszy przebieg fuzzingu znalazł odczyt poza
   zapytaniem krótszym niż „CONNECT ” — poprawione przed scaleniem). Zwykłe `GET http://…` przez proxy — odmowa (400).
5. **Wiersz Discorda** w `K1_STREFY`: numer 7, profil 27 (`FILMY` 28, `POSREDNIK` 36), UID 306, warstwa „discord” na
   bazie, zgody internet i głośniki (mikrofon — krok 4), pamięta, **pamięć na start 768 MiB** (pomiar; decyzja właściciela
   2026-12-02 — ADR 0064 pkt 7 mówił 500; strefa rośnie ponad nią sama — balon i rozdzielacz, ADR 0044), kolor #5865F2,
   pochodzenie plików „z Discorda”. **Ikona (D4): logo Discorda** — decyzja właściciela 2026-12-02: „dostarczamy po
   prostu ich aplikację, więc ich logo”; jedyna wypełniona ikona K1 (sylwetka z wyciętymi oczami, `K1_IK_DISCORD`,
   wariant D ze szkiców).
6. **Warstwa Discorda w wydaniu:** tabela `strefy/discord.txt` (NSS, NSPR, SQLite, libXss, libXtst, libnotify — 6 pakietów,
   2 MiB; NSS sprawdzone `readelf -d` na Electronie; skrypty X11 `x11-common` i podobne pominięte), budowana przez
   `zbuduj-strefe.sh` jako `k1-sklep-discord.img` (zasób wydania), linia w katalogu Sklepu (`zbuduj-usb.sh`); które
   aplikacje — `scripts/aplikacje-sklepu.py` z tabeli `K1_STREFY` (wiersze `SKLEP` z tabelą pakietów). Robot odświeża
   `strefy/discord.txt` (lista `APLIKACJE` w `odswiez-strefe.py`, ADR 0066 pkt 6). Kafelek „Wkrótce” w oknie Sklepu (tymczasowy
   z kroku 2a) usunięty.

## Konsekwencje
- **Testy aplikacji poza kompletem** (decyzja właściciela 2026-12-02: „aplikacja, którą się pobiera — nie testujmy jej
  razem z całym systemem; ani żadnej innej nie wbudowanej”): `test-discord.sh` uruchamia czat pracujący nad Discordem,
  nie `scripts/testy.sh` ani CI. Testy części K1 pod nim (`test_rozpakuj`, `test_przekaznik_http`, fuzzing, `test-sklep`)
  zostają w komplecie.
- Prawdziwego Discorda CI nie uruchamia (konto, internet, ADR 0064). `scripts/test-discord.sh`: instalacja ze Sklepu,
  serwer testowy udaje discord.com, w paczce program „udający Discorda” (`testy/strefa/discord_probny.c`, mówi kodem
  wyjścia); NEGATYWNE: pierwszy start bez sieci, paczka z `..`, przekierowanie na obcy host, brak odpowiedzi — wersja z
  dysku; HTTP CONNECT przez przekaźnik i łącznik K1. Stanowisko z prawdziwym Discordem: `K1_DISCORD=… K1_PROXY=…`.
- Pierwszy start Discorda pobiera ok. 100 MB (instalator Discorda) na dysk strefy (dysk strefy, która pamięta, ma 2 GiB).
  Strefa, która zapomina, pobiera go przy każdym otwarciu.
- Discord to zamknięty program pobierany od producenta (RYZYKA): nie sprawdzamy jego treści, tylko HTTPS do discord.com;
  granicą jest strefa. Poprawki Electrona daje Discord, nie robot.
- Gdy Discord zmieni adres paczki albo jej układ, program startowy uruchamia wersję z dysku, a na nowym laptopie pokaże
  „potrzebuje internetu” — poprawka to zmiana wiersza `K1_APL_STREFY` w nowej wersji K1.

## Rozważane alternatywy
- **Pełna aplikacja w naszym obrazie** — prościej, ale łamie licencję (ADR 0064 pkt 5).
- **Wyłączenie aktualizacji Discorda (`SKIP_HOST_UPDATE`) i podmienianie wszystkiego naszym programem** — Discord 1.0.x
  instaluje się sam; drugi mechanizm robiłby to samo gorzej.
- **`tar` z Debiana w warstwie** — obcy program na obcych bajtach bez naszych reguł nazw; własny czytnik jest mały i ma
  fuzzing.
- **SOCKS5 dla Discorda (ALL_PROXY)** — jego instalator go nie zna (reqwest bez SOCKS).
- **Lista hostów Discorda w łączniku** — patrz pkt 3.
- **Postęp rysowany przez gościa** — gość nie ma czcionek K1; ekran startu i tak rysuje VMM.
