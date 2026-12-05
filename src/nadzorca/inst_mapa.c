/* K1 nadzorca — the map of the disks for the Instalator window (0.14.8 step 1, ADR 0072). Part of nadzorca (main.c).
 * The tables of the disks are someone else's data (#234): nadzorca does not read them. It asks the writing program in
 * the mode K1_INST_MAPA — a memfd with the question (the disks of the window's list, their sector size and sectors) and
 * the disks opened read only — and checks its answer field by field (k1_mapa_sprawdz) before any of it goes to the
 * window (INST_MAPA, INST_CZESC: kinds and sizes, never a name from a disk) or into the report. */
#include "nadzorca.h"

#include "k1_mapa.h"
#include "k1_memfd.h"

static int mapa_fd = -1;
static struct k1_mapa pytanie;
static struct k1_mapa mapa;
static int mapa_jest;
/* the disks the map is of, by name (audit 0.16.0, N3): the map is found by its number in a list, and the list or the
 * map may be newer than what the window shows (a rescan, the report's own map) — a job checks the name too */
static char nazwy_pytania[K1_MAPA_DYSKI][32], nazwy[K1_MAPA_DYSKI][32];

int inst_mapa_start(const struct k1_dyski *l)
{
    uint32_t sektor[K1_MAPA_DYSKI];
    uint64_t sektory[K1_MAPA_DYSKI];
    int fds[1 + K1_MAPA_DYSKI], i, r, n = l->n > (int)K1_MAPA_DYSKI ? (int)K1_MAPA_DYSKI : l->n;
    if (n <= 0 || mapa_fd >= 0)
        return -1;
    for (i = 0; i < n; i++) {
        sektor[i] = (uint32_t)l->d[i].sektor;
        sektory[i] = l->d[i].bajty / (uint64_t)l->d[i].sektor;
        snprintf(nazwy_pytania[i], sizeof nazwy_pytania[i], "%s", l->d[i].nazwa);
    }
    k1_mapa_pytanie(&pytanie, n, sektor, sektory);
    mapa_fd = k1_memfd_nowy("k1-mapa");
    if (mapa_fd < 0 || pwrite(mapa_fd, &pytanie, sizeof pytanie, 0) != (ssize_t)sizeof pytanie) {
        if (mapa_fd >= 0)
            close(mapa_fd);
        mapa_fd = -1;
        return -1;
    }
    fds[0] = mapa_fd;
    for (i = 0; i < n; i++) { /* read only: the kernel lets the writing program write nothing here */
        fds[1 + i] = otworz_urzadzenie(l->d[i].nazwa, O_RDONLY);
        if (fds[1 + i] < 0)
            fds[1 + i] = zero; /* its size is not the question's: the writing program leaves the disk out */
    }
    r = inst_uruchom(fds, 1 + n, K1_INST_MAPA, ZADANIE_MAPA, 512, n);
    for (i = 0; i < n; i++)
        if (fds[1 + i] != zero)
            close(fds[1 + i]);
    if (r != 0) {
        close(mapa_fd);
        mapa_fd = -1;
        return -1;
    }
    k1_log(TAG, "instalator: mapa dysków (%d) — pytanie do programu zapisującego (pid %d)", n, (int)instalator()->pid);
    return 0;
}

const struct k1_mapa *inst_mapa_wynik(int wynik)
{
    static uint8_t b[sizeof(struct k1_mapa)];
    mapa_jest = 0;
    if (mapa_fd < 0)
        return NULL;
    if (wynik == 0 && pread(mapa_fd, b, sizeof b, 0) == (ssize_t)sizeof b)
        mapa_jest = k1_mapa_sprawdz(b, sizeof b, &pytanie, &mapa) == 0;
    if (mapa_jest)
        memcpy(nazwy, nazwy_pytania, sizeof nazwy);
    close(mapa_fd);
    mapa_fd = -1;
    k1_log(TAG, "instalator: mapa dysków %s", mapa_jest ? "sprawdzona" : wynik == 0 ? "odrzucona (pole poza zakresem)"
                                                                                  : "bez odpowiedzi");
    return mapa_jest ? &mapa : NULL;
}

const struct k1_mapa *inst_mapa_ostatnia(void)
{
    return mapa_jest ? &mapa : NULL;
}

const struct k1_mapa_dysk *inst_mapa_dysku(int nr, const char *nazwa)
{
    if (!mapa_jest || nr < 1 || nr > mapa.n || strcmp(nazwy[nr - 1], nazwa) != 0)
        return NULL;
    return &mapa.d[nr - 1];
}

int inst_mapa_komunikaty(const struct k1_mapa *m, int i, struct k1_komunikat *k, int maks)
{
    const struct k1_mapa_dysk *d;
    int j, n = 0;
    if (m == NULL || i < 0 || i >= m->n || maks < 1 + (int)K1_MAPA_CZESCI)
        return 0;
    d = &m->d[i];
    k[n++] = k1_komunikat_nowy(K1_KOM_INST_MAPA, (uint32_t)i + 1, d->stan, d->n, d->flagi, 0, 0);
    for (j = 0; j < d->n; j++) {
        const struct k1_mapa_czesc *c = &d->c[j];
        uint64_t od = k1_mapa_mib(c->od, d->sektor), dl = k1_mapa_mib(c->dl, d->sektor);
        k[n++] = k1_komunikat_nowy(K1_KOM_INST_CZESC, (uint32_t)i + 1, c->rodzaj, od > INT32_MAX ? INT32_MAX : (int32_t)od,
                                   dl > INT32_MAX ? INT32_MAX : (int32_t)dl, c->flagi, c->nr);
    }
    return n;
}
