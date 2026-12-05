/* K1 — which card (0.14.8 step 3, ADR 0077 T7): pure rules on what nadzorca reads in sysfs.
 *  - The card of the screen (karta ekranu): of all graphics cards (drm/cardN), the one the laptop's own screen is
 *    connected to — a laptop with two cards (integrated + Radeon, Intel + Radeon) has the panel on one of them, and with a
 *    "dGPU only" switch in the BIOS (MUX) on the other one; the numbers of the cards do not say which.
 *  - The sound card of the sound service: the one with the analog codec (speakers, headphones) — on AMD the HDMI outputs
 *    of the graphics cards are sound cards of their own, often with lower numbers. HD Audio numbers the analog playback
 *    device 0 (sound/hda/common/codec.c: audio_idx — HDMI 3, 7, 8, 9, S/PDIF 1, modem 6).
 *  - The card of fast graphics (0.14.8 step 5, ADR 0079; 0.15.5, ADR 0080): of the render nodes whose driver the
 *    graphics broker knows (K1_RODZINY_KART), the card of the screen first — its buffers go to the screen's layer as they
 *    are; a buffer of the other card had to be read by the processor across PCIe every frame (the audit of fast graphics,
 *    #4) — then the stronger one.
 * Host test: test_karty. */
#ifndef K1_KARTY_H
#define K1_KARTY_H

/* A graphics card as nadzorca sees it in sysfs (class drm). */
struct k1_karta_obrazu {
    int nr;         /* N of drm/cardN */
    int zlacza;     /* how many connectors it has (cardN-<type>-<i>) */
    int podlaczony; /* one of them is "connected" */
    int wbudowany;  /* one of them is the laptop's own screen (k1_zlacze_wbudowane) and "connected" */
};

/* Is a connector (its name after "cardN-": "eDP-1", "LVDS-1", "DSI-1", "HDMI-A-1") the laptop's own screen? 1 / 0. */
int k1_zlacze_wbudowane(const char *nazwa);

/* The card for ekran: the one with the laptop's own screen connected, else one with any screen connected, else one with
 * a connector at all, else the first; among equals the lowest number. Index into `k`, -1 when n <= 0. */
int k1_karta_ekranu(const struct k1_karta_obrazu *k, int n);

/* A playback device of the sound class: pcmC<karta>D<urz>p. */
struct k1_wezel_dzwieku {
    int karta, urz;
};

/* The playback device for the sound service: the analog one (device 0) of the lowest card; with none, once `czekano`
 * (the codecs had their time, 5 s after the start), any — the lowest card, then device. Index into `w`, -1: none (yet). */
int k1_karta_dzwieku(const struct k1_wezel_dzwieku *w, int n, int czekano);

/* The families of cards the graphics broker serves: one row each — the enum (= K1_POSR_RODZINA_*, k1_posrednik.h), the
 * driver's name in sysfs (device/driver) and its strength (more: the zones prefer it). A new family = a row here, its
 * requests' format in src/wspolne and its file in src/posrednik (posrednik.h: struct rodzina). */
#define K1_RODZINY_KART(X)                                                                                             \
    X(I915, "i915", 1)                                                                                                 \
    X(AMDGPU, "amdgpu", 2)

/* The family of a driver's name: K1_POSR_RODZINA_*, 0: one the broker does not know. */
int k1_rodzina_sterownika(const char *nazwa);

/* A render node as nadzorca sees it in sysfs (class drm/renderD<N>). */
struct k1_wezel_grafiki {
    int nr;                   /* N of renderD<N> */
    int rodzina;              /* k1_rodzina_sterownika of its driver */
    unsigned long long vram;  /* the card's own memory, bytes (amdgpu: device/mem_info_vram_total; else 0) */
    int ekranu;               /* 1: the same device as the card of the screen (k1_karta_ekranu) */
};

/* The card for the graphics broker: a known family only; the card of the screen first (0.15.5, ADR 0080), then the
 * stronger family, then more memory of its own (a Radeon of its own before the processor's: a carve-out of the RAM is
 * smaller), then the lowest number. Index into `w`, -1: none. */
int k1_karta_grafiki(const struct k1_wezel_grafiki *w, int n);

#endif
