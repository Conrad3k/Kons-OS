/* K1 instalator — the mode K1_INST_MAPA (0.14.5 step 1, ADR 0072): the map of the disks for the Instalator window.
 *   fd 4  a memfd: nadzorca's question (k1_mapa_pytanie — the disks, their sector size and sectors); the map is written
 *         over it
 *   fd 5… the disks, in the order of the question, opened by nadzorca read only — nothing here can write them
 * Each table is read by gpt_czytaj.c (every field checked); nadzorca checks the answer again (k1_mapa_sprawdz). The log
 * says only numbers and kinds — never a partition's name from a disk (someone else's text). */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "gpt_czytaj.h"
#include "k1_io.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_mapa.h"
#include "mapa.h"
#include "siec.h"

#define TAG "K1-INSTALATOR"
#define FD_DYSKI 5

static int czytaj_dysk(void *ctx, uint64_t bajt, void *buf, uint32_t n)
{
    return k1_czytaj_calosc(*(const int *)ctx, buf, n, bajt);
}

static const char *stan_tekst(int stan)
{
    static const char *const t[] = { "nieodczytany", "pusty", "GPT", "MBR (tylko cały dysk)", "uszkodzona tablica (tylko cały dysk)" };
    return stan >= 0 && stan <= K1_MAPA_STAN_MAKS ? t[stan] : "?";
}

/* One line per disk: its table, its segments as kinds (numbers of K1_CZ_*) and sizes in MiB, the largest free space. */
static void loguj(int i, const struct k1_mapa_dysk *d)
{
    char b[600];
    size_t p = 0;
    uint64_t wolne = 0;
    int j;
    b[0] = '\0';
    for (j = 0; j < d->n && p < sizeof b - 32; j++) {
        uint64_t mib = k1_mapa_mib(d->c[j].dl, d->sektor);
        int w = snprintf(b + p, sizeof b - p, "%s%d:%llu%s", j ? " " : "", d->c[j].rodzaj, (unsigned long long)mib,
                         d->c[j].flagi & K1_CZ_FL_BITLOCKER ? "B" : "");
        p += w > 0 ? (size_t)w : 0;
        if (d->c[j].rodzaj == K1_CZ_WOLNE && mib > wolne)
            wolne = mib;
    }
    k1_log(TAG, "mapa: dysk %d: %s%s%s, części %d [%s], największe wolne %llu MiB", i + 1, stan_tekst(d->stan),
           d->flagi & K1_MAPA_FL_KOPIA ? ", jedna kopia tablicy uszkodzona" : "",
           d->flagi & K1_MAPA_FL_WIECEJ ? ", więcej części niż mieści mapa" : "", d->n, b, (unsigned long long)wolne);
}

int mapa_zadanie(int n)
{
    static struct k1_mapa m;
    int i;
    if (n < 1 || n > (int)K1_MAPA_DYSKI || k1_czytaj_calosc(FD_ZRODLO, &m, sizeof m, 0) != 0 || m.magia != K1_MAPA_MAGIA ||
        m.wersja != K1_MAPA_WERSJA || m.n != n) {
        k1_log(TAG, "mapa: pytanie nadzorcy nieczytelne");
        return K1_INST_BLAD_ARG;
    }
    for (i = 0; i < n; i++) {
        struct k1_mapa_dysk *d = &m.d[i];
        int fd = FD_DYSKI + i;
        struct k1_gpt_we we = { czytaj_dysk, &fd };
        off_t r = lseek(fd, 0, SEEK_END);
        if (r < 0 || (d->sektor != 512 && d->sektor != 4096) || (uint64_t)r != d->sektory * d->sektor) {
            k1_log(TAG, "mapa: dysk %d: rozmiar inny niż w pytaniu — pominięty", i + 1);
            continue;
        }
        if (k1_gpt_czytaj(&we, d) != 0)
            k1_log(TAG, "mapa: dysk %d: odczyt nieudany: %s", i + 1, strerror(errno));
        else
            loguj(i, d);
    }
    if (k1_pisz_calosc(FD_ZRODLO, &m, sizeof m, 0) != 0) {
        k1_log(TAG, "mapa: zapis wyniku nieudany: %s", strerror(errno));
        return K1_INST_BLAD_ZAPIS;
    }
    return 0;
}
