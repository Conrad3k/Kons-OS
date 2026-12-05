# K1 — the stand's scenario (0.15.0, the owner's decision B): an application's own top bar hidden by the compositor.
# The stand's Electron page is frameless as Discord's, with its own 32 px bar (#1e1f22). With K1_UKRYJ_PASEK=32 (gosc
# passes it from the application's row, gosc/aplikacja.h) the main window is asked to be 32 px taller than the display
# and starts 32 px above it: the bar is never shown and never clicked, the page below it is where it was. Run:
# K1_UKRYJ_PASEK=32 K1_ELECTRON=<Electron> scripts/stanowisko.sh testy/stanowisko/pasek.py
P = int(os.environ.get("K1_UKRYJ_PASEK", "0"))


def tytul():
    log_f.flush()
    t = re.findall(r'set_title\("([^"]*)"', open(f"{praca}/firefox.log", errors="replace").read())
    return t[-1] if t else None


def czekaj(war, s=20):
    for _ in range(s * 10):
        if war():
            return True
        time.sleep(0.1)
    return False


def piksel(nazwa, x, y):  # (r, g, b) of the stand's screenshot (P6)
    d = open(f"{praca}/{nazwa}.ppm", "rb").read()
    pola, i = [0], 2  # after "P6"
    while len(pola) < 4:
        while d[i:i + 1].isspace():
            i += 1
        j = i
        while not d[j:j + 1].isspace():
            j += 1
        pola.append(int(d[i:j]))
        i = j
    o = i + 1 + (y * pola[1] + x) * 3
    return tuple(d[o:o + 3])


sprawdz("okno Electrona (tytuł strony)", czekaj(lambda: tytul() is not None))
sprawdz(f"kompozytor ukrywa {P} px", f"własny pasek aplikacji ukryty: {P} px" in open(f"{praca}/kompozytor.log").read())
log_f.flush()
k = re.findall(r'xdg_toplevel#\d+\.configure\((\d+), (\d+)', open(f"{praca}/firefox.log", errors="replace").read())
sprawdz(f"okno ma wysokość ekranu + {P} ({k[-1] if k else None})", bool(k) and int(k[-1][1]) == H + P)
zrzut("pasek")
czekaj(lambda: os.path.exists(f"{praca}/zrzut.ppm") or os.path.exists(f"{praca}/pasek.ppm"))
if not os.path.exists(f"{praca}/pasek.ppm"):  # drawn after zrzut() gave up waiting
    time.sleep(0.2)
    os.replace(f"{praca}/zrzut.ppm", f"{praca}/pasek.ppm")
g = piksel("pasek", W // 2, 4)
sprawdz(f"u góry ekranu strona, nie pasek aplikacji ({g})", g == (0x31, 0x33, 0x38))
klik(200, 86 - P)  # the text field: 40 px under the bar on the page
pisz("k1test")
sprawdz("pole strony tam, gdzie było (pisanie dochodzi)", czekaj(lambda: tytul() == "tekst k1test"))
