/* K1 dzwiek — the codec's sleep (0.18.1). While nothing plays and nobody hears the microphone, the service closes the
 * card's PCM nodes (playback and recording; the controls stay open — their events, the jacks): with no PCM open the kernel
 * puts the HDA codec to sleep (runtime PM, SND_HDA_POWER_SAVE_DEFAULT = 1 s) and, when it wakes, sets it up again from the
 * start, with what is in the jacks then — as every Linux system with a sound server does. On the ASUS ROG Zephyrus G14
 * 2022 (Realtek ALC289) the kernel powers the outputs up only there (sound/hda/codecs/realtek/alc269.c, alc225_init: the
 * headphone path only when the jack is full at that moment): with the nodes always open, as until 0.18.0, its speakers
 * were silent and its headphones never came on unless they were in the jack at the start. A new stream or listener: the
 * service asks nadzorca for the nodes again (DZWIEK_OBUDZ on fd 3); a jack changes while the nodes are open: they are
 * closed, and asked for again KODEK_PO_GNIEZDZIE_S later (the codec has slept by then — the kernel sets it up for the
 * headphones or the speakers). The log: what happens, never a sample. */
#include <string.h>

#include "dzwiek.h"
#include "k1_kanal.h"
#include "k1_log.h"

#define KODEK_PO_GNIEZDZIE_S 1.5 /* the kernel's power_save (1 s) and a margin: the codec sleeps before we ask again */
#define KODEK_PONOW_S 2.0        /* no nodes after a request: ask again */

static double prosba_od = -1.0; /* when DZWIEK_OBUDZ went (no nodes came yet), else -1 */
static double nie_przed;        /* after a jack: no request before this time */
static int zamkniete;           /* we closed the nodes (the card is known, the codec may sleep) */

static int potrzebne(void)
{
    return klienci_strumienie() > 0 || mikrofon_slucha();
}

static void zamknij(const char *powod)
{
    karta_zamknij();
    nagr_odloz();
    zamkniete = 1;
    k1_log(TAG, "karta zamknięta (%s): kodek może zasnąć", powod);
}

/* Every pass of the loop: close the nodes nobody needs, ask for them when someone does. */
void kodek_okresowe(double t)
{
    int otwarte = karta_otwarta() || nagr_otwarta();
    if (otwarte && !karta_gra() && nagr_fd() < 0 && !potrzebne()) {
        zamknij("cisza");
        return;
    }
    if (!zamkniete || otwarte || !potrzebne() || t < nie_przed || (prosba_od >= 0 && t - prosba_od < KODEK_PONOW_S))
        return;
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_OBUDZ, 0, 0, 0, 0, 0, 0);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0) {
        k1_log(TAG, "prośba o kartę nie poszła do nadzorcy");
        return;
    }
    prosba_od = t;
    k1_log(TAG, "budzę kartę");
}

/* The playback node came (DZWIEK_KARTA ODTWARZANIE, the first or again): a stream waits — the card plays. */
void kodek_karta(void)
{
    if (zamkniete)
        k1_log(TAG, "karta obudzona");
    zamkniete = 0;
    prosba_od = -1.0;
    if (klienci_strumienie() > 0 && karta_obudz() != 0) {
        k1_log(TAG, "karta nie przyjęła parametrów po obudzeniu");
        klienci_zerwij();
    }
}

/* The jacks changed (kontrolki_zdarzenia): the kernel sets the codec up for the new output only when it wakes — the
 * nodes are closed now and asked for again a moment later, if anyone still needs them. */
void kodek_gniazdo(double t)
{
    if (!karta_otwarta() && !nagr_otwarta())
        return; /* closed: the codec wakes by itself on the jack's event and is set up with it */
    zamknij("gniazdo");
    nie_przed = t + KODEK_PO_GNIEZDZIE_S;
    prosba_od = -1.0;
}

/* For poll: how long until kodek_okresowe has something to do (ms), or `czas` when sooner. */
int kodek_czas(int czas, double t)
{
    double za;
    if (!zamkniete || !potrzebne())
        return czas;
    za = prosba_od >= 0 ? prosba_od + KODEK_PONOW_S - t : nie_przed - t;
    int ms = za <= 0 ? 0 : (int)(za * 1000.0) + 1;
    return czas < 0 || ms < czas ? ms : czas;
}
