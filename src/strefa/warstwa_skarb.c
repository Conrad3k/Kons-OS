/* K1 strefa — the layer of an application from the Sklep, read from skarbiec (0.14.0 step 1b, ADR 0066 pkt 4, T4).
 * Its device is WARSTWA as the browser's layer (blk.c: the same id "k1-strefa-warstwa", read only — the guest lays it
 * over the base image the same way), but its bytes are not a file under dm-verity: they are pieces in skarbiec
 * (k1_ob_obrazu(m, i), K1_OBRAZ_KAWALEK each, written by nadzorca when the image was installed) and the VMM checks them
 * itself (drzewo.c), as dm-verity would:
 *   fd 11 (FD_WARSTWA) — a channel to skarbiec, the zone's profile the owner; skarbiec lets it read the image, never
 *                       write it (strefy_wolno);
 *   fd 12 (FD_LINIA_OBRAZU) — a sealed memfd with the image's line (k1_obraz_strefy.h: root hash, data blocks, bytes)
 *                       K1 vouches for (step 1b: the test core; step 2: the signed catalog of the Sklep) — never the
 *                       image's own word.
 * At the start (before the guest): the line installed with the image must be this line — else the application is not
 * installed (exit code K1_STREFA_BRAK_OBRAZU). Since 0.14.0 step 2b (ADR 0066 pkt 6) skarbiec may hold two images of the
 * application (the one it runs and a new one on its first start, k1_ob_obrazu): the VMM reads the place whose line is
 * the one from K1 — nadzorca picks the image by the line it gives; the whole tree is read and checked from the root
 * hash — a wrong one, or a piece missing: K1_STREFA_KONIEC_OBRAZ. While it runs: a piece is checked block by block when
 * it comes from skarbiec, before the guest gets any of it; a wrong block (or a piece skarbiec no longer has) ends the
 * machine with K1_STREFA_KONIEC_OBRAZ — nadzorca then deletes the image (sklep.c). A locked or failing vault is not a
 * wrong image: the guest gets an I/O error, the image stays.
 * Skarbiec answers in milliseconds to seconds, so the requests are done by a thread of their own, as dane.c's. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <linux/virtio_blk.h>

#include "drzewo.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_obraz_strefy.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "strefa.h"

#define SEKTOR 512u
#define ZADANIE_MAKS (4u << 20)
#define CZEKAJ_S 30.0
#define PAMIEC 4 /* pieces in memory (4 MiB; the guest keeps what it read in its own cache) */

struct naglowek {
    uint32_t typ, zarezerwowane;
    uint64_t sektor;
};

static struct {
    struct k1_obraz_strefy linia;
    struct drzewo d;
    uint8_t *wezly;
    uint32_t kawalki;            /* pieces of the whole image (data and tree) */
    uint32_t baza;               /* the object of piece 0 of its place (k1_ob_obrazu) */
    struct {
        int64_t nr;              /* -1: empty */
        uint64_t uzyte;
        uint8_t *dane;
    } m[PAMIEC];
    uint64_t zegar;
    int budzik;
    pthread_t watek;
    volatile int koniec;
    unsigned gen;
    struct mmio_urz *u;
    unsigned long wczytane, bledy;
} ws = { .budzik = -1 };

static uint8_t bufor[ZADANIE_MAKS];
static struct vq_lancuch lancuchy[VQ_MAKS];

int warstwa_skarb(void)
{
    return mz.opis->zrodlo == K1_OBRAZ_SKLEP;
}

/* The bytes of piece `nr`: K1_OBRAZ_KAWALEK, the last one what is left. */
static uint32_t dl_kawalka(uint32_t nr)
{
    uint64_t od = (uint64_t)nr * K1_OBRAZ_KAWALEK;
    return ws.linia.bajty - od < K1_OBRAZ_KAWALEK ? (uint32_t)(ws.linia.bajty - od) : K1_OBRAZ_KAWALEK;
}

/* Object `id` from skarbiec into buf (exactly `dl` bytes): 0; K1_SKARB_BRAK when skarbiec has no such object (or it
 * is another size: not what was installed); -1 for anything else (the vault locked, failing, its channel gone). */
static int czytaj_obiekt(uint32_t id, uint8_t *buf, uint32_t dl)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_CZYTAJ, id, 0, 0, 0, 0, 0);
    double koniec = k1_teraz() + CZEKAJ_S;
    if (k1_kanal_wyslij(FD_WARSTWA, &k, sizeof k, -1) != 0)
        return -1;
    for (;;) {
        struct pollfd p = { FD_WARSTWA, POLLIN, 0 };
        double zostalo = koniec - k1_teraz();
        enum k1_odbior_wynik w;
        int fd = -1;
        if (zostalo <= 0 || (poll(&p, 1, (int)(zostalo * 1000.0) + 1) < 0 && errno != EINTR))
            return -1;
        while ((w = k1_odbierz_komunikat(FD_WARSTWA, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd)) != K1_ODB_PUSTO) {
            int r;
            if (w == K1_ODB_KONIEC)
                return -1;
            if (w != K1_ODB_JEST || k.obiekt != id) {
                if (fd >= 0)
                    close(fd), fd = -1;
                continue;
            }
            if (k.typ == K1_KOM_SKARB_WYNIK && k.a == K1_KOM_SKARB_CZYTAJ)
                return k.b == K1_SKARB_BRAK ? K1_SKARB_BRAK : -1;
            if (k.typ != K1_KOM_SKARB_DANE)
                continue;
            r = k.a == (int32_t)dl ? k1_memfd_czytaj(fd, buf, dl) : K1_SKARB_BRAK;
            close(fd);
            return r;
        }
    }
}

/* The image cannot be used: the machine ends, nadzorca deletes it. */
static void obraz_zly(const char *powod)
{
    mz.obraz_zly = 1;
    koniec(powod);
}

int warstwa_skarb_start(void)
{
    char t[160], s[160];
    ssize_t n = pread(FD_LINIA_OBRAZU, t, sizeof t, 0);
    uint64_t od, drzewo_bajty;
    unsigned m;
    int r = -1;
    if (n <= 0 || k1_memfd_sprawdz(FD_LINIA_OBRAZU, (size_t)n) != 0 || k1_obraz_strefy_czytaj(t, (size_t)n, &ws.linia) != 0 ||
        ws.linia.za != 0) {
        k1_log(TAG, "warstwa ze skarbca: brak linii obrazu od K1");
        return K1_STREFA_BRAK_OBRAZU;
    }
    /* the line installed with the image: this very line in one of the two places, or the application is not (or not
     * this version) installed */
    for (m = 0; m < K1_OBRAZ_MIEJSCA; m++) {
        r = czytaj_obiekt(k1_ob_obrazu(m, K1_OBRAZ_KAWALKI), (uint8_t *)s, (uint32_t)n);
        if (r == -1 || (r == 0 && memcmp(s, t, (size_t)n) == 0))
            break;
    }
    if (m == K1_OBRAZ_MIEJSCA || r != 0) {
        k1_log(TAG, "warstwa ze skarbca: %s", r == -1 ? "skarbiec nie odpowiada" : "aplikacja nie jest zainstalowana");
        return K1_STREFA_BRAK_OBRAZU;
    }
    ws.baza = k1_ob_obrazu(m, 0);
    ws.kawalki = (uint32_t)((ws.linia.bajty + K1_OBRAZ_KAWALEK - 1) / K1_OBRAZ_KAWALEK);
    drzewo_bajty = ws.linia.bajty - ws.linia.bloki * DRZEWO_BLOK;
    if (ws.kawalki > K1_OBRAZ_KAWALKI || drzewo_start(&ws.d, ws.linia.skrot, ws.linia.bloki) != 0 ||
        drzewo_bajty != ws.d.bloki_drzewa * DRZEWO_BLOK) {
        k1_log(TAG, "warstwa ze skarbca: drzewo skrótów nie pasuje do linii obrazu");
        return K1_STREFA_KONIEC_OBRAZ;
    }
    /* the whole tree into memory, piece by piece (it starts in the piece of the last data block) */
    ws.wezly = malloc(drzewo_bajty > 0 ? (size_t)drzewo_bajty : 1);
    if (ws.wezly == NULL)
        return K1_STREFA_KONIEC_BLAD;
    od = ws.linia.bloki * DRZEWO_BLOK;
    for (uint32_t k = (uint32_t)(od / K1_OBRAZ_KAWALEK); k < ws.kawalki; k++) {
        uint64_t p = (uint64_t)k * K1_OBRAZ_KAWALEK, z = p < od ? od - p : 0;
        if ((r = czytaj_obiekt(ws.baza + k, bufor, dl_kawalka(k))) != 0) {
            k1_log(TAG, "warstwa ze skarbca: kawałek %u drzewa %s", k, r == -1 ? "nieczytelny" : "brakuje go");
            return r == -1 ? K1_STREFA_KONIEC_BLAD : K1_STREFA_KONIEC_OBRAZ;
        }
        memcpy(ws.wezly + (p + z - od), bufor + z, dl_kawalka(k) - z);
    }
    if (drzewo_sprawdz(&ws.d, ws.wezly) != 0) {
        k1_log(TAG, "warstwa ze skarbca: drzewo skrótów niezgodne ze skrótem głównym");
        return K1_STREFA_KONIEC_OBRAZ;
    }
    for (int i = 0; i < PAMIEC; i++) {
        ws.m[i].nr = -1;
        if ((ws.m[i].dane = malloc(K1_OBRAZ_KAWALEK)) == NULL)
            return K1_STREFA_KONIEC_BLAD;
    }
    mz.warstwa_sektory = ws.linia.bloki * (DRZEWO_BLOK / SEKTOR);
    k1_log(TAG, "warstwa ze skarbca: %u kawałków, drzewo sprawdzone (%llu bloków danych, miejsce %u)", ws.kawalki,
           (unsigned long long)ws.linia.bloki, m);
    return 0;
}

/* Piece `nr` (holding data blocks) in memory, every data block in it checked: its bytes, or NULL (*zly: the image is
 * wrong — a block, or a piece skarbiec does not have). */
static const uint8_t *kawalek(uint32_t nr, int *zly)
{
    int wolne = 0, r;
    uint64_t pierwszy = (uint64_t)nr * (K1_OBRAZ_KAWALEK / DRZEWO_BLOK);
    for (int i = 0; i < PAMIEC; i++) {
        if (ws.m[i].nr == nr) {
            ws.m[i].uzyte = ++ws.zegar;
            return ws.m[i].dane;
        }
        if (ws.m[i].nr < 0 || (ws.m[wolne].nr >= 0 && ws.m[i].uzyte < ws.m[wolne].uzyte))
            wolne = i;
    }
    ws.m[wolne].nr = -1;
    if ((r = czytaj_obiekt(ws.baza + nr, ws.m[wolne].dane, dl_kawalka(nr))) != 0) {
        *zly = r == K1_SKARB_BRAK;
        return NULL;
    }
    for (uint64_t b = 0; b < K1_OBRAZ_KAWALEK / DRZEWO_BLOK && pierwszy + b < ws.linia.bloki; b++)
        if (drzewo_blok(&ws.d, pierwszy + b, ws.m[wolne].dane + b * DRZEWO_BLOK) != 0) {
            *zly = 1;
            return NULL;
        }
    ws.wczytane++;
    ws.m[wolne].nr = nr;
    ws.m[wolne].uzyte = ++ws.zegar;
    return ws.m[wolne].dane;
}

/* `dl` bytes from byte `od` of the layer's data: 0, -1 (an I/O error), -2 (the image is wrong). */
static int czytaj(uint8_t *p, uint64_t od, uint64_t dl)
{
    while (dl > 0) {
        uint32_t nr = (uint32_t)(od / K1_OBRAZ_KAWALEK), w = (uint32_t)(od % K1_OBRAZ_KAWALEK);
        uint64_t ile = K1_OBRAZ_KAWALEK - w < dl ? K1_OBRAZ_KAWALEK - w : dl;
        int zly = 0;
        const uint8_t *k = kawalek(nr, &zly);
        if (k == NULL)
            return zly ? -2 : -1;
        memcpy(p, k + w, (size_t)ile);
        p += ile, od += ile, dl -= ile;
    }
    return 0;
}

/* One request: its status; -1 when the machine must end (*powod). */
static int zadanie(const struct vq_lancuch *l, uint32_t *zapisane, const char **powod)
{
    struct naglowek h;
    uint8_t status = VIRTIO_BLK_S_OK;
    uint64_t dane, sektory = mz.warstwa_sektory;
    if (l->dl_odczyt < sizeof h || l->dl_zapis < 1 || vq_czytaj(l, 0, &h, sizeof h) != sizeof h) {
        *powod = "warstwa: prośba bez nagłówka albo bez miejsca na wynik";
        return -1;
    }
    dane = l->dl_zapis - 1;
    *zapisane = 1;
    switch (h.typ) {
    case VIRTIO_BLK_T_IN: {
        int r;
        if (dane > ZADANIE_MAKS) {
            *powod = "warstwa: odczyt dłuższy niż limit";
            return -1;
        }
        if (dane % SEKTOR != 0 || h.sektor > sektory || dane / SEKTOR > sektory - h.sektor) {
            status = VIRTIO_BLK_S_IOERR;
            break;
        }
        r = czytaj(bufor, h.sektor * SEKTOR, dane);
        if (r == -2) {
            *powod = "obraz aplikacji w skarbcu niezgodny z drzewem skrótów";
            return -2;
        }
        if (r != 0)
            status = VIRTIO_BLK_S_IOERR, ws.bledy++;
        else
            *zapisane = (uint32_t)vq_zapisz(l, 0, bufor, dane) + 1;
        break;
    }
    case VIRTIO_BLK_T_OUT:
        *powod = "warstwa: zapis do obrazu tylko do odczytu";
        return -1;
    case VIRTIO_BLK_T_FLUSH:
        break;
    case VIRTIO_BLK_T_GET_ID: {
        static const char id[VIRTIO_BLK_ID_BYTES] = "k1-strefa-warstwa";
        uint64_t n = dane < sizeof id ? dane : sizeof id;
        *zapisane = (uint32_t)vq_zapisz(l, 0, id, n) + 1;
        break;
    }
    default:
        status = VIRTIO_BLK_S_UNSUPP;
        break;
    }
    vq_zapisz(l, l->dl_zapis - 1, &status, 1); /* the status: always the last writable byte (audit V2) */
    return 0;
}

/* The chains the guest made available, done; 1: a full batch (maybe more), 0, or -1 when the machine ends. */
static int obsluz(void)
{
    uint32_t zapisane[VQ_MAKS];
    const char *powod = NULL;
    unsigned gen;
    int n = 0, w = 0;
    zamek_wez("warstwa ze skarbca: kolejka");
    gen = ws.gen;
    while (ws.u != NULL && mmio_dziala(ws.u, 0) && n < VQ_MAKS && (w = vq_wez(&ws.u->q[0], ws.u->pamiec, &lancuchy[n], &powod)) > 0)
        n++;
    zamek_oddaj();
    if (w < 0) {
        koniec(powod);
        return -1;
    }
    for (int i = 0; i < n; i++) {
        int r = zadanie(&lancuchy[i], &zapisane[i], &powod);
        if (r == -2) {
            k1_log(TAG, "warstwa ze skarbca: blok obrazu niezgodny z drzewem — obraz do usunięcia");
            obraz_zly(powod);
            return -1;
        }
        if (r != 0) {
            koniec(powod);
            return -1;
        }
    }
    zamek_wez("warstwa ze skarbca: wynik");
    if (gen == ws.gen && n > 0) {
        for (int i = 0; i < n; i++)
            vq_oddaj(&ws.u->q[0], ws.u->pamiec, lancuchy[i].glowa, zapisane[i]);
        mmio_uzyte(ws.u);
    }
    zamek_oddaj();
    return n == VQ_MAKS ? 1 : 0;
}

static void *watek(void *arg)
{
    (void)arg;
    while (!ws.koniec) {
        struct pollfd p = { ws.budzik, POLLIN, 0 };
        uint64_t v;
        if (poll(&p, 1, 1000) > 0 && read(ws.budzik, &v, sizeof v) < 0)
            mz.nieznane++;
        while (!ws.koniec && obsluz() > 0)
            ;
    }
    return NULL;
}

static void obudz_watek(void)
{
    uint64_t jeden = 1;
    if (ws.budzik >= 0 && write(ws.budzik, &jeden, sizeof jeden) < 0)
        mz.nieznane++;
}

int warstwa_skarb_watek(void)
{
    ws.budzik = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    return ws.budzik >= 0 && pthread_create(&ws.watek, NULL, watek, NULL) == 0 ? 0 : -1;
}

void warstwa_skarb_powiadom(struct mmio_urz *u)
{
    ws.u = u;
    obudz_watek();
}

void warstwa_skarb_reset(struct mmio_urz *u)
{
    ws.u = u;
    ws.gen++;
}

void warstwa_skarb_koniec(void)
{
    if (ws.budzik < 0)
        return;
    ws.koniec = 1;
    obudz_watek();
    pthread_join(ws.watek, NULL);
    k1_log(TAG, "warstwa ze skarbca: kawałki wczytane i sprawdzone %lu, błędy odczytu %lu", ws.wczytane, ws.bledy);
}
