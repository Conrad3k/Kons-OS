/* K1 — the checks of the requests of the graphics broker for an amdgpu card (0.14.8 step 5, ADR 0079; the rules and the
 * layouts: k1_posr_amd.h). Pure: no card — test_posrednik_amd and fuzz_posrednik_amd run it on the host (ASan/UBSan).
 * Every field is read with memcpy out of the broker's copy of the stream (no alignment assumed: Mesa packs the chunks
 * of a submission one after another). */
#include "k1_posr_amd.h"

#include <string.h>

_Static_assert(sizeof(struct k1_posr_amd_wspolna) == 88, "amdvgpu_shmem");
_Static_assert(sizeof(struct k1_posr_amd_info) == 32, "drm_amdgpu_info");
_Static_assert(sizeof(struct k1_posr_amd_query_info) == 48, "amdgpu_ccmd_query_info_req");
_Static_assert(sizeof(struct k1_posr_amd_gem_new) == 56 && offsetof(struct k1_posr_amd_gem_new, preferred_heap) == 40,
               "amdgpu_ccmd_gem_new_req");
_Static_assert(sizeof(struct k1_posr_amd_va_op) == 64 && offsetof(struct k1_posr_amd_va_op, res_id) == 56,
               "amdgpu_ccmd_bo_va_op_req");
_Static_assert(sizeof(struct k1_posr_amd_cs_submit) == 32 && sizeof(struct k1_posr_amd_opis) == 8, "cs_submit_req");
_Static_assert(sizeof(struct k1_posr_amd_set_metadata) == 40, "amdgpu_ccmd_set_metadata_req");
_Static_assert(sizeof(struct k1_posr_amd_bo_query_info) == 24 && sizeof(struct k1_posr_amd_create_ctx) == 24,
               "bo_query_info_req, create_ctx_req");
_Static_assert(sizeof(struct k1_posr_amd_ib) == 32 && sizeof(struct k1_posr_amd_zaleznosc) == 24 &&
                   sizeof(struct k1_posr_amd_plot) == 8 && sizeof(struct k1_posr_amd_bo) == 8,
               "chunks: ib, dep, fence, bo_list_entry");

#define X_SPR(n, nr, stala, zmienna, odp) \
    _Static_assert(nr >= 1 && nr <= K1_POSR_AMD_PROSBY_MAKS, #n ": numer poza 1..MAKS");
K1_POSR_AMD_PROSBY(X_SPR)
#undef X_SPR
static const struct {
    uint32_t stala, zmienna, odp;
} wiersze[K1_POSR_AMD_PROSBY_MAKS + 1] = {
#define X_W(n, nr, stala_, zmienna_, odp_) [nr] = { stala_, zmienna_, odp_ },
    K1_POSR_AMD_PROSBY(X_W)
#undef X_W
};
_Static_assert(sizeof(struct k1_posr_amd_query_info) == 48 && sizeof(struct k1_posr_amd_gem_new) == 56 &&
                   sizeof(struct k1_posr_amd_va_op) == 64 && sizeof(struct k1_posr_amd_set_metadata) == 40,
               "K1_POSR_AMD_PROSBY: części stałe próśb");

static uint32_t u32(const uint8_t *p, size_t o)
{
    uint32_t v;
    memcpy(&v, p + o, sizeof v);
    return v;
}

static int res_dobry(uint32_t r)
{
    return r >= 1 && r < K1_POSR_ZASOBY_MAKS;
}

static int potega2(uint64_t v)
{
    return v != 0 && (v & (v - 1)) == 0;
}

#define OK(w) ((w) ? 0 : K1_POSR_BLAD_POLE)

static int zapytanie_znane(uint32_t q)
{
    switch (q) {
#define X_Z(n, nr) case nr:
        K1_POSR_AMD_ZAPYTANIA(X_Z)
#undef X_Z
        return 1;
    default:
        return 0;
    }
}

int k1_posr_amd_argumenty(uint32_t q)
{
    return q == K1_POSR_AMD_INFO_HW_IP_INFO || q == K1_POSR_AMD_INFO_HW_IP_COUNT || q == K1_POSR_AMD_INFO_FW_VERSION ||
           q == K1_POSR_AMD_INFO_READ_MMR_REG || q == K1_POSR_AMD_INFO_VIDEO_CAPS;
}

/* QUERY_INFO: one query of the list, its arguments (the union) only where the query reads them — elsewhere the union is
 * not looked at (Mesa leaves it unset for DEV_INFO) and the broker passes zeros. */
static int sprawdz_query(const uint8_t *p, struct k1_posr_prosba_ok *ok)
{
    struct k1_posr_amd_query_info q;
    const uint32_t *a = q.info.arg;
    int w;
    memcpy(&q, p, sizeof q);
    if (!zapytanie_znane(q.info.query))
        return K1_POSR_BLAD_PROSBA;
    if (q.info.return_size < 1 || q.info.return_size > K1_POSR_QUERY_MAKS)
        return K1_POSR_BLAD_POLE;
    switch (q.info.query) {
    case K1_POSR_AMD_INFO_HW_IP_INFO:
    case K1_POSR_AMD_INFO_HW_IP_COUNT:
        w = a[0] <= K1_POSR_AMD_HW_IP_MAKS && a[1] <= K1_POSR_AMD_INSTANCJA_MAKS;
        break;
    case K1_POSR_AMD_INFO_FW_VERSION:
        w = a[0] >= 1 && a[0] <= K1_POSR_AMD_FW_MAKS && a[1] <= K1_POSR_AMD_INSTANCJA_MAKS &&
            a[2] <= K1_POSR_AMD_INSTANCJA_MAKS;
        break;
    case K1_POSR_AMD_INFO_READ_MMR_REG: /* the registers: the kernel's own allow list (amdgpu_kms.c, *_read_register) */
        w = a[1] >= 1 && a[1] <= K1_POSR_AMD_MMR_MAKS && a[3] == 0 && q.info.return_size == a[1] * 4u;
        break;
    case K1_POSR_AMD_INFO_VIDEO_CAPS:
        w = a[0] <= K1_POSR_AMD_SKRZYNIA_MAKS;
        break;
    default:
        w = 1;
        break;
    }
    ok->odp += q.info.return_size;
    return OK(w);
}

/* GEM_NEW: a buffer in VRAM and / or GTT (or a few units of OA), the listed flags, a sensible alignment. */
static int sprawdz_gem(const uint8_t *p)
{
    struct k1_posr_amd_gem_new g;
    memcpy(&g, p, sizeof g);
    if (g.blob_id < 1 || g.blob_id > UINT32_MAX)
        return K1_POSR_BLAD_ZASOB;
    if (g.pad != 0 || (g.flags & ~(uint64_t)K1_POSR_AMD_GEM_FLAGI) != 0 || g.alloc_size < 1 ||
        g.alloc_size > K1_POSR_BUFOR_MAKS)
        return K1_POSR_BLAD_POLE;
    if (g.phys_alignment != 0 && (!potega2(g.phys_alignment) || g.phys_alignment > K1_POSR_AMD_WYROWNANIE_MAKS))
        return K1_POSR_BLAD_POLE;
    if (g.preferred_heap == K1_POSR_AMD_DOMENA_OA)
        return OK(g.alloc_size <= K1_POSR_AMD_OA_MAKS);
    return OK(g.preferred_heap != 0 && (g.preferred_heap & ~(uint32_t)K1_POSR_AMD_DOMENY) == 0);
}

/* BO_VA_OP: whole pages; a buffer of the zone, or — "sparse" — none (res_id 0: the PRT pages of a sparse texture). */
static int sprawdz_va(const uint8_t *p)
{
    struct k1_posr_amd_va_op v;
    memcpy(&v, p, sizeof v);
    if (v.flags2 & ~(uint64_t)K1_POSR_AMD_VA_RZADKI)
        return K1_POSR_BLAD_POLE;
    if (v.flags2 ? v.res_id != 0 : !res_dobry(v.res_id))
        return K1_POSR_BLAD_ZASOB;
    return OK(v.op >= K1_POSR_AMD_VA_MAP && v.op <= K1_POSR_AMD_VA_REPLACE &&
              (v.flags & ~(uint64_t)K1_POSR_AMD_VA_FLAGI) == 0 && v.va % K1_POSR_AMD_STRONA == 0 &&
              v.offset % K1_POSR_AMD_STRONA == 0 && v.vm_map_size % K1_POSR_AMD_STRONA == 0 && v.vm_map_size != 0);
}

/* One chunk of a submission (its bytes at `c`, `dl` of them). `bo`, `ib`, `zal`: how many of those came before (the
 * limits are of the whole submission — the broker builds them in fixed arrays). */
static int sprawdz_kawalek(uint16_t id, const uint8_t *c, uint32_t dl, uint32_t *bo, uint32_t *ib, uint32_t *zal)
{
    switch (id) {
    case K1_POSR_AMD_CHUNK_IB: {
        struct k1_posr_amd_ib b;
        if (dl != sizeof b || ++*ib > K1_POSR_AMD_IB_MAKS)
            return dl != sizeof b ? K1_POSR_BLAD_FORMAT : K1_POSR_BLAD_LIMIT;
        memcpy(&b, c, sizeof b); /* _pad: not read (the broker passes 0) */
        return OK(b.ip_type <= K1_POSR_AMD_IP_MAKS && b.ip_instance == 0 && b.ring < 32 && b.ib_bytes != 0 &&
                  (b.flags & ~(uint32_t)K1_POSR_AMD_IB_FLAGI) == 0);
    }
    case K1_POSR_AMD_CHUNK_BO: /* 0.16.5 (the GPU report): empty too — radeonsi sends it so when all its buffers are
                                * the context's own (VM_ALWAYS_VALID); virglrenderer passes it on the same */
        if (dl % sizeof(struct k1_posr_amd_bo) != 0 || ++*bo > 1)
            return dl % sizeof(struct k1_posr_amd_bo) != 0 ? K1_POSR_BLAD_FORMAT : K1_POSR_BLAD_POLE;
        if (dl / sizeof(struct k1_posr_amd_bo) > K1_POSR_EXEC_BUFORY_MAKS)
            return K1_POSR_BLAD_LIMIT;
        for (uint32_t o = 0; o < dl; o += sizeof(struct k1_posr_amd_bo)) {
            if (!res_dobry(u32(c, o)))
                return K1_POSR_BLAD_ZASOB;
            if (u32(c, o + 4) > K1_POSR_AMD_BO_PRIORYTET_MAKS)
                return K1_POSR_BLAD_POLE;
        }
        return 0;
    case K1_POSR_AMD_CHUNK_FENCE:
        if (dl != sizeof(struct k1_posr_amd_plot))
            return K1_POSR_BLAD_FORMAT;
        return !res_dobry(u32(c, 0)) ? K1_POSR_BLAD_ZASOB : OK(u32(c, 4) % 8 == 0);
    case K1_POSR_AMD_CHUNK_ZALEZNOSCI:
        if (dl == 0 || dl % sizeof(struct k1_posr_amd_zaleznosc) != 0)
            return K1_POSR_BLAD_FORMAT;
        *zal += dl / (uint32_t)sizeof(struct k1_posr_amd_zaleznosc);
        if (*zal > K1_POSR_AMD_ZALEZNOSCI_MAKS)
            return K1_POSR_BLAD_LIMIT;
        for (uint32_t o = 0; o < dl; o += sizeof(struct k1_posr_amd_zaleznosc))
            if (u32(c, o) > K1_POSR_AMD_HW_IP_MAKS || u32(c, o + 4) > K1_POSR_AMD_INSTANCJA_MAKS || u32(c, o + 8) >= 32)
                return K1_POSR_BLAD_POLE;
        return 0; /* the context and the sequence number: the kernel looks them up in this file's contexts only */
    default: /* the guest's syncobjs (4, 5, 7, 8 — pointers into its kernel) and everything else: never */
        return K1_POSR_BLAD_POLE;
    }
}

/* CS_SUBMIT: the descriptors, then every chunk inside the request; at least one IB. */
static int sprawdz_cs(const uint8_t *p, uint32_t len)
{
    struct k1_posr_amd_cs_submit s;
    uint32_t opisy, bo = 0, ib = 0, zal = 0;
    memcpy(&s, p, sizeof s);
    if (s.pad != 0 || s.ring_idx < 1 || s.ring_idx > K1_POSR_AMD_PIERSCIEN_MAKS || s.num_chunks < 1 ||
        s.num_chunks > K1_POSR_AMD_KAWALKI_MAKS)
        return K1_POSR_BLAD_POLE;
    opisy = (uint32_t)sizeof s + s.num_chunks * (uint32_t)sizeof(struct k1_posr_amd_opis);
    if (opisy > len)
        return K1_POSR_BLAD_FORMAT;
    for (uint32_t i = 0; i < s.num_chunks; i++) {
        struct k1_posr_amd_opis d;
        uint64_t od, dl;
        int r;
        memcpy(&d, p + sizeof s + i * sizeof d, sizeof d);
        od = (uint64_t)opisy + d.offset;
        dl = (uint64_t)d.length_dw * 4;
        if (od > len || dl > len - od)
            return K1_POSR_BLAD_FORMAT;
        r = sprawdz_kawalek(d.chunk_id, p + od, (uint32_t)dl, &bo, &ib, &zal);
        if (r != 0)
            return r;
    }
    return OK(ib >= 1);
}

/* SET_METADATA: the metadata inside the request (Mesa rounds the request up to 8 bytes). */
static int sprawdz_metadane(const uint8_t *p, uint32_t len)
{
    struct k1_posr_amd_set_metadata m;
    memcpy(&m, p, sizeof m);
    if (!res_dobry(m.res_id))
        return K1_POSR_BLAD_ZASOB;
    if (m.size_metadata > K1_POSR_AMD_METADANE_MAKS || m.size_metadata % 4 != 0)
        return K1_POSR_BLAD_POLE;
    return m.size_metadata > len - sizeof m || len - sizeof m - m.size_metadata >= 8 ? K1_POSR_BLAD_FORMAT : 0;
}

static int sprawdz_ctx(const uint8_t *p)
{
    struct k1_posr_amd_create_ctx c;
    memcpy(&c, p, sizeof c);
    if (c.flags & ~(uint32_t)K1_POSR_AMD_CTX_KONIEC)
        return K1_POSR_BLAD_POLE;
    if (c.flags & K1_POSR_AMD_CTX_KONIEC) /* the context's id: the broker knows its own */
        return OK(c.priority_id >= 1);
    return OK(c.priority_id >= K1_POSR_AMD_PRIORYTET_MIN && c.priority_id <= 0);
}

static int sprawdz_pola(uint32_t cmd, const uint8_t *p, uint32_t len, struct k1_posr_prosba_ok *ok)
{
    switch (cmd) {
    case K1_POSR_AMD_QUERY_INFO:
        return sprawdz_query(p, ok);
    case K1_POSR_AMD_GEM_NEW:
        return sprawdz_gem(p);
    case K1_POSR_AMD_BO_VA_OP:
        return sprawdz_va(p);
    case K1_POSR_AMD_CS_SUBMIT:
        return sprawdz_cs(p, len);
    case K1_POSR_AMD_SET_METADATA:
        return sprawdz_metadane(p, len);
    case K1_POSR_AMD_BO_QUERY_INFO:
        return !res_dobry(u32(p, 16)) ? K1_POSR_BLAD_ZASOB : OK(u32(p, 20) == 0);
    default: /* CREATE_CTX */
        return sprawdz_ctx(p);
    }
}

int k1_posr_amd_sprawdz(const uint8_t *p, size_t n, uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok)
{
    struct k1_posr_naglowek h;
    int r;
    memset(ok, 0, sizeof *ok);
    if (n < sizeof h)
        return K1_POSR_BLAD_FORMAT;
    memcpy(&h, p, sizeof h);
    if (h.len < sizeof h || h.len > n || h.len % 4 != 0 || h.rsp_off % 4 != 0)
        return K1_POSR_BLAD_FORMAT;
    if (h.cmd < 1 || h.cmd > K1_POSR_AMD_PROSBY_MAKS)
        return K1_POSR_BLAD_PROSBA;
    if (wiersze[h.cmd].zmienna ? h.len < wiersze[h.cmd].stala : h.len != wiersze[h.cmd].stala)
        return K1_POSR_BLAD_FORMAT;
    *ok = (struct k1_posr_prosba_ok){ h.cmd, h.len, h.seqno, h.rsp_off, wiersze[h.cmd].odp, 0, 0 };
    r = sprawdz_pola(h.cmd, p, h.len, ok);
    if (r != 0)
        return r;
    if (ok->odp != 0 && (h.rsp_off > odp_miejsce || ok->odp > odp_miejsce - h.rsp_off))
        return K1_POSR_BLAD_FORMAT;
    return 0;
}

uint32_t k1_posr_amd_adres32(uint64_t va_max, uint64_t high_va_offset, uint64_t high_va_max)
{
    const uint64_t g4 = 1ull << 32;
    uint64_t koniec;
    if (high_va_max != 0) {
        uint64_t gora = (high_va_offset & ~0xffffffffull) + g4;
        koniec = high_va_max < gora ? high_va_max : gora;
    } else {
        koniec = va_max < g4 ? va_max : g4;
    }
    return koniec == 0 ? 0 : (uint32_t)((koniec - 1) >> 32);
}
