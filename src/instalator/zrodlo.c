/* K1 instalator — the stick checked before anything is written (0.14.8 step 1: out of main.c): its slot A (the system:
 * the slot manifest) and its boot files (the manifest of the boot files, 0.9.0, ADR 0038) against the release's signed
 * manifests; the devices as k1_fat32 and start.c read and write them. */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "k1_efi.h"
#include "k1_fat32.h"
#include "k1_io.h"
#include "k1_klucz.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_manifest.h"
#include "k1_uklad.h"
#include "monocypher.h"
#include "siec.h"
#include "zrodlo.h"

#define TAG "K1-INSTALATOR"
#define KAWALEK (1024u * 1024u)

int czytaj_urz(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    const struct urzadzenie *u = ctx;
    return k1_czytaj_calosc(u->fd, buf, n, u->od + od);
}

int pisz_urz(void *ctx, uint64_t od, const void *buf, uint32_t n)
{
    const struct urzadzenie *u = ctx;
    return k1_pisz_calosc(u->fd, buf, n, u->od + od);
}

int synchronizuj_urz(void *ctx)
{
    return fdatasync(((const struct urzadzenie *)ctx)->fd);
}

/* What zbuduj-usb.sh signed (narzedzia/podpisz.c start): the source's manifest of the boot files and the places
 * whose content the digest leaves out (grubenv, slots A and B). */
struct k1_manifest man_startu;
uint64_t bez[3];

/* The digest of the boot files of the K1-EFI at byte `od` of `fd` (`n` bytes): 0 when it is the manifest's. */
int pliki_startowe_zgodne(int fd, uint64_t od, uint64_t n)
{
    static struct k1_fat32 f;
    static struct k1_fat32_drzewo d;
    static uint8_t zajete[K1_FAT32_MAPA];
    struct urzadzenie u = { fd, od };
    struct k1_fat32_we we = { czytaj_urz, &u, n };
    uint8_t s[32];
    if (k1_fat32_otworz(&f, &we) != 0 || k1_fat32_drzewo(&f, &d, zajete) != 0 || k1_fat32_skrot(&f, &d, bez, 3, s) != 0)
        return -1;
    return crypto_verify32(s, man_startu.skrot) == 0 ? 0 : -1;
}

/* BLAKE2b-256 of [off, off+n) of `fd`; progress od..do_ %. */
static int skrot(int fd, uint64_t off, uint64_t n, uint8_t out[32], int od, int do_)
{
    static uint8_t bufor_skrotu[KAWALEK];
    crypto_blake2b_ctx ctx;
    uint64_t i;
    crypto_blake2b_init(&ctx, 32);
    for (i = 0; i < n; i += KAWALEK) {
        size_t ile = n - i < KAWALEK ? (size_t)(n - i) : KAWALEK;
        if (k1_czytaj_calosc(fd, bufor_skrotu, ile, off + i) != 0)
            return -1;
        crypto_blake2b_update(&ctx, bufor_skrotu, ile);
        etap(od + (int)((uint64_t)(do_ - od) * (i + ile) / n), K1_INST_ETAP_SPRAWDZANIE);
    }
    crypto_blake2b_final(&ctx, out);
    return 0;
}

/* A manifest at `man_off` of the source, of `format`: readable and, when this K1 was built with the release key,
 * with a valid signature of that key (ADR 0021). Checked before anything is written. */
static int manifest_zrodla(uint64_t man_off, uint32_t format, struct k1_manifest *m)
{
    uint8_t man[K1_MANIFEST_BAJTY];
    if (k1_czytaj_calosc(FD_ZRODLO, man, sizeof man, man_off) != 0 || k1_manifest_czytaj(man, m) != 0 || m->format != format) {
        k1_log(TAG, "źródło bez manifestu %s — to nie jest system K1 %s lub nowszy",
               format == K1_MANIFEST_SLOT ? "systemu" : "plików startowych", format == K1_MANIFEST_SLOT ? "0.7.0" : "0.9.0");
        return K1_INST_BLAD_PODPIS;
    }
    if (K1_KLUCZ_JEST && k1_manifest_sprawdz_podpis(man, k1_klucz_publiczny) != 0) {
        k1_log(TAG, "źródło %s: %s", m->tekst, m->flagi & K1_MANIFEST_PODPISANY ? "podpis niezgodny z kluczem K1"
                                                                                  : "brak podpisu (wersja deweloperska)");
        return K1_INST_BLAD_PODPIS;
    }
    return 0;
}

/* The stick's slot A: its system (the digest of its inner image) and its boot files (the digest of the files of
 * its K1-EFI, ADR 0038), both as the signed manifests of one release say. */
int sprawdz_zrodlo(const struct k1_uklad *u, struct k1_manifest *m)
{
    uint8_t s[32];
    int r = manifest_zrodla(u->slot_off[0] + k1_slot_man_off(u->slot_bajty), K1_MANIFEST_SLOT, m);
    if (r == 0)
        r = manifest_zrodla(u->slot_off[0] + k1_slot_start_off(u->slot_bajty), K1_MANIFEST_START, &man_startu);
    if (r != 0)
        return r;
    if (m->fat_bajty > k1_slot_man_off(u->slot_bajty)) {
        k1_log(TAG, "źródło %s: system większy niż jego miejsce", m->tekst);
        return K1_INST_BLAD_PODPIS;
    }
    if (man_startu.wersja != m->wersja || memcmp(man_startu.wydanie, m->wydanie, sizeof m->wydanie) != 0 ||
        man_startu.fat_bajty != u->fat_bajty) {
        k1_log(TAG, "źródło %s: manifest plików startowych z innego wydania", m->tekst);
        return K1_INST_BLAD_PODPIS;
    }
    if (skrot(FD_ZRODLO, u->slot_off[0], m->fat_bajty, s, 0, 2) != 0)
        return K1_INST_BLAD_ZAPIS;
    if (crypto_verify32(s, m->skrot) != 0) {
        k1_log(TAG, "źródło %s: skrót nie zgadza się z manifestem (uszkodzone albo zmienione)", m->tekst);
        return K1_INST_BLAD_PODPIS;
    }
    bez[0] = u->grubenv_off;
    bez[1] = u->slot_off[0];
    bez[2] = u->slot_off[1];
    if (pliki_startowe_zgodne(FD_ZRODLO, 0, u->fat_bajty) != 0) {
        k1_log(TAG, "źródło %s: pliki startowe nie zgadzają się z manifestem (uszkodzone albo zmienione)", m->tekst);
        return K1_INST_BLAD_PODPIS;
    }
    return 0;
}
