/* libFuzzer harness for the Sklep's catalog (0.14.0 step 2a, ADR 0066 pkt 5): arbitrary bytes from the network — the
 * parser, the lookups, the signature check. Nothing accepted may break a rule of the format, and it builds back the same. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_sklep.h"
#include "k1_sklep_podpis.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint8_t klucz[32] = { 1, 2, 3 };
    static struct k1_sklep s;
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    uint32_t i;
    if (k1_sklep_czytaj(data, size, &s) == 0) {
        if (s.wersja == 0 || s.n > K1_SKLEP_MAKS || (size_t)s.dl + 64 != size || s.podpisano == 0)
            abort();
        for (i = 0; i < s.n; i++)
            if (s.w[i].nr == 0 || s.w[i].nr > 255 || (i > 0 && s.w[i].nr <= s.w[i - 1].nr) ||
                strlen(s.w[i].linia) != s.w[i].dl || s.w[i].o.za != 0 || s.w[i].o.bajty > K1_OBRAZ_STREFY_MAKS ||
                k1_sklep_wpis(&s, s.w[i].nr) != &s.w[i])
                abort();
        if (k1_sklep_zbuduj(&s, b, sizeof b) != (size_t)s.dl || memcmp(b, data, s.dl) != 0)
            abort(); /* accepted only what builds back the same */
    }
    if (size >= 64)
        (void)k1_sklep_ta_sama_baza((const char *)data, data); /* 64 hex digits against 32 bytes */
    (void)k1_sklep_sprawdz_podpis(data, size, klucz);
    return 0;
}
