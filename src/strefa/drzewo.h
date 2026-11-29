/* K1 strefa — the hash tree of an application's image from the Sklep (0.14.0 step 1b, ADR 0066 pkt 4, T4).
 *
 * An image in skarbiec is the same as an image in the A/B slot: its data in 4 KiB blocks, then its dm-verity hash tree
 * (scripts/wspolne.sh: verity — veritysetup format 1, SHA-256, hash blocks of 4 KiB, no superblock, K1's fixed salt).
 * There no kernel device checks it (skarbiec gives pieces, not a block device), so the VMM checks it itself, the way
 * dm-verity would: the whole tree is read once at the start and every hash block checked from the root hash down (the
 * root hash comes from what the signed build vouches for — nadzorca hands it over, never the image); then every data
 * block the guest reads is checked against its hash in the lowest level before the guest sees it. A changed byte = a
 * wrong block, never other data.
 *
 * The layout (as the kernel's dm-verity, drivers/md/dm-verity-target.c): 128 hashes in a hash block; level i has
 * ceil(bloki / 128^(i+1)) blocks; the levels lie from the top one (one block, its hash is the root hash) down to level 0;
 * a hash is SHA-256(salt || block). One data block alone has no tree: its hash is the root hash.
 * Pure (host test: test_drzewo against veritysetup; fuzzing: fuzz_drzewo). */
#ifndef K1_STREFA_DRZEWO_H
#define K1_STREFA_DRZEWO_H

#include <stddef.h>
#include <stdint.h>

#define DRZEWO_BLOK 4096u
#define DRZEWO_POZIOMY_MAKS 8 /* 128^8 blocks: more than any image (K1_OBRAZ_STREFY_MAKS) */

struct drzewo {
    uint8_t korzen[32], sol[64];
    size_t sol_dl;                         /* K1_VERITY_SOL: 33 bytes */
    uint64_t bloki;                        /* data blocks */
    int poziomy;
    uint64_t poczatek[DRZEWO_POZIOMY_MAKS]; /* the first hash block of level i, counted from the tree's start */
    uint64_t bloki_drzewa;                 /* hash blocks of all levels */
    const uint8_t *wezly;                  /* the whole tree (bloki_drzewa × DRZEWO_BLOK), after drzewo_sprawdz */
};

/* The tree's layout for `bloki` data blocks (1..2^40) and the root hash `skrot` (64 lowercase hex): 0, or -1. */
int drzewo_start(struct drzewo *d, const char *skrot, uint64_t bloki);
/* Every hash block of `wezly` (d->bloki_drzewa × DRZEWO_BLOK bytes; kept, not copied) checked from the root down:
 * 0 — then the data blocks can be checked; -1 — a wrong tree (nothing of it is used). */
int drzewo_sprawdz(struct drzewo *d, const uint8_t *wezly);
/* Data block `nr` (DRZEWO_BLOK bytes) is the one the tree vouches for: 0, or -1 (also outside the image or before
 * drzewo_sprawdz). */
int drzewo_blok(const struct drzewo *d, uint64_t nr, const uint8_t *blok);

#endif
