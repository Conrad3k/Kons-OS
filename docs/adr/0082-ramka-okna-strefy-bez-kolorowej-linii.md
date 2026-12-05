# 0082. Ramka okna strefy bez kolorowej linii

- Status: Przyjęty; wdrożony w 0.17.0
- Data: 2026-12-05
- Dotyczy: ADR 0048 (ramka okna strefy: kolor sesji w kropce i linii pod paskiem — tu korekta: bez linii), ADR 0020
  p. 3 i ADR 0042 („Zaufana ramka”); RYZYKA R80; prośba właściciela z 2026-12-05 („usuń ten kolorowy pasek w oknach
  aplikacji trzecich — psuje jednolitość systemu, a kolor i tak jest jako mała kropka obok nazwy aplikacji”)

## Kontekst
Od 0.10.7 (ADR 0048) ekran rysował ramkę okna strefy jak okno K1, a kolor sesji w dwóch miejscach: kropka 10 px przed
nazwą sesji i linia 2 px pod paskiem tytułu, między paskiem a obrazem strefy. Ta sama linia była na pasku K1 przy pełnym
ekranie strefy („Zakończ pełny ekran”). Właściciel: linia psuje jednolitość okien — okno przeglądarki i aplikacji ze
Sklepu ma wyglądać jak każde okno K1; kropka wystarczy.

## Decyzja
1. Ekran (`src/ekran/strefy.c`, `strefa_ramka`) nie rysuje linii pod paskiem tytułu. Pasek tytułu okna strefy ma tło
   okna motywu na całej wysokości `K1_STREFA_TYTUL` (40 px — bez zmian, VMM i gość liczą na nią).
2. Pasek K1 przy pełnym ekranie strefy (`src/ekran/pelny.c`, `rysuj_pasek`) — też bez linii; kropka przed nazwą zostaje.
3. Kolor sesji zostaje w jednym miejscu: kropka przed nazwą sesji (bez fokusu przygaszona, jak dotąd), a także na
   pigułce pełnego ekranu i na ekranie startu („Uruchamiam…”) — tych ADR nie zmienia.
4. Wzorce `ramka-strefy-jasny`, `ramka-strefy-ciemny` — nowe obrazy (zmiana na prośbę właściciela; obrazy „przed / po”
   pokazane właścicielowi przy wydaniu). `test-strefa.sh` sprawdza: tło okna tuż nad obrazem strefy (brak linii) i kropkę
   w kolorze strefy w wierszu paska.

## Dlaczego okno strefy dalej da się odróżnić od okna K1
Zasada ADR 0020 p. 3 zostaje: ramkę rysuje ekran **na zewnątrz** prostokąta strefy i przed nim; strefa nie zasłoni ani
nie podrobi ramki (test negatywny w `test-strefa.sh`). Okno strefy rozpoznaje się po ikonie strefy, kropce w kolorze
sesji przed jej nazwą i — przy szybkiej grafice — znaku karty; żadne okno K1 ich nie ma. Ubywa tylko ozdoby, nie
oznaczenia bezpieczeństwa.

## Skutki
- ADR 0048, ADR 0020 p. 3, ADR 0042 („Zaufana ramka”): dopisek `[korekta: ADR 0082]`.
- RYZYKA R80, słownik („ramka”), `docs/komponenty/strefa.md`, `docs/komponenty/ekran.md`, `docs/WYGLAD.md`.
