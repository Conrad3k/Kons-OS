/* Host tests of Muzyka (0.17.5, ADR 0084): the order of the library and the names shown
 * (src/aplikacje/muzyka/kolejnosc.c) — by performer, album, number, title; a track without tags sorts by what stands for
 * it; the details under the badge. ASan/UBSan build. */
#include <string.h>

#include "k1_test_host.h"
#include "muzyka.h"

/* Muzyka's globals kolejnosc.c does not use, but muzyka.h declares */
struct k1_apl apl;
struct utwor utwory[K1_DOK_MAKS];
int n_utworow, kolejnosc[K1_DOK_MAKS];
const char *komunikat;

static struct utwor u[8];
static int n;

static void dodaj(const char *nazwa, const char *wyk, const char *album, int nr, const char *tytul)
{
    memset(&u[n], 0, sizeof u[n]);
    u[n].id = (uint32_t)(100 + n);
    strcpy(u[n].nazwa, nazwa);
    strcpy(u[n].o.wykonawca, wyk);
    strcpy(u[n].o.album, album);
    strcpy(u[n].o.tytul, tytul);
    u[n++].o.nr = nr;
}

static void t_nazwy(void)
{
    char b[K1_DOK_NAZWA];
    struct utwor x;
    memset(&x, 0, sizeof x);
    strcpy(x.nazwa, "Moja piosenka.flac");
    EXPECT(strcmp(muz_wykonawca(&x), "Nieznany wykonawca") == 0 && strcmp(muz_album(&x), "Bez albumu") == 0);
    EXPECT(strcmp(muz_tytul(&x, b, sizeof b), "Moja piosenka") == 0);
    strcpy(x.nazwa, ".flac"); /* only an extension: the name as it is */
    EXPECT(strcmp(muz_tytul(&x, b, sizeof b), ".flac") == 0);
    strcpy(x.nazwa, "bez kropki");
    EXPECT(strcmp(muz_tytul(&x, b, 5), "bez ") == 0); /* cut to the buffer */
    strcpy(x.o.tytul, "Z tagu");
    EXPECT(strcmp(muz_tytul(&x, b, sizeof b), "Z tagu") == 0);
}

static void t_kolejnosc(void)
{
    int kol[8];
    dodaj("c.mp3", "zespół", "Drugi", 2, "Dwa");
    dodaj("a.mp3", "Zespół", "Drugi", 1, "Jeden"); /* the same album: A-Z as a-z */
    dodaj("b.mp3", "Alfa", "Pierwszy", 0, "Bez numeru");
    dodaj("d.mp3", "Alfa", "Pierwszy", 3, "Trzy");  /* a number before none */
    dodaj("x.wav", "", "", 0, "");                  /* "Nieznany wykonawca" — between Alfa and Zespół */
    dodaj("e.mp3", "Alfa", "Pierwszy", 3, "Trzy");  /* all the same but the file's name */
    muz_uloz(u, n, kol);
    EXPECT(kol[0] == 3 && kol[1] == 5 && kol[2] == 2 && kol[3] == 4 && kol[4] == 1 && kol[5] == 0);
    EXPECT(muz_ten_sam_album(&u[0], &u[1]) && muz_ten_sam_album(&u[2], &u[3]) && !muz_ten_sam_album(&u[1], &u[2]));
    EXPECT(!muz_przed(&u[3], &u[3]) && muz_przed(&u[3], &u[5]) && !muz_przed(&u[5], &u[3]));
}

static void t_szczegoly(void)
{
    char t[96];
    struct k1_muz_opis o;
    memset(&o, 0, sizeof o);
    o.typ = K1_TYP_FLAC, o.bity = 24, o.czestotliwosc = 96000;
    muz_szczegoly(&o, t, sizeof t);
    EXPECT(strcmp(t, "FLAC  ·  24 bity  ·  96 kHz") == 0);
    o.bity = 16, o.czestotliwosc = 44100;
    muz_szczegoly(&o, t, sizeof t);
    EXPECT(strcmp(t, "FLAC  ·  16 bitów  ·  44,1 kHz") == 0);
    o.typ = K1_TYP_MP3, o.bity = 0, o.czestotliwosc = 0;
    muz_szczegoly(&o, t, sizeof t);
    EXPECT(strcmp(t, "MP3") == 0);
    o.typ = K1_TYP_VORBIS, o.czestotliwosc = 48000;
    muz_szczegoly(&o, t, 8); /* cut, not over */
    EXPECT(strlen(t) == 7);
}

int main(void)
{
    t_nazwy();
    t_kolejnosc();
    t_szczegoly();
    return K1_TEST_KONIEC("test_muzyka_aplikacja");
}
