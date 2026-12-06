#!/bin/sh
# Test 0.17.5 (ADR 0084; powtarzalny): MUZYKA — aplikacja Muzyka, dekoder muzyki w klatce i usługa dźwięku, z kartą
# Intel HD Audio w QEMU, której dźwięk QEMU zapisuje do pliku WAV (jak test-dzwiek.sh). Dysk K1-DANE (testy/host/
# notatki_w_plikach.c, tryb --muzyka) ma w folderze Muzyka cztery utwory: ton 1 kHz w WAV 24 bity / 96 kHz z tagami RIFF
# INFO (Hi-Res Lossless), FLAC 24 bity / 96 kHz i MP3 z korpusu testów na hoście (testy/host/korpus-muzyka) oraz
# uszkodzony FLAC (nagłówek prawdziwy, dalej śmieci). Skrypt otwiera Muzykę z menu Start (opis ekranu, dysk „k1-test-opis”):
# biblioteka — 4 utwory, wszystkie opisane (dekoder po kolei w trybie OPIS), albumy i wiersze w opisie ekranu;
# NEGATYWNY: uszkodzony plik — komunikat w oknie, dekoder kończy się, Muzyka żyje; ton — „gra: … Hi-Res Lossless”,
# pauza (Spacja) i „gra dalej”, koniec utworu. Potem plik WAV: ton 1 kHz, razem ok. 20 s (z przerwą pauzy), żadnej
# innej częstotliwości. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
WAV=$TESTY/muzyka.wav
mkdir -p "$TESTY"
rm -f "$TESTY"/muzyka-*.png "$TESTY/muzyka.log" "$TESTY/muzyka.sock" "$WAV"
r=0

cat > "$K1_BUDOWA/muzyka.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
q = Maszyna(log, mon, out, limit, "muzyka")
M = "Muzyka"

if not q.sprawdz("pulpit gotowy, opis ekranu", q.czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.5) and
                 q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
q.sprawdz("usługa dźwięku ma kartę", q.czekaj(r"K1-DZWIEK: karta \d+, urządzenie \d+: odtwarzanie", czas=60))
# Kons Spatial Audio is on from the start (0.13.0): the tone stays 1 kHz through it — the file is checked by frequency
q.klik(*q.srodek(q.czekaj_na_element("Pasek", "Start", czas=20)))
q.czekaj_na_element("Menu Start", "Wyłącz", czas=20)
q.sprawdz("menu Start: „Muzyka”", q.przewin_do("Menu Start", M))
q.klik_w("Menu Start", M)
q.sprawdz("Muzyka otwarta: kanał do skarbca, do usługi dźwięku",
          q.czekaj_na_element(M, "Otwórz…", czas=120) and q.czekaj(r"K1-MUZYKA: dźwięk: kanał do usługi dźwięku", czas=60))
b = q.czekaj(r"K1-MUZYKA: biblioteka: 4 utwory \(4 opisanych\)", czas=180)
q.sprawdz("biblioteka: 4 utwory, wszystkie opisane przez dekoder (OPIS, po kolei)", b,
          " ‖ ".join(re.findall(r"K1-MUZYKA: biblioteka: [^\n]*", q.tekst())[-3:]))
q.sprawdz("dekoder muzyki: jeden proces na utwór (4 opisy), każdy kończy się sam (kod 0)",
          q.ile(r"K1-DEKODER_MUZYKI: Muzyka [^:]+: opis") == 4 and
          q.ile(r"K1-NADZORCA: dekoder_muzyki zakończył pracę, kod 0") >= 4 and
          q.ile(r"K1-NADZORCA: dekoder_muzyki zakończył pracę, kod [1-9]") == 0)
# The order (kolejnosc.c): "Kons K1" (the tone) < "Nieznany wykonawca" (the damaged file) < "Zespół K1" (the corpus)
q.sprawdz("albumy i utwory w opisie ekranu (3 albumy, 4 wiersze)",
          q.czekaj_na(lambda: all(q.element(M, f"album {i}") for i in (1, 2, 3)) and
                      all(q.element(M, f"utwór {i}") for i in (1, 2, 3, 4)), czas=30))
q.zrzut("biblioteka", gdy=lambda w, h, px: True)

n = q.ile(r"K1-MUZYKA: błąd utworu")
q.klik_w(M, "utwór 2")
q.sprawdz("NEGATYWNY: uszkodzony FLAC — „błąd utworu”, Muzyka żyje",
          q.czekaj(r"K1-MUZYKA: gra: utwór 2 z 4 \(Muzyka FLAC", czas=30) and
          q.czekaj(r"K1-MUZYKA: błąd utworu", od=n, czas=120) and
          q.czekaj(r"K1-DEKODER_MUZYKI: Muzyka FLAC: nie da się odczytać", czas=10) and q.element(M, "Otwórz…"))
q.zrzut("blad", gdy=lambda w, h, px: True)

q.klik_w(M, "utwór 1")
q.sprawdz("ton: WAV 24 bity / 96 kHz — plakietka „Hi-Res Lossless”",
          q.czekaj(r"K1-MUZYKA: gra: utwór 1 z 4 \(Muzyka WAV, Hi-Res Lossless\)", czas=30))
# the tone is 20 s: the pause comes at once after the start (with KVM a 4 s tone ended before the Space — CI, 0.17.5);
# the decoder goes on while it is paused
q.sprawdz("gra od pierwszej części", q.czekaj(r"K1-MUZYKA: gra: start", czas=120))
q.sprawdz("przycisk „Wstrzymaj” w odtwarzaczu", q.czekaj_na_element(M, "Wstrzymaj", czas=30))
q.zrzut("gra", gdy=lambda w, h, px: True)
n = q.ile(r"K1-MUZYKA: pauza")
q.pisz("spc")
q.sprawdz("Spacja: pauza, „Odtwórz”", q.czekaj(r"K1-MUZYKA: pauza", od=n, czas=30) and
          q.czekaj_na_element(M, "Odtwórz", czas=30))
q.sprawdz("dekoder: całość w częściach (także w pauzie)",
          q.czekaj(r"K1-MUZYKA: zdekodowano: 20 s w \d+ częściach", czas=120))
q.klik_w(M, "Odtwórz")
q.sprawdz("„Odtwórz”: gra dalej", q.czekaj(r"K1-MUZYKA: gra dalej", czas=30))
q.sprawdz("koniec utworu (ton do końca), dekoder kończy się kodem 0",
          q.czekaj(r"K1-MUZYKA: koniec utworu", czas=120) and
          q.ile(r"K1-NADZORCA: dekoder_muzyki zakończył pracę, kod [1-9]") == 0)
q.czysty_log()
q.koniec()
PY

[ -x "$K1_BUDOWA/obj/notatki_w_plikach" ] || make -C "$K1_REPO" -s "$K1_BUDOWA/obj/notatki_w_plikach" >/dev/null
UTWORY=$TESTY/muzyka-utwory
rm -rf "$UTWORY"; mkdir -p "$UTWORY"
cp "$K1_REPO/testy/host/korpus-muzyka/proba.flac" "$K1_REPO/testy/host/korpus-muzyka/proba.mp3" "$UTWORY/"
python3 -I - "$UTWORY" <<'PY'
import math, os, random, struct, sys
d = sys.argv[1]


def info(*pola):
    b = b"INFO"
    for k, v in pola:
        t = v.encode() + b"\0"
        t += b"\0" * (len(t) % 2)
        b += k + struct.pack("<I", len(t)) + t
    return b"LIST" + struct.pack("<I", len(b)) + b


# the tone: 1 kHz at a half of the full scale, 24 bits, 96 kHz, stereo, 20 s — Hi-Res Lossless
czest, n = 96000, 20 * 96000
probki = bytearray()
for i in range(n):
    v = int(round(0.5 * 8388607 * math.sin(2 * math.pi * 1000 * i / czest)))
    s = struct.pack("<i", v)[:3]
    probki += s + s
fmt = struct.pack("<HHIIHH", 1, 2, czest, czest * 6, 6, 24)
tagi = info((b"INAM", "Ton 1 kHz"), (b"IART", "Kons K1"), (b"IPRD", "Próby dźwięku"), (b"ITRK", "1"))
tresc = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + tagi + b"data" + struct.pack("<I", len(probki)) + probki
open(os.path.join(d, "ton.wav"), "wb").write(b"RIFF" + struct.pack("<I", len(tresc)) + tresc)
# damaged: the FLAC's own header (its STREAMINFO, made the last block: no tags), then bytes of nothing (fixed: the same
# every run)
naglowek = bytearray(open(os.path.join(d, "proba.flac"), "rb").read()[:42])
naglowek[4] |= 0x80
random.seed(17)
open(os.path.join(d, "uszkodzony.flac"), "wb").write(bytes(naglowek) + bytes(random.randrange(256) for _ in range(60000)))
PY
DANE=$TESTY/muzyka-dane.img
rm -f "$DANE.czesc"; truncate -s $((120000 * 512)) "$DANE.czesc"
"$K1_BUDOWA/obj/notatki_w_plikach" "$DANE.czesc" --muzyka "$UTWORY/ton.wav" "$UTWORY/uszkodzony.flac" "$UTWORY/proba.flac" \
    "$UTWORY/proba.mp3" >/dev/null || { echo "[k1] muzyka: nie da się zapisać dysku K1-DANE"; exit 1; }
dd if=/dev/zero of="$DANE" bs=1M count=64 status=none
printf 'label: gpt\nstart=2048, size=120000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if="$DANE.czesc" of="$DANE" bs=512 seek=2048 conv=notrunc status=none; rm -f "$DANE.czesc"

info "test muzyki: QEMU z kartą Intel HD Audio, dźwięk do pliku WAV, cztery utwory w skarbcu"
ZNAK=$TESTY/muzyka-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
SPRZET="-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e"
SPRZET="$SPRZET -drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0"
SPRZET="$SPRZET -audiodev wav,id=dz,path=$WAV,out.frequency=48000,out.channels=2,out.format=s16"
SPRZET="$SPRZET -device ich9-intel-hda,id=hda -device hda-output,audiodev=dz,bus=hda.0"
"$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/muzyka.log" --monitor "$TESTY/muzyka.sock" --czas "$CZAS" \
    --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$SPRZET" &
QPID=$!
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/muzyka.py" "$TESTY/muzyka.log" "$TESTY/muzyka.sock" "$TESTY" "$CZAS" || r=1
zamknij_qemu "$TESTY/muzyka.sock" $QPID

info "test muzyki: plik WAV — co zagrała karta"
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$WAV" <<'PY' || r=1
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1dzwiek import probki, dzwieki, czestotliwosc, CZESTOTLIWOSC
s = probki(sys.argv[1])
czesci = dzwieki(s) if s else []
dlugosc = sum(z - a for a, z in czesci) / CZESTOTLIWOSC
f = [czestotliwosc(s[a:z]) for a, z in czesci]
ok = s is not None and 19.6 <= dlugosc <= 20.4 and len(czesci) >= 1 and all(abs(x - 1000) <= 10 for x in f)
print(f"  [{'OK' if ok else 'BŁĄD'}]{'    ' if ok else '  '}ton 1 kHz z Muzyki: {len(czesci)} części, razem {dlugosc:.2f} s, "
      f"częstotliwości {', '.join(f'{x:.0f} Hz' for x in f)}")
sys.exit(0 if ok else 1)
PY
if [ $r -eq 0 ]; then
    info "muzyka: OK"
else
    echo "[k1] muzyka: BŁĄD — log $TESTY/muzyka.log, plik $WAV"
fi
exit $r
