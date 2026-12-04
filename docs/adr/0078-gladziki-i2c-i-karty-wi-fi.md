# 0078. Gładziki na I2C, klawisze laptopów ASUS i więcej kart Wi-Fi

- Status: Przyjęty; wdrożony w 0.14.8 (krok 4 planu 0.14.8)
- Data: 2026-12-04
- Dotyczy: ADR 0006 i 0007 (wejscie, klatka), ADR 0060 (zgoda USB — gładzik I2C jest wbudowany), ADR 0041 (Wi-Fi, pliki od
  producentów w jądrze), ADR 0077 (krok 3 — rozmiar jądra); plan `docs/archiwum/PLAN-0.14.8.txt`, krok 4, luki L17–L19, decyzje
  D6, T10, T11

## Kontekst
Do 0.14.7 K1 znał gładziki PS/2 (Synaptics, Elantech, ALPS) i Apple na USB. Prawie każdy laptop od ok. 2016 r. — Intel
i AMD, także Zephyrus G14 właściciela (D6) — ma gładzik na **I2C**: urządzenie HID (opis z ACPI „PNP0C50”) przy
kontrolerze I2C DesignWare, z przerwaniem przez linię GPIO. Bez sterowników I2C-HID, kontrolera i GPIO gładzik milczy.
Gładziki „precision” (Windows) w trybie palców zgłaszają dłoń leżącą na płycie jako osobny kontakt
(`ABS_MT_TOOL_TYPE` = `MT_TOOL_PALM`, `hid-multitouch.c`), ale emulacja wskaźnika jądra (`input_mt_report_pointer_emulation`)
liczy ją jak palec w `BTN_TOOL_*`, a `ABS_X/ABS_Y` podaje najstarszego kontaktu — przy dłoni na płycie touchpad K1
przewijałby zamiast przesuwać i szedłby za dłonią, nie za palcem.

Wi-Fi (Z KODU): iwlwifi DVM i MVM, ath9k, ath10k, rtlwifi, rtw88, rtw89 tylko 8852BE, MT7921E z plikami tylko MT7961. Zephyrus
G14 2022 ma MediaTek MT7922 (sterownik jest, plików nie było).

## Decyzja
1. **Gładziki I2C (T10).** `I2C_HID` + `I2C_HID_ACPI` (bez wersji dla Device Tree), `HID_MULTITOUCH` (przełącza gładzik
   w tryb palców, `INPUT_PROP_BUTTONPAD` dla płyty-przycisku). Kontrolery I2C DesignWare (`I2C_DESIGNWARE_CORE`,
   `_PLATFORM`): w Intelu przez LPSS od Skylake (`MFD_INTEL_LPSS_PCI`, `_ACPI`), w AMD przez ACPI „AMDI0010”
   (`X86_AMD_PLATFORM_DEVICE` — zegar kontrolera, `drivers/acpi/acpi_apd.c`). GPIO — tabela generacji w
   `docs/komponenty/jadro.md`: `PINCTRL_AMD` i Intel od Apollo Lake po Lunar / Panther Lake (`PINCTRL_BROXTON`,
   `_GEMINILAKE`, `_SUNRISEPOINT`, `_CANNONLAKE`, `_ICELAKE`, `_JASPERLAKE`, `_TIGERLAKE`, `_ALDERLAKE`, `_METEORLAKE`,
   `_INTEL_PLATFORM`). Starsze Intele z LPSS w ACPI (Haswell, Broadwell, Atom Bay / Cherry Trail — `X86_INTEL_LPSS`) —
   „Później”.
2. **Dłoń (tryb touchpada K1).** `wejscie` rozpoznaje gładzik, który oznacza dłonie (`ABS_MT_SLOT`, `_TRACKING_ID`,
   `_POSITION_X/Y` w tych samych zakresach co `ABS_X/Y`, `ABS_MT_TOOL_TYPE` do `MT_TOOL_PALM`, nie `INPUT_PROP_SEMI_MT`),
   i dla niego (`tp_dlonie`) czyta kontakty slot po slocie: palce = kontakty bez dłoni, położenie = jednego palca (tego
   samego, póki jest; zmiana palca = nowy początek ruchu, bez skoku). Dłoń nie przesuwa wskaźnika, nie przewija, nie
   stuka i nie robi prawego przycisku w rogu płyty. Gładziki PS/2 i Apple (bez typu narzędzia) — jak dotąd. Czysty kod,
   `test_touchpad` z zapisem zdarzeń jak z hid-multitouch (także wartości wrogie). Log: „touchpad (cały jest przyciskiem,
   rozpoznaje dłoń)”.
3. **Zgoda USB.** Gładzik I2C nie ma szyny USB w ścieżce sysfs (`k1_urz_na_usb`), więc jest wbudowany i nie pyta — test
   ze ścieżką Intela i AMD (`test_urz_wejscia`).
4. **Klawisze laptopów ASUS.** `HID_ASUS`: wewnętrzna klawiatura ROG („N-KEY”, USB w środku — obecna od startu, nie pyta)
   i klawiatury ASUS na I2C — włącza klawisze Fn i tłumaczy klawisze producenta (wyciszenie mikrofonu → `KEY_MICMUTE`).
   `wejscie` bierze też urządzenie z samym klawiszem mikrofonu (hid-asus podaje klawisze producenta osobno) i przepuszcza
   z urządzenia klawiszy głośności także `KEY_MICMUTE` (gui wycisza nim mikrofon od 0.13.5). Sterownik platformy
   `ASUS_NB_WMI` (klawisze Fn innych laptopów ASUS przez WMI; wymaga hwmon, podświetlenia, hotplug PCI) — „Później”, gdy
   log wejścia z laptopa pokaże, że trzeba. Jasność ekranu — „Później” (DO_ZROBIENIA, „Laptop”).
5. **Karty Wi-Fi (T11)** — wiersze `jadro/k1.config` i `jadro/oprogramowanie-kart.txt` (linux-firmware 20261019, sumy):
   - MediaTek: MT7922 (Zephyrus) i MT7902 — ten sam sterownik `MT7921E`, nowe pliki; MT7925 (Wi-Fi 7) — `MT7925E`.
   - Intel: AX211 w Meteor Lake (`ma-b0-gf-a0`, MVM); Wi-Fi 7 — `IWLMLD`: BE200 (`gl-c0-fm-c0`, karta M.2 — także w
     laptopach AMD), BE201 w Meteor / Arrow Lake (`bz-b0-fm-c0`) i w Lunar Lake (`sc-a0-fm-c0`); numer pliku — najwyższy,
     o który prosi jądro 7.3 (`c107`).
   - Realtek rtw89: 8852AE, 8852CE (Wi-Fi 6E), 8851BE, 8852BE-VT, 8922AE (Wi-Fi 7).
   - **Bez** Qualcomm ath11k / ath12k (WCN6855, WCN7850 — część laptopów AMD): potrzebują magistrali MHI, protokołu QRTR
     (nowa rodzina gniazd w jądrze) i usług QMI, a ich pliki to ok. 21 MiB w pamięci jądra — „Później”, gdy taki laptop
     się pojawi. Bez Broadcom brcmfmac (MacBooki z lat 2008–2015 mają głównie karty bez otwartego sterownika; nowsze —
     pliki tylko z macOS) — „Później”.
   Nowe pliki Wi-Fi: 18 plików, ok. 21 MiB (Intel 9 MiB, Realtek 8,4 MiB, MediaTek 3,6 MiB) — w pamięci jądra przez cały
   czas pracy, jak pliki z kroku 3. Nadzorca i siec — bez zmian: wszystkie nowe karty idą przez mac80211 i nl80211 jak
   dotychczasowe; K1 łączy się klasycznie (bez wielu łączy Wi-Fi 7 — MLO), w pasmach 2,4 i 5 GHz; sieci 6 GHz wymagają
   WPA3 (SAE), którego K1 jeszcze nie ma (DO_ZROBIENIA, „Wi-Fi”).

## Bezpieczeństwo
- Gładzik I2C i klawiatura ASUS — dane od urządzeń przez evdev jak dotąd; `wejscie` w klatce, każde zdarzenie w granicach
  protokołu, sloty poza tabelą pomijane, położenia przycinane (`test_touchpad` z wartościami wrogimi). I2C-HID i
  hid-multitouch to nowy kod jądra czytający opis urządzenia (raport HID) — urządzenie wbudowane, nie z zewnątrz (R127).
  Bez `HIDRAW`, `I2C_CHARDEV`: żaden proces nie mówi do urządzeń I2C ani HID wprost.
- Karty Wi-Fi: więcej sterowników osiągalnych z powietrza i więcej zamkniętych plików w kartach — to samo co R71, tylko
  więcej rodzin (R127). Pliki z sumą SHA-256 w repo, w podpisanym `k1.efi`.

## Rozważone i odrzucone
- **Zostawić emulację wskaźnika jądra** (jak dla PS/2) — dłoń na dużym gładziku (Zephyrus) zamieniałaby ruch palca
  w przewijanie albo w ruch za dłonią.
- **Rozpoznawać dłoń po rozmiarze kontaktu** (`ABS_MT_TOUCH_MAJOR`) — zależy od modelu; gładziki „precision” robią to same.
- **ath11k / ath12k teraz** — drugi duży podsystem (MHI, QRTR, QMI) dla kart, których właściciel nie ma; „Później”.
- **Sterownik platformy ASUS (asus-wmi)** — hwmon, krzywe wentylatorów, profile, podświetlenie: dużo kodu dla klawiszy,
  które na Zephyrusie daje hid-asus.

## Konsekwencje
- Laptopy z gładzikiem I2C (Intel od Skylake, AMD) mają gładzik jak X230: ruch, dwa palce, stuknięcia, płyta-przycisk —
  i dłoń, która nie przeszkadza. Zephyrus i inne laptopy ROG: klawisze Fn i wyciszenie mikrofonu.
- Więcej kart Wi-Fi: MT7922 / MT7902 / MT7925, Intel AX211 w Meteor Lake i Wi-Fi 7 (BE200, BE201), Realteki rtw89.
- Jądro większe o pliki Wi-Fi (ok. 21 MiB w pamięci) i sterowniki (I2C, HID, GPIO, iwlmld, mt7925, rtw89).
- **Niesprawdzone na sprzęcie** — QEMU nie udaje I2C-HID ani tych kart. CI pilnuje, że reszta działa jak dotąd (X230,
  IdeaPad, QEMU; `test-wifi` z hwsim); sprawdza właściciel na Zephyrusie (DO_ZROBIENIA, punkt 4: gładzik — ruch, dwa
  palce, stuknięcia, dłoń; klawisze Fn i mikrofon; Wi-Fi — połączenie, prędkość, po restarcie samo).
- „Później”: ath11k / ath12k, brcmfmac, asus-nb-wmi, gładziki na LPSS starszych Inteli i Atomów, gładziki SPI.
