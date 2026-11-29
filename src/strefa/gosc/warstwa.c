/* K1 gosc — the application's layer on the base image (0.14.0 step 1, ADR 0066 T2). The zone kernel starts with the
 * base image as its root (/dev/vda: the libraries every application shares and our programs, this one too); an
 * application's own files (the browser's: Firefox) come as a second read-only disk with the id "k1-strefa-warstwa"
 * (the VMM's blk.c). Here, before anything else runs: that disk on /warstwa (SquashFS), the two together as one
 * read-only tree (overlayfs: the layer over the base — no upper layer, nothing can be written) on /korzen, /proc, /sys
 * and /dev moved there, and that tree becomes the root (as switch_root). No such disk: the base alone (the download
 * zone, the test zone). The layer is checked by K1 block by block (dm-verity in nadzorca) before the guest reads it. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <unistd.h>

#include "gosc.h"

#define ID "k1-strefa-warstwa"

int dysk_o_id(const char *id, char *urz, size_t n)
{
    DIR *d = opendir("/sys/block");
    struct dirent *e;
    int jest = 0;
    while (d != NULL && !jest && (e = readdir(d)) != NULL) {
        char p[300], b[32] = { 0 };
        int fd;
        ssize_t r;
        if (strncmp(e->d_name, "vd", 2) != 0 || strlen(e->d_name) > 8)
            continue;
        snprintf(p, sizeof p, "/sys/block/%s/serial", e->d_name);
        fd = open(p, O_RDONLY | O_CLOEXEC);
        r = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
        if (fd >= 0)
            close(fd);
        if (r >= (ssize_t)strlen(id) && strncmp(b, id, strlen(id)) == 0 && (b[strlen(id)] == '\0' || b[strlen(id)] == '\n')) {
            snprintf(urz, n, "/dev/%s", e->d_name);
            jest = 1;
        }
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

int warstwa_naloz(void)
{
    static const char *const przenies[] = { "/proc", "/sys", "/dev" };
    char urz[32];
    if (!dysk_o_id(ID, urz, sizeof urz))
        return 0;
    if (mount(urz, "/warstwa", "squashfs", MS_RDONLY | MS_NOSUID | MS_NODEV, NULL) != 0) {
        loguj("warstwa: montowanie nieudane: %s", strerror(errno));
        return -1;
    }
    /* the leftmost lower layer is on top: the application's files over the base's */
    if (mount("overlay", "/korzen", "overlay", MS_RDONLY | MS_NOSUID | MS_NODEV, "lowerdir=/warstwa:/") != 0) {
        loguj("warstwa: złożenie z obrazem bazowym nieudane: %s", strerror(errno));
        return -1;
    }
    for (size_t i = 0; i < sizeof przenies / sizeof przenies[0]; i++) {
        char cel[32];
        snprintf(cel, sizeof cel, "/korzen%s", przenies[i]);
        if (mount(przenies[i], cel, NULL, MS_MOVE, NULL) != 0) {
            loguj("warstwa: przeniesienie %s nieudane: %s", przenies[i], strerror(errno));
            return -1;
        }
    }
    if (chdir("/korzen") != 0 || mount(".", "/", NULL, MS_MOVE, NULL) != 0 || chroot(".") != 0 || chdir("/") != 0) {
        loguj("warstwa: nowy korzeń nieudany: %s", strerror(errno));
        return -1;
    }
    loguj("warstwa aplikacji nałożona na obraz bazowy");
    return 0;
}
