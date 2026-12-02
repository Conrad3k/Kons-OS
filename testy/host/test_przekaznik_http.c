/* K1 — host test of HTTP CONNECT in the zone's relay (src/strefa/przekaznik/http.c; 0.14.0 step 3, ADR 0070): a whole
 * request with header lines, one cut short (wait), bytes after it; NEGATIVE: other methods, no port, port 0 and over
 * 65535, a leading zero, IPv6 brackets, a user or path, control characters, NUL, HTTP/2, too long; the SOCKS5 request
 * made from it byte by byte; SOCKS5 answers — success with each address type, cut short, refused, a bad version. */
#include <string.h>

#include "http.h"
#include "k1_test_host.h"

static int zle(const char *r)
{
    char h[HTTP_HOST_MAKS + 1];
    uint16_t p;
    return http_connect(r, strlen(r), h, &p) == -1;
}

int main(void)
{
    char h[HTTP_HOST_MAKS + 1], dlugi[HTTP_NAGLOWEK_MAKS + 64];
    uint16_t p = 0;
    uint8_t w[7 + HTTP_HOST_MAKS];
    const char *r = "CONNECT updates.discord.com:443 HTTP/1.1\r\nHost: updates.discord.com:443\r\n"
                    "User-Agent: Discord-Updater/1\r\n\r\nTLS";
    int n = http_connect(r, strlen(r), h, &p);
    EXPECT(n == (int)strlen(r) - 3 && strcmp(h, "updates.discord.com") == 0 && p == 443);
    EXPECT(http_connect(r, 20, h, &p) == 0 && http_connect(r, 3, h, &p) == 0); /* not whole yet */
    EXPECT(http_connect("CONNECT a-1.B:8443 HTTP/1.0\r\n\r\n", 31, h, &p) == 31 && p == 8443 && strcmp(h, "a-1.B") == 0);
    EXPECT(zle("GET http://a/ HTTP/1.1\r\n\r\n") && zle("GET ") && zle("CONNECT a HTTP/1.1\r\n\r\n"));
    EXPECT(zle("CONNECT a:0 HTTP/1.1\r\n\r\n") && zle("CONNECT a:65536 HTTP/1.1\r\n\r\n") &&
           zle("CONNECT a:0443 HTTP/1.1\r\n\r\n") && zle("CONNECT a:443x HTTP/1.1\r\n\r\n"));
    EXPECT(zle("CONNECT [::1]:443 HTTP/1.1\r\n\r\n") && zle("CONNECT u@a:443 HTTP/1.1\r\n\r\n") &&
           zle("CONNECT a/b:443 HTTP/1.1\r\n\r\n") && zle("CONNECT :443 HTTP/1.1\r\n\r\n"));
    EXPECT(zle("CONNECT a:443 HTTP/2\r\n\r\n") && zle("CONNECT a:443 HTTP/1.1 \r\n\r\n") &&
           zle("CONNECT a:443\r\n\r\n") && zle("CONNECT  a:443 HTTP/1.1\r\n\r\n") && zle("CONNECT a:443 HTTP/1.1\n\r\n\r\n"));
    EXPECT(http_connect("CONNECT a:44\0 HTTP/1.1\r\n\r\n", 26, h, &p) == -1);
    EXPECT(http_connect("\r\n\r\n", 4, h, &p) == -1 && http_connect("CONN\r\n\r\n", 8, h, &p) == -1); /* fuzz_przekaznik_http */
    memset(dlugi, 'a', sizeof dlugi);
    memcpy(dlugi, "CONNECT ", 8);
    EXPECT(http_connect(dlugi, HTTP_NAGLOWEK_MAKS, h, &p) == -1); /* no end within the limit */
    memcpy(dlugi + 8 + 256, ":1 HTTP/1.1\r\n\r\n", 16);
    EXPECT(http_connect(dlugi, 8 + 256 + 16, h, &p) == -1); /* a name of 256 */
    EXPECT(http_socks_prosba("ab.c", 443, w) == 11 && memcmp(w, "\x05\x01\x00\x03\x04" "ab.c\x01\xbb", 11) == 0);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05\x00\x00\x01\x7f\x00\x00\x01\x00\x50xyz", 13) == 10);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05\x00\x00\x01\x7f\x00\x00", 7) == 0);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05\x00\x00\x03\x02" "ab\x00\x50", 9) == 9);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05\x00\x00\x04", 4) == 0);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05\x02", 2) == -1); /* refused (K1: not allowed) */
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x04\x00\x00\x01\x00", 5) == -1);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05\x00\x00\x09\x00", 5) == -1);
    EXPECT(http_socks_odpowiedz((const uint8_t *)"\x05", 1) == 0);
    return K1_TEST_KONIEC("test_przekaznik_http");
}
