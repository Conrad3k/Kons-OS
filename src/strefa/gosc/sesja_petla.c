/* K1 gosc — the loop of a session with a window (sesja.c; split from przegladarka.c in 0.14.0 step 3): until the
 * program of the session (the browser, an application from the Sklep) or the compositor ends, or the VMM closes the
 * machine. What the VMM hears: "koniec pamiec|awaria|sam" (0.10.0 step 3, S26), "kto" (0.10.1 step 1, S15), "pamiec
 * strona", the counters every 5 s, the compositor's "etap okno", "pomiar …", "pelny 1/0" (0.11.0 step 1), and when
 * closing — "zamykanie gotowe|sygnal|po czasie" (0.10.0 step 5). */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "gosc.h"

#define LICZNIKI_S 5
#define ZAMYKANIE_RESZTA_MS 5000 /* after SIGTERM: the end */

static void do_vmm(int ster, const char *l)
{
    if (ster >= 0 && write(ster, l, strlen(l)) != (ssize_t)strlen(l))
        loguj("kanał sterujący: zapis nieudany");
}

/* Why the program ended by itself, as the VMM's line (src/strefa/vsock.c): killed by the guest kernel for lack of
 * memory, crashed (it or the compositor), or closed by the user from its own menu. */
static const char *powod(pid_t p, pid_t glowny, int st, unsigned long zabite_od)
{
    if (p == glowny && WIFEXITED(st) && WEXITSTATUS(st) == 0)
        return "koniec sam\n";
    if (p == glowny && WIFSIGNALED(st) && WTERMSIG(st) == SIGKILL && pamiec_zabite() > zabite_od)
        return "koniec pamiec\n";
    return "koniec awaria\n";
}

/* Who ended, as numbers for the VMM's log (0.10.1 step 1, S15): "kto <1 the program, 2 the compositor> <exit code, or
 * 128 + signal> <the compositor's rule the program broke last, 0: none>" — before "koniec …". */
static void kto(int ster, int program, int st, int regula)
{
    char l[48];
    int n = snprintf(l, sizeof l, "kto %d %d %d\n", program ? 1 : 2,
                     WIFEXITED(st) ? WEXITSTATUS(st) : WIFSIGNALED(st) ? 128 + WTERMSIG(st) : 255, regula);
    if (n > 0 && n < (int)sizeof l)
        do_vmm(ster, l);
}

struct petla {
    struct sesja *s;
    pid_t glowny;
    int koniec, regula, krok; /* koniec 2: the program out of time */
    unsigned long zabite, zabite_od;
    int zamyka, sygnal, ster_zamykania; /* ster_zamykania: where to say how closing went (-1: nowhere) */
    uint64_t zamyka_od;                 /* ms (CLOCK_MONOTONIC) */
};

static void sprzataj(struct petla *p, int ster)
{
    pid_t q;
    int st;
    while ((q = waitpid(-1, &st, WNOHANG)) > 0)
        if (q == p->glowny || q == p->s->komp) {
            loguj("%s zakończony (%d)", q == p->glowny ? "program sesji" : "kompozytor",
                  WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
            if (ster >= 0 && !p->koniec) {
                kto(ster, q == p->glowny, st, p->regula);
                do_vmm(ster, powod(q, p->glowny, st, p->zabite_od));
            }
            p->koniec = 1;
        }
}

/* Once a second: the program's other processes go first, and the VMM hears of every page killed for memory; every
 * LICZNIKI_S seconds the counters (0.10.1 step 1). */
static void pilnuj(struct petla *p, int ster)
{
    unsigned long z = pamiec_zabite();
    pamiec_kolejnosc(SESJA_UZYTKOWNIK, p->glowny);
    if (z > p->zabite)
        do_vmm(ster, "pamiec strona\n");
    p->zabite = z;
    if ((p->krok / 5) % LICZNIKI_S == 0)
        pamiec_liczniki(ster);
}

/* A line of the compositor on its pipe: "okno" — its first window (0.10.0 step 3, S30): "etap okno" to the VMM;
 * "regula N" — it disconnected the program for breaking its rule N (0.10.1 step 1): kept for "kto"; "pomiar …" (0.10.11
 * step 1), "pelny 1" and "pelny 0" (0.11.0 step 1): to the VMM as they are. */
static void od_kompozytora(struct petla *p, int ster)
{
    char b[512], w[200];
    int *okno = p->s->okno;
    ssize_t n = read(okno[0], b, sizeof b - 1);
    char *l, *z;
    if (n < 0 && errno == EAGAIN)
        return;
    if (n <= 0) {
        close(okno[0]);
        okno[0] = -1;
        return;
    }
    b[n] = '\0';
    for (l = strtok_r(b, "\n", &z); l != NULL; l = strtok_r(NULL, "\n", &z))
        if (strcmp(l, "okno") == 0)
            do_vmm(ster, "etap okno\n");
        else if (strncmp(l, "regula ", 7) == 0)
            p->regula = atoi(l + 7) > 0 && atoi(l + 7) < 1000 ? atoi(l + 7) : 0;
        else if (strncmp(l, "pomiar ", 7) == 0 || strcmp(l, "pelny 1") == 0 || strcmp(l, "pelny 0") == 0) {
            int k = snprintf(w, sizeof w, "%s\n", l);
            if (k > 0 && k < (int)sizeof w)
                do_vmm(ster, w);
        }
}

static uint64_t teraz_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static void zamykanie_start(struct petla *p, int odpowiedz)
{
    loguj("zamykam (prośba VMM)");
    if (odpowiedz)
        do_vmm(p->s->ster, "zamykam\n");
    kill(p->s->komp, SIGUSR1); /* the compositor: xdg_toplevel.close to every window */
    p->zamyka = 1;
    p->zamyka_od = teraz_ms();
    p->ster_zamykania = odpowiedz ? p->s->ster : -1;
}

static void zamykanie_krok(struct petla *p, int zamknij_okna_ms)
{
    uint64_t t = teraz_ms() - p->zamyka_od;
    if (!p->zamyka || p->koniec)
        return;
    if (!p->sygnal && t > (uint64_t)zamknij_okna_ms) {
        loguj("program sesji nie zamknął się po zamknięciu okien — SIGTERM");
        kill(p->glowny, SIGTERM);
        p->sygnal = 1;
    }
    if (t > (uint64_t)zamknij_okna_ms + ZAMYKANIE_RESZTA_MS)
        p->koniec = 2;
}

/* To the VMM: "zamykanie gotowe" (quit by itself, its data saved), "zamykanie sygnal" (only after SIGTERM — what it
 * had not saved may be gone), "zamykanie po czasie" (killed). */
static void zamykanie_koniec(const struct petla *p)
{
    do_vmm(p->ster_zamykania, p->koniec == 2 ? "zamykanie po czasie\n" : p->sygnal ? "zamykanie sygnal\n"
                                                                                 : "zamykanie gotowe\n");
}

void sesja_petla(struct sesja *s, pid_t glowny, int zamknij_okna_ms)
{
    struct petla p = { s, glowny, 0, 0, 0, pamiec_zabite(), 0, 0, 0, -1, 0 };
    p.zabite_od = p.zabite;
    pamiec_chron(glowny);
    while (!p.koniec) {
        struct pollfd f[2] = { { s->ster, POLLIN, 0 }, { s->okno[0], POLLIN, 0 } }; /* negative fds: ignored */
        int r = poll(f, 2, 200), ster = p.zamyka ? -1 : s->ster;
        if (f[1].revents & (POLLIN | POLLHUP))
            od_kompozytora(&p, ster);
        sprzataj(&p, ster);
        if (++p.krok % 5 == 0 && !p.koniec)
            pilnuj(&p, ster);
        if (r > 0 && (f[0].revents & (POLLIN | POLLHUP)) && !p.zamyka) {
            char b[64];
            ssize_t n = read(s->ster, b, sizeof b - 1);
            if (n > 0 && (b[n] = '\0', strstr(b, "pelny 0") != NULL)) /* 0.11.0 step 1: K1 ended the full screen */
                kill(s->komp, SIGUSR2);
            if (n <= 0 || strstr(b, "zamknij") != NULL)
                zamykanie_start(&p, n > 0);
        }
        zamykanie_krok(&p, zamknij_okna_ms);
    }
    zamykanie_koniec(&p);
}
