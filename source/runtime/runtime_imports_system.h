/* runtime import handlers: Resources, module handles, CRT start-up, keyboard state, tick/time and disk queries.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_system(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "FindResourceW") || !strcasecmp(s->name, "FindResourceA")) {
        u32 hmod = stack_arg(c, 0), name = stack_arg(c, 1), type = stack_arg(c, 2);
        Module *m = module_for(hmod);
        u32 data = 0, size = 0;
        if (m && pe_find_resource(m, name, type, &data, &size)) {
            u32 ptr = guest_alloc(size);
            memcpy(xrc_mem + ptr, file_images[m - modules] + data, size);
            u32 h = guest_alloc(8);
            wr32(h, ptr);
            wr32(h + 4, size);
            c->eax = h;
            fprintf(stderr, "mad2-runtime: FindResource %s -> %u bytes @ %08x\n", m->name, size, ptr);
        } else {
            fprintf(stderr, "mad2-runtime: FindResource in %s (name=%08x type=%08x) NOT FOUND\n",
                    m ? m->name : "?", name, type);
            c->eax = 0;
        }
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "SizeofResource")) {
        u32 h = stack_arg(c, 1);
        c->eax = h ? rd32(h + 4) : 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "LoadResource")) {
        c->eax = stack_arg(c, 1);   /* our HRSRC already carries the data */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "LockResource")) {
        u32 h = stack_arg(c, 0);
        c->eax = h ? rd32(h) : 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetModuleHandleExW")) {
        /* (flags, name, phmodule). Flags bit 2 = FROM_ADDRESS: the caller
         * passes an address and wants the owning module. Otherwise name is
         * a (wide) module path. AWL init looks itself up this way. */
        u32 flags = stack_arg(c, 0), nm = stack_arg(c, 1), ph = stack_arg(c, 2);
        u32 h = 0x00400000u;
        if ((flags & 4u) && nm) {
            Module *m = module_for(nm);
            if (m) h = m->base;
        } else if (nm) {
            char nb[128]; int k = 0;
            for (; k < 120 && rd16(nm + 2*k); k++) nb[k] = (char)rd16(nm + 2*k);
            nb[k] = 0;
            char *base = strrchr(nb, '\\'); if (!base) base = strrchr(nb, '/');
            Module *m = module_by_name(base ? base + 1 : nb);
            if (m) h = m->base;
        }
        if (ph) wr32(ph, h);
        c->eax = 1;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "GetModuleHandleA") || !strcasecmp(s->name, "GetModuleHandleW")) {
        u32 want = stack_arg(c, 0);
        Module *m = want ? module_by_name(gstr(want)) : NULL;
        c->eax = m ? m->base : (want ? host_dll_handle(gstr(want)) : 0x00400000u);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetProcAddress")) {
        u32 h = stack_arg(c, 0), n = stack_arg(c, 1);
        Module *m = NULL;
        for (unsigned k = 0; k < nmodules; k++)
            if (modules[k].base == h) m = &modules[k];
        Export *e = m ? find_export(m, gstr(n), 0) : NULL;
        if (e) c->eax = e->addr;
        else if (host_dll_name(h)) {
            c->eax = add_stub(host_dll_name(h), gstr(n));
            if (MAD2_VERBOSE) fprintf(stderr, "mad2-runtime: GetProcAddress host %s!%s -> %08x\n", host_dll_name(h), gstr(n), c->eax);
        } else c->eax = 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCommandLineA")) {
        c->eax = guest_str("Mad2.exe");
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetVersion")) {
        c->eax = 0x0a280105u;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetVersionExA") || !strcasecmp(s->name, "GetVersionExW")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            wr32(p + 4, 5);       /* major */
            wr32(p + 8, 1);       /* minor */
            wr32(p + 12, 2600);   /* build */
            wr32(p + 16, 2);      /* VER_PLATFORM_WIN32_NT */
        }
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetProcessHeap")) {
        c->eax = 0x00010000u;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "__getmainargs")) {
        u32 argc = stack_arg(c, 0), argv = stack_arg(c, 1), envp = stack_arg(c, 2);
        u32 av = 0xfd700000u, arg = guest_str("Mad2.exe");
        wr32(av, arg);
        wr32(av + 4, 0);
        if (argc) wr32(argc, 1);
        if (argv) wr32(argv, av);
        if (envp) wr32(envp, 0);
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_initterm_e") || !strcasecmp(s->name, "_initterm")) {
        u32 p = stack_arg(c, 0), end = stack_arg(c, 1);
        /* Observed with p=8 (garbage from the translated CRT walk): a bad
         * range climbs through guest memory invoking whatever nonzero
         * pointers it meets - a `ret 0xc` pseudo-entry then eats 12 bytes
         * of our frame ("bad return from 4200f69d"). Gate the range, and
         * restore esp around each invoke so any ret-N convention is safe. */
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
    if (!strcasecmp(s->name, "_configthreadlocale") || !strcasecmp(s->name, "__setusermatherr") ||
        !strcasecmp(s->name, "_adjust_fdiv")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_encode_pointer") || !strcasecmp(s->name, "_decode_pointer")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "__p__commode") || !strcasecmp(s->name, "__p__fmode")) {
        static u32 commode = 0xfd600000u, fmode = 0xfd600004u;
        c->eax = !strcasecmp(s->name, "__p__fmode") ? fmode : commode;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "__dllonexit") || !strcasecmp(s->name, "_onexit")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_lock") || !strcasecmp(s->name, "_unlock")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_crt_debugger_hook")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_controlfp_s")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "_except_handler4_common") || !strcasecmp(s->name, "_invoke_watson")) {
        fprintf(stderr, "mad2-runtime: fatal CRT handler %s\n", s->name);
        exit(50);
    }
    if (!strcasecmp(s->name, "GetCurrentProcess")) {
        c->eax = 0xffffffffu;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCurrentThreadId")) {
        /* Real per-thread identity: engines compare thread ids for lock
         * ownership and one-shot init; a constant 1 is a cross-thread lie. */
        c->eax = mad2_host_tid();
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCurrentProcessId")) {
#ifdef MAD2_UWP
        c->eax = (u32)GetCurrentProcessId();
#else
        c->eax = (u32)getpid();
#endif
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "IsDebuggerPresent")) {
        c->eax = 0;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetKeyState") && !getenv("MAD2_NO_KEYSTATE")) {
        /* SHORT GetKeyState(int vk): the engine's keyboard layer polls this
         * (igWin32Window::getKeyState + Win32Utils' hotkey fcn both funnel
         * here). Without a handler every poll returns 0 and the engine's
         * whole keyboard - movement included - is dead. High bit = down. */
        u32 vk = stack_arg(c, 0);
        if (vk >= 1 && vk <= 6 && vk != 3) {   /* VK_LBUTTON, RBUTTON, MBUTTON, XBUTTON1/2 */
            unsigned b; mad2_mouse_sample(NULL, NULL, &b);
            static const unsigned char bit[7] = {0, 0, 1, 0, 2, 3, 4};   /* L=0 R=1 M=2 X1=3 X2=4 */
            c->eax = ((b >> bit[vk] & 1u) ? 0x8001u : 0u);
            pop_args(c, 4);
            return 1;
        }
        mad2_refresh_key_snapshot();
        c->eax = mad2_vk_down(vk) ? 0x8001u : 0u;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetAsyncKeyState") && !getenv("MAD2_NO_KEYSTATE")) {
        u32 vk = stack_arg(c, 0);
        if (vk >= 1 && vk <= 6 && vk != 3) {   /* VK_LBUTTON, RBUTTON, MBUTTON, XBUTTON1/2 */
            unsigned b; mad2_mouse_sample(NULL, NULL, &b);
            static const unsigned char bit[7] = {0, 0, 1, 0, 2, 3, 4};   /* L=0 R=1 M=2 X1=3 X2=4 */
            c->eax = ((b >> bit[vk] & 1u) ? 0x8001u : 0u);
            pop_args(c, 4);
            return 1;
        }
        mad2_refresh_key_snapshot();
        c->eax = mad2_vk_down(vk) ? 0x8001u : 0u;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetTickCount")) {
        /* Real elapsed time: engines drive fades, animation and timers from
         * this. A frozen or synthetic value stalls every time-based path. */
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        c->eax = (u32)((u64)ts.tv_sec * 1000ull + (u64)ts.tv_nsec / 1000000ull + (u64)(mad2_clock_ahead * 1e3));
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetSystemTimeAsFileTime")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            wr32(p, 0);
            wr32(p + 4, 0);
        }
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetDiskFreeSpaceA") || !strcasecmp(s->name, "GetDiskFreeSpaceW")) {
        /* (root, *spc, *bps, *freeClusters, *totalClusters): stdcall 5 */
        u32 spc = stack_arg(c, 1), bps = stack_arg(c, 2),
            fc = stack_arg(c, 3), tc = stack_arg(c, 4);
        if (spc) wr32(spc, 8);
        if (bps) wr32(bps, 512);
        if (fc) wr32(fc, 0x00ffffffu);   /* ~64 GiB free */
        if (tc) wr32(tc, 0x00ffffffu);
        c->eax = 1;
        pop_args(c, 20);
        return 1;
    }
    return 0;
}
