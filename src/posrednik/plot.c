/* K1 posrednik — the fences (0.10.9 step 5): when the card finished the work of the guest. Each batch gives an out-fence
 * (a sync_file the kernel signals when the batch is done); the last one of each timeline (1 + the batch's engine — as
 * virglrenderer's drm_timeline) is kept. POSR_PLOT asks "tell me when the last batch of this timeline is done": the
 * broker takes that fence over (moved, not copied — virglrenderer's drm_timeline does the same) and answers
 * POSR_PLOT_GOTOWY when it is signalled. When a fence is done, the card is asked whether the context of that batch hung
 * it (the family's winny: i915 GET_RESET_STATS batch_active, amdgpu the context's state GUILTY) — a hang ends fast
 * graphics of the zone (T15, S39).
 * 0.16.5 (the GPU report, K2, S3): the answers of one timeline go in the order of the questions — the guest's kernel
 * takes a fence's answer for every earlier fence of that timeline too, so a question without a batch of its own waits
 * behind the ones before it (a queue per timeline: glowa → nast → ogon); only the first one of each timeline is polled.
 * Too many questions at once no longer end the broker: it waits for the oldest fence (the guest waits anyway).
 * The test engine gives no fences: every POSR_PLOT is answered at once. */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "k1_log.h"
#include "posrednik.h"

#define NIC (-1)

static struct {
    int fd;
    uint32_t ctx;
} ostatni[K1_POSR_GOSCIE + 1][K1_POSR_PIERSCIENIE] = {
    [0 ... K1_POSR_GOSCIE] = { [0 ... K1_POSR_PIERSCIENIE - 1] = { -1, 0 } }
};
static struct {
    int zajety;
    int fd; /* -1: no batch of its own — done when the ones before it are */
    int nast;
    uint32_t gosc, pierscien, ctx;
    uint64_t nr;
} czeka[K1_POSR_PLOTY_MAKS];
static int16_t glowa[K1_POSR_GOSCIE + 1][K1_POSR_PIERSCIENIE], ogon[K1_POSR_GOSCIE + 1][K1_POSR_PIERSCIENIE];
static int gotowe_kolejki;
unsigned long plot_pelno; /* how many times the broker waited for room (main.c logs it at the end) */

static void kolejki(void)
{
    if (gotowe_kolejki)
        return;
    for (uint32_t g = 0; g <= K1_POSR_GOSCIE; g++)
        for (uint32_t p = 0; p < K1_POSR_PIERSCIENIE; p++)
            glowa[g][p] = ogon[g][p] = NIC;
    gotowe_kolejki = 1;
}

void plot_nowy(uint32_t gosc, uint32_t pierscien, int fd, uint32_t ctx)
{
    if (gosc < 1 || gosc > K1_POSR_GOSCIE || pierscien >= K1_POSR_PIERSCIENIE) {
        if (fd >= 0)
            close(fd);
        return;
    }
    if (ostatni[gosc][pierscien].fd >= 0) /* an older batch of the same engine: done before this one */
        close(ostatni[gosc][pierscien].fd);
    ostatni[gosc][pierscien].fd = fd, ostatni[gosc][pierscien].ctx = ctx;
}

static void gotowy(uint32_t gosc, uint32_t pierscien, uint64_t nr)
{
    wyslij(k1_komunikat_nowy(K1_KOM_POSR_PLOT_GOTOWY, pierscien, k1_kom_niskie(nr), k1_kom_wysokie(nr), (int32_t)gosc, 0,
                             0),
           -1);
}

/* The first question of its timeline is answered and goes; so do the ones after it without a batch of their own. */
static void zdejmij(uint32_t g, uint32_t p)
{
    int i;
    while ((i = glowa[g][p]) != NIC) {
        gotowy(g, p, czeka[i].nr);
        if (czeka[i].fd >= 0)
            close(czeka[i].fd);
        czeka[i].zajety = 0, czeka[i].fd = -1;
        glowa[g][p] = (int16_t)czeka[i].nast;
        if (glowa[g][p] == NIC)
            ogon[g][p] = NIC;
        else if (czeka[glowa[g][p]].fd >= 0)
            return; /* the next one has a batch of its own: it waits for its fence */
    }
}

static int wolne(void)
{
    for (int i = 0; i < (int)K1_POSR_PLOTY_MAKS; i++)
        if (!czeka[i].zajety)
            return i;
    return NIC;
}

/* No room: the broker waits for the first fences of the timelines (the guest waits for them anyway). */
static int miejsce(void)
{
    struct pollfd p[K1_POSR_PLOTY_MAKS];
    int i;
    plot_pelno++;
    while ((i = wolne()) == NIC) {
        int n = plot_deskryptory(p, (int)K1_POSR_PLOTY_MAKS);
        if (poll(p, (nfds_t)n, -1) < 0 && errno != EINTR)
            k1_koniec(TAG, "poll płotów: %s", strerror(errno));
        plot_gotowe(p, n);
    }
    return i;
}

void plot_czekaj(uint32_t gosc, uint32_t pierscien, uint64_t nr)
{
    int fd, i;
    kolejki();
    i = ostatni[gosc][pierscien].fd < 0 && glowa[gosc][pierscien] == NIC ? NIC : wolne();
    if (i == NIC && (ostatni[gosc][pierscien].fd >= 0 || glowa[gosc][pierscien] != NIC))
        i = miejsce(); /* waiting may empty this timeline's queue: so the check below comes after it */
    fd = ostatni[gosc][pierscien].fd;
    ostatni[gosc][pierscien].fd = -1; /* moved: a second question without a new batch waits behind this one */
    if (fd < 0 && glowa[gosc][pierscien] == NIC) { /* nothing on this timeline: done (virglrenderer: the same) */
        gotowy(gosc, pierscien, nr);
        return;
    }
    czeka[i].zajety = 1, czeka[i].fd = fd, czeka[i].nast = NIC;
    czeka[i].gosc = gosc, czeka[i].pierscien = pierscien, czeka[i].ctx = ostatni[gosc][pierscien].ctx, czeka[i].nr = nr;
    if (ogon[gosc][pierscien] == NIC)
        glowa[gosc][pierscien] = (int16_t)i;
    else
        czeka[ogon[gosc][pierscien]].nast = i;
    ogon[gosc][pierscien] = (int16_t)i;
}

void plot_gosc_koniec(uint32_t gosc)
{
    kolejki();
    for (uint32_t p = 0; p < K1_POSR_PIERSCIENIE; p++) {
        if (ostatni[gosc][p].fd >= 0)
            close(ostatni[gosc][p].fd), ostatni[gosc][p].fd = -1;
        for (int i = glowa[gosc][p]; i != NIC; i = czeka[i].nast) { /* nobody waits for them any more: answered, as done */
            gotowy(gosc, p, czeka[i].nr);
            if (czeka[i].fd >= 0)
                close(czeka[i].fd);
            czeka[i].zajety = 0, czeka[i].fd = -1;
        }
        glowa[gosc][p] = ogon[gosc][p] = NIC;
    }
}

int plot_deskryptory(struct pollfd *p, int maks)
{
    int n = 0;
    kolejki();
    for (int i = 0; i < (int)K1_POSR_PLOTY_MAKS && n < maks; i++)
        if (czeka[i].zajety && glowa[czeka[i].gosc][czeka[i].pierscien] == i)
            p[n++] = (struct pollfd){ czeka[i].fd, POLLIN, 0 };
    return n;
}

void plot_gotowe(const struct pollfd *p, int n)
{
    for (int j = 0; j < n; j++) {
        if (!(p[j].revents & (POLLIN | POLLERR | POLLHUP | POLLNVAL)))
            continue;
        for (int i = 0; i < (int)K1_POSR_PLOTY_MAKS; i++)
            if (czeka[i].zajety && czeka[i].fd == p[j].fd) {
                if (rodzina->winny(czeka[i].gosc, czeka[i].ctx)) {
                    rodzina->zawieszony(czeka[i].gosc, czeka[i].ctx);
                    zawieszona = 1;
                }
                zdejmij(czeka[i].gosc, czeka[i].pierscien);
                break;
            }
    }
}
