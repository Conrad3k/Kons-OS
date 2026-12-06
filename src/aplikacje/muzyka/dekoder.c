/* K1 Muzyka — the music decoder (0.17.5, ADR 0084): Muzyka never reads a byte of a music file; a music decoder in its own
 * sandbox does (src/dekoder_muzyki). One job at a time: Muzyka asks nadzorca for a decoder (MUZYKA_DEKODER on fd 6),
 * gets a channel to it (MUZYKA_KANAL), says what it wants (DEKM_UTWOR: OPIS — the first piece, for the library; GRAJ —
 * the whole file, for playing) and passes on the file's pieces as skarbiec gives them (DOK_CZYTAJ → DOK_TRESC →
 * DEKM_KAWALEK), unread. Back: the description (biblioteka.c, granie.c), the samples in parts (granie.c) or an error.
 * Everything from the decoder is checked (k1_odbierz_komunikat, k1_muz_opis_czytaj; the samples in granie.c).
 * Playing comes first: a GRAJ job takes the place of an OPIS one (its decoder ends when its channel closes). One request
 * to nadzorca at a time (it answers each with a channel; another job waits for it), and none answered in 10 s fails.
 * fd 6 also brings the channel to the sound service (DZWIEK_KANAL → granie.c). Part of Muzyka (muzyka.h). */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "k1_uslugi.h"
#include "muzyka.h"

#define CZEKAM_S 10.0 /* for a channel from nadzorca */

struct praca {
    uint32_t id;
    int tryb, typ;
    uint64_t rozmiar, wysylam; /* the whole file; what goes to the decoder */
};

enum { E_NIC = 0, E_PLIK, E_WYNIK };      /* passing on the pieces, waiting for the answer */
static struct praca chce, robi;           /* the job waiting for a decoder; the one with a decoder */
static int etap, fd_dek = -1, odpowiedz;  /* odpowiedz: the decoder said what it had to (OPIS / the last part / BLAD) */
static int w_drodze;                      /* a request to nadzorca not answered yet */
static double wyslano;
static uint32_t kawalek;                  /* the next piece for the decoder */
static uint32_t czytany_id, czytany_kawalek; /* a DOK_CZYTAJ not answered yet (0: none) */
static int odlozone;                      /* the first piece waits for that answer */

int dekoder_wolny(void)
{
    return etap == E_NIC && !w_drodze && chce.id == 0;
}

static void zacznij(void)
{
    struct k1_komunikat m = k1_komunikat_nowy(K1_KOM_MUZYKA_DEKODER, 0, 0, 0, 0, 0, 0);
    if (w_drodze || etap != E_NIC || chce.id == 0)
        return;
    if (k1_kanal_wyslij(FD_NADZORCA, &m, sizeof m, -1) != 0) {
        k1_log(TAG, "dekoder: prośba do nadzorcy nieudana");
        return;
    }
    w_drodze = 1;
    wyslano = k1_teraz();
}

/* The job failed (nothing came that it needed). */
static void nieudana(const struct praca *p, int kod)
{
    if (p->tryb == K1_MUZ_TRYB_GRAJ)
        granie_blad(p->id, kod);
    else
        biblioteka_blad(p->id, 0);
}

static void zamknij(void)
{
    if (fd_dek >= 0)
        close(fd_dek);
    fd_dek = -1;
    apl.kanaly[KANAL_DEKODER].fd = -1;
    etap = E_NIC;
}

/* The decoder is done (or gone): the next job. */
static void skoncz(void)
{
    if (etap != E_NIC && !odpowiedz)
        nieudana(&robi, K1_MUZ_BLAD_USZKODZONY);
    zamknij();
    robi.id = 0;
    if (chce.id != 0)
        zacznij();
    else
        biblioteka_dalej();
}

int dekoder_zadaj(const struct utwor *u, int tryb)
{
    struct praca p = { u->id, tryb, u->typ, u->rozmiar, u->rozmiar };
    if (u->rozmiar == 0 || (tryb == K1_MUZ_TRYB_GRAJ && u->rozmiar > K1_MUZ_MAKS_BAJTY))
        return -1;
    if (tryb == K1_MUZ_TRYB_OPIS) {
        if (!dekoder_wolny())
            return -1;
        p.wysylam = u->rozmiar < K1_MUZ_OPIS_BAJTY ? u->rozmiar : K1_MUZ_OPIS_BAJTY;
    } else if (etap != E_NIC) { /* playing first: the decoder of the other job ends with its channel */
        zamknij();
        robi.id = 0;
    }
    chce = p;
    zacznij();
    return 0;
}

void dekoder_przerwij(void)
{
    if (chce.tryb == K1_MUZ_TRYB_GRAJ)
        chce.id = 0;
    if (etap != E_NIC && robi.tryb == K1_MUZ_TRYB_GRAJ) {
        odpowiedz = 1; /* not a failure: Muzyka stopped it */
        skoncz();
    }
}

static void czytaj(void)
{
    czytany_id = robi.id;
    czytany_kawalek = kawalek;
    biblioteka_czytaj(robi.id, kawalek);
}

/* MUZYKA_KANAL: the channel to the decoder of the job waiting. */
static void kanal(int fd)
{
    struct k1_komunikat m;
    w_drodze = 0;
    if (chce.id == 0 || etap != E_NIC || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) { /* no longer wanted */
        close(fd);
        zacznij();
        return;
    }
    robi = chce;
    chce.id = 0;
    fd_dek = fd;
    apl.kanaly[KANAL_DEKODER].fd = fd;
    etap = E_PLIK;
    odpowiedz = 0;
    kawalek = 0;
    m = k1_komunikat_nowy(K1_KOM_DEKM_UTWOR, robi.id, (int32_t)robi.wysylam, robi.tryb, robi.typ, (int32_t)robi.rozmiar,
                          0);
    if (k1_kanal_wyslij(fd_dek, &m, sizeof m, -1) != 0) {
        k1_log(TAG, "dekoder: wysłanie nieudane");
        skoncz();
        return;
    }
    if (czytany_id != 0)
        odlozone = 1; /* the answer of an earlier DOK_CZYTAJ first */
    else
        czytaj();
}

int dekoder_tresc(const struct k1_komunikat *k, int fd)
{
    uint64_t od = (uint64_t)kawalek * K1_DOK_KAWALEK, ile;
    struct k1_komunikat m;
    if (czytany_id == 0 || k->obiekt != czytany_id || (uint32_t)k->b != czytany_kawalek)
        return 0;
    czytany_id = 0;
    if (odlozone || etap != E_PLIK || k->obiekt != robi.id || (uint32_t)k->b != kawalek) { /* an earlier job's */
        odlozone = 0;
        if (etap == E_PLIK)
            czytaj();
        return 1;
    }
    ile = robi.wysylam - od < K1_DOK_KAWALEK ? robi.wysylam - od : K1_DOK_KAWALEK;
    m = k1_komunikat_nowy(K1_KOM_DEKM_KAWALEK, robi.id, (int32_t)kawalek, k->a, 0, 0, 0);
    if (fd < 0 || (uint64_t)k->a != ile || k1_kom_u64(k->c, k->d) != robi.rozmiar ||
        k1_kanal_wyslij(fd_dek, &m, sizeof m, fd) != 0) { /* the file changed meanwhile, or the decoder is gone */
        k1_log(TAG, "dekoder: kawałek %u nie przeszedł", kawalek);
        skoncz();
        return 1;
    }
    kawalek++;
    if ((uint64_t)kawalek * K1_DOK_KAWALEK < robi.wysylam)
        czytaj();
    else
        etap = E_WYNIK;
    return 1;
}

int dekoder_wynik(const struct k1_komunikat *k)
{
    if (k->a != K1_KOM_DOK_CZYTAJ || czytany_id == 0 || k->obiekt != czytany_id)
        return 0;
    czytany_id = 0;
    if (odlozone) {
        odlozone = 0;
        czytaj();
    } else if (etap == E_PLIK && k->obiekt == robi.id) {
        k1_log(TAG, "dekoder: skarbiec nie dał kawałka %u (%d)", kawalek, k->b);
        skoncz();
    }
    return 1;
}

static void opis(int fd)
{
    uint8_t b[K1_MUZ_OPIS_REKORD];
    struct k1_muz_opis o;
    if (fd < 0 || k1_memfd_czytaj(fd, b, sizeof b) != 0 || k1_muz_opis_czytaj(b, sizeof b, &o) != 0 ||
        o.typ != robi.typ) {
        k1_log(TAG, "dekoder: odrzucono opis");
        skoncz();
        return;
    }
    biblioteka_opis(robi.id, &o, robi.tryb == K1_MUZ_TRYB_GRAJ);
    if (robi.tryb == K1_MUZ_TRYB_GRAJ)
        granie_opis(robi.id, &o);
    else
        odpowiedz = 1;
}

static void jeden(const struct k1_komunikat *k, int *fd)
{
    if (k->obiekt != robi.id || etap != E_WYNIK || odpowiedz) {
        k1_log(TAG, "dekoder: odrzucono komunikat (%d)", k->typ);
        skoncz();
        return;
    }
    if (k->typ == K1_KOM_DEKM_OPIS) {
        opis(*fd);
    } else if (k->typ == K1_KOM_DEKM_PROBKI && robi.tryb == K1_MUZ_TRYB_GRAJ) {
        odpowiedz = k->c != 0;
        granie_czesc(robi.id, (uint32_t)k->a, (uint32_t)k->b, k->c, *fd);
        *fd = -1; /* granie keeps it */
    } else if (k->typ == K1_KOM_DEKM_BLAD) {
        odpowiedz = 1;
        nieudana(&robi, k->a);
    } else {
        skoncz();
    }
}

static void dekoder_odbierz(void)
{
    for (int n = 0; n < 8 && fd_dek >= 0; n++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(fd_dek, K1_UID_DEKODER_MUZYKI, K1_KIER_OD_DEKODERA_MUZYKI, &k, &fd);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) {
            skoncz();
            break;
        }
        if (w == K1_ODB_JEST)
            jeden(&k, &fd);
        if (fd >= 0)
            close(fd);
    }
    k1_apl_odswiez(&apl);
}

/* fd 6: nadzorca — the channel to a decoder, the channel to the sound service. */
static void nadzorca_odbierz(void)
{
    for (int n = 0; n < 8; n++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_OD_NADZORCY, &k, &fd);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) {
            apl.kanaly[KANAL_NADZORCA].fd = -1;
            break;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_MUZYKA_KANAL && fd >= 0) {
            kanal(fd);
            fd = -1;
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_DZWIEK_KANAL && fd >= 0) {
            granie_nadzorca_dzwiek(fd);
        }
        if (fd >= 0)
            close(fd);
    }
    k1_apl_odswiez(&apl);
}

/* No channel from nadzorca for too long: the job fails, the next may ask. */
int dekoder_zegar(void)
{
    double zostalo;
    if (!w_drodze)
        return -1;
    zostalo = wyslano + CZEKAM_S - k1_teraz();
    if (zostalo > 0)
        return (int)(zostalo * 1000) + 1;
    k1_log(TAG, "dekoder: nadzorca nie dał kanału");
    w_drodze = 0;
    if (chce.id != 0) {
        struct praca p = chce;
        chce.id = 0;
        nieudana(&p, K1_MUZ_BLAD_USZKODZONY);
    }
    biblioteka_dalej();
    return -1;
}

void dekoder_start(void)
{
    apl.kanaly[KANAL_NADZORCA].fd = FD_NADZORCA;
    apl.kanaly[KANAL_NADZORCA].dane = nadzorca_odbierz;
    apl.kanaly[KANAL_DEKODER].fd = -1;
    apl.kanaly[KANAL_DEKODER].dane = dekoder_odbierz;
}
