# K1 — the stand's scenario (0.14.0 step 3, T8): Discord's own package (launcher and updater from discord.com) in the
# zone's compositor. Without a proxy its setup window comes and it cannot reach Discord; with K1_PROXY (an HTTP CONNECT
# proxy in place of the zone's relay) it installs Discord and the window of Discord itself comes (its login screen).
# Run: K1_DISCORD=<rozpakowany folder Discord/ z paczki> [K1_PROXY=http://… K1_CA=<certyfikat>] scripts/stanowisko.sh
# testy/stanowisko/discord.py — the memory of Discord's processes is logged every 10 s (discord-pamiec.txt).
def log():
    log_f.flush()
    return open(f"{praca}/firefox.log", errors="replace").read()


def tytuly():
    return re.findall(r'set_title\("([^"]*)"', log())


def pamiec():  # MiB of Discord's processes (PSS: shared pages counted once)
    razem = 0
    for pid in os.listdir("/proc"):
        try:
            if os.stat(f"/proc/{pid}").st_uid != 1000:
                continue
            for l in open(f"/proc/{pid}/smaps_rollup"):
                if l.startswith("Pss:"):
                    razem += int(l.split()[1])
        except (OSError, ValueError):
            pass
    return razem // 1024


for _ in range(300):
    if "get_toplevel" in log():
        break
    time.sleep(0.1)
time.sleep(3)
zrzut("discord-instalator")
sprawdz("okno instalatora albo startu Discorda", any(x in ("Discord Setup", "Discord Updater") for x in tytuly()))
if os.environ.get("K1_PROXY"):
    pomiary = open(f"{praca}/discord-pamiec.txt", "w")
    for i in range(60):  # up to 10 minutes: the download of Discord, its start, its login screen
        t = tytuly()
        print(f"{i * 10} s: {pamiec()} MiB, tytuły {t[-3:]}", file=pomiary, flush=True)
        if any(x not in ("Discord Setup", "Discord Updater") and "Discord" in x for x in t):
            break
        time.sleep(10)
    time.sleep(20)
    zrzut("discord-okno")
    for i in range(6):
        print(f"po oknie +{i * 10} s: {pamiec()} MiB", file=pomiary, flush=True)
        time.sleep(10)
    sprawdz("okno Discorda (logowanie)", any(x not in ("Discord Setup", "Discord Updater") and "Discord" in x for x in tytuly()))
