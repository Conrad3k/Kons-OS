#!/bin/sh
# Test 0.14.8 kroki 1–2 (ADR 0072, 0076): K1 obok innego systemu — mapa dysków, instalacja w wolnym miejscu dysku
# z „Windowsem” przez okno zapisu, wpis startowy UEFI, dwa dyski z K1, usunięcie K1 z dysku.
# Dyski (sfdisk + poprawki bajtów na hoście): „Windows” 24 GiB (partycja EFI, MSR, Windows z BitLockerem — nazwa ze znakami
# sterującymi, ok. 22 GiB wolnego miejsca, odzyskiwanie na końcu; partycje wypełnione wzorem), „mały Windows” 12 GiB
# (ok. 7 GiB wolnego — za mało), NEGATYWNE: dysk z uszkodzoną tablicą (obie kopie nagłówka GPT zepsute) i dysk z tablicą,
# w której partycje na siebie nachodzą (sumy kontrolne poprawne).
#   1. „obok”: pendrive + cztery dyski, OVMF z trwałymi zmiennymi UEFI: Instalator — mapa każdego dysku w logu, uszkodzone
#      tablice jako „uszkodzona”; NEGATYWNY: przy małym Windowsie „Obok” wyszarzone (za mało miejsca), kliknięcie nic nie
#      wybiera; przy Windowsie „Gdzie zainstalować K1?” → „Obok innych systemów” → ekran z ostrzeżeniem o BitLockerze
#      i przełącznikiem „Uruchamiaj K1 domyślnie” (w teście włączony) → instalacja przez okno zapisu (device-mapper); wpis
#      „Kons K1” pierwszy w kolejności startu. Na hoście: sektor 0 i partycje Windowsa bajt w bajt (sha256 przed i po),
#      K1-EFI 3 GiB i K1-DANE w wolnym miejscu, wpisy 1–4 bez zmian; pozostałe dyski nietknięte; NEGATYWNY: nazwa
#      partycji z dysku nigdzie w logu.
#   2. „z-wpisu”: start z dysku Windowsa według BootOrder (bez bootindex QEMU), pendrive K1 jako drugi dysk wewnętrzny —
#      dwa dyski z K1: firmware startuje K1 z wpisu „Kons K1”, skarbiec dostaje K1-DANE dysku, z którego K1 wystartował.
#   3. „odtworzenie”: świeże zmienne UEFI (wpis zgubiony — jak po aktualizacji firmware): K1 odtwarza wpis na końcu
#      BootOrder (kolejność właściciela zostaje).
#   4. „usun”: z pendrive'a (wpis „Kons K1” na koniec BootOrder — jak wybór pendrive'a w menu F12) „Zainstaluj od nowa”
#      przy dysku z K1 i Windowsem → „Usuń K1 z tego dysku” → USUŃ: nadzorca
#      zamyka dane (skarbiec miał K1-DANE tego dysku), K1 znika; na hoście obie kopie tablicy partycji bajt w bajt takie
#      jak przed instalacją, partycje Windowsa nietknięte, wpis „Kons K1” usunięty ze zmiennych i z BootOrder.
#   5. „partycja” (0.16.0, ADR 0081): dysk jak u właściciela — Windows (NTFS) i „Nowy K” (druga partycja NTFS zrobiona
#      w Windowsie dla K1), za mało wolnego miejsca: „Obok” wyszarzone, „W partycji przygotowanej dla K1” → USUŃ → K1
#      w miejscu „Nowego K” przez okno zapisu. Na hoście: sektor 0 i partycje EFI, MSR, Windows, odzyskiwanie bajt w bajt,
#      wpisy 1–3 i 5 bez zmian, K1-EFI we wpisie 4 od początku dawnej partycji, K1-DANE do odzyskiwania.
# Zapis poza oknem zapisu odrzuca jądro — test w systemie t_okno (test-m1). Przerwany zapis tablicy: test_gpt_obok.
# Dowody: build/testy/obok-*.log, zrzuty build/testy/obok-*.png. Wymaga: scripts/zbuduj.sh, sfdisk, virt-fw-vars.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
USBIMG=$K1_WYNIK/k1-$K1_WERSJA-test-usb.img # k1-test.efi — the log on the serial port
PEN=$TESTY/obok-pendrive.img WIN=$TESTY/obok-windows.img MALY=$TESTY/obok-maly.img
USZK=$TESTY/obok-uszkodzony.img NAKL=$TESTY/obok-nachodzace.img ZM=$TESTY/obok-zmienne.fd ZM2=$TESTY/obok-zmienne2.fd
NOWYK=$TESTY/obok-nowyk.img ZM3=$TESTY/obok-zmienne3.fd
mkdir -p "$TESTY"; rm -f "$TESTY"/obok-*
[ -f "$USBIMG" ] || blad "brak obrazu USB $USBIMG (scripts/zbuduj-usb.sh)"
command -v virt-fw-vars >/dev/null || blad "brak virt-fw-vars (scripts/przygotuj-srodowisko.sh)"
cp --sparse=always "$USBIMG" "$PEN"
cp /usr/share/OVMF/OVMF_VARS_4M.fd "$ZM"
cp /usr/share/OVMF/OVMF_VARS_4M.fd "$ZM2"
cp /usr/share/OVMF/OVMF_VARS_4M.fd "$ZM3"
r=0

echo "[k1] test obok: mapa dysków, instalacja obok Windowsa w wolnym miejscu, wpis startowy UEFI, usunięcie K1, K1 w partycji"

# gpt PLIK MiB — an empty disk with the table of sfdisk's script on stdin
gpt() { rm -f "$1"; truncate -s "${2}M" "$1"; sfdisk -q "$1" >/dev/null || blad "sfdisk: $1"; }
# popraw PLIK POLECENIE … — bytes of a GPT disk changed on the host (both copies of the table, their CRC32 again):
#   nazwa NR — partition NR's name with control characters and the word TAJNE (it must never reach the log)
#   poczatek NR LBA — partition NR starts at LBA (overlapping partitions: sfdisk refuses to make them)
#   bitlocker NR — BitLocker's signature at the start of partition NR;  ntfs NR — NTFS's;  zepsuj — both GPT headers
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
elif op in ("bitlocker", "ntfs"):
    f.seek(2 * 512 + (int(sys.argv[3]) - 1) * 128 + 32)
    f.seek(struct.unpack("<Q", f.read(8))[0] * 512 + 3)
    f.write(b"-FVE-FS-" if op == "bitlocker" else b"NTFS    ")
f.close()
PY
}
# wzor PLIK — random bytes at the start, the middle and the end of each partition (their checksums must not change)
wzor() {
    python3 -I - "$1" <<'PY' || blad "wzor: $1"
import os, struct, sys
f = open(sys.argv[1], "r+b")
f.seek(2 * 512)
wpisy = f.read(128 * 128)
for i in range(128):
    e = wpisy[i * 128:(i + 1) * 128]
    if e[:16] == bytes(16):
        continue
    od, do = struct.unpack_from("<QQ", e, 32)
    for lba in (od, (od + do) // 2, do - 2047):
        f.seek(lba * 512)
        f.write(os.urandom(1 << 20))
f.close()
PY
}
# sumy PLIK [UKŁAD] — sha256 of sector 0 and of each partition of the table as it was before the install (obok-uklad.txt)
sumy() {
    python3 -I - "$1" "${2:-$TESTY/obok-uklad.txt}" <<'PY'
import hashlib, re, sys
f = open(sys.argv[1], "rb")
w = [hashlib.sha256(f.read(512)).hexdigest()[:16]]
for m in re.finditer(r"start=\s*(\d+), size=\s*(\d+)", open(sys.argv[2]).read()):
    h = hashlib.sha256()
    f.seek(int(m.group(1)) * 512)
    for _ in range(int(m.group(2)) // 2048):
        h.update(f.read(1 << 20))
    w.append(h.hexdigest()[:16])
print(" ".join(w))
PY
}
# tablica PLIK — sha256 of both places of the GPT: sectors 0..33 and the last 33
tablica() { { head -c $((34 * 512)) "$1"; tail -c $((33 * 512)) "$1"; } | sha256sum | cut -c1-16; }
# windows PLIK GiB WINDOWS_MiB — EFI, MSR, Windows (BitLocker, a name with control characters), free, recovery at the end
windows() {
    printf '%s\n' 'label: gpt' \
        'start=2048, size=100MiB, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="EFI system partition"' \
        'size=16MiB, type=E3C9E316-0B5C-4DB8-817D-F92DF00215AE, name="Microsoft reserved partition"' \
        "size=$3MiB, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7, name=\"Basic data partition\"" \
        "start=$((($2 * 1024 - 1 - 500) * 2048)), size=500MiB, type=DE94BBA4-06D1-4D40-A16A-BFD50179D6AC, name=\"Windows RE\"" |
        gpt "$1" $(($2 * 1024))
    wzor "$1"
    popraw "$1" bitlocker 3
    popraw "$1" nazwa 3
}
windows "$WIN" 24 1500
windows "$MALY" 12 4096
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
# 0.16.0: Windows 17000 MiB and "Nowy K" 16800 MiB (both NTFS), 2446 MiB free, recovery — K1 takes "Nowy K"
printf '%s\n' 'label: gpt' \
    'start=2048, size=100MiB, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="EFI system partition"' \
    'size=16MiB, type=E3C9E316-0B5C-4DB8-817D-F92DF00215AE, name="Microsoft reserved partition"' \
    'size=17000MiB, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7, name="Basic data partition"' \
    'size=16800MiB, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7, name="Nowy K"' \
    "start=$(((36 * 1024 - 1 - 500) * 2048)), size=500MiB, type=DE94BBA4-06D1-4D40-A16A-BFD50179D6AC, name=\"Windows RE\"" |
    gpt "$NOWYK" $((36 * 1024))
wzor "$NOWYK"
popraw "$NOWYK" ntfs 3
popraw "$NOWYK" ntfs 4
sfdisk -d "$NOWYK" | grep -v 'img4 :' > "$TESTY/obok-uklad-nowyk.txt"
NOWYK_SUMY=$(sumy "$NOWYK" "$TESTY/obok-uklad-nowyk.txt")
sfdisk -d "$WIN" > "$TESTY/obok-uklad.txt"
WIN_SUMY=$(sumy "$WIN") WIN_TABLICA=$(tablica "$WIN")
suma() { sha256sum "$MALY" "$USZK" "$NAKL" | cut -c1-64 | tr '\n' ' '; }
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
GDZIE = (r"K1-INSTALACJA: gdzie: dysk (\d+), miejsce (\d+) \(od (\d+) MiB, (\d+) MiB, BitLocker (\d)\), opcji (\d+); "
         r"opcja 1 (\d+),(\d+) co (\d+); dalej (\d+),(\d+), wróć (\d+),(\d+)")
OBOK = r"K1-INSTALACJA: obok: dysk (\d+); przełącznik (\d+),(\d+); zainstaluj (\d+),(\d+), wróć (\d+),(\d+)"
POTW = r"K1-INSTALACJA: potwierdzenie: dysk (\d+); usuń i zainstaluj (\d+),(\d+), anuluj (\d+),(\d+) \(cel (\d)\)"
WIN_MIB, MALY_MIB, OD = 24576, 12288, 1617  # the disks; where the free space of "Windows" begins (MiB)
NOWYK_MIB, NOWYK_OD = 36864, 17117  # 0.16.0: the disk with "Nowy K"; where it begins (MiB)

def koniec(wylacz=True):
    q.czysty_log()
    sprawdz("NEGATYWNY: nazwa partycji z dysku (ze znakami sterującymi) nigdzie w logu",
            "TAJNE" not in tekst() and "fałsz" not in tekst())
    q.koniec(wylacz=wylacz)

def instalator():
    """The Instalator from the Start menu (5th row): the window's corner, its main button, the disks by size in MiB →
    (number in the list, K1 on it, state, flags, segments, card's centre)."""
    klik(int(g.group(1)), int(g.group(2)))
    m = czekaj(r"menu Start otwarte \(pierwszy wiersz (\d+),(\d+) co (\d+)", czas=20)
    if not m: sprawdz("menu Start otwarte", False); koniec()
    klik(int(m.group(1)), int(m.group(2)) + 4 * int(m.group(3)))
    o = czekaj(r"K1-EKRAN: okno (\d+) \(instalacja\) (\d+)x(\d+) w (\d+),(\d+)", czas=30)
    d = czekaj(r"K1-INSTALACJA: dyski: (\d+) \(system do skopiowania: jest[^)]*\); dysk 1 (\d+),(\d+) co (\d+); przycisk (\d+),(\d+)",
               czas=120)
    sprawdz("Instalator: lista dysków z pendrive'a K1", o and d, d.group(0) if d else "brak listy")
    if not (o and d): koniec()
    ox, oy = int(o.group(4)), int(o.group(5))
    dyski = {}
    for i in range(1, int(d.group(1)) + 1):
        a = czekaj(rf"K1-INSTALACJA: dysk {i}: (\d+) MiB, rodzaj \d+, Kons K1: (\w+)", czas=10)
        b = czekaj(rf"K1-INSTALACJA: mapa dysku {i}: stan (\d+), flagi (\d+), części \d+ \[([^\]]*)\]; środek (\d+),(\d+)", czas=10)
        if a and b:
            dyski[int(a.group(1))] = (i, a.group(2), int(b.group(1)), int(b.group(2)), b.group(3), ox + int(b.group(4)),
                                      oy + int(b.group(5)))
    print("  mapy:", {k: v[1:5] for k, v in dyski.items()})
    return ox, oy, ox + int(d.group(5)), oy + int(d.group(6)), dyski

def gdzie(dysk, glowny):
    """The disk's card, then the main button: "Gdzie zainstalować K1?" — its log line."""
    klik(dysk[5], dysk[6])
    n = q.ile(GDZIE)
    klik(*glowny)
    return czekaj(GDZIE, od=n, czas=10)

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
    k = re.search(r"K1-NADZORCA: K1-DANE na dysku wewnętrznym \((\w+)\) — z dysku, z którego K1 wystartował", tekst())
    sprawdz("dwa dyski z K1: skarbiec dostał K1-DANE dysku, z którego K1 wystartował (partycja 6 dysku z Windowsem)",
            k and k.group(1).endswith("6"), k.group(0) if k else "brak wyboru K1-DANE")
    koniec()
if tryb == "odtworzenie":
    o = czekaj(r"K1-NADZORCA: wpis startowy: wpis „Kons K1” zniknął — odtworzony jako Boot([0-9A-F]{4}), na końcu kolejności",
               czas=90)
    sprawdz("zmienne UEFI bez wpisu (jak po aktualizacji firmware): K1 odtwarza wpis na końcu kolejności startu", o)
    if o:
        open(WPIS + "2", "w").write(o.group(1))
    koniec()

ox, oy, px, py, dyski = instalator()
w = dyski.get(WIN_MIB)
if tryb == "partycja":
    k = dyski.get(NOWYK_MIB)
    sprawdz("mapa dysku z „Nowym K”: EFI, MSR, Windows 17000 MiB i Nowy K 16800 MiB (oba NTFS), wolne 2446, odzyskiwanie",
            k and re.fullmatch(r"2:100 3:16 4:17000 4:16800 0:2446 5:500( 0:\d+)?", k[4]), str(k))
    if not k: koniec()
    m = gdzie(k, (px, py))
    sprawdz("„Gdzie zainstalować K1?”: „Obok” wyszarzone (2446 MiB), „W partycji przygotowanej dla K1”, „Cały dysk”",
            m and m.group(2) == "1" and m.group(4) == "2446" and m.group(6) == "3", m.group(0) if m else "brak")
    if not m: koniec()
    q.zrzut("10-gdzie-partycja")
    klik(ox + int(m.group(7)), oy + int(m.group(8)) + int(m.group(9)))  # the 2nd place: the partition
    sprawdz("wybrano „W partycji przygotowanej dla K1”", czekaj(r"K1-INSTALACJA: gdzie: wybrano 2 \(cel 4\)", czas=10))
    n = q.ile(POTW)
    klik(ox + int(m.group(10)), oy + int(m.group(11)))  # Dalej
    p_ = czekaj(POTW, od=n, czas=10)
    if not p_ or p_.group(6) != "4": sprawdz("ekran „Na pewno?” z partycją, z wpisywaniem USUŃ", False); koniec()
    q.zrzut("11-partycja-potwierdz")
    klik(ox + int(p_.group(2)), oy + int(p_.group(3)))  # NEGATYWNY: nothing typed yet
    sprawdz("NEGATYWNY: bez wpisanego USUŃ nic się nie zaczyna", cisza(r"K1-INSTALACJA: potwierdzono", 3))
    monitor("sendkey u", "sendkey s", "sendkey u", "sendkey alt_r-n")
    klik(ox + int(p_.group(2)), oy + int(p_.group(3)))  # "Usuń partycję i zainstaluj"
    sprawdz("potwierdzono: instalacja w partycji",
            czekaj(rf"K1-INSTALACJA: potwierdzono: instalacja na dysku {k[0]} \(od {NOWYK_OD} MiB\)", czas=10))
    sprawdz("nadzorca: okno zapisu nad partycją i wolnym miejscem za nią (trzy części)",
            czekaj(rf"K1-NADZORCA: instalator: instalacja obok innego systemu — \w+, okno zapisu: części 3 \(od {NOWYK_OD} MiB\)",
                   czas=30))
    sprawdz("program zapisujący: K1 w miejscu partycji przygotowanej dla K1",
            czekaj(r"K1-INSTALATOR: instalacja obok innego systemu \(w miejscu partycji przygotowanej dla K1\)", czas=60)
            and czekaj(r"K1-INSTALATOR: gotowe: K1 zainstalowany obok innego systemu", czas=600))
    e = czekaj(r"K1-NADZORCA: wpis startowy: Boot([0-9A-F]{4}) „Kons K1” → \w+4 \(partycja 4, od 35055616\), "
               r"na końcu w kolejności startu", czas=30)
    sprawdz("wpis startowy „Kons K1” → K1-EFI (partycja 4, gdzie był „Nowy K”), na końcu kolejności (przełącznik wyłączony)",
            e, e.group(0) if e else "brak")
    q.zrzut("12-partycja-gotowe")
    sprawdz("NEGATYWNY: nazwa partycji „Nowy K” z dysku nigdzie w logu (ADR 0072)", "Nowy K" not in tekst())
    klik(px, py)  # Wyłącz komputer
    sprawdz("„Wyłącz komputer” wyłącza system", czekaj(r"K1: wyłączanie zasilania|reboot: Power down", czas=60))
    koniec(wylacz=False)
if tryb == "usun":
    sprawdz("dysk z Windowsem i K1: mapa EFI, MSR, Windows, K1-EFI 3 GiB, K1-DANE, odzyskiwanie",
            w and w[1] == "tak" and re.fullmatch(r"2:100 3:16 4:1500B 9:3072 10:19386 5:500( 0:\d+)?", w[4]), str(w))
    if not w: koniec()
    q.zrzut("6-lista-z-k1")
    m = gdzie(w, (px, py))  # "Zainstaluj od nowa"
    sprawdz("„Gdzie zainstalować K1?” przy dysku z K1 i Windowsem: od nowa w miejscu K1, usuń K1, cały dysk",
            m and m.group(2) == "2" and int(m.group(3)) == OD and m.group(6) == "3", m.group(0) if m else "brak")
    if not m: koniec()
    q.zrzut("7-gdzie-k1")
    klik(ox + int(m.group(7)), oy + int(m.group(8)) + int(m.group(9)))  # the 2nd place: "Usuń K1 z tego dysku"
    sprawdz("wybrano „Usuń K1 z tego dysku”", czekaj(r"K1-INSTALACJA: gdzie: wybrano 2 \(cel 3\)", czas=10))
    n = q.ile(POTW)
    klik(ox + int(m.group(10)), oy + int(m.group(11)))  # Dalej
    p_ = czekaj(POTW, od=n, czas=10)
    if not p_ or p_.group(6) != "3": sprawdz("ekran „Usunąć K1 z tego dysku?”", False); koniec()
    q.zrzut("8-usun")
    monitor("sendkey u", "sendkey s", "sendkey u", "sendkey alt_r-n")
    klik(ox + int(p_.group(2)), oy + int(p_.group(3)))  # "Usuń K1"
    sprawdz("potwierdzono usuwanie K1", czekaj(rf"K1-INSTALACJA: potwierdzono: usuwanie K1 na dysku {w[0]} \(od {OD} MiB\)", czas=10))
    sprawdz("nadzorca: skarbiec oddał K1-DANE tego dysku przed zapisem (dane były otwarte)",
            czekaj(r"K1-NADZORCA: instalator: skarbiec oddał partycję", czas=60))
    sprawdz("program zapisujący: K1 usunięty z dysku (przez okno zapisu)",
            czekaj(r"K1-NADZORCA: instalator: usuwanie K1 z dysku — \w+, okno zapisu: części 3", czas=60)
            and czekaj(r"K1-INSTALATOR: gotowe: K1 usunięty z dysku", czas=300))
    sprawdz("wpis „Kons K1” tego dysku usunięty", czekaj(r"K1-NADZORCA: wpis startowy: usunięte wpisy „Kons K1” tego dysku: 1", czas=30))
    sprawdz("okno: „Gotowe” — K1 usunięty", czekaj(r"K1-INSTALACJA: usunięto K1 z dysku", czas=20))
    q.zrzut("9-usuniety")
    klik(px, py)  # Wyłącz komputer
    sprawdz("„Wyłącz komputer” wyłącza system", czekaj(r"K1: wyłączanie zasilania|reboot: Power down", czas=60))
    koniec(wylacz=False)

# "obok": the maps
sprawdz("nadzorca: mapę przeczytał program zapisujący, nadzorca ją sprawdził",
        "K1-NADZORCA: instalator: mapa dysków sprawdzona" in tekst() and "K1-INSTALATOR: mapa: dysk " in tekst())
mm = dyski.get(MALY_MIB)
sprawdz("mapa dysku z Windowsem: EFI 100, MSR 16, Windows 1500 MiB z BitLockerem, wolne 22458, odzyskiwanie 500",
        w and w[2] == 2 and re.fullmatch(r"2:100 3:16 4:1500B 0:22458 5:500( 0:\d+)?", w[4]), str(w))
sprawdz("mapa małego Windowsa: wolne 7574 MiB", mm and re.fullmatch(r"2:100 3:16 4:4096B 0:7574 5:500( 0:\d+)?", mm[4]), str(mm))
sprawdz("NEGATYWNY: obie kopie nagłówka GPT zepsute — „uszkodzona tablica”, bez części",
        dyski.get(1024) and dyski[1024][2:5] == (4, 0, ""), str(dyski.get(1024)))
sprawdz("NEGATYWNY: partycje nachodzą na siebie — „uszkodzona tablica”, bez części",
        dyski.get(2048) and dyski[2048][2:5] == (4, 0, ""), str(dyski.get(2048)))
q.zrzut("1-lista")
if not (w and mm): koniec()

m = gdzie(mm, (px, py))
sprawdz("NEGATYWNY: mały Windows — „Obok” wyszarzone (7574 MiB, potrzeba 16 GiB), podświetlony „Cały dysk”",
        m and m.group(2) == "1" and int(m.group(4)) < 16384 and m.group(6) == "2", m.group(0) if m else "brak")
if not m: koniec()
klik(ox + int(m.group(7)), oy + int(m.group(8)))  # the greyed place
sprawdz("NEGATYWNY: kliknięcie wyszarzonego „Obok” nic nie wybiera", cisza(r"gdzie: wybrano", 3))
q.zrzut("2-za-malo")
klik(ox + int(m.group(12)), oy + int(m.group(13)))  # Wróć

m = gdzie(w, (px, py))
sprawdz("„Gdzie zainstalować K1?” przy Windowsie: obok w wolnym miejscu (22458 MiB, BitLocker) albo cały dysk",
        m and m.group(2) == "1" and int(m.group(3)) == OD and m.group(4) == "22458" and m.group(5) == "1" and m.group(6) == "2",
        m.group(0) if m else "brak")
if not m: koniec()
q.zrzut("3-gdzie")
n = q.ile(OBOK)
klik(ox + int(m.group(10)), oy + int(m.group(11)))  # Dalej
b = czekaj(OBOK, od=n, czas=10)
sprawdz("ekran „K1 obok innych systemów” (bez wpisywania USUŃ)", b and int(b.group(1)) == w[0], b.group(0) if b else "brak")
if not b: koniec()
q.zrzut("4-obok")
klik(ox + int(b.group(2)), oy + int(b.group(3)))
sprawdz("przełącznik „Uruchamiaj K1 domyślnie” włączony (D1; domyślnie wyłączony)",
        czekaj(r"K1-INSTALACJA: przełącznik „Uruchamiaj K1 domyślnie”: włączony", czas=10))
klik(ox + int(b.group(4)), oy + int(b.group(5)))  # Zainstaluj
sprawdz("potwierdzono: instalacja obok, K1 domyślnie",
        czekaj(rf"K1-INSTALACJA: potwierdzono: instalacja na dysku {w[0]} \(od {OD} MiB, K1 domyślnie\)", czas=10))
sprawdz("nadzorca: okno zapisu — urządzenie device-mapper z trzech części",
        czekaj(rf"K1-NADZORCA: instalator: instalacja obok innego systemu — \w+, okno zapisu: części 3 \(od {OD} MiB\)", czas=30))
sprawdz("program zapisujący: K1 obok innego systemu (inne partycje nietknięte)",
        czekaj(r"K1-INSTALATOR: gotowe: K1 zainstalowany obok innego systemu", czas=600))
e = czekaj(r"K1-NADZORCA: wpis startowy: Boot([0-9A-F]{4}) „Kons K1” → \w+5 \(partycja 5, od 3311616\), "
           r"pierwszy w kolejności startu", czas=30)
sprawdz("wpis startowy „Kons K1” → K1-EFI (partycja 5), pierwszy w kolejności startu (przełącznik włączony)", e,
        e.group(0) if e else "brak")
sprawdz("okno: „Gotowe”, wpis zapisany", czekaj(r"K1-INSTALACJA: wpis startowy „Kons K1”: zapisany", czas=20))
if e:
    open(WPIS, "w").write(e.group(1))
q.zrzut("5-gotowe")
klik(px, py)  # Wyłącz komputer
sprawdz("„Wyłącz komputer” wyłącza system", czekaj(r"K1: wyłączanie zasilania|reboot: Power down", czas=60))
koniec(wylacz=False)
PY
    zamknij_qemu "$MON" $QPID
}

dysk() { echo "-drive if=none,id=$1,file=$2,format=raw -device ide-hd,bus=ide.$3,drive=$1"; }
zmienne() { virt-fw-vars --input "$1" --print -v 2>/dev/null; }
kolejnosc() { printf '%s\n' "$1" | sed -n 's/.*boot order: *//p' | tr 'a-f' 'A-F'; }
# The owner picks the stick in the boot menu (F12): entry $2 (four hex digits) of the variables $1 moves to the end of
# BootOrder — with it first, OVMF starts K1 from the disk and not from the stick of the bootindex
na_koniec() {
    virt-fw-vars --input "$1" --output-json "$TESTY/obok-zmienne.json" >/dev/null 2>&1 || return 1
    python3 -I - "$TESTY/obok-zmienne.json" "$2" <<'PY' || return 1
import json, sys
p, nr = sys.argv[1], int(sys.argv[2], 16)
d = json.load(open(p))
v = [x for x in d["variables"] if x["name"] == "BootOrder"][0]
b = bytes.fromhex(v["data"])
k = [int.from_bytes(b[i:i + 2], "little") for i in range(0, len(b), 2)]
k = [x for x in k if x != nr] + [nr]
v["data"] = b"".join(x.to_bytes(2, "little") for x in k).hex()
d["variables"] = [v]
json.dump(d, open(p, "w"))
PY
    virt-fw-vars --input "$1" --output "$1.nowe" --set-json "$TESTY/obok-zmienne.json" >/dev/null 2>&1 && mv "$1.nowe" "$1"
}
nietkniete() { # $1 = when
    if [ "$(sumy "$WIN")" = "$WIN_SUMY" ]; then echo "  [OK]    $1: sektor 0 i partycje Windowsa bajt w bajt (sha256)"
    else echo "  [BŁĄD]  $1: zmieniona partycja Windowsa albo sektor 0"; r=1; fi
}

uruchom obok 1-obok --pendrive "$PEN" --zmienne-uefi "$ZM" \
    --qemu "$(dysk win "$WIN" 0) $(dysk maly "$MALY" 1) $(dysk uszk "$USZK" 2) $(dysk nakl "$NAKL" 3)"
if [ "$(suma)" = "$PRZED" ]; then echo "  [OK]    mały Windows i dyski z uszkodzonymi tablicami nietknięte (sha256)"
else echo "  [BŁĄD]  instalacja zmieniła inny dysk"; r=1; fi
nietkniete "po instalacji obok"
TAB=$(sfdisk -d "$WIN" 2>/dev/null)
if [ "$(printf '%s\n' "$TAB" | grep 'img[1-4] :')" = "$(grep 'img[1-4] :' "$TESTY/obok-uklad.txt")" ] \
    && printf '%s\n' "$TAB" | grep -q 'img5 : start= *3311616, size= *6291456, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B.*name="K1-EFI"' \
    && printf '%s\n' "$TAB" | grep -q 'img6 : start= *9603072, size= *39702528, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4.*name="K1-DANE"' \
    && sfdisk --verify "$WIN" >/dev/null 2>&1; then
    echo "  [OK]    tablica: wpisy 1–4 bez zmian, K1-EFI 3 GiB i K1-DANE w wolnym miejscu (sfdisk --verify)"
else echo "  [BŁĄD]  tablica dysku z Windowsem nie taka, jak trzeba"; printf '%s\n' "$TAB"; r=1; fi
NR=$(cat "$TESTY/obok-wpis.txt" 2>/dev/null || echo brak)
ZMIENNE=$(zmienne "$ZM")
if printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot$NR " | grep -q 'title="Kons K1".*BOOTX64.EFI' \
    && kolejnosc "$ZMIENNE" | grep -q "^$NR"; then
    echo "  [OK]    zmienne UEFI: Boot$NR „Kons K1” → \\EFI\\BOOT\\BOOTX64.EFI, pierwszy w BootOrder ($(kolejnosc "$ZMIENNE"))"
else echo "  [BŁĄD]  zmienne UEFI bez wpisu „Kons K1” na początku BootOrder"; printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot"; r=1; fi

uruchom z-wpisu 2-z-wpisu --dysk-uefi "$WIN" --kolejnosc-uefi --zmienne-uefi "$ZM" --qemu "$(dysk pen "$PEN" 1)"
nietkniete "po starcie K1 z dysku z Windowsem"

uruchom odtworzenie 3-odtworzenie --dysk-uefi "$WIN" --zmienne-uefi "$ZM2"
NR2=$(cat "$TESTY/obok-wpis.txt2" 2>/dev/null || echo brak)
ZMIENNE=$(zmienne "$ZM2")
if printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot$NR2 " | grep -q 'title="Kons K1"' && kolejnosc "$ZMIENNE" | grep -q "$NR2\$"; then
    echo "  [OK]    zmienne UEFI: odtworzony Boot$NR2 „Kons K1” na końcu BootOrder ($(kolejnosc "$ZMIENNE"))"
else echo "  [BŁĄD]  zmienne UEFI: wpis nie odtworzony na końcu BootOrder"; r=1; fi

na_koniec "$ZM" "$NR" || { echo "  [BŁĄD]  zmienne UEFI: wpis Boot$NR nie przeniesiony na koniec"; r=1; }
uruchom usun 4-usun --pendrive "$PEN" --zmienne-uefi "$ZM" --qemu "$(dysk win "$WIN" 0)"
nietkniete "po usunięciu K1"
if [ "$(tablica "$WIN")" = "$WIN_TABLICA" ]; then echo "  [OK]    tablica partycji (obie kopie) bajt w bajt taka jak przed instalacją"
else echo "  [BŁĄD]  tablica partycji po usunięciu K1 inna niż przed instalacją"; sfdisk -d "$WIN"; r=1; fi
ZMIENNE=$(zmienne "$ZM")
if ! printf '%s\n' "$ZMIENNE" | grep -q 'title="Kons K1"' && ! kolejnosc "$ZMIENNE" | grep -q "$NR"; then
    echo "  [OK]    zmienne UEFI: wpisu „Kons K1” nie ma, BootOrder bez Boot$NR ($(kolejnosc "$ZMIENNE"))"
else echo "  [BŁĄD]  wpis „Kons K1” został w zmiennych UEFI"; printf '%s\n' "$ZMIENNE" | grep -A1 "name=Boot"; r=1; fi

uruchom partycja 5-partycja --pendrive "$PEN" --zmienne-uefi "$ZM3" --qemu "$(dysk nowyk "$NOWYK" 0)"
if [ "$(sumy "$NOWYK" "$TESTY/obok-uklad-nowyk.txt")" = "$NOWYK_SUMY" ]; then
    echo "  [OK]    po instalacji w partycji: sektor 0 i partycje EFI, MSR, Windows, odzyskiwanie bajt w bajt (sha256)"
else echo "  [BŁĄD]  instalacja w partycji zmieniła Windows, inną partycję albo sektor 0"; r=1; fi
TAB=$(sfdisk -d "$NOWYK" 2>/dev/null)
if [ "$(printf '%s\n' "$TAB" | grep 'img[1235] :')" = "$(grep 'img[1235] :' "$TESTY/obok-uklad-nowyk.txt")" ] \
    && printf '%s\n' "$TAB" | grep -q 'img4 : start= *35055616, size= *6291456, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B.*name="K1-EFI"' \
    && printf '%s\n' "$TAB" | grep -q 'img6 : start= *41347072, size= *33124352, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4.*name="K1-DANE"' \
    && sfdisk --verify "$NOWYK" >/dev/null 2>&1; then
    echo "  [OK]    tablica: wpisy 1–3 i 5 bez zmian, K1-EFI we wpisie 4 (gdzie był „Nowy K”), K1-DANE do odzyskiwania"
else echo "  [BŁĄD]  tablica dysku z „Nowym K” nie taka, jak trzeba"; printf '%s\n' "$TAB"; r=1; fi

rm -f "$PEN" "$WIN" "$MALY" "$USZK" "$NAKL" "$ZM" "$ZM2" "$NOWYK" "$ZM3"
if [ $r -eq 0 ]; then info "obok: wszystko zaliczone (zrzuty: $TESTY/obok-*.png)"; else echo "[k1] obok: BŁĄD (logi: $TESTY/obok-*.log)"; fi
exit $r
