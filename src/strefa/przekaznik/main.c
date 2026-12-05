/* K1 przekaznik — the relay of a zone (0.10.0 step 2, ADR 0043 T9): runs INSIDE the micro machine (started by gosc),
 * not in K1. The browser speaks SOCKS5 to 127.0.0.1:1080 (its locked settings, strefy/przegladarka/k1.js); every
 * connection it opens there becomes one vsock connection to the VMM (host, port 2), which hands it to the zone's
 * lacznik in K1. The relay reads nothing of what passes: SOCKS5 is checked by lacznik, the data is the browser's own
 * (mostly TLS). The zone has no network card and no address — this is its only way out. Our code, static with musl and
 * the flags of SPEC §11. Part of Raptor Bridge (docs/komponenty/raptor-bridge.md). The vsock connection is made without
 * waiting (0.10.5 step 5, S36): a slow answer of the VMM used to stop every other connection for up to 2 s.
 * 0.14.0 step 3 (ADR 0070): also HTTP CONNECT on 127.0.0.1:1081 (Discord's updater knows no SOCKS5): the request is read
 * here (http.c) and sent on as the same SOCKS5 request — K1's lacznik checks it as every other; after its answer the
 * client hears "200 Connection established" (or 502) and the bytes pass as through the SOCKS5 port.
 * 0.14.0 step 4 (ADR 0071): with the argument "udp" also the zone's datagrams — the card k1udp on fd 3 (udp.c). */
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <linux/vm_sockets.h>

#include "http.h"
#include "udp.h"

#define TAG "K1-PRZEKAZNIK"
#define PORT_SOCKS 1080
#define PORT_HTTP 1081  /* 0.14.0 step 3: HTTP CONNECT */
#define PORT_POLACZEN 2 /* the VMM's port for connections (src/strefa/vsock.c) */
#define POLACZENIA_MAKS 128
#define BUFOR 16384

struct kierunek {
    int z, do_;          /* read from z, write to do_ */
    char b[BUFOR];
    size_t n, od;
    int koniec;          /* z gave EOF */
};
/* An HTTP CONNECT connection before its bytes pass: its request, then the SOCKS5 greeting's and request's answers */
enum { H_BRAK = 0, H_ZADANIE, H_METODA, H_ODPOWIEDZ };
struct polaczenie {
    int uzyte, laczy;     /* laczy: the vsock connection not yet made (nothing is read or written until it is) */
    int http;             /* H_*: H_BRAK — the bytes pass (SOCKS5, or HTTP after its answer) */
    struct kierunek k[2]; /* 0: browser → VMM, 1: VMM → browser */
    char we[HTTP_NAGLOWEK_MAKS]; /* the HTTP request, then the SOCKS5 answers (b) */
    size_t wn;
    char host[HTTP_HOST_MAKS + 1];
    uint16_t port;
};
static struct polaczenie pol[POLACZENIA_MAKS];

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

static int nasluch(int port)
{
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port),
                             .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    int on = 1, fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) != 0 ||
        bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || listen(fd, 64) != 0) {
        loguj("127.0.0.1:%d: %s", port, strerror(errno));
        if (fd >= 0)
            close(fd);
        return -1;
    }
    return fd;
}

static int do_vmm(void)
{
    struct sockaddr_vm a = { .svm_family = AF_VSOCK, .svm_cid = VMADDR_CID_HOST, .svm_port = PORT_POLACZEN };
    int fd = socket(AF_VSOCK, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0 || (connect(fd, (struct sockaddr *)&a, sizeof a) != 0 && errno != EINPROGRESS)) {
        if (fd >= 0)
            close(fd);
        return -1;
    }
    return fd;
}

static void zamknij(struct polaczenie *p)
{
    close(p->k[0].z);
    close(p->k[1].z);
    memset(p, 0, sizeof *p);
}

static void przyjmij(int g, int http)
{
    int i, s = accept4(g, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC), v;
    if (s < 0)
        return;
    for (i = 0; i < POLACZENIA_MAKS && pol[i].uzyte; i++)
        ;
    if (i == POLACZENIA_MAKS || (v = do_vmm()) < 0) {
        close(s); /* the browser sees the connection refused */
        return;
    }
    memset(&pol[i], 0, sizeof pol[i]);
    pol[i].uzyte = 1;
    pol[i].laczy = 1;
    pol[i].http = http ? H_ZADANIE : H_BRAK;
    pol[i].k[0].z = s, pol[i].k[0].do_ = v;
    pol[i].k[1].z = v, pol[i].k[1].do_ = s;
}

/* One direction: read when the buffer is empty, write what is in it; -1: the connection ends. */
static int przepchnij(struct kierunek *k, short we, short wy)
{
    if (k->n == 0 && !k->koniec && (we & (POLLIN | POLLHUP))) {
        ssize_t r = read(k->z, k->b, sizeof k->b);
        if (r > 0)
            k->n = (size_t)r, k->od = 0;
        else if (r == 0 || (errno != EAGAIN && errno != EINTR)) {
            k->koniec = 1;
            shutdown(k->do_, SHUT_WR);
        }
    }
    if (k->n > 0 && (wy & POLLOUT || k->od == 0)) {
        ssize_t r = write(k->do_, k->b + k->od, k->n);
        if (r > 0)
            k->od += (size_t)r, k->n -= (size_t)r;
        else if (r < 0 && errno != EAGAIN && errno != EINTR)
            return -1;
    }
    return 0;
}

/* HTTP CONNECT (0.14.0 step 3): the client gets `t` and the connection ends */
static void http_koniec(struct polaczenie *c, const char *t)
{
    if (write(c->k[0].z, t, strlen(t)) < 0)
        loguj("http: odpowiedź nie wysłana");
    zamknij(c);
}

static int wyslij(int fd, const void *b, size_t n)
{
    return write(fd, b, n) == (ssize_t)n ? 0 : -1; /* a few bytes into an empty socket: whole, or the connection is gone */
}

/* One step of an HTTP connection before its bytes pass; `a`, `b`: what poll said of the client and of the VMM. */
static void http_krok(struct polaczenie *c, short a, short b)
{
    ssize_t r;
    int n;
    if (c->http == H_ZADANIE && (a & (POLLIN | POLLHUP))) {
        r = read(c->k[0].z, c->we + c->wn, sizeof c->we - c->wn);
        if (r <= 0 && !(r < 0 && errno == EAGAIN)) {
            zamknij(c);
            return;
        }
        c->wn += r > 0 ? (size_t)r : 0;
        n = http_connect(c->we, c->wn, c->host, &c->port);
        if (n < 0) {
            http_koniec(c, "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n");
            return;
        }
        if (n > 0) { /* bytes after the request (a client that did not wait): they go after the answer */
            memcpy(c->k[0].b, c->we + n, c->wn - (size_t)n);
            c->k[0].n = c->wn - (size_t)n, c->k[0].od = 0;
            c->wn = 0;
            c->http = H_METODA;
            if (!c->laczy && wyslij(c->k[1].z, "\x05\x01\x00", 3) != 0)
                zamknij(c);
        }
        return;
    }
    if (c->http == H_ZADANIE || !(b & (POLLIN | POLLHUP)))
        return;
    r = read(c->k[1].z, c->we + c->wn, sizeof c->we - c->wn);
    if (r <= 0 && !(r < 0 && errno == EAGAIN)) {
        http_koniec(c, "HTTP/1.1 502 Bad Gateway\r\nConnection: close\r\n\r\n");
        return;
    }
    c->wn += r > 0 ? (size_t)r : 0;
    if (c->http == H_METODA) {
        uint8_t p[7 + HTTP_HOST_MAKS];
        if (c->wn < 2)
            return;
        if (c->we[0] != 5 || c->we[1] != 0 || wyslij(c->k[1].z, p, http_socks_prosba(c->host, c->port, p)) != 0) {
            http_koniec(c, "HTTP/1.1 502 Bad Gateway\r\nConnection: close\r\n\r\n");
            return;
        }
        memmove(c->we, c->we + 2, c->wn - 2);
        c->wn -= 2;
        c->http = H_ODPOWIEDZ;
    }
    n = http_socks_odpowiedz((const uint8_t *)c->we, c->wn);
    if (n < 0) { /* K1 refused (the zone's permissions, D3) or could not reach it */
        http_koniec(c, "HTTP/1.1 502 Bad Gateway\r\nConnection: close\r\n\r\n");
        return;
    }
    if (n == 0)
        return;
    if (wyslij(c->k[0].z, "HTTP/1.1 200 Connection established\r\n\r\n", 39) != 0) {
        zamknij(c);
        return;
    }
    memcpy(c->k[1].b, c->we + n, c->wn - (size_t)n); /* the first bytes of the server, if they came with the answer */
    c->k[1].n = c->wn - (size_t)n, c->k[1].od = 0;
    c->http = H_BRAK;
}

/* One connection's turn: `a`, `b` — what poll said of the client and of the VMM. */
static void krok(struct polaczenie *c, short a, short b)
{
    if (c->laczy && c->http == H_ZADANIE && (a & (POLLIN | POLLHUP))) {
        http_krok(c, a, 0);
        if (!c->uzyte)
            return;
    }
    if (c->laczy) {
        int e = 0;
        socklen_t l = sizeof e;
        if (!(b & (POLLOUT | POLLERR | POLLHUP)) && !(a & (POLLERR | POLLHUP)))
            return;
        if ((a & (POLLERR | POLLHUP)) || getsockopt(c->k[1].z, SOL_SOCKET, SO_ERROR, &e, &l) != 0 || e != 0) {
            zamknij(c); /* the VMM refused (all its places taken): the browser sees the connection end */
            return;
        }
        c->laczy = 0;
        if (c->http == H_METODA && wyslij(c->k[1].z, "\x05\x01\x00", 3) != 0) /* the request came first */
            zamknij(c);
        return;
    }
    if (c->http != H_BRAK) {
        http_krok(c, a, b);
        return;
    }
    if (przepchnij(&c->k[0], a, b) != 0 || przepchnij(&c->k[1], b, a) != 0 ||
        (c->k[0].koniec && c->k[1].koniec && c->k[0].n == 0 && c->k[1].n == 0) || ((a | b) & POLLERR))
        zamknij(c);
}

int main(int argc, char **argv)
{
    int g = nasluch(PORT_SOCKS), h = nasluch(PORT_HTTP), i, udp = argc > 1 && strcmp(argv[1], "udp") == 0;
    signal(SIGPIPE, SIG_IGN);
    if (g < 0)
        return 1;
    if (udp)
        udp_start(3); /* 0.14.0 step 4: gosc gave the card k1udp */
    loguj("gotowy%s%s", h < 0 ? " (bez HTTP CONNECT)" : "", udp ? ", z UDP" : "");
    for (;;) {
        struct pollfd p[2 + UDP_DESKRYPTORY + 2 * POLACZENIA_MAKS];
        int idx[POLACZENIA_MAKS] = { 0 }, n = 2 + UDP_DESKRYPTORY, czekaj = -1;
        p[0] = (struct pollfd){ g, POLLIN, 0 };
        p[1] = (struct pollfd){ h, POLLIN, 0 }; /* negative: ignored */
        if (udp)
            czekaj = udp_deskryptory(p + 2);
        else
            p[2] = p[3] = (struct pollfd){ -1, 0, 0 };
        for (i = 0; i < POLACZENIA_MAKS; i++) {
            struct polaczenie *c = &pol[i];
            if (!c->uzyte)
                continue;
            idx[i] = n;
            if (c->laczy) { /* only the vsock connection's answer (and an HTTP client's request) */
                p[n++] = (struct pollfd){ c->k[0].z, c->http == H_ZADANIE ? POLLIN : 0, 0 };
                p[n++] = (struct pollfd){ c->k[1].z, POLLOUT, 0 };
                continue;
            }
            if (c->http != H_BRAK) { /* 0.14.0 step 3: the HTTP request, then K1's SOCKS5 answers */
                p[n++] = (struct pollfd){ c->k[0].z, c->http == H_ZADANIE ? POLLIN : 0, 0 };
                p[n++] = (struct pollfd){ c->k[1].z, c->http == H_ZADANIE ? 0 : POLLIN, 0 };
                continue;
            }
            p[n++] = (struct pollfd){ c->k[0].z, (short)((c->k[0].n == 0 && !c->k[0].koniec ? POLLIN : 0) |
                                                         (c->k[1].n > 0 ? POLLOUT : 0)), 0 };
            p[n++] = (struct pollfd){ c->k[1].z, (short)((c->k[1].n == 0 && !c->k[1].koniec ? POLLIN : 0) |
                                                         (c->k[0].n > 0 ? POLLOUT : 0)), 0 };
        }
        if (poll(p, (nfds_t)n, czekaj) < 0 && errno != EINTR)
            return 1;
        if (p[0].revents & POLLIN)
            przyjmij(g, 0);
        if (p[1].revents & POLLIN)
            przyjmij(h, 1);
        if (udp)
            udp_obsluz(p + 2);
        for (i = 0; i < POLACZENIA_MAKS; i++) {
            struct polaczenie *c = &pol[i];
            short a, b;
            if (!c->uzyte || idx[i] == 0)
                continue;
            a = p[idx[i]].revents, b = p[idx[i] + 1].revents;
            krok(c, a, b);
        }
    }
}
