/* K1 — host test of the service protocol: the zones' sessions and the disks of the zones (0.10.0 step 5;
 * src/wspolne/k1_kom_strefa.c, k1_kom_skarb.c). Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "test_komunikat.h"

/* A name in a..e (20 bytes, zero padded). */
static struct k1_komunikat nazwa(uint32_t nr, const char *n, size_t dl)
{
    char t[K1_STREFA_NAZWA_MAKS] = { 0 };
    int32_t p[5];
    memcpy(t, n, dl);
    memcpy(p, t, sizeof p);
    return K(K1_KOM_STREFA_NAZWA, nr, p[0], p[1], p[2], p[3], p[4]);
}

static void nazwy(void)
{
    static const struct {
        const char *n;
        size_t dl;
        int dobra;
    } t[] = {
        { "Ogólna", 7, 1 }, { "Bank", 4, 1 }, { "Służbowa 2", 12, 1 }, { "12345678901234567890", 20, 1 },
        { "", 0, 0 },                             /* empty */
        { " Bank", 5, 0 }, { "Bank ", 5, 0 },     /* a space at either end */
        { "Ba\nnk", 5, 0 }, { "Ba\x7fnk", 5, 0 }, /* control characters */
        { "\xc2\x85x", 3, 0 },                    /* C1 control U+0085 */
        { "a\xe2\x80\x8b" "b", 5, 0 },            /* U+200B, invisible */
        { "a\xe2\x80\xae" "b", 5, 0 },            /* U+202E, turns the direction */
        { "\xef\xbb\xbfx", 4, 0 },                /* U+FEFF */
        { "\xc3", 1, 0 }, { "\xc0\xaf", 2, 0 },   /* cut, overlong */
        { "\xed\xa0\x80", 3, 0 },                 /* a surrogate */
        { "\xf4\x90\x80\x80", 4, 0 },             /* past U+10FFFF */
        { "\xee\x80\x80", 3, 0 },                 /* private use */
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        struct k1_komunikat k = nazwa(1, t[i].n, t[i].dl);
        char b[K1_STREFA_NAZWA_MAKS] = { 0 };
        memcpy(b, t[i].n, t[i].dl);
        EXPECT(k1_strefa_nazwa_dobra(b) == t[i].dobra);
        EXPECT(t[i].dobra ? ok(k, K1_KIER_DO_NADZORCY) : zle(k, K1_KIER_DO_NADZORCY));
    }
    {
        char b[K1_STREFA_NAZWA_MAKS] = "Bank"; /* bytes after the zero must be zero too */
        b[10] = 'x';
        EXPECT(!k1_strefa_nazwa_dobra(b));
    }
    EXPECT(ok(nazwa(K1_STREFY_MAKS, "Bank", 4), K1_KIER_OD_NADZORCY) && ok(nazwa(2, "Bank", 4), K1_KIER_STEROWANIE));
    EXPECT(zle(nazwa(0, "Bank", 4), K1_KIER_OD_NADZORCY) && zle(nazwa(K1_STREFY_MAKS + 1, "Bank", 4), K1_KIER_OD_NADZORCY));
    EXPECT(zle(nazwa(2, "Bank", 4), K1_KIER_DO_SKARBCA) && zle(nazwa(2, "Bank", 4), K1_KIER_DO_EKRANU));
}

void strefy(void)
{
    const int32_t wszystkie = (1 << K1_STREFY_MAKS) - 1;
    nazwy();
    /* 0.14.0 step 1b: URUCHOM_STREFE c — an image of the Sklep installed or deleted (the test program; mode 0 only) */
    EXPECT(ok(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_PROBNA, K1_STREFA_TRYB_SKLEP, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, K1_STREFA_INSTALUJ, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, K1_STREFA_USUN, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, 3, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 1, K1_STREFA_INSTALUJ, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_OGOLNA, 0, K1_STREFA_INSTALUJ, 0, 0), K1_KIER_DO_NADZORCY)); /* release */
    /* 0.14.0 step 2a: d=1 — USUN with the application's data (D3); never with INSTALUJ, never 2 */
    EXPECT(ok(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, K1_STREFA_USUN, 1, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, K1_STREFA_INSTALUJ, 1, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, K1_STREFA_USUN, 2, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_APLIKACJA_PROBNA, 0, K1_STREFA_USUN, 1, 1), K1_KIER_DO_NADZORCY));
    /* 0.14.0 step 2a: SKLEP_STAN, SKLEP_KATALOG — the first types past 255 (version 2 of the message) */
    EXPECT(ok(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_SKLEP_POBIERA, 4, 100, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_SKLEP_DO_INSTALACJI, 4, 0, K1_SKLEP_BL_OBRAZ),
              K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_SKLEP_POBIERA, 4, 101, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, 1, 4, 0, 0), K1_KIER_OD_NADZORCY)); /* 0.14.6: no waiting */
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_SKLEP_DO_INSTALACJI, 4, 20, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_SKLEP_ZAINSTALOWANA, 4, 1, 0),
               K1_KIER_OD_NADZORCY)); /* d only while downloading */
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_OGOLNA, K1_SKLEP_ZAINSTALOWANA, 4, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_SKLEP_STAN_MAKS + 1, 0, 0, 0),
               K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, 0, 1025, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, 0, 0, 0, K1_SKLEP_BL_MAKS + 1),
               K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_SKLEP_KATALOG, 0, K1_SKLEP_KAT_DOBRY, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_KATALOG, 0, K1_SKLEP_KAT_MAKS + 1, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_KATALOG, 0, K1_SKLEP_KAT_DOBRY, 2, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_STAN, 1, K1_STREFA_APLIKACJA_PROBNA, 1, 0, 0, 0), K1_KIER_OD_NADZORCY)); /* obiekt 0 only */
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 1, K1_STREFA_APLIKACJA_PROBNA, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_KATALOG, 0, K1_SKLEP_KAT_DOBRY, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKLEP_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM_STREFE, 0, K1_STREFA_PROBNA, K1_STREFA_TRYB_MAKS + 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_STREFA_KONIEC_OBRAZ, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_STAN, 0, K1_STREFA_APLIKACJA_PROBNA, K1_STREFA_STAN_MAKS + 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    /* SKARB_KLIENT e: nadzorca's image channel — uid 0, a zone's profile only */
    EXPECT(ok(K(K1_KOM_SKARB_KLIENT, 0, K1_PROFIL_STREFA_APLIKACJA_PROBNA, 0, 0, 0, K1_SKARB_KL_OBRAZ), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_KLIENT, 0, K1_PROFIL_STREFA_APLIKACJA_PROBNA, K1_UID_STREFA_APLIKACJA_PROBNA, 0, 0,
                 K1_SKARB_KL_OBRAZ), K1_KIER_STEROWANIE)); /* the VMM's uid: never the image channel */
    EXPECT(zle(K(K1_KOM_SKARB_KLIENT, 0, K1_PROFIL_NOTATKI, 0, 0, 0, K1_SKARB_KL_OBRAZ), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_KLIENT, 0, K1_WL_SYSTEM, 0, 0, 0, K1_SKARB_KL_OBRAZ), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_KLIENT, 0, K1_PROFIL_STREFA_APLIKACJA_PROBNA, 0, 0, 0, 2), K1_KIER_STEROWANIE));
    /* the image's objects: names a client may use (skarbiec decides who writes them) */
    EXPECT(ok(K(K1_KOM_SKARB_CZYTAJ, K1_OB_OBRAZ, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_CZYTAJ, K1_OB_OBRAZ_SKROT, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_CZYTAJ, K1_OB_OBRAZ_SKROT + 1, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA)); /* 2b: place 1 */
    EXPECT(ok(K(K1_KOM_SKARB_CZYTAJ, k1_ob_obrazu(1, K1_OBRAZ_KAWALKI), 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ_NOWY, 1, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_CZYTAJ, K1_OB_OBRAZ_KONIEC + 1, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_CZYTAJ, K1_OB_OBRAZ - 1, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ + 3, (int32_t)K1_OBRAZ_KAWALEK, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_DANE, K1_OB_OBRAZ + 3, (int32_t)K1_OBRAZ_KAWALEK, 0, 0, 0, 0), K1_KIER_OD_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ + 3, (int32_t)K1_OBRAZ_KAWALEK + 1, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_ZAPISZ, K1_OB_DYSK + 3, (int32_t)K1_OBRAZ_KAWALEK, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(k1_strefa_ze_sklepu(K1_STREFA_APLIKACJA_PROBNA) && !k1_strefa_ze_sklepu(K1_STREFA_OGOLNA) &&
           !k1_strefa_ze_sklepu(0) && !k1_strefa_ze_sklepu(K1_STREFY_MAKS + 1));
    /* STREFY_STAN: the bits of the zones that exist, flags 0/1, no zone remembers without a disk */
    EXPECT(ok(K(K1_KOM_STREFY_STAN, 0, wszystkie, 1, 1, wszystkie, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFY_STAN, 0, 6, 0, 1, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(ok(K(K1_KOM_STREFY_STAN, 0, 0, 1, 0, 2, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 6, 1, 0, 0, 0), K1_KIER_OD_NADZORCY)); /* remembers without a disk */
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, wszystkie + 1, 1, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 0, 2, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 0, 1, 1, -1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 0, 1, 1, 0, 1), K1_KIER_OD_NADZORCY)); /* closing, but not running */
    EXPECT(ok(K(K1_KOM_STREFY_STAN, 0, 0, 1, 1, 6, 2), K1_KIER_OD_NADZORCY));  /* 0.10.2: zone 2 is closing */
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 0, 1, 1, 6, 3), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 0, 1, 1, wszystkie, -1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 1, 0, 1, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFY_STAN, 0, 0, 1, 1, 0, 0), K1_KIER_DO_NADZORCY)); /* from nadzorca only */
    /* 0.10.7 step 6: WYLACZANIE — nadzorca → ekran on the control channel only, a = 0 / 1, nothing else */
    EXPECT(ok(K(K1_KOM_WYLACZANIE, 0, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE) && ok(K(K1_KOM_WYLACZANIE, 0, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_WYLACZANIE, 0, 2, 0, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_WYLACZANIE, 0, -1, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_WYLACZANIE, 1, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_WYLACZANIE, 0, 0, 0, 0, 0, 1), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_WYLACZANIE, 0, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU) && zle(K(K1_KOM_WYLACZANIE, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* Ustawienia → nadzorca */
    EXPECT(ok(K(K1_KOM_STREFA_TRWALOSC, 2, K1_JEDNORAZOWA, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_TRWALOSC, 4, K1_STALA, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_TRWALOSC, 2, 2, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_TRWALOSC, 2, 1, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_TRWALOSC, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_TRWALOSC, 2, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_WYCZYSC, 3, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_WYCZYSC, 3, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_WYCZYSC, K1_STREFY_MAKS + 1, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_WYCZYSZCZONO, 3, K1_STREFA_WYCZ_OK, (int32_t)K1_STREFA_DYSK_KAWALKI, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_WYCZYSZCZONO, 3, K1_STREFA_WYCZ_DZIALA, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_WYCZYSZCZONO, 3, K1_STREFA_WYCZ_MAKS + 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_WYCZYSZCZONO, 3, 0, (int32_t)K1_STREFA_DYSK_KAWALKI + 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_WYCZYSZCZONO, 3, 0, -1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    /* 0.10.1 step 2 (ADR 0044): the zone's memory from its VMM, the balloon's target to it */
    EXPECT(ok(K(K1_KOM_STREFA_PAMIEC, 0, 1700, 812, 0, 0, 3000), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_PAMIEC, 0, 0, -1, 0, 0, 0), K1_KIER_DO_NADZORCY));               /* no statistics yet */
    EXPECT(ok(K(K1_KOM_STREFA_PAMIEC, 0, K1_STREFA_PAMIEC_MAKS, 0, K1_STREFA_PAMIEC_MAKS, K1_STREFA_PAMIEC_MAKS, INT32_MAX),
              K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 1, 1700, 812, 0, 0, 0), K1_KIER_DO_NADZORCY));          /* obiekt */
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, K1_STREFA_PAMIEC_MAKS + 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, -1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, 0, -2, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, 0, 0, -1, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, 0, 0, 0, K1_STREFA_PAMIEC_MAKS + 1, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, 0, 0, 0, 0, -1), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PAMIEC, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));             /* from the VMM only */
    EXPECT(ok(K(K1_KOM_STREFA_BALON, 2, 512, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_BALON, 1, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));               /* the test program */
    EXPECT(zle(K(K1_KOM_STREFA_BALON, 0, 512, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));            /* no zone */
    EXPECT(zle(K(K1_KOM_STREFA_BALON, 2, -1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_BALON, 2, K1_STREFA_PAMIEC_MAKS + 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_BALON, 2, 512, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_BALON, 2, 512, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    /* 0.10.2 step 1: closing in the background — the VMM says it, nadzorca asks it (power off) */
    EXPECT(ok(K(K1_KOM_STREFA_ZAMYKA, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMYKA, 2, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMYKA, 0, 0, 0, 0, 0, 1), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMYKA, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    /* 0.14.0 step 2b: the guest's first picture in the window */
    EXPECT(ok(K(K1_KOM_STREFA_OBRAZ_W_OKNIE, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ_W_OKNIE, 1, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ_W_OKNIE, 0, 0, 0, 0, 0, 1), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ_W_OKNIE, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_ZAMKNIJ, 2, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMKNIJ, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMKNIJ, K1_STREFY_MAKS + 1, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMKNIJ, 2, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_ZAMKNIJ, 2, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY)); /* never from a zone */
    /* 0.10.1 step 3: the focus from gui, a session's share and "Mało pamięci" to Zasoby and gui */
    EXPECT(ok(K(K1_KOM_STREFA_FOKUS, 0, 2, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_FOKUS, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY)); /* no zone has the focus */
    EXPECT(zle(K(K1_KOM_STREFA_FOKUS, 0, K1_STREFY_MAKS + 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_FOKUS, 0, -1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_FOKUS, 1, 2, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_FOKUS, 0, 2, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_FOKUS, 0, 2, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_PRZYDZIAL, 2, 1180, 2950, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_PRZYDZIAL, 3, 3000, 2950, 0, 0, 0), K1_KIER_OD_NADZORCY)); /* more than its share: shrinking */
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, 0, 1180, 2950, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, K1_STREFY_MAKS + 1, 1180, 2950, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, 2, -1, 2950, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, 2, 1180, K1_STREFA_PAMIEC_MAKS + 1, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, 2, 1180, 2950, 2, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, 2, 1180, 2950, 1, 0, 7), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_PRZYDZIAL, 2, 1180, 2950, 1, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_MALO_PAMIECI, 0, 412, 0x6, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 0, 412, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));            /* no zone in it */
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 0, 412, 1 << K1_STREFY_MAKS, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 0, 412, -1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 0, -1, 0x6, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 2, 412, 0x6, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 0, 412, 0x6, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_MALO_PAMIECI, 0, 412, 0x6, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* nadzorca ↔ skarbiec: only a zone's profile is an owner whose data can be cleared this way */
    EXPECT(ok(K(K1_KOM_SKARB_WYCZYSC, 0, K1_PROFIL_STREFA_BANK, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_WYCZYSC, 0, K1_PROFIL_NOTATKI, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_WYCZYSC, 0, K1_WL_SYSTEM, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_WYCZYSC, 0, K1_PROFIL_STREFA_BANK, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_WYCZYSZCZONO, 0, K1_PROFIL_STREFA_OGOLNA, 0, 12, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_SKARB_WYCZYSZCZONO, 0, K1_PROFIL_STREFA_OGOLNA, K1_SKARB_IO, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKARB_WYCZYSZCZONO, 0, K1_PROFIL_STREFA_OGOLNA, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKARB_WYCZYSZCZONO, 0, K1_PROFIL_PLIKI, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* 0.10.10 step 1: the Instalator installs anew on the disk of the data — skarbiec gives the partition back */
    EXPECT(ok(K(K1_KOM_SKARB_ZWOLNIJ, 0, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_ZWOLNIJ, 1, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_ZWOLNIJ, 0, 0, 0, 0, 0, 1), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SKARB_ZWOLNIJ, 0, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_ZWOLNIONO, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKARB_ZWOLNIONO, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKARB_ZWOLNIONO, 0, 0, 0, 0, 0, 0), K1_KIER_OD_SKARBCA));
    /* the pieces of a zone's disk: object ids past K1_OB_MAKS, one piece at most; nothing between */
    EXPECT(ok(K(K1_KOM_SKARB_CZYTAJ, K1_OB_DYSK, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_USUN, K1_OB_DYSK + K1_STREFA_DYSK_KAWALKI - 1, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_CZYTAJ, K1_OB_DYSK + K1_STREFA_DYSK_KAWALKI, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_CZYTAJ, K1_OB_MAKS + 1, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_CZYTAJ, K1_OB_DYSK - 1, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_ZAPISZ, K1_OB_DYSK + 5, (int32_t)K1_STREFA_DYSK_KAWALEK + 1, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_SKARB_DANE, K1_OB_DYSK + 5, (int32_t)K1_STREFA_DYSK_KAWALEK + 1, 0, 0, 0, 0), K1_KIER_OD_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_DANE, K1_OB_DYSK + 5, (int32_t)K1_STREFA_DYSK_KAWALEK, 0, 0, 0, 0), K1_KIER_OD_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_WYNIK, K1_OB_DYSK + 5, K1_KOM_SKARB_CZYTAJ, K1_SKARB_BRAK, 0, 0, 0), K1_KIER_OD_SKARBCA));
    /* 0.10.5 step 4 (T12): ROZMIAR only from ekran — the smallest size up to a surface's largest (0.11.0 step 1: any
     * width — the zone's mode from the EDID), c 0/1/2 (2: full screen), the rest 0; a window surface that replaces the
     * old one (e=1), never a panel or the desktop */
    EXPECT(ok(K(K1_KOM_ROZMIAR, 1, K1_OKNO_MIN_SZER, K1_OKNO_MIN_WYS, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_ROZMIAR, 1, 1360, 680, 1, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_ROZMIAR, 1, 1366, 696, K1_ROZMIAR_ZMAKSYMALIZOWANY, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_ROZMIAR, 1, 1089, 601, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_ROZMIAR, 1, 1366, 768, K1_ROZMIAR_PELNY, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, 1360, 680, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, K1_OKNO_MIN_SZER - 1, 600, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, 800, K1_OKNO_MIN_WYS - 1, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, K1_POW_MAKS_BOK + 1, 600, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, 800, 600, 3, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, 800, 600, -1, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, 800, 600, 2, 1, 0), K1_KIER_OD_EKRANU));
    /* 0.11.0 step 1 (D1): PELNY_EKRAN only to ekran — a surface, a 0/1, the rest 0 */
    EXPECT(ok(K(K1_KOM_PELNY_EKRAN, 1, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_PELNY_EKRAN, 1, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_PELNY_EKRAN, 1, 1, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_PELNY_EKRAN, 0, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_PELNY_EKRAN, K1_POW_MAKS + 1, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_PELNY_EKRAN, 1, 2, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_PELNY_EKRAN, 1, 1, 1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_PELNY_EKRAN, 1, 1, 0, 0, 0, 1), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 1, 800, 600, 0, 1, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_ROZMIAR, 0, 800, 600, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_POWIERZCHNIA, 1, 1360, 680, K1_POW_OKNO, 0, 1), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_POWIERZCHNIA, 1, 1360, 680, K1_POW_OKNO, 0, 2), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_POWIERZCHNIA, 1, 1360, 680, K1_POW_OKNO, 1, 1), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_POWIERZCHNIA, 5, 1280, 800, K1_POW_PULPIT, 0, 1), K1_KIER_DO_EKRANU));
    /* 0.10.11 step 2 (ADR 0051): a buffer of the card for a zone's window — its number, size, row, start; with a
     * descriptor always, only to ekran; then "show it" with the damage */
    EXPECT(ok(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_STREFA_BUFOR, 1, K1_STREFA_BUFORY, 1, 1, 4, K1_STREFA_PRZES_MAKS), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_STREFA_BUFOR, 1, 2, K1_POW_MAKS_BOK, 8, K1_STREFA_KROK_MAKS, 4096), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 0, 1, 1366, 768, 1366 * 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 0, 1366, 768, 1366 * 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, K1_STREFA_BUFORY + 1, 1366, 768, 1366 * 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 0, 768, 1366 * 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, K1_POW_MAKS_BOK + 1, 768, K1_STREFA_KROK_MAKS, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 0, 1366 * 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4 - 4, 0), K1_KIER_DO_EKRANU)); /* a row too short */
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4 + 2, 0), K1_KIER_DO_EKRANU)); /* not a multiple of 4 */
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1, 1, K1_STREFA_KROK_MAKS + 4, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4, 2), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4, -4), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_BUFOR, 1, 1, 1366, 768, 1366 * 4, K1_STREFA_PRZES_MAKS + 4), K1_KIER_DO_EKRANU));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_BUFOR, K1_KIER_DO_EKRANU));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_STREFA_OBRAZ, K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_STREFA_OBRAZ, 1, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_STREFA_OBRAZ, 1, K1_STREFA_BUFORY, 10, 20, 300, 40), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ, 1, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU)); /* own pixels: ZATWIERDZ */
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ, 1, K1_STREFA_BUFORY + 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ, 9, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ, 1, 1, -1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ, 1, 1, 0, 0, K1_POW_MAKS_BOK + 1, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_STREFA_OBRAZ, 1, 1, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
}

/* 0.11.0 step 2 (ADR 0052): a file from a zone into Pliki — VMM ↔ nadzorca, nadzorca ↔ gui (k1_kom_pobrane.c). */
void pobrane(void)
{
    const int32_t kaw = (int32_t)K1_DOK_KAWALEK, d = K1_KIER_DO_NADZORCY, o = K1_KIER_OD_NADZORCY;
    EXPECT(ok(K(K1_KOM_STREFA_PLIK, 1, 2101473, 0, 17, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK, 7, 0, 256, 127, 0, 0), d)); /* 1 TiB: told, too big for Pliki */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 7, 1, 256, 127, 0, 0), d)); /* over K1_PS_ROZMIAR_MAKS */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 0, 10, 0, 5, 0, 0), d));    /* number 0 */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, 0, 0, 0), d));    /* no name */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, K1_DOK_NAZWA, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, 5, 0, 1), d));    /* reserved */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, 5, 0, 0), o));    /* from the VMM only */
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, kaw, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 4321, 2, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 4321, 2, 0, 0, 0), d)); /* a short piece that is not the last */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 0, 2, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, kaw + 1, 2, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 5, (int32_t)K1_DOK_KAWALKI_MAKS, 1, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_KONIEC, 3, K1_PS_W_BLAD, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KONIEC, 3, K1_PS_W_ZAPISANY, 0, 0, 0, 0), d)); /* the VMM never says "saved" */
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_WYSLIJ, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_GOTOWE, K1_PS_W_ODMOWA, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_DALEJ, 1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_GOTOWE, K1_PS_W_MAKS + 1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, 4, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_WYSLIJ, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_POBRANIE, K1_STREFA_OGOLNA, 2, 300, 0, 13, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE, 0, 2, 300, 0, 13, 0), o)); /* no zone */
    EXPECT(zle(K(K1_KOM_POBRANIE, K1_STREFY_MAKS + 1, 2, 300, 0, 13, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE, 2, 0, 300, 0, 13, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, -1), o));
    EXPECT(ok(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, 3, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, 1, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_MIEJSCE, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, -1, 0, 0, 0), o));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_PLIK, K1_KIER_DO_NADZORCY) &&
           k1_komunikat_z_deskryptorem(K1_KOM_STREFA_PLIK_KAWALEK, K1_KIER_DO_NADZORCY) &&
           k1_komunikat_z_deskryptorem(K1_KOM_POBRANIE, K1_KIER_OD_NADZORCY) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_STREFA_PLIK_ODP, K1_KIER_OD_NADZORCY));
    /* 0.11.0 step 3: a file to a zone and its changed version back */
    EXPECT(ok(K(K1_KOM_STREFA_PLIK, 1, 777, 0, 5, 3, 0), d));         /* d = K1's number of a file it sent */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 777, 0, 5, -1, 0), d));
    EXPECT(ok(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, 1), o));            /* e = 1: a changed version */
    EXPECT(zle(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, 2), o));
    EXPECT(ok(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_JAKO_NOWY, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_JAKO_NOWY + 1, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_OGOLNA, 1, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_DO_STREFY, K1_FOLDER_POBRANE, K1_STREFA_OGOLNA, 0, 0, 0, 0), K1_KIER_DO_SKARBCA)); /* a folder */
    EXPECT(zle(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_OGOLNA, K1_PS_TRYB_UPUSC, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_OGOLNA, K1_PS_TRYB_MAKS + 1, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, K1_PS_TRYB_UPUSC, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, K1_PS_TRYB_MAKS + 1, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, 1, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_DO_PLIK, 4, 0, 2, 9, 1, 0), o));        /* over 4 GiB */
    EXPECT(ok(K(K1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, K1_PS_TRYB_UPUSC, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, K1_PS_TRYB_MAKS + 1, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_DO_KAWALEK, 4, kaw, 3, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_DO_KAWALEK, 4, 0, 3, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_DALEJ, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_GOTOWE, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_GOTOWE, 2, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_WYSLIJ, 0, 0, 0, 0), d));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_DO_PLIK, K1_KIER_OD_NADZORCY) &&
           k1_komunikat_z_deskryptorem(K1_KOM_SKARB_DO_STREFY, K1_KIER_DO_NADZORCY) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_DOK_DO_STREFY, K1_KIER_DO_SKARBCA) && k1_kom_dok_prosba(K1_KOM_DOK_DO_STREFY));
    /* DOK_NOWY: the origin of a zone (K1_POCH_STREFA_OD + its number) for a file — no other number past K1's own */
    EXPECT(ok(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_PLIK, 8, 100, K1_POCH_STREFA_OD + 2, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_PLIK, 8, 100, K1_POCH_STREFA_OD, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_PLIK, 8, 100, K1_POCH_STREFA_OD + K1_STREFY_MAKS + 1, 0),
               K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_FOLDER, 8, 0, K1_POCH_STREFA_OD + 2, 0), K1_KIER_DO_SKARBCA));
    EXPECT(strcmp(k1_poch_nazwa(K1_POCH_STREFA_OD + K1_STREFA_OGOLNA), "z przeglądarki · Ogólna") == 0 &&
           strcmp(k1_poch_nazwa(K1_POCH_STREFA_OD + K1_STREFA_PROBNA), "ze strefy próbnej") == 0 &&
           k1_poch_dobre(K1_POCH_STREFA_OD + 1) && !k1_poch_dobre(K1_POCH_MAKS + 1) && !k1_poch_dobre(0));
}

/* 0.11.0 step 4 (ADR 0052, T6): dragging between windows — ekran and its clients, ekran → a zone's VMM */
void przeciaganie(void)
{
    const enum k1_kanal_kierunek do_e = K1_KIER_DO_EKRANU, od_e = K1_KIER_OD_EKRANU;
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, 3, 1, K1_DOK_PIERWSZY, K1_FOLDER_OBRAZY), do_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_STALY, 1, 1, K1_FOLDER_MUZYKA, 0), do_e));    /* a standard folder */
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_PENDRIVE, 2, 0, 0, 0), do_e));               /* the stick's: no entry */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, 3, 1, 0, 0), od_e));                /* the direction */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 0, K1_PZ_FOLDER, 3, 1, 0, 0), do_e));                /* no surface */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_MAKS + 1, 1, 0, 0, 0), do_e));
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, 0, 0, 0, 0), do_e));                /* nothing dragged */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, K1_DOK_MAKS + 1, 0, 0, 0), do_e));
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, 2, 3, 0, 0), do_e));                /* more folders than entries */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, 1, 0, K1_DOK_PIERWSZY - 1, 0), do_e)); /* not an entry */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE, 1, K1_PZ_FOLDER, 1, 0, 0, -1), do_e));
    EXPECT(ok(K(K1_KOM_UPUSZCZANIE_CO, 2, K1_PZ_PULPIT, 1, 0, K1_DOK_PIERWSZY, K1_FOLDER_PULPIT), od_e));
    EXPECT(zle(K(K1_KOM_UPUSZCZANIE_CO, 2, K1_PZ_PULPIT, 1, 0, K1_DOK_PIERWSZY, K1_FOLDER_PULPIT), do_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE_CEL, 1, K1_PC_FOLDER, K1_FOLDER_PULPIT, 0, 0, 0), do_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE_CEL, 1, K1_PC_KOSZ, 0, 0, 0, 0), do_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE_CEL, 1, 0, 0, 0, 0, 0), do_e));                       /* nothing */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_CEL, 1, K1_PC_FOLDER, 0, 0, 0, 0), do_e));            /* a folder without its number */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_CEL, 1, K1_PC_KOSZ, 5, 0, 0, 0), do_e));
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_CEL, 1, K1_PC_STREFA, 1, 0, 0, 0), do_e));            /* a session: only ekran knows */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_CEL, 1, 0, 7, 0, 0, 0), do_e));
    EXPECT(ok(K(K1_KOM_UPUSZCZANIE, 2, -40, 900, K1_UP_RUCH, K1_MOD_CTRL, 0), od_e));
    EXPECT(ok(K(K1_KOM_UPUSZCZANIE, 2, 10, 20, K1_UP_UPUSC, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_UPUSZCZANIE, 2, 10, 20, K1_UP_UPUSC + 1, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_UPUSZCZANIE, 2, 10, 20, K1_UP_RUCH, K1_MOD_MASKA + 1, 0), od_e));
    EXPECT(zle(K(K1_KOM_UPUSZCZANIE, 2, 10, 20, K1_UP_RUCH, 0, 1), od_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE_GDZIE, 2, 1, 0, 0, 0, 0), od_e) && zle(K(K1_KOM_PRZECIAGANIE_GDZIE, 2, 2, 0, 0, 0, 0), od_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE_KONIEC, 2, K1_PC_STREFA, K1_STREFA_BANK, K1_MOD_CTRL, 0, 0), od_e));
    EXPECT(ok(K(K1_KOM_PRZECIAGANIE_KONIEC, 2, K1_PC_FOLDER, K1_DOK_PIERWSZY, 0, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_KONIEC, 2, K1_PC_STREFA, K1_STREFY_MAKS + 1, 0, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_KONIEC, 2, K1_PC_PENDRIVE, 0, 0, 0, 0), od_e));       /* never onto the stick */
    EXPECT(zle(K(K1_KOM_PRZECIAGANIE_KONIEC, 2, K1_PC_KOSZ, 0, 0, 1, 0), od_e));
    EXPECT(ok(K(K1_KOM_UPUSC_STREFA, 1, 0, 0, 1, 0, 0), od_e) && ok(K(K1_KOM_UPUSC_STREFA, 1, 1919, 1079, K1_PRZ_DO_STREFY_MAKS, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_UPUSC_STREFA, 1, -1, 0, 1, 0, 0), od_e) && zle(K(K1_KOM_UPUSC_STREFA, 1, 0, 0, 0, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_UPUSC_STREFA, 1, 0, 0, K1_PRZ_DO_STREFY_MAKS + 1, 0, 0), od_e) &&
           zle(K(K1_KOM_UPUSC_STREFA, 1, 0, 0, 1, 0, 0), do_e));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_PRZECIAGANIE, do_e) && !k1_komunikat_z_deskryptorem(K1_KOM_UPUSC_STREFA, od_e));
    /* step 5: the clipboard */
    EXPECT(ok(K(K1_KOM_SCHOWEK_USTAW, 1, 1, 0, 0, 0, 0), do_e) && ok(K(K1_KOM_SCHOWEK_USTAW, 1, 1 << 20, 0, 0, 0, 0), do_e));
    EXPECT(zle(K(K1_KOM_SCHOWEK_USTAW, 1, 0, 0, 0, 0, 0), do_e) && zle(K(K1_KOM_SCHOWEK_USTAW, 1, (1 << 20) + 1, 0, 0, 0, 0), do_e));
    EXPECT(zle(K(K1_KOM_SCHOWEK_USTAW, 1, 5, 1, 0, 0, 0), do_e) && zle(K(K1_KOM_SCHOWEK_USTAW, 1, 5, 0, 0, 0, 0), od_e));
    EXPECT(ok(K(K1_KOM_SCHOWEK_DAJ, 1, 0, 0, 0, 0, 0), do_e) && zle(K(K1_KOM_SCHOWEK_DAJ, 1, 1, 0, 0, 0, 0), do_e) &&
           zle(K(K1_KOM_SCHOWEK_DAJ, 0, 0, 0, 0, 0, 0), do_e));
    EXPECT(ok(K(K1_KOM_SCHOWEK, 1, 9, K1_STREFA_BANK, 0, 0, 0), od_e) && ok(K(K1_KOM_SCHOWEK, 1, 9, 0, 0, 0, 0), od_e));
    EXPECT(zle(K(K1_KOM_SCHOWEK, 1, 0, 0, 0, 0, 0), od_e) && zle(K(K1_KOM_SCHOWEK, 1, 9, K1_STREFY_MAKS + 1, 0, 0, 0), od_e) &&
           zle(K(K1_KOM_SCHOWEK, 1, 9, 0, 0, 0, 0), do_e));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_SCHOWEK_USTAW, do_e) && k1_komunikat_z_deskryptorem(K1_KOM_SCHOWEK, od_e) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_SCHOWEK_DAJ, do_e));
}
