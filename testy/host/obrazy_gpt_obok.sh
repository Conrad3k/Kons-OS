#!/bin/sh
# Obrazy dysków do testu „K1 obok innego systemu” (test_gpt_obok, 0.14.8 krok 2, ADR 0076), zrobione sfdisk — tak, jak
# robi je inny system (obrazy rzadkie, 40 GiB):
#   obok.img    sektor 512 B, jak Windows 11 po „Zmniejsz wolumin”: EFI 100 MiB, MSR 16 MiB, Windows 15 GiB (znak
#               BitLockera), wolne miejsce ok. 24 GiB, Odzyskiwanie Windows 600 MiB na końcu
#   maly.img    sektor 512 B, Windows do 30 GiB — wolne miejsce ok. 9 GiB (za mało: K1 bierze najmniej 16 GiB)
#   nowyk.img   sektor 512 B, jak u właściciela (0.16.0, ADR 0081): EFI, MSR, Windows 20 GiB (NTFS), „Nowy K” 17 GiB
#               (NTFS — partycja zrobiona w Windowsie dla K1), wolne ok. 2,3 GiB, Odzyskiwanie Windows na końcu
# (Sektor 4096 B sprawdza test na tablicy w pamięci: sfdisk 2.39 nie robi go w pliku.)
# Użycie: obrazy_gpt_obok.sh KATALOG
set -eu
OUT=$1
export LC_ALL=C.UTF-8
mkdir -p "$OUT"
EFI=C12A7328-F81F-11D2-BA4B-00A0C93EC93B MSR=E3C9E316-0B5C-4DB8-817D-F92DF00215AE
DANE=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7 ODZYSK=DE94BBA4-06D1-4D40-A16A-BFD50179D6AC

# obraz NAZWA SEKTOR ROZMIAR_WINDOWS_MIB
obraz() {
    rm -f "$OUT/$1"
    truncate -s 40G "$OUT/$1"
    s=$2
    mib=$((1048576 / s))
    ostatni=$((40 * 1024 * mib - 1 - 16384 / s - 1))
    # Odzyskiwanie: ostatnie 600 MiB przed końcem obszaru do użytku, wyrównane do MiB
    odz=$(((ostatni + 1) / mib * mib - 600 * mib))
    sfdisk -q "$OUT/$1" <<EOF
label: gpt
start=$mib, size=$((100 * mib)), type=$EFI, name="EFI system partition"
size=$((16 * mib)), type=$MSR, name="Microsoft reserved partition"
size=$(($3 * mib)), type=$DANE, name="Basic data partition"
start=$odz, size=$((600 * mib)), type=$ODZYSK
EOF
    printf '%s' "-FVE-FS-" | dd of="$OUT/$1" bs=1 seek=$(((mib + 116 * mib) * s + 3)) conv=notrunc status=none
}

obraz obok.img 512 15360
obraz maly.img 512 30720

# nowyk.img: Windows (NTFS) i druga partycja NTFS za nim
rm -f "$OUT/nowyk.img"
truncate -s 40G "$OUT/nowyk.img"
sfdisk -q "$OUT/nowyk.img" <<EOF
label: gpt
start=2048, size=$((100 * 2048)), type=$EFI, name="EFI system partition"
size=$((16 * 2048)), type=$MSR, name="Microsoft reserved partition"
size=$((20480 * 2048)), type=$DANE, name="Basic data partition"
size=$((17408 * 2048)), type=$DANE, name="Nowy K"
start=$(((40 * 1024 - 1 - 600) * 2048)), size=$((600 * 2048)), type=$ODZYSK
EOF
for mib in 117 20597; do
    printf '%s' "NTFS    " | dd of="$OUT/nowyk.img" bs=1 seek=$((mib * 1048576 + 3)) conv=notrunc status=none
done
