/* Native game-module headers and guest heap allocation/free/realloc.
 * Part of linux_runtime.c; included there in its original position. */
#include "native_mad1moves.h"
static volatile int g_wp_armed, g_wp_hits;
static u32 g_wp_lo, g_wp_hi;   /* watched byte range, 0 = unset */
static pthread_mutex_t g_heap_mu = PTHREAD_MUTEX_INITIALIZER;
/* Guest heap blocks carry a 16-byte header so realloc/size/free can work.
 * Guest code only ever sees the pointer past the header. A bump allocator is
 * enough for bring-up: blocks are never reused, and a freed block is marked
 * dead so a double free or use-after-free is detectable rather than silent. */
#define GUEST_HDR 16u
#define GUEST_HEAP_MAGIC 0x4d324841u   /* 'M2HA' */
#define GUEST_HEAP_DEAD  0x4d324844u   /* 'M2HD' */
static u32 g_cur_guest_eip;
static volatile u64 g_heap_dead_bytes;
static void on_crash_signal(int sig, siginfo_t *si, void *ctx);
#define MAD2_ALLOC_RING 512
static struct { u32 addr, size, eip; } g_alloc_ring[MAD2_ALLOC_RING];
static unsigned g_alloc_n;
/* Size classes: 16-byte steps up to 1 KB, then 8 steps per doubling (<= ~12% rounding). Header: +0 magic, +4 requested size
 * (16-rounded, what HeapSize reports), +8 capacity (class size), +12 next-free link while the block sits in a bin.
 * Freed blocks go to their class bin and are reused (zeroed) by later allocations; the old bump-only heap never reused
 * anything, so a few level loads (~150-200 MB freed each) exhausted the 1.75 GB window: HeapAlloc then returned NULL,
 * FMOD could not open its music stream, and cutscenes waiting on sound skipped. MAD2_HEAP_NOREUSE=1 = old behaviour. */
#define GUEST_NBINS 256
static u32 g_heap_bin[GUEST_NBINS];
static u32 g_heap_top = 0x80000000u;
#ifdef MAD2_NATIVE32
#ifdef _WIN32
#define GUEST_HEAP_LIMIT g_heap_limit
#else
#define GUEST_HEAP_LIMIT 0xc0000000u   /* native32_map("guest heap") is only 1 GB; never hand out addresses past it */
#endif
#else
#define GUEST_HEAP_LIMIT 0xf0000000u
#endif
static void guest_size_class(u32 n, u32 *cap, u32 *idx) {
    if (n <= 1024u) { *cap = n; *idx = n / 16u; return; }
    unsigned k = 31u - (unsigned)__builtin_clz(n - 1u);          /* 2^k < n <= 2^(k+1) */
    u32 step = (1u << k) / 8u;
    u32 c = ((n + step - 1u) / step) * step;
    *cap = c; *idx = 64u + (k - 10u) * 8u + (c - (1u << k)) / step;
}
static int guest_heap_reuse(void) { static int v = -1; if (v < 0) v = getenv("MAD2_HEAP_NOREUSE") == NULL; return v; }
static u32 guest_try_alloc(u32 n) {
    if (n > 0xe0000000u) return 0;
    u32 requested = n;
    n = (n + 15u) & ~15u;
    if (!n) n = 16;
    u32 cap, idx; guest_size_class(n, &cap, &idx);
    pthread_mutex_lock(&g_heap_mu);
    u32 base = 0;
    if (guest_heap_reuse() && g_heap_bin[idx]) {
        base = g_heap_bin[idx];
        g_heap_bin[idx] = rd32(base + 12);
        __sync_fetch_and_sub(&g_heap_dead_bytes, (u64)cap + GUEST_HDR);
    } else {
        if ((u64)g_heap_top + GUEST_HDR + cap > (u64)GUEST_HEAP_LIMIT) {
            pthread_mutex_unlock(&g_heap_mu);
            fprintf(stderr, "mad2-heap: EXHAUSTED size=%08x top=%08x free-binned=%u MB eip=%08x\n",
                    requested, g_heap_top, (unsigned)(g_heap_dead_bytes >> 20), g_cur_guest_eip);
            return 0;
        }
        base = g_heap_top;
        g_heap_top = base + GUEST_HDR + cap;
        static u32 lastmb; u32 mb = (g_heap_top - 0x80000000u) >> 25;   /* log every 32 MB of bump growth */
        if (mb != lastmb) { lastmb = mb; fprintf(stderr, "mad2-heap: top=%08x used=%u MB free-binned=%u MB allocs=%u\n", g_heap_top,
            (g_heap_top - 0x80000000u) >> 20, (unsigned)(g_heap_dead_bytes >> 20), g_alloc_n); }
    }
    pthread_mutex_unlock(&g_heap_mu);
    wr32(base, GUEST_HEAP_MAGIC);
    wr32(base + 4, n);
    wr32(base + 8, cap);
    wr32(base + 12, 0);
    memset(xrc_mem + base + GUEST_HDR, 0, n);
    unsigned k = g_alloc_n++ & (MAD2_ALLOC_RING - 1);
    g_alloc_ring[k].addr = base; g_alloc_ring[k].size = n; g_alloc_ring[k].eip = g_cur_guest_eip;
    if (getenv("MAD2_TRACE_ALLOC") && requested >= 0x80)
        fprintf(stderr, "mad2-alloc: %08x size=%08x (req %08x) eip=%08x\n",
                base + GUEST_HDR, n, requested, g_cur_guest_eip);
    return base + GUEST_HDR;
}
static u32 guest_alloc(u32 n) {
    u32 p = guest_try_alloc(n);
    if (!p) die("guest heap exhausted");
    return p;
}
/* 0xffffffff = not one of our live blocks. */
static u32 guest_block_size(u32 p) {
    if (!p || p < 0x80000000u + GUEST_HDR || (p & 15u)) return 0xffffffffu;
    u32 base = p - GUEST_HDR;
    return rd32(base) == GUEST_HEAP_MAGIC ? rd32(base + 4) : 0xffffffffu;
}
static u32 guest_free(u32 p);
static u32 guest_realloc(u32 p, u32 n, u32 flags) {
    if (!p) return guest_try_alloc(n);
    u32 old = guest_block_size(p);
    if (old == 0xffffffffu) return 0;
    u32 base = p - GUEST_HDR, cap = rd32(base + 8);
    u32 nn = (n + 15u) & ~15u; if (!nn) nn = 16;
    if (cap && nn <= cap) {               /* fits in place (also covers HEAP_REALLOC_IN_PLACE_ONLY) */
        if (nn > old) memset(xrc_mem + p + old, 0, nn - old);
        wr32(base + 4, nn);
        return p;
    }
    if (flags & 0x10u) return 0;          /* HEAP_REALLOC_IN_PLACE_ONLY */
    u32 q = guest_try_alloc(n);
    if (!q) return 0;
    memcpy(xrc_mem + q, xrc_mem + p, old < n ? old : n);
    guest_free(p);
    return q;
}
static u32 guest_free(u32 p) {
    if (!p || p < 0x80000000u + GUEST_HDR || (p & 15u)) return 0;
    u32 base = p - GUEST_HDR;
    u32 magic = rd32(base);
    if (magic != GUEST_HEAP_MAGIC) return 0;
    u32 cap = rd32(base + 8);
    pthread_mutex_lock(&g_heap_mu);
    if (rd32(base) != GUEST_HEAP_MAGIC) { pthread_mutex_unlock(&g_heap_mu); return 0; }   /* lost a double-free race */
    wr32(base, GUEST_HEAP_DEAD);
    if (cap && guest_heap_reuse()) {
        u32 c2, idx; guest_size_class(cap, &c2, &idx);
        if (c2 == cap && idx < GUEST_NBINS) {
            wr32(base + 12, g_heap_bin[idx]);
            g_heap_bin[idx] = base;
            __sync_fetch_and_add(&g_heap_dead_bytes, (u64)cap + GUEST_HDR);
        }
    }
    pthread_mutex_unlock(&g_heap_mu);
    return 1;
}

#include "native_mad1golf.h"      /* walks the heap above */
#include "native_mad1level.h"     /* m1_ray of native_mad1moves.h */
#include "native_modsound.h"
#include "native_claws.h"
#include "native_achievements.h"
#define MAD2_CHESS_LIVE 1
#include "native_chess.h"
#undef MAD2_CHESS_LIVE
#include "native_doors.h"
#include "native_romhack.h"
#include "native_loadfast.h"
#include "native_sliders.h"
#include "native_screencopy.h"
#include "native_bones.h"
#include "native_names.h"
#include "native_savefix.h"
#include "native_fallfix.h"
#include "native_bodyworld.h"
#include "native_quiet.h"         /* which device calls the hooks above want to see */

