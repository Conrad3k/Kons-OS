/* Host test of the bridge of fast graphics in the VMM (0.10.9 step 6, src/strefa/gpu_most.c): the guest's 3D commands
 * of virtio-gpu as Mesa's intel-virtio sends them pass, and every field outside what K1 lets through is refused — the
 * capset, contexts (DRM and without a capset), the shared memory and buffers as blob resources, mapping inside the
 * host-visible region and never over another mapping, SUBMIT_3D into the window and its fence, the end of a context and
 * of a resource, a broker that is gone; a command shorter than its structure ends the machine. */
#include <string.h>

#include <linux/virtio_gpu.h>

#include "gpu_most_falszywy.h"
#include "k1_test_host.h"

static struct most m;
static uint8_t odp[MOST_ODP_MAKS], b[MOST_POLECENIE_MAKS + 64];
static uint32_t dl;
static struct most_czeka cz;
static const char *powod;

static int wykonaj(const void *p, uint64_t n)
{
    memcpy(b, p, n);
    powod = NULL;
    return most_polecenie(&m, b, n, odp, &dl, &cz, &powod);
}

static uint32_t typ(void)
{
    struct virtio_gpu_ctrl_hdr h;
    memcpy(&h, odp, sizeof h);
    return h.type;
}

static void kontekst(uint32_t ctx, uint32_t init)
{
    struct virtio_gpu_ctx_create c = { .hdr = { .type = VIRTIO_GPU_CMD_CTX_CREATE, .ctx_id = ctx }, .context_init = init };
    wykonaj(&c, sizeof c);
}

static uint32_t nowy(uint32_t ctx, uint32_t res, uint64_t blob, uint64_t rozmiar, uint32_t flagi)
{
    struct virtio_gpu_resource_create_blob c = { .hdr = { .type = VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB, .ctx_id = ctx },
                                                 .resource_id = res, .blob_mem = VIRTIO_GPU_BLOB_MEM_HOST3D,
                                                 .blob_flags = flagi, .blob_id = blob, .size = rozmiar };
    wykonaj(&c, sizeof c);
    return typ();
}

static uint32_t mapuj(uint32_t res, uint64_t offset)
{
    struct virtio_gpu_resource_map_blob c = { .hdr = { .type = VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB }, .resource_id = res,
                                              .offset = offset };
    wykonaj(&c, sizeof c);
    return typ();
}

static uint32_t zasob(uint32_t t, uint32_t res)
{
    struct virtio_gpu_resource_unref c = { .hdr = { .type = t }, .resource_id = res };
    wykonaj(&c, sizeof c);
    return typ();
}

static int submit(uint32_t ctx, uint32_t rozmiar, uint32_t flagi, uint8_t ring)
{
    struct virtio_gpu_cmd_submit s = { .hdr = { .type = VIRTIO_GPU_CMD_SUBMIT_3D, .flags = flagi, .fence_id = 77,
                                                .ctx_id = ctx, .ring_idx = ring }, .size = rozmiar };
    memcpy(b, &s, sizeof s);
    memset(b + sizeof s, 0xab, rozmiar);
    powod = NULL;
    return most_polecenie(&m, b, sizeof s + rozmiar, odp, &dl, &cz, &powod);
}

static void t_capset(void)
{
    struct virtio_gpu_get_capset_info i = { .hdr = { .type = VIRTIO_GPU_CMD_GET_CAPSET_INFO } };
    struct virtio_gpu_get_capset c = { .hdr = { .type = VIRTIO_GPU_CMD_GET_CAPSET }, .capset_id = VIRTIO_GPU_CAPSET_DRM };
    struct virtio_gpu_resp_capset_info ri;
    struct most_capset caps;
    EXPECT(wykonaj(&i, sizeof i) == 0 && dl == sizeof ri);
    memcpy(&ri, odp, sizeof ri);
    EXPECT(ri.hdr.type == VIRTIO_GPU_RESP_OK_CAPSET_INFO && ri.capset_id == VIRTIO_GPU_CAPSET_DRM &&
           ri.capset_max_size == 592);
    i.capset_index = 1;
    EXPECT(wykonaj(&i, sizeof i) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(wykonaj(&c, sizeof c) == 0 && dl == 24 + 592 && typ() == VIRTIO_GPU_RESP_OK_CAPSET);
    memcpy(&caps, odp + 24, sizeof caps);
    EXPECT(caps.context_type == MOST_KONTEKST_I915 && caps.u.intel.pci_device_id == 0x1916 &&
           caps.u.intel.pci_revision_id == 7 && caps.version_major == 1 && caps.version_minor == 6);
    c.capset_id = 1; /* virgl: not offered */
    EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    c.capset_id = VIRTIO_GPU_CAPSET_DRM, c.capset_version = 1;
    EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(wykonaj(&c, sizeof c - 1) == -1 && powod != NULL); /* shorter than its structure: the machine ends */
}

/* 0.14.8 step 5: an amdgpu card — the same capset, its amdgpu part (as Mesa's amdgpu_virtio.c reads it). */
static void t_capset_amd(void)
{
    struct virtio_gpu_get_capset c = { .hdr = { .type = VIRTIO_GPU_CMD_GET_CAPSET }, .capset_id = VIRTIO_GPU_CAPSET_DRM };
    uint8_t surowe[592];
    uint32_t v;
    most_amd(&m, 0xffff8000u);
    EXPECT(wykonaj(&c, sizeof c) == 0 && dl == 24 + 592 && typ() == VIRTIO_GPU_RESP_OK_CAPSET);
    memcpy(surowe, odp + 24, sizeof surowe);
    memcpy(&v, surowe + 16, 4);
    EXPECT(v == MOST_KONTEKST_AMDGPU);
    memcpy(&v, surowe + 24, 4);
    EXPECT(v == 0xffff8000u);
    memcpy(&v, surowe + 28, 4);
    EXPECT(v == 0); /* has_vm_always_valid: no */
    EXPECT(memcmp(surowe + 464, "AMD Radeon Graphics", 20) == 0 && surowe[591] == 0);
    for (int i = 32; i < 464; i++)
        EXPECT(surowe[i] == 0);
    memcpy(&v, surowe + 4, 4);
    EXPECT(v == 3); /* the driver's version stays (most_start): amdgpu 3.27 */
}

static void t_konteksty(void)
{
    kontekst(5, 0); /* the guest kernel's context for an opener (no capset): nothing to do */
    EXPECT(typ() == VIRTIO_GPU_RESP_OK_NODATA && m.ctx[1] == 0);
    kontekst(3, VIRTIO_GPU_CAPSET_DRM);
    EXPECT(typ() == VIRTIO_GPU_RESP_OK_NODATA && m.ctx[1] == 3);
    kontekst(3, VIRTIO_GPU_CAPSET_DRM); /* the same context twice */
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    kontekst(4, 1); /* virgl */
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    kontekst(4, VIRTIO_GPU_CAPSET_DRM | 0x100); /* bits beyond the capset */
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    kontekst(0, VIRTIO_GPU_CAPSET_DRM);
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    for (uint32_t c = 10; c < 10 + K1_POSR_GOSCIE - 1; c++)
        kontekst(c, VIRTIO_GPU_CAPSET_DRM);
    EXPECT(typ() == VIRTIO_GPU_RESP_OK_NODATA);
    kontekst(99, VIRTIO_GPU_CAPSET_DRM); /* more processes with the card than K1_POSR_GOSCIE */
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_OUT_OF_MEMORY);
    {
        struct virtio_gpu_ctx_destroy d = { .hdr = { .type = VIRTIO_GPU_CMD_CTX_DESTROY, .ctx_id = 10 } };
        uint32_t k = f.konce;
        EXPECT(wykonaj(&d, sizeof d) == 0 && f.konce == k + 1 && m.ctx[2] == 0);
        d.hdr.ctx_id = 5; /* no capset: nothing to tell the broker */
        EXPECT(wykonaj(&d, sizeof d) == 0 && f.konce == k + 1);
    }
    kontekst(99, VIRTIO_GPU_CAPSET_DRM); /* a place is free again */
    EXPECT(typ() == VIRTIO_GPU_RESP_OK_NODATA);
}

static void t_zasoby(void)
{
    uint32_t b0 = f.blobs;
    EXPECT(nowy(3, 1, 0, 0x4000, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == VIRTIO_GPU_RESP_OK_NODATA); /* shared memory */
    EXPECT(f.blobs == b0 && m.zasoby[1].rodzaj == MOST_WSPOLNA && m.zasoby[1].fd >= 1000);
    EXPECT(nowy(3, 2, 1, 65536, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE | VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE) ==
               VIRTIO_GPU_RESP_OK_NODATA && f.blobs == b0 + 1 && f.ost_blob == 1);
    EXPECT(nowy(3, 2, 2, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID); /* taken */
    EXPECT(nowy(7, 3, 2, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_CONTEXT_ID);  /* no such DRM context */
    EXPECT(nowy(5, 3, 2, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_CONTEXT_ID);  /* a context without a capset */
    EXPECT(nowy(3, 0, 2, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(nowy(3, K1_POSR_ZASOBY_MAKS, 2, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(nowy(3, 3, 2, 4097, 0) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);   /* not whole pages */
    EXPECT(nowy(3, 3, 2, 0, 0) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(3, 3, 2, K1_POSR_BUFOR_MAKS + 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(3, 3, 2, 4096, VIRTIO_GPU_BLOB_FLAG_USE_CROSS_DEVICE) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(3, 3, 0, 2u << 20, 0) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* shared memory over 1 MiB */
    EXPECT(nowy(3, 3, 1ull << 32, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    {
        struct virtio_gpu_resource_create_blob c = { .hdr = { .type = VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB, .ctx_id = 3 },
                                                     .resource_id = 3, .blob_mem = VIRTIO_GPU_BLOB_MEM_GUEST,
                                                     .blob_id = 2, .size = 4096 };
        EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* the guest's pages */
        c.blob_mem = VIRTIO_GPU_BLOB_MEM_HOST3D, c.nr_entries = 1;
        EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    }
    f.odp = K1_POSR_BLAD_PAMIEC; /* the broker refuses: T14 */
    EXPECT(nowy(3, 3, 2, 4096, 0) == VIRTIO_GPU_RESP_ERR_OUT_OF_MEMORY && !most_zasob_jest(&m, 3));
    f.odp = 0;
    EXPECT(most_zasob_jest(&m, 2) && !most_zasob_jest(&m, 0) && !most_zasob_jest(&m, K1_POSR_ZASOBY_MAKS));
}

static void t_mapowanie(void)
{
    struct virtio_gpu_resp_map_info info;
    /* 0.11.3: the region stays at 32 GiB for a guest up to 28 GiB, else the first whole GiB above its memory */
    EXPECT(m.okno_baza == MOST_OKNO_BAZA && most_okno_baza(7ull << 30) == MOST_OKNO_BAZA &&
           most_okno_baza(32ull << 30) == MOST_OKNO_BAZA && most_okno_baza((32ull << 30) + 1) == (33ull << 30) &&
           most_okno_baza((4ull << 30) + (253ull << 30)) == (257ull << 30));
    EXPECT(mapuj(1, 0) == VIRTIO_GPU_RESP_OK_MAP_INFO && f.ost_gpa == MOST_OKNO_BAZA &&
           f.ost_slot == MOST_SLOT_PIERWSZY && dl == sizeof info);
    memcpy(&info, odp, sizeof info);
    EXPECT(info.map_info == VIRTIO_GPU_MAP_CACHE_CACHED);
    EXPECT(mapuj(1, 0x8000) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* mapped already */
    EXPECT(mapuj(2, 0x2000) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* over the shared memory (0..0x4000) */
    EXPECT(mapuj(2, 0x4001) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* not a page */
    EXPECT(mapuj(2, MOST_OKNO_DL - 4096) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* beyond the region */
    EXPECT(mapuj(2, UINT64_MAX - 4095) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(mapuj(9, 0x10000) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(mapuj(2, 0x10000) == VIRTIO_GPU_RESP_OK_MAP_INFO && f.ost_gpa == MOST_OKNO_BAZA + 0x10000 &&
           f.ost_slot == MOST_SLOT_PIERWSZY + 1);
    memcpy(&info, odp, sizeof info);
    EXPECT(info.map_info == VIRTIO_GPU_MAP_CACHE_WC && f.zamkniete >= 1); /* the dma-buf closed: the mapping keeps it */
    EXPECT(nowy(3, 4, 3, 4096, 0) == VIRTIO_GPU_RESP_OK_NODATA);
    EXPECT(mapuj(4, 0x40000) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* not mappable */
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB, 2) == VIRTIO_GPU_RESP_OK_NODATA && f.odmapy == 1);
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB, 2) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(mapuj(2, 0x20000) == VIRTIO_GPU_RESP_OK_MAP_INFO && f.ost_slot == MOST_SLOT_PIERWSZY + 1); /* slot again */
}

/* 0.10.11 step 2 (ADR 0051): SET_SCANOUT_BLOB — a buffer of the card as the guest's display, its dma-buf asked for once */
static uint32_t pokaz(uint32_t res, uint32_t w, uint32_t h, uint32_t krok, uint32_t przes, uint32_t format)
{
    struct virtio_gpu_set_scanout_blob c = { .hdr = { .type = VIRTIO_GPU_CMD_SET_SCANOUT_BLOB }, .r = { 0, 0, w, h },
                                             .resource_id = res, .width = w, .height = h, .format = format,
                                             .strides = { krok }, .offsets = { przes } };
    wykonaj(&c, sizeof c);
    return typ();
}

static void t_obraz(void)
{
    const uint32_t X = VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM;
    uint32_t b0 = f.bufory, z0;
    EXPECT(nowy(3, 7, 4, 65536, VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE) == VIRTIO_GPU_RESP_OK_NODATA);
    z0 = f.zamkniete;
    EXPECT(pokaz(7, 128, 128, 512, 0, X) == VIRTIO_GPU_RESP_OK_NODATA); /* 65536 bytes: the whole buffer */
    EXPECT(f.obrazy == 1 && f.ost_obraz.res == 7 && f.ost_obraz.szer == 128 && f.ost_obraz.krok == 512);
    EXPECT(f.bufory == b0 + 1 && f.obraz_fd == m.zasoby[7].fd && m.zasoby[7].fd >= 2000);
    EXPECT(pokaz(7, 64, 64, 256, 4096, VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM) == VIRTIO_GPU_RESP_OK_NODATA);
    EXPECT(f.bufory == b0 + 1 && f.obrazy == 2 && f.ost_obraz.przes == 4096); /* the dma-buf is kept: not asked again */
    /* refused: not a buffer of the card, an unknown one, outside the buffer, another format, a part of the picture, a
     * second plane, a row too short or not of whole pixels */
    EXPECT(pokaz(1, 64, 64, 256, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID); /* the shared memory */
    EXPECT(pokaz(9, 64, 64, 256, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(pokaz(K1_POSR_ZASOBY_MAKS, 64, 64, 256, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(pokaz(7, 128, 129, 512, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 128, 128, 512, 4, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 64, 64, 252, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 64, 64, 258, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 64, 64, 256, 2, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 0, 64, 256, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 64, 64, 256, 0, VIRTIO_GPU_FORMAT_R8G8B8A8_UNORM) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 64, 64, 256, 0xfffffffcu, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(pokaz(7, 1, 0x40000000u, 4, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    {
        struct virtio_gpu_set_scanout_blob c = { .hdr = { .type = VIRTIO_GPU_CMD_SET_SCANOUT_BLOB }, .r = { 0, 0, 32, 32 },
                                                 .resource_id = 7, .width = 64, .height = 64, .format = X,
                                                 .strides = { 256 } };
        EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* a part only */
        c.r = (struct virtio_gpu_rect){ 0, 0, 64, 64 }, c.strides[1] = 256;
        EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* a second plane */
        c.strides[1] = 0, c.scanout_id = 1;
        EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_SCANOUT_ID);
        EXPECT(wykonaj(&c, sizeof c - 1) == -1 && powod != NULL); /* shorter than its structure: the machine ends */
    }
    f.obraz_odp = -1; /* the window cannot (bigger than it) */
    EXPECT(pokaz(7, 64, 64, 256, 0, X) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    f.obraz_odp = 0;
    EXPECT(f.obrazy == 3);
    EXPECT(pokaz(0, 0, 0, 0, 0, 0) == VIRTIO_GPU_RESP_OK_NODATA && f.obrazy_brak == 1); /* no buffer shown */
    /* the broker refuses the dma-buf: an error, nothing kept */
    EXPECT(nowy(3, 6, 3, 65536, VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE) == VIRTIO_GPU_RESP_OK_NODATA);
    f.odp = K1_POSR_BLAD_KARTA;
    EXPECT(pokaz(6, 64, 64, 256, 0, X) == VIRTIO_GPU_RESP_ERR_UNSPEC && m.zasoby[6].fd == -1);
    f.odp = 0;
    /* the shown buffer goes: the window forgets it, its dma-buf is closed */
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNREF, 7) == VIRTIO_GPU_RESP_OK_NODATA);
    EXPECT(f.obrazy_koniec == 1 && f.ost_obraz_res == 7 && f.zamkniete >= z0 + 1);
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNREF, 6) == VIRTIO_GPU_RESP_OK_NODATA && f.obrazy_koniec == 1);
    EXPECT(m.obrazy == 2);
}

static void t_submit(void)
{
    uint32_t p = f.prosby, pl = f.ploty;
    EXPECT(submit(3, 24, 0, 0) == 0 && typ() == VIRTIO_GPU_RESP_OK_NODATA && f.prosby == p + 1 && f.ost_gosc == 1 &&
           f.ost_dl == 24 && f.okno[0] == 0xab && f.okno[23] == 0xab);
    EXPECT(submit(3, 24, VIRTIO_GPU_FLAG_FENCE | VIRTIO_GPU_FLAG_INFO_RING_IDX, 2) == 1 && cz.gosc == 1 &&
           cz.pierscien == 2 && cz.plot == 77 && f.ploty == pl + 1);
    EXPECT(submit(3, 24, VIRTIO_GPU_FLAG_FENCE, 9) == 1 && cz.pierscien == 0); /* no ring index: ring 0 */
    EXPECT(submit(3, 24, VIRTIO_GPU_FLAG_FENCE | VIRTIO_GPU_FLAG_INFO_RING_IDX, 65) == 0 &&
           typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(submit(3, 12, 0, 0) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* shorter than a request */
    EXPECT(submit(3, 26, 0, 0) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* not a multiple of 4 */
    EXPECT(submit(3, K1_POSR_PROSBY_BAJTY + 4, 0, 0) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(submit(5, 24, 0, 0) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_CONTEXT_ID);
    {
        struct virtio_gpu_cmd_submit s = { .hdr = { .type = VIRTIO_GPU_CMD_SUBMIT_3D, .ctx_id = 3 }, .size = 64 };
        memcpy(b, &s, sizeof s);
        powod = NULL; /* the stream longer than the command */
        EXPECT(most_polecenie(&m, b, sizeof s + 32, odp, &dl, &cz, &powod) == -1 && powod != NULL);
    }
    f.odp = K1_POSR_BLAD_POLE; /* the broker refused a request: an error reply, the fence still waits */
    EXPECT(submit(3, 24, VIRTIO_GPU_FLAG_FENCE, 0) == 1 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    f.odp = 0;
}

static void t_koniec(void)
{
    uint32_t z = f.zwolnione, zm = f.zamkniete, om = f.odmapy;
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNREF, 2) == VIRTIO_GPU_RESP_OK_NODATA && f.zwolnione == z + 1 &&
           f.odmapy == om + 1 && !most_zasob_jest(&m, 2));
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNREF, 1) == VIRTIO_GPU_RESP_OK_NODATA && f.zamkniete == zm + 1 &&
           f.zwolnione == z + 1); /* the shared memory: our memfd closed, nothing to the broker */
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNREF, 2) == VIRTIO_GPU_RESP_ERR_INVALID_RESOURCE_ID);
    EXPECT(zasob(VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE, 4) == VIRTIO_GPU_RESP_ERR_INVALID_CONTEXT_ID); /* ctx 0 */
    /* the broker gone: every 3D command fails, a fence does not wait */
    f.odp = MOST_PADL;
    EXPECT(submit(3, 24, VIRTIO_GPU_FLAG_FENCE, 0) == 0 && m.padl);
    f.odp = 0;
    EXPECT(nowy(3, 5, 9, 4096, 0) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(mapuj(4, 0x80000) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    {
        struct virtio_gpu_ctrl_hdr h = { .type = VIRTIO_GPU_CMD_RESOURCE_CREATE_3D };
        EXPECT(wykonaj(&h, sizeof h) == 0 && typ() == VIRTIO_GPU_RESP_ERR_UNSPEC); /* virgl's 3D: not offered */
        EXPECT(wykonaj(&h, sizeof h - 1) == -1);
    }
    most_reset(&m);
    EXPECT(!most_zasob_jest(&m, 4) && m.ctx[1] == 0);
}

/* 0.13.2 step 3 (ADR 0063 pkt 1, 3): the film context — the capset K1_FILMY only when the card decodes, a context with
 * it, its one shared memory, one command per SUBMIT_3D (checked: k1_kf_sprawdz), a frame's target only a buffer of the
 * card of this zone, the end of the context. */
static uint32_t film(uint32_t ctx, const struct k1_kf_polecenie *p, uint32_t n)
{
    struct virtio_gpu_cmd_submit s = { .hdr = { .type = VIRTIO_GPU_CMD_SUBMIT_3D, .flags = VIRTIO_GPU_FLAG_FENCE,
                                                .fence_id = 5, .ctx_id = ctx }, .size = n };
    memcpy(b, &s, sizeof s);
    memcpy(b + sizeof s, p, n);
    powod = NULL;
    EXPECT(most_polecenie(&m, b, sizeof s + n, odp, &dl, &cz, &powod) == 0); /* answered at once, never waits */
    return typ();
}

static void t_filmy(void)
{
    const struct k1_filmy_zbior z = { K1_FILMY_CAPSET_WERSJA, 7, 4096, 2304 };
    struct virtio_gpu_get_capset_info i = { .hdr = { .type = VIRTIO_GPU_CMD_GET_CAPSET_INFO }, .capset_index = 1 };
    struct virtio_gpu_get_capset c = { .hdr = { .type = VIRTIO_GPU_CMD_GET_CAPSET }, .capset_id = K1_FILMY_CAPSET };
    struct virtio_gpu_resp_capset_info ri;
    struct k1_filmy_zbior zz;
    struct k1_kf_polecenie p = { K1_KF_OTWORZ, 1, K1_KODEK_H264_GLOWNY, 1920, 1088, 20, 1, 0 };
    uint32_t n;
    memset(&f, 0, sizeof f);
    most_start(&m, &f_lacze, 0x1916, 7, 0x010600);
    EXPECT(most_capsety(&m) == 1); /* the card decodes nothing (yet): no capset of films, no film context */
    EXPECT(wykonaj(&i, sizeof i) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    kontekst(9, K1_FILMY_CAPSET);
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && m.ctx_filmy[1] == 0);
    most_filmy(&m, &z);
    EXPECT(most_capsety(&m) == 2 && wykonaj(&i, sizeof i) == 0);
    memcpy(&ri, odp, sizeof ri);
    EXPECT(ri.hdr.type == VIRTIO_GPU_RESP_OK_CAPSET_INFO && ri.capset_id == K1_FILMY_CAPSET && ri.capset_max_size == 16);
    i.capset_index = 2;
    EXPECT(wykonaj(&i, sizeof i) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(wykonaj(&c, sizeof c) == 0 && dl == 24 + 16 && typ() == VIRTIO_GPU_RESP_OK_CAPSET);
    memcpy(&zz, odp + 24, sizeof zz);
    EXPECT(memcmp(&zz, &z, sizeof z) == 0);
    c.capset_version = 1;
    EXPECT(wykonaj(&c, sizeof c) == 0 && typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    /* contexts: films and DRM side by side, never the same id, at most K1_KF_KONTEKSTY of films */
    kontekst(9, K1_FILMY_CAPSET);
    EXPECT(typ() == VIRTIO_GPU_RESP_OK_NODATA && m.ctx_filmy[1] == 9);
    kontekst(9, VIRTIO_GPU_CAPSET_DRM);
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && m.ctx[1] == 0);
    kontekst(3, VIRTIO_GPU_CAPSET_DRM);
    kontekst(3, K1_FILMY_CAPSET);
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && m.ctx[1] == 3);
    for (n = 10; n <= 12; n++)
        kontekst(n, K1_FILMY_CAPSET);
    EXPECT(typ() == VIRTIO_GPU_RESP_OK_NODATA);
    kontekst(13, K1_FILMY_CAPSET);
    EXPECT(typ() == VIRTIO_GPU_RESP_ERR_OUT_OF_MEMORY);
    /* a command before the shared memory: nowhere to answer */
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && f.filmy == 0);
    /* the shared memory: blob 0, mappable only, whole pages, K1_KF_WSPOLNA_MIN..MAKS, one */
    EXPECT(nowy(9, 40, 1, 16384, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(9, 40, 0, 4096, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(9, 40, 0, 16384 + 1, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(9, 40, 0, K1_KF_WSPOLNA_MAKS + 4096, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) ==
           VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(9, 40, 0, 16384, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE | VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE) ==
           VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(nowy(9, 40, 0, 16384, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == VIRTIO_GPU_RESP_OK_NODATA &&
           m.zasoby[40].rodzaj == MOST_FILMY && m.wspolna_filmow[1] == 40);
    EXPECT(nowy(9, 41, 0, 16384, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER);
    EXPECT(mapuj(40, 0x100000) == VIRTIO_GPU_RESP_OK_MAP_INFO && f.mapy == 1);
    /* commands */
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_OK_NODATA && f.filmy == 1 && f.filmy_k == 1 && f.filmy_blad == 0 &&
           f.filmy_p.numer == 1 && f.filmy_fd == -1);
    EXPECT(film(9, &p, sizeof p - 1) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && f.filmy == 1); /* not one command */
    p.typ = 9;
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && f.filmy == 2 &&
           f.filmy_blad == K1_FILMY_BLAD_PROSBA); /* the link only answers the error */
    p = (struct k1_kf_polecenie){ K1_KF_KLATKA, 1, 0, 16384 - K1_KF_PROSBA + 1, 0, 0, 2, 0 }; /* beyond the memory */
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && f.filmy_blad == K1_FILMY_BLAD_PROSBA);
    /* a frame's target: a buffer of the card of this zone (a DRM context's), its dma-buf from the broker for the command */
    EXPECT(nowy(3, 2, 5, 65536, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE | VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE) ==
           VIRTIO_GPU_RESP_OK_NODATA);
    n = f.zamkniete;
    p = (struct k1_kf_polecenie){ K1_KF_POBIERZ, 1, 0, 2, 0, 0, 3, 0 };
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_OK_NODATA && f.filmy_blad == 0 && f.filmy_fd >= 2000 &&
           f.zamkniete == n + 1 && f.bufory == 1);
    p.b = 40; /* the film context's own shared memory: not a buffer of the card */
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && f.filmy_blad == K1_FILMY_BLAD_OKNO &&
           f.filmy_fd == -1 && f.bufory == 1);
    p.b = K1_POSR_ZASOBY_MAKS + 5;
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER && f.filmy_blad == K1_FILMY_BLAD_OKNO);
    EXPECT(film(10, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER); /* another context: no shared memory */
    /* the end: the link hears it once, the context's id is nobody's, its shared memory a resource until UNREF */
    {
        struct virtio_gpu_ctrl_hdr h = { .type = VIRTIO_GPU_CMD_CTX_DESTROY, .ctx_id = 9 };
        EXPECT(wykonaj(&h, sizeof h) == 0 && typ() == VIRTIO_GPU_RESP_OK_NODATA && f.filmy_konce == 1 && m.ctx_filmy[1] == 0);
    }
    p.typ = K1_KF_ZAMKNIJ, p.a = p.b = 0;
    n = f.filmy;
    EXPECT(film(9, &p, sizeof p) == VIRTIO_GPU_RESP_ERR_INVALID_CONTEXT_ID && f.filmy == n);
    EXPECT(zasob(VIRTIO_GPU_CMD_RESOURCE_UNREF, 40) == VIRTIO_GPU_RESP_OK_NODATA && m.wspolna_filmow[1] == 0);
    most_reset(&m); /* the other three film contexts end too */
    EXPECT(f.filmy_konce == 4 && m.ctx_filmy[2] == 0 && m.ctx_filmy[4] == 0);
}

int main(void)
{
    t_filmy();
    memset(&f, 0, sizeof f);
    most_start(&m, &f_lacze, 0x1916, 7, 0x010600);
    t_capset();
    t_konteksty();
    t_zasoby();
    t_mapowanie();
    t_obraz();
    t_submit();
    t_koniec();
    memset(&f, 0, sizeof f);
    most_start(&m, &f_lacze, 0x73bf, 0xc1, 0x031b00);
    t_capset_amd();
    return K1_TEST_KONIEC("test_gpu_most");
}
