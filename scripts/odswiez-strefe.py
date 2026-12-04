#!/usr/bin/env python3
# Odświeża tabele pakietów obrazów stref (0.10.0 krok 2, ADR 0043; od 0.14.0 krok 1, ADR 0066 — dwie tabele):
#   strefy/baza.txt         — obraz bazowy: biblioteki, których potrzebuje każda aplikacja w strefie (GTK, dźwięk,
#                             czcionki, curl i certyfikaty dla strefy pobierania, libdrm/libva dla naszej Mesy i FFmpeg);
#   strefy/przegladarka.txt — warstwa przeglądarki: Firefox i to, czego z jego zależności nie ma w bazie.
#
#   python3 -I scripts/odswiez-strefe.py            — najnowsze wersje z Debiana 13 (trixie, -updates, -security)
#   … --bledy-aplikacji PLIK                         — (robot, 0.14.0 krok 2b) błąd tabeli aplikacji ze Sklepu nie
#                                                      przerywa reszty: jej tabela zostaje, błąd trafia do PLIKU
#   … --aplikacje                                    — same nazwy tabel aplikacji ze Sklepu (po jednej w wierszu)
#
# Łańcuch zaufania: InRelease każdej gałęzi sprawdza gpgv kluczami Debiana 13 z repo (strefy/klucze/debian-trixie.gpg,
# skąd są — strefy/README.md); spis pakietów (Packages.xz) — sumą SHA-256 z podpisanego InRelease; każdy pakiet — sumą
# z tabeli (scripts/zbuduj-strefe.sh). Zależności: pierwsza możliwa z alternatyw, bez wersji (bierzemy najnowsze);
# zależność, która jest już w obrazie bazowym, nie trafia do warstwy (warstwa leży na bazie: gosc/warstwa.c).
# Wynik zmienia się tylko, gdy Debian wyda nowe wersje — wtedy nowa wersja K1 (PATCH, poprawki przeglądarki).
import lzma, os, re, subprocess, sys, tempfile, time, urllib.request, hashlib

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KLUCZE = os.path.join(REPO, "strefy", "klucze", "debian-trixie.gpg")
GALEZIE = [("debian", "https://deb.debian.org/debian", "trixie"),
           ("debian", "https://deb.debian.org/debian", "trixie-updates"),
           ("debian-security", "https://security.debian.org/debian-security", "trixie-security")]
# Obrazy w kolejności: najpierw baza, potem warstwy na niej. (nazwa, korzenie, opis w nagłówku tabeli)
# Baza: dane lokalizacji C.UTF-8 (libc-bin); od 0.10.5 (ADR 0046) curl i zaufane certyfikaty — strefa pobierania
# aktualizacji (sama baza, inny program startowy: gosc/pobieranie.c); od 0.10.9 krok 6 libdrm2 — dla naszej Mesy (szybka
# grafika: scripts/zbuduj-mese.sh; sama Mesa nie jest z Debiana); od 0.13.2 krok 2 libva2 i libva-drm2 — dla naszego
# FFmpeg i sterownika VA strefy (ADR 0063); od 0.14.0 krok 1 (ADR 0066) to, czego okno aplikacji GTK potrzebuje od
# systemu (GTK 3, dźwięk ALSA, D-Bus jako biblioteka, X11/XCB dla GTK, fontconfig z czcionkami); od 0.14.8 krok 5
# libelf1t64 — dla sterownika radeonsi naszej Mesy (karty AMD, ADR 0079).
# Przeglądarka: Firefox ESR i jego polski interfejs.
OBRAZY = [("baza", ["libc-bin", "curl", "ca-certificates", "libdrm2", "libelf1t64", "libva2", "libva-drm2",
                    "libgtk-3-0t64", "libasound2t64", "libdbus-1-3", "libx11-xcb1", "libxcb-shm0", "libxcomposite1",
                    "libxdamage1", "libxext6", "libxfixes3", "libxrandr2", "fontconfig"],
           "obrazu bazowego stref (0.14.0 krok 1, ADR 0066)"),
          ("przegladarka", ["firefox-esr", "firefox-esr-l10n-pl"],
           "warstwy przeglądarki na obrazie bazowym (0.10.0 krok 2, ADR 0043; warstwa od 0.14.0 krok 1, ADR 0066)")]
# 0.14.0 krok 2b (ADR 0066 pkt 6): warstwy aplikacji ze Sklepu — (nazwa = obraz z wiersza K1_STREFY, korzenie, opis); każda
# leży na samej bazie (nie na przeglądarce), więc z jej zależności odpada tylko to, co jest w bazie. Pierwsza — Discord
# (krok 3). Robot odświeża je razem z bazą; błąd jednej (np. pakiet zniknął z Debiana) nie zatrzymuje jądra, bazy ani
# przeglądarki — robot zakłada Issue z nazwą aplikacji (ADR 0064 pkt 6), a jej tabela zostaje.
# Discord (0.14.0 krok 3, ADR 0070): biblioteki Electrona spoza bazy (NSS — sprawdzone `readelf -d` na Electronie 37),
# i te, które wymienia pakiet .deb Discorda (libxss1, libxtst6, libnotify4); samego Discorda w warstwie nie ma (ADR 0064
# pkt 5) — pobiera go program startowy w strefie (gosc/aplikacja.c).
APLIKACJE = [("discord", ["libnss3", "libxss1", "libxtst6", "libnotify4"],
              "warstwy Discorda na obrazie bazowym — biblioteki bez samego Discorda (0.14.0 krok 3, ADR 0070)")]
# Czego nie bierzemy, choć pakiety tego chcą: demony i narzędzia systemu (w strefie nie ma init-u Debiana ani
# instalatora pakietów), powłoka i narzędzia, które jej używają (S14: strefa bez powłoki).
POMIN = {"debconf", "dpkg", "perl-base", "systemd", "systemd-sysv", "dbus", "dbus-user-session", "dbus-bin",
         "dbus-daemon", "dbus-system-bus-common", "dbus-session-bus-common", "libpam-systemd", "procps", "adduser",
         "base-files", "gawk", "mawk", "debianutils", "dash", "bash", "coreutils", "libc-dev-bin", "sensible-utils",
         "init-system-helpers", "passwd", "login",
         "openssl",  # ca-certificates wants it only for its script (the bundle is made by zbuduj-strefe.sh)
         "x11-common", "lsb-base", "sysvinit-utils"}  # 0.14.0 step 3: libxss1/libxtst6 want them only for X11's scripts


def pobierz(url):
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read()


def podpisane(dane):
    """The verified text of an InRelease (gpgv with Debian 13's keys), or an exception."""
    with tempfile.TemporaryDirectory() as d:
        we, wy = os.path.join(d, "InRelease"), os.path.join(d, "tresc")
        open(we, "wb").write(dane)
        # gpgv ends with 2 when one of the signatures is by a key we do not keep (Debian 12's, still on Debian 13's
        # files): at least one good signature by Debian 13's keys and no bad one are enough — like apt.
        st = subprocess.run(["gpgv", "--status-fd", "1", "--keyring", KLUCZE, "--output", wy, we],
                            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout.split("\n")
        if not any(w.startswith("[GNUPG:] GOODSIG ") for w in st) or any(w.startswith("[GNUPG:] BADSIG ") for w in st):
            sys.exit("InRelease bez dobrego podpisu Debiana 13")
        return open(wy, encoding="utf-8").read()


def spis(adres, galaz):
    tresc = podpisane(pobierz(f"{adres}/dists/{galaz}/InRelease"))
    sekcja = tresc.split("\nSHA256:\n", 1)[1]
    for w in sekcja.splitlines():
        if not w.startswith(" "):
            break
        suma, rozmiar, nazwa = w.split()
        if nazwa == "main/binary-amd64/Packages.xz":
            dane = pobierz(f"{adres}/dists/{galaz}/main/binary-amd64/Packages.xz")
            if hashlib.sha256(dane).hexdigest() != suma or len(dane) != int(rozmiar):
                sys.exit(f"{galaz}: Packages.xz niezgodny z InRelease")
            return lzma.decompress(dane).decode("utf-8")
    sys.exit(f"{galaz}: brak main/binary-amd64/Packages.xz w InRelease")


def wpisy(tekst, archiwum):
    for blok in tekst.split("\n\n"):
        p, klucz = {}, None
        for w in blok.split("\n"):
            if w.startswith(" ") and klucz:
                p[klucz] += "\n" + w
            elif ":" in w:
                klucz, v = w.split(":", 1)
                p[klucz] = v.strip()
        if "Package" in p:
            p["_archiwum"] = archiwum
            yield p


def rozwiaz(pakiety, korzenie, juz):
    """The packages `korzenie` need, without those `juz` (an image below) has."""
    dostarcza = {}
    for n, p in pakiety.items():
        for d in p.get("Provides", "").split(","):
            d = d.strip().split(" ")[0]
            if d:
                dostarcza.setdefault(d, []).append(n)
    wybrane, kolejka = {}, list(korzenie)
    while kolejka:
        n = kolejka.pop(0)
        if n in wybrane or n in POMIN or n in juz:
            continue
        wybrane[n] = pakiety[n]
        for alt in (pakiety[n].get("Pre-Depends", "") + "," + pakiety[n].get("Depends", "")).split(","):
            if not alt.strip():
                continue
            wybor = None
            for a in alt.split("|"):
                a = re.sub(r"\(.*?\)|\[.*?\]|:any", "", a).strip()
                if a in POMIN:
                    wybor = ""
                    break
                if a in wybrane or a in juz or a in pakiety:
                    wybor = a
                    break
                if a in dostarcza:
                    wybor = sorted(dostarcza[a])[0]
                    break
            if wybor is None:
                sys.exit(f"brak zależności „{alt.strip()}” pakietu {n}")
            if wybor:
                kolejka.append(wybor)
    return wybrane


def zapisz(nazwa, opis, wybrane, chwila):
    tabela = os.path.join(REPO, "strefy", f"{nazwa}.txt")
    with open(tabela, "w", encoding="utf-8") as t:
        t.write(f"# Pakiety Debiana 13 {opis}. Nie edytuj ręcznie:\n"
                "# python3 -I scripts/odswiez-strefe.py. Budowa: scripts/zbuduj-strefe.sh (suma każdego pliku).\n"
                f"# migawka {chwila} (zapasowe źródło: snapshot.debian.org/archive/<archiwum>/{chwila}/)\n"
                "# pakiet wersja archiwum sha256 plik\n")
        for n in sorted(wybrane):
            p = wybrane[n]
            t.write(f"{n} {p['Version']} {p['_archiwum']} {p['SHA256']} {p['Filename']}\n")
    print(f"{nazwa}: {len(wybrane)} pakietów, {sum(int(p['Size']) for p in wybrane.values()) >> 20} MiB → {tabela}")


def main():
    if sys.argv[1:] == ["--aplikacje"]:
        for nazwa, _, _ in APLIKACJE:
            print(nazwa)
        return
    bledy = sys.argv[2] if sys.argv[1:2] == ["--bledy-aplikacji"] and len(sys.argv) == 3 else None
    pakiety = {}
    for archiwum, adres, galaz in GALEZIE:
        for p in wpisy(spis(adres, galaz), archiwum):
            pakiety[p["Package"]] = p
    chwila = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
    juz, baza = {}, {}
    for nazwa, korzenie, opis in OBRAZY:
        wybrane = rozwiaz(pakiety, korzenie, juz)
        zapisz(nazwa, opis, wybrane, chwila)
        juz.update(wybrane)
        if nazwa == "baza":
            baza = dict(wybrane)
    for nazwa, korzenie, opis in APLIKACJE:  # 0.14.0 step 2b: each on the base alone; an error keeps its table
        try:
            zapisz(nazwa, opis, rozwiaz(pakiety, korzenie, dict(baza)), chwila)
        except SystemExit as e:
            if bledy is None:
                raise
            with open(bledy, "a", encoding="utf-8") as b:
                b.write(f"{nazwa}\t{e}\n")
            print(f"{nazwa}: BŁĄD — {e} (tabela bez zmian)")


if __name__ == "__main__":
    main()
