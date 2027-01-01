/* Inline-call cache helpers and XRC runtime error trampolines.
 * Part of linux_runtime.c; included there in its original position. */
static int g_ic_on = -1;     /* the call sites may remember their targets (MAD2_INLINE_CACHE=0: never) */
static inline void mad2_ic_set(XIc *ic, u32 target, XFn f) {   /* one aligned 8-byte SSE2 store (a single atomic access on x86); -m32 has no inline __atomic_store of 8 bytes */
#if __SIZEOF_POINTER__ == 8
    __atomic_store_n(&ic->w, (u64)XRC_FN_PACK(f) << 32 | target, __ATOMIC_RELAXED);
#else
    _mm_storel_epi64((__m128i *)&ic->w, _mm_set_epi32(0, 0, (int)(u32)(uintptr_t)f, (int)target));
#endif
}
static inline int mad2_ic_ok(u32 ra, u32 target) {             /* not the return addresses and targets the dispatcher looks at */
    return ra != 0x4a01e88du && target != MAD2_STEP_FN && !mad2_ws_ra(ra) && !mad2_oob_hooked(target) && !mad2_eng_hooked(target) && !(g_fast_anylvl && ra == 0x00401b82u);
}
/* starts like one of the two forms mad2_ftol2_pattern answers? (the learned table only knows targets that were dispatched, so it cannot tell) */
static int mad2_ftol2_is(u32 t) {
    static const u8 slow[] = { 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20, 0x83, 0xe4, 0xf0, 0xd9, 0xc0, 0xd9, 0x54, 0x24, 0x18 }; const u8 *p = xrc_mem + t;
    return !memcmp(p, slow, sizeof slow) || (p[0] == 0x83 && p[1] == 0x3d && p[7] == 0x74 && p[8] == 0x2d);
}
/* MAD2_CHECK_BIND=<build/gen>: is every direct call the launcher made between the engine's libraries (launcher/bind.go, bound.txt)
 * one the dispatcher would have made the same way? Called once from Present, when a level runs. */
void mad2_check_bind(void) {
    static int state; const char *dir = getenv("MAD2_CHECK_BIND"); if (state || !dir) return; state = 1;
    char p[1200]; unsigned n = 0, bad = 0, slotbad = 0; DIR *d = opendir(dir); if (!d) { fprintf(stderr, "mad2-bind: no %s\n", dir); return; }
    for (struct dirent *e; (e = readdir(d));) {
        snprintf(p, sizeof p, "%s/%s/bound.txt", dir, e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        for (u32 slot, t, ra; fscanf(f, "%x %x %x", &slot, &t, &ra) == 3; n++) {
            const char *why = slot && rd32(slot) != t ? "import slot" /* (0: a call through a register whose usual target is known) */ : t == MAD2_STEP_FN ? "step" : mad2_oob_hooked(t) ? "oob" : mad2_eng_hooked(t) ? "tick" : mad2_ws_ra(ra) ? "widescreen" : ra == 0x4a01e88du || ra == 0x00401b82u ? "return address" : mad2_fast_never(t) ? "host hook" : mad2_ftol2_is(t) ? "ftol2" : __atomic_load_n(&g_lf_math[mad2_lf_h(t)].key, __ATOMIC_ACQUIRE) == t ? "maths" : 0;
            if (!why) continue;
            if (slot && rd32(slot) != t) slotbad++;
            if (bad++ < 30) fprintf(stderr, "mad2-bind: BAD %s slot=%08x holds %08x target=%08x ra=%08x\n", why, slot, slot ? rd32(slot) : 0, t, ra);
        }
        fclose(f);
    }
    closedir(d); fprintf(stderr, "mad2-bind: %u direct calls checked, %u bad (%u by their import slot); widescreen window %08x+%x\n", n, bad, slotbad, g_ws_lo, g_ws_span);
}
static __attribute__((noinline)) void mad2_ic_other(XCtx *c, u32 target, XIc *ic) {
    if (g_ic_on < 0 && g_fast_ok >= 0) { const char *e = getenv("MAD2_INLINE_CACHE"); g_ic_on = (e ? atoi(e) != 0 : 1) && g_fast_ok == 1 && !mad2_gil_on(); }
    u32 ra = c->esp > 0x10000u ? rd32(c->esp) : 0;
    if (g_ic_on == 1 && ra) {
        XFn f = target >= STUB_BASE && target - STUB_BASE < STUB_STRIDE * nstubs ? mad2_fast_import(target) : 0;   /* an import: no translated function behind it */
#ifdef MAD2_NATIVE32
        if (!f) f = mad2_dq_handler(target);
#endif
        if (f) { mad2_ic_set(ic, target, f); f(c); return; }
    }
    xrc_dispatch(c, target);
    if (g_ic_on == 1 && mad2_ic_ok(ra, target)) { XFn f = mad2_fast_lookup(target); if (f) mad2_ic_set(ic, target, f); }
}
void xrc_dispatch_ic(XCtx *c, u32 target, XIc *ic) {
    /* Inline cache, thread-safe form: the site's (target, function) pair is one atomic 64-bit word, so a racing thread
     * can never pair one target with another's function. A site is filled only for targets xrc_dispatch's fast table
     * has already learned (translated, no host hook), when no GIL scheduling or diagnostic hook is active, and not
     * from the return-address sites the full dispatcher special-cases.
     * Sites whose objects are of several classes come here thousands of times a frame: this is their short way. */
    if (__builtin_expect(g_ic_on == 1, 1)) {
        XFn f = mad2_fast_lookup(target);      /* (never one with a hook: mad2_fast_never, mad2_fast_forget) */
        u32 ra = rd32(c->esp);                 /* the call has just put it there */
        if (__builtin_expect(f != 0, 1) && __builtin_expect(ra != 0x4a01e88du && !mad2_ws_ra(ra) && ra != 0x00401b82u, 1)) { mad2_ic_set(ic, target, f); f(c); return; }
    }
    mad2_ic_other(c, target, ic);
}

void xrc_imp_enter(u32 slot) { (void)slot; }
void xrc_preempt_n(XCtx *c) { c->pre_n = 0; mad2_gil_yield(); }
void xrc_spin_yield(void) { mad2_gil_yield(); }
void xrc_preempt(void) { mad2_gil_yield(); }
void xrc_dump_ring(u32 target) {
    fprintf(stderr, "mad2-runtime: last %u dispatch targets (oldest first):\n",
            g_disp_n < 64 ? g_disp_n : 64);
    unsigned stop = g_disp_n, start = stop > 64 ? stop - 64 : 0;    /* other threads keep adding: stop where we were */
    for (unsigned k = start; k < stop; k++) {
        u32 t = g_disp_ring[k & (MAD2_RING_N-1)];
        const char *tag = "";
        char buf[160];
        if (t >= STUB_BASE && t < STUB_BASE + STUB_STRIDE * nstubs) {
            Stub *s = &stubs[(t - STUB_BASE) / STUB_STRIDE];
            snprintf(buf, sizeof buf, "%s!%s", s->dll, s->name);
            tag = buf;
        } else if (t >= 0x60000000u && t < 0x60100000u) {
            snprintf(buf, sizeof buf, "msvcr80:%08x", t);
            tag = buf;
        } else {
            snprintf(buf, sizeof buf, "code:%08x", t);
            tag = buf;
        }
        fprintf(stderr, "  [%02u] %08x  %s ra=%08x%s\n", k - start, t, tag,
                g_disp_ra[k & (MAD2_RING_N-1)], t == target ? "  <-- death target" : "");
    }
}

#ifdef MAD2_KEEP_CHECK /* launcher/keep.go: a register that a function only saves and gives back was used or changed after all */
void mad2_keep_bad(XCtx *c, const char *fn, const char *what, u32 target, u32 is, u32 should) {
    static struct { const char *fn, *what; u32 target; } seen[400];
    static int n;
    (void)c;
    int k = 0;
    while (k < n && (seen[k].fn != fn || seen[k].what != what || seen[k].target != target)) k++;
    if (k < n || n >= 400) return;
    seen[n].fn = fn; seen[n].what = what; seen[n++].target = target;
    fprintf(stderr, "mad2-keep: %s: %s (%08x): %08x instead of %08x\n", fn, what, target, is, should);
}
#endif

void xrc_bad_return(XCtx *c, u32 target) {
    fprintf(stderr, "mad2-runtime: bad return from %08x (eip %08x) esp=%08x\n", target, c->eip, c->esp);
    fprintf(stderr, "  ctx: eax=%08x ecx=%08x edx=%08x ebx=%08x si=%08x di=%08x bp=%08x\n",
            c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
    fprintf(stderr, "  stack:");
    for (u32 k = 0; k < 10; k++) fprintf(stderr, " %08x", rd32(c->esp + 4 * k));
    fprintf(stderr, "\n");
    /* MAD2_BAD_RETURN_TOLERATE: tail-call chains (caller pushes N args, a
     * wrapper jmps into a ret-N worker) are balanced guest code that this
     * return-address model flags. In tolerate mode, log and CONTINUE with
     * the state the caller's check already staged - if the guest state is
     * genuinely corrupt, the next crash names it; if balanced, the run
     * proceeds (observed: 4200d6b0 pushes 12 bytes then calls 4200f5d0,
     * which jmps 4200f69d (ret 0xc): net balanced). */
    if (getenv("MAD2_BAD_RETURN_TOLERATE")) return;
    fprintf(stderr, "mad2-runtime: last %u dispatch targets (oldest first):\n",
            g_disp_n < 64 ? g_disp_n : 64);
    unsigned stop = g_disp_n, start = stop > 64 ? stop - 64 : 0;    /* other threads keep adding: stop where we were */
    for (unsigned k = start; k < stop; k++) {
        u32 t = g_disp_ring[k & (MAD2_RING_N-1)];
        const char *tag = "";
        char buf[160];
        if (t >= STUB_BASE && t < STUB_BASE + STUB_STRIDE * nstubs) {
            Stub *s = &stubs[(t - STUB_BASE) / STUB_STRIDE];
            snprintf(buf, sizeof buf, "%s!%s", s->dll, s->name);
            tag = buf;
        } else if (t >= 0x60000000u && t < 0x60100000u) {
            snprintf(buf, sizeof buf, "msvcr80:%08x", t);
            tag = buf;
        } else {
            snprintf(buf, sizeof buf, "code:%08x", t);
            tag = buf;
        }
        fprintf(stderr, "  [%02u] %08x  %s ra=%08x%s\n", k - start, t, tag,
                g_disp_ra[k & (MAD2_RING_N-1)], t == target ? "  <-- bad-return target" : "");
    }
    exit(44);
}
void xrc_stack_bad(XCtx *c, u32 target, u32 esp, u32 want) {
    fprintf(stderr, "mad2-runtime: stack mismatch after %08x: esp=%08x want=%08x\n", target, esp, want);
    (void)c;
    exit(45);
}
void xrc_ud(XCtx *c, u32 a) {
    fprintf(stderr, "mad2-runtime: undefined instruction at %08x (eip %08x)\n", a, c->eip);
    exit(46);
}
void xrc_int(XCtx *c, u32 n) { (void)c; fprintf(stderr, "mad2-runtime: int %02x\n", n); exit(47); }
void xrc_set_seg(XCtx *c, u32 seg, u32 sel) { (void)c; (void)seg; (void)sel; }
void xrc_flbad(u32 a) { (void)a; }

