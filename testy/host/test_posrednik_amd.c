/* K1 — host test: the requests of the graphics broker for an amdgpu card (src/wspolne/k1_posr_amd.c; 0.14.8 step 5,
 * ADR 0079). A request as Mesa's radeonsi (amdgpu-virtio) writes it passes; every field outside what K1 lets through
 * (unlisted queries — sensors, VBIOS —, VM_ALWAYS_VALID and encrypted buffers, the guest's syncobjs, SECURE and video
 * engines, priorities above normal, pages not whole), every length that does not add up and every reply that would not
 * fit is refused — and nothing is read beyond the request (each is checked in a buffer of exactly its size: ASan). */
#include <stdlib.h>
#include <string.h>

#include "k1_posr_amd.h"
#include "k1_test_host.h"

#define MIEJSCE (4096u - 88u) /* the replies' area of a shared memory of 4 KiB (amdvgpu_shmem: 88 bytes) */

static uint8_t buf[4096];
static size_t dl;

static void naglowek(uint32_t cmd, uint32_t len)
{
    struct k1_posr_naglowek h = { cmd, len, 9, 0 };
    memset(buf, 0, sizeof buf);
    memcpy(buf, &h, sizeof h);
    dl = len;
}

static void pole16(size_t o, uint16_t v)
{
    memcpy(buf + o, &v, 2);
}

static void pole32(size_t o, uint32_t v)
{
    memcpy(buf + o, &v, 4);
}

static void pole64(size_t o, uint64_t v)
{
    memcpy(buf + o, &v, 8);
}

static int spr_n(size_t n, struct k1_posr_prosba_ok *ok)
{
    uint8_t *p = malloc(n ? n : 1);
    int r;
    memcpy(p, buf, n);
    r = k1_posr_amd_sprawdz(p, n, MIEJSCE, ok);
    free(p);
    return r;
}

static int spr(void)
{
    struct k1_posr_prosba_ok ok;
    return spr_n(dl, &ok);
}

static void zapytanie(uint32_t query, uint32_t rozmiar)
{
    naglowek(K1_POSR_AMD_QUERY_INFO, 48);
    pole64(16, 0x7ffd12345678ull); /* return_pointer: the guest's — never used, never refused */
    pole32(24, rozmiar);
    pole32(28, query);
}

static void t_naglowek(void)
{
    struct k1_posr_prosba_ok ok;
    zapytanie(K1_POSR_AMD_INFO_DEV_INFO, 448);
    pole32(32, 0xdeadbeef); /* the union: not read for DEV_INFO (Mesa leaves it unset) */
    EXPECT(spr_n(dl, &ok) == 0 && ok.cmd == K1_POSR_AMD_QUERY_INFO && ok.odp == 8 + 448 && ok.seqno == 9);
    EXPECT(spr_n(15, &ok) == K1_POSR_BLAD_FORMAT);
    EXPECT(spr_n(47, &ok) == K1_POSR_BLAD_FORMAT);
    pole32(4, 52), dl = 52;
    EXPECT(spr() == K1_POSR_BLAD_FORMAT); /* a fixed request of another length */
    pole32(4, 48), dl = 48;
    pole32(12, 2);
    EXPECT(spr() == K1_POSR_BLAD_FORMAT); /* the reply's place not aligned */
    pole32(12, MIEJSCE - 448);
    EXPECT(spr() == K1_POSR_BLAD_FORMAT); /* the reply would not fit */
    pole32(12, MIEJSCE - 456);
    EXPECT(spr() == 0);
    pole32(0, 0);
    EXPECT(spr() == K1_POSR_BLAD_PROSBA);
    for (uint32_t c = 8; c <= 11; c++) { /* RESERVE_VMID, SET_PSTATE, CS_QUERY_FENCE_STATUS, beyond */
        naglowek(c, 24);
        EXPECT(spr() == K1_POSR_BLAD_PROSBA);
    }
}

static void t_zapytania(void)
{
    static const uint32_t dobre[] = { 0x00, 0x02, 0x03, 0x05, 0x0e, 0x0f, 0x10, 0x11, 0x13, 0x14, 0x16, 0x17, 0x18, 0x19,
                                      0x1e, 0x1f, 0x21, 0x22, 0x23 };
    static const uint32_t zle[] = { 0x01 /* CRTC_FROM_ID */, 0x1a /* VCE clocks */, 0x1b /* VBIOS */,
                                    0x1c /* NUM_HANDLES */, 0x1d /* SENSOR */, 0x20 /* RAS */,
                                    0x24 /* UQ_FW_AREAS */, 0x25, 0xffffffff };
    for (size_t i = 0; i < sizeof dobre / sizeof dobre[0]; i++) {
        zapytanie(dobre[i], 8);
        if (dobre[i] == K1_POSR_AMD_INFO_READ_MMR_REG || dobre[i] == K1_POSR_AMD_INFO_FW_VERSION)
            continue;
        EXPECT(spr() == 0);
    }
    for (size_t i = 0; i < sizeof zle / sizeof zle[0]; i++) {
        zapytanie(zle[i], 8);
        EXPECT(spr() == K1_POSR_BLAD_PROSBA);
    }
    zapytanie(K1_POSR_AMD_INFO_TIMESTAMP, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    zapytanie(K1_POSR_AMD_INFO_TIMESTAMP, K1_POSR_QUERY_MAKS + 1);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    zapytanie(K1_POSR_AMD_INFO_HW_IP_INFO, 56);
    pole32(32, 9), pole32(36, 0); /* VPE, instance 0 */
    EXPECT(spr() == 0);
    pole32(32, 10);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    EXPECT(k1_posr_amd_argumenty(K1_POSR_AMD_INFO_FW_VERSION) && !k1_posr_amd_argumenty(K1_POSR_AMD_INFO_DEV_INFO));
    zapytanie(K1_POSR_AMD_INFO_FW_VERSION, 8);
    pole32(32, 0x04); /* GFX_ME */
    EXPECT(spr() == 0);
    pole32(32, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole32(32, 0x1d);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    zapytanie(K1_POSR_AMD_INFO_READ_MMR_REG, 4 * 3);
    pole32(32, 0x2634), pole32(36, 3), pole32(40, 0xffffffff); /* a register, 3 of them, broadcast */
    EXPECT(spr() == 0);
    pole32(24, 8);
    EXPECT(spr() == K1_POSR_BLAD_POLE); /* return_size ≠ count × 4 */
    zapytanie(K1_POSR_AMD_INFO_READ_MMR_REG, 4 * 129);
    pole32(36, 129);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    zapytanie(K1_POSR_AMD_INFO_READ_MMR_REG, 4);
    pole32(36, 1), pole32(44, 1); /* flags */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    zapytanie(K1_POSR_AMD_INFO_VIDEO_CAPS, 8);
    pole32(32, 2);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
}

static void gem(uint64_t rozmiar, uint32_t sterta, uint64_t flagi)
{
    naglowek(K1_POSR_AMD_GEM_NEW, 56);
    pole64(16, 5), pole64(24, rozmiar), pole64(32, 4096), pole32(40, sterta), pole64(48, flagi);
}

static void t_gem(void)
{
    struct k1_posr_prosba_ok ok;
    gem(1 << 20, 0x4, 1 << 0 | 1 << 3); /* VRAM, CPU_ACCESS_REQUIRED | VRAM_CLEARED */
    EXPECT(spr_n(dl, &ok) == 0 && ok.odp == 0);
    gem(1 << 20, 0x2 | 0x4, 1 << 2 | 1 << 16);
    EXPECT(spr() == 0);
    gem(1 << 20, 0x4, 1 << 6); /* VM_ALWAYS_VALID: such a buffer cannot be given to the VMM */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1 << 20, 0x4, 1 << 10); /* ENCRYPTED */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1 << 20, 0x4, 1 << 17);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1 << 20, 0x1, 0); /* CPU */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1 << 20, 0x40, 0); /* DOORBELL */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1 << 20, 0, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1, 0x20, 0); /* OA of transform feedback */
    EXPECT(spr() == 0);
    gem(K1_POSR_AMD_OA_MAKS + 1, 0x20, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(1, 0x20 | 0x4, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(0, 0x4, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(K1_POSR_BUFOR_MAKS + 1, 0x4, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(4096, 0x4, 0);
    pole64(32, 3000); /* alignment not a power of 2 */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole64(32, 0);
    EXPECT(spr() == 0);
    pole32(44, 1); /* __pad */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    gem(4096, 0x4, 0);
    pole64(16, 0);
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
    pole64(16, 1ull << 32);
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
}

static void va(uint32_t op, uint32_t res, uint64_t flagi2)
{
    naglowek(K1_POSR_AMD_BO_VA_OP, 64);
    pole64(16, 0x800000000ull), pole64(24, 1 << 20), pole64(32, 2 | 4 | 8), pole64(40, flagi2), pole64(48, 0);
    pole32(56, res), pole32(60, op);
}

static void t_va(void)
{
    struct k1_posr_prosba_ok ok;
    va(K1_POSR_AMD_VA_MAP, 3, 0);
    EXPECT(spr_n(dl, &ok) == 0 && ok.odp == 8);
    va(K1_POSR_AMD_VA_UNMAP, 3, 0);
    EXPECT(spr() == 0);
    va(K1_POSR_AMD_VA_MAP, 0, 0);
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
    va(K1_POSR_AMD_VA_MAP, 0, K1_POSR_AMD_VA_RZADKI); /* a sparse texture's PRT pages */
    pole64(32, K1_POSR_AMD_VA_PRT);
    EXPECT(spr() == 0);
    va(K1_POSR_AMD_VA_MAP, 3, K1_POSR_AMD_VA_RZADKI); /* sparse with a buffer */
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
    va(K1_POSR_AMD_VA_MAP, 3, 2);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    va(0, 3, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    va(5, 3, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    va(K1_POSR_AMD_VA_MAP, 3, 0);
    pole64(32, 1 << 10);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    va(K1_POSR_AMD_VA_MAP, 3, 0);
    pole64(16, 0x800000100ull);
    EXPECT(spr() == K1_POSR_BLAD_POLE); /* not a whole page */
    va(K1_POSR_AMD_VA_MAP, 3, 0);
    pole64(24, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
}

/* A submission as Mesa packs it: the descriptors, then the chunks one after another (BO list, IB, fence, deps). */
static size_t zgloszenie(int zaleznosci)
{
    size_t o = 32 + 8 * (3 + (size_t)zaleznosci), kaw = 0;
    naglowek(K1_POSR_AMD_CS_SUBMIT, 0);
    pole32(16, 1), pole32(20, 3 + (uint32_t)zaleznosci), pole32(28, 1);
    pole16(32, K1_POSR_AMD_CHUNK_BO), pole16(34, 4), pole32(36, 0);
    pole32(o, 3), pole32(o + 4, 0), pole32(o + 8, 4), pole32(o + 12, 1);
    kaw += 16;
    pole16(40, K1_POSR_AMD_CHUNK_IB), pole16(42, 8), pole32(44, (uint32_t)kaw);
    pole32(o + kaw + 4, 0), pole64(o + kaw + 8, 0x800001000ull), pole32(o + kaw + 16, 256);
    kaw += 32;
    pole16(48, K1_POSR_AMD_CHUNK_FENCE), pole16(50, 2), pole32(52, (uint32_t)kaw);
    pole32(o + kaw, 4), pole32(o + kaw + 4, 64);
    kaw += 8;
    if (zaleznosci) {
        pole16(56, K1_POSR_AMD_CHUNK_ZALEZNOSCI), pole16(58, 6), pole32(60, (uint32_t)kaw);
        pole32(o + kaw + 12, 1), pole64(o + kaw + 16, 77);
        kaw += 24;
    }
    dl = o + kaw;
    pole32(4, (uint32_t)dl);
    return o;
}

/* The dependencies of one submission are limited together, whatever the chunks (the broker's array has 64 places). */
static void t_zaleznosci(void)
{
    size_t o = 32 + 8 * 3, kaw = 0;
    naglowek(K1_POSR_AMD_CS_SUBMIT, 0);
    pole32(16, 1), pole32(20, 3), pole32(28, 1);
    pole16(32, K1_POSR_AMD_CHUNK_IB), pole16(34, 8), pole32(36, 0);
    pole32(o + 16, 256);
    kaw = 32;
    for (int i = 0; i < 2; i++) { /* two chunks of 40 dependencies each: 80 > 64 */
        pole16(40 + 8 * (size_t)i, K1_POSR_AMD_CHUNK_ZALEZNOSCI), pole16(42 + 8 * (size_t)i, 40 * 6);
        pole32(44 + 8 * (size_t)i, (uint32_t)kaw);
        kaw += 40 * 24;
    }
    dl = o + kaw;
    pole32(4, (uint32_t)dl);
    EXPECT(dl <= sizeof buf && spr() == K1_POSR_BLAD_LIMIT);
    pole16(42 + 8, 20 * 6); /* 40 + 20 = 60: fits (the request is longer than its chunks: allowed, as virglrenderer) */
    EXPECT(spr() == 0);
}

static void t_cs(void)
{
    struct k1_posr_prosba_ok ok;
    size_t o = zgloszenie(1);
    EXPECT(spr_n(dl, &ok) == 0 && ok.odp == 8);
    for (size_t n = 0; n < dl; n++)
        EXPECT(spr_n(n, &ok) != 0); /* every prefix refused without reading beyond it */
    o = zgloszenie(0);
    EXPECT(spr() == 0);
    pole32(28, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE); /* ring_idx 0: the host's processor */
    pole32(28, 65);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole32(24, 1);
    EXPECT(spr() == K1_POSR_BLAD_POLE); /* pad */
    o = zgloszenie(0);
    pole32(o + 16 + 20, 3); /* ip_type UVD: a video engine */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole32(o + 16 + 4, 1 << 5); /* SECURE */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole32(o + 16 + 16, 0); /* ib_bytes */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole16(42, 9); /* an IB of 36 bytes */
    EXPECT(spr() == K1_POSR_BLAD_FORMAT);
    o = zgloszenie(0);
    pole32(o, 0); /* a BO of res_id 0 */
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
    o = zgloszenie(0);
    pole32(o + 12, 33); /* bo_priority */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole32(o + 48 + 4, 60); /* the user fence not at 8 */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole16(48, 5); /* SYNCOBJ_OUT: the guest's syncobj */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole16(48, K1_POSR_AMD_CHUNK_BO), pole16(50, 2); /* a second BO list */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole16(34, 0); /* 0.16.5: an empty BO list (radeonsi: all buffers the context's own) — as virglrenderer */
    EXPECT(spr() == 0);
    pole16(48, K1_POSR_AMD_CHUNK_BO), pole16(50, 0); /* but still only one */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole16(34, 1); /* half a BO entry */
    EXPECT(spr() == K1_POSR_BLAD_FORMAT);
    o = zgloszenie(0);
    pole16(40, K1_POSR_AMD_CHUNK_FENCE), pole16(42, 2), pole32(o + 16, 4); /* no IB at all: two fences */
    pole16(48, K1_POSR_AMD_CHUNK_FENCE);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    o = zgloszenie(0);
    pole32(52, 0xfffffff0u); /* a chunk beyond the request */
    EXPECT(spr() == K1_POSR_BLAD_FORMAT);
    o = zgloszenie(0);
    pole32(20, 200); /* more descriptors than the request holds */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole32(20, K1_POSR_AMD_KAWALKI_MAKS);
    EXPECT(spr() == K1_POSR_BLAD_FORMAT);
    o = zgloszenie(1);
    pole32(o + 56, 10); /* a dependency on an engine that does not exist */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    t_zaleznosci();
    (void)o;
}

static void t_reszta(void)
{
    struct k1_posr_prosba_ok ok;
    naglowek(K1_POSR_AMD_SET_METADATA, 40 + 64);
    pole32(32, 3), pole32(36, 60); /* 60 bytes, rounded up to 8 */
    EXPECT(spr_n(dl, &ok) == 0 && ok.odp == 8);
    pole32(36, 64);
    EXPECT(spr() == 0);
    pole32(36, 68);
    EXPECT(spr() == K1_POSR_BLAD_FORMAT);
    pole32(36, 52);
    EXPECT(spr() == K1_POSR_BLAD_FORMAT); /* 12 bytes left over */
    pole32(36, 62);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    naglowek(K1_POSR_AMD_SET_METADATA, 40 + 264);
    pole32(32, 3), pole32(36, 260);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    naglowek(K1_POSR_AMD_SET_METADATA, 40);
    pole32(32, 0);
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
    naglowek(K1_POSR_AMD_BO_QUERY_INFO, 24);
    pole32(16, 3);
    EXPECT(spr_n(dl, &ok) == 0 && ok.odp == 320);
    pole32(20, 1);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole32(20, 0), pole32(16, K1_POSR_ZASOBY_MAKS);
    EXPECT(spr() == K1_POSR_BLAD_ZASOB);
    naglowek(K1_POSR_AMD_CREATE_CTX, 24);
    EXPECT(spr_n(dl, &ok) == 0 && ok.odp == 16); /* normal priority */
    pole32(16, (uint32_t)-1023);
    EXPECT(spr() == 0);
    pole32(16, (uint32_t)-1024);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole32(16, 512); /* HIGH: only with a capability */
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole32(16, 7), pole32(20, K1_POSR_AMD_CTX_KONIEC);
    EXPECT(spr() == 0);
    pole32(16, 0);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
    pole32(16, 7), pole32(20, 2);
    EXPECT(spr() == K1_POSR_BLAD_POLE);
}

static void t_adres32(void)
{
    /* Navi / Rembrandt: high_va 0xffff800000000000 .. 0xffffffffffffffff (the kernel's own: 47 bits, sign extended) */
    EXPECT(k1_posr_amd_adres32(0x800000000000ull, 0xffff800000000000ull, 0xffffffffffffffffull) == 0xffff8000u);
    /* no high range: the low 4 GiB */
    EXPECT(k1_posr_amd_adres32(0x400000000ull, 0, 0) == 0);
    EXPECT(k1_posr_amd_adres32(0x80000000ull, 0, 0) == 0);
    EXPECT(k1_posr_amd_adres32(0, 0, 0) == 0);
}

int main(void)
{
    t_naglowek();
    t_zapytania();
    t_gem();
    t_va();
    t_cs();
    t_reszta();
    t_adres32();
    return K1_TEST_KONIEC("test_posrednik_amd");
}
