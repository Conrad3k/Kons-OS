# Kons K1 Sovereign

Własny, minimalistyczny i bezpieczny system operacyjny na jądrze Linux. Nie jest dystrybucją
Linuksa: ma własny program startowy, własny ekran i pulpit, własny zaszyfrowany magazyn danych
(skarbiec) i ścisłą izolację aplikacji. Wszystko, co nasze, jest napisane w C. Z Linuksa bierzemy tylko
jądro; nie ma powłoki, terminala, pakietów ani bibliotek współdzielonych, a każda usługa i aplikacja działa
w osobnej „klatce”. System sprawdza przy starcie, czy nikt go nie podmienił.

> Wcześniej w tym repozytorium była porzucona wersja Kons-OS - dystrybucja na bazie Debiana (wersje 0.1.0–0.1.2).
> Jest zachowany w gałęzi [`archiwum/debian-0.1.2`](../../tree/archiwum/debian-0.1.2) i tagach `v0.1.x`.

## Na jakim etapie jesteśmy

| Etap | Co to daje | Status |
|---|---|---|
| M0 Porządki | nowe repo, dokumenty, narzędzia, automatyczne budowanie | PRZETESTOWANE |
| M1 Start | system startuje w maszynie wirtualnej (QEMU) i pisze „K1: init OK” | PRZETESTOWANE |
| M2 Ekran | obraz na ekranie: tapeta, kursor; mysz i klawiatura | PRZETESTOWANE (w QEMU) |
| M3 Trusted Core | nadzorca usług, każda usługa we własnej „klatce”, restart po awarii | PRZETESTOWANE |
| M4 GUI | pulpit, okna, aplikacje Zegar, Notatki, Ustawienia; obraz ISO do maszyny wirtualnej | PRZETESTOWANE (QEMU: UEFI i BIOS) |
| M4.1 Porządki i audyt | przegląd bezpieczeństwa, wybór rozdzielczości, aplikacja Zasoby | PRZETESTOWANE |
| M5 Dane i sprzęt | zaszyfrowane dane, hasło, dyski i USB, pendrive, **instalator na dysk** | PRZETESTOWANE w QEMU (0.5.9) |
| 0.6.0 Fundament | porządki w nadzorcy, zdarzenia jądra zamiast odpytywania, szybsze testy, historia baterii | PRZETESTOWANE |
| M6 Bezpieczne aktualizacje | podpisane wydania, wykrywanie podmiany systemu, A/B, Secure Boot z własnym kluczem | PRZETESTOWANE w QEMU (0.7.0) |
| 0.7.5 Pulpit | ikony na pulpicie jak w Windows (w stylu K1), menu pod prawym przyciskiem, przypinanie i odpinanie na pasku | PRZETESTOWANE w QEMU (ADR 0028) |
| 0.8.0 Pliki | aplikacja Pliki, Kosz (30 dni albo ręcznie), okno wyboru pliku, zdjęcia z pendrive'a, miniatury zdjęć, tapeta z własnego zdjęcia, cały pendrive na dane | PRZETESTOWANE w QEMU (ADR 0029–0033) |
| 0.8.1 Pliki — dopracowanie | dane nie giną (naprawa przy starcie, zły zegar), 16 384 pliki, szybki start, miejsce w Informacjach, stary pendrive powiększany przyciskiem, pliki do 4 GB | PRZETESTOWANE w QEMU (ADR 0033, 0034) |
| 0.8.2 Pliki — dopracowanie, część 2 | skarbiec na duże dane (szybki start, prawie cały pendrive na pliki), pendrive z telefonu, duże zdjęcia, aplikacja Podgląd, „Otwórz za pomocą”, przeciąganie | PRZETESTOWANE w QEMU (ADR 0036, 0037) |
| 0.9.0 Sieć — kabel | adres od routera, nic w K1 nie odpowiada z zewnątrz, ikona sieci, Ustawienia → Sieć, zegar z internetu | PRZETESTOWANE w QEMU (ADR 0038, 0039) |
| 0.9.1 Sieć — Wi-Fi | Wi-Fi na laptopach (sterowniki z jądra, pliki od producentów kart), lista sieci, łączenie z hasłem i z siecią otwartą, zapamiętane sieci | PRZETESTOWANE w QEMU z udawanymi kartami (ADR 0041) i na laptopach właściciela (2026-11-14; IdeaPad: Qualcomm) |
| 0.10.0 Strefy — przeglądarka | Firefox w osobnej mikro-maszynie (strefie) z własnym jądrem, zaufana ramka w kolorze sesji, sesje Ogólna / Bank / Prywatna, które pamiętają albo zapominają, przewijanie kółkiem i touchpadem | PRZETESTOWANE w QEMU z KVM (ADR 0042, 0043); na sprzęcie — lista w `docs/DO_ZROBIENIA.txt` |
| 0.10.1 Strefy — balon | pamięć sesji według potrzeby (wolna wraca do K1), „Mało pamięci” i sesje w Zasobach, okienko „Którą sesję otworzyć?”, przeglądarka nie wysypuje się przy kartach, przewijanie po nowej karcie | PRZETESTOWANE w QEMU z KVM (ADR 0044); palce w Firefoksie — na stanowisku na hoście |
| 0.10.2 Strefy — testy | „Uruchamiam…” aż do okna przeglądarki, okno znika od razu po zamknięciu (sesja zapisuje się w tle, także przy wyłączaniu), testy klikają po nazwach (opis ekranu), zrzuty wzorcowe okien K1 | PRZETESTOWANE w QEMU (ADR 0045); przeglądarka — na sprzęcie (lista w `docs/DO_ZROBIENIA.txt`) |
| 0.10.5 Aktualizacje przez sieć | Ustawienia → Aktualizacje, K1 na dysku sam pobiera nową wersję z wydań na GitHubie i pyta przed instalacją, robot sam wydaje poprawki jądra i przeglądarki, zmiana rozmiaru i maksymalizacja okna przeglądarki, Alt+Tab, Przeglądarka na pasku i pulpicie, jądro Linux 7.3 | PRZETESTOWANE w QEMU (ADR 0046, 0047); na sprzęcie — lista w `docs/DO_ZROBIENIA.txt` |
| 0.10.7 Wygląd | krótsze napisy bez półpauz, Ustawienia i Pliki ułożone porządniej, okno przeglądarki bez kolorowej obwódki, napisy pod ikonami pulpitu na pigułce, tapeta z matową krawędzią, ekran „Wyłączanie”, Ustawienia → Aktualizacje już się nie zamykają | PRZETESTOWANE w QEMU (ADR 0048); wyłączanie z przeglądarką — na sprzęcie (lista w `docs/DO_ZROBIENIA.txt`) |
| 0.10.9 Szybka grafika | przełącznik „Szybka grafika” przy sesji: przeglądarka rysuje kartą przez pośrednika grafiki K1 (IdeaPad; X230 — wyciszony), sterownik karty Intela w jądrze, obraz przeglądarki poza pamięcią K1, większe miejsca na system | PRZETESTOWANE w QEMU z KVM (ADR 0049, 0050; silnik testowy zamiast karty); Firefox z kartą — na sprzęcie (lista w `docs/DO_ZROBIENIA.txt`) |
| 0.10.10 Poprawka | Instalator z pendrive'a instaluje od nowa także na dysku z K1 i danymi; Zasoby → „Karta graficzna” (obciążenie, taktowanie, pobór mocy karty i laptopa) | PRZETESTOWANE w QEMU (bez karty Intela: „nie podaje”); karta — na sprzęcie |
| 0.10.11 Szybsza grafika | obraz przeglądarki prosto z karty na ekran (bez kopiowania), nowsze karty zintegrowane Intela do Meteor / Arrow Lake | PRZETESTOWANE w QEMU z KVM (ADR 0051); karta — na sprzęcie |
| 0.11 Pliki ze stref | pobrane pliki w Plikach → Pobrane (z pochodzeniem), „Wyślij do” i „Otwórz za pomocą” sesji, „Zapisać zmiany w oryginale?”, przeciąganie między oknami i na okno przeglądarki, schowek, pełny ekran; 0.11.1–0.11.5: „Zapisz obraz jako…” (okno zapisu w oknie sesji, pytanie o plik zapisany w dowolnym folderze), szybsza przeglądarka (wszystkie procesory komputera), „Zablokuj” w menu Start tylko z hasłem; 0.11.8: niższe, przewijane menu Start, nowy górny pasek, okienko baterii (czas, pobór mocy) | PRZETESTOWANE w QEMU z KVM (ADR 0052); Firefox — na sprzęcie (lista w `docs/DO_ZROBIENIA.txt`) |
| 0.12 Dźwięk | karta dźwiękowa tylko dla usługi dźwięku K1, okienko „Dźwięk” (głośność, „Grają teraz”), klawisze głośności z pigułką, słuchawki, Ustawienia → Dźwięk, przeglądarka gra przez K1 (głośnik na pasku sesji) | PRZETESTOWANE w QEMU (karta Intel HD Audio zapisuje dźwięk do pliku; ADR 0054); głośniki, słuchawki i Firefox — na sprzęcie (lista w `docs/DO_ZROBIENIA.txt`) |
| 0.12.3 Dźwięk wysokiej jakości | czystszy dźwięk (liczenie z zapasem, 24 bity do karty, przeglądarka we własnym formacie), korektor systemowy (10 pasm, gotowe ustawienia), Kons Spatial Audio — dźwięk przestrzenny ze sceną do przeciągania, gotowymi scenami i „Posłuchaj” | PRZETESTOWANE w QEMU (karta zapisuje dźwięk do pliku: przezroczystość, korektor, pasma sceny; ADR 0055); odsłuch — na sprzęcie (lista w `docs/DO_ZROBIENIA.txt`) |
| 0.13 Bezpieczny start | nowa wersja trafia do laptopa 20 minut po wydaniu (czas na zatrzymanie, gdyby ktoś przejął GitHuba), ogłoszenie z terminem, TPM 2.0 — starsza wersja nie otworzy danych, cofnięte dane wykryte, tryb ratunkowy (Esc przy starcie: poprzednia wersja, raport na pendrive), obraz wydania bez portu szeregowego i z ekranem awarii, nowa klawiatura lub mysz z USB czeka na „Pozwól”, Ctrl+Alt+Del — ekran zabezpieczeń K1 i hasło tylko tam | PRZETESTOWANE w QEMU z KVM i swtpm (ADR 0056–0062); Secure Boot, TPM i Esc przy starcie — na sprzęcie |
| 0.13.2 Filmy kartą | film w przeglądarce rozpakowuje karta graficzna (H.264; sesja z przełącznikiem „Szybka grafika i filmy”, strony dostają prośbę o H.264), każdą prośbę strefy sprawdza dekoder filmów K1; filmy H.264 grają w każdej sesji | PRZETESTOWANE w QEMU ze strefą próbną i dekoderem testowym, sterownik VA na hoście (ADR 0063); film na karcie Intela — na sprzęcie |
| 0.13.5 Mikrofon | mikrofon wbudowany i w słuchawkach: Ustawienia → Dźwięk (poziom, wyciszenie, „Powiedz coś” z paskiem), przeglądarka tylko w sesji z przełącznikiem „Mikrofon”, znak „mikrofon włączony” rysowany przez K1 (kliknięcie wycisza); gładziki starszych MacBooków i Magic Trackpad na kablu, ikona ładowania także na laptopach, które go nie zgłaszają | PRZETESTOWANE w QEMU (drugi kodek z wejściem, ton testowy, strefa próbna z mikrofonem i bez; bateria ACPI z rosnącym ładunkiem; ADR 0065); mikrofon, gładzik MacBooka i ładowanie Y700 — na sprzęcie |
| 0.14 Aplikacje | Sklep w K1 (jedyna droga obcej aplikacji), aplikacje ze Sklepu w osobnych strefach — pierwsza: Discord z rozmowami głosowymi (mikrofon z 0.13.5) | PLANOWANE (`docs/PLAN-0.14.0.txt`) |
| 0.15 | audyt końcowy → 1.0 | PLANOWANE |

Od 0.9 etapy to numery wersji (ADR 0035, 0053, 0064); wcześniejsze etapy M0–M6 zostały w tabeli jako historia.
Plan - co teraz, co dalej i czego potrzeba od właściciela: [`docs/DO_ZROBIENIA.txt`](docs/DO_ZROBIENIA.txt). Zasady:
[`docs/SPEC.md`](docs/SPEC.md). Co się zmieniło: [`CHANGELOG.md`](CHANGELOG.md).

**Co już jest (0.13.5):** K1 działa w maszynie wirtualnej i z pendrive'a na laptopach (ThinkPad X230, Lenovo IdeaPad
110), a Instalator zapisuje go na dysk. Pulpit jak w Windows 11, w stylu K1: ikony na pulpicie (aplikacje, Kosz, Twoje
pliki i foldery z folderu Pulpit), pasek na dole z menu Start i przypiętymi aplikacjami (Zegar, Notatki, Ustawienia, Zasoby,
Kalkulator, Pliki, Przeglądarka; w menu Start też Instalator i Podgląd), pasek na górze (sieć, bateria — kliknięcie pokazuje czas i pobór
mocy, dźwięk, data i godzina), okna, Alt+Tab, menu pod prawym przyciskiem i polska klawiatura. **Pliki**: foldery jak w Windows (Pulpit,
Dokumenty, Obrazy…), Kosz, przeciąganie i zaznaczanie wielu, „Otwórz za pomocą”, zdjęcia z pendrive'a z aparatu albo
telefonu (FAT; tylko odczyt i import), **Podgląd** zdjęć (PNG, JPEG, GIF, BMP, WebP, do 100 Mpx), tapeta z własnego
zdjęcia. Zna dyski SATA/NVMe oraz klawiatury, myszy, touchpady (od 0.13.5 także gładziki starszych MacBooków) i pamięci
USB. Notatki, pliki, ustawienia i hasło są
zaszyfrowane na partycji K1-DANE (pendrive albo dysk po instalacji). **Sieć** kablem i Wi-Fi: adres od routera, zegar
z internetu, lista sieci, hasło wpisane raz; z zewnątrz nic w K1 nie odpowiada. **Przeglądarka**: Firefox w osobnej
mikro-maszynie (strefie) w zaufanej ramce K1, sesje Ogólna / Bank / Prywatna, okno o dowolnym rozmiarze, **szybka
grafika** (strony rysuje karta, obraz idzie z karty na ekran bez kopiowania, każdą prośbę strefy sprawdza K1; IdeaPad
i nowsze karty zintegrowane Intela do Meteor / Arrow Lake — na X230 karta nie oddziela pracy stref), od 0.13.2 **filmy
kartą** (w tej samej sesji film H.264 rozpakowuje karta, nie procesor — przełącznik „Szybka grafika i filmy”), okno do krawędzi
i pełny ekran. **Pliki ze stref** (0.11.0): pobrane pliki w Plikach → Pobrane (za Twoją zgodą, z pochodzeniem),
„Wyślij do” i „Otwórz za pomocą” sesji przeglądarki, zmieniony plik wraca tylko po „Zapisz”, przeciąganie plików między
oknami (Ctrl — kopia) i na okno przeglądarki, schowek (Ctrl+C / Ctrl+V w Notatkach, polach K1 i przeglądarce).
**Dźwięk** (0.12.0): głośnik na górnym pasku — głośność, wyciszenie, próba i lista „Grają teraz” (sesje przeglądarki,
każda z własnym suwakiem); klawisze głośności laptopa z pigułką na ekranie; słuchawki przejmują dźwięk same; Ustawienia →
Dźwięk; K1 pamięta głośność. Przeglądarka gra przez K1 (kartę dźwiękową ma tylko usługa dźwięku), a sesja, która gra, ma
głośnik na pasku okna — kliknięcie ją wycisza. Od 0.12.3 dźwięk jest czystszy (bez „ziarna” przy cichym graniu, 24 bity,
gdy karta je przyjmuje), Ustawienia → Dźwięk mają **korektor** (10 pasm, gotowe ustawienia, osobno głośniki i słuchawki)
i **Kons Spatial Audio** — dźwięk przestrzenny: scena z góry, na której przeciągasz pasma (bas, środek, góra) wokół głowy,
gotowe sceny (Kino, Koncert…), „Posłuchaj”; w słuchawkach naprawdę wokół głowy, na głośnikach szerszy dźwięk.
**Mikrofon** (0.13.5): wbudowany albo w słuchawkach — Ustawienia → Dźwięk (poziom, „Wycisz”, „Powiedz coś” z paskiem);
słyszy go tylko to, czemu pozwolisz: Ustawienia i sesja przeglądarki z przełącznikiem „Mikrofon” (domyślnie wyłączony).
Gdy coś słucha, K1 rysuje **znak „mikrofon włączony”** na górnym pasku i na pasku okna sesji — kliknięcie wycisza;
przy ekranie zabezpieczeń mikrofon milczy. Rozmowy na stronach (Meet, Teams) — dopiero w 0.14. **Aktualizacje**: K1 na dysku sam sprawdza wydania na GitHubie, pobiera
nową wersję i pyta przed instalacją (Ustawienia → Aktualizacje). **Bezpieczny start** (0.13.0): nowa wersja czeka
20 minut po wydaniu, starsza nie otworzy danych (TPM 2.0), **Ctrl+Alt+Del** zawsze otwiera ekran zabezpieczeń K1 (tam
ustawiasz hasło — żadna strona go nie podrobi), nowa klawiatura albo mysz z USB czeka na „Pozwól”, a gdy K1 nie wstaje —
**tryb ratunkowy** (Esc w pierwszej sekundzie startu albo sam po dwóch nieudanych startach: poprzednia wersja, raport na
pendrive). Czego jeszcze nie ma: innych obcych aplikacji,
rozmów głosowych na stronach, dźwięku i mikrofonu przez HDMI, USB i Bluetooth, jasności ekranu i innych klawiszy Fn. Wygląd: [`docs/WYGLAD.md`](docs/WYGLAD.md).

## Uruchom w maszynie wirtualnej
1. Pobierz obraz: **Releases** → najnowsze `k1-vX.Y.Z` → plik `k1-X.Y.Z.iso` (ok. 27 MB; od 0.10.9 bez przeglądarki — K1 nie ma
   napędu CD; przeglądarka jest na pendrive'ie i dysku).
   (Albo Actions → „K1 — budowa i testy” → ostatnie zielone uruchomienie → Artifacts → `k1-<wersja>-obraz`.)
2. **VirtualBox** (zalecany): Nowa maszyna → typ *Other Linux (64-bit)*, bez dysku twardego.
   - Pamięć: **1024 MB**, procesory: **2**.
   - Mysz i klawiatura działają od razu (sprawdzone w VirtualBoxie z EFI). Jeśli kursor się nie
     rusza: System → Płyta główna → Urządzenie wskazujące: **Mysz PS/2**.
   - „Włącz EFI” może być włączone albo nie.
   - Ekran: kontroler **VMSVGA**, pamięć wideo **64 MB lub więcej** (większe rozdzielczości
     potrzebują więcej pamięci karty). Od wersji 0.5.0 rozdzielczość wybierasz w K1:
     **Ustawienia → Ekran**. Gdyby przy VMSVGA obraz w ogóle się nie pojawił, zmień kontroler na
     **VBoxSVGA** — wtedy K1 użyje obrazu z firmware (z EFI tylko 1024×768; większy:
     `"C:\Program Files\Oracle\VirtualBox\VBoxManage.exe" setextradata "NAZWA MASZYNY" VBoxInternal2/EfiGraphicsResolution 1920x1080`).
   - Pamięć masowa: napęd optyczny → wybierz pobrany plik ISO. Sieć można wyłączyć. Dźwięk: kontroler „Intel HD
     Audio” (od 0.12.0 K1 gra przez niego; bez karty okienko „Dźwięk” pisze, że komputer jej nie ma).
   - Przeglądarki z ISO nie ma (od 0.10.9 jej obraz leży obok systemu na pendrive'ie albo dysku, a K1 nie czyta płyt) —
     K1 pokaże okienko, że przeglądarka nie może ruszyć.
3. Uruchom. Po kilku sekundach pojawi się pulpit. Kliknij w okno maszyny, żeby „złapać” mysz
   (prawy Ctrl ją uwalnia). Polskie znaki: prawy Alt + litera (np. prawy Alt + a = ą).
4. Wyłączenie: znak K1 na dolnym pasku → **Wyłącz**.

Działa też w VMware (UEFI lub BIOS) i QEMU/virt-manager (karta `std` lub `virtio`; nie `vmware` —
sterownik VMware nie działa z tą kartą QEMU); Hyper-V — jeszcze nie.

## Uruchom na laptopie (ThinkPad X230, IdeaPad 110) — z pendrive'a, z zapisem danych
Od 0.5.6 jest osobny obraz na pendrive: **`k1-X.Y.Z-usb.img.xz`** (Releases). Ma miejsce na Twoje dane
(ustawienia, notatki) — **zaszyfrowane, na tym samym pendrivie**. Bez Twojej decyzji K1 **niczego nie
zapisuje na dysku laptopa** — zmienia go tylko Instalator (punkt 7). Pendrive zostanie w całości nadpisany.
1. Nagraj `k1-X.Y.Z-usb.img.xz` na pendrive (≥ 2 GB): w Windowsie **Rufus** → wybierz plik
   (Rufus sam rozpakuje .xz; jeśli zapyta — tryb obrazu DD) → Start. Albo balenaEtcher.
   (Obraz `.iso` też zadziała z pendrive'a, ale bez zapisu danych — po wyłączeniu wszystko znika,
   a Ustawienia → Hasło piszą „Nie znaleziono miejsca na dane”. Sprawdzisz w Ustawieniach → Informacje:
   „Dane: zaszyfrowane na nośniku K1”.)
   Pendrive od pierwszego startu ma na dane całą swoją pojemność (ile zajęte, ile zostało: Ustawienia → Miejsce).
2. **Najpierw wyłącz Secure Boot** — dopóki klucz K1 nie jest wpisany (sekcja „Secure Boot z kluczem K1”
   niżej; wersje deweloperskie zawsze wymagają wyłączonego Secure Boot). Bez tego laptop pokaże
   „Secure Boot Violation” / „Invalid signature”, a po „OK” uruchomi system z dysku (sprawdzone
   na X230, 2026-11-07). Włącz laptop i od razu wciskaj **F1** (ustawienia BIOS-u):
   - **Security → Secure Boot → Secure Boot: Disabled**,
   - Startup → **UEFI/Legacy Boot**: *Both* albo *UEFI Only*,
   - **F10** → *Yes* (zapisz i uruchom ponownie).
   Potem przy włączaniu wciskaj **F12** i wybierz pendrive (USB HDD). Secure Boot możesz po teście
   włączyć z powrotem. **Uwaga, BitLocker:** jeśli Windows na dysku jest zaszyfrowany BitLockerem,
   zmiana Secure Boot może sprawić, że przy następnym starcie zapyta o *klucz odzyskiwania* — przed
   zmianą miej go pod ręką (konto Microsoft → urządzenia) albo w Windowsie wstrzymaj ochronę
   BitLocker („Wstrzymaj ochronę”).
3. Po kilku sekundach powinien pojawić się pulpit. Klawiatura, TrackPoint, touchpad (ruch, kliknięcia i — od
   0.10.0 — przewijanie dwoma palcami) i mysz USB z kółkiem powinny działać. Na górnym pasku przy głośniku — bateria
   (procent; błyskawica, gdy podłączysz zasilacz — zmiana widoczna do 15 s; kliknięcie baterii — okienko z czasem
   i poborem mocy). Jasność ekranu i klawisze
   Fn — jeszcze nie.
4. Wyłączenie: znak K1 → **Wyłącz** (laptop powinien się sam wyłączyć), potem wyjmij pendrive.
5. Zapis: zmień tapetę albo motyw (Ustawienia), napisz coś w Notatkach, wyłącz i uruchom ponownie —
   wszystko powinno wrócić. Bez hasła dane są zaszyfrowane, ale ktoś z Twoim pendrive'em może je
   odczytać.
6. Hasło (od 0.13.0 tylko na ekranie zabezpieczeń K1): **Ctrl+Alt+Del** → *Hasło* → wpisz hasło dwa razy → Zapisz
   (przy pierwszym starcie K1 sam proponuje „Ustaw hasło”). Przy następnym włączeniu zobaczysz ekran hasła. **Zapomniane
   hasło = nowe konto** (dane zaszyfrowane starym hasłem przepadają — trzeba nagrać pendrive od nowa). Okno, które w
   środku pracy prosi o hasło K1, to podróbka — K1 pyta o nie tylko po Ctrl+Alt+Del i przy włączaniu.
   **Gdy K1 nie wstaje** (od 0.13.0): przy starcie wciśnij **Esc** w pierwszej sekundzie (albo K1 sam pokaże menu po
   dwóch nieudanych startach) → *Tryb ratunkowy*: *Uruchom poprzednią wersję* albo *Zapisz raport na pendrive* (pendrive
   z FAT32 — raport dołącz do zgłoszenia na GitHubie).
7. **Instalacja na dysk laptopa** (od 0.5.9): znak K1 → **Instalator** → wybierz dysk → *Zainstaluj* →
   wpisz **USUŃ** → *Usuń wszystko i zainstaluj*. **Wszystko na tym dysku zostanie usunięte** (Windows,
   pliki). Po „Gotowe”: *Wyłącz komputer*, wyjmij pendrive, włącz laptop — K1 startuje z dysku (jeśli nie:
   F12 → dysk), a Twoje zaszyfrowane dane mają cały dysk. Dane z pendrive'a nie są przenoszone (nowe
   konto). **Ustaw hasło** (punkt 6) — bez niego złodziej laptopa może odczytać dane. Dysk: co najmniej 4 GB (K1 zajmuje
   3 GB na system i jego aktualizacje, reszta to dane).
   **K1 zainstalowany wersją 0.10.7 albo starszą** (mniejsze miejsce na system) nie zaktualizuje się do nowszych wersji — ani przez
   sieć, ani z pendrive'a (Ustawienia → Aktualizacje pokażą błąd). Zainstaluj go od nowa z pendrive'a
   (Instalator) — dane z tego dysku przepadną.
   **Aktualizacja przez sieć (od 0.10.5):** K1 na dysku sam sprawdza (po połączeniu z internetem i co 6 godzin), pobiera
   nową wersję i pyta okienkiem „Jest nowa wersja K1” — instaluje dopiero po *Zainstaluj*; od 0.13.0 pobrana wersja
   czeka 20 minut, zanim K1 ją zaproponuje (gdyby ktoś przejął konto K1 na GitHubie, jest czas, żeby ją zatrzymać).
   Wszystko w **Ustawieniach → Aktualizacje**: *Sprawdź teraz*, *Sprawdzaj sam*, *Wróć do poprzedniej wersji*. K1 uruchomiony z pendrive'a powie tylko,
   że jest nowsza wersja — nagraj nowy pendrive.
   Nowe wersje wydajemy my (nowe funkcje) albo robot na GitHubie (poprawki bezpieczeństwa jądra i przeglądarki, z opisem
   „Ta aktualizacja zawiera istotne poprawki dotyczące bezpieczeństwa i jakości.”) — każda przechodzi pełne testy
   i jest podpisana kluczem K1; K1 przyjmie tylko taką.
   **Aktualizacja z pendrive'a** (K1 na dysku bez internetu): nagraj nowszy `k1-…-usb.img.xz` na pendrive, **uruchom K1
   z dysku** (bez F12), podłącz pendrive, **Ustawienia → Aktualizacje** → *Zaktualizuj K1 na dysku do …*. Wymienia tylko
   system — Twoje dane zostają.
   K1 sprawdza odcisk i podpis systemu i nie pozwoli wrócić do starszej wersji (dlatego lepiej startować z dysku: wtedy
   sprawdza Twój system, a nie kod z pendrive'a).
   Nowa wersja trafia **obok** obecnej (A/B): po restarcie startuje na próbę, a gdyby nie wystartowała — wraca
   poprzednia, a K1 napisze o tym w okienku na pulpicie i w Ustawieniach → Aktualizacje. Aktualizacja wymienia też pliki
   startowe (shim, GRUB) — bezpiecznie, nawet gdy w trakcie zabraknie prądu.
8. **Przeglądarka** (od 0.10.0): menu Start → **Przeglądarka** — prawdziwy Firefox w osobnej maszynie (strefie).
   **Najpierw raz włącz wirtualizację w BIOS-ie:** X230 — F1 → Security → Virtualization → „Intel Virtualization
   Technology” i „Intel VT-d Feature”: *Enabled*; IdeaPad 110 — F2 → Configuration → „Intel Virtual Technology”:
   *Enabled*; F10 zapisuje. Bez tego K1 powie, że przeglądarka nie może ruszyć. Sesje (od 0.10.1 okienko „Którą sesję
   otworzyć?” po kliknięciu Przeglądarki): **Ogólna** i **Bank** pamiętają zalogowania, zakładki i historię (zaszyfrowane
   w danych K1), **Prywatna** zapomina wszystko po zamknięciu. Ustawienia → **Przeglądarka**: pamięta / zapomina, zmiana
   nazwy, „Wyczyść dane…”. **Pamięć (od 0.10.1):** sesja bierze tyle pamięci, ile w tej chwili potrzebuje (najwyżej pamięć
   komputera minus 768 MB na 4 GB albo 1 GB na 8 GB, które K1 zostawia sobie), a nieużywaną oddaje K1 sama po kilku
   sekundach; na 4 GB zmieszczą się dwie lekkie sesje naraz. Gdy pamięci zaczyna brakować, K1 najpierw zabiera ją
   sesjom w tle, potem pokazuje okienko „Mało pamięci” z sesjami i „Zamknij”; ile używa każda sesja — w Zasobach.

## Klucz podpisu (jednorazowo, od 0.6.2)
Wydania K1 podpisuje GitHub kluczem, który znasz tylko Ty (i GitHub). **Nie wklejaj go nigdzie
indziej — także w czacie.**
1. W Windowsie otwórz **PowerShell** i wklej (generuje 32 losowe bajty):
   `$b = New-Object byte[] 32; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); [Convert]::ToBase64String($b)`
2. Skopiuj wynik (44 znaki, kończy się `=`). Zapisz go też w bezpiecznym miejscu (menedżer haseł) —
   bez niego nie da się wydać aktualizacji, którą przyjmie zainstalowany K1.
3. GitHub → repozytorium **Kons-OS** → **Settings** → **Secrets and variables** → **Actions** →
   **New repository secret**: Name `K1_KLUCZ_PODPISU`, Secret: wklejony wynik → **Add secret**.
4. Następne wydanie będzie podpisane (opis wydania: „System: podpisane kluczem K1”). Zainstaluj je
   **od nowa** albo zaktualizuj — od tej chwili Twój K1 przyjmie tylko wersje podpisane tym kluczem.
   Ten sam sekret daje też klucz do Secure Boot (od 0.7.0) — nic więcej nie trzeba.

## Secure Boot z kluczem K1 (od 0.7.0, gdy wydanie jest podpisane)
Z włączonym Secure Boot laptop uruchomi tylko K1 podpisany Twoim kluczem (podmieniony albo uszkodzony
system się nie uruchomi). Klucz wpisuje się raz:
1. Uruchom K1 z dysku (Secure Boot jeszcze wyłączony) → menu Start → **Instalator** → na dole
   **Secure Boot…** → **Przygotuj klucz K1**
   → **Uruchom ponownie** (bez pendrive'a).
2. Pojawi się niebieski ekran *Shim UEFI key management* — **w ciągu 10 sekund naciśnij dowolny klawisz**
   (jeśli nie zdążysz, K1 wystartuje normalnie — wtedy powtórz punkt 1; gdy klucz dalej czeka, okno pokaże od razu
   **Uruchom ponownie**).
3. Strzałkami: **Enroll MOK** → Enter → **Continue** → Enter → **Yes** → Enter → wpisz hasło
   **kons** → Enter → **Reboot**.
4. Przy starcie od razu **F1** → **Security → Secure Boot → Secure Boot: Enabled** → **F10** → *Yes*.
5. K1 powinien wystartować normalnie. Instalator → Secure Boot… pokaże „włączony, klucz K1: wpisany”.
Gdyby K1 nie wystartował, na ekranie będzie krótkie wyjaśnienie — wtedy F1 → Secure Boot: Disabled i
napisz, co było na ekranie.


Napisz (Issues → „Feedback z testu” albo w czacie): czy pulpit się pojawił (jeśli ekran został czarny
— po ilu sekundach i czy wcześniej było logo Lenovo/GRUB), czy obraz jest ostry (1366×768), co działa
z klawiatury, TrackPointa, touchpada i myszy USB, czy bateria pokazuje sensowny procent, czy laptop
sam się wyłączył. Co sprawdzić w nowej wersji: lista w [`docs/DO_ZROBIENIA.txt`](docs/DO_ZROBIENIA.txt), punkt 4. Wersja BIOS-u
(widać w F1 → Main) też się przyda.

## Jak sprawdzić testy bez instalowania niczego
Każda zmiana w systemie przechodzi pełne testy na GitHubie, zanim trafi do `main`:

1. Zakładka **Pull requests** → zamknięty PR → zakładka **Checks** (albo **Actions** → „K1 — budowa i testy” → przebieg
   z gałęzi PR-a).
2. Zielony ✔ = system się zbudował i przeszedł wszystkie testy (logi i zrzuty ekranu w artefakcie `k1-<wersja>-logi`).
   Na `main` CI już tylko buduje i tworzy wydanie.

## Budowanie i testy (dla programisty)
Ubuntu 24.04:
```bash
scripts/przygotuj-srodowisko.sh   # pakiety (raz)
scripts/zbuduj.sh                 # jądro + programy + obrazy + ISO → build/wynik/
scripts/testy.sh                  # wszystkie testy (QEMU, także negatywne)
scripts/uruchom-qemu.sh           # ręczne uruchomienie; log: build/qemu/serial.log
scripts/uruchom-qemu.sh --iso build/wynik/k1-$(cat VERSION).iso --uefi --vga virtio   # jak w VM
```
Szczegóły: [`docs/ARCHITEKTURA.md`](docs/ARCHITEKTURA.md), [`docs/TESTY.md`](docs/TESTY.md).

## Dokumentacja
- [`docs/DO_ZROBIENIA.txt`](docs/DO_ZROBIENIA.txt) — plan: co teraz, co dalej, Twoje decyzje i testy na laptopie
- [`docs/SPEC.md`](docs/SPEC.md) — specyfikacja (nadrzędna), [`docs/adr/`](docs/adr/README.md) — decyzje
- [`docs/ARCHITEKTURA.md`](docs/ARCHITEKTURA.md) — jak to jest zbudowane, mapa repo
- [`docs/komponenty/`](docs/komponenty/) — opis każdego elementu systemu
- [`docs/SLOWNIK.md`](docs/SLOWNIK.md) — pojęcia K1 (jedno słowo = jedno znaczenie)
- [`docs/WYGLAD.md`](docs/WYGLAD.md) — ustalenia wyglądu, [`docs/TESTY.md`](docs/TESTY.md) — testy
- [`docs/RYZYKA.md`](docs/RYZYKA.md) — czego system jeszcze nie chroni
- [`docs/ZALEZNOSCI.md`](docs/ZALEZNOSCI.md) — z czego korzystamy i dlaczego
- [`CHANGELOG.md`](CHANGELOG.md) — co się zmieniło w każdej wersji

## Feedback
Napisz w czacie z Claude albo załóż zgłoszenie: **Issues → New issue** (szablony: *Feedback z testu*,
*Błąd*, *Pomysł*).
