/* K1 — host test of the service protocol, split into files like the checking itself (src/wspolne/k1_kom_*.c; 0.9.0
 * step 9): test_komunikat.c (header, ekran, Zasoby, skarbiec, main), test_komunikat_pliki.c (nadzorca, the channel
 * helpers, Pliki, opening files, the USB stick, dekoder), test_komunikat_strefy.c (the sessions of the zones and their
 * disks, 0.10.0 step 5). What the parts share. */
#ifndef K1_TEST_KOMUNIKAT_H
#define K1_TEST_KOMUNIKAT_H

#include <errno.h>
#include <stdint.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_dokument.h"
#include "k1_kanal.h"
#include "k1_komunikat.h"
#include "k1_uslugi.h"
#include "k1_test_host.h"

int ok(struct k1_komunikat k, enum k1_kanal_kierunek kier);  /* checked, and the same comes out */
int zle(struct k1_komunikat k, enum k1_kanal_kierunek kier); /* refused, and nothing comes out */
#define K(t, o, a, b, c, d, e) k1_komunikat_nowy(t, o, a, b, c, d, e)

/* test_komunikat_pliki.c */
void do_nadzorcy(void);
void kanal(void);
void pliki(void);
void otwieranie(void);
void pendrive(void);
void dekoder(void);
void raport(void); /* 0.13.0 step 4 */
void mapa(void);   /* 0.14.8 step 1 */
/* test_komunikat_strefy.c (0.10.0 step 5) */
void strefy(void);
void pobrane(void); /* 0.11.0 step 2 (ADR 0052) */
void przeciaganie(void); /* 0.11.0 step 4 */
/* test_komunikat_ochrona.c (0.13.0 steps 2, 3, 5) */
void ochrona(void);
/* test_komunikat_muzyka.c (0.17.5) */
void muzyka(void);

#endif
