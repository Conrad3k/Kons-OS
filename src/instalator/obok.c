/* K1 instalator — the modes OBOK and USUN (0.14.8 step 2, ADR 0076): K1 on a disk it shares with another system.
 *   fd 4  OBOK: the stick's K1-EFI (checked by main.c first); USUN: /dev/null
 *   fd 5  the write window: a device-mapper device as large as the disk that nadzorca built over only the sectors this
 *         job may change (the table's two places, the chosen space) — any other sector is an I/O error from the kernel
 * Here the same window is worked out again from the table read through it (k1_okno_zbuduj) and every write is checked
 * against it before pwrite (main.c pisz_cel) — two layers. Someone else's partitions are never read nor written; their
 * entries in the table stay byte for byte (gpt_obok.c). Order: K1's partitions first, the table last — the copy, then
 * the main one; an interruption before the main table leaves the disk as it was (K1 not on it, the other system whole).
 * The log has only numbers — never a name from the disk. */
#include <errno.h>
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

static int czytaj_cel(void *ctx, uint64_t bajt, void *buf, uint32_t n)
{
    (void)ctx;
    return k1_czytaj_calosc(FD_CEL, buf, n, bajt);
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
    if (k1_gpt_czytaj(&we, &mapa) != 0 || (t = k1_gpt_tablica_czytaj(&we, mapa.sektor, mapa.sektory, &tablica)) < 0)
        return K1_INST_BLAD_ZAPIS;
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
    if (pisz_cel(t->wpisy, t->wpisy_dl, t->z.wpisy_lba * s) != 0 || pisz_cel(t->zapasowy, s, t->g.drugi * s) != 0 ||
        fdatasync(FD_CEL) != 0 || pisz_cel(t->wpisy, t->wpisy_dl, t->g.wpisy_lba * s) != 0 || pisz_cel(t->glowny, s, s) != 0 ||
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
    int a, b, zastap, r = wczytaj(sektor);
    if (r != 0)
        return r;
    if (k1_okno_wybierz(&mapa, 0, mib, &a, &b, &zastap) != 0) {
        k1_log(TAG, "obok: na dysku nie ma miejsca od %llu MiB, o które proszono", (unsigned long long)mib);
        return K1_INST_BLAD_TABLICA;
    }
    if (k1_okno_zbuduj(&mapa, a, b, &okno) != 0 || (zastap && k1_gpt_wpisy_k1(&tablica, usun) != 0))
        return K1_INST_BLAD_TABLICA;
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
           zastap ? " (od nowa w miejscu K1)" : "", (unsigned long long)k1_mapa_mib(mapa.sektory, mapa.sektor), sektor,
           (unsigned long long)mib, K1_GPT_EFI_MIB, (unsigned long long)k1_mapa_mib(u.dane_do - u.dane_od + 1, u.sektor), mapa.n);
    /* 1. the start of K1-DANE (skarbiec formats it; on K1 anew: the old vault's keys go) */
    etap(1, K1_INST_ETAP_CZYSZCZENIE);
    if (zeruj(u.dane_od * u.sektor, K1_GPT_MIB) != 0 || fdatasync(FD_CEL) != 0) {
        k1_log(TAG, "czyszczenie nieudane: %s", strerror(errno));
        return K1_INST_BLAD_ZAPIS;
    }
    /* 2. + 3. the system, read back and compared, the boot files checked */
    r = zapisz_efi(zr, u.efi_od * u.sektor, 3, 95);
    if (r != 0)
        return r;
    /* 4. the table, last: K1's entries (the old ones away on K1 anew), every other byte as it was */
    if (k1_gpt_zmien(&tablica, usun, &u, losowe) != 0) {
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
