# 0084. Muzyka: aplikacja z biblioteką i dekoder muzyki w klatce

- Status: Przyjęty; wdrożony w 0.17.5
- Data: 2026-12-06
- Dotyczy: SPEC §7 („dekodery”), ADR 0032 (dekoder obrazów — wzór), ADR 0030 (typy plików i aplikacje), ADR 0054
  i 0055 (usługa dźwięku, tor dźwięku 48 kHz), ADR 0037 (Podgląd — prawa w skarbcu dla folderów); prośba właściciela
  z 2026-12-06 („wersja 0.17.5 … systemowa aplikacja muzyka, która będzie obsługiwać formaty FLAC, MP3 i parę innych …
  prosty system biblioteki”; plakietki „Lossless” i „Hi-Res Lossless” jak w Apple Music; „jakość dźwięku to absolutny
  priorytet w K1”; 24 bity i wyższe kHz, „jeśli to nie ograniczenie architektoniczne”)

## Kontekst
K1 ma usługę dźwięku z torem zmiennoprzecinkowym (korektor, Kons Spatial Audio), ale nic natywnego, co gra muzykę
użytkownika. Pliki muzyki ze skarbca były „Plikiem” (typ INNY). Plik muzyki jest wrogi jak zdjęcie: parsery MP3, FLAC
i Ogg to typowe miejsca błędów pamięci.

## Decyzja
1. **Aplikacja Muzyka** (`K1_APLIKACJE`: numer 11, profil 28, UID 210) — prosta biblioteka i odtwarzacz w jednym oknie
   (`komponenty/aplikacje.md`). Biblioteka to pliki muzyki z folderu Muzyka (z folderami w nim) i z folderów plików
   otwartych w Muzyce; grupowanie: wykonawca → album → numer → tytuł. Domyślna aplikacja rodziny „muzyka”
   (`K1_OTWIERANIE`); w menu Start, nie na pasku przy pierwszym starcie.
2. **Cztery nowe typy plików, rodzina „muzyka”** (`K1_TYPY`, `K1_RODZINY`): MP3, FLAC, WAV, Ogg Vorbis — skarbiec
   rozpoznaje je po treści. Pliki zapisane przed 0.17.5 zostają typu INNY (skarbiec nie zmienia typu istniejących plików);
   widzi je Muzyka po ponownym skopiowaniu. AAC/M4A, ALAC, Opus — „Później”.
3. **Dekoder muzyki** — usługa jednorazowa w klatce (`K1_SYSTEM`: profil 29, UID 112, `NA_PROSBE`), na wzór dekodera
   obrazów (ADR 0032): jeden proces na plik, uruchamia go nadzorca na prośbę Muzyki, kanał tylko do niej, seccomp jak
   dekoder obrazów, bez ścieżek, limity pamięci i procesora z jednej tabeli (`k1_muzyka.h`). Dwa zadania: **OPIS**
   (pierwszy kawałek pliku → tagi i nagłówki, dla biblioteki) i **GRAJ** (cały plik → próbki w częściach). Muzyka nie
   czyta ani bajtu pliku: przekazuje kawałki od skarbca bez czytania, z powrotem sprawdza opis pole po polu i części
   próbek. Komunikaty: `MUZYKA_DEKODER`, `MUZYKA_KANAL`, `DEKM_*` (`komponenty/dekoder_muzyki.md`).
4. **Biblioteki dźwięku** — `dr_mp3`, `dr_flac`, `dr_wav` (MIT-0 / public domain) i `stb_vorbis` (public domain / MIT),
   każda w jednym pliku, statycznie tylko w dekoderze muzyki, na pliku w pamięci, bez funkcji plikowych
   (`docs/ZALEZNOSCI.md`). Tagi i nagłówki czyta nasz kod (`tagi.c`, `opis.c`) — czysty, testowany i fuzzowany.
   Własny dekoder MP3/Vorbis to tysiące wierszy nowego kodu bez lat fuzzingu, jakie mają te biblioteki.
5. **Jakość dźwięku najpierw.** Dekoder daje próbki **F32, 48 kHz** — format pierścieni usługi dźwięku — bez zaokrągleń
   i bez ditheru (kwantyzuje raz usługa, dla karty): plik 48 kHz — bit w bit, plik 24 bity — do karty w 24 bitach, gdy
   karta je przyjmuje. Inna częstotliwość (8–384 kHz) — filtr wielofazowy z oknem Kaisera (ok. −100 dB poza pasmem,
   dokładny stosunek częstotliwości, każda faza policzona). Muzyka jest nowym klientem usługi dźwięku (wiersz
   `MUZYKA` w `K1_DZW_KLIENCI`, pierścień F32): przechodzi przez głośność K1, korektor i Kons Spatial Audio jak każdy dźwięk.
6. **Wyższe częstotliwości bez przeliczania („bit w bit” ponad 48 kHz)** — ograniczenie architektury, nie tej wersji:
   usługa dźwięku i cały tor (korektor, scena, mieszanie klientów, mikrofon) liczą przy 48 kHz (ADR 0054, 0055). Granie
   88,2–192 kHz wprost wymaga zmiany toru (częstotliwość karty zależna od tego, co gra, albo tryb wyłączny dla jednego
   klienta) — osobny ADR; w `docs/DO_ZROBIENIA.txt` jako „Później”.
7. **Plakietki jakości** (tabela `K1_MUZ_JAKOSCI`): „Hi-Res Lossless” — plik bezstratny, ≥ 24 bity i ponad 48 kHz;
   „Lossless” — plik bezstratny, ≥ 16 bitów; MP3 i Ogg Vorbis — bez plakietki. Plakietka opisuje **plik**, nie wyjście
   (punkt 6) — tak jak w Apple Music na sprzęcie bez przetwornika Hi-Res.
8. **Prawa w skarbcu**: Muzyka (`Z_MUZYKA`) — tylko lista i odczyt plików muzyki z folderu Muzyka i folderów otwartych
   w niej; nic nie tworzy, nie zmienia, nie przenosi do Kosza.

## Skutki
- Nowa usługa i aplikacja: klatki `KLATKA_DEKODER_MUZYKI` i profil Muzyki (64 MiB — pierścień i okno; części próbek liczą
  się w cgroup dekodera), testy: `test_muzyka`, `test_muzyka_aplikacja`, `fuzz_muzyka`, `test_komunikat`, próby w klatkach,
  `scripts/test-muzyka.sh` (QEMU z kartą HDA zapisującą do WAV).
- Ustawienia → Aplikacje mają wiersz „Muzyka (MP3, FLAC, WAV, Ogg Vorbis) — Muzyka”; menu Start — wiersz „Muzyka”.
- Ryzyka: R129 (biblioteki dźwięku w C), R130 (plik sprzed 0.17.5 jako „Plik”) — `docs/RYZYKA.md`.
