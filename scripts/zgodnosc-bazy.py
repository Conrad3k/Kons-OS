#!/usr/bin/env python3
# Zgodność obrazu bazowego (ADR 0073): to, od czego naprawdę zależy warstwa aplikacji ze Sklepu — wydanie Debiana i lista
# pakietów bazy (same nazwy, bez wersji). Poprawki bezpieczeństwa pakietów (robot, codziennie) i nowe wersje naszych
# programów w bazie jej nie zmieniają; zmienia ją nowy albo usunięty pakiet bazy i nowe wydanie Debiana (DEBIAN niżej,
# razem z gałęziami w scripts/odswiez-strefe.py). Wypisuje skrót SHA-256 (64 znaki szesnastkowe) — K1 ma go w rdzeniu
# (/rdzen/strefy/baza.zgodnosc), katalog Sklepu w polu bazy (k1_sklep.h).
# Używają: scripts/zbuduj-obraz.sh (rdzeń, katalogi testów), scripts/zbuduj-usb.sh (katalog wydania).
import hashlib, os, sys

DEBIAN = "13"  # trixie — change together with GALEZIE in scripts/odswiez-strefe.py
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

nazwy = sorted({w.split()[0] for w in open(os.path.join(REPO, "strefy", "baza.txt"), encoding="utf-8")
                if w.strip() and not w.startswith("#")})
if not nazwy:
    sys.exit("zgodnosc-bazy: pusta tabela strefy/baza.txt")
tekst = f"K1 zgodnosc bazy 1\ndebian {DEBIAN}\n" + "".join(n + "\n" for n in nazwy)
print(hashlib.sha256(tekst.encode()).hexdigest())
