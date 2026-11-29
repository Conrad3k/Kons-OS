# 0067. Dokumentacja bez dawnej historii: SPEC w wersji 2, etapy tylko jako wersje, krótka historia 0.1–0.7

- Status: Przyjęty; wdrożony
- Data: 2026-11-29
- Dotyczy: SPEC §0, §1, §2.10, §14, §15; ADR 0035 (mapa drogi według wersji — pkt 6 „stare nazwy zostają w historii”),
  decyzja D10 planu 0.10.5 (historia bez zmian); `CHANGELOG.md`, `README.md`, `AGENTS.md`, `docs/DO_ZROBIENIA.txt`

## Kontekst
Prośba właściciela z 2026-11-29: usunąć z dokumentacji „starożytne” wzmianki, a zostawić to, co potrzebne na przyszłość,
co opisuje działanie systemu i co je uzasadnia. Przed 1.0 żywe dokumenty niosły dużo śladów pierwszych dni projektu:
- SPEC zawierał opis środowiska pierwszej sesji (§1, „stan z poprzedniej sesji”), polecenie pierwszego zadania (§15:
  „zrealizuj M0 i M1”) i wzmianki o poprzednim projekcie w tym repozytorium;
- README, `DO_ZROBIENIA.txt`, opisy komponentów, `RYZYKA.md` i `WYGLAD.md` używały dawnych nazw etapów (M0–M12),
  które od ADR 0035 nic nie znaczą dla nowego czytelnika — trzeba je było tłumaczyć tabelą;
- `CHANGELOG.md` miał prawie 600 wierszy o wersjach 0.1–0.7 z trzech pierwszych dni (kroki M5a…M6d, poprawki po
  pierwszych testach), z których każda decyzja ma i tak swój ADR;
- `docs/DO_ZROBIENIA.txt` powtarzał zamknięte decyzje i przeglądy rozwiązań tymczasowych sprzed kilku wersji.

## Decyzja
1. **SPEC w wersji 2.** Bez historii repozytorium (§0, §2.10), bez opisu środowiska pierwszej sesji (§1 odsyła do
   `AGENTS.md` i `CLAUDE.md`) i bez §15 „Pierwsze zadanie” (wykonane w 0.1.0). §14 nazywa się „Wersje” i wymienia tylko
   wersje MINOR z tematami. Dopiski `[korekta: ADR 0008]` i `[korekta: ADR 0010]` mówią, jak jest dziś (ADR 0058: GRUB
   zostaje; ADR 0064: obce aplikacje ze Sklepu w strefach) zamiast „do M10”. Reszta specyfikacji bez zmian.
2. **Etapy tylko jako wersje.** Żywe dokumenty (README, `AGENTS.md`, `docs/*.md`, `docs/*.txt`, `docs/komponenty/`)
   piszą numer wersji zamiast „M…” (M1 = 0.1, M2 = 0.2, M3 = 0.3, M4 = 0.4, M4.1 = 0.5.0, M5a = 0.5.2, M5c/M5d = 0.5.6,
   M5e = 0.5.7, M5f = 0.5.9, M6a = 0.6.2, M6b = 0.6.3, M6d = 0.7.0). ADR-y, zamknięte plany (`docs/archiwum/`), nazwy
   skryptów testów (`test-m1.sh`…) i komentarze w kodzie zostają — do czytania ADR-ów służy tabela w ADR 0035 i wiersz
   „mapa drogi” w `docs/SLOWNIK.md`.
3. **Krótka historia 0.1–0.7.** Wpisy CHANGELOG wersji 0.1.0–0.7.6 zastępuje jeden rozdział „Wersje 0.1–0.7” z tym,
   co każda grupa wersji dała, i numerami ADR-ów. Wpisy od 0.8.0 zostają bez zmian (od 0.10.5 K1 czyta z nich opisy
   wersji — `scripts/opisy-wersji.py`). To zmienia pkt 6 ADR 0035 i D10 planu 0.10.5 tylko dla `CHANGELOG.md`.
4. **ADR-y i zamknięte plany zostają.** Są uzasadnieniem działania systemu: ADR-y odsyłają do luk, prób i decyzji
   właściciela w planach `docs/archiwum/`. Usunięty jest tylko zapis audytu 0.8.5 (`docs/archiwum/AUDYT-0.8.5.txt`):
   jego wynik opisuje wpis 0.8.6 w CHANGELOG, a nic innego się do niego nie odwołuje.
5. **`docs/DO_ZROBIENIA.txt` bez zamkniętych spraw:** mapa drogi bez dawnych numerów etapów, jeden wiersz o decyzjach
   zamkniętych wersji zamiast wiersza na każdą, w „Tymczasowe” tylko ostatni przegląd.

## Konsekwencje
- Nowy czytelnik widzi system takim, jaki jest, i powody decyzji (ADR-y), bez śladów pierwszych dni. Pełna historia
  zostaje w historii git.
- Do starych wpisów CHANGELOG (0.1–0.7) nie da się już odesłać numerem wersji w pliku — tylko przez ADR albo git.
- Sprawdzenia `scripts/sprawdz-czytelnosc.py` (ścieżki `docs/…`, stan w CHANGELOG, README i `DO_ZROBIENIA.txt`, opisy
  wersji) przechodzą bez zmian skryptu.

## Rozważane alternatywy
- **Usunąć też zamknięte plany i najstarsze ADR-y** — ADR-y wskazują w nich luki, próby i decyzje właściciela; bez nich
  wiele „dlaczego” zostałoby bez odpowiedzi.
- **Przepisać nazwy M także w ADR-ach i komentarzach w kodzie** — ADR raz przyjęty nie zmienia treści (spis ADR-ów),
  a komentarze w kodzie i skrypty to zmiana systemu z pełnymi testami; zysk dla czytelnika jest mały.
