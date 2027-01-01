/* runtime import handlers: Sleep/exit, CRT helpers, interlocked operations, heap functions and audio stubs.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_runtime(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "Sleep")) {
        /* A no-op here makes the engine's frame limiter spin a whole core at
         * 100% while the GPU sits idle. Honour the request on the guest thread;
         * the guest is cooperative, so blocking it is what Windows would do. */
        u32 ms = stack_arg(c, 0);
        {
            static time_t gate_after = -1;
            if (gate_after < 0) {
                const char *g = getenv("MAD2_WAIT_GATE");
                gate_after = g ? (time_t)atol(g) : 0;
            }
            if (gate_after) {
                struct timespec _ts;
                clock_gettime(CLOCK_MONOTONIC, &_ts);
                if (_ts.tv_sec >= (time_t)start_monotonic + gate_after) {
                    static unsigned sn;
                    if (sn++ < 300)
                        fprintf(stderr, "mad2-sleep: t=%ld th=%lu ms=%u eip=%08x\n",
                                _ts.tv_sec, (unsigned long)pthread_self(), ms,
                                g_cur_guest_eip);
                }
            }
        }
        if (ms) {
            struct timespec ts;
            ts.tv_sec = (time_t)(ms / 1000u);
            ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
            mad2_gil_release();
            double wh = wh_in(); nanosleep(&ts, NULL); wh_out(WH_SLEEP, wh);
            mad2_gil_acquire();
        } else {
            mad2_gil_yield();
        }
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "UnhandledExceptionFilter") || !strcasecmp(s->name, "SetUnhandledExceptionFilter")) {
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "TerminateProcess") || !strcasecmp(s->name, "ExitProcess")) {
        fprintf(stderr, "mad2-runtime: ignoring ExitProcess/TerminateProcess (bring-up)\n");
        c->eax = 0;
        pop_args(c, !strcasecmp(s->name, "TerminateProcess") ? 8 : 4);
        return 1;
    }
    if (!strcasecmp(s->name, "_exit") || !strcasecmp(s->name, "exit")) {
        /* MAD2_ANY_LEVEL: the demo exe's startLevel whitelist (function
         * 00401b10: stricmp against ConvoyChase_Demo / title_Demo /
         * Waterhole_Demo / global, else push 0; call exit) quits on retail level
         * names. Skip exactly that call site: return into the code after it and
         * drop the pushed argument, which the original flow never pushes when a
         * name matches. */
        if (getenv("MAD2_ANY_LEVEL") && rd32(c->esp) == 0x00401b82u) {
            fprintf(stderr, "mad2-runtime: MAD2_ANY_LEVEL: skipped demo level-whitelist exit\n");
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 8;   /* return address + the pushed 0 */
            return 1;
        }
        exit((int)stack_arg(c, 0));
    }
    if (!strcasecmp(s->name, "_cexit")) {
        exit(0);
    }
    if (!strcasecmp(s->name, "_ismbblead")) {
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "_XcptFilter")) {
        c->eax = 1;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_amsg_exit")) {
        exit((int)stack_arg(c, 0));
    }
    if (!strcasecmp(s->name, "memcpy")) {
        u32 d = stack_arg(c, 0), src = stack_arg(c, 1), n = stack_arg(c, 2);
        memcpy(xrc_mem + d, xrc_mem + src, n);
        c->eax = d;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_acmdln")) {
        c->eax = guest_str("Mad2.exe");
        pop_args(c, 0);
        return 1;
    }
    /* Interlocked*: real atomics. Guest threads run truly in parallel (the GIL is opt-in), and the old read-then-write
     * shims lost updates when two threads raced (fmod.dll's refcounts/flags, igCore, Havok). */
    if (!strcasecmp(s->name, "InterlockedCompareExchange")) {
        u32 dest = stack_arg(c, 0), exchange = stack_arg(c, 1), comparand = stack_arg(c, 2);
        u32 old = comparand;
        __atomic_compare_exchange_n((u32 *)(xrc_mem + dest), &old, exchange, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
        c->eax = old;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "InterlockedIncrement")) {
        u32 dest = stack_arg(c, 0);
        c->eax = __atomic_add_fetch((u32 *)(xrc_mem + dest), 1u, __ATOMIC_SEQ_CST);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "InterlockedDecrement")) {
        u32 dest = stack_arg(c, 0);
        c->eax = __atomic_sub_fetch((u32 *)(xrc_mem + dest), 1u, __ATOMIC_SEQ_CST);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "InterlockedExchange")) {
        u32 dest = stack_arg(c, 0), value = stack_arg(c, 1);
        c->eax = __atomic_exchange_n((u32 *)(xrc_mem + dest), value, __ATOMIC_SEQ_CST);
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "InterlockedExchangeAdd")) {   /* TfbHavokLibrary; returns the initial value */
        u32 dest = stack_arg(c, 0), value = stack_arg(c, 1);
        c->eax = __atomic_fetch_add((u32 *)(xrc_mem + dest), value, __ATOMIC_SEQ_CST);
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "_initterm_e") || !strcasecmp(s->name, "_initterm")) {
        u32 p = stack_arg(c, 0), end = stack_arg(c, 1);
        /* Range-gate + per-invoke esp restore: garbage table entries with
         * ret-N conventions eat the handler's frame otherwise (the
         * "bad return from 4200f69d" class). See the twin handler above. */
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
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "__set_app_type") || !strcasecmp(s->name, "_set_app_type")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "HeapCreate")) {
        c->eax = 0x00010000u;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "HeapDestroy")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "HeapSize")) {
        u32 p = stack_arg(c, 2);
        c->eax = guest_block_size(p);   /* 0xffffffff when not our block */
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "HeapReAlloc")) {
        u32 flags = stack_arg(c, 1), p = stack_arg(c, 2), n = stack_arg(c, 3);
        c->eax = guest_realloc(p, n, flags);
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "HeapAlloc") || !strcasecmp(s->name, "malloc")) {
        int is_malloc = !strcasecmp(s->name, "malloc");
        u32 n = stack_arg(c, is_malloc ? 0 : 2);
        c->eax = guest_try_alloc(n);
        /* malloc is msvcr80 cdecl (caller cleans); KERNEL32 HeapAlloc is
         * stdcall with 3 args the callee must pop. A wrong choice here
         * drifts the guest stack 12 bytes per call until a ret pops garbage. */
        pop_args(c, is_malloc ? 0 : 12);
        return 1;
    }
    if (!strcasecmp(s->name, "HeapFree")) {
        u32 p = stack_arg(c, 2);
        c->eax = guest_free(p);
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "free")) {
        c->eax = 0;
        guest_free(stack_arg(c, 0));
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") || !strcasecmp(s->dll, "MSACM32.dll") ||
        !strcasecmp(s->name, "GetDesktopWindow") || !strcasecmp(s->name, "PropVariantClear")) {
        if (mad2_winmm_import(c, (Import *)s)) return 1;
    }
    if (!strcasecmp(s->dll, "fmod.dll") && !strcasecmp(s->name, "FMOD_Memory_Initialize")) {
        /* Audio is optional in this build. Report initialisation failure so
         * igAudioContext::open takes its own error path and never constructs
         * backend state. The six-argument import cleans its own stack. */
        c->eax = 1;                     /* nonzero FMOD_RESULT */
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->dll, "fmod.dll") &&
        !strcmp(s->name, "?createSound@System@FMOD@@QAG?AW4FMOD_RESULT@@PBDIPAUFMOD_CREATESOUNDEXINFO@@PAPAVSound@2@@Z")) {
        /* FMOD::System::createSound(name, mode, exinfo, &sound) __stdcall
         * (MSVC QAG mangling: this on the stack). Audio stays off: fail the
         * call like the backend init above and null the out sound pointer so
         * igAudio takes its error path instead of dereferencing a stub. */
        u32 out = stack_arg(c, 4);
        if (out) wr32(out, 0);
        c->eax = 1;                     /* nonzero FMOD_RESULT */
        pop_args(c, 20);
        return 1;
    }
    return 0;
}
