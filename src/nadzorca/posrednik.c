/* K1 nadzorca — the graphics broker (0.10.9 step 5, ADR 0049 pkt 2, 7; plan T11, T14, T15, S44). The render node of the
 * card (karta.c: the stronger card of a family it knows — i915 or amdgpu, 0.14.8 step 5, ADR 0079) goes only to it —
 * never to ekran, an application or a VMM. A zone's broker on amdgpu gets it once more for each guest context (fd 5..12:
 * radeonsi allocates the card's addresses itself, so each guest context needs an address space of its own).
 *  - The question at boot: a few seconds after the desktop, one broker (row POSREDNIK, UID 110) says whether the card
 *    can keep the zones apart (fast graphics possible) and ends; Ustawienia → Przeglądarka show it (POSR_KARTA). Ended
 *    without an answer: BLAD with its code.
 *  - The broker of a zone (its row's profile K1_PROFIL_POSREDNIK_<ZONE>, its own UID and cgroup): started with the
 *    zone's VMM, which gets its channel (step 6, only with the switch on); it ends with the VMM (posrednik_strefa_koniec)
 *    or when its channel closes, and is never started again by itself: a crash or a hang (K1_POSR_KONIEC_ZAWIESZENIE)
 *    ends fast graphics of that zone until the zone opens again (T15). In this step the test program asks for it
 *    (TEST_POSREDNIK — with b=1 the test engine: no card).
 *  - T14: its memory counts to the zone (posrednik_pamiec_mib: the rozdzielacz). */
#include "nadzorca.h"

int posrednik_kanal = -1; /* our end of the question's channel */
static struct {
    int stan, kod;
} karta = { K1_POSR_KARTA_SPRAWDZA, 0 };
static int zapytano, wezel_sprawdzony, wyslano = -1;

static void zamknij(const int *k, int n)
{
    for (int i = 0; i < n; i++)
        close(k[i]);
}

/* The render node(s) of the broker's card into k: one, and on amdgpu for a zone's broker one more per guest context.
 * How many, or -1: no card. */
static int pliki_karty(int *k, int strefa)
{
    int rodzina = 0, wezel = karta_grafiki(&rodzina), n;
    if (wezel < 0)
        return -1;
    n = rodzina == K1_POSR_RODZINA_AMDGPU && strefa > 0 ? 1 + K1_POSR_GOSCIE : 1;
    for (int i = 0; i < n; i++)
        if ((k[i] = karta_otworz(wezel)) < 0) {
            zamknij(k, i);
            return -1;
        }
    return n;
}

static void ustaw(int stan, int kod)
{
    karta.stan = stan;
    karta.kod = stan == K1_POSR_KARTA_NIE || stan == K1_POSR_KARTA_BLAD ? kod & 0xff : 0;
    k1_log(TAG, "karta graficzna a szybka grafika: stan %d, kod %d", karta.stan, karta.kod);
    wyslano = -1;
    posrednik_wyslij_ustawieniom();
}

/* Every loop: the question once, 4 s after the desktop started (a second after the film decoder's: one at a time). */
void posrednik_po_starcie(double t)
{
    static double kiedy;
    struct usluga *gui = usluga_profilu(K1_PROFIL_GUI);
    int fd, rodzina;
    if (zapytano)
        return;
    if (!wezel_sprawdzony) { /* no card of a known family: known at once (and Ustawienia never wait) */
        wezel_sprawdzony = 1;
        if (karta_grafiki(&rodzina) < 0) {
            zapytano = 1;
            ustaw(K1_POSR_KARTA_BRAK, 0);
            return;
        }
    }
    if (gui == NULL || gui->pid <= 0)
        return;
    if (kiedy == 0) {
        kiedy = t + 4.0;
        return;
    }
    if (t < kiedy)
        return;
    zapytano = 1;
    if (pliki_karty(&fd, 0) != 1) {
        ustaw(K1_POSR_KARTA_BRAK, 0);
        return;
    }
    posrednik_kanal = karta_uruchom(usluga_profilu(K1_PROFIL_POSREDNIK), 0, 0, fd);
    close(fd);
    if (posrednik_kanal < 0)
        ustaw(K1_POSR_KARTA_BLAD, 0);
}

/* The answer to the question (POSR_UMIE); the broker ends by itself right after. */
void obsluz_posrednika(void)
{
    struct k1_komunikat k;
    enum k1_odbior_wynik w = k1_odbierz_komunikat(posrednik_kanal, K1_UID_POSREDNIK, K1_KIER_OD_POSREDNIKA, &k, NULL);
    if (w == K1_ODB_PUSTO)
        return;
    if (w == K1_ODB_JEST && k.typ == K1_KOM_POSR_UMIE)
        ustaw(k.a, k.b);
    else if (w != K1_ODB_KONIEC)
        k1_log(TAG, "pośrednik grafiki: odrzucono komunikat");
    if (w != K1_ODB_KONIEC && karta.stan == K1_POSR_KARTA_SPRAWDZA)
        return;
    close(posrednik_kanal);
    posrednik_kanal = -1;
}

/* A broker ended: the question without an answer is a failure (its code in Ustawienia); a zone's broker — why. */
void posrednik_koniec(const struct usluga *u, int status)
{
    int kod = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    int nr = k1_profil_posrednika(u->profil);
    if (u->profil == K1_PROFIL_POSREDNIK && karta.stan == K1_POSR_KARTA_SPRAWDZA)
        ustaw(K1_POSR_KARTA_BLAD, kod);
    else if (nr != 0)
        k1_log(TAG, "pośrednik grafiki strefy %d zakończył się (kod %d): %s", nr, kod,
               kod == 0                            ? "koniec strefy albo jej kanału"
               : kod == K1_POSR_KONIEC_ZAWIESZENIE ? "kontekst strefy zawiesił kartę — koniec szybkiej grafiki tej strefy"
               : kod == K1_KOD_SECCOMP             ? "zabronione wywołanie — koniec szybkiej grafiki tej strefy"
                                                   : "awaria — koniec szybkiej grafiki tej strefy");
}

/* Whether the card serves fast graphics, to Ustawienia (fd 4) when it changed or Ustawienia started. */
void posrednik_wyslij_ustawieniom(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_POSR_KARTA, 0, karta.stan, karta.kod, 0, 0, 0);
    if (ustaw_kanal < 0 || ustaw_kanal == wyslano)
        return;
    if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) == 0)
        wyslano = ustaw_kanal;
}

void posrednik_nowy_kanal_ustawien(void)
{
    wyslano = -1;
}

/* The broker of zone nr: the client's end of its channel (the VMM's, or the test program's), or -1. The card's broker
 * only where the card serves fast graphics; the test engine (test) always — with "the card's memory": a sparse memfd
 * of K1_POSR_BUFOR_MAKS bytes it shares as every buffer (step 6: the VMM maps it like a dma-buf; test image only). */
static int pamiec_testowa(void)
{
    int fd = k1_memfd_nowy("posrednik-testowy");
    if (fd >= 0 && (ftruncate(fd, (off_t)K1_POSR_BUFOR_MAKS) != 0 ||
                    fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) != 0)) /* filmy writes into it: never smaller */
        close(fd), fd = -1;
    return fd;
}

/* 0.14.0: the broker of the zone's previous start may not be reaped yet (its VMM ended, the broker after it — the next
 * start came in the same turn of the main loop, test-strefa in CI): then the new zone got no broker at all (no fast
 * graphics, no films). With the zone's VMM gone, that broker serves nobody: it is ended and reaped here (at most 2 s;
 * the usual end — zakonczona). */
static void stary_zebrany(struct usluga *u, int nr)
{
    struct usluga *vmm = usluga_profilu(k1_strefa(nr)->profil);
    int status = 0;
    pid_t w = 0;
    if (u == NULL || u->pid <= 0 || (vmm != NULL && vmm->pid > 0))
        return;
    kill(u->pid, SIGKILL);
    for (int i = 0; i < 200 && (w = waitpid(u->pid, &status, WNOHANG)) == 0; i++) {
        struct timespec t = { 0, 10 * 1000 * 1000 };
        nanosleep(&t, NULL);
    }
    if (w == u->pid)
        zakonczona(u, status);
}

int posrednik_dla_strefy(int nr, int test)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
    int k[1 + K1_POSR_GOSCIE], n, klient;
    stary_zebrany(u, nr);
    if (test)
        k[0] = pamiec_testowa(), n = k[0] >= 0;
    else
        n = pliki_karty(k, nr);
    if (u == NULL || (!test && (n < 1 || karta.stan != K1_POSR_KARTA_UMIE))) {
        zamknij(k, n);
        return -1;
    }
    klient = karta_uruchom_pliki(u, nr, test, k, n);
    zamknij(k, n);
    if (klient >= 0)
        karta_oom_tlo(u->pid);
    return klient;
}

void posrednik_strefa_koniec(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
    if (u != NULL && u->pid > 0)
        kill(u->pid, SIGKILL);
}

int32_t posrednik_pamiec_mib(int nr)
{
    return karta_pamiec_mib(karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr));
}

int posrednik_dziala(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
    return u != NULL && u->pid > 0;
}

int posrednik_karta_umie(void)
{
    return karta.stan == K1_POSR_KARTA_UMIE;
}
