# 0066. Obraz bazowy, warstwa aplikacji i zgody w wierszu strefy

- Status: Przyjęty; wdrożony (plan 0.14.0: krok 1a — punkty 1–3, T1–T3; krok 1b — punkt 4, T4, obraz aplikacji w skarbcu;
  krok 2a — punkt 5, T5, T6, katalog i okno Sklepu; krok 2b — punkt 6, aktualizacje obrazów w tle, Ustawienia →
  Aplikacje, robot)
- Data: 2026-11-29
- Dotyczy: ADR 0064 (aplikacje ze Sklepu: pkt 3 — wiersz w kodzie K1, pkt 8 — obraz bazowy), ADR 0050 (obraz przeglądarki
  w miejscu A/B), ADR 0042 (VMM strefy, urządzenia virtio), ADR 0043 (przeglądarka w strefie, łącznik), ADR 0046 (strefa
  pobierania), ADR 0047 (robot — tabele pakietów), ADR 0054 i 0065 (dźwięk, mikrofon strefy); plan `docs/archiwum/PLAN-0.14.0.txt`,
  krok 1, luki L1–L5

## Kontekst
Do 0.13.5 każda strefa ma jeden obraz (SquashFS z drzewem dm-verity): przeglądarka — pełny Debian 13 (133 pakiety,
135 MiB w miejscu A/B), strefa próbna — mały obraz w rdzeniu obrazu testowego. Co strefa może, wynikało z innych kolumn:
sieć ma każda strefa z oknem (strefa pobierania — tylko hosty wydań), dźwięk — każda z oknem, mikrofon — każda sesja
z przełącznikiem. Aplikacja ze Sklepu (Discord, krok 3) potrzebuje: własnego wiersza z jawnymi zgodami (ADR 0064 pkt 3),
małej warstwy na wspólnej bazie (pkt 8) i — przy wielu strefach — bez podwójnej pamięci podręcznej.

## Pomiar (2026-11-29, kontener, obraz przeglądarki 134 MiB, odczyt całości po 1 MiB)
Urządzenie loop nad plikiem obrazu — tak jak obraz strefy dziś (nadzorca: loop nad partycją K1-EFI, nad nim dm-verity,
VMM czyta urządzenie `pread`). Przyrost `Cached + Buffers` w `/proc/meminfo`:

| Loop | Odczyt | Przyrost |
|---|---|---|
| zwykły (dziś) | zwykły (dziś) | **+271 MiB** — każdy blok dwa razy: urządzenie i plik pod nim |
| zwykły | `O_DIRECT` | +136 MiB |
| `LO_FLAGS_DIRECT_IO` | zwykły | +136 MiB |
| `LO_FLAGS_DIRECT_IO` | `O_DIRECT` | **+1 MiB** |

W strefie te same bloki trzyma jeszcze pamięć podręczna gościa — dziś każdy odczytany blok obrazu był w pamięci trzy
razy, a pamięć K1 liczy się do klatki strefy, która czytała pierwsza.

## Decyzja
1. **T1 — wiersz aplikacji to wiersz `K1_STREFY`.** Aplikacja ze Sklepu ma wszystko, co sesja przeglądarki (numer,
   profil, UID, klatka, ramka, kolor, trwałość, pamięć, menu, dekoder filmów i pośrednik z wiersza); osobna tabela
   powtórzyłaby te kolumny. Wiersz dostaje kolumny:
   - **`baza`** — obraz bazowy („baza”; „” — kolumna `obraz` to cały obraz: strefa próbna); kolumna `obraz` jest wtedy
     **warstwą aplikacji** („przegladarka”; „” — sama baza: strefa pobierania);
   - **`zgody`** — bity z jednej tabeli `K1_ZGODY` (`src/wspolne/k1_uslugi.h`): `INTERNET` (Raptor Bridge, reguła D3),
     `HOSTY` (tylko `K1_HOSTY_POBIERANIA` — strefa pobierania), `GLOSNIKI` (klient usługi dźwięku), `MIKROFON` (może
     słyszeć mikrofon — przy sesji i tak z przełącznikiem). Sesje przeglądarki i strefa próbna: internet, głośniki,
     mikrofon; strefa pobierania: hosty. Skąd obraz (wydanie / Sklep) i opis do Sklepu — kolumny kroku 1b, gdy będzie
     pierwszy wiersz ze Sklepu.
   Zgodę sprawdzają dwa miejsca: nadzorca (gniazdo tylko dla strefy z `INTERNET` albo `HOSTY` — inaczej
   `STREFA_ODMOWA` z powodem `K1_STREFA_ODM_ZGODA`; kanał usługi dźwięku tylko dla `GLOSNIKI`; mikrofon tylko dla
   `MIKROFON`) i drugi raz strona, która może je sprawdzić sama (łącznik VMM-a — `lacznik_cel` po zgodach; usługa dźwięku
   zamyka kanał strefy bez `GLOSNIKI` i nie daje słuchać bez `MIKROFON`). Obraz zgód nie przynosi.
2. **T2 — obraz bazowy + warstwa, złożone w gościu przez overlayfs.** Dwie tabele pakietów: `strefy/baza.txt` (biblioteki,
   których potrzebuje okno aplikacji GTK: GTK 3, ALSA, D-Bus jako biblioteka, X11/XCB, fontconfig z czcionkami; curl
   i certyfikaty strefy pobierania; libdrm, libva — 128 pakietów, 38 MiB z drzewem) i `strefy/przegladarka.txt` (Firefox,
   polski interfejs i trzy biblioteki tylko jego: libvpx, libevent, NSPR — 97 MiB z drzewem). W bazie są też nasze
   programy w strefie (`gosc` jako `/init`, kompozytor, przekaźnik, agent, Mesa, sterownik VA), w warstwie — ustawienia
   Firefoksa i nasz FFmpeg. Razem tyle co dawniej (135 MiB); każda następna aplikacja niesie już tylko swoją warstwę.
   - Pakiety rozwiązuje `scripts/odswiez-strefe.py` po kolei: najpierw baza, potem warstwa bez tego, co ma baza. Pierwszy
     podział dał dokładnie te same pakiety i wersje co jedna tabela przed nim.
   - Budowa (`scripts/zbuduj-strefe.sh`) przerywa, gdy ten sam plik jest w bazie i w warstwie, gdy warstwa ma `/bin`,
     `/lib`… (zasłoniłaby dowiązania bazy) albo zmienia spisy zrobione w bazie (typy plików, moduły obrazków GTK,
     schematy GSettings, certyfikaty).
   - Oba obrazy leżą w miejscu A/B zaraz za k1.efi, w kolejności `K1_OBRAZY_STREF` (`scripts/wspolne.sh`): baza, potem
     warstwa. Wiersz skrótu w rdzeniu dostał czwartą liczbę — bajty obrazów za nim w miejscu (`k1_obraz_strefy.h`);
     nadzorca znajduje i sprawdza każdy osobno (dm-verity, jak dotąd). Format miejsca, paczki i manifestu bez zmian:
     K1 0.13.x pobiera i instaluje nową wersję starym programem zapisującym, „Wróć” wraca do starego obrazu.
   - VMM: baza na fd 6 jak dotąd (dysk `/dev/vda`, korzeń gościa), warstwa na nowym **fd 11** (miejsca 8–10 dostają
     wtedy `/dev/null`) jako drugie urządzenie virtio-blk `WARSTWA` z identyfikatorem `k1-strefa-warstwa` — tylko gdy
     strefa ma warstwę. Wiersz z warstwą bez fd 11 nie startuje (aplikacji by nie było).
   - Gość (`src/strefa/gosc/warstwa.c`, przed wszystkim innym): warstwa na `/warstwa`, overlayfs `lowerdir=/warstwa:/`
     tylko do odczytu na `/korzen`, `/proc`, `/sys`, `/dev` przeniesione, nowy korzeń (jak `switch_root`). Jądro strefy:
     `OVERLAY_FS`, bez `OVERLAY_FS_REDIRECT_ALWAYS_FOLLOW` (nasze warstwy nie mają przekierowań). Dysk sesji gość szuka
     po identyfikatorze `k1-strefa-dane`, nie jako `/dev/vdb`.
   - Odrzucone: jeden obraz z bazą i warstwą sklejonymi przy budowie (każda aplikacja niosłaby bazę — ADR 0064 pkt 8);
     składanie w VMM-ie na poziomie bloków (system plików nie składa się z bloków); wiązanie warstwy na `/usr` i `/etc`
     zamiast nowego korzenia (pakiety piszą też gdzie indziej).
3. **T3 — obrazy czytane z pominięciem pamięci podręcznej K1.** Loop obrazu strefy z `LO_FLAGS_DIRECT_IO`
   (`k1_loop_podlacz`, parametr — rdzeń w initramfs bez zmian; gdzie jądro nie może, samo pomija flagę), VMM czyta
   urządzenia dm-verity z `O_DIRECT` (ustawione `fcntl` na otrzymanym deskryptorze; odczyt przez jeden wyrównany bufor,
   z zaokrągleniem do bloków 4 KiB — także prośby złośliwego gościa) i mówi gościowi o blokach 4 KiB
   (`VIRTIO_BLK_F_BLK_SIZE`). Plik, który nie umie `O_DIRECT` (obraz strefy próbnej w rdzeniu), czytany jak dotąd. Nadzorca
   czyta pierwszy blok urządzenia wyrównanym buforem (flaga `O_DIRECT` jest otwartego pliku, wspólnego z VMM-ami).
   Skutek: blok obrazu jest w pamięci raz — w strefie, która go czyta; zamknięta strefa nie zostawia w K1 nic.
   Koszt: drugi start przeglądarki po zamknięciu czyta obraz znowu z dysku (dotąd — z pamięci K1, której i tak potrzebuje
   druga sesja i reszta K1). Wspólne strony bazy w pamięci między strefami (DAX, virtio-pmem) — „Później” (ADR 0064 pkt 8,
   plan punkt 6).
4. **T4 (krok 1b) — obraz aplikacji ze Sklepu w skarbcu, drzewo skrótów sprawdzane w VMM-ie.** Wiersz dostaje kolumny
   **`zrodlo`** (`WYDANIE` — obraz z wydaniem K1: miejsce A/B, rdzeń; `SKLEP` — **aplikacja ze Sklepu**) i **`opis`** (do
   Sklepu). Warstwa aplikacji ze Sklepu nie mieści się w miejscu A/B i zmienia się niezależnie od wydania — leży w skarbcu:
   - **Format bez zmian**: ten sam obraz co w miejscu A/B (SquashFS, za nim drzewo dm-verity: `veritysetup
     --no-superblock`, bloki 4 KiB, SHA-256, sól `K1_VERITY_SOL`) — jedno narzędzie budowy, jeden format wszędzie. W skarbcu
     pocięty na kawałki po 1 MiB: obiekty `K1_OB_OBRAZ + i` właściciela = profil wiersza strefy; potem obiekt
     `K1_OB_OBRAZ_SKROT` — linia obrazu (`k1_obraz_strefy.h`), który zainstalowano: zapisywany na końcu, usuwany na początku.
   - **Kto pisze**: tylko nadzorca, własnym **kanałem obrazu** do skarbca (`SKARB_KLIENT` e = `K1_SKARB_KL_OBRAZ`, uid 0;
     kanał nie nazwie niczego poza obiektami obrazu). VMM strefy obraz tylko czyta (zapis i usunięcie od niego: odmowa),
     aplikacja K1 nie widzi go wcale. Nadzorca bierze bajty od strefy pobierania (para gniazd jak dla programu zapisującego
     aktualizacji) i tnie je na kawałki, nie czytając ich jako niczego: format sprawdza dopiero VMM (nadzorca bez klatki
     nie rozbiera obcych bajtów). Zgadza się tylko długość: dokładnie bajty obrazu i stopka strefy (16 B); gniazdo czytane
     znowu dopiero po potwierdzeniu poprzedniego kawałka (strefa czeka, nadzorca nie trzyma więcej niż 1 MiB).
   - **Skąd skrót główny**: z linii, za którą ręczy podpisany K1 — w kroku 1b `/rdzen/strefy/<obraz>.sklep` w rdzeniu obrazu
     testowego, od kroku 2 z podpisanego katalogu Sklepu; nadzorca daje ją VMM-owi (fd 12, zapieczętowany memfd), nigdy
     z samego obrazu. VMM dostaje na fd 11 kanał do skarbca zamiast pliku warstwy.
   - **VMM sprawdza sam** (`src/strefa/drzewo.c`, czysty kod z testem przeciw obrazom z `veritysetup` i fuzzingiem;
     `warstwa_skarb.c`): przed gościem linia zainstalowana = linia od K1 (inaczej „nie jest zainstalowana” —
     `K1_STREFA_BRAK_OBRAZU`), całe drzewo do pamięci (dla 1 GiB danych 8 MiB) i każdy blok skrótów sprawdzony od skrótu
     głównego; potem każdy kawałek ze skarbca blok po bloku, zanim gość dostanie z niego bajt (4 kawałki w pamięci, osobny
     wątek jak dysk strefy). Zły blok, złe drzewo albo brak kawałka — koniec maszyny z nowym kodem
     `K1_STREFA_KONIEC_OBRAZ` (9); nadzorca wtedy usuwa obraz, pulpit mówi „Obraz tej aplikacji na dysku był uszkodzony,
     więc K1 go usunął”. Skarbiec zablokowany albo psujący się to nie zły obraz: gość dostaje błąd odczytu, obraz zostaje.
   - Odrzucone: skarbiec daje obraz jako urządzenie dla dm-verity jądra (skarbiec ma swój zaszyfrowany format, nie
     urządzenie blokowe — trzeba by ublk/nbd: nowa powierzchnia w jądrze); sprawdzanie całego obrazu przy instalacji
     zamiast przy odczycie (blok zmieniony potem na dysku przeszedłby niezauważony; dm-verity też sprawdza przy odczycie);
     nadzorca sprawdzający drzewo (root bez klatki — mniej kodu na obcych bajtach).
   - Pierwszy wiersz ze Sklepu: **aplikacja próbna** (strefa 6, tylko obraz testowy, bez żadnej zgody: test-sklep sprawdza,
     że nie ma sieci i dźwięku). Nowy profil strefy (właściciel danych) wziął 25 — profile dekoderów filmów i pośredników
     (bez danych) przesunęły się: `FILMY` 26, `POSREDNIK` 33.
5. **T5, T6 (krok 2a) — katalog Sklepu i okno Sklepu** (decyzje właściciela 2026-11-29: D1: A — osobne okno „Sklep” w menu
   Start; D2: B — szkic „Kafelki”, zainstalowana aplikacja w menu Start i na dolnym pasku, do odpięcia; D3: A — „Usuń”
   pyta „Usuń też dane aplikacji”, domyślnie odznaczone):
   - **T5: osobny plik `k1-sklep.bin`** w każdym wydaniu, obok ogłoszenia (`k1_sklep.h`): wersja wydania z obrazami,
     skrót obrazu bazowego, czas podpisu, po 128 B na aplikację — numer strefy i **linia obrazu**; podpis kluczem wydań.
     Nie część ogłoszenia: ogłoszenie formatu 1 nie może się zmienić (K1 do 0.12.x), a formatu 2 czyta program
     zapisujący przy każdej aktualizacji — katalog zmienia się z innego powodu (obrazy aplikacji) i niesie inne pola.
     **Obrazy leżą jako zasoby wydania na GitHubie** (`k1-sklep-<obraz>.img`, limit 2 GiB na plik, obraz najwyżej 1 GiB):
     adres K1 składa z wersji z katalogu i nazwy obrazu z wiersza (`download/k1-v<w>/k1-sklep-<obraz>.img`), więc hosty
     strefy pobierania (`K1_HOSTY_POBIERANIA`) bez zmian i żaden tekst z sieci nie trafia do adresu.
   - **Ta sama droga co ogłoszenie formatu 2 (ADR 0056):** pobiera strefa pobierania (`latest/download/k1-sklep.bin`),
     sprawdza program zapisujący w swojej klatce — nowy tryb `K1_INST_SIEC_SKLEP` (fd 4 katalog ze stopką strefy, fd 5
     `/dev/null` — bez dysku, fd 6 memfd: czas serwera i przyjęty katalog): podpis kluczem wydań (wersja deweloperska —
     bez podpisu tylko w teście Sklepu), format, świeżość (7 dni od podpisu według czasu serwera HTTPS). „Ogłoszenie
     dnia” podpisuje go co dzień od nowa (`wydanie odswiez-sklep`). **Zwłoka obrazu:** obraz, który K1 widzi pierwszy raz,
     czeka 20 minut; dopiero następny katalog, który wciąż go ma, pozwala go zainstalować (`k1_sklep_zwloka`, czysta).
   [korekta: ADR 0074 — od 0.14.6 bez zwłoki: obraz z przyjętego katalogu od razu]
     Co K1 widział, nadzorca trzyma w pamięci — po restarcie niezainstalowany obraz czeka od nowa (rzadkie; trwałe
     „widziane” przyjdzie z aktualizacjami obrazów, krok 2b). Nadzorca czyta tylko katalog przyjęty przez program
     zapisujący, tym samym parserem (fuzzing). Sprawdza: 60 s po sieci i co 6 h, przy otwarciu okna (gdy ostatnio ponad
     10 min temu), po zwłoce; po nieudanym — za 10 min.
   - **T6: zgodność z obrazem bazowym** [korekta: ADR 0073 — zamiast skrótu bazy jej **zgodność** (Debian 13 i nazwy
     pakietów bazy); skrót zmieniał się przy każdym wydaniu] — w katalogu skrót główny bazy, do której zbudowano obrazy; inny niż baza tego K1
     (`/rdzen/strefy/baza.skrot`) — aplikacja czeka na aktualizację K1 („Potrzebna nowsza wersja K1”). Bez nowych numerów:
     skrót jednoznacznie nazywa bazę.
   - **Zainstalowane po starcie:** nadzorca czyta raz ze skarbca linię każdej aplikacji ze Sklepu (spis, kanałem obrazu)
     i tę linię daje VMM-owi (fd 12) — przyszła z podpisanego katalogu przy instalacji i pisze ją tylko nadzorca, więc
     aplikacja startuje też bez sieci; linia `.sklep` w rdzeniu obrazu testowego (krok 1b) zniknęła.
   - **Okno Sklepu** — aplikacja K1 `sklep` (numer 10, profil 26, UID 209; `FILMY` 27, `POSREDNIK` 34), kanał
     `KANAL_SKLEPU`: od nadzorcy stan każdej aplikacji i katalogu, do nadzorcy tylko „Zainstaluj”, „Usuń” (z danymi albo
     bez) i „Otwórz” — nigdy katalog, obraz, adres ani ścieżka. Typy komunikatów (8 bitów) były wszystkie zajęte: w kroku 2a Sklep
     używał `STREFA_STAN` z obiektem 1 / 2; zaraz po nim (decyzja właściciela 2026-11-29) komunikat dostał wersję 2 —
     **typ ma 16 bitów** (wersja 1 B, długość 1 B, typ 2 B; nadal 32 B, `k1_komunikat.h`) i Sklep ma własne typy
     `SKLEP_STAN` (256) i `SKLEP_KATALOG` (257). Komunikaty nie wychodzą poza jeden działający K1 (wszystkie programy
     z jednego obrazu, nic ich nie zapisuje), więc wersja 1 nigdzie nie jest potrzebna — odbiorca ją odrzuca. Stan idzie też do gui: menu
     Start pokazuje aplikację ze Sklepu tylko zainstalowaną, po instalacji przypina ją do paska (raz), po usunięciu
     zdejmuje z paska i pulpitu.
   - **Ustawienia → Miejsce:** obrazy aplikacji to osobna część „Aplikacje” (`K1_CZESC_APLIKACJE`), już nie „Strefy”.
   - W kroku 2b: aktualizacje obrazów w tle (stary obraz do pierwszego udanego startu nowego), Ustawienia → Aplikacje,
     robot dla obrazów aplikacji.
6. **Krok 2b — aktualizacje obrazów aplikacji w tle, Ustawienia → Aplikacje, robot** (2026-12-02):
   - **Dwa miejsca obrazu w skarbcu** (`k1_ob_obrazu(m, i)`, m = 0, 1; miejsce 0 to obiekty z kroku 1b — bez zmiany
     formatu) i znacznik `K1_OB_OBRAZ_NOWY` (1 bajt: miejsce nowego obrazu, tylko w czasie pobierania i próby). Kolejność
     zapisów sprawia, że każdy stan po przerwie da się odczytać (czysta reguła `k1_sklep_miejsca`, `test_sklep`):
     aktualizacja — znacznik, linia nowego miejsca na końcu; zamiana — najpierw linia starego, potem znacznik; powrót —
     najpierw linia nowego. Kawałki usuwa się od ostatniego w dół, więc to, co zostaje, zawsze zaczyna się od kawałka 0.
     Po starcie nadzorca czyta linie i znacznik (`sklep_spis.c`) i sprząta po przerwanej pracy.
   - **Kiedy:** przyjęty katalog ma dla zainstalowanej aplikacji inną linię (ten sam obraz bazowy, po zwłoce 20 minut) i
     włączone jest „Sprawdzaj sam” (ADR 0046 — jedno ustawienie dla K1 i aplikacji). Pobiera strefa pobierania, jak przy
     instalacji; aplikacja działa w tym czasie ze starego obrazu.
   - **Pierwszy udany start = pierwszy obraz gościa w oknie.** Nowy typ komunikatu `STREFA_OBRAZ_W_OKNIE` (258, VMM →
     nadzorca, raz). Przy następnym otwarciu nadzorca daje VMM-owi linię nowego obrazu; VMM wybiera miejsce po linii
     (`warstwa_skarb.c` — format fd 11 i 12 bez zmian). Obraz w oknie → zamiana (stary usunięty); kod 9 albo 3 (zły obraz)
     i 6, 7 (awaria) przed obrazem → powrót do starego i ponowne otwarcie ze starym, bez okienka (użytkownik widzi swoją
     aplikację, nie błąd). Obraz po awarii nie jest pobierany znowu, póki katalog nie poda innego — w pamięci nadzorcy
     (rzadkie; po restarcie jedna próba więcej). Zamknięcie przez użytkownika przed obrazem i brak pamięci — nie liczą się.
   - **„Widziane” zwłoki zostaje w pamięci** (zapowiedź z pkt 5 odrzucona): po restarcie obraz czeka 20 minut od nowa —
     także nowy obraz zainstalowanej aplikacji; to tylko opóźnienie, aplikacja działa ze starego.
   - **Ustawienia → Aplikacje:** zakładka „Ze Sklepu” (tylko gdy coś jest zainstalowane — bez tego sekcja i jej zrzut
     wzorcowy bez zmian) z kartą każdej aplikacji: miejsce, zgody (tylko do odczytu), „Pamięta | Zapomina”, „Szybka grafika
     i filmy”, „Usuń…” z „Usuń też dane aplikacji” (D3: A). Ustawienia aplikacji ze Sklepu to te same ustawienia co sesji
     przeglądarki (`sesje.h`: `sesja_jest` — wpis w `K1Z2` bez nazwy); starszy K1 je pomija (zna tylko strefy z nazwą).
   - **Robot:** tabele warstw aplikacji ze Sklepu (`APLIKACJE` w `odswiez-strefe.py`) odświeża razem z bazą, każdą osobno;
     błąd jednej — Issue „robot” z jej nazwą, jej tabela bez zmian, reszta wydania idzie dalej (ADR 0064 pkt 6). Lista plików
     robota: `strefy/<tabela>.txt` (AGENTS.md, `robot.yml`). Obrazy aplikacji buduje wydanie z tabel (od kroku 3).
   - Odrzucone: jedno miejsce i pobieranie dopiero przy zamkniętej aplikacji (bez powrotu po złym starcie); kopiowanie
     nowego obrazu na miejsce starego po próbie (1 GiB zapisu drugi raz); osobna zgoda na aktualizacje aplikacji (dwa
     przełączniki robiące to samo); sprawdzanie „udanego startu” po czasie działania (aplikacja może działać bez okna).

## Konsekwencje
- Robot (ADR 0047) odświeża obie tabele (`scripts/robot.sh`) i może zmieniać `strefy/baza.txt`; lista plików robota
  w `robot.yml` i `AGENTS.md` ma ją także. Otwarty PR człowieka, który zmienia którąś z tabel, wstrzymuje robota (jak
  dotąd `strefy/przegladarka.txt`).
- Testy QEMU z rdzeniem na `/dev/vda` dostają po jednym dysku virtio na obraz (`uruchom-qemu.sh --obraz-strefy
  PLIK[,PLIK…]`, od adresu 0x1b); `test-strefa` psuje warstwę przeglądarki i sprawdza, że dobra baza obok niej jest
  przyjęta.
- Stanowisko (`scripts/stanowisko.sh`) dalej ma oba drzewa razem: `build/strefa-przegladarka`.
- (krok 1b) Obraz aplikacji ze Sklepu zajmuje miejsce w skarbcu (limit skarbca: 65 536 kawałków po 1 MiB — ADR 0034;
  najwyżej 1 GiB na aplikację); w Ustawieniach → Miejsce od kroku 2a osobna część „Aplikacje”.
  Drugi start aplikacji czyta obraz znowu ze skarbca (deszyfrowanie i drzewo — koszt procesora przy starcie, nie pamięci).
  Test: `scripts/test-sklep.sh` (instalacja, start, usunięcie, obraz obcięty, zmieniony blok danych i drzewa).
- (krok 2a) Każde wydanie ma `k1-sklep.bin` (do kroku 3 bez aplikacji); „Ogłoszenie dnia” odświeża go jak ogłoszenie.
  Aplikacja ze Sklepu jest gotowa do instalacji najwcześniej 20 minut po tym, jak K1 pierwszy raz zobaczył jej obraz.
  Opis: `docs/komponenty/sklep.md`; testy: `test_sklep`, `fuzz_sklep`, `test-sklep.sh` (katalog, zwłoka, okno Sklepu).
- (krok 2b) Aplikacja ze Sklepu może zajmować w skarbcu dwa razy tyle co jej obraz — przez czas między pobraniem nowego
  obrazu a jego pierwszym startem. Opis: `docs/komponenty/sklep.md` (aktualizacje, Ustawienia → Aplikacje, robot); test
  aktualizacji i powrotu: `test-sklep.sh`.
