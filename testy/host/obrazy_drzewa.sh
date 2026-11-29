#!/bin/sh
# Obrazy z drzewem skrótów do testu sprawdzania obrazu aplikacji w VMM-ie (test_drzewo, 0.14.0 krok 1b, ADR 0066 pkt 4,
# T4) — zrobione veritysetup-em z tymi samymi opcjami co funkcja verity w scripts/wspolne.sh (bloki 4 KiB, bez
# superbloku, drzewo zaraz za danymi, stała sól K1 — wzięta stamtąd): jeden format obrazu wszędzie.
#   b<N>.img, b<N>.skrot   obraz N bloków danych (bajt i bloku k = (i*7 + k) mod 251) i jego skrót główny
# N: 1, 2 (jeden poziom), 128 (pełny blok skrótów), 129 (dwa poziomy), 16385 (trzy poziomy).
# Użycie: obrazy_drzewa.sh KATALOG
set -eu
OUT=$1
REPO=$(cd "$(dirname "$0")/../.." && pwd)
SOL=$(sed -n 's/^K1_VERITY_SOL=//p' "$REPO/scripts/wspolne.sh")
VS=$(command -v veritysetup || echo /usr/sbin/veritysetup)
rm -rf "$OUT"
mkdir -p "$OUT"
for n in 1 2 128 129 16385; do
    python3 -I -c 'import sys
n = int(sys.argv[2])
with open(sys.argv[1], "wb") as f:
    for k in range(n):
        f.write(bytes((i * 7 + k) % 251 for i in range(4096)))' "$OUT/b$n.img" "$n"
    "$VS" format --no-superblock --hash-offset=$((n * 4096)) --data-blocks="$n" --data-block-size=4096 \
        --hash-block-size=4096 --salt="$SOL" "$OUT/b$n.img" "$OUT/b$n.img" > "$OUT/b$n.log" 2>&1 \
        || { cat "$OUT/b$n.log"; exit 1; }
    sed -n 's/^Root hash:[[:space:]]*\([0-9a-f]\{64\}\)$/\1/p' "$OUT/b$n.log" | tr -d '\n' > "$OUT/b$n.skrot"
    [ "$(wc -c < "$OUT/b$n.skrot")" -eq 64 ] || { echo "veritysetup: brak skrótu głównego ($n)"; exit 1; }
done
