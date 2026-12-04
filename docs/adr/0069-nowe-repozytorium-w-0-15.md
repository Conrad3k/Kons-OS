# 0069. Nowe repozytorium w 0.15 — zaraz po 0.14.8; Audyt → 0.16, Rozdzielczość → 0.17, Muzyka i PDF → 0.18

- Status: Przyjęty (kierunek); **zastąpiony przez ADR 0075** (2026-12-03: nowe repozytorium jako 0.20.0, plan `docs/PLAN-0.20.0.txt` — szkic; plany 0.16–0.18 usunięte)
- Data: 2026-11-30
- Dotyczy: ADR 0068 pkt 1 i 4 (kolejność wersji, przewidywane numery ADR); SPEC §14; `docs/DO_ZROBIENIA.txt`

## Kontekst
ADR 0068 (tego samego dnia) ustawił przeprowadzkę do nowego repozytorium na koniec: 0.15 Audyt → 0.16 Rozdzielczość →
0.17 Muzyka i PDF → 0.18 Nowe repozytorium. Zmiana z rozmowy z 2026-11-30: „Migrację na nowe repozytorium dodaj jednak
po wydaniu wersji 0.14.5 — jako plan wersji 0.15.0; wzoruj się na wersji 0.18.0, ale dodaj do planu: zmianę języka
tworzenia planów na bardziej bezosobowy, usunięcie wzmianek »decyzja właściciela« i zastąpienie ich bardziej
profesjonalną nomenklaturą, oraz, że ReadMe w nowym repo będzie już nowe i przeze mnie napisane”.

## Decyzja
1. **Kolejność wersji po 0.14:**

   | Wersja | Temat | Plan |
   |---|---|---|
   | 0.14 | Aplikacje; 0.14.8 Uniwersalizm | `docs/archiwum/PLAN-0.14.0.txt`, `docs/archiwum/PLAN-0.14.8.txt` |
   | 0.15 | **Nowe repozytorium** (dawniej 0.18): adres wydań w jednym miejscu, droga aktualizacji przez przeprowadzkę, dokumentacja od nowa, styl dokumentów, README opiekuna projektu | `docs/PLAN-0.15.0.txt` |
   | 0.16 | **Audyt — weryfikacja wstępna** (dawniej 0.15), pierwszy z serii | `docs/PLAN-0.16.0.txt` |
   | 0.17 | **Rozdzielczość** (dawniej 0.16) | `docs/PLAN-0.17.0.txt` |
   | 0.18 | **Muzyka i PDF** (dawniej 0.17) | `docs/PLAN-0.18.0.txt` |
   | po 0.18 | kolejne audyty serii → 1.0 (bez zmian względem ADR 0068 pkt 2) | — |

   Plany przesunięte o jedną wersję zachowują zakres i kroki; zmieniają się tylko numery wersji, przewidywane numery
   ADR i zdania o kolejności. Plan 0.15.0 to plan „Nowe repozytorium” z ADR 0068 z dwoma uzupełnieniami (pkt 2, 3).
2. **Styl dokumentów i planów:** w nowym repozytorium dokumenty i plany są pisane bezosobowo; wzmianki „decyzja
   właściciela” (i „D<n> właściciela”, „prośba właściciela”) zastępuje nomenklatura projektowa — decyzje projektowe
   i techniczne z numerem w zbiorze decyzji, rola „opiekun projektu”. Dokładną nomenklaturę wybiera D8 planu 0.15.0;
   zasadę zapisuje AGENTS.md, pilnuje `scripts/sprawdz-czytelnosc.py` (plan 0.15.0, krok 2c). Plan 0.15.0 jest już
   napisany w tym stylu; plany 0.16–0.18 przepisze krok 3 planu 0.15.0 (bez zmiany zakresu).
3. **README:** README nowego repozytorium pisze od nowa opiekun projektu; asystenci go nie tworzą i nie zmieniają, a
   żaden test ani skrypt nie wymaga od niego treści (dziś `sprawdz-czytelnosc.py` sprawdza „Co już jest”) — plan
   0.15.0, krok 2d.
4. **Numery ADR:** ta decyzja bierze 0069 (pierwszy wolny). Przewidywane numery w planach: 0.14.0 — 0070, 0071;
   0.14.8 — 0072–0076; 0.15.0 — 0077, 0078; 0.16.0 — 0079, 0080; 0.17.0 — 0081, 0082; 0.18.0 — 0083, 0084. Numeracja
   w nowym repozytorium (od 0.15) — T4 planu 0.15.0; numer bierze krok, który decyzję pisze.
5. **Terminy:** co w żywych dokumentach ma termin „audyt 0.15” / „0.15” (audyt), ma teraz „0.16” (jak ADR 0064 pkt 9).
   ADR-y i zamknięte plany zostają bez zmian (historia).

## Konsekwencje
- Audyt, Rozdzielczość, Muzyka i PDF powstają już w nowym repozytorium, z uporządkowaną dokumentacją — audyt 0.16
  sprawdza dokumenty po przepisaniu (łatwiej porównać je z kodem) i obejmuje drogę przejściową aktualizacji.
- Dokumentacja jest przepisywana raz, wcześniej; zmiany z 0.16–0.18 trafiają od razu do nowego układu i stylu.
- Laptopy przechodzą na nowe repozytorium z 0.15.0 (zamiast 0.18.0) — krótszy czas, w którym K1 zna tylko stary adres.
- 1.0 dalej za 0.18 i kolejnymi audytami.

## Rozważane alternatywy
- **Przeprowadzka na końcu (ADR 0068)** — dokumentacja przenosiłaby stan po audycie i dwóch tematach, ale przepisanie
  w nowym stylu i tak czeka na przeprowadzkę, a trzy wersje dokładałyby nowe ślady do starego układu; zmienione
  w rozmowie z 2026-11-30.
- **Przeprowadzka jako 0.14.6 (PATCH w temacie 0.14)** — to nowy temat (adres wydań, układ dokumentacji, styl), więc
  MINOR (ADR 0035).
