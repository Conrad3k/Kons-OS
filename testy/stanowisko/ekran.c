/* K1 — the host stand (scripts/stanowisko.sh, 0.10.1 step 5): the zone compositor's display in memory instead of
 * drm.c. With $K1_ZRZUT set, the next drawing after a file "$K1_ZRZUT.prosba" appears writes "$K1_ZRZUT.ppm". */
#include <stdio.h>
#include <stdlib.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

#include "kompozytor.h"

#define SZER 1024 /* the zone's window in the QEMU tests (test-strefa: 1024 wide); K1_EKRAN="WxH" another (0.11.4) */
#define WYS 700

struct wyswietlacz ekran;

int ekran_start(void)
{
    int w = SZER, h = WYS;
    const char *e = getenv("K1_EKRAN");
    if (e != NULL && (sscanf(e, "%dx%d", &w, &h) != 2 || w < 320 || h < 240 || w > 4096 || h > 4096))
        w = SZER, h = WYS;
    ekran = (struct wyswietlacz){ calloc((size_t)w * (size_t)h, 4), w, h, w };
    return ekran.px != NULL ? 0 : -1;
}

static void zrzut(void)
{
    char prosba[512], plik[512];
    const char *z = getenv("K1_ZRZUT");
    FILE *f;
    int i;
    if (z == NULL)
        return;
    snprintf(prosba, sizeof prosba, "%s.prosba", z);
    if (access(prosba, F_OK) != 0)
        return;
    unlink(prosba);
    snprintf(plik, sizeof plik, "%s.ppm", z);
    f = fopen(plik, "wb");
    if (f == NULL)
        return;
    fprintf(f, "P6\n%d %d\n255\n", ekran.szer, ekran.wys);
    for (i = 0; i < ekran.szer * ekran.wys; i++) {
        uint32_t c = ekran.px[i];
        unsigned char b[3] = { (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c };
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}

void ekran_pokaz(int32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)x, (void)y, (void)w, (void)h;
    zrzut();
}

/* 0.10.5 step 4: K1 resizes the zone's window. On the host only with K1_EKRAN_POTEM="WxH@S" (2026-12-03): S seconds
 * after the start the display becomes WxH — as K1 maximising a session's window right when its program starts. 0.18.0:
 * a list "WxH@S,WxH@S,…" (S in ms with "ms": "800x600@2500ms") — one change after another, as a person dragging the
 * frame and maximising (the scenario rozmiar.py: the browser must survive every change). */
#define ZMIANY_MAKS 128
static int zmiana_fd = -2, n_zmian, nastepna;
static struct { int w, h; long ms; } zmiany[ZMIANY_MAKS];

static void nastaw(void)
{
    struct timespec t0;
    struct itimerspec t = { { 0, 0 }, { 0, 0 } };
    static struct timespec start;
    long ms;
    if (start.tv_sec == 0)
        clock_gettime(CLOCK_MONOTONIC, &start);
    if (nastepna >= n_zmian)
        return;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    ms = zmiany[nastepna].ms - ((t0.tv_sec - start.tv_sec) * 1000L + (t0.tv_nsec - start.tv_nsec) / 1000000L);
    ms = ms < 1 ? 1 : ms;
    t.it_value.tv_sec = ms / 1000, t.it_value.tv_nsec = (ms % 1000) * 1000000L;
    timerfd_settime(zmiana_fd, 0, &t, NULL);
}

int ekran_zmiany_fd(void)
{
    const char *e = getenv("K1_EKRAN_POTEM");
    if (zmiana_fd != -2)
        return zmiana_fd;
    zmiana_fd = -1;
    while (e != NULL && *e != '\0' && n_zmian < ZMIANY_MAKS) {
        char *k;
        long w = strtol(e, &k, 10), h = *k == 'x' ? strtol(k + 1, &k, 10) : 0, v = *k == '@' ? strtol(k + 1, &k, 10) : -1;
        if (w < 320 || h < 240 || w > 4096 || h > 4096 || v < 0)
            break;
        zmiany[n_zmian].w = (int)w, zmiany[n_zmian].h = (int)h, zmiany[n_zmian].ms = k[0] == 'm' ? v : v * 1000L;
        n_zmian++;
        e = k[0] == 'm' && k[1] == 's' ? k + 2 : k;
        if (*e != ',')
            break;
        e++;
    }
    if (n_zmian > 0 && (zmiana_fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC)) >= 0)
        nastaw();
    return zmiana_fd;
}

int ekran_zmiana(void)
{
    uint64_t n;
    uint32_t *px;
    int w, h;
    if (zmiana_fd < 0 || nastepna >= n_zmian || read(zmiana_fd, &n, sizeof n) != (ssize_t)sizeof n)
        return 0;
    w = zmiany[nastepna].w, h = zmiany[nastepna].h;
    nastepna++;
    nastaw();
    if ((px = calloc((size_t)w * (size_t)h, 4)) == NULL)
        return 0;
    free(ekran.px);
    ekran = (struct wyswietlacz){ px, w, h, w };
    scena_zmiana(0, 0, ekran.szer, ekran.wys);
    fprintf(stderr, "stanowisko: ekran %dx%d (zmiana %d z %d)\n", w, h, nastepna, n_zmian);
    return 1;
}

/* 0.10.11 step 2: no buffers of the card on the host (Firefox draws with the processor there) */
int ekran_pokaz_bufor(int dmabuf, int32_t w, int32_t h, int32_t krok, int32_t przes)
{
    (void)dmabuf, (void)w, (void)h, (void)krok, (void)przes;
    return -1;
}

int ekran_pokaz_swoj(void)
{
    return 0;
}

void ekran_zapomnij(int dmabuf)
{
    (void)dmabuf;
}
