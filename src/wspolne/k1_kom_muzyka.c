/* K1 — checking the messages of music (0.17.5, ADR 0084): Muzyka ↔ nadzorca (a music decoder), Muzyka ↔ the music
 * decoder. One of the groups of k1_komunikat_sprawdz (k1_kom_wew.h). */
#include "k1_kom_wew.h"

/* OPIS reads the first piece skarbiec gives: one DOK_CZYTAJ, never more */
_Static_assert(K1_MUZ_OPIS_BAJTY == K1_DOK_KAWALEK, "OPIS: one piece");

static int typ_muzyki(int32_t t)
{
    return t >= 1 && t <= K1_TYPY_MAKS && k1_typ_rodzina(t) == K1_RODZINA_MUZYKA;
}

int k1_kom_sprawdz_muzyka(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_MUZYKA_DEKODER:
        return kier == K1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case K1_KOM_MUZYKA_KANAL:
        return kier == K1_KIER_OD_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case K1_KOM_DEKM_UTWOR:
        return kier == K1_KIER_DO_DEKODERA_MUZYKI && w(k->b, 1, K1_MUZ_TRYB_MAKS) &&
               w(k->a, 1, (int32_t)(k->b == K1_MUZ_TRYB_OPIS ? K1_MUZ_OPIS_BAJTY : K1_MUZ_MAKS_BAJTY)) &&
               typ_muzyki(k->c) && w(k->d, k->a, (int32_t)K1_MUZ_MAKS_BAJTY) &&
               (k->b == K1_MUZ_TRYB_OPIS || k->d == k->a) && zera(k, 4);
    case K1_KOM_DEKM_KAWALEK:
        return kier == K1_KIER_DO_DEKODERA_MUZYKI && w(k->a, 0, (int32_t)(K1_MUZ_MAKS_BAJTY / K1_DOK_KAWALEK) - 1) &&
               w(k->b, 1, (int32_t)K1_DOK_KAWALEK) && zera(k, 2);
    case K1_KOM_DEKM_OPIS:
        return kier == K1_KIER_OD_DEKODERA_MUZYKI && k->a == K1_MUZ_OPIS_REKORD && zera(k, 1);
    case K1_KOM_DEKM_PROBKI:
        return kier == K1_KIER_OD_DEKODERA_MUZYKI && w(k->a, 1, (int32_t)K1_MUZ_CZESC_RAMEK) &&
               w(k->b, 0, (int32_t)K1_MUZ_CZESCI_MAKS - 1) && w(k->c, 0, 1) && zera(k, 3);
    case K1_KOM_DEKM_BLAD:
        return kier == K1_KIER_OD_DEKODERA_MUZYKI && w(k->a, K1_MUZ_BLAD_MIN, K1_MUZ_BLAD_FORMAT) && zera(k, 1);
    default:
        return 0;
    }
}
