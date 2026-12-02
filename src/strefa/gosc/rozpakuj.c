/* K1 gosc — the reader of an application's package: the tar part (rozpakuj.h; the gzip part: gzip.c). Pure. Formats
 * read: ustar (POSIX "ustar\0" "00" and GNU "ustar " " \0"), with the long names of GNU ('L') and of POSIX pax ('x':
 * only "path" and "size" mean something here, other keys are skipped; 'g': skipped). Everything else — links, devices,
 * FIFOs, sparse files, numbers in base 256 — rejects the package. */
#include "rozpakuj.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOK 512u

struct stan {
    const uint8_t *tar;
    size_t n, poz;
    const char *katalog;
    char (*nazwy)[ROZP_NAZWA_MAKS + 1]; /* the names seen (folders end with "/"), against repeats and lost parents */
    int ile;
    char dluga[ROZP_NAZWA_MAKS + 1];    /* the next entry's name from 'L' or pax "path" ("": none) */
    long long rozmiar;                  /* the next entry's size from pax "size" (-1: none) */
};

/* An octal field (digits, then NUL or spaces to its end; leading spaces allowed): its value, or -1. */
static long long osemkowo(const uint8_t *p, size_t n)
{
    long long v = 0;
    size_t i = 0;
    int cyfry = 0;
    while (i < n && p[i] == ' ')
        i++;
    for (; i < n && p[i] >= '0' && p[i] <= '7'; i++, cyfry++) {
        if (v > (1ll << 40))
            return -1;
        v = v * 8 + (p[i] - '0');
    }
    for (; i < n; i++)
        if (p[i] != '\0' && p[i] != ' ')
            return -1;
    return cyfry > 0 ? v : -1;
}

static int pusty_blok(const uint8_t *b)
{
    for (unsigned i = 0; i < BLOK; i++)
        if (b[i] != 0)
            return 0;
    return 1;
}

static int suma_dobra(const uint8_t *h)
{
    long long zapisana = osemkowo(h + 148, 8);
    unsigned long s = 0;
    for (unsigned i = 0; i < BLOK; i++)
        s += (i >= 148 && i < 156) ? (unsigned)' ' : h[i];
    return zapisana >= 0 && (unsigned long)zapisana == s;
}

int rozpakuj_nazwa_dobra(const char *nazwa)
{
    size_t dl = strlen(nazwa), czesc = 0;
    int czesci = 1;
    if (dl == 0 || dl > ROZP_NAZWA_MAKS)
        return 0;
    for (size_t i = 0; i <= dl; i++) {
        unsigned char c = (unsigned char)nazwa[i];
        if (c == '/' || c == '\0') {
            if (czesc == 0 || (czesc == 1 && nazwa[i - 1] == '.') ||
                (czesc == 2 && nazwa[i - 1] == '.' && nazwa[i - 2] == '.'))
                return 0; /* "", "." and ".." parts: also a leading "/" and "//" */
            if (c == '/' && ++czesci > ROZP_GLEBOKOSC_MAKS)
                return 0;
            czesc = 0;
        } else if (c < 0x20 || c > 0x7e || c == '\\') {
            return 0;
        } else {
            czesc++;
        }
    }
    return 1;
}

/* A field of text (not NUL-terminated when full) appended to `w`. */
static void dopisz(char *w, size_t maks, const uint8_t *p, size_t n)
{
    size_t d = strlen(w), i;
    for (i = 0; i < n && p[i] != '\0' && d + 1 < maks; i++)
        w[d++] = (char)p[i];
    w[d] = '\0';
}

/* The records of a pax header ("<len> key=value\n" each): "path" and "size" kept for the next entry. */
static int pax(struct stan *s, const uint8_t *p, size_t n)
{
    size_t i = 0;
    while (i < n) {
        size_t dl = 0, j = i, r;
        while (j < n && p[j] >= '0' && p[j] <= '9' && dl < 100000)
            dl = dl * 10 + (size_t)(p[j++] - '0');
        if (j == i || j >= n || p[j] != ' ' || dl < 5 || dl > n - i || p[i + dl - 1] != '\n')
            return ROZP_NAGLOWEK;
        r = j + 1; /* key=value from r to i + dl - 1 */
        if (dl - (r - i) > 5 && memcmp(p + r, "path=", 5) == 0) {
            size_t v = i + dl - 1 - (r + 5);
            if (v == 0 || v > ROZP_NAZWA_MAKS || memchr(p + r + 5, '\0', v) != NULL)
                return ROZP_NAZWA;
            memcpy(s->dluga, p + r + 5, v);
            s->dluga[v] = '\0';
        } else if (dl - (r - i) > 5 && memcmp(p + r, "size=", 5) == 0) {
            long long v = 0;
            size_t k;
            for (k = r + 5; k < i + dl - 1; k++) {
                if (p[k] < '0' || p[k] > '9' || v > (1ll << 40))
                    return ROZP_NAGLOWEK;
                v = v * 10 + (p[k] - '0');
            }
            if (k == r + 5)
                return ROZP_NAGLOWEK;
            s->rozmiar = v;
        }
        i += dl;
    }
    return ROZP_OK;
}

/* The name of an entry under the top folder: its part after "<katalog>/" into `rel` ("" — the folder itself). */
static int nazwa_wpisu(struct stan *s, const uint8_t *h, int katalog, char *rel)
{
    int posix = memcmp(h + 257, "ustar\0", 6) == 0; /* GNU's header has other fields where POSIX has the prefix */
    char pelna[ROZP_NAZWA_MAKS + 2] = "";
    size_t dk = strlen(s->katalog), dl;
    if (s->dluga[0]) {
        memcpy(pelna, s->dluga, strlen(s->dluga) + 1);
    } else {
        if (posix && h[345] != '\0') { /* ustar's prefix */
            dopisz(pelna, sizeof pelna, h + 345, 155);
            dopisz(pelna, sizeof pelna, (const uint8_t *)"/", 1);
        }
        dopisz(pelna, sizeof pelna, h, 100);
    }
    dl = strlen(pelna);
    if (katalog && dl > 0 && pelna[dl - 1] == '/')
        pelna[--dl] = '\0';
    if (dl > ROZP_NAZWA_MAKS || strncmp(pelna, s->katalog, dk) != 0)
        return ROZP_NAZWA;
    if (pelna[dk] == '\0') {
        rel[0] = '\0';
        return katalog ? ROZP_OK : ROZP_NAZWA; /* the top folder is a folder */
    }
    if (pelna[dk] != '/' || !rozpakuj_nazwa_dobra(pelna + dk + 1))
        return ROZP_NAZWA;
    memcpy(rel, pelna + dk + 1, strlen(pelna + dk + 1) + 1);
    return ROZP_OK;
}

/* Not seen before, and its folder was (the top folder always is). Remembered. */
static int nowa_nazwa(struct stan *s, const char *rel, int katalog)
{
    const char *k = strrchr(rel, '/');
    int rodzic = k == NULL;
    if (s->ile >= ROZP_WPISY_MAKS)
        return ROZP_LIMIT;
    for (int i = 0; i < s->ile; i++) {
        size_t d = strlen(s->nazwy[i]);
        if (strcmp(s->nazwy[i], rel) == 0 || (d == strlen(rel) + 1 && strncmp(s->nazwy[i], rel, d - 1) == 0))
            return ROZP_POWTORZONA; /* the same name, as a file or as a folder */
        if (k != NULL && d == (size_t)(k - rel) + 1 && s->nazwy[i][d - 1] == '/' && strncmp(s->nazwy[i], rel, d - 1) == 0)
            rodzic = 1;
    }
    if (!rodzic)
        return ROZP_NAZWA;
    snprintf(s->nazwy[s->ile++], ROZP_NAZWA_MAKS + 1, katalog ? "%s/" : "%s", rel);
    return ROZP_OK;
}

/* One header and its data at s->poz; *koniec = 1 at the end of the archive. f NULL: only the rules. */
static int wpis(struct stan *s, rozp_fn f, void *u, int *koniec)
{
    const uint8_t *h = s->tar + s->poz;
    char typ, rel[ROZP_NAZWA_MAKS + 1];
    long long rozmiar, tryb;
    size_t bloki;
    int r, katalog;
    if (s->n - s->poz < BLOK)
        return ROZP_OBCIETA;
    if (pusty_blok(h)) { /* the end: the rest only zeros */
        for (size_t i = s->poz; i < s->n; i++)
            if (s->tar[i] != 0)
                return ROZP_NAGLOWEK;
        *koniec = 1;
        return s->dluga[0] || s->rozmiar >= 0 ? ROZP_NAGLOWEK : ROZP_OK;
    }
    if (!suma_dobra(h))
        return ROZP_SUMA;
    if (!(memcmp(h + 257, "ustar\0" "00", 8) == 0 || memcmp(h + 257, "ustar  \0", 8) == 0))
        return ROZP_NAGLOWEK;
    typ = (char)h[156];
    rozmiar = osemkowo(h + 124, 12);
    tryb = osemkowo(h + 100, 8);
    if (rozmiar < 0 || tryb < 0)
        return ROZP_NAGLOWEK;
    if ((typ == '0' || typ == '\0') && s->rozmiar >= 0)
        rozmiar = s->rozmiar;
    if ((unsigned long long)rozmiar > ROZP_TAR_MAKS)
        return ROZP_LIMIT;
    bloki = ((size_t)rozmiar + BLOK - 1) / BLOK;
    if (bloki > (s->n - s->poz) / BLOK - 1)
        return ROZP_OBCIETA;
    s->poz += BLOK;
    if (typ == 'L' || typ == 'x' || typ == 'g') { /* a header of the next entry, or of all ('g': skipped) */
        if (s->dluga[0] || (typ == 'L' && (rozmiar < 2 || rozmiar > ROZP_NAZWA_MAKS + 1)))
            return ROZP_NAGLOWEK;
        if (typ == 'L') {
            if (s->tar[s->poz + (size_t)rozmiar - 1] != '\0' || memchr(s->tar + s->poz, '\0', (size_t)rozmiar - 1))
                return ROZP_NAZWA;
            memcpy(s->dluga, s->tar + s->poz, (size_t)rozmiar);
        } else if (typ == 'x' && (r = pax(s, s->tar + s->poz, (size_t)rozmiar)) != ROZP_OK) {
            return r;
        }
        s->poz += bloki * BLOK;
        return ROZP_OK;
    }
    if (typ != '0' && typ != '\0' && typ != '5')
        return ROZP_TYP; /* links, devices, FIFOs, sparse files … */
    katalog = typ == '5';
    if (katalog && rozmiar != 0)
        return ROZP_NAGLOWEK;
    r = nazwa_wpisu(s, h, katalog, rel);
    s->dluga[0] = '\0';
    s->rozmiar = -1;
    if (r != ROZP_OK)
        return r;
    if (rel[0] != '\0' && (r = nowa_nazwa(s, rel, katalog)) != ROZP_OK)
        return r;
    if (f != NULL) {
        struct rozp_wpis w = { rel, katalog, !katalog && (tryb & 0111) != 0, katalog ? NULL : s->tar + s->poz, (size_t)rozmiar };
        if (f(u, &w) != 0)
            return ROZP_ODMOWA;
    }
    s->poz += bloki * BLOK;
    return ROZP_OK;
}

static int przejdz(const uint8_t *tar, size_t n, const char *katalog, rozp_fn f, void *u)
{
    struct stan s = { tar, n, 0, katalog, NULL, 0, "", -1 };
    int koniec = 0, r = ROZP_OK, wpisy = 0;
    if (n % BLOK != 0)
        return ROZP_OBCIETA;
    s.nazwy = malloc(sizeof *s.nazwy * ROZP_WPISY_MAKS);
    if (s.nazwy == NULL)
        return ROZP_LIMIT;
    while (r == ROZP_OK && !koniec) {
        if (++wpisy > 2 * ROZP_WPISY_MAKS + 2)
            r = ROZP_LIMIT;
        else
            r = wpis(&s, f, u, &koniec);
    }
    free(s.nazwy);
    return r;
}

int rozpakuj_tar(const uint8_t *tar, size_t n, const char *katalog, rozp_fn f, void *u)
{
    int r;
    if (katalog == NULL || katalog[0] == '\0' || strchr(katalog, '/') != NULL || !rozpakuj_nazwa_dobra(katalog))
        return ROZP_NAZWA;
    r = przejdz(tar, n, katalog, NULL, NULL); /* the rules first: nothing is written of a bad package */
    return r != ROZP_OK || f == NULL ? r : przejdz(tar, n, katalog, f, u);
}
