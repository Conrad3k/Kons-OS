/* K1 instalator — reading the partition table of any disk (0.14.8 step 1, ADR 0072): the map of one disk (k1_mapa.h).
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

/* A GPT header (0.14.8 step 2: also the table K1 changes, gpt_obok.c). */
#define K1_GPT_WPISY_MAKS_BAJTY (256u * 1024u) /* one copy of the entries: 2048 of 128 B at most */
struct k1_gpt_nagl {
    uint64_t moj, drugi, pierwszy, ostatni, wpisy_lba;
    uint32_t n, rozmiar, crc_wpisow, rozmiar_nagl;
};

/* The header sector `b` (`sektor` bytes, read from LBA `lba` of a disk of `sektory`) checked: signature, revision, size,
 * CRC, its own place, the usable range inside the disk, its entries inside the disk and outside the usable range.
 * 1 good (*h), 0 not. `b` is the same afterwards. */
int k1_gpt_nagl_sprawdz(uint8_t *b, uint32_t sektor, uint64_t sektory, uint64_t lba, struct k1_gpt_nagl *h);

/* The map of the disk `d` (its sektor and sektory already set): stan, flagi, segments. 0, or -1 when the disk could not
 * be read (d->stan stays K1_MAPA_NIEZNANA). */
int k1_gpt_czytaj(const struct k1_gpt_we *we, struct k1_mapa_dysk *d);

#endif
