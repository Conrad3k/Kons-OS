# 0072. Mapa dysku, wpis startowy UEFI „Kons K1”, spis sprzętu w raporcie

- Status: Przyjęty; wdrożony w 0.14.4 (krok 1 planu 0.14.8)
- Data: 2026-12-03
- Dotyczy: **korekta ADR 0018** (instalator: start z dysku tylko przez ścieżkę domyślną, bez wpisów w NVRAM), ADR 0007
  (klatki), ADR 0022 (zmienne UEFI przez efivarfs — `MokNew`), ADR 0038 (pliki startowe), ADR 0058 i 0059 (raport na
  pendrive), ADR 0003 (konfiguracja jądra); plan `docs/archiwum/PLAN-0.14.8.txt`, krok 1, luki L1–L6, decyzje D2, T1, T2

## Kontekst
Plan 0.14.8 „Uniwersalizm”: K1 ma być **dyskretny** — instalować się obok innego systemu albo na wybranym z kilku dysków,
niczego poza tym nie ruszając. Krok 1 kładzie fundament: K1 musi najpierw **widzieć**, co jest na dyskach komputera,
i umieć **startować z dowolnego dysku**. Do 0.14.3 (z kodu):
- nadzorca znał tylko partycje K1 (po nazwie K1-EFI, K1-DANE); okno Instalatora nie wiedziało, co zniknie;
- K1 na dysku startował tylko przez ścieżkę domyślną `\EFI\BOOT\BOOTX64.EFI` (ADR 0018 pkt 5 — wpisy w NVRAM odrzucone:
  „znane problemy firmware ThinkPadów”). Na dysku z Windowsem albo na drugim dysku firmware uruchomi Windows, nie K1;
- raport nie miał spisu sprzętu — krok 3 i 4 (AMD, gładziki I2C, Wi-Fi) potrzebują raportu z Zephyrusa (D6).

## Decyzja
1. **Mapa dysku (T1).** Tablice partycji na dyskach to cudze dane (#234) — **nie czyta ich nadzorca**. Czyta je program
   zapisujący (`instalator`, UID 105, ta sama klatka) w nowym trybie `K1_INST_MAPA`: nadzorca daje mu memfd z pytaniem
   (dyski: rozmiar sektora i liczba sektorów, `k1_mapa_pytanie`) i dyski otwarte **tylko do odczytu** (`O_RDONLY` —
   pisać nie pozwoli jądro). Program odpisuje mapę w ten sam memfd (stały układ, `src/wspolne/k1_mapa.h`), a nadzorca
   sprawdza ją pole po polu (`k1_mapa_sprawdz`: te same dyski, pola w zakresie, zarezerwowane zera, części po kolei, na
   dysku, bez nakładania, wolne miejsce na granicach MiB) zanim cokolwiek z niej pójdzie dalej.
   - **Dysk** = lista odcinków w kolejności: partycje (rodzaj + numer wpisu) i **wolne miejsce** między nimi (od 1 MiB,
     wyrównane do MiB, najmniej 1 MiB). Stan dysku: pusty, GPT, MBR (tylko rozpoznany — „tylko cały dysk”), uszkodzona
     tablica (obie kopie złe, partycje nachodzą albo wychodzą poza dysk — też „tylko cały dysk”); jedna zła kopia —
     czytana druga (flaga).
   - **Rodzaje** — jedna tabela `K1_RODZAJE_CZESCI` (GUID typu → rodzaj, zasada 5): partycja startowa EFI, zastrzeżona
     Microsoft, Windows, Odzyskiwanie Windows, Linux (kilka GUID-ów), macOS; partycja „Microsoft basic data” to Windows,
     gdy zaczyna ją NTFS albo BitLocker, inaczej „partycja z danymi”. K1-EFI i K1-DANE poznaje program zapisujący (nazwa
     + typ) i oddaje jako rodzaj. **Znak BitLockera** (`-FVE-FS-` na początku partycji) — flaga.
   - **Nazwy partycji z dysku nigdy nie wychodzą z programu zapisującego** — ani do okna, ani do logu, ani do raportu;
     mapa niesie tylko rodzaje, rozmiary i numery.
   - Parser czysty (`src/instalator/gpt_czytaj.c`) z testem na hoście (`test_gpt`: tablice z `sfdisk`, sektor 4096 B,
     kopie uszkodzone, nakładanie, poza dyskiem) i fuzzingiem (`fuzz_gpt`).
   - Okno dostaje mapę komunikatami `INST_MAPA` (dysk: stan, liczba części, flagi) i `INST_CZESC` (rodzaj, od i rozmiar
     w MiB, flagi, numer) zaraz po `INST_DYSK`; lista czeka na program zapisujący, a gdy nie może on teraz ruszyć — idzie
     bez mapy (dysk jak dotąd).
2. **Okno Instalatora z mapą (D2 — szkic B, wybór właściciela).** Każdy dysk to karta z cienkim paskiem (10 px) i legendą
   w dwóch kolumnach (rodzaje zebrane w grupy, kolory w `mapa_dysku.c`, rozmiary dziesiętne jak w Windowsie: „786 MB”,
   „3,4 GB”, „1 TB”). Ekran „Na pewno?” przy dysku z czymkolwiek pokazuje **co zniknie** (z mapy) i ma dwa przyciski:
   „Anuluj” (główny) i „Usuń wszystko i zainstaluj” — **nie domyślny**, Enter go nie naciska, aktywny dopiero po wpisaniu
   „USUŃ”. W tym kroku wybiera się nadal cały dysk (krok 2 — wolne miejsce). Opis ekranu: `k1_el` „dysk N”, „dysk N,
   część K”. Zrzuty wzorcowe (lista, potwierdzenie × jasny, ciemny) — po „OK” właściciela.
3. **Wpis startowy UEFI „Kons K1” (T2).** Po udanej instalacji nadzorca zapisuje zmienną `Boot####` (opcja ładowania UEFI
   2.10 §3.1.3: opis „Kons K1”, ścieżka urządzenia `HD(nr, GPT, GUID partycji K1-EFI, początek, rozmiar)/File(\EFI\BOOT\
   BOOTX64.EFI)`) i stawia ją **pierwszą w `BootOrder`** (w tym kroku tak, jak działała ścieżka domyślna; krok 2 — według
   D1). Rozstrzygnięcia:
   - **Plik: shim z `EFI/BOOT`** (ten sam, który firmware bierze ścieżką domyślną). Shim startowany spod `EFI/BOOT` szuka
     programu „fallback” (`fbx64.efi`); K1-EFI go nie ma, więc shim od razu ładuje GRUB-a z tego katalogu — sprawdzone
     w OVMF (`test-obok`, start z samego wpisu). Bez kopii w `EFI/K1` — pliki startowe i ich manifest (ADR 0038) bez zmian,
     aktualizacja przez sieć nie dotyka wpisu.
   - **GUID partycji z jądra:** nadzorca po zapisie prosi jądro o ponowne przeczytanie tablicy (`BLKRRPART` — dopiero gdy
     program zapisujący zamknął dysk, `inst_koniec`) i bierze numer, początek, rozmiar i `PARTUUID` z sysfs (jądro czyta
     naszą własną tablicę). Wynik do okna: `INST_WYNIK` d = `K1_WPIS_ZAPISANY` albo `K1_WPIS_BRAK`.
   - **efivarfs:** zmienne `Boot####` i `BootOrder` są na liście jądra (`variable_validate`: `validate_load_option`,
     `validate_boot_order`) — nie dostają atrybutu „niezmienny”, a ich treść jądro sprawdza samo. efivarfs montuje tylko
     nadzorca, na chwilę zapisu (jak `MokNew`, ADR 0022).
   - **Numer wpisu:** własny wpis K1 dla tej partycji, jeśli już jest; inaczej wpis „Kons K1” dla partycji, której już nie
     ma (K1 zainstalowany od nowa); inaczej najniższy wolny — wpisy się nie mnożą.
   - **Firmware, które wpisu nie przyjmie** (albo go skasuje): ścieżka domyślna zostaje jak dotąd (na dysku tylko z K1
     startuje i bez wpisu), okno mówi „Wybierz K1 z menu startowego komputera (F12, Esc albo F8 przy starcie).”
   - **Przy starcie z dysku** (gdy nadzorca potwierdza start, 15 s po pierwszym obrazie): wpis jest — nic; zniknął (np. po
     aktualizacji firmware albo przywróceniu ustawień) — odtworzony **na końcu** `BootOrder` (kolejność właściciela
     zostaje). Start z pendrive'a niczego nie zapisuje. Log mówi, z którego wpisu firmware uruchomił K1 (`BootCurrent`).
   - Bajty wpisu i edycja `BootOrder` — czysty kod `src/wspolne/k1_efi_wpis.c` z testem (`test_efi_wpis`; `efibootmgr`
     czyta to, co K1 zbudował) i fuzzingiem (`fuzz_efi_wpis`); czytanie sprawdza każdy węzeł ścieżki i jej koniec.
4. **Spis sprzętu w raporcie.** Raport (tryb ratunkowy, Ustawienia → Informacje) ma dział „Sprzęt”: model komputera
   z firmware (DMI: producent, model, płyta, BIOS — **bez numerów seryjnych i UUID**), procesor (CPUID), urządzenia PCI
   (numery, podsystem, klasa, sterownik albo „bez sterownika”), USB (numery i klasa, interfejsy ze sterownikami),
   identyfikatory ACPI obecnych urządzeń (ile i sterownik), I2C, urządzenia wejścia (nazwa z jądra i numery), karty
   dźwięku i kodeki HDA, mapa dysków (rodzaje i rozmiary). Tekst ze sprzętu — tylko drukowalne ASCII, najwyżej 64 znaki.
   Raport najpierw prosi program zapisujący o mapę dysków, a na pendrive idzie, gdy ten skończy (`raport_po_mapie`).
   Jądro: **`CONFIG_DMI` i `CONFIG_DMIID` włączone** (dotąd na liście „świadomie nie chcemy” — wypełnienie z
   `allnoconfig`, ADR 0003; zdjęte z `jadro/k1-odrzucone.txt`). DMI daje też poprawki jądra dla konkretnych modeli
   (`dmi_check_system` w sterownikach ACPI, i915, touchpadów, dźwięku) — dla „Uniwersalizmu” to zaleta.

## Bezpieczeństwo
- Obce tablice czyta program w klatce z dyskami tylko do odczytu; nadzorca sprawdza odpowiedź pole po polu. Złośliwa
  tablica może najwyżej dać złą (ale sprawdzoną, spójną) mapę albo „uszkodzona tablica”.
- Nazwy z dysku (obcy tekst, także ze znakami sterującymi) nie wychodzą z klatki — test negatywny `test-obok`.
- Zapis zmiennych UEFI: tylko `Boot####` (własny numer albo wpis „Kons K1” dla nieistniejącej partycji) i `BootOrder`;
  cudzych wpisów K1 nie zmienia ani nie usuwa. Ryzyko firmware, które źle znosi zapis zmiennych — `docs/RYZYKA.md`.
- Raport: tylko liczby, identyfikatory i nazwy urządzeń — nic z danych użytkownika (niezmiennik 8).

## Rozważone i odrzucone
- **Mapę czyta nadzorca** — parser obcych danych w procesie z pełnymi uprawnieniami (#234); odrzucone.
- **Kopia shima w `EFI/K1` i wpis na nią** — drugi zestaw plików startowych do aktualizowania i sprawdzania; shim spod
  `EFI/BOOT` działa (fallback go nie zatrzymuje). Wrócimy, jeśli jakieś firmware odrzuci wpis na ścieżkę domyślną.
- **`efibootmgr` w K1** — obca biblioteka (efivar) w nadzorcy; bajty wpisu to ok. 100 wierszy czystego C z testem.
- **Nazwy partycji w oknie („nazwa z dysku”)** — plan dopuszczał je w oknie; mapa ich nie niesie wcale (prościej
  i bezpieczniej), okno pokazuje rodzaje.
- **Odtwarzanie wpisu na początku `BootOrder`** — nadpisałoby kolejność, którą właściciel ustawił w firmware.

## Konsekwencje
- Instalator wie, co jest na każdym dysku; krok 2 dostaje „wolne miejsce” gotowe do kliknięcia.
- K1 startuje z dowolnego dysku przez swój wpis; na ThinkPadach (ADR 0018: „bywa ryzykowne”) — sprawdza właściciel na X230
  i IdeaPadzie (menu F12 pokazuje „Kons K1”).
- Jądro trochę większe (DMI) i z poprawkami dla modeli.
- Testy: `test-obok.sh` (nowy), `test-m5f` (ekran „Na pewno?”), `test-ratunek` (sprzęt w raporcie), `test-wzorce`
  (okno z mapą); na hoście `test_gpt`, `test_efi_wpis`, `fuzz_gpt`, `fuzz_efi_wpis`, `test_komunikat`.
