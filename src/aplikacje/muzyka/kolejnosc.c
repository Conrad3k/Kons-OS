/* K1 Muzyka — the order of the library and the names shown (0.17.5, ADR 0084). Pure: testy/host/test_muzyka_aplikacja.c.
 * The order: by performer, then album, then the track's number, then its title (A-Z as a-z, as in Pliki); a track
 * without a tag sorts by what stands for it — "Nieznany wykonawca", "Bez albumu", the file's name — so it is never
 * lost among the others. Part of Muzyka (muzyka.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_liczba.h"
#include "muzyka.h"

const char *muz_wykonawca(const struct utwor *u)
{
    return u->o.wykonawca[0] != '\0' ? u->o.wykonawca : "Nieznany wykonawca";
}

const char *muz_album(const struct utwor *u)
{
    return u->o.album[0] != '\0' ? u->o.album : "Bez albumu";
}

const char *muz_tytul(const struct utwor *u, char *buf, size_t n)
{
    const char *kropka;
    size_t dl;
    if (u->o.tytul[0] != '\0')
        return u->o.tytul;
    kropka = strrchr(u->nazwa, '.');
    dl = kropka != NULL && kropka != u->nazwa ? (size_t)(kropka - u->nazwa) : strlen(u->nazwa);
    if (dl >= n)
        dl = n - 1;
    memcpy(buf, u->nazwa, dl);
    buf[dl] = '\0';
    return buf;
}

/* <0, 0, >0 — A-Z as a-z (the same rule as k1_dok_przed) */
static int tekst(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        unsigned x = (unsigned char)*a, y = (unsigned char)*b;
        x = x >= 'A' && x <= 'Z' ? x + 32 : x;
        y = y >= 'A' && y <= 'Z' ? y + 32 : y;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return (*a != '\0') - (*b != '\0');
}

int muz_ten_sam_album(const struct utwor *a, const struct utwor *b)
{
    return tekst(muz_wykonawca(a), muz_wykonawca(b)) == 0 && tekst(muz_album(a), muz_album(b)) == 0;
}

int muz_przed(const struct utwor *a, const struct utwor *b)
{
    char ta[K1_DOK_NAZWA], tb[K1_DOK_NAZWA];
    int r = tekst(muz_wykonawca(a), muz_wykonawca(b));
    if (r == 0)
        r = tekst(muz_album(a), muz_album(b));
    if (r == 0 && a->o.nr != b->o.nr) /* a number before none */
        r = a->o.nr == 0 ? 1 : b->o.nr == 0 ? -1 : a->o.nr < b->o.nr ? -1 : 1;
    if (r == 0)
        r = tekst(muz_tytul(a, ta, sizeof ta), muz_tytul(b, tb, sizeof tb));
    if (r == 0)
        r = tekst(a->nazwa, b->nazwa);
    return r < 0;
}

static const struct utwor *sortowane; /* qsort takes no context */

static int porownaj(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    if (muz_przed(&sortowane[a], &sortowane[b]))
        return -1;
    if (muz_przed(&sortowane[b], &sortowane[a]))
        return 1;
    return (a > b) - (a < b);
}

void muz_uloz(const struct utwor *u, int n, int *kol)
{
    for (int i = 0; i < n; i++)
        kol[i] = i;
    sortowane = u;
    qsort(kol, (size_t)n, sizeof kol[0], porownaj);
}

static const char *format(int typ)
{
    switch (typ) {
    case K1_TYP_MP3: return "MP3";
    case K1_TYP_FLAC: return "FLAC";
    case K1_TYP_WAV: return "WAV";
    case K1_TYP_VORBIS: return "Ogg Vorbis";
    default: return "?";
    }
}

void muz_szczegoly(const struct k1_muz_opis *o, char *t, size_t n)
{
    char bity[32] = "", czest[32] = "";
    if (o->bity > 0)
        snprintf(bity, sizeof bity, "  ·  %d %s", o->bity, k1_odmiana(o->bity, "bit", "bity", "bitów"));
    if (o->czestotliwosc > 0 && o->czestotliwosc % 1000 == 0)
        snprintf(czest, sizeof czest, "  ·  %u kHz", o->czestotliwosc / 1000);
    else if (o->czestotliwosc > 0)
        snprintf(czest, sizeof czest, "  ·  %u,%u kHz", o->czestotliwosc / 1000, o->czestotliwosc % 1000 / 100);
    snprintf(t, n, "%s%s%s", format(o->typ), bity, czest);
}
