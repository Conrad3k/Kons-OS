# 0073. Aplikacje ze Sklepu niezależne od wydań K1 (zgodność obrazu bazowego) i nowe okno Sklepu

- Status: Przyjęty; wdrożony w 0.14.4
- Data: 2026-12-03
- Dotyczy: **korekta ADR 0066 pkt 5 (T6)** — zgodność obrazu aplikacji z obrazem bazowym; ADR 0064 (aplikacje ze Sklepu),
  ADR 0070 (paczka producenta); wygląd okna Sklepu (D2 z 2026-11-29 — szkic „Kafelki” zostaje, prawa strona nowa)

## Kontekst
Zgłoszenie właściciela z 2026-12-03 (zdjęcie okna Sklepu na laptopie): przy Discordzie nie ma przycisku „Zainstaluj”,
jest „Potrzebna nowsza wersja K1”, opis jest ucięty, całość „nieintuicyjna”. I decyzja: **aplikacje nie powinny tak zależeć
od aktualizacji systemu — to przecież aplikacje.**

Przyczyna (z kodu i katalogów wydań 0.14.2 i 0.14.3):
- T6 (ADR 0066) wpisywał do katalogu Sklepu **skrót główny obrazu bazowego** (dm-verity), a nadzorca porównywał go
  z `/rdzen/strefy/baza.skrot` tego K1. Ten skrót zmienia się przy **każdym** wydaniu: obraz bazowy ma nasze programy
  (gosc, kompozytor…) i czas plików z ostatniego commita (`SOURCE_DATE_EPOCH`). 0.14.2 i 0.14.3 miały tę samą tabelę
  `strefy/baza.txt`, a różne skróty;
- K1 pobiera katalog tylko z **najnowszego** wydania (`releases/latest`), a robot (ADR 0047) wydaje co dzień. Każdy laptop,
  który nie ma wydania sprzed kilku godzin, widział „Potrzebna nowsza wersja K1” i nie mógł nic zainstalować;
- opis aplikacji był rysowany w jednym wierszu (ucięty), a „ok. 3 MB na dysku” mówiło tylko o warstwie — Discord pobiera
  przy pierwszym otwarciu jeszcze ok. 100 MB od twórców (ADR 0070).

## Decyzja
1. **Zgodność obrazu bazowego zamiast jego skrótu.** Warstwa aplikacji ze Sklepu to biblioteki Debiana, których nie ma
   w bazie (ADR 0066 pkt 3); zależy więc tylko od **wydania Debiana** i od tego, **jakie pakiety** ma baza. Nie zależy od
   poprawek bezpieczeństwa tych pakietów (Debian stabilny nie zmienia w nich ABI) ani od naszych programów w bazie.
   - `scripts/zgodnosc-bazy.py` liczy **zgodność bazy**: SHA-256 z tekstu „K1 zgodnosc bazy 1”, numeru wydania Debiana
     (`DEBIAN = "13"`, zmieniany razem z gałęziami w `odswiez-strefe.py`) i posortowanych **nazw** pakietów z
     `strefy/baza.txt` (bez wersji i sum).
   - Budowa wkłada ją do rdzenia (`/rdzen/strefy/baza.zgodnosc`) i do pola bazy w katalogu Sklepu — **format katalogu bez
     zmian** (32 bajty, `k1_sklep.h`), zmienia się tylko znaczenie pola. Nadzorca (`sklep_katalog.c`) porównuje z nią.
   - Skutek: wydania robota (jądro, poprawki pakietów) nie ruszają zgodności — K1 sprzed tygodnia instaluje aplikacje
     z najnowszego katalogu. Zmienia ją tylko nowy albo usunięty pakiet bazy (krok planu, człowiek) i nowe wydanie Debiana;
     wtedy starszy K1 zobaczy „Potrzebna nowsza wersja K1” — rzadko i słusznie.
   - Przejście: K1 do 0.14.3 porównuje pole z dawnym skrótem, więc z katalogiem od 0.14.4 zobaczy jeszcze raz „Potrzebna
     nowsza wersja K1”. Po jednej aktualizacji (Ustawienia → Aktualizacje albo sama, „Sprawdzaj sam”) to znika na stałe.
   - Odrzucone: katalog z obrazami dla kilku ostatnich baz (więcej plików w każdym wydaniu, a problem wraca po tygodniu);
     powtarzalny skrót obrazu bazowego (nasze programy w bazie i tak zmieniają się co kilka wydań); obraz aplikacji razem
     z całą bazą (setki MB zamiast kilku).
2. **Wiersz strefy mówi, ile aplikacja pobiera sama.** Nowa ostatnia kolumna `K1_STREFY`: MB paczki producenta, którą
   aplikacja pobiera przy pierwszym otwarciu (Discord: 100; inne: 0). Okno Sklepu pisze przy „Zainstaluj”: „Teraz 3 MB, przy
   pierwszym otwarciu ok. 100 MB”.
3. **Okno Sklepu — szkic A „dwa panele” (wybór właściciela 2026-12-03).** Kafelki po lewej jak dotąd, pod nazwą stan
   jednym słowem („Do pobrania”, „Za 12 min”, „Pobieram 45 %”, „Zainstalowana”…). Po prawej: ikona, nazwa i wiersz z menu
   Start; **przycisk zawsze w tym samym miejscu** pod nimi — „Zainstaluj” (wyszarzony, gdy jeszcze nie można), pasek
   pobierania, „Otwórz” i „Usuń”; pod nim jeden wiersz: dlaczego trzeba czekać, ile się pobierze, gdzie jest aplikacja albo
   co poszło źle. Dalej **cały opis** (zawijany, nigdy ucięty) i w dwóch kolumnach: dostęp, brak dostępu, po zamknięciu,
   pamięć na start. Test w QEMU klika tylko przycisk, który nie jest wyszarzony (`k1qemu.py`, `klik_w`).

## Konsekwencje
- Dodanie albo usunięcie pakietu w `strefy/baza.txt` (krok planu) zmienia zgodność — opis zmiany w CHANGELOG mówi wtedy,
  że aplikacje ze Sklepu czekają na aktualizację K1. Robot tylko zmienia wersje, więc zgodności nie rusza.
- Zainstalowana aplikacja jak dotąd startuje z każdym obrazem bazowym (stan „Zainstalowana” jest przed porównaniem), a jej
  aktualizacje w tle (ADR 0066 pkt 6) też idą według zgodności.
- Gdyby kiedyś biblioteka w warstwie wymagała nowszej wersji biblioteki z bazy w ramach jednego wydania Debiana (rzadkie;
  Debian stabilny tego unika), pomoże aktualizacja K1 — błąd przy starcie aplikacji to zgłoszenie do poprawy, nie nowa
  zasada.
- Numery ADR przewidziane w planach 0.14.5–0.18.0 (0073–0084) przesunięte o jeden (0074–0085), jak w ADR 0068 i 0069.
