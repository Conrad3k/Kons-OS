/* K1 gosc — the card of a zone's voice calls (0.14.0 step 4, ADR 0071): with " k1.rozmowy=1" on the command line (the
 * VMM writes it for a row with K1_ZGODA_ROZMOWY) the zone gets one network card, k1udp — a TUN device, the zone's
 * address 100.64.0.2/32 and its default route. Nothing in the zone reaches a network by it: every packet goes to the
 * relay (przekaznik "udp", the card on its fd 3), which sends only UDP on to K1 (Raptor Bridge) and answers the rest
 * with an ICMP error. Without the card (every other zone) a program's UDP socket has no route at all. */
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <linux/if_tun.h>

#include "gosc.h"
#include "k1_udp_strefy.h"

#define KARTA "k1udp"
#define ADRES 0x64400002u /* the relay's PAKIET_ADRES_GOSCIA (src/strefa/przekaznik/pakiety.h) */

static void adres(struct sockaddr *a, uint32_t v)
{
    struct sockaddr_in s = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(v) };
    memcpy(a, &s, sizeof s);
}

/* The address, the mask, the MTU, up and the default route of the card; 0, or -1 (errno). */
static int ustaw(int s)
{
    struct ifreq r;
    struct rtentry t;
    memset(&r, 0, sizeof r);
    strcpy(r.ifr_name, KARTA);
    adres(&r.ifr_addr, ADRES);
    if (ioctl(s, SIOCSIFADDR, &r) != 0)
        return -1;
    adres(&r.ifr_netmask, 0xffffffffu);
    if (ioctl(s, SIOCSIFNETMASK, &r) != 0)
        return -1;
    r.ifr_mtu = K1_UDP_MTU;
    if (ioctl(s, SIOCSIFMTU, &r) != 0)
        return -1;
    r.ifr_flags = IFF_UP | IFF_RUNNING;
    if (ioctl(s, SIOCSIFFLAGS, &r) != 0)
        return -1;
    memset(&t, 0, sizeof t);
    adres(&t.rt_dst, 0);
    adres(&t.rt_genmask, 0);
    t.rt_flags = RTF_UP;
    t.rt_dev = (char[]){ KARTA };
    return ioctl(s, SIOCADDRT, &t);
}

int rozmowy_karta(void)
{
    struct ifreq r;
    int fd, s;
    if (!sesja_z_linii(" k1.rozmowy=1"))
        return -1;
    fd = open("/dev/net/tun", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    memset(&r, 0, sizeof r);
    strcpy(r.ifr_name, KARTA);
    r.ifr_flags = IFF_TUN | IFF_NO_PI;
    if (fd < 0 || ioctl(fd, TUNSETIFF, &r) != 0) {
        loguj("rozmowy: karta %s: %s", KARTA, strerror(errno));
        if (fd >= 0)
            close(fd);
        return -1;
    }
    s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s < 0 || ustaw(s) != 0) {
        loguj("rozmowy: ustawienie karty: %s", strerror(errno));
        close(fd);
        fd = -1;
    } else {
        loguj("rozmowy: karta %s gotowa (UDP przez Raptor Bridge)", KARTA);
    }
    if (s >= 0)
        close(s);
    return fd;
}
