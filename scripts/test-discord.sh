#!/bin/sh
# Test programu startowego Discorda (0.14.0 krok 3, ADR 0070; powtarzalny): obraz testowy z dyskami „k1-test-sklep” (test
# Sklepu w nadzorcy: serwer testowy, krótkie czekanie) i „k1-test-discord” (scenariusz programu testowego:
# testy/system/t_discord.c), pustą K1-DANE i kartą w sieci QEMU (router 10.0.2.2 = ten komputer). Serwer HTTPS na „routerze”
# udaje Sklep (katalog z warstwą Discorda, jak ją buduje wydanie — build/wynik/k1-sklep-discord.img) i discord.com: adres
# najnowszej paczki przekierowuje na …/<wersja>/Discord.tar.gz, a w paczce zamiast Discorda jest mały program
# (testy/strefa/discord_probny.c), który mówi kodem wyjścia, czy dostał argumenty i proxy jak Discord, i — wersja 2 —
# czy HTTP CONNECT przez przekaźnik strefy (127.0.0.1:1081) dochodzi przez łącznik K1 do serwera. Prawdziwego Discorda
# CI nie uruchamia (konto, internet — ADR 0064); sprawdza go stanowisko (scripts/stanowisko.sh) i właściciel na laptopie.
#   0. instalacja Discorda ze Sklepu (katalog, zwłoka — serwer przesuwa Date — pobranie warstwy do skarbca)
#   1. NEGATYWNE: pierwszy start bez odpowiedzi producenta — ekran startu „potrzebuje internetu”, program startowy
#      pyta znowu; potem serwer odpowiada: pobranie 1.0.1, start (kod 41)
#   2. ta sama wersja — bez pobierania (kod 41)
#   3. NEGATYWNE: paczka 1.0.3 z „..” w nazwie — odrzucona, zostaje 1.0.1 (kod 41)
#   4. NEGATYWNE: przekierowanie na obcy host — odrzucone, zostaje 1.0.1 (kod 41)
#   5. paczka 1.0.2 — pobrana, start, HTTP CONNECT przez przekaźnik i Raptor Bridge (kod 42)
#   6. bez odpowiedzi producenta — wersja z dysku 1.0.2 (kod 42)
#   7. (0.14.0 krok 4, ADR 0071, D5) Ustawienia → Aplikacje (opis ekranu, dysk „k1-test-opis”): karta Discorda ma
#      przełącznik „Mikrofon”, włączony po instalacji; kliknięcie go wyłącza (nadzorca zapamiętuje)
#   + w logu K1 żadnego adresu serwera (niezmiennik 8), K1 żyje.
# Poza pełnym kompletem (scripts/testy.sh, CI): test aplikacji ze Sklepu uruchamia czat, który nad nią pracuje (decyzja
# właściciela 2026-12-02 — AGENTS.md, „Środowisko i testy”). Bez KVM (emulacja QEMU, kontener) — ten sam scenariusz,
# wolniej (ok. 15 min). Dowody: build/testy/discord.log.
. "$(dirname "$0")/wspolne.sh"
serwer_8443 # the test server's port, one test at a time (wspolne.sh)
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-3600}
mkdir -p "$TESTY"; rm -f "$TESTY"/discord*
CMDLINE="$(cat "$K1_REPO/jadro/cmdline")"
OBRAZ=$K1_WYNIK/k1-sklep-discord.img
KATALOG=$K1_WYNIK/sklep-test-discord.bin
for f in "$OBRAZ" "$OBRAZ.linia" "$KATALOG" "$K1_WYNIK/rdzen-test.squashfs" "$K1_WYNIK/strefa-baza.img" \
    "$K1_BUDOWA/obj/discord-probny-1" "$K1_BUDOWA/obj/discord-probny-2"; do
    [ -f "$f" ] || blad "brak $f — najpierw scripts/zbuduj.sh"
done
command -v openssl >/dev/null || blad "brak openssl (certyfikat serwera testowego)"
EMULACJA=--emulacja
if [ -w /dev/kvm ] && grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested; then
    EMULACJA=
fi
ZNAK=$TESTY/discord-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
dd if=/dev/zero of="$TESTY/discord-opis.img" bs=1M count=1 status=none # 0.14.0 step 4: the screen's description
DANE=$TESTY/discord-dane.img
rm -f "$DANE"; truncate -s 260M "$DANE"
printf 'label: gpt\nstart=2048, size=524288, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -subj /CN=k1-test -days 2 \
    -keyout "$TESTY/discord-klucz.pem" -out "$TESTY/discord-cert.pem" 2>/dev/null || blad "certyfikat testowy"

cat > "$K1_BUDOWA/discord.py" <<'PY'
import http.server, io, os, re, ssl, subprocess, sys, tarfile, threading
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
repo, out, limit, cmdline, znak, dane_img, obraz, katalog, wersja, probny1, probny2 = sys.argv[1:12]
limit = float(limit)
emulacja = sys.argv[12:]
KATALOG = open(katalog, "rb").read()
OBRAZ = open(obraz, "rb").read()
SCIEZKA_KAT = "/latest/download/k1-sklep.bin"
SCIEZKA_OBR = f"/download/k1-v{wersja}/k1-sklep-discord.img"
NAJNOWSZA = "/discord/najnowsza"  # gosc/aplikacja_paczka.c: ADRES_TESTU + <obraz>/najnowsza


def paczka(program, zla=False):  # Discord.tar.gz as Discord makes it (GNU tar): its folder, the program, a file
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w:gz", format=tarfile.GNU_FORMAT) as t:
        def dodaj(nazwa, dane, tryb):
            i = tarfile.TarInfo(nazwa)
            i.size, i.mode, i.mtime = len(dane), tryb, 1764000000
            t.addfile(i, io.BytesIO(dane))
        d = tarfile.TarInfo("Discord/"); d.type, d.mode = tarfile.DIRTYPE, 0o755
        t.addfile(d)
        dodaj("Discord/discord", open(program, "rb").read(), 0o755)
        dodaj("Discord/launcher.conf", b'channel = "stable"\n', 0o644)
        if zla:
            dodaj("Discord/../poza", b"x", 0o644)
    return b.getvalue()


P1, P2, ZLA = paczka(probny1), paczka(probny2), paczka(probny2, zla=True)
# what discord.com answers at each question for the newest package (None: 404 — no answer), and the packages
ODP = ["404", "1.0.1",            # start 1: no answer, then (its question again 10 s later) 1.0.1
       "1.0.1",                   # start 2: the same
       "1.0.3",                   # start 3: a bad package (a version as any other — its file breaks the rules)
       "obcy",                    # start 4: a redirection to a host outside the row's
       "1.0.2",                   # start 5: a good one
       "404"]                     # start 6: no answer
dane = {"pytania": 0, "katalogi": 0, "przesun": 0, "paczki": [], "obrazy": 0}


class Serwer(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def date_time_string(self, timestamp=None):  # the header Date — K1 counts the Sklep's waiting by it
        import email.utils, time
        return email.utils.formatdate(time.time() + dane["przesun"], usegmt=True)

    def odpowiedz(self, kod, b=b"", naglowki=()):
        self.send_response(kod)
        for k, v in naglowki:
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        if self.path == SCIEZKA_KAT:  # the catalog; after its 2nd download the waiting is over (Date + 25 min)
            dane["katalogi"] += 1
            if dane["katalogi"] == 2:
                dane["przesun"] = 25 * 60
            return self.odpowiedz(200, KATALOG)
        if self.path == SCIEZKA_OBR:
            dane["obrazy"] += 1
            return self.odpowiedz(200, OBRAZ)
        if self.path == NAJNOWSZA:
            o = ODP[dane["pytania"]] if dane["pytania"] < len(ODP) else "404"
            dane["pytania"] += 1
            if o == "404":
                return self.odpowiedz(404)
            if o == "obcy":
                return self.odpowiedz(302, naglowki=[("Location", "https://obcy.example.com/discord/1.0.3/Discord.tar.gz")])
            return self.odpowiedz(302, naglowki=[("Location", f"https://10.0.2.2:8443/discord/{o}/Discord.tar.gz")])
        m = re.fullmatch(r"/discord/([0-9.]+)/Discord\.tar\.gz", self.path)
        if m:
            dane["paczki"].append(m.group(1))
            return self.odpowiedz(200, {"1.0.1": P1, "1.0.2": P2, "1.0.3": ZLA}.get(m.group(1), b"x"))
        self.odpowiedz(404)


serwer = http.server.ThreadingHTTPServer(("127.0.0.1", 8443), Serwer)
kontekst = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
kontekst.load_cert_chain(f"{out}/discord-cert.pem", f"{out}/discord-klucz.pem")
serwer.socket = kontekst.wrap_socket(serwer.socket, server_side=True)
threading.Thread(target=serwer.serve_forever, daemon=True).start()

SIEC = "-netdev user,id=n0 -device e1000e,netdev=n0"
DYSKI = (f"-drive if=none,id=znak,file={znak},format=raw,readonly=on -device virtio-blk-pci,drive=znak,"
         f"serial=k1-test-sklep,addr=0x1e -drive if=none,id=znak2,file={znak},format=raw,readonly=on "
         f"-device virtio-blk-pci,drive=znak2,serial=k1-test-discord,addr=0x1d "
         f"-drive if=none,id=opis,file={znak.replace('-znak', '-opis')},format=raw,readonly=on "
         f"-device virtio-blk-pci,drive=opis,serial=k1-test-opis,addr=0x1c "
         f"-drive if=none,id=dane,file={dane_img},format=raw -device ide-hd,drive=dane,bus=ide.0")
log, mon = f"{out}/discord.log", f"{out}/discord.sock"
qemu = subprocess.Popen([f"{repo}/scripts/uruchom-qemu.sh", "--obraz", f"{repo}/build/wynik/rdzen-test.squashfs",
                         "--obraz-strefy", f"{repo}/build/wynik/strefa-baza.img", "--cmdline", cmdline, "--log", log,
                         "--monitor", mon, "--czas", str(int(limit)), "--pamiec", "2048", "--qemu", SIEC + " " + DYSKI]
                        + emulacja)
q = Maszyna(log, mon, out, limit, "discord")
czekaj, sprawdz = q.czekaj, q.sprawdz
START = r"K1-TEST: discord: start {} skończony"
KOD = r"K1-STREFA: gość: program strefy zakończony \(kod {}\)"


def start(n, kod):  # start n ended; the "Discord" of its package said `kod`
    s = czekaj(START.format(n), czas=limit * 0.15)
    return s is not None and q.ile(KOD.format(kod)) >= 1


sprawdz("obraz testowy w trybie testu Discorda, K1 ma sieć", czekaj(r"K1-TEST: discord: tryb testu Discorda, sieć jest", czas=900))
sprawdz("instalacja Discorda ze Sklepu: katalog, zwłoka, warstwa w skarbcu",
        czekaj(r"K1-NADZORCA: sklep: Discord — obraz gotowy do instalacji", czas=900) and
        czekaj(r"K1-TEST: discord: instalacja: zainstalowana", czas=limit * 0.3) and
        czekaj(r"K1-NADZORCA: sklep: Discord — obraz zainstalowany w skarbcu", czas=10))
sprawdz("start 1: warstwa Discorda ze skarbca złożona z obrazem bazowym, sesja (pamięta: dysk strefy)",
        czekaj(r"K1-STREFA: warstwa ze skarbca: \d+ kawałków, drzewo sprawdzone", czas=600) and
        czekaj(r"K1-GOSC: warstwa aplikacji nałożona na obraz bazowy", czas=600))
sprawdz("NEGATYWNE: pierwszy start bez odpowiedzi producenta — ekran startu „potrzebuje internetu”, pyta znowu",
        czekaj(r"K1-STREFA: gość: aplikacja bez pakietu i bez sieci — czeka na internet", czas=600) and
        q.ile(r"K1-GOSC: aplikacja: pierwszy start bez sieci — czekam") == 1)
sprawdz("…potem pobiera 1.0.1 (postęp na ekranie startu), rozpakowuje i uruchamia z argumentami i proxy Discorda",
        czekaj(r"K1-GOSC: aplikacja: wersja 1\.0\.1 gotowa", czas=600) and
        czekaj(r"K1-GOSC: aplikacja discord uruchomiona \(wersja 1\.0\.1\)", czas=60) and start(1, 41))
sprawdz("start 2: ta sama wersja — bez pobierania",
        start(2, 41) and q.ile(r"K1-GOSC: aplikacja: wersja 1\.0\.1 na dysku jest najnowsza — bez pobierania") == 1)
sprawdz("NEGATYWNE: start 3 — paczka 1.0.3 z „..” w nazwie odrzucona, nic z niej nie zapisane, zostaje 1.0.1",
        start(3, 41) and q.ile(r"K1-GOSC: aplikacja: paczka wersji 1\.0\.3 odrzucona \(błąd 6\)") == 1 and
        q.ile(r"K1-GOSC: aplikacja: zostaje wersja z dysku 1\.0\.1") >= 1)
sprawdz("NEGATYWNE: start 4 — przekierowanie na obcy host odrzucone, zostaje 1.0.1",
        start(4, 41) and q.ile(r"K1-GOSC: aplikacja: odpowiedź z nieznanego adresu — odrzucona") == 1)
sprawdz("start 5: nowa wersja 1.0.2 pobrana; HTTP CONNECT przez przekaźnik strefy i łącznik K1 dochodzi do serwera",
        start(5, 42) and q.ile(r"K1-GOSC: aplikacja: wersja 1\.0\.2 gotowa") == 1 and q.ile(KOD.format(43)) == 0)
sprawdz("start 6: bez odpowiedzi producenta — wersja z dysku 1.0.2",
        start(6, 42) and q.ile(r"K1-GOSC: aplikacja: bez odpowiedzi producenta — wersja z dysku 1\.0\.2") == 1)
sprawdz("serwer: warstwa raz, paczki 1.0.1, 1.0.3 (zła) i 1.0.2 (nic z obcego hosta)",
        dane["obrazy"] == 1 and dane["paczki"] == ["1.0.1", "1.0.3", "1.0.2"], f"{dane}")
# 0.14.0 step 4 (ADR 0071, the owner's D5): Discord's card in Ustawienia → Aplikacje (by names)
czekaj(r"K1-TEST: discord: koniec scenariusza", czas=600)
q.klik(*q.srodek(q.czekaj_na_element("Pasek", "Start", czas=60) or {"x": 0, "y": 0, "w": 0, "h": 0}))
q.klik_w("Menu Start", "Ustawienia")
for _ in range(3):  # the list may still change under the click (Bateria goes when nadzorca says there is none)
    q.klik_w("Ustawienia", "Aplikacje", "zakladka", czas=60)
    if q.czekaj_na(lambda: (q.element("Ustawienia", "Aplikacje", "zakladka") or {"stan": 0})["stan"] & 1, 10):
        break
m = q.czekaj_na_element("Ustawienia", "Mikrofon 7", czas=120)
sprawdz("Ustawienia → Aplikacje: karta Discorda z przełącznikiem „Mikrofon” — włączony po instalacji (D5)",
        m is not None and m["stan"] & 1 == 1, str(m))
q.zrzut("discord-ustawienia")
q.klik_w("Ustawienia", "Mikrofon 7")
sprawdz("…kliknięcie go wyłącza — nadzorca zapamiętuje (od następnego otwarcia), przełącznik wyłączony",
        czekaj(r"K1-NADZORCA: strefa 7: mikrofon wyłączony \(od następnego otwarcia\)", czas=60) and
        q.czekaj_na(lambda: ((q.element("Ustawienia", "Mikrofon 7") or {"stan": 1})["stan"] & 1) == 0, 60))
t = q.tekst()
sprawdz("K1 żyje: bez paniki jądra, zabronionych wywołań i awarii usług", "Kernel panic" not in t and
        "zabronione wywołanie" not in t and "K1-TEST: discord: koniec scenariusza" in t)
sprawdz("w logu K1 żadnego adresu serwera (niezmiennik 8)", "10.0.2.2" not in t and "obcy.example" not in t and
        re.search(r"(?<![\d.])8443(?!\d)", t) is None)
q.monitor("quit")
qemu.wait()
sys.exit(0 if all(q.wyniki) else 1)
PY

echo "[k1] test programu startowego Discorda (0.14.0 krok 3): paczka od producenta, wersje, złe paczki, HTTP CONNECT"
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/discord.py" "$K1_REPO" "$TESTY" "$CZAS" "$CMDLINE" "$ZNAK" "$DANE" \
    "$OBRAZ" "$KATALOG" "$K1_WERSJA" "$K1_BUDOWA/obj/discord-probny-1" "$K1_BUDOWA/obj/discord-probny-2" $EMULACJA || r=1
if [ $r -eq 0 ]; then info "discord: wszystko zaliczone"; else echo "[k1] discord: BŁĄD (log: $TESTY/discord.log)"; fi
exit $r
