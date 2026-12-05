/* K1 — the graphics broker for cards of the amdgpu driver (0.14.8 step 5, ADR 0079; plan 0.14.8 T12): the formats of
 * the second family of cards, beside i915 (k1_posrednik.h — the transport, the window, the shared memory, the buffers'
 * table, the limits and the messages are the same for both).
 *
 * In the zone runs Mesa's radeonsi with its "amdgpu-virtio" backend; it writes the requests of virglrenderer's amdgpu
 * bridge (src/drm/amdgpu/amdgpu_virtio_proto.h, version 1.3.0 = Mesa 26.2.6, the same file) — their layout is copied here
 * byte for byte (no code of virglrenderer in K1: the pattern, not a library). K1 accepts LESS than virglrenderer:
 *  - no RESERVE_VMID, SET_PSTATE, CS_QUERY_FENCE_STATUS (radeonsi does not send them; profiling and a blocking wait);
 *  - QUERY_INFO only for the listed queries (no sensors — a side channel —, VBIOS, RAS, the screen's CRTC, the handles of video, the user
 *    queues' areas: radeonsi uses user queues only with AMD_USERQ, and their doorbells are refused anyway);
 *  - GEM_NEW only in VRAM / GTT, with the listed flags (no VM_ALWAYS_VALID: such a buffer cannot be exported, and the
 *    VMM maps every buffer through its dma-buf — the capset says has_vm_always_valid = 0; no ENCRYPTED);
 *  - CS_SUBMIT only with IB (graphics, compute, copy — no video, no SECURE), the buffers' list, the user fence and
 *    dependencies on contexts of the same file; never the guest's syncobjs (pointers into the guest kernel) — the
 *    out-fence K1 asks for itself;
 *  - contexts at most of normal priority (the kernel would refuse more anyway: the broker has no capability).
 * The card keeps the zones apart by itself: every file of the render node has its own address space of the card (GPUVM,
 * a VMID of its own while it works). Each guest context gets its own file (nadzorca opens the render node 1 +
 * K1_POSR_GOSCIE times — fd 4 "home", fd 4 + n for guest context n): radeonsi allocates the card's addresses itself,
 * per process, as in virglrenderer (one file per virgl context). Every buffer is also imported into the home file, so
 * a resource outlives the process that made it (as with i915 — the zone's until POSR_ZWOLNIJ).
 * Every structure has a fixed layout (_Static_assert in k1_posr_amd.c; src/posrednik/amd.c checks the kernel's ones
 * against amdgpu_drm.h) and is read with memcpy. */
#ifndef K1_POSR_AMD_H
#define K1_POSR_AMD_H

#include <stddef.h>
#include <stdint.h>

#include "k1_posrednik.h"

/* --- The requests (one table). X(NAME, number (amdgpu_ccmd), the fixed part in bytes, 1: more may follow, the reply's
 * fixed part in bytes (0: no reply)). Numbers 8–10 (RESERVE_VMID, SET_PSTATE, CS_QUERY_FENCE_STATUS) are not here. */
#define K1_POSR_AMD_PROSBY(X)                                                                                  \
    X(QUERY_INFO, 1, 48, 0, 8)     /* DRM_AMDGPU_INFO: one of K1_POSR_AMD_ZAPYTANIA, its return_size after the reply */ \
    X(GEM_NEW, 2, 56, 0, 0)        /* a buffer named by the guest's blob number */                           \
    X(BO_VA_OP, 3, 64, 0, 8)       /* map / unmap a buffer at an address of the card (the guest's own file) */ \
    X(CS_SUBMIT, 4, 32, 1, 8)      /* a submission: descriptors, then the chunks */                           \
    X(SET_METADATA, 5, 40, 1, 8)   /* the buffer's tiling and metadata (≤ 256 bytes) */                        \
    X(BO_QUERY_INFO, 6, 24, 0, 320) /* the buffer's size, heap, flags, metadata */                             \
    X(CREATE_CTX, 7, 24, 0, 16)    /* a context of the card (or its end) */

#define K1_X_POSR_AMD_NR(n, nr, ...) K1_POSR_AMD_##n = nr,
enum k1_posr_amd_prosba { K1_POSR_AMD_PROSBY(K1_X_POSR_AMD_NR) };
#define K1_X_POSR_AMD_LICZ(...) +1
enum { K1_POSR_AMD_PROSBY_MAKS = 0 K1_POSR_AMD_PROSBY(K1_X_POSR_AMD_LICZ) };

/* The shared memory (amdvgpu_shmem): vdrm_shmem (seqno, rsp_mem_offset), the counter of asynchronous errors (the guest
 * treats any as a lost context — GEM_NEW, BO_VA_OP or a submission that failed), then three heaps' sizes K1 leaves 0
 * (radeonsi reads none of them). The replies start right after it (rsp_mem_offset = its size). */
struct k1_posr_amd_wspolna {
    uint32_t seqno, rsp_mem_offset;
    uint32_t async_error, pad;
    uint64_t sterty[9]; /* gtt, vram, vis_vram: amdgpu_heap_info {heap_size, heap_usage, max_allocation} */
};

/* drm_amdgpu_info (the kernel's layout: 32 bytes) — return_pointer is the guest's: never used. */
struct k1_posr_amd_info {
    uint64_t return_pointer;
    uint32_t return_size, query;
    uint32_t arg[4]; /* the union: query_hw_ip {type, ip_instance}, read_mmr_reg {dword_offset, count, instance, flags},
                      * query_fw {fw_type, ip_instance, index, _pad}, video_cap {type} */
};
struct k1_posr_amd_query_info {
    struct k1_posr_naglowek h;
    struct k1_posr_amd_info info;
};
struct k1_posr_amd_gem_new {
    struct k1_posr_naglowek h;
    uint64_t blob_id;
    uint64_t alloc_size, phys_alignment;
    uint32_t preferred_heap, pad;
    uint64_t flags;
};
struct k1_posr_amd_va_op {
    struct k1_posr_naglowek h;
    uint64_t va, vm_map_size, flags, flags2, offset;
    uint32_t res_id, op;
};
struct k1_posr_amd_cs_submit { /* + num_chunks × k1_posr_amd_opis, then the chunks (each offset from the descriptors' end) */
    struct k1_posr_naglowek h;
    uint32_t ctx_id, num_chunks, pad, ring_idx;
};
struct k1_posr_amd_opis {
    uint16_t chunk_id, length_dw;
    uint32_t offset;
};
struct k1_posr_amd_set_metadata { /* + size_metadata bytes */
    struct k1_posr_naglowek h;
    uint64_t flags, tiling_info;
    uint32_t res_id, size_metadata;
};
struct k1_posr_amd_bo_query_info {
    struct k1_posr_naglowek h;
    uint32_t res_id, pad;
};
struct k1_posr_amd_create_ctx {
    struct k1_posr_naglowek h;
    int32_t priority_id; /* create: the priority; destroy: the context's id */
    uint32_t flags;
};

/* The chunks (the kernel's layouts). */
struct k1_posr_amd_ib {          /* drm_amdgpu_cs_chunk_ib */
    uint32_t pad, flags;
    uint64_t va_start;
    uint32_t ib_bytes, ip_type, ip_instance, ring;
};
struct k1_posr_amd_zaleznosc {   /* drm_amdgpu_cs_chunk_dep */
    uint32_t ip_type, ip_instance, ring, ctx_id;
    uint64_t handle;
};
struct k1_posr_amd_plot {        /* drm_amdgpu_cs_chunk_fence: the user fence (handle: the guest's res_id) */
    uint32_t handle, offset;
};
struct k1_posr_amd_bo {          /* drm_amdgpu_bo_list_entry (bo_handle: the guest's res_id) */
    uint32_t bo_handle, bo_priority;
};

/* --- What K1 lets through (amdgpu_drm.h, Linux 7.3 — src/posrednik/amd.c checks the numbers) --------------------- */
/* The queries of QUERY_INFO radeonsi makes (ac_linux_drm.c, ac_gpu_info.c, the winsys): X(name, number). */
#define K1_POSR_AMD_ZAPYTANIA(X)                                                                          \
    X(ACCEL_WORKING, 0x00) X(HW_IP_INFO, 0x02) X(HW_IP_COUNT, 0x03) X(TIMESTAMP, 0x05) X(FW_VERSION, 0x0e) \
    X(NUM_BYTES_MOVED, 0x0f) X(VRAM_USAGE, 0x10) X(GTT_USAGE, 0x11) X(GDS_CONFIG, 0x13) X(VRAM_GTT, 0x14) \
    X(READ_MMR_REG, 0x15) X(DEV_INFO, 0x16) X(VIS_VRAM_USAGE, 0x17) X(NUM_EVICTIONS, 0x18) X(MEMORY, 0x19)  \
    X(NUM_VRAM_CPU_PAGE_FAULTS, 0x1e) X(VRAM_LOST_COUNTER, 0x1f) X(VIDEO_CAPS, 0x21) X(MAX_IBS, 0x22)       \
    X(GPUVM_FAULT, 0x23)
#define K1_X_POSR_AMD_ZAP(n, nr) K1_POSR_AMD_INFO_##n = nr,
enum { K1_POSR_AMD_ZAPYTANIA(K1_X_POSR_AMD_ZAP) };
enum {
    K1_POSR_AMD_HW_IP_MAKS = 9,       /* query_hw_ip.type: AMDGPU_HW_IP_GFX .. _VPE (AMDGPU_HW_IP_NUM − 1) */
    K1_POSR_AMD_MMR_MAKS = 128,       /* read_mmr_reg.count (the kernel's own limit; the registers — its allow list) */
    K1_POSR_AMD_FW_MAKS = 0x1c,       /* query_fw.fw_type: AMDGPU_INFO_FW_VCE .. _VPE */
    K1_POSR_AMD_INSTANCJA_MAKS = 15,  /* ip_instance, query_fw.index (the kernel checks the real ones) */
    K1_POSR_AMD_SKRZYNIA_MAKS = 1,    /* video_cap.type: DECODE, ENCODE */

    K1_POSR_AMD_DOMENY = 0x2 | 0x4,   /* AMDGPU_GEM_DOMAIN_GTT | _VRAM */
    K1_POSR_AMD_DOMENA_OA = 0x20,     /* …or OA alone: radeonsi's GDS OA of transform feedback on GFX11 (a few units of
                                       * the card's own counter, no memory) */
    K1_POSR_AMD_OA_MAKS = 16,
    /* GEM_NEW flags: CPU_ACCESS_REQUIRED, NO_CPU_ACCESS, CPU_GTT_USWC, VRAM_CLEARED, VRAM_CONTIGUOUS, EXPLICIT_SYNC,
     * VRAM_WIPE_ON_RELEASE, DISCARDABLE, GFX12_DCC — not VM_ALWAYS_VALID (6), ENCRYPTED (10), PREEMPTIBLE (11, KFD),
     * the coherent / uncached ones of the compute cards (13–15) */
    K1_POSR_AMD_GEM_FLAGI = 1 << 0 | 1 << 1 | 1 << 2 | 1 << 3 | 1 << 5 | 1 << 7 | 1 << 9 | 1 << 12 | 1 << 16,
    K1_POSR_AMD_WYROWNANIE_MAKS = 1 << 30, /* phys_alignment: a power of 2, at most 1 GiB (0: the default) */

    K1_POSR_AMD_VA_MAP = 1, K1_POSR_AMD_VA_UNMAP = 2, K1_POSR_AMD_VA_CLEAR = 3, K1_POSR_AMD_VA_REPLACE = 4,
    /* BO_VA_OP flags: DELAY_UPDATE, READABLE, WRITEABLE, EXECUTABLE, PRT, MTYPE (4 bits), NOALLOC — the kernel's list */
    K1_POSR_AMD_VA_FLAGI = 1 << 0 | 1 << 1 | 1 << 2 | 1 << 3 | 1 << 4 | 0xf << 5 | 1 << 9,
    K1_POSR_AMD_VA_PRT = 1 << 4,
    K1_POSR_AMD_VA_RZADKI = 1,        /* flags2: AMDGPU_CCMD_BO_VA_OP_SPARSE_BO — no buffer (res_id 0), only PRT */
    K1_POSR_AMD_STRONA = 4096,        /* va, offset, size: whole pages of the card (AMDGPU_GPU_PAGE_SIZE) */

    K1_POSR_AMD_KAWALKI_MAKS = 128,   /* chunks of one submission (0.16.5: as virglrenderer's MAX_NUM_CHUNKS) */
    K1_POSR_AMD_CHUNK_IB = 0x01, K1_POSR_AMD_CHUNK_FENCE = 0x02, K1_POSR_AMD_CHUNK_ZALEZNOSCI = 0x03,
    K1_POSR_AMD_CHUNK_BO = 0x06,
    K1_POSR_AMD_IB_MAKS = 16,         /* IB chunks of one submission (the kernel: AMDGPU_INFO_MAX_IBS per ring type) */
    K1_POSR_AMD_ZALEZNOSCI_MAKS = 64, /* dependencies of one submission */
    /* the IB's engines: GFX, COMPUTE, DMA (SDMA) — never the video engines (not in this step) */
    K1_POSR_AMD_IP_MAKS = 2,
    /* IB flags: CE, PREAMBLE, PREEMPT, TC_WB_NOT_INVALIDATE, RESET_GDS_MAX_WAVE_ID, EMIT_MEM_SYNC — not SECURE (5) */
    K1_POSR_AMD_IB_FLAGI = 1 << 0 | 1 << 1 | 1 << 2 | 1 << 3 | 1 << 4 | 1 << 6,
    K1_POSR_AMD_PIERSCIEN_MAKS = 64,  /* ring_idx 1..64 (the guest's timelines; 0 is the host CPU's) */
    K1_POSR_AMD_BO_PRIORYTET_MAKS = 32, /* AMDGPU_BO_LIST_MAX_PRIORITY */

    K1_POSR_AMD_CTX_KONIEC = 1,       /* CREATE_CTX flags: AMDGPU_CCMD_CREATE_CTX_DESTROY */
    K1_POSR_AMD_PRIORYTET_MIN = -1023, /* AMDGPU_CTX_PRIORITY_VERY_LOW .. _NORMAL (0) */
    K1_POSR_AMD_METADANE_MAKS = 256,  /* umd_metadata: 64 words */
};

/* Does query q read the union of drm_amdgpu_info (its arguments)? Elsewhere the broker passes zeros. 1 / 0. */
int k1_posr_amd_argumenty(uint32_t q);

/* The check of one request (the header and every field that needs no state): the same contract as k1_posr_sprawdz. */
int k1_posr_amd_sprawdz(const uint8_t *p, size_t n, uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok);

/* The capset DRM for a guest of an amdgpu card (Mesa's virgl_renderer_capset_drm built with ENABLE_DRM_AMDGPU — the
 * layout the zone's Mesa reads: 592 bytes; libdrm's amdgpu_buffer_size_alignments and amdgpu_gpu_info stay 0, radeonsi
 * reads only address32_hi, has_vm_always_valid and marketing_name). */
#define K1_POSR_AMD_CAPSET 592u
#define K1_POSR_AMD_CAPSET_ADRES32 24u    /* address32_hi */
#define K1_POSR_AMD_CAPSET_NAZWA 464u     /* marketing_name[128] */
#define K1_POSR_AMD_NAZWA "AMD Radeon Graphics"

/* The upper 32 bits of the card's addresses radeonsi gives its 32-bit buffers (libdrm amdgpu_query_sw_info
 * amdgpu_sw_info_address32_hi, from DEV_INFO's address ranges). */
uint32_t k1_posr_amd_adres32(uint64_t va_max, uint64_t high_va_offset, uint64_t high_va_max);

#endif
