# 0075. Mapa drogi: porządki i usprawnienia przed przeprowadzką; nowe repozytorium jako 0.20.0

- Status: Przyjęty
- Data: 2026-12-03
- Dotyczy: **korekta ADR 0068 i 0069** (mapa drogi do 1.0, kolejność wersji 0.15–0.18), SPEC §7 (mapa wersji),
  ADR 0035 (plan w jednym miejscu)

## Kontekst
Prośba właściciela z 2026-12-03: „Wywal wszystkie plany dalsze niż migracja repozytorium, a sam plan na migrację
repozytorium oznacz jako 0.20.0, i sam ten plan też edytuj tak, by zawierał (póki co) jedynie krótki opis tego, co
zamierzamy zrobić ogółem, z zaznaczeniem, że wymaga to doprecyzowania i podziału na kroki. — To dlatego, że zanim
zmigrujemy, to planuję tu posprzątać, powprowadzać trochę usprawnień, które i tak zaburzyłyby dalsze plany.”

Do tego dnia (ADR 0069): 0.14.8 „Uniwersalizm” → 0.15 „Nowe repozytorium” → 0.16 „Audyt” → 0.17 „Rozdzielczość” →
0.18 „Muzyka i PDF”, każdy z gotowym planem `docs/PLAN-0.1x.0.txt`.

## Decyzja
1. **0.14.8 „Uniwersalizm”** zostaje bez zmian (`docs/archiwum/PLAN-0.14.8.txt`).
2. **0.15–0.19 — porządki i usprawnienia** przed przeprowadzką. Ich tematy i plany ustala właściciel; dziś bez planów.
3. **0.20.0 „Nowe repozytorium”** — dawny plan 0.15.0, skrócony do opisu celu (`docs/PLAN-0.20.0.txt`): **szkic**, który
   przed pracą trzeba doprecyzować i podzielić na kroki.
4. **Plany 0.16.0 „Audyt”, 0.17.0 „Rozdzielczość”, 0.18.0 „Muzyka i PDF” usunięte** (zostają w historii git). Ich tematy
   wrócą, gdy właściciel je zaplanuje — po porządkach, z nowymi numerami.
5. **Terminy w żywych dokumentach** („0.15”, „0.16 Audyt”… w `docs/RYZYKA.md`, ADR 0062 o kCFI i in.) mówią o mapie
   sprzed tej decyzji: każdy dostanie nowy termin przy porządkach 0.15–0.19 (nagłówek `docs/RYZYKA.md` to mówi).
   ADR-y zostają jak były — są uzasadnieniem.

## Konsekwencje
- `docs/DO_ZROBIENIA.txt` (mapa drogi), `README.md`, `docs/SPEC.md` §7, `AGENTS.md`, skill `kons-dev` — nowa kolejność.
- Numery ADR przewidziane w planach (ADR 0068 pkt 4) dotyczą już tylko planu 0.14.8; biorą kolejne wolne.
