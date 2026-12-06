# Komponent: dekoder muzyki (MP3, FLAC, WAV, Ogg Vorbis)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.17.5); PRZETESTOWANE na hoście (`test_muzyka`, `fuzz_muzyka`, `test_komunikat`), w systemie (próba w klatce, limit pamięci) i w QEMU (`test-muzyka.sh`: opisy czterech utworów, uszkodzony FLAC, ton WAV 24 bity / 96 kHz z karty QEMU) |
| **Pliki** | `src/dekoder_muzyki/main.c` (usługa: jedna prośba, plik kawałkami, odpowiedź), `opis.c` (opis z nagłówków: długość, częstotliwość, bity, kanały), `tagi.c` (ID3v2, ID3v1, komentarz Vorbis, RIFF INFO), `biblioteki.c` (dekodery z `src/zewnetrzne/muzyka`), `przelicz.c` (dowolna częstotliwość → 48 kHz), `graj.c` (cały plik → części próbek); `src/wspolne/k1_muzyka.{c,h}` (limity, rekord opisu, plakietki jakości), `k1_kom_muzyka.c` (sprawdzanie komunikatów); `src/nadzorca/muzyka.c` (uruchamianie), `profile.c` (klatka); klient — `src/aplikacje/muzyka/dekoder.c` |
| **Decyzje** | ADR 0084; wzór — dekoder obrazów (ADR 0032), SPEC §7 „dekodery” |

## Cel
Zamienić jeden plik muzyki na to, czego potrzebuje aplikacja Muzyka — opis do biblioteki albo próbki do grania — tak,
żeby obcy plik nie dotknął niczego poza jednym, krótko żyjącym procesem bez uprawnień. Formaty: rodzina „muzyka”
w `K1_TYPY` (MP3, FLAC, WAV, Ogg Vorbis); skarbiec rozpoznaje je po treści (`k1_dok_typ`), nigdy po nazwie.

## Granica zaufania
Plik jest wrogi. Nagłówki i tagi czyta nasz kod (`opis.c`, `tagi.c` — czyste, testowane i fuzzowane; każda długość
w granicach, tekst tagów: poprawny UTF-8 bez znaków sterujących — zły bajt zamienia się w spację, `k1_muz_tekst`), dźwięk
— biblioteki z jednego pliku (`dr_mp3`, `dr_flac`, `dr_wav`, `stb_vorbis`, `docs/ZALEZNOSCI.md`) na pliku w pamięci, bez
żadnych funkcji plikowych. Prośbę przyjmuje tylko od Muzyki (UID sprawdzany przez `SO_PASSCRED`), plik tylko jako kolejne
zapieczętowane memfd dokładnie zapowiedzianych rozmiarów. Muzyka sprawdza odpowiedź: opis pole po polu
(`k1_muz_opis_czytaj`: znacznik, zakresy, zera, każdy tekst), każdą część próbek — rozmiar i pieczęcie.

**Jednorazowy:** jedna prośba, odpowiedź, koniec procesu. Przejęty dekoder (np. błąd w bibliotece) nie widzi następnego
pliku ani niczego poza kanałem do Muzyki. Do logu trafia tylko typ, częstotliwość, długość i czas — nigdy tag ani nazwa.

## Dwa zadania (`DEKM_UTWOR` b)
- **OPIS** — z pierwszego kawałka pliku (najwyżej 1 MiB, `K1_MUZ_OPIS_BAJTY` = jeden `DOK_CZYTAJ`): tagi (tytuł,
  wykonawca — gdy go nie ma, wykonawca albumu — album, numer, rok) i to, co mówią nagłówki: częstotliwość, bity (pliki
  bezstratne), kanały, długość (FLAC, WAV, MP3 z nagłówkiem Xing/VBRI — dokładnie; MP3 bez niego — z przepływności;
  Ogg Vorbis — z nominalnej przepływności). Dla biblioteki: plik po pliku.
- **GRAJ** — cały plik: opis (z całego pliku: ID3v1 na końcu MP3, długość z próbek), potem próbki w częściach
  (`DEKM_PROBKI`): pierwsza — 2 s (Muzyka gra od razu), dalej po 30 s; dekoder idzie dalej, gdy pierwsza już gra
  (dekoduje dużo szybciej, niż się gra). Koniec po ostatniej części.

## Próbki: 48 kHz, F32, bez zaokrągleń
Usługa dźwięku gra 48 kHz (ADR 0054, tor dźwięku ADR 0055) i przyjmuje pierścień F32 (`K1_DZW_FORMAT_F32`). Dekoder daje
dokładnie to: dwa kanały float, przeplatane (±1,0 — pełna skala); mono — ten sam w obu, więcej kanałów — dwa pierwsze.
- **48 kHz** — próbki takie, jak w pliku, bit w bit (przeliczenie z 24 bitów do float jest dokładne).
- **Inna częstotliwość** (8–384 kHz) — `przelicz.c`: filtr wielofazowy z oknem Kaisera (ok. −100 dB poza pasmem),
  dokładny stosunek 48000 / częstotliwość w najmniejszych liczbach, każda faza policzona (nigdy interpolowana), bez
  zaokrągleń i bez ditheru (usługa dźwięku kwantyzuje raz, dla karty). Pomiar (`test_muzyka`): ton 1 kHz 44,1 → 48 kHz —
  błąd 1,1·10⁻⁶ pełnej skali; ton 30 kHz z pliku 96 kHz (nie może istnieć przy 48 kHz) zostaje na 1,2·10⁻⁶; liczba ramek
  dokładnie taka, jaką daje długość.
- Próbki poza ±1,0 (np. MP3 ze zbyt głośnym materiałem) dekoder przycina sam przed wysłaniem; NaN → 0.
- Plik 24 bity: dociera do karty w 24 bitach, gdy karta je przyjmuje (usługa dźwięku wybiera najlepszy format karty).

Szybkość (host, jeden rdzeń Xeona 2,3 GHz, `-O2`, minuta stereo — dekodowanie z przeliczeniem): WAV 44,1 kHz 0,25 s,
96 kHz 0,40 s, 192 kHz 0,77 s. Utwór 20 min 192 kHz — ok. 15 s; na starszym laptopie kilka razy dłużej, stąd limit
procesora 300 s. W emulacji QEMU (TCG, `test-muzyka.sh`) ton 4 s 96 kHz dekodował się 1,7 s (test używa tonu 20 s, żeby pauza zdążyła przed końcem utworu).

## Limity — jedna tabela (`k1_muzyka.h`)
| Stała | Wartość | Po co |
|---|---|---|
| `K1_MUZ_MAKS_BAJTY` | 256 MiB | plik (FLAC 20 min, 24 bity / 96 kHz: ok. 200 MB) |
| `K1_MUZ_MAKS_S` | 1200 s | najdłuższy utwór (20 min); dłuższy — „Ten utwór jest za długi.” |
| `K1_MUZ_PAMIEC` | 768 MiB | plik + próbki + praca dekoderów, razem |
| `K1_MUZ_ZAPAS` | 64 MiB | kod, stosy, memfd, który daje |
| `K1_MUZ_CZAS_CPU` | 300 s | czas procesora (20 min 192 kHz przez filtr) |
| `K1_MUZ_CZESC_PIERWSZA` / `K1_MUZ_CZESC_RAMEK` | 2 s / 30 s | części próbek (30 s = 11,5 MB) |
| `K1_MUZ_CZEST_MIN` … `K1_MUZ_CZEST_MAKS` | 8 … 384 kHz | częstotliwości, które gra |
| `K1_MUZ_KANALY_MAKS` | 8 | kanały pliku (gra dwa pierwsze) |

## Uprawnienia
| UID | seccomp (poza bazą) | Landlock | cgroup i limity | deskryptory |
|---|---|---|---|---|
| 112 (profil 29) | `memfd_create` (jak dekoder obrazów) | brak ścieżek | 896 MiB, 1 proces (części próbek, które Muzyka gra, liczą się tutaj — Muzyka puszcza stary utwór, zanim poprosi o następny); `RLIMIT_AS` 832 MiB (= `K1_MUZ_PAMIEC` + `K1_MUZ_ZAPAS`: za duży plik kończy się błędem przydziału, nie zabiciem procesu); `RLIMIT_CPU` 300 s; `RLIMIT_FSIZE` 16 MiB (jedna część); 16 deskryptorów | fd 3: kanał do Muzyki |

## Uruchamianie (`src/nadzorca/muzyka.c`)
Muzyka prosi o dekoder na swoim fd 6 (`MUZYKA_DEKODER`); nadzorca tworzy kanał, uruchamia dekoder w klatce (fd 3)
i daje Muzyce drugi koniec (`MUZYKA_KANAL`). Naraz jeden dekoder: nowa prośba zabija trwający (tamten plik nie jest już
potrzebny — następny utwór, następny plik biblioteki) i startuje po jego końcu. Muzyka trzyma najwyżej jedną prośbę
w drodze i czeka na kanał najwyżej 10 s. Ten sam kanał nadzorcy niesie Muzyce kanał do usługi dźwięku (`DZWIEK_KANAL`,
`komponenty/dzwiek.md`).

## Przebieg
1. Muzyka: `MUZYKA_DEKODER` → nadzorca → `MUZYKA_KANAL` z kanałem.
2. Muzyka → dekoder: `DEKM_UTWOR` (a = bajty, które przyjdą, b = zadanie, c = typ pliku, d = rozmiar całego pliku), potem
   kawałek po kawałku: prosi skarbiec (`DOK_CZYTAJ`, 1 MiB → `DOK_TRESC`, zapieczętowany memfd) i przekazuje go bez
   czytania (`DEKM_KAWALEK`).
3. Dekoder składa plik (kolejne kawałki, każdy dokładnie zapowiedzianej wielkości), sprawdza, że jego
   nagłówki są nagłówkami zapowiedzianego typu (inaczej −50, `muz_opis_pliku`) i odpowiada: `DEKM_OPIS` (+ memfd 408 B), w trybie GRAJ potem `DEKM_PROBKI`
   po kolei, albo `DEKM_BLAD`. Bez kolejnego komunikatu przez 10 s — koniec; zamknięty kanał — koniec od razu.

## Komunikaty
| Typ | Kierunek | Pola |
|---|---|---|
| `MUZYKA_DEKODER` | Muzyka → nadzorca (fd 6) | wszystkie 0 (uruchom dekoder muzyki) |
| `MUZYKA_KANAL` | nadzorca → Muzyka | wszystkie 0; + 1 fd: kanał do nowego dekodera muzyki |
| `DEKM_UTWOR` | Muzyka → dekoder | obiekt = numer pliku (odsyłany), a = bajty, które przyjdą 1…256 MiB (OPIS: najwyżej 1 MiB), b = `K1_MUZ_TRYB_OPIS` / `_GRAJ`, c = typ z rodziny „muzyka”, d = rozmiar całego pliku a…256 MiB (GRAJ: = a), e = 0 |
| `DEKM_KAWALEK` | Muzyka → dekoder | a = numer kawałka 0…255 (po kolei), b = jego bajty 1 B…1 MiB (każdy poza ostatnim: 1 MiB), c…e = 0; + zapieczętowany memfd b bajtów |
| `DEKM_OPIS` | dekoder → Muzyka | a = 408 (`K1_MUZ_OPIS_REKORD`), b…e = 0; + zapieczętowany memfd: rekord opisu (`k1_muz_opis_zapisz`: „K1M1”, typ, kanały, numer, rok, bity, długość ms, częstotliwość, tytuł, wykonawca, album po 128 B) |
| `DEKM_PROBKI` | dekoder → Muzyka | a = ramki 1…1 440 000 (30 s), b = numer części (po kolei), c = 1 — ostatnia, d, e = 0; + zapieczętowany memfd dokładnie a × 8 B (48 kHz, float lewy, prawy) |
| `DEKM_BLAD` | dekoder → Muzyka | a = `K1_MUZ_BLAD_*`: −50 nie muzyka, którą K1 zna, −51 uszkodzony albo ucięty, −52 za długi, −53 za mało pamięci; b…e = 0 |

## Obsługa błędów
Zły kawałek (inny rozmiar, nie po kolei, bez pieczęci), typ inny niż zapowiedziany, uszkodzony albo ucięty plik bez
jednej próbki → `DEKM_BLAD`; plik, który da kilka sekund i się urywa — próbki do miejsca błędu (Muzyka gra, co przyszło,
i pokazuje komunikat). Dekoder, który przekroczy czas procesora, zabija jądro; Muzyka traktuje zamknięty kanał bez
odpowiedzi jak „uszkodzony”. Komunikaty w oknie — `komponenty/aplikacje.md` (Muzyka).

## Testy
| Test | Rodzaj |
|---|---|
| host `test_muzyka`: pliki z korpusu `testy/host/korpus-muzyka` (MP3 44,1 kHz, Ogg Vorbis 48 kHz, FLAC 24 bity / 96 kHz — z tagami) i WAV, które test pisze sam (16 i 24 bity, float, RIFF INFO): opis, tagi, długość, plakietka, rekord opisu w obie strony (też zepsuty), próbki (poziom tonu, liczba ramek), przycinanie | jednostkowy |
| host `test_muzyka` (`test_muzyka_przelicz.c`): przeliczanie 8–384 kHz (ton jak przed, błąd < −80 dB, 30 kHz z 96 kHz znika, dokładna liczba ramek, 48 kHz bit w bit); ID3v2 (UTF-16, Latin-1, UTF-8, ucięty, zła wersja), ID3v1, komentarz Vorbis | jednostkowy / negatywny |
| `fuzz_muzyka` (plik dowolnego z czterech typów: opis, rekord opisu zapisany i odczytany tak samo, pierwsze sekundy zdekodowane i przeliczone — w granicach podanych przez `muz_przelicz_maks`) | fuzzing |
| host `test_komunikat` (`MUZYKA_*`, `DEKM_*`: kierunki, zakresy, zera) | jednostkowy / negatywny |
| w systemie: próba w klatce dekodera muzyki (`t_proby`: zabronione wywołania; 768 MiB się mieści, 896 MiB — błąd przydziału) | negatywny |
| `test-muzyka.sh` (QEMU): cztery opisy, każdy dekoder kończy się kodem 0; uszkodzony FLAC — `DEKM_BLAD`; ton WAV 24 bity / 96 kHz → 48 kHz, w pliku WAV karty ton 1 kHz | funkcjonalny / negatywny |
