/* K1 przybornik — the icons (K1_IK_*): strokes on a 24×24 grid, drawn with the signed distances of k1_rysuj.c.
 * Split from k1_rysuj.c before the speaker's levels (0.12.0 step 1: the file was at 560 lines). */
#include "k1_rysuj.h"
#include "k1_rysuj_wew.h"

#include <math.h>
#include <stddef.h>

enum { P_KRESKA = 1, P_OKRAG, P_PROST, P_KOLO, P_LUK, P_DISCORD };
struct prym {
    int typ;
    float a, b, c, d, e; /* kreska: x0 y0 x1 y1; okrag/kolo: cx cy r; prost: x y w h r; luk: cx cy r od do (deg) */
};

static const struct prym ik_zegar[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KRESKA, 12, 12, 12, 7.5f, 0 },
                                        { P_KRESKA, 12, 12, 15, 13.5f, 0 } };
static const struct prym ik_notatki[] = { { P_PROST, 5, 3, 14, 18, 2.5f }, { P_KRESKA, 8.5f, 8, 15.5f, 8, 0 },
                                          { P_KRESKA, 8.5f, 12, 15.5f, 12, 0 }, { P_KRESKA, 8.5f, 16, 12.5f, 16, 0 } };
static const struct prym ik_ustawienia[] = {
    { P_KRESKA, 4, 7, 20, 7, 0 },   { P_KRESKA, 4, 17, 20, 17, 0 }, { P_KOLO, 9, 7, 2.6f, 0, 0 },
    { P_KOLO, 15, 17, 2.6f, 0, 0 },
};
static const struct prym ik_glosnik[] = {
    { P_KRESKA, 4, 9.5f, 7.5f, 9.5f, 0 }, { P_KRESKA, 7.5f, 9.5f, 12, 5.5f, 0 }, { P_KRESKA, 12, 5.5f, 12, 18.5f, 0 },
    { P_KRESKA, 12, 18.5f, 7.5f, 14.5f, 0 }, { P_KRESKA, 7.5f, 14.5f, 4, 14.5f, 0 }, { P_KRESKA, 4, 14.5f, 4, 9.5f, 0 },
    { P_LUK, 12, 12, 4, 50, 130 },        { P_LUK, 12, 12, 7.5f, 45, 135 },
};
/* 0.12.0 step 1: the speaker's levels — its body (the six strokes above), one wave or a × */
#define GLOSNIK                                                                                                     \
    { P_KRESKA, 4, 9.5f, 7.5f, 9.5f, 0 }, { P_KRESKA, 7.5f, 9.5f, 12, 5.5f, 0 }, { P_KRESKA, 12, 5.5f, 12, 18.5f, 0 }, \
        { P_KRESKA, 12, 18.5f, 7.5f, 14.5f, 0 }, { P_KRESKA, 7.5f, 14.5f, 4, 14.5f, 0 }, { P_KRESKA, 4, 14.5f, 4, 9.5f, 0 }
static const struct prym ik_glosnik_cicho[] = { GLOSNIK, { P_LUK, 12, 12, 4, 50, 130 } };
static const struct prym ik_glosnik_wyciszony[] = { GLOSNIK, { P_KRESKA, 15.5f, 9.5f, 20.5f, 14.5f, 0 },
                                                    { P_KRESKA, 20.5f, 9.5f, 15.5f, 14.5f, 0 } };
static const struct prym ik_zasilanie[] = { { P_LUK, 12, 13, 7, 40, 320 }, { P_KRESKA, 12, 4, 12, 11, 0 } };
static const struct prym ik_restart[] = { { P_LUK, 12, 12, 7.5f, 60, 330 },
                                          { P_KRESKA, 18.5f, 5, 18.5f, 8.6f, 0 },
                                          { P_KRESKA, 18.5f, 8.6f, 14.9f, 8.6f, 0 } };
static const struct prym ik_zamknij[] = { { P_KRESKA, 7.5f, 7.5f, 16.5f, 16.5f, 0 }, { P_KRESKA, 16.5f, 7.5f, 7.5f, 16.5f, 0 } };
static const struct prym ik_minimalizuj[] = { { P_KRESKA, 7.5f, 12, 16.5f, 12, 0 } };
/* 0.10.5 step 4 (D8): maximize — a square; restore — two squares, the back one only where the front does not cover it */
static const struct prym ik_maksymalizuj[] = { { P_PROST, 6.5f, 6.5f, 11, 11, 2 } };
static const struct prym ik_przywroc[] = { { P_PROST, 5, 9, 10, 10, 2 }, { P_KRESKA, 9, 9, 9, 7, 0 },
                                          { P_KRESKA, 10.5f, 5.5f, 17, 5.5f, 0 }, { P_KRESKA, 18.5f, 7, 18.5f, 13.5f, 0 },
                                          { P_KRESKA, 18.5f, 15, 15, 15, 0 } };
/* 0.10.9 step 6 (D7): the mark of fast graphics — a chip with its pins */
static const struct prym ik_karta[] = {
    { P_PROST, 6.5f, 6.5f, 11, 11, 2 },     { P_PROST, 9.5f, 9.5f, 5, 5, 1 },       { P_KRESKA, 9.5f, 3.5f, 9.5f, 6.5f, 0 },
    { P_KRESKA, 14.5f, 3.5f, 14.5f, 6.5f, 0 }, { P_KRESKA, 9.5f, 17.5f, 9.5f, 20.5f, 0 }, { P_KRESKA, 14.5f, 17.5f, 14.5f, 20.5f, 0 },
    { P_KRESKA, 3.5f, 9.5f, 6.5f, 9.5f, 0 },  { P_KRESKA, 3.5f, 14.5f, 6.5f, 14.5f, 0 }, { P_KRESKA, 17.5f, 9.5f, 20.5f, 9.5f, 0 },
    { P_KRESKA, 17.5f, 14.5f, 20.5f, 14.5f, 0 },
};
/* 0.14.0 step 2a: the Sklep — a bag with its handle */
static const struct prym ik_sklep[] = { { P_PROST, 5, 9, 14, 11, 2 }, { P_LUK, 12, 9, 3.5f, -90, 90 },
                                        { P_KRESKA, 8.5f, 9, 8.5f, 8, 0 }, { P_KRESKA, 15.5f, 9, 15.5f, 8, 0 } };
static const struct prym ik_klodka[] = { { P_PROST, 5.5f, 10.5f, 13, 10, 2.5f }, { P_LUK, 12, 10.5f, 4, -90, 90 },
                                         { P_KRESKA, 8, 10.5f, 8, 9, 0 }, { P_KRESKA, 16, 10.5f, 16, 9, 0 } };
static const struct prym ik_info[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KOLO, 12, 8, 1.2f, 0, 0 },
                                       { P_KRESKA, 12, 11, 12, 16.5f, 0 } };
static const struct prym ik_mysz[] = { { P_PROST, 6.5f, 3.5f, 11, 17, 5.5f }, { P_KRESKA, 12, 7, 12, 10, 0 } };
static const struct prym ik_wyglad[] = { { P_PROST, 3.5f, 5, 17, 14, 2.5f }, { P_KRESKA, 6.5f, 16, 10.5f, 11, 0 },
                                        { P_KRESKA, 10.5f, 11, 13, 14, 0 }, { P_KRESKA, 13, 14, 15, 12, 0 },
                                        { P_KRESKA, 15, 12, 17.5f, 16, 0 }, { P_KOLO, 15.5f, 8.5f, 1.3f, 0, 0 } };

/* activity: a frame with a pulse line */
static const struct prym ik_zasoby[] = { { P_PROST, 3.5f, 4.5f, 17, 15, 2.5f }, { P_KRESKA, 6.5f, 13, 9.5f, 13, 0 },
                                        { P_KRESKA, 9.5f, 13, 11.5f, 8.5f, 0 }, { P_KRESKA, 11.5f, 8.5f, 13.5f, 15.5f, 0 },
                                        { P_KRESKA, 13.5f, 15.5f, 15, 12, 0 },  { P_KRESKA, 15, 12, 17.5f, 12, 0 } };
/* display: a monitor on a stand */
static const struct prym ik_ekran[] = { { P_PROST, 3.5f, 4.5f, 17, 12, 2 }, { P_KRESKA, 12, 16.5f, 12, 19.5f, 0 },
                                       { P_KRESKA, 8, 19.5f, 16, 19.5f, 0 } };

/* battery: a body with a terminal and a half fill (0.5.5, Ustawienia → Bateria) */
static const struct prym ik_bateria[] = { { P_PROST, 3.5f, 7.5f, 15, 9, 2 }, { P_KRESKA, 20.5f, 10.5f, 20.5f, 13.5f, 0 },
                                         { P_KRESKA, 6.5f, 12, 11.5f, 12, 0 } };

/* disk: a drive body, its line and the activity light (Instalator) */
static const struct prym ik_dysk[] = { { P_PROST, 3.5f, 5.5f, 17, 13, 2.5f }, { P_KRESKA, 3.5f, 13.5f, 20.5f, 13.5f, 0 },
                                       { P_KOLO, 16.5f, 16, 1.2f, 0, 0 } };

/* 0.9.0 step 7 (D1: sketch C): a network plug (RJ45) — its body, four contacts, the latch, the cable (not without one);
 * Wi-Fi: three arcs over a dot (the list of cards in Ustawienia → Sieć) */
#define WTYCZKA                                                                                                     \
    { P_PROST, 5, 6, 14, 11, 2 }, { P_KRESKA, 8.5f, 9.5f, 8.5f, 11.5f, 0 }, { P_KRESKA, 11, 9.5f, 11, 11.5f, 0 },  \
        { P_KRESKA, 13.5f, 9.5f, 13.5f, 11.5f, 0 }, { P_KRESKA, 16, 9.5f, 16, 11.5f, 0 }, { P_PROST, 9.5f, 17, 5, 2.5f, 0.6f }
static const struct prym ik_siec[] = { WTYCZKA, { P_KRESKA, 12, 19.5f, 12, 22.5f, 0 } };
static const struct prym ik_siec_bez[] = { WTYCZKA };
static const struct prym ik_wifi[] = { { P_LUK, 12, 19, 4.5f, -45, 45 }, { P_LUK, 12, 19, 9, -45, 45 },
                                       { P_LUK, 12, 19, 13.5f, -45, 45 }, { P_KOLO, 12, 19, 1.3f, 0, 0 } };

/* 0.10.0 step 2 (D1: A): a globe — its outline, the equator and a meridian (two arcs) */
static const struct prym ik_przegladarka[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KRESKA, 3.5f, 12, 20.5f, 12, 0 },
                                               { P_LUK, 19, 12, 9, -140, -40 }, { P_LUK, 5, 12, 9, 40, 140 } };

/* 0.10.5 step 1 (D1: icon B, the arrow turned down — the owner 2026-11-17): an arrow down in a circle — a version to get */
static const struct prym ik_aktualizacje[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KRESKA, 12, 7.5f, 12, 16.5f, 0 },
                                               { P_KRESKA, 8.5f, 13, 12, 16.5f, 0 }, { P_KRESKA, 12, 16.5f, 15.5f, 13, 0 } };

static const struct prym ik_kalkulator[] = {
    { P_PROST, 5.5f, 3, 13, 18, 2.5f }, { P_KRESKA, 8.5f, 7.5f, 15.5f, 7.5f, 0 }, { P_KOLO, 9, 12, 1.2f, 0, 0 },
    { P_KOLO, 12, 12, 1.2f, 0, 0 },     { P_KOLO, 15, 12, 1.2f, 0, 0 },          { P_KOLO, 9, 15.5f, 1.2f, 0, 0 },
    { P_KOLO, 12, 15.5f, 1.2f, 0, 0 },  { P_KOLO, 15, 15.5f, 1.2f, 0, 0 },       { P_KRESKA, 9, 18.5f, 15, 18.5f, 0 },
};
/* 0.8.0 Pliki: a folder (body and tab), a page with a folded corner, a picture (as Wygląd), Kosz (empty: two
 * ribs; full: a crumpled sheet inside), a note, a camera, a download into a tray, an arrow up */
static const struct prym ik_folder[] = { { P_PROST, 3.5f, 7.5f, 17, 11.5f, 2 }, { P_KRESKA, 4.5f, 7.5f, 6.5f, 5, 0 },
                                         { P_KRESKA, 6.5f, 5, 10, 5, 0 }, { P_KRESKA, 10, 5, 11.5f, 7.5f, 0 } };
static const struct prym ik_plik[] = { { P_KRESKA, 6, 3.5f, 13.5f, 3.5f, 0 },  { P_KRESKA, 13.5f, 3.5f, 18.5f, 8.5f, 0 },
                                       { P_KRESKA, 18.5f, 8.5f, 18.5f, 20.5f, 0 }, { P_KRESKA, 18.5f, 20.5f, 6, 20.5f, 0 },
                                       { P_KRESKA, 6, 20.5f, 6, 3.5f, 0 },     { P_KRESKA, 13.5f, 3.5f, 13.5f, 8.5f, 0 },
                                       { P_KRESKA, 13.5f, 8.5f, 18.5f, 8.5f, 0 } };
static const struct prym ik_kosz[] = { { P_KRESKA, 4.5f, 6.5f, 19.5f, 6.5f, 0 }, { P_KRESKA, 9.5f, 6.5f, 10, 4, 0 },
                                       { P_KRESKA, 10, 4, 14, 4, 0 },          { P_KRESKA, 14, 4, 14.5f, 6.5f, 0 },
                                       { P_KRESKA, 6.5f, 6.5f, 7.5f, 19.5f, 0 }, { P_KRESKA, 7.5f, 19.5f, 16.5f, 19.5f, 0 },
                                       { P_KRESKA, 16.5f, 19.5f, 17.5f, 6.5f, 0 }, { P_KRESKA, 10.5f, 10, 10.5f, 16, 0 },
                                       { P_KRESKA, 13.5f, 10, 13.5f, 16, 0 } };
static const struct prym ik_kosz_pelny[] = { { P_KRESKA, 4.5f, 6.5f, 19.5f, 6.5f, 0 }, { P_KRESKA, 9.5f, 6.5f, 10, 4, 0 },
                                             { P_KRESKA, 10, 4, 14, 4, 0 },          { P_KRESKA, 14, 4, 14.5f, 6.5f, 0 },
                                             { P_KRESKA, 6.5f, 6.5f, 7.5f, 19.5f, 0 }, { P_KRESKA, 7.5f, 19.5f, 16.5f, 19.5f, 0 },
                                             { P_KRESKA, 16.5f, 19.5f, 17.5f, 6.5f, 0 }, { P_KOLO, 12, 13, 3.2f, 0, 0 } };
static const struct prym ik_muzyka[] = { { P_KOLO, 8, 17, 2.4f, 0, 0 },          { P_KOLO, 15.5f, 15, 2.4f, 0, 0 },
                                         { P_KRESKA, 10.2f, 17, 10.2f, 6, 0 },    { P_KRESKA, 17.7f, 15, 17.7f, 4, 0 },
                                         { P_KRESKA, 10.2f, 6, 17.7f, 4, 0 } };
static const struct prym ik_wideo[] = { { P_PROST, 3.5f, 6.5f, 12, 11, 2.5f }, { P_KRESKA, 15.5f, 10.5f, 20.5f, 7.5f, 0 },
                                        { P_KRESKA, 20.5f, 7.5f, 20.5f, 16.5f, 0 }, { P_KRESKA, 20.5f, 16.5f, 15.5f, 13.5f, 0 } };
static const struct prym ik_pobrane[] = { { P_KRESKA, 12, 4, 12, 14.5f, 0 },      { P_KRESKA, 7.5f, 10, 12, 14.5f, 0 },
                                          { P_KRESKA, 12, 14.5f, 16.5f, 10, 0 },  { P_KRESKA, 4.5f, 15.5f, 4.5f, 19.5f, 0 },
                                          { P_KRESKA, 4.5f, 19.5f, 19.5f, 19.5f, 0 }, { P_KRESKA, 19.5f, 19.5f, 19.5f, 15.5f, 0 } };
static const struct prym ik_w_gore[] = { { P_KRESKA, 12, 19, 12, 5.5f, 0 }, { P_KRESKA, 6.5f, 11, 12, 5.5f, 0 },
                                         { P_KRESKA, 12, 5.5f, 17.5f, 11, 0 } };

/* 0.13.5 step 1 (D2: A): the microphone — its head, its holder, its stand; muted: crossed out */
#define MIKROFON                                                                                                    \
    { P_PROST, 9, 3.5f, 6, 11, 3 }, { P_LUK, 12, 11, 6.5f, 90, 270 }, { P_KRESKA, 12, 17.5f, 12, 20.5f, 0 },          \
        { P_KRESKA, 8.5f, 20.5f, 15.5f, 20.5f, 0 }
static const struct prym ik_mikrofon[] = { MIKROFON };
static const struct prym ik_mikrofon_wyciszony[] = { MIKROFON, { P_KRESKA, 4.5f, 3.5f, 19.5f, 20.5f, 0 } };

/* 0.14.4 (the owner 2026-12-03: "its real icon, 1:1"): Discord's own mark — the outline and its eyes, flattened from the
 * published path (simple-icons, Discord's brand mark) into 20 units across, centred on (12, 12); filled by the even-odd
 * rule (the eyes are holes). Points per polygon in discord_wielokaty. */
static const float discord_punkty[][2] = {
    { 18.93f, 5.64f }, { 17.88f, 5.20f }, { 17.07f, 4.92f }, { 15.98f, 4.61f }, { 14.86f, 4.38f }, { 14.79f, 4.41f },
    { 14.29f, 5.45f }, { 13.14f, 5.32f }, { 12.28f, 5.28f }, { 11.13f, 5.30f }, { 9.72f, 5.45f }, { 9.34f, 4.66f },
    { 9.20f, 4.41f }, { 9.13f, 4.38f }, { 8.02f, 4.61f }, { 6.92f, 4.92f }, { 6.12f, 5.20f }, { 5.06f, 5.64f },
    { 4.36f, 6.74f }, { 3.52f, 8.35f }, { 2.88f, 9.95f }, { 2.49f, 11.28f }, { 2.26f, 12.33f }, { 2.14f, 13.12f },
    { 2.02f, 14.44f }, { 2.01f, 16.01f }, { 2.08f, 17.05f }, { 2.11f, 17.10f }, { 3.38f, 17.95f }, { 4.64f, 18.64f },
    { 5.88f, 19.19f }, { 7.10f, 19.62f }, { 7.17f, 19.60f }, { 7.64f, 18.91f }, { 8.19f, 17.94f }, { 8.16f, 17.85f },
    { 7.36f, 17.51f }, { 6.60f, 17.10f }, { 6.59f, 17.00f }, { 6.90f, 16.75f }, { 8.04f, 17.18f }, { 9.12f, 17.51f },
    { 10.49f, 17.77f }, { 11.87f, 17.87f }, { 12.97f, 17.83f }, { 14.34f, 17.63f }, { 15.69f, 17.27f },
    { 17.08f, 16.75f }, { 17.40f, 17.00f }, { 17.39f, 17.10f }, { 16.62f, 17.51f }, { 15.83f, 17.85f },
    { 15.79f, 17.94f }, { 16.50f, 19.14f }, { 16.82f, 19.60f }, { 16.89f, 19.62f }, { 18.12f, 19.19f },
    { 19.36f, 18.64f }, { 20.36f, 18.10f }, { 21.38f, 17.46f }, { 21.89f, 17.10f }, { 21.98f, 16.16f },
    { 22.00f, 14.99f }, { 21.94f, 13.85f }, { 21.85f, 13.01f }, { 21.66f, 11.92f }, { 21.33f, 10.59f },
    { 20.79f, 9.05f }, { 19.97f, 7.32f }, { 19.56f, 6.60f }, { 8.68f, 14.78f }, { 8.44f, 14.76f }, { 7.99f, 14.62f },
    { 7.59f, 14.36f }, { 7.41f, 14.19f }, { 7.13f, 13.78f }, { 7.03f, 13.54f }, { 6.90f, 13.03f }, { 6.89f, 12.76f },
    { 6.90f, 12.49f }, { 7.03f, 11.98f }, { 7.13f, 11.74f }, { 7.41f, 11.34f }, { 7.77f, 11.02f }, { 7.98f, 10.90f },
    { 8.44f, 10.76f }, { 8.68f, 10.75f }, { 8.93f, 10.76f }, { 9.39f, 10.91f }, { 9.60f, 11.02f }, { 9.97f, 11.34f },
    { 10.12f, 11.53f }, { 10.35f, 11.98f }, { 10.47f, 12.49f }, { 10.48f, 12.76f }, { 10.42f, 13.30f },
    { 10.34f, 13.54f }, { 10.24f, 13.78f }, { 9.96f, 14.19f }, { 9.79f, 14.36f }, { 9.39f, 14.62f },
    { 8.93f, 14.76f }, { 15.33f, 14.78f }, { 15.09f, 14.76f }, { 14.63f, 14.62f }, { 14.23f, 14.36f },
    { 14.06f, 14.19f }, { 13.78f, 13.78f }, { 13.67f, 13.54f }, { 13.55f, 13.03f }, { 13.53f, 12.76f },
    { 13.55f, 12.49f }, { 13.67f, 11.98f }, { 13.77f, 11.74f }, { 14.05f, 11.34f }, { 14.42f, 11.02f },
    { 14.63f, 10.90f }, { 15.08f, 10.76f }, { 15.33f, 10.75f }, { 15.58f, 10.76f }, { 16.04f, 10.91f },
    { 16.25f, 11.02f }, { 16.61f, 11.34f }, { 16.76f, 11.53f }, { 16.99f, 11.98f }, { 17.07f, 12.23f },
    { 17.13f, 12.76f }, { 17.11f, 13.03f }, { 16.99f, 13.54f }, { 16.76f, 13.99f }, { 16.61f, 14.19f },
    { 16.43f, 14.36f }, { 16.04f, 14.62f }, { 15.58f, 14.76f },
};
static const int discord_wielokaty[] = { 70, 32, 32 };
static const struct prym ik_discord[] = { { P_DISCORD, 0, 0, 0, 0, 0 } };

/* The signed distance to Discord's mark: negative inside (an odd number of its edges to the left). */
static float sd_discord(float x, float y)
{
    float d = 1e9f;
    int w = 0, od = 0;
    for (size_t k = 0; k < sizeof discord_wielokaty / sizeof discord_wielokaty[0]; od += discord_wielokaty[k++])
        for (int i = 0, j = discord_wielokaty[k] - 1; i < discord_wielokaty[k]; j = i++) {
            const float *a = discord_punkty[od + j], *b = discord_punkty[od + i];
            d = fminf(d, k1_rw_sd_kreska(x, y, a[0], a[1], b[0], b[1]));
            if ((b[1] > y) != (a[1] > y) && x < (a[0] - b[0]) * (y - b[1]) / (a[1] - b[1]) + b[0])
                w = !w;
        }
    return w ? -d : d;
}

static float sd_prym(const struct prym *p, float x, float y, float g)
{
    switch (p->typ) {
    case P_KRESKA:
        return k1_rw_sd_kreska(x, y, p->a, p->b, p->c, p->d) - g / 2;
    case P_OKRAG:
        return fabsf(sqrtf((x - p->a) * (x - p->a) + (y - p->b) * (y - p->b)) - p->c) - g / 2;
    case P_KOLO:
        return sqrtf((x - p->a) * (x - p->a) + (y - p->b) * (y - p->b)) - p->c;
    case P_PROST:
        return fabsf(k1_rw_sd_box(x, y, p->a + p->c / 2, p->b + p->d / 2, p->c / 2, p->d / 2, p->e)) - g / 2;
    case P_LUK: {
        /* angle 0 = up, clockwise; the stroke between `od` and `do` (degrees) */
        float dx = x - p->a, dy = y - p->b, kat = atan2f(dx, -dy) * 57.29578f, srodek = (p->d + p->e) / 2,
              pol = (p->e - p->d) / 2, roz = kat - srodek;
        while (roz > 180)
            roz -= 360;
        while (roz < -180)
            roz += 360;
        if (fabsf(roz) <= pol)
            return fabsf(sqrtf(dx * dx + dy * dy) - p->c) - g / 2;
        {
            float k1 = (srodek + (roz > 0 ? pol : -pol)) / 57.29578f;
            return sqrtf((x - p->a - sinf(k1) * p->c) * (x - p->a - sinf(k1) * p->c) +
                         (y - p->b + cosf(k1) * p->c) * (y - p->b + cosf(k1) * p->c)) -
                   g / 2;
        }
    }
    case P_DISCORD:
        return sd_discord(x, y);
    default:
        return 1e9f;
    }
}

#define IK(t) { t, sizeof t / sizeof t[0] }
void k1_ikona(struct k1_obraz *o, enum k1_ikona ik, float x, float y, float rozmiar, uint32_t kolor)
{
    static const struct {
        const struct prym *p;
        size_t n;
    } t[] = {
        [K1_IK_ZEGAR] = IK(ik_zegar),       [K1_IK_NOTATKI] = IK(ik_notatki),
        [K1_IK_USTAWIENIA] = IK(ik_ustawienia), [K1_IK_GLOSNIK] = IK(ik_glosnik),
        [K1_IK_ZASILANIE] = IK(ik_zasilanie), [K1_IK_RESTART] = IK(ik_restart),
        [K1_IK_ZAMKNIJ] = IK(ik_zamknij),   [K1_IK_MINIMALIZUJ] = IK(ik_minimalizuj),
        [K1_IK_MAKSYMALIZUJ] = IK(ik_maksymalizuj), [K1_IK_PRZYWROC] = IK(ik_przywroc),
        [K1_IK_KLODKA] = IK(ik_klodka),     [K1_IK_INFO] = IK(ik_info),
        [K1_IK_MYSZ] = IK(ik_mysz),         [K1_IK_WYGLAD] = IK(ik_wyglad),
        [K1_IK_ZASOBY] = IK(ik_zasoby),     [K1_IK_EKRAN] = IK(ik_ekran),
        [K1_IK_BATERIA] = IK(ik_bateria),   [K1_IK_DYSK] = IK(ik_dysk),
        [K1_IK_KALKULATOR] = IK(ik_kalkulator),
        [K1_IK_FOLDER] = IK(ik_folder),     [K1_IK_PLIK] = IK(ik_plik),
        [K1_IK_OBRAZ] = IK(ik_wyglad),      [K1_IK_KOSZ] = IK(ik_kosz),
        [K1_IK_KOSZ_PELNY] = IK(ik_kosz_pelny), [K1_IK_MUZYKA] = IK(ik_muzyka),
        [K1_IK_WIDEO] = IK(ik_wideo),       [K1_IK_POBRANE] = IK(ik_pobrane),
        [K1_IK_W_GORE] = IK(ik_w_gore),     [K1_IK_SIEC] = IK(ik_siec),
        [K1_IK_SIEC_BEZ_KABLA] = IK(ik_siec_bez), [K1_IK_WIFI] = IK(ik_wifi),
        [K1_IK_PRZEGLADARKA] = IK(ik_przegladarka), [K1_IK_AKTUALIZACJE] = IK(ik_aktualizacje),
        [K1_IK_KARTA] = IK(ik_karta),
        [K1_IK_GLOSNIK_CICHO] = IK(ik_glosnik_cicho), [K1_IK_GLOSNIK_WYCISZONY] = IK(ik_glosnik_wyciszony),
        [K1_IK_MIKROFON] = IK(ik_mikrofon),   [K1_IK_MIKROFON_WYCISZONY] = IK(ik_mikrofon_wyciszony),
        [K1_IK_SKLEP] = IK(ik_sklep),       [K1_IK_DISCORD] = IK(ik_discord),
    };
    float s = rozmiar / 24.0f, g = 1.6f;
    int32_t x0, y0, x1, y1, i, j;
    size_t k;
    if ((unsigned)ik >= sizeof t / sizeof t[0] || t[ik].p == NULL ||
        !k1_rw_ramka(o, x, y, x + rozmiar, y + rozmiar, &x0, &y0, &x1, &y1))
        return;
    for (j = y0; j < y1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        for (i = x0; i < x1; i++) {
            float ux = ((float)i + 0.5f - x) / s, uy = ((float)j + 0.5f - y) / s, d = 1e9f;
            uint32_t c;
            for (k = 0; k < t[ik].n; k++)
                d = fminf(d, sd_prym(&t[ik].p[k], ux, uy, g));
            c = pokr(d * s);
            if (c)
                row[i] = mieszaj(row[i], kolor, c);
        }
    }
}

void k1_ikona_w_kole(struct k1_obraz *o, enum k1_ikona ik, float x, float y, float srednica, uint32_t kolo)
{
    k1_kolo(o, x + srednica / 2, y + srednica / 2, srednica / 2, kolo);
    /* the sign at 3/4 of the circle, a little above its centre (the eye sees it centred) */
    k1_ikona(o, ik, x + srednica * 0.125f, y + srednica * 0.115f, srednica * 0.75f, k1_kolor(0xffffff, 255));
}
