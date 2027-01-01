/* Guest stack helpers, MSVC CRT/x87 host shims and pop_args.
 * Part of linux_runtime.c; included there in its original position. */
static u32 stack_arg(XCtx *c, unsigned i) { return rd32(c->esp + 4 + 4 * i); }
static __thread int g_cdecl;     /* of the import this thread is in (was one for all threads: another thread's import in between left the stack wrong) */

/* MSVC CRT x87 math helpers. XRC cannot translate their dynamic x87 paths,
 * so the runtime performs the operation. The argument arrives on the guest
 * x87 stack (c->fa[0] = st0, c->fa[1] = st1, loaded by the caller's XCALLX)
 * and the result leaves in c->st0. Addresses come from the module maps. */
/* MSVC's _ftol2 family. The body is a fixed instruction sequence:
 *   cmp dword [g], 0 / je slow / push ebp / mov ebp,esp / sub esp,8
 *   and esp,-8 / fstp qword [esp] / cvttsd2si eax,[esp] / leave / ret
 * (the fast path). It takes one x87 value and returns an int in eax. XRC
 * cannot translate an entry that pops a value the caller pushed, so detect
 * the sequence and do the conversion here. */
static u32 mad2_ftol2_pattern(XCtx *c, u32 target) {
    /* Fixed 28-byte fast path; bytes 2..5 are the CRT's control-word global,
     * so they are compared as "cmp dword [imm32], 0" only. */
    static const unsigned char tail[] = {
        0x74, 0x2d,                         /* je slow */
        0x55, 0x8b, 0xec,                   /* push ebp; mov ebp,esp */
        0x83, 0xec, 0x08,                   /* sub esp,8 */
        0x83, 0xe4, 0xf8,                   /* and esp,-8 */
        0xdd, 0x1c, 0x24,                   /* fstp qword [esp] */
        0xf2, 0x0f, 0x2c, 0x04, 0x24,       /* cvttsd2si eax,[esp] */
        0xc9, 0xc3,                         /* leave; ret */
    };
    const u8 *p = xrc_mem + target;
    /* x87 slow path (_ftol2 proper): push ebp; mov ebp,esp; sub esp,20h;
     * and esp,-16; fld st0; fst [esp+18h]; fistp qword [esp+10h] */
    static const unsigned char slow[] = {0x55,0x8b,0xec,0x83,0xec,0x20,0x83,0xe4,0xf0,0xd9,0xc0,0xd9,0x54,0x24,0x18,0xdf,0x7c,0x24,0x10};
    if (!memcmp(p, slow, sizeof slow)) {
        /* _ftol2 proper returns a 64-bit integer in edx:eax (fistp qword, then
         * eax=[lo] edx=[hi]). FMOD builds its 32.32 mixer speed from this, so
         * leaving edx stale put a heap pointer in the speed's high word. */
        double v = c->fa[0];
        s64 r = (v >= 9223372036854775808.0 || v < -9223372036854775808.0) ? (s64)0x8000000000000000ull : (s64)v;
        c->eax = (u32)r; c->edx = (u32)((u64)r >> 32);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    if (p[0] != 0x83 || p[1] != 0x3d) return 0;
    if (memcmp(p + 7, tail, sizeof tail)) return 0;
    double v = c->fa[0];
    c->eax = (v >= 2147483648.0 || v < -2147483648.0) ? 0x80000000u : (u32)(s32)v;
    c->eip = rd32(c->esp);
    c->esp += 4;
    return 1;
}

/* MSVC CRT helpers that cannot be translated because they build a frame with
 * ebp while the caller keeps ebp as a general register (frame-pointer
 * omission). Recognise the exact entry sequence and do the work directly.
 *   fastzero_I(dst, bytes): zero with 128-bit stores, no result.
 * Both igCore and other modules link their own copy, so match the bytes. */
static u32 mad2_crt_helpers(XCtx *c, u32 target) {
    const u8 *p = xrc_mem + target;
    /* push ebp; mov ebp,esp; sub esp,4; mov [ebp-4],edi; mov edi,[ebp+8] */
    static const unsigned char fastzero[] = {
        0x55, 0x8b, 0xec, 0x83, 0xec, 0x04, 0x89, 0x7d, 0xfc, 0x8b, 0x7d, 0x08,
    };
    if (!memcmp(p, fastzero, sizeof fastzero)) {
        /* The x86 function ends in plain ret: both calls and tail jumps
         * enter with the return address at [esp]. The caller cleans args.
         * Its SSE loop requires aligned storage and a positive multiple of
         * 128; leave other inputs to the translated implementation rather
         * than inventing semantics for them. */
        u32 dst = rd32(c->esp + 4), bytes = rd32(c->esp + 8);
        if (!dst || (dst & 15u) || !bytes || (bytes & 127u)) return 0;
        memset(xrc_mem + dst, 0, bytes);
        c->ecx = 0;
        memset(&c->x[0], 0, sizeof c->x[0]);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    return 0;
}

/* Targets the runtime services itself (CRT helpers, x87 math): the inline
 * cache must not bind their translated bodies, or the override is skipped on
 * every call after the first. */
static int mad2_is_host_handled(u32 target) {
    const u8 *p = xrc_mem + target;
    static const unsigned char fastzero[] = {
        0x55, 0x8b, 0xec, 0x83, 0xec, 0x04, 0x89, 0x7d, 0xfc, 0x8b, 0x7d, 0x08,
    };
    if (!memcmp(p, fastzero, sizeof fastzero)) return 1;
    if (target >= 0x6000c238u && target <= 0x6000c604u) return 1;
    if (target == 0x1009c6a0u || target == 0x1009c3e0u || target == 0x1009c420u ||
        target == 0x1009c570u || target == 0x1009c930u || target == 0x1009ca20u ||
        target == 0x1009cb20u || target == 0x1009d240u || target == 0x1009db40u) return 1;
    if (target == 0x600271a0u || target == 0x60027290u ||
        target == 0x6002c090u || target == 0x60042f70u) return 1;
#ifdef MAD2_NATIVE32
    if (target >= 0x2402f4f0u && target <= 0x2402fc50u &&
        (target == 0x2402f4f0u || target == 0x2402f640u || target == 0x2402f790u ||
         target == 0x2402f9f0u || target == 0x2402fc50u || target == 0x2402fe40u ||
         target == 0x2402f87au || target == 0x62401d30u ||
         target == 0x624036b0u || target == 0x62402eb0u)) return 1;
    /* ActorInfoLib's _CIfmod thunk is dispatch-served (math table below). */
    if (target == 0x44006ed8u) return 1;
    /* ViewportRTLib's MSVCR80 __CI* thunks (single `jmp *slot`): served by the
     * runtime forwarder below; the icache must not bind them. */
    if (target == 0x6300baa0u || target == 0x6300baa6u || target == 0x6300baacu ||
        target == 0x6300bab2u || target == 0x6300bab8u || target == 0x6300babeu ||
        target == 0x6300bac4u) return 1;
#endif
    return 0;
}

static u32 mad2_crt_math(XCtx *c, u32 target) {
    /* msvcr80's __CI* family: each takes its arguments on the x87 stack
     * (c->fa[0]=st0, c->fa[1]=st1) and leaves the result in c->st0. */
    static const struct { u32 addr; unsigned kind; } table[] = {
#ifdef MAD2_NATIVE32
        /* igMath static CRT helpers, identified from the exported ig* math
         * wrappers: 2402f9f0=cos, 2402fc50=sin, 2402f640=asin,
         * 2402f4f0=acos, 2402fe40=tan, 2402f790=atan. Host libm is a
         * bring-up approximation; x87 exception/control-word edge cases
         * are not claimed equivalent to the original CRT. */
        {0x2402f9f0u,  5}, {0x2402fc50u, 12},
        {0x2402f640u,  2}, {0x2402f4f0u,  1},
        {0x2402fe40u, 15}, {0x2402f790u,  3}, {0x2402f87au,  4},
        /* ActorInfoLib's _CIfmod thunk (jmp [IAT] to MSVCR80!_CIfmod): with
         * the x87_helper declaration XRC routes the thunk itself here. */
        {0x44006ed8u,  8},
#endif
        /* fmod.dll's own static CRT (demo build). Identified from the SSE2
         * libm workers' constants: c6a0 uses ln2 + log polynomial => pow. */
        {0x1009c6a0u, 11}, {0x1009c3e0u, 2}, {0x1009c420u, 1}, {0x1009c570u, 5},
        {0x1009c930u, 12}, {0x1009ca20u, 14}, {0x1009cb20u, 15}, {0x1009d240u, 3},
        {0x1009db40u,  9},   /* _CIlog: fldln2; fyl2x */
        {0x6000c238u,  1}, {0x6000c278u,  2}, {0x6000c2b8u,  3}, {0x6000c2f8u,  4},
        {0x6000c33cu,  5}, {0x6000c37cu,  6}, {0x6000c3bcu,  7}, {0x6000c3fcu,  8},
        {0x6000c440u,  9}, {0x6000c480u, 10}, {0x6000c4c0u, 11}, {0x6000c504u, 12},
        {0x6000c544u, 13}, {0x6000c584u, 14}, {0x6000c5c4u, 15}, {0x6000c604u, 16},
    };
    for (unsigned i = 0; i < sizeof table / sizeof table[0]; i++) {
        if (table[i].addr != target) continue;
        double a = c->fa[0], b = c->fa[1];
        switch (table[i].kind) {
        case  1: c->st0 = __builtin_acos(a); break;
        case  2: c->st0 = __builtin_asin(a); break;
        case  3: c->st0 = __builtin_atan(a); break;
        /* x87 order: st0 = x, st1 = y (MSVC pushes y then x). */
        case  4: c->st0 = __builtin_atan2(b, a); break;
        case  5: c->st0 = __builtin_cos(a); break;
        case  6: c->st0 = cosh(a); break;
        case  7: c->st0 = __builtin_exp(a); break;
        /* Two-argument CRT helpers (_CIfmod/_CIpow/_CIatan2 all open with
         * fstp [esp+8]; fstp [esp]): the FIRST C argument is st1 (b here) and
         * the second is st0 (a). fmod/pow were previously computed with the
         * operands swapped. */
        case  8: c->st0 = __builtin_fmod(b, a); break;
        case  9: c->st0 = a > 0.0 ? __builtin_log(a) : -__builtin_inf(); break;
        case 10: c->st0 = a > 0.0 ? __builtin_log10(a) : -__builtin_inf(); break;
        case 11: c->st0 = __builtin_pow(b, a); break;
        case 12: c->st0 = __builtin_sin(a); break;
        case 13: c->st0 = sinh(a); break;
        case 14: c->st0 = a < 0.0 ? __builtin_nan("") : __builtin_sqrt(a); break;
        case 15: c->st0 = __builtin_tan(a); break;
        case 16: c->st0 = tanh(a); break;
        default: return 0;
        }
        if (getenv("MAD2_MATH_ALL") && (table[i].kind == 4 || table[i].kind == 8 || table[i].kind == 11)) {
            static unsigned nall; if (rd32(c->esp) != 0x2400128du && __atomic_fetch_add(&nall, 1, __ATOMIC_RELAXED) < 120)
                fprintf(stderr, "mad2-mathall: %08x kind=%u a(st0)=%g b(st1)=%g -> %g ra=%08x\n", target, table[i].kind, a, b, c->st0, rd32(c->esp));
        }
        if (getenv("MAD2_MATH_TRACE")) {
            static unsigned nlog;
            double r = c->st0;
            if ((__builtin_isnan(r) || __builtin_isinf(r) || __builtin_isnan(a) || __builtin_isnan(b)) &&
                __atomic_fetch_add(&nlog, 1, __ATOMIC_RELAXED) < 300)
                fprintf(stderr, "mad2-math: %08x kind=%u a=%g b=%g -> %g ra=%08x\n",
                        target, table[i].kind, a, b, r, rd32(c->esp));
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    return 0;
}

static void pop_args(XCtx *c, unsigned nbytes) {
    c->eip = rd32(c->esp);
    c->esp += 4 + (g_cdecl ? 0u : nbytes);
}
