/* K1 przekaznik — the zone's datagrams (0.14.0 step 4, ADR 0071): voice calls go over UDP, and a program in the zone
 * (Discord's voice) opens its own UDP sockets — it knows no proxy. A zone whose row has K1_ZGODA_ROZMOWY gets from gosc
 * a card, k1udp (TUN, the zone's default route; pakiety.h): every IPv4 packet the zone sends out arrives here. A UDP
 * datagram goes to the VMM as a frame (k1_udp_strefy.h) on one vsock connection to its port K1_UDP_PORT; the VMM asks
 * nadzorca for a socket of that flow (the row, D3, limits) and sends it on. The answers come back as frames and leave
 * here as IPv4 packets to the zone. Everything that is not UDP (TCP — programs use the SOCKS5 and HTTP ports) and every
 * flow K1 refuses gets an ICMP error at once: the program sees "unreachable", it does not wait. When K1 refuses the
 * port itself (a zone without the permission: never here, gosc makes the card only with it) every datagram gets the same
 * error. 0.15.0: the port is never given up — when it ends (a bad frame, K1 closed it), the relay connects again after
 * PONOW_MS (doubling up to PONOW_MAKS_MS while it keeps ending soon); meanwhile the datagrams are lost, as on a busy
 * network, so a call (Discord) goes on after the pause instead of hearing "unreachable" until the zone ends. Until
 * 0.14.8 one end of the port refused every datagram for good: the call ended with "Rozłączono" and never came back.
 * Datagrams are allowed to be lost: a full buffer drops the new one, counted. Our code, static with musl. */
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
#define PONOW_MS 1000        /* the port ended: connect again after this long… */
#define PONOW_MAKS_MS 30000  /* …doubled while it keeps ending within ZYL_MS of being ready, up to this */
#define ZYL_MS 30000

static struct {
    int tun, v, laczy, odmowa; /* odmowa: K1 refused the port — ICMP for every datagram until it gives it */
    long long ponow_o, ponow_co, gotowy_o; /* ms: when to connect again, the pause, when the port was last ready */
    uint8_t wy[K1_UDP_BUFOR];  /* frames for the VMM, whole, in order */
    size_t wy_n;
    uint8_t we[K1_UDP_RAMKA_MAKS]; /* the VMM's bytes not yet a whole frame */
    size_t we_n;
    unsigned long wyslane, odebrane, odmowy, utracone, zle, icmp;
    unsigned long zgloszone; /* wyslane + odebrane at the last counters' line */
    time_t ostatnio;
} u = { .tun = -1, .v = -1 };

static long long teraz_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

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

/* The port ended; odmowa_k1: K1 refused it (ICMP for every datagram until it gives it), else datagrams are lost. */
static void koniec_portu(const char *dlaczego, int odmowa_k1)
{
    long long t = teraz_ms();
    if (u.v >= 0)
        close(u.v);
    u.v = -1, u.laczy = 0, u.odmowa = odmowa_k1, u.wy_n = u.we_n = 0;
    if (u.gotowy_o > 0 && t - u.gotowy_o >= ZYL_MS)
        u.ponow_co = 0; /* it worked a while: a short pause again */
    u.gotowy_o = 0;
    u.ponow_co = u.ponow_co == 0 ? PONOW_MS : u.ponow_co * 2 > PONOW_MAKS_MS ? PONOW_MAKS_MS : u.ponow_co * 2;
    u.ponow_o = t + u.ponow_co;
    loguj("rozmowy: %s — ponowię za %lld s%s (wysłane %lu, odebrane %lu)", dlaczego, (u.ponow_co + 999) / 1000,
          odmowa_k1 ? ", do tego czasu odmowa każdemu datagramowi" : "", u.wyslane, u.odebrane);
}

static void polacz(void)
{
    struct sockaddr_vm a = { .svm_family = AF_VSOCK, .svm_cid = VMADDR_CID_HOST, .svm_port = K1_UDP_PORT };
    u.v = socket(AF_VSOCK, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (u.v < 0 || (connect(u.v, (struct sockaddr *)&a, sizeof a) != 0 && errno != EINPROGRESS)) {
        koniec_portu("port UDP K1 niedostępny", 1);
        return;
    }
    u.laczy = 1;
}

void udp_start(int tun)
{
    u.tun = tun;
    polacz();
}

/* Room in the buffer for the VMM for one more whole frame (else the card's packets wait in the zone's kernel). */
static int miejsce(void)
{
    return u.odmowa || sizeof u.wy - u.wy_n >= K1_UDP_RAMKA_MAKS;
}

int udp_deskryptory(struct pollfd *p)
{
    long long d;
    p[0] = (struct pollfd){ miejsce() ? u.tun : -1, POLLIN, 0 };
    p[1] = (struct pollfd){ u.v, (short)(u.laczy || u.wy_n > 0 ? POLLOUT : 0) | (u.laczy ? 0 : POLLIN), 0 };
    if (u.v >= 0)
        return -1;
    d = u.ponow_o - teraz_ms();
    return d <= 0 ? 0 : d > PONOW_MAKS_MS ? PONOW_MAKS_MS : (int)d;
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
    if (u.v < 0) { /* the port connects again soon: lost, as on a busy network */
        u.utracone++;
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
        if (w < 0) { /* the header's type and length only (never the address: invariant 8) */
            char b2[64];
            snprintf(b2, sizeof b2, "zła ramka od K1 (typ %u, długość %u)", (unsigned)(u.we[od] | u.we[od + 1] << 8),
                     (unsigned)(u.we[od + 2] | u.we[od + 3] << 8));
            koniec_portu(b2, 0);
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
    if (u.v < 0 && u.tun >= 0 && teraz_ms() >= u.ponow_o)
        polacz();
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
            koniec_portu("K1 nie daje tej strefie UDP", 1);
            return;
        }
        u.laczy = 0, u.odmowa = 0;
        u.gotowy_o = teraz_ms();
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
            koniec_portu("port UDP K1 zamknięty", 0);
            return;
        }
    }
    if (p[1].revents & (POLLIN | POLLHUP | POLLERR)) {
        ssize_t r = read(u.v, u.we + u.we_n, sizeof u.we - u.we_n);
        if (r <= 0 && !(r < 0 && (errno == EAGAIN || errno == EINTR))) {
            koniec_portu("port UDP K1 zamknięty", 0);
            return;
        }
        if (r > 0) {
            u.we_n += (size_t)r;
            ramki();
        }
    }
}
