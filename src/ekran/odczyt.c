/* K1 ekran — a row of a zone's buffer of the card read by the processor (0.18.1; odczyt.h). The memory of an amdgpu
 * buffer (VRAM through the BAR, or the GTT with USWC — what radeonsi asks for the browser's window) is write-combined for
 * the processor: not cached, so every plain load goes to the memory alone and waits for it. Streaming loads (SSE4.1
 * MOVNTDQA) take a whole line of 64 bytes at once into the processor's streaming buffer — the way the kernel reads such
 * memory (drm_memcpy_from_wc). The row goes into our own cached copy first, then into the scene, opaque. Only aligned
 * 16-byte blocks are read: the first and the last stay inside the mapping (it starts and ends on a page). Without SSE4.1
 * (or another card: i915, the test broker's memfd — cached memory) the plain loop. Pure: host test test_odczyt. */
#include <cpuid.h>
#include <smmintrin.h>
#include <stdint.h>

#include "odczyt.h"

static int sse41 = -1;

static int jest_sse41(void)
{
    unsigned a, b, c, d;
    if (sse41 < 0)
        sse41 = __get_cpuid(1, &a, &b, &c, &d) && (c & bit_SSE4_1) != 0;
    return sse41;
}

/* n bytes from z (both multiples of 16, z aligned) into d (aligned) with streaming loads. */
__attribute__((target("sse4.1"))) static void strumien(uint8_t *d, uintptr_t z, size_t n)
{
    size_t i = 0;
    for (; i + 64 <= n; i += 64) {
        __m128i a = _mm_stream_load_si128((__m128i *)(z + i)), b = _mm_stream_load_si128((__m128i *)(z + i + 16)),
                c = _mm_stream_load_si128((__m128i *)(z + i + 32)), e = _mm_stream_load_si128((__m128i *)(z + i + 48));
        _mm_store_si128((__m128i *)(void *)(d + i), a);
        _mm_store_si128((__m128i *)(void *)(d + i + 16), b);
        _mm_store_si128((__m128i *)(void *)(d + i + 32), c);
        _mm_store_si128((__m128i *)(void *)(d + i + 48), e);
    }
    for (; i < n; i += 16)
        _mm_store_si128((__m128i *)(void *)(d + i), _mm_stream_load_si128((__m128i *)(z + i)));
}

void odczyt_wiersza(uint32_t *d, const uint32_t *z, int32_t n, int strumieniem)
{
    static uint8_t kopia[K1_ODCZYT_MAKS * 4 + 32] __attribute__((aligned(16)));
    const uint32_t *w = z;
    int32_t x;
    if (strumieniem && n > 0 && n <= K1_ODCZYT_MAKS && jest_sse41()) {
        uintptr_t od = (uintptr_t)z & ~(uintptr_t)15, do_ = ((uintptr_t)(z + n) + 15u) & ~(uintptr_t)15;
        strumien(kopia, od, (size_t)(do_ - od));
        w = (const uint32_t *)(const void *)(kopia + ((uintptr_t)z - od));
    }
    for (x = 0; x < n; x++)
        d[x] = w[x] & 0xffffffu;
}
