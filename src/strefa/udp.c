/* K1 strefa — the zone's UDP port (vsock port K1_UDP_PORT; 0.14.0 step 4, ADR 0071): voice calls. One connection of
 * the relay in the zone (src/strefa/przekaznik/udp.c), and only in a zone whose row has K1_ZGODA_ROZMOWY (any other gets
 * an RST). Its frames (k1_udp_strefy.h) carry datagrams; a FLOW is (the zone's port, the far address, the far port).
 * The first datagram of a flow asks nadzorca for a socket (STREFA_POLACZ c = K1_STREFA_UDP: the row, rule D3, the
 * limit; a UDP socket connected to that address — the kernel takes answers only from it) and waits, with at most
 * UDP_CZEKA others; nadzorca's refusal goes to the zone as ODMOWA. Answers from the socket go back as DANE.
 * Limits: K1_STREFA_UDP_MAKS flows (a new one takes the place of the longest idle — idle at least UDP_WOLNY_S — or is
 * refused), UDP_NA_SEKUNDE datagrams a second each way (more: dropped, counted), K1_UDP_DANE_MAKS bytes each (larger
 * from the network: dropped); a flow idle UDP_ZAPOMNIJ_S ends. A frame against the rules closes the UDP connection
 * (RST; its flows end) — the machine goes on. Datagrams may be lost (full buffers drop them, counted), never reordered
 * within a flow. The log: counts only, never an address or a port (invariant 8); 0.15.0: the counters also every
 * LICZNIKI_S while datagrams move (the report then shows a call that broke off), a bad frame with its type and length.
 * Under mz.zamek: the processor threads (vsock.c) keep the bytes, the main thread (polaczenia.c) does the rest. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "strefa.h"
#include "udp.h"

#define UDP_CZEKA 4          /* datagrams of a new flow waiting for its socket */
#define UDP_WOLNY_S 5.0      /* a flow idle this long may give its place to a new one */
#define UDP_ZAPOMNIJ_S 120.0 /* a flow idle this long ends */
#define UDP_NA_SEKUNDE 4000  /* datagrams a second each way (a call: about 50 each way) */
#define LICZNIKI_S 60.0      /* 0.15.0: the counters' line while datagrams move */

enum { P_WOLNY = 0, P_CZEKA, P_JEST, P_ZAPOMNIANY /* asked nadzorca, the guest went: its answer is thrown away */ };

static struct przeplyw {
    int stan, fd;
    uint32_t adres;
    uint16_t port, nasz;
    double ostatni;           /* its last datagram, either way */
    int n_czeka;
    struct {
        uint16_t dl;
        uint8_t b[K1_UDP_DANE_MAKS];
    } czeka[UDP_CZEKA];
} prz[K1_STREFA_UDP_MAKS];

static struct {
    int polaczony, odpowiedz, rst; /* rst: the connection was closed by us — an RST owed */
    uint32_t port_goscia, rst_port;
    struct pol_kredyt kr;
    uint8_t wej[K1_UDP_BUFOR];     /* the zone's bytes not taken yet */
    uint32_t wej_n;
    uint8_t wyj[K1_UDP_BUFOR];     /* our frames waiting for the zone's credit: whole frames, in order */
    uint32_t wyj_od, wyj_n;
    double sekunda;                /* the start of this second of the limit */
    unsigned w_gore, w_dol;        /* datagrams of this second */
    unsigned szczyt;               /* the most flows at once */
    unsigned long przeplywy, do_sieci, z_sieci, odmowy, utracone, za_duze, zlamania, odrzucone_polaczenia;
    double liczniki_o;             /* 0.15.0: the last counters' line */
    unsigned long liczniki_ruch;   /* do_sieci + z_sieci at it */
    unsigned long polaczenia_portu; /* 0.15.0: the relay's connections (more than 1: the port came back) */
} u;

static void __attribute__((constructor)) poczatek(void)
{
    for (int i = 0; i < K1_STREFA_UDP_MAKS; i++)
        prz[i].fd = -1;
}

static void zwolnij(struct przeplyw *p)
{
    if (p->fd >= 0)
        close(p->fd);
    memset(p, 0, sizeof *p);
    p->fd = -1;
}

/* Every flow ends with the connection; one waiting for nadzorca keeps its place until the answer comes. */
static void przeplywy_koniec(void)
{
    for (int i = 0; i < K1_STREFA_UDP_MAKS; i++)
        if (prz[i].stan == P_CZEKA)
            prz[i].stan = P_ZAPOMNIANY, prz[i].n_czeka = 0;
        else if (prz[i].stan == P_JEST)
            zwolnij(&prz[i]);
    u.wej_n = u.wyj_n = u.wyj_od = 0;
}

static void zlamanie(const char *co)
{
    u.zlamania++;
    k1_log(TAG, "rozmowy: strefa złamała zasady portu UDP (%s) — połączenie zamknięte (%lu)", co, u.zlamania);
    u.rst = 1, u.rst_port = u.port_goscia;
    u.polaczony = 0;
    przeplywy_koniec();
}

/* --- the vsock side (processor threads) --- */
struct pol_kredyt *udp_kredyt(uint32_t port_goscia)
{
    return u.polaczony && port_goscia == u.port_goscia ? &u.kr : NULL;
}

int udp_polacz(uint32_t port_goscia, const struct pol_kredyt *kr)
{
    if (u.polaczony || !k1_strefa_moze(mz.opis, K1_ZGODA_ROZMOWY)) {
        u.odrzucone_polaczenia++;
        return 0;
    }
    u.polaczony = 1, u.odpowiedz = 1;
    u.polaczenia_portu++;
    u.port_goscia = port_goscia;
    u.kr = *kr;
    u.wej_n = u.wyj_n = u.wyj_od = 0;
    return 1;
}

void udp_rozlacz(void)
{
    u.polaczony = 0;
    przeplywy_koniec();
}

int udp_od_goscia(const uint8_t *b, uint32_t dl)
{
    if (dl > K1_UDP_BUFOR - u.wej_n)
        return -1; /* more than the credit: vsock.c ends the machine */
    memcpy(u.wej + u.wej_n, b, dl);
    u.wej_n += dl;
    u.kr.odebrane += dl;
    obudz(); /* the main thread sends them */
    return 0;
}

int udp_odpowiedz(uint32_t *port, int *rst)
{
    *rst = u.rst;
    *port = u.rst ? u.rst_port : u.port_goscia;
    return u.rst || (u.polaczony && u.odpowiedz);
}

void udp_odpowiedziano(int rst)
{
    if (rst)
        u.rst = 0;
    else
        u.odpowiedz = 0;
}

size_t udp_do_goscia(uint8_t *b, size_t maks)
{
    size_t n;
    if (!u.polaczony || u.odpowiedz)
        return 0;
    n = u.wyj_n < maks ? u.wyj_n : maks;
    memcpy(b, u.wyj + u.wyj_od, n);
    return n;
}

void udp_wyslane(size_t n)
{
    n = n < u.wyj_n ? n : u.wyj_n;
    u.wyj_od += (uint32_t)n;
    u.wyj_n -= (uint32_t)n;
}

void udp_wyczysc(void)
{
    udp_rozlacz();
    u.rst = 0;
}

/* --- the main thread --- */
/* A frame for the zone at the end of the stream; 0, or -1: no room (lost) or no connection. */
static int do_goscia(const struct k1_udp_ramka *r)
{
    size_t n;
    if (!u.polaczony)
        return -1;
    if (u.wyj_od > 0) {
        memmove(u.wyj, u.wyj + u.wyj_od, u.wyj_n);
        u.wyj_od = 0;
    }
    n = k1_udp_zapisz(r, u.wyj + u.wyj_n, sizeof u.wyj - u.wyj_n);
    u.wyj_n += (uint32_t)n;
    return n > 0 ? 0 : -1;
}

static void odmowa(uint32_t adres, uint16_t port, uint16_t nasz)
{
    struct k1_udp_ramka r = { K1_UDP_ODMOWA, adres, port, nasz, NULL, 0 };
    u.odmowy++;
    if (do_goscia(&r) != 0)
        u.utracone++;
}

/* 1: one more datagram this second in that direction (*licznik) is within the limit. */
static int w_limicie(unsigned *licznik, double t)
{
    if (t - u.sekunda >= 1.0)
        u.sekunda = t, u.w_gore = u.w_dol = 0;
    return ++*licznik <= UDP_NA_SEKUNDE;
}

/* The place for a new flow: a free one, else the longest idle (at least UDP_WOLNY_S); NULL: none. */
static struct przeplyw *miejsce(double t)
{
    struct przeplyw *najstarszy = NULL;
    for (int i = 0; i < K1_STREFA_UDP_MAKS; i++) {
        if (prz[i].stan == P_WOLNY)
            return &prz[i];
        if (prz[i].stan == P_JEST && t - prz[i].ostatni >= UDP_WOLNY_S &&
            (najstarszy == NULL || prz[i].ostatni < najstarszy->ostatni))
            najstarszy = &prz[i];
    }
    if (najstarszy != NULL)
        zwolnij(najstarszy);
    return najstarszy;
}

static struct przeplyw *znajdz(const struct k1_udp_ramka *r)
{
    for (int i = 0; i < K1_STREFA_UDP_MAKS; i++)
        if ((prz[i].stan == P_CZEKA || prz[i].stan == P_JEST) && prz[i].nasz == r->nasz && prz[i].adres == r->adres &&
            prz[i].port == r->port)
            return &prz[i];
    return NULL;
}

static void wyslij(struct przeplyw *p, const uint8_t *b, uint16_t dl)
{
    if (send(p->fd, b, dl, MSG_DONTWAIT | MSG_NOSIGNAL) == (ssize_t)dl)
        u.do_sieci++;
    else
        u.utracone++; /* a full socket, or the far side said "unreachable": lost as on any network */
}

/* One datagram of the zone. */
static void datagram(const struct k1_udp_ramka *r, double t)
{
    struct przeplyw *p = znajdz(r);
    if (!w_limicie(&u.w_gore, t)) {
        u.utracone++;
        return;
    }
    if (p == NULL) {
        unsigned zajete = 0;
        if ((p = miejsce(t)) == NULL) {
            odmowa(r->adres, r->port, r->nasz); /* every place busy: the program hears "unreachable" */
            return;
        }
        p->stan = P_CZEKA, p->adres = r->adres, p->port = r->port, p->nasz = r->nasz;
        u.przeplywy++;
        for (int i = 0; i < K1_STREFA_UDP_MAKS; i++)
            zajete += prz[i].stan != P_WOLNY;
        u.szczyt = zajete > u.szczyt ? zajete : u.szczyt;
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POLACZ, (uint32_t)(p - prz) + 1, (int32_t)r->adres,
                                                  r->port, K1_STREFA_UDP, 0, 0);
        if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
            mz.nieznane++;
    }
    p->ostatni = t;
    if (p->stan == P_JEST) {
        wyslij(p, r->dane, r->dl);
    } else if (p->n_czeka < UDP_CZEKA) {
        p->czeka[p->n_czeka].dl = r->dl;
        memcpy(p->czeka[p->n_czeka++].b, r->dane, r->dl);
    } else {
        u.utracone++;
    }
}

/* The zone's frames, as far as they are whole. */
static void ramki(double t)
{
    uint32_t od = 0;
    while (u.polaczony && od < u.wej_n) {
        struct k1_udp_ramka r;
        int w = k1_udp_czytaj(u.wej + od, u.wej_n - od, 1, &r);
        if (w < 0) { /* the header's type and length only — never its address or ports */
            char co[48];
            snprintf(co, sizeof co, "zła ramka: typ %u, długość %u", (unsigned)(u.wej[od] | u.wej[od + 1] << 8),
                     (unsigned)(u.wej[od + 2] | u.wej[od + 3] << 8));
            zlamanie(co);
            return;
        }
        if (w == 0)
            break;
        od += (uint32_t)w;
        datagram(&r, t);
    }
    memmove(u.wej, u.wej + od, u.wej_n - od);
    u.wej_n -= od;
    u.kr.przekazane += od; /* the credit update: vsock.c */
}

/* What came on flow p's socket, while there is room for whole frames. */
static void z_sieci(struct przeplyw *p, double t)
{
    for (int i = 0; i < 16; i++) {
        uint8_t b[K1_UDP_DANE_MAKS + 1];
        ssize_t n = recv(p->fd, b, sizeof b, MSG_DONTWAIT | MSG_TRUNC);
        struct k1_udp_ramka r = { K1_UDP_DANE, p->adres, p->port, p->nasz, b, (uint16_t)n };
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR)
                return;
            continue; /* an ICMP error of the far side (ECONNREFUSED): read, the next datagram may come */
        }
        if (n == 0 || n > (ssize_t)K1_UDP_DANE_MAKS) {
            u.za_duze += n > 0;
            continue;
        }
        p->ostatni = t;
        if (!w_limicie(&u.w_dol, t) || do_goscia(&r) != 0)
            u.utracone++;
        else
            u.z_sieci++;
    }
}

int udp_deskryptory(struct pollfd *p, int maks)
{
    int n = 0;
    for (int i = 0; i < K1_STREFA_UDP_MAKS && n < maks; i++) /* reading only while a whole frame fits */
        p[n++] = (struct pollfd){ prz[i].stan == P_JEST && u.polaczony &&
                                  sizeof u.wyj - u.wyj_n >= K1_UDP_RAMKA_MAKS ? prz[i].fd : -1, POLLIN, 0 };
    return n;
}

/* 0.15.0: the counters every LICZNIKI_S while datagrams move ("co minutę": test-most waits for the summary's line). */
static void liczniki(double t)
{
    if (t - u.liczniki_o < LICZNIKI_S || u.do_sieci + u.z_sieci == u.liczniki_ruch)
        return;
    u.liczniki_o = t, u.liczniki_ruch = u.do_sieci + u.z_sieci;
    k1_log(TAG, "rozmowy co minutę: przepływy %lu, datagramy do sieci %lu, z sieci %lu, odmowy %lu, utracone %lu, "
           "złamania zasad %lu, połączenia portu %lu (odrzucone %lu)", u.przeplywy, u.do_sieci, u.z_sieci, u.odmowy,
           u.utracone, u.zlamania, u.polaczenia_portu, u.odrzucone_polaczenia);
}

void udp_obsluz(const struct pollfd *p, int n)
{
    double t = k1_teraz();
    liczniki(t);
    ramki(t);
    for (int i = 0; i < K1_STREFA_UDP_MAKS; i++) {
        if (i < n && p[i].fd >= 0 && (p[i].revents & (POLLIN | POLLERR)))
            z_sieci(&prz[i], t);
        if (prz[i].stan == P_JEST && t - prz[i].ostatni >= UDP_ZAPOMNIJ_S)
            zwolnij(&prz[i]);
    }
}

int udp_od_nadzorcy(const struct k1_komunikat *k, int *fd)
{
    struct przeplyw *p;
    if (!((k->typ == K1_KOM_STREFA_GNIAZDO && k->a == K1_STREFA_UDP) ||
          (k->typ == K1_KOM_STREFA_ODMOWA && k->b == K1_STREFA_UDP)))
        return 0;
    if (k->obiekt < 1 || k->obiekt > K1_STREFA_UDP_MAKS || (p = &prz[k->obiekt - 1])->stan == P_WOLNY ||
        p->stan == P_JEST)
        return 1; /* not asked (the caller closes *fd) */
    if (p->stan == P_ZAPOMNIANY || k->typ == K1_KOM_STREFA_ODMOWA) {
        if (p->stan == P_CZEKA)
            odmowa(p->adres, p->port, p->nasz);
        zwolnij(p);
        return 1;
    }
    p->fd = *fd, *fd = -1;
    p->stan = P_JEST;
    for (int i = 0; i < p->n_czeka; i++)
        wyslij(p, p->czeka[i].b, p->czeka[i].dl);
    p->n_czeka = 0;
    return 1;
}

void udp_podsumowanie(void)
{
    if (u.przeplywy > 0 || u.zlamania > 0 || u.odrzucone_polaczenia > 0)
        k1_log(TAG, "rozmowy: przepływy UDP %lu (najwięcej naraz %u), datagramy do sieci %lu, z sieci %lu, odmowy %lu, "
               "utracone %lu, za duże %lu, złamania zasad %lu, odrzucone połączenia portu %lu", u.przeplywy, u.szczyt,
               u.do_sieci, u.z_sieci, u.odmowy, u.utracone, u.za_duze, u.zlamania, u.odrzucone_polaczenia);
}
