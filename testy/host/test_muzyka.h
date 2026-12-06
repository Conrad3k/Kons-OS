/* K1 — host test of music (0.17.5, ADR 0084), split into files ≤ 600 lines: test_muzyka.c (the record, the texts, the
 * badges, the descriptions of files, decoding, main), test_muzyka_przelicz.c (the change of rate, the tags). */
#ifndef K1_TEST_MUZYKA_H
#define K1_TEST_MUZYKA_H

#include <stddef.h>
#include <stdint.h>

uint8_t *wczytaj(const char *nazwa, size_t *n); /* a file of the corpus (KATALOG) */
/* A WAV into b: 2 channels of a tone of `hz` at amplitude `a`, PCM of `bity` (16/24) or float (`zmienne`, 32), with
 * LIST INFO (INAM "Fala", IART "Kons"); its length. */
size_t wav(uint8_t *b, int bity, int zmienne, uint32_t czest, uint32_t ramki, double hz, double a);

void przeliczanie(void);
void tagi(void);

#endif
