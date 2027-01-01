/* Fast indirect-call dispatch: learned targets, API thunks and xrc_dispatch entry.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- fast dispatch ------------------------------------------------------------------------------
 * Every indirect guest call lands in xrc_dispatch (the inline cache is off for thread safety), which
 * runs a long chain of per-target intercepts and then a module scan + binary search (translation_of).
 * Profiling put ~55% of the game thread in that chain. A target that has once fallen through every
 * intercept to the plain translated call below is remembered here in a lock-free table (key and
 * function pointer packed into one atomically stored word) and later calls jump straight to it, after
 * repeating the dispatcher's per-call bookkeeping (scheduler tick, trace ring). Off when any
 * diagnostic hook is requested (those hooks sit on fall-through targets) or MAD2_NO_FASTDISPATCH=1. */
/* (MAD2_FMOD_MUTE is not in the list: its only target, FMOD setVolume, is never learned.) */
#define MAD2_FAST_BITS 14
static unsigned long long g_fast_tab[1u << MAD2_FAST_BITS];
static int g_fast_ok = -1, g_fast_anylvl;
static int mad2_fast_enabled(void) {
    if (g_fast_ok >= 0) return g_fast_ok;
    static const char *diag[] = { "MAD2_NO_FASTDISPATCH", "MAD2_ANGLE_TRACE", "MAD2_COM_THROW", "MAD2_FINDSUB",
        "MAD2_FMOD_BLOCKING", "MAD2_FMODCS", "MAD2_FMOD_DECTEST", "MAD2_FMOD_MIXRATE", "MAD2_FMOD_PEAKS",
        "MAD2_FMOD_RESAMPLER", "MAD2_FMOD_TRACE", "MAD2_FTD", "MAD2_HAVOK_WAIT", "MAD2_MEMSETTEST", "MAD2_SOUNDRT_UPDATE",
        "MAD2_TRACE_ACT", "MAD2_TRACE_CTRL", "MAD2_TRACE_E800", "MAD2_TRACE_MOUSEMOTION", "MAD2_TRACE_CALL", "MAD2_TRACE_POOL7", "MAD2_TRACE_SND", "MAD2_TRACE_UNIQ", "MAD2_WP",
        "MAD2_TRACE_IMPORTS", NULL };
    int ok = 1; for (int i = 0; diag[i]; i++) if (getenv(diag[i])) ok = 0;
    g_fast_anylvl = getenv("MAD2_ANY_LEVEL") != NULL;   /* its exit-skip hook is keyed on return address 0x401b82: see xrc_dispatch */
    return g_fast_ok = ok;
}
static inline XFn mad2_fast_lookup(u32 t) {
    unsigned long long e = __atomic_load_n(&g_fast_tab[(t * 2654435761u) >> (32 - MAD2_FAST_BITS)], __ATOMIC_RELAXED);
    return (u32)e == t && (u32)(e >> 32) ? XRC_FN_OF(e >> 32) : (XFn)0;
}
static int mad2_fast_never(u32 t) {
    if (mad2_eng_hooked(t) || t == MAD2_STEP_FN || mad2_oob_target(t) || t == mad2_lf.addwork) return 1;      /* whether their hooks are on or not: the menu and the cheats switch some while the game runs */
    switch (t) {   /* targets with unconditional host hooks or race guards: always take the full path */
    case 0x10055c70u: case 0x10001710u: case 0x10055d10u: case 0x10001770u:
    case 0x20071420u: case 0x20071bbdu: case 0x32002270u: case 0x2a001140u: case 0x20076970u:
    case 0x2a00ae40u: case 0x2a00b160u: case 0x2a00a720u: return 1;   /* mouse+pad patches live in xrc_dispatch */
    case 0x24022140u: return 1;   /* makeOrthographicProjection: the shadow box */
    case 0x10014530u: case 0x1005c1c0u: case 0x100621a0u: case 0x1001e370u: case 0x10020370u: case 0x1001e310u: case 0x1001f930u: case 0x1001b3b0u: return 1;   /* FMOD setVolume / playSound / update: MAD2_FMOD_PEAKS / MAD2_AUDIO_TELEMETRY hook them */
    }
    return mad2_is_host_handled(t);
}
static void mad2_fast_learn(u32 t, XFn f) {
    if (mad2_fast_never(t)) return;
    __atomic_store_n(&g_fast_tab[(t * 2654435761u) >> (32 - MAD2_FAST_BITS)], ((unsigned long long)XRC_FN_PACK(f) << 32) | t, __ATOMIC_RELAXED);
}

static void mad2_fast_forget(u32 t) {          /* it gets a hook now */
    unsigned long long *w = &g_fast_tab[(t * 2654435761u) >> (32 - MAD2_FAST_BITS)]; if ((u32)__atomic_load_n(w, __ATOMIC_RELAXED) == t) __atomic_store_n(w, 0ull, __ATOMIC_RELAXED);
}

static void XRC_CC mad2_fast_tls(XCtx *c) {   /* stdcall TlsGetValue(index): same result as its handler in imported() */
    u32 i = rd32(c->esp + 4), fs = xrc_seg_fs;
    c->eax = (i < 64 && fs >= TEB_ADDR && fs < TEB_ADDR + 0x10000u) ? rd32(fs + 0xE10u + 4u * i) : (i < 64 ? tls_values[i] : 0);
    c->eip = rd32(c->esp);
    c->esp += 8;
}
/* The imports a frame calls most (locks, clock): the same answers as their handlers in imported(), without its ~300 name
 * comparisons and environment lookups. Only while none of the trace variables those handlers know is set. */
#ifdef MAD2_NATIVE32
static unsigned g_fast_wait_stub;
static inline void mad2_fast_ret(XCtx *c, u32 bytes) { c->eip = rd32(c->esp); c->esp += 4 + bytes; }
static void XRC_CC mad2_fast_wait(XCtx *c) {
    u32 h = rd32(c->esp + 4);
    if (guest_thread_of(h)) { imported(c, g_fast_wait_stub); return; }
    g_cur_guest_eip = c->eip; c->eax = mad2_sync_wait(h, rd32(c->esp + 8)); mad2_fast_ret(c, 8);
}
static void XRC_CC mad2_fast_semrel(XCtx *c) {
    u32 previous = 0, out = rd32(c->esp + 12); g_cur_guest_eip = c->eip;
    c->eax = mad2_semaphore_release(rd32(c->esp + 4), rd32(c->esp + 8), &previous);
    if (c->eax && out) wr32(out, previous);
    mad2_fast_ret(c, 12);
}
static void XRC_CC mad2_fast_qpc(XCtx *c) {
    u32 p = rd32(c->esp + 4); if (p) { u64 t = mad2_qpc(); wr32(p, (u32)t); wr32(p + 4, (u32)(t >> 32)); }
    c->eax = 1; mad2_fast_ret(c, 4);
}
static void XRC_CC mad2_fast_tid(XCtx *c) { c->eax = mad2_host_tid(); mad2_fast_ret(c, 0); }
static void XRC_CC mad2_fast_csenter(XCtx *c) { c->eax = 1; if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) mad2_cs_enter(rd32(c->esp + 4)); mad2_fast_ret(c, 4); }
static void XRC_CC mad2_fast_csleave(XCtx *c) { c->eax = 1; if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) mad2_cs_leave(rd32(c->esp + 4)); mad2_fast_ret(c, 4); }
static void XRC_CC mad2_fast_cstry(XCtx *c) { c->eax = 1; if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) c->eax = (u32)mad2_cs_try(rd32(c->esp + 4)); mad2_fast_ret(c, 4); }
#endif
static XFn g_stub_fast[MAX_STUBS]; static unsigned char g_stub_fastknown[MAX_STUBS];
static XFn mad2_fast_import(u32 target) {      /* the direct handler of an import, or 0 */
    unsigned i = (target - STUB_BASE) / STUB_STRIDE; if (g_stub_fastknown[i]) return g_stub_fast[i];
    const char *n = stubs[i].name; XFn f = 0;
    if (!strcasecmp(n, "TlsGetValue")) f = mad2_fast_tls;
#ifdef MAD2_NATIVE32
    else if (!g_pump_seen) return 0;           /* imported() still delivers the start-up keys: ask again later */
    else {
        static int plain = -1;
        if (plain < 0) { static const char *const v[] = { "MAD2_TRACE_WAIT", "MAD2_WAIT_RA", "MAD2_TRACE_WAIT_RET", "MAD2_TRACE_IMPORTS", "MAD2_IMPORT_HIST", 0 }; int ok = 1; for (int k = 0; v[k]; k++) if (getenv(v[k])) ok = 0; plain = ok; }
        static const struct { const char *n; XFn f; } t[] = { { "WaitForSingleObject", mad2_fast_wait }, { "ReleaseSemaphore", mad2_fast_semrel }, { "QueryPerformanceCounter", mad2_fast_qpc }, { "GetCurrentThreadId", mad2_fast_tid },
            { "EnterCriticalSection", mad2_fast_csenter }, { "LeaveCriticalSection", mad2_fast_csleave }, { "TryEnterCriticalSection", mad2_fast_cstry } };
        if (plain) for (unsigned k = 0; k < sizeof t / sizeof *t; k++) if (!strcasecmp(n, t[k].n)) f = t[k].f;
        if (f == mad2_fast_wait) g_fast_wait_stub = i;
    }
#endif
    g_stub_fast[i] = f; __atomic_store_n(&g_stub_fastknown[i], 1, __ATOMIC_RELEASE); return f;
}
/* Learned "jmp [slot]" import thunks (target -> bound destination) and CRT math helpers served by mad2_crt_math: both are
 * stateless forwards the full dispatcher resolved identically on every call. Direct-mapped, entries written once. */
#define MAD2_LF_BITS 11
static struct { u32 key, val; } g_lf_thunk[1u << MAD2_LF_BITS], g_lf_math[1u << MAD2_LF_BITS];
static inline unsigned mad2_lf_h(u32 t) { return (t * 2654435761u) >> (32 - MAD2_LF_BITS); }
static void mad2_lf_learn(int math, u32 t, u32 v) {
    unsigned h = mad2_lf_h(t);
    if (math) { g_lf_math[h].val = v; __atomic_store_n(&g_lf_math[h].key, t, __ATOMIC_RELEASE); }
    else { g_lf_thunk[h].val = v; __atomic_store_n(&g_lf_thunk[h].key, t, __ATOMIC_RELEASE); }
}
static void xrc_dispatch_slow(XCtx *c, u32 target);
/* Hot entry: the learned-target fast path without the ~760-byte frame of the full dispatcher (its diagnostic chains
 * made every indirect call pay the prologue). Anything not on the learned table, and the demo attract-playback patch
 * site, takes the full path unchanged. */
void xrc_dispatch(XCtx *c, u32 target) {
    if (__builtin_expect(target == mad2_lf.addwork, 0) && c->esp > 0x10000u && mad2_lf_hook(c)) return;   /* level archive fast read */
    if (__builtin_expect(mad2_oob.on, 0) && mad2_oob_hooked(target) && c->esp > 0x10000u && mad2_oob_dispatch(c, target)) return;   /* PS2 upwarp */
    if (__builtin_expect(g_ws_span != 0, 0) && c->esp > 0x10000u && mad2_ws_ra(rd32(c->esp))) mad2_ws_dispatch(c);   /* widescreen: side effects only */
    if (__builtin_expect(target == MAD2_STEP_FN, 0) && c->esp > 0x10000u && mad2_step_hook(c, target, xrc_dispatch)) return;
    if (__builtin_expect(mad2_eng_hooked(target), 0) && c->esp > 0x10000u && mad2_eng_hook(c, target, xrc_dispatch)) return;
    if (__builtin_expect(g_fast_ok == 1, 1) && c->esp > 0x10000u && rd32(c->esp) != 0x4a01e88du) {
        XFn ff_ = mad2_fast_lookup(target);
        if (ff_ && !(g_fast_anylvl && rd32(c->esp) == 0x00401b82u)) {
            if (mad2_gil_on()) mad2_gil_yield();
            g_trace_eip = c->eip;
            { u32 k_ = g_disp_n++ & (MAD2_RING_N-1); g_disp_ring[k_] = target; g_disp_ra[k_] = c->eip; }
            if ((++g_dhist_n & 511u) == 0) { g_dhist_t[(target >> 20) & 4095u]++; g_dhist_r[(c->eip >> 20) & 4095u]++; }
            ff_(c); return;
        }
    }
    if (__builtin_expect(g_fast_ok == 1, 1) && c->esp > 0x10000u) {
        unsigned h = mad2_lf_h(target);
        if (__atomic_load_n(&g_lf_math[h].key, __ATOMIC_ACQUIRE) == target) {
            u32 kd = g_lf_math[h].val;
            if (kd == 0 && mad2_crt_math(c, target)) return;
            if (kd == 2 && mad2_ftol2_pattern(c, target)) return;
            if (kd == 4) {   /* msvcr80 _memset(dst, val, n), cdecl (see its handler in the full dispatcher) */
                u32 d = rd32(c->esp + 4), v = rd32(c->esp + 8), n = rd32(c->esp + 12);
                if (n && n < GUEST_SIZE) memset(xrc_mem + d, (int)(u8)v, n);
                c->eip = rd32(c->esp); c->esp += 4; c->eax = d; return;
            }
            if (kd == 3) {   /* igMath __CIsqrt (see its handler in the full dispatcher) */
                double v = c->fa[0];
                c->st0 = v < 0.0 ? __builtin_nan("") : __builtin_sqrt(v);
                c->eip = rd32(c->esp); c->esp += 4; return;
            }
        }
        if (__atomic_load_n(&g_lf_thunk[h].key, __ATOMIC_ACQUIRE) == target) { xrc_dispatch(c, g_lf_thunk[h].val); return; }
    }
    /* Native D3D methods (host DXVK vtable entries) skip the full dispatcher's diagnostic chain and go straight to the bridge;
     * only targets that are entries of a registered D3D vtable qualify, so nothing else changes path. */
#ifdef MAD2_NATIVE32
    if (__builtin_expect(g_fast_ok == 1, 1) && mad2_native_nobjects && c->esp > 0x10000u && rd32(c->esp) != 0x4a01e88du &&
        mad2_native_is_target(target) && mad2_native_dispatch(c, target))
        return;
#endif
    /* TlsGetValue is ~2600 calls a frame: answer it here, identically to its handler in imported() (stdcall, 1 arg),
     * instead of walking the full dispatcher and the import chain. */
    if (__builtin_expect(g_fast_ok == 1, 1) && target >= STUB_BASE && target - STUB_BASE < STUB_STRIDE * nstubs) {
        XFn f = mad2_fast_import(target); if (f && c->esp > 0x10000u) { f(c); return; }
    }
    xrc_dispatch_slow(c, target);
}
