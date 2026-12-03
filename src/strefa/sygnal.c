/* K1 strefa — which program of the guest ended by a signal (2026-12-03: Discord "uległ awarii" on the owner's laptop with
 * no reason in the report). The guest kernel's command line has print-fatal-signals=1 (main.c): for every program that
 * ends by a signal that would dump core (SIGSEGV, SIGABRT, SIGBUS, SIGILL… — also one it raised itself, unlike
 * "segfault at") it prints "<file>: <name>: potentially unexpected fatal signal N." and the registers. konsola.c puts
 * only the file's name and N in K1's log (invariant 8: the guest's words never; the guest may fake the line — it then
 * only says something false about itself). Pure: sygnal.h, test_sygnal. */
#include <stdio.h>
#include <string.h>

#include "sygnal.h"

#define WZOR ": potentially unexpected fatal signal "

static int dozwolony(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c != '\0' && strchr("._+-", c));
}

int sygnal_goscia(const char *wiersz, char nazwa[SYGNAL_NAZWA_MAKS + 1], int *nr)
{
    const char *z = strstr(wiersz, WZOR), *k = strchr(wiersz, ':');
    size_t n = k != NULL ? (size_t)(k - wiersz) : 0, i;
    if (z == NULL || n == 0 || sscanf(z + strlen(WZOR), "%d", nr) != 1)
        return 0;
    if (*nr < 1 || *nr > 64)
        *nr = 0;
    if (n > SYGNAL_NAZWA_MAKS) {
        strcpy(nazwa, "?");
        return 1;
    }
    for (i = 0; i < n; i++)
        nazwa[i] = dozwolony(wiersz[i]) ? wiersz[i] : '?';
    nazwa[n] = '\0';
    return 1;
}
