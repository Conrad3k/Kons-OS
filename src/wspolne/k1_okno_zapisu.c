/* K1 — the write window. See k1_okno_zapisu.h. */
#include "k1_okno_zapisu.h"

#include <string.h>

/* A part [od, od + dl) added after the last one (merged when they touch). */
static void dodaj(struct k1_okno *o, uint64_t od, uint64_t dl)
{
    if (dl == 0)
        return;
    if (o->n > 0 && o->c[o->n - 1].od + o->c[o->n - 1].dl == od) {
        o->c[o->n - 1].dl += dl;
        return;
    }
    o->c[o->n].od = od;
    o->c[o->n].dl = dl;
    o->n++;
}

static int mapa_cala(const struct k1_mapa_dysk *d)
{
    return d->stan == K1_MAPA_GPT && d->flagi == 0 && d->n > 0 && d->n <= (int)K1_MAPA_CZESCI &&
           (d->sektor == 512 || d->sektor == 4096) && d->c[0].od >= 1;
}

int k1_okno_zbuduj(const struct k1_mapa_dysk *d, int a, int b, struct k1_okno *o)
{
    uint64_t koniec;
    memset(o, 0, sizeof *o);
    if (!mapa_cala(d) || a < 0 || b < a || b >= d->n)
        return -1;
    koniec = d->c[d->n - 1].od + d->c[d->n - 1].dl;
    if (koniec > d->sektory)
        return -1;
    o->sektor = d->sektor;
    o->sektory = d->sektory;
    dodaj(o, 1, d->c[0].od - 1);
    dodaj(o, d->c[a].od, d->c[b].od + d->c[b].dl - d->c[a].od);
    dodaj(o, koniec, d->sektory - koniec);
    return 0;
}

int k1_okno_pozwala(const struct k1_okno *o, uint64_t bajt, uint64_t n)
{
    int i;
    if (n == 0 || bajt + n < bajt || o->sektor == 0)
        return 0;
    for (i = 0; i < o->n && i < K1_OKNO_CZESCI; i++) {
        uint64_t od = o->c[i].od * o->sektor, dl = o->c[i].dl * o->sektor;
        if (bajt >= od && bajt - od <= dl && n <= dl - (bajt - od))
            return 1;
    }
    return 0;
}

int k1_okno_miejsce_k1(const struct k1_mapa_dysk *d, int z_wolnym, int *a, int *b)
{
    int i, efi = -1, dane = -1, od, do_;
    if (!mapa_cala(d))
        return -1;
    for (i = 0; i < d->n; i++) {
        if (d->c[i].rodzaj == K1_CZ_K1_EFI) {
            if (efi >= 0)
                return -1;
            efi = i;
        } else if (d->c[i].rodzaj == K1_CZ_K1_DANE) {
            if (dane >= 0)
                return -1;
            dane = i;
        }
    }
    if (efi < 0 || dane < 0)
        return -1;
    od = efi < dane ? efi : dane;
    do_ = efi < dane ? dane : efi;
    for (i = od + 1; i < do_; i++)
        if (d->c[i].rodzaj != K1_CZ_WOLNE)
            return -1;
    if (z_wolnym) {
        if (od > 0 && d->c[od - 1].rodzaj == K1_CZ_WOLNE)
            od--;
        if (do_ + 1 < d->n && d->c[do_ + 1].rodzaj == K1_CZ_WOLNE)
            do_++;
    }
    *a = od;
    *b = do_;
    return 0;
}

int k1_okno_najwieksze_wolne(const struct k1_mapa_dysk *d)
{
    int i, w = -1;
    if (!mapa_cala(d))
        return -1;
    for (i = 0; i < d->n; i++) {
        if (d->c[i].rodzaj == K1_CZ_K1_EFI || d->c[i].rodzaj == K1_CZ_K1_DANE)
            return -1; /* one K1 on a disk */
        if (d->c[i].rodzaj == K1_CZ_WOLNE && (w < 0 || d->c[i].dl > d->c[w].dl))
            w = i;
    }
    return w;
}

/* Whether disk d has a partition of K1. */
static int jest_k1(const struct k1_mapa_dysk *d)
{
    for (int i = 0; i < d->n; i++)
        if (d->c[i].rodzaj == K1_CZ_K1_EFI || d->c[i].rodzaj == K1_CZ_K1_DANE)
            return 1;
    return 0;
}

int k1_okno_partycja(const struct k1_mapa_dysk *d, int i, int *a, int *b)
{
    const struct k1_mapa_czesc *c;
    uint64_t s, od, koniec;
    int j;
    if (!mapa_cala(d) || i < 0 || i >= d->n || jest_k1(d))
        return -1;
    c = &d->c[i];
    if ((c->rodzaj != K1_CZ_WINDOWS && c->rodzaj != K1_CZ_DANE) || (c->flagi & K1_CZ_FL_BITLOCKER))
        return -1;
    if (c->rodzaj == K1_CZ_WINDOWS) { /* never Windows itself: not the first NTFS partition, not the largest one */
        int wczesniej = 0, wiekszy = 0;
        for (j = 0; j < d->n; j++) {
            wczesniej |= j < i && d->c[j].rodzaj == K1_CZ_WINDOWS;
            wiekszy |= j != i && d->c[j].rodzaj == K1_CZ_WINDOWS && d->c[j].dl > c->dl;
        }
        if (!wczesniej || !wiekszy)
            return -1;
    }
    *a = i > 0 && d->c[i - 1].rodzaj == K1_CZ_WOLNE ? i - 1 : i;
    *b = i + 1 < d->n && d->c[i + 1].rodzaj == K1_CZ_WOLNE ? i + 1 : i;
    s = K1_MAPA_MIB / d->sektor; /* the room as k1_gpt_obok_uklad lays K1 out in it: whole MiB */
    od = (d->c[*a].od + s - 1) / s;
    koniec = (d->c[*b].od + d->c[*b].dl) / s;
    return koniec > od && koniec - od >= K1_OKNO_MIN_MIB ? 0 : -1;
}

int k1_okno_wybierz(const struct k1_mapa_dysk *d, int usun, uint64_t mib, int *a, int *b, int *zastap)
{
    uint64_t s = d->sektor ? K1_MAPA_MIB / d->sektor : 0;
    int i;
    *zastap = 0;
    if (s == 0)
        return -1;
    if (usun)
        return k1_okno_miejsce_k1(d, 0, a, b);
    for (i = 0; k1_okno_najwieksze_wolne(d) >= 0 && i < d->n; i++) /* any free space; the window offers the largest */
        if (d->c[i].rodzaj == K1_CZ_WOLNE && d->c[i].od % s == 0 && d->c[i].od / s == mib) {
            *a = *b = i;
            return 0;
        }
    for (i = 0; i < d->n; i++) /* a partition K1 may take (audit 0.16.0: "Nowy K" — made in Windows for K1) */
        if (d->c[i].rodzaj != K1_CZ_WOLNE && d->c[i].od % s == 0 && d->c[i].od / s == mib &&
            k1_okno_partycja(d, i, a, b) == 0) {
            *zastap = 2;
            return 0;
        }
    if (k1_okno_miejsce_k1(d, 1, a, b) == 0 && d->c[*a].od % s == 0 && d->c[*a].od / s == mib) {
        *zastap = 1;
        return 0;
    }
    return -1;
}
