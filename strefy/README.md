# Obrazy stref (0.10.0, ADR 0042, 0043)

| Plik | Co to jest |
|---|---|
| `baza.txt` | (0.14.0 krok 1, ADR 0066) Tabela pakietów Debiana 13 **obrazu bazowego** stref: biblioteki, których potrzebuje każda aplikacja w strefie (GTK 3, ALSA, D-Bus jako biblioteka, X11/XCB, fontconfig z czcionkami, curl i certyfikaty strefy pobierania, libdrm, libva). Ten sam układ wierszy co `przegladarka.txt`. |
| `przegladarka.txt` | Tabela pakietów Debiana 13 **warstwy przeglądarki** (do 0.13.5 — całego obrazu): Firefox, polski interfejs i to, czego z ich zależności nie ma w bazie; pakiet, wersja, archiwum, SHA-256, ścieżka. Obie tabele pisze tylko `scripts/odswiez-strefe.py` (najpierw bazę, potem warstwę bez tego, co ma baza); budowa (`scripts/zbuduj-strefe.sh`) sprawdza sumę każdego pakietu. |
| `przegladarka/k1.js` | Ustawienia Firefoksa w strefie (zablokowane): polski interfejs, połączenia tylko przez przekaźnik (SOCKS5), bez aktualizacji i telemetrii. W obrazie: `/etc/firefox-esr/k1.js`. |
| `przegladarka/policies.json` | Zasady Firefoksa (to samo, czego nie da się ustawić w `k1.js`). W obrazie: `/usr/share/firefox-esr/distribution/policies.json`. |
| `klawiatura-pl.xkb` | Mapa klawiatury PL dla kompozytora strefy (`wl_keyboard.keymap`), skompilowana z `xkb-data` Debiana 13 (reguły evdev, model pc105, układ pl) przez libxkbcommon. Nowa mapa: ta sama kompilacja z nowego `xkb-data` (zmiana tylko przy zmianie układu). |
| (aplikacje ze Sklepu) | (0.14.0 krok 1b, ADR 0066 pkt 4) Warstwa **aplikacji ze Sklepu** nie leży w miejscu A/B: K1 pobiera ją (strefą pobierania) do skarbca i sprawdza drzewem skrótów przy każdym odczycie (VMM). Format ten sam co tu — SquashFS z drzewem dm-verity (`verity` w `scripts/wspolne.sh`). W obrazie testowym jest też **aplikacja próbna** (`warstwa_aplikacji_probnej` w `scripts/zbuduj-obraz.sh`: jeden plik do odczytu przez gościa, bez pakietów). |
| `discord.txt` | (0.14.0 krok 3, ADR 0070) Tabela pakietów **warstwy Discorda**: biblioteki Electrona, których nie ma w bazie (NSS, NSPR, SQLite, libXss, libXtst, libnotify) — bez samego Discorda (ADR 0064 pkt 5: pobiera go program startowy w strefie, `src/strefa/gosc/aplikacja.c`). Pisze ją `scripts/odswiez-strefe.py` (lista `APLIKACJE`, robot), buduje `scripts/zbuduj-strefe.sh` jako `build/wynik/k1-sklep-discord.img` — zasób wydania, linia w katalogu Sklepu. Które aplikacje buduje wydanie: `scripts/aplikacje-sklepu.py` (wiersze `SKLEP` w `K1_STREFY` z tabelą tutaj). |
| `klucze/debian-trixie.gpg` | Klucze archiwum Debiana 13 (automatyczny, bezpieczeństwa, wydania stabilnego) - sprawdzają podpis `InRelease`. |

## Skąd klucze Debiana 13 (łańcuch zaufania, 2026-11-15)
1. Pakiet `debian-archive-keyring` 2023.4ubuntu1 z archiwum Ubuntu 24.04 (`apt-get download` — podpisy Ubuntu
   sprawdza apt) — ma klucze Debiana 12, nie 13.
2. Tymi kluczami: `InRelease` gałęzi bookworm (dobry podpis kluczy „12/bookworm”), z niego suma `Packages.xz`, z niego
   suma pakietu `debian-archive-keyring_2023.3+deb12u2_all.deb` (f699e2f8…b4b8).
3. Z tego pakietu: `debian-archive-trixie-automatic.gpg`, `-trixie-security-automatic.gpg`, `-trixie-stable.gpg`
   (sklejone w `debian-trixie.gpg`, SHA-256 dbc72305…05db). Sprawdzone: dobre podpisy `InRelease` trixie
   i trixie-security.

Nowe klucze (Debian 14): ten sam łańcuch od kluczy, które już są zaufane.
