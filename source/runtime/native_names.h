/* Remember the pool's strings by their text address while drawing.
 *
 * Every draw call (setBlendingMatrices and others) turns a constant text
 * into the one canonical copy in igCore's string pool: the exported
 * igInternalStringPool::setString (igCore 0x42eb0) tail-jumps to the lookup
 * at 0x6d970, which takes a system lock, hashes and compares. The answer is
 * always the same for the same text, so while drawing on the main thread the
 * lookup result is remembered by the place of the text (1024 slots), the text
 * is compared again every time, and the cached entry holds one reference
 * (+0x8 before the returned pointer) so the string stays. Calls on other
 * threads, outside drawFrame, or a full cache slot run the original lookup.
 *
 * Adapted from setLore's mad2patch v1.1 (MIT, licenses/mad2patch.txt);
 * source/patches/igCore.names.edit calls mad2_names_call at the entry of
 * igCore 0x6d970 (which also catches the inlined copies of setString).
 * Switches: MAD2_NAMES_FIX=0 (off), MAD2_NAMES_TRACE=1 (cache log/counts),
 * MAD2_NAMES_CHECK=1 (also ask the original lookup every hit and compare). */
#ifndef MAD2_NATIVE_NAMES_H
#define MAD2_NATIVE_NAMES_H
enum { MAD2_NAMES_SLOTS = 1024 };
static struct {
    int init, on, trace, check;
    unsigned long calls, hits, misses, checked, wrong;
    struct { u32 pool, ask, is; } tab[MAD2_NAMES_SLOTS];
} mad2_nm;
static u32 mad2_names_tid;
static int mad2_names_drawing;
static volatile int mad2_names_busy;

static void mad2_names_init(void) {
    if (mad2_nm.init) return;
    mad2_nm.init = 1;
    const char *e = getenv("MAD2_NAMES_FIX"), *t = getenv("MAD2_NAMES_TRACE"), *k = getenv("MAD2_NAMES_CHECK");
    mad2_nm.on = !(e && *e == '0');
    mad2_nm.trace = t && *t && *t != '0';
    mad2_nm.check = k && *k && *k != '0';
    if (mad2_nm.trace)
        fprintf(stderr, "mad2-names: cache %s%s\n", mad2_nm.on ? "on" : "off", mad2_nm.check ? " (check)" : "");
}
static void mad2_names_enter(void) { mad2_names_tid = mad2_host_tid(); mad2_names_drawing = 1; }
static void mad2_names_leave(void) { mad2_names_drawing = 0; }
static void mad2_names_say(void) {
    fprintf(stderr, "mad2-names: calls=%lu hits=%lu misses=%lu checked=%lu wrong=%lu\n",
            mad2_nm.calls, mad2_nm.hits, mad2_nm.misses, mad2_nm.checked, mad2_nm.wrong);
}
static int mad2_names_eq(u32 s, u32 r) {
    const u8 *a = xrc_mem + s, *b = xrc_mem + r;
    for (u32 i = 0; i < 4096u; i++) {
        if (a[i] != b[i]) return 0;
        if (!a[i]) return 1;
    }
    return 0;
}
static void mad2_names_ref(u32 r) {
    if (r >= 8u) __atomic_fetch_add((u32 *)(xrc_mem + r - 8), 1u, __ATOMIC_SEQ_CST);
}
static unsigned mad2_names_slot(u32 s) { return (((s >> 2) ^ (s >> 12)) & (MAD2_NAMES_SLOTS - 1)); }

int mad2_names_call(XCtx *c, u32 pool, XEA_T esp, u32 *out) {
    (void)c;
    mad2_names_init();
    if (!mad2_nm.on || mad2_names_busy || !mad2_names_drawing || mad2_host_tid() != mad2_names_tid) return 0;
    const u32 s = rd32((u32)esp + 4);
    if (s < 0x10000u) return 0;
    mad2_nm.calls++;
    const unsigned k = mad2_names_slot(s);
    const u32 r = mad2_nm.tab[k].is;
    if (r && mad2_nm.tab[k].ask == s && mad2_nm.tab[k].pool == pool && mad2_names_eq(s, r)) {
        if (mad2_nm.check) {
            mad2_names_busy = 1;
            const u32 q = call_guest_ecx(0x2006d970u, pool, s, 0, 0, 0, ((u32)esp - 0x800u) & ~15u);
            mad2_names_busy = 0;
            mad2_nm.checked++;
            if (q != r) {
                mad2_nm.wrong++;
                if (mad2_nm.trace && mad2_nm.wrong <= 8)
                    fprintf(stderr, "mad2-names: DIFFERENT ask=%08x cached=%08x original=%08x\n", s, r, q);
            }
            mad2_nm.hits++;
            *out = q;
            if (mad2_nm.trace && (mad2_nm.hits <= 4 || !(mad2_nm.hits % 10000u))) mad2_names_say();
            return 1;
        }
        mad2_names_ref(r);
        mad2_nm.hits++;
        *out = r;
        if (mad2_nm.trace && (mad2_nm.hits <= 4 || !(mad2_nm.hits % 10000u))) mad2_names_say();
        return 1;
    }
    mad2_names_busy = 1;
    const u32 q = call_guest_ecx(0x2006d970u, pool, s, 0, 0, 0, ((u32)esp - 0x800u) & ~15u);
    mad2_names_busy = 0;
    mad2_nm.misses++;
    if (q && !r) {
        mad2_names_ref(q);
        mad2_nm.tab[k].pool = pool;
        mad2_nm.tab[k].ask = s;
        mad2_nm.tab[k].is = q;
        if (mad2_nm.trace) fprintf(stderr, "mad2-names: cached ask=%08x -> %08x slot=%u\n", s, q, k);
    }
    *out = q;
    if (mad2_nm.trace && (mad2_nm.misses <= 4 || !(mad2_nm.misses % 10000u))) mad2_names_say();
    return 1;
}
#endif
