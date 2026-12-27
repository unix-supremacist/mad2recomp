/* Native i386 build wrapper. linux_runtime.c remains the single runtime source.
 * The probe renames only its entry point so --gc-sections can link one real
 * translated module without inventing stubs for the other module tables. */
#ifndef MAD2_NATIVE32
#define MAD2_NATIVE32 1
#endif
#if !defined(__i386__) || __SIZEOF_POINTER__ != 4
#error "linux_runtime32.c requires an i386 compiler target"
#endif
#ifdef MAD2_NATIVE32_PROBE
#define main mad2_runtime_main
#endif
#include "linux_runtime.c"
#ifdef MAD2_NATIVE32_PROBE
#undef main

/* Called after the probe maps the native32 sparse regions. This tests the real
 * runtime's zero-base helpers, not replacement implementations. It deliberately
 * fails until the MAD2_NATIVE32 changes in linux_runtime.c are present. */
static int probe_main_argv_ok;
static void probe_main_argv(XCtx *c) {
    u32 av = stack_arg(c, 1), a0 = rd32(av);
    probe_main_argv_ok = stack_arg(c, 0) == 1 && a0 >= GUEST_STR_START && a0 < GUEST_STR_LIMIT &&
        rd32(av + 4) == 0 && !strcmp(gstr(a0), "Mad2Demo.exe");
    c->eax = 0; c->eip = rd32(c->esp); c->esp += 4;
}

int mad2_native32_probe_memory(void) {
    fprintf(stderr,
            "native32-probe: runtime guest_base=%llx guest_size=%llu stack_top=%08x xrc_mem=%p\n",
            (unsigned long long)GUEST_BASE, (unsigned long long)GUEST_SIZE,
            (unsigned)STACK_TOP, (void *)xrc_mem);
    if ((uintptr_t)xrc_mem != 0 || (unsigned long long)GUEST_BASE != 0) {
        fprintf(stderr, "native32-probe: runtime still needs MAD2_NATIVE32 identity mapping\n");
        return 1;
    }
    setup_main_teb();
    u32 peb = rd32(TEB_ADDR + 0x30);
    if (!peb || !rd32(peb + 0x18)) {
        fprintf(stderr, "native32-probe: TEB->PEB->ProcessHeap FAIL\n");
        return 7;
    }
    fprintf(stderr, "native32-probe: TEB->PEB->ProcessHeap PASS\n");
    wr32(0x80000100u, 0x1234abcdu);
    wr16(0x80000104u, 0x5678u);
    if (rd32(0x80000100u) != 0x1234abcdu || rd16(0x80000104u) != 0x5678u ||
        rd8(0x80000100u) != 0xcdu) return 2;
    xrc_tls_v.teb = TEB_ADDR;
    xrc_seg_fs = TEB_ADDR;
    FS32_SET(0x34u, 0x2468ace0u);
    if (FS32(0x34u) != 0x2468ace0u) return 3;
    u32 text = guest_str("native32-runtime-string");
    if (text < GUEST_STR_START || text >= GUEST_STR_LIMIT ||
        strcmp(gstr(text), "native32-runtime-string")) return 4;
    /* Regression: Wine-derived translated CRT dereferences CS.DebugInfo
     * immediately after InitializeCriticalSectionEx. The old no-op left NULL.
     * The Win32 structure is exactly 24 bytes; preserve the adjacent canary. */
    u32 cs = 0x80000200u, sp = (STACK_TOP - 0x1000u);
    memset(xrc_mem + cs, 0, 24);
    wr32(cs + 24, 0xfeedfaceu);
    wr32(sp, 0x12345678u); wr32(sp + 4, cs);
    wr32(sp + 8, 0x1234); wr32(sp + 12, 0);
    unsigned stub = nstubs;
    snprintf(stubs[stub].dll, sizeof stubs[stub].dll, "kernel32.dll");
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "InitializeCriticalSectionEx");
    XCtx t = {0}; t.esp = sp;
    imported(&t, stub);
    if (!rd32(cs) || rd32(cs + 24) != 0xfeedfaceu ||
        t.esp != sp + 16 || t.eip != 0x12345678u || t.eax != 1) {
        fprintf(stderr, "native32-probe: CS initialization/debug pointer/canary FAIL\n");
        return 5;
    }
    u32 dbg = rd32(cs);
    if (rd32(dbg + 4) != cs || rd32(cs + 4) != 0xffffffffu ||
        rd32(cs + 8) != 0 || rd32(cs + 20) != 0x1234) return 6;
    /* GetModuleFileName arguments are (module, buffer, count), not
     * (buffer, count). A NULL module means the main executable. */
    memset(xrc_mem + 0x80000400u, 0xa5, 256);
    wr32(sp + 4, 0); wr32(sp + 8, 0x80000400u); wr32(sp + 12, 255);
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "GetModuleFileNameA");
    t.esp = sp; imported(&t, stub);
    if (!t.eax || t.eax >= 255 || rd8(0x80000400u + t.eax) != 0 ||
        rd8(0x800004ffu) != 0xa5 || t.esp != sp + 16) {
        fprintf(stderr, "native32-probe: GetModuleFileName output/argc FAIL\n");
        return 8;
    }
    snprintf(stubs[stub].dll, sizeof stubs[stub].dll, "user32.dll");
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "GetMenu");
    wr32(sp + 4, 0x70050001u); t.esp = sp; imported(&t, stub);
    if (t.eax != 0 || t.esp != sp + 8 || t.eip != 0x12345678u) return 9;
    /* Getter ABI: two arguments, preserves return address and style bits. */
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "GetWindowLongA");
    wr32(sp + 8, (u32)-16); t.esp = sp; imported(&t, stub);
    if (t.esp != sp + 12 || t.eip != 0x12345678u) return 10;
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "SetWindowPos");
    wr32(sp + 8, 0); wr32(sp + 12, 0); wr32(sp + 16, 0);
    wr32(sp + 20, 1024); wr32(sp + 24, 768); wr32(sp + 28, 0x14);
    t.esp = sp; imported(&t, stub);
    if (t.eax != 1 || t.esp != sp + 32 || t.eip != 0x12345678u) return 11;
    const char *one_arg_window[] = {"UpdateWindow", "SetForegroundWindow", "SetFocus"};
    for (unsigned k = 0; k < 3; ++k) {
        snprintf(stubs[stub].name, sizeof stubs[stub].name, "%s", one_arg_window[k]);
        t.esp = sp; imported(&t, stub);
        if (t.esp != sp + 8 || t.eip != 0x12345678u) {
            fprintf(stderr, "native32-probe: %s stdcall cleanup FAIL\n", one_arg_window[k]);
            return 12;
        }
    }
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "GetClientRect");
    u32 rect = 0x80000600u;
    wr32(rect + 16, 0xfeedfaceu); wr32(sp + 8, rect);
    t.esp = sp; imported(&t, stub);
    if (t.eax != 1 || t.esp != sp + 12 || rd32(rect) || rd32(rect + 4) ||
        rd32(rect + 8) != 1024 || rd32(rect + 12) != 768 || rd32(rect + 16) != 0xfeedfaceu) return 13;
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "ClientToScreen");
    wr32(rect, 10); wr32(rect + 4, 20); wr32(rect + 8, 0xfeedfaceu);
    t.esp = sp; imported(&t, stub);
    if (t.eax != 1 || t.esp != sp + 12 || rd32(rect) != 10 || rd32(rect + 4) != 20 ||
        rd32(rect + 8) != 0xfeedfaceu) return 14;
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "ClipCursor");
    wr32(sp + 4, rect); t.esp = sp; imported(&t, stub);
    if (t.eax != 1 || t.esp != sp + 8 || rd32(rect + 8) != 0xfeedfaceu) return 15;
    snprintf(stubs[stub].dll, sizeof stubs[stub].dll, "XINPUT1_3.dll");
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "#5");
    wr32(sp + 4, 1); t.esp = sp; imported(&t, stub);
    if (t.esp != sp + 8 || t.eip != 0x12345678u) return 21;
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "#2");
    wr32(sp + 4, 0); wr32(sp + 8, 0x80000700u); t.esp = sp; imported(&t, stub);
    if (t.eax != 0x48Fu || t.esp != sp + 12) return 22;
    fprintf(stderr, "native32-probe: XInputEnable / disconnected-pad ordinals PASS\n");
    snprintf(stubs[stub].name, sizeof stubs[stub].name, "SetClassLongA");
    wr32(sp + 4, 0x70050001u); wr32(sp + 8, (u32)-14); wr32(sp + 12, 0x70040001u);
    t.esp = sp; imported(&t, stub);
    if (t.eax != 0 || t.esp != sp + 16) return 19;
    wr32(sp + 12, 0); t.esp = sp; imported(&t, stub);
    if (t.eax != 0x70040001u || t.esp != sp + 16) return 20;
    fprintf(stderr, "native32-probe: class-long previous value and ABI PASS\n");
    setenv("MAD2_DEMO", "1", 1);
    if (game_main_address() != 0x00402230u) {
        fprintf(stderr, "native32-probe: demo entry selection FAIL\n");
        return 16;
    }
    const XrcFn fake[] = {{0x00402230u, probe_main_argv}};
    const Mad2ModuleDesc desc = {.fns = fake, .nfns = 1};
    Module old_module = modules[0]; unsigned old_count = nmodules;
    modules[0] = (Module){.name = "Mad2.exe", .base = 0x00400000u, .size = 0x13000u, .desc = &desc};
    nmodules = 1;
    call_game_main(&modules[0]);
    modules[0] = old_module; nmodules = old_count;
    if (!probe_main_argv_ok) {
        fprintf(stderr, "native32-probe: game main argc/argv pointer array FAIL\n");
        return 18;
    }
    unsetenv("MAD2_DEMO");
    if (game_main_address() != 0x004021d0u) return 17;
    fprintf(stderr, "native32-probe: separate retail/demo entry selection PASS\n");
    fprintf(stderr, "native32-probe: ClipCursor input preservation and ABI PASS\n");
    fprintf(stderr, "native32-probe: ClientToScreen POINT and ABI PASS\n");
    fprintf(stderr, "native32-probe: exact 16-byte client RECT PASS\n");
    fprintf(stderr, "native32-probe: one-argument window ABI PASS\n");
    fprintf(stderr, "native32-probe: SetWindowPos ABI PASS\n");
    fprintf(stderr, "native32-probe: GetWindowLong ABI PASS\n");
    fprintf(stderr, "native32-probe: SDL window has no Win32 menu; stdcall cleanup PASS\n");
    fprintf(stderr, "native32-probe: GetModuleFileName output/argc PASS\n");
    fprintf(stderr, "native32-probe: critical-section DebugInfo and exact 24-byte layout PASS\n");
    fprintf(stderr, "native32-probe: real runtime memory, portable FS/TLS, guest_str PASS (string=%08x)\n", text);
    return 0;
}
#endif
