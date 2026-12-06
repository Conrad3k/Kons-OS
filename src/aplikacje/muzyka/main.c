/* K1 Muzyka — native application: the user's music (0.17.5, ADR 0084). A simple library — the music files of the folder
 * Muzyka (and of the folders in it), by performer and album, each track with its number, title, performer, the quality
 * badge ("Lossless", "Hi-Res Lossless") and length — and a player: ⏮ ⏯ ⏭, the progress bar, what the file is. A double
 * click on a music file in Pliki or on the desktop plays it here; "Otwórz…" (Ctrl+O) — the file picker with music only.
 * Formats: MP3, FLAC, WAV, Ogg Vorbis (K1_TYPY of family "muzyka"). Keys: Space ⏯, ← → 10 s back / on, Ctrl+← Ctrl+→
 * (and the keyboard's own ⏮ ⏯ ⏭) the previous / next track, PageUp / PageDown the list.
 * Trust boundary: music files are hostile — Muzyka never decodes them (a music decoder in its own sandbox does,
 * dekoder.c); skarbiec lets it see only music (dane: biblioteka.c), read only; what comes back is checked (the
 * description field by field, the samples' size and seals). Sound: one stream to the sound service, the client "Muzyka"
 * (granie.c). Sandbox: UID 210, like every application (k1_uslugi.h): memfd for the window, no paths; channels from
 * nadzorca: fd 4 skarbiec, fd 5 the file to open, fd 6 nadzorca (a decoder, the sound service). Documentation:
 * docs/komponenty/aplikacje.md. */
#include <linux/input-event-codes.h>

#include "k1_klawiatura.h"
#include "k1_log.h"
#include "k1_uslugi.h"
#include "muzyka.h"

#define SKOK_S 10 /* ← → */

struct k1_apl apl;

static void rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    lista_rysuj(o, m);
    odtwarzacz_rysuj(o, m);
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    if (odtwarzacz_wskaznik(rodzaj, x, y, przycisk) && rodzaj != K1_WSK_WYJSCIE) {
        lista_wskaznik(K1_WSK_WYJSCIE, x, y, przycisk); /* nothing under the pointer in the list */
        return;
    }
    lista_wskaznik(rodzaj, x, y, przycisk);
}

static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    (void)x, (void)y, (void)dx;
    lista_przewin(dy);
}

static void skok(int s)
{
    uint64_t p = graj_pozycja(), d = (uint64_t)SKOK_S * K1_MUZ_CZESTOTLIWOSC;
    if (s < 0)
        graj_przewin(p > d ? p - d : 0);
    else
        graj_przewin(p + d);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (wartosc == 0)
        return;
    if (kod == KEY_O && (mody & K1_MOD_CTRL)) {
        wybierz();
    } else if ((kod == KEY_RIGHT && (mody & K1_MOD_CTRL)) || kod == KEY_NEXTSONG) {
        graj_krok(1);
    } else if ((kod == KEY_LEFT && (mody & K1_MOD_CTRL)) || kod == KEY_PREVIOUSSONG) {
        graj_krok(-1);
    } else if (mody & (K1_MOD_CTRL | K1_MOD_ALT)) {
        return;
    } else if (kod == KEY_SPACE || kod == KEY_PLAYPAUSE) {
        graj_pauza();
    } else if (kod == KEY_LEFT || kod == KEY_RIGHT) {
        skok(kod == KEY_LEFT ? -1 : 1);
    } else if (kod == KEY_PAGEUP || kod == KEY_PAGEDOWN) {
        lista_przewin((kod == KEY_PAGEUP ? -1 : 1) * K1_PRZEWIN_ZABEK * (LISTA_H / WIERSZ_H / K1_WIERSZE_NA_ZABEK));
    } else {
        return;
    }
    k1_apl_odswiez(&apl);
}

static int zegar(void)
{
    int a = granie_zegar(), b = dekoder_zegar();
    if (a >= 0)
        k1_apl_odswiez(&apl); /* the progress bar */
    return a < 0 ? b : b < 0 || a < b ? a : b;
}

static void zamykanie(void)
{
    granie_koniec();
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = K1_APL_MUZYKA;
    apl.szer = SZER;
    apl.wys = WYS;
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.zegar = zegar;
    apl.zamykanie = zamykanie;
    dekoder_start();
    granie_start();
    biblioteka_start();
    k1_apl_uruchom(&apl);
}
