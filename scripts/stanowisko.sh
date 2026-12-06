#!/bin/sh
# Stanowisko na hoście (0.10.1 krok 5; tak krok 1 znalazł regułę 28): kompozytor strefy zbudowany na tym komputerze
# z ASan/UBSan i prawdziwy Firefox z obrazu strefy (build/strefa-przegladarka) w chroot — bez maszyny wirtualnej, w kilka
# minut. Wejście kompozytora to kolejka FIFO jako /dev/input/event0 (jak virtio-input z VMM), ekran w pamięci
# (testy/stanowisko/ekran.c). Firefox loguje protokół Wayland (WAYLAND_DEBUG) — widać, co dostaje i co wysyła.
# Użycie: scripts/stanowisko.sh [scenariusz] — domyślnie testy/stanowisko/palce.py (przewijanie dwoma palcami po nowej
# karcie, plan 0.10.1 krok 5); K1_EKRAN=SZERxWYS — inny rozmiar ekranu sesji (0.11.4, np. 1366x640 jak okno sesji
# na laptopie); K1_EKRAN_POTEM=SZERxWYS@S — po S sekundach ekran sesji zmienia rozmiar (jak K1 maksymalizujący okno sesji
# zaraz po starcie jej programu; 2026-12-03, testy/stanowisko/ekran.c; od 0.18.0 lista „SZERxWYS@S,…”, S także w ms
# „@2500ms”; scenariusz rozmiar.py — wiele zmian rozmiaru pod rząd, lista domyślna niżej). Wynik: build/stanowisko/{firefox,kompozytor}.log, zrzuty *.ppm. Wymaga: root (unshare -m,
# chroot), scripts/zbuduj.sh (obraz strefy). Narzędzie do szukania błędów — nie wchodzi do scripts/testy.sh (Firefox
# na hoście zależy od komputera budowy; od 0.10.1 przeglądarkę sprawdza tylko właściciel na sprzęcie — AGENTS.md).
. "$(dirname "$0")/wspolne.sh"
SCEN=${1:-$K1_REPO/testy/stanowisko/palce.py}
WYNIK=$K1_BUDOWA/stanowisko
# 0.14.0 step 3 (T8): K1_ELECTRON=<rozpakowany Electron z wydania na GitHubie> — Electron (silnik Discorda) zamiast
# Firefoksa, na obrazie bazowym z warstwą Discorda (build/strefa-discord); scenariusz testy/stanowisko/electron.py
OBRAZ=$K1_BUDOWA/strefa-przegladarka
[ -z "${K1_ELECTRON:-}${K1_DISCORD:-}" ] || OBRAZ=$K1_BUDOWA/strefa-discord
[ -x "$OBRAZ/usr/bin/firefox-esr" ] || [ -n "${K1_ELECTRON:-}${K1_DISCORD:-}" ] || { echo "[k1] brak obrazu strefy: najpierw scripts/zbuduj.sh"; exit 1; }
[ -d "$OBRAZ/usr/lib/k1" ] || { echo "[k1] brak obrazu strefy: najpierw scripts/zbuduj.sh"; exit 1; }
rm -rf "$WYNIK"; mkdir -p "$WYNIK"
# 0.18.0: rozmiar.py — the frame dragged smaller and back (8 px every 200 ms), then maximise / restore fast (120 ms)
if [ "$(basename "$SCEN")" = rozmiar.py ] && [ -z "${K1_EKRAN_POTEM:-}" ]; then
    K1_EKRAN_POTEM=$(awk 'BEGIN { t = 32000; s = "";
        for (i = 1; i <= 45; i++) { s = s sprintf("%dx%d@%dms,", 1024 - 8 * i, 700 - 5 * i, t); t += 200 }
        for (i = 44; i >= 0; i--) { s = s sprintf("%dx%d@%dms,", 1024 - 8 * i, 700 - 5 * i, t); t += 200 }
        for (i = 0; i < 20; i++) { s = s sprintf("%s@%dms,", i % 2 ? "1024x700" : "700x500", t); t += 120 }
        printf "%s900x640@%dms", s, t + 1000 }')
    export K1_EKRAN_POTEM
fi
gcc -std=c11 -g -O1 -D_GNU_SOURCE -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I"$K1_REPO/src/strefa/kompozytor" -I"$K1_REPO/src/strefa/gosc" -I"$K1_REPO/src/wspolne" -I"$K1_BUDOWA/naglowki/include" \
    $(ls "$K1_REPO"/src/strefa/kompozytor/*.c | grep -v '/drm\.c$') "$K1_REPO/src/wspolne/k1_pomiar.c" "$K1_REPO/src/wspolne/k1_schowek.c" "$K1_REPO/testy/stanowisko/ekran.c" \
    -o "$WYNIK/kompozytor"
gcc -std=c11 -O1 -Wall -Wextra -o "$WYNIK/patrz" "$K1_REPO/testy/stanowisko/patrz.c" # 0.11.0: inotify for pobrane.py
echo "[k1] stanowisko: kompozytor strefy na hoście + Firefox z obrazu strefy ($(basename "$SCEN"))"
r=0
K1_ELECTRON="${K1_ELECTRON:-}" K1_DISCORD="${K1_DISCORD:-}" K1_PROXY="${K1_PROXY:-}" K1_CA="${K1_CA:-}" K1_KOMPOZYTOR="$WYNIK/kompozytor" K1_AGENT="$K1_BUDOWA/bin/agent" PATRZ="$WYNIK/patrz" timeout --kill-after=10 "${K1_STANOWISKO_CZAS:-600}" unshare -m --propagation private \
    python3 -I "$K1_REPO/testy/stanowisko/stanowisko.py" "$OBRAZ" "$WYNIK" "$SCEN" || r=1
if [ $r -eq 0 ]; then info "stanowisko: wszystko zaliczone"; else echo "[k1] stanowisko: BŁĄD (logi: $WYNIK)"; fi
exit $r
