/* Host test of the UEFI boot entry "Kons K1" (0.14.8 step 1, ADR 0072; src/wspolne/k1_efi_wpis.c).
 *   test_efi_wpis KATALOG — also writes the variables there as efivarfs files (4 bytes of attributes + data): Boot0003
 *                           (K1's entry), Boot0000 (a stranger's: Windows Boot Manager), BootOrder 0003,0000. The
 *                           Makefile then reads them with efibootmgr (EFIVARFS_PATH): another program's reading of
 *                           what K1 writes — the device path HD(1,GPT,…)/File(\EFI\BOOT\BOOTX64.EFI).
 * Expected bytes are written out from the UEFI specification (load option, HD node 42 bytes, File node, End), not from
 * the code. NEGATIVE: every shortened entry, a node longer than its path, no End, no description's 0, a GUID in another
 * form, names of other variables, a full BootOrder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_efi_wpis.h"
#include "k1_test_host.h"

#define GLOBALNA "8be4df61-93ca-11d2-aa0d-00e098032b8c"
#define PARTUUID "0f2b6c1e-9d3a-4b7f-8c21-5e6d7a8b9c0d"

/* the same GUID as the bytes of a GPT entry (the first three fields little-endian) */
static const uint8_t GUID[16] = { 0x1e, 0x6c, 0x2b, 0x0f, 0x3a, 0x9d, 0x7f, 0x4b,
                                  0x8c, 0x21, 0x5e, 0x6d, 0x7a, 0x8b, 0x9c, 0x0d };

static void zapisz(const char *katalog, const char *nazwa, const uint8_t *b, size_t n)
{
    char p[512];
    static const uint8_t atr[4] = { 7, 0, 0, 0 };
    FILE *f;
    snprintf(p, sizeof p, "%s/%s-" GLOBALNA, katalog, nazwa);
    f = fopen(p, "wb");
    EXPECT(f != NULL);
    if (f == NULL)
        return;
    fwrite(atr, 1, 4, f);
    fwrite(b, 1, n, f);
    fclose(f);
}

/* A stranger's entry as Windows writes it: "Windows Boot Manager", HD + File \EFI\Microsoft\Boot\bootmgfw.efi + data. */
static size_t obcy(uint8_t *b)
{
    static const char opis[] = "Windows Boot Manager", plik[] = "\\EFI\\Microsoft\\Boot\\bootmgfw.efi";
    size_t n = 6, i, sc;
    uint8_t *s;
    k1_z32(b, 1);
    for (i = 0; i < sizeof opis; i++, n += 2)
        k1_z16(b + n, (uint16_t)opis[i]);
    s = b + n;
    memset(s, 0, 42);
    s[0] = 4, s[1] = 1, k1_z16(s + 2, 42), k1_z32(s + 4, 1), k1_z64(s + 8, 2048), k1_z64(s + 16, 204800);
    memset(s + 24, 0xab, 16), s[40] = 2, s[41] = 2;
    s[42] = 4, s[43] = 4, k1_z16(s + 44, (uint16_t)(4 + 2 * sizeof plik));
    for (i = 0; i < sizeof plik; i++)
        k1_z16(s + 46 + 2 * i, (uint16_t)plik[i]);
    sc = 42 + 4 + 2 * sizeof plik;
    s[sc] = 0x7f, s[sc + 1] = 0xff, k1_z16(s + sc + 2, 4);
    sc += 4;
    k1_z16(b + 4, (uint16_t)sc);
    memcpy(s + sc, "WINDOWS", 8); /* optional data after the path (Windows puts a BCD object there) */
    return n + sc + 8;
}

static void budowa(const char *katalog)
{
    struct k1_efi_hd p = { 1, 2048, 6291456, { 0 } };
    struct k1_efi_wpis w;
    uint8_t b[K1_EFI_WPIS_MAKS], s[K1_EFI_WPIS_MAKS];
    size_t n, i;
    memcpy(p.guid, GUID, 16);
    n = k1_efi_wpis_zbuduj(b, sizeof b, &p);
    /* 4 attributes + 2 path length + "Kons K1\0" 16 + HD 42 + File 4+2*22 + End 4 */
    EXPECT(n == 6 + 16 + 42 + 48 + 4);
    EXPECT(k1_c32(b) == 1 && k1_c16(b + 4) == 42 + 48 + 4);
    EXPECT(memcmp(b + 6, "K\0o\0n\0s\0 \0K\0" "1\0\0\0", 16) == 0);
    EXPECT(b[22] == 4 && b[23] == 1 && k1_c16(b + 24) == 42 && k1_c32(b + 26) == 1 && k1_c64(b + 30) == 2048 &&
           k1_c64(b + 38) == 6291456 && memcmp(b + 46, GUID, 16) == 0 && b[62] == 2 && b[63] == 2);
    EXPECT(b[64] == 4 && b[65] == 4 && k1_c16(b + 66) == 48 && memcmp(b + 68, "\\\0E\0F\0I\0\\\0B\0", 12) == 0 &&
           k1_c16(b + 68 + 42) == 0);
    EXPECT(b[112] == 0x7f && b[113] == 0xff && k1_c16(b + 114) == 4);
    EXPECT(k1_efi_wpis_zbuduj(b, n - 1, &p) == 0);
    /* read back */
    EXPECT(k1_efi_wpis_czytaj(b, n, &w) == 0 && w.atrybuty == 1 && strcmp(w.opis, K1_EFI_OPIS) == 0 && w.hd &&
           w.partycja.nr == 1 && w.partycja.od == 2048 && w.partycja.dl == 6291456 && k1_efi_wpis_nasz(&w, GUID));
    memcpy(s, GUID, 16), s[15] ^= 1;
    EXPECT(!k1_efi_wpis_nasz(&w, s));
    zapisz(katalog, "Boot0003", b, n);
    /* NEGATIVE: every shortened entry is refused (no End, path past the end, description without its 0) */
    for (i = 0; i < n; i++)
        EXPECT(k1_efi_wpis_czytaj(b, i, &w) != 0);
    memcpy(s, b, n), k1_z16(s + 4, (uint16_t)(k1_c16(s + 4) + 2));
    EXPECT(k1_efi_wpis_czytaj(s, n, &w) != 0); /* the path longer than the entry */
    memcpy(s, b, n), k1_z16(s + 66, 200);
    EXPECT(k1_efi_wpis_czytaj(s, n, &w) != 0); /* a node past its path */
    memcpy(s, b, n), k1_z16(s + 66, 2);
    EXPECT(k1_efi_wpis_czytaj(s, n, &w) != 0); /* a node shorter than its header */
    memcpy(s, b, n), s[112] = 0x7e;
    EXPECT(k1_efi_wpis_czytaj(s, n, &w) != 0); /* no End */
    memcpy(s, b, n), s[22] = 3;                /* not an HD node first: read, not ours */
    EXPECT(k1_efi_wpis_czytaj(s, n, &w) == 0 && !w.hd && !k1_efi_wpis_nasz(&w, GUID));
    memcpy(s, b, n), s[6] = 'k';               /* "kons K1" — another description, not ours */
    EXPECT(k1_efi_wpis_czytaj(s, n, &w) == 0 && !k1_efi_wpis_nasz(&w, GUID));
    { /* audit 0.16.0 (N2): the full path firmware writes — PciRoot(0)/Pci(1d,0)/HD/File — is still K1's entry */
        static const uint8_t pci[18] = { 2, 1, 12, 0, 0xd0, 0x41, 0x03, 0x0a, 0, 0, 0, 0, 1, 1, 6, 0, 0, 0x1d };
        memcpy(s, b, 22);
        memcpy(s + 22, pci, sizeof pci);
        memcpy(s + 22 + sizeof pci, b + 22, n - 22);
        k1_z16(s + 4, (uint16_t)(k1_c16(b + 4) + sizeof pci));
        EXPECT(k1_efi_wpis_czytaj(s, n + sizeof pci, &w) == 0 && w.hd && w.partycja.od == 2048 &&
               w.partycja.dl == 6291456 && k1_efi_wpis_nasz(&w, GUID));
    }
    /* a stranger's entry with optional data: read, not ours */
    n = obcy(b);
    EXPECT(k1_efi_wpis_czytaj(b, n, &w) == 0 && strcmp(w.opis, "Windows Boot Manager") == 0 && w.hd &&
           w.partycja.od == 2048 && !k1_efi_wpis_nasz(&w, GUID));
    zapisz(katalog, "Boot0000", b, n);
}

static void guid_i_nazwy(void)
{
    uint8_t g[16];
    EXPECT(k1_efi_guid(PARTUUID, g) == 0 && memcmp(g, GUID, 16) == 0);
    EXPECT(k1_efi_guid("0F2B6C1E-9D3A-4B7F-8C21-5E6D7A8B9C0D", g) == 0 && memcmp(g, GUID, 16) == 0);
    EXPECT(k1_efi_guid("0f2b6c1e-9d3a-4b7f-8c21-5e6d7a8b9c0", g) != 0);   /* short */
    EXPECT(k1_efi_guid("0f2b6c1e-9d3a-4b7f-8c21-5e6d7a8b9c0d0", g) != 0); /* long */
    EXPECT(k1_efi_guid("0f2b6c1e9d3a-4b7f-8c21-5e6d7a8b9c0d0", g) != 0);  /* a dash missing */
    EXPECT(k1_efi_guid("0f2b6c1e-9d3a-4b7f-8c21-5e6d7a8b9c0g", g) != 0);  /* not hex */
    EXPECT(k1_efi_numer("Boot0003-" GLOBALNA) == 3);
    EXPECT(k1_efi_numer("BootFFFF-" GLOBALNA) == 0xffff);
    EXPECT(k1_efi_numer("Boot00A1-" GLOBALNA) == 0xa1);
    EXPECT(k1_efi_numer("Boot00a1-" GLOBALNA) == -1); /* UEFI: upper-case digits */
    EXPECT(k1_efi_numer("BootOrder-" GLOBALNA) == -1);
    EXPECT(k1_efi_numer("BootCurrent-" GLOBALNA) == -1);
    EXPECT(k1_efi_numer("Boot0003-605dab50-e046-4300-abb6-3dd810dd8b23") == -1); /* another vendor's */
    EXPECT(k1_efi_numer("Boot0003") == -1);
    EXPECT(k1_efi_numer("Boot00031-" GLOBALNA) == -1);
}

static int rowne(const uint16_t *k, int n, const uint16_t *oczekiwane, int m)
{
    return n == m && memcmp(k, oczekiwane, (size_t)n * sizeof *k) == 0;
}

static void kolejnosc(const char *katalog)
{
    uint16_t k[8] = { 0, 1, 2 }, pelna[3] = { 7, 8, 9 };
    uint8_t b[16];
    int n;
    /* after an install: first, once */
    n = k1_efi_kolejnosc(k, 3, 8, 3, 1);
    EXPECT(rowne(k, n, (const uint16_t[]){ 3, 0, 1, 2 }, 4));
    n = k1_efi_kolejnosc(k, n, 8, 1, 1);
    EXPECT(rowne(k, n, (const uint16_t[]){ 1, 3, 0, 2 }, 4));
    k[4] = 1, n = k1_efi_kolejnosc(k, 5, 8, 1, 1); /* a copy further on goes */
    EXPECT(rowne(k, n, (const uint16_t[]){ 1, 3, 0, 2 }, 4));
    /* at a start: the owner's order stays; missing — at the end */
    n = k1_efi_kolejnosc(k, n, 8, 0, 0);
    EXPECT(rowne(k, n, (const uint16_t[]){ 1, 3, 0, 2 }, 4));
    n = k1_efi_kolejnosc(k, n, 8, 5, 0);
    EXPECT(rowne(k, n, (const uint16_t[]){ 1, 3, 0, 2, 5 }, 5));
    EXPECT(k1_efi_kolejnosc(k, 0, 8, 4, 0) == 1 && k[0] == 4);
    EXPECT(k1_efi_kolejnosc(k, 0, 8, 4, 1) == 1 && k[0] == 4);
    /* NEGATIVE: no room; a wrong count */
    EXPECT(k1_efi_kolejnosc(pelna, 3, 3, 4, 1) == -1 && k1_efi_kolejnosc(pelna, 3, 3, 4, 0) == -1);
    EXPECT(k1_efi_kolejnosc(pelna, 3, 3, 8, 1) == 3 && rowne(pelna, 3, (const uint16_t[]){ 8, 7, 9 }, 3));
    EXPECT(k1_efi_kolejnosc(pelna, 3, 3, 9, 0) == 3);
    EXPECT(k1_efi_kolejnosc(k, 9, 8, 1, 1) == -1 && k1_efi_kolejnosc(k, -1, 8, 1, 0) == -1);
    /* 0.14.8 step 2: K1 taken away — every copy of its entry out, the rest in its order */
    {
        uint16_t z[6] = { 3, 1, 0, 3, 2, 5 };
        n = k1_efi_kolejnosc_bez(z, 6, 3);
        EXPECT(rowne(z, n, (const uint16_t[]){ 1, 0, 2, 5 }, 4));
    }
    EXPECT(k1_efi_kolejnosc_bez(k, n, 7) == 4 && k1_efi_kolejnosc_bez(k, 0, 1) == 0 && k1_efi_kolejnosc_bez(k, -1, 1) == -1);
    /* the order efibootmgr shows: K1 first, then the stranger */
    k1_z16(b, 3), k1_z16(b + 2, 0);
    zapisz(katalog, "BootOrder", b, 4);
}

int main(int argc, char **argv)
{
    const char *katalog = argc > 1 ? argv[1] : ".";
    budowa(katalog);
    guid_i_nazwy();
    kolejnosc(katalog);
    return K1_TEST_KONIEC("test_efi_wpis");
}
