# Komponent: Sklep — katalog, instalacja i usuwanie aplikacji ze Sklepu

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.14.0 krok 2a); PRZETESTOWANE: `scripts/test-sklep.sh`, `test_sklep`, `fuzz_sklep`, `test_komunikat` |
| **Kod** | nadzorca `src/nadzorca/sklep_katalog.c` (katalog, zwłoka, stan), `sklep.c` (obraz w skarbcu, spis zainstalowanych), `sklep_okno.c` (kanał okna Sklepu i gui); program zapisujący `src/instalator/siec.c` (tryb `SKLEP`); format `src/wspolne/k1_sklep.{h,c}`, `k1_sklep_podpis.c`; okno `src/aplikacje/sklep/`; pulpit `src/gui/sklep.c`; narzędzie `narzedzia/wydanie.c` (`sklep`, `odswiez-sklep`) |
| **Decyzje** | ADR 0064 (aplikacje ze Sklepu), ADR 0066 pkt 4 (obraz w skarbcu, drzewo w VMM-ie) i pkt 5 (katalog, T5, T6; D1–D3), ADR 0056 (łańcuch wydań: podpis, 7 dni, zwłoka 20 minut) |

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
  od nowa (`wydanie odswiez-sklep`), jak ogłoszenie formatu 2. Do kroku 3 katalog wydania nie ma żadnej aplikacji.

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
4. **Inny obraz bazowy (T6):** skrót bazy w katalogu ≠ skrót bazy tego K1 (`/rdzen/strefy/baza.skrot`) — aplikacja czeka
   na aktualizację K1 („Potrzebna nowsza wersja K1”).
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

## Stan aplikacji (`STREFA_STAN`, obiekt `K1_STREFA_STAN_SKLEP`)
Do okna Sklepu (fd 4) i do gui (fd 5), gdy się zmienia: `BRAK` (nie ma w katalogu i nie jest zainstalowana — okno jej nie
pokazuje), `CZEKA` (d = minuty zwłoki), `DO_INSTALACJI`, `INNA_BAZA`, `POBIERA` (d = procent), `ZAINSTALOWANA`, `USUWA`;
c = MiB obrazu; e = co poszło źle ostatnio (`MIEJSCE`, `POBIERANIE`, `OBRAZ`). Stan katalogu (obiekt
`K1_STREFA_STAN_KATALOG`, tylko do okna): `NIE_MA`, `SPRAWDZA`, `DOBRY`, `STARY`, `BLAD`; b = 1 — K1 ma sieć.
Typy komunikatów (8 bitów) są wszystkie zajęte — Sklep używa istniejących (`STREFA_STAN` z obiektem ≠ 0,
`URUCHOM_STREFE` z polem d).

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
- QEMU: `scripts/test-sklep.sh` — katalog z serwera testowego (NEGATYWNE: zepsuty — odrzucony; wpis strefy spoza K1 —
  pominięty), zwłoka (serwer przesuwa Date o 25 minut), instalacja, start, usunięcie, NEGATYWNE obrazy z kroku 1b,
  aplikacja na pasku po instalacji i zdjęta po usunięciu, okno Sklepu po nazwach („Usuń” z danymi, „Zainstaluj”).
