/* K1 — the graphics broker's fences (src/posrednik/plot.c, 0.16.5 — the GPU report K2, S3): the answers of one timeline
 * come in the order of the questions (the guest's kernel takes an answer for every earlier fence of that timeline too),
 * a question without a batch of its own waits behind the ones before it, a fence is moved (not copied), too many
 * questions at once make the broker wait for the oldest fence instead of ending it. The fences here are pipes: a byte
 * written = the batch done. plot.c runs as it is; what it calls of the rest of the broker is stubbed here. */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../../src/posrednik/posrednik.h"
#include "k1_log.h"
#include "k1_test_host.h"

/* --- what plot.c needs of the broker ----------------------------------------------------------------------------- */
static struct {
    uint32_t gosc, pierscien;
    uint64_t nr;
} odp[2048];
static unsigned n_odp;
static int winny_ctx = -1, zawieszone;
int zawieszona;

void wyslij(struct k1_komunikat k, int fd)
{
    (void)fd;
    if (k.typ == K1_KOM_POSR_PLOT_GOTOWY && n_odp < sizeof odp / sizeof odp[0]) {
        odp[n_odp].gosc = (uint32_t)k.c, odp[n_odp].pierscien = k.obiekt;
        odp[n_odp].nr = k1_kom_u64(k.a, k.b);
        n_odp++;
    }
}

static int winny(uint32_t g, uint32_t ctx)
{
    (void)g;
    return (int)ctx == winny_ctx;
}

static void zawieszony(uint32_t g, uint32_t ctx)
{
    (void)g, (void)ctx;
    zawieszone++;
}

static const struct rodzina testowa = { .nazwa = "test", .winny = winny, .zawieszony = zawieszony };
const struct rodzina *rodzina = &testowa;

void k1_log(const char *tag, const char *fmt, ...)
{
    (void)tag, (void)fmt;
}

_Noreturn void k1_koniec(const char *tag, const char *fmt, ...)
{
    (void)tag, (void)fmt;
    abort();
}

/* --- fences ------------------------------------------------------------------------------------------------------- */
struct plot {
    int czyt, pisz;
};

static struct plot nowy(void)
{
    int p[2];
    struct plot w = { -1, -1 };
    if (pipe2(p, O_CLOEXEC) == 0)
        w.czyt = p[0], w.pisz = p[1];
    return w;
}

static void zrobiony(struct plot *p)
{
    EXPECT(write(p->pisz, "x", 1) == 1);
}

static int otwarty(int fd)
{
    return fcntl(fd, F_GETFD) >= 0;
}

/* One turn of the broker's loop: poll the fences plot.c gives (without waiting), the done ones answered. Returns how
 * many fences it polled. */
static int obrot(void)
{
    struct pollfd p[K1_POSR_PLOTY_MAKS];
    int n = plot_deskryptory(p, (int)K1_POSR_PLOTY_MAKS);
    EXPECT(poll(p, (nfds_t)n, 0) >= 0);
    plot_gotowe(p, n);
    return n;
}

static int odpowiedz(unsigned i, uint32_t g, uint32_t pierscien, uint64_t nr)
{
    return i < n_odp && odp[i].gosc == g && odp[i].pierscien == pierscien && odp[i].nr == nr;
}

/* --- the tests ---------------------------------------------------------------------------------------------------- */
static void t_bez_partii(void)
{
    n_odp = 0;
    plot_czekaj(1, 3, 7); /* nothing on this timeline: answered at once (virglrenderer: the same) */
    EXPECT(n_odp == 1 && odpowiedz(0, 1, 3, 7));
    EXPECT(obrot() == 0);
}

static void t_kolejnosc(void)
{
    struct plot a = nowy(), b = nowy();
    n_odp = 0;
    plot_nowy(1, 1, a.czyt, 5);
    plot_czekaj(1, 1, 10);
    plot_czekaj(1, 1, 11); /* no new batch: waits behind 10, not answered at once */
    plot_nowy(1, 1, b.czyt, 5);
    plot_czekaj(1, 1, 12);
    EXPECT(n_odp == 0);
    zrobiony(&b); /* the later batch done first: 12 must not come before 10 */
    EXPECT(obrot() == 1); /* only the first fence of the timeline is polled */
    EXPECT(n_odp == 0);
    zrobiony(&a);
    obrot();
    EXPECT(n_odp == 2 && odpowiedz(0, 1, 1, 10) && odpowiedz(1, 1, 1, 11));
    obrot();
    EXPECT(n_odp == 3 && odpowiedz(2, 1, 1, 12));
    EXPECT(obrot() == 0);
    EXPECT(!otwarty(a.czyt) && !otwarty(b.czyt)); /* the moved fences closed once answered */
    close(a.pisz), close(b.pisz);
}

static void t_osobne_osie(void)
{
    struct plot a = nowy(), b = nowy();
    n_odp = 0;
    plot_nowy(1, 2, a.czyt, 1);
    plot_czekaj(1, 2, 20);
    plot_nowy(2, 2, b.czyt, 1); /* another guest context: its own timeline */
    plot_czekaj(2, 2, 30);
    zrobiony(&b);
    EXPECT(obrot() == 2);
    EXPECT(n_odp == 1 && odpowiedz(0, 2, 2, 30));
    zrobiony(&a);
    obrot();
    EXPECT(n_odp == 2 && odpowiedz(1, 1, 2, 20));
    close(a.pisz), close(b.pisz);
}

static void t_zastapiony(void)
{
    struct plot a = nowy(), b = nowy();
    n_odp = 0;
    plot_nowy(1, 4, a.czyt, 1);
    plot_nowy(1, 4, b.czyt, 1); /* an older batch nobody asked about: closed */
    EXPECT(!otwarty(a.czyt) && otwarty(b.czyt));
    plot_czekaj(1, 4, 40);
    EXPECT(otwarty(b.czyt)); /* moved into the queue, not copied and not closed */
    zrobiony(&b);
    obrot();
    EXPECT(n_odp == 1 && odpowiedz(0, 1, 4, 40) && !otwarty(b.czyt));
    plot_czekaj(1, 4, 41); /* its fence already answered and gone: nothing left on the timeline */
    EXPECT(n_odp == 2 && odpowiedz(1, 1, 4, 41));
    close(a.pisz), close(b.pisz);
}

static void t_koniec_goscia(void)
{
    struct plot a = nowy(), b = nowy();
    n_odp = 0;
    plot_nowy(3, 1, a.czyt, 1);
    plot_czekaj(3, 1, 50);
    plot_czekaj(3, 1, 51);
    plot_nowy(3, 6, b.czyt, 1); /* asked about by nobody yet */
    plot_gosc_koniec(3); /* nobody waits any more: all answered, the fences closed */
    EXPECT(n_odp == 2 && odpowiedz(0, 3, 1, 50) && odpowiedz(1, 3, 1, 51));
    EXPECT(!otwarty(a.czyt) && !otwarty(b.czyt));
    EXPECT(obrot() == 0);
    close(a.pisz), close(b.pisz);
}

static void t_zawieszenie(void)
{
    struct plot a = nowy();
    n_odp = 0, zawieszona = 0, zawieszone = 0, winny_ctx = 9;
    plot_nowy(1, 5, a.czyt, 9);
    plot_czekaj(1, 5, 60);
    zrobiony(&a);
    obrot();
    EXPECT(n_odp == 1 && zawieszona == 1 && zawieszone == 1); /* answered too: the guest must not wait */
    zawieszona = 0, winny_ctx = -1;
    close(a.pisz);
}

/* More questions than places: the broker waits for the oldest fence (here: already done), it does not end. */
static void t_pelno(void)
{
    static struct plot p[K1_POSR_PLOTY_MAKS + 1];
    n_odp = 0;
    for (uint32_t i = 0; i <= K1_POSR_PLOTY_MAKS; i++) {
        p[i] = nowy();
        EXPECT(p[i].czyt >= 0);
        if (i == 0)
            zrobiony(&p[0]);
        plot_nowy(4, 1, p[i].czyt, 1);
        plot_czekaj(4, 1, 1000 + i);
    }
    EXPECT(plot_pelno == 1);
    EXPECT(n_odp == 1 && odpowiedz(0, 4, 1, 1000));
    plot_gosc_koniec(4);
    EXPECT(n_odp == K1_POSR_PLOTY_MAKS + 1 && odpowiedz(K1_POSR_PLOTY_MAKS, 4, 1, 1000 + K1_POSR_PLOTY_MAKS));
    for (uint32_t i = 1; i < n_odp; i++)
        EXPECT(odp[i].nr == odp[i - 1].nr + 1);
    for (uint32_t i = 0; i <= K1_POSR_PLOTY_MAKS; i++)
        close(p[i].pisz);
}

static void t_zle(void)
{
    struct plot a = nowy();
    plot_nowy(0, 1, a.czyt, 1); /* guest context 0 (nadzorca's question): not a timeline — the fence closed */
    EXPECT(!otwarty(a.czyt));
    a.czyt = dup(a.pisz);
    plot_nowy(1, K1_POSR_PIERSCIENIE, a.czyt, 1);
    EXPECT(!otwarty(a.czyt));
    close(a.pisz);
}

int main(void)
{
    t_bez_partii();
    t_kolejnosc();
    t_osobne_osie();
    t_zastapiony();
    t_koniec_goscia();
    t_zawieszenie();
    t_pelno();
    t_zle();
    return K1_TEST_KONIEC("test_plot");
}
