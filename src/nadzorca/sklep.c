/* K1 nadzorca — the images of the applications from the Sklep in skarbiec (0.14.0 step 1b, ADR 0066 pkt 4, T4).
 * An application from the Sklep is a row of K1_STREFY with zrodlo SKLEP: its layer is not in the A/B slot but in
 * skarbiec, in pieces of the zone's owner (K1_OB_OBRAZ + i, K1_OBRAZ_KAWALEK each; k1_komunikat.h), and only nadzorca
 * writes them — through its own image channel to skarbiec (SKARB_KLIENT e = K1_SKARB_KL_OBRAZ). The zone's VMM only reads
 * them and checks every block against the tree (src/strefa/warstwa_skarb.c).
 *   INSTALUJ: the line of the image K1 vouches for (0.14.0 step 2a: the signed catalog's, confirmed after the waiting —
 *     sklep_katalog.c), the old line deleted first (a half-written image is never "installed"), the download zone
 *     downloads download/k1-v<release>/k1-sklep-<obraz>.img into a socket pair (strefy_siec.c gives its VMM our end:
 *     sklep_gniazdo), we cut the bytes
 *     into pieces and write them one by one — reading the socket again only when skarbiec said the last one is saved
 *     (the zone waits meanwhile); exactly the image's bytes and the zone's footer (k1_stopka.h, 16 B) — anything else is
 *     a wrong file. Then the line is written: installed. A failure deletes what was written.
 *   USUN: the line first, then the pieces (on request, and when the VMM said its image is wrong: K1_STREFA_KONIEC_OBRAZ);
 *     with the data (the owner's D3: A) then its disk in skarbiec too (strefa_dane_usun).
 *   SPIS (step 2a): once after the start, the line of every application from the Sklep — what is installed (the line K1
 *     gives its VMM on fd 12: it came from the signed catalog when it was installed, and only we write it).
 * nadzorca never reads the bytes as anything but bytes (no format, no parsing) — what they are, the VMM checks.
 * One job at a time, never while the download zone or the writing program works (updates, aktualizacja.c); a job takes
 * at most LIMIT_S. The Sklep window asks (sklep_okno.c; it sees the state change) and the test program (URUCHOM_STREFE c;
 * it hears TEST_WYNIK when the job is done). Part of nadzorca. */
#include "nadzorca.h"

#include "k1_obraz_strefy.h"
#include "k1_stopka.h"

#define LIMIT_S (40.0 * 60)
#define LINIA_MAKS 160

int sklep_czytaj = -1; /* the download's socket while we take bytes (main.c polls it), else -1 */
int sklep_skarb = -1;  /* the image channel to skarbiec while a job runs */

#define SPIS 3 /* sk.praca: reading the installed lines (sklep_spis) */

static struct {
    int nr, praca, z_testu, wynik, z_danymi;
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
static int spis_zrobiony;

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

int sklep_linia(int nr)
{
    const char *t = nr >= 1 && nr <= K1_STREFY_MAKS && sk.nr != nr ? sklep_apl[nr].linia : ""; /* not while it is written */
    return t[0] ? k1_memfd_z_danymi("k1-linia-obrazu", t, strlen(t)) : -1;
}

int sklep_spis_gotowy(void)
{
    return spis_zrobiony;
}

int sklep_zajety(void)
{
    return sk.nr != 0;
}

int sklep_praca(int nr)
{
    return sk.nr == nr && sk.praca != SPIS ? (sk.instalacja ? K1_STREFA_INSTALUJ : K1_STREFA_USUN) : 0;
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

static void spis_nastepny(void);

static void koniec_pracy(void)
{
    const struct k1_strefa_opis *z = k1_strefa(sk.nr);
    int nr = sk.nr;
    if (sk.praca == SPIS) {
        spis_nastepny();
        return;
    }
    k1_log(TAG, "sklep: %s — %s (%.0f s)", z->tytul,
           sk.instalacja ? (sk.wynik == 0 ? "obraz zainstalowany w skarbcu" : "instalacja nieudana, zapisane kawałki usunięte")
                                          : (sk.wynik == 0 ? "obraz usunięty ze skarbca" : "usuwanie nieudane"),
           k1_teraz() - sk.od);
    if (sk.instalacja && sk.wynik == 0) {
        memcpy(sklep_apl[nr].linia, sk.linia, sk.linia_dl);
        sklep_apl[nr].linia[sk.linia_dl] = '\0';
        sklep_apl[nr].blad = 0;
    } else if (!sk.instalacja) {
        sklep_apl[nr].linia[0] = '\0'; /* the line went first: not installed, whatever else failed */
    }
    if (!sk.instalacja && sk.z_danymi) /* D3: A — its disk in skarbiec too */
        strefa_dane_usun(nr);
    if (sk.z_testu && test_kanal >= 0)
        odpowiedz_testowi(sk.wynik, -1);
    zamknij(&sklep_skarb);
    zamknij(&sk.pobrane);
    zamknij(&sk.dla_strefy);
    sklep_czytaj = -1;
    sk.nr = 0;
    sk.praca = 0;
    sklep_okno_wszystko();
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
static int zacznij(int nr, int praca, int z_testu, int z_danymi)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    struct usluga *u = z != NULL ? usluga_profilu(z->profil) : NULL;
    uint32_t w = 0;
    int para[2];
    if (z == NULL || z->zrodlo != K1_OBRAZ_SKLEP || u == NULL || u->pid > 0 || zajete())
        return -1;
    memset(&sk.o, 0, sizeof sk.o);
    sk.linia_dl = praca == K1_STREFA_INSTALUJ ? sklep_katalog_linia(nr, sk.linia, sizeof sk.linia, &sk.o, &w) : 0;
    if (praca == K1_STREFA_INSTALUJ &&
        (sk.linia_dl == 0 || sk.o.za != 0 || sk.o.bajty > (uint64_t)K1_OBRAZ_KAWALKI * K1_OBRAZ_KAWALEK)) {
        k1_log(TAG, "sklep: %s — nie ma czego instalować (katalog bez potwierdzonego obrazu dla tego K1)", z->tytul);
        return -1;
    }
    sklep_skarb = kanal_do_skarbca_obrazu(z->profil);
    if (sklep_skarb < 0)
        return -1;
    sk.nr = nr, sk.praca = praca, sk.instalacja = praca == K1_STREFA_INSTALUJ, sk.z_testu = z_testu, sk.wynik = 0;
    sk.z_danymi = praca == K1_STREFA_USUN && z_danymi;
    sklep_apl[nr].procent = 0;
    if (praca == K1_STREFA_INSTALUJ)
        sklep_apl[nr].blad = 0;
    sk.od = k1_teraz();
    sk.przyjete = 0, sk.w_buforze = 0, sk.kawalek = 0;
    sk.kawalki = (uint32_t)((sk.o.bajty + K1_OBRAZ_KAWALEK - 1) / K1_OBRAZ_KAWALEK);
    if (praca == K1_STREFA_INSTALUJ) {
        char cel[K1_STREFA_CEL_MAKS + 1];
        snprintf(cel, sizeof cel, "download/k1-v%u.%u.%u/k1-sklep-%s.img", w >> 16, w >> 8 & 255, w & 255, z->obraz);
        if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, para) != 0) {
            sk.wynik = -1;
            koniec_pracy();
            return -1;
        }
        sk.pobrane = para[0], sk.dla_strefy = para[1];
        fcntl(sk.pobrane, F_SETFL, O_NONBLOCK);
        if (!strefa_pobierania(cel, z_testu || sklep_test == 1)) { /* the window in the test of the Sklep: its server too */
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

int sklep_prosba(int nr, int praca, int z_testu, int z_danymi)
{
    if (zacznij(nr, praca, z_testu, z_danymi) == 0) {
        sklep_okno_wszystko();
        return 0;
    }
    k1_log(TAG, "sklep: prośba dla strefy %d odrzucona (zajęte albo nie ze Sklepu)", nr);
    return -1;
}

int sklep_gniazdo(void)
{
    int fd = sk.dla_strefy;
    sk.dla_strefy = -1;
    return fd >= 0 ? fd : sklep_katalog_gniazdo(); /* 0.14.0 step 2a: or the catalog's */
}

void sklep_strefa_koniec(void)
{
    zamknij(&sk.dla_strefy); /* the download zone ended: what it did not write, never comes */
    sklep_katalog_strefa_koniec();
}

void sklep_obraz_zly(int nr)
{
    if (nr >= 1 && nr <= K1_STREFY_MAKS) {
        do_usuniecia[nr] = 1; /* sklep_okresowe starts it when nothing else runs */
        sklep_apl[nr].blad = K1_SKLEP_BL_OBRAZ;
    }
}

/* A failed install: what was written goes. */
static void nieudane(const char *powod, int blad)
{
    k1_log(TAG, "sklep: %s — %s", k1_strefa(sk.nr)->tytul, powod);
    sklep_apl[sk.nr].blad = blad;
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
            nieudane("pobieranie przerwane albo plik krótszy niż obraz", K1_SKLEP_BL_POBIERANIE);
            return;
        }
        if (r == 0) { /* the whole image and the footer: the line makes it installed */
            zamknij(&sk.pobrane);
            wyslij(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ_SKROT, sk.linia, (uint32_t)sk.linia_dl);
            return;
        }
        if (sk.przyjete >= sk.o.bajty && (uint64_t)r > zostalo) {
            nieudane("plik dłuższy niż obraz", K1_SKLEP_BL_POBIERANIE);
            return;
        }
        sk.przyjete += (uint64_t)r;
        sklep_apl[sk.nr].procent = (int)(sk.przyjete >= sk.o.bajty ? 100 : sk.przyjete * 100 / sk.o.bajty);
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
        nieudane(b == K1_SKARB_PELNY ? "brak miejsca w skarbcu" : "skarbiec nie zapisał obrazu",
                 b == K1_SKARB_PELNY ? K1_SKLEP_BL_MIEJSCE : K1_SKLEP_BL_POBIERANIE);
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

/* SPIS: the next application from the Sklep after sk.nr — its line asked of skarbiec through its image channel. */
static void spis_nastepny(void)
{
    static double odczekaj;
    int nr;
    zamknij(&sklep_skarb);
    for (nr = sk.nr + 1; nr <= K1_STREFY_MAKS && k1_strefa(nr)->zrodlo != K1_OBRAZ_SKLEP; nr++)
        ;
    if (nr <= K1_STREFY_MAKS && k1_teraz() >= odczekaj)
        sklep_skarb = kanal_do_skarbca_obrazu(k1_strefa(nr)->profil);
    if (nr > K1_STREFY_MAKS || sklep_skarb < 0) {
        spis_zrobiony = nr > K1_STREFY_MAKS;
        if (!spis_zrobiony)
            odczekaj = k1_teraz() + 5.0; /* skarbiec not ready: again in a while, from the first one */
        else
            k1_log(TAG, "sklep: spis zainstalowanych aplikacji gotowy");
        sk.nr = 0, sk.praca = 0, sk.czeka = 0;
        sklep_okno_wszystko();
        return;
    }
    sk.nr = nr;
    sk.czeka = 0;
    wyslij(K1_KOM_SKARB_CZYTAJ, K1_OB_OBRAZ_SKROT, NULL, 0);
}

/* SPIS: skarbiec's answer for sk.nr — the line (a memfd of `dl` bytes) or none (fd -1). */
static void spis_linia(int fd, int32_t dl)
{
    char t[LINIA_MAKS];
    struct k1_obraz_strefy o;
    ssize_t r = fd >= 0 && dl > 0 && dl < LINIA_MAKS ? pread(fd, t, (size_t)dl, 0) : -1;
    struct sklep_apl *a = &sklep_apl[sk.nr];
    a->linia[0] = '\0';
    if (r == dl && k1_obraz_strefy_czytaj(t, (size_t)r, &o) == 0 && o.za == 0 && (size_t)r < sizeof a->linia) {
        memcpy(a->linia, t, (size_t)r);
        a->linia[r] = '\0';
    }
    k1_log(TAG, "sklep: %s — %s", k1_strefa(sk.nr)->tytul, a->linia[0] ? "zainstalowana" : "nie jest zainstalowana");
    spis_nastepny();
}

void sklep_spis(void)
{
    if (spis_zrobiony || zajete())
        return;
    sk.praca = SPIS, sk.nr = 0, sk.od = k1_teraz(), sk.z_testu = 0, sk.instalacja = 0;
    spis_nastepny();
}

void obsluz_sklep_skarb(void)
{
    for (int i = 0; i < 16 && sklep_skarb >= 0; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(sklep_skarb, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (w == K1_ODB_JEST && sk.praca == SPIS && sk.czeka == K1_OB_OBRAZ_SKROT && k.obiekt == sk.czeka &&
            (k.typ == K1_KOM_SKARB_DANE || k.typ == K1_KOM_SKARB_WYNIK)) {
            spis_linia(k.typ == K1_KOM_SKARB_DANE ? fd : -1, k.a); /* WYNIK (none, or an error): not installed */
            if (fd >= 0)
                close(fd);
            return;
        }
        if (fd >= 0)
            close(fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            sk.wynik = -1;
            koniec_pracy();
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && sk.czeka != 0 && k.obiekt == sk.czeka && sk.praca != SPIS)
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
        if (do_usuniecia[nr] && !zajete() && zacznij(nr, K1_STREFA_USUN, 0, 0) == 0)
            do_usuniecia[nr] = 0;
}
