#!/bin/sh
# Obrazy dysków do testu czytnika tablic partycji (test_gpt, 0.14.5 krok 1, ADR 0072), zrobione sfdisk — tak, jak robi je
# inny system, a nie nasz kod (obrazy rzadkie, 1 GiB, sektor 512 B):
#   windows.img  GPT jak Windows 11 po „Zmniejsz wolumin”: EFI 100 MiB, MSR 16 MiB, Windows 600 MiB (na początku znak
#                BitLockera „-FVE-FS-”), wolne miejsce, Odzyskiwanie Windows 100 MiB (na końcu dysku), nazwy partycji
#                takie, jakie daje Windows (też ze znakiem sterującym — K1 ich nie pokazuje)
#   dane.img     GPT: partycja danych Microsoft z NTFS (Windows bez BitLockera) i druga z FAT (partycja z danymi)
#   ubuntu.img   GPT jak Ubuntu: EFI 512 MiB, Linux (główna) do końca
#   mbr.img      tablica MBR (stary format): jedna partycja NTFS
#   pusty.img    sam ciąg zer
# Użycie: obrazy_gpt.sh KATALOG
set -eu
OUT=$1
export LC_ALL=C.UTF-8
mkdir -p "$OUT"
EFI=C12A7328-F81F-11D2-BA4B-00A0C93EC93B MSR=E3C9E316-0B5C-4DB8-817D-F92DF00215AE
DANE=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7 ODZYSK=DE94BBA4-06D1-4D40-A16A-BFD50179D6AC
LINUX=0FC63DAF-8483-4772-8E79-3D69D8477DE4
# znak systemu plików na początku partycji: wpisz IMG SEKTOR NAPIS (od bajtu 3, jak w boot sektorze NTFS i BitLockera)
wpisz() { printf '%s' "$3" | dd of="$1" bs=1 seek=$(($2 * 512 + 3)) conv=notrunc status=none; }

for n in windows dane ubuntu mbr pusty; do rm -f "$OUT/$n.img"; truncate -s 1G "$OUT/$n.img"; done

sfdisk -q "$OUT/windows.img" <<EOF
label: gpt
start=2048, size=100MiB, type=$EFI, name="EFI system partition"
size=16MiB, type=$MSR, name="Microsoft reserved partition"
size=600MiB, type=$DANE, name="Basic data partition"
start=1888256, type=$ODZYSK, name="TAJNE-nazwa"
EOF
wpisz "$OUT/windows.img" $((2048 + 204800 + 32768)) "-FVE-FS-"

sfdisk -q "$OUT/dane.img" <<EOF
label: gpt
start=2048, size=300MiB, type=$DANE
size=300MiB, type=$DANE
EOF
wpisz "$OUT/dane.img" 2048 "NTFS    "
wpisz "$OUT/dane.img" $((2048 + 614400)) "MSDOS5.0"

sfdisk -q "$OUT/ubuntu.img" <<EOF
label: gpt
start=2048, size=512MiB, type=$EFI
type=$LINUX
EOF

sfdisk -q "$OUT/mbr.img" <<EOF
label: dos
start=2048, size=500MiB, type=7
EOF
