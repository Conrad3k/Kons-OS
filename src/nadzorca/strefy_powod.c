/* K1 nadzorca — why a zone ended (strefy_powod.h). Part of nadzorca. A SIGKILL of a VMM is not always "the
 * computer ran out of memory": the session's own limit (its sandbox's memory.max) kills it too, and on a laptop with
 * plenty of free memory that would tell the user the wrong thing (S3). The kernel tells them apart: the cgroup's
 * "oom" event counts only its own limit (Documentation/admin-guide/cgroup-v2.rst), "oom_kill" any OOM killer. */
#include <signal.h>
#include <sys/wait.h>

#include "k1_komunikat.h"
#include "strefy_powod.h"

int strefa_powod_konca(int status, const struct strefa_zdarzenia *d)
{
    if (WIFEXITED(status)) {
        int k = WEXITSTATUS(status);
        if (k == K1_STREFA_BRAK_OBRAZU || k == K1_STREFA_KONIEC_OBRAZ) /* 0.14.0 step 1b: an application's image */
            return k;
        return k == 0 ? 0 : k >= K1_STREFA_KONIEC_OD && k <= K1_STREFA_KONIEC_AWARIA ? k : K1_STREFA_KONIEC_BLAD;
    }
    if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGKILL)
        return K1_STREFA_KONIEC_BLAD;
    if (d == NULL || d->oom < 0 || d->oom_kill < 0) /* unknown: the computer's memory */
        return K1_STREFA_KONIEC_PAMIEC_K1;
    if (d->oom > 0)
        return K1_STREFA_KONIEC_LIMIT;
    return d->oom_kill > 0 ? K1_STREFA_KONIEC_PAMIEC_K1 : K1_STREFA_KONIEC_BLAD;
}
