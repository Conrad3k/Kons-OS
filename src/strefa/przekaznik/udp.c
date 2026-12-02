/* K1 przekaznik — the zone's datagrams (0.14.0 step 4, ADR 0071): voice calls go over UDP, and a program in the zone
 * (Discord's voice) opens its own UDP sockets — it knows no proxy. A zone whose row has K1_ZGODA_ROZMOWY gets from gosc
 * a card, k1udp (TUN, the zone's default route; pakiety.h): every IPv4 packet the zone sends out arrives here. A UDP
 * datagram goes to the VMM as a frame (k1_udp_strefy.h) on one vsock connection to its port K1_UDP_PORT; the VMM asks
 * nadzorca for a socket of that flow (the row, D3, limits) and sends it on. The answers come back as frames and leave
 * here as IPv4 packets to the zone. Everything that is not UDP (TCP — programs use the SOCKS5 and HTTP ports) and every
 * flow K1 refuses gets an ICMP error at once: the program sees "unreachable", it does not wait. When K1 refuses the
 * port itself (a zone without the permission: never here, gosc makes the card only with it) every datagram gets the same
 * error. Datagrams are allowed to be lost: a full buffer drops the new one, counted. Our code, static with musl. */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <linux/vm_sockets.h>

#include "k1_udp_strefy.h"
#include "pakiety.h"
#include "udp.h"

#define TAG "K1-PRZEKAZNIK"
#define NA_RAZ 64 /* packets of the card at one turn (the others wait in the kernel) */

static struct {
    int tun, v, laczy, odmowa; /* odmowa: K1 refused the port (or broke its rules) — ICMP for every datagram */
    uint8_t wy[K1_UDP_BUFOR];  /* frames for the VMM, whole, in order */
    size_t wy_n;
    uint8_t we[K1_UDP_RAMKA_MAKS]; /* the VMM's bytes not yet a whole frame */
    size_t we_n;
    unsigned long wyslane, odebrane, odmowy, utracone, zle, icmp;
    unsigned long zgloszone; /* wyslane + odebrane at the last counters' line */
    time_t ostatnio;
} u = { .tun = -1, .v = -1 };

static void loguj(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void loguj(const char *fmt, ...)
{
    char b[160];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    dprintf(2, TAG ": %s\n", b);
}

static void koniec_portu(const char *dlaczego)
{
    if (u.v >= 0)
        close(u.v);
    u.v = -1, u.laczy = 0, u.odmowa = 1, u.wy_n = u.we_n = 0;
    loguj("rozmowy: %s — każdy datagram dostaje odmowę (wysłane %lu, odebrane %lu)", dlaczego, u.wyslane, u.odebrane);
}

void udp_start(int tun)
{
    struct sockaddr_vm a = { .svm_family = AF_VSOCK, .svm_cid = VMADDR_CID_HOST, .svm_port = K1_UDP_PORT };
    u.tun = tun;
    u.v = socket(AF_VSOCK, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (u.v < 0 || (connect(u.v, (struct sockaddr *)&a, sizeof a) != 0 && errno != EINPROGRESS)) {
        koniec_portu("port UDP K1 niedostępny");
        return;
    }
    u.laczy = 1;
}

/* Room in the buffer for the VMM for one more whole frame (else the card's packets wait in the zone's kernel). */
static int miejsce(void)
{
    return u.odmowa || sizeof u.wy - u.wy_n >= K1_UDP_RAMKA_MAKS;
}

void udp_deskryptory(struct pollfd *p)
{
    p[0] = (struct pollfd){ miejsce() ? u.tun : -1, POLLIN, 0 };
    p[1] = (struct pollfd){ u.v, (short)(u.laczy || u.wy_n > 0 ? POLLOUT : 0) | (u.laczy ? 0 : POLLIN), 0 };
}

static void do_karty(const uint8_t *b, size_t n)
{
    if (n > 0 && write(u.tun, b, n) != (ssize_t)n)
        u.utracone++;
}

static void odmowa(const uint8_t *p, size_t n)
{
    uint8_t b[PAKIET_ICMP_MAKS];
    size_t d = pakiet_icmp_odmowa(b, sizeof b, p, n);
    u.icmp += d > 0;
    do_karty(b, d);
}

/* One packet the zone sent out through k1udp. */
static void z_karty(const uint8_t *p, size_t n)
{
    struct pakiet_udp d;
    struct k1_udp_ramka r;
    int w = pakiet_rozbierz(p, n, &d);
    size_t z;
    if (w == PAKIET_ZLY) {
        u.zle++;
        return;
    }
    if (w == PAKIET_INNY || u.odmowa) {
        odmowa(p, n);
        return;
    }
    r = (struct k1_udp_ramka){ K1_UDP_DANE, d.cel, d.port_celu, d.port_zrodla, d.dane, d.dl };
    z = k1_udp_zapisz(&r, u.wy + u.wy_n, sizeof u.wy - u.wy_n);
    if (z == 0) {
        u.utracone += d.dl <= K1_UDP_DANE_MAKS; /* no room: lost as on a busy network */
        u.zle += d.dl > K1_UDP_DANE_MAKS;
        return;
    }
    u.wy_n += z;
    u.wyslane++;
}

/* The VMM's frames: datagrams for the zone, refused flows. */
static void ramki(void)
{
    size_t od = 0;
    for (;;) {
        struct k1_udp_ramka r;
        uint8_t b[28 + K1_UDP_DANE_MAKS];
        int w = k1_udp_czytaj(u.we + od, u.we_n - od, 0, &r);
        if (w < 0) {
            koniec_portu("zła ramka od K1");
            return;
        }
        if (w == 0)
            break;
        od += (size_t)w;
        if (r.typ == K1_UDP_DANE) {
            struct pakiet_udp d = { r.adres, PAKIET_ADRES_GOSCIA, r.port, r.nasz, r.dane, r.dl };
            u.odebrane++;
            do_karty(b, pakiet_udp_zbuduj(b, sizeof b, &d));
        } else {
            u.odmowy++;
            u.icmp++;
            do_karty(b, pakiet_icmp_odmowa_udp(b, sizeof b, r.adres, r.port, r.nasz));
        }
    }
    memmove(u.we, u.we + od, u.we_n - od);
    u.we_n -= od;
}

/* The counters' line at most every 10 s, when something moved (numbers only). */
static void liczniki(void)
{
    time_t t = time(NULL);
    if (u.wyslane + u.odebrane == u.zgloszone || t - u.ostatnio < 10)
        return;
    u.ostatnio = t, u.zgloszone = u.wyslane + u.odebrane;
    loguj("rozmowy: datagramy wysłane %lu, odebrane %lu, odmowy %lu, utracone %lu, złe pakiety %lu, ICMP %lu", u.wyslane,
          u.odebrane, u.odmowy, u.utracone, u.zle, u.icmp);
}

void udp_obsluz(const struct pollfd *p)
{
    liczniki();
    if (u.tun >= 0 && (p[0].revents & POLLIN))
        for (int i = 0; i < NA_RAZ && miejsce(); i++) {
            uint8_t b[K1_UDP_MTU + 64];
            ssize_t r = read(u.tun, b, sizeof b);
            if (r <= 0)
                break;
            z_karty(b, (size_t)r);
        }
    if (u.v < 0)
        return;
    if (u.laczy && (p[1].revents & (POLLOUT | POLLERR | POLLHUP))) {
        int e = 0;
        socklen_t l = sizeof e;
        if (getsockopt(u.v, SOL_SOCKET, SO_ERROR, &e, &l) != 0 || e != 0) {
            koniec_portu("K1 nie daje tej strefie UDP");
            return;
        }
        u.laczy = 0;
        loguj("rozmowy: port UDP K1 gotowy");
    }
    if (u.laczy)
        return;
    if (u.wy_n > 0 && (p[1].revents & POLLOUT)) {
        ssize_t r = write(u.v, u.wy, u.wy_n);
        if (r > 0) {
            memmove(u.wy, u.wy + r, u.wy_n - (size_t)r);
            u.wy_n -= (size_t)r;
        } else if (r < 0 && errno != EAGAIN && errno != EINTR) {
            koniec_portu("port UDP K1 zamknięty");
            return;
        }
    }
    if (p[1].revents & (POLLIN | POLLHUP | POLLERR)) {
        ssize_t r = read(u.v, u.we + u.we_n, sizeof u.we - u.we_n);
        if (r <= 0 && !(r < 0 && (errno == EAGAIN || errno == EINTR))) {
            koniec_portu("port UDP K1 zamknięty");
            return;
        }
        if (r > 0) {
            u.we_n += (size_t)r;
            ramki();
        }
    }
}
