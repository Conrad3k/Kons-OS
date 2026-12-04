/* K1 — which card (k1_karty.h). */
#include "k1_karty.h"

#include <string.h>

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
