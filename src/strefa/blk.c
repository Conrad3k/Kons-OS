/* K1 strefa — virtio-blk (virtio 1.2, section 5.2): the zone's images, READ ONLY (VIRTIO_BLK_F_RO). Two devices, each a
 * file nadzorca opened for us (read only): OBRAZ — the base image (0.14.0 step 1, ADR 0066: "baza") or the whole image
 * (the test zone), FD_OBRAZ; WARSTWA — the application's own layer on the base (the browser's), FD_WARSTWA, only when
 * the zone has one (the guest finds it by its id "k1-strefa-warstwa" and lays it over the base: gosc/warstwa.c); since
 * 0.14.0 step 1b the layer of an application from the Sklep comes from skarbiec instead (warstwa_skarb.c serves it).
 * T3 (ADR 0066): a read goes past K1's page cache (O_DIRECT, through one aligned buffer; the dm-verity device's loop
 * reads its partition directly too — nadzorca's obraz_strefy.c), so a block of an image is in memory once: in the
 * guest's own cache. A file that cannot (the test zone's image in the core) is read as before.
 * A write is something no honest driver sends to a read-only disk (the block layer refuses it first): the machine ends. */
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include <linux/virtio_blk.h>
#include <linux/virtio_ids.h>

#include "k1_log.h"
#include "strefa.h"

#define SEKTOR 512u
#define BLOK 4096u              /* the logical block the guest is told (dm-verity's data block) */
#define ZADANIE_MAKS (4u << 20) /* bytes of one request (Linux: max_sectors × 512 ≤ 1280 KiB by default) */

struct naglowek {
    uint32_t typ, zarezerwowane;
    uint64_t sektor;
};
_Static_assert(sizeof(struct naglowek) == 16, "virtio-blk: nagłówek prośby");

struct dysk_ro {
    int fd;
    uint64_t *sektory;
    const char *id;  /* what the guest reads with GET_ID */
    int bezposrednio; /* 1: O_DIRECT is on (blk_bezposrednio) */
};
static struct dysk_ro obraz = { FD_OBRAZ, &mz.obraz_sektory, "k1-strefa-obraz", 0 };
static struct dysk_ro warstwa = { FD_WARSTWA, &mz.warstwa_sektory, "k1-strefa-warstwa", 0 };

/* One buffer for both devices (they are served under mz.zamek): a request, rounded out to whole blocks. */
static uint8_t bufor[ZADANIE_MAKS + 2 * BLOK] __attribute__((aligned(BLOK)));

/* O_DIRECT on the images' descriptors (main.c, before the guest starts); the log says which. */
void blk_bezposrednio(void)
{
    struct dysk_ro *d[2] = { &obraz, &warstwa };
    for (int i = 0; i < 2 - warstwa_skarb(); i++) { /* 0.14.0 step 1b: a layer from skarbiec is not a file */
        int fl = *d[i]->sektory ? fcntl(d[i]->fd, F_GETFL) : -1;
        d[i]->bezposrednio = fl >= 0 && fcntl(d[i]->fd, F_SETFL, fl | O_DIRECT) == 0;
        if (*d[i]->sektory)
            k1_log(TAG, "obraz %s: %s", d[i]->id + 10,
                   d[i]->bezposrednio ? "czytany z pominięciem pamięci podręcznej K1" : "czytany przez pamięć podręczną");
    }
}

static void konfig(const struct dysk_ro *d, uint32_t od, uint8_t *dst, uint32_t n)
{
    struct virtio_blk_config c;
    memset(&c, 0, sizeof c);
    c.capacity = *d->sektory;
    c.seg_max = VQ_MAKS - 2; /* the header and the status take two descriptors */
    c.blk_size = BLOK;
    memcpy(dst, (const uint8_t *)&c + od, n);
}

/* `dl` bytes from byte `od` of the device into p: straight (buffered), or whole blocks through the aligned buffer. */
static int czytaj(const struct dysk_ro *d, uint8_t *p, uint64_t dl, uint64_t od)
{
    uint64_t poczatek = od & ~(uint64_t)(BLOK - 1), koniec = (od + dl + BLOK - 1) & ~(uint64_t)(BLOK - 1);
    if (!d->bezposrednio)
        return pread(d->fd, p, (size_t)dl, (off_t)od) == (ssize_t)dl ? 0 : -1;
    if (koniec - poczatek > sizeof bufor || pread(d->fd, bufor, (size_t)(koniec - poczatek), (off_t)poczatek) !=
                                                (ssize_t)(koniec - poczatek))
        return -1;
    memcpy(p, bufor + (od - poczatek), (size_t)dl);
    return 0;
}

/* Reads `dl` bytes from sector `sektor` into the writable pieces of the chain (without its last byte: the status). */
static int odczyt(const struct dysk_ro *d, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl)
{
    uint64_t od = sektor * SEKTOR, zrobione = 0;
    int i;
    for (i = l->n_odczyt; i < l->n && zrobione < dl; i++) {
        uint64_t ile = l->k[i].dl < dl - zrobione ? l->k[i].dl : dl - zrobione;
        if (czytaj(d, l->k[i].p, ile, od + zrobione) != 0)
            return -1;
        zrobione += ile;
    }
    return 0;
}

/* One request: its status, or -1 when the machine must end (*powod). */
static int zadanie(const struct dysk_ro *d, const struct vq_lancuch *l, uint32_t *zapisane, const char **powod)
{
    struct naglowek h;
    uint8_t status = VIRTIO_BLK_S_OK;
    uint64_t dane, sektory = *d->sektory;
    if (l->dl_odczyt < sizeof h || l->dl_zapis < 1 || vq_czytaj(l, 0, &h, sizeof h) != sizeof h) {
        *powod = "virtio-blk: prośba bez nagłówka albo bez miejsca na wynik";
        return -1;
    }
    dane = l->dl_zapis - 1;
    *zapisane = 1;
    switch (h.typ) {
    case VIRTIO_BLK_T_IN:
        if (dane > ZADANIE_MAKS) {
            *powod = "virtio-blk: odczyt dłuższy niż limit";
            return -1;
        }
        if (dane % SEKTOR != 0 || h.sektor > sektory || dane / SEKTOR > sektory - h.sektor ||
            odczyt(d, l, h.sektor, dane) != 0)
            status = VIRTIO_BLK_S_IOERR;
        else
            *zapisane = (uint32_t)dane + 1;
        break;
    case VIRTIO_BLK_T_OUT:
        *powod = "virtio-blk: zapis do obrazu tylko do odczytu";
        return -1;
    case VIRTIO_BLK_T_FLUSH:
        break;
    case VIRTIO_BLK_T_GET_ID: {
        char id[VIRTIO_BLK_ID_BYTES] = { 0 };
        uint64_t n = dane < sizeof id ? dane : sizeof id;
        strncpy(id, d->id, sizeof id);
        vq_zapisz(l, 0, id, n);
        *zapisane = (uint32_t)n + 1;
        break;
    }
    default:
        status = VIRTIO_BLK_S_UNSUPP;
        break;
    }
    vq_zapisz(l, l->dl_zapis - 1, &status, 1); /* the status: always the last writable byte (audit V2) */
    return 0;
}

static int powiadom(const struct dysk_ro *d, struct mmio_urz *u, int k, const char **powod)
{
    struct vq_lancuch l;
    int w, bylo = 0;
    while ((w = vq_wez(&u->q[k], u->pamiec, &l, powod)) > 0) {
        uint32_t zapisane = 0;
        if (zadanie(d, &l, &zapisane, powod) != 0)
            return -1;
        vq_oddaj(&u->q[k], u->pamiec, l.glowa, zapisane);
        bylo = 1;
    }
    if (bylo)
        mmio_uzyte(u);
    return w;
}

static void konfig_obraz(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n)
{
    (void)u;
    konfig(&obraz, od, dst, n);
}

static int powiadom_obraz(struct mmio_urz *u, int k, const char **powod)
{
    return powiadom(&obraz, u, k, powod);
}

static void konfig_warstwa(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n)
{
    (void)u;
    konfig(&warstwa, od, dst, n);
}

static int powiadom_warstwa(struct mmio_urz *u, int k, const char **powod)
{
    if (warstwa_skarb()) { /* 0.14.0 step 1b: its own thread reads skarbiec (warstwa_skarb.c) */
        warstwa_skarb_powiadom(u);
        return 0;
    }
    return powiadom(&warstwa, u, k, powod);
}

static void reset_warstwa(struct mmio_urz *u)
{
    if (warstwa_skarb())
        warstwa_skarb_reset(u);
}

#define CECHY ((1ull << VIRTIO_BLK_F_RO) | (1ull << VIRTIO_BLK_F_SEG_MAX) | (1ull << VIRTIO_BLK_F_BLK_SIZE))
const struct mmio_ops blk_ops = {
    .id = VIRTIO_ID_BLOCK,
    .cechy = CECHY,
    .n_kolejek = 1,
    .rozmiar_konfig = sizeof(struct virtio_blk_config),
    .konfig_czytaj = konfig_obraz,
    .powiadom = powiadom_obraz,
};

const struct mmio_ops warstwa_ops = {
    .id = VIRTIO_ID_BLOCK,
    .cechy = CECHY,
    .n_kolejek = 1,
    .rozmiar_konfig = sizeof(struct virtio_blk_config),
    .konfig_czytaj = konfig_warstwa,
    .powiadom = powiadom_warstwa,
    .reset = reset_warstwa,
};
