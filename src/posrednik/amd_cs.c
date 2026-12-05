/* K1 posrednik — a submission to an amdgpu card (CS_SUBMIT; 0.14.8 step 5, ADR 0079; the checks: k1_posr_amd.c). As
 * virglrenderer's amdgpu_ccmd_cs_submit (the pattern): the chunks are built anew in our memory — the IBs and the
 * dependencies copied, the buffers' list and the user fence with the buffers' handles in the guest context's own file,
 * and an out-fence K1 asks for itself (a syncobj of that file, exported as a sync_file for plot.c — the timeline
 * ring_idx of the guest). The guest's syncobjs never come here (Mesa turns them into virtio-gpu's own). A context the
 * card reset (ECANCELED): when it was guilty, fast graphics of the zone ends (T15, S39); else the guest context is told
 * its context is lost (async_error) and makes a new one. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <drm/amdgpu_drm.h>
#include <drm/drm.h>

#include "posrednik.h"

static struct drm_amdgpu_bo_list_entry bo[K1_POSR_EXEC_BUFORY_MAKS];
static struct drm_amdgpu_cs_chunk_ib ib[K1_POSR_AMD_IB_MAKS];
static struct drm_amdgpu_cs_chunk_dep zal[K1_POSR_AMD_ZALEZNOSCI_MAKS];

static int plik(uint32_t g)
{
    return FD_KARTA_GOSCIA(g);
}

/* The buffers' list in g's file: 0, or −EINVAL (a resource g cannot have). */
static int32_t lista(uint32_t g, const uint8_t *c, uint32_t dl, struct drm_amdgpu_bo_list_in *l)
{
    uint32_t n = dl / (uint32_t)sizeof(struct k1_posr_amd_bo);
    for (uint32_t i = 0; i < n; i++) {
        struct k1_posr_amd_bo b;
        memcpy(&b, c + i * sizeof b, sizeof b);
        bo[i].bo_handle = amd_uchwyt(g, b.bo_handle);
        bo[i].bo_priority = b.bo_priority;
        if (bo[i].bo_handle == 0)
            return -EINVAL;
    }
    l->operation = ~0u, l->list_handle = ~0u, l->bo_number = n;
    l->bo_info_size = sizeof bo[0], l->bo_info_ptr = (uintptr_t)bo;
    return 0;
}

/* The chunks of the request at p (checked) → `kaw`, their pointers → `wsk`; returns how many, or −EINVAL. */
static int kawalki(uint32_t g, const uint8_t *p, struct drm_amdgpu_cs_chunk *kaw, uint64_t *wsk,
                   struct drm_amdgpu_bo_list_in *l, struct drm_amdgpu_cs_chunk_fence *plot)
{
    struct k1_posr_amd_cs_submit s;
    uint32_t opisy, nib = 0, nzal = 0;
    memcpy(&s, p, sizeof s);
    opisy = (uint32_t)sizeof s + s.num_chunks * (uint32_t)sizeof(struct k1_posr_amd_opis);
    for (uint32_t i = 0; i < s.num_chunks; i++) {
        struct k1_posr_amd_opis d;
        const uint8_t *c;
        uint32_t dl;
        memcpy(&d, p + sizeof s + i * sizeof d, sizeof d);
        c = p + opisy + d.offset, dl = (uint32_t)d.length_dw * 4;
        kaw[i].chunk_id = d.chunk_id;
        if (d.chunk_id == AMDGPU_CHUNK_ID_IB) {
            memcpy(&ib[nib], c, sizeof ib[0]);
            ib[nib]._pad = 0;
            kaw[i].length_dw = sizeof ib[0] / 4, kaw[i].chunk_data = (uintptr_t)&ib[nib++];
        } else if (d.chunk_id == AMDGPU_CHUNK_ID_DEPENDENCIES) {
            memcpy(&zal[nzal], c, dl);
            kaw[i].length_dw = d.length_dw, kaw[i].chunk_data = (uintptr_t)&zal[nzal];
            nzal += dl / (uint32_t)sizeof zal[0];
        } else if (d.chunk_id == AMDGPU_CHUNK_ID_FENCE) {
            struct k1_posr_amd_plot f;
            memcpy(&f, c, sizeof f);
            plot->handle = amd_uchwyt(g, f.handle), plot->offset = f.offset;
            if (plot->handle == 0)
                return -EINVAL;
            kaw[i].length_dw = sizeof *plot / 4, kaw[i].chunk_data = (uintptr_t)plot;
        } else { /* BO_HANDLES (the checks let no other chunk through) */
            if (lista(g, c, dl, l) != 0)
                return -EINVAL;
            kaw[i].length_dw = sizeof *l / 4, kaw[i].chunk_data = (uintptr_t)l;
        }
        wsk[i] = (uintptr_t)&kaw[i];
    }
    return (int)s.num_chunks;
}

/* The submission with an out-fence; 0: the fence went to plot.c. */
static int32_t zglos(uint32_t g, const struct k1_posr_amd_cs_submit *s, struct drm_amdgpu_cs_chunk *kaw, uint64_t *wsk,
                     uint32_t n)
{
    struct drm_syncobj_create so = { 0 };
    struct drm_syncobj_destroy sd = { 0 };
    struct drm_syncobj_handle sf = { 0 };
    struct drm_amdgpu_cs_chunk_sem sem = { 0 };
    union drm_amdgpu_cs cs = { 0 };
    int32_t ret;
    if (karta_ioctl_fd(plik(g), DRM_IOCTL_SYNCOBJ_CREATE, &so) != 0)
        return -ENOMEM;
    sem.handle = so.handle;
    kaw[n].chunk_id = AMDGPU_CHUNK_ID_SYNCOBJ_OUT, kaw[n].length_dw = sizeof sem / 4;
    kaw[n].chunk_data = (uintptr_t)&sem, wsk[n] = (uintptr_t)&kaw[n];
    cs.in.ctx_id = s->ctx_id, cs.in.num_chunks = n + 1, cs.in.chunks = (uintptr_t)wsk;
    ret = -karta_ioctl_fd(plik(g), DRM_IOCTL_AMDGPU_CS, &cs);
    if (ret == 0) {
        sf.handle = so.handle, sf.flags = DRM_SYNCOBJ_HANDLE_TO_FD_FLAGS_EXPORT_SYNC_FILE, sf.fd = -1;
        if (karta_ioctl_fd(plik(g), DRM_IOCTL_SYNCOBJ_HANDLE_TO_FD, &sf) == 0 && sf.fd >= 0) {
            plot_nowy(g, s->ring_idx, sf.fd, s->ctx_id);
        } else { /* 0.16.5 (the GPU report): no sync_file (no fd left) — the batch is waited for here, so that its
                  * fence is never answered before the card finished it (an older fence of the timeline would be) */
            struct drm_syncobj_wait w = { .handles = (uintptr_t)&so.handle, .timeout_nsec = INT64_MAX,
                                          .count_handles = 1 };
            karta_ioctl_fd(plik(g), DRM_IOCTL_SYNCOBJ_WAIT, &w);
            plot_nowy(g, s->ring_idx, -1, s->ctx_id); /* -1: the timeline has nothing left to wait for */
        }
    }
    sd.handle = so.handle;
    karta_ioctl_fd(plik(g), DRM_IOCTL_SYNCOBJ_DESTROY, &sd);
    return ret;
}

int32_t amd_zgloszenie(uint32_t g, const uint8_t *p)
{
    static struct drm_amdgpu_cs_chunk kaw[K1_POSR_AMD_KAWALKI_MAKS + 1];
    static uint64_t wsk[K1_POSR_AMD_KAWALKI_MAKS + 1];
    struct drm_amdgpu_bo_list_in l = { 0 };
    struct drm_amdgpu_cs_chunk_fence plot = { 0 };
    struct k1_posr_amd_cs_submit s;
    int n;
    int32_t ret;
    memcpy(&s, p, sizeof s);
    if (amd_kontekst_goscia(g, s.ctx_id) < 0)
        return amd_blad_asynchroniczny(g), -EINVAL;
    n = kawalki(g, p, kaw, wsk, &l, &plot);
    ret = n < 0 ? n : zglos(g, &s, kaw, wsk, (uint32_t)n);
    if (ret == -ECANCELED && amd_winny(g, s.ctx_id))
        zawieszona = 1; /* T15, S39: this zone's context hung the card */
    if (ret != 0)
        amd_blad_asynchroniczny(g);
    return ret;
}
