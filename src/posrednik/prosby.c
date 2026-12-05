/* K1 posrednik — the stream of requests of the bridge, and the family i915 (0.10.9 step 5; the rules: k1_posrednik.h,
 * the checks: k1_posrednik.c; the family amdgpu: amd.c, 0.14.8 step 5).
 * A stream from the window is copied first, then each request is checked and only then done — as in virglrenderer's
 * i915 bridge (src/drm/i915/i915_ccmd.c, the pattern), but every argument the kernel reads is built here from checked
 * fields: the guest's pointers are never used, its resource numbers become the card's handles, its extensions are linked
 * anew. A refusal of the kernel goes back to the guest in the reply (ret = errno), as there. A reply is built in our
 * memory and copied into the shared memory at its place, at most the size the guest gave it there (vdrm_ccmd_rsp). */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <drm/i915_drm.h>

#include "k1_log.h"
#include "posrednik.h"

/* The kernel's layouts are those of the protocol (k1_posrednik.h) — the checks read one, the card gets the other. */
_Static_assert(sizeof(struct drm_i915_gem_exec_object2) == sizeof(struct k1_posr_obiekt_exec), "exec_object2");
_Static_assert(sizeof(struct drm_i915_gem_context_param) == sizeof(struct k1_posr_param), "context_param");
_Static_assert(sizeof(struct i915_engine_class_instance) == sizeof(struct k1_posr_silnik), "engine_class_instance");
_Static_assert(sizeof(struct drm_i915_gem_memory_class_instance) == sizeof(struct k1_posr_region), "memory_class");
_Static_assert(sizeof(struct drm_i915_gem_create_ext_set_pat) == sizeof(struct k1_posr_pat), "create_ext_set_pat");
#define X_IOC(n, nr, kier, rozmiar, uchwyt) _Static_assert(K1_POSR_IOCTL_##n == DRM_IOCTL_I915_##n, #n);
K1_POSR_IOCTLE(X_IOC)
_Static_assert(I915_PARAM_HAS_CONTEXT_FREQ_HINT == K1_POSR_PARAM_MAKS, "K1_POSR_PARAM_MAKS");
_Static_assert(I915_CONTEXT_PARAM_ENGINES == K1_POSR_PARAM_ENGINES && I915_CONTEXT_PARAM_VM == K1_POSR_PARAM_VM &&
                   I915_CONTEXT_PARAM_PRIORITY == K1_POSR_PARAM_PRIORITY && I915_EXEC_FENCE_OUT == K1_POSR_EXEC_FENCE_OUT &&
                   I915_EXEC_RING_MASK == K1_POSR_EXEC_PIERSCIEN && I915_MMAP_OFFSET_FIXED == K1_POSR_MMAP_MAKS &&
                   I915_CONTEXT_MIN_USER_PRIORITY == K1_POSR_PRIORYTET_MIN && I915_GEM_CREATE_EXT_SET_PAT == K1_POSR_EXT_PAT &&
                   I915_CONTEXT_PARAM_PROTECTED_CONTENT == K1_POSR_PARAM_PROTECTED,
               "k1_posrednik.h: wartości z i915_drm.h");

static uint8_t *strumien;                     /* our copy of the stream */
uint8_t posr_odp[16 + K1_POSR_QUERY_MAKS];    /* the reply being built */
static struct drm_i915_gem_exec_object2 bufory[K1_POSR_EXEC_BUFORY_MAKS];
static uint32_t konteksty, przestrzenie;      /* T15: a zone's contexts and address spaces are limited */
uint32_t posr_biezacy;                        /* the guest context of the stream being done (step 6) */
uint32_t posr_odrzucona;                      /* the request (cmd) of the last stream's first refusal (for the log) */
/* whose (the guest context) is each context and address space of the card: destroyed when it ends */
static uint8_t wlasciciel_ctx[K1_POSR_ID_MAKS], wlasciciel_vm[K1_POSR_ID_MAKS];

void posr_zapisz32(volatile uint8_t *gdzie, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        gdzie[i] = (uint8_t)(v >> (8 * i)); /* native order: little-endian (x86-64) */
}

/* 0.16.5 (the GPU report P1, S4): a word the guest reads while the broker works — the last request done (seqno), the
 * banned contexts, amdgpu's async_error — goes in one store (release: what came before it, the reply, is seen first),
 * never byte by byte (a guest could read a half-written seqno and take a request for done). Its place is aligned:
 * the shared memory is mapped from a page, the words sit at offsets 0, 8 (k1_posr_amd_wspolna, i915_shmem). */
void posr_zapisz32_naraz(volatile uint8_t *gdzie, uint32_t v)
{
    __atomic_store_n((volatile uint32_t *)(volatile void *)gdzie, v, __ATOMIC_RELEASE);
}

uint32_t posr_czytaj32(const volatile uint8_t *skad)
{
    return (uint32_t)skad[0] | (uint32_t)skad[1] << 8 | (uint32_t)skad[2] << 16 | (uint32_t)skad[3] << 24;
}

/* The reply into the shared memory at its place: at most what the guest's `len` there allows (it may be smaller). */
void posr_odpowiedz(const struct k1_posr_prosba_ok *ok)
{
    volatile uint8_t *cel = wspolna[posr_biezacy] + rodzina->naglowek + ok->rsp_off;
    uint32_t n = posr_czytaj32(cel);
    n = n < ok->odp ? n : ok->odp;
    posr_zapisz32(posr_odp, n);
    for (uint32_t i = 4; i < n; i++)
        cel[i] = posr_odp[i];
    posr_zapisz32(cel, n);
}

/* Bit ctx of the banned mask in the shared memory of the guest context that made ctx: set (ban) or cleared. */
static void maska(uint32_t ctx, int ban)
{
    volatile uint8_t *w = ctx < 64 ? wspolna[wlasciciel_ctx[ctx]] : NULL;
    volatile uint64_t *m;
    if (w == NULL)
        return;
    m = (volatile uint64_t *)(volatile void *)(w + 8); /* one store (0.16.5, S4): as posr_zapisz32_naraz */
    if (ban)
        __atomic_fetch_or(m, 1ull << ctx, __ATOMIC_RELEASE);
    else
        __atomic_fetch_and(m, ~(1ull << ctx), __ATOMIC_RELEASE);
}

static void ban(uint32_t g, uint32_t ctx)
{
    (void)g; /* the context's own guest context holds its bit */
    maska(ctx, 1);
}

/* A new context or address space `id` of the current guest context: 0, or ENOSPC when K1 cannot follow its number (it
 * is destroyed at once — the card gives the lowest free number, so this never happens with honest limits). */
static int32_t nowy_id(uint8_t *wlasciciele, uint32_t id, unsigned long zniszcz)
{
    if (id < K1_POSR_ID_MAKS) {
        wlasciciele[id] = (uint8_t)posr_biezacy;
        return 0;
    }
    if (zniszcz == DRM_IOCTL_I915_GEM_CONTEXT_DESTROY) {
        struct drm_i915_gem_context_destroy d = { .ctx_id = id };
        silnik->ioctl(zniszcz, &d);
    } else {
        struct drm_i915_gem_vm_control v = { .vm_id = id };
        silnik->ioctl(zniszcz, &v);
    }
    return ENOSPC;
}

static void i915_gosc_koniec(uint32_t g)
{
    for (uint32_t id = 0; id < K1_POSR_ID_MAKS; id++) {
        if (wlasciciel_ctx[id] == g) {
            struct drm_i915_gem_context_destroy d = { .ctx_id = id };
            maska(id, 0);
            silnik->ioctl(DRM_IOCTL_I915_GEM_CONTEXT_DESTROY, &d);
            wlasciciel_ctx[id] = 0;
            konteksty -= konteksty > 0;
        }
        if (wlasciciel_vm[id] == g) {
            struct drm_i915_gem_vm_control v = { .vm_id = id };
            silnik->ioctl(DRM_IOCTL_I915_GEM_VM_DESTROY, &v);
            wlasciciel_vm[id] = 0;
            przestrzenie -= przestrzenie > 0;
        }
    }
}

static int32_t ioctl_prosty(const struct k1_posr_prosba_ok *ok, const uint8_t *p)
{
    uint8_t arg[K1_POSR_IOCTL_ARG_MAKS];
    uint32_t n = k1_posr_ioctl_rozmiar(ok->ioctl), res = 0;
    int32_t ret;
    memcpy(arg, p + sizeof(struct k1_posr_ioctl), n);
    if (ok->uchwyt) { /* the guest's resource → the card's handle */
        struct k1_posr_obiekt *o;
        memcpy(&res, arg, 4);
        o = k1_posr_ob(&obiekty, res);
        if (o == NULL)
            return EINVAL;
        memcpy(arg, &o->uchwyt, 4);
    }
    if ((ok->ioctl == K1_POSR_IOCTL_GEM_CONTEXT_CREATE && konteksty >= K1_POSR_KONTEKSTY_MAKS) ||
        (ok->ioctl == K1_POSR_IOCTL_GEM_VM_CREATE && przestrzenie >= K1_POSR_VM_MAKS))
        return ENOSPC;
    ret = silnik->ioctl(ok->ioctl, arg);
    if (ret == 0) {
        uint32_t id;
        memcpy(&id, ok->ioctl == K1_POSR_IOCTL_GEM_VM_CREATE || ok->ioctl == K1_POSR_IOCTL_GEM_VM_DESTROY ? arg + 12 : arg,
               4);
        if (ok->ioctl == K1_POSR_IOCTL_GEM_CONTEXT_CREATE && (ret = nowy_id(wlasciciel_ctx, id,
                                                                            DRM_IOCTL_I915_GEM_CONTEXT_DESTROY)) == 0)
            konteksty++;
        if (ok->ioctl == K1_POSR_IOCTL_GEM_VM_CREATE &&
            (ret = nowy_id(wlasciciel_vm, id, DRM_IOCTL_I915_GEM_VM_DESTROY)) == 0)
            przestrzenie++;
        if (ok->ioctl == K1_POSR_IOCTL_GEM_CONTEXT_DESTROY) {
            konteksty -= konteksty > 0;
            maska(id, 0);
            if (id < K1_POSR_ID_MAKS)
                wlasciciel_ctx[id] = 0;
        }
        if (ok->ioctl == K1_POSR_IOCTL_GEM_VM_DESTROY) {
            przestrzenie -= przestrzenie > 0;
            if (id < K1_POSR_ID_MAKS)
                wlasciciel_vm[id] = 0;
        }
    }
    if (ok->uchwyt)
        memcpy(arg, &res, 4); /* the card's handle never goes back to the guest */
    if (ok->odp > 8)
        memcpy(posr_odp + 8, arg, n);
    return ret;
}

static int32_t getparam(const uint8_t *p)
{
    struct k1_posr_getparam g;
    int wartosc = -1;
    struct drm_i915_getparam gp = { 0 };
    int32_t ret;
    memcpy(&g, p, sizeof g);
    gp.param = (int)g.param, gp.value = &wartosc;
    ret = silnik->ioctl(DRM_IOCTL_I915_GETPARAM, &gp);
    if (g.param == I915_PARAM_MMAP_GTT_VERSION && wartosc >= 5)
        wartosc = 4; /* virtio-gpu maps no part of a buffer (virglrenderer: the same) */
    memcpy(posr_odp + 12, &wartosc, 4);
    return ret;
}

static int32_t query(const uint8_t *p)
{
    struct k1_posr_query q;
    struct drm_i915_query_item item = { 0 };
    struct drm_i915_query zapytanie = { 0 };
    int32_t ret;
    memcpy(&q, p, sizeof q);
    item.query_id = q.query_id, item.length = (int32_t)q.length, item.flags = q.flags;
    item.data_ptr = q.length ? (uintptr_t)(posr_odp + 16) : 0;
    zapytanie.num_items = 1, zapytanie.items_ptr = (uintptr_t)&item;
    ret = silnik->ioctl(DRM_IOCTL_I915_QUERY, &zapytanie);
    memcpy(posr_odp + 12, &item.length, 4);
    return ret;
}

/* GEM_CREATE and GEM_CREATE_EXT: T14 — refused before the card is asked when the zone's buffers would take more. */
static int nowy_bufor(const uint8_t *p, int ext)
{
    struct k1_posr_gem_create_ext c = { 0 };
    struct k1_posr_regiony r = { 0 };
    struct drm_i915_gem_memory_class_instance regiony[K1_POSR_REGIONY_MAKS];
    struct drm_i915_gem_create_ext_memory_regions mr = { 0 };
    struct drm_i915_gem_create_ext_set_pat pat = { 0 };
    struct drm_i915_gem_create_ext n = { 0 };
    uint8_t mapa = K1_POSR_MAPA_CACHED;
    int w;
    memcpy(&c, p, ext ? sizeof c : sizeof(struct k1_posr_gem_create));
    if (!ext)
        c.gem_flags = 0, c.ext_size = 0;
    w = k1_posr_ob_moze(&obiekty, posr_biezacy, c.blob_id, c.size);
    if (w != 0)
        return w;
    n.size = c.size, n.flags = c.gem_flags;
    if (c.ext_size != 0) {
        memcpy(&r, p + sizeof c, sizeof r);
        memcpy(regiony, p + sizeof c + sizeof r, r.num_regions * sizeof regiony[0]);
        mr.base.name = I915_GEM_CREATE_EXT_MEMORY_REGIONS;
        mr.num_regions = r.num_regions, mr.regions = (uintptr_t)regiony;
        n.extensions = (uintptr_t)&mr;
        for (uint32_t i = 0; i < r.num_regions; i++)
            if (regiony[i].memory_class == I915_MEMORY_CLASS_DEVICE)
                mapa = K1_POSR_MAPA_WC;
        if (c.ext_size > sizeof r + r.num_regions * sizeof regiony[0]) { /* "PAT" after them (checked) */
            struct k1_posr_pat t;
            memcpy(&t, p + sizeof c + sizeof r + r.num_regions * sizeof regiony[0], sizeof t);
            pat.base.name = I915_GEM_CREATE_EXT_SET_PAT, pat.pat_index = t.pat_index;
            mr.base.next_extension = (uintptr_t)&pat;
        }
    }
    if (silnik->ioctl(DRM_IOCTL_I915_GEM_CREATE_EXT, &n) != 0)
        return K1_POSR_BLAD_KARTA; /* the bridge has no reply for it: the stream stops (virglrenderer: the same) */
    w = k1_posr_ob_dodaj(&obiekty, posr_biezacy, c.blob_id, n.handle, c.size, mapa);
    if (w != 0) {
        struct drm_gem_close z = { .handle = n.handle };
        silnik->ioctl(DRM_IOCTL_GEM_CLOSE, &z);
    }
    return w;
}

/* KONTEKST: the parameters linked anew; ENGINES' engines out of our copy. */
static int32_t kontekst(const uint8_t *p, uint32_t len)
{
    static struct drm_i915_gem_context_create_ext_setparam param[K1_POSR_PARAMY_MAKS];
    static uint8_t silniki[K1_POSR_PARAMY_MAKS][8 + K1_POSR_SILNIKI_MAKS * 4];
    struct k1_posr_kontekst k;
    struct drm_i915_gem_context_create_ext c = { 0 };
    uint32_t o = sizeof k, i = 0;
    int32_t ret;
    memcpy(&k, p, sizeof k);
    memset(param, 0, sizeof param);
    for (; o < len; i++) {
        struct k1_posr_setparam s;
        memcpy(&s, p + o, sizeof s);
        o += sizeof s;
        param[i].base.name = I915_CONTEXT_CREATE_EXT_SETPARAM;
        param[i].param.param = s.param.param, param[i].param.size = s.param.size, param[i].param.value = s.param.value;
        if (s.param.size != 0) { /* ENGINES (checked: the only one with a size) */
            memcpy(silniki[i], p + o, s.param.size);
            param[i].param.value = (uintptr_t)silniki[i];
            o += s.param.size;
        }
        if (i > 0)
            param[i - 1].base.next_extension = (uintptr_t)&param[i];
    }
    if (konteksty >= K1_POSR_KONTEKSTY_MAKS)
        return ENOSPC;
    c.flags = k.flags, c.extensions = i > 0 ? (uintptr_t)&param[0] : 0;
    ret = silnik->ioctl(DRM_IOCTL_I915_GEM_CONTEXT_CREATE_EXT, &c);
    if (ret == 0 && (ret = nowy_id(wlasciciel_ctx, c.ctx_id, DRM_IOCTL_I915_GEM_CONTEXT_DESTROY)) == 0)
        konteksty++;
    memcpy(posr_odp + 12, &c.ctx_id, 4);
    return ret;
}

static int32_t execbuffer(const uint8_t *p)
{
    struct k1_posr_execbuffer e;
    struct drm_i915_gem_execbuffer2 x = { 0 };
    int32_t ret;
    memcpy(&e, p, sizeof e);
    memcpy(bufory, p + sizeof e, e.buffer_count * sizeof bufory[0]);
    for (uint32_t i = 0; i < e.buffer_count; i++) {
        struct k1_posr_obiekt *o = k1_posr_ob(&obiekty, bufory[i].handle);
        if (o == NULL)
            return EINVAL;
        bufory[i].handle = o->uchwyt, bufory[i].relocs_ptr = 0;
    }
    x.buffers_ptr = (uintptr_t)bufory, x.buffer_count = e.buffer_count;
    x.batch_start_offset = e.batch_start_offset, x.batch_len = e.batch_len;
    x.flags = e.flags | I915_EXEC_FENCE_OUT, x.rsvd1 = e.context_id;
    ret = silnik->ioctl(DRM_IOCTL_I915_GEM_EXECBUFFER2_WR, &x);
    if (ret == 0)
        plot_nowy(posr_biezacy, 1 + (uint32_t)(e.flags & I915_EXEC_RING_MASK), (int)(int32_t)(x.rsvd2 >> 32),
                  (uint32_t)e.context_id);
    if (ret == EIO) { /* T15, S39: the context was banned after it hung the card — fast graphics of this zone ends */
        ban(posr_biezacy, (uint32_t)e.context_id);
        zawieszona = 1;
    }
    return ret;
}

static void mmap_mode(const uint8_t *p)
{
    struct k1_posr_mmap_mode m;
    struct k1_posr_obiekt *o;
    memcpy(&m, p, sizeof m);
    o = k1_posr_ob(&obiekty, m.res_id);
    if (o != NULL) /* unknown: nothing (virglrenderer: the same) */
        o->mapa = m.flags == I915_MMAP_OFFSET_WB ? K1_POSR_MAPA_CACHED
                  : m.flags == I915_MMAP_OFFSET_UC ? K1_POSR_MAPA_UNCACHED
                                                   : K1_POSR_MAPA_WC;
}

static int32_t busy(const uint8_t *p)
{
    struct k1_posr_busy b;
    struct drm_i915_gem_busy x = { 0 };
    struct k1_posr_obiekt *o;
    int32_t ret;
    memcpy(&b, p, sizeof b);
    o = k1_posr_ob(&obiekty, b.res_id);
    if (o == NULL)
        return EINVAL;
    x.handle = o->uchwyt;
    ret = silnik->ioctl(DRM_IOCTL_I915_GEM_BUSY, &x);
    memcpy(posr_odp + 12, &x.busy, 4);
    return ret;
}

/* Did context ctx hang the card (it was guilty in a reset)? */
static int winny(uint32_t g, uint32_t ctx)
{
    struct drm_i915_reset_stats s = { .ctx_id = ctx };
    (void)g;
    return silnik->ioctl(DRM_IOCTL_I915_GET_RESET_STATS, &s) == 0 && s.batch_active > 0;
}

/* Where `ret` is in a reply: after the header (4 bytes) — at 4 for IOCTL and EXECBUFFER, after a pad at 8 for the others. */
static uint32_t miejsce_ret(uint32_t cmd)
{
    return cmd == K1_POSR_IOCTL || cmd == K1_POSR_EXECBUFFER ? 4 : 8;
}

/* A refusal in the reply (its fixed part up to `ret`): EINVAL, as the kernel refuses an ioctl (i915: ret = errno). */
static uint32_t odmowa_i915(uint32_t cmd)
{
    int32_t ret = EINVAL;
    uint32_t m = miejsce_ret(cmd);
    memset(posr_odp, 0, m + 4);
    memcpy(posr_odp + m, &ret, 4);
    return m + 4;
}

/* One checked request: 0 (its reply, if any, written) or K1_POSR_BLAD_*. */
static int wykonaj(const struct k1_posr_prosba_ok *ok, const uint8_t *p)
{
    int32_t ret = 0;
    memset(posr_odp, 0, ok->odp);
    switch (ok->cmd) {
    case K1_POSR_IOCTL:
        ret = ioctl_prosty(ok, p);
        break;
    case K1_POSR_GETPARAM:
        ret = getparam(p);
        break;
    case K1_POSR_QUERY:
        ret = query(p);
        break;
    case K1_POSR_GEM_CREATE:
    case K1_POSR_GEM_CREATE_EXT:
        return nowy_bufor(p, ok->cmd == K1_POSR_GEM_CREATE_EXT);
    case K1_POSR_KONTEKST:
        ret = kontekst(p, ok->len);
        break;
    case K1_POSR_EXECBUFFER:
        ret = execbuffer(p);
        break;
    case K1_POSR_MMAP_MODE:
        mmap_mode(p);
        return 0;
    default: /* BUSY */
        ret = busy(p);
        break;
    }
    memcpy(posr_odp + miejsce_ret(ok->cmd), &ret, 4);
    posr_odpowiedz(ok);
    return 0;
}

static void zwolnij(uint32_t res)
{
    (void)res; /* the handle in fd 4 is all there is */
}

const struct rodzina rodzina_i915 = { "i915", sizeof(struct k1_posr_wspolna), k1_posr_sprawdz, wykonaj, odmowa_i915,
                                      i915_gosc_koniec, zwolnij, winny, ban };

void posr_gosc_koniec(uint32_t g)
{
    uint32_t u;
    rodzina->gosc_koniec(g);
    while ((u = k1_posr_ob_usun_czekajacy(&obiekty, g)) != 0) {
        struct drm_gem_close z = { .handle = u };
        silnik->ioctl(DRM_IOCTL_GEM_CLOSE, &z);
    }
}

/* A refused request whose header is sound (nothing of it was done): the guest gets the kernel's kind of answer — the
 * family's refusal (EINVAL) in the fixed part of the reply, if the request has one and it fits — and the caller writes
 * its seqno and goes on with the next request. 0.15.5 left a refusal unanswered: Mesa waits for every request with a
 * reply, so the zone's program (Firefox) waited for ever. */
static void odmowa(const struct k1_posr_prosba_ok *ok, uint32_t gosc, uint32_t miejsce)
{
    struct k1_posr_prosba_ok o = *ok;
    if (ok->odp == 0 || wspolna[gosc] == NULL)
        return;
    o.odp = rodzina->odmowa(ok->cmd);
    if (ok->rsp_off <= miejsce && o.odp <= miejsce - ok->rsp_off)
        posr_odpowiedz(&o);
}

int posr_prosby(const volatile uint8_t *okno, uint32_t dl, uint32_t gosc, int32_t *zrobione)
{
    uint32_t o = 0;
    int pierwszy = 0; /* the first refusal: the answer to the whole stream */
    posr_biezacy = gosc; /* checked: 1..K1_POSR_GOSCIE */
    if (strumien == NULL && (strumien = malloc(K1_POSR_PROSBY_BAJTY)) == NULL)
        return K1_POSR_BLAD_PAMIEC;
    /* first a copy: the client may change the window while we look. One memcpy (0.15.5, audit #7: it was a loop of
     * volatile bytes — one load per byte for every request): every byte is still read once, and only the copy is
     * checked and used. */
    memcpy(strumien, (const void *)(uintptr_t)okno, dl);
    while (o < dl) {
        struct k1_posr_prosba_ok ok;
        uint32_t miejsce = wspolna[gosc] != NULL ? wspolna_rozmiar[gosc] - rodzina->naglowek : 0;
        int r = rodzina->sprawdz(strumien + o, dl - o, miejsce, &ok);
        if (r == 0)
            r = rodzina->wykonaj(&ok, strumien + o);
        if (r != 0 && ok.len == 0)
            return r; /* the header itself is wrong: where the next request starts is not known */
        if (r != 0)
            odmowa(&ok, gosc, miejsce);
        if (r != 0 && pierwszy == 0)
            pierwszy = r, posr_odrzucona = ok.cmd;
        if (wspolna[gosc] != NULL)
            posr_zapisz32_naraz(wspolna[gosc], ok.seqno); /* the last request done (or answered with a refusal) */
        o += ok.len;
        *zrobione += r == 0;
        if (zawieszona)
            break;
    }
    return pierwszy;
}
