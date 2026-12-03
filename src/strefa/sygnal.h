/* K1 strefa — which program of the guest ended by a signal (2026-12-03; sygnal.c, used by konsola.c). */
#ifndef K1_STREFA_SYGNAL_H
#define K1_STREFA_SYGNAL_H

#include <stddef.h>

#define SYGNAL_NAZWA_MAKS 32 /* a longer file's name: "?" */

/* The guest kernel's line of print-fatal-signals=1, "<file>: <name>: potentially unexpected fatal signal N." (its time
 * already cut off): 1 with the file's name in `nazwa` (letters, digits and ._+- only, any other character "?"; at most
 * SYGNAL_NAZWA_MAKS, else "?") and N in `nr` (1..64, else 0); 0: another line. Pure — host test test_sygnal. */
int sygnal_goscia(const char *wiersz, char nazwa[SYGNAL_NAZWA_MAKS + 1], int *nr);

#endif
