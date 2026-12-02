/* K1 przekaznik — HTTP CONNECT turned into SOCKS5 (http.h). Pure. */
#include "http.h"

#include <string.h>

/* "host:port" — a name of letters, digits, dots and hyphens (no IPv6 brackets, no user, no path), a port 1..65535 */
static int cel(const char *b, size_t n, char *host, uint16_t *port)
{
    size_t d = 0, i;
    unsigned long p = 0;
    while (d < n && b[d] != ':')
        d++;
    if (d == 0 || d > HTTP_HOST_MAKS || d + 1 >= n || n - d - 1 > 5)
        return -1;
    for (i = 0; i < d; i++) {
        char c = b[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return -1;
    }
    for (i = d + 1; i < n; i++) {
        if (b[i] < '0' || b[i] > '9')
            return -1;
        p = p * 10 + (unsigned long)(b[i] - '0');
    }
    if (p == 0 || p > 65535 || b[d + 1] == '0')
        return -1;
    memcpy(host, b, d);
    host[d] = '\0';
    *port = (uint16_t)p;
    return 0;
}

int http_connect(const char *b, size_t n, char *host, uint16_t *port)
{
    const char *koniec = NULL, *sp, *eol;
    size_t i;
    for (i = 0; i + 3 < n && i + 4 <= HTTP_NAGLOWEK_MAKS; i++)
        if (memcmp(b + i, "\r\n\r\n", 4) == 0) {
            koniec = b + i + 4;
            break;
        }
    if (koniec == NULL) /* not whole: wait, unless it is already too long or no CONNECT */
        return n >= HTTP_NAGLOWEK_MAKS || (n >= 8 && memcmp(b, "CONNECT ", 8) != 0) ||
                       (n < 8 && memcmp(b, "CONNECT ", n) != 0)
                   ? -1
                   : 0;
    if (koniec - b < 12 || memchr(b, '\0', (size_t)(koniec - b)) != NULL || memcmp(b, "CONNECT ", 8) != 0)
        return -1;
    eol = memchr(b, '\r', (size_t)(koniec - b));
    sp = memchr(b + 8, ' ', (size_t)(eol - b) - 8);
    if (sp == NULL || eol[1] != '\n' || (size_t)(eol - sp) != 9 || memcmp(sp, " HTTP/1.", 8) != 0 ||
        (sp[8] != '0' && sp[8] != '1'))
        return -1;
    if (cel(b + 8, (size_t)(sp - b) - 8, host, port) != 0)
        return -1;
    return (int)(koniec - b);
}

size_t http_socks_prosba(const char *host, uint16_t port, uint8_t *w)
{
    size_t d = strlen(host);
    w[0] = 5, w[1] = 1, w[2] = 0, w[3] = 3, w[4] = (uint8_t)d;
    memcpy(w + 5, host, d);
    w[5 + d] = (uint8_t)(port >> 8);
    w[6 + d] = (uint8_t)port;
    return 7 + d;
}

int http_socks_odpowiedz(const uint8_t *b, size_t n)
{
    size_t dl;
    if (n < 5)
        return n >= 2 && (b[0] != 5 || b[1] != 0) ? -1 : 0;
    if (b[0] != 5 || b[1] != 0 || b[2] != 0)
        return -1;
    dl = b[3] == 1 ? 10 : b[3] == 4 ? 22 : b[3] == 3 ? 7u + b[4] : 0;
    if (dl == 0)
        return -1;
    return n >= dl ? (int)dl : 0;
}
