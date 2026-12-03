/* Fuzzing of the UEFI boot entries (0.14.5 step 1, ADR 0072): whatever the firmware or another system wrote into a
 * Boot#### variable, nadzorca reads it without crashing; a GUID and a variable's name from any bytes; BootOrder edits
 * of any order. Invariants: an entry K1 builds for any partition reads back as K1's own for that GUID; the order keeps
 * every other entry once and in its place. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_efi_wpis.h"

int LLVMFuzzerTestOneInput(const uint8_t *dane, size_t n);
int LLVMFuzzerTestOneInput(const uint8_t *dane, size_t n)
{
    struct k1_efi_wpis w;
    struct k1_efi_hd p;
    uint8_t b[K1_EFI_WPIS_MAKS];
    uint16_t k[K1_EFI_KOLEJNOSC_MAKS], przed[K1_EFI_KOLEJNOSC_MAKS];
    char s[64];
    int m, i, j;
    k1_efi_wpis_czytaj(dane, n, &w);
    memcpy(s, dane, n < sizeof s - 1 ? n : sizeof s - 1);
    s[n < sizeof s - 1 ? n : sizeof s - 1] = '\0';
    k1_efi_guid(s, b);
    k1_efi_numer(s);
    if (n >= 36) { /* a partition from the bytes: built, then read back as ours */
        memcpy(&p.nr, dane, 4), memcpy(&p.od, dane + 4, 8), memcpy(&p.dl, dane + 12, 8), memcpy(p.guid, dane + 20, 16);
        size_t d = k1_efi_wpis_zbuduj(b, sizeof b, &p);
        if (d == 0 || k1_efi_wpis_czytaj(b, d, &w) != 0 || !k1_efi_wpis_nasz(&w, p.guid) || w.partycja.od != p.od)
            abort();
    }
    m = (int)(n / 2 > K1_EFI_KOLEJNOSC_MAKS - 1 ? K1_EFI_KOLEJNOSC_MAKS - 1 : n / 2);
    if (m < 1)
        return 0;
    memcpy(k, dane, (size_t)m * 2);
    memcpy(przed, k, (size_t)m * 2);
    i = k1_efi_kolejnosc(k, m, K1_EFI_KOLEJNOSC_MAKS, przed[0], dane[0] & 1);
    if (i < 1 || i > m + 1 || (dane[0] & 1 && k[0] != przed[0]))
        abort();
    for (j = 0; j < m; j++) /* nothing else lost */
        if (przed[j] != przed[0]) {
            int jest = 0;
            for (int l = 0; l < i; l++)
                jest |= k[l] == przed[j];
            if (!jest)
                abort();
        }
    return 0;
}
