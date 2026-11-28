/* K1 nadzorca — battery state from the kernel's power_supply class (sysfs), 0.5.3.
 * Read by nadzorca (root) and sent to gui as k1_komunikat BATERIA; gui reads no files. */
#ifndef K1_BATERIA_H
#define K1_BATERIA_H

#include <stdint.h>

#include "k1_komunikat.h"

struct k1_bateria {
    int obecna;   /* 1: at least one system battery (scope != Device, present != 0) */
    int procent;  /* 0..100, -1 unknown (or no battery) */
    int stan;     /* enum k1_bateria_stan (k1_komunikat.h) */
    int zasilacz; /* 1: a "Mains" supply is online */
    /* 0.6.3, for Zasoby: power flowing in or out of the batteries, mW (-1 unknown), and their energy
     * now and when full, mWh (-1 unknown: some battery reports neither energy nor charge+voltage) */
    long long moc_mw, energia_mwh, pelna_mwh;
    int zasilacz_jest; /* 0.13.5: the computer has a "Mains" supply at all (else "offline" says nothing) */
};

/* gui and Ustawienia get only these fields (the power changes on every read). */
int k1_bateria_ta_sama(const struct k1_bateria *a, const struct k1_bateria *b);
/* Smoothed power (half of each new reading): the firmware's reading jumps with every burst of work. `poprz` < 0:
 * none yet. */
long long k1_bateria_srednia(long long poprz, long long moc_mw);
/* Minutes until empty (discharging) or full (charging) at power `moc_mw`; -1 when there is no sane
 * estimate (unknown energy or power, under 0.1 W, other states, over 99 h). */
int k1_bateria_minuty(const struct k1_bateria *b, long long moc_mw);

/* Reads every entry of `katalog` (/sys/class/power_supply). Returns 0 (also when the directory
 * is empty), -1 when it cannot be opened (then `b` = no battery). Values outside sane ranges or
 * not plain decimal numbers are ignored. */
int k1_bateria_odczytaj(const char *katalog, struct k1_bateria *b);

/* 0.13.5 step 3 (T8): charging that the kernel does not say. Some laptops (Lenovo Y700) report the status "Unknown"
 * while the adapter charges them. Only an uncertain state ("Unknown", "Not charging") is corrected, from the adapter and
 * the direction of the charge between reads: adapter unplugged — discharging; plugged in and the charge rose by over
 * K1_BAT_KIER_PROG — charging (for K1_BAT_KIER_WAZNY_S after the last rise), fell — discharging, neither — "plugged in,
 * not charging" (full at 100 %). The noise of one percent either way never moves the icon. A state the kernel says
 * outright (Charging, Discharging, Full) stays as it is. */
#define K1_BAT_KIER_PROG 25        /* per mille of the full charge */
#define K1_BAT_KIER_WAZNY_S 600.0  /* s a rise (or a fall) holds without a new one */
struct k1_bat_kierunek {
    long long min, max; /* the lowest and highest charge (per mille) since the last change; -1: none yet */
    int kierunek;       /* +1 rose, -1 fell, 0 neither (within K1_BAT_KIER_WAZNY_S) */
    double kiedy;       /* when it last rose or fell by K1_BAT_KIER_PROG */
};
enum { K1_BAT_KIER_JADRO, K1_BAT_KIER_ODLACZONY, K1_BAT_KIER_WZROST, K1_BAT_KIER_SPADEK, K1_BAT_KIER_STOI,
       K1_BAT_KIER_PELNA };
void k1_bat_kier_init(struct k1_bat_kierunek *k);
/* Corrects b->stan read at time `t` (s); returns why (K1_BAT_KIER_*; JADRO: the kernel's state, unchanged). */
int k1_bateria_kierunek(struct k1_bat_kierunek *k, struct k1_bateria *b, double t);
/* K1_BAT_KIER_* for the log (plain words, no numbers of the owner's). */
const char *k1_bat_kier_nazwa(int powod);

/* Charge history since boot (0.5.5) for the chart in Ustawienia: one byte per sample (percent,
 * + K1_BAT_ZASILACZ on mains). When full, neighbouring samples are merged and the interval doubles,
 * so the history always covers the whole time since boot. */
struct k1_bat_historia {
    uint8_t p[K1_BAT_HIST_MAKS];
    int n;
    int interwal; /* seconds between samples */
};

void k1_bat_hist_init(struct k1_bat_historia *h, int interwal);
/* Adds a sample of `b` (ignored without a battery or with an unknown percent). Returns 1 when the
 * history was compacted (receivers must get it again from index 0), else 0. */
int k1_bat_hist_dodaj(struct k1_bat_historia *h, const struct k1_bateria *b);
/* K1_KOM_BATERIA_HIST with the samples from index `od` (up to K1_BAT_HIST_W_KOM). Returns how many
 * samples it carries (0: nothing from `od` on). */
int k1_bat_hist_komunikat(const struct k1_bat_historia *h, int od, struct k1_komunikat *k);

#endif
