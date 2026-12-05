/* K1 — the UEFI boot entry "Kons K1" and BootOrder (0.14.8 step 1, ADR 0072). See k1_efi_wpis.h. */
#include "k1_efi_wpis.h"

#include <string.h>

#include "k1_bajty.h"

#define WEZEL_NAGLOWEK 4
#define HD_DL 42 /* MEDIA_DEVICE_PATH / HARDDRIVE: type 4, sub-type 1 */
#define TYP_MEDIA 4
#define POD_HD 1
#define POD_PLIK 4
#define TYP_KONIEC 0x7f
#define POD_KONIEC 0xff
#define HD_GPT 0x02  /* MBRType: a GUID partition table */
#define HD_PODPIS_GUID 0x02 /* SignatureType: the GUID of the partition */

static size_t utf16(uint8_t *b, const char *s) /* ASCII → UTF-16LE with its 0: bytes written */
{
    size_t i = 0;
    do {
        k1_z16(b + 2 * i, (uint16_t)(unsigned char)s[i]);
    } while (s[i++] != '\0');
    return 2 * i;
}

size_t k1_efi_wpis_zbuduj(uint8_t *b, size_t maks, const struct k1_efi_hd *p)
{
    size_t opis = 2 * (sizeof K1_EFI_OPIS), plik = WEZEL_NAGLOWEK + 2 * (sizeof K1_EFI_PLIK);
    size_t sciezka = HD_DL + plik + WEZEL_NAGLOWEK, n = 6 + opis + sciezka;
    uint8_t *w;
    if (maks < n)
        return 0;
    memset(b, 0, n);
    k1_z32(b, K1_EFI_AKTYWNY);
    k1_z16(b + 4, (uint16_t)sciezka);
    w = b + 6 + utf16(b + 6, K1_EFI_OPIS);
    w[0] = TYP_MEDIA, w[1] = POD_HD;
    k1_z16(w + 2, HD_DL);
    k1_z32(w + 4, p->nr);
    k1_z64(w + 8, p->od);
    k1_z64(w + 16, p->dl);
    memcpy(w + 24, p->guid, 16);
    w[40] = HD_GPT, w[41] = HD_PODPIS_GUID;
    w += HD_DL;
    w[0] = TYP_MEDIA, w[1] = POD_PLIK;
    k1_z16(w + 2, (uint16_t)plik);
    w += WEZEL_NAGLOWEK + utf16(w + WEZEL_NAGLOWEK, K1_EFI_PLIK);
    w[0] = TYP_KONIEC, w[1] = POD_KONIEC;
    k1_z16(w + 2, WEZEL_NAGLOWEK);
    return n;
}

/* The description: UTF-16 up to its 0 within n bytes; its bytes with the 0, or 0 without one. */
static size_t opis(const uint8_t *b, size_t n, char *out, size_t maks)
{
    size_t i, o = 0;
    for (i = 0; i + 1 < n; i += 2) {
        uint16_t z = k1_c16(b + i);
        if (z == 0) {
            out[o] = '\0';
            return i + 2;
        }
        if (o + 1 < maks)
            out[o++] = z >= 0x20 && z < 0x7f ? (char)z : '?';
    }
    out[0] = '\0';
    return 0;
}

int k1_efi_wpis_czytaj(const uint8_t *b, size_t n, struct k1_efi_wpis *w)
{
    size_t d, sciezka, p = 0;
    const uint8_t *s;
    memset(w, 0, sizeof *w);
    if (n < 8 || n > K1_EFI_WPIS_MAKS)
        return -1;
    w->atrybuty = k1_c32(b);
    sciezka = k1_c16(b + 4);
    if ((d = opis(b + 6, n - 6, w->opis, sizeof w->opis)) == 0 || sciezka > n - 6 - d)
        return -1;
    s = b + 6 + d;
    for (;;) { /* every node inside the path, the last one End Entire */
        size_t dl;
        if (sciezka - p < WEZEL_NAGLOWEK || (dl = k1_c16(s + p + 2)) < WEZEL_NAGLOWEK || dl > sciezka - p)
            return -1;
        /* the first GPT HD node wherever it is: firmware often writes the full hardware path before it
         * (PciRoot/Pci/NVMe/HD/File — audit 0.16.0, N2), K1 itself writes the short one (HD/File) */
        if (!w->hd && s[p] == TYP_MEDIA && s[p + 1] == POD_HD && dl == HD_DL && s[p + 40] == HD_GPT &&
            s[p + 41] == HD_PODPIS_GUID) {
            w->hd = 1;
            w->partycja.nr = k1_c32(s + p + 4);
            w->partycja.od = k1_c64(s + p + 8);
            w->partycja.dl = k1_c64(s + p + 16);
            memcpy(w->partycja.guid, s + p + 24, 16);
        }
        if ((s[p] == TYP_KONIEC || s[p] == 0xff) && s[p + 1] == POD_KONIEC)
            return 0;
        p += dl;
    }
}

int k1_efi_wpis_nasz(const struct k1_efi_wpis *w, const uint8_t guid[16])
{
    return strcmp(w->opis, K1_EFI_OPIS) == 0 && w->hd && memcmp(w->partycja.guid, guid, 16) == 0;
}

static int hex(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

int k1_efi_guid(const char *s, uint8_t g[16])
{
    /* the text's byte i → the disk's byte: the first three fields are little-endian */
    static const uint8_t gdzie[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 };
    int i = 0, j;
    for (j = 0; j < 36; j++) {
        if (j == 8 || j == 13 || j == 18 || j == 23) {
            if (s[j] != '-')
                return -1;
            continue;
        }
        if (hex(s[j]) < 0 || hex(s[j + 1]) < 0)
            return -1;
        g[gdzie[i++]] = (uint8_t)(hex(s[j]) << 4 | hex(s[j + 1]));
        j++;
    }
    return s[36] == '\0' ? 0 : -1;
}

int k1_efi_numer(const char *plik)
{
    static const char guid[] = "-8be4df61-93ca-11d2-aa0d-00e098032b8c";
    int i, nr = 0;
    if (strncmp(plik, "Boot", 4) != 0)
        return -1;
    for (i = 4; i < 8; i++) {
        int h = hex(plik[i]);
        if (h < 0 || (plik[i] >= 'a' && plik[i] <= 'f')) /* UEFI names it with upper-case digits */
            return -1;
        nr = nr << 4 | h;
    }
    return strcmp(plik + 8, guid) == 0 ? nr : -1;
}

int k1_efi_kolejnosc(uint16_t *k, int n, int maks, uint16_t nr, int na_poczatek)
{
    int i, j = 0, byl = 0;
    if (n < 0 || n > maks)
        return -1;
    if (!na_poczatek) {
        for (i = 0; i < n; i++)
            if (k[i] == nr)
                return n;
        if (n >= maks)
            return -1;
        k[n] = nr;
        return n + 1;
    }
    for (i = 0; i < n; i++) { /* out with every copy of nr, then nr first */
        if (k[i] == nr)
            byl = 1;
        else
            k[j++] = k[i];
    }
    if (!byl && j >= maks)
        return -1;
    memmove(k + 1, k, (size_t)j * sizeof *k);
    k[0] = nr;
    return j + 1;
}

int k1_efi_kolejnosc_bez(uint16_t *k, int n, uint16_t nr)
{
    int i, j = 0;
    if (n < 0)
        return -1;
    for (i = 0; i < n; i++)
        if (k[i] != nr)
            k[j++] = k[i];
    return j;
}
