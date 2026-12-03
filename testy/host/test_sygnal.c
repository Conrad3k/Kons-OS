/* K1 — host test of sygnal.c (2026-12-03): the guest kernel's line of print-fatal-signals=1 gives the program's file
 * and the signal; NEGATIVE: other lines, a name too long or with other characters, a number out of range. */
#include <string.h>

#include "k1_test_host.h"
#include "sygnal.h"

int main(void)
{
    char n[SYGNAL_NAZWA_MAKS + 1];
    int nr = -1;
    EXPECT(sygnal_goscia("updater_bootstrap: updater_bootst: potentially unexpected fatal signal 11.", n, &nr) == 1);
    EXPECT(strcmp(n, "updater_bootstrap") == 0 && nr == 11);
    EXPECT(sygnal_goscia("Discord: Discord: potentially unexpected fatal signal 6.", n, &nr) == 1);
    EXPECT(strcmp(n, "Discord") == 0 && nr == 6);
    EXPECT(sygnal_goscia("libc.so.6+x: a: potentially unexpected fatal signal 7.", n, &nr) == 1 && strcmp(n, "libc.so.6+x") == 0);
    /* NEGATIVE */
    EXPECT(sygnal_goscia("segfault at 0 ip 0 sp 0 error 4 in libc.so.6", n, &nr) == 0);
    EXPECT(sygnal_goscia(": x: potentially unexpected fatal signal 11.", n, &nr) == 0); /* no name */
    EXPECT(sygnal_goscia("a/b c\"d: x: potentially unexpected fatal signal 11.", n, &nr) == 1 && strcmp(n, "a?b?c?d") == 0);
    EXPECT(sygnal_goscia("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa: x: potentially unexpected fatal signal 11.", n, &nr) == 1 &&
           strcmp(n, "?") == 0);
    EXPECT(sygnal_goscia("p: p: potentially unexpected fatal signal 999.", n, &nr) == 1 && nr == 0);
    EXPECT(sygnal_goscia("p: p: potentially unexpected fatal signal x.", n, &nr) == 0);
    return K1_TEST_KONIEC("test_sygnal");
}
