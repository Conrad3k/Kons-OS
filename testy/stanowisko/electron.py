# K1 — the stand's scenario (0.14.0 step 3, T8): Electron (Discord's engine) in the zone's compositor — its window comes
# (Ozone/Wayland: what it asks the compositor for is in firefox.log, WAYLAND_DEBUG), a click and typed text reach the page
# (its title: xdg_toplevel.set_title), the context menu opens (an xdg_popup). Run: K1_ELECTRON=<Electron> scripts/stanowisko.sh
# testy/stanowisko/electron.py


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


zrzut("electron-start")
sprawdz("okno Electrona (tytuł strony)", czekaj(lambda: tytul() is not None))
klik(300, 250)
sprawdz("kliknięcie dochodzi do strony", czekaj(lambda: tytul() == "klik 1"))
klik(200, 86)
pisz("k1test")
sprawdz("pisanie dochodzi do pola", czekaj(lambda: tytul() == "tekst k1test"))
ev(EV_KEY, 0x111, 1)  # BTN_RIGHT
syn()
ev(EV_KEY, 0x111, 0)
syn()
sprawdz("menu kontekstowe (xdg_popup)", czekaj(lambda: "xdg_popup" in open(f"{praca}/firefox.log", errors="replace").read()))
zrzut("electron-menu")
