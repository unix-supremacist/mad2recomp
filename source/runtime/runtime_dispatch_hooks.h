/* Host target hooks for sentinel returns, stubs, CRT helpers, COM/AWL/audio and game functions.
 * Included by runtime_dispatch.h; part of xrc_dispatch_slow. */
static int mad2_dispatch_hooks(XCtx *c, u32 target) {
    if (target == 0x22054230u || (target >= COM_VT_BASE && target < COM_VT_BASE + 0x400u))
        if (MAD2_VERBOSE) fprintf(stderr, "mad2-dbg: dispatch %08x esp=%08x ra=%08x\n", target, c->esp, c->eip);
    if (g_trace_dispatch && (target >> 24) == 0x42u)
        fprintf(stderr, "mad2-trace: %08x esp=%08x ra=%08x eax=%08x\n",
                target, c->esp, c->eip, c->eax);
    if (target == 0xfffffff0u) {
        /* a translated flow returned to the host sentinel */
        if (g_guest_depth) {
            struct mad2_guest_frame *fr = &g_guest_frames[g_guest_depth - 1];
            fr->return_eax = c->eax;
            longjmp(fr->jb, 1);
        }
        fprintf(stderr, "mad2-runtime: sentinel return with no host frame\n");
        exit(52);
    }
    if (target == 0u && c->eip == 0x2a0071ceu) {
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 36;
        return 1;
    }
    if (!target) {
        fprintf(stderr, "mad2-runtime: target 00000000 at eip=%08x esp=%08x\n", c->eip, c->esp);
        fprintf(stderr, "  ctx: eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
                c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
        fprintf(stderr, "  stack:");
        for (u32 k = 0; k < 8; k++) fprintf(stderr, " %08x", rd32(c->esp + 4 * k));
        fprintf(stderr, "\n  dinput flag [2a03a4a4] = %02x\n", rd8(0x2a03a4a4u));
        fprintf(stderr, "  IAT[405020]=%08x [40a020]=%08x\n", rd32(0x405020), rd32(0x40a020));
        fprintf(stderr, "  IAT[405228..405240]: %08x %08x %08x %08x %08x %08x %08x\n", rd32(0x405228), rd32(0x40522c), rd32(0x405230), rd32(0x405234), rd32(0x405238), rd32(0x40523c), rd32(0x405240));
        { extern void xrc_dump_ring(u32 target); xrc_dump_ring(c->eip); }
        exit(52);
    }
    if (target == 0x0042013bc0u || target == 0x42013bc0u) {
        static unsigned chits;
        if (chits++ < 8)
            fprintf(stderr, "mad2-dbg: 42013bc0 entry esi=%08x edx=%08x vt=%08x\n",
                    c->esi, c->edx, c->esi > 0x10000 ? rd32(c->esi) : 0);
    }
    if (target == 0x00401b10u) {
        static unsigned phits;
        if (phits++ < 10) {
            u32 a0 = rd32(c->esp + 4);
            char s0[80] = {0};
            if (a0 > 0x10000) for (int k = 0; k < 70 && xrc_mem[a0 + k]; k++) s0[k] = (char)xrc_mem[a0 + k];
            fprintf(stderr, "mad2-dbg: demo level-parser entered ecx=%08x arg0=%08x=\"%s\"\n",
                    c->ecx, a0, s0);
        }
    }
#ifdef MAD2_NATIVE32
    if (mad2_native_nobjects && mad2_native_dispatch(c, target)) return 1;
#endif
    if (target >= STUB_BASE && target < STUB_BASE + STUB_STRIDE * nstubs) {
        imported(c, (target - STUB_BASE) / STUB_STRIDE);
        return 1;
    }
    /* SecuROM's packed/obfuscated region is outside the recompiled game code.
     * Its cookie/profiler hooks are not useful in a native port; return through
     * the caller instead of letting the DRM blob execute. */
    if (target >= 0x00e2d000u && target < 0x00fd14c8u) {
        fprintf(stderr, "mad2-runtime: bypassing SecuROM hook at %08x\n", target);
        if (target == 0x00e8a254u || target == 0x00e8a7c0u) {
            XFn g = translation_of(0x004021d0u);
            if (g) {
                fprintf(stderr, "mad2-runtime: SecuROM thunk -> native game_main 004021d0\n");
                g(c);
                return 1;
            }
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = 1;
        return 1;
    }
    /* The x87 CRT conversion helpers are intentionally left as overrides by
     * XRC; for bring-up return through them instead of executing an untranslated
     * guest address. */
    if (target >= 0x00403d00u && target < 0x00403e00u) {
        fprintf(stderr, "mad2-runtime: x87/CRT helper bypass at %08x\n", target);
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = 0;
        return 1;
    }
    /* igCore CRT error reporter: our MSVCR80 shim has no real CRT globals yet,
     * so skip the R6030 report and let the caller continue. */
    if (target >= 0x2008d7e2u && target < 0x2008d99fu) {
        fprintf(stderr, "mad2-runtime: skipping igCore CRT error reporter %08x\n", target);
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = 1;
        return 1;
    }
    /* XRC override functions: msvcr80's SSE2 memset (movddup) is not
     * translatable; the CRT calls it constantly. Host implementation,
     * x86 cdecl: args at [esp+4..], callee pops only the return slot. */
    if (target == 0x60068520u) {  /* _memset(dst, val, n) */
        u32 d = rd32(c->esp + 4), v = rd32(c->esp + 8), n = rd32(c->esp + 12);
        /* MAD2 watch: the igAudioContext singleton 0x80420684 loses its
         * device pointer (+0x24) somewhere between the open and the first
         * update(); report any block write that covers it. */
        if (getenv("MAD2_FMOD_TRACE") && n &&
            d <= 0x804206A8u && d + n > 0x804206A8u)
            fprintf(stderr, "mad2-fmod: memset-watch dst=%08x val=%02x n=%08x ra=%08x\n",
                    d, (unsigned)(u8)v, n, rd32(c->esp));
        if (n && n < GUEST_SIZE) memset(xrc_mem + d, (int)(u8)v, n);
        if (g_fast_ok == 1) mad2_lf_learn(1, target, 4);
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = d;
        return 1;
    }
    if (target == 0x60013d10u) {  /* ___udivmoddi4(a.lo,a.hi,b.lo,b.hi,*rem), cdecl */
        u64 a = rd32(c->esp + 4) | ((u64)rd32(c->esp + 8) << 32);
        u64 b = rd32(c->esp + 12) | ((u64)rd32(c->esp + 16) << 32);
        u32 rp = rd32(c->esp + 20);
        u64 q = b ? a / b : 0;
        if (rp) wr32(rp, (u32)(b ? a % b : a)), wr32(rp + 4, (u32)((b ? a % b : a) >> 32));
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = (u32)q;
        c->edx = (u32)(q >> 32);
        return 1;
    }
    if (target == 0x20076970u) {
        /* igCore memory-context pool helper (reached from igGetMemoryPool at
         * 20076d50: mov ecx,[g_ctx]; call here). The g_ctx global at 0x2019f048
         * swaps transiently during memory-context frame push/pop; a worker
         * landing in the window dereferences ecx=NULL ([ecx]/[ecx+8]) - the
         * second flaky SIGSEGV site (fault_addr 0x0/0x8, two threads at once
         * during active texture loads). Wait out the transient window; only
         * report if the context stays NULL. */
        if (!c->ecx) {
            volatile u32 *gctx = (volatile u32 *)(xrc_mem + 0x2019f048u);
            for (int i = 0; i < 2000000 && !*gctx; i++) { /* spin out the swap */ }
            if (*gctx) {
                c->ecx = *gctx;
            } else {
                static unsigned long gctx_null;
                if ((++gctx_null & 255u) == 1u)
                    fprintf(stderr, "mad2-dbg: igGetMemoryPool g_ctx stayed NULL x%lu "
                            "(context frame race); returning NULL\n", gctx_null);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4;
                return 1;
            }
        }
        XFn gp_orig = translation_of(target);
        if (gp_orig) { gp_orig(c); return 1; }
    }
    if (target == 0x2a001140u) {
        /* igDisplay!dynamicCast: reads its argument's vtable unguarded.
         * igObjectList::get(int) can return NULL (the controller list churns
         * while input is polled from another thread) and getController casts
         * the result blindly - the flaky SIGSEGV at fault_addr=NULL. C++
         * semantics: a null dynamic_cast input yields null. */
        u32 obj = stack_arg(c, 0);
        if (!obj) {
            static unsigned long dc_null_caught;
            if ((++dc_null_caught & 255u) == 1u)
                fprintf(stderr, "mad2-dbg: igDisplay!dynamicCast(NULL) caught x%lu "
                        "(controller list churn during input poll)\n", dc_null_caught);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4;
            return 1;
        }
        XFn dc_orig = translation_of(target);
        if (dc_orig) { dc_orig(c); return 1; }
    }
    if (target == 0x220b2c20u) {
        /* igGfx .CRT$XCU x87 initializer: fld FLT_MAX-as-double; call into
         * .rdata (SecuROM-era bait that never ran on Windows either); store
         * the 32-bit result to [0x221d4464], a max-range guard float the
         * renderer later copies into a camera/frustum limit. Materialize
         * sqrt(FLT_MAX), the conventional guard value. */
        *(volatile float *)(xrc_mem + 0x221d4464) = 1.8446744073709552e19f;
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    if (target == 0x42015840u) {
        /* Win::Aspyr::GetLanguage(wchar_t *buf, unsigned size): on Windows the "Language" value the installer wrote to the
         * registry. MAD2_LANGUAGE = nl fr de it es sv pl cs ru (anything else, or unset: English). The exe turns it into
         * IG_CORE_LANGUAGE, which names the level text (<LANGUAGE>.pak) and the stream folder. */
        const char *lang = getenv("MAD2_LANGUAGE");
        if (lang && strlen(lang) == 2 && stack_arg(c, 0) && stack_arg(c, 1) >= 3) {
            u32 buf = stack_arg(c, 0);
            for (u32 k = 0; k < 3; k++) wr16(buf + 2 * k, (u16)(unsigned char)lang[k]);
            fprintf(stderr, "mad2-runtime: game language %s\n", lang);
            c->eax = buf;
            c->eip = rd32(c->esp);
            c->esp += 4;   /* cdecl */
            return 1;
        }
    }
    if (target == 0x420150c0u && getenv("MAD2_AWL_REAL")) {
        /* Win::Aspyr::Init: run the real init and report the answer the
         * build's launcher actually branches on.
         * The DEMO launcher compares against its Error enum 0xC
         * (cmp $0xC,%eax): reporting the raw return (1) routes it into the
         * error path - a second CoCreateInstance/parse, then
         * _com_issue_errorex and a segfault. The RETAIL launcher
         * legitimately returns 1 and must see it as-is (forcing 0xC there
         * makes it exit(0) cleanly). Key the force to the demo build; the
         * MAD2_AWL_INIT_FORCEC env overrides either way (1=force, 0=raw). */
        u32 mode = stack_arg(c, 0);
        u32 rv = call_guest(target, mode, 0, 0, 0, c->esp - 0x40000);
        const char *fc = getenv("MAD2_AWL_INIT_FORCEC");
        int force = fc ? atoi(fc) : (getenv("MAD2_DEMO") ? 1 : 0);
        fprintf(stderr, "mad2-dbg: real AWL Init(mode=%u) raw-return=%u%s\n", mode, rv,
                force ? " (forced to 0xC for the demo launcher)" : " (reported as-is)");
        if (force) rv = 0xcu;
        c->eax = rv;
        c->eip = rd32(c->esp);
        c->esp += 4;   /* cdecl: the caller pops its own arg */
        return 1;
    }
    if (target == 0x42032590u && getenv("MAD2_AWL_REAL")) {
        /* __com_issue_errorex/_com_raise_error: on real Windows this helper
         * THROWS _com_error and never returns — the bytes after the call
         * site (pop ecx; ret 0xc) are UNREACHABLE garbage. Returning from a
         * suppression drives the flow into that misaligned epilogue: the
         * retail walk then returns to its own ARGUMENT and dies at eip=7
         * (SIGSEGV, observed Dec 9). MAD2_COM_THROW=1 performs the real
         * MSVCPP throw through the shared SEH walker so the walk's
         * __except frame catches it and the establishment resumes; the
         * old suppress-and-return stays the default (the demo tolerates
         * the continuation, the retail does not). */
        u32 hr = rd32(c->esp + 4);
        if (getenv("MAD2_COM_THROW")) {
            /* The retail walk's error path: run the REAL C++ throw via
             * the SEH walker (mad2_cxx_throw, a verbatim copy of the
             * RaiseException 0xE06D7363 block). If a frame catches it,
             * the establishment resumes and the walk continues past the
             * failed query; uncaught, fall back to the suppression. */
            if (mad2_cxx_throw(c)) return 1;
            fprintf(stderr, "mad2-dbg: _com_error throw uncaught (hr=%08x); suppressing\n", hr);
        }
        static unsigned sup;
        if (sup++ < 8) {
            fprintf(stderr, "mad2-dbg: suppressing _com_issue_errorex (hr=%08x ra=%08x)\n",
                    rd32(c->esp + 4), rd32(c->esp));
            fprintf(stderr, "mad2-dbg:   ring:");
            for (int k = 6; k >= 1; k--) {
                unsigned i = (g_disp_n - (unsigned)k) & (MAD2_RING_N-1);
                fprintf(stderr, " %08x<-%08x", g_disp_ring[i], g_disp_ra[i]);
            }
            fprintf(stderr, "\n");
        }
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 12;   /* stdcall: caller's ra + 2 pushed args (ret 8) */
        return 1;
    }
    if (target == 0x42015fe0u || target == 0x42016370u ||
        target == 0x42015e80u || target == 0x420162c0u) {
        /* GetConfigString/GetConfigNumber (A and W): answer from the
         * alchemy.xml shim instead of AWL's empty config map. cdecl. */
        int wide = (target == 0x42015e80u || target == 0x420162c0u);
        int is_str = (target == 0x42015fe0u || target == 0x42015e80u);
        u32 nm = stack_arg(c, 0);
        char key[128] = {0};
        if (nm > 0x10000) {
            if (wide) for (int k = 0; k < 120 && rd16(nm + 2*k); k++) key[k] = (char)rd16(nm + 2*k);
            else for (int k = 0; k < 120 && xrc_mem[nm + k]; k++) key[k] = (char)xrc_mem[nm + k];
        }
        const char *v = cfg_get(key);
        if (is_str) {
            u32 out = stack_arg(c, 1), n = stack_arg(c, 2), def = stack_arg(c, 3);
            const char *src = v;
            if (!src && def > 0x10000) src = wide ? NULL : gstr(def);
            if (out && src && n) {
                if (wide) {
                    int i = 0;
                    for (; src[i] && (u32)(i + 1) < n; i++) wr16(out + 2*i, (u8)src[i]);
                    wr16(out + 2*i, 0);
                } else {
                    u32 i = 0;
                    for (; src[i] && i + 1 < n; i++) xrc_mem[out + i] = (u8)src[i];
                    xrc_mem[out + i] = 0;
                }
                c->eax = out;
            } else {
                c->eax = def;
            }
            fprintf(stderr, "mad2-dbg: config str \"%s\" -> \"%s\"\n", key, src ? src : "");
        } else {
            double defv = 0.0;
            { u32 lo = rd32(c->esp + 8), hi = rd32(c->esp + 12);
              u64 bits = ((u64)hi << 32) | lo; memcpy(&defv, &bits, 8); }
            double val = v ? strtod(v, NULL) : defv;
            c->st0 = val;
            fprintf(stderr, "mad2-dbg: config num \"%s\" -> %g\n", key, val);
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    if (target == 0x62c04a70u && getenv("MAD2_ANGLE_STUB")) {
        /* ActorRTLib FUN_62c04a70 (GetInputMotion's angle wrap). Plain
         * thiscall: prologue 51 56 8b f1 (push ecx; push esi; mov esi,ecx)
         * and rets are pop esi; pop ecx; ret - the callee's own register
         * saves, NO stack arg (the caller passes &local in ecx; esp += 4
         * only). Normalizes the float at *ecx into [-pi, pi]: the
         * +-2pi/+-pi QWORD constants at 62c06920..938; angles past +-2pi
         * wrap through the CRT fmod import (IAT 62c06108, x87 2-arg
         * convention), in-range ones get the +-2pi snap. XRC refused it:
         * "x87 ret depth @62c04adf" (fnstsw-conditioned multi-ret x87).
         * eax = the same pointer. */
        u32 self = c->ecx;
        if (self) {
            u32 b = rd32(self); float v; memcpy(&v, &b, 4);
            float w = v;
            if (w > 6.28318548f || w < -6.28318548f) w = fmodf(w, 6.28318548f);
            if (w > 3.14159274f) w -= 6.28318548f;
            else if (w < -3.14159274f) w += 6.28318548f;
            u32 o; memcpy(&o, &w, 4); wr32(self, o);
            if (getenv("MAD2_ANGLE_TRACE")) {
                static unsigned nlog;
                unsigned k = __atomic_fetch_add(&nlog, 1, __ATOMIC_RELAXED);
                if (k < 400 && (k < 60 || !(k % 7)))
                    fprintf(stderr, "mad2-angle: self=%08x in=%g out=%g ra=%08x\n", self, v, w, rd32(c->esp));
                else if (k == 400) fprintf(stderr, "mad2-angle: (log capped)\n");
            }
        }
        c->eax = self;
        c->eip = rd32(c->esp);
        c->esp += 4; /* return address only */
        return 1;
    }
    if (!getenv("MAD2_AWL_REAL") &&
        (target == 0x42009ca0u || target == 0x42014bf0u || target == 0x420084b0u ||
        target == 0x420150c0u ||
        (target >= 0x420150d0u && target <= 0x420166b0u))) {
        /* AWL audio bring-up stubs (see overrides.tsv). The init tail and
         * config APIs return 0 so the engine treats audio as absent and
         * never builds/uses the audio object. Win::Aspyr::Init returns 12
         * (0xC), its Error enum's success value, so the launcher proceeds.
         * (Running real AWL init currently dies in the fake MSXML DOM.) */
        c->eax = (target == 0x420150c0u) ? 0xcu : 0;
        fprintf(stderr, "mad2-runtime: AWL stub %08x <- ra %08x -> eax=%x\n",
                target, rd32(c->esp), c->eax);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    if (target == 0x32002270u &&
        (getenv("MAD2_AUDIO_OFF") || getenv("MAD2_IGAUDIO_SERVICE_OFF"))) {
        /* igAudio's per-frame service calls its driver object (+0x24), which
         * AWL's skipped DllMain never built. With audio optional, treat the
         * device service as absent: thiscall, no stack args, void result.
         * MAD2_IGAUDIO_SERVICE_OFF skips ONLY this service while the SoundRT
         * lifecycle (begin/update/end) stays real — the combination observed
         * to keep cutscenes advancing (skipping SoundRT update locks them). */
        c->eax = 0;
        {   /* This fires several times per frame; log only the first few. */
            static unsigned stub_logged;
            if (stub_logged++ < 5)
                fprintf(stderr, "mad2-runtime: igAudio service stub %08x\n", target);
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    return 0;
}
