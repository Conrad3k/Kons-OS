# 0074. Aplikacje ze Sklepu bez zwłoki 20 minut; „Zainstaluj teraz” w Aktualizacjach

- Status: Przyjęty; wdrożony w 0.14.6
- Data: 2026-12-03
- Dotyczy: **korekta ADR 0056 pkt 1** (zwłoka wydania — D1 właściciela: A) i **ADR 0066 pkt 5–6** (zwłoka obrazu aplikacji
  ze Sklepu); ADR 0046 (aktualizacje przez sieć), ADR 0064 (aplikacje ze Sklepu). Opisy: `docs/komponenty/aktualizacja.md`,
  `docs/komponenty/sklep.md`

## Kontekst
Decyzja właściciela z 2026-12-03 (rozmowa, w trakcie testów Discorda na laptopach): „zniesie wymóg czekania 20 min na
aplikacje ze sklepu, bo to idiotyczne, i doda przycisk »Zainstaluj teraz« w ustawieniach w Aktualizacjach systemu, który
będzie pomijał 20-minutowy timer. Czemu? Bo to wtedy decyzja świadoma użytkownika, i niech automatycznie system zawsze,
zanim sam zaproponuje instalację, to normalnie jak do teraz się zachowuje.”

Z kodu (0.14.5):
- **Aplikacje ze Sklepu** czekały jak wydania K1: obraz, który K1 pierwszy raz zobaczył w katalogu, był do instalacji
  dopiero po 20 minutach i ponownym sprawdzeniu katalogu (`k1_sklep_zwloka`, nadzorca `sklep_katalog.c`). Po restarcie K1
  — od nowa (ADR 0066 pkt 6: „widziane” tylko w pamięci). Każda nowa aplikacja i każda aktualizacja aplikacji to 20 minut
  z „Gotowa za N min”, także przy każdym teście na laptopie.
- **Wydania K1**: pobrana wersja czeka 20 minut (ADR 0056 pkt 1); w tym czasie Ustawienia → Aktualizacje mówią „Za kilka
  minut będzie gotowa” bez żadnego przycisku, a program zapisujący odmawia „Zainstaluj” (`K1_INST_BLAD_MIEJSCE`).

## Decyzja
1. **Sklep bez zwłoki.** Obraz aplikacji, który nazywa przyjęty katalog Sklepu (podpis kluczem wydań, świeżość do 7 dni
   według czasu serwera HTTPS, zgodność obrazu bazowego — bez zmian), jest **od razu** do instalacji, a nowy obraz
   zainstalowanej aplikacji od razu pobiera się w tle (ADR 0066 pkt 6 — dalej z powrotem do starego przy złym obrazie
   albo awarii pierwszego startu). Znika `struct k1_sklep_zwloka`, `k1_sklep_zwloka*`, stan `K1_SKLEP_CZEKA` (numer 1
   w `SKLEP_STAN` b zostaje pusty — odrzucany) i ponowne sprawdzanie katalogu po zwłoce. „Zainstaluj” w Sklepie dalej
   wymaga katalogu przyjętego najwyżej 24 godziny temu (`WAZNY`).
2. **„Zainstaluj teraz” — wybór użytkownika.** Gdy pobrana wersja K1 jest w zwłoce, Ustawienia → Aktualizacje mają
   przycisk **„Zainstaluj teraz”** i zdanie, że instaluje od razu i uruchamia komputer ponownie. Klik wysyła
   `AKT_PROSBA` a = `K1_AKT_P_ZAINSTALUJ_TERAZ` (tylko kanał Ustawień — gui dalej może tylko `ZAINSTALUJ`, `uslugi.c`);
   nadzorca uruchamia program zapisujący w trybie `ZAINSTALUJ` z flagą `K1_INST_SIEC_TERAZ` w `INST_ZADANIE` c
   (sprawdza ją `k1_kom_nadzorca.c`), a ten przyjmuje wersję jeszcze niepotwierdzoną. **Wszystko inne bez zmian:**
   skrót paczki z podpisanego ogłoszenia, podpisy manifestów, układ miejsc, pliki startowe, próba A/B z wycofaniem.
3. **K1 sam — jak dotąd.** Okienko „Jest nowa wersja K1” na pulpicie i „Zainstaluj” (gotowa) dopiero po zwłoce i ponownym
   sprawdzeniu wydania (ADR 0056 pkt 1). Kto nic nie kliknie, ma pełną ochronę 20 minut.

## Konsekwencje
- **Mniej ochrony przy przejętym wydaniu** (powód zwłoki z ADR 0056: przejęte konto GitHub albo CI). Aplikacja ze Sklepu
  z przejętego wydania trafia na laptop od razu — zostaje jednak w swojej strefie (mikro-maszyna, dostęp zapisany w K1,
  bez plików użytkownika poza tym, co sam do niej przeniesie); szkoda: konto i dane tej aplikacji. Wersję K1 z przejętego
  wydania zainstaluje tylko ten, kto w zwłoce sam kliknie „Zainstaluj teraz” — RYZYKA R123.
- Testy: `test_siec_instalatora` (`teraz`: w zwłoce z flagą — zapisane; zmieniona paczka — odrzucona i z flagą; bez
  pobranej wersji — nic), `test_komunikat` / `test_komunikat_strefy` (flaga tylko z `ZAINSTALUJ`, stan 1 Sklepu
  odrzucany), `test_sklep` bez testu zwłoki; `test-sklep.sh` (obraz gotowy od razu po przyjęciu katalogu, bez „zwłoki”
  w logu Sklepu), `test-aktualizacja-siec.sh` przebieg 4 (Ustawienia w zwłoce, „Zainstaluj teraz”, miejsce B, okienka na
  pulpicie nie ma).
- Numery ADR w planach 0.14.8–0.18.0 są przewidywane (ADR 0068 pkt 4): biorą kolejne wolne.
