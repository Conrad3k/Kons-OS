/* Host test: a touchpad in its own mode (src/wejscie/touchpad.c, 0.10.0 step 4) — motion, two finger scrolling in
 * the natural direction (D8), taps, a clickpad's buttons, and that every K1 event it makes is a valid one; 0.14.8 step 4:
 * a "precision" pad on I2C (hid-multitouch) that marks a resting palm. */
#include <string.h>

#include "k1_test_host.h"
#include "touchpad.h"

#define MAKS 4096

static struct k1_zdarzenie wyniki[MAKS];
static int n_wynikow, zle_zdarzenia;
static struct touchpad tp;
static int64_t teraz; /* ms */

static void zbierz(const struct k1_zdarzenie *z)
{
    struct k1_zdarzenie s;
    if (k1_zdarzenie_sprawdz(z, sizeof *z, &s) != 0)
        zle_zdarzenia++;
    if (n_wynikow < MAKS)
        wyniki[n_wynikow++] = *z;
}

static void ev(int typ, int kod, int wartosc)
{
    struct input_event e;
    memset(&e, 0, sizeof e);
    e.input_event_sec = (long)(teraz / 1000);
    e.input_event_usec = (long)(teraz % 1000) * 1000;
    e.type = (uint16_t)typ;
    e.code = (uint16_t)kod;
    e.value = wartosc;
    tp_zdarzenie(&tp, &e, zbierz);
}

static void syn(int64_t za_ms)
{
    ev(EV_SYN, SYN_REPORT, 0);
    teraz += za_ms;
}

static const int narzedzia[] = { 0, BTN_TOOL_FINGER, BTN_TOOL_DOUBLETAP, BTN_TOOL_TRIPLETAP };

/* `palce` fingers at (x, y) (units: 40 a millimetre, the pad 100 × 60 mm), one frame. */
static void palce(int ile, int x, int y)
{
    static int bylo;
    if (bylo != ile) {
        if (bylo > 0)
            ev(EV_KEY, narzedzia[bylo], 0);
        if (ile > 0)
            ev(EV_KEY, narzedzia[ile], 1);
        ev(EV_KEY, BTN_TOUCH, ile > 0);
        bylo = ile;
    }
    if (ile > 0) {
        ev(EV_ABS, ABS_X, x);
        ev(EV_ABS, ABS_Y, y);
    }
    syn(12);
}

static void nowy(int przyciskowy)
{
    struct input_absinfo ax = { .minimum = 0, .maximum = 4000, .resolution = 40 };
    struct input_absinfo ay = { .minimum = 0, .maximum = 2400, .resolution = 40 };
    tp_start(&tp, &ax, &ay, przyciskowy);
    n_wynikow = 0;
    teraz = 100000;
}

/* Sums of what came out. */
static int32_t suma(int typ, int dy)
{
    int32_t s = 0;
    int i;
    for (i = 0; i < n_wynikow; i++)
        if (wyniki[i].typ == typ)
            s += dy ? wyniki[i].dy : wyniki[i].dx;
    return s;
}

static int ile(int typ)
{
    int i, n = 0;
    for (i = 0; i < n_wynikow; i++)
        n += wyniki[i].typ == typ;
    return n;
}

/* Exactly one click of button `kod` (down, then up) and no other button. */
static int klik(int kod)
{
    int i, d = -1, g = -1, inne = 0;
    for (i = 0; i < n_wynikow; i++) {
        if (wyniki[i].typ != K1_ZD_PRZYCISK)
            continue;
        if (wyniki[i].kod != kod)
            inne++;
        else if (wyniki[i].wartosc == 1 && d < 0)
            d = i;
        else if (wyniki[i].wartosc == 0 && d >= 0 && g < 0)
            g = i;
        else
            inne++;
    }
    return d >= 0 && g > d && inne == 0;
}

/* One finger from x0 to x1 (y 1200) in `n` frames. */
static void przeciagnij_palcem(int x0, int x1, int n)
{
    int i;
    for (i = 0; i <= n; i++)
        palce(1, x0 + (x1 - x0) * i / n, 1200);
    palce(0, 0, 0);
}

/* 0.13.5 step 3 (T7): the built-in touchpad of an older MacBook (bcm5974, Wellspring 8 — MacBook Air 2013–2015: x
 * -4620…5140, y -150…6600, no resolution; the whole pad is a button). The driver turns y around itself (top = small y),
 * so K1 sees it as any touchpad: about 98 units a millimetre (a pad taken as 100 mm wide). */
#define BCM_MM 98
static void bcm5974(void)
{
    struct input_absinfo ax = { .minimum = -4620, .maximum = 5140 }, ay = { .minimum = -150, .maximum = 6600 };
    int i;
    int32_t s;
    tp_start(&tp, &ax, &ay, 1);
    n_wynikow = 0;
    for (i = 0; i <= 20; i++) /* 10 mm to the right, 0.5 mm a frame: like a pad that says its resolution */
        palce(1, i * 10 * BCM_MM / 20, 3300);
    palce(0, 0, 0);
    s = suma(K1_ZD_RUCH, 0);
    EXPECT(s > 30 && s < 120 && suma(K1_ZD_RUCH, 1) == 0 && ile(K1_ZD_PRZYCISK) == 0);
    tp_start(&tp, &ax, &ay, 1);
    n_wynikow = 0;
    for (i = 0; i <= 32; i++) /* two fingers up 16 mm: two notches */
        palce(2, 0, 4000 - i * BCM_MM / 2);
    palce(0, 0, 0);
    s = suma(K1_ZD_PRZEWIJANIE, 1);
    EXPECT(s >= 2 * K1_ZD_ZABEK - 30 && s <= 2 * K1_ZD_ZABEK && ile(K1_ZD_RUCH) == 0);
    tp_start(&tp, &ax, &ay, 1);
    n_wynikow = 0;
    palce(1, 0, 3300), palce(1, 2, 3301), palce(0, 0, 0); /* a tap */
    EXPECT(klik(BTN_LEFT));
    tp_start(&tp, &ax, &ay, 1);
    n_wynikow = 0;
    palce(1, 4900, 6500), palce(1, 4900, 6500); /* the pad pressed in its lower right corner: right */
    ev(EV_KEY, BTN_LEFT, 1), syn(12), ev(EV_KEY, BTN_LEFT, 0), syn(12);
    palce(0, 0, 0);
    EXPECT(klik(BTN_RIGHT));
}

/* 0.14.8 step 4 (ADR 0078, T10): a "precision" pad as hid-multitouch gives it — slots (only the values that changed, as
 * the input core passes them), a palm as a contact with MT_TOOL_PALM, and the pointer emulation that counts the palm too:
 * BTN_TOUCH, BTN_TOOL_* and ABS_X/ABS_Y of the oldest contact. */
struct kontakt {
    int id, x, y, dlon; /* id < 0: none */
};
static struct kontakt pad[TP_SLOTY];

static void pad_nowy(int z_dlonmi)
{
    nowy(1);
    if (z_dlonmi)
        tp_dlonie(&tp);
    memset(pad, 0, sizeof pad);
    for (int i = 0; i < TP_SLOTY; i++)
        pad[i].id = -1;
}

/* One frame with contacts k[0..2] in slots 0..2. */
static void pad_ramka(const struct kontakt k[3])
{
    static const int narz[] = { 0, BTN_TOOL_FINGER, BTN_TOOL_DOUBLETAP, BTN_TOOL_TRIPLETAP };
    int i, ile = 0, najstarszy = -1, bylo = 0;
    for (i = 0; i < 3; i++) {
        bylo += pad[i].id >= 0;
        if (k[i].id != pad[i].id || (k[i].id >= 0 && (k[i].dlon != pad[i].dlon || k[i].x != pad[i].x || k[i].y != pad[i].y)))
            ev(EV_ABS, ABS_MT_SLOT, i);
        if (k[i].id != pad[i].id)
            ev(EV_ABS, ABS_MT_TRACKING_ID, k[i].id);
        if (k[i].id >= 0) {
            if (k[i].dlon != pad[i].dlon)
                ev(EV_ABS, ABS_MT_TOOL_TYPE, k[i].dlon ? MT_TOOL_PALM : MT_TOOL_FINGER);
            if (k[i].x != pad[i].x)
                ev(EV_ABS, ABS_MT_POSITION_X, k[i].x);
            if (k[i].y != pad[i].y)
                ev(EV_ABS, ABS_MT_POSITION_Y, k[i].y);
            ile++;
            if (najstarszy < 0 || k[i].id < k[najstarszy].id)
                najstarszy = i;
        }
        pad[i] = k[i];
    }
    ev(EV_KEY, BTN_TOUCH, ile > 0);
    if (bylo != ile && bylo > 0)
        ev(EV_KEY, narz[bylo], 0);
    if (bylo != ile && ile > 0)
        ev(EV_KEY, narz[ile], 1);
    if (najstarszy >= 0) {
        ev(EV_ABS, ABS_X, k[najstarszy].x);
        ev(EV_ABS, ABS_Y, k[najstarszy].y);
    }
    syn(12);
}

#define BRAK { -1, 0, 0, 0 }
static void precyzyjny(void)
{
    int i;
    /* a palm resting at the bottom (the oldest contact) and a finger moving 10 mm right: the pointer follows the finger,
     * nothing scrolls; the same frames on a pad without palms are two fingers — they scroll and the pointer stays */
    for (int z = 1; z >= 0; z--) {
        pad_nowy(z);
        for (i = 0; i <= 20; i++) {
            struct kontakt k[3] = { { 1, 500, 2200, 1 }, { 2, 2000 + i * 20, 1000, 0 }, BRAK };
            pad_ramka(k);
        }
        pad_ramka((struct kontakt[3]){ BRAK, BRAK, BRAK });
        if (z)
            EXPECT(suma(K1_ZD_RUCH, 0) > 30 && suma(K1_ZD_RUCH, 0) < 120 && ile(K1_ZD_PRZEWIJANIE) == 0);
        else
            EXPECT(ile(K1_ZD_RUCH) == 0);
    }
    /* only a palm, moving: nothing at all */
    pad_nowy(1);
    for (i = 0; i <= 20; i++)
        pad_ramka((struct kontakt[3]){ { 7, 1000 + i * 40, 1500, 1 }, BRAK, BRAK });
    pad_ramka((struct kontakt[3]){ BRAK, BRAK, BRAK });
    EXPECT(n_wynikow == 0);
    /* a tap with the palm resting: left */
    pad_nowy(1);
    pad_ramka((struct kontakt[3]){ { 1, 500, 2200, 1 }, BRAK, BRAK });
    pad_ramka((struct kontakt[3]){ { 1, 500, 2200, 1 }, { 2, 2000, 1000, 0 }, BRAK });
    pad_ramka((struct kontakt[3]){ { 1, 500, 2200, 1 }, BRAK, BRAK });
    EXPECT(klik(BTN_LEFT));
    /* two fingers up 16 mm with a palm: they scroll (+2 notches) */
    pad_nowy(1);
    for (i = 0; i <= 32; i++)
        pad_ramka((struct kontakt[3]){ { 1, 500, 2200, 1 }, { 2, 1800, 1600 - i * 20, 0 }, { 3, 2200, 1600 - i * 20, 0 } });
    pad_ramka((struct kontakt[3]){ BRAK, BRAK, BRAK });
    EXPECT(suma(K1_ZD_PRZEWIJANIE, 1) >= 2 * K1_ZD_ZABEK - 30 && ile(K1_ZD_RUCH) == 0);
    /* the pad presses with a palm in the lower right corner and one finger elsewhere: the left button */
    pad_nowy(1);
    pad_ramka((struct kontakt[3]){ { 1, 3700, 2350, 1 }, { 2, 1000, 1000, 0 }, BRAK });
    pad_ramka((struct kontakt[3]){ { 1, 3700, 2350, 1 }, { 2, 1000, 1000, 0 }, BRAK });
    ev(EV_KEY, BTN_LEFT, 1), syn(12), ev(EV_KEY, BTN_LEFT, 0), syn(12);
    pad_ramka((struct kontakt[3]){ BRAK, BRAK, BRAK });
    EXPECT(klik(BTN_LEFT));
    /* the moving finger lifts and another lands far away in the same frame: no jump of the pointer */
    pad_nowy(1);
    for (i = 0; i <= 10; i++)
        pad_ramka((struct kontakt[3]){ { 4, 1000 + i * 20, 1000, 0 }, BRAK, BRAK });
    pad_ramka((struct kontakt[3]){ BRAK, { 5, 3500, 2000, 0 }, BRAK });
    pad_ramka((struct kontakt[3]){ BRAK, { 5, 3510, 2000, 0 }, BRAK });
    EXPECT(suma(K1_ZD_RUCH, 0) > 0 && suma(K1_ZD_RUCH, 0) < 60 && suma(K1_ZD_RUCH, 1) < 5);
    /* a finger the pad turns into a palm while it moves: the pointer stops */
    pad_nowy(1);
    for (i = 0; i <= 10; i++)
        pad_ramka((struct kontakt[3]){ { 4, 1000 + i * 20, 1000, 0 }, BRAK, BRAK });
    n_wynikow = 0;
    for (i = 0; i <= 10; i++)
        pad_ramka((struct kontakt[3]){ { 4, 1200 + i * 40, 1000, 1 }, BRAK, BRAK });
    pad_ramka((struct kontakt[3]){ BRAK, BRAK, BRAK });
    EXPECT(n_wynikow == 0);
    /* hostile: slots outside the table, ids and positions out of range — only valid events */
    pad_nowy(1);
    ev(EV_ABS, ABS_MT_SLOT, TP_SLOTY), ev(EV_ABS, ABS_MT_TRACKING_ID, 3), ev(EV_ABS, ABS_MT_POSITION_X, 9999999);
    ev(EV_ABS, ABS_MT_SLOT, -5), ev(EV_ABS, ABS_MT_TRACKING_ID, -77), syn(12);
    ev(EV_ABS, ABS_MT_SLOT, 1), ev(EV_ABS, ABS_MT_TRACKING_ID, 9), ev(EV_ABS, ABS_MT_POSITION_X, -2147483647 - 1);
    ev(EV_ABS, ABS_MT_POSITION_Y, 2147483647), ev(EV_ABS, ABS_MT_TOOL_TYPE, 12345), syn(12);
    ev(EV_ABS, ABS_MT_POSITION_X, 2147483647), syn(12), ev(EV_ABS, ABS_MT_TRACKING_ID, -1), syn(12);
    for (i = 0; i < n_wynikow; i++)
        EXPECT(wyniki[i].typ != K1_ZD_RUCH ||
               (wyniki[i].dx >= -K1_ZD_RUCH_MAX && wyniki[i].dx <= K1_ZD_RUCH_MAX));
}

int main(void)
{
    int i;
    int32_t wolno, szybko;

    /* one finger: the pointer moves right, no click (the finger moved and took longer than a tap) */
    nowy(0);
    przeciagnij_palcem(1000, 1400, 20); /* 10 mm, 0.5 mm a frame */
    wolno = suma(K1_ZD_RUCH, 0);
    EXPECT(wolno > 30 && wolno < 120);
    EXPECT(suma(K1_ZD_RUCH, 1) == 0);
    EXPECT(ile(K1_ZD_PRZYCISK) == 0 && ile(K1_ZD_PRZEWIJANIE) == 0);
    /* the same 10 mm fast: further (but bounded) */
    nowy(0);
    przeciagnij_palcem(1000, 1400, 4); /* 2.5 mm a frame */
    szybko = suma(K1_ZD_RUCH, 0);
    EXPECT(szybko > wolno && szybko <= 10 * 16 + 1);
    /* left: negative */
    nowy(0);
    przeciagnij_palcem(1400, 1000, 20);
    EXPECT(suma(K1_ZD_RUCH, 0) < -30);

    /* taps: one finger = left, two = right, three = middle */
    nowy(0);
    palce(1, 2000, 1200), palce(1, 2002, 1201), palce(0, 0, 0);
    EXPECT(klik(BTN_LEFT));
    nowy(0);
    palce(1, 2000, 1200), palce(2, 2000, 1200), palce(2, 2001, 1200), palce(1, 2000, 1200), palce(0, 0, 0);
    EXPECT(klik(BTN_RIGHT));
    EXPECT(ile(K1_ZD_PRZEWIJANIE) == 0);
    nowy(0);
    palce(3, 2000, 1200), palce(3, 2000, 1200), palce(0, 0, 0);
    EXPECT(klik(BTN_MIDDLE));
    /* not a tap: too long, moved too far, right after a key */
    nowy(0);
    for (i = 0; i < 20; i++)
        palce(1, 2000, 1200);
    palce(0, 0, 0);
    EXPECT(ile(K1_ZD_PRZYCISK) == 0);
    nowy(0);
    palce(1, 2000, 1200), palce(1, 2200, 1200), palce(0, 0, 0); /* 5 mm */
    EXPECT(ile(K1_ZD_PRZYCISK) == 0);
    nowy(0);
    tp_klawisz(&tp, teraz - 100);
    palce(1, 2000, 1200), palce(0, 0, 0);
    EXPECT(ile(K1_ZD_PRZYCISK) == 0);
    teraz += TP_PISANIE_MS;
    palce(1, 2000, 1200), palce(0, 0, 0);
    EXPECT(klik(BTN_LEFT));

    /* two fingers up 16 mm: natural (D8) — the content goes up, further down: +2 notches; no pointer, no click */
    nowy(0);
    for (i = 0; i <= 32; i++)
        palce(2, 2000, 1600 - i * 20);
    palce(0, 0, 0);
    EXPECT(suma(K1_ZD_PRZEWIJANIE, 1) >= 2 * K1_ZD_ZABEK - 30 && suma(K1_ZD_PRZEWIJANIE, 1) <= 2 * K1_ZD_ZABEK);
    EXPECT(suma(K1_ZD_PRZEWIJANIE, 0) == 0);
    EXPECT(ile(K1_ZD_RUCH) == 0 && ile(K1_ZD_PRZYCISK) == 0);
    for (i = 0; i < n_wynikow; i++)
        EXPECT(wyniki[i].kod == K1_ZD_TOUCHPAD);
    /* two fingers down: back up the page */
    nowy(0);
    for (i = 0; i <= 32; i++)
        palce(2, 2000, 800 + i * 20);
    palce(0, 0, 0);
    EXPECT(suma(K1_ZD_PRZEWIJANIE, 1) <= -2 * K1_ZD_ZABEK + 30);
    /* two fingers to the right: the content follows them — the view goes left */
    nowy(0);
    for (i = 0; i <= 32; i++)
        palce(2, 1000 + i * 20, 1200);
    palce(0, 0, 0);
    EXPECT(suma(K1_ZD_PRZEWIJANIE, 0) <= -2 * K1_ZD_ZABEK + 30 && suma(K1_ZD_PRZEWIJANIE, 1) == 0);
    /* below the threshold: nothing */
    nowy(0);
    for (i = 0; i <= 20; i++)
        palce(2, 2000, 1200 - i * 2); /* 1 mm, slowly */
    palce(0, 0, 0);
    EXPECT(ile(K1_ZD_PRZEWIJANIE) == 0);

    /* a clickpad: a press in the lower right corner is the right button, elsewhere the left, with two fingers right */
    nowy(1);
    palce(1, 3600, 2300);
    ev(EV_KEY, BTN_LEFT, 1), syn(12);
    palce(1, 2000, 1000); /* the finger moves out of the corner: the release is still of the right button */
    ev(EV_KEY, BTN_LEFT, 0), syn(12);
    palce(0, 0, 0);
    EXPECT(klik(BTN_RIGHT));
    nowy(1);
    palce(1, 1000, 2300), palce(1, 1000, 2300);
    ev(EV_KEY, BTN_LEFT, 1), syn(12), ev(EV_KEY, BTN_LEFT, 0), syn(12);
    palce(0, 0, 0);
    EXPECT(klik(BTN_LEFT)); /* and no tap on top of it */
    nowy(1);
    palce(2, 2000, 1000), palce(2, 2000, 1000);
    ev(EV_KEY, BTN_LEFT, 1), syn(12), ev(EV_KEY, BTN_LEFT, 0), syn(12);
    palce(0, 0, 0);
    EXPECT(klik(BTN_RIGHT));
    /* not a clickpad: its buttons as they are */
    nowy(0);
    palce(1, 3600, 2300);
    ev(EV_KEY, BTN_LEFT, 1), syn(12), ev(EV_KEY, BTN_LEFT, 0), syn(12);
    palce(0, 0, 0);
    EXPECT(klik(BTN_LEFT));
    /* dragging: the button held, one finger moves the pointer even when a second one touches */
    nowy(1);
    palce(1, 1000, 2300), palce(1, 1000, 2300);
    ev(EV_KEY, BTN_LEFT, 1), syn(12);
    for (i = 0; i <= 10; i++)
        palce(2, 1000 + i * 40, 2300);
    ev(EV_KEY, BTN_LEFT, 0), syn(12);
    palce(0, 0, 0);
    EXPECT(klik(BTN_LEFT) && suma(K1_ZD_RUCH, 0) > 0 && ile(K1_ZD_PRZEWIJANIE) == 0);

    /* hostile values: far outside the range, jumps, SYN_DROPPED — only valid events, bounded */
    nowy(1);
    palce(1, -100000, 100000);
    palce(1, 2147483647, -2147483647 - 1);
    ev(EV_SYN, SYN_DROPPED, 0);
    palce(2, 0, 0), palce(2, 4000, 2400), palce(2, 0, 0);
    ev(EV_KEY, BTN_TOOL_QUINTTAP, 1), syn(1);
    ev(EV_KEY, BTN_RIGHT, 7), syn(1), ev(EV_KEY, BTN_RIGHT, 0), syn(1);
    palce(0, 0, 0);
    for (i = 0; i < n_wynikow; i++)
        EXPECT(wyniki[i].typ != K1_ZD_RUCH ||
               (wyniki[i].dx >= -K1_ZD_RUCH_MAX && wyniki[i].dx <= K1_ZD_RUCH_MAX));
    /* a pad without a resolution from its driver still moves */
    {
        struct input_absinfo ax = { .minimum = 1000, .maximum = 5000 }, ay = { .minimum = 1000, .maximum = 4000 };
        tp_start(&tp, &ax, &ay, 0);
        n_wynikow = 0;
        przeciagnij_palcem(2000, 2400, 20);
        EXPECT(suma(K1_ZD_RUCH, 0) > 0);
    }
    bcm5974();
    precyzyjny();
    EXPECT(zle_zdarzenia == 0);
    return K1_TEST_KONIEC("test_touchpad");
}
