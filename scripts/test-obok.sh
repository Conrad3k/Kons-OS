#!/bin/sh
# Test 0.14.8 krok 1 (ADR 0072): K1 obok cudzych dysków — mapa dysków, instalacja na drugi dysk, wpis startowy UEFI.
# Dyski (sfdisk + poprawki bajtów na hoście): „Windows” 3 GiB (partycja EFI, MSR, Windows z BitLockerem — nazwa ze znakami
# sterującymi, wolne miejsce, odzyskiwanie), pusty dysk docelowy 4 GiB, NEGATYWNE: dysk z uszkodzoną tablicą (obie kopie
# nagłówka GPT zepsute) i dysk z tablicą, w której partycje na siebie nachodzą (sumy kontrolne poprawne).
#   1. „obok”: pendrive + cztery dyski, OVMF z trwałymi zmiennymi UEFI: Instalator — mapa każdego dysku w logu (rodzaje
#      i rozmiary), uszkodzone tablice jako „uszkodzona”, NEGATYWNE: nazwa partycji z dysku nigdzie w logu; ekran „Na pewno?”
#      przy dysku z Windowsem (zrzut „co zniknie”) → „Anuluj” — nic się nie dzieje; instalacja na pusty dysk; wpis
#      startowy „Kons K1” zapisany i pierwszy w kolejności startu (okno: „Komputer uruchomi Kons K1 sam”).
#      Na hoście: dyski z Windowsem i negatywne nietknięte (sha256 przed i po), na docelowym GPT z K1-EFI i K1-DANE, w pliku
#      zmiennych UEFI (virt-fw-vars) wpis „Kons K1” → BOOTX64.EFI, pierwszy w BootOrder.
#   2. „z-wpisu”: ten sam plik zmiennych, bez bootindex QEMU (uruchom-qemu.sh --kolejnosc-uefi): firmware startuje K1
#      z wpisu „Kons K1” (BootCurrent = jego numer), K1 widzi swój wpis; dysk z Windowsem dalej nietknięty.
#   3. „odtworzenie”: świeże zmienne UEFI (wpis zgubiony — jak po aktualizacji firmware): K1 odtwarza wpis na końcu
#      BootOrder (kolejność właściciela zostaje).
# Dowody: build/testy/obok-*.log, zrzuty build/testy/obok-*.png. Wymaga: scripts/zbuduj.sh, sfdisk, virt-fw-vars.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-420}
USBIMG=$K1_WYNIK/k1-$K1_WERSJA-test-usb.img # k1-test.efi — the log on the serial port
PEN=$TESTY/obok-pendrive.img WIN=$TESTY/obok-windows.img CEL=$TESTY/obok-cel.img
USZK=$TESTY/obok-uszkodzony.img NAKL=$TESTY/obok-nachodzace.img ZM=$TESTY/obok-zmienne.fd ZM2=$TESTY/obok-zmienne2.fd
mkdir -p "$TESTY"; rm -f "$TESTY"/obok-*
[ -f "$USBIMG" ] || blad "brak obrazu USB $USBIMG (scripts/zbuduj-usb.sh)"
command -v virt-fw-vars >/dev/null || blad "brak virt-fw-vars (scripts/przygotuj-srodowisko.sh)"
cp --sparse=always "$USBIMG" "$PEN"
cp /usr/share/OVMF/OVMF_VARS_4M.fd "$ZM"
cp /usr/share/OVMF/OVMF_VARS_4M.fd "$ZM2"
r=0

echo "[k1] test obok: mapa dysków, instalacja obok dysku z Windowsem, wpis startowy UEFI"

# gpt PLIK MiB — an empty disk with the table of sfdisk's script on stdin
gpt() { rm -f "$1"; truncate -s "${2}M" "$1"; sfdisk -q "$1" >/dev/null || blad "sfdisk: $1"; }
# popraw PLIK POLECENIE … — bytes of a GPT disk changed on the host (both copies of the table, their CRC32 again):
#   nazwa NR — partition NR's name with control characters and the word TAJNE (it must never reach the log)
#   poczatek NR LBA — partition NR starts at LBA (overlapping partitions: sfdisk refuses to make them)
#   bitlocker NR — BitLocker's signature at the start of partition NR;  zepsuj — both GPT headers unreadable
popraw() {
    python3 -I - "$@" <<'PY' || blad "popraw: $*"
import struct, sys, zlib
obraz, op = sys.argv[1], sys.argv[2]
f = open(obraz, "r+b")
f.seek(0, 2)
ostatni = f.tell() // 512 - 1
NAZWA = "\x1b[2J\x07TAJNE\nK1-NADZORCA: fałsz\r"
def wpis(dl, nr):
    return (nr - 1) * dl
def tablice(zmien):
    for lba in (1, ostatni):
        f.seek(lba * 512)
        h = bytearray(f.read(512))
        rozm, tab = struct.unpack_from("<I", h, 12)[0], struct.unpack_from("<Q", h, 72)[0]
        n, dl = struct.unpack_from("<II", h, 80)
        f.seek(tab * 512)
        e = bytearray(f.read(n * dl))
        zmien(e, dl)
        f.seek(tab * 512)
        f.write(e)
        struct.pack_into("<I", h, 88, zlib.crc32(e))
        struct.pack_into("<I", h, 16, 0)
        struct.pack_into("<I", h, 16, zlib.crc32(bytes(h[:rozm])))
        f.seek(lba * 512)
        f.write(h)
if op == "zepsuj":
    for lba in (1, ostatni):
        f.seek(lba * 512)
        f.write(b"ZEPSUTY!")
elif op == "nazwa":
    nr = int(sys.argv[3])
    def z(e, dl):
        o = wpis(dl, nr) + 56
        e[o:o + 72] = NAZWA.encode("utf-16-le").ljust(72, b"\0")
    tablice(z)
elif op == "poczatek":
    nr, lba = int(sys.argv[3]), int(sys.argv[4])
    tablice(lambda e, dl: struct.pack_into("<Q", e, wpis(dl, nr) + 32, lba))
elif op == "bitlocker":
    f.seek(2 * 512 + (int(sys.argv[3]) - 1) * 128 + 32)
    f.seek(struct.unpack("<Q", f.read(8))[0] * 512 + 3)
    f.write(b"-FVE-FS-")
f.close()
PY
}
gpt "$WIN" 3072 <<'EOF'
label: gpt
start=2048, size=100MiB, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="EFI system partition"
size=16MiB, type=E3C9E316-0B5C-4DB8-817D-F92DF00215AE, name="Microsoft reserved partition"
size=1500MiB, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7, name="Basic data partition"
start=5154816, size=500MiB, type=DE94BBA4-06D1-4D40-A16A-BFD50179D6AC, name="Windows RE"
EOF
popraw "$WIN" bitlocker 3
popraw "$WIN" nazwa 3
gpt "$USZK" 1024 <<'EOF'
label: gpt
start=2048, size=512MiB, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4
EOF
popraw "$USZK" zepsuj
gpt "$NAKL" 2048 <<'EOF'
label: gpt
start=2048, size=512MiB, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4
start=1228800, size=512MiB, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4
EOF
popraw "$NAKL" poczatek 2 524288
popraw "$NAKL" nazwa 1
truncate -s 4G "$CEL"
suma() { sha256sum "$WIN" "$USZK" "$NAKL" | cut -c1-64 | tr '\n' ' '; }
PRZED=$(suma)

# $1 = scenario, $2 = log name; the rest: arguments of uruchom-qemu.sh
uruchom() {
    tryb=$1 nazwa=$2; shift 2
    LOG=$TESTY/obok-$nazwa.log MON=$TESTY/obok-$nazwa.sock
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$LOG" --monitor "$MON" --czas "$CZAS" "$@" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$tryb" "$LOG" "$MON" "$TESTY" "$CZAS" <<'PY' || r=1
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
tryb = sys.argv[1]
q = Maszyna(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5], "obok")
czekaj, sprawdz, tekst, monitor, klik, cisza = q.czekaj, q.sprawdz, q.tekst, q.monitor, q.klik, q.cisza
WPIS = os.path.join(sys.argv[4], "obok-wpis.txt")
def koniec():
    q.czysty_log()
    sprawdz("NEGATYWNY: nazwa partycji z dysku (ze znakami sterującymi) nigdzie w logu",
            "TAJNE" not in tekst() and "fałsz" not in tekst())
    q.koniec()

g = czekaj(r"K1-GUI: pulpit gotowy: Start (\d+),(\d+), aplikacje od (\d+),(\d+) co (\d+)", czas=300)
sprawdz("pulpit gotowy", g)
if not g: koniec()
czekaj(r"K1-WEJSCIE: gotowe", czas=60)

if tryb == "z-wpisu":
    nr = open(WPIS).read().strip()
    # nadzorca looks at the boot entries when it confirms the start (rozruch.c: 15 s after the first picture)
    b = czekaj(r"K1-NADZORCA: wpis startowy: start z Boot([0-9A-F]{4})", czas=90)
    sprawdz(f"firmware uruchomił K1 z wpisu „Kons K1” (BootCurrent = Boot{nr}, bez bootindex QEMU)",
            b and b.group(1) == nr, b.group(0) if b else "brak BootCurrent")
    sprawdz("K1 widzi swój wpis (nic nie zapisuje)", czekaj(rf"K1-NADZORCA: wpis startowy: Boot{nr} „Kons K1” jest", czas=10))
    koniec()
if tryb == "odtworzenie":
    o = czekaj(r"K1-NADZORCA: wpis startowy: wpis „Kons K1” zniknął — odtworzony jako Boot([0-9A-F]{4}), na końcu kolejności",
               czas=90)
    sprawdz("zmienne UEFI bez wpisu (jak po aktualizacji firmware): K1 odtwarza wpis na końcu kolejności startu", o)
    if o:
        open(WPIS, "w").write(o.group(1))
    koniec()

# "obok": Instalator from the Start menu (5th row)
klik(int(g.group(1)), int(g.group(2)))
m = czekaj(r"menu Start otwarte \(pierwszy wiersz (\d+),(\d+) co (\d+)", czas=20)
if not m: sprawdz("menu Start otwarte", False); koniec()
klik(int(m.group(1)), int(m.group(2)) + 4 * int(m.group(3)))
o = czekaj(r"K1-EKRAN: okno (\d+) \(instalacja\) (\d+)x(\d+) w (\d+),(\d+)", czas=30)
d = czekaj(r"K1-INSTALACJA: dyski: (\d+) \(system do skopiowania: jest\); dysk 1 (\d+),(\d+) co (\d+); przycisk (\d+),(\d+)",
           czas=120)
sprawdz("Instalator: lista dysków z pendrive'a K1", o and d, d.group(0) if d else "brak listy")
if not (o and d): koniec()
ox, oy, px, py = int(o.group(4)), int(o.group(5)), int(d.group(5)), int(d.group(6))
dyski = {}  # MiB → (number in the list, state, flags, segments, card's centre)
for i in range(1, int(d.group(1)) + 1):
    a = czekaj(rf"K1-INSTALACJA: dysk {i}: (\d+) MiB, rodzaj \d+, Kons K1: (\w+)", czas=10)
    b = czekaj(rf"K1-INSTALACJA: mapa dysku {i}: stan (\d+), flagi (\d+), części \d+ \[([^\]]*)\]; środek (\d+),(\d+)", czas=10)
    if a and b:
        dyski[int(a.group(1))] = (i, int(b.group(1)), int(b.group(2)), b.group(3), ox + int(b.group(4)), oy + int(b.group(5)))
print("  mapy:", {k: v[1:4] for k, v in dyski.items()})
sprawdz("nadzorca: mapę przeczytał program zapisujący, nadzorca ją sprawdził",
        "K1-NADZORCA: instalator: mapa dysków sprawdzona" in tekst() and "K1-INSTALATOR: mapa: dysk " in tekst())
w = dyski.get(3072)
sprawdz("mapa dysku z Windowsem: EFI 100, MSR 16, Windows 1500 MiB z BitLockerem, wolne 900, odzyskiwanie 500",
        w and w[1] == 2 and re.fullmatch(r"2:100 3:16 4:1500B 0:900 5:500( 0:\d+)?", w[3]), str(w))
sprawdz("pusty dysk: bez tablicy (cały do wzięcia)", dyski.get(4096) and dyski[4096][1:4] == (1, 0, ""), str(dyski.get(4096)))
sprawdz("NEGATYWNY: obie kopie nagłówka GPT zepsute — „uszkodzona tablica”, bez części",
        dyski.get(1024) and dyski[1024][1:4] == (4, 0, ""), str(dyski.get(1024)))
sprawdz("NEGATYWNY: partycje nachodzą na siebie — „uszkodzona tablica”, bez części",
        dyski.get(2048) and dyski[2048][1:4] == (4, 0, ""), str(dyski.get(2048)))
q.zrzut("1-lista")
if not (w and 4096 in dyski): koniec()

POTW = r"K1-INSTALACJA: potwierdzenie: dysk (\d+); usuń i zainstaluj (\d+),(\d+), anuluj (\d+),(\d+)"
klik(w[4], w[5])  # the disk with Windows
n = q.ile(POTW)
klik(ox + px, oy + py)
p_ = czekaj(POTW, od=n, czas=10)
sprawdz("ekran „Na pewno?” przy dysku z Windowsem", p_ and int(p_.group(1)) == w[0], p_.group(0) if p_ else "brak")
if not p_: koniec()
q.zrzut("2-co-zniknie")
klik(ox + int(p_.group(4)), oy + int(p_.group(5)))  # Anuluj
sprawdz("„Anuluj” wraca do listy, nic się nie zaczyna",
        czekaj(rf"K1-INSTALACJA: anulowano: dysk {w[0]}", czas=10) and cisza(r"potwierdzono|instalacja na dysku", 3))

c = dyski[4096]
klik(c[4], c[5])  # the empty disk
n = q.ile(POTW)
klik(ox + px, oy + py)
p_ = czekaj(POTW, od=n, czas=10)
if not p_ or int(p_.group(1)) != c[0]: sprawdz("ekran „Na pewno?” przy pustym dysku", False); koniec()
monitor("sendkey u", "sendkey s", "sendkey u", "sendkey alt_r-n")
klik(ox + int(p_.group(2)), oy + int(p_.group(3)))
sprawdz("instalacja na pusty dysk (drugi z dysków komputera)",
        czekaj(rf"K1-INSTALACJA: potwierdzono: instalacja na dysku {c[0]}", czas=10)
        and czekaj(r"K1-INSTALATOR: gotowe: K1 zainstalowany", czas=300))
e = czekaj(r"K1-NADZORCA: wpis startowy: Boot([0-9A-F]{4}) „Kons K1” → (sd[a-z]+)1 \(partycja 1, od 2048\), "
           r"pierwszy w kolejności startu", czas=30)
sprawdz("wpis startowy „Kons K1” → K1-EFI nowego dysku, pierwszy w kolejności startu", e, e.group(0) if e else "brak")
sprawdz("okno: „Gotowe”, wpis zapisany", czekaj(r"K1-INSTALACJA: wpis startowy „Kons K1”: zapisany", czas=20))
if e:
    open(WPIS, "w").write(e.group(1))
q.zrzut("3-gotowe")
klik(ox + px, oy + py)  # Wyłącz komputer
sprawdz("„Wyłącz komputer” wyłącza system", czekaj(r"K1: wyłączanie zasilania|reboot: Power down", czas=60))
q.czysty_log()
sprawdz("NEGATYWNY: nazwa partycji z dysku (ze znakami sterującymi) nigdzie w logu",
        "TAJNE" not in tekst() and "fałsz" not in tekst())
q.koniec(wylacz=False)
PY
    zamknij_qemu "$MON" $QPID
}

dysk() { echo "-drive if=none,id=$1,file=$2,format=raw -device ide-hd,bus=ide.$3,drive=$1"; }
uruchom obok 1-obok --pendrive "$PEN" --zmienne-uefi "$ZM" \
    --qemu "$(dysk win "$WIN" 0) $(dysk cel "$CEL" 1) $(dysk uszk "$USZK" 2) $(dysk nakl "$NAKL" 3)"
if [ "$(suma)" = "$PRZED" ]; then echo "  [OK]    dysk z Windowsem i dyski z uszkodzonymi tablicami nietknięte (sha256)"
else echo "  [BŁĄD]  instalacja zmieniła cudzy dysk"; r=1; fi
if sfdisk -d "$CEL" 2>/dev/null | grep -q 'name="K1-EFI"' && sfdisk -d "$CEL" | grep -q 'name="K1-DANE"'; then
    echo "  [OK]    dysk docelowy: GPT z K1-EFI i K1-DANE"
else echo "  [BŁĄD]  dysk docelowy bez tablicy K1"; r=1; fi
NR=$(cat "$TESTY/obok-wpis.txt" 2>/dev/null || echo brak)
ZMIENNE=$(virt-fw-vars --input "$ZM" --print -v 2>/dev/null)
kolejnosc() { printf '%s\n' "$1" | sed -n 's/.*boot order: *//p' | tr 'a-f' 'A-F'; }
if printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot$NR " | grep -q 'title="Kons K1".*BOOTX64.EFI' \
    && kolejnosc "$ZMIENNE" | grep -q "^$NR"; then
    echo "  [OK]    zmienne UEFI: Boot$NR „Kons K1” → \\EFI\\BOOT\\BOOTX64.EFI, pierwszy w BootOrder ($(kolejnosc "$ZMIENNE"))"
else echo "  [BŁĄD]  zmienne UEFI bez wpisu „Kons K1” na początku BootOrder"; printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot"; r=1; fi

uruchom z-wpisu 2-z-wpisu --dysk-uefi "$CEL" --kolejnosc-uefi --zmienne-uefi "$ZM" --qemu "$(dysk win "$WIN" 1)"
if [ "$(suma)" = "$PRZED" ]; then echo "  [OK]    po starcie z dysku dysk z Windowsem dalej nietknięty"
else echo "  [BŁĄD]  start K1 zmienił cudzy dysk"; r=1; fi

uruchom odtworzenie 3-odtworzenie --dysk-uefi "$CEL" --zmienne-uefi "$ZM2"
NR=$(cat "$TESTY/obok-wpis.txt" 2>/dev/null || echo brak)
ZMIENNE=$(virt-fw-vars --input "$ZM2" --print -v 2>/dev/null)
if printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot$NR " | grep -q 'title="Kons K1"' && kolejnosc "$ZMIENNE" | grep -q "$NR\$"; then
    echo "  [OK]    zmienne UEFI: odtworzony Boot$NR „Kons K1” na końcu BootOrder ($(kolejnosc "$ZMIENNE"))"
else echo "  [BŁĄD]  zmienne UEFI: wpis nie odtworzony na końcu BootOrder"; r=1; fi

rm -f "$PEN" "$WIN" "$CEL" "$USZK" "$NAKL" "$ZM" "$ZM2"
if [ $r -eq 0 ]; then info "obok: wszystko zaliczone (zrzuty: $TESTY/obok-*.png)"; else echo "[k1] obok: BŁĄD (logi: $TESTY/obok-*.log)"; fi
exit $r
