/* libFuzzer harness for HTTP CONNECT in the zone's relay (src/strefa/przekaznik/http.c; 0.14.0 step 3): the request
 * comes from a program in the zone, the SOCKS5 answer from K1 — any bytes. A request taken has a host of the allowed
 * characters, a port 1..65535 and a length within the input; the SOCKS5 request made from it is what was taken. */
#include <stdlib.h>
#include <string.h>

#include "http.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char h[HTTP_HOST_MAKS + 1];
    uint8_t w[7 + HTTP_HOST_MAKS];
    uint16_t p = 0;
    int n = http_connect((const char *)data, size, h, &p);
    if (n > 0) {
        size_t d = strlen(h);
        if ((size_t)n > size || d == 0 || d > HTTP_HOST_MAKS || p == 0 || strspn(h, "abcdefghijklmnopqrstuvwxyz"
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != d || http_socks_prosba(h, p, w) != 7 + d || w[4] != d)
            abort();
    }
    n = http_socks_odpowiedz(data, size);
    if (n > 0 && (size_t)n > size)
        abort();
    return 0;
}
