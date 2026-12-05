/* K1 posrednik — what goes to the client (0.16.5, the GPU report K1, W2). The channel to the VMM is a socket with a
 * limited buffer, and the VMM does not always read at once (its thread is busy with the guest's queue): a full buffer
 * (EAGAIN) used to drop the message — a lost POSR_PLOT_GOTOWY left the guest waiting for its fence forever. Now what
 * the socket does not take waits here, in order, and goes when it has room (POLLOUT in main.c's loop); a full queue
 * here makes the broker wait for the client (it reads: the VMM drains the broker while it waits to send — gpu_lacze.c).
 * A file descriptor sent with a message is copied into the queue (the caller closes its own). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "posrednik.h"

#define KOLEJKA 1024u

static struct {
    struct k1_komunikat k;
    int fd;
} kolejka[KOLEJKA];
static uint32_t poczatek, ile;
static int padl; /* the client is gone (not a full buffer): nothing more is sent */
unsigned long wysylka_czekala, wysylka_najwiecej;

static int jedna(const struct k1_komunikat *k, int fd)
{
    if (k1_kanal_wyslij(FD_KLIENT, k, sizeof *k, fd) == 0)
        return 0;
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS)
        return 1;
    if (!padl)
        k1_log(TAG, "wysłanie do klienta nieudane: %s", strerror(errno));
    padl = 1;
    return -1;
}

static void miejsce(void)
{
    struct pollfd p = { FD_KLIENT, POLLOUT, 0 };
    wysylka_czekala++;
    if (poll(&p, 1, -1) < 0 && errno != EINTR)
        k1_koniec(TAG, "poll wysyłki: %s", strerror(errno));
}

/* Sends what waits, in order; czekaj: until all of it went (waits for room). */
void wysylka_pchnij(int czekaj)
{
    while (ile > 0 && !padl) {
        if (jedna(&kolejka[poczatek].k, kolejka[poczatek].fd) == 1) {
            if (!czekaj)
                return;
            miejsce();
            continue;
        }
        if (kolejka[poczatek].fd >= 0)
            close(kolejka[poczatek].fd);
        poczatek = (poczatek + 1) % KOLEJKA, ile--;
    }
    while (padl && ile > 0) { /* the client is gone: what waited goes nowhere */
        if (kolejka[poczatek].fd >= 0)
            close(kolejka[poczatek].fd);
        poczatek = (poczatek + 1) % KOLEJKA, ile--;
    }
}

int wysylka_czeka(void)
{
    return ile > 0 && !padl;
}

void wyslij(struct k1_komunikat k, int fd)
{
    uint32_t i;
    if (padl || (ile == 0 && jedna(&k, fd) != 1))
        return; /* sent, or the client is gone */
    if (ile == KOLEJKA)
        wysylka_pchnij(1);
    if (padl)
        return;
    i = (poczatek + ile) % KOLEJKA;
    kolejka[i].k = k;
    kolejka[i].fd = fd >= 0 ? fcntl(fd, F_DUPFD_CLOEXEC, 0) : -1;
    if (fd >= 0 && kolejka[i].fd < 0) { /* no fd for the copy: the queue sent first, then this one now */
        wysylka_pchnij(1);
        while (!padl && jedna(&k, fd) == 1)
            miejsce();
        return;
    }
    ile++;
    if (ile > wysylka_najwiecej)
        wysylka_najwiecej = ile;
}
