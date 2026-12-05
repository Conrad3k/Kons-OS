/* K1 instalator — K1's entries in someone else's GPT. See gpt_obok.h. */
#include "gpt_obok.h"

#include <string.h>

#include "k1_bajty.h"
#include "k1_mapa.h"
#include "k1_okno_zapisu.h"

static uint8_t druga_kopia[K1_GPT_WPISY_MAKS_BAJTY];

static int czytaj(const struct k1_gpt_we *we, uint64_t bajt, void *buf, uint32_t n)
{
    return we->czytaj(we->ctx, bajt, buf, n);
}

int k1_gpt_tablica_czytaj(const struct k1_gpt_we *we, uint32_t sektor, uint64_t sektory, struct k1_gpt_tablica *t)
{
    struct k1_gpt_nagl *g = &t->g, *z = &t->z;
    memset(t, 0, sizeof *t);
    t->sektor = sektor;
    t->sektory = sektory;
    if ((sektor != 512 && sektor != 4096) || sektory < 3)
        return 1;
    if (czytaj(we, sektor, t->glowny, sektor) != 0)
        return -1;
    if (!k1_gpt_nagl_sprawdz(t->glowny, sektor, sektory, 1, g) || g->drugi <= 1 || g->drugi >= sektory)
        return 1;
    if (czytaj(we, g->drugi * sektor, t->zapasowy, sektor) != 0)
        return -1;
    if (!k1_gpt_nagl_sprawdz(t->zapasowy, sektor, sektory, g->drugi, z))
        return 1;
    /* the two copies say the same about the table */
    if (z->drugi != 1 || z->pierwszy != g->pierwszy || z->ostatni != g->ostatni || z->n != g->n || z->rozmiar != g->rozmiar ||
        z->crc_wpisow != g->crc_wpisow || z->rozmiar_nagl != g->rozmiar_nagl ||
        memcmp(t->glowny + 56, t->zapasowy + 56, 16) != 0)
        return 1;
    t->wpisy_dl = g->n * g->rozmiar;
    if (czytaj(we, g->wpisy_lba * sektor, t->wpisy, t->wpisy_dl) != 0 ||
        czytaj(we, z->wpisy_lba * sektor, druga_kopia, t->wpisy_dl) != 0)
        return -1;
    if (k1_crc32(t->wpisy, t->wpisy_dl) != g->crc_wpisow || memcmp(t->wpisy, druga_kopia, t->wpisy_dl) != 0)
        return 1;
    return 0;
}

int k1_gpt_obok_uklad(uint32_t sektor, uint64_t sektory, uint64_t od, uint64_t koniec, struct k1_gpt_uklad *u)
{
    uint64_t mib;
    memset(u, 0, sizeof *u);
    if (sektor != 512 && sektor != 4096)
        return -1;
    mib = K1_GPT_MIB / sektor;
    od = (od + mib - 1) / mib * mib;
    koniec = koniec / mib * mib;
    if (koniec > sektory || koniec <= od || koniec - od < (uint64_t)K1_OKNO_MIN_MIB * mib)
        return -1;
    u->sektor = sektor;
    u->sektory = sektory;
    u->wpisy_sektory = K1_GPT_WPISY_BAJTY / sektor;
    u->efi_od = od;
    u->efi_do = od + (uint64_t)K1_GPT_EFI_MIB * mib - 1;
    u->dane_od = u->efi_do + 1;
    u->dane_do = koniec - 1;
    return 0;
}

static uint8_t *wpis(struct k1_gpt_tablica *t, uint32_t i)
{
    return t->wpisy + (size_t)i * t->g.rozmiar;
}

static int pusty(const uint8_t *w)
{
    static const uint8_t zero[16];
    return memcmp(w, zero, 16) == 0;
}

int k1_gpt_wpisy_k1(const struct k1_gpt_tablica *t, uint32_t usun[2])
{
    uint32_t i;
    usun[0] = usun[1] = 0;
    for (i = 0; i < t->g.n; i++) {
        int r = k1_gpt_wpis_k1(t->wpisy + (size_t)i * t->g.rozmiar);
        if (r == 0)
            continue;
        if (usun[r - 1] != 0)
            return -1;
        usun[r - 1] = i + 1;
    }
    return usun[0] != 0 && usun[1] != 0 ? 0 : -1;
}

int k1_gpt_usun_obcy(struct k1_gpt_tablica *t, uint32_t nr, uint64_t od, uint64_t do_)
{
    uint8_t *w;
    if (nr == 0 || nr > t->g.n || t->wpisy_dl != t->g.n * t->g.rozmiar)
        return -1;
    w = wpis(t, nr - 1);
    if (pusty(w) || k1_gpt_wpis_k1(w) != 0 || k1_mapa_rodzaj_guid(w) != K1_CZ_WINDOWS || k1_c64(w + 32) != od ||
        k1_c64(w + 40) != do_)
        return -1;
    memset(w, 0, t->g.rozmiar);
    return 0;
}

/* Whether [od, do_] is free: inside the usable range and over no used entry. */
static int wolne(const struct k1_gpt_tablica *t, uint64_t od, uint64_t do_)
{
    uint32_t i;
    if (od > do_ || od < t->g.pierwszy || do_ > t->g.ostatni)
        return 0;
    for (i = 0; i < t->g.n; i++) {
        const uint8_t *w = t->wpisy + (size_t)i * t->g.rozmiar;
        if (!pusty(w) && !(do_ < k1_c64(w + 32) || od > k1_c64(w + 40)))
            return 0;
    }
    return 1;
}

/* Both headers: the entries' CRC, then the header's own (over its size). */
static void crc(struct k1_gpt_tablica *t)
{
    uint8_t *n[2] = { t->glowny, t->zapasowy };
    uint32_t c = k1_crc32(t->wpisy, t->wpisy_dl);
    for (int i = 0; i < 2; i++) {
        k1_z32(n[i] + 88, c);
        k1_z32(n[i] + 16, 0);
        k1_z32(n[i] + 16, k1_crc32(n[i], t->g.rozmiar_nagl));
    }
    t->g.crc_wpisow = t->z.crc_wpisow = c;
}

int k1_gpt_zmien(struct k1_gpt_tablica *t, const uint32_t usun[2], const struct k1_gpt_uklad *nowe, const uint8_t losowe[32])
{
    uint32_t i, wolny[2] = { 0, 0 }, n = 0;
    int r;
    if (t->wpisy_dl == 0 || t->wpisy_dl != t->g.n * t->g.rozmiar)
        return -1;
    for (r = 0; r < 2; r++) /* only K1's own entries go, and only the kind named */
        if (usun[r] != 0 && (usun[r] > t->g.n || k1_gpt_wpis_k1(wpis(t, usun[r] - 1)) != r + 1))
            return -1;
    if (nowe != NULL) {
        if (nowe->sektor != t->sektor || nowe->efi_do + 1 != nowe->dane_od)
            return -1;
        for (i = 0; i < t->g.n && n < 2; i++) /* the entries taken away count as empty */
            if (pusty(wpis(t, i)) || i + 1 == usun[0] || i + 1 == usun[1])
                wolny[n++] = i;
        if (n < 2)
            return -1;
    }
    /* the checks of the new partitions see the table without the entries taken away: work on them first, undo on -1 */
    {
        static uint8_t stare[2][1024];
        for (r = 0; r < 2; r++)
            if (usun[r] != 0) {
                memcpy(stare[r], wpis(t, usun[r] - 1), t->g.rozmiar);
                memset(wpis(t, usun[r] - 1), 0, t->g.rozmiar);
            }
        if (nowe != NULL && (!wolne(t, nowe->efi_od, nowe->efi_do) || !wolne(t, nowe->dane_od, nowe->dane_do))) {
            for (r = 0; r < 2; r++)
                if (usun[r] != 0)
                    memcpy(wpis(t, usun[r] - 1), stare[r], t->g.rozmiar);
            return -1;
        }
    }
    if (nowe != NULL) {
        memset(wpis(t, wolny[0]), 0, t->g.rozmiar);
        memset(wpis(t, wolny[1]), 0, t->g.rozmiar);
        k1_gpt_wpis(wpis(t, wolny[0]), 0, losowe, nowe->efi_od, nowe->efi_do);
        k1_gpt_wpis(wpis(t, wolny[1]), 1, losowe + 16, nowe->dane_od, nowe->dane_do);
    }
    crc(t);
    return 0;
}
