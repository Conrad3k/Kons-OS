/* Host test (0.14.8 step 3, ADR 0077 T7): which card — the graphics card for ekran (one card; two cards, the screen on
 * the second; the "dGPU only" switch: the screen on the Radeon; no screen connected at all; a card with no connectors —
 * render only), the sound card for the sound service (the HDMI of the graphics cards first, the speakers later) and the
 * card of fast graphics (0.14.8 step 5: the Radeon before the integrated card, a Radeon of its own before the APU's). */
#include <stdio.h>

#include "k1_karty.h"
#include "k1_posrednik.h"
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

static void t_grafika(void)
{
    /* Zephyrus 14 (2022): renderD128 = Radeon RX 6700S (10 GB), renderD129 = the Radeon 680M of the processor (512 MB);
     * the screen on the 680M (0.15.5, ADR 0080: its card first), or — the BIOS switch "dGPU only" — on the RX 6700S */
    struct k1_wezel_grafiki zephyrus[] = { { 129, 2, 512ull << 20, 1 }, { 128, 2, 10ull << 30, 0 } };
    struct k1_wezel_grafiki zephyrus_mux[] = { { 129, 2, 512ull << 20, 0 }, { 128, 2, 10ull << 30, 1 } };
    /* the screen's card not known (no ekran yet, an unknown screen card): the stronger one, as before */
    struct k1_wezel_grafiki zephyrus_bez[] = { { 129, 2, 512ull << 20, 0 }, { 128, 2, 10ull << 30, 0 } };
    /* the screen on a card the broker does not know: never that one */
    struct k1_wezel_grafiki ekran_obcy[] = { { 128, 0, 8ull << 30, 1 }, { 129, 1, 0, 0 } };
    /* Intel + Radeon: the screen's Intel; with no screen known — the Radeon, whatever its number */
    struct k1_wezel_grafiki intel_amd[] = { { 128, 1, 0, 1 }, { 129, 2, 4ull << 30, 0 } };
    struct k1_wezel_grafiki intel_amd_bez[] = { { 128, 1, 0, 0 }, { 129, 2, 4ull << 30, 0 } };
    /* X230, IdeaPad: i915 alone */
    struct k1_wezel_grafiki intel[] = { { 128, 1, 0, 0 } };
    /* a driver the broker does not know (nouveau, virtio-gpu in a virtual machine): never */
    struct k1_wezel_grafiki obca[] = { { 128, 0, 8ull << 30, 0 } };
    struct k1_wezel_grafiki obca_i_intel[] = { { 128, 0, 8ull << 30, 0 }, { 130, 1, 0, 0 } };
    /* two equal cards: the lower number */
    struct k1_wezel_grafiki rowne[] = { { 130, 2, 1ull << 30, 0 }, { 129, 2, 1ull << 30, 0 } };
    EXPECT(k1_rodzina_sterownika("i915") == K1_POSR_RODZINA_I915);
    EXPECT(k1_rodzina_sterownika("amdgpu") == K1_POSR_RODZINA_AMDGPU);
    EXPECT(k1_rodzina_sterownika("radeon") == 0);
    EXPECT(k1_rodzina_sterownika("xe") == 0);
    EXPECT(k1_rodzina_sterownika("") == 0);
    EXPECT(k1_rodzina_sterownika(NULL) == 0);
    EXPECT(k1_karta_grafiki(zephyrus, 2) == 0);
    EXPECT(k1_karta_grafiki(zephyrus_mux, 2) == 1);
    EXPECT(k1_karta_grafiki(zephyrus_bez, 2) == 1);
    EXPECT(k1_karta_grafiki(ekran_obcy, 2) == 1);
    EXPECT(k1_karta_grafiki(intel_amd, 2) == 0);
    EXPECT(k1_karta_grafiki(intel_amd_bez, 2) == 1);
    EXPECT(k1_karta_grafiki(intel, 1) == 0);
    EXPECT(k1_karta_grafiki(obca, 1) == -1);
    EXPECT(k1_karta_grafiki(obca_i_intel, 2) == 1);
    EXPECT(k1_karta_grafiki(rowne, 2) == 1);
    EXPECT(k1_karta_grafiki(NULL, 3) == -1 && k1_karta_grafiki(intel, 0) == -1);
}

int main(void)
{
    t_zlacza();
    t_ekran();
    t_dzwiek();
    t_grafika();
    return K1_TEST_KONIEC("test_karty");
}
