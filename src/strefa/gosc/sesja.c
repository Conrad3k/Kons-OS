/* K1 gosc — the session of a zone with a window (split from przegladarka.c in 0.14.0 step 3, readability rule 7: the
 * same for the browser and an application from the Sklep — Discord). gosc (PID 1 of the machine) prepares the session —
 * tmpfs for /tmp, /run, /dev/shm; the home of user 1000 on the session's disk (a session that remembers, 0.10.0 step 5)
 * or on tmpfs; the loopback; the sound card's nodes for the user; a machine id — and starts, in this order, the relay
 * (przekaznik: the only way out), the agent (files into Pliki, 0.11.0 step 2) and the compositor (the guest's display and
 * input). Then the program of the session (the browser, the application) runs as user 1000; sesja_petla() reaps every
 * child, passes the compositor's lines to the VMM and the VMM's "pelny 0" to the compositor, and closes: on "zamknij"
 * the windows are closed (the compositor, SIGUSR1) and the program quits by itself, saving its data; SIGTERM only when it
 * has not quit in the row's time, the end ZAMYKANIE_RESZTA_MS later.
 * 0.10.0 step 3 (S26): the VMM hears why the program ended by itself ("koniec pamiec|awaria|sam"), and when a page ended
 * for lack of memory ("pamiec strona"); the program goes last when memory runs out (pamiec.c). 0.10.1 step 1 (S13,
 * S15): every 5 s the counters, and who ended ("kto"). Paths here are the zone image's (Debian's tree), never K1's. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <net/if.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "gosc.h"

#define KOMPOZYTOR "/usr/lib/k1/kompozytor"
#define PRZEKAZNIK "/usr/lib/k1/przekaznik"
#define AGENT "/usr/lib/k1/agent"           /* 0.11.0 step 2 (ADR 0052): the files of the session into Pliki */
#define OTWORZ "/run/k1/otworz"             /* 0.11.0 step 3: the compositor's FIFO to open a file in the program */
#define SCHOWEK "/run/k1/schowek"           /* 0.11.0 step 5: the compositor's FIFO to the agent (the clipboard) */
#define WAYLAND "/run/k1/wayland-0"

int sesja_kompozytor_jest(void)
{
    return access(KOMPOZYTOR, X_OK) == 0;
}

void katalog_tmpfs(const char *gdzie, const char *opcje, uid_t wlasciciel)
{
    mkdir(gdzie, 0755);
    if (mount("tmpfs", gdzie, "tmpfs", MS_NOSUID | MS_NODEV, opcje) != 0)
        loguj("montowanie %s: %s", gdzie, strerror(errno));
    else if (wlasciciel != 0 && chown(gdzie, wlasciciel, wlasciciel) != 0)
        loguj("chown %s: %s", gdzie, strerror(errno));
}

/* 0.12.0 step 3: the sound card's nodes (/dev/snd: virtio-snd of the VMM — root's only in devtmpfs) for the program's
 * user, which plays through ALSA (T6 = A). */
static void dzwiek_dla_uzytkownika(void)
{
    DIR *d = opendir("/dev/snd");
    struct dirent *e;
    int n = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[300];
        if (e->d_name[0] == '.')
            continue;
        snprintf(p, sizeof p, "/dev/snd/%s", e->d_name);
        n += chown(p, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) == 0;
    }
    if (d != NULL)
        closedir(d);
    loguj("dźwięk: %d węzłów karty dla programu sesji", n);
}

/* 0.15.5 (audit of fast graphics, #1): the card's render nodes for the program's user. devtmpfs makes every node
 * root's with 0600 unless the subsystem's devnode() says otherwise (drivers/base/devtmpfs.c), and drm_devnode()
 * (drivers/gpu/drm/drm_sysfs.c) gives only the name — without udev the browser (user 1000) got EACCES on
 * /dev/dri/renderD128, and Firefox, Mesa and our VA driver quietly drew and decoded with the processor. Only the render
 * nodes: card0 (the display, DRM master) stays the compositor's. The number of nodes given. */
int sesja_karta_dla_uzytkownika(void)
{
    DIR *d = opendir("/dev/dri");
    struct dirent *e;
    int n = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[300];
        if (strncmp(e->d_name, "renderD", 7) != 0)
            continue;
        snprintf(p, sizeof p, "/dev/dri/%s", e->d_name);
        n += chown(p, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) == 0;
    }
    if (d != NULL)
        closedir(d);
    loguj("szybka grafika: %d węzłów render karty dla programu sesji", n);
    return n;
}

/* The loopback: the program reaches the relay on 127.0.0.1 (the zone has no other interface). */
void petla_zwrotna(void)
{
    struct ifreq r;
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    memset(&r, 0, sizeof r);
    strcpy(r.ifr_name, "lo");
    if (s < 0 || ioctl(s, SIOCGIFFLAGS, &r) != 0 || (r.ifr_flags |= IFF_UP, ioctl(s, SIOCSIFFLAGS, &r)) != 0)
        loguj("lo: %s", strerror(errno));
    if (s >= 0)
        close(s);
}

/* GLib (D-Bus) wants a machine id: /etc/machine-id in the image points here — a new one for every machine. */
static void id_maszyny(void)
{
    unsigned char b[16];
    char h[34];
    int i, fd;
    if (getrandom(b, sizeof b, 0) != (ssize_t)sizeof b)
        return;
    for (i = 0; i < 16; i++) {
        h[2 * i] = "0123456789abcdef"[b[i] >> 4];
        h[2 * i + 1] = "0123456789abcdef"[b[i] & 15];
    }
    h[32] = '\n';
    fd = open("/run/machine-id", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0444);
    if (fd < 0 || write(fd, h, 33) != 33)
        loguj("machine-id: %s", strerror(errno));
    if (fd >= 0)
        close(fd);
}

pid_t sesja_uruchom(const char *program, char *const argv[], char *const env[], uid_t uid, int fd3)
{
    pid_t p = fork();
    if (p == 0) {
        if (fd3 >= 0 && (fd3 == 3 ? fcntl(3, F_SETFD, 0) : dup2(fd3, 3) - 3) != 0) /* dup2 onto itself keeps CLOEXEC */
            _exit(126);
        if (uid != 0 && (setgroups(0, NULL) != 0 || setgid(uid) != 0 || setuid(uid) != 0))
            _exit(126);
        execve(program, argv, env);
        _exit(127);
    }
    if (p < 0)
        loguj("fork: %s", strerror(errno));
    return p;
}

int sesja_katalog(const char *sciezka)
{
    if ((mkdir(sciezka, 0700) != 0 && errno != EEXIST) || chown(sciezka, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) != 0) {
        loguj("katalog domowy: %s", strerror(errno));
        return -1;
    }
    return 0;
}

int sesja_z_linii(const char *opcja)
{
    char b[2048];
    ssize_t n;
    int fd = open("/proc/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return 0;
    n = read(fd, b, sizeof b - 1);
    close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    return strstr(b, opcja) != NULL;
}

void sesja_przygotuj(struct sesja *s, int ster, int wykonywalny)
{
    s->ster = ster;
    s->komp = -1;
    s->pasek = 0;
    s->okno[0] = s->okno[1] = -1;
    if (ster >= 0 && write(ster, "etap start\n", 11) != 11) /* 0.10.2 step 1: the start screen until "etap okno" */
        loguj("kanał sterujący: zapis nieudany");
    katalog_tmpfs("/tmp", "mode=1777", 0);
    katalog_tmpfs("/run", "mode=0755", 0);
    s->dysk = dysk_montuj("/home", wykonywalny) == 0; /* a session that remembers (dysk.c); else in memory */
    if (!s->dysk)
        katalog_tmpfs("/home", "mode=0755", 0);
    katalog_tmpfs("/dev/shm", "mode=1777", 0);
    /* XDG_RUNTIME_DIR of the program: root's, so only the compositor makes its socket there. */
    if (mkdir("/run/k1", 0755) != 0)
        loguj("/run/k1: %s", strerror(errno));
    id_maszyny();
    sesja_katalog(SESJA_DOM);
    sesja_katalog(SESJA_POBRANE);
    sesja_katalog(SESJA_Z_K1);
    petla_zwrotna();
    dzwiek_dla_uzytkownika();
    s->grafika = sesja_z_linii(" k1.grafika=1");
    if (s->grafika) /* without fast graphics the node stays root's: the program draws with the processor anyway */
        sesja_karta_dla_uzytkownika();
}

static void czekaj_na_gniazdo(void)
{
    int i;
    for (i = 0; i < 200 && access(WAYLAND, F_OK) != 0; i++) {
        struct timespec t = { 0, 50 * 1000 * 1000 };
        nanosleep(&t, NULL);
    }
}

void sesja_kompozytor(struct sesja *s)
{
    static char *const env_k1[] = { "PATH=/usr/bin", NULL };
    char pasek[32], *env_komp[] = { "PATH=/usr/bin", NULL, NULL, NULL };
    char *a_komp[] = { "kompozytor", NULL }, *a_prze[] = { "przekaznik", NULL, NULL };
    char *a_agent[] = { "agent", SESJA_POBRANE, SESJA_Z_K1, OTWORZ, SCHOWEK, NULL };
    int karta = rozmowy_karta(); /* 0.14.0 step 4: voice calls — the card k1udp for the relay */
    if (karta >= 0)
        a_prze[1] = "udp";
    sesja_uruchom(PRZEKAZNIK, a_prze, env_k1, SESJA_UZYTKOWNIK, karta);
    if (karta >= 0)
        close(karta);
    sesja_uruchom(AGENT, a_agent, env_k1, SESJA_UZYTKOWNIK, -1); /* 0.11.0 step 2: a finished download → K1 asks */
    if (pipe2(s->okno, O_CLOEXEC | O_NONBLOCK) != 0)
        s->okno[0] = s->okno[1] = -1;
    if (s->grafika)
        env_komp[1] = "K1_GRAFIKA=1";
    if (s->pasek > 0) { /* 0.15.0: an application's own top bar (aplikacja.h) */
        snprintf(pasek, sizeof pasek, "K1_UKRYJ_PASEK=%d", s->pasek);
        env_komp[s->grafika ? 2 : 1] = pasek;
    }
    s->komp = sesja_uruchom(KOMPOZYTOR, a_komp, env_komp, 0, s->okno[1]);
    if (s->okno[1] >= 0)
        close(s->okno[1]);
    s->okno[1] = -1;
    czekaj_na_gniazdo();
}

void sesja_koniec(struct sesja *s)
{
    kill(-1, SIGKILL);
    while (waitpid(-1, NULL, 0) > 0) /* nothing holds the disk any more */
        ;
    if (s->dysk)
        dysk_odmontuj("/home");
}
