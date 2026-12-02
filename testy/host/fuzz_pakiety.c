/* libFuzzer harness for the packets of the zone's card k1udp (src/strefa/przekaznik/pakiety.c; 0.14.0 step 4, ADR 0071):
 * any bytes as the zone's kernel would write them. A datagram taken lies inside the packet, has ports other than 0 and
 * 1..65507 bytes; built again (to the zone) it reads back the same; an ICMP error is made only about a whole IPv4
 * packet, fits its buffer and is never taken as a datagram. */
#include <stdlib.h>
#include <string.h>

#include "pakiety.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static uint8_t b[65600], icmp[PAKIET_ICMP_MAKS];
    struct pakiet_udp u, o;
    int w = pakiet_rozbierz(data, size, &u);
    size_t n;
    if (w == PAKIET_UDP) {
        if (u.dane < data || u.dane + u.dl > data + size || u.dl == 0 || u.port_zrodla == 0 || u.port_celu == 0)
            abort();
        n = pakiet_udp_zbuduj(b, sizeof b, &u);
        if (n != 28u + u.dl || pakiet_rozbierz(b, n, &o) != PAKIET_UDP || o.dl != u.dl || o.cel != u.cel ||
            o.port_zrodla != u.port_zrodla || memcmp(o.dane, u.dane, u.dl) != 0)
            abort();
    }
    n = pakiet_icmp_odmowa(icmp, sizeof icmp, data, size);
    if (n > sizeof icmp || (n > 0 && (size < 28 || data[0] >> 4 != 4 || data[9] == 1)) ||
        (n > 0 && pakiet_rozbierz(icmp, n, &o) != PAKIET_ZLY))
        abort();
    return 0;
}
