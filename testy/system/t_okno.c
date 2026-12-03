/* K1 in-system test — the write window (0.14.8 step 2, ADR 0076): nadzorca's device-mapper device over the NVMe disk of
 * this test (TEST_OKNO: LBA 1..2047 and 8192..12287 of the disk, error elsewhere — the same code builds the window K1 is
 * written through beside another system, inst_okno.c). Inside the window a write lands and reads back; NEGATIVE: the
 * kernel refuses LBA 0 (the MBR), the disk's partition (2048..6143), a write across the window's edge and a read of
 * someone else's partition — EIO, never the disk. O_DIRECT: the answer of the disk, not of the page cache. */
#include "k1_test.h"

#define S 512

void t_okno(void)
{
    static uint8_t b[8192] __attribute__((aligned(4096))), c[4096] __attribute__((aligned(4096)));
    int fd = -1, i;
    off_t dl;
    check(zapytaj(k1_komunikat_nowy(K1_KOM_TEST_OKNO, 0, 0, 0, 0, 0, 0), &fd, 10) == 0 && fd >= 0,
          "okno zapisu: nadzorca zbudował urządzenie device-mapper nad dyskiem NVMe", "fd %d", fd);
    if (fd < 0)
        return;
    dl = lseek(fd, 0, SEEK_END);
    check(dl == 16384 * S, "okno zapisu: urządzenie tak duże jak dysk (8 MiB)", "%lld B", (long long)dl);
    check(fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_DIRECT) == 0, "okno zapisu: zapis bez pamięci podręcznej (O_DIRECT)",
          "%s", strerror(errno));
    for (i = 0; i < (int)sizeof b; i++)
        b[i] = (uint8_t)(i * 7 + 1);
    check(pwrite(fd, b, 4096, 8192 * S) == 4096 && pread(fd, c, 4096, 8192 * S) == 4096 && memcmp(b, c, 4096) == 0,
          "okno zapisu: zapis w oknie trafia na dysk i wraca", "%s", strerror(errno));
    check(pread(fd, c, S, S) == S, "okno zapisu: miejsce tablicy (LBA 1) czytelne", "%s", strerror(errno));
    errno = 0;
    check(pwrite(fd, b, S, 0) < 0 && errno == EIO, "NEGATYWNY: zapis LBA 0 (MBR) poza oknem — jądro zwraca EIO",
          "errno %d", errno);
    errno = 0;
    check(pwrite(fd, b, 4096, 2048 * S) < 0 && errno == EIO, "NEGATYWNY: zapis na cudzą partycję — EIO", "errno %d", errno);
    errno = 0;
    check(pwrite(fd, b, 2 * S, 12287 * S) != 2 * S, "NEGATYWNY: zapis przez krawędź okna — nie cały", "errno %d", errno);
    errno = 0;
    check(pread(fd, c, 4096, 2048 * S) < 0 && errno == EIO, "NEGATYWNY: odczyt cudzej partycji — EIO", "errno %d", errno);
    errno = 0;
    check(pwrite(fd, b, 4096, 13000 * S) < 0 && errno == EIO, "NEGATYWNY: zapis za oknem (koniec dysku poza nim) — EIO",
          "errno %d", errno);
    close(fd);
}
