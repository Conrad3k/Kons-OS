#!/bin/sh
# Buduje obrazy stref (0.10.0 krok 2, ADR 0043 T5/T8; od 0.14.0 krok 1, ADR 0066 — obraz bazowy i warstwa przeglądarki):
#   build/wynik/strefa-baza.img         — OBRAZ BAZOWY: biblioteki Debiana 13, których potrzebuje każda aplikacja w strefie
#                                         (tabela strefy/baza.txt), i nasze programy: /init (gosc), kompozytor, przekaźnik,
#                                         agent, Mesa, sterownik VA; sam — strefa pobierania aktualizacji (curl, 0.10.5);
#   build/wynik/strefa-przegladarka.img — WARSTWA przeglądarki: Firefox i to, czego z jego zależności nie ma w bazie
#                                         (strefy/przegladarka.txt), jego ustawienia i nasz FFmpeg; w strefie leży na
#                                         bazie (gosc/warstwa.c: overlayfs, oba tylko do odczytu).
# Każdy: SquashFS zstd z blokami 128 KiB (od 0.10.9 krok 4b), za danymi drzewo skrótów dm-verity; leżą w miejscu A/B zaraz
# za k1.efi w kolejności K1_OBRAZY_STREF (scripts/zbuduj-usb.sh), do rdzenia idzie tylko skrót obrazu strefy —
# build/wynik/strefa-<nazwa>.skrot: „<skrót główny> <bloki danych po 4 KiB> <bajty całości> <bajty obrazów za nim>”
# (k1_obraz_strefy.h). build/strefa-przegladarka — oba drzewa razem (stanowisko: scripts/stanowisko.sh).
#   - pakiety z tabel (wersja i suma SHA-256 każdego; odświeżenie: scripts/odswiez-strefe.py); pobrane raz do
#     build/strefa-pakiety, sprawdzane sumą przy każdej budowie;
#   - rozpakowane bez uruchamiania skryptów pakietów; to, co robiłyby skrypty, robimy tu (spis typów plików, moduły
#     obrazków GTK, spis ustawień GTK — 0.11.1) — programami z tych samych pakietów, przez ich własny ld.so (bez chroot,
#     bez roota) — w bazie; warstwa nie może tych spisów zmieniać (budowa przerywa);
#   - bez dokumentacji, podręczników, tłumaczeń poza polskim, raportów awarii Firefoksa;
#   - ten sam plik nie może być w bazie i w warstwie (budowa przerywa);
#   - od 0.10.9 krok 6 nasza Mesa (build/mesa — scripts/zbuduj-mese.sh: iris z intel-virtio, EGL, GBM; szybka grafika);
#   - od 0.13.2 krok 2 nasz FFmpeg (build/ffmpeg — scripts/zbuduj-ffmpeg.sh: libavcodec i libavutil, tylko H.264 i VA-API;
#     filmy H.264 — bez niego Firefox ich nie grał; libva2 i libva-drm2 z tabeli bazy);
#   - od 0.13.2 krok 4 nasz sterownik VA strefy (build/strefa-va — make: virtio_gpu_drv_video.so; filmy kartą, ADR 0063).
# Powtarzalnie: stała kolejność i czas plików (SOURCE_DATE_EPOCH), właściciel root.
. "$(dirname "$0")/wspolne.sh"

PAKIETY=$K1_BUDOWA/strefa-pakiety
B=$K1_BUDOWA/strefa-obraz-baza
W=$K1_BUDOWA/strefa-obraz-przegladarka
D=$K1_BUDOWA/strefa-przegladarka
for p in kompozytor przekaznik agent gosc; do [ -x "$K1_BUDOWA/bin/$p" ] || blad "brak $p — najpierw make"; done
[ -f "$K1_BUDOWA/mesa/gotowe" ] || blad "brak Mesy — najpierw scripts/zbuduj-mese.sh"
[ -f "$K1_BUDOWA/ffmpeg/gotowe" ] || blad "brak FFmpeg — najpierw scripts/zbuduj-ffmpeg.sh"
VA=$K1_BUDOWA/strefa-va/virtio_gpu_drv_video.so
[ -f "$VA" ] || blad "brak sterownika VA strefy — najpierw make"

# pobierz TABELA — every package of the table in build/strefa-pakiety, checked by its sum
pobierz() {
    MIGAWKA=$(sed -n 's/^# migawka \([0-9TZ]*\).*/\1/p' "$1")
    grep -v '^#' "$1" | while read -r pakiet wersja archiwum suma plik; do
        cel=$PAKIETY/$(basename "$plik")
        if [ ! -f "$cel" ] || ! echo "$suma  $cel" | sha256sum -c --status; then
            case $archiwum in
                debian) adres=https://deb.debian.org/debian ;;
                debian-security) adres=https://security.debian.org/debian-security ;;
                *) blad "nieznane archiwum $archiwum ($pakiet)" ;;
            esac
            # Debian keeps only the newest versions: an older one is on snapshot.debian.org at the table's moment
            curl -fsS --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 900 -o "$cel.part" "$adres/$plik" ||
                curl -fsS --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 900 -o "$cel.part" "https://snapshot.debian.org/archive/$archiwum/$MIGAWKA/$plik" ||
                blad "nie pobrano $pakiet $wersja"
            mv "$cel.part" "$cel"
        fi
        echo "$suma  $cel" | sha256sum -c --status || blad "zła suma pakietu $pakiet $wersja"
    done || exit 1
}

# rozpakuj TABELA KATALOG — the table's packages unpacked into a new KATALOG, without what K1 never reads
rozpakuj() {
    rm -rf "$2"; mkdir -p "$2"
    grep -v '^#' "$1" | while read -r pakiet wersja archiwum suma plik; do
        dpkg-deb -x "$PAKIETY/$(basename "$plik")" "$2"
    done
    rm -rf "$2/usr/share/doc" "$2/usr/share/man" "$2/usr/share/info" "$2/usr/share/lintian" "$2/usr/share/bug" \
        "$2/usr/share/doc-base" "$2/usr/share/gdb" "$2/usr/share/gcc" "$2/usr/share/bash-completion" \
        "$2/usr/lib/firefox-esr/crashreporter" "$2/usr/lib/firefox-esr/crashhelper" "$2/usr/lib/firefox-esr/pingsender" \
        "$2/usr/lib/firefox-esr/minidump-analyzer" "$2/etc/init.d" "$2/etc/cron.daily" "$2/usr/sbin"
    if [ -d "$2/usr/share/locale" ]; then
        find "$2/usr/share/locale" -mindepth 1 -maxdepth 1 ! -name pl ! -name locale.alias -exec rm -rf {} +
    fi
    if [ -d "$2/usr/lib/x86_64-linux-gnu/gconv" ]; then
        find "$2/usr/lib/x86_64-linux-gnu/gconv" -name '*.so' ! -name 'UTF-*' ! -name 'UNICODE*' ! -name 'ISO8859-1*' -delete
    fi
    # S14: no shell in the zone — nothing may be left that runs scripts
    for s in sh bash dash; do [ ! -e "$2/usr/bin/$s" ] || blad "powłoka w obrazie strefy: /usr/bin/$s"; done
}

# obraz KATALOG NAZWA ZA — build/wynik/strefa-NAZWA.img (SquashFS + dm-verity) and its line, ZA bytes of images after it
obraz() {
    wynik=$K1_WYNIK/strefa-$2.img
    rm -f "$wynik" "$wynik.skrot" "${wynik%.img}.skrot"
    # zstd with 128 KiB blocks (ADR 0050, step 4b, measured 2026-11-19): about 21 % larger than xz with 1 MiB blocks, but a
    # 4 KiB read of the browser's libraries decompresses 128 KiB with a fast decoder instead of 1 MiB with xz; on a slow
    # USB 2.0 stick lz4 (58 % larger) would read longer than it saves. The slots of 768 MiB (step 4b) have the room.
    mksquashfs "$1" "$wynik" -quiet -no-progress -noappend -comp zstd -Xcompression-level 22 -b 128K -all-root -no-xattrs \
        >/dev/null # SOURCE_DATE_EPOCH (wspolne.sh): the time of every file and of the image
    bloki=$(( ($(stat -c %s "$wynik") + 4095) / 4096 ))
    verity "$wynik" # 0.10.9 step 4: the hash tree after the data, the root hash in $wynik.skrot
    printf '%s %s %s %s\n' "$(cat "$wynik.skrot")" "$bloki" "$(stat -c %s "$wynik")" "$3" > "${wynik%.img}.skrot"
    rm -f "$wynik.skrot"
    chmod 0444 "$wynik" "${wynik%.img}.skrot"
    info "gotowe: $wynik ($(du -k "$wynik" | cut -f1) KiB z drzewem dm-verity)"
}

APLIKACJE=$(python3 -I "$K1_REPO/scripts/aplikacje-sklepu.py" | cut -d' ' -f2) # 0.14.0 step 3: Discord
info "pakiety stref ($(cat "$K1_REPO/strefy/baza.txt" "$K1_REPO/strefy/przegladarka.txt" | grep -vc '^#') z tabel)"
mkdir -p "$PAKIETY"
pobierz "$K1_REPO/strefy/baza.txt"
pobierz "$K1_REPO/strefy/przegladarka.txt"
for a in $APLIKACJE; do pobierz "$K1_REPO/strefy/$a.txt"; done

info "drzewo obrazu bazowego"
rozpakuj "$K1_REPO/strefy/baza.txt" "$B"
# Debian 13: /bin, /lib, /lib64, /sbin are links into /usr (base-files makes them; it is not in the image)
for l in bin lib lib64 sbin; do ln -sfn "usr/$l" "$B/$l"; done
LIB=$B/usr/lib/x86_64-linux-gnu
# What the packages' scripts would do, with their own programs and the image's ld.so
w_strefie() { "$B/usr/lib64/ld-linux-x86-64.so.2" --library-path "$LIB" "$@"; }
w_strefie "$B/usr/bin/update-mime-database" "$B/usr/share/mime" 2>/dev/null
w_strefie "$LIB/gdk-pixbuf-2.0/gdk-pixbuf-query-loaders" "$LIB"/gdk-pixbuf-2.0/2.10.0/loaders/*.so |
    sed "s#$B##g" > "$LIB/gdk-pixbuf-2.0/2.10.0/loaders.cache"
# The settings of GTK (GSettings: the file chooser's, behind "Zapisz obraz jako…"): without the compiled schemas GLib ends
# the browser at their first use (owner's report after 0.11.0: the zone closed on "Zapisz obraz jako…")
w_strefie "$LIB/glib-2.0/glib-compile-schemas" "$B/usr/share/glib-2.0/schemas"
[ -s "$B/usr/share/glib-2.0/schemas/gschemas.compiled" ] || blad "brak skompilowanych schematów GSettings"
# 0.10.5 (ADR 0046): the trusted certificates for curl in the download zone — what update-ca-certificates (a script of
# ca-certificates) would make: every certificate of the package in one file, in a fixed order
mkdir -p "$B/etc/ssl/certs"
find "$B/usr/share/ca-certificates/mozilla" -name '*.crt' | LC_ALL=C sort | xargs cat > "$B/etc/ssl/certs/ca-certificates.crt"
[ -s "$B/etc/ssl/certs/ca-certificates.crt" ] || blad "brak zaufanych certyfikatów (ca-certificates)"
# Ours — /warstwa and /korzen: where gosc mounts an application's layer and the two together (0.14.0 step 1)
mkdir -p "$B/usr/lib/k1" "$B/usr/share/k1" "$B/etc/gtk-3.0" "$B/dev" "$B/proc" "$B/sys" "$B/tmp" "$B/run" "$B/home" \
    "$B/warstwa" "$B/korzen"
install -m 0555 "$K1_BUDOWA/bin/gosc" "$B/init"
install -m 0555 "$K1_BUDOWA/bin/kompozytor" "$K1_BUDOWA/bin/przekaznik" "$K1_BUDOWA/bin/agent" "$B/usr/lib/k1/" # 0.11.0: agent
install -m 0444 "$K1_REPO/strefy/klawiatura-pl.xkb" "$B/usr/share/k1/klawiatura.xkb"
install -m 0444 "$K1_REPO/strefy/przegladarka/gtk-settings.ini" "$B/etc/gtk-3.0/settings.ini" # S28: no window buttons
printf 'root:x:0:0::/:/nonexistent\nk1:x:1000:1000::/home/k1:/nonexistent\n' > "$B/etc/passwd"
printf 'root:x:0:\nk1:x:1000:\n' > "$B/etc/group"
chmod 0444 "$B/etc/passwd" "$B/etc/group"
ln -sfn /run/machine-id "$B/etc/machine-id" # gosc writes a new one for every machine
# 0.10.9 step 6: our Mesa — the card through the graphics broker in a session with fast graphics (Debian has no Mesa
# with intel-virtio, and its own pulls in LLVM); without the broker iris finds no card and the application draws with the
# processor
cp -a "$K1_BUDOWA/mesa/inst/usr/lib/x86_64-linux-gnu/." "$LIB/"
# 0.14.8 step 5 (ADR 0079 pkt 7): Mesa is linked against the build machine's libdrm under a newer version number —
# every libdrm function it calls must be in the base's libdrm2
DRM_FUNKCJE=$(nm -D --defined-only "$LIB/libdrm.so.2" | awk '{print $3}')
for f in $(find "$K1_BUDOWA/mesa/inst/usr/lib/x86_64-linux-gnu" -name '*.so*' -type f); do
    for s in $(nm -D --undefined-only "$f" | awk '$2 ~ /^drm/ {print $2}'); do
        printf '%s\n' "$DRM_FUNKCJE" | grep -qx "$s" || blad "Mesa woła $s, którego nie ma w libdrm strefy"
    done
done
# 0.13.2 step 4 (ADR 0063 pkt 2): our VA driver — libva takes it by the kernel driver's name (virtio_gpu) from its own
# driver directory; only libc, one visible function (the build in Makefile)
grep -q /usr/lib/x86_64-linux-gnu/dri "$LIB/libva.so.2" || blad "libva strefy szuka sterowników gdzie indziej"
install -D -m 0444 "$VA" "$LIB/dri/virtio_gpu_drv_video.so"

info "drzewo warstwy przeglądarki"
rozpakuj "$K1_REPO/strefy/przegladarka.txt" "$W"
WLIB=$W/usr/lib/x86_64-linux-gnu
mkdir -p "$W/etc/firefox-esr" "$W/usr/share/firefox-esr/distribution" "$WLIB"
install -m 0444 "$K1_REPO/strefy/przegladarka/k1.js" "$W/etc/firefox-esr/k1.js"
install -m 0444 "$K1_REPO/strefy/przegladarka/policies.json" "$W/usr/share/firefox-esr/distribution/policies.json"
# 0.13.2 step 2 (ADR 0063 pkt 7): our FFmpeg — H.264 (Firefox's built-in ffvpx has VP8, VP9 and AV1 only)
cp -a "$K1_BUDOWA/ffmpeg/inst/usr/lib/x86_64-linux-gnu/." "$WLIB/"
# warstwa_dobra KATALOG NAZWA — the layer lies over the base: what the base's lists were made from it must not change,
# and no file in both (0.14.0 step 3: for the browser and every application from the Sklep)
warstwa_dobra() {
    for k in usr/share/mime/packages usr/share/glib-2.0/schemas usr/lib/x86_64-linux-gnu/gdk-pixbuf-2.0 \
        usr/share/ca-certificates etc/ssl; do
        [ ! -e "$1/$k" ] || blad "warstwa $2 zmienia spis obrazu bazowego: /$k"
    done
    for l in bin lib lib64 sbin; do [ ! -e "$1/$l" ] || blad "warstwa $2 zasłoniłaby /$l obrazu bazowego"; done
    (cd "$B" && find . ! -type d | LC_ALL=C sort) > "$1.pliki-bazy"
    (cd "$1" && find . ! -type d | LC_ALL=C sort) > "$1.pliki"
    OBA=$(LC_ALL=C comm -12 "$1.pliki-bazy" "$1.pliki")
    rm -f "$1.pliki-bazy" "$1.pliki"
    [ -z "$OBA" ] || blad "pliki w obrazie bazowym i w warstwie $2: $(echo "$OBA" | head -3 | tr '\n' ' ')"
}
warstwa_dobra "$W" przeglądarki

info "oba razem (stanowisko) i sprawdzenie"
rm -rf "$D"; mkdir -p "$D"
cp -a "$B/." "$D/"
cp -a "$W/." "$D/"
for f in libavcodec.so.61 libavutil.so.59 libva.so.2 libva-drm.so.2; do
    [ -e "$D/usr/lib/x86_64-linux-gnu/$f" ] || blad "obraz strefy bez $f"
done
[ -x "$D/usr/lib/firefox-esr/firefox-esr" ] || blad "warstwa przeglądarki bez Firefoksa"

# The order in the slot (K1_OBRAZY_STREF): the base image, then the layer — the base's line counts the layer after it
obraz "$W" przegladarka 0
obraz "$B" baza "$(stat -c %s "$K1_WYNIK/strefa-przegladarka.img")"
[ "$K1_OBRAZY_STREF" = "baza przegladarka" ] || blad "K1_OBRAZY_STREF: inna kolejność niż ta, którą zna ta budowa"

# 0.14.0 step 3 (ADR 0070): the layers of the applications from the Sklep (scripts/aplikacje-sklepu.py: the rows of
# K1_STREFY from the Sklep with a table strefy/<obraz>.txt) — build/wynik/k1-sklep-<obraz>.img, a release's asset, and its
# line (.linia: what the catalog of the Sklep names, ADR 0066 pkt 5); not in the A/B slot. Only libraries: the application
# itself comes from its maker's site (gosc/aplikacja.c, ADR 0064 pkt 5). build/strefa-<obraz> — the base and the layer
# together (the stand: scripts/stanowisko.sh).
for a in $APLIKACJE; do
    info "warstwa aplikacji ze Sklepu: $a"
    WA=$K1_BUDOWA/strefa-obraz-$a
    rozpakuj "$K1_REPO/strefy/$a.txt" "$WA"
    warstwa_dobra "$WA" "$a"
    wynik=$K1_WYNIK/k1-sklep-$a.img
    rm -f "$wynik" "$wynik.skrot" "$wynik.linia"
    mksquashfs "$WA" "$wynik" -quiet -no-progress -noappend -comp zstd -Xcompression-level 22 -b 128K -all-root -no-xattrs \
        >/dev/null
    bloki=$(( ($(stat -c %s "$wynik") + 4095) / 4096 ))
    verity "$wynik"
    printf '%s %s %s 0\n' "$(cat "$wynik.skrot")" "$bloki" "$(stat -c %s "$wynik")" > "$wynik.linia"
    rm -f "$wynik.skrot"
    chmod 0444 "$wynik" "$wynik.linia"
    rm -rf "$K1_BUDOWA/strefa-$a"; mkdir -p "$K1_BUDOWA/strefa-$a"
    cp -a "$B/." "$WA/." "$K1_BUDOWA/strefa-$a/"
    info "gotowe: $wynik ($(du -k "$wynik" | cut -f1) KiB z drzewem dm-verity)"
done
