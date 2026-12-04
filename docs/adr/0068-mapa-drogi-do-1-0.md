# 0068. Mapa drogi do 1.0: seria audytów od 0.15, Rozdzielczość 0.16, Muzyka i PDF 0.17, nowe repozytorium 0.18

- Status: Przyjęty (kierunek); **zastąpiony przez ADR 0075** (2026-12-03: porządki 0.15–0.19, nowe repozytorium 0.20.0, plany 0.16–0.18 usunięte); kolejność zmieniona wcześniej przez ADR 0069 (Nowe repozytorium → 0.15, Audyt → 0.16, Rozdzielczość
  → 0.17, Muzyka i PDF → 0.18); wdrożenie — plany `docs/PLAN-0.15.0.txt` … `docs/PLAN-0.18.0.txt`
- Data: 2026-11-30
- Dotyczy: SPEC §14; ADR 0035 (mapa drogi według wersji), ADR 0064 pkt 1 (0.15 Audyt → 1.0); `docs/DO_ZROBIENIA.txt`

## Kontekst
Prośba właściciela z 2026-11-30, w trakcie planu 0.14.0 (kroki 1a, 1b, 2a scalone), z planem 0.14.8 „Uniwersalizm”
napisanym na 2026-11-29: „stwórz plany na następne wersje. Wersja 0.15.0 to będzie pierwszy z serii audytów, skupiający
się na weryfikacji wstępnej, wersja 0.16.0 będzie się natomiast skupiać na poprawie rozdzielczości systemu
i przystosowaniu go do różnych rozdzielczości oraz »aspect-ratio«. Wersja 0.17.0 będzie dodaniem aplikacji Muzyka oraz
Podglądu plików PDF w aplikacji Podgląd. Wersja 0.18.0 to będzie przygotowanie systemu do migracji na nowe, docelowe
repozytorium — bez śmieci, które nagromadziły się dotychczas w dokumentacji.”

Do dziś mapa (ADR 0064) kończyła się jednym audytem: „0.15 Audyt: fuzzing, testy penetracyjne i izolacji, analiza
statyczna, dokumentacja końcowa → 1.0”. Lista spraw na ten audyt urosła (zgłoszenia bezpieczeństwa #231–#238, 35 wierszy
`docs/RYZYKA.md` z terminem „0.15”, kCFI z ADR 0062) — za dużo na jedną wersję, a część to przebudowy (nadzorca w klatce,
łącznik i grafika 3D stref w osobnych procesach), nie sprawdzenia.

## Decyzja
1. **Mapa drogi po 0.14:**

   | Wersja | Temat | Plan |
   |---|---|---|
   | 0.14 | Aplikacje (Sklep, Discord); 0.14.8 Uniwersalizm | `docs/archiwum/PLAN-0.14.0.txt`, `docs/archiwum/PLAN-0.14.8.txt` |
   | 0.15 | **Audyt — weryfikacja wstępna** (pierwszy z serii): mapa granic zaufania, niezmienniki pod testami, narzędzia (analiza statyczna, pokrycie fuzzingu), pierwsze próby ucieczki, przegląd ryzyk i zgłoszeń, rejestr ustaleń; naprawy małe — duże dostają termin w następnych audytach | `docs/PLAN-0.15.0.txt` |
   | 0.16 | **Rozdzielczość**: skala interfejsu, ekrany o dowolnych proporcjach i rozdzielczościach (od 1024 × 768 po 4K), strefy w skali | `docs/PLAN-0.16.0.txt` |
   | 0.17 | **Muzyka i PDF**: aplikacja Muzyka, dokumenty PDF w Podglądzie | `docs/PLAN-0.17.0.txt` |
   | 0.18 | **Nowe repozytorium**: dokumentacja bez nagromadzonych śladów, adres wydań w jednym miejscu, droga aktualizacji przez przeprowadzkę | `docs/PLAN-0.18.0.txt` |
   | po 0.18 | kolejne audyty serii (tematy z rejestru ustaleń 0.15 — propozycja dla właściciela w ostatnim kroku planu 0.15) → 1.0 | po 0.18 |

2. **Seria audytów.** Audyt to wersja MINOR z tematem „Audyt”, jak każda inna (ADR 0035). Pierwszy (0.15) ustala stan
   i narzędzia i naprawia to, co małe; każde ustalenie dostaje wiersz w rejestrze (numer, waga, stan, termin). Duże
   przebudowy idą do następnych audytów, które planuje się po 0.18 — liczba i tematy według rejestru i decyzji właściciela.
   Kiedy 1.0 — decyduje właściciel przy planie kolejnych audytów (propozycja: po audycie, który zamknie wszystkie
   ustalenia o wadze „wysoka”).
3. **Plany napisane z góry.** Cztery plany powstają razem (2026-11-30), każdy samodzielny (ADR 0035). Stan kodu w nich
   to stan z 2026-11-30 („Z KODU”); pierwszy czat każdej wersji sprawdza luki jeszcze raz, bo przed nim wejdą 0.14.0
   i 0.14.8 (i poprzednie wersje z tej listy).
4. **Numery ADR.** Ta decyzja bierze 0068 (pierwszy wolny). Przewidywane numery kroków w planach przesuwają się: plan
   0.14.0 — 0069 (Discord), 0070 (rozmowy głosowe); plan 0.14.8 — 0071–0075; plany 0.15–0.18 — od 0076. Numer bierze
   krok, który ADR pisze (numery w planach są przewidywane).
5. **Terminy.** Co w żywych dokumentach ma termin „audyt 0.15”, zostaje — przegląd ryzyk w planie 0.15 (krok 4) każdemu
   nadaje termin: 0.15, „następny audyt” albo „zaakceptowane” (z uzasadnieniem).

## Konsekwencje
- 1.0 przesuwa się za 0.18 i kolejne audyty; między audytami K1 dostaje trzy tematy, o które prosi właściciel
  (ekrany nowszych laptopów, muzyka i PDF, porządek przed przeprowadzką).
- Wersje 0.16 i 0.17 dodają kod (skala w każdej części, nowe usługi w klatkach dla obcych formatów) po pierwszym
  audycie — narzędzia z 0.15 (analiza statyczna, pokrycie fuzzingu, rejestr) działają już przy nich.
- Przeprowadzka (0.18) musi zachować łańcuch wydań: K1 na dyskach pobiera ogłoszenia spod adresu wpisanego w kod
  (`src/strefa/gosc/pobieranie.c`), a wydania podpisuje ten sam sekret — plan 0.18, krok 4.

## Rozważane alternatywy
- **Jeden duży audyt w 0.15, potem 1.0** (ADR 0064) — za dużo różnych prac w jednej wersji; przebudowy (nadzorca
  w klatce) zasługują na własne wersje i testy; odrzucone przez właściciela (seria audytów).
- **Przeprowadzka przed audytem** — audyt 0.15 i porządki 0.16–0.17 zmienią dokumentację; przeprowadzka na końcu
  przenosi już uporządkowany stan.
