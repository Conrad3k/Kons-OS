/* K1 posrednik — the family amdgpu (0.14.8 step 5, ADR 0079; the rules and the layouts: k1_posr_amd.h, the checks:
 * k1_posr_amd.c). The pattern: virglrenderer's amdgpu bridge (src/drm/amdgpu/amdgpu_renderer.c, version 1.3.0) — but
 * every argument the kernel reads is built here from checked fields, no pointer of the guest is ever used, and K1 lets
 * through less (k1_posr_amd.h).
 * Files: each guest context g has its own file of the card (FD_KARTA_GOSCIA(g) from nadzorca): its own address space and
 * its own contexts of the card — radeonsi gives the card's addresses itself, per process. Every buffer is made in its
 * guest context's file, then lives in the home file (fd 4) — so it outlives that process and is shared from there as a
 * dma-buf (main.c bufor), like i915's. A guest context that uses a resource gets the buffer in its file on first use
 * (a dma-buf of the same card: the same buffer, no copy) — amd_uchwyt; those handles go with the resource (zwolnij) or
 * the guest context (gosc_koniec — its mappings in its address space go with them).
 * A request the kernel refuses: ret = −errno in the reply (as virglrenderer: the guest's libdrm convention), and for a
 * buffer, a mapping or a submission also amdvgpu_shmem.async_error + 1 (the guest treats its context as lost). */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <drm/amdgpu_drm.h>
#include <drm/drm.h>

#include "k1_log.h"
#include "posrednik.h"

/* The protocol's layouts are the kernel's (amdgpu_drm.h, Linux 7.3) — the checks read one, the card gets the other. */
_Static_assert(sizeof(struct drm_amdgpu_info) == sizeof(struct k1_posr_amd_info), "drm_amdgpu_info");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_ib) == sizeof(struct k1_posr_amd_ib), "cs_chunk_ib");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_dep) == sizeof(struct k1_posr_amd_zaleznosc), "cs_chunk_dep");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_fence) == sizeof(struct k1_posr_amd_plot), "cs_chunk_fence");
_Static_assert(sizeof(struct drm_amdgpu_bo_list_entry) == sizeof(struct k1_posr_amd_bo), "bo_list_entry");
#define X_ZAP(n, nr) _Static_assert(AMDGPU_INFO_##n == nr, "AMDGPU_INFO_" #n);
K1_POSR_AMD_ZAPYTANIA(X_ZAP)
#undef X_ZAP
_Static_assert(AMDGPU_HW_IP_VPE == K1_POSR_AMD_HW_IP_MAKS && AMDGPU_INFO_FW_VPE == K1_POSR_AMD_FW_MAKS &&
                   AMDGPU_GEM_DOMAIN_GTT == 0x2 && AMDGPU_GEM_DOMAIN_VRAM == 0x4 &&
                   AMDGPU_GEM_DOMAIN_OA == K1_POSR_AMD_DOMENA_OA && AMDGPU_GEM_CREATE_VM_ALWAYS_VALID == 1 << 6 &&
                   AMDGPU_GEM_CREATE_ENCRYPTED == 1 << 10 && AMDGPU_GEM_CREATE_GFX12_DCC == 1 << 16 &&
                   AMDGPU_VA_OP_MAP == K1_POSR_AMD_VA_MAP && AMDGPU_VA_OP_REPLACE == K1_POSR_AMD_VA_REPLACE &&
                   AMDGPU_VM_PAGE_PRT == K1_POSR_AMD_VA_PRT && AMDGPU_VM_PAGE_NOALLOC == 1 << 9 &&
                   AMDGPU_CHUNK_ID_IB == K1_POSR_AMD_CHUNK_IB && AMDGPU_CHUNK_ID_FENCE == K1_POSR_AMD_CHUNK_FENCE &&
                   AMDGPU_CHUNK_ID_DEPENDENCIES == K1_POSR_AMD_CHUNK_ZALEZNOSCI &&
                   AMDGPU_CHUNK_ID_BO_HANDLES == K1_POSR_AMD_CHUNK_BO && AMDGPU_IB_FLAGS_SECURE == 1 << 5 &&
                   AMDGPU_CTX_PRIORITY_VERY_LOW == K1_POSR_AMD_PRIORYTET_MIN,
               "k1_posr_amd.h: wartości z amdgpu_drm.h");

#define DRM_MINOR_MIN 40 /* amdgpu 3.40 (Linux 5.12): what radeonsi and the bridge need — syncobjs, QUERY_STATE2, MAX_IBS */

static uint32_t adres32;
/* The card's handle of each resource in each guest context's file (0: none yet) — closed with the resource or the
 * guest context. 16384 × 9 × 4 bytes; untouched pages cost nothing. */
static uint32_t uchwyty[K1_POSR_ZASOBY_MAKS][K1_POSR_GOSCIE + 1];
/* The card's contexts of the zone: whose (guest context) and the kernel's number in that file. */
static struct {
    uint8_t gosc;
    uint32_t id;
} konteksty[K1_POSR_KONTEKSTY_MAKS];

static int amd_ioctl(uint32_t g, unsigned long nr, void *arg)
{
    return karta_ioctl_fd(g == 0 ? FD_KARTA : FD_KARTA_GOSCIA(g), nr, arg);
}

static void zamknij(uint32_t g, uint32_t uchwyt)
{
    struct drm_gem_close z = { .handle = uchwyt };
    if (uchwyt != 0)
        amd_ioctl(g, DRM_IOCTL_GEM_CLOSE, &z);
}

/* The buffer of `uchwyt` in file `z` as a handle in file `do_` (the same buffer: a dma-buf of the same card) — 0: not. */
static uint32_t przenies(uint32_t z, uint32_t uchwyt, uint32_t do_)
{
    struct drm_prime_handle p = { .handle = uchwyt, .flags = DRM_CLOEXEC | DRM_RDWR, .fd = -1 };
    struct drm_prime_handle q = { 0 };
    if (amd_ioctl(z, DRM_IOCTL_PRIME_HANDLE_TO_FD, &p) != 0 || p.fd < 0)
        return 0;
    q.fd = p.fd;
    if (amd_ioctl(do_, DRM_IOCTL_PRIME_FD_TO_HANDLE, &q) != 0)
        q.handle = 0;
    close(p.fd);
    return q.handle;
}

uint32_t amd_uchwyt(uint32_t g, uint32_t res)
{
    struct k1_posr_obiekt *o = k1_posr_ob(&obiekty, res);
    if (o == NULL || g < 1 || g > K1_POSR_GOSCIE)
        return 0;
    if (uchwyty[res][g] == 0)
        uchwyty[res][g] = przenies(0, o->uchwyt, g);
    return uchwyty[res][g];
}

void amd_blad_asynchroniczny(uint32_t g)
{
    volatile uint8_t *w = wspolna[g];
    if (w != NULL) /* one store (0.16.5, S4) */
        __atomic_fetch_add((volatile uint32_t *)(volatile void *)(w + offsetof(struct k1_posr_amd_wspolna, async_error)),
                           1u, __ATOMIC_RELEASE);
}

/* --- What the card can do --------------------------------------------------------------------------------------- */
static int zapytaj(uint32_t query, void *wynik, uint32_t rozmiar)
{
    struct drm_amdgpu_info i = { .return_pointer = (uintptr_t)wynik, .return_size = rozmiar, .query = query };
    return amd_ioctl(0, DRM_IOCTL_AMDGPU_INFO, &i);
}

int amd_karta(int *powod, int *pci, int *rewizja)
{
    struct drm_amdgpu_info_device d = { 0 };
    struct drm_version v = { 0 };
    uint32_t dziala = 0;
    if (amd_ioctl(0, DRM_IOCTL_VERSION, &v) != 0 || v.version_major != 3 || v.version_minor < DRM_MINOR_MIN ||
        zapytaj(AMDGPU_INFO_ACCEL_WORKING, &dziala, sizeof dziala) != 0 || dziala == 0 ||
        zapytaj(AMDGPU_INFO_DEV_INFO, &d, sizeof d) != 0 || (d.device_id & 0xffff) == 0)
        return *powod = K1_POSR_NIE_WERSJA, K1_POSR_KARTA_NIE;
    *pci = (int)(d.device_id & 0xffff);
    *rewizja = (int)(d.pci_rev & 0xff);
    adres32 = k1_posr_amd_adres32(d.virtual_address_max, d.high_va_offset, d.high_va_max);
    return K1_POSR_KARTA_UMIE;
}

uint32_t amd_adres32(void)
{
    return adres32;
}

int amd_pliki(void)
{
    for (uint32_t g = 1; g <= K1_POSR_GOSCIE; g++) {
        struct drm_version v = { 0 };
        if (amd_ioctl(g, DRM_IOCTL_VERSION, &v) != 0)
            return 0;
    }
    return 1;
}

/* --- The requests ---------------------------------------------------------------------------------------------- */
static int32_t zapytanie(uint32_t g, const uint8_t *p, const struct k1_posr_prosba_ok *ok)
{
    struct k1_posr_amd_query_info q;
    struct drm_amdgpu_info i;
    memcpy(&q, p, sizeof q);
    memcpy(&i, &q.info, sizeof i);
    if (!k1_posr_amd_argumenty(q.info.query))
        memset((uint8_t *)&i + offsetof(struct k1_posr_amd_info, arg), 0, sizeof q.info.arg);
    i.return_pointer = (uintptr_t)(posr_odp + 8); /* ours: the reply's payload (ok->odp = 8 + return_size) */
    (void)ok;
    return -amd_ioctl(g, DRM_IOCTL_AMDGPU_INFO, &i);
}

/* GEM_NEW: made in g's file, kept in the home file (T14: refused before the card is asked when the zone's buffers would
 * take more). No reply: a failure is an asynchronous error (and the guest's resource of that blob will fail). */
static int nowy_bufor(uint32_t g, const uint8_t *p)
{
    struct k1_posr_amd_gem_new n;
    union drm_amdgpu_gem_create c = { 0 };
    uint32_t dom;
    uint8_t mapa;
    int w;
    memcpy(&n, p, sizeof n);
    w = k1_posr_ob_moze(&obiekty, g, (uint32_t)n.blob_id, n.alloc_size);
    if (w != 0)
        return amd_blad_asynchroniczny(g), w;
    c.in.bo_size = n.alloc_size, c.in.alignment = n.phys_alignment, c.in.domains = n.preferred_heap;
    c.in.domain_flags = n.flags;
    if (amd_ioctl(g, DRM_IOCTL_AMDGPU_GEM_CREATE, &c) != 0)
        return amd_blad_asynchroniczny(g), K1_POSR_BLAD_KARTA;
    dom = przenies(g, c.out.handle, 0);
    zamknij(g, c.out.handle); /* in g's file again on its first use (amd_uchwyt) */
    if (dom == 0)
        return amd_blad_asynchroniczny(g), K1_POSR_BLAD_KARTA;
    /* the processor's view (virglrenderer: enable_cache_wc): write-combined, but a GTT buffer without USWC cached */
    mapa = n.preferred_heap == AMDGPU_GEM_DOMAIN_GTT && !(n.flags & AMDGPU_GEM_CREATE_CPU_GTT_USWC) ? K1_POSR_MAPA_CACHED
                                                                                                    : K1_POSR_MAPA_WC;
    w = k1_posr_ob_dodaj(&obiekty, g, (uint32_t)n.blob_id, dom, n.alloc_size, mapa);
    if (w != 0) {
        zamknij(0, dom);
        amd_blad_asynchroniczny(g);
    }
    return w;
}

static int32_t mapowanie(uint32_t g, const uint8_t *p)
{
    struct k1_posr_amd_va_op v;
    struct drm_amdgpu_gem_va a = { 0 };
    int32_t ret;
    memcpy(&v, p, sizeof v);
    a.handle = v.flags2 ? 0 : amd_uchwyt(g, v.res_id); /* sparse: no buffer (the PRT pages) */
    if (!v.flags2 && a.handle == 0) /* 0.16.5 (the GPU report P2): a buffer the zone already let go (radeonsi unmaps
                                     * after it freed it) — refused, but not a lost context (virglrenderer: the same) */
        return -EINVAL;
    a.operation = v.op, a.flags = (uint32_t)v.flags;
    a.va_address = v.va, a.offset_in_bo = v.offset, a.map_size = v.vm_map_size;
    ret = -amd_ioctl(g, DRM_IOCTL_AMDGPU_GEM_VA, &a);
    if (ret != 0)
        amd_blad_asynchroniczny(g);
    return ret;
}

static int32_t metadane(uint32_t g, const uint8_t *p)
{
    struct k1_posr_amd_set_metadata m;
    struct drm_amdgpu_gem_metadata d = { 0 };
    memcpy(&m, p, sizeof m);
    d.handle = amd_uchwyt(g, m.res_id);
    if (d.handle == 0)
        return -EINVAL;
    d.op = AMDGPU_GEM_METADATA_OP_SET_METADATA;
    d.data.flags = m.flags, d.data.tiling_info = m.tiling_info, d.data.data_size_bytes = m.size_metadata;
    memcpy(d.data.data, p + sizeof m, m.size_metadata); /* checked: ≤ 256 bytes, inside the request */
    return -amd_ioctl(g, DRM_IOCTL_AMDGPU_GEM_METADATA, &d);
}

/* BO_QUERY_INFO (libdrm's amdgpu_bo_query_info): how the buffer was made and its metadata, in the reply's layout. */
static int32_t o_buforze(uint32_t g, const uint8_t *p)
{
    struct drm_amdgpu_gem_create_in c = { 0 };
    struct drm_amdgpu_gem_op op = { 0 };
    struct drm_amdgpu_gem_metadata d = { 0 };
    uint32_t res, n;
    int32_t ret;
    memcpy(&res, p + 16, 4);
    op.handle = d.handle = amd_uchwyt(g, res);
    if (op.handle == 0)
        return -EINVAL;
    op.op = AMDGPU_GEM_OP_GET_GEM_CREATE_INFO, op.value = (uintptr_t)&c;
    d.op = AMDGPU_GEM_METADATA_OP_GET_METADATA;
    ret = -amd_ioctl(g, DRM_IOCTL_AMDGPU_GEM_OP, &op);
    if (ret == 0)
        ret = -amd_ioctl(g, DRM_IOCTL_AMDGPU_GEM_METADATA, &d);
    if (ret != 0)
        return ret;
    n = d.data.data_size_bytes < sizeof d.data.data ? d.data.data_size_bytes : (uint32_t)sizeof d.data.data;
    memcpy(posr_odp + 8, &c.bo_size, 8);
    memcpy(posr_odp + 16, &c.alignment, 8);
    memcpy(posr_odp + 24, &c.domains, 4); /* preferred_heap (a 64-bit field of the kernel; the domains fit in 32) */
    memcpy(posr_odp + 32, &c.domain_flags, 8);
    memcpy(posr_odp + 40, &d.data.flags, 8);
    memcpy(posr_odp + 48, &d.data.tiling_info, 8);
    memcpy(posr_odp + 56, &n, 4);
    memcpy(posr_odp + 60, d.data.data, n);
    return 0;
}

int amd_kontekst_goscia(uint32_t g, uint32_t id)
{
    for (uint32_t i = 0; i < K1_POSR_KONTEKSTY_MAKS; i++)
        if (konteksty[i].gosc == g && konteksty[i].id == id)
            return (int)i;
    return -1;
}

static int32_t usun_kontekst(uint32_t i)
{
    union drm_amdgpu_ctx c = { 0 };
    int32_t ret;
    c.in.op = AMDGPU_CTX_OP_FREE_CTX, c.in.ctx_id = konteksty[i].id;
    ret = -amd_ioctl(konteksty[i].gosc, DRM_IOCTL_AMDGPU_CTX, &c);
    konteksty[i].gosc = 0, konteksty[i].id = 0;
    return ret;
}

/* CREATE_CTX: a context of the card in g's file (at most normal priority: checked), or the end of one of g's. */
static int32_t kontekst(uint32_t g, const uint8_t *p)
{
    struct k1_posr_amd_create_ctx k;
    union drm_amdgpu_ctx c = { 0 };
    int i;
    memcpy(&k, p, sizeof k);
    if (k.flags & K1_POSR_AMD_CTX_KONIEC) {
        i = amd_kontekst_goscia(g, (uint32_t)k.priority_id);
        return i < 0 ? -EINVAL : usun_kontekst((uint32_t)i);
    }
    i = amd_kontekst_goscia(0, 0); /* a free place */
    if (i < 0)
        return -ENOSPC;
    c.in.op = AMDGPU_CTX_OP_ALLOC_CTX, c.in.priority = k.priority_id;
    if (amd_ioctl(g, DRM_IOCTL_AMDGPU_CTX, &c) != 0)
        return -EINVAL;
    konteksty[i].gosc = (uint8_t)g, konteksty[i].id = c.out.alloc.ctx_id;
    memcpy(posr_odp + 8, &c.out.alloc.ctx_id, 4);
    return 0;
}

int amd_winny(uint32_t g, uint32_t ctx)
{
    union drm_amdgpu_ctx c = { 0 };
    c.in.op = AMDGPU_CTX_OP_QUERY_STATE2, c.in.ctx_id = ctx;
    return amd_ioctl(g, DRM_IOCTL_AMDGPU_CTX, &c) == 0 && (c.out.state.flags & AMDGPU_CTX_QUERY2_FLAGS_GUILTY) != 0;
}

/* Requests the kernel refused (−errno in the reply) — counted and logged: the guest only sees the number. */
static unsigned long odmowy_jadra;

static int wykonaj(const struct k1_posr_prosba_ok *ok, const uint8_t *p)
{
    uint32_t g = posr_biezacy;
    int32_t ret;
    memset(posr_odp, 0, ok->odp);
    switch (ok->cmd) {
    case K1_POSR_AMD_GEM_NEW:
        return nowy_bufor(g, p);
    case K1_POSR_AMD_QUERY_INFO:
        ret = zapytanie(g, p, ok);
        break;
    case K1_POSR_AMD_BO_VA_OP:
        ret = mapowanie(g, p);
        break;
    case K1_POSR_AMD_CS_SUBMIT:
        ret = amd_zgloszenie(g, p);
        break;
    case K1_POSR_AMD_SET_METADATA:
        ret = metadane(g, p);
        break;
    case K1_POSR_AMD_BO_QUERY_INFO:
        ret = o_buforze(g, p);
        break;
    default: /* CREATE_CTX */
        ret = kontekst(g, p);
        break;
    }
    if (ret < 0 && odmowy_jadra++ % 100 == 0) /* numbers only (invariant 8), at most a line per 100 */
        k1_log(TAG, "jądro odmówiło: polecenie %u, błąd %d (odmów jądra: %lu)", ok->cmd, (int)-ret, odmowy_jadra);
    memcpy(posr_odp + 4, &ret, 4); /* amdgpu_ccmd_rsp: {len, ret} */
    posr_odpowiedz(ok);
    return 0;
}

/* A refusal in the reply (amdgpu_ccmd_rsp {len, ret}): −EINVAL, the guest's libdrm convention (as the kernel's refusals). */
static uint32_t odmowa(uint32_t cmd)
{
    int32_t ret = -EINVAL;
    (void)cmd;
    memset(posr_odp, 0, 8);
    memcpy(posr_odp + 4, &ret, 4);
    return 8;
}

/* Guest context g ended: its contexts and its handles in its file go (their mappings in its address space with them). */
static void gosc_koniec(uint32_t g)
{
    for (uint32_t i = 0; i < K1_POSR_KONTEKSTY_MAKS; i++)
        if (konteksty[i].gosc == g)
            usun_kontekst(i);
    for (uint32_t r = 1; r < K1_POSR_ZASOBY_MAKS; r++)
        if (uchwyty[r][g] != 0)
            zamknij(g, uchwyty[r][g]), uchwyty[r][g] = 0;
}

static void zwolnij(uint32_t res)
{
    for (uint32_t g = 1; g <= K1_POSR_GOSCIE; g++)
        if (uchwyty[res][g] != 0)
            zamknij(g, uchwyty[res][g]), uchwyty[res][g] = 0;
}

static void zawieszony(uint32_t g, uint32_t ctx)
{
    (void)ctx;
    amd_blad_asynchroniczny(g);
}

const struct rodzina rodzina_amd = { "amdgpu", sizeof(struct k1_posr_amd_wspolna), k1_posr_amd_sprawdz, wykonaj,
                                     odmowa, gosc_koniec, zwolnij, amd_winny, zawieszony };
