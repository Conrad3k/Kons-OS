# 0077. Procesory i karty graficzne AMD: amdgpu, karta ekranu, usypianie urządzeń, mikrokod

- Status: Przyjęty; wdrożony w 0.14.8 (krok 3 planu 0.14.8)
- Data: 2026-12-04
- Dotyczy: ADR 0003 (minimalne jądro, lista „świadomie nie chcemy” — tu `CONFIG_PM` zdjęte decyzją właściciela D5),
  ADR 0049 i 0051 (karty Intela, generacje — tu tabela generacji AMD obok), ADR 0054 (dźwięk — wybór karty dźwiękowej),
  ADR 0042 (strefy — AMD-V), ADR 0041 (pliki od producentów w jądrze); plan `docs/archiwum/PLAN-0.14.8.txt`, krok 3, luki
  L12–L16, decyzje D5, D6, T6–T9

## Kontekst
Do 0.14.7 K1 znał tylko sprzęt Intela: karty i915 (obraz z firmware na każdej innej), częstotliwość `intel_pstate`, kodeki
dźwięku Realtek i Conexant przy kontrolerze Intela. Właściciel kupił ASUS ROG Zephyrus G14 (2022, D6: Ryzen 7 6800HS
z kartą zintegrowaną Rembrandt + Radeon RX 6700S — Navi 23). Laptop z dwiema kartami ma ekran wbudowany na jednej z nich,
a numery kart (`card0`, `card1`) nie mówią na której. Nieużywany Radeon bez usypiania urządzeń (`CONFIG_PM` — na liście
„świadomie nie chcemy” od ADR 0003) pracuje cały czas: ciepło i krótsza bateria nawet na pulpicie.

Z kodu (przed krokiem): `urzadzenia.c` otwierał pierwszą kartę `dri/cardN`, jaka się otworzyła; usługa dźwięku dostawała
pierwszą kartę dźwiękową z odtwarzaniem (na AMD to wyjście HDMI karty graficznej — osobna karta dźwiękowa z niższym
numerem); Zasoby → „Karta graficzna” znały tylko i915.

## Decyzja
1. **Karty AMD do obrazu (T6).** `DRM_AMDGPU` z Display Core (`DRM_AMD_DC`, `DRM_AMD_DC_DCE`) — przejmuje obraz od
   simpledrm jak i915. Bez kart GCN 1 i 2 (`DRM_AMDGPU_SI`, `_CIK` — w jądrze domyślnie sterownik radeon, którego K1 nie
   ma), buforów z pamięci procesu (`USERPTR`), obliczeń (`HSA_AMD` — `/dev/kfd`, drugi interfejs do karty) i kamery (`ISP`).
   Pliki od producenta — wiersze `jadro/oprogramowanie-kart.txt` (linux-firmware 20261019, sumy) według **tabeli
   generacji AMD** (`docs/komponenty/jadro.md`): każda generacja ma wszystkie pliki, o które prosi jej sterownik
   (`MODULE_FIRMWARE` i `FIRMWARE_*` w `drivers/gpu/drm/amd` jądra 7.3).
   - **Reguła z kodu sterownika:** od Vegi / Ravena (gfx9) amdgpu prosi o pliki w `amdgpu_device_ip_early_init`, zanim
     przejmie obraz (`aperture_remove_conflicting_pci_devices` jest dopiero potem) — karta bez plików zostawia obraz
     z firmware jak dotąd. GCN 3 i 4 (Carrizo, Stoney, Tonga, Fiji, Polaris, VegaM) proszą o część plików **po** przejęciu
     — brak pliku gasi ekran, więc ich pliki są wszystkie.
   - **Bez plików (obraz z firmware):** karty tylko do komputerów stacjonarnych (Navi 21, 31, 32, Vega 10/12/20, RX 9000)
     i Van Gogh (Steam Deck). Razem 361 plików, 57,3 MiB.
   - **Rozmiar:** bzImage 15,5 → 23,9 MB, `k1.efi` 23,2 → 32,2 MB (miejsce A/B 768 MiB — zapas duży), ISO 32 → 41 MB.
     Pliki AMD leżą w pamięci jądra przez cały czas pracy (`.rodata`, także na X230 i IdeaPadzie). Zmierzone w CI (QEMU,
     1 GiB): jądro zajmuje o ok. 70 MiB więcej (kod +8 MiB, `.rodata` +62 MiB) — tyle mniej dostają K1 i strefy.
   Węzeł `card` karty AMD dostaje tylko ekran; węzła render nie dostaje nikt (szybka grafika i filmy na Radeonie — krok 5).
2. **Karta ekranu (T7).** Nadzorca zbiera karty z sysfs (`class/drm/cardN` i ich złącza `cardN-<typ>-<i>/status`) i daje
   ekranowi **kartę ekranu**: tę, do której podłączony jest ekran wbudowany laptopa (złącze eDP, LVDS albo DSI w stanie
   „connected”), inaczej tę z jakimkolwiek podłączonym ekranem, inaczej tę ze złączem, inaczej pierwszą; przy równych —
   najniższy numer. Czysta reguła `k1_karta_ekranu` (`src/wspolne/k1_karty.c`, test `test_karty`) — ta sama na laptopie
   z Intelem i Radeonem i z przełącznikiem „tylko Radeon” w BIOS-ie (MUX: wtedy eDP jest na Radeonie). Nadzorca czeka na
   karty do 5 s (sterowniki zgłaszają złącza po kolei), log: „karta ekranu: card1 (amdgpu), z ekranem laptopa; kart
   graficznych: 2”. Zasoby → „Karta graficzna” pokazują kartę ekranu (`karta_ekranu_nr`); amdgpu: obciążenie z
   `device/gpu_busy_percent`, taktowanie z `device/pp_dpm_sclk` (czysty parser `k1_karta_amd_takt`, test
   `test_karta_pomiar`). Pobór mocy karty — tylko RAPL „uncore” Intela; procesory AMD tej domeny nie mają (nieznany).
3. **Usypianie urządzeń (D5 „A”, 2026-12-03).** `CONFIG_PM` — zdjęte z `jadro/k1-odrzucone.txt` przez właściciela — tylko
   usypianie urządzeń w czasie pracy (runtime PM); `SUSPEND` wprost wyłączony, `HIBERNATION` wymaga `SWAP` (K1 go nie ma):
   **usypiania i hibernacji całego komputera dalej nie ma.** sysfs jest w K1 tylko do odczytu — działają wyłącznie
   ustawienia domyślne sterowników: amdgpu usypia nieużywaną drugą kartę (BOCO / BACO), i915 usypia kartę zintegrowaną
   sam, USB — tylko koncentratory bez urządzeń; kodek dźwięku analogowy nie zasypia sam
   (`SND_HDA_POWER_SAVE_DEFAULT=0` — kartę zatrzymuje usługa dźwięku po 5 s ciszy, jak dotąd).
   - **Kodek HDMI AMD** (`SND_HDA_CODEC_HDMI` + `_HDMI_ATI`): wyjście dźwięku HDMI Radeona to osobna funkcja PCI, od
     której karta zależy (`quirk_gpu_hda`) — dopóki ona nie śpi, karta też nie. Sterownik kodeka HDMI AMD ustawia
     `auto_runtime_pm` (kodek zasypia po 3 s mimo `power_save=0`), ogólny parser kodeków — nie. Dźwięku przez HDMI K1
     dalej nie wybiera. Kodeki HDMI Intela, NVIDII, Tegry i „simple” — wprost wyłączone (X230 i IdeaPad: kodek HDMI Intela
     obsługuje teraz część ogólna HDMI zamiast ogólnego parsera — analogowy bez zmian).
4. **Karta dźwiękowa usługi dźwięku (T9).** Nadzorca daje usłudze dźwięku urządzenie odtwarzania analogowe — HD Audio
   numeruje je 0 (`sound/hda/common/codec.c`: HDMI 3, 7, 8, 9; S/PDIF 1) — z najniższej karty; jeśli przez 5 s od startu
   systemu żadnej karty z urządzeniem 0 nie ma, bierze jakiekolwiek (najniższa karta, potem urządzenie). Nagrywanie —
   pierwsze urządzenie nagrywania tej samej karty. Czysta reguła `k1_karta_dzwieku` (`test_karty`).
   Zephyrus G14 2022: kodek Realtek ALC289 (rodzina ALC269 — jest), kontroler HD Audio AMD (`SND_HDA_INTEL` zna go
   bez zmian). Wzmacniacze Cirrus CS35L41 (ASUS od 2023) i mikrofon cyfrowy przez ACP (`SND_SOC`) — **„Później”**, po
   raporcie z laptopa.
5. **Procesor AMD.** `CPU_SUP_AMD` wpisany wprost (x86 włączał go sam), `X86_AMD_PSTATE` (Zen 2 i nowsze, ACPI CPPC; tryb
   „active” z EPP — domyślny sterownika; bez niego Ryzen stoi na częstotliwości z firmware). Poprawki procesorów AMD
   (`MITIGATION_UNRET_ENTRY`, `_IBPB_ENTRY`, `_SRSO`, `_TSA`, `_RETBLEED`) były już włączone (`sprawdz-kspp.sh` — bez
   nowych braków). Temperatura procesora (`SENSORS_K10TEMP`) — nie: Zasoby nie pokazują temperatury.
6. **Mikrokod (T8).** Mikrokod procesorów AMD wbudowany w jądro: `amd-ucode/microcode_amd_fam{15h,16h,17h,19h,1ah}.bin`
   w tabeli plików (0,3 MiB) — jądro wgrywa go samo przy starcie (`get_builtin_microcode`), poprawki błędów i dziur
   procesora bez czekania na BIOS. Mikrokod Intela nie jest w linux-firmware (osobne repozytorium Intela, inny format
   pliku dla jądra) — **„Później”**, razem z odświeżaniem przez robota.
7. **Strefy na AMD-V** — bez zmian w kodzie (`KVM_AMD` był). README: „SVM Mode” w BIOS-ie ASUS. Sprawdza właściciel na
   Zephyrusie.

## Bezpieczeństwo
- amdgpu to jeden z największych sterowników jądra, a pliki od producenta wykonują się w karcie (jak pliki i915 i Wi-Fi —
  R125). Do sterownika ma dostęp tylko ekran (węzeł `card`, DRM master od nadzorcy); węzła render karty AMD nie dostaje
  nikt, `/dev/kfd` nie istnieje (bez HSA), bez userptr.
- `CONFIG_PM` nie daje żadnemu procesowi nowego interfejsu: sysfs tylko do odczytu, klatki bez ścieżek; nie ma usypiania
  komputera, więc nie ma też stanu „po wybudzeniu” (klucze skarbca w pamięci, ekran blokady) do zaprojektowania.
- Wybór karty i urządzenia dźwięku — czyste reguły na liczbach z sysfs (nazwy złączy porównywane tylko z tabelą),
  test na hoście.

## Rozważone i odrzucone
- **Pierwsza karta z brzegu** (jak dotąd) — na Zephyrusie zwykle Radeon bez ekranu: czarny ekran albo pulpit na złym
  wyjściu.
- **Wszystkie karty AMD z plikami** (także stacjonarne) — kolejne ok. 50 MiB w pamięci każdego laptopa dla kart, których
  w laptopach nie ma; bez plików zostaje obraz z firmware.
- **`VGA_SWITCHEROO`** (usypianie starszych laptopów z dwiema kartami przez ATPX) — wymaga konsoli framebuffer (`FB`),
  której K1 nie ma; nowsze laptopy (BOCO, od ok. 2019) go nie potrzebują.
- **Usypianie kodeka analogowego przez PM** — zmienia zachowanie dźwięku na X230 i IdeaPadzie; „Później”, po pomiarze.
- **Mikrokod Intela teraz** — trzecie źródło plików (repozytorium Intela) i inne składanie; razem z robotem.

## Konsekwencje
- Laptopy z kartami AMD (zintegrowanymi od 2015 i osobnymi Radeonami laptopów do RDNA 3) mają pulpit przez sterownik karty
  (zmiana trybu, page flip), nieużywany Radeon zasypia, częstotliwość Ryzena zmienia się.
- Każdy laptop ma ok. 70 MiB mniej pamięci dla K1 i stref (pliki AMD i kod amdgpu w jądrze, R125). Testy QEMU: ekran
  awarii przez UEFI dostaje 512 MiB (w 256 MiB OVMF nie mieści już jądra), test stref 1088 MiB zamiast 1 GiB (granica
  balonu powyżej startu, jak przedtem).
- **Niesprawdzone na sprzęcie AMD** — QEMU nie udaje kart AMD. CI pilnuje, że reszta działa jak przedtem (X230, IdeaPad,
  QEMU — także z `CONFIG_PM`); sprawdza właściciel na Zephyrusie (DO_ZROBIENIA: pulpit kartą AMD, Zasoby, bateria
  w spoczynku, głośniki i słuchawki, przeglądarka z „SVM Mode”).
- „Później”: obie karty w Zasobach, pobór mocy karty AMD (hwmon), dźwięk przez HDMI, CS35L41 i mikrofon ACP, mikrokod
  Intela, usypianie kodeka analogowego, starsze laptopy z ATPX (Radeon nie zaśnie).
