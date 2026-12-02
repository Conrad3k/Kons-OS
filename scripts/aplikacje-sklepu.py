#!/usr/bin/env python3
# Aplikacje ze Sklepu, które wydanie K1 buduje (0.14.0 krok 3, ADR 0070): wiersze K1_STREFY (src/wspolne/k1_uslugi.h —
# jedyna lista) z kolumną `zrodlo` = SKLEP, których warstwa ma tabelę pakietów strefy/<obraz>.txt (aplikacja próbna
# obrazu testowego jej nie ma). Wypisuje „<numer strefy> <obraz>” po jednej w wierszu, rosnąco.
# Używają: scripts/zbuduj-strefe.sh (warstwy), scripts/zbuduj-usb.sh (katalog Sklepu), .github/workflows/k1.yml (zasoby).
import os, re

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tekst = open(os.path.join(REPO, "src", "wspolne", "k1_uslugi.h"), encoding="utf-8").read()
blok = tekst[tekst.index("#define K1_STREFY(X)"):]
blok = blok[:blok.index("\n\n")].replace("\\\n", " ")
for nr, obraz, reszta in sorted((int(m[1]), m[2], m[3]) for m in re.finditer(r'X\(\w+, *(\d+), *\d+, *\d+, *"([a-z0-9-]*)",(.*?)\)(?= *X\(|\s*$)', blok)):
    zrodlo = re.findall(r",\s*(WYDANIE|SKLEP)\s*,", reszta)
    if zrodlo and zrodlo[-1] == "SKLEP" and os.path.exists(os.path.join(REPO, "strefy", f"{obraz}.txt")):
        print(nr, obraz)
