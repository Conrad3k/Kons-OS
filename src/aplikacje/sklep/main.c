/* K1 Sklep — native application (0.14.0 step 2a, ADR 0066 pkt 5; the owner's D1: A — its own window, D2: B, D3: A):
 * the applications from the Sklep — each a row of K1_STREFY in K1's own code (its name, colour, icon, permissions,
 * memory: k1_uslugi.h), only its image comes from the network. The window shows what nadzorca says of each (fd 4,
 * KANAL_SKLEPU: STREFA_STAN obiekt K1_STREFA_STAN_SKLEP — not in the catalog, waiting, to install, needs a newer K1,
 * downloading, installed, removing; obiekt K1_STREFA_STAN_KATALOG — the catalog) and asks for two things on the user's
 * click (URUCHOM_STREFE c = INSTALUJ / USUN, d = 1: the data too; c = 0: open it). It never sees the catalog's bytes,
 * an image, an address or a path; installing, checking and removing are nadzorca's (sklep.c, sklep_katalog.c).
 * Sandbox: UID 209, the base of the applications. Documentation: docs/komponenty/aplikacje.md, docs/komponenty/sklep.md. */
#include <linux/input-event-codes.h>
#include <string.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "sklep.h"

struct k1_apl apl;
struct sklep_stan stany[K1_STREFY_MAKS + 1];
int32_t katalog, siec;
int wybrana, pytanie, z_danymi, najechany = -1;

static void do_nadzorcy(int nr, int c, int d)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, nr, 0, c, d, 0);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_log(TAG, "prośba do nadzorcy nie wysłana");
}

/* The chosen tile still there (an application gone from the catalog leaves its place): else the first one. */
static void wybor(void)
{
    int nr[K1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    for (int i = 0; i < n; i++)
        if (nr[i] == wybrana)
            return;
    wybrana = nr[0];
    pytanie = 0;
}

static void odbierz(void)
{
    int zmiana = 0;
    for (int i = 0; i < 64; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_OD_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC)
            k1_koniec(TAG, "nadzorca zamknął kanał");
        if (w != K1_ODB_JEST || k.typ != K1_KOM_STREFA_STAN || k.obiekt == 0)
            continue;
        if (k.obiekt == K1_STREFA_STAN_KATALOG) {
            katalog = k.a, siec = k.b;
        } else { /* K1_STREFA_STAN_SKLEP: a zone from the Sklep (checked) */
            struct sklep_stan *s = &stany[k.a];
            if (s->stan != k.b || !s->znany)
                k1_log(TAG, "aplikacja %d: stan %d", (int)k.a, (int)k.b);
            *s = (struct sklep_stan){ 1, k.b, k.c, k.d, k.e };
        }
        zmiana = 1;
    }
    if (zmiana) {
        wybor();
        k1_apl_odswiez(&apl);
    }
}

static void klik(int co)
{
    int nr[K1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    if (pytanie && co == W_P_DANE) {
        z_danymi = !z_danymi;
    } else if (pytanie && co == W_P_USUN) {
        k1_log(TAG, "usuń aplikację %d%s", wybrana, z_danymi ? " z jej danymi" : "");
        do_nadzorcy(wybrana, K1_STREFA_USUN, z_danymi);
        pytanie = 0;
    } else if (pytanie) {
        pytanie = co == W_P_ANULUJ || co < 0 ? 0 : pytanie; /* outside the window of the question: Anuluj */
    } else if (co >= W_KAFELEK && co < W_KAFELEK + n) {
        wybrana = nr[co - W_KAFELEK];
    } else if (co == W_ZAINSTALUJ) {
        k1_log(TAG, "zainstaluj aplikację %d", wybrana);
        do_nadzorcy(wybrana, K1_STREFA_INSTALUJ, 0);
    } else if (co == W_OTWORZ) {
        k1_log(TAG, "otwórz aplikację %d", wybrana);
        do_nadzorcy(wybrana, 0, 0);
    } else if (co == W_USUN) {
        pytanie = 1, z_danymi = 0; /* D3: A — the data stay unless the box is ticked */
    } else {
        return;
    }
    k1_apl_odswiez(&apl);
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int pod = rodzaj == K1_WSK_WYJSCIE ? -1 : widok_pod(x, y);
    if (rodzaj == K1_WSK_PUSZCZENIE && przycisk == K1_PRZYCISK_LEWY)
        klik(pod);
    if (pod != najechany) {
        najechany = pod;
        k1_apl_odswiez(&apl);
    }
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    (void)mody;
    if (wartosc != 0 && pytanie && kod == KEY_ESC) {
        pytanie = 0;
        k1_apl_odswiez(&apl);
    }
}

static void rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    widok_rysuj(o, m);
}

static void zamykanie(void)
{
    pytanie = 0;
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = K1_APL_SKLEP;
    apl.szer = 720;
    apl.wys = 520;
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.zamykanie = zamykanie;
    apl.kanaly[0].fd = FD_NADZORCA;
    apl.kanaly[0].dane = odbierz;
    wybrana = WKROTCE;
    k1_apl_uruchom(&apl);
}
