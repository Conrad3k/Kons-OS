/* K1 przekaznik — HTTP CONNECT (0.14.0 step 3, ADR 0070): Discord's updater (Rust's reqwest) speaks only HTTP proxies,
 * so the relay also listens on 127.0.0.1:1081 and turns "CONNECT host:port" into the same SOCKS5 request to K1 the
 * browser sends — K1's lacznik checks it as every other (no change on K1's side). Pure: the request read, the SOCKS5
 * bytes made, the SOCKS5 answer read. Tested on the host (test_przekaznik_http) and fuzzed (fuzz_przekaznik_http). */
#ifndef K1_PRZEKAZNIK_HTTP_H
#define K1_PRZEKAZNIK_HTTP_H

#include <stddef.h>
#include <stdint.h>

#define HTTP_NAGLOWEK_MAKS 4096 /* the request with its header lines */
#define HTTP_HOST_MAKS 255

/* The client's request in b[0..n): >0 — its length (the request is whole: "CONNECT host:port HTTP/1.x", header lines,
 * an empty line), host (NUL-terminated) and *port filled; 0 — not whole yet; -1 — not a CONNECT this relay serves. */
int http_connect(const char *b, size_t n, char *host, uint16_t *port);
/* SOCKS5 CONNECT with a domain name into w (at least 7 + HTTP_HOST_MAKS bytes): its length. */
size_t http_socks_prosba(const char *host, uint16_t port, uint8_t *w);
/* The SOCKS5 answer to CONNECT in b[0..n): >0 — its length (success), 0 — not whole yet, -1 — refused or bad. */
int http_socks_odpowiedz(const uint8_t *b, size_t n);

#endif
