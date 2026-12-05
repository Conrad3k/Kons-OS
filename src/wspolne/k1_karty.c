/* K1 — which card (k1_karty.h). */
#include "k1_karty.h"

#include <string.h>

#include "k1_posrednik.h"

/* The connector types of a laptop's own screen (drivers/gpu/drm/drm_connector.c: drm_connector_enum_list). */
static const char *const K1_ZLACZA_WBUDOWANE[] = { "eDP", "LVDS", "DSI" };

int k1_zlacze_wbudowane(const char *nazwa)
{
    for (unsigned i = 0; nazwa != NULL && i < sizeof K1_ZLACZA_WBUDOWANE / sizeof K1_ZLACZA_WBUDOWANE[0]; i++) {
        size_t d = strlen(K1_ZLACZA_WBUDOWANE[i]);
        if (strncmp(nazwa, K1_ZLACZA_WBUDOWANE[i], d) == 0 && nazwa[d] == '-')
            return 1;
    }
    return 0;
}

static int ranga(const struct k1_karta_obrazu *k)
{
    return k->wbudowany ? 3 : k->podlaczony ? 2 : k->zlacza > 0 ? 1 : 0;
}

int k1_karta_ekranu(const struct k1_karta_obrazu *k, int n)
{
    int j = -1;
    for (int i = 0; k != NULL && i < n; i++)
        if (j < 0 || ranga(&k[i]) > ranga(&k[j]) || (ranga(&k[i]) == ranga(&k[j]) && k[i].nr < k[j].nr))
            j = i;
    return j;
}

static int przed(const struct k1_wezel_dzwieku *a, const struct k1_wezel_dzwieku *b)
{
    return a->karta < b->karta || (a->karta == b->karta && a->urz < b->urz);
}

int k1_karta_dzwieku(const struct k1_wezel_dzwieku *w, int n, int czekano)
{
    int analog = -1, jaki = -1;
    for (int i = 0; w != NULL && i < n; i++) {
        if (w[i].urz == 0 && (analog < 0 || przed(&w[i], &w[analog])))
            analog = i;
        if (jaki < 0 || przed(&w[i], &w[jaki]))
            jaki = i;
    }
    return analog >= 0 ? analog : czekano ? jaki : -1;
}

static const struct {
    int rodzina, sila;
    const char *sterownik;
} K1_RODZINY[] = {
#define RODZINA(n, s, sila_) { K1_POSR_RODZINA_##n, sila_, s },
    K1_RODZINY_KART(RODZINA)
#undef RODZINA
};

int k1_rodzina_sterownika(const char *nazwa)
{
    for (unsigned i = 0; nazwa != NULL && i < sizeof K1_RODZINY / sizeof K1_RODZINY[0]; i++)
        if (strcmp(nazwa, K1_RODZINY[i].sterownik) == 0)
            return K1_RODZINY[i].rodzina;
    return 0;
}

static int sila(int rodzina)
{
    for (unsigned i = 0; i < sizeof K1_RODZINY / sizeof K1_RODZINY[0]; i++)
        if (K1_RODZINY[i].rodzina == rodzina)
            return K1_RODZINY[i].sila;
    return 0;
}

static int lepsza(const struct k1_wezel_grafiki *a, const struct k1_wezel_grafiki *b)
{
    if ((a->ekranu != 0) != (b->ekranu != 0))
        return a->ekranu != 0;
    if (sila(a->rodzina) != sila(b->rodzina))
        return sila(a->rodzina) > sila(b->rodzina);
    if (a->vram != b->vram)
        return a->vram > b->vram;
    return a->nr < b->nr;
}

int k1_karta_grafiki(const struct k1_wezel_grafiki *w, int n)
{
    int j = -1;
    for (int i = 0; w != NULL && i < n; i++)
        if (sila(w[i].rodzina) > 0 && (j < 0 || lepsza(&w[i], &w[j])))
            j = i;
    return j;
}
