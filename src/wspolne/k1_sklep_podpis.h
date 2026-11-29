/* K1 — the signature of the Sklep's catalog (0.14.0 step 2a): the build's tool signs, the writing program checks. The
 * format: k1_sklep.h. */
#ifndef K1_SKLEP_PODPIS_H
#define K1_SKLEP_PODPIS_H

#include <stddef.h>
#include <stdint.h>

#include "k1_sklep.h"

/* The 64 bytes after the signed part (`dl` bytes, k1_sklep_zbuduj): the signature, or zeros without a key (a developer
 * build; s->klucz_id must be the key's id — or zeros — before building). */
void k1_sklep_podpisz(uint8_t *b, size_t dl, const uint8_t klucz_tajny[64]);

/* 0: `n` bytes are a catalog signed by `klucz_publiczny`; -1 otherwise. */
int k1_sklep_sprawdz_podpis(const uint8_t *b, size_t n, const uint8_t klucz_publiczny[32]);

#endif
