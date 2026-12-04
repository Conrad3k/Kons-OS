/* K1 in-system test — the write window (0.14.8 step 2, ADR 0076): nadzorca's device-mapper device over the NVMe disk of
 * this test (TEST_OKNO: LBA 1..2047 and 8192..12287 of the disk, error elsewhere — the same code builds the window K1 is
 * written through beside another system, inst_okno.c). Inside the window a write lands and reads back; NEGATIVE: the
 * kernel refuses LBA 0 (the MBR), the disk's partition (2048..6143), a write across the window's edge and a read of
 * someone else's partition — EIO, never the disk. O_DIRECT: the answer of the disk, not of the page cache. */
#include "k1_test.h"

#define S 512

/* A write (or a read: n < 0) of |n| bytes at sector `lba`: 1 when the kernel answers EIO; *e = errno. */
static int eio(int fd, const uint8_t *b, int n, long lba, int *e)
{
    static uint8_t c[8192] __attribute__((aligned(4096)));
    ssize_t r;
    errno = 0;
    r = n > 0 ? pwrite(fd, b, (size_t)n, (off_t)lba * S) : pread(fd, c, (size_t)-n, (off_t)lba * S);
    *e = errno;
    return r < 0 && *e == EIO;
}

void t_okno(void)
{
    static uint8_t b[8192] __attribute__((aligned(4096))), c[4096] __attribute__((aligned(4096)));
    int fd = -1, i, e, ok;
    off_t dl;
    ok = zapytaj(k1_komunikat_nowy(K1_KOM_TEST_OKNO, 0, 0, 0, 0, 0, 0), &fd, 10) == 0 && fd >= 0;
    check(ok, "okno zapisu: nadzorca zbudował urządzenie device-mapper nad dyskiem NVMe", "fd %d", fd);
    if (fd < 0)
        return;
    dl = lseek(fd, 0, SEEK_END);
    check(dl == 16384 * S, "okno zapisu: urządzenie tak duże jak dysk (8 MiB)", "%lld B", (long long)dl);
    ok = fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_DIRECT) == 0;
    check(ok, "okno zapisu: zapis bez pamięci podręcznej (O_DIRECT)", "%s", ok ? "tak" : strerror(errno));
    for (i = 0; i < (int)sizeof b; i++)
        b[i] = (uint8_t)(i * 7 + 1);
    ok = pwrite(fd, b, 4096, 8192 * S) == 4096 && pread(fd, c, 4096, 8192 * S) == 4096 && memcmp(b, c, 4096) == 0;
    check(ok, "okno zapisu: zapis w oknie trafia na dysk i wraca", "%s", ok ? "tak" : strerror(errno));
    ok = pread(fd, c, S, S) == S;
    check(ok, "okno zapisu: miejsce tablicy (LBA 1) czytelne", "%s", ok ? "tak" : strerror(errno));
    ok = eio(fd, b, S, 0, &e);
    check(ok, "NEGATYWNY: zapis LBA 0 (MBR) poza oknem — jądro zwraca EIO", "errno %d", e);
    ok = eio(fd, b, 4096, 2048, &e);
    check(ok, "NEGATYWNY: zapis na cudzą partycję — EIO", "errno %d", e);
    errno = 0;
    ok = pwrite(fd, b, 2 * S, 12287 * S) != 2 * S;
    e = errno;
    check(ok, "NEGATYWNY: zapis przez krawędź okna — nie cały", "errno %d", e);
    ok = eio(fd, b, -4096, 2048, &e);
    check(ok, "NEGATYWNY: odczyt cudzej partycji — EIO", "errno %d", e);
    ok = eio(fd, b, 4096, 13000, &e);
    check(ok, "NEGATYWNY: zapis za oknem (koniec dysku poza nim) — EIO", "errno %d", e);
    close(fd);
}
