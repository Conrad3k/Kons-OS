/* K1 — the write window (0.14.8 step 2, ADR 0076): the only sectors of a disk with another system that the writing
 * program may change when it installs K1 beside that system, puts K1 anew in K1's own place or takes K1 away.
 *
 * Three parts at most, in disk sectors (the disk's logical sector):
 *   1. from LBA 1 to the first segment of the map — the main GPT header and its entries (never LBA 0: the MBR stays);
 *   2. the segments K1 may take — the chosen free space (OBOK), a partition made for K1 with the free space next to it
 *      (OBOK into a partition, ADR 0081), or K1's two partitions with the free space next to them (OD_NOWA on a disk
 *      shared with another system, USUN);
 *   3. from the end of the last segment of the map to the end of the disk — the GPT's copy and its entries.
 * No partition of the map lies in part 1 or 3 (the map's segments cover the usable range in order, k1_mapa_sprawdz).
 *
 * Two layers use it: nadzorca builds the device the writing program gets from it — device-mapper "linear" over the
 * parts, "error" between them, so the kernel refuses any other sector (nadzorca: inst_okno.c) — and the writing program
 * checks each of its writes against it before pwrite (k1_okno_pozwala). Pure: tested in testy/host/test_gpt_obok.c. */
#ifndef K1_OKNO_ZAPISU_H
#define K1_OKNO_ZAPISU_H

#include <stdint.h>

#include "k1_mapa.h"

#define K1_OKNO_CZESCI 3
#define K1_OKNO_MIN_MIB 16384u /* the owner's D3 (A): K1 beside another system takes a free space of at least 16 GiB */

struct k1_okno {
    uint32_t sektor;
    uint64_t sektory;
    int n;
    struct {
        uint64_t od, dl; /* sectors; in order, never touching (touching parts are one) */
    } c[K1_OKNO_CZESCI];
};

/* The window for the segments a..b (indexes into d->c, a <= b) of the map of a disk with a GPT read whole
 * (K1_MAPA_GPT, no flag). 0, or -1 (another kind of map, indexes out of range). */
int k1_okno_zbuduj(const struct k1_mapa_dysk *d, int a, int b, struct k1_okno *o);

/* 1 when bytes [bajt, bajt + n) lie inside one part of the window (n > 0), else 0. */
int k1_okno_pozwala(const struct k1_okno *o, uint64_t bajt, uint64_t n);

/* K1's place on disk d: its one K1-EFI and one K1-DANE with only free space between them → *a, *b (the segments;
 * `z_wolnym`: also the free space just before and after). 0, or -1: not exactly one of each, or something else between. */
int k1_okno_miejsce_k1(const struct k1_mapa_dysk *d, int z_wolnym, int *a, int *b);

/* The largest free space of disk d (a GPT read whole, no K1 on it): its segment, or -1 none. */
int k1_okno_najwieksze_wolne(const struct k1_mapa_dysk *d);

/* A partition K1 may take whole (0.16.0, ADR 0081): partition i of disk d (no K1 on it) with Microsoft's basic data type —
 * "Windows" (NTFS) or "partycja z danymi" (FAT, exFAT) — not encrypted with BitLocker and, when NTFS, neither the first
 * nor the largest NTFS partition of the disk (Windows puts itself first; a data partition D: may be larger); with the free space just before and after it at least
 * K1_OKNO_MIN_MIB in whole MiB. Its segments → *a, *b (i with that free space). 0, or -1: not one K1 may take. Its files
 * go: the window asks for the typed USUŃ. */
int k1_okno_partycja(const struct k1_mapa_dysk *d, int i, int *a, int *b);

/* The segments a job takes — both nadzorca and the writing program pick them by this one rule. `usun`: K1's place
 * (k1_okno_miejsce_k1 without free space). Else the space that begins at MiB `mib`: a free space (MiB-aligned, no K1 on
 * the disk; *zastap = 0), a partition K1 may take (k1_okno_partycja, *zastap = 2: its entry replaced), or K1's own place
 * with the free space next to it (*zastap = 1: K1 anew, its old entries replaced). 0, or -1: no such space. */
int k1_okno_wybierz(const struct k1_mapa_dysk *d, int usun, uint64_t mib, int *a, int *b, int *zastap);

#endif
