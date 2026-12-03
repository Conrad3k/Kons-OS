# Komponent: Sklep — katalog, instalacja i usuwanie aplikacji ze Sklepu

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.14.0 krok 2a; krok 2b — aktualizacje obrazów w tle, Ustawienia → Aplikacje, robot); PRZETESTOWANE: `scripts/test-sklep.sh`, `test_sklep`, `fuzz_sklep`, `test_komunikat`, `test_sesje` |
| **Kod** | nadzorca `src/nadzorca/sklep_katalog.c` (katalog, zwłoka, stan), `sklep.c` (prace na obrazie w skarbcu — kroki), `sklep_spis.c` (spis zainstalowanych, sprzątanie po przerwanej pracy), `sklep_obrazy.c` (z którym obrazem startuje aplikacja: instalacja, usunięcie, aktualizacja w tle, pierwszy start nowego obrazu), `sklep_okno.c` (kanał okna Sklepu, gui i Ustawień); czyste `k1_sklep_miejsca` (`k1_sklep.c`); Ustawienia `src/aplikacje/ustawienia/aplikacje_sklep.c`; robot `scripts/robot.sh` (część b2); program zapisujący `src/instalator/siec.c` (tryb `SKLEP`); format `src/wspolne/k1_sklep.{h,c}`, `k1_sklep_podpis.c`; okno `src/aplikacje/sklep/`; pulpit `src/gui/sklep.c`; narzędzie `narzedzia/wydanie.c` (`sklep`, `odswiez-sklep`) |
| **Decyzje** | ADR 0064 (aplikacje ze Sklepu), ADR 0066 pkt 4 (obraz w skarbcu, drzewo w VMM-ie), pkt 5 (katalog, T5, T6; D1–D3) i pkt 6 (aktualizacje obrazów w tle, Ustawienia → Aplikacje, robot), ADR 0056 (łańcuch wydań: podpis, 7 dni, zwłoka 20 minut), ADR 0046 („Sprawdzaj sam”) |

## Cel
Jedyna droga obcej aplikacji do K1 (ADR 0064 pkt 2). Aplikacja ze Sklepu to wiersz `K1_STREFY` z kolumną `zrodlo` =
`SKLEP` — numer, zgody, pamięć, ikona, kolor są w kodzie K1. Z sieci przychodzi tylko **obraz** (warstwa na obrazie
bazowym), a to, który obraz jest właściwy, mówi **katalog Sklepu** — podpisany kluczem wydań plik w wydaniu na GitHubie.

## Katalog Sklepu (`k1-sklep.bin`, `k1_sklep.h`)
- Nagłówek: wersja wydania, w którym leżą obrazy; liczba aplikacji (do 16); czas podpisu; id klucza; **skrót główny
  obrazu bazowego**, do którego pasują obrazy (T6). Potem po 128 B na aplikację: numer strefy (rosnąco) i linia obrazu
  (`k1_obraz_strefy.h`: skrót główny drzewa, bloki, bajty — to samo, co sprawdza VMM). Na końcu podpis EdDSA.
- Adresu obrazu w katalogu nie ma: K1 składa go z wersji i nazwy obrazu z wiersza —
  `download/k1-v<wersja>/k1-sklep-<obraz>.img` (żaden tekst z sieci nie trafia do adresu).
- Buduje go `scripts/zbuduj-usb.sh` (`wydanie sklep`) dla każdego wydania; workflow „Ogłoszenie dnia” podpisuje go co dzień
  od nowa (`wydanie odswiez-sklep`), jak ogłoszenie formatu 2. Od kroku 3 (ADR 0070) katalog wydania ma warstwę każdej aplikacji
  ze Sklepu, którą to wydanie buduje (`scripts/aplikacje-sklepu.py`: wiersze `SKLEP` z tabelą `strefy/<obraz>.txt` — dziś Discord);
  obrazy `k1-sklep-<obraz>.img` buduje `scripts/zbuduj-strefe.sh`, a workflow wydania dodaje je do zasobów wydania.

## Sprawdzanie katalogu (nadzorca `sklep_katalog.c`)
1. **Kiedy:** 60 s po tym, jak K1 ma sieć, potem co 6 godzin; gdy otwiera się okno Sklepu, a ostatnie sprawdzenie było
   ponad 10 minut temu; po zwłoce nowego obrazu; po nieudanym — za 10 minut. Nigdy razem z inną pracą strefy pobierania
   albo programu zapisującego (aktualizacje, obraz aplikacji).
2. **Jak:** strefa pobierania pobiera `releases/latest/download/k1-sklep.bin` do pary gniazd, program zapisujący w trybie
   `SKLEP` (`K1_INST_SIEC_SKLEP`) czyta ją: stopka strefy (czas serwera HTTPS), format, **podpis kluczem wydań** (wersja
   deweloperska — bez podpisu, tylko w teście Sklepu), świeżość (podpisany najwyżej 7 dni przed czasem serwera). Przyjęty
   katalog i czas serwera trafiają do memfd; nadzorca czyta go tym samym parserem.
3. **Zwłoka (ADR 0056, D1: A):** obraz, który K1 widzi pierwszy raz, czeka 20 minut (czas serwera); dopiero następny
   katalog, który wciąż go ma, potwierdza go — wtedy „Zainstaluj”. Obraz, którego katalog już nie ma, jest zapominany.
   Co K1 widział, trzyma w pamięci: po restarcie niezainstalowany obraz czeka od nowa.
4. **Niezgodny obraz bazowy (T6, ADR 0073):** **zgodność bazy** w katalogu ≠ zgodność tego K1 (`/rdzen/strefy/baza.zgodnosc`)
   — aplikacja czeka na aktualizację K1 („Potrzebna nowsza wersja K1”, „Zainstaluj” wyszarzony). Zgodność liczy
   `scripts/zgodnosc-bazy.py` z wydania Debiana i nazw pakietów `strefy/baza.txt` (bez wersji): wydania robota jej nie
   zmieniają, więc starszy K1 instaluje aplikacje z najnowszego katalogu. Do 0.14.3 było tu skrótem obrazu bazowego,
   który zmieniał się przy każdym wydaniu.
5. Wpis strefy, która nie jest wierszem `SKLEP` w tym K1 — pominięty (nowa aplikacja przychodzi z wydaniem K1).

## Instalacja i usuwanie (nadzorca `sklep.c`)
- **Zainstaluj** (okno Sklepu albo program testowy): tylko obraz potwierdzony w katalogu przyjętym w ostatniej dobie.
  Linia z katalogu → strefa pobierania pobiera obraz → nadzorca tnie bajty na kawałki po 1 MiB w skarbcu (kanał obrazu,
  ADR 0066 pkt 4) → na końcu linia (`K1_OB_OBRAZ_SKROT`): zainstalowana. Postęp (procent) idzie do okna. Brak miejsca w
  skarbcu, przerwane pobieranie — zapisane kawałki usunięte, okno mówi dlaczego.
- **Usuń** (D3: A): najpierw linia, potem kawałki; z polem „Usuń też dane aplikacji” — także dysk strefy w skarbcu
  (`strefa_dane_usun`, jak „Wyczyść dane sesji”).
- **Spis:** raz po starcie nadzorca czyta ze skarbca linię każdej aplikacji ze Sklepu — wie, co jest zainstalowane. Tę
  linię daje VMM-owi (fd 12) przy starcie aplikacji: przyszła z podpisanego katalogu przy instalacji i pisze ją tylko
  nadzorca, więc aplikacja startuje także bez sieci. Zanim spis jest gotowy, nadzorca nie mówi gui ani oknu nic o stanie.
- **Otwórz:** okno Sklepu prosi `URUCHOM_STREFE` c = 0 — tylko dla zainstalowanej aplikacji ze Sklepu.
- **Prace** (od kroku 2b): każda praca to lista kroków na obiektach obrazu (`sklep_wew.h`): usuń obiekt, usuń kawałki
  miejsca (od ostatniego w dół — przerwa zostawia kawałki 0..k, nigdy dziurę), zapisz znacznik, pobierz do miejsca
  (linia na końcu), przeczytaj obiekt. Jedna naraz, nigdy razem ze strefą pobierania ani programem zapisującym.
  „Zainstaluj” i „Usuń” z okna albo z Ustawień, gdy trwa inna praca (np. aktualizacja w tle), czekają na jej koniec.

## Aktualizacje obrazów w tle (krok 2b, ADR 0066 pkt 6)
- **Dwa miejsca** w skarbcu (`k1_ob_obrazu(m, i)`, m = 0, 1): obraz, z którym aplikacja startuje, i **nowy obraz**.
  Znacznik `K1_OB_OBRAZ_NOWY` (1 bajt: miejsce nowego) jest tylko w czasie pobierania i próby.
- **Kiedy:** przyjęty katalog ma dla zainstalowanej aplikacji inną linię obrazu (dla tego obrazu bazowego, po zwłoce
  20 minut — ta sama zwłoka co przy instalacji) i włączone jest „Sprawdzaj sam” (to samo ustawienie co aktualizacje K1,
  ADR 0046). Nadzorca zapisuje znacznik, potem pobiera obraz do drugiego miejsca (linia na końcu); aplikacja w tym czasie
  działa ze starego. Nieudane pobranie — kawałki i znacznik usunięte, następna próba za 10 minut.
- **Pierwszy start nowego obrazu:** przy następnym otwarciu nadzorca daje VMM-owi linię nowego obrazu (VMM sam znajduje
  miejsce po linii). Pierwszy obraz gościa w oknie (`STREFA_OBRAZ_W_OKNIE`) = dobry: **zamiana** — linia starego,
  znacznik, kawałki starego usunięte. Zły obraz (kod 9 albo 3) albo awaria maszyny (6, 7) przed pierwszym obrazem —
  **powrót**: nowy obraz usunięty, aplikacja otwiera się od razu ze starym, bez okienka. Obraz po awarii nie jest
  pobierany znowu, póki katalog nie poda innego (w pamięci: po restarcie K1 próbuje raz jeszcze); zły obraz — znowu za
  10 minut. Zamknięcie przed pierwszym obrazem albo brak pamięci — próba przy następnym otwarciu.
- **Katalog ma jeszcze inny obraz** niż czekający (albo wrócił do zainstalowanego): czekający jest usuwany, potem
  pobierany ten z katalogu.
- **Po starcie** (`sklep_spis.c`, czysta reguła `k1_sklep_miejsca`): nadzorca czyta linie obu miejsc i znacznik; z nich
  wie, z którym obrazem aplikacja startuje i czy nowy czeka na próbę. Co zostało po przerwanej pracy (wyłączony prąd), usuwa
  (`P_SPRZATAJ`; kawałki miejsca bez linii tylko, gdy jest kawałek 0).
- Okno Sklepu i pulpit tego nie pokazują (aplikacja jest „zainstalowana” przez cały czas); log nadzorcy — tak.

## Ustawienia → Aplikacje (krok 2b)
Gdy jest zainstalowana choć jedna aplikacja ze Sklepu, sekcja Aplikacje ma zakładki „Ze Sklepu | Otwieranie plików”
(bez niej wygląda jak dotąd). Karta każdej aplikacji (`aplikacje_sklep.c`): kolor i nazwa, „Zajmuje ok. N MB. Ma dostęp do:
…” (zgody z wiersza, tylko do odczytu), „Pamięta | Zapomina” (dysk aplikacji w skarbcu — te same ustawienia co sesje
przeglądarki: `STREFA_TRWALOSC`, `sesja_jest` w `sesje.h`; aplikacja ze Sklepu nie ma nazwy sesji), „Szybka grafika i
filmy” (tylko gdzie karta może), od 0.14.0 krok 4 „Mikrofon” (tylko wiersz ze zgodą `MIKROFON` — Discord;
`STREFA_GRAFIKA` b = `K1_PRZEL_MIKROFON` jak w sesjach przeglądarki; **włączony po każdej instalacji** — D5,
`sesja_zainstalowana`; opis karty w dwóch wierszach: „Zajmuje ok. N MB.” i „Ma dostęp do: …”), „Usuń…” (na karcie: „Usuń też dane aplikacji”, domyślnie odznaczone — D3: A;
`URUCHOM_STREFE` c = `USUN` na fd 4, przyjmuje `wifi.c` → `sklep_prosba`). Stan aplikacji (`SKLEP_STAN`) nadzorca wysyła
też do Ustawień. Zmiana działa od następnego otwarcia aplikacji.

## Robot (krok 2b, ADR 0064 pkt 6)
Tabele warstw aplikacji ze Sklepu (`strefy/<aplikacja>.txt`, lista `APLIKACJE` w `scripts/odswiez-strefe.py` — pierwsza
w kroku 3) robot odświeża razem z bazą i przeglądarką, każdą osobno: zmiana = wiersz w CHANGELOG wydania robota (wydanie
buduje obrazy z tabel, katalog je nazywa, K1 pobiera je w tle); błąd jednej (np. pakiet zniknął z Debiana) — jej tabela
zostaje, Issue „robot” z nazwą aplikacji, jądro i przeglądarka idą dalej. Zmiana obrazu bazowego zmienia skrót bazy
w katalogu — obrazy aplikacji buduje wtedy to samo wydanie.

## Stan aplikacji (`SKLEP_STAN`)
Do okna Sklepu (fd 4) i do gui (fd 5), gdy się zmienia: `BRAK` (nie ma w katalogu i nie jest zainstalowana — okno jej nie
pokazuje), `CZEKA` (d = minuty zwłoki), `DO_INSTALACJI`, `INNA_BAZA`, `POBIERA` (d = procent), `ZAINSTALOWANA`, `USUWA`;
c = MiB obrazu; e = co poszło źle ostatnio (`MIEJSCE`, `POBIERANIE`, `OBRAZ`). Stan katalogu (`SKLEP_KATALOG`,
tylko do okna): `NIE_MA`, `SPRAWDZA`, `DOBRY`, `STARY`, `BLAD`; b = 1 — K1 ma sieć.
Pierwsze typy komunikatów ponad 255 (od wersji 2 komunikatu typ ma 16 bitów — zmiana zaraz po kroku 2a); `URUCHOM_STREFE`
z polem d (z danymi) zostaje.

## Granica zaufania
- Katalog i obraz to bajty z sieci. Katalog sprawdza program zapisujący w swojej klatce (podpis, format, świeżość), obraz —
  VMM aplikacji blok po bloku przy każdym odczycie (ADR 0066 pkt 4). Nadzorca (root bez klatki) czyta tylko katalog
  przyjęty przez program zapisujący, tym samym parserem z fuzzingiem; obrazu nie czyta wcale.
- Katalog nie daje aplikacji niczego: zgody, pamięć, numer i UID są w wierszu w kodzie K1 (ADR 0064 pkt 3).
- Okno Sklepu nie widzi katalogu ani obrazu; może prosić tylko o instalację, usunięcie i otwarcie aplikacji ze Sklepu.

## Testy
- Host: `test_sklep` (katalog zbudowany i przeczytany, NEGATYWNE: zmieniony bajt, inny klucz, bez podpisu, długości, format,
  kolejność i powtórzenie stref, strefa 0 i ponad 255, zła linia, linia miejsca A/B, NUL w linii, bajty za linią, za dużo
  wpisów; świeżość; skrót bazy; zwłoka: nowy obraz czeka 20 minut, ten sam potwierdzony, zmieniony czeka od nowa, wycofany
  zapomniany, zegar cofnięty), `fuzz_sklep`, `test_komunikat` (pola d `URUCHOM_STREFE`, `STREFA_STAN` Sklepu i katalogu).
- Host (krok 2b): `test_sklep` — `k1_sklep_miejsca` (każdy stan, który zostawia przerwana praca; NEGATYWNE: znacznik bez
  miejsca, dwie linie bez znacznika), `test_sesje` (ustawienia aplikacji ze Sklepu), `test_komunikat`
  (`STREFA_OBRAZ_W_OKNIE`, obiekty drugiego miejsca i znacznika).
- QEMU: `scripts/test-sklep.sh` — katalog z serwera testowego (NEGATYWNE: zepsuty — odrzucony; wpis strefy spoza K1 —
  pominięty), zwłoka (serwer przesuwa Date o 25 minut), instalacja, start, usunięcie, NEGATYWNE obrazy z kroku 1b,
  aplikacja na pasku po instalacji i zdjęta po usunięciu, okno Sklepu po nazwach („Usuń” z danymi, „Zainstaluj”); od kroku 2b
  aktualizacja w tle (drugi katalog, zwłoka, pobranie do miejsca 1), NEGATYWNE: nowy obraz ze złym drzewem — powrót do
  starego i otwarcie ze starym (bez okienka), potem dobry: pierwszy obraz w oknie, stary usunięty, następny start bez próby;
  Ustawienia → Aplikacje po nazwach („Ze Sklepu”, „Pamięta”, „Usuń…” z danymi).
