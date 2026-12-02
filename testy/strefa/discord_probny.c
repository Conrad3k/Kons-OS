/* K1 — the program that plays Discord in scripts/test-discord.sh (0.14.0 step 3, ADR 0070): the test server packs it as
 * Discord/discord in its "Discord.tar.gz"; gosc/aplikacja.c in the zone unpacks it and runs it as Discord. It tells the
 * test what it found by its exit code (the VMM logs it): whether it got the arguments and the proxy the launcher gives
 * Discord, which version it is (WERSJA, from the build), and — version 2 — whether HTTP CONNECT through the zone's relay
 * (127.0.0.1:1081, przekaznik/http.c) reaches the test server through K1's lacznik. Static, built like gosc. */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifndef WERSJA
#error "WERSJA (1 or 2) from the build"
#endif

static int przez_przekaznik(void)
{
    static const char z[] = "CONNECT 10.0.2.2:8443 HTTP/1.1\r\nHost: 10.0.2.2:8443\r\n\r\n";
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(1081), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    char b[64] = { 0 };
    size_t n = 0;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0 || connect(fd, (struct sockaddr *)&a, sizeof a) != 0 || write(fd, z, sizeof z - 1) != (ssize_t)sizeof z - 1)
        return 0;
    while (n < 39) {
        ssize_t r = read(fd, b + n, sizeof b - 1 - n);
        if (r <= 0)
            break;
        n += (size_t)r;
    }
    close(fd);
    return strncmp(b, "HTTP/1.1 200 ", 13) == 0;
}

int main(int argc, char **argv)
{
    const char *p = getenv("HTTPS_PROXY");
    int wayland = 0;
    for (int i = 1; i < argc; i++)
        wayland |= strcmp(argv[i], "--ozone-platform=wayland") == 0;
    if (!wayland || p == NULL || strcmp(p, "http://127.0.0.1:1081") != 0)
        return 40; /* not started as Discord */
    if (WERSJA == 1)
        return 41;
    return przez_przekaznik() ? 42 : 43;
}
