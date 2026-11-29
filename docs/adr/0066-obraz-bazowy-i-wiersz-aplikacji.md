# 0066. Obraz bazowy, warstwa aplikacji i zgody w wierszu strefy

- Status: Przyjęty; część 1a wdrożona (plan 0.14.0, krok 1a: punkty T1–T3); T4 (obraz aplikacji w skarbcu) — krok 1b
- Data: 2026-11-29
- Dotyczy: ADR 0064 (aplikacje ze Sklepu: pkt 3 — wiersz w kodzie K1, pkt 8 — obraz bazowy), ADR 0050 (obraz przeglądarki
  w miejscu A/B), ADR 0042 (VMM strefy, urządzenia virtio), ADR 0043 (przeglądarka w strefie, łącznik), ADR 0046 (strefa
  pobierania), ADR 0047 (robot — tabele pakietów), ADR 0054 i 0065 (dźwięk, mikrofon strefy); plan `docs/PLAN-0.14.0.txt`,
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
4. **T4 (krok 1b)** — obraz aplikacji ze Sklepu w skarbcu, sprawdzany drzewem skrótów przy każdym odczycie: ten ADR
   dostanie punkt 4, gdy krok 1b go wdroży.

## Konsekwencje
- Robot (ADR 0047) odświeża obie tabele (`scripts/robot.sh`) i może zmieniać `strefy/baza.txt`; lista plików robota
  w `robot.yml` i `AGENTS.md` ma ją także. Otwarty PR człowieka, który zmienia którąś z tabel, wstrzymuje robota (jak
  dotąd `strefy/przegladarka.txt`).
- Testy QEMU z rdzeniem na `/dev/vda` dostają po jednym dysku virtio na obraz (`uruchom-qemu.sh --obraz-strefy
  PLIK[,PLIK…]`, od adresu 0x1b); `test-strefa` psuje warstwę przeglądarki i sprawdza, że dobra baza obok niej jest
  przyjęta.
- Stanowisko (`scripts/stanowisko.sh`) dalej ma oba drzewa razem: `build/strefa-przegladarka`.
