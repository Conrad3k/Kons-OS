/* Host unit tests for k1_bateria_odczytaj (nadzorca: battery state from sysfs power_supply).
 * Builds fake /sys/class/power_supply trees in a temporary directory. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bateria.h"
#include "k1_komunikat.h"
#include "k1_test_host.h"

static char baza[256];
static int nr;

/* A new, empty power_supply directory for one case. */
static const char *nowy(char *kat, size_t n)
{
    snprintf(kat, n, "%s/przypadek%d", baza, ++nr);
    mkdir(kat, 0700);
    return kat;
}

/* zasilacz(kat, "BAT0", "type", "Battery", "status", "Discharging", ..., NULL) */
static void zasilacz(const char *kat, const char *nazwa, ...)
{
    char p[512];
    const char *plik, *wartosc;
    va_list ap;
    snprintf(p, sizeof p, "%s/%s", kat, nazwa);
    mkdir(p, 0700);
    va_start(ap, nazwa);
    while ((plik = va_arg(ap, const char *)) != NULL) {
        FILE *f;
        wartosc = va_arg(ap, const char *);
        snprintf(p, sizeof p, "%s/%s/%s", kat, nazwa, plik);
        f = fopen(p, "w");
        if (f != NULL) {
            fprintf(f, "%s\n", wartosc);
            fclose(f);
        }
    }
    va_end(ap);
}

static int jest(const char *kat, int obecna, int procent, int stan, int zas)
{
    struct k1_bateria b;
    int r = k1_bateria_odczytaj(kat, &b);
    if (r != 0 || b.obecna != obecna || b.procent != procent || b.stan != stan || b.zasilacz != zas) {
        fprintf(stderr, "  %s: r=%d obecna=%d procent=%d stan=%d zasilacz=%d\n", kat, r, b.obecna, b.procent, b.stan,
                b.zasilacz);
        return 0;
    }
    return 1;
}

/* 0.13.5 step 3 (T8): the charging the kernel does not say (Lenovo Y700: "Unknown" while the adapter charges). `b` is a
 * read with percent p (energy unknown) and the kernel's state; returns K1's state after the rule at time t. */
static int kier(struct k1_bat_kierunek *k, int p, int stan, int zasilacz, double t)
{
    struct k1_bateria b = { 1, p, stan, zasilacz, -1, -1, -1, 1 };
    k1_bateria_kierunek(k, &b, t);
    return b.stan;
}

static void kierunek(void)
{
    struct k1_bat_kierunek k;
    struct k1_bateria b;
    int i, ok = 1;
    /* "Unknown" + adapter + the percent rising: charging (after a rise over the threshold, not at the first read) */
    k1_bat_kier_init(&k);
    EXPECT(kier(&k, 40, K1_BAT_NIEZNANY, 1, 0) == K1_BAT_NIE_LADUJE);
    EXPECT(kier(&k, 41, K1_BAT_NIEZNANY, 1, 15) == K1_BAT_NIE_LADUJE);
    EXPECT(kier(&k, 42, K1_BAT_NIEZNANY, 1, 30) == K1_BAT_NIE_LADUJE);
    EXPECT(kier(&k, 43, K1_BAT_NIEZNANY, 1, 45) == K1_BAT_LADOWANIE);
    EXPECT(kier(&k, 43, K1_BAT_NIEZNANY, 1, 60) == K1_BAT_LADOWANIE); /* holds between rises */
    /* noise of one percent either way: the icon never moves (also right after a rise) */
    for (i = 0; i < 40; i++)
        ok &= kier(&k, 43 + (i % 3) - 1, K1_BAT_NIEZNANY, 1, 75 + 15 * i) == K1_BAT_LADOWANIE || 75 + 15 * i - 45 > 600;
    EXPECT(ok);
    /* no new rise for K1_BAT_KIER_WAZNY_S: plugged in, not charging */
    EXPECT(kier(&k, 43, K1_BAT_NIEZNANY, 1, 45 + K1_BAT_KIER_WAZNY_S + 15) == K1_BAT_NIE_LADUJE);
    k1_bat_kier_init(&k);
    for (i = 0, ok = 1; i < 40; i++)
        ok &= kier(&k, 60 + (i % 3) - 1, K1_BAT_NIEZNANY, 1, 15 * i) == K1_BAT_NIE_LADUJE;
    EXPECT(ok);
    /* falling on the adapter (too weak for the work): on battery */
    EXPECT(kier(&k, 57, K1_BAT_NIEZNANY, 1, 700) == K1_BAT_ROZLADOWANIE);
    /* the adapter unplugged: on battery, whatever "Unknown" or "Not charging" said; the direction starts again */
    EXPECT(kier(&k, 57, K1_BAT_NIEZNANY, 0, 715) == K1_BAT_ROZLADOWANIE);
    EXPECT(kier(&k, 57, K1_BAT_NIE_LADUJE, 0, 730) == K1_BAT_ROZLADOWANIE);
    EXPECT(k.min == -1 && k.kierunek == 0);
    /* Lenovo's battery saving (charges to 60 %, "Not charging"): stays "not charging" */
    for (i = 0, ok = 1; i < 20; i++)
        ok &= kier(&k, 60, K1_BAT_NIE_LADUJE, 1, 745 + 15 * i) == K1_BAT_NIE_LADUJE;
    EXPECT(ok);
    /* "Not charging" while it does charge (rises): charging */
    EXPECT(kier(&k, 63, K1_BAT_NIE_LADUJE, 1, 1100) == K1_BAT_LADOWANIE);
    /* 100 % on the adapter, "Unknown": full */
    k1_bat_kier_init(&k);
    EXPECT(kier(&k, 100, K1_BAT_NIEZNANY, 1, 0) == K1_BAT_PELNA);
    /* what the kernel says outright stays (and resets the direction) */
    EXPECT(kier(&k, 50, K1_BAT_LADOWANIE, 0, 15) == K1_BAT_LADOWANIE && kier(&k, 50, K1_BAT_ROZLADOWANIE, 1, 30) ==
           K1_BAT_ROZLADOWANIE && kier(&k, 50, K1_BAT_PELNA, 1, 45) == K1_BAT_PELNA && k.min == -1);
    /* no "Mains" supply in sysfs (offline says nothing), no battery, unknown charge: the kernel's state */
    b = (struct k1_bateria){ 1, 50, K1_BAT_NIEZNANY, 0, -1, -1, -1, 0 };
    EXPECT(k1_bateria_kierunek(&k, &b, 60) == K1_BAT_KIER_JADRO && b.stan == K1_BAT_NIEZNANY);
    b = (struct k1_bateria){ 0, -1, K1_BAT_NIEZNANY, 1, -1, -1, -1, 1 };
    EXPECT(k1_bateria_kierunek(&k, &b, 75) == K1_BAT_KIER_JADRO && b.stan == K1_BAT_NIEZNANY);
    /* the energy (finer than the percent) decides when known: 2.5 % of 50 Wh = 1250 mWh */
    k1_bat_kier_init(&k);
    b = (struct k1_bateria){ 1, 40, K1_BAT_NIEZNANY, 1, -1, 20000, 50000, 1 };
    EXPECT(k1_bateria_kierunek(&k, &b, 0) == K1_BAT_KIER_STOI);
    b = (struct k1_bateria){ 1, 42, K1_BAT_NIEZNANY, 1, -1, 21250, 50000, 1 };
    EXPECT(k1_bateria_kierunek(&k, &b, 15) == K1_BAT_KIER_WZROST && b.stan == K1_BAT_LADOWANIE);
    EXPECT(strcmp(k1_bat_kier_nazwa(K1_BAT_KIER_WZROST), "zasilacz podłączony, ładunek rośnie — ładowanie") == 0 &&
           strcmp(k1_bat_kier_nazwa(99), "jak mówi jądro") == 0);
}

int main(void)
{
    char k[300], p[600];
    struct k1_bateria b;

    snprintf(baza, sizeof baza, "%s/k1-bateria-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(baza) == NULL) {
        perror("mkdtemp");
        return 1;
    }

    /* no directory, empty directory, desktop with mains only */
    snprintf(p, sizeof p, "%s/nie-ma", baza);
    EXPECT(k1_bateria_odczytaj(p, &b) == -1 && b.obecna == 0 && b.procent == -1);
    EXPECT(jest(nowy(k, sizeof k), 0, -1, K1_BAT_NIEZNANY, 0));
    nowy(k, sizeof k);
    zasilacz(k, "AC", "type", "Mains", "online", "1", NULL);
    EXPECT(jest(k, 0, -1, K1_BAT_NIEZNANY, 1));

    /* ThinkPad-like ACPI battery: energy in µWh, discharging, AC offline */
    nowy(k, sizeof k);
    zasilacz(k, "AC", "type", "Mains", "online", "0", NULL);
    zasilacz(k, "BAT0", "type", "Battery", "present", "1", "status", "Discharging", "energy_now", "32850000",
             "energy_full", "45000000", "capacity", "73", NULL);
    EXPECT(jest(k, 1, 73, K1_BAT_ROZLADOWANIE, 0));
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.zasilacz_jest == 1); /* 0.13.5: a Mains supply, offline */

    /* charge in µAh, charging on mains */
    nowy(k, sizeof k);
    zasilacz(k, "ADP1", "type", "Mains", "online", "1", NULL);
    zasilacz(k, "BAT1", "type", "Battery", "status", "Charging", "charge_now", "1000000", "charge_full", "4000000", NULL);
    EXPECT(jest(k, 1, 25, K1_BAT_LADOWANIE, 1));

    /* only capacity; full */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Full", "capacity", "100", NULL);
    EXPECT(jest(k, 1, 100, K1_BAT_PELNA, 0));
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.zasilacz_jest == 0);
    /* not charging (charge threshold), percent from capacity */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Not charging", "capacity", "80", NULL);
    EXPECT(jest(k, 1, 80, K1_BAT_NIE_LADUJE, 0));

    /* two batteries (X230 + slice battery): weighted by size, one charging wins */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "energy_now", "10", "energy_full", "20", NULL);
    zasilacz(k, "BAT1", "type", "Battery", "status", "Charging", "energy_now", "30", "energy_full", "40", NULL);
    EXPECT(jest(k, 1, 67, K1_BAT_LADOWANIE, 0));

    /* removed battery (present 0) and a mouse battery (scope Device) are ignored */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "present", "0", "status", "Unknown", NULL);
    zasilacz(k, "hid-mysz", "type", "Battery", "scope", "Device", "status", "Discharging", "capacity", "10", NULL);
    EXPECT(jest(k, 0, -1, K1_BAT_NIEZNANY, 0));

    /* firmware nonsense: more than full → 100 %; garbage numbers → percent unknown */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "energy_now", "60000", "energy_full", "50000", NULL);
    EXPECT(jest(k, 1, 100, K1_BAT_ROZLADOWANIE, 0));
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "energy_now", "12abc", "energy_full", "-5",
             "charge_now", "99999999999999999999", "charge_full", "1", "capacity", "999", NULL);
    EXPECT(jest(k, 1, -1, K1_BAT_ROZLADOWANIE, 0));
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "energy_now", "0", "energy_full", "0", "capacity", " 5", NULL);
    EXPECT(jest(k, 1, -1, K1_BAT_NIEZNANY, 0));
    /* unknown type and status strings, very long values, empty files */
    nowy(k, sizeof k);
    zasilacz(k, "USB", "type", "USB", "online", "1", NULL);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Charging and also something much longer than the buffer",
             "capacity", "", NULL);
    zasilacz(k, "X", "type", "BatteryBatteryBatteryBatteryBatteryBattery", NULL);
    EXPECT(jest(k, 1, -1, K1_BAT_NIEZNANY, 0));
    /* entry without "type" and a plain file instead of a directory */
    nowy(k, sizeof k);
    zasilacz(k, "pusty", NULL);
    snprintf(p, sizeof p, "%s/plik", k);
    fclose(fopen(p, "w"));
    EXPECT(jest(k, 0, -1, K1_BAT_NIEZNANY, 0));

    /* 0.6.3: power draw and energy — power_now (µW), or current × voltage; charge × voltage → energy */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "energy_now", "32850000", "energy_full",
             "45000000", "power_now", "9400000", NULL);
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.moc_mw == 9400 && b.energia_mwh == 32850 && b.pelna_mwh == 45000);
    EXPECT(k1_bateria_minuty(&b, 9400) == 210);  /* 32.85 Wh at 9.4 W: 3 h 30 min */
    EXPECT(k1_bateria_minuty(&b, 50) == -1);     /* under 0.1 W: no estimate */
    EXPECT(k1_bateria_minuty(&b, -1) == -1);
    nowy(k, sizeof k);
    zasilacz(k, "BAT1", "type", "Battery", "status", "Charging", "charge_now", "1000000", "charge_full", "4000000",
             "current_now", "2000000", "voltage_now", "12000000", NULL);
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.moc_mw == 24000 && b.energia_mwh == 12000 && b.pelna_mwh == 48000);
    EXPECT(k1_bateria_minuty(&b, 24000) == 90);  /* 36 Wh missing at 24 W */
    /* two batteries: the power adds up; one without any power reading → unknown */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "energy_now", "10000000", "energy_full", "20000000",
             "power_now", "5000000", NULL);
    zasilacz(k, "BAT1", "type", "Battery", "status", "Discharging", "energy_now", "10000000", "energy_full", "20000000",
             "power_now", "3000000", NULL);
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.moc_mw == 8000 && b.energia_mwh == 20000 && k1_bateria_minuty(&b, 8000) == 150);
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "energy_now", "10000000", "energy_full", "20000000",
             "power_now", "5000000", NULL);
    zasilacz(k, "BAT1", "type", "Battery", "status", "Discharging", "capacity", "50", NULL);
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.moc_mw == -1 && b.energia_mwh == -1 && k1_bateria_minuty(&b, 5000) == -1);
    /* garbage and absurd voltages: unknown, never an overflow */
    nowy(k, sizeof k);
    zasilacz(k, "BAT0", "type", "Battery", "status", "Discharging", "charge_now", "1000000", "charge_full", "2000000",
             "current_now", "999999999999", "voltage_now", "999999999999", NULL);
    EXPECT(k1_bateria_odczytaj(k, &b) == 0 && b.moc_mw == -1 && b.energia_mwh == -1);
    /* full, or a week at 0.1 W: no estimate */
    {
        struct k1_bateria t = { 1, 100, K1_BAT_PELNA, 1, 5000, 45000, 45000, 1 };
        EXPECT(k1_bateria_minuty(&t, 5000) == -1);
        t.stan = K1_BAT_ROZLADOWANIE;
        EXPECT(k1_bateria_minuty(&t, 100) == -1 && k1_bateria_minuty(&t, 45000) == 60);
        t.obecna = 0;
        EXPECT(k1_bateria_minuty(&t, 45000) == -1);
    }
    /* smoothing: the first reading as is, then half of each new one (0.8.7); unknown keeps the old value */
    EXPECT(k1_bateria_srednia(-1, 10000) == 10000 && k1_bateria_srednia(10000, 20000) == 15000);
    EXPECT(k1_bateria_srednia(15000, -1) == 15000 && k1_bateria_srednia(-1, -1) == -1);
    { /* a drop from 11 W to 8 W is shown within 0.1 W after 5 reads (25 s with Zasoby open; 0.8.6: 10 reads) */
        long long m = 11000;
        for (int i = 0; i < 5; i++)
            m = k1_bateria_srednia(m, 8000);
        EXPECT(m >= 8000 && m <= 8100);
    }
    {
        struct k1_bateria x = { 1, 50, K1_BAT_ROZLADOWANIE, 0, 1, 2, 3, 0 }, y = { 1, 50, K1_BAT_ROZLADOWANIE, 0, 9, 8, 7, 0 };
        EXPECT(k1_bateria_ta_sama(&x, &y));
        y.procent = 49;
        EXPECT(!k1_bateria_ta_sama(&x, &y));
    }

    /* history (0.5.5): samples, packing into messages, compaction when full */
    {
        static struct k1_bat_historia h;
        struct k1_bateria s1 = { 1, 73, K1_BAT_ROZLADOWANIE, 0, -1, -1, -1, 0 }, s2 = { 1, 74, K1_BAT_LADOWANIE, 1, -1, -1, -1, 1 },
                          brak = { 0, -1, 0, 0, -1, -1, -1, 0 }, nieznany = { 1, -1, 0, 1, -1, -1, -1, 1 };
        struct k1_komunikat km, sp;
        int i, ok = 1;
        k1_bat_hist_init(&h, 30);
        EXPECT(k1_bat_hist_dodaj(&h, &brak) == 0 && k1_bat_hist_dodaj(&h, &nieznany) == 0 && h.n == 0);
        EXPECT(k1_bat_hist_komunikat(&h, 0, &km) == 0);
        k1_bat_hist_dodaj(&h, &s1);
        k1_bat_hist_dodaj(&h, &s2);
        EXPECT(h.n == 2 && h.p[0] == 73 && h.p[1] == (74 | K1_BAT_ZASILACZ));
        EXPECT(k1_bat_hist_komunikat(&h, 0, &km) == 2 && km.obiekt == 0 && km.a == 30);
        EXPECT(k1_komunikat_sprawdz(&km, sizeof km, K1_KIER_OD_NADZORCY, &sp) == 0);
        EXPECT(k1_bat_probka(&sp, 0) == 73 && k1_bat_probka(&sp, 1) == (74 | K1_BAT_ZASILACZ) &&
               k1_bat_probka(&sp, 2) == K1_BAT_BRAK_PROBKI && k1_bat_probka(&sp, 15) == K1_BAT_BRAK_PROBKI);
        EXPECT(k1_bat_hist_komunikat(&h, 2, &km) == 0 && k1_bat_hist_komunikat(&h, -1, &km) == 0);
        for (i = 2; i < K1_BAT_HIST_MAKS; i++)
            ok &= k1_bat_hist_dodaj(&h, i % 2 ? &s2 : &s1) == 0;
        EXPECT(ok && h.n == K1_BAT_HIST_MAKS && h.interwal == 30);
        /* every packed message of a full history is valid */
        for (i = 0, ok = 1; i < h.n; i += K1_BAT_HIST_W_KOM)
            ok &= k1_bat_hist_komunikat(&h, i, &km) == K1_BAT_HIST_W_KOM &&
                  k1_komunikat_sprawdz(&km, sizeof km, K1_KIER_OD_NADZORCY, &sp) == 0;
        EXPECT(ok);
        EXPECT(k1_bat_hist_dodaj(&h, &s1) == 1); /* full: pairs merged, interval doubled */
        EXPECT(h.n == K1_BAT_HIST_MAKS / 2 + 1 && h.interwal == 60);
        EXPECT(h.p[0] == (74 | K1_BAT_ZASILACZ) && h.p[h.n - 1] == 73); /* (73+74+1)/2, mains from either */
    }

    kierunek();

    snprintf(p, sizeof p, "rm -rf '%s'", baza);
    if (system(p) != 0)
        fprintf(stderr, "uwaga: nie usunięto %s\n", baza);
    return K1_TEST_KONIEC("test_bateria");
}
