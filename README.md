# Kons K1 Sovereign

Własny, minimalistyczny i bezpieczny system operacyjny na jądrze Linux. Nie jest dystrybucją
Linuksa: ma własny program startowy, własny ekran i pulpit, własny zaszyfrowany magazyn danych
(skarbiec) i ścisłą izolację aplikacji. Wszystko, co nasze, jest napisane w C. Z Linuksa bierzemy tylko
jądro; nie ma powłoki, terminala, pakietów ani bibliotek współdzielonych, a każda usługa i aplikacja działa
w osobnej „klatce”. System sprawdza przy starcie, czy nikt go nie podmienił.

## Na jakim etapie jesteśmy

| Temat | Co to daje | Status |
|---|---|---|
| Podstawy (0.1–0.7) | start z własnym initramfs i PID 1, ekran, mysz i klawiatura, nadzorca usług i klatka dla każdej usługi, pulpit z ikonami, okna i aplikacje, zaszyfrowane dane (skarbiec), hasło, dyski i USB, Instalator na dysk, podpisane wydania, A/B, Secure Boot z kluczem K1 | PRZETESTOWANE w QEMU i na laptopach |
| 0.8 Pliki | Pliki, Kosz, okno wyboru pliku, zdjęcia z pendrive'a, Podgląd, „Otwórz za pomocą”, przeciąganie, skarbiec na duże dane | PRZETESTOWANE w QEMU (ADR 0029–0037) |
| 0.9 Sieć | kabel i Wi-Fi, adres od routera, zegar z internetu; nic w K1 nie odpowiada z zewnątrz | PRZETESTOWANE w QEMU i na laptopach (ADR 0038, 0039, 0041) |
| 0.10 Strefy | Firefox w osobnej mikro-maszynie w zaufanej ramce, sesje Ogólna / Bank / Prywatna, pamięć według potrzeby, aktualizacje przez sieć i robot, szybka grafika | PRZETESTOWANE w QEMU z KVM (ADR 0042–0051); przeglądarka — na sprzęcie |
| 0.11 Pliki ze stref | Pobrane z pochodzeniem, „Wyślij do”, przeciąganie na okno przeglądarki, schowek, pełny ekran, menu Start i górny pasek | PRZETESTOWANE w QEMU z KVM (ADR 0052) |
| 0.12 Dźwięk | usługa dźwięku K1, głośność, słuchawki, korektor, Kons Spatial Audio, dźwięk z przeglądarki | PRZETESTOWANE w QEMU (ADR 0054, 0055); odsłuch — na sprzęcie |
| 0.13 Bezpieczny start | łańcuch wydań z 20-minutową zwłoką, TPM 2.0, tryb ratunkowy, ekran awarii, zgoda na nowe USB, Ctrl+Alt+Del; filmy kartą (0.13.2), mikrofon (0.13.5) | PRZETESTOWANE w QEMU z KVM i swtpm (ADR 0056–0063, 0065); Secure Boot i TPM — na sprzęcie |
| 0.14 Aplikacje | Sklep w K1 (jedyna droga obcej aplikacji), aplikacje ze Sklepu w osobnych strefach z dostępem zapisanym w K1, aktualizacje aplikacji w tle — pierwsza: Discord z rozmowami głosowymi | PRZETESTOWANE w QEMU z KVM (ADR 0064, 0066, 0070, 0071); prawdziwy Discord — na sprzęcie |
| 0.14.8 Uniwersalizm | instalacja obok innych systemów i na innych dyskach, procesory i karty AMD (też szybka grafika w przeglądarce), gładziki I2C, więcej kart Wi-Fi | PRZETESTOWANE w QEMU z KVM (ADR 0072, 0076–0079); Zephyrus i Radeon — na sprzęcie |
| 0.15–0.19 | porządki i usprawnienia przed przeprowadzką; 0.15.0: jednolity wygląd okien (bez „osobna maszyna” — ta informacja jest w Ustawieniach → Informacje), stabilniejsze rozmowy w Discordzie | 0.15.0 ZAIMPLEMENTOWANE (rozmowa Discorda — na sprzęcie); dalej DO USTALENIA |
| 0.20 Nowe repozytorium | przeprowadzka do docelowego repozytorium, laptopy przechodzą same (szkic: `docs/PLAN-0.20.0.txt`) | PLANOWANE |

Plan — co teraz, co dalej i czego potrzeba od właściciela: [`docs/DO_ZROBIENIA.txt`](docs/DO_ZROBIENIA.txt). Zasady:
[`docs/SPEC.md`](docs/SPEC.md). Co się zmieniło: [`CHANGELOG.md`](CHANGELOG.md).

**Co już jest (0.18.1):** K1 działa w maszynie wirtualnej i z pendrive'a na laptopach (ThinkPad X230, Lenovo IdeaPad
110; ASUS ROG Zephyrus G14 z procesorem i kartą AMD — w trakcie sprawdzania), a Instalator zapisuje go na dysk: cały dysk
albo **obok Windowsa** w wolnym miejscu lub w partycji przygotowanej dla K1 (pokazuje mapę dysków; Windows zostaje,
w menu startowym komputera pojawia się „Kons K1”). Pulpit jak w Windows 11, w stylu K1: ikony na pulpicie (aplikacje, Kosz,
pliki i foldery z folderu Pulpit), pasek na dole z menu Start i przypiętymi aplikacjami (Zegar, Notatki, Ustawienia, Zasoby,
Kalkulator, Pliki, Przeglądarka; w menu Start też Instalator, Podgląd, Muzyka i Sklep), pasek na górze (sieć — kliknięcie pokazuje stan połączenia, bateria — czas i pobór
mocy, dźwięk — głośniki albo słuchawki, przełączane po wpięciu, data i godzina), okna, Alt+Tab, menu pod prawym przyciskiem („Nowy folder” w miejscu kursora) i polska klawiatura. **Pliki**: foldery jak w Windows (Pulpit,
Dokumenty, Obrazy…), Kosz, przeciąganie i zaznaczanie wielu, „Otwórz za pomocą”, zdjęcia z pendrive'a z aparatu albo
telefonu (FAT; tylko odczyt i import), **Podgląd** zdjęć (PNG, JPEG, GIF, BMP, WebP, do 100 Mpx), tapeta z własnego
zdjęcia. **Muzyka**: biblioteka z folderu Muzyka (wykonawcy, albumy), MP3, FLAC, WAV i Ogg Vorbis, plakietki
„Lossless” i „Hi-Res Lossless”, 24-bitowe pliki w pełnej jakości. Zna dyski SATA/NVMe oraz klawiatury, myszy, touchpady (także gładziki na I2C nowszych laptopów — dłoń leżąca na
gładziku nie przeszkadza — i gładziki starszych MacBooków), klawisze Fn laptopów ASUS ROG i pamięci USB. Karty Wi-Fi:
Intel (także Wi-Fi 7: BE200, BE201), MediaTek (MT7921, MT7922, MT7902, MT7925), Realtek, Qualcomm Atheros (starsze). Karty graficzne Intela i AMD (Radeony zintegrowane od 2015 i laptopowe do RX 7000; laptop z dwiema kartami pokazuje
pulpit na tej z ekranem, a nieużywany Radeon zasypia) i procesory Intela i AMD (częstotliwość, poprawki procesora) — AMD
jeszcze niesprawdzone na prawdziwym laptopie. Notatki, pliki, ustawienia i hasło są
zaszyfrowane na partycji K1-DANE (pendrive albo dysk po instalacji). **Sieć** kablem i Wi-Fi: adres od routera, zegar
z internetu, lista sieci, hasło wpisane raz; z zewnątrz nic w K1 nie odpowiada. **Przeglądarka**: Firefox w osobnej
mikro-maszynie (strefie) w zaufanej ramce K1, sesje Ogólna / Bank / Prywatna, okno o dowolnym rozmiarze, **szybka
grafika** (strony rysuje karta, obraz idzie z karty na ekran bez kopiowania, każdą prośbę strefy sprawdza K1; IdeaPad
i nowsze karty zintegrowane Intela do Meteor / Arrow Lake i Radeony, które zna K1; laptop z dwiema kartami daje
przeglądarce kartę z ekranem - na X230 karta nie oddziela pracy stref), **filmy
kartą** (w tej samej sesji film H.264 rozpakowuje karta Intela, nie procesor - przełącznik „Szybka grafika i filmy”; na
Radeonie film gra procesorem), okno do krawędzi
i pełny ekran. **Pliki ze stref**: pobrane pliki w Plikach → Pobrane (za zgodą użytkownika, z pochodzeniem),
„Wyślij do” i „Otwórz za pomocą” sesji przeglądarki, zmieniony plik wraca tylko po „Zapisz”, przeciąganie plików między
oknami (Ctrl - kopia) i na okno przeglądarki, schowek (Ctrl+C / Ctrl+V w Notatkach, polach K1 i przeglądarce).
**Dźwięk**: głośnik na górnym pasku - głośność, wyciszenie, próba i lista „Grają teraz” (sesje przeglądarki,
każda z własnym suwakiem); klawisze głośności laptopa z pigułką na ekranie; słuchawki przejmują dźwięk same; Ustawienia →
Dźwięk; K1 pamięta głośność. Przeglądarka gra przez K1 (kartę dźwiękową ma tylko usługa dźwięku), a sesja, która gra, ma
głośnik na pasku okna - kliknięcie ją wycisza. Dźwięk jest czysty (bez „ziarna” przy cichym graniu, 24 bity,
gdy karta je przyjmuje), Ustawienia → Dźwięk mają **korektor** (10 pasm, gotowe ustawienia, osobno głośniki i słuchawki)
i **Kons Spatial Audio** - dźwięk przestrzenny: scena z góry, na której przeciąga się pasma (bas, środek, góra) wokół głowy,
gotowe sceny (Kino, Koncert…), „Posłuchaj”; w słuchawkach naprawdę wokół głowy, na głośnikach szerszy dźwięk.
**Mikrofon**: wbudowany albo w słuchawkach - Ustawienia → Dźwięk (poziom, „Wycisz”, „Powiedz coś” z paskiem);
słyszy go tylko to, czemu użytkownik pozwoli: Ustawienia i sesja przeglądarki z przełącznikiem „Mikrofon” (domyślnie wyłączony).
Gdy coś słucha, K1 rysuje **znak „mikrofon włączony”** na górnym pasku i na pasku okna sesji - kliknięcie wycisza;
przy ekranie zabezpieczeń mikrofon milczy. **Sklep** (menu Start): obce aplikacje tylko stąd, każda w osobnej
mikro-maszynie w ramce K1 i tylko z dostępem, który Sklep pokazuje przed instalacją; nowe wersje aplikacji K1 pobiera
w tle, a zły nowy obraz nie psuje aplikacji. Pierwsza: **Discord** - pobiera go od twórców jego strefa, logowanie zostaje,
pliki do i z Discorda jak w przeglądarce, **rozmowy głosowe** z mikrofonem K1 (przełącznik w Ustawienia → Aplikacje,
znak mikrofonu jak w przeglądarce). **Aktualizacje**: K1 na dysku sam sprawdza wydania na GitHubie, pobiera
nową wersję i pyta przed instalacją (Ustawienia → Aktualizacje). **Bezpieczny start**: nowa wersja czeka
20 minut po wydaniu, starsza nie otworzy danych (TPM 2.0), **Ctrl+Alt+Del** zawsze otwiera ekran zabezpieczeń K1 (tam
ustawia się hasło — żadna strona go nie podrobi), nowa klawiatura albo mysz z USB czeka na „Pozwól”, a gdy K1 nie wstaje —
**tryb ratunkowy** (Esc w pierwszej sekundzie startu albo sam po dwóch nieudanych startach: poprzednia wersja, raport na
pendrive). Czego jeszcze nie ma: innych aplikacji w Sklepie,
rozmów głosowych na stronach (Meet, Teams), kamery i udostępniania ekranu w Discordzie, dźwięku i mikrofonu przez HDMI, USB i Bluetooth, kart Wi-Fi Qualcomm
w nowszych laptopach AMD (WCN6855, WCN7850) i Broadcom, głośników ze wzmacniaczami Cirrus i mikrofonu cyfrowego w nowszych laptopach AMD, usypiania całego komputera (pokrywa), jasności ekranu i innych klawiszy Fn. Wygląd: [`docs/WYGLAD.md`](docs/WYGLAD.md).

## Uruchom w maszynie wirtualnej
1. Pobierz obraz: **Releases** → najnowsze `k1-vX.Y.Z` → plik `k1-X.Y.Z.iso` (ok. 27 MB; bez przeglądarki — K1 nie ma
   napędu CD; przeglądarka jest na pendrive'ie i dysku).
   (Albo Actions → „K1 — budowa i testy” → ostatnie zielone uruchomienie → Artifacts → `k1-<wersja>-obraz`.)
2. **VirtualBox** (zalecany): Nowa maszyna → typ *Other Linux (64-bit)*, bez dysku twardego.
   - Pamięć: **1024 MB**, procesory: **2**.
   - Mysz i klawiatura działają od razu (sprawdzone w VirtualBoxie z EFI). Jeśli kursor się nie
     rusza: System → Płyta główna → Urządzenie wskazujące: **Mysz PS/2**.
   - „Włącz EFI” może być włączone albo nie.
   - Ekran: kontroler **VMSVGA**, pamięć wideo **64 MB lub więcej** (większe rozdzielczości
     potrzebują więcej pamięci karty). Rozdzielczość wybiera się w K1:
     **Ustawienia → Ekran**. Gdyby przy VMSVGA obraz w ogóle się nie pojawił, zmień kontroler na
     **VBoxSVGA** — wtedy K1 użyje obrazu z firmware (z EFI tylko 1024×768; większy:
     `"C:\Program Files\Oracle\VirtualBox\VBoxManage.exe" setextradata "NAZWA MASZYNY" VBoxInternal2/EfiGraphicsResolution 1920x1080`).
   - Pamięć masowa: napęd optyczny → wybierz pobrany plik ISO. Sieć można wyłączyć. Dźwięk: kontroler „Intel HD
     Audio” (K1 gra przez niego; bez karty okienko „Dźwięk” pisze, że komputer jej nie ma).
   - Przeglądarki z ISO nie ma (jej obraz leży obok systemu na pendrive'ie albo dysku, a K1 nie czyta płyt) —
     K1 pokaże okienko, że przeglądarka nie może ruszyć.
3. Uruchom. Po kilku sekundach pojawi się pulpit. Kliknij w okno maszyny, żeby „złapać” mysz
   (prawy Ctrl ją uwalnia). Polskie znaki: prawy Alt + litera (np. prawy Alt + a = ą).
4. Wyłączenie: znak K1 na dolnym pasku → **Wyłącz**.

Działa też w VMware (UEFI lub BIOS) i QEMU/virt-manager (karta `std` lub `virtio`; nie `vmware` —
sterownik VMware nie działa z tą kartą QEMU); Hyper-V — jeszcze nie.

## Uruchom na laptopie; z pendrive'a, z zapisem danych
Na pendrive jest osobny obraz: **`k1-X.Y.Z-usb.img.xz`** (Releases). Ma miejsce na dane użytkownika
(ustawienia, notatki) — **zaszyfrowane, na tym samym pendrivie**. Bez decyzji użytkownika K1 **niczego nie
zapisuje na dysku laptopa** — zmienia go tylko Instalator (punkt 7). Pendrive zostanie w całości nadpisany.
1. Nagraj `k1-X.Y.Z-usb.img.xz` na pendrive (≥ 2 GB): w Windowsie **Rufus** → wybierz plik
   (Rufus sam rozpakuje .xz; jeśli zapyta — tryb obrazu DD) → Start. Albo balenaEtcher.
   (Obraz `.iso` też zadziała z pendrive'a, ale bez zapisu danych — po wyłączeniu wszystko znika,
   a Ustawienia → Hasło piszą „Nie znaleziono miejsca na dane”. Sprawdzisz w Ustawieniach → Informacje:
   „Dane: zaszyfrowane na nośniku K1”.)
   Pendrive od pierwszego startu ma na dane całą swoją pojemność (ile zajęte, ile zostało: Ustawienia → Miejsce).
2. **Najpierw wyłącz Secure Boot** — dopóki klucz K1 nie jest wpisany (sekcja „Secure Boot z kluczem K1”
   niżej; wersje deweloperskie zawsze wymagają wyłączonego Secure Boot). Bez tego laptop pokaże
   „Secure Boot Violation” / „Invalid signature”, a po „OK” uruchomi system z dysku. Włącz laptop i od razu wciskaj **F1** (ustawienia BIOS-u):
   - **Security → Secure Boot → Secure Boot: Disabled**,
   - Startup → **UEFI/Legacy Boot**: *Both* albo *UEFI Only*,
   - **F10** → *Yes* (zapisz i uruchom ponownie).
   Potem przy włączaniu wciskaj **F12** i wybierz pendrive (USB HDD). Secure Boot można po teście
   włączyć z powrotem. **Uwaga, BitLocker:** jeśli Windows na dysku jest zaszyfrowany BitLockerem,
   zmiana Secure Boot może sprawić, że przy następnym starcie zapyta o *klucz odzyskiwania* — przed
   zmianą miej go pod ręką (konto Microsoft → urządzenia) albo w Windowsie wstrzymaj ochronę
   BitLocker („Wstrzymaj ochronę”).
3. Po kilku sekundach powinien pojawić się pulpit. Klawiatura, TrackPoint, touchpad (ruch, kliknięcia i przewijanie
   dwoma palcami) i mysz USB z kółkiem powinny działać. Na górnym pasku przy głośniku — bateria
   (procent; błyskawica, gdy podłączysz zasilacz — zmiana widoczna do 15 s; kliknięcie baterii — okienko z czasem
   i poborem mocy). Jasność ekranu i klawisze
   Fn — jeszcze nie.
4. Wyłączenie: znak K1 → **Wyłącz** (laptop powinien się sam wyłączyć), potem wyjmij pendrive.
5. Zapis: zmień tapetę albo motyw (Ustawienia), napisz coś w Notatkach, wyłącz i uruchom ponownie —
   wszystko powinno wrócić. Bez hasła dane są zaszyfrowane, ale ktoś z pendrive'em użytkownika może je
   odczytać.
6. Hasło (tylko na ekranie zabezpieczeń K1): **Ctrl+Alt+Del** → *Hasło* → wpisz hasło dwa razy → Zapisz
   (przy pierwszym starcie K1 sam proponuje „Ustaw hasło”). Przy następnym włączeniu pokazuje się ekran hasła. **Zapomniane
   hasło = nowe konto** (dane zaszyfrowane starym hasłem przepadają — trzeba nagrać pendrive od nowa). Okno, które w
   środku pracy prosi o hasło K1, to podróbka — K1 pyta o nie tylko po Ctrl+Alt+Del i przy włączaniu.
   **Gdy K1 nie wstaje**: przy starcie wciśnij **Esc** w pierwszej sekundzie (albo K1 sam pokaże menu po
   dwóch nieudanych startach) → *Tryb ratunkowy*: *Uruchom poprzednią wersję* albo *Zapisz raport na pendrive* (pendrive
   z FAT32 — raport dołącz do zgłoszenia na GitHubie).
7. **Instalacja na dysk laptopa** (cały dysk): znak K1 → **Instalator** → wybierz dysk → *Zainstaluj* (na dysku
   z Windowsem: *Cały dysk* → *Dalej*) → wpisz **USUŃ** → *Usuń wszystko i zainstaluj*. **Wszystko na tym dysku zostanie usunięte** (Windows,
   pliki). Po „Gotowe”: *Wyłącz komputer*, wyjmij pendrive, włącz laptop — K1 startuje z dysku (jeśli nie:
   F12 → dysk), a zaszyfrowane dane użytkownika mają cały dysk. Dane z pendrive'a nie są przenoszone (nowe
   konto). **Ustaw hasło** (punkt 6) — bez niego złodziej laptopa może odczytać dane. Dysk: co najmniej 4 GB (K1 zajmuje
   3 GB na system i jego aktualizacje, reszta to dane).
   **Instalacja obok Windowsa** (Windows zostaje; K1 bierze tylko wolne miejsce, najmniej 16 GB):
   1. W Windowsie **zapisz klucz odzyskiwania BitLockera**, jeśli dysk jest zaszyfrowany: wyszukaj „Zarządzaj funkcją
      BitLocker” → „Utwórz kopię zapasową klucza odzyskiwania” (albo konto Microsoft → urządzenia). Windows może raz o niego
      poprosić po zmianach w ustawieniach komputera.
   2. **Zrób miejsce:** prawy przycisk na Start → *Zarządzanie dyskami* → prawy przycisk na dysku C: → *Zmniejsz wolumin*
      → wpisz, ile MB oddać (np. 40000 to ok. 40 GB) → *Zmniejsz*. Powstanie „Nieprzydzielone” miejsce — tego nie formatuj.
      K1 nigdy sam nie zmniejsza Windowsa.
   3. *Szybkie uruchamianie* Windowsa K1 nie przeszkadza (K1 nie czyta dysku Windowsa) — nie trzeba go wyłączać.
   4. Uruchom K1 z pendrive'a → **Instalator** → wybierz dysk → *Zainstaluj* → **„Obok innych systemów”** → *Dalej* →
      ustaw przełącznik **„Uruchamiaj K1 domyślnie”** (wyłączony: komputer startuje Windows jak dotąd, K1 wybiera się z menu
      startowego) → *Zainstaluj*.
   5. **Menu startowe:** przy włączaniu wciskaj **F12** (ThinkPad; inne: Esc, F8, F9 albo F11) → *Kons K1* albo *Windows
      Boot Manager*.
   Na dysku z K1 obok Windowsa Instalator proponuje też **„Od nowa w miejscu K1”** (Windows zostaje, dane K1 znikają) i
   **„Usuń K1 z tego dysku”** (po wpisaniu USUŃ; miejsce wraca jako „Nieprzydzielone” — w Windowsie *Rozszerz wolumin*
   je odzyska, a „Kons K1” znika z menu startowego). Jeden K1 na dysk.
   **Aktualizacja przez sieć:** K1 na dysku sam sprawdza (po połączeniu z internetem i co 6 godzin), pobiera
   nową wersję i pyta okienkiem „Jest nowa wersja K1” — instaluje dopiero po *Zainstaluj*; pobrana wersja
   czeka 20 minut, zanim K1 ją zaproponuje (gdyby ktoś przejął konto K1 na GitHubie, jest czas, żeby ją zatrzymać).
   Wszystko w **Ustawieniach → Aktualizacje**: *Sprawdź teraz*, *Sprawdzaj sam*, *Wróć do poprzedniej wersji*. K1 uruchomiony z pendrive'a powie tylko,
   że jest nowsza wersja — nagraj nowy pendrive.
   Nowe wersje wydajemy my (nowe funkcje) albo robot na GitHubie (poprawki bezpieczeństwa jądra i przeglądarki, z opisem
   „Ta aktualizacja zawiera istotne poprawki dotyczące bezpieczeństwa i jakości.”) — każda przechodzi pełne testy
   i jest podpisana kluczem K1; K1 przyjmie tylko taką.
   **Aktualizacja z pendrive'a** (K1 na dysku bez internetu): nagraj nowszy `k1-…-usb.img.xz` na pendrive, **uruchom K1
   z dysku** (bez F12), podłącz pendrive, **Ustawienia → Aktualizacje** → *Zaktualizuj K1 na dysku do …*. Wymienia tylko
   system — dane użytkownika zostają.
   K1 sprawdza odcisk i podpis systemu i nie pozwoli wrócić do starszej wersji (dlatego lepiej startować z dysku: wtedy
   sprawdza system użytkownika, a nie kod z pendrive'a).
   Nowa wersja trafia **obok** obecnej (A/B): po restarcie startuje na próbę, a gdyby nie wystartowała — wraca
   poprzednia, a K1 napisze o tym w okienku na pulpicie i w Ustawieniach → Aktualizacje. Aktualizacja wymienia też pliki
   startowe (shim, GRUB) — bezpiecznie, nawet gdy w trakcie zabraknie prądu.
8. **Przeglądarka**: menu Start → **Przeglądarka** — prawdziwy Firefox w osobnej maszynie (strefie).
   **Najpierw raz włącz wirtualizację w BIOS-ie:** X230 — F1 → Security → Virtualization → „Intel Virtualization
   Technology” i „Intel VT-d Feature”: *Enabled*; IdeaPad 110 — F2 → Configuration → „Intel Virtual Technology”:
   *Enabled*; laptopy ASUS z procesorem AMD (np. Zephyrus) — F2, tryb zaawansowany (F7) → Advanced → „SVM Mode”
   (bywa w „CPU Configuration”): *Enabled*; F10 zapisuje. Bez tego K1 powie, że przeglądarka nie może ruszyć. Sesje
   (okienko „Którą sesję otworzyć?” po kliknięciu Przeglądarki): **Ogólna** i **Bank** pamiętają zalogowania, zakładki i historię (zaszyfrowane
   w danych K1), **Prywatna** zapomina wszystko po zamknięciu. Ustawienia → **Przeglądarka**: pamięta / zapomina, zmiana
   nazwy, „Wyczyść dane…”. **Pamięć:** sesja bierze tyle pamięci, ile w tej chwili potrzebuje (najwyżej pamięć
   komputera minus 768 MB na 4 GB albo 1 GB na 8 GB, które K1 zostawia sobie), a nieużywaną oddaje K1 sama po kilku
   sekundach; na 4 GB zmieszczą się dwie lekkie sesje naraz. Gdy pamięci zaczyna brakować, K1 najpierw zabiera ją
   sesjom w tle, potem pokazuje okienko „Mało pamięci” z sesjami i „Zamknij”; ile używa każda sesja — w Zasobach.

## Klucz podpisu (jednorazowo)
Wydania K1 podpisuje GitHub kluczem, który zna tylko właściciel repozytorium (i GitHub). **Nie wklejaj go nigdzie
indziej — także w czacie.**
1. W Windowsie otwórz **PowerShell** i wklej (generuje 32 losowe bajty):
   `$b = New-Object byte[] 32; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); [Convert]::ToBase64String($b)`
2. Skopiuj wynik (44 znaki, kończy się `=`). Zapisz go też w bezpiecznym miejscu (menedżer haseł) —
   bez niego nie da się wydać aktualizacji, którą przyjmie zainstalowany K1.
3. GitHub → repozytorium **Kons-OS** → **Settings** → **Secrets and variables** → **Actions** →
   **New repository secret**: Name `K1_KLUCZ_PODPISU`, Secret: wklejony wynik → **Add secret**.
4. Następne wydanie będzie podpisane (opis wydania: „System: podpisane kluczem K1”). Zainstaluj je
   **od nowa** albo zaktualizuj — od tej chwili zainstalowany K1 przyjmie tylko wersje podpisane tym kluczem.
   Ten sam sekret daje też klucz do Secure Boot — nic więcej nie trzeba.

## Secure Boot z kluczem K1 (gdy wydanie jest podpisane)
Z włączonym Secure Boot laptop uruchomi tylko K1 podpisany kluczem K1 (podmieniony albo uszkodzony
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
- [`docs/DO_ZROBIENIA.txt`](docs/DO_ZROBIENIA.txt) — plan: co teraz, co dalej, decyzje właściciela i testy na laptopie
- [`docs/SPEC.md`](docs/SPEC.md) — specyfikacja (nadrzędna), [`docs/adr/`](docs/adr/README.md) — decyzje
- [`docs/ARCHITEKTURA.md`](docs/ARCHITEKTURA.md) — jak to jest zbudowane, mapa repo
- [`docs/komponenty/`](docs/komponenty/) — opis każdego elementu systemu
- [`docs/SLOWNIK.md`](docs/SLOWNIK.md) — pojęcia K1 (jedno słowo = jedno znaczenie)
- [`docs/WYGLAD.md`](docs/WYGLAD.md) — ustalenia wyglądu, [`docs/TESTY.md`](docs/TESTY.md) — testy
- [`docs/RYZYKA.md`](docs/RYZYKA.md) — czego system jeszcze nie chroni
- [`docs/ZALEZNOSCI.md`](docs/ZALEZNOSCI.md) — z czego korzystamy i dlaczego
- [`CHANGELOG.md`](CHANGELOG.md) — co się zmieniło w każdej wersji

## Feedback
Załóż zgłoszenie: **Issues → New issue** (szablony: *Feedback z testu*,
*Błąd*, *Pomysł*).
