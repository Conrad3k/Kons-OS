/* K1 nadzorca — the images of the applications from the Sklep in skarbiec (0.14.0 step 1b, ADR 0066 pkt 4, T4).
 * An application from the Sklep is a row of K1_STREFY with zrodlo SKLEP: its layer is not in the A/B slot but in
 * skarbiec, in pieces of the zone's owner (K1_OB_OBRAZ + i, K1_OBRAZ_KAWALEK each; k1_komunikat.h), and only nadzorca
 * writes them — through its own image channel to skarbiec (SKARB_KLIENT e = K1_SKARB_KL_OBRAZ). The zone's VMM only reads
 * them and checks every block against the tree (src/strefa/warstwa_skarb.c).
 *   INSTALUJ: the line of the image K1 vouches for (step 1b: /rdzen/strefy/<obraz>.sklep of the test image; step 2: the
 *     signed catalog), the old line deleted first (a half-written image is never "installed"), the download zone
 *     downloads <obraz>.img into a socket pair (strefy_siec.c gives its VMM our end: sklep_gniazdo), we cut the bytes
 *     into pieces and write them one by one — reading the socket again only when skarbiec said the last one is saved
 *     (the zone waits meanwhile); exactly the image's bytes and the zone's footer (k1_stopka.h, 16 B) — anything else is
 *     a wrong file. Then the line is written: installed. A failure deletes what was written.
 *   USUN: the line first, then the pieces (on request, and when the VMM said its image is wrong: K1_STREFA_KONIEC_OBRAZ).
 * nadzorca never reads the bytes as anything but bytes (no format, no parsing) — what they are, the VMM checks.
 * One job at a time, never while the download zone or the writing program works (updates, aktualizacja.c); a job takes
 * at most LIMIT_S. Step 1b: only the test program asks (URUCHOM_STREFE c; it hears TEST_WYNIK when the job is done);
 * step 2: the Sklep window. Part of nadzorca. */
#include "nadzorca.h"

#include "k1_obraz_strefy.h"
#include "k1_stopka.h"

#define STREFY "/rdzen/strefy"
#define LIMIT_S (40.0 * 60)
#define LINIA_MAKS 160

int sklep_czytaj = -1; /* the download's socket while we take bytes (main.c polls it), else -1 */
int sklep_skarb = -1;  /* the image channel to skarbiec while a job runs */

static struct {
    int nr, praca, z_testu, wynik;
    int instalacja;     /* the job was an install (praca becomes USUN when it fails) */
    int pobrane;        /* our end of the pair (bytes from the download zone) */
    int dla_strefy;     /* the zone's end, until its VMM takes it */
    char linia[LINIA_MAKS];
    size_t linia_dl;
    struct k1_obraz_strefy o;
    uint64_t przyjete;  /* bytes of the image (and then of the footer) received */
    uint32_t w_buforze, kawalek, kawalki;
    uint32_t czeka;     /* the object whose WYNIK we wait for, 0: none */
    double od;
} sk = { .pobrane = -1, .dla_strefy = -1 };
static uint8_t bufor[K1_OBRAZ_KAWALEK];
static int do_usuniecia[K1_STREFY_MAKS + 1]; /* a wrong image, waiting for the job before it */

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

/* The line of zone nr's image K1 vouches for, into t (its length), or 0 (none: no such application in this K1). */
static size_t linia_obrazu(int nr, char *t, size_t n, struct k1_obraz_strefy *o)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    char sciezka[96];
    ssize_t r;
    if (z == NULL || z->zrodlo != K1_OBRAZ_SKLEP)
        return 0;
    snprintf(sciezka, sizeof sciezka, STREFY "/%s.sklep", z->obraz);
    r = k1_czytaj_plik(AT_FDCWD, sciezka, t, n);
    if (r <= 0 || k1_obraz_strefy_czytaj(t, (size_t)r, o) != 0 || o->za != 0 ||
        o->bajty > (uint64_t)K1_OBRAZ_KAWALKI * K1_OBRAZ_KAWALEK)
        return 0;
    return (size_t)r;
}

int sklep_linia(int nr)
{
    char t[LINIA_MAKS];
    struct k1_obraz_strefy o;
    size_t n = sk.nr == nr ? 0 : linia_obrazu(nr, t, sizeof t, &o); /* not while its image is being written */
    return n > 0 ? k1_memfd_z_danymi("k1-linia-obrazu", t, n) : -1;
}

static void koniec_pracy(void);

static void wyslij(int typ, uint32_t obiekt, const void *dane, uint32_t dl)
{
    struct k1_komunikat k = k1_komunikat_nowy(typ, obiekt, (int32_t)dl, 0, 0, 0, 0);
    int m = dane != NULL ? k1_memfd_z_danymi("k1-obraz", dane, dl) : -1;
    int r = (dane != NULL && m < 0) || k1_kanal_wyslij(sklep_skarb, &k, sizeof k, m) != 0;
    if (m >= 0)
        close(m);
    sk.czeka = obiekt;
    sklep_czytaj = -1; /* no more bytes until skarbiec answers */
    if (r) { /* skarbiec is gone: the job ends here (what was written stays until the next one) */
        sk.wynik = -1;
        koniec_pracy();
    }
}

static void koniec_pracy(void)
{
    const struct k1_strefa_opis *z = k1_strefa(sk.nr);
    k1_log(TAG, "sklep: %s — %s (%.0f s)", z->tytul,
           sk.instalacja ? (sk.wynik == 0 ? "obraz zainstalowany w skarbcu" : "instalacja nieudana, zapisane kawałki usunięte")
                                          : (sk.wynik == 0 ? "obraz usunięty ze skarbca" : "usuwanie nieudane"),
           k1_teraz() - sk.od);
    if (sk.z_testu && test_kanal >= 0)
        odpowiedz_testowi(sk.wynik, -1);
    zamknij(&sklep_skarb);
    zamknij(&sk.pobrane);
    zamknij(&sk.dla_strefy);
    sklep_czytaj = -1;
    sk.nr = 0;
}

/* Deleting: the line, then the pieces — the expected ones, and past them while skarbiec still had some. */
static void usun_nastepny(int bylo)
{
    if (sk.czeka == K1_OB_OBRAZ_SKROT || sk.czeka == 0)
        sk.kawalek = 0;
    else
        sk.kawalek++;
    if (sk.kawalek >= K1_OBRAZ_KAWALKI || (sk.kawalek >= sk.kawalki && !bylo && sk.czeka != K1_OB_OBRAZ_SKROT)) {
        sk.czeka = 0;
        koniec_pracy();
        return;
    }
    wyslij(K1_KOM_SKARB_USUN, K1_OB_OBRAZ + sk.kawalek, NULL, 0);
}

static int zajete(void)
{
    struct usluga *p = usluga_profilu(k1_strefa(K1_STREFA_POBIERANIE)->profil);
    return sk.nr != 0 || instalator()->pid > 0 || (p != NULL && p->pid > 0);
}

/* Starts a job for zone nr: 0, or -1 (refused: logged). */
static int zacznij(int nr, int praca, int z_testu)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    struct usluga *u = z != NULL ? usluga_profilu(z->profil) : NULL;
    int para[2];
    if (z == NULL || z->zrodlo != K1_OBRAZ_SKLEP || u == NULL || u->pid > 0 || zajete())
        return -1;
    memset(&sk.o, 0, sizeof sk.o);
    sk.linia_dl = linia_obrazu(nr, sk.linia, sizeof sk.linia, &sk.o);
    if (praca == K1_STREFA_INSTALUJ && sk.linia_dl == 0) {
        k1_log(TAG, "sklep: %s — brak linii obrazu w tym K1", z->tytul);
        return -1;
    }
    sklep_skarb = kanal_do_skarbca_obrazu(z->profil);
    if (sklep_skarb < 0)
        return -1;
    sk.nr = nr, sk.praca = praca, sk.instalacja = praca == K1_STREFA_INSTALUJ, sk.z_testu = z_testu, sk.wynik = 0;
    sk.od = k1_teraz();
    sk.przyjete = 0, sk.w_buforze = 0, sk.kawalek = 0;
    sk.kawalki = (uint32_t)((sk.o.bajty + K1_OBRAZ_KAWALEK - 1) / K1_OBRAZ_KAWALEK);
    if (praca == K1_STREFA_INSTALUJ) {
        char cel[K1_STREFA_CEL_MAKS + 1];
        snprintf(cel, sizeof cel, "%s.img", z->obraz);
        if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, para) != 0) {
            sk.wynik = -1;
            koniec_pracy();
            return -1;
        }
        sk.pobrane = para[0], sk.dla_strefy = para[1];
        fcntl(sk.pobrane, F_SETFL, O_NONBLOCK);
        if (!strefa_pobierania(cel, z_testu)) {
            sk.wynik = -1;
            koniec_pracy();
            return -1;
        }
        k1_log(TAG, "sklep: %s — pobieram obraz (%llu B)", z->tytul, (unsigned long long)sk.o.bajty);
    } else {
        k1_log(TAG, "sklep: %s — usuwam obraz", z->tytul);
    }
    sk.czeka = 0;
    wyslij(K1_KOM_SKARB_USUN, K1_OB_OBRAZ_SKROT, NULL, 0); /* the line first: no longer installed from now on */
    return 0;
}

int sklep_prosba(int nr, int praca, int z_testu)
{
    if (zacznij(nr, praca, z_testu) == 0)
        return 0;
    k1_log(TAG, "sklep: prośba dla strefy %d odrzucona (zajęte albo nie ze Sklepu)", nr);
    return -1;
}

int sklep_gniazdo(void)
{
    int fd = sk.dla_strefy;
    sk.dla_strefy = -1;
    return fd;
}

void sklep_strefa_koniec(void)
{
    zamknij(&sk.dla_strefy); /* the download zone ended: what it did not write, never comes */
}

void sklep_obraz_zly(int nr)
{
    if (nr >= 1 && nr <= K1_STREFY_MAKS)
        do_usuniecia[nr] = 1; /* sklep_okresowe starts it when nothing else runs */
}

/* A failed install: what was written goes. */
static void nieudane(const char *powod)
{
    k1_log(TAG, "sklep: %s — %s", k1_strefa(sk.nr)->tytul, powod);
    sk.wynik = -1;
    zamknij(&sk.pobrane);
    sklep_czytaj = -1;
    sk.praca = K1_STREFA_USUN;
    sk.kawalki = sk.kawalek + (sk.czeka >= K1_OB_OBRAZ && sk.czeka < K1_OB_OBRAZ_SKROT);
    sk.czeka = 0;
    usun_nastepny(1);
}

/* The bytes in the buffer as the next piece (or, after the last one, the line): written. */
static void zapisz_kawalek(void)
{
    wyslij(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ + sk.kawalek, bufor, sk.w_buforze);
}

void obsluz_sklep_pobrane(void)
{
    for (int i = 0; i < 64 && sklep_czytaj >= 0; i++) {
        uint64_t zostalo = sk.o.bajty + K1_STOPKA - sk.przyjete;
        uint32_t miejsce = K1_OBRAZ_KAWALEK - sk.w_buforze;
        static uint8_t stopka[K1_STOPKA];
        ssize_t r;
        if (sk.przyjete < sk.o.bajty) {
            uint64_t do_konca = sk.o.bajty - sk.przyjete;
            r = read(sk.pobrane, bufor + sk.w_buforze, do_konca < miejsce ? (size_t)do_konca : miejsce);
        } else {
            r = read(sk.pobrane, stopka, zostalo > 0 ? (size_t)zostalo : 1);
        }
        if (r < 0 && (errno == EAGAIN || errno == EINTR))
            return;
        if (r < 0 || (r == 0 && sk.przyjete != sk.o.bajty + K1_STOPKA)) {
            nieudane("pobieranie przerwane albo plik krótszy niż obraz");
            return;
        }
        if (r == 0) { /* the whole image and the footer: the line makes it installed */
            zamknij(&sk.pobrane);
            wyslij(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ_SKROT, sk.linia, (uint32_t)sk.linia_dl);
            return;
        }
        if (sk.przyjete >= sk.o.bajty && (uint64_t)r > zostalo) {
            nieudane("plik dłuższy niż obraz");
            return;
        }
        sk.przyjete += (uint64_t)r;
        if (sk.przyjete <= sk.o.bajty)
            sk.w_buforze += (uint32_t)r;
        if (sk.w_buforze == K1_OBRAZ_KAWALEK || (sk.przyjete == sk.o.bajty && sk.w_buforze > 0)) {
            zapisz_kawalek();
            return;
        }
    }
}

/* skarbiec's WYNIK for the object we wait for. */
static void wynik(int32_t b)
{
    uint32_t ob = sk.czeka;
    if (sk.praca == K1_STREFA_USUN) {
        if (b != 0 && b != K1_SKARB_BRAK)
            sk.wynik = -1;
        usun_nastepny(b == 0);
        return;
    }
    if (b != 0 && !(ob == K1_OB_OBRAZ_SKROT && sk.przyjete == 0 && b == K1_SKARB_BRAK)) {
        nieudane(b == K1_SKARB_PELNY ? "brak miejsca w skarbcu" : "skarbiec nie zapisał obrazu");
        return;
    }
    sk.czeka = 0;
    if (ob == K1_OB_OBRAZ_SKROT && sk.przyjete > 0) { /* the line written: done */
        koniec_pracy();
        return;
    }
    if (ob != K1_OB_OBRAZ_SKROT) {
        sk.kawalek++;
        sk.w_buforze = 0;
    }
    sklep_czytaj = sk.pobrane; /* the next bytes */
}

void obsluz_sklep_skarb(void)
{
    for (int i = 0; i < 16 && sklep_skarb >= 0; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(sklep_skarb, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (fd >= 0)
            close(fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            sk.wynik = -1;
            koniec_pracy();
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && sk.czeka != 0 && k.obiekt == sk.czeka)
            wynik(k.b);
    }
}

void sklep_okresowe(double t)
{
    if (sk.nr != 0 && t - sk.od > LIMIT_S) {
        sk.wynik = -1;
        koniec_pracy();
    }
    for (int nr = 1; nr <= K1_STREFY_MAKS && sk.nr == 0; nr++)
        if (do_usuniecia[nr] && !zajete() && zacznij(nr, K1_STREFA_USUN, 0) == 0)
            do_usuniecia[nr] = 0;
}
