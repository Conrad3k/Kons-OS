/* K1 gosc — the reader of an application's package (0.14.0 step 3, ADR 0070 T7): a .tar.gz downloaded from its maker's
 * site by the program that starts the application (aplikacja.c) — Discord's Linux package. Pure (no system calls): the
 * gzip stream through Wuffs (gzip.c — the decoder K1 already uses for pictures, ADR 0032), the tar read here, by strict
 * rules — only what such a package has: one top folder (the row's), folders and regular files, names without ".", ".."
 * or "/" at the start, no links, devices or set-uid bits, limits on everything. What breaks a rule rejects the whole
 * package (nothing of it is written). Tested on the host (test_rozpakuj) and fuzzed (fuzz_rozpakuj). */
#ifndef K1_ROZPAKUJ_H
#define K1_ROZPAKUJ_H

#include <stddef.h>
#include <stdint.h>

#define ROZP_GZ_MAKS (64u << 20)   /* the downloaded package, at most (Discord 1.0.x: 4.6 MB) */
#define ROZP_TAR_MAKS (256u << 20) /* unpacked, at most (Discord 1.0.x: 10 MB) */
#define ROZP_WPISY_MAKS 512        /* folders and files */
#define ROZP_NAZWA_MAKS 255        /* a name inside the package, its folder included */
#define ROZP_GLEBOKOSC_MAKS 8      /* parts of a name */

/* What went wrong (0: nothing) — the launcher logs the number. */
enum { ROZP_OK = 0, ROZP_GZIP = 1, ROZP_ZA_DUZA = 2, ROZP_NAGLOWEK = 3, ROZP_SUMA = 4, ROZP_TYP = 5, ROZP_NAZWA = 6,
       ROZP_OBCIETA = 7, ROZP_LIMIT = 8, ROZP_POWTORZONA = 9, ROZP_ODMOWA = 10 };

/* One entry, in the order of the package. `nazwa` is relative to the top folder ("" for the folder itself), never
 * starts with "/" and has no "." or ".." parts; `dane` points into the unpacked bytes. */
struct rozp_wpis {
    const char *nazwa;
    int katalog;         /* 1: a folder (dane NULL, dl 0) */
    int wykonywalny;     /* 1: a file with any x bit (written 0755; others 0644) */
    const uint8_t *dane;
    size_t dl;
};
typedef int (*rozp_fn)(void *u, const struct rozp_wpis *w); /* 0: go on; else: stop (ROZP_ODMOWA) */

/* gzip → bytes: *wynik (malloc, the caller frees), *dl. Exactly one gzip member, no bytes after it, at most `maks`
 * bytes. ROZP_OK, ROZP_GZIP or ROZP_ZA_DUZA. */
int rozpakuj_gzip(const uint8_t *gz, size_t n, size_t maks, uint8_t **wynik, size_t *dl);
/* The tar in `tar`: every entry must be under folder `katalog` (one name part, e.g. "Discord"). Calls `f` only after the
 * whole package passed the rules (two passes): either every entry or none. ROZP_* */
int rozpakuj_tar(const uint8_t *tar, size_t n, const char *katalog, rozp_fn f, void *u);
/* 1: `nazwa` (the part after the folder) is a name the rules allow — also for the launcher's own checks. */
int rozpakuj_nazwa_dobra(const char *nazwa);

#endif
