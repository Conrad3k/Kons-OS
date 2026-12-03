/* K1 nadzorca — the installer (ADR 0018): disk list, starting the writing program, progress. Part of nadzorca (see main.c).
 * 0.10.5 step 2b (ADR 0046): also its jobs for updates through the network (inst_siec, for aktualizacja.c).
 * Two windows ask for it (0.10.5 step 1, plan T1): Instalator (UID 204) installs on a disk and turns on Secure Boot,
 * Ustawienia → Aktualizacje (UID 202, its own channel) updates K1 on a disk — each only its own job, one job at a time. */
#include "nadzorca.h"
#include "inst_prawa.h"
#include "k1_mapa.h"

int inst_kanal = -1;   /* our end of the Instalator window's channel (its fd 4) — M5f */
int akt_kanal = -1;    /* our end of Ustawienia's channel of updates (its fd 7) — 0.10.5 step 1 */
int inst_ster = -1;    /* our end of the writing program's channel (its fd 3) */
static int inst_tryb, inst_wynik_wyslany;

/* The windows: their channel, the sender's UID, the only job they may ask for. */
static const struct {
    int *kanal;
    uid_t uid;
    int tryb;
    const char *nazwa;
} okna[OKIEN] = {
    [OKNO_INSTALATOR] = { &inst_kanal, K1_UID_INSTALACJA, K1_INST_INSTALUJ, "Instalator" },
    [OKNO_USTAWIENIA] = { &akt_kanal, K1_UID_USTAWIENIA, K1_INST_AKTUALIZUJ, "Ustawienia" },
};
static struct k1_dyski listy[OKIEN]; /* the list each window saw (INST_START refers to it) */
static int sukces[OKIEN];            /* a finished job of this window: it may ask for a restart */
static int zadanie = -1;             /* the window whose job runs (progress and result go to it), or ZADANIE_* */

struct usluga *instalator(void)
{
    return usluga_profilu(K1_PROFIL_INSTALATOR);
}

void inst_nowy_kanal(void)
{
    sukces[OKNO_INSTALATOR] = 0; /* a new window: a restart needs a new finished job */
}

void akt_nowy_kanal(void)
{
    sukces[OKNO_USTAWIENIA] = 0;
    akt_nowe_okno(); /* 0.10.5 step 2b: the state of updates through the network again */
    tpm_nowe_ustawienia(); /* 0.13.0 step 2: OCHRONA */
}

static void wyslij(int okno, struct k1_komunikat k)
{
    if (okno >= 0 && *okna[okno].kanal >= 0 && k1_kanal_wyslij(*okna[okno].kanal, &k, sizeof k, -1) != 0)
        k1_log(TAG, "instalator: wysłanie do okna (%s) nieudane", okna[okno].nazwa);
}

/* The version a K1-EFI partition runs (k1_efi_dziala), 0 when none; *podpis = its manifest is signed. Format 2
 * (0.7.0): the other slot and the A/B flags in *ab (ab->c = 0 otherwise). */
static uint32_t wersja_partycji(const char *nazwa, int *podpis, struct k1_komunikat *ab)
{
    struct k1_efi p;
    const struct k1_manifest *m;
    int fd = nazwa[0] ? otworz_urzadzenie(nazwa, O_RDONLY) : -1;
    off_t rozm = fd < 0 ? -1 : lseek(fd, 0, SEEK_END);
    int ok = rozm > 0 && k1_efi_czytaj(fd, (uint64_t)rozm, &p) == 0;
    *podpis = 0;
    memset(ab, 0, sizeof *ab);
    if (fd >= 0)
        close(fd);
    if (!ok)
        return 0;
    m = k1_efi_dziala(&p);
    *podpis = m->wersja != 0 && (m->flagi & K1_MANIFEST_PODPISANY) != 0;
    if (p.format == 2 && m->wersja != 0)
        *ab = k1_komunikat_nowy(K1_KOM_INST_AB, 0, (int32_t)m->wersja, (int32_t)p.slot[1 - p.dziala].wersja, p.dziala + 1,
                                (k1_slot_nr(p.env.nowy) >= 0 ? K1_AB_FL_NOWY : 0) |
                                    (strcmp(nazwa, ab_nieudana) == 0 ? K1_AB_FL_NIEUDANA : 0),
                                *podpis);
    return m->wersja;
}

/* The list the window `okno` asked for (listy[okno]), with the map of its disks when there is one (0.14.8 step 1). */
static void wyslij_liste(int okno, const struct k1_mapa *mapa)
{
    static struct k1_komunikat km[1 + K1_MAPA_CZESCI];
    struct k1_dyski *l = &listy[okno];
    int i, j, n;
    for (i = 0; i < l->n; i++) {
        const struct k1_dysk *d = &l->d[i];
        long long mib = (long long)(d->bajty >> 20);
        struct k1_komunikat ab;
        int podpis, k1 = 0;
        ab.c = 0;
        if (d->efi[0] && d->dane[0]) { /* K1 on it: 1 without a manifest (0.5.9–0.6.1), else its version */
            uint32_t w = wersja_partycji(d->efi, &podpis, &ab);
            k1 = w ? (int)(K1_INST_WERSJA | w) : 1;
        }
        wyslij(okno, k1_komunikat_nowy(K1_KOM_INST_DYSK, (uint32_t)i + 1, (int32_t)(mib > 0x7fffffff ? 0x7fffffff : mib),
                                       d->rodzaj, k1, d->sektor, d->dane[0] && strcmp(d->dane, skarb_dane) == 0));
        if (ab.c != 0) { /* A/B: what runs, what is in the other slot (0.7.0) */
            ab.obiekt = (uint32_t)i + 1;
            wyslij(okno, ab);
        }
        n = inst_mapa_komunikaty(mapa, i, km, (int)(sizeof km / sizeof km[0]));
        for (j = 0; j < n; j++)
            wyslij(okno, km[j]);
    }
    if (okno == OKNO_INSTALATOR)
        wyslij(okno, sb_komunikat());
    {
        struct k1_komunikat ab;
        int podpis;
        uint32_t w = l->zrodlo[0] ? wersja_partycji(l->zrodlo, &podpis, &ab) : 0;
        wyslij(okno, k1_komunikat_nowy(K1_KOM_INST_LISTA, 0, l->n, l->zrodlo[0] ? 1 : (l->zrodel > 1 ? 2 : 0), (int32_t)w,
                                       w ? podpis : 0, 0));
    }
    k1_log(TAG, "instalator: dysków %d, system do skopiowania: %s (okno: %s%s)", l->n,
           l->zrodlo[0] ? l->zrodlo : "brak (nie z pendrive'a K1)", okna[okno].nazwa, mapa ? ", z mapą" : "");
}

/* INST_DYSKI: the disks now. The Instalator window gets the map of them too (0.14.8 step 1, ADR 0072): the list waits for
 * the writing program (inst_mapa.c); when it cannot run now, the list goes without the map. */
static void lista_dyskow(int okno)
{
    if (k1_dyski_skanuj(SYS, &listy[okno]) != 0)
        listy[okno].n = 0;
    if (okno == OKNO_INSTALATOR && inst_mapa_start(&listy[okno]) == 0)
        return;
    wyslij_liste(okno, NULL);
}

int otworz_urzadzenie(const char *nazwa, int flagi)
{
    char sciezka[96];
    snprintf(sciezka, sizeof sciezka, DEV "/%s", nazwa);
    return open(sciezka, flagi | O_CLOEXEC | O_NOFOLLOW);
}

static char inst_cel[32]; /* the disk of the last install: its boot entry once the writing program ends (0.14.8) */
static int wpis_czeka;

int inst_dysk_teraz(int okno, int nr, struct k1_dyski *teraz)
{
    const struct k1_dysk *d;
    int i;
    if (nr < 1 || nr > listy[okno].n || k1_dyski_skanuj(SYS, teraz) != 0)
        return K1_INST_BLAD_ARG;
    d = &listy[okno].d[nr - 1];
    for (i = 0; i < teraz->n; i++)
        if (strcmp(teraz->d[i].nazwa, d->nazwa) == 0 && teraz->d[i].bajty == d->bajty)
            return i;
    return K1_INST_BLAD_ARG;
}

/* Starts the writing program for disk `nr` (1-based, from the list window `okno` saw). The disk must
 * still be there with the same size; install opens the whole disk exclusively (fails while anything
 * on it is open — the data partition of the running system too), update only its K1-EFI. */
int inst_zapis(int okno, int nr, int tryb)
{
    struct k1_dyski teraz_l;
    const struct k1_dysk *d;
    char cel[32];
    int fds[3], i, r;
    if (instalator()->pid > 0)
        return K1_INST_BLAD_TRWA; /* the other window's job (or this one's) still runs */
    if ((i = inst_dysk_teraz(okno, nr, &teraz_l)) < 0)
        return i;
    d = &listy[okno].d[nr - 1];
    if (!teraz_l.zrodlo[0])
        return K1_INST_BLAD_ZRODLO;
    if (tryb == K1_INST_AKTUALIZUJ && !(teraz_l.d[i].efi[0] && teraz_l.d[i].dane[0]))
        return K1_INST_BLAD_ARG;
    if (tryb == K1_INST_INSTALUJ && teraz_l.d[i].dane[0] && skarb_dane[0] && strcmp(teraz_l.d[i].dane, skarb_dane) == 0)
        return od_nowa_start(okno, nr, K1_INST_INSTALUJ, 0, 0); /* 0.10.10 step 1: its data first closed (od_nowa.c) */
    snprintf(cel, sizeof cel, "%s", tryb == K1_INST_INSTALUJ ? d->nazwa : teraz_l.d[i].efi);
    snprintf(inst_cel, sizeof inst_cel, "%s", cel);
    fds[1] = otworz_urzadzenie(teraz_l.zrodlo, O_RDONLY);
    if (fds[1] < 0)
        return K1_INST_BLAD_ZRODLO;
    fds[2] = otworz_urzadzenie(cel, O_RDWR | O_EXCL);
    if (fds[2] < 0) {
        int e = errno;
        close(fds[1]);
        k1_log(TAG, "instalator: %s niedostępny: %s", cel, strerror(e));
        return e == EBUSY ? K1_INST_BLAD_ZAJETY : K1_INST_BLAD_ARG;
    }
    sukces[okno] = 0;
    r = inst_uruchom(fds + 1, 2, tryb, okno, d->sektor, 0);
    close(fds[1]);
    close(fds[2]);
    if (r != 0)
        return r;
    k1_log(TAG, "instalator: %s — %s (z %s, okno: %s), pid %d, uid %d",
           tryb == K1_INST_INSTALUJ ? "instalacja na dysku" : "aktualizacja", cel, teraz_l.zrodlo, okna[okno].nazwa,
           (int)instalator()->pid, (int)profile[K1_PROFIL_INSTALATOR].uid);
    return 0;
}

/* The writing program in mode `tryb` with `n` descriptors `fds` (its fd 4…; the caller closes them) for job `zad` (a
 * window, or ZADANIE_*): its channel (fd 3), its start, INST_ZADANIE (b = `sektor`, c = `c`). 0, K1_INST_BLAD_TRWA or
 * K1_INST_BLAD_ARG. */
int inst_uruchom(const int *fds, int n, int tryb, int zad, int sektor, int c)
{
    struct k1_komunikat k;
    int wszystkie[MAKS_URZADZEN], para[2], tak = 1, i;
    if (instalator()->pid > 0)
        return K1_INST_BLAD_TRWA;
    if (n < 0 || n + 1 > MAKS_URZADZEN || k1_kanal_utworz(para) != 0)
        return K1_INST_BLAD_ARG;
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) != 0) {
        close(para[0]);
        close(para[1]);
        return K1_INST_BLAD_ARG;
    }
    wszystkie[0] = para[0];
    for (i = 0; i < n; i++)
        wszystkie[1 + i] = fds[i];
    inst_tryb = tryb;
    inst_wynik_wyslany = 0;
    i = uruchom(instalator(), &profile[K1_PROFIL_INSTALATOR], wszystkie, n + 1) > 0;
    close(para[0]);
    if (!i) {
        close(para[1]);
        return K1_INST_BLAD_ARG;
    }
    if (inst_ster >= 0)
        close(inst_ster);
    inst_ster = para[1];
    zadanie = zad;
    k = k1_komunikat_nowy(K1_KOM_INST_ZADANIE, 0, tryb, sektor, c, 0, 0);
    k1_kanal_wyslij(inst_ster, &k, sizeof k, -1);
    return 0;
}

/* The K1-EFI of the disk K1 runs from (its K1-DANE is the vault's), or — K1 runs from a stick — the stick's (*pendrive;
 * read only: it has no waiting room). 0, or -1: neither. */
int inst_efi_k1(char *efi, size_t n, int *pendrive)
{
    struct k1_dyski l;
    int i;
    *pendrive = 0;
    if (k1_dyski_skanuj(SYS, &l) != 0)
        return -1;
    for (i = 0; i < l.n; i++)
        if (l.d[i].efi[0] && l.d[i].dane[0] && skarb_dane[0] && strcmp(l.d[i].dane, skarb_dane) == 0) {
            snprintf(efi, n, "%s", l.d[i].efi);
            return 0;
        }
    if (l.zrodlo[0] && l.zrodel == 1) {
        snprintf(efi, n, "%s", l.zrodlo);
        *pendrive = 1;
        return 0;
    }
    return -1;
}

/* Opens Ustawienia on Aktualizacje (0.10.5 step 1, S4: the Instalator's link; gui's window of a failed try): started if
 * needed, the section shown, its window brought up by gui. */
void otworz_aktualizacje(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_USTAWIENIA_MIEJSCE, 0, K1_UST_MIEJSCE_AKTUALIZACJE, 0, 0, 0, 0);
    uruchom_aplikacje(K1_APL_USTAWIENIA);
    wyslij(OKNO_USTAWIENIA, k);
    if (bateria_kanal >= 0) {
        k = k1_komunikat_nowy(K1_KOM_POKAZ_APL, 0, K1_APL_USTAWIENIA, 0, 0, 0, 0);
        k1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1);
    }
    k1_log(TAG, "otwieram Ustawienia → Aktualizacje");
}

static void obsluz_okno(int okno)
{
    int i, *kanal = okna[okno].kanal;
    for (i = 0; i < 8 && *kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(*kanal, okna[okno].uid, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(*kanal);
            *kanal = -1;
            return;
        }
        if (w != K1_ODB_JEST || !inst_dozwolone(okno, &k, sukces[okno], sb_czeka)) {
            k1_log(TAG, "odrzucono prośbę od okna (%s)", okna[okno].nazwa);
            continue;
        }
        if (k.typ == K1_KOM_INST_DYSKI) {
            lista_dyskow(okno);
        } else if (k.typ == K1_KOM_SB_KLUCZ) {
            sb_przygotuj_klucz();
            wyslij(okno, sb_komunikat());
        } else if (k.typ == K1_KOM_OTWORZ_AKTUALIZACJE) {
            otworz_aktualizacje();
        } else if (k.typ == K1_KOM_AKT_PROSBA) { /* 0.10.5 step 2b: aktualizacja.c */
            akt_prosba(k.a);
        } else if (k.typ == K1_KOM_INST_START && k.a == K1_INST_RAPORT) { /* 0.13.0 step 4: Ustawienia → Informacje */
            int r = raport_zapisz(okno);
            if (r != 0)
                inst_odmowa(okno, k.a, r);
        } else if (k.typ == K1_KOM_INST_START && (k.a == K1_INST_OBOK || k.a == K1_INST_USUN)) { /* 0.14.8 step 2 */
            int r = inst_okno(okno, (int)k.obiekt, k.a, k.b, k.c);
            if (r != 0)
                inst_odmowa(okno, k.a, r);
        } else if (k.typ == K1_KOM_INST_START) {
            int r = inst_zapis(okno, (int)k.obiekt, k.a);
            if (r != 0)
                inst_odmowa(okno, k.a, r);
        } else {
            wylacz(k.a);
        }
    }
}

/* A job refused: the window gets its result (it waits in "Instaluję"). */
void inst_odmowa(int okno, int tryb, int r)
{
    wyslij(okno, k1_komunikat_nowy(K1_KOM_INST_WYNIK, 0, r, tryb, 0, 0, 0));
    k1_log(TAG, "instalator: odmowa (%d, okno: %s)", r, okna[okno].nazwa);
}

/* Requests from the Instalator window (UID 204). */
void obsluz_instalacje(void)
{
    obsluz_okno(OKNO_INSTALATOR);
}

/* Requests from Ustawienia → Aktualizacje (UID 202). */
void obsluz_aktualizacje(void)
{
    obsluz_okno(OKNO_USTAWIENIA);
}

/* Progress and result from the writing program (UID 105), passed on to the window of the job. */
void obsluz_zapis(void)
{
    int i;
    for (i = 0; i < 16 && inst_ster >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(inst_ster, K1_UID_INSTALATOR, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(inst_ster);
            inst_ster = -1;
            return;
        }
        if (w != K1_ODB_JEST ||
            (k.typ != K1_KOM_INST_ETAP && k.typ != K1_KOM_INST_GOTOWE && (k.typ != K1_KOM_INST_SIEC || zadanie != ZADANIE_SIEC)) ||
            inst_wynik_wyslany) {
            k1_log(TAG, "odrzucono komunikat od instalatora");
            continue;
        }
        if (zadanie == ZADANIE_MAPA) { /* 0.14.8 step 1: the list with the map (inst_mapa.c) */
            if (k.typ == K1_KOM_INST_GOTOWE) {
                const struct k1_mapa *m = inst_mapa_wynik(k.a);
                inst_wynik_wyslany = 1;
                if (!raport_mapa()) /* step 1d: else the report's (raport.c) */
                    wyslij_liste(OKNO_INSTALATOR, m);
            }
        } else if (zadanie == ZADANIE_SKLEP) { /* 0.14.0 step 2a: sklep_katalog.c (its progress is nobody's) */
            if (k.typ == K1_KOM_INST_GOTOWE) {
                inst_wynik_wyslany = 1;
                sklep_katalog_wynik(k.a);
            }
        } else if (zadanie == ZADANIE_RAPORT) { /* 0.13.0 step 3: ratunek.c */
            if (k.typ == K1_KOM_INST_GOTOWE) {
                inst_wynik_wyslany = 1;
                ratunek_raport_wynik(k.a, k.b);
            }
        } else if (zadanie == ZADANIE_SIEC) { /* 0.10.5 step 2b: aktualizacja.c */
            inst_wynik_wyslany = k.typ == K1_KOM_INST_GOTOWE;
            akt_od_zapisu(&k);
        } else if (k.typ == K1_KOM_INST_ETAP) {
            wyslij(zadanie, k1_komunikat_nowy(K1_KOM_INST_POSTEP, 0, k.a, k.b, 0, 0, 0));
        } else {
            inst_wynik_wyslany = 1;
            if (zadanie >= 0) /* a report written is no job that may ask for a restart */
                sukces[zadanie] = k.a == 0 && inst_tryb != K1_INST_RAPORT;
            if (k.a == 0 && (inst_tryb == K1_INST_INSTALUJ || inst_tryb == K1_INST_OBOK || inst_tryb == K1_INST_USUN))
                wpis_czeka = 1; /* 0.14.8 step 1: the result after the boot entry (step 2: beside another system, away) */
            else
                wyslij(zadanie, k1_komunikat_nowy(K1_KOM_INST_WYNIK, 0, k.a, inst_tryb, k.b, 0, 0));
            k1_log(TAG, "instalator: %s", k.a != 0                   ? "błąd"
                                          : inst_tryb == K1_INST_RAPORT ? "raport zapisany"
                                          : k.b                         ? "zakończono pomyślnie (nowe miejsce A/B)"
                                                                        : "zakończono pomyślnie");
        }
    }
}

/* The writing program ended (uslugi.c po_koncu): without a result — the window learns it. */
void inst_koniec(void)
{
    if (inst_ster >= 0)
        close(inst_ster);
    inst_ster = -1;
    if (inst_tryb == K1_INST_OBOK || inst_tryb == K1_INST_USUN) { /* 0.14.8 step 2: the write window away first */
        int wpis = inst_okno_koniec(wpis_czeka);
        if (wpis_czeka)
            wyslij(zadanie, k1_komunikat_nowy(K1_KOM_INST_WYNIK, 0, 0, inst_tryb, 0, wpis, 0));
        wpis_czeka = 0;
    } else if (wpis_czeka) { /* 0.14.8 step 1: the disk is free now — the kernel reads its table, then the boot entry */
        wpis_czeka = 0;
        wyslij(zadanie, k1_komunikat_nowy(K1_KOM_INST_WYNIK, 0, 0, K1_INST_INSTALUJ, 0, efi_wpis_po_instalacji(inst_cel, 1), 0));
    }
    if (!inst_wynik_wyslany && zadanie == ZADANIE_SIEC) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_INST_GOTOWE, 0, K1_INST_BLAD_PRZERWANE, 0, 0, 0, 0);
        akt_od_zapisu(&k);
    } else if (!inst_wynik_wyslany && zadanie == ZADANIE_MAPA) {
        const struct k1_mapa *m = inst_mapa_wynik(K1_INST_BLAD_PRZERWANE);
        if (!raport_mapa())
            wyslij_liste(OKNO_INSTALATOR, m);
    } else if (!inst_wynik_wyslany && zadanie == ZADANIE_SKLEP) {
        sklep_katalog_wynik(K1_INST_BLAD_PRZERWANE);
    } else if (!inst_wynik_wyslany && zadanie == ZADANIE_RAPORT) {
        ratunek_raport_wynik(K1_INST_BLAD_PRZERWANE, 0);
    } else if (!inst_wynik_wyslany) {
        wyslij(zadanie, k1_komunikat_nowy(K1_KOM_INST_WYNIK, 0, K1_INST_BLAD_PRZERWANE, inst_tryb, 0, 0, 0));
    }
    inst_wynik_wyslany = 1;
    raport_po_mapie(); /* step 1d: the report waited for the map — the writing program may start again now */
}
