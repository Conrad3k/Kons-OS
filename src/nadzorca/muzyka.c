/* K1 nadzorca — Muzyka (0.17.5, ADR 0084): its channel (KANAL_MUZYKI, its fd 6) — a music decoder on its request: a new
 * dekoder_muzyki process with fd 3 = a new channel, whose other end goes to Muzyka (MUZYKA_KANAL); and the channel to
 * the sound service (DZWIEK_KANAL, dzwiek.c). One decoder at a time: a new request stops the running one (Muzyka wants
 * another file — the next track, or the next file of its library) and starts when it has ended. We never touch the file,
 * its description or its samples — they go between Muzyka and the decoder. Part of nadzorca (see main.c). */
#include "nadzorca.h"

int muzyka_kanal = -1;
static int czeka; /* a request that waits for the running decoder to end */

static void uruchom_dekoder(void)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_DEKODER_MUZYKI);
    int para[2], tak = 1;
    if (muzyka_kanal < 0 || k1_kanal_utworz(para) != 0)
        return;
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) == 0 &&
        uruchom(u, &profile[K1_PROFIL_DEKODER_MUZYKI], &para[0], 1) > 0) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_MUZYKA_KANAL, 0, 0, 0, 0, 0, 0);
        if (k1_kanal_wyslij(muzyka_kanal, &k, sizeof k, para[1]) != 0)
            k1_log(TAG, "muzyka: wysłanie kanału dekodera nieudane");
    }
    close(para[0]);
    close(para[1]);
}

void muzyka_nowy_kanal(void)
{
    czeka = 0;
    dzwiek_nowa_muzyka();
}

static void prosba(void)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_DEKODER_MUZYKI);
    if (u->pid > 0) { /* the file it decodes is no longer wanted */
        kill(u->pid, SIGKILL);
        czeka = 1;
        return;
    }
    uruchom_dekoder();
}

/* The decoder ended (zakonczona): a request that waited starts now. */
void muzyka_dekoder_koniec(void)
{
    if (czeka) {
        czeka = 0;
        uruchom_dekoder();
    }
}

/* Muzyka's fd 6: it may only ask for a music decoder. */
void obsluz_muzyke(void)
{
    for (int i = 0; i < 8 && muzyka_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(muzyka_kanal, K1_UID_MUZYKA, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(muzyka_kanal);
            muzyka_kanal = -1;
            czeka = 0;
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_MUZYKA_DEKODER)
            prosba();
        else
            k1_log(TAG, "muzyka: odrzucono prośbę");
    }
}
