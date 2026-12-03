/* Host picture of the Instalator window with the map of the disks (0.14.5 step 1, D2 sketch B): the same ekrany.c,
 * uklad.c and mapa_dysku.c the window draws with, its frame from przybornik, the disks as nadzorca sends them — a disk
 * with Windows 11 (EFI, MSR, Windows with BitLocker, free room, recovery) and one with Linux.
 *   podglad_instalatora EKRAN CIEMNY > obraz.ppm   (EKRAN: lista, potwierdz)
 * scripts/test-wzorce.sh compares it with testy/wzorce/instalator-<ekran>-<motyw>.png. Checked on the way (ASan/UBSan):
 * the cards follow one another and both have room for the map. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_opis_klient.h"
#include "instalacja.h"

void k1_el(enum k1_el_rodzaj rodzaj, const char *nazwa, int32_t x, int32_t y, int32_t w, int32_t h, unsigned stan_)
{
    (void)rodzaj, (void)nazwa, (void)x, (void)y, (void)w, (void)h, (void)stan_;
}

static void dysk(int32_t mib, int32_t rodzaj, int n, const struct czesc *c)
{
    struct dysk *d = &dyski[n_dyskow++];
    memset(d, 0, sizeof *d);
    d->mib = mib;
    d->rodzaj = rodzaj;
    d->sektor = 512;
    d->mapa = K1_MAPA_GPT;
    d->n_czesci = d->n_oczekiwane = n;
    memcpy(d->czesci, c, (size_t)n * sizeof *c);
}

int main(int argc, char **argv)
{
    static const struct czesc windows[] = {
        { K1_CZ_EFI, 1, 100, 0, 1 },          { K1_CZ_MSR, 101, 16, 0, 2 },     { K1_CZ_WINDOWS, 117, 450000, K1_CZ_FL_BITLOCKER, 3 },
        { K1_CZ_WOLNE, 450117, 37415, 0, 0 }, { K1_CZ_WIN_ODZYSK, 487532, 750, 0, 4 },
    };
    static const struct czesc linux_[] = { { K1_CZ_EFI, 1, 512, 0, 1 }, { K1_CZ_LINUX, 513, 953160, 0, 2 } };
    static const char *const tytul = "Instalator";
    const struct k1_motyw *m = k1_motyw(argc > 2 && atoi(argv[2]) != 0);
    uint32_t *px;
    struct k1_obraz o;
    apl.szer = 640;
    apl.wys = 520;
    dysk(488281, K1_DYSK_NVME, 5, windows);
    dysk(953674, K1_DYSK_SATA, 2, linux_);
    zrodlo = 1;
    wybrany = 0;
    stan = argc > 1 && strcmp(argv[1], "potwierdz") == 0 ? S_POTWIERDZ : S_LISTA;
    if (stan == S_POTWIERDZ)
        strcpy(pole, "USUŃ"), pole_dl = strlen(pole);
    if (dysk_y(1) != dysk_y(0) + dysk_h(0) + 8 || dysk_h(0) <= DYSK_H || dysk_h(1) <= DYSK_H) {
        fprintf(stderr, "podglad_instalatora: karty dysków nie mają miejsca na mapę\n");
        return 1;
    }
    px = calloc((size_t)apl.szer * (size_t)apl.wys, sizeof *px);
    if (px == NULL)
        return 1;
    o = (struct k1_obraz){ px, (uint32_t)apl.szer, (uint32_t)apl.wys, (uint32_t)apl.szer };
    k1_ramka_okna(&o, m, tytul, 1, 0);
    rysuj(&o, m);
    printf("P6\n%d %d\n255\n", (int)apl.szer, (int)apl.wys);
    for (size_t i = 0; i < (size_t)apl.szer * (size_t)apl.wys; i++) {
        unsigned char rgb[3] = { (unsigned char)(px[i] >> 16), (unsigned char)(px[i] >> 8), (unsigned char)px[i] };
        fwrite(rgb, 1, 3, stdout);
    }
    free(px);
    return 0;
}
