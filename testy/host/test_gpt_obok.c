/* Host test of K1 beside another system (0.14.8 step 2, ADR 0076): the write window (src/wspolne/k1_okno_zapisu.c) and K1's
 * entries in someone else's GPT (src/instalator/gpt_obok.c).
 *   test_gpt_obok KATALOG — the images of testy/host/obrazy_gpt_obok.sh (sfdisk, Windows with free space): K1 added in
 *   the free space as the writing program does it (every write checked against the window), then K1 taken away —
 *   the table byte for byte as before; the Makefile lets sfdisk read the table in between (obok.img-k1). Also: a free
 *   space too small, damaged copies, entries that are not K1's, new partitions over others, a 4096 B table in memory.
 * Images are sparse files read and written with pread / pwrite. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "gpt.h"
#include "gpt_czytaj.h"
#include "gpt_obok.h"
#include "k1_bajty.h"
#include "k1_mapa.h"
#include "k1_okno_zapisu.h"
#include "k1_test_host.h"

#define MIB (1024ull * 1024ull)

static int czytaj_plik(void *ctx, uint64_t bajt, void *buf, uint32_t n)
{
    return pread(*(int *)ctx, buf, n, (off_t)bajt) == (ssize_t)n ? 0 : -1;
}

static int otworz(const char *kat, const char *nazwa, uint64_t *sektory)
{
    char p[512];
    int fd;
    snprintf(p, sizeof p, "%s/%s", kat, nazwa);
    fd = open(p, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "brak obrazu %s\n", p);
        exit(2);
    }
    *sektory = (uint64_t)lseek(fd, 0, SEEK_END) / 512;
    return fd;
}

static struct k1_mapa_dysk mapa(int *fd, uint64_t sektory)
{
    struct k1_gpt_we we = { czytaj_plik, fd };
    struct k1_mapa_dysk d;
    memset(&d, 0, sizeof d);
    d.sektor = 512;
    d.sektory = sektory;
    EXPECT(k1_gpt_czytaj(&we, &d) == 0);
    return d;
}

static struct k1_gpt_tablica t, t2;
static uint8_t przed_g[512], przed_z[512], przed_w[K1_GPT_WPISY_MAKS_BAJTY];

/* As the writing program: the copy first (entries, header), then the main table — each write inside the window. */
static int zapisz(int fd, const struct k1_okno *o, const struct k1_gpt_tablica *tb)
{
    uint64_t s = tb->sektor;
    struct {
        const void *b;
        uint64_t dl, lba;
    } z[4] = { { tb->wpisy, tb->wpisy_dl, tb->z.wpisy_lba }, { tb->zapasowy, s, tb->g.drugi },
               { tb->wpisy, tb->wpisy_dl, tb->g.wpisy_lba }, { tb->glowny, s, 1 } };
    for (int i = 0; i < 4; i++) {
        if (!k1_okno_pozwala(o, z[i].lba * s, z[i].dl))
            return -1;
        if (pwrite(fd, z[i].b, z[i].dl, (off_t)(z[i].lba * s)) != (ssize_t)z[i].dl)
            return -1;
    }
    return 0;
}

/* The window never lets a byte of a partition of the map through (except of segments a..b). */
static int okno_bez_partycji(const struct k1_okno *o, const struct k1_mapa_dysk *d, int a, int b)
{
    for (int i = 0; i < d->n; i++) {
        if (d->c[i].rodzaj == K1_CZ_WOLNE || (i >= a && i <= b))
            continue;
        for (uint64_t s = d->c[i].od; s < d->c[i].od + d->c[i].dl; s += d->c[i].dl / 7 + 1)
            if (k1_okno_pozwala(o, s * d->sektor, d->sektor))
                return 0;
        if (k1_okno_pozwala(o, d->c[i].od * d->sektor, 1) ||
            k1_okno_pozwala(o, (d->c[i].od + d->c[i].dl) * d->sektor - 1, 1))
            return 0;
    }
    return 1;
}

static void obok(const char *kat)
{
    static const uint8_t losowe[32] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                                        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32 };
    uint64_t sektory;
    int fd = otworz(kat, "obok.img", &sektory), w, a, b;
    struct k1_gpt_we we = { czytaj_plik, &fd };
    struct k1_mapa_dysk d = mapa(&fd, sektory);
    struct k1_gpt_uklad u;
    struct k1_okno o;
    uint32_t usun[2], nic[2] = { 0, 0 };

    /* the map: EFI, MSR, Windows (BitLocker), free ~24 GiB, recovery */
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == 0);
    w = k1_okno_najwieksze_wolne(&d);
    EXPECT(w == 3 && d.c[w].rodzaj == K1_CZ_WOLNE && k1_mapa_mib(d.c[w].dl, 512) > K1_OKNO_MIN_MIB);
    EXPECT(k1_okno_miejsce_k1(&d, 1, &a, &b) == -1); /* no K1 yet */
    {
        int z = 7;
        uint64_t mib = k1_mapa_mib(d.c[w].od, 512);
        EXPECT(k1_okno_wybierz(&d, 0, mib, &a, &b, &z) == 0 && a == w && b == w && z == 0);
        EXPECT(k1_okno_wybierz(&d, 0, mib + 1, &a, &b, &z) == -1 && k1_okno_wybierz(&d, 0, 1, &a, &b, &z) == -1);
        EXPECT(k1_okno_wybierz(&d, 1, 0, &a, &b, &z) == -1); /* nothing to take away */
    }

    /* the window: LBA 1..first partition, the free space, the end of the disk — never LBA 0, never a partition */
    EXPECT(k1_okno_zbuduj(&d, w, w, &o) == 0);
    EXPECT(o.n == 3 && o.c[0].od == 1 && o.c[0].dl == 2047);
    EXPECT(!k1_okno_pozwala(&o, 0, 512) && k1_okno_pozwala(&o, 512, 512) && !k1_okno_pozwala(&o, 2047 * 512, 1024));
    EXPECT(k1_okno_pozwala(&o, d.c[w].od * 512, MIB) && !k1_okno_pozwala(&o, d.c[w].od * 512 - 1, 2));
    EXPECT(k1_okno_pozwala(&o, (sektory - 1) * 512, 512) && !k1_okno_pozwala(&o, (sektory - 1) * 512, 1024));
    EXPECT(!k1_okno_pozwala(&o, 512, 0) && !k1_okno_pozwala(&o, UINT64_MAX - 10, 20));
    EXPECT(okno_bez_partycji(&o, &d, w, w));
    EXPECT(k1_okno_zbuduj(&d, w, w - 1, &o) == -1 && k1_okno_zbuduj(&d, 0, d.n, &o) == -1);
    EXPECT(k1_okno_zbuduj(&d, w, w, &o) == 0);

    /* the table: read whole, K1 in the free space */
    EXPECT(k1_gpt_tablica_czytaj(&we, 512, sektory, &t) == 0);
    memcpy(przed_g, t.glowny, 512);
    memcpy(przed_z, t.zapasowy, 512);
    memcpy(przed_w, t.wpisy, t.wpisy_dl);
    EXPECT(k1_gpt_obok_uklad(512, sektory, d.c[w].od, d.c[w].od + d.c[w].dl, &u) == 0);
    EXPECT(u.efi_od == d.c[w].od && u.efi_do - u.efi_od + 1 == 3072 * 2048 && u.dane_do + 1 == d.c[w].od + d.c[w].dl);
    t2 = t;
    EXPECT(k1_gpt_zmien(&t2, nic, &u, losowe) == 0);
    /* only two entries changed (the first empty ones: 5 and 6), the copies consistent */
    EXPECT(memcmp(t2.wpisy, przed_w, 4 * 128) == 0 && memcmp(t2.wpisy + 6 * 128, przed_w + 6 * 128, t.wpisy_dl - 6 * 128) == 0);
    EXPECT(k1_gpt_wpis_k1(t2.wpisy + 4 * 128) == 1 && k1_gpt_wpis_k1(t2.wpisy + 5 * 128) == 2);
    {
        struct k1_gpt_nagl h;
        EXPECT(k1_gpt_nagl_sprawdz(t2.glowny, 512, sektory, 1, &h) == 1 && h.crc_wpisow == k1_crc32(t2.wpisy, t2.wpisy_dl));
        EXPECT(k1_gpt_nagl_sprawdz(t2.zapasowy, 512, sektory, t.g.drugi, &h) == 1);
        EXPECT(memcmp(t2.glowny + 20, przed_g + 20, 68) == 0); /* the rest of the header as it was */
    }
    EXPECT(zapisz(fd, &o, &t2) == 0);

    /* negative: a second K1 over the first, a K1 over Windows, taking Windows' entry away */
    EXPECT(k1_gpt_tablica_czytaj(&we, 512, sektory, &t2) == 0);
    EXPECT(k1_gpt_zmien(&t2, nic, &u, losowe) == -1);
    {
        struct k1_gpt_uklad zle = u;
        uint32_t windows[2] = { 3, 0 };
        zle.efi_od = d.c[2].od + 10;
        zle.efi_do = zle.efi_od + 100;
        zle.dane_od = zle.efi_do + 1;
        zle.dane_do = zle.dane_od + 100;
        EXPECT(k1_gpt_zmien(&t2, windows, NULL, losowe) == -1);
        EXPECT(k1_gpt_wpisy_k1(&t2, usun) == 0 && usun[0] == 5 && usun[1] == 6);
        EXPECT(k1_gpt_zmien(&t2, usun, &zle, losowe) == -1);
        EXPECT(k1_gpt_wpisy_k1(&t2, usun) == 0); /* a refused change leaves the table as it was */
    }

    /* the map now: K1's place, and the window for taking it away / putting it anew */
    d = mapa(&fd, sektory);
    EXPECT(k1_okno_najwieksze_wolne(&d) == -1); /* one K1 on a disk */
    EXPECT(k1_okno_miejsce_k1(&d, 0, &a, &b) == 0 && a == 3 && b == 4);
    EXPECT(k1_okno_miejsce_k1(&d, 1, &a, &b) == 0 && a == 3 && b == 4); /* K1 took the whole free space */
    {
        int z = 0;
        uint64_t mib = k1_mapa_mib(d.c[3].od, 512);
        EXPECT(k1_okno_wybierz(&d, 0, mib, &a, &b, &z) == 0 && a == 3 && b == 4 && z == 1); /* K1 anew in its place */
        EXPECT(k1_okno_wybierz(&d, 0, mib + 3072, &a, &b, &z) == -1); /* not inside K1's place */
        EXPECT(k1_okno_wybierz(&d, 1, 0, &a, &b, &z) == 0 && a == 3 && b == 4);
    }
    EXPECT(k1_okno_zbuduj(&d, a, b, &o) == 0 && okno_bez_partycji(&o, &d, a, b));
    close(fd);
    /* a copy for sfdisk (the Makefile), then K1 away again */
    {
        char p[600];
        snprintf(p, sizeof p, "cp --sparse=always %s/obok.img %s/obok.img-k1", kat, kat);
        EXPECT(system(p) == 0);
    }
    fd = otworz(kat, "obok.img", &sektory);
    EXPECT(k1_gpt_tablica_czytaj(&we, 512, sektory, &t2) == 0 && k1_gpt_wpisy_k1(&t2, usun) == 0);
    EXPECT(k1_gpt_zmien(&t2, usun, NULL, losowe) == 0);
    EXPECT(zapisz(fd, &o, &t2) == 0);
    EXPECT(k1_gpt_tablica_czytaj(&we, 512, sektory, &t2) == 0);
    EXPECT(memcmp(t2.glowny, przed_g, 512) == 0 && memcmp(t2.zapasowy, przed_z, 512) == 0 &&
           memcmp(t2.wpisy, przed_w, t.wpisy_dl) == 0);
    close(fd);
}

static void maly(const char *kat)
{
    uint64_t sektory;
    int fd = otworz(kat, "maly.img", &sektory), w;
    struct k1_mapa_dysk d = mapa(&fd, sektory);
    struct k1_gpt_uklad u;
    w = k1_okno_najwieksze_wolne(&d);
    EXPECT(w >= 0 && k1_mapa_mib(d.c[w].dl, 512) < K1_OKNO_MIN_MIB);
    EXPECT(k1_gpt_obok_uklad(512, sektory, d.c[w].od, d.c[w].od + d.c[w].dl, &u) == -1);
    close(fd);
}

/* A 4096 B disk (sfdisk 2.39 cannot make one in a file): K1's own table (k1_gpt_zbuduj) in a sparse file of 20 GiB —
 * K1 away and anew into the space it left (OD_NOWA on a shared disk), then damaged copies. */
static void zapisz_k1(int fd, const struct k1_gpt_uklad *u, const uint8_t *g, const uint8_t *z, const uint8_t *wpisy)
{
    EXPECT(pwrite(fd, g, 4096, 4096) == 4096 && pwrite(fd, wpisy, K1_GPT_WPISY_BAJTY, 2 * 4096) == K1_GPT_WPISY_BAJTY);
    EXPECT(pwrite(fd, z, 4096, (off_t)((u->sektory - 1) * 4096)) == 4096 &&
           pwrite(fd, wpisy, K1_GPT_WPISY_BAJTY, (off_t)((u->sektory - 1 - u->wpisy_sektory) * 4096)) == K1_GPT_WPISY_BAJTY);
}

static void sektor4k(const char *kat)
{
    static uint8_t mbr[4096], g[4096], z[4096], wpisy[K1_GPT_WPISY_BAJTY];
    static const uint8_t losowe[48] = { 7, 1, 2, 3 };
    struct k1_gpt_uklad u, nowy;
    struct k1_gpt_nagl h;
    uint64_t bajty = 20ull << 30;
    uint32_t usun[2];
    char nazwa[512];
    int fd;
    struct k1_gpt_we we = { czytaj_plik, &fd };
    snprintf(nazwa, sizeof nazwa, "%s/k1-4k.img", kat);
    fd = open(nazwa, O_RDWR | O_CREAT | O_TRUNC, 0600);
    EXPECT(fd >= 0 && ftruncate(fd, (off_t)bajty) == 0);
    EXPECT(k1_gpt_uklad(bajty, 4096, &u) == 0);
    k1_gpt_zbuduj(&u, losowe, mbr, g, z, wpisy);
    zapisz_k1(fd, &u, g, z, wpisy);
    EXPECT(k1_gpt_tablica_czytaj(&we, 4096, u.sektory, &t) == 0);
    EXPECT(k1_gpt_wpisy_k1(&t, usun) == 0 && usun[0] == 1 && usun[1] == 2);
    EXPECT(k1_gpt_obok_uklad(4096, u.sektory, u.efi_od, u.dane_do + 1, &nowy) == 0);
    EXPECT(nowy.efi_od == u.efi_od && nowy.efi_do == u.efi_do && nowy.dane_do == u.dane_do);
    EXPECT(k1_gpt_zmien(&t, usun, &nowy, losowe + 1) == 0);
    EXPECT(k1_gpt_wpis_k1(t.wpisy) == 1 && k1_gpt_wpis_k1(t.wpisy + 128) == 2);
    EXPECT(memcmp(t.wpisy + 16, wpisy + 16, 16) != 0); /* a new GUID */
    EXPECT(k1_gpt_nagl_sprawdz(t.glowny, 4096, u.sektory, 1, &h) == 1);
    EXPECT(k1_gpt_nagl_sprawdz(t.zapasowy, 4096, u.sektory, u.sektory - 1, &h) == 1);
    /* a damaged copy, then copies with different entries: K1 changes nothing; a sector size K1 does not know */
    z[60] ^= 1;
    zapisz_k1(fd, &u, g, z, wpisy);
    EXPECT(k1_gpt_tablica_czytaj(&we, 4096, u.sektory, &t) == 1);
    z[60] ^= 1;
    zapisz_k1(fd, &u, g, z, wpisy);
    wpisy[300] ^= 1;
    EXPECT(pwrite(fd, wpisy, sizeof wpisy, (off_t)((u.sektory - 1 - u.wpisy_sektory) * 4096)) == (ssize_t)sizeof wpisy);
    EXPECT(k1_gpt_tablica_czytaj(&we, 4096, u.sektory, &t) == 1);
    EXPECT(k1_gpt_tablica_czytaj(&we, 1024, u.sektory, &t) == 1);
    close(fd);
    unlink(nazwa);
}

/* 0.16.0 (ADR 0081): the owner's "Nowy K" — a second NTFS partition made in Windows for K1, too little free space:
 * K1 takes that partition (and the free space after it); Windows, the first and largest NTFS, never. */
static void nowyk(const char *kat)
{
    static const uint8_t losowe[32] = { 9, 8, 7 };
    uint64_t sektory;
    int fd = otworz(kat, "nowyk.img", &sektory), a, b, z = 0;
    struct k1_gpt_we we = { czytaj_plik, &fd };
    struct k1_mapa_dysk d = mapa(&fd, sektory), zle;
    struct k1_gpt_uklad u;
    struct k1_okno o;
    uint32_t nic[2] = { 0, 0 };
    /* the map: EFI, MSR, Windows (NTFS), Nowy K (NTFS), free ~2.3 GiB, recovery */
    EXPECT(d.n == 6 && d.c[2].rodzaj == K1_CZ_WINDOWS && d.c[3].rodzaj == K1_CZ_WINDOWS && d.c[3].nr == 4 &&
           d.c[4].rodzaj == K1_CZ_WOLNE && k1_mapa_mib(d.c[4].dl, 512) < K1_OKNO_MIN_MIB);
    EXPECT(k1_okno_partycja(&d, 3, &a, &b) == 0 && a == 3 && b == 4);
    for (int i = 0; i < d.n; i++) /* EFI, MSR, Windows itself, free space, recovery: never */
        EXPECT(i == 3 || k1_okno_partycja(&d, i, &a, &b) == -1);
    EXPECT(k1_okno_wybierz(&d, 0, k1_mapa_mib(d.c[3].od, 512), &a, &b, &z) == 0 && a == 3 && b == 4 && z == 2);
    EXPECT(k1_okno_wybierz(&d, 0, k1_mapa_mib(d.c[2].od, 512), &a, &b, &z) == -1); /* Windows' start */
    zle = d; /* BitLocker on it; a data partition larger than Windows (D:) — the first NTFS still Windows */
    zle.c[3].flagi = K1_CZ_FL_BITLOCKER;
    EXPECT(k1_okno_partycja(&zle, 3, &a, &b) == -1);
    zle = d;
    zle.c[3].dl = d.c[2].dl + 1;
    EXPECT(k1_okno_partycja(&zle, 3, &a, &b) == -1 && k1_okno_partycja(&zle, 2, &a, &b) == -1);
    zle.c[3].rodzaj = K1_CZ_DANE; /* FAT / exFAT: never Windows itself */
    EXPECT(k1_okno_partycja(&zle, 3, &a, &b) == 0);
    zle = d;
    zle.c[3].dl = 16000ull * 2048; /* with the free space after it less than 16 GiB */
    zle.c[4].od = zle.c[3].od + zle.c[3].dl;
    zle.c[4].dl = d.c[4].od + d.c[4].dl - zle.c[4].od;
    EXPECT(k1_mapa_mib(zle.c[4].od + zle.c[4].dl - zle.c[3].od, 512) >= K1_OKNO_MIN_MIB); /* then still enough */
    zle.c[4].rodzaj = K1_CZ_LINUX;
    EXPECT(k1_okno_partycja(&zle, 3, &a, &b) == -1);
    /* the window: the partition and the free space, never Windows */
    EXPECT(k1_okno_zbuduj(&d, 3, 4, &o) == 0 && okno_bez_partycji(&o, &d, 3, 4));
    EXPECT(!k1_okno_pozwala(&o, d.c[2].od * 512, 512) && k1_okno_pozwala(&o, d.c[3].od * 512, MIB));
    /* the table: only an entry of basic data exactly over that partition goes, then K1 into its place */
    EXPECT(k1_gpt_tablica_czytaj(&we, 512, sektory, &t) == 0);
    t2 = t;
    EXPECT(k1_gpt_usun_obcy(&t2, 4, d.c[3].od, d.c[3].od + d.c[3].dl - 2) == -1);
    EXPECT(k1_gpt_usun_obcy(&t2, 1, d.c[0].od, d.c[0].od + d.c[0].dl - 1) == -1); /* EFI: not basic data */
    EXPECT(k1_gpt_usun_obcy(&t2, 7, 0, 0) == -1 && k1_gpt_usun_obcy(&t2, 0, 0, 0) == -1);
    EXPECT(memcmp(t2.wpisy, t.wpisy, t.wpisy_dl) == 0);
    EXPECT(k1_gpt_obok_uklad(512, sektory, d.c[3].od, d.c[4].od + d.c[4].dl, &u) == 0 && u.efi_od == d.c[3].od);
    EXPECT(k1_gpt_zmien(&t2, nic, &u, losowe) == -1); /* over Nowy K's entry while it is there */
    EXPECT(k1_gpt_usun_obcy(&t2, 4, d.c[3].od, d.c[3].od + d.c[3].dl - 1) == 0);
    EXPECT(k1_gpt_zmien(&t2, nic, &u, losowe) == 0);
    EXPECT(k1_gpt_wpis_k1(t2.wpisy + 3 * 128) == 1 && k1_gpt_wpis_k1(t2.wpisy + 5 * 128) == 2);
    EXPECT(memcmp(t2.wpisy, t.wpisy, 3 * 128) == 0 && memcmp(t2.wpisy + 4 * 128, t.wpisy + 4 * 128, 128) == 0);
    EXPECT(zapisz(fd, &o, &t2) == 0);
    d = mapa(&fd, sektory); /* now: K1 where Nowy K was, Windows as it was */
    EXPECT(d.c[2].rodzaj == K1_CZ_WINDOWS && d.c[3].rodzaj == K1_CZ_K1_EFI && d.c[4].rodzaj == K1_CZ_K1_DANE &&
           k1_okno_miejsce_k1(&d, 0, &a, &b) == 0 && a == 3 && b == 4);
    close(fd);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "użycie: test_gpt_obok KATALOG\n");
        return 2;
    }
    obok(argv[1]);
    maly(argv[1]);
    nowyk(argv[1]);
    sektor4k(argv[1]);
    return K1_TEST_KONIEC("test_gpt_obok");
}
