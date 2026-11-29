/* K1 — the signature of the Sklep's catalog (k1_sklep.h): EdDSA with the key of the releases (Monocypher), signed by the
 * build's tool, checked by the writing program. Apart from the parser, so that the Sklep window reads the catalog
 * without the cryptography. */
#include "k1_sklep_podpis.h"
#include "k1_manifest.h"

#include <string.h>

#include "monocypher.h"

void k1_sklep_podpisz(uint8_t *b, size_t dl, const uint8_t klucz_tajny[64])
{
    if (klucz_tajny != NULL)
        crypto_eddsa_sign(b + dl, klucz_tajny, b, dl);
    else
        memset(b + dl, 0, 64);
}

int k1_sklep_sprawdz_podpis(const uint8_t *b, size_t n, const uint8_t klucz_publiczny[32])
{
    struct k1_sklep s;
    uint8_t id[8];
    if (k1_sklep_czytaj(b, n, &s) != 0)
        return -1;
    k1_klucz_id(klucz_publiczny, id);
    if (memcmp(id, s.klucz_id, 8) != 0) /* public data: no constant-time compare needed */
        return -1;
    return crypto_eddsa_check(b + s.dl, klucz_publiczny, b, s.dl) == 0 ? 0 : -1;
}
