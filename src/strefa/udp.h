/* K1 strefa — the zone's UDP port (udp.c; 0.14.0 step 4, ADR 0071): what vsock.c, polaczenia.c and main.c call. */
#ifndef K1_STREFA_UDP_H
#define K1_STREFA_UDP_H

#include <poll.h>
#include <stddef.h>
#include <stdint.h>

#include "k1_komunikat.h"
#include "k1_udp_strefy.h"
#include "polaczenia.h"

#define UDP_DESKRYPTORY K1_STREFA_UDP_MAKS /* one per flow (fd -1: none) */

/* vsock.c, under mz.zamek */
struct pol_kredyt *udp_kredyt(uint32_t port_goscia); /* the connection of that port of the guest; NULL: none */
int udp_polacz(uint32_t port_goscia, const struct pol_kredyt *kr); /* a new connection: 1, 0 refused (RST): no
                                                    * K1_ZGODA_ROZMOWY in the row, or one is there already */
void udp_rozlacz(void);                             /* the guest closed it (SHUTDOWN, RST) */
int udp_od_goscia(const uint8_t *b, uint32_t dl);   /* the guest's bytes; -1: more than its credit (hostile) */
int udp_odpowiedz(uint32_t *port, int *rst);        /* 1: owed to the guest — its RESPONSE, or (*rst) an RST */
void udp_odpowiedziano(int rst);                    /* …it went into the guest's buffer */
size_t udp_do_goscia(uint8_t *b, size_t maks);      /* our frames for the guest, at most maks bytes (kept) */
void udp_wyslane(size_t n);                         /* …n of them went into the guest's buffer */
void udp_wyczysc(void);                             /* the guest reset the vsock device */

/* the main thread (polaczenia.c), under mz.zamek */
int udp_deskryptory(struct pollfd *p, int maks);    /* fills UDP_DESKRYPTORY entries (fewer if maks is less) */
void udp_obsluz(const struct pollfd *p, int n);     /* the flows' sockets, the guest's frames, idle flows */
int udp_od_nadzorcy(const struct k1_komunikat *k, int *fd); /* GNIAZDO / ODMOWA of a UDP flow: 1 (handled, *fd taken),
                                                     * 0 not about UDP */
void udp_podsumowanie(void);                        /* counts in the log, at the end */

#endif
