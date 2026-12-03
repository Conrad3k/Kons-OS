/* K1 instalator — reading the partition table of any disk (0.14.5 step 1, ADR 0072): the map of one disk (k1_mapa.h).
 * Pure: the bytes come through a callback (the writing program: pread on a disk nadzorca opened read only; the host
 * test: an image made by sfdisk; the fuzzer: its input). Tested in testy/host/test_gpt.c, fuzzed in fuzz_gpt.c.
 * What it believes: nothing — the headers (signature, revision, size, CRC, own place, usable range inside the disk,
 * entries outside it), the entries' CRC, each partition inside the usable range, none overlapping. A copy that fails
 * any check is not used; with both failing the disk is K1_MAPA_USZKODZONA ("only the whole disk"). */
#ifndef K1_GPT_CZYTAJ_H
#define K1_GPT_CZYTAJ_H

#include <stdint.h>

#include "k1_mapa.h"

struct k1_gpt_we {
    int (*czytaj)(void *ctx, uint64_t bajt, void *buf, uint32_t n); /* 0, or -1: an I/O error */
    void *ctx;
};

/* The map of the disk `d` (its sektor and sektory already set): stan, flagi, segments. 0, or -1 when the disk could not
 * be read (d->stan stays K1_MAPA_NIEZNANA). */
int k1_gpt_czytaj(const struct k1_gpt_we *we, struct k1_mapa_dysk *d);

#endif
