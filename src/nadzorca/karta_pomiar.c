/* K1 nadzorca — the graphics card in Zasoby (0.10.10 step 2; the owner's choice of 2026-11-20: a tab "Karta graficzna"
 * with how busy the card is, its clock, the power draw of the card and of the whole laptop). Once a second while Zasoby
 * runs (raport_zasobow), from sysfs, for the card of fast graphics (0.15.5: the one the zones draw with — mierzona();
 * before, the card of the screen — 0.14.8 step 3 — showed 0 % on a laptop whose other card drew):
 *   - an i915 card: the time the card slept (RC6) — busy = the rest of the time; its clock now and its highest — each
 *     from gt/gt0/ or the card's own file (k1_karta_pomiar.c, K1_KARTA_PLIKI: Meteor Lake has two parts of the card,
 *     0.10.11 step 3);
 *   - an amdgpu card (0.14.8 step 3, ADR 0077): device/gpu_busy_percent, the clocks from device/pp_dpm_sclk
 *     (k1_karta_amd_takt); the files of a sleeping card give an error (amdgpu does not wake it) — then unknown;
 *   - RAPL (powercap, CONFIG_INTEL_RAPL): the domain "uncore" of the processor (the card of Intel's laptop processors) —
 *     energy_uj, which wraps at max_energy_range_uj; only root reads it (the kernel: 0400), nadzorca sends 1 s averages.
 *     AMD processors have no "uncore" domain: the card's power is unknown there.
 * Another card (QEMU's, simpledrm) or no RAPL: -1, Zasoby say "unknown". Part of nadzorca. */
#include "nadzorca.h"

#include <inttypes.h>
#include <libgen.h>

#include "k1_karta_pomiar.h"

static char karta[64]; /* SYS "/class/drm/cardN" of the card of the screen (i915 or amdgpu), "" none */
static int karta_fd = -1; /* that directory, open */
static int amd;           /* it is an amdgpu card */
static char rapl[96];  /* SYS "/class/powercap/intel-rapl:0:K" whose name is "uncore", "" none */
static uint64_t rapl_zakres;
static int szukano;

static int liczba(const char *dir, const char *plik, uint64_t *v)
{
    char s[160], b[32], *k;
    ssize_t n;
    if (!dir[0])
        return -1;
    snprintf(s, sizeof s, "%s/%s", dir, plik);
    n = k1_czytaj_plik(AT_FDCWD, s, b, sizeof b - 1);
    if (n <= 0)
        return -1;
    b[n] = '\0';
    *v = strtoull(b, &k, 10);
    return k != b ? 0 : -1;
}

/* The card measured (0.15.5, audit of fast graphics #2): the card of fast graphics, where the zones' work goes
 * (karta_grafiki — the screen's card when the broker knows its family, ADR 0080); else the card of the screen. With
 * two cards Zasoby looked only at the screen's and showed 0 % while the other one drew. */
static int mierzona(void)
{
    int rodzina = 0, r = karta_grafiki(&rodzina), nr = r >= 0 ? karta_nr_dla_render(r) : -1;
    return nr >= 0 ? nr : karta_ekranu_nr;
}

static void znajdz(void)
{
    char s[128], cel[128];
    ssize_t d;
    int nr = mierzona();
    szukano = 1;
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device/driver", nr);
    d = nr >= 0 ? readlink(s, cel, sizeof cel - 1) : -1;
    if (d > 0) {
        cel[d] = '\0';
        amd = strcmp(basename(cel), "amdgpu") == 0;
        if (amd || strcmp(basename(cel), "i915") == 0)
            snprintf(karta, sizeof karta, SYS "/class/drm/card%d", nr);
    }
    if (karta[0])
        karta_fd = open(karta, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    for (int i = 0; i < 8 && !rapl[0]; i++) {
        char nazwa[16] = "";
        ssize_t n;
        snprintf(s, sizeof s, SYS "/class/powercap/intel-rapl:0:%d/name", i);
        n = k1_czytaj_plik(AT_FDCWD, s, nazwa, sizeof nazwa - 1);
        if (n > 0 && strncmp(nazwa, "uncore", 6) == 0)
            snprintf(rapl, sizeof rapl, SYS "/class/powercap/intel-rapl:0:%d", i);
    }
    if (rapl[0] && liczba(rapl, "max_energy_range_uj", &rapl_zakres) != 0)
        rapl_zakres = 0;
    k1_log(TAG, "zasoby: karta graficzna — %s%s; pobór mocy karty: %s",
           karta[0] ? basename(karta) : "brak karty i915 ani amdgpu", karta[0] ? (amd ? " (amdgpu)" : " (i915)") : "",
           rapl[0] ? "RAPL uncore" : "nieznany (brak RAPL)");
}

/* An amdgpu card: how busy (‰) and its clocks; -1 / UINT64_MAX each that is unknown (a sleeping card: the read fails). */
static void karta_amd(int32_t *obciazenie, uint64_t *akt, uint64_t *rp0)
{
    char b[512];
    uint64_t proc;
    ssize_t n;
    *akt = *rp0 = UINT64_MAX;
    if (liczba(karta, "device/gpu_busy_percent", &proc) == 0 && proc <= 100)
        *obciazenie = (int32_t)proc * 10;
    n = karta_fd >= 0 ? k1_czytaj_plik(karta_fd, "device/pp_dpm_sclk", b, sizeof b - 1) : -1;
    if (n > 0) {
        b[n] = '\0';
        if (k1_karta_amd_takt(b, akt, rp0) != 0)
            *akt = *rp0 = UINT64_MAX;
    }
}

/* ZASOBY_KARTA to Zasoby (its channel `kanal`). */
void raport_karty(int kanal)
{
    static uint64_t rc6_0, e_0;
    static int jest_rc6, jest_e;
    static double t0;
    uint64_t rc6 = 0, e = 0, akt = 0, rp0 = 0;
    double t = k1_teraz();
    int32_t obciazenie = -1, moc = -1, strefy = 0;
    int ma_rc6, ma_e;
    if (!szukano)
        znajdz();
    if (amd) {
        karta_amd(&obciazenie, &akt, &rp0);
        ma_rc6 = 0;
    } else {
        ma_rc6 = k1_karta_czytaj(karta_fd, K1_KARTA_SEN, &rc6) == 0;
    }
    ma_e = liczba(rapl, "energy_uj", &e) == 0;
    if (ma_rc6 && jest_rc6)
        obciazenie = k1_karta_obciazenie(rc6_0, rc6, t - t0);
    if (ma_e && jest_e)
        moc = k1_karta_moc_mw(e_0, e, rapl_zakres, t - t0);
    if (!amd && (k1_karta_czytaj(karta_fd, K1_KARTA_TAKT, &akt) != 0 || akt > K1_KARTA_MHZ_MAKS))
        akt = UINT64_MAX;
    if (!amd && (k1_karta_czytaj(karta_fd, K1_KARTA_TAKT_NAJW, &rp0) != 0 || rp0 > K1_KARTA_MHZ_MAKS))
        rp0 = UINT64_MAX;
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (posrednik_dziala(nr))
            strefy |= 1 << (nr - 1);
    rc6_0 = rc6, e_0 = e, jest_rc6 = ma_rc6, jest_e = ma_e, t0 = t;
    {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA, 0, obciazenie, akt == UINT64_MAX ? -1 : (int32_t)akt,
                                                  rp0 == UINT64_MAX ? -1 : (int32_t)rp0, moc, strefy);
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
    }
}
