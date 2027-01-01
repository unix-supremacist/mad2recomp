/* Module startup, guest main thread, crash handler and program entry point.
 * Part of linux_runtime.c; included there in its original position. */
static void load_module(unsigned i) {
    Module *m = &modules[i];
    m->desc = &mad2_modules[i];
    snprintf(m->name, sizeof m->name, "%s", m->desc->name);
    m->base = m->desc->base;
    m->size = m->desc->size;
    m->entry = m->desc->entry;
    char path[512];
    const char *exe_image = !strcmp(m->desc->name, "Mad2.exe") ? getenv("MAD2_EXE_IMAGE") : NULL;
    if (exe_image && *exe_image) snprintf(path, sizeof path, "%s", exe_image);
#ifdef MAD2_UWP
    else if (getenv("MAD2_RECOMP_DIR")) snprintf(path, sizeof path, "%s/%s", getenv("MAD2_RECOMP_DIR"), m->desc->name);
#endif
    else snprintf(path, sizeof path, "%s/%s", getenv("MAD2_RETAIL") ? "input/recomp-retail" : "input/recomp", m->desc->name);
    FILE *f = fopen(path, "rb");
    if (!f && getenv("MAD2_RETAIL")) { snprintf(path, sizeof path, "input/recomp/%s", m->desc->name); f = fopen(path, "rb"); }
    if (!f) { fprintf(stderr, "mad2-runtime: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    file_images[i] = malloc((size_t)n);
    if (!file_images[i] || fread(file_images[i], 1, (size_t)n, f) != (size_t)n) die("cannot read module");
    fclose(f);
    file_sizes[i] = (size_t)n;
#ifdef MAD2_NATIVE32
    native32_map(m->base, m->size, m->name);
#endif
    copy_pe(m, i);
    read_exports(m, i);
    read_imports(m, i);
}

static void call_entry(Module *m) {
    if (!m->entry) return;
    if (!strcmp(m->name, "msvcr80.dll")) {
        /* Its CRT init now runs: the map covers the gcc cold paths and
         * __wine_call_gcc_ctors that previously died at 0x600149fc. Other
         * modules import its lock table, so skipping left _lock broken. */
        fprintf(stderr, "mad2-runtime: msvcr80 DllMain enabled (map fixed)\n");
        if (getenv("MAD2_MSVCR_INIT_OFF")) {
            /* Its __initterm_e walks the C initializer table, and XRC emits a
             * call to the return address past that call instead of continuing.
             * The game only imports msvcr80's allocator/string routines, which
             * need no C++ static construction, so skip the init walk. */
            fprintf(stderr, "mad2-runtime: skipping msvcr80 DllMain (MAD2_MSVCR_INIT_OFF)\n");
            return;
        }
    }
    if (!strcmp(m->name, "AWL.dll") && !getenv("MAD2_AWL_REAL")) {
        /* Audio bring-up: the AWL CRT's internal config/locale EH is a
         * deferred crater. Skip DllMain (CRT stays uninit) and stub the
         * whole engine-facing export band 0x420150c0..0x420166b0 so the
         * engine's audio/config calls short-circuit cleanly. */
        fprintf(stderr, "mad2-runtime: skipping AWL DllMain (audio deferred)\n");
        return;
    }
    if (!strcmp(m->name, "AWL.dll") && !getenv("MAD2_AWL_REAL")) {
        /* bring-up: the audio subsystem's Init tail (FUN_42009ca0, called
         * by the exported Init at 0x420150c0) walks deep into MSXML and
         * C++ EH; stub it to a bare ret. Init still returns its
         * setne(arg) result, so callers see success. Audio stays silent. */
        xrc_mem[0x42000000u + 0x9ca0] = 0xc3;
        /* the audio-config XML loader (FUN_42014bf0) throws via
         * _com_issue_errorex when its DOM methods fail; stub it too. */
        xrc_mem[0x42000000u + 0x14bf0] = 0xc3;
        fprintf(stderr, "mad2-runtime: AWL audio-init @42009ca0 + config-loader @42014bf0 stubbed\n");
    }
    if (!strcmp(m->name, "TfbHavokLibrary.dll") && !getenv("MAD2_HAVOK_REAL")) {
        fprintf(stderr, "mad2-runtime: skipping TfbHavokLibrary DllMain (CRT init needs more work)\n");
        return;
    }
    if (!strcmp(m->name, "AWL.dll"))
        fprintf(stderr, "mad2-dbg: AWL [42041610] before DllMain = %08x\n", rd32(0x42041610u));
    static XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = STACK_TOP - 0x400;
    c.fcw = mad2_fcw_init();
    c.mxcsr = 0x1f80;
    if (!strcmp(m->name, "Mad2.exe")) {
        u32 argv = c.esp + 0x40;
        u32 arg0 = guest_str("Mad2.exe");
        wr32(argv, arg0);
        wr32(argv + 4, 0);
        wr32(c.esp + 0x00, 0xfffffff0u);
        wr32(c.esp + 0x04, 1);
        wr32(c.esp + 0x08, argv);
        wr32(c.esp + 0x0c, 0);
    } else {
        wr32(c.esp + 0x00, 0xfffffff0u);
        wr32(c.esp + 0x04, m->base);  /* HINSTANCE */
        wr32(c.esp + 0x08, 1);        /* DLL_PROCESS_ATTACH */
        wr32(c.esp + 0x0c, 0);        /* reserved */
    }
    /* Call the PE AddressOfEntryPoint (the real _DllMainCRTStartup). The Ghidra
     * "crt_entry" (e.g. igCore 0x200832ef) is only the inner SEH body: the PE
     * entry stub (igCore 0x200833e5) does __security_init_cookie, then passes
     * reason in EDX/reserved in ECX/hinst via a stack push. Calling the body
     * directly left ECX/EDX zero, so every DLL took the DLL_THREAD_DETACH path
     * and __CRT_INIT never ran (crtheap stayed NULL -> R6030 later). */
    u32 entry_addr = m->entry;
    if (m->desc && m->desc->crt_entry && m->desc->crt_entry != m->entry)
        fprintf(stderr, "mad2-runtime: %s crt_entry %08x != PE entry %08x (using PE entry)\n",
                m->name, m->desc->crt_entry, m->entry);
    XFn f = translation_of(entry_addr);
    if (!f) {
        fprintf(stderr, "mad2-runtime: no translation of %s entry %08x\n", m->name, entry_addr);
        exit(48);
    }
    fprintf(stderr, "mad2-runtime: %s %s base=%08x entry=%08x\n",
            !strcmp(m->name, "Mad2.exe") ? "exe" : "DllMain", m->name, m->base, entry_addr);
    mad2_gil_acquire();
    f(&c);
    mad2_gil_release();
    fprintf(stderr, "mad2-runtime: %s %s returned eax=%u eip=%08x\n",
            !strcmp(m->name, "Mad2.exe") ? "exe" : "DllMain", m->name, c.eax, c.eip);
}

static u32 game_main_address(void) {
    /* Demo: 0x403990 is the CRT's main (__tmainCRTStartup calls it); it runs
     * AWL::Win::Aspyr::Init, then invokes the engine's game entry 0x402230.
     * Entering 0x402230 directly skipped the launcher's init chain. */
    return getenv("MAD2_DEMO") ? 0x00403990u : 0x004021d0u;
}

static void call_game_main(Module *m) {
    XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = STACK_TOP - 0x1000;
    c.fcw = mad2_fcw_init();
    c.mxcsr = 0x1f80;
    u32 argv = guest_alloc(8);
    wr32(argv, guest_str(getenv("MAD2_DEMO") ? "Mad2Demo.exe" : "Mad2.exe"));
    wr32(argv + 4, 0);
    wr32(c.esp + 0x00, 0xfffffff0u);
    if (getenv("MAD2_DEMO")) {
        /* 0x403990 is WinMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow);
         * its 0x401b10 argument parser compares argv strings against known
         * demo levels (ConvoyChase_Demo/title_Demo/Waterhole_Demo/global)
         * and exits on an unrecognised or empty command line. */
        const char *lvl = getenv("MAD2_DEMO_LEVEL");
        if (!lvl || !*lvl) lvl = "ConvoyChase_Demo";
        wr32(c.esp + 0x04, 0x00400000u);        /* hInstance */
        wr32(c.esp + 0x08, 0);                  /* hPrevInstance */
        wr32(c.esp + 0x0c, guest_str(lvl));     /* lpCmdLine */
        wr32(c.esp + 0x10, 1);                  /* nCmdShow: SW_SHOWNORMAL */
    } else {
        wr32(c.esp + 0x04, 1);             /* argc */
        wr32(c.esp + 0x08, argv);          /* argv is char**, not char* */
        wr32(c.esp + 0x0c, 0);             /* envp */
        wr32(c.esp + 0x10, 0);
    }
    XFn f = translation_of(game_main_address());
    if (!f) {
        fprintf(stderr, "mad2-runtime: game_main %08x was not translated\n", game_main_address());
        exit(51);
    }
    fprintf(stderr, "mad2-runtime: entering %s game_main %08x (native CRT bootstrap)\n",
            getenv("MAD2_DEMO") ? "demo" : "retail", game_main_address());
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_debug_alarm;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);
    /* Crash class (flaky exit 139, 30-250s in): a silent SIGSEGV gave nothing
     * to work with. Dump the fault site, the guest call site, the dispatch
     * ring, and a host backtrace before dying. */
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_crash_signal;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    mad2_close_init();
    const char *game_alarm = getenv("MAD2_HANG_ALARM");
    /* Opt-in only. A default here looks exactly like the game quitting by
     * itself on a slower machine, where bootstrap legitimately takes longer. */
    unsigned hang_secs = (game_alarm && atoi(game_alarm) > 0) ? (unsigned)atoi(game_alarm) : 0;
    if (hang_secs) alarm(hang_secs);
    mad2_gil_acquire();
    f(&c);
    mad2_gil_release();
    alarm(0);
    fprintf(stderr, "mad2-runtime: game_main returned eax=%08x eip=%08x\n", c.eax, c.eip);
    mad2_sync_stats_dump("game_main return");
    /* The game quitting with an error after a load is a silent failure: dump
     * the dispatch ring so the last 64 guest calls before the return show the
     * failing sequence (same format as the fatal-path dump). */
    fprintf(stderr, "mad2-runtime: last 256 dispatch targets before return:\n");
    for (unsigned i = 0; i < 256; i++) {
        unsigned k = (g_disp_n + i) & (MAD2_RING_N-1);
        fprintf(stderr, " %08x<-%08x", g_disp_ring[k], g_disp_ra[k]);
        if (i % 8 == 7) fprintf(stderr, "\n");
    }
    (void)m;
}

static void visit_module(Module *m, unsigned char *state) {
    unsigned idx = (unsigned)(m - modules);
    if (!strcmp(m->name, "Mad2.exe")) return;
    if (state[idx] == 2) return;
    if (state[idx] == 1) return;
    state[idx] = 1;
    for (unsigned j = 0; j < m->nimports; j++) {
        Module *dep = module_by_name(m->imports[j].dll);
        if (dep && dep != m) visit_module(dep, state);
    }
    state[idx] = 2;
    call_entry(m);
}

static void setup_main_teb(void) {
    memset(xrc_mem + TEB_ADDR, 0, 0x1000);
    wr32(TEB_ADDR + 0x00, 0xffffffffu);
    wr32(TEB_ADDR + 0x04, STACK_TOP);
    wr32(TEB_ADDR + 0x08, STACK_TOP);
    wr32(TEB_ADDR + 0x18, TEB_ADDR);
    wr32(TEB_ADDR + 0x2c, GUEST_TLS_ARRAY);
#ifdef MAD2_NATIVE32
    /* The translated CRT walks FS:[18h]->PEB->ProcessHeap directly,
     * without calling GetProcessHeap. A real pointer chain is required. */
    u32 peb = guest_alloc(0x1000);
    wr32(peb + 0x18, 0x00010000u); /* same handle as GetProcessHeap */
    wr32(TEB_ADDR + 0x30, peb);
#endif
    xrc_tls_v.teb = TEB_ADDR;
    xrc_seg_fs = TEB_ADDR;
}

#if defined(MAD2_WIN32PC) && defined(MAD2_NATIVE32)
/* The first thing this program does: it claims the places of the engine's libraries and of the game's memory. Later its own memory, or a library of Windows, may lie there already ("code 2" at the start). native32_map
 * uses what is claimed (mmap in win_compat.h). */
__attribute__((constructor(101))) static void mad2_win_claim(void) {
    for (unsigned i = 0; i < MAD2_MODULE_COUNT; i++) if (mad2_modules[i].base >= 0x10000000u) {
        const char *n = mad2_modules[i].name; u32 z = mad2_modules[i].size; if (z < 0xc0000u && (!strcmp(n, "ScriptInfoLib.dll") || !strcmp(n, "ViewerCommonLib.dll") || !strcmp(n, "AWL.dll"))) z = 0xc0000u;          /* bigger in the full game */
        VirtualAlloc((void *)(uintptr_t)mad2_modules[i].base, (z + 0x1ffffu) & ~0xffffu, MEM_RESERVE, PAGE_READWRITE); }
    for (u32 mb = 1024; mb >= 384 && !VirtualAlloc((void *)0x80000000u, mb << 20, MEM_RESERVE, PAGE_READWRITE); mb -= 64) { }          /* as much as there is; guest_main_thread finds out how much */
}
#endif
#include "native_pc.h"
static void *guest_main_thread(void *arg) {
    (void)arg; g_guest_main_tid = pthread_self();
    mad2_lod_setup();
    mad2_fmod_init();
    const char *ha = getenv("MAD2_HANG_ALARM");
    if (ha && atoi(ha) > 0) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = on_debug_alarm;
        sa.sa_flags = SA_SIGINFO;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGALRM, &sa, NULL);
        alarm((unsigned)atoi(ha));
    }
#ifdef MAD2_NATIVE32
    /* Sparse guest heap. The engine's allocator grows from 0x80000000 and
     * touched past 0xA0000000 (512 MB was too small), but the full 1.5 GB
     * window left DXVK no room (VmSize hit 2.1 GB of the 3 GB 32-bit
     * address space before CreateDevice). 1 GB is the midpoint to test. */
#ifdef _WIN32   /* Windows counts all of it as used at once: with little memory left (or a small paging file) less must do */
#ifdef MAD2_HOST64
    for (u32 mb = 1024; mb >= 384 && !g_heap_limit; mb -= 128) if (VirtualAlloc(xrc_mem + 0x80000000u, (size_t)mb << 20, MEM_COMMIT, PAGE_READWRITE)) g_heap_limit = 0x80000000u + (mb << 20);
    if (!g_heap_limit) native32_map(0x80000000u, 0x18000000u, "guest heap");      /* says what is wrong and ends */
#else
    for (u32 mb = 1024; mb > 384; mb -= 128) { if (VirtualAlloc((void *)0x80000000u, mb << 20, MEM_COMMIT, PAGE_READWRITE) || VirtualAlloc((void *)0x80000000u, mb << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { g_heap_limit = 0x80000000u + (mb << 20); if (mb < 1024) fprintf(stderr, "mad2-runtime: only %u MB of memory for the game\n", mb); break; } }
    if (!g_heap_limit) { g_heap_limit = 0xc0000000u; native32_map(0x80000000u, 0x18000000u, "guest heap"); g_heap_limit = 0x98000000u; }
#endif
#else
    native32_map(0x80000000u, 0x40000000u, "guest heap");
#endif
    native32_map(STACK_TOP - 0x04000000u, 0x04000000u, "guest stacks");
    native32_map(GUEST_STR_START, GUEST_STR_LIMIT - GUEST_STR_START, "guest strings");
    native32_map(GUEST_TLS_ARRAY, 0x10000u, "TLS array");
    native32_map(TEB_ADDR, 0x10000u, "TEBs");
#ifdef MAD2_HOST64
    native32_map(MAD2_AREA64, MAD2_AREA64_SIZE, "D3D objects");
#endif
    fprintf(stderr, "mad2-runtime: native32 identity-pointer mappings, non-executable guest images\n");
    mad2_pc();
    mad2_boot_stage("initializing guest memory");
#else
    void *p = mmap((void *)(uintptr_t)GUEST_BASE, GUEST_SIZE + 0x1000,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE,
                   -1, 0);
    if (p == MAP_FAILED) { perror("mmap guest"); return 2; }
    if ((uintptr_t)p != GUEST_BASE) die("guest memory is not at the fixed base");
#endif

    setup_main_teb();

    nmodules = MAD2_MODULE_COUNT;
    mad2_init_module_desc();
    if (getenv("MAD2_RETAIL")) {
        /* Retail builds of the three modules whose code differs from the demo's
         * (bases are identical): size, entry and CRT entry. */
        static const struct { const char *n; u32 size, entry, crt; } rd[] = {
            {"ScriptInfoLib.dll",   0x000ae000u, 0x4a030b98u, 0x4a030a82u},
            {"ViewerCommonLib.dll", 0x000bb000u, 0x56033801u, 0x560336ebu},
            {"AWL.dll",             0x000ad000u, 0x4201b4e2u, 0x4201b3ecu},
        };
        for (unsigned k = 0; k < MAD2_MODULE_COUNT; k++)
            for (unsigned j = 0; j < 3; j++)
                if (!strcmp(mad2_modules[k].name, rd[j].n)) {
                    mad2_modules[k].size = rd[j].size;
                    mad2_modules[k].entry = rd[j].entry;
                    mad2_modules[k].crt_entry = rd[j].crt;
                }
        fprintf(stderr, "mad2-runtime: MAD2_RETAIL module descriptors applied\n");
    }
    fprintf(stderr, "mad2-runtime: loading %u modules\n", nmodules);
    mad2_boot_stage("loading %u engine modules", nmodules);
    for (unsigned i = 0; i < nmodules; i++) load_module(i);
    bind_imports();
    mad2_ws_init();
    mad2_step_init();
    mad2_oob_init();
    mad2_lf_init();
    mad2_sliders_init();
    mad2_screencopy_init();
    mad2_bones_init();
    mad2_names_init();
    mad2_savefix_init();
    mad2_eng_init();
    mad2_cv_init();
    mad2_lua_init();
    mad2_boot_stage("engine modules bound; running CRT + engine init");
    /* The host is SSE2-capable (the whole 32-bit build is compiled with SSE2).
     * The translated TfbHavokLibrary CRT detector did not run under this
     * runtime, leaving __sse2_available = 0, so _ftol2 took its untranslated
     * x87 slow path. Set the flag to use the translated fast path. */
    if (module_by_name("TfbHavokLibrary.dll")) wr32(0x5a3498b8u, 1);
    {   /* fmod.dll links its own CRT: set ITS __sse2_available too, found by the
         * _ftol2_sse prologue (cmp [flag],0 / je / push ebp / mov ebp,esp /
         * sub esp,8 / and esp,-8 / fstp qword [esp]); the flag address differs
         * between the demo and retail fmod.dll. */
        Module *fm = module_by_name("fmod.dll");
        static const unsigned char sig[] = {0x74,0x2d,0x55,0x8b,0xec,0x83,0xec,0x08,0x83,0xe4,0xf8,0xdd,0x1c,0x24};
        if (fm) for (u32 a = fm->base; a + 21 < fm->base + fm->size; a++) {
            const u8 *q = xrc_mem + a;
            if (q[0] == 0x83 && q[1] == 0x3d && q[6] == 0x00 && !memcmp(q + 7, sig, sizeof sig)) {
                u32 flag = rd32(a + 2);
                fprintf(stderr, "mad2-runtime: fmod _ftol2_sse at %08x, forcing sse2 flag %08x\n", a, flag);
                wr32(flag, 1);
                break;
            }
        }
    }

    unsigned char state[MAD2_MODULE_COUNT] = {0};
    for (unsigned i = 0; i < nmodules; i++) visit_module(&modules[i], state);
    mad2_boot_stage("engine init complete; entering game");
    /* Force igCore's core-class meta registration.  The engine's own
     * bootstrap registers the core classes (igMemoryContext et al) before
     * any subsystem builds its objects; our lazy trigger (getClassMetaSafe
     * on first meta access) starves, so the igMemoryContext meta-fields
     * (k_staticPool/k_bootstrapPool) are still NULL when the audio context
     * is constructed -> the pool pointer lands as a garbage flag (0x8) and
     * the first big FMOD allocation dies through it (fault 0x41610).
     * Calling arkRegister here is exactly what the lazy path would do. */
    {
        const char *af = getenv("MAD2_ARK_FORCE");
        if (!af || strcmp(af, "0") != 0) {
            mad2_boot_stage("forcing engine bootstrap (igRefAlchemy)");
            call_guest(0x200415a0u, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            /* igRefAlchemy chains initBootstrap+initCore but not igArkCore::init,
             * which flips isArkRegisterAllowed (the ark core +0x16 flag).  Without
             * it getClassMetaSafeInternal bails before registering any class meta
             * (k_staticPool/k_bootstrapPool stay NULL and the first big allocation
             * dies through the garbage pool pointer). */
            {
                u32 core = rd32(0x201972b0u);
                if (core) call_guest_ecx(0x200383a0u, core, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            }
            /* Now that the ark core exists and isArkRegisterAllowed is set, the
             * lazy class registrations can run.  Trigger igMemoryContext's (its
             * arkRegister builds the k_staticPool/k_bootstrapPool meta-fields);
             * in a real boot the engine reaches this via meta access in the level
             * pipeline, but our audio bring-up needs it earlier. */
            call_guest(0x20035910u, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            if (getenv("MAD2_FMOD_TRACE"))
                fprintf(stderr, "mad2-fmod: after igRefAlchemy arkcore=%08x arkflag=%02x kstatic=%08x kboot=%08x\n",
                        rd32(0x201972b0u), rd32(0x201972b0u) ? (unsigned)rd32(rd32(0x201972b0u) + 0x16u) & 0xffu : 0u,
                        rd32(0x201967c4u), rd32(0x20195f74u));
        }
    }
    /* __CRT_INIT (now reached via the real PE entry) runs __mtinit,
     * _MTInitLocks and the lock-index setup itself; the manual invokes that
     * used to paper over the skipped CRT init caused R6031-style double init
     * and are removed. */


    for (unsigned i = 0; i < nmodules; i++)
        if (!strcmp(modules[i].name, "Mad2.exe")) {
            mad2_boot_stage("starting game (entry %08x)", modules[i].entry);
            call_game_main(&modules[i]);
        }
    fprintf(stderr, "mad2-runtime: all entries returned\n");
    mad2_sync_stats_dump("all entries returned");
    return NULL;
}

/* Crash handler for the flaky SIGSEGV class: before dying, print the fault
 * address, the guest call site in flight, the last 64 dispatched guest calls,
 * and a host backtrace. A silent exit 139 was undiagnosable. */
static void on_crash_signal(int sig, siginfo_t *si, void *ctx) {
    if (sig == SIGSEGV && g_wp_armed && si && g_wp_lo &&
        (uintptr_t)si->si_addr >= (g_wp_lo & ~0xfffu) && (uintptr_t)si->si_addr < (g_wp_lo & ~0xfffu) + 0x1000) {
        mprotect((void *)(uintptr_t)(g_wp_lo & ~0xfffu), 0x1000, PROT_READ | PROT_WRITE);
        g_wp_armed = 0;
        if ((uintptr_t)si->si_addr >= g_wp_lo && (uintptr_t)si->si_addr < g_wp_hi && g_wp_hits++ < 40) {
            void *bt[8]; int d = backtrace(bt, 8);
            char b[160]; int n = snprintf(b, sizeof b, "mad2-fmod: WP store addr=%p guest_eip=%08x\n", si->si_addr, g_cur_guest_eip);
            (void)!write(2, b, (size_t)n);
            backtrace_symbols_fd(bt, d, 2);
        }
        return;
    }
    char buf[320];
    unsigned long host_pc = ctx ? MAD2_HOST_PC(ctx) : 0;
    int n = snprintf(buf, sizeof buf,
        "\nmad2-runtime: CRASH signal=%d fault_addr=%p guest_eip=%08x tid=%d host_pc=%08lx\n",
        sig, si ? si->si_addr : NULL, g_cur_guest_eip, (int)syscall(SYS_gettid), host_pc);
    if (n > 0) (void)!write(2, buf, (size_t)n);
#ifdef MAD2_HOST64
    if (si && (u8 *)si->si_addr >= xrc_mem && (u8 *)si->si_addr - xrc_mem < 0x100000000ll) {
        n = snprintf(buf, sizeof buf, "mad2-runtime: the fault is at guest address %08x\n", (u32)((u8 *)si->si_addr - xrc_mem)); (void)!write(2, buf, (size_t)n); }
#endif
    if (getenv("MAD2_DUMP")) {
        u32 a = (u32)strtoul(getenv("MAD2_DUMP"), NULL, 16), len = 0x300;
        for (u32 o = 0; o < len; o += 16) { char l[128]; snprintf(l, sizeof l, "DUMP %08x: %08x %08x %08x %08x\n", a + o, rd32(a + o), rd32(a + o + 4), rd32(a + o + 8), rd32(a + o + 12)); (void)!write(2, l, strlen(l)); }
    }
    if (getenv("MAD2_SCAN_PAT")) {
        u32 pat = (u32)strtoul(getenv("MAD2_SCAN_PAT"), NULL, 16), hits = 0;
        for (u32 a = getenv("MAD2_SCAN_LO") ? (u32)strtoul(getenv("MAD2_SCAN_LO"), NULL, 16) : 0x80000000u; a < (getenv("MAD2_SCAN_HI") ? (u32)strtoul(getenv("MAD2_SCAN_HI"), NULL, 16) : 0x90000000u) && hits < 40; a += 4)
            if (rd32(a) == pat) {
                char b2[96]; int m2 = snprintf(b2, sizeof b2, "mad2-scan: %08x holds %08x (prev %08x)\n", a, pat, rd32(a - 4));
                (void)!write(2, b2, (size_t)m2); hits++;
            }
    }
    {
        extern void xrc_dump_ring(u32 target);
        xrc_dump_ring(g_cur_guest_eip);
    }
    void *bt[60];
    int depth = backtrace(bt, 60);
    backtrace_symbols_fd(bt, depth, 2);
    fsync(2);
    signal(sig, SIG_DFL);
    raise(sig);
}

#ifdef MAD2_UWP
static volatile int g_uwp_guest_done;
static void *uwp_guest_tramp(void *arg) {
    void *r = guest_main_thread(arg);
    __atomic_store_n(&g_uwp_guest_done, 1, __ATOMIC_RELEASE);
    return r;
}
int mad2_game_main(void) {
    mad2_reserve_guest();
#else
int main(void) {
#endif
    /* XInitThreads() MUST be the first Xlib call in the process. SDL3's X11
     * backend uses Xlib (XSetTextProperty on title changes) from guest/worker
     * threads; without early XInitThreads the mixed use corrupts the request
     * stream and the connection dies mid-write (the "X connection broken" /
     * XIO EFAULT/EAGAIN mystery deaths). */
    mad2_x11_handle();
    mad2_sync_ra = &g_cur_guest_eip;
    g_trace_dispatch = getenv("MAD2_TRACE_DISPATCH") != NULL;
    {
        struct timespec _ts;
        clock_gettime(CLOCK_MONOTONIC, &_ts);
        start_monotonic = _ts.tv_sec;
    }
    /* One dedicated big-stack thread runs the whole guest flow. Raising
     * RLIMIT_STACK instead would make EVERY thread (DXVK, SDL) inherit an
     * enormous default stack and exhaust the 32-bit address space. */
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, (size_t)64 * 1024 * 1024);
    pthread_t t;
#ifdef MAD2_UWP
    if (pthread_create(&t, &attr, uwp_guest_tramp, NULL) != 0) die("cannot start guest thread");
    pthread_attr_destroy(&attr);
    {
        extern void mad2_uwp_pump_events(void);
        while (!__atomic_load_n(&g_uwp_guest_done, __ATOMIC_ACQUIRE)) { mad2_uwp_pump_events(); usleep(2000); }
    }
#else
    if (pthread_create(&t, &attr, guest_main_thread, NULL) != 0) die("cannot start guest thread");
    pthread_attr_destroy(&attr);
#endif
    pthread_join(t, NULL);
    return 0;
}

#ifdef MAD2_PGO_GEN
/* PGO instrumentation build: SIGUSR1 flushes the profile so the harness can stop the game with a kill. */
extern int __llvm_profile_write_file(void);
static void mad2_pgo_sig(int sig) { (void)sig; __llvm_profile_write_file(); }
__attribute__((constructor)) static void mad2_pgo_init(void) { signal(SIGUSR1, mad2_pgo_sig); }
#endif
#ifdef MAD2_PGO_GEN
extern int __cxa_atexit(void (*)(void *), void *, void *);
int atexit(void (*f)(void)) { return __cxa_atexit((void (*)(void *))f, 0, 0); }
#endif
