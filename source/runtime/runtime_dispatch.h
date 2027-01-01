/* Slow indirect-call dispatcher: per-target host hooks, trampolines and fallback translated calls. */
#include "runtime_dispatch_debug.h"
#include "runtime_dispatch_hooks.h"
#include "runtime_dispatch_com.h"
static void xrc_dispatch_slow(XCtx *c, u32 target) {
    if (mad2_dispatch_debug(c, target)) return;
    /* Scheduler quantum (the translator emits no preempt checkpoints): every
     * guest call boundary is where a single-core scheduler would eventually
     * preempt. Yield here once the GIL has been held for a quantum so a
     * computation-heavy guest thread cannot starve the producers other threads
     * are waiting on. The check itself must be nearly free: dispatch runs at
     * ~15M/s during streaming and a per-call clock read ate a whole core.
     * (With MAD2_INLINE_CACHE the cached call sites bypass the dispatcher and
     * lose the tick - the cache must stay off.) Only tick with the GIL on:
     * with it off this must not add anything per call. */
    if (mad2_gil_on()) mad2_gil_yield();
    g_trace_eip = c->eip;
    { u32 k_ = g_disp_n++ & (MAD2_RING_N-1); g_disp_ring[k_] = target; g_disp_ra[k_] = c->eip; }
    if ((++g_dhist_n & 511u) == 0) {
        g_dhist_t[(target >> 20) & 4095u]++;
        g_dhist_r[(c->eip >> 20) & 4095u]++;
    }
    /* One-shot sampler for the mystery 0xdea00000 dispatch bucket (host
     * library addresses reached as guest call targets - the Waterhole
     * livelock's hottest target). Name the caller chain + slot values. */
    if ((target & 0xfff00000u) == 0xdea00000u) {
        static unsigned dea_hits;
        if (dea_hits++ < 24)
            fprintf(stderr, "mad2-dbg: DEAMAGIC target=%08x ra=%08x esp=%08x "
                    "eax=%08x stack=%08x %08x %08x %08x\n",
                    target, c->eip, c->esp, c->eax,
                    rd32(c->esp), rd32(c->esp + 4), rd32(c->esp + 8), rd32(c->esp + 12));
    }
    if (mad2_dispatch_hooks(c, target)) return;
    if (mad2_dispatch_com(c, target)) return;
    if (target == 0x20071420u) {
        /* igGetCPUCaps(level): the translated SEH/case chain is fragile
         * (shared epilogues entered mid-body). The host CPU trivially has
         * every 2006-era capability: report level 2 (callers test
         * (eax-1) <= 1 for the fast path). cdecl: caller cleans the arg. */
        c->eax = 2;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x20071bbdu) {
        /* igCore __SEH_epilog4 (called INDIRECTLY, so the dispatch's RA
         * slot shifts the byte-coded pops). Perform the epilogue from the
         * frame pointer deterministically: restore edi/esi/ebx from the
         * prologue's pushes, return to [ebp+4], and skip the fs:0 unlink
         * (no real SEH chain runs in this runtime). */
        u32 ebp = c->ebp;
        c->edi = rd32(ebp - 0x0c);
        c->esi = rd32(ebp - 0x10);
        c->ebx = rd32(ebp - 0x14);
        c->eip = rd32(ebp + 4);
        c->esp = ebp + 8;
        c->ebp = rd32(ebp);
        return;
    }
    /* The old redirect of igCore's static-CRT getptd (0x20084c23/0x20084af5)
     * to msvcr80's _getptd is removed: msvcr80's CRT is not initialized when
     * igCore (first in load order) calls it, and the layouts/states are
     * per-module. Each module's own static CRT now runs with honest
     * TLS/FLS handlers and its own __mtinit state. */
    if (getenv("MAD2_ANY_LEVEL") && c->esp > 0x10000u && rd32(c->esp) == 0x00401b82u &&
        target >= 0x60000000u && target < 0x70000000u && rd32(c->esp + 4) == 0) {
        /* demo exe startLevel whitelist (00401b10): call exit(0) via msvcr80 on a
         * non-demo level name; skip it so retail level names run. */
        fprintf(stderr, "mad2-runtime: MAD2_ANY_LEVEL: skipped demo level-whitelist exit (target %08x)\n", target);
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;   /* return only; the caller's push 0 is a cdecl arg it pops itself */
        return;
    }
    if (target == 0x2a00b160u && c->ecx > 0x10000u && !getenv("MAD2_NO_PATCH_MOUSE_WITH_PAD")) {
        /* NON-VANILLA PATCH (mouse + pad together): igWin32UnifiedController::usingMouseAsAltStick(this).
         * The camera code (ViewportRTLib 63009a4e) reads the mouse-look axis pair 3 only when this is true, and
         * vanilla answers for the "current" controller, which a pad stick takes over. Say yes while the mouse/trackpad
         * moved in the last 250 ms; the getAxis(3) read is then answered by the kb/mouse controller (below). */
        struct timespec mts; clock_gettime(CLOCK_MONOTONIC, &mts);
        unsigned long long now = (unsigned long long)mts.tv_sec * 1000000000ull + mts.tv_nsec;
        if (g_mouse_move_ns && now - g_mouse_move_ns < 250000000ull) {
            static unsigned nl; if (nl++ < 5) fprintf(stderr, "mad2-patch: usingMouseAsAltStick -> 1 (mouse moved, current=%d)\n", (int)rd32(c->ecx + 0x360));
            c->eax = 1; c->eip = rd32(c->esp); c->esp += 4; return;
        }
    }
    if (target == 0x2e00f1d0u && getenv("MAD2_TRACE_MOUSEMOTION")) {
        fprintf(stderr, "mad2-mouse: mouseMotion this=%08x ra=%08x args=%08x %08x %08x %08x %08x cb@+54=%08x win=%08x\n", c->ecx, rd32(c->esp),
                stack_arg(c,0), stack_arg(c,1), stack_arg(c,2), stack_arg(c,3), stack_arg(c,4), rd32(rd32(0x2a03a49cu) + 0x54u), rd32(0x2a03a49cu));
    }
    if (target == 0x62c01ed0u && getenv("MAD2_TRACE_ACT")) {
        /* ActorRTInfoManager::activationMsgHandler(igMessage*): +8 new state, +0xc placement, state @placement+0xa0 */
        u32 m = rd32(c->esp + 4), info = m > 0x10000u ? rd32(m + 0xc) : 0;
        static unsigned nact;
        fprintf(stderr, "mad2-act: #%u info=%08x new=%d cur=%d\n", ++nact, info,
                (int)rd32(m + 8), info > 0x10000u ? (int)rd32(info + 0xa0) : -1);
    }
    if (target == 0x62801e40u && getenv("MAD2_HAVOK_WAIT")) {
        /* havokLinkCommonLib read callback. Havok polls the open work item
         * right after igFileContext::open; on Windows it is already complete
         * (status byte +0x23 == 2), here the file thread has not finished yet,
         * so the callback returns 0 and Havok closes + reopens forever. Give
         * the open a bounded time to complete first. */
        u32 a1 = rd32(c->esp + 4), item = a1 ? rd32(a1) : 0;
        if (item > 0x10000u && rd8(item + 0x20) == 1) {
            int ms = atoi(getenv("MAD2_HAVOK_WAIT")), k = 0;
            while (ms > 0 && rd8(item + 0x23) == 0 && k < ms * 2) { usleep(500); k++; }
            if (getenv("MAD2_HAVOK_WAIT_LOG")) {
                static unsigned nlog;
                if (nlog++ < 40) fprintf(stderr, "mad2-havokwait: waited %d x0.5ms status=%u\n", k, rd8(item + 0x23));
            }
        }
    }
    if (target == 0x2402fd40u || target == 0x2402fd5du) {
        /* igMath's MSVC CRT sqrt helpers (__CIsqrt and the control-word
         * wrapper). XRC cannot translate their dynamic x87 paths, and the
         * callers declare them x87_helper 1 1 in xrc.cfg, so the value
         * arrives in c->fa[0] and the result leaves in c->st0. */
        double v = c->fa[0];
        if (g_fast_ok == 1) mad2_lf_learn(1, target, 3);
        c->st0 = v < 0.0 ? __builtin_nan("") : __builtin_sqrt(v);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x2602f8d6u) {
        /* igSg's x87 _ftol2 slow path (fld st0 / fistp qword). XRC cannot
         * translate it (implicit st0 operand), callers pass the value in
         * c->fa[0] and take the 64-bit truncation in edx:eax. */
        double v = c->fa[0];
        long long r = (v >= 9223372036854775808.0 || v < -9223372036854775808.0 || v != v)
                          ? (long long)0x8000000000000000ull : (long long)v;
        c->eax = (u32)(unsigned long long)r;
        c->edx = (u32)((unsigned long long)r >> 32);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x6300bae0u) {
        /* ViewportRTLib's MSVC _ftol2 (fstp/stmxcsr/cvttsd2si). Truncate the
         * x87 value delivered in c->fa[0] and return it in eax. */
        double v = c->fa[0];
        c->eax = (v >= 2147483648.0 || v < -2147483648.0) ? 0x80000000u : (u32)(s32)v;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x600271a0u || target == 0x60027290u) {
        /* msvcr80's internal __initterm / __initterm_e(pfnbegin, pfnend):
         * walk the C initializer table and call each entry. Doing it here
         * avoids two extents that Ghidra ends mid-body, and it is exactly
         * what the functions do. Cdecl: the caller pops the arguments.
         * Range-gate + per-invoke esp restore: observed walks with garbage
         * bounds (p=8) invoke pseudo-entries whose ret-N eats the frame
         * ("bad return from 4200f69d" during real-AWL boot). */
        u32 p = rd32(c->esp + 4), end = rd32(c->esp + 8);
        if (p >= 0x10000u && end > p && end - p <= 0x10000u) {
            for (; p < end; p += 4) {
                u32 fn = rd32(p);
                if (fn) {
                    u32 saved_esp = c->esp;
                    invoke_guest(c, fn);
                    c->esp = saved_esp;
                }
            }
        }
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x6002c090u || target == 0x60042f70u) {
        /* msvcr80's internal __lock / __unlock: `void __cdecl _lock(int)`.
         * They index a lock table its DllMain builds. Cdecl means the caller
         * pops the argument, so only the return address is consumed here;
         * popping the argument too drifts the caller's stack by 4. */
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
#ifdef MAD2_NATIVE32
    if (getenv("MAD2_AUDIO_OFF") &&
        (target == 0x62401d30u || (target == 0x624036b0u && !getenv("MAD2_SOUNDRT_UPDATE")) || target == 0x62402eb0u)) {
        /* SoundRT manager lifecycle (begin / update / end). With audio off the
         * engine must not build an FMOD backend, but igAudioContext::open only
         * reports failure: the manager would still be scheduled and later walk
         * listener paths that pass a null backend handle to FMOD. Gate the
         * manager lifecycle itself. All three are thiscall, plain `ret`, no
         * stack arguments. This is a staged audio-off path: it does not claim
         * to preserve sound commands, SoundInfo state or Bink audio. */
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
#endif
    if (target == 0x2a03ff00u) {   /* dummy controller method: return 0 */
        { static unsigned cbk; if (cbk++ < 20)
            fprintf(stderr, "mad2-dbg: dummy key cb a0=%08x a1=%08x this=%08x\n",
                    stack_arg(c,0), stack_arg(c,1), c->ecx); }
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 8;               /* return + the one pushed argument */
        return;
    }
    if (target == 0u && c->eip == 0x2a0071ceu) {
        /* The gamepad path's CoSetProxyBlanket IAT slot is still zero even
         * though the import is known; complete the stdcall inline. */
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 36;                 /* return + 8 args */
        return;
    }
    if (target < 0x10000u) {
        fprintf(stderr, "mad2-runtime: low dispatch target=%08x eip=%08x esp=%08x\n  stack:",
                target, c->eip, c->esp);
        for (u32 k = 0; k < 10; k++) fprintf(stderr, " %08x", rd32(c->esp + 4 * k));
        fprintf(stderr, "\n  regs: eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
                c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
        if (c->edi > 0x10000 && c->edi < 0xf0000000u) {
            u32 lst = rd32(c->edi + 8);
            fprintf(stderr, "  IAT get=%08x append=%08x release=%08x\n",
                rd32(0x2a01c2c4), rd32(0x2a01c2a8), rd32(0x2a01c2d8));
        fprintf(stderr, "  manager[%08x]: +8(list)=%08x", c->edi, lst);
            if (lst > 0x10000 && lst < 0xf0000000u) {
                u32 arr = rd32(lst + 4), cnt = rd32(lst + 8);
                fprintf(stderr, " list[%08x] vt=%08x arr=%08x count=%u", lst, rd32(lst), arr, cnt);
                if (arr > 0x10000 && arr < 0xf0000000u) {
                    fprintf(stderr, " arr[0..3]=%08x %08x %08x %08x",
                            rd32(arr), rd32(arr+4), rd32(arr+8), rd32(arr+12));
                }
            }
            fprintf(stderr, "\n");
        }
        exit(53);
    }
    if (mad2_ftol2_pattern(c, target)) { if (g_fast_ok == 1) mad2_lf_learn(1, target, 2); return; }
    if (target == 0x5a22c856u) {
        /* x87 slow path of MSVC's _ftol2 (reached when the CRT's SSE2 flag is
         * clear): convert st0 to a 32-bit int. Fallback for direct/indirect
         * callers that bypass the fast-path dispatcher. */
        double v = c->fa[0];
        s64 r = (v >= 9223372036854775808.0 || v < -9223372036854775808.0) ? (s64)0x8000000000000000ull : (s64)v;
        c->eax = (u32)r; c->edx = (u32)((u64)r >> 32);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (mad2_crt_helpers(c, target)) return;
    if (mad2_crt_math(c, target)) { if (g_fast_ok == 1) mad2_lf_learn(1, target, 0); return; }
    if ((target == 0x2a00ae40u || target == 0x2a00b160u || target == 0x2a008280u) && getenv("MAD2_TRACE_CTRL")) {
        static struct { u32 t, ra, ix; unsigned n; } rs[64]; static int nrs;
        u32 ra = rd32(c->esp), ix = target == 0x2a00ae40u ? stack_arg(c, 0) : 99;
        int k = 0; for (; k < nrs; k++) if (rs[k].t == target && rs[k].ra == ra && rs[k].ix == ix) break;
        if (k == nrs && nrs < 64) { rs[nrs].t = target; rs[nrs].ra = ra; rs[nrs].ix = ix; nrs++; fprintf(stderr, "mad2-ctrl: NEW caller of %08x pair=%u from %08x\n", target, ix, ra); }
        if (k < 64) rs[k].n++;
    }
    if (target == 0x2a00ae40u && getenv("MAD2_TRACE_CTRL")) { static unsigned cnt[8], tot; u32 ix = stack_arg(c, 0); if (ix < 8) cnt[ix]++;
        if (++tot % 600 == 0) fprintf(stderr, "mad2-ctrl: getAxis calls pair0=%u pair1=%u pair2=%u pair3=%u cur=%d\n", cnt[0], cnt[1], cnt[2], cnt[3], (int)rd32(c->ecx + 0x360)); }
    if (target == 0x2a00ae40u && c->ecx > 0x10000u && !getenv("MAD2_NO_PATCH_MOUSE_WITH_PAD")) {
        /* NON-VANILLA PATCH (mouse + pad together), part 2: the unified controller switches "current" to the
         * keyboard/mouse controller as soon as the mouse moves, which silences the pad (its buttons and sticks are no
         * longer copied). While a pad has been in use in the last 1.5 s, and the mouse has no button down, keep the pad
         * current. Mouse look still arrives via axis pair 3 (below). Pads are the 0x2a01dd14 objects; raw state:
         * +0x1e8 buttons, +0x1ea/b triggers, +0x1ec..+0x1f2 int16 LX LY RX RY. */
        static u64 t_pad; static u32 pad_idx;
        struct timespec pts; clock_gettime(CLOCK_MONOTONIC, &pts);
        u64 pnow = (u64)pts.tv_sec * 1000000000ull + pts.tv_nsec;
        u32 th = c->ecx, mgr = rd32(th + 0x358);
        if (mgr > 0x10000u && rd8(th + 0x35d) && rd8(th + 0x35c)) {
            u32 lst = rd32(mgr + 8), cnt = lst > 0x10000u ? rd32(lst + 8) : 0, arr = lst > 0x10000u ? rd32(lst + 0x14) : 0;
            for (u32 i = 0; arr > 0x10000u && i < cnt && cnt < 64; i++) {
                u32 o = rd32(arr + 4 * i);
                if (o < 0x10000u || rd32(o) != 0x2a01dd14u) continue;
                int act = rd16(o + 0x1e8) != 0 || rd8(o + 0x1ea) > 40 || rd8(o + 0x1eb) > 40;
                for (int q = 0; q < 4 && !act; q++) { int v = (short)rd16(o + 0x1ec + 2 * q); if (v > 7000 || v < -7000) act = 1; }
                if (act) { t_pad = pnow; pad_idx = i; }
            }
            u32 cur = rd32(th + 0x360);
            if (t_pad && pnow - t_pad < 1500000000ull && cur != pad_idx && cur == 4 && pad_idx > 3 && !g_ms.btn) {
                static unsigned nl; if (nl++ < 8) fprintf(stderr, "mad2-patch: kept pad %u current (mouse tried to take over from %u)\n", pad_idx, cur);
                wr32(th + 0x360, pad_idx);
            }
        }
    }
    if (target == 0x2a00ae40u && c->ecx > 0x10000u && stack_arg(c, 0) == 3u) {
        /* NON-VANILLA PATCH (mouse + pad together): igWin32UnifiedController::getAxis(pair, &x, &y) asks only the
         * "current" controller. Pair 3 is the mouse-look (alt analog) axis; while the mouse (or a trackpad) has moved in the last
         * 250 ms, answer from the keyboard/mouse controller instead, so the left stick keeps coming from the pad.
         * The kb/mouse controller shares the same getAxis signature (this, pair, &x, &y), ret 0xc. */
        static int patch = -1;
        if (patch < 0) patch = getenv("MAD2_NO_PATCH_MOUSE_WITH_PAD") == NULL;
        struct timespec mts; clock_gettime(CLOCK_MONOTONIC, &mts);
        unsigned long long now = (unsigned long long)mts.tv_sec * 1000000000ull + mts.tv_nsec;
        if (patch && g_mouse_move_ns && now - g_mouse_move_ns < 250000000ull) {
            u32 th = c->ecx, mgr = rd32(th + 0x358);
            if (mgr > 0x10000u && rd8(th + 0x35d)) {
                u32 lst = rd32(mgr + 8), cnt = lst > 0x10000u ? rd32(lst + 8) : 0, arr = lst > 0x10000u ? rd32(lst + 0x14) : 0;
                for (u32 i = 0; arr > 0x10000u && i < cnt && cnt < 64; i++) {
                    u32 o = rd32(arr + 4 * i);
                    if (o > 0x10000u && rd32(o) == 0x2a01dbc4u) {
                        static unsigned nl; if (nl++ < 5) fprintf(stderr, "mad2-patch: look axis from mouse controller %08x (current=%d)\n", o, (int)rd32(th + 0x360));
                        c->ecx = o; target = 0x2a0081f0u; break;
                    }
                }
            }
        }
    }
    XFn f = translation_of(target);
    if (f) {
        if (target == 0x32002270u && getenv("MAD2_FMOD_TRACE")) {
            u32 before = c->esp;
            f(c);
            static unsigned nn; if (nn++ < 6)
                fprintf(stderr, "mad2-upd: 32002270 esp before=%08x after=%08x (expect +4) eip=%08x\n", before, c->esp, c->eip);
            return;
        }
        if (target == 0x100801d0u && getenv("MAD2_FMOD_TRACE")) {
            /* FMOD::System_Create(FMOD::System **system): log the out slot. */
            u32 outp = stack_arg(c, 0);
            fprintf(stderr, "mad2-fmod: System_Create in outp=%08x *out=%08x\n",
                    outp, outp ? rd32(outp) : 0u);
            f(c);
            fprintf(stderr, "mad2-fmod: System_Create out eax=%08x *out=%08x\n",
                    c->eax, outp ? rd32(outp) : 0u);
            return;
        }
        if (target == 0x20080b87u || target == 0x20080c1au ||
            target == 0x20087260u || target == 0x20084604u ||
            target == 0x2008bce2u || target == 0x20088211u ||
            target == 0x2008bf55u) {
            /* igCore CRT-init chain debug */
            fprintf(stderr, "mad2-runtime: [dbg] -> %08x (esp=%08x)\n",
                    target, c->esp);
            f(c);
            fprintf(stderr, "mad2-runtime: [dbg] %08x -> eax=%08x\n",
                    target, c->eax);
            return;
        }
        if (target == 0x2a00a720u) {   /* mouse look: original getEvents, then the mad2patch whole-count allocation */
            u32 self = c->ecx;
            f(c);
            mad2_mouse_after(self);
            return;
        }
        if (mad2_fast_enabled()) mad2_fast_learn(target, f);
        f(c); return;
    }
#ifdef MAD2_NATIVE32
    /* Some PE linker jump-table entries are missing from the function map.
     * Forward an exact rel32 tail jump only when all five bytes are readable
     * within the module and its destination is a known translated entry in
     * the same module. Do not speculate about arbitrary branch destinations. */
    {
        Module *owner = module_for(target);
        u8 jmp[5];
        if (owner && owner->size >= sizeof jmp &&
            target - owner->base <= owner->size - sizeof jmp &&
            (memcpy(jmp, xrc_mem + target, sizeof jmp), 1) &&   /* bounds-checked against the module just above: no syscall needed */
            jmp[0] == 0xe9) {
            u32 rel = (u32)jmp[1] | ((u32)jmp[2] << 8) | ((u32)jmp[3] << 16) | ((u32)jmp[4] << 24);
            u32 dest = target + 5u + rel;
            if (dest != target && module_for(dest) == owner && translation_of(dest)) {
                xrc_dispatch(c, dest);
                return;
            }
        }
    }
#endif
    /* Shared epilogue reached by tail jump (`mov edi,[ebp-4]; mov esp,ebp;
     * pop ebp; ret`). Ghidra maps it as the tail of the preceding function, so
     * a jump to it has no translation. Only this exact, verified form is
     * emulated: the generic "mov esp,ebp; pop ebp; ret" shape is NOT safe
     * because some functions keep ebp as a general register (frame-pointer
     * omission), and then esp must not be reset from it. */
    if (rd8(target) == 0x8b && rd8(target + 1) == 0x7d && rd8(target + 2) == 0xfc &&
        rd8(target + 3) == 0x8b && rd8(target + 4) == 0xe5 &&
        rd8(target + 5) == 0x5d && rd8(target + 6) == 0xc3) {
        c->edi = rd32(c->ebp - 4);
        c->esp = c->ebp;
        c->ebp = rd32(c->esp);
        c->esp += 4;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    /* Small alignment/thunk stubs are often just a bare ret that Ghidra does
     * not model as a function. Emulate the return directly. */
    if (rd8(target) == 0xc3) {
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    /* A CRT tail-jump thunk (`ff 25 <abs32>` = jmp *slot): the MSVCR80 __CI*
     * family and other imports reach callers through these. XRC leaves them
     * as overrides (their x87 flow has no static entry depth), so forward to
     * the bound slot target with the guest stack as-is: a tail jump, the
     * target's ret returns straight to the thunk's caller. The x87 argument
     * arrives in c->fa[0..] and the result leaves in c->st0, matching the
     * callers' declared x87_slot effects. */
    if (rd8(target) == 0xff && rd8(target + 1) == 0x25) {
        u32 slot = rd32(target + 2);
        u32 t_ = rd32(slot);
        if (t_ && t_ != target) {
            static unsigned thunk_n;
            if (!(thunk_n++ % 2000))
                fprintf(stderr, "mad2-runtime: jmp-thunk %08x -> %08x (#%u)\n", target, t_, thunk_n);
            if (g_fast_ok == 1) mad2_lf_learn(0, target, t_);
            xrc_dispatch(c, t_);
            return;
        }
        fprintf(stderr, "mad2-runtime: jmp-thunk %08x slot %08x unbound (value %08x)\n",
                target, slot, t_);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    {   /* fmod.dll functions XRC could not translate (x87 stack-depth merges /
         * args-on-the-x87-stack): XRC leaves ~90 of them as dispatch stubs. Rather
         * than die, behave as if the operation failed: FMOD_ERR_INTERNAL, popping the
         * stdcall/thiscall args from the function's own final `ret N`. The audio
         * stack degrades (that sound/DSP op fails) but SoundRT keeps running. */
        Module *fm = module_by_name("fmod.dll");
        if (fm && target >= fm->base && target < fm->base + fm->size && !getenv("MAD2_FMOD_STRICT")) {
            int n = -1;
            for (unsigned i = 0; i < sizeof mad2_fmod_untrans / sizeof mad2_fmod_untrans[0]; i++)
                if (mad2_fmod_untrans[i].a == target) { n = mad2_fmod_untrans[i].n; break; }
            if (n >= 0) {
                static unsigned nf; static u32 seen[64]; int known = 0;
                for (unsigned i = 0; i < nf && i < 64; i++) if (seen[i] == target) known = 1;
                if (!known && nf < 64) {
                    seen[nf++] = target;
                    fprintf(stderr, "mad2-runtime: fmod untranslated %08x -> FMOD_ERR_INTERNAL, ret %d (ra=%08x)\n",
                            target, n, rd32(c->esp));
                }
                c->eax = 33;
                c->eip = rd32(c->esp);
                c->esp += 4 + (u32)n;
                return;
            }
        }
    }
    fprintf(stderr, "mad2-runtime: no translation for %08x (eip %08x esp=%08x)\n", target, c->eip, c->esp);
    /* If the caller reached this target through a `call *imm32` slot, name
     * the slot and its current value: a bound slot holds a fe...... marker,
     * so a non-marker value here means something rewrote the slot. */
    {
        u32 ca = c->eip ? c->eip - 6u : 0;
        if (ca > 0x10000u && rd8(ca) == 0xff && rd8(ca + 1) == 0x15) {
            u32 slot = rd32(ca + 2);
            fprintf(stderr, "mad2-runtime: call-site %08x -> slot %08x = %08x\n",
                    ca, slot, rd32(slot));
        }
    }
    fprintf(stderr, "  ctx: eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
            c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
    if (target >= 0x80000000u && target < 0xf0000000u) {
        fprintf(stderr, "  recent guest heap allocations:\n");
        unsigned start = g_alloc_n > 24 ? g_alloc_n - 24 : 0;
        for (unsigned k = start; k < g_alloc_n; k++) {
            unsigned idx = k & (MAD2_ALLOC_RING - 1);
            fprintf(stderr, "    [%08x,%08x) eip=%08x%s\n",
                    g_alloc_ring[idx].addr, g_alloc_ring[idx].addr + g_alloc_ring[idx].size,
                    g_alloc_ring[idx].eip,
                    (target >= g_alloc_ring[idx].addr &&
                     target < g_alloc_ring[idx].addr + g_alloc_ring[idx].size) ? "  <-- target" : "");
        }
    }
    if (target >= 0x80000000u && target < 0xf0000000u && c->esi) {
        u32 o = rd32(c->esi + 8);
        fprintf(stderr, "  heap-target! [esi]=%08x [esi+8]=%08x", rd32(c->esi), o);
        if (o > 0x7fff0000u && o < 0xf0000000u)
            fprintf(stderr, " [[esi+8]]=%08x [[esi+8]+0x40]=%08x",
                    rd32(o), rd32(o + 0x40));
        fprintf(stderr, "\n");
    }
    {
        extern void xrc_dump_ring(u32 target);
        xrc_dump_ring(target);
    }
    exit(43);
}
