/* K1 — the map of the disks (0.14.8 step 1, ADR 0072): what is on each disk of this computer, for the Instalator window.
 *
 * Who makes it: the writing program (src/instalator/mapa.c) in its cage, in the mode K1_INST_MAPA, with the disks read
 * only (nadzorca opens them O_RDONLY: the kernel lets it write nothing). It gets a memfd (fd 4) in which nadzorca put
 * what it asks for — the number of disks, the sector size and the sectors of each, every state K1_MAPA_NIEZNANA — and
 * writes the map over it. Nadzorca reads it back and checks it field by field (k1_mapa_sprawdz) before anything of it
 * goes on (INST_MAPA, INST_CZESC to the window, the report): the tables came from disks K1 did not write (#234).
 *
 * A disk is a list of segments in the order of the disk: partitions (a kind from the table K1_RODZAJE_CZESCI, the
 * entry's number 1..255) and the free space between them (from 1 MiB, its start and end on MiB boundaries). The names
 * of the partitions on the disk (someone else's text) are never in the map: K1-EFI and K1-DANE are recognised by the
 * writing program and become kinds. Fixed layout, little-endian as the host (memfd between two processes of this
 * computer), checked without alignment assumptions (memcpy into the struct). */
#ifndef K1_MAPA_H
#define K1_MAPA_H

#include <stddef.h>
#include <stdint.h>

#define K1_MAPA_MAGIA 0x414d314bu /* "K1MA" */
#define K1_MAPA_WERSJA 1u
#define K1_MAPA_DYSKI 8u   /* = K1_INST_DYSKI_MAKS */
#define K1_MAPA_CZESCI 32u /* segments of one disk shown (more: K1_MAPA_FL_WIECEJ) */
#define K1_MAPA_MIB (1024u * 1024u)

/* What a disk's table is. */
enum k1_mapa_stan {
    K1_MAPA_NIEZNANA = 0,   /* not read (nadzorca's question; the writing program did not answer) */
    K1_MAPA_PUSTY = 1,      /* no partition table: the disk is empty (or its content is not a table) */
    K1_MAPA_GPT = 2,        /* GPT read: the segments follow */
    K1_MAPA_MBR = 3,        /* a table of the old format (MBR): only "the whole disk" (K1 starts only from GPT) */
    K1_MAPA_USZKODZONA = 4, /* a GPT that cannot be read (both copies bad, partitions overlap or leave the disk):
                             * only "the whole disk" */
};
#define K1_MAPA_STAN_MAKS K1_MAPA_USZKODZONA

#define K1_MAPA_FL_KOPIA 1u  /* one copy of the GPT is damaged: read from the other */
#define K1_MAPA_FL_WIECEJ 2u /* more segments than K1_MAPA_CZESCI: the rest not in the map */
#define K1_MAPA_FL_MAKS 3u

/* The kinds of partitions: one row each — kind, name for people, type GUID as written (the first three fields as the
 * GUID is read; k1_mapa.c turns it into the on-disk bytes). K1_CZ_WOLNE is the free space (no row: no GUID). A basic
 * data partition of Microsoft is "Windows" when NTFS or BitLocker begins it, else "partycja z danymi" (FAT, exFAT). */
#define K1_RODZAJE_CZESCI(X)                                                                                                   \
    X(K1_CZ_EFI, "partycja startowa EFI", 0xC12A7328, 0xF81F, 0x11D2, 0xBA4B, 0x00A0C93EC93Bull)                                \
    X(K1_CZ_MSR, "zastrzeżona Microsoft", 0xE3C9E316, 0x0B5C, 0x4DB8, 0x817D, 0xF92DF00215AEull)                                \
    X(K1_CZ_WINDOWS, "Windows", 0xEBD0A0A2, 0xB9E5, 0x4433, 0x87C0, 0x68B6B72699C7ull)                                         \
    X(K1_CZ_WIN_ODZYSK, "Odzyskiwanie Windows", 0xDE94BBA4, 0x06D1, 0x4D40, 0xA16A, 0xBFD50179D6ACull)                          \
    X(K1_CZ_LINUX, "Linux", 0x0FC63DAF, 0x8483, 0x4772, 0x8E79, 0x3D69D8477DE4ull)                                             \
    X(K1_CZ_LINUX, "Linux", 0x4F68BCE3, 0xE8CD, 0x4DB1, 0x96E7, 0xFBCAF984B709ull)  /* root x86-64 */                          \
    X(K1_CZ_LINUX, "Linux", 0x933AC7E1, 0x2EB4, 0x4F13, 0xB844, 0x0E14E2AEF915ull)  /* /home */                                \
    X(K1_CZ_LINUX, "Linux", 0x0657FD6D, 0xA4AB, 0x43C4, 0x84E5, 0x0933C84B4F4Full)  /* swap */                                 \
    X(K1_CZ_LINUX, "Linux", 0xE6D6D379, 0xF507, 0x44C2, 0xA23C, 0x238F2A3DF928ull)  /* LVM */                                  \
    X(K1_CZ_LINUX, "Linux", 0xCA7D7CCB, 0x63ED, 0x4C53, 0x861C, 0x1742536059CCull)  /* LUKS */                                 \
    X(K1_CZ_LINUX, "Linux", 0xBC13C2FF, 0x59E6, 0x4262, 0xA352, 0xB275FD6F7172ull)  /* /boot (XBOOTLDR) */                     \
    X(K1_CZ_LINUX, "Linux", 0x21686148, 0x6449, 0x6E6F, 0x744E, 0x656564454649ull)  /* BIOS boot (GRUB) */                     \
    X(K1_CZ_MACOS, "macOS", 0x7C3457EF, 0x0000, 0x11AA, 0xAA11, 0x00306543ECACull)  /* APFS */                                 \
    X(K1_CZ_MACOS, "macOS", 0x48465300, 0x0000, 0x11AA, 0xAA11, 0x00306543ECACull)  /* HFS+ */                                 \
    X(K1_CZ_MACOS, "macOS", 0x426F6F74, 0x0000, 0x11AA, 0xAA11, 0x00306543ECACull)  /* Apple boot (Recovery HD) */

/* The kinds (K1_CZ_DANE, K1_K1_EFI, K1_K1_DANE: not by GUID alone). */
enum k1_cz_rodzaj {
    K1_CZ_WOLNE = 0,      /* free space */
    K1_CZ_NIEZNANA = 1,   /* a partition of a kind K1 does not know */
    K1_CZ_EFI = 2,        /* EFI system partition (someone else's) */
    K1_CZ_MSR = 3,        /* Microsoft reserved */
    K1_CZ_WINDOWS = 4,    /* Microsoft basic data with NTFS or BitLocker */
    K1_CZ_WIN_ODZYSK = 5, /* Windows recovery */
    K1_CZ_DANE = 6,       /* Microsoft basic data without NTFS (FAT, exFAT…) */
    K1_CZ_LINUX = 7,
    K1_CZ_MACOS = 8,
    K1_CZ_K1_EFI = 9,     /* EFI system partition named K1-EFI */
    K1_CZ_K1_DANE = 10,   /* Linux data partition named K1-DANE */
};
#define K1_CZ_RODZAJ_MAKS K1_CZ_K1_DANE

#define K1_CZ_FL_BITLOCKER 1u /* the partition begins with BitLocker's signature (encrypted) */
#define K1_CZ_FL_MAKS 1u

struct k1_mapa_czesc {
    uint64_t od, dl;   /* first sector, sectors (the disk's logical sector) */
    uint8_t rodzaj;    /* enum k1_cz_rodzaj */
    uint8_t flagi;     /* K1_CZ_FL_* */
    uint8_t nr;        /* the GPT entry 1..255; 0: free space */
    uint8_t zero[5];
};

struct k1_mapa_dysk {
    uint32_t sektor;   /* 512 or 4096 */
    uint8_t stan;      /* enum k1_mapa_stan */
    uint8_t flagi;     /* K1_MAPA_FL_* */
    uint8_t n;         /* segments 0..K1_MAPA_CZESCI (only K1_MAPA_GPT has any) */
    uint8_t zero;
    uint64_t sektory;  /* of the disk */
    struct k1_mapa_czesc c[K1_MAPA_CZESCI];
};

struct k1_mapa {
    uint32_t magia;
    uint16_t wersja;
    uint8_t n;         /* disks 0..K1_MAPA_DYSKI */
    uint8_t zero;
    struct k1_mapa_dysk d[K1_MAPA_DYSKI];
};

_Static_assert(sizeof(struct k1_mapa_czesc) == 24, "k1_mapa_czesc: 24 B");
_Static_assert(offsetof(struct k1_mapa_czesc, rodzaj) == 16, "k1_mapa_czesc: rodzaj at 16");
_Static_assert(sizeof(struct k1_mapa_dysk) == 16 + 24 * K1_MAPA_CZESCI, "k1_mapa_dysk: fixed size");
_Static_assert(offsetof(struct k1_mapa_dysk, sektory) == 8 && offsetof(struct k1_mapa_dysk, c) == 16, "k1_mapa_dysk");
_Static_assert(offsetof(struct k1_mapa, d) == 8, "k1_mapa: disks at 8");
#define K1_MAPA_BAJTY sizeof(struct k1_mapa)

/* The question nadzorca asks: `n` disks, each with its sector size and sectors; everything else zero. */
void k1_mapa_pytanie(struct k1_mapa *m, int n, const uint32_t *sektor, const uint64_t *sektory);

/* The answer `b` (`dl` bytes, from the writing program) checked against the question `pyt`: the same disks, every field
 * in its range, reserved bytes zero, the segments of a disk in order, inside it, not overlapping, free space on MiB
 * boundaries and at least 1 MiB, entries' numbers unique. 0 and `*m` = the map, or -1 (nothing of it may be used). */
int k1_mapa_sprawdz(const void *b, size_t dl, const struct k1_mapa *pyt, struct k1_mapa *m);

/* The kind of a type GUID as on the disk (16 bytes): K1_CZ_* or K1_CZ_NIEZNANA. */
enum k1_cz_rodzaj k1_mapa_rodzaj_guid(const uint8_t guid[16]);

/* The name of a kind for people ("Windows", "wolne miejsce" …); "" for a kind out of range. */
const char *k1_mapa_nazwa(int rodzaj);

/* MiB of `sektory` sectors of `sektor` bytes (rounded down). */
uint64_t k1_mapa_mib(uint64_t sektory, uint32_t sektor);

#endif
