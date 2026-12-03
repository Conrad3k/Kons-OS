/* K1 nadzorca — the UEFI boot entry "Kons K1" (0.14.5 step 1, ADR 0072 — a correction of ADR 0018, which kept K1 to the
 * default path EFI/BOOT/BOOTX64.EFI). Part of nadzorca (main.c).
 *
 * After an install: the kernel reads the disk's new table (BLKRRPART, once the writing program has let the disk go),
 * the K1-EFI partition from sysfs (number, start, size, PARTUUID — the kernel's reading of our own table), the entry
 * Boot#### "Kons K1" → HD(K1-EFI by its GUID)/File(\EFI\BOOT\BOOTX64.EFI) and that entry first in BootOrder (in this step
 * as the default path works today; step 2 — the owner's D1). At a start from the disk: the entry made again when the
 * firmware lost it (an update of the firmware, a reset of its settings) — at the end of BootOrder, the owner's order
 * stays. The entry's number: K1's own for this partition, else a "Kons K1" entry whose partition no longer exists (K1
 * installed anew), else the lowest free one — entries do not pile up. Bytes: k1_efi_wpis.c (pure, test_efi_wpis). A
 * firmware that refuses the write: the default path stays, the window says how to pick K1 from the boot menu. */
#include "nadzorca.h"

#include <dirent.h>
#include <sys/ioctl.h>

#include <linux/fs.h>

#include "dyski.h"
#include "k1_efi_wpis.h"
#include "k1_io.h"

/* Partition `czesc` (a sysfs name) as the HD node names it, from the kernel. 0 or -1. */
static int partycja(const char *czesc, struct k1_efi_hd *p)
{
    struct k1_czesc c;
    char sciezka[320], buf[512], g[37];
    const char *u;
    if (k1_czesc_opis(SYS, czesc, &c) != 0)
        return -1;
    snprintf(sciezka, sizeof sciezka, SYS "/class/block/%s/uevent", czesc);
    if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) < 0 || (u = strstr(buf, "\nPARTUUID=")) == NULL ||
        strlen(u) < 47 || u[46] != '\n')
        return -1;
    memcpy(g, u + 10, 36);
    g[36] = '\0';
    if (k1_efi_guid(g, p->guid) != 0)
        return -1;
    p->nr = (uint32_t)c.numer;
    p->od = c.od_512 * 512 / (uint64_t)c.sektor;
    p->dl = c.dl_512 * 512 / (uint64_t)c.sektor;
    return 0;
}

/* Whether the kernel knows a partition with this GUID (an entry "Kons K1" for none is stale). */
static int istnieje(const uint8_t guid[16])
{
    DIR *d = opendir(SYS "/class/block");
    struct dirent *de;
    int jest = 0;
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        char sciezka[320], buf[512], g[37];
        uint8_t b[16];
        const char *u;
        snprintf(sciezka, sizeof sciezka, SYS "/class/block/%.200s/uevent", de->d_name);
        if (de->d_name[0] == '.' || k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) < 0 ||
            (u = strstr(buf, "\nPARTUUID=")) == NULL || strlen(u) < 46)
            continue;
        memcpy(g, u + 10, 36);
        g[36] = '\0';
        jest = k1_efi_guid(g, b) == 0 && memcmp(b, guid, 16) == 0;
    }
    if (d != NULL)
        closedir(d);
    return jest || d == NULL; /* unknown: kept */
}

/* The number for partition `p`'s entry (*jest: it is already there), -1 none free. */
static int numer(const struct k1_efi_hd *p, int *jest)
{
    static uint8_t zajete[65536 / 8];
    uint8_t b[K1_EFI_WPIS_MAKS];
    struct k1_efi_wpis w;
    struct dirent *de;
    DIR *d = opendir(EFIVARS);
    int nasz = -1, stary = -1, nr, i;
    memset(zajete, 0, sizeof zajete);
    while (d != NULL && (de = readdir(d)) != NULL) {
        ssize_t n;
        if ((nr = k1_efi_numer(de->d_name)) < 0)
            continue;
        zajete[nr / 8] |= (uint8_t)(1u << (nr % 8));
        if ((n = efi_czytaj(de->d_name, b, sizeof b)) <= 0 || k1_efi_wpis_czytaj(b, (size_t)n, &w) != 0)
            continue;
        if (k1_efi_wpis_nasz(&w, p->guid) && (nasz < 0 || nr < nasz))
            nasz = nr;
        else if (strcmp(w.opis, K1_EFI_OPIS) == 0 && w.hd && !istnieje(w.partycja.guid) && (stary < 0 || nr < stary))
            stary = nr;
    }
    if (d == NULL)
        return -1;
    closedir(d);
    *jest = nasz >= 0;
    if (nasz >= 0 || stary >= 0)
        return nasz >= 0 ? nasz : stary;
    for (i = 0; i < 65536; i++)
        if (!(zajete[i / 8] & (1u << (i % 8))))
            return i;
    return -1;
}

/* BootOrder with entry `nr` (first, or added at the end when missing); written only when it changes. 0 or -1. */
static int kolejnosc(int nr, int na_poczatek)
{
    uint8_t b[2 * K1_EFI_KOLEJNOSC_MAKS];
    uint16_t k[K1_EFI_KOLEJNOSC_MAKS], przed[K1_EFI_KOLEJNOSC_MAKS];
    ssize_t r = efi_czytaj("BootOrder-" GLOBALNA, b, sizeof b);
    int n = r > 0 ? (int)(r / 2) : 0, m, i;
    if (r > 0 && r % 2 != 0)
        return -1;
    for (i = 0; i < n; i++)
        przed[i] = k[i] = (uint16_t)(b[2 * i] | b[2 * i + 1] << 8);
    if ((m = k1_efi_kolejnosc(k, n, K1_EFI_KOLEJNOSC_MAKS, (uint16_t)nr, na_poczatek)) < 0)
        return -1;
    if (m == n && memcmp(k, przed, (size_t)n * sizeof *k) == 0)
        return 0;
    for (i = 0; i < m; i++)
        b[2 * i] = (uint8_t)k[i], b[2 * i + 1] = (uint8_t)(k[i] >> 8);
    return efi_zapisz("BootOrder-" GLOBALNA, b, (size_t)m * 2);
}

/* The entry for `p` and BootOrder (efivarfs mounted). The entry's number, or -1. */
static int zapisz_wpis(const struct k1_efi_hd *p, int na_poczatek, int *nowy)
{
    uint8_t b[K1_EFI_WPIS_MAKS];
    char nazwa[64];
    int jest = 0, nr = numer(p, &jest);
    size_t n;
    *nowy = !jest;
    if (nr < 0)
        return -1;
    snprintf(nazwa, sizeof nazwa, "Boot%04X-" GLOBALNA, (unsigned)nr);
    if (!jest && ((n = k1_efi_wpis_zbuduj(b, sizeof b, p)) == 0 || efi_zapisz(nazwa, b, n) != 0))
        return -1;
    return kolejnosc(nr, na_poczatek) == 0 ? nr : -1;
}

/* The kernel reads the disk's table again (the writing program has closed it): 0 or -1. */
static int czytaj_tablice(const char *dysk)
{
    int fd = otworz_urzadzenie(dysk, O_RDONLY), r;
    if (fd < 0)
        return -1;
    r = ioctl(fd, BLKRRPART, 0);
    if (r != 0)
        k1_log(TAG, "wpis startowy: jądro nie przeczytało tablicy %s: %s", dysk, strerror(errno));
    close(fd);
    return r;
}

int efi_wpis_po_instalacji(const char *dysk)
{
    struct k1_dyski l;
    struct k1_efi_hd p;
    int i, nr = -1, nowy = 0;
    if (czytaj_tablice(dysk) != 0 || k1_dyski_skanuj(SYS, &l) != 0)
        return K1_WPIS_BRAK;
    for (i = 0; i < l.n && strcmp(l.d[i].nazwa, dysk) != 0; i++)
        ;
    if (i == l.n || !l.d[i].efi[0] || partycja(l.d[i].efi, &p) != 0) {
        k1_log(TAG, "wpis startowy: nie ma K1-EFI na %s", dysk);
        return K1_WPIS_BRAK;
    }
    if (efi_zamontuj() == 0) {
        nr = zapisz_wpis(&p, 1, &nowy);
        efi_odmontuj();
    }
    if (nr < 0) {
        k1_log(TAG, "wpis startowy: firmware nie przyjął wpisu „Kons K1” (%s) — zostaje ścieżka domyślna", strerror(errno));
        return K1_WPIS_BRAK;
    }
    k1_log(TAG, "wpis startowy: Boot%04X „Kons K1” → %s (partycja %u, od %llu), pierwszy w kolejności startu%s", (unsigned)nr,
           l.d[i].efi, (unsigned)p.nr, (unsigned long long)p.od, nowy ? "" : " (był)");
    return K1_WPIS_ZAPISANY;
}

void efi_wpis_przy_starcie(void)
{
    struct k1_efi_hd p;
    uint8_t b[2];
    char efi[32];
    int pendrive = 0, nr, nowy = 0;
    if (inst_efi_k1(efi, sizeof efi, &pendrive) != 0 || pendrive || partycja(efi, &p) != 0 || efi_zamontuj() != 0)
        return; /* from a stick, or no UEFI variables: nothing to keep */
    if (efi_czytaj("BootCurrent-" GLOBALNA, b, sizeof b) == 2)
        k1_log(TAG, "wpis startowy: start z Boot%04X", (unsigned)(b[0] | b[1] << 8));
    nr = zapisz_wpis(&p, 0, &nowy);
    efi_odmontuj();
    if (nr < 0)
        k1_log(TAG, "wpis startowy: nie dało się odtworzyć wpisu „Kons K1” (%s)", strerror(errno));
    else if (nowy)
        k1_log(TAG, "wpis startowy: wpis „Kons K1” zniknął — odtworzony jako Boot%04X, na końcu kolejności", (unsigned)nr);
    else
        k1_log(TAG, "wpis startowy: Boot%04X „Kons K1” jest", (unsigned)nr);
}
