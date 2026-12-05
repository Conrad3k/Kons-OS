/* K1 instalator — the modes OBOK and USUN (0.14.8 step 2, ADR 0076): K1 on a disk it shares with another system.
 *   fd 4  OBOK: the stick's K1-EFI (checked by main.c first); USUN: /dev/null
 *   fd 5  the write window: a device-mapper device as large as the disk that nadzorca built over only the sectors this
 *         job may change (the table's two places, the chosen space) — any other sector is an I/O error from the kernel
 * Here the same window is worked out again from the table read through it (k1_okno_zbuduj) and every write is checked
 * against it before pwrite (main.c pisz_cel) — two layers. Someone else's partitions are never read nor written; their
 * entries in the table stay byte for byte (gpt_obok.c) — but for the one partition the user chose for K1 to take whole
 * (ADR 0081: in the window, its entry replaced by K1's, after the typed USUŃ). Order: K1's partitions first, the table last — the copy, then
 * the main one; an interruption before the main table leaves the disk as it was (K1 not on it, the other system whole).
 * The table is read and written with O_DIRECT, sector by sector: through the page cache a read of LBA 1 would read the
 * whole page with LBA 0 (outside the window — an I/O error), and at the end of the disk the page of the copy may hold
 * the last sectors of someone else's partition. K1's own space begins and ends on a MiB: it goes through the cache.
 * The log has only numbers — never a name from the disk. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/random.h>
#include <unistd.h>

#include "gpt_czytaj.h"
#include "gpt_obok.h"
#include "k1_io.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_mapa.h"
#include "obok.h"
#include "siec.h"

#define TAG "K1-INSTALATOR"

static struct k1_mapa_dysk mapa;
static struct k1_gpt_tablica tablica;
static struct k1_okno okno;
static uint8_t odbicie[K1_GPT_WPISY_MAKS_BAJTY + 4096] __attribute__((aligned(4096))); /* whole sectors, O_DIRECT */

/* O_DIRECT on the window (1) or off (0): 0 or -1. */
static int bezposrednio(int tak)
{
    int f = fcntl(FD_CEL, F_GETFL);
    return f < 0 ? -1 : fcntl(FD_CEL, F_SETFL, tak ? f | O_DIRECT : f & ~O_DIRECT);
}

/* The whole sectors around [bajt, bajt + n) into `odbicie`; *od = the first one's byte. 0 or -1. */
static int czytaj_sektory(uint64_t bajt, uint32_t n, uint64_t *od, uint64_t *dl)
{
    uint64_t s = mapa.sektor;
    *od = bajt / s * s;
    *dl = (bajt + n + s - 1) / s * s - *od;
    if (*dl > sizeof odbicie) {
        errno = EINVAL;
        return -1;
    }
    return k1_czytaj_calosc(FD_CEL, odbicie, (size_t)*dl, *od);
}

static int czytaj_cel(void *ctx, uint64_t bajt, void *buf, uint32_t n)
{
    uint64_t od, dl;
    (void)ctx;
    if (czytaj_sektory(bajt, n, &od, &dl) != 0)
        return -1;
    memcpy(buf, odbicie + (bajt - od), n);
    return 0;
}

/* A part of the table (`n` bytes at sector-aligned `bajt`) in whole sectors: the rest of the last one as it was. */
static int pisz_tablice(const void *b, uint32_t n, uint64_t bajt)
{
    uint64_t od, dl;
    if (czytaj_sektory(bajt, n, &od, &dl) != 0 || od != bajt)
        return -1;
    memcpy(odbicie, b, n);
    return pisz_cel(odbicie, (size_t)dl, od);
}

/* The map and the table of the disk behind the window (both read through it: someone else's partitions are I/O errors
 * there — a Microsoft data partition stays "Windows"). 0 or K1_INST_BLAD_*. */
static int wczytaj(int sektor)
{
    struct k1_gpt_we we = { czytaj_cel, NULL };
    off_t r = lseek(FD_CEL, 0, SEEK_END);
    int t;
    if (r <= 0 || (sektor != 512 && sektor != 4096) || (uint64_t)r % (uint64_t)sektor != 0)
        return K1_INST_BLAD_ARG;
    memset(&mapa, 0, sizeof mapa);
    mapa.sektor = (uint32_t)sektor;
    mapa.sektory = (uint64_t)r / (uint64_t)sektor;
    if (bezposrednio(1) != 0 || k1_gpt_czytaj(&we, &mapa) != 0 ||
        (t = k1_gpt_tablica_czytaj(&we, mapa.sektor, mapa.sektory, &tablica)) < 0 || bezposrednio(0) != 0) {
        k1_log(TAG, "obok: odczyt tablicy partycji przez okno zapisu nieudany: %s", strerror(errno));
        return K1_INST_BLAD_ZAPIS;
    }
    if (mapa.stan != K1_MAPA_GPT || mapa.flagi != 0 || t != 0) {
        k1_log(TAG, "obok: tablica partycji nie do zmiany (stan %d, flagi %d)", mapa.stan, mapa.flagi);
        return K1_INST_BLAD_TABLICA;
    }
    return 0;
}

/* The table with the change made in memory: the copy (entries, header), sync, the main one, sync. */
static int zapisz_tablice(void)
{
    const struct k1_gpt_tablica *t = &tablica;
    uint64_t s = t->sektor;
    etap(96, K1_INST_ETAP_PARTYCJE);
    if (fdatasync(FD_CEL) != 0 || bezposrednio(1) != 0 || pisz_tablice(t->wpisy, t->wpisy_dl, t->z.wpisy_lba * s) != 0 ||
        pisz_tablice(t->zapasowy, (uint32_t)s, t->g.drugi * s) != 0 || fdatasync(FD_CEL) != 0 ||
        pisz_tablice(t->wpisy, t->wpisy_dl, t->g.wpisy_lba * s) != 0 || pisz_tablice(t->glowny, (uint32_t)s, s) != 0 ||
        fdatasync(FD_CEL) != 0) {
        k1_log(TAG, "zapis tablicy partycji nieudany: %s", strerror(errno));
        return K1_INST_BLAD_ZAPIS;
    }
    etap(100, K1_INST_ETAP_PARTYCJE);
    return 0;
}

int obok_instaluj(int sektor, uint64_t mib, const struct k1_uklad *zr)
{
    struct k1_gpt_uklad u;
    uint8_t losowe[32];
    uint32_t usun[2] = { 0, 0 };
    int a, b, p = -1, zastap, r = wczytaj(sektor);
    if (r != 0)
        return r;
    if (k1_okno_wybierz(&mapa, 0, mib, &a, &b, &zastap) != 0) {
        k1_log(TAG, "obok: na dysku nie ma miejsca od %llu MiB, o które proszono", (unsigned long long)mib);
        return K1_INST_BLAD_TABLICA;
    }
    if (k1_okno_zbuduj(&mapa, a, b, &okno) != 0 || (zastap == 1 && k1_gpt_wpisy_k1(&tablica, usun) != 0))
        return K1_INST_BLAD_TABLICA;
    if (zastap == 2) /* the partition K1 takes (k1_okno_partycja: free space around it at most) */
        for (p = a; p < b && mapa.c[p].rodzaj == K1_CZ_WOLNE; p++)
            ;
    okno_zapisu = &okno;
    if (k1_gpt_obok_uklad(mapa.sektor, mapa.sektory, mapa.c[a].od, mapa.c[b].od + mapa.c[b].dl, &u) != 0) {
        k1_log(TAG, "obok: za mało miejsca (%llu MiB, potrzeba %u MiB)",
               (unsigned long long)k1_mapa_mib(mapa.c[b].od + mapa.c[b].dl - mapa.c[a].od, mapa.sektor), K1_OKNO_MIN_MIB);
        return K1_INST_BLAD_MALY;
    }
    if (zr->fat_bajty > (u.efi_do - u.efi_od + 1) * u.sektor)
        return K1_INST_BLAD_ZRODLO;
    if (getrandom(losowe, sizeof losowe, 0) != (ssize_t)sizeof losowe)
        return K1_INST_BLAD_ZAPIS;
    k1_log(TAG, "instalacja obok innego systemu%s: dysk %llu MiB (sektor %d B), miejsce od %llu MiB, K1-EFI %u MiB, K1-DANE "
                "%llu MiB; części dysku: %d, inne nietknięte",
           zastap == 1   ? " (od nowa w miejscu K1)"
           : zastap == 2 ? " (w miejscu partycji przygotowanej dla K1)"
                         : "",
           (unsigned long long)k1_mapa_mib(mapa.sektory, mapa.sektor), sektor,
           (unsigned long long)mib, K1_GPT_EFI_MIB, (unsigned long long)k1_mapa_mib(u.dane_do - u.dane_od + 1, u.sektor), mapa.n);
    /* 1. the start of K1-DANE (skarbiec formats it; on K1 anew: the old vault's keys go) */
    etap(1, K1_INST_ETAP_CZYSZCZENIE);
    if (zeruj(u.dane_od * u.sektor, K1_GPT_MIB) != 0 || (p >= 0 && zeruj(mapa.c[p].od * mapa.sektor, K1_GPT_MIB) != 0) ||
        fdatasync(FD_CEL) != 0) { /* the partition taken: its start too — no old file system recognised there */
        k1_log(TAG, "czyszczenie nieudane: %s", strerror(errno));
        return K1_INST_BLAD_ZAPIS;
    }
    /* 2. + 3. the system, read back and compared, the boot files checked */
    r = zapisz_efi(zr, u.efi_od * u.sektor, 3, 95);
    if (r != 0)
        return r;
    /* 4. the table, last: K1's entries (the old ones away on K1 anew), every other byte as it was */
    if ((p >= 0 && k1_gpt_usun_obcy(&tablica, mapa.c[p].nr, mapa.c[p].od, mapa.c[p].od + mapa.c[p].dl - 1) != 0) ||
        k1_gpt_zmien(&tablica, usun, &u, losowe) != 0) {
        k1_log(TAG, "obok: nowe partycje nie mieszczą się w tablicy (brak wolnych wpisów albo nakładanie)");
        return K1_INST_BLAD_TABLICA;
    }
    r = zapisz_tablice();
    if (r == 0)
        k1_log(TAG, "gotowe: K1 zainstalowany obok innego systemu (K1-EFI i K1-DANE dopisane do tablicy)");
    return r;
}

int obok_usun(int sektor)
{
    uint32_t usun[2];
    int a, b, i, r = wczytaj(sektor);
    if (r != 0)
        return r;
    if (k1_okno_wybierz(&mapa, 1, 0, &a, &b, &i) != 0 || k1_okno_zbuduj(&mapa, a, b, &okno) != 0 ||
        k1_gpt_wpisy_k1(&tablica, usun) != 0) {
        k1_log(TAG, "usuwanie: na dysku nie ma jednego K1 (K1-EFI i K1-DANE obok siebie)");
        return K1_INST_BLAD_TABLICA;
    }
    okno_zapisu = &okno;
    k1_log(TAG, "usuwanie K1 z dysku: partycje %u i %u, %llu MiB wraca jako wolne miejsce", (unsigned)usun[0], (unsigned)usun[1],
           (unsigned long long)k1_mapa_mib(mapa.c[b].od + mapa.c[b].dl - mapa.c[a].od, mapa.sektor));
    /* 1. the starts of K1's partitions: the vault's header with its wrapped key, the FAT of K1-EFI */
    etap(1, K1_INST_ETAP_CZYSZCZENIE);
    for (i = a; i <= b; i++)
        if (mapa.c[i].rodzaj != K1_CZ_WOLNE && zeruj(mapa.c[i].od * mapa.sektor, K1_GPT_MIB) != 0) {
            k1_log(TAG, "czyszczenie nieudane: %s", strerror(errno));
            return K1_INST_BLAD_ZAPIS;
        }
    if (fdatasync(FD_CEL) != 0)
        return K1_INST_BLAD_ZAPIS;
    /* 2. the table: K1's two entries away */
    if (k1_gpt_zmien(&tablica, usun, NULL, (const uint8_t[32]){ 0 }) != 0)
        return K1_INST_BLAD_TABLICA;
    r = zapisz_tablice();
    if (r == 0)
        k1_log(TAG, "gotowe: K1 usunięty z dysku");
    return r;
}
