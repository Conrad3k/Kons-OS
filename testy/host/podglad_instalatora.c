/* Host picture of the Instalator window with the map of the disks (0.14.8 step 1, D2 sketch B): the same ekrany.c,
 * uklad.c and mapa_dysku.c the window draws with, its frame from przybornik, the disks as nadzorca sends them — a disk
 * with Windows 11 (EFI, MSR, Windows with BitLocker, free room, recovery) and one with Linux.
 *   podglad_instalatora EKRAN CIEMNY > obraz.ppm   (EKRAN: lista, potwierdz; 0.14.8 step 2: gdzie, obok — K1 beside
 *   Windows on the first disk, ADR 0076; 0.16.0: partycja, partycja-potwierdz — K1 in a partition made for it, ADR 0081)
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
    stan = S_LISTA;
    if (argc > 1 && strcmp(argv[1], "potwierdz") == 0)
        stan = S_POTWIERDZ, strcpy(pole, "USUŃ"), pole_dl = strlen(pole);
    else if (argc > 1 && strcmp(argv[1], "gdzie") == 0)
        stan = S_GDZIE, opcja = 0;
    else if (argc > 1 && strcmp(argv[1], "obok") == 0)
        stan = S_OBOK, cel = CEL_OBOK;
    else if (argc > 1 && strcmp(argv[1], "usun") == 0) /* K1 beside Windows on the first disk, taken away */
        stan = S_POTWIERDZ, cel = CEL_USUN, strcpy(pole, "USUŃ"), pole_dl = strlen(pole);
    else if (argc > 1 && strcmp(argv[1], "partycja") == 0) /* 0.16.0 (ADR 0081): "Nowy K" made in Windows for K1 */
        stan = S_GDZIE, cel = CEL_W_PARTYCJI, opcja = 1;
    else if (argc > 1 && strcmp(argv[1], "partycja-potwierdz") == 0)
        stan = S_POTWIERDZ, cel = CEL_W_PARTYCJI, strcpy(pole, "USUŃ"), pole_dl = strlen(pole);
    if (cel == CEL_W_PARTYCJI) {
        static const struct czesc nowy_k[] = {
            { K1_CZ_EFI, 1, 100, 0, 1 },          { K1_CZ_MSR, 101, 16, 0, 2 },        { K1_CZ_WINDOWS, 117, 470007, 0, 3 },
            { K1_CZ_WINDOWS, 470124, 17408, 0, 5 }, { K1_CZ_WIN_ODZYSK, 487532, 750, 0, 4 },
        };
        struct opcja op[OPCJE];
        n_dyskow = 0;
        dysk(488281, K1_DYSK_NVME, 5, nowy_k);
        n_dyskow = 2;
        partycja = partycja_dla_k1(0);
        if (partycja != 3 || opcje(0, op) != 3 || op[0].dostepna || op[1].cel != CEL_W_PARTYCJI || op[1].czesc != 3) {
            fprintf(stderr, "podglad_instalatora: partycja przygotowana dla K1 nie została zaproponowana\n");
            return 1;
        }
        dyski[0].czesci[2].mib = 17000; /* Windows (the first NTFS) smaller than its data partition: neither offered */
        if (partycja_dla_k1(0) != -1) {
            fprintf(stderr, "podglad_instalatora: zaproponowano partycję z Windowsem\n");
            return 1;
        }
        dyski[0].czesci[2].mib = 470007;
    } else if (cel == CEL_USUN) {
        static const struct czesc k1[] = {
            { K1_CZ_EFI, 1, 100, 0, 1 },        { K1_CZ_MSR, 101, 16, 0, 2 },        { K1_CZ_WINDOWS, 117, 450000, K1_CZ_FL_BITLOCKER, 3 },
            { K1_CZ_K1_EFI, 450117, 3072, 0, 5 }, { K1_CZ_K1_DANE, 453189, 34343, 0, 6 }, { K1_CZ_WIN_ODZYSK, 487532, 750, 0, 4 },
        };
        int32_t od, mib;
        n_dyskow = 0;
        dysk(488281, K1_DYSK_NVME, 6, k1);
        dyski[0].k1 = 1;
        n_dyskow = 2;
        if (miejsce_dysku(0, &od, &mib) != MIEJSCE_K1 || od != 450117 || mib != 37415) {
            fprintf(stderr, "podglad_instalatora: miejsce K1 obok Windowsa źle policzone\n");
            return 1;
        }
    } else {
        int32_t od, mib;
        if (miejsce_dysku(0, &od, &mib) != MIEJSCE_WOLNE || od != 450117 || mib != 37415 || !bitlocker(0) ||
            miejsce_dysku(1, &od, &mib) != MIEJSCE_WOLNE || przelacznik_y() + 28 > przyciski_y()) {
            fprintf(stderr, "podglad_instalatora: miejsce obok Windowsa źle policzone\n");
            return 1;
        }
    }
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
