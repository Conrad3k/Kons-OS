/* K1 gosc — the test application from the Sklep (0.14.0 step 1b, ADR 0066 pkt 4; k1.tryb = TRYB_SKLEP, the test image
 * only). Its layer came from skarbiec through the VMM, checked block by block (src/strefa/warstwa_skarb.c), and lies over
 * the base image (warstwa.c). Here, as an application would: every byte of the layer's file read (its sum in the log —
 * scripts/test-sklep.sh compares it with the file it built), then what its row does not allow it (no permissions):
 * a connection through Raptor Bridge — the VMM's connector must refuse it (SOCKS5 "not allowed"); a short tone — the
 * VMM plays it to nobody (nadzorca gave it no channel to the sound service). Then the end of the machine. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <linux/vm_sockets.h>

#include "gosc.h"

#define PLIK "/k1-proba/dane"
#define PORT_POLACZEN 2 /* the VMM's port of connections (src/strefa/polaczenia.h: POL_PORT) */

static void warstwa(void)
{
    static uint8_t b[65536];
    uint64_t suma = 1469598103934665603ull, n = 0; /* FNV-1a, 64 bits */
    int fd = open(PLIK, O_RDONLY | O_CLOEXEC);
    ssize_t r;
    if (fd < 0) {
        loguj("aplikacja próbna: brak pliku warstwy (%s)", strerror(errno));
        return;
    }
    while ((r = read(fd, b, sizeof b)) > 0) {
        for (ssize_t i = 0; i < r; i++)
            suma = (suma ^ b[i]) * 1099511628211ull;
        n += (uint64_t)r;
    }
    close(fd);
    loguj("aplikacja próbna: warstwa przeczytana — %llu bajtów, suma %016llx%s", (unsigned long long)n,
          (unsigned long long)suma, r < 0 ? ", błąd odczytu" : "");
}

/* SOCKS5 straight to the VMM's port of connections: greeting, CONNECT 10.0.2.2:443 (QEMU's router); the reply's code
 * (-1: none). */
static int polaczenie(void)
{
    struct sockaddr_vm v = { .svm_family = AF_VSOCK, .svm_cid = VMADDR_CID_HOST, .svm_port = PORT_POLACZEN };
    static const uint8_t prosba[] = { 5, 1, 0, 5, 1, 0, 1, 10, 0, 2, 2, 443 >> 8, 443 & 0xff };
    struct timeval t = { 10, 0 };
    uint8_t o[12];
    size_t m = 0;
    int fd = socket(AF_VSOCK, SOCK_STREAM | SOCK_CLOEXEC, 0), kod = -1;
    if (fd < 0)
        return -1;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    if (connect(fd, (struct sockaddr *)&v, sizeof v) == 0 && write(fd, prosba, sizeof prosba) == (ssize_t)sizeof prosba) {
        ssize_t r;
        while (m < 4 && (r = read(fd, o + m, sizeof o - m)) > 0)
            m += (size_t)r;
        if (m >= 4 && o[0] == 5 && o[1] == 0 && o[2] == 5)
            kod = o[3];
    }
    close(fd);
    return kod;
}

void sklep_proba(void)
{
    int kod;
    warstwa();
    kod = polaczenie();
    loguj("aplikacja próbna: połączenie przez Raptor Bridge — %s (kod %d)",
          kod == 2 ? "odmowa (bez zgody na internet)" : kod == 0 ? "PRZYJĘTE" : "brak odpowiedzi", kod);
    dzwiek_ton(3);
}
