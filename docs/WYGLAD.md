# Wygląd K1

Decyzje o wyglądzie podejmuje właściciel; ten plik zapisuje ustalenia i ich realizację.
Zrzuty z testów: `build/testy/m4-*.png`, `build/testy/<część>-*.png` (artefakt CI `k1-<wersja>-logi`).
Podgląd tapety bez QEMU: `make build/obj/podglad_grafiki && build/obj/podglad_grafiki 1920 1080 -1 -1 0 WARIANT > tlo.ppm`
(PPM → PNG: `python3 -I scripts/ppm-na-png.py tlo.ppm tlo.png`).

## Ustalenia właściciela
- 2026-11-06 (0.2): nowa tapeta i logo; logo nawiązuje do **niezależności i bezpieczeństwa**; styl
  jak **Claude Code** (ciemne, ciepłe tło, terakota, krem, prostota).
- 2026-11-06 (przed 0.4): **główny pasek na dole, wyśrodkowany jak w Windows 11**; na górze dźwięk,
  (w przyszłości) bateria i zegar. Cały interfejs **minimalistyczno-ciepły, w stylu Claude Code
  i Anthropic**. Aplikacje: Zegar, Notatki, **Ustawienia**.
- 2026-11-06 (0.4, po zrzutach): tapeta **na wzór zdjęcia** właściciela (warstwy wygiętych
  „wstęg”), może być w kolorach systemu, **kilka wariantów**; **logo zminimalizowane**, eleganckie.
- 2026-11-06 (po pierwszym teście w VirtualBoxie): płaska tarcza „okropna — przebudować od zera”;
  z czterech kierunków (Pieczęć, Brama, Warstwy, Baszta) właściciel wybrał **C — Warstwy**.
  Rozmiary pulpitu: „bardzo fajne”.

- 2026-11-07 (przed 0.5.7): ekran hasła przy starcie **„bardzo ładny, w stylu systemu — Claude'owy”**
  (tapeta, ciepłe kolory, Plex, znak K1); szkice do wyboru przed implementacją.

- 2026-11-09 (plan 0.7.5/0.8.0, ADR 0026): pulpit **„jak w Windowsie, ale estetycznie, zgodnie ze
  stylem K1”** — ikony aplikacji (a od 0.8.0 plików i Kosza) na pulpicie, menu pod prawym przyciskiem,
  przypinanie i odpinanie na pasku. Kosz usuwa po 30 dniach albo ręcznie. Szkice do wyboru przed
  implementacją.

- 2026-11-09 (0.7.5): z trzech szkiców pulpitu (A „Kafelki”, B „Linie”, C „Szkło”) właściciel wybrał
  **A „Kafelki”**; „kolory pod-okien i otoczka ikon też zmieniają się z trybem” — kafelki, zaznaczenie
  i menu kontekstowe w kolorach motywu (jasny / ciemny). Na pulpicie przy pierwszym starcie: wszystkie
  aplikacje oprócz Instalatora.

- 2026-11-17 (plan 0.10.2 krok 3, decyzje D3 i D4): **zatwierdzony wygląd pilnują zrzuty wzorcowe**
  (`testy/wzorce/`, `docs/TESTY.md`) — pulpit z paskami, menu Start, okienko sesji, Ustawienia (każda sekcja), Pliki,
  Zasoby, Kalkulator i ramka strefy, w obu motywach. **Zmianę wyglądu zatwierdza właściciel (D3):** PR, który ją
  wprowadza, pokazuje obrazy „przed / po” z testu; wzorce w repo zmieniają się dopiero po jego „OK”.

- 2026-11-17 (po przeglądzie wyglądu, plan 0.10.7 „Wygląd”, `docs/archiwum/PLAN-0.10.7.txt`): **lista sekcji w Ustawieniach
  zostaje taka, jak jest** (minimalistyczna, bez grup i nagłówków); z napisów w systemie znikają **opisy tego, co
  użytkownik widzi** (podtytuły sekcji, zdania-podpisy) i **półpauzy**; nowych takich zdań nie dodajemy. **Kolor sesji
  nie obejmuje całego okna przeglądarki** („psuje estetykę”): ma być w jednym miejscu, dyskretnie (szkice w kroku 4).

- 2026-11-18 (plan 0.10.7 krok 1, decyzja D2): **napisy bez opisów i bez półpauz.** (Z2) Sekcje Ustawień mają sam
  tytuł (Plex Serif 24), bez podtytułu; treść każdej sekcji zaczyna się 32 px pod linią tytułu (`seg_y()`, ten sam
  odstęp wszędzie; w Sieci w tym miejscu stoją zakładki). Znikły też zdania-podpisy: „Każda część systemu działa
  w osobnej, zamkniętej klatce.”, „Ile miejsca zajmują Twoje pliki…” (Informacje), „Nieużywaną pamięć sesja oddaje K1
  sama…” (Zasoby), „Lista odświeża się co minutę.” (Wi-Fi). **Zostają** opisy w menu Start (decyzja właściciela) oraz
  informacje, których nie widać, a od nich zależą dane albo działanie: ostrzeżenie przy haśle, „Pliki są tylko
  w pamięci do wyłączenia komputera.” (Miejsce, na dole okna), instrukcje Instalatora, Secure Boot i Aktualizacji.
  (Z3) Zamiast półpauzy: dwa zdania („Złe hasło. Spróbuj jeszcze raz.”), przecinek albo dwukropek („Nie możesz: …”).
  Pilnuje tego `scripts/sprawdz-czytelnosc.py` (punkt 11: napisy okien K1; logi nie). Zdania pełne mają kropkę,
  krótkie napisy (nagłówki, przyciski, etykiety) nie.

## Kierunek
- **Charakter:** spokojny, rzeczowy, lekko ciepły.
- **Świat:** papier i glina — kremowy papier okien, terakota, ciemny brąz wieczoru.
- **Bogate miejsca:** tapeta (warstwy papieru) i tarcza Zegara; reszta interfejsu cicha: neutralne
  tła, włoskowate linie, jeden akcent.
- **Znak rozpoznawczy:** znak „Warstwy” — przycisk Start i nagłówek menu.

## Ekran startowy (od 0.5.8)
Na prośbę właściciela („logo przy starcie, ale bez widocznych poleceń terminala”): od GRUB-a do
pierwszej klatki pulpitu tylko znak K1 (88 px) i „Kons K1” (Plex Serif 24, kremowy `#EEEBE5`) na
**czarnym** tle — czerń jak ekran firmware'u przed nim, więc przejście jest gładkie. Obraz PNG
1320×780 rysuje przy budowie `narzedzia/ekran_startowy.c` tym samym kodem co K1; GRUB rozciąga go do
trybu ekranu (najwyżej ~5 % zniekształcenia), jądro go zostawia (simpledrm, bez konsoli tekstowej),
komunikaty „EFI stub” wyciszone (`quiet`). Kursor GRUB-a jest czarny, więc niewidoczny.

## Znak K1 (od 0.4.2): „Warstwy”
Trzy arkusze papieru leżące jeden na drugim — ta sama myśl co tapeta: warstwy ochrony, każda
osobno. Ćwiartki koła wychodzące z prawego dolnego rogu zaokrąglonego kwadratu, w trzech odcieniach
terakoty (`#B55C3E`, `#D97757`, `#E9A88B`), płasko, bez obrysu i poświaty. Rysowany w kodzie
(`k1_rysuj_znak` w `src/grafika/k1_grafika.c`) w każdym rozmiarze; czytelny od 20 px.

## Tapety
Warstwy długich, pochylonych arkuszy papieru: krawędź każdego schodzi z góry, zakręca i wychodzi
w prawym dolnym rogu; tam, gdzie krawędź jest zwrócona do patrzącego, widać ciepło oświetloną
ściankę i miękki cień na arkuszu niżej; powierzchnie odbijają „niebo” z delikatnymi chmurami. Krawędź jest matowa:
od 0.10.7 (D5) bez jasnej, „świecącej” linii, która do 0.10.5 biegła po krawędzi każdego arkusza.
Liczone w kodzie (`k1_rysuj_tlo`), w połowie rozdzielczości i powiększane, z ditheringiem.
Wybór: **Ustawienia → Wygląd → Tapeta** (miniatury z tego samego kodu).

| Nr | Nazwa | Kolory |
|---|---|---|
| 0 | **Glina** (domyślna) | kolory systemu: terakota i krem na ciemnym brązie |
| 1 | Zmierzch | jak zdjęcie właściciela: fiolet, błękit, róż, złoto |
| 2 | Noc | indygo i morski |
| 3 | Świt | jasna: brzoskwinia i lawenda |
| 4 | Las (0.7.6) | mech i szałwia na ciemnej sośnie, złote krawędzie |

## Pulpit
- **Górny pasek** (32 px, cała szerokość; od 0.11.8 krok 2 szkic A „Spokojny” — decyzja właściciela D3 z 2026-11-25):
  przyciemnienie tapety (czarny 59%) jak dotąd, kremowy tekst IBM Plex Sans 13. Z lewej znak K1 16 px (środek 24 px od
  krawędzi), za nim nazwa aktywnej aplikacji (Medium, od 40 px; albo „Kons K1”). Z prawej: godzina (Medium, krem) i 8 px
  przed nią data lżej („śr. 25 lis”, krem 75%; sekundy — w Ustawieniach); 12 px przed datą **pigułka** (24 px, 4 px od góry,
  zaokrąglenie 12, krem 10%) z ikonami stanu w komórkach — sieć (32 px), bateria tylko na laptopie ([błyskawica przy
  ładowaniu] „73%” + kontur baterii 22×12, zaokrąglenie 3, linia 1,25, kremowe wypełnienie; ≤ 15 % przy rozładowywaniu
  `#D97757`; 8 px z boków), dźwięk (32 px). Komórka, która coś otwiera, podświetla się pod kursorem i gdy jej okienko jest
  otwarte (krem 16%, pełne zaokrąglenie): dźwięk i bateria. **Okienka paska** (np. „Dźwięk”, 300×158)
  w stylu paneli (tło motywu, zaokrąglenie 16, cień) stoją 4 px pod paskiem, wyśrodkowane pod swoją ikoną (przy prawej
  krawędzi przesunięte, by zostało 8 px).
- **Okienko „Dźwięk”** (0.12.0 krok 1, szkic B — decyzja właściciela D2 z 2026-11-25, w kroku 1 jego górna część;
  300×158, okienko paska): u góry „Dźwięk” (Medium 15) i z prawej nazwa wyjścia („Głośniki”, drugi kolor tekstu); pod
  spodem okrągły przycisk wyciszenia 36 px (pole motywu z cienką obwódką; wyciszony — wypełniony akcentem, ikona w kolorze
  „na akcencie”), suwak (tor 4 px, część do głośności w akcencie — przy wyciszeniu szara, gałka 16 px biała z cieniem)
  i procenty z prawej (Medium 13); kreska oddzielająca; przycisk „Odtwórz próbę” (cichy, cała szerokość). Bez karty — ikona,
  „Dźwięk” i dwa wiersze tekstu jak dawne okienko. Szkice w obu motywach z hosta (funkcje K1). Krok 3 dopisze „Grają teraz”
  (sesje z kropką koloru i suwakiem). **Ikona głośnika** na pasku: dwie fale od 50 %, jedna poniżej, × przy wyciszeniu
  i 0 %, blada (krem 27%) i przekreślona bez karty (jak sieć bez karty) — `K1_IK_GLOSNIK`, `_CICHO`, `_WYCISZONY`.
  Od 0.12.0 krok 2 w prawym górnym rogu nazwa wyjścia, które gra („Głośniki” / „Słuchawki”); suwak to wspólny `k1_suwak`
  przybornika (okienko, Ustawienia → Dźwięk, pigułka głośności).
- **Grają teraz** (0.12.0 krok 3, D2: B — szkic „lista” z 2026-11-25): pod kreską okienka „Dźwięk” napis „Grają teraz”
  (Sans 13, tekst drugi), potem wiersz 36 px na sesję: kropka 10 px w kolorze sesji, nazwa (Medium 13), okrągły przycisk
  wyciszenia 24 px (wyciszona — akcent), suwak sesji (`k1_suwak`) i procenty z prawej; „Odtwórz próbę” pod listą. Bez sesji,
  które grają, okienko wygląda jak w kroku 1 (wzorce bez zmian).
- **Głośnik na pasku sesji** (0.12.0 krok 3, szkic A — decyzja właściciela D6 z 2026-11-25): zaraz po nazwie sesji (i znaku
  szybkiej grafiki) 6 px odstępu, pole 30 × 24 z ikoną głośnika 16 px w kolorze ikony paska; pod kursorem tło
  „najechanie”; wyciszona — pole w akcencie (pełne zaokrąglenie), głośnik z × w kolorze „na akcencie”.
- **Pigułka głośności** (0.12.0 krok 2, szkic A — decyzja właściciela D4 z 2026-11-25): rysuje ekran na 1,5 s po klawiszu
  głośności, 300 × 44, zaokrąglenie 22 (pełne), tło motywu (alfa 245), cienka obwódka (tekst 9%), cień; wyśrodkowana,
  16 px pod górnym paskiem (przy pełnym ekranie 16 px od krawędzi). Z lewej głośnik stanu 18 px (16 px od brzegu), od 48 px
  suwak 180 px, z prawej procenty (Medium 13, 18 px od brzegu); wyciszona — suwak szary, procenty bledsze; bez karty —
  głośnik blady, przekreślony, „Brak karty dźwiękowej”.
- **Ustawienia → Dźwięk** (0.12.0 krok 2; sekcja przed Informacjami, ikona głośnika): pod tytułem „Wyjście” (Sans 13, tekst
  drugi) i nazwa wyjścia (Medium 15) z podpowiedzią obok (tekst trzeci); niżej okrągły przycisk „Wycisz” 36 px jak
  w okienku, suwak 280 px i procenty (Medium 15); przycisk „Odtwórz próbę” (zwykły, 180 × 36); pod nim dopisek „K1 pamięta
  głośność głośników i słuchawek osobno.” Od 0.12.3 krok 2 pod tytułem zakładki „Głośność | Korektor” (260 × 32, jak w Sieci),
  treść „Głośność” 50 px niżej; od kroku 3 trzy zakładki (450 × 32, z „Kons Spatial Audio”).
- **Korektor** (0.12.3 krok 2, szkic A „10 pasm” — decyzja właściciela D2 z 2026-11-26; szkice A/B/C w obu motywach
  z hosta, funkcjami K1): pod zakładkami przełącznik „Głośniki | Słuchawki” (230 × 32) z „Gra teraz: …” obok (tekst trzeci)
  i „Zeruj” z prawej (zwykły, 84 × 32); niżej gotowe ustawienia jako kafelki 28 px (pełne zaokrąglenie, Medium 13, pole
  z cienką obwódką; wybrane — akcent i tekst „na akcencie”; przy innym położeniu suwaków dodatkowy kafelek „Własne”
  w akcencie), w rzędach co 36 px; pod nimi skala „+12 / 0 dB / −12” (tekst trzeci, linia 0 dB mocniejsza) i dziesięć
  pionowych suwaków (tor 150 px, 4 px; część od 0 dB do gałki w akcencie; gałka jak w `k1_suwak`), nad każdym wartość
  („+6”, „−1,5”; różna od zera — kolor akcentu jako tekst), pod nim pasmo („31” … „16k”).
- **Kons Spatial Audio** (0.12.3 krok 3; nazwa — decyzja właściciela D7: A z 2026-11-26; wygląd z części, które już są —
  scena do przeciągania ze szkicami w kroku 4): zakładki „Głośność | Korektor | Kons Spatial Audio” (450 × 32); pod nimi
  przełącznik „Głośniki | Słuchawki” (230 × 32) z „Gra teraz: …”; niżej `k1_przelacznik` (36 × 20) i obok „Kons Spatial
  Audio” (Medium 15), pod nim „dźwięk przestrzenny” (Sans 13, tekst drugi); zdanie o wyjściu (Sans 13, tekst trzeci); gotowe
  sceny jako wiersze 32 px co 36 px przez całą szerokość treści (pole, zaokrąglenie 9, cienka obwódka; pod kursorem
  „najechanie”): kółko 6 px (wybrana i włączona — kółko i kropka w akcencie, obwódka wiersza w akcencie), nazwa (Medium 13),
  opis od 128 px (Sans 13, tekst drugi); przy wyłączonym — nazwy i opisy bledsze, wybrana tylko z bladą obwódką akcentu.
- **Scena Kons Spatial Audio** (0.12.3 krok 4, szkic A „widok z góry” — decyzja właściciela D4 z 2026-11-26; szkice A/B
  w obu motywach z hosta; „Własna” — D6: A): zakładka jak wyżej, u góry przełącznik „Głośniki | Słuchawki” (230 × 32)
  i obok (od +252 px) `k1_przelacznik` z „Kons Spatial Audio” (Medium 15) i „dźwięk przestrzenny” (Sans 13, tekst drugi).
  Z lewej scena: koło 124 px (pole, cienka obwódka), trzy bledsze pierścienie odległości, krzyż kierunków, „przód” u góry
  i „tył” u dołu (Sans 13, tekst trzeci); głowa — koło 19 px w kolorze tła z obwódką 1,5 px (tekst drugi), nos „^” do przodu,
  uszy 7 × 14; pasmo z kierunkiem — łuk szerokości 3 px (wybrane 4 px) w kolorze pasma (alfa 140, wybrane 220), na końcach
  uchwyty 4 px (pole z obwódką koloru), punkt 7 px w kolorze pasma; wybrane — obwódka 2 px w kolorze tekstu, pod kursorem —
  bladą obwódką koloru, grające („Posłuchaj”) — poświata 15 px; pasma w tym samym miejscu na osobnych torach co 12 px. Bas —
  pierścień 3 px wokół głowy. Wyłączona — wszystko w 40 % krycia; na głośnikach tylna połowa przykryta tłem (alfa 150)
  z napisem „na głośnikach tył gra z przodu”. **Kolory pasm** (nowe, kolumna `K1_PRZ_PASMA`): Bas — brąz `#9A5B3F`,
  Niski środek — miód `#C7923A`, Środek — morska zieleń `#4F8C78`, Góra — łupek jasny `#5A78B0`. Z prawej (od +266 px,
  214 px): kafelki scen 103 × 30 w dwóch kolumnach (pełne zaokrąglenie, Medium 13; wybrana i włączona — akcent, wyłączona —
  obwódka akcentu 1,5 px, „Własna” bez Własnej — tekst trzeci), „Pasma” (Sans 13, tekst drugi) i cztery wiersze 24 px
  (kropka 5 px, nazwa, kierunek z prawej; wybrany na tle „zaznaczenie”), przycisk „Posłuchaj” 214 × 36 (zwykły). Pod sceną
  wybrane pasmo: kropka, nazwa (Medium 13) i zakres (tekst trzeci), niżej miejsce słowami (tekst drugi).
- **Wiersz „Kons Spatial Audio” okienka „Dźwięk”** (0.12.3 krok 4, decyzja właściciela 2026-11-26 — „jak na szkicu”): pod
  wierszem „Korektor” drugi wiersz 36 px: z lewej `k1_przelacznik`, obok „Kons Spatial Audio” (Sans 13, tekst drugi),
  z prawej nazwa sceny (Medium 13; wyłączona — „Wyłączony”) i strzałka „›”; okienko ma 300 × 238.
- **Wiersz „Korektor” okienka „Dźwięk”** (0.12.3 krok 2, szkic A „jeden wiersz” — decyzja właściciela D1 z 2026-11-26):
  pod kreską wiersz 36 px (zaokrąglenie 9; pod kursorem tło „najechanie”): z lewej „Korektor” (Sans 13, tekst drugi),
  z prawej nazwa ustawienia wyjścia, które gra (Medium 13) i strzałka „›” (kreski 1,5 px, tekst drugi); okienko ma
  300 × 202.
- **Okienko baterii** (0.11.8 krok 3, szkic A — decyzja właściciela D4 z 2026-11-25; 272×202, okienko paska): z lewej u góry
  procent IBM Plex Serif 24 („73 %”), z prawej symbol baterii 30×16 (zaokrąglenie 4, linia 1,5) w kolorze tekstu motywu,
  wypełnienie jak procent (≤ 15 % przy rozładowywaniu — terakota); pod procentem stan (Sans 13, tekst drugi: „Ładowanie”,
  „Na baterii”…); kreska; dwa wiersze — etykieta z lewej (Sans 13, tekst drugi), wartość z prawej (Medium 13): „Zostało” /
  „Do pełna” „ok. 3 h 20 min” (bez ładowania i rozładowywania: „Zasilacz” „podłączony”), „Pobór mocy” „9,4 W”; kreska;
  przycisk „Ustawienia baterii” (cichy, przez całą szerokość, 36 px). Szkic B (z wykresem z ostatniej godziny) odrzucony.
- **Ekran hasła (0.5.7)** — wybrany szkic B „Zegar” (2026-11-07): tapeta (w szkicu Zmierzch) lekko
  przyciemniona (czarny 27%), w lewym górnym rogu znak K1 22 px + „Kons K1”, z lewej na wysokości
  połowy ekranu zegar Plex Serif Light 64 i data (Serif 24), na dole pośrodku przezroczyste pole hasła
  w kształcie pigułki 340×48 (krem 18% + obrys krem 47%) z kropkami i okrągłym przyciskiem ze strzałką
  w kolorze akcentu, nad nim „Hasło”, pod nim „Enter: odblokuj · zapomniane hasło = nowe konto”;
  w prawym dolnym rogu bateria i wyłączanie. Szkice wariantów (A, B, C) były w
  `testy/host/szkice_logowania.c` do 0.7.0 (historia git).
- **Ustawienia → Bateria** (0.5.5): „73 %” (Plex Serif 24) + stan; wykres jak w Zasobach (pole 8 px,
  linia akcentu 2 px, wypełnienie akcentu 14 %, linia 50 %), pod nim pasek 3 px (tekst2) = zasilacz,
  oś: godzina startu … „teraz”.
- **Dolny pasek** (unosi się 8 px nad krawędzią, zaokrąglenie 16, tło okien 94%, włoskowaty obrys,
  miękki cień rzucany 4 px w dół, tylko poza panelem — od 0.5.0 bez „podstawy” pod paskiem): Start (znak K1 „Warstwy”), separator, ikony aplikacji 24 px w polach 44 px. Uruchomiona —
  kropka pod ikoną, aktywna — kreska 16×3 w kolorze akcentu.
- **Menu Start** (400 px; od 0.11.8 krok 1, decyzje właściciela D1: A, D2: A z 2026-11-25): znak + „Kons K1” (Plex
  Serif 24) i wersja; lista aplikacji o stałej wysokości — 7 wierszy po 56 px (ikona, nazwa, opis; na niskim ekranie
  mniej, najmniej 3: menu zawsze mieści się między paskami z odstępem 8 px); aplikacje, które się nie mieszczą, chowają się
  za górną krawędzią listy — po otwarciu widać koniec listy (najbliżej przycisku Start), kółko „od siebie” albo dwa palce
  przewijają w górę (ząbek kółka = jeden wiersz, palce płynnie); przy krawędzi, za którą coś jest, wiersze miękko
  zanikają do tła panelu (pas 32 px); z prawej cienki pasek przewijania (3 px, kolor `tekst3`, mocniejszy pod kursorem
  i przy przeciąganiu — można go chwycić). Stopka: „Zablokuj” (tylko z hasłem, 0.11.5), „Uruchom ponownie”, „Wyłącz”.
- **Okna:** zaokrąglenie 12, pasek tytułu 44 px w kolorze okna (tytuł Plex Sans Medium 15,
  przyciski minimalizuj i zamknij po prawej), włoskowaty obrys, miękki cień rzucany przez ekran
  (mocniejszy dla aktywnego okna).

## Pulpit z ikonami (0.7.5, szkic A „Kafelki”)
- **Siatka:** komórki 84×92 od (16, 48), kolumnami z góry na dół; dół ekranu (100 px) zostaje dla paska.
- **Ikona:** kafelek 52×52 (zaokrąglenie 14) w kolorze tła okien (motyw: `#FAF9F6` / `#262523`, krycie
  96%), włoskowaty obrys, miękki cień 3 px w dół; ikona liniowa 28 px w kolorze tekstu. Pod kafelkiem
  nazwa — Plex Sans Medium 13, kremowa, na miękkiej ciemnej pigułce (czarny ok. 35 %, zaokrąglenie 6, 19 px wysokości,
  6 px z boków, zawsze w komórce) — czytelna na każdej tapecie w obu motywach (0.10.7, D6 — szkic A; do 0.10.5 kremowa
  z ciemnym cieniem 1 px, na jasnych łukach Gliny i na Świcie słabo czytelna).
- **Zaznaczenie i najechanie:** prostokąt komórki z zaokrągleniem 10 — jasny motyw: krem 18% (zaznaczona)
  / 9% (najechana), ciemny motyw: noc 43% / 24%; zaznaczona ma kremowy obrys 1,25 px.
- **Menu kontekstowe:** 232 px, zaokrąglenie 12, tło okien 98%, włoskowaty obrys, cień 6 px w dół;
  wiersze 36 px, tekst Plex Sans 15 (pierwszy — „Otwórz” albo nazwa aplikacji — Medium), kreska między
  grupami; najechanie jak w menu Start; „Zamknij okno” w kolorze akcentu. Na pulpicie i w menu Start
  otwiera się przy wskaźniku, na pasku — nad paskiem.
- **Menu pliku (0.8.2 krok 5, decyzja D7, szkic zaakceptowany 2026-11-12):** ten sam wygląd na pulpicie i w Plikach
  (w Plikach rysowane w oknie) — `k1_menu` w przyborniku. „Otwórz” Medium; „Otwórz za pomocą” z „›” (dwie kreski
  1,5 px) przy prawej krawędzi — podmenu 280 px obok (po prawej, bez miejsca — po lewej, nachodzi 4 px), rozwija się
  po najechaniu albo kliknięciu, wiersz-rodzic zostaje podświetlony; aplikacja, która otwiera typ teraz — ✓ w kolorze
  akcentu przed nazwą; „Zawsze otwieraj tą aplikacją” z polem 16 px (zaznaczone: wypełnione akcentem z ✓). Wiersz
  wyszarzony (`tekst3`) z powodem pod spodem (Plex Sans 13, zawijany). Komunikat przy ikonie (typ bez aplikacji):
  panel 280 px — typ (Medium 15), zdanie (Plex Sans 13, `tekst2`, zawijane), kreska, „Pokaż w Plikach”.
- **Przeciąganie (0.8.2 krok 6, szkic zaakceptowany 2026-11-12):** w Plikach przy kursorze **karteczka** — tło `pole`
  z kryciem 84 %, zaokrąglenie 10, włoskowaty obrys, cień 4 px w dół; ikona 18 px na kwadracie 26 px (`najechanie`),
  nazwa Plex Sans Medium 13 (najwyżej 240 px), przy więcej niż jednym elemencie **liczba** w kółku 22 px w kolorze
  akcentu na prawym górnym rogu. Pod nią **znak** — pigułka 24 px: białe kółko z symbolem i tekst Medium 13 na tle
  ciemnym `#1F1E1C` (przenieś: →), zielonym `#2F6B4F` (kopiuj — import: +) albo ciemnoczerwonym `#7A2E1C` (nie można: ⦸) —
  te trzy kolory poza motywem, te same w obu motywach (znak leży na liście albo na tapecie). Cel: obrys 1,5 px i tło
  w kolorze akcentu (krycie 13 %) na wierszu albo miejscu z lewej; przeciągane wiersze przygaszone (krycie 43 %).
  Zaznaczenie wielu: tło `zaznaczenie` i pionowa kreska 3 px w kolorze akcentu. Na pulpicie: komórka celu z kremowym
  obrysem 2 px i kremowym tłem 27 %, przy kursorze kafelek pliku z kryciem 70 % i ten sam znak. **Między oknami (0.11.0
  krok 4):** ten sam znak — nad pulpitem (pliki z Plików) rysuje go pulpit, nad Plikami (plik z pulpitu) Pliki z karteczką,
  nad oknem sesji przeglądarki ekran: zielony „Kopia do sesji „Ogólna”” (albo czerwony z powodem), 16 px w prawo i 24 px
  w dół od czubka kursora; z Ctrl „Kopiuj do „…”” (zielony).
- **Schowek (0.11.0 krok 5):** zaznaczenie w Notatkach — tło `zaznaczenie` pod zaznaczonym tekstem (wiersz po wierszu,
  przy końcu wiersza 6 px na znak nowego wiersza); tekst wklejony w oknie sesji z innej sesji — na pasku tytułu ramki
  przez 3 s dopisek „· Wklejono z: Bank” (ten sam krój i kolor co tytuł; do 0.14 zamiast „· osobna maszyna”).
- **Okienko pytania (0.8.2 krok 6):** panel menu (`k1_menu`) 300 px przy miejscu upuszczenia: pytanie Plex Sans Medium 15
  (zawijane, wiersz 21 px), pod nim zdanie Plex Sans 13 (`tekst2`), kreska, wiersze odpowiedzi — pierwszy Medium
  („Przenieś do Kosza”, „Zachowaj oba”, „OK”), „Anuluj” zwykły.
- **„Jeszcze n” (0.8.2 krok 6, L19):** kafelek jak ikona, ale z kryciem 55 %, w środku „+12” Plex Sans Medium 15.
- **Dolny pasek:** szerokość według liczby aplikacji, wyśrodkowany; przypięte, kreska, uruchomione spoza
  paska.

## Pliki i Kosz (0.8.0, ADR 0029)
- Okno Plików jak Eksplorator w Windows 11, w stylu K1 (do oceny właściciela na zrzutach): z lewej miejsca (stałe
  foldery z ikonami liniowymi, kreska, Kosz), nad listą przycisk „w górę” i ścieżka „Dokumenty › Projekt”, pod nią
  przyciski miejsca (zwykłe, z obrysem; „Tak, usuń” w kolorze akcentu), lista wierszami po 32 px (ikona folderu
  w kolorze akcentu, plików — szara), z prawej szczegóły (do 0.8.2 „podgląd”) na polu w kolorze `pole` motywu. Zmiana nazwy: pole z obrysem
  w kolorze akcentu, zaznaczona nazwa podświetlona akcentem.
- **Tylko to, czego można teraz użyć** (0.10.7 krok 3, decyzja właściciela D4 z 2026-11-18): stale widać tylko „Nowy folder”
  (w Koszu „Opróżnij Kosz”, na pendrivie „Importuj wszystkie”); „Otwórz”, „Zmień nazwę”, „Usuń” („Przywróć”, „Usuń na
  zawsze”; „Importuj”) pojawiają się po zaznaczeniu, za stałymi, więc stałe się nie przesuwają (tabela `PRZYCISKI`
  w `przyciski.c`, kolumna „zawsze”). Szczegóły z prawej tylko przy zaznaczeniu; bez niego lista zajmuje całą szerokość.
  Napisy w szczegółach zawijane, nigdy ucięte (`k1_zawin` z przybornika; nazwa pod miniaturą zdjęcia — jedna linia, bo
  tuż pod nią jest „Ustaw jako tapetę”). Pusty folder: znak „Warstwy” w odcieniach szarości (64 px, `tekst3` i jego dwa
  rozjaśnienia ku tłu), pod nim „Ten folder jest pusty” (`tekst2`) i przycisk „Nowy folder”, na środku listy; pusty Kosz
  i pusty folder na pendrivie — to samo bez przycisku. Do 0.10.7 wszystkie przyciski były zawsze, nieaktywne tylko
  jaśniejsze, a szczegóły bez zaznaczenia mówiły „Wybierz plik, aby zobaczyć szczegóły” (ucięte).
- Kosz na pulpicie: kafelek jak aplikacje; pusty — kosz z dwoma żebrami, pełny — z kulką papieru w środku.
- Pliki na pulpicie: kafelek z ikoną typu (folder, tekst, obraz, inny plik), nazwa ucięta „…”, gdy za długa.

## Podgląd (0.8.2, ADR 0037, szkic C)
Decyzja właściciela D5 (2026-11-12) z trzech szkiców (A — ramka motywu i pasek na dole, B — ciemne okno ze
szczegółami po prawej, C — zdjęcie na całe okno z pływającym paskiem): najpierw A, w trakcie zmieniona na **C**
(„ładny, estetyczny pasek, nie idący do samych końców”).
- Okno 960 × 640, ramka (pasek tytułu) w kolorach motywu; pod nią całe okno to ciemny obszar zdjęcia (`#1c1b19`,
  dolne rogi zaokrąglone jak okno), zdjęcie wyśrodkowane, dopasowane do okna, nigdy powiększone ponad 100 %.
- Pływający pasek na dole, wyśrodkowany, 16 px nad krawędzią: „pigułka” 44 px (promień 22, `#1f1e1c`, krycie 215):
  ‹ w kółku, „3 z 27”, › w kółku, cienka kreska, − i + w kółkach (przybliżenie, animacja 0,18 s: najpierw szybko,
  potem wolniej), cienka kreska, potem przyciski-napisy „Otwórz…”, „Obróć”, „Ustaw jako tapetę”
  (białe, Plex Sans Medium 13) i „Do Kosza” (jasna terakota). Najechany — jaśniejsze tło; niedostępny — przygaszony.
- Etykieta w lewym górnym rogu zdjęcia (pigułka 26 px, krycie 200): „nazwa · 4000 × 2667 · 2,4 MB · data ·
  pochodzenie”, ucięta „…”, gdy za długa. Komunikat (np. „Tapeta ustawiona.”) — taka sama etykieta nad paskiem.
- Bez zdjęcia / błąd / wczytywanie: ikona obrazu 48 px i jedno zdanie na środku ciemnego obszaru.

## Muzyka (0.17.5, ADR 0084)
Prośba właściciela (2026-12-06): prosta biblioteka, plakietki jakości jak w Apple Music. Bez szkiców do wyboru — układ
z tych samych części co Pliki i Podgląd; zmiany — po uwagach właściciela.
- Okno 960 × 640 w kolorach motywu. Na górze „Biblioteka” (Plex Serif, tytuł) i obok podsumowanie („12 utworów ·
  3 albumy · 54 min”, tekst drugi), z prawej przycisk „Otwórz…”. Pod nim nazwy kolumn (#, Tytuł, Wykonawca, Jakość,
  Czas — małe, mocne, tekst trzeci).
- Lista: nagłówek albumu 52 px (album mocno, pod nim „wykonawca · rok” w tekście drugim), utwór 36 px (numer, tytuł,
  wykonawca, plakietka, czas). Utwór, który gra — tytuł mocny w kolorze tekstu akcentu, zamiast numeru znak grania.
  Utwór, którego nie da się odczytać — przygaszony, „–” zamiast czasu, bez plakietki. Przewijanie jak w Plikach.
- **Plakietki**: zaokrąglona pigułka (promień — połowa wysokości), Plex Sans mała mocna; „Hi-Res Lossless” —
  wypełniona akcentem (terakota), napis w kolorze „na akcencie”; „Lossless” — sam obrys i napis w tekście drugim. W liście
  mała, w odtwarzaczu większa.
- Odtwarzacz na dole (104 px, tło pola, cienka kreska nad nim): z lewej tytuł (mocno) i „wykonawca · album”; w środku ⏮ ⏯ ⏭ (⏯ — koło
  akcentu 44 px, odstęp 60 px), pod nimi pasek postępu 360 px (część zagrana — akcent z kropką 12 px, część zdekodowana
  — jaśniej), czasy po obu stronach; z prawej plakietka i „FLAC · 24 bity · 96 kHz”. Bez utworu: „Nic nie gra”.
- Komunikat (np. „Ten plik jest uszkodzony albo niepełny.”) — pigułka nad odtwarzaczem, tekst akcentu.
- Pusta biblioteka: ikona nuty na środku, „Tu będzie Twoja muzyka” i dwa zdania, jak ją dodać. Ikona aplikacji
  `K1_IK_MUZYKA` — nuta, liniowa jak inne.

## Zasoby
Okno 560×520: „Procesor” i „Pamięć” — nazwa, liczba po prawej (Plex Sans Medium 15), pod spodem
wykres z ostatniej minuty na karcie (`pole`, zaokrąglenie 8, włoskowaty obrys): jedna seria w kolorze
akcentu (linia 2 px, delikatne wypełnienie pod nią), linia pomocnicza na 50%, najnowsza próbka przy
prawej krawędzi. Niżej tabela usług (procesor, pamięć) tekstem drugorzędnym. Bez drugiej osi
i bez kolorów spoza motywu.

## Ustawienia → Miejsce (0.8.5 krok 3, decyzja właściciela D1: szkic B)
Trzy szkice (A — pierścień z wolnym miejscem w środku i legenda obok, B — szeroki pasek jak w Windows 11, C — pierścień
i kafelki); wybrany **B**. Na górze „Wolne: 41,2 GB z 57,6 GB” (Plex Sans Medium 15), pod nim pasek 440 × 18 px
z zaokrąglonymi końcami: tor `tekst` przy 22/255, części od lewej, 2 px przerwy w kolorze tła; największy folder —
akcent (terakota), kolejne według wielkości: szałwia `#8a9a7b`, łupek `#7d8fa3`, piasek `#c9a27e`, wrzos `#a67f8e`,
glina `#b7a99a`; Kosz `#9c9790`, System — `tekst3`. Legenda w dwóch kolumnach (co 228 px, wiersz 24 px): kwadracik
10 px z zaokrągleniem 3, nazwa (Plex Sans 13), rozmiar do prawej (`tekst2`). Pod legendą zapas systemu i liczba plików
(`tekst3`, 13 px); przycisk „Użyj całego pendrive'a na dane” na dole sekcji. Ikona sekcji: dysk (`K1_IK_DYSK`).

## Strefy (0.10.0 krok 1, decyzja właściciela D1: ramka B2, start S1, ikona A)
Szkice narysowane częściami K1 na hoście (2026-11-14), wszystkie widoki stref naraz (także kroków 2–3): ramka A „Ramka
i pasek”, B „Pasek K1 z plakietką”, C „Zakładka”; start S1 „w oknie strefy” i S2 „karteczka K1”; ikona A „Globus”,
B „Kompas”, C „Okno z globusem”; okienka „brak wirtualizacji” i „za mało pamięci”; Ustawienia → Aplikacje → Przeglądarka.
Właściciel wybrał **B, ale bez paska nad oknem**: „plakietka ma się pokazywać po najechaniu na jej małą ikonkę w rogu;
ramki mają minimalnie tylko informować” — szkic **B2** zaakceptowany; **S1**; ikona **A** (krok 2).

**Zmiana D1 (krok 3, 2026-11-16) — ramka A „Pasek w kolorze sesji”.** Po teście przeglądarki na IdeaPadzie właściciel
chciał pełnej ramki jak u innych okien K1 (pasek do przesuwania, minimalizuj, zamknij — bez szukania plakietki). Trzy
szkice (A — pasek 40 px w kolorze sesji, B — pasek K1 44 px z kolorowym znaczkiem i obwódką, C — cienki pasek 30 px);
wybrany **A**. Znaczek i plakietka B2 zniknęły.
- **Pasek tytułu:** 40 px (`K1_STREFA_TYTUL`) nad obrazem strefy, w kolorze strefy; ikona strefy 18 px, napis
  „<tytuł> · <sesja> · osobna maszyna” (+ „· zapomina po zamknięciu”) Plex Sans Medium 15 biały; po prawej minimalizuj
  i zamknij (ikony 16 px w polach 28 px, co 32 px, 8 px od krawędzi; kursor nad przyciskiem — pole w kolorze napisu
  z przezroczystością 40). Chwycenie paska przesuwa okno (pasek nie wjedzie pod górny pasek K1).
- **Obwódka:** 3 px w kolorze strefy wokół paska i obrazu (prostokąt zaokrąglony 10 px); okno bez fokusu — kolor
  zmieszany w 45 % z tłem motywu.
- **Strefa jednorazowa:** jasny pasek — `pole` z 14 % koloru strefy — w obwódce w kolorze strefy; ikona, napis i
  przyciski w kolorze strefy przyciemnionym w stronę tekstu.
- **Zmiana 0.10.7 (krok 4, ADR 0048, decyzja właściciela D1 z 2026-11-18: szkic A „Kropka i linia”).** Kolor na całej
  ramce „psuł estetykę”. Od 0.10.7 ramka jak okna K1: tło okna motywu (także obwódka 3 px), włoskowaty obrys (`tekst`
  26/255), cień ekranu; ikona strefy (`tekst2`) i napis „<tytuł> · ● <sesja> · osobna maszyna” w kolorze `tekst` (bez
  fokusu `tekst3`); kolor strefy tylko w **kropce 10 px** przed nazwą sesji (bez sesji — przed „osobna maszyna”) i **linii
  2 px** pod paskiem, tuż nad obrazem strefy; bez fokusu przygaszony (115/255 z tłem). Przyciski jak w oknach K1 (`tekst2`,
  najechanie — pole `najechanie`). Strefa jednorazowa: dopisek „· zapomina” zamiast jasnego paska. Opis wyżej (pasek
  w kolorze strefy, obwódka, jasny pasek) — historia do 0.10.5.
- **Zmiana 0.17.0 (ADR 0082, prośba właściciela z 2026-12-05).** Linia 2 px w kolorze sesji pod paskiem tytułu „psuła
  jednolitość” — znika z ramki okna strefy i z paska K1 przy pełnym ekranie. Pasek tytułu ma tło okna na całej wysokości
  (40 px); kolor sesji tylko w kropce 10 px przed jej nazwą (na pigułce pełnego ekranu i na ekranie startu — bez zmian).
- **Zmiana 0.15.0 (decyzja właściciela 2026-12-04).** Napis „osobna maszyna” psuł jednolitość wyglądu — znika z ramki,
  menu Start, pulpitu i Sklepu. Pasek tytułu: „<tytuł> · ● <sesja>” (strefa jednorazowa: „· zapomina”); bez sesji
  (Discord) kropka stoi zaraz po tytule. Że przeglądarka i aplikacje ze Sklepu działają w osobnych maszynach, mówi tylko
  wiersz „Strefy” w Ustawieniach → Informacje i dokumentacja. Wiersze w menu Start: „Strony internetowe” (Przeglądarka),
  „Czat i serwery” (Discord), „Aplikacje do zainstalowania” (Sklep).
- **Przeglądarka bez własnych przycisków okna** (S28): Firefox w strefie nie rysuje minimalizuj / powiększ / zamknij
  (ustawienie GTK w obrazie strefy) — robi to tylko pasek K1.
- **Start (S1):** okno w ramce od razu; w środku tło motywu, ikona strefy 40 px (`tekst3`), „Uruchamiam: <tytuł> ·
  <sesja>…” (Plex Sans 15) i pasek 160 × 4 (`tekst` 24/255), po którym odcinek 48 px w kolorze strefy przesuwa się tam i z
  powrotem (1,6 s, co 100 ms) — 0.10.2 krok 1, D1 właściciela 2026-11-17: szkic A (inne: kropki, zdanie po 20 s). Do okna
  programu strefy (przeglądarka: okno Firefoksa), bez procentów — nie wiadomo, ile zostało.
- **Kolory:** strefa próbna — piasek `#A8834A`; sesje przeglądarki (krok 2, ze szkicu): Ogólna — szałwia `#5F8A6A`, Bank —
  łupek `#4A6FA5`, Prywatna — wrzos `#8B6AA8`.
- **„Nie może ruszyć”** (brak wirtualizacji, pamięci, obrazu): okienko odmowy pulpitu (to samo co przy przeciąganiu
  plików, nie osobne okno ze szkicu): pogrubione „<tytuł> nie może ruszyć”, wyjaśnienie, kreska, „Rozumiem”.
- **„Zamknęła się”** (krok 3, S26): to samo okienko, gdy strefa skończyła się bez zamknięcia przez użytkownika —
  „<tytuł> zamknęła się” i powód (brak pamięci w strefie, brak pamięci w komputerze, awaria programu, błąd strefy).
- **Dolny pasek:** okno strefy wśród działających (po kresce), ikona strefy; okna sesji się nie przypina — przypina się
  **Przeglądarkę** (0.10.5 krok 6, decyzja właściciela D12 z 2026-11-18: szkic A „ikona + okna sesji”): jedna ikona globusa
  na wszystkie sesje (kliknięcie — okienko „Którą sesję otworzyć?”, kropka „uruchomiona”, gdy któraś sesja ma okno, kreska
  akcentu, gdy aktywna); okna otwartych sesji zostają po kresce, każde z kropką w kolorze sesji na ikonie (koło 4 px na
  krążku 5,5 px w kolorze tła paska, prawy dolny róg ikony). **Aplikacja ze Sklepu** (bez sesji, jedno okno; prośba
  właściciela 2026-12-03: „nikt nie będzie odpalać dwóch discordów naraz”) — jak aplikacja K1: jej okno to kropka albo
  kreska akcentu pod jej ikoną, bez osobnej ikony okna i bez kropki koloru; nieprzypięta — jej ikona po kresce. Na pulpicie ikona „Przeglądarka” jak aplikacja. Przy
  pierwszym starcie (nowa instalacja) przypięta na końcu paska i na pulpicie za aplikacjami; po aktualizacji zapisane
  rozmieszczenie zostaje — K1 nie dodaje jej sam.
- **Przełącznik okien — Alt+Tab (0.10.5 krok 6, decyzja właściciela D11 z 2026-11-18: szkic A „kafelki”, oba motywy):**
  panel na środku ekranu (tło paneli `tlo` z przezroczystością paneli, zaokrąglenie 16, włoskowaty obrys, cień jak panele),
  margines 16; kafelki 120 × 104 co 8 px, najwyżej 6 w rzędzie i 3 rzędy: ikona 40 px (`tekst`), nazwa pod nią (Plex Sans
  Medium 13, `tekst`), w oknie sesji pod nazwą nazwa sesji (Plex Sans 11, `tekst2`) i kropka w kolorze sesji przy ikonie
  (koło 5 px na krążku 7 px w kolorze tła kafelka). Wybrany kafelek: tło `najechanie`, obwódka 2 px w kolorze akcentu,
  zaokrąglenie 12. Bez podglądu treści okien. Kolejność: ostatnio używane najpierw; pierwsze Tab wybiera poprzednie okno.
- **Sesje — Ustawienia → Przeglądarka (0.10.1 krok 4, decyzja właściciela D5 z 2026-11-17: szkic A „karta na sesję”;
  zastępuje wiersze co 78 px z 0.10.0 krok 5 — opis wchodził na następną sesję):** sekcja przed Informacjami (ikona globusa),
  (od 0.10.7 bez opisu pod tytułem); karta na sesję: `pole`, 440 × 88, zaokrąglenie 10, włoskowaty
  obrys, co 96 px; kropka 6 px w kolorze sesji (22, 23), nazwa Plex Sans Medium 15, pod nią jedno zdanie stanu Plex Sans 13
  `tekst2`; dolny rząd: ciche „Zmień nazwę” i „Wyczyść dane…” (Plex Sans 13), po prawej przełącznik segmentowy 184 × 28
  „Pamięta | Zapomina”. Zmiana nazwy: pole 210 × 30 z ramką w kolorze akcentu w miejscu nazwy, w dolnym rzędzie „Zapisz”
  (akcent) i „Anuluj”. „Wyczyść dane…” pyta w okienku przybornika (to od przeciągania plików): pogrubione „Wyczyścić dane
  sesji <nazwa>?”, zdanie wyjaśnienia, kreska, „Wyczyść dane” (pogrubione), „Anuluj” — bez czerwieni. Uwagi (bez K1-DANE,
  bez wirtualizacji) — tylko gdy dotyczą, każda jedna linia nad listą: ikona info 16 px `tekst3` i Plex Sans 13 `tekst2`;
  bez K1-DANE przełącznik wyciszony (`pole` 130/255 na nim) i bez „Wyczyść dane…”. Wynik czyszczenia pod listą
  (Plex Sans Medium 13, `tekst2`). Okno Ustawień 680 × 480. Odrzucony szkic B „lista, wybrana sesja się rozwija”.
- **Okienko sesji (0.10.1 krok 4, decyzja właściciela D4 z 2026-11-17: szkic B „okienko na środku ekranu”):** kliknięcie
  „Przeglądarki” (menu Start, „Otwórz” w jej menu; w przyszłości też pulpit) pokazuje panel (jak menu: tło motywu
  z przezroczystością panelu, zaokrąglenie 16, cień) na środku ekranu, w 1/3 wysokości: ikona globusa 20 px `tekst2`
  i „Którą sesję otworzyć?” (Plex Sans Medium 15); kafelki 120 × 104 co 132 px (`pole`, zaokrąglenie 10, włoskowaty
  obrys; pod kursorem tło `najechanie` i obrys 1,5 px w kolorze sesji): kropka 11 px w kolorze sesji, nazwa (Medium 15),
  „pamięta” / „zapomina” / „otwarta” (Plex Sans 13 `tekst2`); kreska i „Anuluj” (Plex Sans 15 `tekst2`) po prawej na dole.
  Właściciel najpierw wybrał A („pigułki sesji w wierszu menu Start”), potem B — bo przeglądarkę będzie się otwierać też
  z innych miejsc. Odrzucone: A, C „strona sesji w menu”. Wariant „rozwija pod sobą wiersze” nie mieścił się na ekranie
  768 px.
- **Mało pamięci (0.10.1 krok 3, decyzja właściciela D3 z 2026-11-17: okienko A „na środku, z sesjami”):** panel 380 px
  (jak okienko sesji) na środku ekranu, w 1/3 wysokości: „Mało pamięci” (Plex Sans Medium 15), dwie linie Plex Sans 13
  `tekst2` „Komputerowi kończy się pamięć. Zamknij kartę albo / całą sesję, której nie potrzebujesz.”; wiersz co 44 px na
  sesję: kropka 5 px w kolorze sesji, nazwa (Medium 15), pamięć (Plex Sans 13 `tekst2`, x 150), „w oknie” (`tekst3`, x 214)
  przy sesji z fokusem, po prawej przycisk obrysowany „Zamknij” 92 × 28; kreska i ciche „Później” na dole. Odrzucone:
  okienko B (karteczka pod górnym paskiem z „Pokaż sesje”).
- **Zasoby → Sesje przeglądarki (0.10.1 krok 3, D3: szkic B „paski sesji”):** część nad „Usługi i aplikacje”: tytuł
  „Sesje przeglądarki” (Medium 15), wiersz co 46 px — kropka 4 px w kolorze sesji, nazwa (Medium 13), po prawej „1,1 GB
  z 2,8 GB” (13, `tekst2`), pod nimi tor 10 px (zaokrąglenie 5, `tekst` 22/255) z wypełnieniem w kolorze sesji; pod
  wierszami do 0.10.7 krok 1 zdanie „Nieużywaną pamięć sesja oddaje K1 sama…” (usunięte, Z2). Odrzucone: A (wiersze listy usług
  z drugą linijką „używa … · może dostać …”).
- **Menu sesji (0.10.0 krok 5, D2; zostaje obok okienka sesji):** prawy przycisk na „Przeglądarce” w menu Start — „Otwórz”
  (pogrubione; od 0.10.1 otwiera okienko sesji), kreska, napis „Sesje” i wiersz na sesję (jej nazwa), potem jak u aplikacji
  („Dodaj do pulpitu”). Okienka i menu paska: „Przeglądarka · <sesja>”.
- **Sesja, która pamięta / zapomina (krok 5):** pasek w pełnym kolorze sesji = pamięta; jasny pasek i „· zapomina po
  zamknięciu” = zapomina (według tego, jak strefa ruszyła). Ustawienia → Miejsce: część „Strefy” w szałwii `#5F8A6A`.

- **Rozmiar okna strefy (0.10.5 krok 4, decyzja właściciela D8 z 2026-11-18: szkice z rekomendacji):** na pasku tytułu
  trzy przyciski: minimalizuj, **maksymalizuj** (kwadrat 11 px, linia jak inne ikony; okno zmaksymalizowane — „przywróć”,
  dwa nachodzące kwadraty), zamknij. Kursor nad chwytem brzegu albo rogu — podwójna strzałka w stylu kursora K1 (kremowa,
  ciemny obrys, cień): ↔, ↕, ↖↘, ↗↙. W trakcie ciągnięcia — zarys nowego rozmiaru: obwódka 3 px w kolorze sesji i cienka
  biała w środku, w prawym dolnym rogu plakietka „W × H” (ciemna, biały tekst); strona dostaje rozmiar po puszczeniu.
  Najmniejszy obraz 640 × 480. Zmaksymalizowane — od dolnej krawędzi górnego paska do górnej krawędzi dolnego, bez
  bocznej obwódki i zaokrągleń, pasek tytułu tuż pod górnym paskiem. Rozmiar i maksymalizacja zapamiętane dla każdej sesji.
  Od 0.11.0 krok 1 (prośba właściciela z 2026-11-20: „nie domyka krawędzi i zostawia ciut za dużo miejsca na dole”):
  zmaksymalizowane co do piksela od lewej do prawej krawędzi (1366 na X230 i IdeaPadzie, nie 1360) i do **widocznej** górnej
  krawędzi dolnego paska (bez 16 px marginesu cienia jego powierzchni).
- **Pełny ekran przeglądarki (0.11.0 krok 1, decyzja właściciela D1 z 2026-11-21: szkic A, szkice A/B w obu motywach):** cały
  ekran, bez górnego i dolnego paska i bez paska tytułu K1. Przez 4 s u góry na środku **pigułka** K1: tło okna (alfa 245),
  obwódka 2 px i kropka 10 px w kolorze sesji, tekst „Przeglądarka · Ogólna · pełny ekran: Esc, aby wyjść” (IBM Plex Sans 15;
  w szkicu była półpauza — zasada Z3: dwukropek). Kursor przy górnej krawędzi wysuwa **pasek K1** 40 px jak pasek tytułu okna
  strefy: tło okna (od 0.17.0 bez linii w kolorze sesji na dole), kropka i „<tytuł> · <sesja>”, po prawej przycisk „Zakończ pełny
  ekran” (zaokrąglony 8 px, tło „najechanie”, przy kursorze „zaznaczenie”); chowa się, gdy kursor zjedzie niżej niż 64 px.

## Sieć (0.9.0 krok 7, decyzja właściciela D1: ikona C, sekcja B)
Trzy szkice ikony (A — monitor z kablem, B — trzy połączone węzły, C — wtyczka sieciowa) i trzy układy sekcji (A — jak
Bateria, B — kafelki kart, C — stan na karcie); wybrane **ikona C** i **sekcja B** (2026-11-13).
- **Ikona na górnym pasku:** wtyczka RJ45 (`K1_IK_SIEC`: obudowa 14×11 z zaokrągleniem 2, cztery styki, zatrzask,
  kabel w dół; `K1_IK_SIEC_BEZ_KABLA` — bez kabla), 16 px, 10 px na lewo od baterii (bez baterii — od dźwięku).
  Połączono: krem. Łączę: krem 110/255 i kropka 1,8 px w `#e9a88b` (terakota jasna) w ciemnej obwódce, prawy dolny róg.
  Kabel odłączony: wtyczka bez kabla 110/255 i krzyżyk 4 × 4 px w ciemnym kółku. Brak karty: 70/255 i ukośna kreska.
- **Ustawienia → Sieć:** w bocznej liście przed „Informacje”, ikona wtyczki. Kafelek na kartę: `pole`, 64 px wysokości,
  zaokrąglenie 10, włoskowaty obrys, co 76 px; ikona 24 px (wtyczka albo Wi-Fi — trzy łuki nad kropką), nazwa Plex Sans
  Medium 15, opis Plex Sans 13 `tekst2`; plakietka po prawej: zaokrąglenie 12, tło `najechanie`, kropka 4 px — szałwia
  `#8a9a7b` (połączono), akcent (łączę, brak sterownika), `tekst3` (pozostałe). Najwyżej 3 kafelki (2, gdy są szczegóły),
  reszta „…i jeszcze n”. Pod kafelkami „Szczegóły karty przewodowej” (Plex Sans Medium 13) i wiersze co 22 px: etykieta
  `tekst2`, wartość `tekst` od 140 px. (Do 0.10.0 krok 1 na dole `tekst3`: „Aplikacje nie mają jeszcze dostępu do
  internetu.” — od kroku 2 przeglądarka ma internet, napis zniknął.)

## Wi-Fi (0.9.1 krok 1, decyzja właściciela D1: ikona B, sekcja A)
Szkice narysowane częściami K1 na hoście (2026-11-14), wszystkie widoki naraz (także kroku 2): ikona A „Łuki”, B „Wachlarz”,
C „Słupki”; sekcja A „Zakładki, wiersz się rozwija”, B „Lista i okienko hasła”, C „Kafelek karty i widok sieci”. Wybrane
**ikona B** i **sekcja A**.
- **Ikona na górnym pasku** (bez kabla, z kartą Wi-Fi; kabel ma pierwszeństwo — wtyczka): pełny wachlarz 90° (16 px,
  promień 12, wierzchołek u dołu) — `k1_wachlarz.c`. Nie połączono: wachlarz krem 90/255 i krzyżyk 4 × 4 px w ciemnym
  kółku w prawym dolnym rogu (jak „kabel odłączony”). Wyłączone: krem 46/255, ukośna kreska. W kroku 2: łączę — przygaszony
  z kropką w terakocie; połączono — wypełniona część według kresek 1–4 (promień 0,1 + 0,225·kreski), reszta przygaszona.
- **Ustawienia → Sieć:** pod tytułem „Sieć” (od 0.10.7 tam, gdzie inne sekcje mają przyciski) zakładki „Wi-Fi | Karty sieciowe” (`k1_segment`, 260 × 32);
  zakładka Wi-Fi jest pierwsza, gdy komputer ma kartę Wi-Fi (także nieobsługiwaną). Na prawo od zakładek „Wi-Fi”
  (`tekst2`, 13 px) i przełącznik (36 × 20; nieaktywny, gdy radio wyłączone przełącznikiem w obudowie). Lista w karcie
  (`pole`, zaokrąglenie 10, włoskowaty obrys): wiersz 40 px, wachlarz 18 px (`tekst2`, tło 60/255), nazwa Plex Sans 15,
  kłódka 14 px (`tekst3`) przy sieci z hasłem, po prawej uwaga `tekst3` 13 px („niezabezpieczona”, „logowanie loginem”,
  „stare zabezpieczenie”); kreska między wierszami od 42 px; najwyżej 6 wierszy, reszta „…i jeszcze n”. Bez listy: dwie
  linijki (Plex Sans 15 i 13): „Szukam sieci…”, „Nie znaleziono sieci w pobliżu.”, „Wi-Fi wyłączone.”, „Wi-Fi wyłączone
  przełącznikiem w komputerze.”, „Nie znaleziono karty Wi-Fi.”, „<karta> — K1 nie potrafi jej jeszcze uruchomić.”
  W kroku 2 kliknięcie sieci rozwija jej wiersz (tło `zaznaczenie`): „Hasło sieci”, pole 230 px, „Połącz” (przycisk
  główny), pod spodem „Hasło wpisujesz raz. K1 je zapamięta.” albo „Złe hasło. Spróbuj jeszcze raz.” (`akcent_tekst`);
  połączona sieć — plakietka „Połączono” z kropką w szałwii.
  **Wykonanie w kroku 2 (0.9.1):** rozwinięty wiersz 96 px na tle `zaznaczenie`; pole hasła 230 × 36 (tło `tlo`, obrys
  akcentem, gdy aktywne albo po złym haśle), kropki zamiast znaków; „Połącz” (`k1_przycisk`, główny, 104 px; nieaktywny,
  dopóki hasło ma < 8 znaków) na prawo od pola; pod nimi jedna linijka 13 px: „Hasło wpisujesz raz — K1 je zapamięta.”,
  „Złe hasło. Spróbuj jeszcze raz.” (pogrubiona, `akcent_tekst`), „Nie udało się połączyć. Spróbuj jeszcze raz.”. Sieć
  otwarta: sam „Połącz” i „Sieć niezabezpieczona — inni w pobliżu mogą widzieć, co przesyłasz.”; zapamiętana: „Połącz”
  i „Zapomnij tę sieć” (zwykły, 160 px); połączona: „Zapomnij tę sieć”. Przy wierszu po prawej: „Połączono” (pogrubiony
  `tekst2` z kropką w szałwii `#8A9A7B`), „Łączę…” albo „zapamiętana” (`tekst3`). Z otwartym wierszem widać 4 wiersze
  listy. Ikona: łączę — przygaszony wachlarz z kropką w terakocie (jak „łączę” wtyczki); połączono — wypełnienie 70/255 tła
  i kreski krem.
- Zakładka „Karty sieciowe”: kafelki z 0.9.0 bez zmian; kafelek karty Wi-Fi, której K1 używa: „Wi-Fi · radio włączone”,
  plakietka „Włączone” (kropka w akcencie) albo „Wyłączone”.

## Aktualizacje (0.10.5 krok 1, decyzje właściciela D1, D2, D3 z 2026-11-17)
Szkice narysowane częściami K1 na hoście (2026-11-17), wszystkie widoki naraz — także kroku 2 (sprawdzanie, pobieranie,
gotowa wersja z opisem D13, brak sieci, pendrive przy nowszej wersji w sieci): układ sekcji A „Kafel wersji”, B „Wiersze”,
C „Dwa miejsca”; ikona A (dwie strzałki), B (strzałka w górę w kółku), C (dwa miejsca dysku); znak czekającej wersji A
(kropka przy Start), B (ikona na górnym pasku), C (bez znaku). Właściciel wybrał **wszystkie rekomendacje: układ A, ikona B,
znak A**, okno 720 × 520 (D2) i Instalator tylko do instalacji (D3).
- **Ustawienia → Aktualizacje:** w bocznej liście przed „Informacje”, ikona strzałki w kółku (`K1_IK_AKTUALIZACJE`) — **w dół** (uwaga właściciela 2026-11-17: w górę „dziwnie wygląda”; tak samo w kafelku, okienkach i przy wersjach pobieranych w kroku 2).
  Pod tytułem kafel wersji: `pole`, zaokrąglenie 10, obrys `tekst` 24, wysokość 72; po lewej kwadrat 40 × 40 w kolorze akcentu
  z ikoną (`na_akcencie`); obok **sam numer wersji** („0.10.5”, Plex Sans Medium 15 — uwaga właściciela 2026-11-17: bez
  „Kons K1”), pod nim mała linia „Zweryfikowano · działa z miejsca A na dysku” (uwaga właściciela 2026-11-17: „Zweryfikowano”
  zamiast „podpisana kluczem K1”; bez podpisu „wersja deweloperska”). Pod kafelkiem jedno zdanie (Medium 15; nieudana próba —
  `akcent_tekst`), jedna–dwie małe linie (`tekst2`) i najwyżej jeden przycisk: główny (terakota) dla „Zaktualizuj K1 na
  dysku do X” i „Uruchom ponownie”, zwykły dla „Rozumiem” i „Sprawdź jeszcze raz”. Postęp: pasek 8 px jak w Instalatorze.
  Krok 2 doda pod spodem „Sprawdzaj sam” z przełącznikiem.
- **Okno Ustawień 720 × 520** (D2; wcześniej 680 × 480): dwanaście sekcji w bocznej liście (od y = 52 co 36 px).
- **Okienko „Nowa wersja K1 nie uruchomiła się”** (pulpit, S5): jak okienko „Jest nowa wersja” ze szkicu (krok 2) —
  440 × 196 na panelu menu kontekstowego, ikona aktualizacji w `akcent_tekst`, tytuł Medium 15, zdanie, dwie małe linie,
  kreska, „Pokaż w Ustawieniach” (cichy) i „Rozumiem” (główny).
- **Instalator:** przy dysku z K1 karta `pole` 92 px — ikona aktualizacji, „Aktualizacja jest teraz w Ustawieniach.”, mała
  linia i link „Otwórz Ustawienia → Aktualizacje” (Medium 13, `akcent_tekst`); „Zainstaluj od nowa” zwykłym przyciskiem.
- Na krok 2 (już wybrane): okienko „Jest nowa wersja K1” na środku ekranu (opis wersji: D13), „Później” (cichy) i
  „Zainstaluj” (główny); kropka w kolorze akcentu przy przycisku Start, dopóki wersja czeka, i wiersz w menu Start.

## Okienko pobranego pliku (0.11.0 krok 2, decyzje właściciela D2 „A”, D3 „A” z 2026-11-21)
- Na środku ekranu, w stylu okienka „Jest nowa wersja K1” (panel 440 × 212, cień, obrys): kropka w kolorze sesji i
  „Przeglądarka · Ogólna pobrała plik” (pogrubione), nazwa pliku, rozmiar (mała, drugi kolor tekstu), „Zapisać go
  w Plikach → Pobrane?”, linia, przyciski „Zostaw w przeglądarce” (cichy) i „Zapisz w Pobranych” (główny, terakota).
  Plik za duży (> 4 GB): „Jest za duży dla Plików (najwyżej 4 GB).” / „Plik zostaje w przeglądarce.”, tylko „OK”.
  Nie zapisano: „… · nie zapisano pliku”, powód („Za mało miejsca na dysku.”, „Zapis się nie udał.”), „OK”.
- D3 „A”: w Plikach pochodzenie tylko w szczegółach pliku („z przeglądarki · Ogólna”), bez znaku na ikonie.
- Krok 3 (D4 „A”): to samo okienko dla zmienionej wersji — „<sesja> zmieniła plik”, nazwa oryginału, „Zapisać zmiany
  w oryginale?”, „„Zapisz”: poprzednia wersja trafi do Kosza.”, trzy przyciski: „Zapisz” (główny), „Zapisz jako nowy plik”,
  „Nie” (ciche). Menu pliku: „Wyślij do” ze strzałką podmenu (sesje „Przeglądarka · Ogólna”…), w „Otwórz za pomocą” sesje
  pod kreską po aplikacjach K1.

## Ustawienia → Ekran (0.10.7 krok 2)
Rozdzielczości jako przyciski 152 × 36 **w rzędach po 3, od największej** (odstęp 12 i 8): wybrana — wypełnienie
akcentem, pozostałe — `pole` z obrysem; zalecana (preferowana przez monitor/kartę) ma w przycisku mały dopisek
„zalecana” (Plex Sans 13, `tekst2`). Na dole „Wybór obowiązuje do wyłączenia komputera.”. Przy jednym trybie (obraz
z firmware) — wyjaśnienie i wskazówka dla VirtualBoxa.

## Ustawienia: sekcje w środku (0.10.7 krok 2, decyzja właściciela D3 z 2026-11-18)
- **Lista sekcji:** bez zmian (Z1), ale komputer bez baterii nie ma „Baterii” (prośba właściciela 2026-11-18: wiersz
  znika, gdy nadzorca powie „brak baterii”, wraca z baterią). Ikona Sieci: łuki Wi-Fi z kropką (`K1_IK_WIFI`; wtyczka
  RJ45 `K1_IK_SIEC` zostaje tam, gdzie chodzi o kabel: górny pasek, kafelek karty przewodowej).
- **Aplikacje:** wiersz 44 px na typ pliku, pod nim włoskowata linia (`tekst` 20/255); z lewej typ (Plex Sans 15),
  z prawej aplikacja (`tekst2`) albo „brak aplikacji” (`tekst3`). Typ z wyborem: nazwa, pod nią segment (wiersz 92 px).
- **Informacje — wizytówka:** znak „Warstwy” 72 px, pod nim „Kons K1” (Plex Serif 24) i „Wersja …” (`tekst2`); niżej
  Ekran, Jądro, Dane: etykiety w kolumnie 96 px (`tekst2`), wartości za nią (`tekst`). Jądro z `jadro/wersja.env`.
  Od 0.13.0 krok 4 (ADR 0059, D4: A) pod nimi przycisk „Zapisz raport na pendrive” (zwykły, 36 px, 8 px pod ostatnim
  wierszem; w trakcie zapisu wyszarzony), 24 px pod nim jedno zdanie `K1_CZ_MALA`: co jest w raporcie (`tekst2`) albo
  co raport zrobił — te same zdania co ekran ratunkowy (`k1_raport_opis`); brak pendrive'a i błąd — `akcent_tekst`.
- **Hasło:** od 0.13.0 krok 6 (ADR 0061) karta stanu (`pole`, obrys `tekst` 24, zaokrąglenie 10): kłódka, „Hasło przy
  włączaniu: włączone / wyłączone” (`K1_CZ_TEKST_MOCNA`), pod nim co to znaczy i „Zapomniane hasło…” (`tekst2`); 24 px pod
  kartą „Hasło ustawisz, zmienisz albo wyłączysz na ekranie zabezpieczeń:” i w następnej linii „naciśnij Ctrl+Alt+Del
  i wybierz „Hasło”.” (`akcent_tekst`, mocna); na dole małym `tekst2`: „Okno, także to, nigdy nie prosi o hasło K1…”.
- **Ekran zabezpieczeń** (0.13.0 krok 6, D8: A): cały ekran przyciemniony (ćwierć obrazu na `#1C1714`), na środku
  panel 480 × 560 bez tła — zawsze wygląd ciemny: znak K1 40 px, tytuł „Ekran zabezpieczeń” (`K1_CZ_TYTUL`), dwie linie
  `K1_CZ_MALA` (krem 200), wiersze 360 × 52 co 64 (krem 20/255, obrys krem 40, wybrany: obrys terakota 2 px): nazwa
  z lewej, opis małym z prawej („ustaw, zmień, wyłącz”); na dole „Esc: wróć do pulpitu”. „Hasło”: pola 40 px co 64
  (kropki), „Wróć” (cichy) i „Zapisz” (główny), komunikat pod nimi (błąd — terakota jasna). Wzorce `ekran-zabezpieczen`,
  `ekran-zabezpieczen-haslo` (jeden przebieg — wygląd ten sam w obu motywach).
- **Aktualizacje:** ikona w kafelku bez terakotowego kwadratu — `tekst` na polu `zaznaczenie` 40 × 40 (zaokrąglenie 10;
  plan mówił `najechanie`, ale w ciemnym motywie nie odróżnia się od `pole`).
- **Przeglądarka:** „Zmień nazwę”, „Wyczyść dane…” — odmiana przycisku `K1_PRZ_NA_KARCIE` (przycisk na karcie:
  lekkie tło `tekst` 12/255, pod wskaźnikiem 26/255, bez obrysu).

## Znak „mikrofon włączony” (0.13.5 krok 1, ADR 0065; decyzje właściciela D2: A, D3: A z 2026-11-28)
Szkice A/B/C (osobna pigułka, terakotowy mikrofon w pigułce, mikrofon z kropką) — wybrany **A**: póki cokolwiek słucha
mikrofonu, na górnym pasku po lewej od pigułki sieci, baterii i dźwięku (8 px odstępu) stoi osobna pigułka 32 × 24
w terakocie (`K1_TERAKOTA`) z kremowym mikrofonem 16 px (`K1_IK_MIKROFON`: główka, uchwyt, nóżka); wyciszony — pigułka
kremowa półprzezroczysta (jak najechanie), mikrofon przekreślony (`K1_IK_MIKROFON_WYCISZONY`). Nikt nie słucha — znaku nie
ma (pasek jak dotąd). Krok 2: ten sam znak na pasku okna sesji, obok głośnika. Ustawienia → Dźwięk → Głośność: pod
„Odtwórz próbę” kreska i część „Mikrofon” (źródło, okrągły przycisk z mikrofonem, suwak poziomu, „Powiedz coś” i pasek
poziomu 264 × 6 w kolorze akcentu).

## Sklep (0.14.0 krok 2a, ADR 0066 pkt 5; decyzje właściciela D1: A, D2: B, D3: A z 2026-11-29)
Szkice z hosta (Plex i kolory K1, oba motywy): A „Lista” (karta aplikacji ze wszystkim) i B „Kafelki” (kafelki z lewej,
szczegóły z prawej) oraz okienko „Usuń”. Właściciel wybrał **B**, zainstalowana aplikacja **w menu Start i na dolnym
pasku** („da się ją odpiąć — jak każdą”), usuwanie z **pytaniem o dane, domyślnie „zostaw”**.
- **Okno** 720 × 520, tytuł „Sklep”, ikona `K1_IK_SKLEP` (torba z uchwytem). Z lewej „Sklep” (Plex Serif 24, linia 76),
  kafelki 108 × 116 w dwóch kolumnach co 116 px od (28, 96): zaokrąglenie 10, tło `pole` (wybrany — `zaznaczenie`, pod
  kursorem — `najechanie`), obwódka `linia`; ikona aplikacji 48 px — koło w jej kolorze z białym znakiem 75 % (od 2026-12-03, jak
  w menu Start i na pasku; `k1_ikona_w_kole`), nazwa Medium 13 i stan Sans 13 (`tekst3`) wyśrodkowane. Pod kafelkami u dołu — stan katalogu (Sans 13,
  `tekst3`). Kreska `linia` 1 px na x = 268.
- **Szczegóły** (od 0.14.4 — szkic A „dwa panele”, wybór właściciela 2026-12-03 po zgłoszeniu „nieintuicyjne”, ADR 0073)
  od x = 292 do 28 px od prawej: ikona 64 px, nazwa Plex Serif 24 (linia 92), wiersz aplikacji z menu Start Sans 13
  `tekst3` (linia 116). **Przycisk zawsze w tym samym miejscu**: 140 × 36 od (292, 148) — „Zainstaluj” (akcent;
  wyszarzony, gdy obraz czeka albo potrzebny nowszy K1), „Otwórz” (akcent) i obok „Usuń” (zwykły, 96 px), w czasie
  pobierania pasek 140 × 8 w akcencie z „Pobieram… N %” (Medium 13 `tekst2`) obok, „Usuwam…”. Pod nim jeden wiersz Sans 13
  `tekst3`, zawijany: ile się pobierze („Teraz N MB, przy pierwszym otwarciu ok. M MB” — M z wiersza strefy), dlaczego
  czekać („Gotowa za N min…”, „Potrzebna nowsza wersja K1…”), gdzie jest („Zainstalowana. Jest też w menu Start i na
  pasku.”); co poszło źle — w tym miejscu, w kolorze `akcent_tekst`. Kreska `linia`, potem **cały opis** (Sans 13
  `tekst2`, zawijany co 20 px, nigdy ucięty) i w dwóch kolumnach (nagłówek Medium 13, tekst Sans 13 `tekst2`, zawijany):
  „Ma dostęp do” (słowa z `K1_ZGODY` po przecinku, bez zgód: „niczego poza swoim oknem”), „Nie ma dostępu do”, „Po
  zamknięciu”, „Pamięć na start”. Pod nazwą na kafelku — stan jednym słowem („Do pobrania”, „Za N min”, „Czeka na K1”,
  „Pobieram N %”, „Zainstalowana” w `akcent_tekst`, „Usuwam…”), nie rozmiar.
- **„Usunąć aplikację …?”**: okno przyciemnione (czarny 25 %), panel 340 × 204 (`pole`, zaokrąglenie 12, cień), tytuł
  Medium 15, dwa wiersze Sans 13, pole 16 px „Usuń też dane aplikacji” (zaznaczone: wypełnione akcentem z ✓) z dopiskiem
  „(logowanie i ustawienia)”, „Anuluj” i „Usuń” (akcent) 88 × 32 w prawym dolnym rogu.
- **Ustawienia → Miejsce**: część „Aplikacje” (obrazy aplikacji ze Sklepu) w kolorze `#6a8d8a` (szary turkus).
- Bez żadnej aplikacji w Sklepie (brak katalogu): po prawej tytuł „Aplikacje do zainstalowania” (Serif 22; do 0.14
  „Aplikacje w osobnych maszynach”), pod nim „Aplikacje pojawią się tutaj, gdy K1 sprawdzi Sklep (potrzebny internet).”
  (dwa wiersze) i wiersz „Każda aplikacja ma dostęp tylko do tego, co pokazuje Sklep.” (Sans 13; do 0.14 dwa wiersze
  o osobnych maszynach);
  kafelek „Wkrótce” z kroku 2a usunięty w kroku 3.

## Discord (0.14.0 krok 3, ADR 0070)
- **Ikona (D4 — decyzja właściciela 2026-12-02: „dostarczamy po prostu ich aplikację, więc ich logo”):** logo Discorda,
  `K1_IK_DISCORD`. Od 2026-12-03 (zgłoszenie „wciąż nie ma swej prawdziwej ikony”) kształt 1:1 z oficjalnego logo: trzy
  wielokąty (obrys i oczy, 70 + 32 + 32 punkty na siatce 24 × 24) wypełniane regułą parzystości. **Każda aplikacja ze
  Sklepu jest kolorowa wszędzie** (szkic A, wybór właściciela 2026-12-03): biały znak 75 % na kole w kolorze strefy
  (`k1_ikona_w_kole`; znak 0,115 średnicy od góry — optycznie na środku) — w Sklepie, menu Start, na pasku, na pulpicie,
  w przełączniku okien i w Ustawieniach → Aplikacje (koło 22 px zamiast kropki). Gdzie ikona K1 ma N px, koło ma 7/6 N
  na tym samym środku (`ikona_pozycji` w gui). Ramka okna strefy bez zmian. Szkice A–C z 2026-12-02 (liniowe: pad, dymek,
  słuchawki) i szkic B z 2026-12-03 (znak w kolorze tekstu w menu i na pasku) odrzucone.
- **Kolor strefy:** #5865F2 (niebieski Discorda) — kropka na ramce, kafelek w Sklepie.
- **Bez własnego paska Discorda (0.15.0, decyzja właściciela B z 2026-12-04):** przyciski okna (minimalizuj, maksymalizuj,
  zamknij) są tylko na ramce K1 — pasek, który Discord rysuje u góry swojej strony (tytuł, skrzynka, pomoc, trzy przyciski),
  K1 chowa nad górną krawędzią okna (32 px); skrzynka i pomoc Discorda znikają razem z nim. W pełnym ekranie okno całe.
- **Ekran startu strefy** przy pobieraniu paczki producenta: „Pobieram: Discord… N %” (Sans 13, `tekst`), pod nim pasek
  160 × 4 z pobraną częścią w kolorze strefy (zamiast przesuwającego się odcinka); pierwszy start bez sieci: „Discord
  potrzebuje internetu przy pierwszym uruchomieniu”, sam pusty pasek.
- **Ustawienia → Aplikacje, karta aplikacji (0.14.0 krok 4, ADR 0071):** karta 128 px wysokości (co 134 px; było 108 / 114):
  opis w dwóch wierszach Sans 13 `tekst2` — „Zajmuje ok. N MB.” (linia 50) i „Ma dostęp do: …” (linia 72; z czterema zgodami
  Discorda nie mieścił się w jednym wierszu); „Mikrofon” z przełącznikiem pod „Szybka grafika i filmy” (y + 40, jak na
  kartach sesji przeglądarki) — tylko aplikacja ze zgodą na mikrofon; przyciski i „Pamięta | Zapomina” na y + 94.

## Motywy okien

| Rola | Jasny (domyślny) | Ciemny |
|---|---|---|
| tło okna | `#FAF9F6` | `#262523` |
| pole / karta | `#FFFFFF` | `#302F2C` |
| linia (włoskowata) | tekst 9–10% | tekst 9–10% |
| najechanie / zaznaczenie | `#F0EEE9` / `#EBE8E1` | `#32312E` / `#3A3834` |
| tekst: główny / drugorzędny / wyciszony | `#1F1E1C` / `#5E5C57` / `#8D8A84` | `#EEEBE5` / `#ABA79F` / `#7D7A73` |
| akcent (wypełnienie) / tekst na nim | `#BC5A37` / biały (kontrast 4,5:1) | `#D97757` / `#1F1E1C` |

## Typografia
IBM Plex Sans (13, 13 Medium, 15, 15 Medium) i IBM Plex Serif (24 — nagłówki; Light 64 — cyfry
zegara). Hierarchia rozmiarem i kolorem, nie grubością. ADR 0009.

## Ikony
Liniowe, jedna grubość (1,6 przy 24 px), kolor roli tekstu, rysowane w kodzie (`k1_ikona`):
zegar, notatki, ustawienia (suwaki), głośnik, zasilanie, restart, zamknij, minimalizuj, kłódka,
informacja, mysz, wygląd (obrazek), zasoby (ramka z pulsem), ekran (monitor).

## Ekran ratunkowy (0.13.0 krok 3, ADR 0058)
Pełny ekran w tle `K1_NOC` (bez tapety — tryb ratunkowy nie czyta ustawień ze skarbca): znak K1 i „Kons K1” w lewym górnym
rogu jak na ekranie hasła; kolumna 460 px na środku: „Tryb ratunkowy” (`K1_CZ_TYTUL`), zdanie o wersji, mniejsze „Twoje dane
są bezpieczne: ten tryb ich nie otwiera.”, cztery przyciski 44 px co 12 px (pierwszy — główny, terakota; reszta
obrysowane), wybrany klawiaturą ma obwódkę terakoty; pod nimi zdanie o raporcie (błąd — terakota); u dołu „Strzałki
wybierają, Enter zatwierdza.”. Zrzut: `build/testy/ratunek-ekran.png` (`test-ratunek.sh`). Szkic do oceny właściciela po
wydaniu (prośba w raporcie kroku). Menu GRUB-a — tekst konsoli firmware, biały na czarnym, bez polskich liter (GRUB z
Ubuntu nie ma czcionki dla trybu graficznego).

## Ekran awarii (0.13.0 krok 4, ADR 0059)
Gdy K1 nie może wystartować (błąd krytyczny w initramfs albo init) albo jądro panikuje: rysuje jądro (`DRM_PANIC`,
„kmsg”) na obrazie, który karta już pokazuje — ciemne tło motywu (`0x262523`), tekst kremowy (`0xeeebe5`), czcionka jądra
8×16 bez polskich liter, wiersze od dołu ekranu, z czasem jądra na początku. K1 zostawia tylko swój opis: ramka z „=”,
„Kons K1 <wersja> nie moze wystartowac (blad krytyczny).”, „Powod (<program>): …”, dwa wiersze „co zrobić” (ponowne
uruchomienie samo, menu po dwóch nieudanych startach, Esc), „Zrob zdjecie tego ekranu”; pod nimi wiersz paniki jądra.
Minuta, potem ponowne uruchomienie. Zrzut: `build/testy/wydanie-awaria.png` (`test-wydanie.sh`). Do oceny właściciela
(raport kroku 4) — układu i czcionki nie zmienimy bez łatki jądra, tekst i kolory tak.

## Ekran „Wyłączanie” (0.10.7 krok 6, decyzja właściciela D7: szkic B „Kropki”, 2026-11-19)
Po „Wyłącz” albo „Uruchom ponownie” od razu, do końca: tło okna motywu (papier / noc) na cały ekran, na środku trzy kropki
(promień 5 px, co 20 px, 36 px nad środkiem) w kolorze akcentu, rozjaśniane po kolei (od 25 % do 100 % akcentu, obieg
1,5 s), pod nimi „Wyłączanie” albo „Ponowne uruchamianie” (Plex Serif 24, kolor tekstu, linia bazowa 40 px pod środkiem).
Bez kursora, bez innych zdań (Z2), bez paska postępu (czasu i tak nie znamy). Zablokowanie („Zablokuj”) go nie pokazuje. Szkice A
„Znak” i C „Przygaszenie” odrzucone. Rysuje ekran (`k1_wylaczanie`), wzorce `wylaczanie-jasny`, `wylaczanie-ciemny`.

## Kursor
Klasyczna strzałka: kremowe wypełnienie, ciemny obrys, lekki cień; przy wciśniętym przycisku —
wypełnienie w kolorze akcentu. Od 0.10.5 krok 4 nad chwytami ramki okna strefy — podwójna strzałka tego samego stylu
(↔, ↕, ↖↘, ↗↙).
Od 0.10.11 krok 2 (ADR 0051, decyzja D4 właściciela: A): gdy okno strefy jest na warstwie karty, kursor rysuje płaszczyzna
kursora karty — ten sam obraz kursora (strzałka, wciśnięta, podwójne strzałki), w tym samym miejscu; nie ma być widać
różnicy poza płynnością. Okno częściowo zasłonięte — K1 sam wraca do składania obrazu.

## Instalator z mapą dysku (0.14.8 krok 1, decyzja właściciela D2 „B” z 2026-12-03)
- Okno **640 × 520** (wcześniej 460 wysokości). Nagłówek: „Zainstaluj Kons K1”, pod nim w dwóch liniach „Wybierz dysk. Na
  dysku z innym systemem K1 może zająć samo wolne miejsce, / a tamten system zostanie nietknięty (najmniej 16 GB wolnego
  miejsca).” (Sans 13, tekst drugi; od 0.14.8 krok 2 — wcześniej „K1 zajmie cały dysk…” i „Instalacja obok Windowsa
  przyjdzie w następnej wersji.”).
- **Karta dysku** (szkic B, jak Ustawienia → Miejsce): ikona dysku, „Dysk NVMe · 512 GB” (Medium 15; od 999,5 GB — TB);
  pod nim **cienki pasek 10 px** na szerokość karty bez ikony: każda partycja tam, gdzie leży na dysku (najmniej 3 px),
  2 px przerwy, zaokrąglone końce; wolne miejsce — tor z kreskowaną górą i dołem (`tekst2`, krycie 120). Pod paskiem
  **legenda w dwóch kolumnach** (co 250 px, wiersz 22 px): kwadrat 10 px (zaokrąglenie 3) w kolorze grupy, „Windows 472 GB
  · BitLocker” (Sans 13, `tekst2`). Grupy i kolory — jedna tabela (`mapa_dysku.c`): Windows `#6F8FB3`, Odzyskiwanie
  Windows `#A9B8C8`, partycja z danymi `#C9A27E`, Linux `#8A9A7B`, macOS `#A67F8E`, nieznana `#9C9790`, Kons K1 — akcent,
  partycje startowe (EFI, zastrzeżona Microsoft) — `tekst3`, wolne miejsce — sam obrys. Rozmiary dziesiętne jak opis dysku
  („786 MB”, „3,4 GB”, „472 GB”). Dysk z K1 — linia „Jest na nim Kons K1 …” nad paskiem; dysk bez paska (pusty, MBR,
  tablica uszkodzona, brak mapy) — jedna linia, karta 60 px jak dawniej.
- **„Na pewno?”** (co zniknie): „Dysk NVMe · 512 GB. Zniknie wszystko, co na nim jest:”, pasek na całą szerokość, lista grup
  bez wolnego miejsca: kwadrat 12 px, „Windows (472 GB, zaszyfrowany BitLockerem)” (Medium 15), pod nim mała linia, co
  w niej jest; ostrzeżenie w `akcent_tekst`; pole „Wpisz USUŃ”. **„Anuluj” jest głównym przyciskiem**, „Usuń wszystko
  i zainstaluj” — zwykłym, z lewej, aktywny po wpisaniu „USUŃ”; Enter go nie naciska. Zrzuty wzorcowe: `instalator-lista-*`,
  `instalator-potwierdz-*` (rysowane na hoście, `podglad_instalatora`).

## Instalator obok innego systemu (0.14.8 krok 2, ADR 0076, decyzje właściciela D1 „A”, D3 „A”)
- **„Gdzie zainstalować K1?”** (po „Zainstaluj” na dysku z innym systemem): tytuł, opis dysku (Sans 13, `tekst2`), pasek mapy
  na całą szerokość, pod nim **opcje jedna pod drugą** — karta 76 px co 84 px, zaokrąglenie 10, obrys 1 px (`tekst`, krycie
  36); kółko wyboru 16 px z lewej (wybrane: obrys i kropka 8 px w kolorze akcentu, tło `zaznaczenie`, obrys akcentu 1,5 px;
  najechanie — `najechanie`), tytuł Medium 15, pod nim opis Sans 13 w jednej albo dwóch liniach (`tekst2`). Opcja
  niedostępna (za mało miejsca) — tytuł `tekst3`, opis w `akcent_tekst`, nie da się jej wybrać. Przyciski: „Dalej” (główny,
  aktywny po wyborze) i „Wróć”. Dysk z K1 obok innego systemu: „Od nowa w miejscu K1”, „Usuń K1 z tego dysku”, „Cały dysk”.
- **„K1 obok innych systemów”**: dwie linie (Sans 15) „K1 zajmie wolne miejsce na dysku (X GB). / Windows i inne partycje
  zostaną nietknięte.”, pasek mapy; przy BitLockerze karta `pole` 92 px: „Najpierw zapisz klucz odzyskiwania
  BitLockera.” (Medium 15, `akcent_tekst`) i trzy małe linie, gdzie go znaleźć; potem **przełącznik** (jak w Ustawieniach)
  „Uruchamiaj K1 domyślnie” (Medium 15, wyłączony) z jedną małą linią, co to znaczy — zmienia się z przełącznikiem.
  Przyciski: „Zainstaluj” (główny — bez wpisywania, nic cudzego nie znika) i „Wróć”.
- **„Usuń K1 z tego dysku”**: ekran „Usunąć K1 z tego dysku?” z wpisaniem USUŃ (jak cały dysk): „Partycje K1 znikną, a ich
  miejsce (X GB) wróci jako wolne.”, „Windows i inne partycje zostają nietknięte.” (`tekst`), „Twoje pliki w K1, hasło
  i sesje przeglądarki znikną.” i „Tego nie da się cofnąć.” (`akcent_tekst`), przycisk „Usuń K1”; „Od nowa w miejscu K1” —
  ten sam ekran z „Na pewno?”; postęp „Usuwam K1”; „Gotowe”: „Kons K1 został usunięty
  z dysku. Jego miejsce jest wolne.” i podpowiedź „Rozszerz wolumin”.
- Zrzuty wzorcowe: `instalator-lista-*` (nowy nagłówek), `instalator-gdzie-*`, `instalator-obok-*`, `instalator-usun-*`
  (rysowane na hoście, `podglad_instalatora`).
