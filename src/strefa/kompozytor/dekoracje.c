/* K1 kompozytor — who draws the window's frame (0.15.0, the owner's decision; kompozytor.h): zxdg_decoration_manager_v1
 * and zxdg_toplevel_decoration_v1. K1 draws the frame of every zone's window (the title, minimise, maximise, close:
 * ekran's strefy.c), so a program in the zone must not draw a second one. An Electron window with a frame draws its own
 * title bar with the three buttons unless the compositor offers this protocol: with it, Electron leaves the frame to us
 * (the stand, Electron 37: set_mode 2). Discord's main window has no frame — its bar is part of its page, this does not
 * change it. Every decoration gets "server_side" at once and after each set_mode or unset_mode — whatever the program
 * asks, K1's frame stays the only one. Nothing is kept: the object only answers. */
#include "kompozytor.h"

#define TRYB_SERWERA 2 /* zxdg_toplevel_decoration_v1.mode server_side */
#define D_CONFIGURE 0  /* zxdg_toplevel_decoration_v1.configure */

static void nic(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)o, (void)a;
}

static void tryb(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)a;
    zdarzenie(o, D_CONFIGURE, "u", TRYB_SERWERA);
}

static void nowa(struct klient *k, struct obiekt *o, union arg *a)
{
    struct obiekt *n;
    if (obiekt_typu(k, a[1].o, IF_TOPLEVEL, 0) == NULL)
        return;
    n = obiekt_nowy(k, a[0].u, IF_DEKORACJA, o->wersja);
    if (n != NULL)
        tryb(k, n, a);
}

static const struct zadanie z_m[] = { { "destroy", "", nic, 1 }, { "get_toplevel_decoration", "no", nowa, 0 } };
static const struct zadanie z_d[] = { { "destroy", "", nic, 1 }, { "set_mode", "u", tryb, 0 },
                                      { "unset_mode", "", tryb, 0 } };

const struct obsluga ob_dekoracje = OBSLUGA(z_m, NULL, NULL);
const struct obsluga ob_dekoracja = OBSLUGA(z_d, NULL, NULL);
