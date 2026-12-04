/* Host test (0.14.8 step 3, ADR 0077 T7): which card — the graphics card for ekran (one card; two cards, the screen on
 * the second; the "dGPU only" switch: the screen on the Radeon; no screen connected at all; a card with no connectors —
 * render only) and the sound card for the sound service (the HDMI of the graphics cards first, the speakers later). */
#include <stdio.h>

#include "k1_karty.h"
#include "k1_test_host.h"

static void t_zlacza(void)
{
    EXPECT(k1_zlacze_wbudowane("eDP-1") == 1);
    EXPECT(k1_zlacze_wbudowane("LVDS-1") == 1);
    EXPECT(k1_zlacze_wbudowane("DSI-2") == 1);
    EXPECT(k1_zlacze_wbudowane("HDMI-A-1") == 0);
    EXPECT(k1_zlacze_wbudowane("DP-1") == 0);
    EXPECT(k1_zlacze_wbudowane("eDPX-1") == 0);
    EXPECT(k1_zlacze_wbudowane("eDP") == 0);
    EXPECT(k1_zlacze_wbudowane("Unknown-1") == 0);
    EXPECT(k1_zlacze_wbudowane(NULL) == 0);
}

static void t_ekran(void)
{
    struct k1_karta_obrazu jedna[] = { { 0, 1, 1, 0 } };
    /* Zephyrus 14 (2022): card0 = Radeon RX 6700S (HDMI, nothing connected), card1 = the integrated card with the panel */
    struct k1_karta_obrazu dwie[] = { { 0, 2, 0, 0 }, { 1, 1, 1, 1 } };
    /* the same with "dGPU only" in the BIOS: the panel on the Radeon, the integrated card's eDP disconnected */
    struct k1_karta_obrazu mux[] = { { 0, 2, 1, 1 }, { 1, 1, 0, 0 } };
    /* lid closed, a monitor on the Radeon's HDMI */
    struct k1_karta_obrazu monitor[] = { { 0, 2, 1, 0 }, { 1, 1, 0, 0 } };
    /* nothing connected anywhere: the card with connectors, the lowest number */
    struct k1_karta_obrazu nic[] = { { 3, 0, 0, 0 }, { 2, 1, 0, 0 }, { 1, 2, 0, 0 } };
    /* render only (no connectors) first, then the card with the screen */
    struct k1_karta_obrazu bez[] = { { 0, 0, 0, 0 }, { 1, 0, 0, 0 } };
    EXPECT(k1_karta_ekranu(jedna, 1) == 0);
    EXPECT(k1_karta_ekranu(dwie, 2) == 1);
    EXPECT(k1_karta_ekranu(mux, 2) == 0);
    EXPECT(k1_karta_ekranu(monitor, 2) == 0);
    EXPECT(k1_karta_ekranu(nic, 3) == 2);
    EXPECT(k1_karta_ekranu(bez, 2) == 0);
    EXPECT(k1_karta_ekranu(dwie, 0) == -1);
    EXPECT(k1_karta_ekranu(NULL, 2) == -1);
}

static void t_dzwiek(void)
{
    /* Zephyrus: card0 the Radeon's HDMI (D3), card1 the integrated card's HDMI (D3), card2 the analog codec (D0) */
    struct k1_wezel_dzwieku amd[] = { { 0, 3 }, { 1, 3 }, { 1, 7 }, { 2, 0 } };
    /* X230: one card, analog and HDMI */
    struct k1_wezel_dzwieku intel[] = { { 0, 3 }, { 0, 0 } };
    /* only the HDMI so far (the analog codec still probing) */
    struct k1_wezel_dzwieku hdmi[] = { { 1, 7 }, { 0, 8 }, { 0, 3 } };
    struct k1_wezel_dzwieku dwie_analog[] = { { 2, 0 }, { 1, 2 }, { 1, 0 } };
    EXPECT(k1_karta_dzwieku(amd, 4, 0) == 3);
    EXPECT(k1_karta_dzwieku(intel, 2, 0) == 1);
    EXPECT(k1_karta_dzwieku(hdmi, 3, 0) == -1);
    EXPECT(k1_karta_dzwieku(hdmi, 3, 1) == 2);
    EXPECT(k1_karta_dzwieku(dwie_analog, 3, 0) == 2);
    EXPECT(k1_karta_dzwieku(amd, 0, 1) == -1);
    EXPECT(k1_karta_dzwieku(NULL, 3, 1) == -1);
}

int main(void)
{
    t_zlacza();
    t_ekran();
    t_dzwiek();
    return K1_TEST_KONIEC("test_karty");
}
