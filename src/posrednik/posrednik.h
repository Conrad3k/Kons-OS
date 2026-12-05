/* K1 posrednik — the graphics broker's parts (main.c: the channel, the window and the shared memory; prosby.c: the
 * stream of requests and the family i915 — its requests checked and done; amd.c + amd_cs.c: the family amdgpu (0.14.8
 * step 5, ADR 0079); plot.c: the fences — when the card finished a batch, hangs; karta.c: the card through its render
 * node and which family it is; testowy.c: a card that is not there, for the tests). 0.10.9 step 5, ADR 0049 pkt 7; the
 * formats: src/wspolne/k1_posrednik.h, k1_posr_amd.h; documentation: docs/komponenty/posrednik.md. */
#ifndef K1_POSREDNIK_USLUGA_H
#define K1_POSREDNIK_USLUGA_H

#include <poll.h>
#include <stdint.h>

#include "k1_komunikat.h"
#include "k1_posr_amd.h"
#include "k1_posrednik.h"

#define TAG "K1-POSREDNIK"
#define FD_KLIENT 3 /* the channel to the client (a zone's VMM, nadzorca's question, the test program) */
#define FD_KARTA 4  /* the render node of the card from nadzorca, or /dev/null (no card, the test engine) */
/* amdgpu (0.14.8 step 5): fd 4 + n — the same card's render node opened once more for guest context n (1..K1_POSR_GOSCIE):
 * its own address space of the card, as radeonsi allocates the addresses itself (one file per virgl context). */
#define FD_KARTA_GOSCIA(g) (FD_KARTA + (int)(g))

/* What does the work: the card (karta.c) or, in the test image on request of the test program, nothing (testowy.c).
 * ioctl(): the DRM ioctl `nr` of the render node with argument `arg` — 0 or the kernel's errno (> 0). Every argument it
 * gets was checked (k1_posrednik.c) and holds only pointers into the broker's own memory. */
struct silnik {
    const char *nazwa;
    int (*ioctl)(unsigned long nr, void *arg);
};
extern const struct silnik silnik_karty;   /* karta.c */
extern const struct silnik silnik_testowy; /* testowy.c */
extern const struct silnik *silnik;        /* main.c */
int karta_ioctl_fd(int fd, unsigned long nr, void *arg); /* karta.c: the same on another file of the card (amdgpu) */

/* The family of the card (one table: a new family = a row here, its requests' format in src/wspolne, its file here).
 *  - naglowek: the bytes of its shared memory before the replies (i915_shmem 16, amdvgpu_shmem 88);
 *  - sprawdz: the check of one request (pure, src/wspolne); wykonaj: one checked request — 0 or K1_POSR_BLAD_*;
 *  - gosc_koniec: what guest context g made on the card goes (its contexts; amdgpu: its handles in its file);
 *  - zwolnij: resource res (card handle `uchwyt` in fd 4) is about to go — what the family keeps of it besides;
 *  - winny: did context ctx of guest context g hang the card; zawieszony: tell guest context g its context is lost. */
struct rodzina {
    const char *nazwa;
    uint32_t naglowek;
    int (*sprawdz)(const uint8_t *p, size_t n, uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok);
    int (*wykonaj)(const struct k1_posr_prosba_ok *ok, const uint8_t *p);
    uint32_t (*odmowa)(uint32_t cmd); /* a refusal in posr_odp (the reply's fixed part): its length */
    void (*gosc_koniec)(uint32_t g);
    void (*zwolnij)(uint32_t res);
    int (*winny)(uint32_t g, uint32_t ctx);
    void (*zawieszony)(uint32_t g, uint32_t ctx);
};
extern const struct rodzina rodzina_i915; /* prosby.c */
extern const struct rodzina rodzina_amd;  /* amd.c */
extern const struct rodzina *rodzina;     /* main.c: by the card's driver */

/* karta.c: what the card can do — K1_POSR_KARTA_BRAK / NIE (*powod: K1_POSR_NIE_*) / UMIE (*pci, *rewizja, *wersja;
 * rodzina set). */
int posr_karta(int *powod, int *pci, int *rewizja, int *wersja);
/* amd.c: the checks of an amdgpu card (DEV_INFO) — as posr_karta; then amd_adres32: the upper 32 bits of its 32-bit
 * addresses for the capset (POSR_AMD), amd_pliki: every guest context's file is there (a zone's broker) — 1 / 0. */
int amd_karta(int *powod, int *pci, int *rewizja);
uint32_t amd_adres32(void);
int amd_pliki(void);

/* wysylka.c (0.16.5): what goes to the client — what its full socket does not take waits in order (never dropped). */
void wyslij(struct k1_komunikat k, int fd); /* fd: copied when it has to wait (the caller keeps its own) */
void wysylka_pchnij(int czekaj);            /* send what waits; czekaj: until all of it went */
int wysylka_czeka(void);                    /* something waits for room (main.c polls POLLOUT) */
extern unsigned long wysylka_czekala, wysylka_najwiecej; /* for the log at the end */
extern unsigned long plot_pelno;                         /* plot.c: waits for room among the fences */

/* main.c */
extern struct k1_posr_obiekty obiekty;
/* The shared memory of each guest context's bridge (step 6: one per process of the zone with the card open); [0] unused,
 * NULL: not yet. */
extern volatile uint8_t *wspolna[K1_POSR_GOSCIE + 1];
extern uint32_t wspolna_rozmiar[K1_POSR_GOSCIE + 1];
extern int zawieszona;            /* a context of ours hung the card: the broker ends (K1_POSR_KONIEC_ZAWIESZENIE) */

/* prosby.c: the stream of `dl` bytes in the window `okno` of guest context `gosc` — copied, then checked and done
 * request by request. Returns 0 or the K1_POSR_BLAD_* of the first request that failed; *zrobione: how many were done. */
int posr_prosby(const volatile uint8_t *okno, uint32_t dl, uint32_t gosc, int32_t *zrobione);
extern uint32_t posr_biezacy;     /* the guest context of the stream being done */
extern uint32_t posr_odrzucona;   /* the request (cmd) of the last stream's first refusal (prosby.c; for the log) */
extern uint8_t posr_odp[];        /* the reply being built (its length: ok->odp) */
void posr_odpowiedz(const struct k1_posr_prosba_ok *ok); /* posr_odp → the shared memory at the reply's place */
void posr_zapisz32(volatile uint8_t *gdzie, uint32_t v);
void posr_zapisz32_naraz(volatile uint8_t *gdzie, uint32_t v); /* aligned, one store: a word the guest reads now */
uint32_t posr_czytaj32(const volatile uint8_t *skad);
/* Guest context `gosc` ended: the family's part, then its unnamed buffers closed. */
void posr_gosc_koniec(uint32_t gosc);

/* amd_cs.c: CS_SUBMIT of guest context g (checked; its ctx_id one of g's contexts) — the kernel's errno or 0 (the
 * out-fence given to plot.c). amd.c: amd_uchwyt — resource res in g's file (0: none, the kernel refuses it). */
int32_t amd_zgloszenie(uint32_t g, const uint8_t *p);
uint32_t amd_uchwyt(uint32_t g, uint32_t res);
int amd_kontekst_goscia(uint32_t g, uint32_t id); /* its place in the table of the card's contexts, -1: not g's */
int amd_winny(uint32_t g, uint32_t ctx);
void amd_blad_asynchroniczny(uint32_t g); /* amdvgpu_shmem.async_error + 1: the guest treats its context as lost */

/* plot.c: the fences (each guest context has its own timelines). */
void plot_nowy(uint32_t gosc, uint32_t pierscien, int fd, uint32_t ctx); /* a batch's out-fence (fd: ours from now on) */
void plot_czekaj(uint32_t gosc, uint32_t pierscien, uint64_t nr);        /* POSR_PLOT: answered when done, in order */
void plot_gosc_koniec(uint32_t gosc);                                    /* its last fences go (waiting ones answered) */
int plot_deskryptory(struct pollfd *p, int maks);         /* the waiting fences for poll() */
void plot_gotowe(const struct pollfd *p, int n);          /* after poll(): the done ones answered */

#endif
