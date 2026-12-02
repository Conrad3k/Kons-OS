/* K1 nadzorca — the jobs on the images of the applications from the Sklep in skarbiec (0.14.0 step 1b, ADR 0066 pkt 4;
 * step 2b — pkt 6: two places, a job as a list of steps). An application from the Sklep is a row of K1_STREFY with
 * zrodlo SKLEP: its layer is not in the A/B slot but in skarbiec, in pieces of the zone's owner (k1_ob_obrazu(m, i),
 * K1_OBRAZ_KAWALEK each; k1_komunikat.h), and only nadzorca writes them — through its own image channel to skarbiec
 * (SKARB_KLIENT e = K1_SKARB_KL_OBRAZ). The zone's VMM only reads them and checks every block against the tree
 * (src/strefa/warstwa_skarb.c). What the jobs are and when they run: sklep_obrazy.c (and sklep_spis.c after the start);
 * here how one runs — its steps (sklep_wew.h) one at a time, each object's answer from skarbiec before the next:
 *   K_POBIERZ: the download zone downloads download/k1-v<release>/k1-sklep-<obraz>.img (the image the catalog names,
 *     confirmed after the waiting — sklep_katalog.c) into a socket pair (strefy_siec.c gives its VMM our end:
 *     sklep_gniazdo), we cut the bytes into pieces and write them one by one — reading the socket again only when
 *     skarbiec said the last one is saved (the zone waits meanwhile); exactly the image's bytes and the zone's footer
 *     (k1_stopka.h, 16 B) — anything else is a wrong file. Then the place's line is written: that image is there.
 *     A failure deletes what was written (and the mark of an update).
 *   K_KAWALKI: the pieces of a place from the last one down — a stop leaves pieces 0..k, never a hole (sklep_spis.c).
 * nadzorca never reads the bytes as anything but bytes (no format, no parsing) — what they are, the VMM checks.
 * One job at a time, never while the download zone or the writing program works (updates, aktualizacja.c); a job takes
 * at most LIMIT_S. Part of nadzorca. */
#include "sklep_wew.h"

#include "k1_stopka.h"

#define LIMIT_S (40.0 * 60)

int sklep_czytaj = -1; /* the download's socket while we take bytes (main.c polls it), else -1 */
int sklep_skarb = -1;  /* the image channel to skarbiec while a job runs */
struct sklep_praca sk = { .pobrane = -1, .dla_strefy = -1 };

static uint8_t bufor[K1_OBRAZ_KAWALEK];

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

int sklep_zajety(void)
{
    return sk.nr != 0;
}

int sklep_praca(int nr)
{
    return sk.nr != nr ? 0 : sk.praca == P_INSTALUJ ? K1_STREFA_INSTALUJ : sk.praca == P_USUN ? K1_STREFA_USUN : 0;
}

int sklep_wolny(void)
{
    struct usluga *p = usluga_profilu(k1_strefa(K1_STREFA_POBIERANIE)->profil);
    return sk.nr == 0 && instalator()->pid <= 0 && (p == NULL || p->pid <= 0);
}

uint32_t sklep_kawalki(const char *linia)
{
    struct k1_obraz_strefy o;
    if (linia[0] == '\0' || k1_obraz_strefy_czytaj(linia, strlen(linia), &o) != 0)
        return 0;
    return (uint32_t)((o.bajty + K1_OBRAZ_KAWALEK - 1) / K1_OBRAZ_KAWALEK);
}

static void koniec_pracy(void)
{
    if (sk.z_testu && test_kanal >= 0)
        odpowiedz_testowi(sk.wynik, -1);
    if (sk.praca == P_SPIS)
        sklep_spis_koniec();
    else
        sklep_obrazy_koniec();
    zamknij(&sklep_skarb);
    zamknij(&sk.pobrane);
    zamknij(&sk.dla_strefy);
    sklep_czytaj = -1;
    sk.nr = 0;
    sk.praca = 0;
    sk.czeka = 0;
    sklep_okno_wszystko();
}

/* One request to skarbiec for object `obiekt`; its answer comes to obsluz_sklep_skarb. */
static void wyslij(int typ, uint32_t obiekt, const void *dane, uint32_t dl)
{
    struct k1_komunikat k = k1_komunikat_nowy(typ, obiekt, (int32_t)dl, 0, 0, 0, 0);
    int m = dane != NULL ? k1_memfd_z_danymi("k1-obraz", dane, dl) : -1;
    int r = (dane != NULL && m < 0) || k1_kanal_wyslij(sklep_skarb, &k, sizeof k, m) != 0;
    if (m >= 0)
        close(m);
    sk.czeka = obiekt;
    sklep_czytaj = -1; /* no more bytes until skarbiec answers */
    if (r) { /* skarbiec is gone: the job ends here (what was written stays — sklep_spis.c tidies it after a start) */
        sk.wynik = -1;
        koniec_pracy();
    }
}

/* The current step: its first request (or, past the last step, the end of the job). */
static void krok(void)
{
    const struct krok *k;
    for (;;) {
        if (sk.i >= sk.n) {
            koniec_pracy();
            return;
        }
        k = &sk.kroki[sk.i];
        if (k->rodzaj != K_KAWALKI || (k->ile > 0 && (!k->gdy_jest || sk.jest)))
            break;
        sk.i++; /* nothing to delete */
    }
    sk.kawalek = k->rodzaj == K_KAWALKI ? k->ile : 0;
    if (k->rodzaj == K_USUN) {
        wyslij(K1_KOM_SKARB_USUN, k->obiekt, NULL, 0);
    } else if (k->rodzaj == K_CZYTAJ) {
        wyslij(K1_KOM_SKARB_CZYTAJ, k->obiekt, NULL, 0);
    } else if (k->rodzaj == K_KAWALKI) {
        wyslij(K1_KOM_SKARB_USUN, k1_ob_obrazu(k->miejsce, --sk.kawalek), NULL, 0);
    } else if (k->rodzaj == K_ZNACZNIK) {
        uint8_t b = (uint8_t)k->miejsce;
        wyslij(K1_KOM_SKARB_ZAPISZ, K1_OB_OBRAZ_NOWY, &b, 1);
    } else { /* K_POBIERZ: the bytes, from now on */
        sk.czeka = 0;
        sklep_czytaj = sk.pobrane;
    }
}

static void dalej(void)
{
    sk.i++;
    krok();
}

/* The download zone for the image the catalog names for zone nr: 0, or -1. */
static int pobieranie(int nr, int z_testu)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    char cel[K1_STREFA_CEL_MAKS + 1];
    uint32_t w = 0;
    int para[2];
    memset(&sk.o, 0, sizeof sk.o);
    sk.linia_dl = sklep_katalog_linia(nr, sk.linia, sizeof sk.linia, &sk.o, &w);
    if (sk.linia_dl == 0 || sk.o.za != 0 || sk.o.bajty > (uint64_t)K1_OBRAZ_KAWALKI * K1_OBRAZ_KAWALEK) {
        k1_log(TAG, "sklep: %s — nie ma czego instalować (katalog bez potwierdzonego obrazu dla tego K1)", z->tytul);
        return -1;
    }
    snprintf(cel, sizeof cel, "download/k1-v%u.%u.%u/k1-sklep-%s.img", w >> 16, w >> 8 & 255, w & 255, z->obraz);
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, para) != 0)
        return -1;
    sk.pobrane = para[0], sk.dla_strefy = para[1];
    fcntl(sk.pobrane, F_SETFL, O_NONBLOCK);
    if (!strefa_pobierania(cel, z_testu || sklep_test == 1)) { /* the window in the test of the Sklep: its server too */
        zamknij(&sk.pobrane);
        zamknij(&sk.dla_strefy);
        return -1;
    }
    k1_log(TAG, "sklep: %s — pobieram obraz (%llu B)", z->tytul, (unsigned long long)sk.o.bajty);
    return 0;
}

int sklep_zacznij(int nr, int praca, const struct krok *k, int n, int z_testu, int z_danymi)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    struct usluga *u = z != NULL ? usluga_profilu(z->profil) : NULL;
    int pobiera = 0;
    if (z == NULL || z->zrodlo != K1_OBRAZ_SKLEP || u == NULL || n > KROKI_MAKS || !sklep_wolny())
        return -1;
    if (u->pid > 0 && praca != P_AKTUALIZUJ && praca != P_ZATWIERDZ) /* those two never touch the image it runs */
        return -1;
    memset(sk.kroki, 0, sizeof sk.kroki);
    memcpy(sk.kroki, k, (size_t)n * sizeof *k);
    for (int i = 0; i < n; i++)
        pobiera |= k[i].rodzaj == K_POBIERZ;
    sk.n = n, sk.i = 0;
    sk.przyjete = 0, sk.w_buforze = 0, sk.kawalek = 0, sk.jest = 0, sk.usuniete = 0;
    sk.linia_dl = 0;
    if (pobiera && pobieranie(nr, z_testu) != 0)
        return -1;
    sklep_skarb = kanal_do_skarbca_obrazu(z->profil);
    if (sklep_skarb < 0) {
        zamknij(&sk.pobrane);
        zamknij(&sk.dla_strefy);
        return -1;
    }
    sk.nr = nr, sk.praca = praca, sk.z_testu = z_testu, sk.wynik = 0, sk.z_danymi = praca == P_USUN && z_danymi;
    sk.od = k1_teraz();
    sklep_apl[nr].procent = 0;
    if (praca == P_INSTALUJ)
        sklep_apl[nr].blad = 0;
    if (praca == P_USUN)
        k1_log(TAG, "sklep: %s — usuwam obraz", z->tytul);
    krok();
    return 0;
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

/* A failed download: what was written goes — the pieces written (and the one being written), an update's mark. */
static void nieudane(const char *powod, int blad)
{
    const struct krok *k = &sk.kroki[sk.i];
    struct krok r[2] = { { K_KAWALKI, k->miejsce, 0, sk.kawalek + (sk.czeka != 0), 0 },
                         { K_USUN, 0, K1_OB_OBRAZ_NOWY, 0, 0 } };
    k1_log(TAG, "sklep: %s — %s", k1_strefa(sk.nr)->tytul, powod);
    if (sk.praca == P_INSTALUJ)
        sklep_apl[sk.nr].blad = blad; /* a download in the background is nobody's error: the next catalog tries again */
    sk.wynik = -1;
    zamknij(&sk.pobrane);
    sklep_czytaj = -1;
    sk.czeka = 0;
    memcpy(sk.kroki, r, sizeof r);
    sk.n = sk.praca == P_AKTUALIZUJ ? 2 : 1, sk.i = 0;
    krok();
}

void obsluz_sklep_pobrane(void)
{
    for (int i = 0; i < 64 && sklep_czytaj >= 0; i++) {
        const struct krok *k = &sk.kroki[sk.i];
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
        if (r == 0) { /* the whole image and the footer: the line makes it there */
            zamknij(&sk.pobrane);
            wyslij(K1_KOM_SKARB_ZAPISZ, k1_ob_obrazu(k->miejsce, K1_OBRAZ_KAWALKI), sk.linia, (uint32_t)sk.linia_dl);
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
            wyslij(K1_KOM_SKARB_ZAPISZ, k1_ob_obrazu(k->miejsce, sk.kawalek), bufor, sk.w_buforze);
            return;
        }
    }
}

/* skarbiec's WYNIK for the object we wait for. */
static void wynik(int32_t b)
{
    const struct krok *k = &sk.kroki[sk.i];
    int bez_bledu = b == 0 || b == K1_SKARB_BRAK;
    sk.czeka = 0;
    switch (k->rodzaj) {
    case K_USUN:
        if (!bez_bledu)
            sk.wynik = -1; /* on with the rest: what can go, goes */
        sk.usuniete += b == 0;
        dalej();
        return;
    case K_KAWALKI:
        if (!bez_bledu)
            sk.wynik = -1;
        sk.usuniete += b == 0;
        if (sk.kawalek == 0)
            dalej();
        else
            wyslij(K1_KOM_SKARB_USUN, k1_ob_obrazu(k->miejsce, --sk.kawalek), NULL, 0);
        return;
    case K_ZNACZNIK:
        if (b == 0) {
            dalej();
            return;
        }
        k1_log(TAG, "sklep: %s — skarbiec nie zapisał znacznika nowego obrazu (%d)", k1_strefa(sk.nr)->tytul, (int)b);
        sk.wynik = -1;
        koniec_pracy();
        return;
    case K_CZYTAJ: /* WYNIK instead of the data: none (or an error — the same here) */
        sk.jest = 0;
        dalej();
        return;
    default: /* K_POBIERZ: a piece, or the line, saved */
        if (b != 0) {
            sk.czeka = 1; /* the piece being written counts as written: nieudane deletes it too */
            nieudane(b == K1_SKARB_PELNY ? "brak miejsca w skarbcu" : "skarbiec nie zapisał obrazu",
                     b == K1_SKARB_PELNY ? K1_SKLEP_BL_MIEJSCE : K1_SKLEP_BL_POBIERANIE);
        } else if (sk.pobrane < 0) { /* the line: done */
            dalej();
        } else {
            sk.kawalek++;
            sk.w_buforze = 0;
            sklep_czytaj = sk.pobrane; /* the next bytes */
        }
    }
}

/* K_CZYTAJ: the object's bytes (a memfd of `dl`). SPIS keeps the lines and the mark; a piece only says it is there. */
static void czytane(int fd, int32_t dl)
{
    const struct krok *k = &sk.kroki[sk.i];
    int i = k->obiekt == K1_OB_OBRAZ_NOWY ? 2 : k->obiekt == k1_ob_obrazu(0, K1_OBRAZ_KAWALKI) ? 0
            : k->obiekt == k1_ob_obrazu(1, K1_OBRAZ_KAWALKI)                                ? 1
                                                                                             : -1;
    char t[LINIA_MAKS];
    struct k1_obraz_strefy o;
    ssize_t r = i >= 0 && dl > 0 && dl < LINIA_MAKS ? pread(fd, t, (size_t)dl, 0) : -1;
    sk.jest = 1;
    if (i >= 0)
        sk.czytane[i][0] = '\0';
    if (i == 2) /* the mark: its place, '0' / '1'; anything else 'x' — a mark of no place, deleted (k1_sklep_miejsca) */
        sk.czytane[2][0] = r == 1 && (t[0] == 0 || t[0] == 1) ? (char)('0' + t[0]) : 'x', sk.czytane[2][1] = '\0';
    else if (i >= 0 && r == dl && k1_obraz_strefy_czytaj(t, (size_t)r, &o) == 0 && o.za == 0)
        memcpy(sk.czytane[i], t, (size_t)r), sk.czytane[i][r] = '\0';
    dalej();
}

void obsluz_sklep_skarb(void)
{
    for (int i = 0; i < 16 && sklep_skarb >= 0; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(sklep_skarb, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        int moja = w == K1_ODB_JEST && sk.czeka != 0 && k.obiekt == sk.czeka;
        if (moja && k.typ == K1_KOM_SKARB_DANE && sk.kroki[sk.i].rodzaj == K_CZYTAJ) {
            sk.czeka = 0;
            czytane(fd, k.a);
            close(fd);
            continue;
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
        if (moja && k.typ == K1_KOM_SKARB_WYNIK)
            wynik(k.b);
    }
}

void sklep_okresowe(double t)
{
    if (sk.nr != 0 && t - sk.od > LIMIT_S) {
        k1_log(TAG, "sklep: %s — praca trwa ponad %.0f min, przerywam", k1_strefa(sk.nr)->tytul, LIMIT_S / 60);
        sk.wynik = -1;
        koniec_pracy();
    }
    if (sk.nr == 0)
        sklep_spis(); /* what is installed, once after the start; then what a stopped job left (sklep_spis.c) */
    if (sk.nr == 0)
        sklep_obrazy_okresowe(t);
}
