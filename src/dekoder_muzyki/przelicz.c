/* K1 dekoder muzyki — any sample rate → 48 kHz (0.17.5, ADR 0084; the owner: the quality of sound comes first).
 *
 * A polyphase FIR: the ratio 48000/rate in lowest terms L/M (44.1 kHz: 160/147), the filter a windowed sinc (Kaiser,
 * β = 10: about −100 dB beyond the band), one phase for each of the L positions an output sample can fall on between two
 * input samples — all computed exactly, none interpolated. The edge of the band at 95.5 % of the lower Nyquist
 * frequency, the slope ±4.5 % around it (44.1 kHz in: flat to 20 kHz, silent from 22.05 kHz; 96 kHz in: flat to
 * 21.9 kHz, silent from 24 kHz, as it must be at 48 kHz); the length grows as the band narrows (144 taps going up, 288
 * from 96 kHz, 576 from 192 kHz), so the slope stays the same. Each phase is normalised to a sum of 1 (no change of level, no
 * ripple at DC). Floats in, floats out: nothing rounded, nothing dithered — the sound service quantizes once, for the
 * card. 48 kHz in: no filter at all, the samples as they are. Pure: testy/host/test_muzyka.c, fuzz_muzyka.c. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dekoder_muzyki.h"

#define PASMO 0.955        /* the middle of the slope, of the lower Nyquist frequency */
#define BETA 10.0          /* Kaiser's window */
#define DLUGOSC_PASMA 144.0 /* taps for the whole band (going up); twice as many for half of it */
#define FAZY_MAKS 48000u   /* L ≤ 48000 always (L divides 48000) */

struct muz_przelicz {
    uint32_t l, m;   /* out / in, in lowest terms */
    uint32_t t;      /* taps of a phase (even) */
    float *h;        /* l × t: phase f, tap j at h[f * t + j] — for input frame idx − t/2 + 1 + j */
    float *wej;      /* the input kept: stereo frames from frame `baza` */
    size_t pojemnosc, ile;
    int64_t baza;    /* the number of wej[0] (negative at the start: the silence before the first frame) */
    uint64_t k;      /* the next output frame */
    uint64_t wejsc;  /* input frames given so far */
};

static uint32_t nwd(uint32_t a, uint32_t b)
{
    while (b != 0) {
        uint32_t r = a % b;
        a = b, b = r;
    }
    return a;
}

/* Bessel I0 (the series converges fast for the arguments of the window: x ≤ BETA). */
static double bessel_i0(double x)
{
    double s = 1, w = 1;
    for (int k = 1; k < 64 && w > 1e-12 * s; k++) {
        w *= (x / (2.0 * k)) * (x / (2.0 * k));
        s += w;
    }
    return s;
}

static int tabela(struct muz_przelicz *p, double pasmo)
{
    double i0b = bessel_i0(BETA), pol = p->t / 2.0;
    p->h = malloc((size_t)p->l * p->t * sizeof *p->h);
    if (p->h == NULL)
        return -1;
    for (uint32_t f = 0; f < p->l; f++) {
        double frac = (double)f / p->l, suma = 0;
        float *h = p->h + (size_t)f * p->t;
        for (uint32_t j = 0; j < p->t; j++) {
            double d = frac - ((double)j - pol + 1), x = d / pol, w, s;
            /* d: from the input frame of tap j to the output position, in input frames */
            w = fabs(x) >= 1 ? 0 : bessel_i0(BETA * sqrt(1 - x * x)) / i0b;
            s = fabs(d) < 1e-12 ? 1 : sin(M_PI * pasmo * d) / (M_PI * pasmo * d);
            h[j] = (float)(pasmo * s * w);
            suma += pasmo * s * w;
        }
        for (uint32_t j = 0; j < p->t; j++)
            h[j] = (float)(h[j] / suma);
    }
    return 0;
}

/* `ile` stereo frames of zeros (n = 0) or of `wej` appended to what is kept: 0, or -1 (no memory). */
static int dodaj(struct muz_przelicz *p, const float *wej, size_t ile)
{
    if (p->ile + ile > p->pojemnosc) {
        size_t nowa = (p->ile + ile) * 2;
        float *w = realloc(p->wej, nowa * 2 * sizeof *w);
        if (w == NULL)
            return -1;
        p->wej = w, p->pojemnosc = nowa;
    }
    if (wej != NULL)
        memcpy(p->wej + p->ile * 2, wej, ile * 2 * sizeof *wej);
    else
        memset(p->wej + p->ile * 2, 0, ile * 2 * sizeof *p->wej);
    p->ile += ile;
    return 0;
}

struct muz_przelicz *muz_przelicz_nowe(uint32_t czestotliwosc)
{
    struct muz_przelicz *p;
    uint32_t g;
    double pasmo;
    if (czestotliwosc < K1_MUZ_CZEST_MIN || czestotliwosc > K1_MUZ_CZEST_MAKS)
        return NULL;
    p = calloc(1, sizeof *p);
    if (p == NULL)
        return NULL;
    g = nwd(K1_MUZ_CZESTOTLIWOSC, czestotliwosc);
    p->l = K1_MUZ_CZESTOTLIWOSC / g;
    p->m = czestotliwosc / g;
    if (p->l == 1 && p->m == 1)
        return p; /* 48 kHz: as they are */
    /* the band relative to the input's Nyquist frequency: all of it when going up, 48/rate of it when going down */
    pasmo = PASMO * (czestotliwosc <= K1_MUZ_CZESTOTLIWOSC ? 1.0 : (double)K1_MUZ_CZESTOTLIWOSC / czestotliwosc);
    p->t = 2 * (uint32_t)ceil(DLUGOSC_PASMA * PASMO / pasmo / 2);
    p->baza = -(int64_t)(p->t / 2);
    if (p->l > FAZY_MAKS || tabela(p, pasmo) != 0 || dodaj(p, NULL, p->t / 2) != 0) { /* the silence before frame 0 */
        muz_przelicz_koniec(p);
        return NULL;
    }
    return p;
}

void muz_przelicz_koniec(struct muz_przelicz *p)
{
    if (p == NULL)
        return;
    free(p->h);
    free(p->wej);
    free(p);
}

size_t muz_przelicz_maks(const struct muz_przelicz *p, size_t ile)
{
    if (p->t == 0)
        return ile;
    /* never more than the frames all the input so far makes (the end: exactly those), less the ones given */
    return (size_t)(((p->wejsc + ile) * p->l + p->m - 1) / p->m - p->k) + 1;
}

/* Output frame k from the input kept (its taps all there): one stereo frame into `o`. */
static void jedna(const struct muz_przelicz *p, uint64_t k, float *o)
{
    uint64_t poz = k * p->m;
    int64_t idx = (int64_t)(poz / p->l);
    const float *h = p->h + (size_t)(poz % p->l) * p->t;
    const float *x = p->wej + (size_t)(idx - (int64_t)p->t / 2 + 1 - p->baza) * 2;
    float l0 = 0, r0 = 0, l1 = 0, r1 = 0; /* two sums each way: the products do not wait for one another */
    for (uint32_t j = 0; j < p->t; j += 2) {
        l0 += h[j] * x[2 * j];
        r0 += h[j] * x[2 * j + 1];
        l1 += h[j + 1] * x[2 * j + 2];
        r1 += h[j + 1] * x[2 * j + 3];
    }
    o[0] = l0 + l1, o[1] = r0 + r1;
}

size_t muz_przelicz(struct muz_przelicz *p, const float *wej, size_t ile, float *wyj, size_t miejsce)
{
    size_t dalo = 0;
    int koniec = ile == 0;
    uint64_t wszystkie;
    if (p->t == 0) { /* 48 kHz */
        size_t n = ile < miejsce ? ile : miejsce;
        if (n > 0)
            memcpy(wyj, wej, n * 2 * sizeof *wej);
        return n;
    }
    p->wejsc += ile;
    if (dodaj(p, wej, ile) != 0 || (koniec && dodaj(p, NULL, p->t) != 0))
        return 0;
    wszystkie = (p->wejsc * p->l + p->m - 1) / p->m; /* the frames the whole input makes, once it ended */
    while (dalo < miejsce && (!koniec || p->k < wszystkie)) {
        int64_t idx = (int64_t)(p->k * p->m / p->l);
        if (idx + (int64_t)p->t / 2 >= p->baza + (int64_t)p->ile)
            break; /* its last tap is not here yet */
        jedna(p, p->k++, wyj + dalo * 2);
        dalo++;
    }
    { /* forget what no output frame will need again */
        int64_t potrzebne = (int64_t)(p->k * p->m / p->l) - (int64_t)p->t / 2 + 1;
        if (potrzebne > p->baza) {
            size_t z = (size_t)(potrzebne - p->baza) < p->ile ? (size_t)(potrzebne - p->baza) : p->ile;
            memmove(p->wej, p->wej + z * 2, (p->ile - z) * 2 * sizeof *p->wej);
            p->ile -= z;
            p->baza += (int64_t)z;
        }
    }
    return dalo;
}
