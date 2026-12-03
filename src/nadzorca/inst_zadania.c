/* K1 nadzorca — the jobs of the writing program that no window's disk list starts (0.14.8 step 1: out of instalacja.c,
 * which keeps the windows, the disk list and inst_uruchom): updates through the network (aktualizacja.c), the Sklep's
 * catalog (sklep_katalog.c), the report onto a USB stick (raport.c, ratunek.c). Part of nadzorca (see main.c). */
#include "nadzorca.h"

/* 0.10.5 step 2b (ADR 0046): the writing program in mode `tryb` (K1_INST_SIEC_*) for aktualizacja.c — fd 4 `zrodlo`,
 * fd 5 the K1-EFI of the disk K1 runs from (a stick's: read only, STAN only), fd 6 `ogl` (-1: /dev/null for both);
 * `c` — INST_ZADANIE c: K1_INST_SIEC_TEST, with ZAINSTALUJ also K1_INST_SIEC_TERAZ (0.14.6). */
int inst_siec(int tryb, int zrodlo, int ogl, int c)
{
    char efi[32];
    int fds[3], pendrive, r;
    if (instalator()->pid > 0)
        return K1_INST_BLAD_TRWA;
    if (inst_efi_k1(efi, sizeof efi, &pendrive) != 0 || (pendrive && tryb != K1_INST_SIEC_STAN))
        return K1_INST_BLAD_MIEJSCE;
    fds[0] = zrodlo >= 0 ? zrodlo : zero;
    fds[1] = otworz_urzadzenie(efi, pendrive ? O_RDONLY : O_RDWR | O_EXCL);
    fds[2] = ogl >= 0 ? ogl : zero;
    if (fds[1] < 0) {
        k1_log(TAG, "aktualizacja: %s niedostępny: %s", efi, strerror(errno));
        return K1_INST_BLAD_ZAJETY;
    }
    r = inst_uruchom(fds, 3, tryb, ZADANIE_SIEC, 512, c);
    close(fds[1]);
    return r;
}

/* 0.14.0 step 2a (ADR 0066 pkt 5): the writing program in mode SKLEP for sklep_katalog.c — fd 4 `zrodlo` (the catalog from
 * the download zone), fd 5 /dev/null (no disk), fd 6 `wynik` (an empty memfd: the time and the catalog checked). */
int inst_sklep(int zrodlo, int wynik, int test)
{
    int fds[3] = { zrodlo, zero, wynik };
    return inst_uruchom(fds, 3, K1_INST_SIEC_SKLEP, ZADANIE_SKLEP, 512, test);
}

/* 0.13.0 step 3 (ADR 0058): the writing program with the report (nadzorca raport.c) — fd 4 the report (`fd_raport`, `dl`
 * bytes), fd 5 the first USB stick that is not K1's, whole and exclusively (instalator raport.c writes one file in its
 * FAT). The result to `okno` (step 4: Ustawienia → Informacje), okno < 0: to the rescue mode.
 * 0, K1_INST_BLAD_ZRODLO (no stick), K1_INST_BLAD_ZAJETY, K1_INST_BLAD_TRWA, K1_INST_BLAD_ARG. */
int inst_raport(int fd_raport, uint32_t dl, int okno)
{
    char dysk[32];
    int fds[2], r;
    if (instalator()->pid > 0)
        return K1_INST_BLAD_TRWA;
    if (!k1_pendrive_znajdz(SYS, dysk))
        return K1_INST_BLAD_ZRODLO;
    fds[0] = fd_raport;
    fds[1] = otworz_urzadzenie(dysk, O_RDWR | O_EXCL);
    if (fds[1] < 0) {
        k1_log(TAG, "raport: pendrive %s niedostępny: %s", dysk, strerror(errno));
        return K1_INST_BLAD_ZAJETY;
    }
    r = inst_uruchom(fds, 2, K1_INST_RAPORT, okno >= 0 ? okno : ZADANIE_RAPORT, 512, (int32_t)dl);
    close(fds[1]);
    if (r == 0)
        k1_log(TAG, "raport: zapis na pendrive %s (pid %d)", dysk, (int)instalator()->pid);
    return r;
}
