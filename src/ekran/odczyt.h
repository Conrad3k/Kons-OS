/* K1 ekran — a row of a zone's buffer of the card read by the processor (0.18.1; odczyt.c). */
#ifndef K1_ODCZYT_H
#define K1_ODCZYT_H

#include <stdint.h>

#define K1_ODCZYT_MAKS 4096 /* the longest row, pixels (K1_POW_MAKS_BOK) */

/* n pixels (1..K1_ODCZYT_MAKS) of a row from z into d, opaque (the top byte cleared). strumieniem: z is in memory the
 * processor does not cache (amdgpu) — streaming loads of whole aligned 16-byte blocks (z lies in a mapping that starts and
 * ends on a page); else plain loads. */
void odczyt_wiersza(uint32_t *d, const uint32_t *z, int32_t n, int strumieniem);

#endif
