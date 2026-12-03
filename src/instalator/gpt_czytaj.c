/* K1 instalator — reading the partition table of any disk into its map. See gpt_czytaj.h. */
#include "gpt_czytaj.h"

#include <string.h>

#include "gpt.h"
#include "k1_bajty.h"

#define WPISY_MAKS_BAJTY (256u * 1024u) /* one copy of the entries: 2048 of 128 B at most */
#define CZESCI_MAKS 255                 /* used entries K1 can number (k1_mapa_czesc.nr) */

struct naglowek {
    uint64_t moj, drugi, pierwszy, ostatni, wpisy_lba;
    uint32_t n, rozmiar, crc_wpisow;
};

struct czesc {
    uint64_t od, do_;
    uint8_t nr, rodzaj, flagi;
};

static uint8_t sektor_buf[4096], wpisy[WPISY_MAKS_BAJTY];
static struct czesc czesci[CZESCI_MAKS];

static int czytaj(const struct k1_gpt_we *we, uint64_t bajt, void *buf, uint32_t n)
{
    return we->czytaj(we->ctx, bajt, buf, n);
}

/* The header at LBA `lba`: 1 a good one (*h), 0 none or bad, -1 an I/O error. *podpis: the signature is there. */
static int naglowek(const struct k1_gpt_we *we, const struct k1_mapa_dysk *d, uint64_t lba, struct naglowek *h, int *podpis)
{
    uint32_t hs, crc;
    uint64_t wpisy_sektory;
    *podpis = 0;
    if (lba >= d->sektory || czytaj(we, lba * d->sektor, sektor_buf, d->sektor) != 0)
        return lba >= d->sektory ? 0 : -1;
    if (memcmp(sektor_buf, "EFI PART", 8) != 0)
        return 0;
    *podpis = 1;
    hs = k1_c32(sektor_buf + 12);
    if (k1_c32(sektor_buf + 8) != 0x00010000u || hs < 92 || hs > d->sektor)
        return 0;
    crc = k1_c32(sektor_buf + 16);
    memset(sektor_buf + 16, 0, 4);
    if (k1_crc32(sektor_buf, hs) != crc)
        return 0;
    h->moj = k1_c64(sektor_buf + 24);
    h->drugi = k1_c64(sektor_buf + 32);
    h->pierwszy = k1_c64(sektor_buf + 40);
    h->ostatni = k1_c64(sektor_buf + 48);
    h->wpisy_lba = k1_c64(sektor_buf + 72);
    h->n = k1_c32(sektor_buf + 80);
    h->rozmiar = k1_c32(sektor_buf + 84);
    h->crc_wpisow = k1_c32(sektor_buf + 88);
    if (h->moj != lba || h->pierwszy < 2 || h->pierwszy > h->ostatni || h->ostatni >= d->sektory || h->n == 0 ||
        h->rozmiar < 128 || h->rozmiar % 8 != 0 || h->rozmiar > 1024 || (uint64_t)h->n * h->rozmiar > WPISY_MAKS_BAJTY)
        return 0;
    wpisy_sektory = ((uint64_t)h->n * h->rozmiar + d->sektor - 1) / d->sektor;
    /* the entries inside the disk, never over the usable range nor over the header itself */
    if (h->wpisy_lba < 1 || h->wpisy_lba >= d->sektory || wpisy_sektory > d->sektory - h->wpisy_lba ||
        !(h->wpisy_lba + wpisy_sektory <= h->pierwszy || h->wpisy_lba > h->ostatni) ||
        (lba >= h->wpisy_lba && lba < h->wpisy_lba + wpisy_sektory))
        return 0;
    return 1;
}

/* The entries of header `h` into `wpisy`: 1 their CRC is right, 0 not, -1 an I/O error. */
static int wpisy_naglowka(const struct k1_gpt_we *we, const struct k1_mapa_dysk *d, const struct naglowek *h)
{
    uint32_t dl = h->n * h->rozmiar;
    if (czytaj(we, h->wpisy_lba * d->sektor, wpisy, dl) != 0)
        return -1;
    return k1_crc32(wpisy, dl) == h->crc_wpisow;
}

/* The name of entry `w` is exactly `nazwa` (UTF-16LE, then 0 or the end of the field). */
static int nazwa_jest(const uint8_t *w, const char *nazwa)
{
    size_t k, l = strlen(nazwa);
    for (k = 0; k < l; k++)
        if (k1_c16(w + 56 + 2 * k) != (uint16_t)(unsigned char)nazwa[k])
            return 0;
    return l == 36 || k1_c16(w + 56 + 2 * l) == 0;
}

/* Microsoft basic data: what begins it decides — BitLocker, NTFS (Windows), else a data partition. */
static void windows_czy_dane(const struct k1_gpt_we *we, const struct k1_mapa_dysk *d, struct czesc *c)
{
    if (czytaj(we, c->od * d->sektor, sektor_buf, d->sektor) != 0)
        return; /* unreadable: stays "Windows" — the careful name */
    if (memcmp(sektor_buf + 3, "-FVE-FS-", 8) == 0)
        c->flagi = K1_CZ_FL_BITLOCKER;
    else if (memcmp(sektor_buf + 3, "NTFS    ", 8) != 0)
        c->rodzaj = K1_CZ_DANE;
}

/* The used entries into `czesci`, sorted by their start: their number, or -1 the table is not usable. */
static int zbierz(const struct k1_gpt_we *we, const struct k1_mapa_dysk *d, const struct naglowek *h)
{
    static const uint8_t zero[16];
    int n = 0, i, j;
    for (i = 0; i < (int)h->n; i++) {
        const uint8_t *w = wpisy + (size_t)i * h->rozmiar;
        struct czesc c;
        if (memcmp(w, zero, 16) == 0)
            continue;
        if (i >= CZESCI_MAKS)
            return -1;
        c.od = k1_c64(w + 32);
        c.do_ = k1_c64(w + 40);
        if (c.od > c.do_ || c.od < h->pierwszy || c.do_ > h->ostatni)
            return -1;
        c.nr = (uint8_t)(i + 1);
        c.flagi = 0;
        c.rodzaj = (uint8_t)k1_mapa_rodzaj_guid(w);
        if (c.rodzaj == K1_CZ_EFI && nazwa_jest(w, "K1-EFI"))
            c.rodzaj = K1_CZ_K1_EFI;
        else if (c.rodzaj == K1_CZ_LINUX && nazwa_jest(w, "K1-DANE"))
            c.rodzaj = K1_CZ_K1_DANE;
        else if (c.rodzaj == K1_CZ_WINDOWS)
            windows_czy_dane(we, d, &c);
        for (j = n; j > 0 && czesci[j - 1].od > c.od; j--)
            czesci[j] = czesci[j - 1];
        czesci[j] = c;
        n++;
    }
    for (i = 1; i < n; i++)
        if (czesci[i].od <= czesci[i - 1].do_)
            return -1; /* overlapping */
    return n;
}

static void dodaj(struct k1_mapa_dysk *d, uint64_t od, uint64_t dl, uint8_t rodzaj, uint8_t flagi, uint8_t nr)
{
    struct k1_mapa_czesc *c;
    if (d->n >= K1_MAPA_CZESCI) {
        d->flagi |= K1_MAPA_FL_WIECEJ;
        return;
    }
    c = &d->c[d->n++];
    memset(c, 0, sizeof *c);
    c->od = od;
    c->dl = dl;
    c->rodzaj = rodzaj;
    c->flagi = flagi;
    c->nr = nr;
}

/* The free space in [od, do_] (inclusive), its ends on MiB boundaries, when at least 1 MiB is left. */
static void wolne(struct k1_mapa_dysk *d, uint64_t od, uint64_t do_)
{
    uint64_t mib = K1_MAPA_MIB / d->sektor, s, e;
    if (do_ < od)
        return;
    s = (od + mib - 1) / mib * mib;
    e = (do_ + 1) / mib * mib;
    if (e > s && e - s >= mib)
        dodaj(d, s, e - s, K1_CZ_WOLNE, 0, 0);
}

static void segmenty(struct k1_mapa_dysk *d, const struct naglowek *h, int n)
{
    uint64_t pos = h->pierwszy;
    int i;
    for (i = 0; i < n; i++) {
        wolne(d, pos, czesci[i].od - 1);
        dodaj(d, czesci[i].od, czesci[i].do_ - czesci[i].od + 1, czesci[i].rodzaj, czesci[i].flagi, czesci[i].nr);
        pos = czesci[i].do_ + 1;
    }
    wolne(d, pos, h->ostatni);
}

/* No usable GPT: an MBR table, an empty disk, or a damaged GPT (its signature, or a protective MBR, is there). */
static int bez_gpt(const struct k1_gpt_we *we, struct k1_mapa_dysk *d, int podpis)
{
    int i, ochronny = 0, inne = 0;
    if (czytaj(we, 0, sektor_buf, d->sektor) != 0)
        return -1;
    if (sektor_buf[510] == 0x55 && sektor_buf[511] == 0xaa)
        for (i = 0; i < 4; i++) {
            uint8_t typ = sektor_buf[446 + 16 * i + 4];
            ochronny |= typ == 0xee;
            inne |= typ != 0 && typ != 0xee;
        }
    d->stan = podpis || ochronny ? K1_MAPA_USZKODZONA : inne ? K1_MAPA_MBR : K1_MAPA_PUSTY;
    return 0;
}

int k1_gpt_czytaj(const struct k1_gpt_we *we, struct k1_mapa_dysk *d)
{
    struct naglowek g, z, *h;
    int ok_g, ok_z, pod_g, pod_z, n;
    d->stan = K1_MAPA_NIEZNANA;
    d->flagi = 0;
    d->n = 0;
    memset(d->c, 0, sizeof d->c);
    if ((d->sektor != 512 && d->sektor != 4096) || d->sektory < 3)
        return -1;
    ok_g = naglowek(we, d, 1, &g, &pod_g);
    if (ok_g < 0)
        return -1;
    if (ok_g == 1 && (ok_g = wpisy_naglowka(we, d, &g)) < 0)
        return -1;
    /* the other copy: where the good header says (a disk that grew keeps it there), else the last sector */
    ok_z = naglowek(we, d, ok_g == 1 && g.drugi > 1 && g.drugi < d->sektory ? g.drugi : d->sektory - 1, &z, &pod_z);
    if (ok_z < 0)
        return -1;
    if (ok_z == 1 && (ok_z = wpisy_naglowka(we, d, &z)) < 0)
        return -1;
    if (ok_g != 1 && ok_z != 1)
        return bez_gpt(we, d, pod_g || pod_z);
    if (ok_g != 1 || ok_z != 1 || z.pierwszy != g.pierwszy || z.ostatni != g.ostatni || z.n != g.n || z.rozmiar != g.rozmiar ||
        z.crc_wpisow != g.crc_wpisow)
        d->flagi |= K1_MAPA_FL_KOPIA;
    h = ok_g == 1 ? &g : &z;
    if (wpisy_naglowka(we, d, h) != 1)
        return -1; /* the entries changed between two reads */
    n = zbierz(we, d, h);
    if (n < 0) {
        d->stan = K1_MAPA_USZKODZONA;
        d->flagi = 0;
        return 0;
    }
    d->stan = K1_MAPA_GPT;
    segmenty(d, h, n);
    return 0;
}
