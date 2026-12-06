# 0083. Dokumentacja bezosobowa, jeden przewodnik dla asystentów

- Status: Przyjęty; wdrożony w 0.17.0
- Data: 2026-12-05
- Dotyczy: SPEC §0 (tu korekta), ADR 0067 (dokumentacja bez dawnej historii), ADR 0075 (0.15–0.19 porządki przed
  przeprowadzką), docs/PLAN-0.20.0.txt („dokumentacja … pisana bezosobowo”); prośba właściciela z 2026-12-05 („uporządkuj
  dokumentację tak, by była bardziej bezosobowa, przystosuj skilla kons-dev, by lepiej odzwierciedlał stan rzeczywisty”)

## Kontekst
Dokumenty pisały kolejne rozmowy z jednym asystentem: zwracały się do właściciela („Twoja decyzja”, „sprawdzasz Ty na
sprzęcie”), a asystent mówił w pierwszej osobie („sprawdziłem”, „moja decyzja techniczna”). Po przeprowadzce
(0.20) repozytorium będą czytać inni ludzie i inni asystenci — takie zdania nie mówią, kto jest kim. Do tego przewodnik
po pracy w repo był w dwóch kopiach (skill `kons-dev` i rozdziały 1–10 `AGENTS.md`), które rozjeżdżały się po kilku
wersjach (inne narzędzia GitHuba, inne zdania o Codexie).

## Decyzja
1. **Żywe dokumenty są bezosobowe** (README, `docs/*.md`, `docs/*.txt`, `docs/komponenty/`, `docs/adr/README.md`,
   `AGENTS.md`, skill, nowe wpisy CHANGELOG): role zamiast zaimków — **właściciel** (opiekun projektu: decyzje produktowe,
   testy na sprzęcie, sekrety), **asystent** (każdy asystent pracujący w repo: Claude, Codex, inni), **użytkownik** (osoba
   przy komputerze z K1). Bez drugiej osoby („Twój”, „sprawdzasz”) i bez pierwszej („sprawdziłem”). Przewodnik dla
   asystentów zostaje w trybie rozkazującym („uruchom”, „sprawdź”) — to instrukcja, nie opis.
2. **Teksty z ekranów K1** cytowane w cudzysłowach („Twoje pliki nie mają hasła.”) i wiersze „Opis w K1:” zostają, jak są
   w systemie — K1 zwraca się do użytkownika.
3. **ADR-y i zamknięte plany** (`docs/archiwum/`) to zapis tego, jak decyzje zapadły — nie są przepisywane.
4. **Jeden przewodnik:** rozdziały „Praca nad K1” w `AGENTS.md` i treść skilla `.claude/skills/kons-dev/SKILL.md` są
   identyczne od „## 1. Na start sesji” do końca; różni się tylko wstęp. Pilnuje tego `scripts/sprawdz-czytelnosc.py`
   (punkt 13); ten sam skrypt (punkt 14) odrzuca w żywych dokumentach zaimki drugiej osoby poza cytatami.
5. SPEC §0 opisuje rolę asystenta i właściciela bezosobowo.

## Skutki
- SPEC §0 z dopiskiem `[korekta: ADR 0083]`.
- Przy każdej zmianie przewodnika poprawia się oba pliki naraz (test padnie przy różnicy).
- CHANGELOG: wpisy sprzed 0.17.0 przepisane z „Twoja decyzja” na „decyzja właściciela” (bez zmiany treści), wiersze
  „Opis w K1:” bez zmian.
