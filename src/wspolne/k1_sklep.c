/* K1 — the catalog of the Sklep. See k1_sklep.h. */
#include "k1_sklep.h"

#include <string.h>

#include "k1_bajty.h"
#include "k1_ogloszenie.h"

static int zera(const uint8_t *b, size_t od, size_t do_)
{
    for (; od < do_; od++)
        if (b[od] != 0)
            return 0;
    return 1;
}

/* One entry's rules (both ways): its number after the one before, a line K1 reads as an image line with nothing after
 * it in a slot (an image in skarbiec stands alone), no NUL inside. */
static int wpis_dobry(struct k1_sklep_wpis *w, uint32_t poprzedni)
{
    if (w->nr == 0 || w->nr > 255 || w->nr <= poprzedni || w->dl == 0 || w->dl > K1_SKLEP_LINIA_MAKS ||
        memchr(w->linia, '\0', w->dl) != NULL)
        return 0;
    w->linia[w->dl] = '\0';
    return k1_obraz_strefy_czytaj(w->linia, w->dl, &w->o) == 0 && w->o.za == 0;
}

int k1_sklep_czytaj(const uint8_t *b, size_t n, struct k1_sklep *s)
{
    uint32_t i;
    memset(s, 0, sizeof *s);
    if (n < K1_SKLEP_NAGLOWEK + 64 || n > K1_SKLEP_BAJTY_MAKS || memcmp(b, "K1K1", 4) != 0 || k1_c32(b + 4) != 1)
        goto zle;
    s->wersja = k1_c32(b + 8);
    s->n = k1_c32(b + 12);
    s->podpisano = k1_c64(b + 16);
    memcpy(s->klucz_id, b + 24, 8);
    memcpy(s->baza, b + 32, 32);
    s->dl = k1_c32(b + 64);
    if (s->wersja == 0 || s->wersja > 0xffffffu || s->n > K1_SKLEP_MAKS || s->podpisano == 0 ||
        s->dl != K1_SKLEP_NAGLOWEK + s->n * K1_SKLEP_WPIS || (size_t)s->dl + 64 != n || !zera(b, 68, K1_SKLEP_NAGLOWEK))
        goto zle;
    for (i = 0; i < s->n; i++) {
        const uint8_t *p = b + K1_SKLEP_NAGLOWEK + (size_t)i * K1_SKLEP_WPIS;
        struct k1_sklep_wpis *w = &s->w[i];
        w->nr = k1_c32(p);
        w->dl = k1_c32(p + 4);
        if (w->dl == 0 || w->dl > K1_SKLEP_LINIA_MAKS)
            goto zle;
        memcpy(w->linia, p + 8, w->dl);
        if (!wpis_dobry(w, i > 0 ? s->w[i - 1].nr : 0) || !zera(p, 8 + w->dl, K1_SKLEP_WPIS))
            goto zle;
    }
    return 0;
zle:
    memset(s, 0, sizeof *s);
    return -1;
}

size_t k1_sklep_zbuduj(struct k1_sklep *s, uint8_t *b, size_t maks)
{
    uint32_t i;
    size_t dl = K1_SKLEP_NAGLOWEK + (size_t)s->n * K1_SKLEP_WPIS;
    if (s->wersja == 0 || s->wersja > 0xffffffu || s->n > K1_SKLEP_MAKS || s->podpisano == 0 || maks < dl + 64)
        return 0;
    for (i = 0; i < s->n; i++)
        if (!wpis_dobry(&s->w[i], i > 0 ? s->w[i - 1].nr : 0))
            return 0;
    memset(b, 0, dl);
    memcpy(b, "K1K1", 4);
    k1_z32(b + 4, 1);
    k1_z32(b + 8, s->wersja);
    k1_z32(b + 12, s->n);
    k1_z64(b + 16, s->podpisano);
    memcpy(b + 24, s->klucz_id, 8);
    memcpy(b + 32, s->baza, 32);
    k1_z32(b + 64, (uint32_t)dl);
    for (i = 0; i < s->n; i++) {
        uint8_t *p = b + K1_SKLEP_NAGLOWEK + (size_t)i * K1_SKLEP_WPIS;
        k1_z32(p, s->w[i].nr);
        k1_z32(p + 4, s->w[i].dl);
        memcpy(p + 8, s->w[i].linia, s->w[i].dl);
    }
    s->dl = (uint32_t)dl;
    return dl;
}

int k1_sklep_swiezy(const struct k1_sklep *s, uint64_t teraz)
{
    return s->podpisano != 0 && (teraz <= s->podpisano || teraz - s->podpisano <= K1_OGL_WAZNE);
}

const struct k1_sklep_wpis *k1_sklep_wpis(const struct k1_sklep *s, uint32_t nr)
{
    uint32_t i;
    for (i = 0; i < s->n && i < K1_SKLEP_MAKS; i++)
        if (s->w[i].nr == nr)
            return &s->w[i];
    return NULL;
}

static int cyfra(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

int k1_sklep_ta_sama_baza(const char *hex, const uint8_t b[32])
{
    int i;
    for (i = 0; i < 32; i++) {
        int g = cyfra(hex[2 * i]), d = g < 0 ? -1 : cyfra(hex[2 * i + 1]);
        if (d < 0 || (uint8_t)(g << 4 | d) != b[i])
            return 0;
    }
    return 1;
}

int k1_sklep_zwloka(struct k1_sklep_zwloka *z, const char *linia, uint64_t teraz)
{
    if (linia == NULL || linia[0] == '\0' || strlen(linia) > K1_SKLEP_LINIA_MAKS) {
        memset(z, 0, sizeof *z); /* withdrawn: what was seen is forgotten (a later return waits again) */
        return 0;
    }
    if (strcmp(z->linia, linia) != 0) {
        memset(z, 0, sizeof *z);
        strcpy(z->linia, linia);
        z->widziane = teraz;
        return 0;
    }
    if (!z->potwierdzone && teraz >= z->widziane && teraz - z->widziane >= K1_OGL_ZWLOKA)
        z->potwierdzone = 1;
    return z->potwierdzone;
}

uint64_t k1_sklep_zwloka_zostalo(const struct k1_sklep_zwloka *z, uint64_t teraz)
{
    if (z->linia[0] == '\0' || z->potwierdzone)
        return 0;
    if (teraz < z->widziane)
        return K1_OGL_ZWLOKA;
    return teraz - z->widziane >= K1_OGL_ZWLOKA ? 0 : K1_OGL_ZWLOKA - (teraz - z->widziane);
}
