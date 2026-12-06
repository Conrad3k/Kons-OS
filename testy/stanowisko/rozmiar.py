# K1 — the host stand's scenario for 0.18.0 (the owner: "changing the size of the browser's window sometimes crashes
# the browser"): the display of the session changes size many times in a row — slowly as a person dragging the frame,
# then fast back and forth as maximising and restoring — while Firefox draws. Firefox must survive every change and
# take the last size. scripts/stanowisko.sh gives the compositor the list of changes (K1_EKRAN_POTEM) for this scenario.
# Run inside stanowisko.py (its functions).

ZMIANY = os.environ.get("K1_EKRAN_POTEM", "")
lista = [z.split("@") for z in ZMIANY.split(",") if "@" in z]
koniec_ms = max((int(t[:-2]) if t.endswith("ms") else int(t) * 1000) for _, t in lista) if lista else 0
ostatni = tuple(int(v) for v in lista[-1][0].split("x")) if lista else (W, H)


def log_kompozytora():
    log_k.flush()
    return open(f"{praca}/kompozytor.log", errors="replace").read()


def rozmiary_firefoksa():
    log_f.flush()
    return re.findall(r'xdg_toplevel#\d+\.configure\((\d+), (\d+)', open(f"{praca}/firefox.log", errors="replace").read())


sprawdz("lista zmian rozmiaru (K1_EKRAN_POTEM) jest", len(lista) >= 10)
klik(*SRODEK)
kolko(3)
# the changes go on in the compositor by themselves (its timer counts from its start); the pointer moves meanwhile
ile_zmian = lambda: len(re.findall(r"stanowisko: ekran \d+x\d+ \(zmiana", log_kompozytora()))
t0 = time.time()
while ile_zmian() < len(lista) and time.time() - t0 < koniec_ms / 1000 + 30 and ff.poll() is None:
    idz(200 + int(time.time() * 97) % 400, 200 + int(time.time() * 53) % 200)
    time.sleep(0.2)
time.sleep(8)
zmian = ile_zmian()
sprawdz(f"kompozytor zmienił rozmiar ekranu {zmian} z {len(lista)} razy", zmian == len(lista))
sprawdz(f"Firefox żyje po wszystkich zmianach (kod wyjścia: {ff.poll()})", ff.poll() is None)
r = rozmiary_firefoksa()
sprawdz(f"Firefox dostał ostatni rozmiar {ostatni[0]}x{ostatni[1]} (ostatni configure: {r[-1] if r else 'brak'})",
        r and tuple(int(v) for v in r[-1]) == ostatni)
kolko(-3)
time.sleep(2)
sprawdz("po zmianach strona dalej się przewija", przewinieto() is not None)
zrzut("rozmiar-koniec")
