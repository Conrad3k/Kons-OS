/* K1 gosc — UDP in the test of Raptor Bridge (0.14.0 step 4, ADR 0071; TRYB_MOST, the test image only): the test zone's
 * row has K1_ZGODA_ROZMOWY, so it has the card k1udp (rozmowy.c) and the relay passes its datagrams. The test server on
 * QEMU's router (scripts/test-most.sh, 10.0.2.2:MOST_PORT_UDP) sends every datagram back. Checked: first the UDP port
 * itself, without the relay — a frame against the rules closes the connection, a good one comes back; then through the
 * card as a program would: echoes of 1…1472 bytes, 8 flows at once, refusals — an address of the home network (D3,
 * nadzorca) and TCP past the relay (the relay's ICMP) end in "unreachable" at once; more flows than places — 32 echo,
 * the rest are refused. Counts only in the log. */
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <linux/vm_sockets.h>

#include "gosc.h"
#include "k1_komunikat.h"
#include "k1_udp_strefy.h"
#include "most.h"

#define MOST_PORT_UDP 8791
#define FLOWS 40
#define CZEKAJ_MS 15000 /* under emulation the first datagram of a flow waits for nadzorca's socket */

static unsigned do_serwera; /* datagrams that should have reached the server */

static int gniazdo(uint32_t adres, uint16_t port, int typ)
{
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(adres) };
    int fd = socket(AF_INET, typ | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd >= 0 && connect(fd, (struct sockaddr *)&a, sizeof a) != 0 && errno != EINPROGRESS) {
        close(fd);
        return -1;
    }
    return fd;
}

/* Datagram i of n bytes: its first byte says which (i mod 256), the rest the pattern from that byte — the check reads
 * the same byte back. */
static void wypelnij(uint8_t *b, size_t n, unsigned i)
{
    for (size_t j = 0; j < n; j++)
        b[j] = j == 0 ? (uint8_t)i : most_wzor(j + (i & 255u));
}

/* Waits on fds[0..n) for `ile[k]` echoes each (or an error): wynik[k] = echoes right, -errno at an error. */
static void czekaj(const int *fds, int n, const int *ile, const size_t *dl, int *wynik)
{
    double koniec = most_teraz() + CZEKAJ_MS / 1000.0;
    int zostalo = n;
    for (int k = 0; k < n; k++)
        wynik[k] = 0;
    while (zostalo > 0 && most_teraz() < koniec) {
        struct pollfd p[FLOWS];
        for (int k = 0; k < n; k++)
            p[k] = (struct pollfd){ wynik[k] < 0 || wynik[k] >= ile[k] ? -1 : fds[k], POLLIN, 0 };
        if (poll(p, (nfds_t)n, 200) < 0)
            break;
        for (int k = 0; k < n; k++) {
            uint8_t b[K1_UDP_DANE_MAKS + 1], w[K1_UDP_DANE_MAKS];
            ssize_t r;
            if (!(p[k].revents & (POLLIN | POLLERR)))
                continue;
            r = recv(fds[k], b, sizeof b, 0);
            if (r < 0) {
                wynik[k] = -errno, zostalo--;
                continue;
            }
            wypelnij(w, dl[k], b[0]);
            if ((size_t)r == dl[k] && memcmp(b, w, dl[k]) == 0 && ++wynik[k] == ile[k])
                zostalo--;
        }
    }
}

/* The UDP port without the relay: a bad frame closes it; a good frame comes back as DANE from the server. */
int most_udp_surowo(void)
{
    struct sockaddr_vm v = { .svm_family = AF_VSOCK, .svm_cid = VMADDR_CID_HOST, .svm_port = K1_UDP_PORT };
    static const uint8_t zla[K1_UDP_NAGLOWEK] = { 7, 0, 1, 0, 2, 2, 0, 10, 0x57, 0x22, 1, 0 };
    uint8_t b[64], o[64];
    struct k1_udp_ramka r = { K1_UDP_DANE, MOST_ROUTER, MOST_PORT_UDP, 4242, (const uint8_t *)"\x05surowo", 7 };
    struct pollfd p;
    int zamknieta = 0, echo = 0, fd = socket(AF_VSOCK, SOCK_STREAM | SOCK_CLOEXEC, 0);
    size_t n = 0;
    if (fd >= 0 && connect(fd, (struct sockaddr *)&v, sizeof v) == 0 && write(fd, zla, sizeof zla) == sizeof zla) {
        p = (struct pollfd){ fd, POLLIN, 0 };
        zamknieta = poll(&p, 1, 10000) == 1 && read(fd, b, sizeof b) <= 0;
    }
    if (fd >= 0)
        close(fd);
    fd = socket(AF_VSOCK, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd >= 0 && connect(fd, (struct sockaddr *)&v, sizeof v) == 0 &&
        write(fd, b, k1_udp_zapisz(&r, b, sizeof b)) == K1_UDP_NAGLOWEK + 7) {
        struct k1_udp_ramka w;
        double koniec = most_teraz() + CZEKAJ_MS / 1000.0;
        do_serwera++;
        while (most_teraz() < koniec && k1_udp_czytaj(o, n, 0, &w) == 0) {
            ssize_t c;
            p = (struct pollfd){ fd, POLLIN, 0 };
            if (poll(&p, 1, 500) == 1 && (c = read(fd, o + n, sizeof o - n)) > 0)
                n += (size_t)c;
        }
        echo = k1_udp_czytaj(o, n, 0, &w) > 0 && w.typ == K1_UDP_DANE && w.adres == MOST_ROUTER &&
               w.port == MOST_PORT_UDP && w.nasz == 4242 && w.dl == 7 && memcmp(w.dane, r.dane, 7) == 0;
    }
    if (fd >= 0)
        close(fd);
    loguj("most: port UDP wprost: zła ramka — %s, dobra ramka — %s", zamknieta ? "połączenie zamknięte" : "BŁĄD",
          echo ? "echo" : "BŁĄD");
    return zamknieta && echo;
}

/* Datagrams od..do-1 of each flow fds[0..n) that is still fine (wynik[k] >= 0). */
static void wyslij(const int *fds, int n, int od, int do_, const size_t *dl, const int *wynik)
{
    for (int k = 0; k < n; k++)
        for (int i = od; i < do_ && fds[k] >= 0 && wynik[k] >= 0; i++) {
            uint8_t b[K1_UDP_DANE_MAKS];
            wypelnij(b, dl[k], (unsigned)(k * 31 + i));
            do_serwera += send(fds[k], b, dl[k], 0) == (ssize_t)dl[k];
        }
}

/* n flows to the server, `ile_kazdy` datagrams of `dl[k]` bytes each — the first alone (as a program starting a call:
 * K1 opens the flow's socket meanwhile), then the rest at once; how many flows got all their echoes. */
static int echa(int n, int ile_kazdy, const size_t *dl, int *wynik)
{
    int fds[FLOWS], ile[FLOWS], drugie[FLOWS], dobre = 0;
    for (int k = 0; k < n; k++)
        fds[k] = gniazdo(MOST_ROUTER, MOST_PORT_UDP, SOCK_DGRAM), ile[k] = 1, wynik[k] = 0;
    wyslij(fds, n, 0, 1, dl, wynik);
    czekaj(fds, n, ile, dl, wynik);
    if (ile_kazdy > 1) {
        for (int k = 0; k < n; k++)
            ile[k] = ile_kazdy - 1;
        wyslij(fds, n, 1, ile_kazdy, dl, wynik);
        czekaj(fds, n, ile, dl, drugie);
        for (int k = 0; k < n; k++)
            wynik[k] = wynik[k] < 0 ? wynik[k] : drugie[k] < 0 ? drugie[k] : wynik[k] + drugie[k];
    }
    for (int k = 0; k < n; k++)
        dobre += wynik[k] == ile_kazdy;
    if (dobre < n) { /* late or lost: what comes in another wait (the log tells which) */
        int pozne = 0;
        for (int k = 0; k < n; k++)
            ile[k] = wynik[k] == 0 ? 1 : 0;
        czekaj(fds, n, ile, dl, drugie);
        for (int k = 0; k < n; k++)
            pozne += ile[k] && drugie[k] == 1;
        loguj("most: UDP bez odpowiedzi w czasie %d, z nich później %d", n - dobre, pozne);
    }
    for (int k = 0; k < n; k++)
        if (fds[k] >= 0)
            close(fds[k]);
    return dobre;
}

/* A datagram to `adres` (or TCP to it): 1 when it ends in "unreachable" (EHOSTUNREACH) within the limit. */
static int odmowa(uint32_t adres, int tcp)
{
    int fd = gniazdo(adres, tcp ? MOST_PORT : MOST_PORT_UDP, tcp ? SOCK_STREAM : SOCK_DGRAM), w = 0, ile = 1;
    size_t dl = 10;
    struct pollfd p = { fd, POLLOUT, 0 };
    uint8_t b[10];
    if (fd < 0)
        return errno == EHOSTUNREACH;
    if (tcp) {
        int e = 0;
        socklen_t l = sizeof e;
        w = poll(&p, 1, CZEKAJ_MS) == 1 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &l) == 0 && e == EHOSTUNREACH;
    } else {
        wypelnij(b, sizeof b, 0);
        if (send(fd, b, sizeof b, 0) == (ssize_t)sizeof b)
            czekaj(&fd, 1, &ile, &dl, &w), w = w == -EHOSTUNREACH;
    }
    close(fd);
    return w;
}

int most_udp(unsigned *odmowy_d3)
{
    static const size_t rozmiary[4] = { 1, 100, 1000, K1_UDP_DANE_MAKS };
    size_t dl[FLOWS];
    int wynik[FLOWS], ok, echo = 0, odm = 0, inne = 0, d3, tcp, dobrze;
    double t = most_teraz();
    ok = echa(4, 1, rozmiary, wynik);
    loguj("most: UDP echo 1…%u B: ok %d/4", K1_UDP_DANE_MAKS, ok);
    dobrze = ok == 4;
    for (int k = 0; k < 8; k++)
        dl[k] = 200 + (size_t)k * 100;
    ok = echa(8, 20, dl, wynik);
    loguj("most: UDP 8 przepływów naraz po 20: ok %d/8", ok);
    dobrze &= ok == 8;
    d3 = odmowa(0x0A00024Du /* 10.0.2.77: the home network */, 0);
    tcp = odmowa(MOST_ROUTER, 1);
    *odmowy_d3 += (unsigned)d3;
    loguj("most: UDP odmowy: sieć domowa %s, TCP z pominięciem przekaźnika %s", d3 ? "tak" : "NIE", tcp ? "tak" : "NIE");
    dobrze &= d3 && tcp;
    poll(NULL, 0, 6000); /* every earlier flow idle long enough to give its place (udp.c: UDP_WOLNY_S) */
    for (int k = 0; k < FLOWS; k++)
        dl[k] = 64;
    echa(FLOWS, 1, dl, wynik);
    for (int k = 0; k < FLOWS; k++)
        echo += wynik[k] == 1, odm += wynik[k] == -EHOSTUNREACH, inne += wynik[k] != 1 && wynik[k] != -EHOSTUNREACH;
    do_serwera -= (unsigned)odm; /* refused by the VMM: never sent */
    loguj("most: UDP więcej przepływów niż miejsc: echo %d, odmowa %d, inne %d (z %d)", echo, odm, inne, FLOWS);
    dobrze &= echo == K1_STREFA_UDP_MAKS && odm == FLOWS - K1_STREFA_UDP_MAKS && inne == 0;
    loguj("most: UDP wynik %s: datagramy do serwera %u (%.1f s)", dobrze ? "OK" : "BŁĄD", do_serwera, most_teraz() - t);
    return dobrze;
}
