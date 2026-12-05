/* K1 Instalator — the window of the installer (ADR 0018). It has no disks and no files: it asks
 * nadzorca for the list of disks (fd 4), shows it, takes the owner's confirmation (typing "USUŃ"
 * before a disk is wiped) and sends INST_START; nadzorca starts the writing program (instalator,
 * src/instalator/) and passes its progress back. After a finished install it may ask nadzorca to
 * power off or restart (nothing else). 0.7.0 (ADR 0022): it shows what runs on a disk and what is in the
 * other slot (A/B), and a Secure Boot screen: the state, and on request nadzorca prepares the K1 key
 * for MokManager (the owner confirms it there with a password on the next start). 0.10.5 step 1 (D3): it installs
 * only — for a disk with K1 a card sends the owner to Ustawienia → Aktualizacje (nadzorca opens it: OTWORZ_AKTUALIZACJE).
 * Sandbox: UID 204, like the other applications (memfd for the window, no paths).
 * Modules: instalacja.h. Documentation: docs/komponenty/instalator.md. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "k1_kanal.h"
#include "k1_klawiatura.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"
#include "instalacja.h"

static int kanal = -1;

/* ---- nadzorca ---- */

static void wyslij(struct k1_komunikat k)
{
    if (kanal >= 0 && k1_kanal_wyslij(kanal, &k, sizeof k, -1) != 0)
        k1_log(TAG, "wysłanie do nadzorcy nieudane");
}

/* The tests click the link by this line (0.10.5 step 1). */
static void loguj_karte(void)
{
    if (karta_y() >= 0)
        k1_log(TAG, "aktualizacja jest w Ustawieniach; link %d,%d", LEWO + 48 + k1_tekst_szer(K1_CZ_MALA_MOCNA, AKT_LINK) / 2,
               karta_y() + 70);
}

/* The map of disk `i` as the tests read it (0.14.8 step 1): its table and its segments as kind:MiB (B = BitLocker). */
static void loguj_mape(int i)
{
    const struct dysk *d = &dyski[i];
    char b[400];
    size_t p = 0;
    int j;
    b[0] = '\0';
    if (d->n_czesci != d->n_oczekiwane) { /* a segment lost on the way: no map rather than half of one */
        dyski[i].mapa = K1_MAPA_NIEZNANA;
        dyski[i].n_czesci = 0;
    }
    for (j = 0; j < d->n_czesci && p < sizeof b - 24; j++) {
        int w = snprintf(b + p, sizeof b - p, "%s%d:%d%s", j ? " " : "", (int)d->czesci[j].rodzaj, (int)d->czesci[j].mib,
                         (d->czesci[j].flagi & (int32_t)K1_CZ_FL_BITLOCKER) ? "B" : "");
        p += w > 0 ? (size_t)w : 0;
    }
    k1_log(TAG, "mapa dysku %d: stan %d, flagi %d, części %d [%s]; środek %d,%d", i + 1, (int)d->mapa, (int)d->mapa_flagi,
           (int)d->n_czesci, b, apl.szer / 2, dysk_y(i) + dysk_h(i) / 2);
}

/* The map of the disk just listed (0.14.8 step 1): INST_MAPA, then its segments one by one (INST_CZESC). */
static void mapa_komunikat(struct dysk *d, const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_INST_MAPA) {
        d->mapa = k->a;
        d->mapa_flagi = k->c;
        d->n_oczekiwane = k->b;
        d->n_czesci = 0;
    } else if (d->n_czesci < d->n_oczekiwane && d->n_czesci < (int)K1_MAPA_CZESCI) {
        d->czesci[d->n_czesci++] = (struct czesc){ k->a, k->b, k->c, k->d, k->e };
    }
}

/* One message from nadzorca (disks, progress, result, Secure Boot). */
static void komunikat(const struct k1_komunikat *k)
{
    int i;
    switch (k->typ) {
    case K1_KOM_INST_DYSK:
        if (stan == S_SZUKAM && (int)k->obiekt == n_dyskow + 1) {
            dyski[n_dyskow].mib = k->a;
            dyski[n_dyskow].rodzaj = k->b;
            dyski[n_dyskow].k1 = k->c;
            dyski[n_dyskow].sektor = k->d;
            dyski[n_dyskow].zajety = k->e;
            n_dyskow++;
        }
        break;
    case K1_KOM_INST_AB:
        if (stan == S_SZUKAM && (int)k->obiekt == n_dyskow && n_dyskow > 0) {
            dyski[n_dyskow - 1].ab_zapas = k->b;
            dyski[n_dyskow - 1].ab_slot = k->c;
            k1_log(TAG, "dysk %d: A/B — działa miejsce %c, zapasowa wersja %d", n_dyskow, k->c == 2 ? 'B' : 'A', (int)k->b);
        }
        break;
    case K1_KOM_INST_MAPA:
    case K1_KOM_INST_CZESC:
        if (stan == S_SZUKAM && (int)k->obiekt == n_dyskow && n_dyskow > 0)
            mapa_komunikat(&dyski[n_dyskow - 1], k);
        break;
    case K1_KOM_SB_STAN:
        sb = k->a;
        sbk = k->b;
        sb_prawdziwy = k->c;
        sb_wynik = k->d;
        /* the tests click by this line */
        k1_log(TAG, "secure boot: %s, klucz K1: %s%s; link %d,%d", sb == K1_SB_WL ? "włączony" : sb == K1_SB_WYL ? "wyłączony" : "nieznany",
               sbk == K1_SBK_JEST ? "wpisany" : sbk == K1_SBK_CZEKA ? "czeka na MokManagera" : "brak",
               sb_prawdziwy ? "" : " (wersja deweloperska)", LEWO + 20, przyciski_y() + 18);
        break;
    case K1_KOM_INST_LISTA:
        if (stan != S_SZUKAM || k->a != n_dyskow)
            break;
        zrodlo = k->b;
        stan = S_LISTA;
        wybrany = n_dyskow == 1 ? 0 : -1;
        /* the tests click by this line (the main button: its right end, whatever its label) */
        k1_log(TAG, "dyski: %d (system do skopiowania: %s%s); dysk 1 %d,%d co %d; przycisk %d,%d", n_dyskow,
               zrodlo == 1 ? "jest" : zrodlo == 2 ? "dwa pendrive'y K1" : "brak",
               zainstalowany() ? "; K1 działa z dysku" : "", apl.szer / 2, dysk_y(0) + dysk_h(0) / 2, dysk_h(0) + 8, apl.szer - LEWO - 24,
               przyciski_y() + PRZ_H / 2);
        for (i = 0; i < n_dyskow; i++) {
            k1_log(TAG, "dysk %d: %d MiB, rodzaj %d, Kons K1: %s%s (wersja %d)", i + 1, (int)dyski[i].mib,
                   (int)dyski[i].rodzaj, dyski[i].k1 ? "tak" : "nie", dyski[i].zajety ? " (dane otwarte)" : "",
                   (int)wersja_dysku(i));
            loguj_mape(i);
        }
        loguj_karte();
        break;
    case K1_KOM_INST_POSTEP:
        if (stan == S_POSTEP) {
            if (k->a / 25 != procent / 25 || k->a == 100)
                k1_log(TAG, "postęp: %d%% (etap %d)", (int)k->a, (int)k->b);
            procent = k->a;
            etap = k->b;
        }
        break;
    case K1_KOM_INST_WYNIK:
        if (stan != S_POSTEP)
            break;
        wynik = k->a;
        wpis = k->d;
        stan = k->a == 0 ? S_GOTOWE : S_BLAD;
        k1_log(TAG, "%s", k->a != 0 ? "błąd instalacji" : k->b == K1_INST_USUN ? "usunięto K1 z dysku" : "zainstalowano");
        if (k->a == 0 && k->b != K1_INST_USUN) /* 0.14.8 step 1 */
            k1_log(TAG, "wpis startowy „Kons K1”: %s", wpis == K1_WPIS_ZAPISANY ? "zapisany" : "brak — menu startowe");
        if (k->a != 0)
            k1_log(TAG, "kod %d", (int)k->a);
        break;
    default:
        break;
    }
}

static void odbierz(void)
{
    int j;
    for (j = 0; j < 32 && kanal >= 0; j++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(kanal, 0, K1_KIER_OD_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC)
            k1_koniec(TAG, "nadzorca zamknął kanał");
        if (w != K1_ODB_JEST) {
            k1_log(TAG, "odrzucono komunikat");
            continue;
        }
        komunikat(&k);
        k1_apl_odswiez(&apl);
    }
}

static void szukaj(void)
{
    stan = S_SZUKAM;
    n_dyskow = 0;
    wybrany = -1;
    wyslij(k1_komunikat_nowy(K1_KOM_INST_DYSKI, 0, 0, 0, 0, 0, 0));
}

/* ---- input ---- */

/* "Usuń wszystko i zainstaluj" (0.14.8 step 1, D2: the second button, never the default — Enter does not press it);
 * step 2: also K1 anew in its place and "Usuń K1" (typed USUŃ), and K1 beside another system (S_OBOK, no typing). */
static void instaluj(void)
{
    static const int tryby[] = { [CEL_CALY] = K1_INST_INSTALUJ, [CEL_OBOK] = K1_INST_OBOK,
                                 [CEL_W_MIEJSCU_K1] = K1_INST_OBOK, [CEL_USUN] = K1_INST_USUN,
                                 [CEL_W_PARTYCJI] = K1_INST_OBOK };
    int32_t od = 0, mib = 0;
    if (!(stan == S_POTWIERDZ && potwierdzone()) && !(stan == S_OBOK && cel == CEL_OBOK))
        return;
    if (cel == CEL_W_PARTYCJI && (partycja < 0 || partycja >= dyski[wybrany].n_czesci))
        return;
    if (cel == CEL_W_PARTYCJI) /* 0.16.0 (ADR 0081): the partition's first MiB — nadzorca finds it by that */
        od = dyski[wybrany].czesci[partycja].od;
    else if (cel != CEL_CALY)
        miejsce_dysku(wybrany, &od, &mib);
    k1_log(TAG, "potwierdzono: %s na dysku %d (od %d MiB%s)", cel == CEL_USUN ? "usuwanie K1" : "instalacja", wybrany + 1,
           (int)od, cel == CEL_OBOK && domyslnie ? ", K1 domyślnie" : "");
    procent = 0;
    etap = 0;
    stan = S_POSTEP;
    wyslij(k1_komunikat_nowy(K1_KOM_INST_START, (uint32_t)wybrany + 1, tryby[cel], cel == CEL_USUN ? 0 : od,
                             cel == CEL_OBOK ? domyslnie : 0, 0, 0));
}

/* The confirmation with the typed USUŃ (the whole disk, K1 anew in its place, K1 away, K1 in a partition). */
static void do_potwierdzenia(void)
{
    struct k1_przycisk b[2];
    pole_dl = 0;
    stan = S_POTWIERDZ;
    przyciski(b); /* the tests click by this line */
    k1_log(TAG, "potwierdzenie: dysk %d; usuń i zainstaluj %d,%d, anuluj %d,%d (cel %d)", wybrany + 1, b[1].x + b[1].w / 2,
           b[1].y + PRZ_H / 2, b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2, cel);
}

/* "Gdzie zainstalować K1?" (0.14.8 step 2): the places for the chosen disk; the first one that may be taken highlighted. */
static void do_gdzie(void)
{
    struct opcja p[OPCJE];
    struct k1_przycisk b[2];
    int32_t od = 0, mib = 0;
    int n = opcje(wybrany, p), r = miejsce_dysku(wybrany, &od, &mib);
    stan = S_GDZIE;
    for (opcja = 0; opcja < n && !p[opcja].dostepna; opcja++)
        ;
    przyciski(b); /* the tests click by this line */
    k1_log(TAG, "gdzie: dysk %d, miejsce %d (od %d MiB, %d MiB, BitLocker %d), opcji %d; opcja 1 %d,%d co %d; dalej %d,%d, wróć %d,%d",
           wybrany + 1, r, (int)od, (int)mib, bitlocker(wybrany), n, apl.szer / 2, opcja_y(0) + OPCJA_H / 2, OPCJA_H + 8,
           b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2, b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
}

/* "Dalej" on S_GDZIE: beside another system — its screen with the switch; the rest — the typed confirmation. */
static void dalej(void)
{
    struct opcja p[OPCJE];
    struct k1_przycisk b[2];
    int n = opcje(wybrany, p);
    if (opcja < 0 || opcja >= n || !p[opcja].dostepna)
        return;
    cel = p[opcja].cel;
    partycja = p[opcja].czesc;
    if (cel != CEL_OBOK) {
        do_potwierdzenia();
        return;
    }
    stan = S_OBOK;
    domyslnie = 0; /* the owner's D1: off unless turned on */
    przyciski(b);
    k1_log(TAG, "obok: dysk %d; przełącznik %d,%d; zainstaluj %d,%d, wróć %d,%d", wybrany + 1, LEWO + 18, przelacznik_y() + 14,
           b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2, b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
}

static void glowny(void)
{
    switch (stan) {
    case S_LISTA: {
        int32_t od, mib;
        if (wybrany < 0 || zrodlo != 1)
            return; /* a disk with K1 only "od nowa" — its update is in Ustawienia */
        cel = CEL_CALY;
        if (miejsce_dysku(wybrany, &od, &mib) != MIEJSCE_CALY) /* 0.14.8 step 2: another system on it */
            do_gdzie();
        else
            do_potwierdzenia();
        break;
    }
    case S_POTWIERDZ: /* Anuluj */
        k1_log(TAG, "anulowano: dysk %d", wybrany + 1);
        stan = S_LISTA;
        break;
    case S_GDZIE:
        dalej();
        break;
    case S_OBOK:
        instaluj();
        break;
    case S_GOTOWE:
        k1_log(TAG, "wyłączanie");
        wyslij(k1_komunikat_nowy(K1_KOM_WYLACZ, 0, 0, 0, 0, 0, 0));
        break;
    case S_BLAD:
        szukaj();
        break;
    case S_SB:
        if (sbk == K1_SBK_BRAK && sb_prawdziwy && sb != K1_SB_NIEZNANY) {
            k1_log(TAG, "secure boot: proszę o przygotowanie klucza K1");
            wyslij(k1_komunikat_nowy(K1_KOM_SB_KLUCZ, 0, 0, 0, 0, 0, 0));
        } else if (sbk == K1_SBK_CZEKA) {
            k1_log(TAG, "ponowne uruchamianie (klucz K1 dla MokManagera)");
            wyslij(k1_komunikat_nowy(K1_KOM_WYLACZ, 0, 1, 0, 0, 0, 0));
        }
        break;
    default:
        break;
    }
    k1_apl_odswiez(&apl);
}

static void drugi(void)
{
    if (stan == S_POTWIERDZ)
        instaluj();
    else if (stan == S_SB || stan == S_GDZIE)
        stan = S_LISTA;
    else if (stan == S_OBOK)
        do_gdzie();
    k1_apl_odswiez(&apl);
}

static int pod(int32_t x, int32_t y)
{
    struct k1_przycisk p[2];
    int32_t py = przyciski_y();
    int b;
    przyciski(p);
    if ((b = k1_przycisk_pod(p, 2, x, y)) >= 0)
        return 10 + b;
    if (stan == S_LISTA && sb >= 0 && x >= LEWO && x < LEWO + k1_tekst_szer(K1_CZ_TEKST, SB_LINK) && y >= py && y < py + PRZ_H)
        return 12;
    if (stan == S_GDZIE && x >= LEWO && x < apl.szer - LEWO) { /* 0.14.8 step 2 */
        struct opcja o[OPCJE];
        int n = opcje(wybrany, o);
        for (int j = 0; j < n; j++)
            if (y >= opcja_y(j) && y < opcja_y(j) + OPCJA_H)
                return 20 + j;
    }
    if (przelacznik_y() >= 0 && x >= LEWO && x < LEWO + 50 + k1_tekst_szer(K1_CZ_TEKST_MOCNA, PRZELACZNIK) &&
        y >= przelacznik_y() && y < przelacznik_y() + 28)
        return 14;
    if (karta_y() >= 0 && x >= LEWO + 48 && x < LEWO + 48 + k1_tekst_szer(K1_CZ_MALA_MOCNA, AKT_LINK) &&
        y >= karta_y() + 56 && y < karta_y() + 84)
        return 13;
    if (stan == S_LISTA && zrodlo == 1 && x >= LEWO && x < apl.szer - LEWO)
        for (int i = 0; i < n_dyskow; i++)
            if (y >= dysk_y(i) && y < dysk_y(i) + dysk_h(i))
                return i;
    return -1;
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk_nr)
{
    int p = rodzaj == K1_WSK_WYJSCIE ? -1 : pod(x, y);
    if (p != hover) {
        hover = p;
        k1_apl_odswiez(&apl);
    }
    if (rodzaj != K1_WSK_PUSZCZENIE || przycisk_nr != K1_PRZYCISK_LEWY)
        return;
    if (p == 10)
        glowny();
    else if (p == 11)
        drugi();
    else if (p == 13) {
        k1_log(TAG, "otwieram Ustawienia → Aktualizacje");
        wyslij(k1_komunikat_nowy(K1_KOM_OTWORZ_AKTUALIZACJE, 0, 0, 0, 0, 0, 0));
    } else if (p == 12) {
        struct k1_przycisk b[2];
        stan = S_SB;
        przyciski(b);
        k1_log(TAG, "secure boot: ekran; przycisk %d,%d, wróć %d,%d", b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2,
               b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
        k1_apl_odswiez(&apl);
    }
    else if (p == 14) {
        domyslnie = !domyslnie;
        k1_log(TAG, "przełącznik „%s”: %s", PRZELACZNIK, domyslnie ? "włączony" : "wyłączony");
        k1_apl_odswiez(&apl);
    } else if (p >= 20 && stan == S_GDZIE) {
        struct opcja o[OPCJE];
        if (p - 20 < opcje(wybrany, o) && o[p - 20].dostepna) {
            opcja = p - 20;
            k1_log(TAG, "gdzie: wybrano %d (cel %d)", opcja + 1, o[opcja].cel);
            k1_apl_odswiez(&apl);
        }
    }
    else if (p >= 0 && p < n_dyskow && stan == S_LISTA) {
        wybrany = p;
        k1_apl_odswiez(&apl);
        loguj_karte();
    }
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (wartosc == 0)
        return;
    if (kod == KEY_ESC && (stan == S_POTWIERDZ || stan == S_SB || stan == S_GDZIE || stan == S_OBOK)) {
        stan = S_LISTA;
    } else if (kod == KEY_ENTER) {
        if (stan != S_POTWIERDZ) /* 0.14.8 step 1: Enter never wipes a disk */
            glowny();
        return;
    } else if (stan == S_POTWIERDZ) {
        if (!k1_pole_klawisz(pole, &pole_dl, sizeof pole - 1, kod, mody))
            return;
    } else {
        return;
    }
    k1_apl_odswiez(&apl);
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = K1_APL_INSTALACJA;
    apl.szer = 640;
    apl.wys = 520; /* 0.14.8 step 1: the cards with the map are taller */
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    if (fcntl(FD_NADZORCA, F_GETFD) == 0 && fcntl(FD_NADZORCA, F_SETFL, O_NONBLOCK) == 0)
        kanal = FD_NADZORCA;
    else
        k1_log(TAG, "brak kanału do nadzorcy");
    apl.kanaly[0].fd = kanal; /* disks, progress, Secure Boot */
    apl.kanaly[0].dane = odbierz;
    szukaj();
    k1_apl_uruchom(&apl);
}
