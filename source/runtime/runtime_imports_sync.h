/* runtime import handlers: TLS, critical sections, thread handles, exceptions and known-folder lookups.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_sync(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "TlsAlloc")) {
        c->eax = tls_next < 64 ? tls_next++ : 0xffffffffu;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "TlsFree")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "TlsSetValue")) {
        u32 i = stack_arg(c, 0), v = stack_arg(c, 1);
        if (i < 64) {
            tls_values[i] = v;
            /* Write the TEB TlsSlot as well: real Win32 stores TLS in the
             * TEB, so translated code reading fs:[0xE10+4i] directly must see
             * values set through this import (and vice versa). */
            u32 fs = xrc_seg_fs;
            if (fs >= TEB_ADDR && fs < TEB_ADDR + 0x10000u)
                wr32(fs + 0xE10u + 4u * i, v);
        }
        if (getenv("MAD2_TRACE_TLS"))
            fprintf(stderr, "mad2-runtime: TlsSetValue tesp=%08x idx=%u val=%08x\n", c->esp, i, v);
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "TlsGetValue")) {
        /* Honest Windows semantics: return the stored value, NULL when unset.
         * The CRT's __getptd handles NULL by allocating its own _ptd; the old
         * fabricated-PTD hack broke that (zeroed CRT state -> silent
         * __CRT_INIT failures). Read through the TEB slot so direct fs:[0xE10]
         * readers and this import agree on one storage. */
        u32 i = stack_arg(c, 0);
        u32 fs = xrc_seg_fs;
        c->eax = (i < 64 && fs >= TEB_ADDR && fs < TEB_ADDR + 0x10000u)
            ? rd32(fs + 0xE10u + 4u * i)
            : (i < 64 ? tls_values[i] : 0);
        pop_args(c, 4);
        return 1;
    }
    if (!strncmp(s->name, "_Bink", 5) && strchr(s->name, '@')) {
        /* binkw32: the movies (native_bink.h). What it does not know fails soft. Arg bytes come from the @N suffix. */
        u32 nb = (u32)atoi(strrchr(s->name, '@') + 1);
        if (mad2_movie_call(s->name, c)) { pop_args(c, nb); return 1; }
        static unsigned nlog;
        if (nlog++ < 20) fprintf(stderr, "mad2-runtime: Bink stub %s (returns 0)\n", s->name);
        c->eax = 0;
        pop_args(c, nb);
        return 1;
    }
    if (!strcasecmp(s->name, "GetLastError")) {
        c->eax = g_tl_last_error;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "SetLastError")) {
        g_tl_last_error = stack_arg(c, 0);
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "InitializeCriticalSection") ||
        !strcasecmp(s->name, "InitializeCriticalSectionAndSpinCount") ||
        !strcasecmp(s->name, "InitializeCriticalSectionEx") ||
        !strcasecmp(s->name, "EnterCriticalSection") ||
        !strcasecmp(s->name, "LeaveCriticalSection") ||
        !strcasecmp(s->name, "DeleteCriticalSection") ||
        !strcasecmp(s->name, "TryEnterCriticalSection")) {
#ifdef MAD2_NATIVE32
        if (!strncasecmp(s->name, "InitializeCriticalSection", 25)) {
            /* RTL_CRITICAL_SECTION is 24 bytes on the guest ABI. A translated
             * CRT may immediately write DebugInfo->Spare[0]; no-op init only
             * appeared to work when the ELF64 arena made guest NULL writable.
             * Do not clear neighboring CRT globals or guess a larger size. */
            u32 cs = stack_arg(c, 0), dbg = guest_alloc(32);
            wr32(dbg + 4, cs);
            wr32(dbg + 8, dbg + 8);
            wr32(dbg + 12, dbg + 8);
            wr32(cs + 0, dbg);
            wr32(cs + 4, 0xffffffffu);
            wr32(cs + 8, 0);
            wr32(cs + 12, 0);
            wr32(cs + 16, 0);
            wr32(cs + 20, !strcasecmp(s->name, "InitializeCriticalSection") ? 0 : stack_arg(c, 1));
        }
#else
        /* Legacy ELF64 bring-up CS path. No blanket zeroing of CRT memory. */
#endif
        c->eax = 1;
        if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) {
            u32 cs_ = stack_arg(c, 0), ra_ = rd32(c->esp);
            if (!strcasecmp(s->name, "EnterCriticalSection")) mad2_cs_enter(cs_);
            else if (!strcasecmp(s->name, "LeaveCriticalSection")) mad2_cs_leave(cs_);
            else if (!strcasecmp(s->name, "TryEnterCriticalSection")) c->eax = (u32)mad2_cs_try(cs_);
            else if (!strcasecmp(s->name, "DeleteCriticalSection")) mad2_cs_delete(cs_);
            else {
                mad2_cs_init(cs_, ra_);
                { static unsigned n_; if (ra_ >= MAD2_FMOD_LO && ra_ < MAD2_FMOD_HI && n_++ < 3)
                    fprintf(stderr, "mad2-cs: real FMOD critical section %08x (ra %08x, %s)\n", cs_, ra_, s->name); }
            }
        }
        if (!strcasecmp(s->name, "InitializeCriticalSectionEx")) { pop_args(c, 12); return 1; }
        pop_args(c, !strcasecmp(s->name, "InitializeCriticalSectionAndSpinCount") ? 8 : 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCurrentThread")) {
        c->eax = 1;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "DuplicateHandle")) {
        /* (hSrcProc, hSrc, hDstProc, lpDstHandle, access, inherit, opts):
         * stdcall 7 args. Store a distinct fake handle at lpDstHandle. */
        u32 lpDst = stack_arg(c, 3);
        u32 src = stack_arg(c, 1);
        static u32 next_fake = 0x70000100u;
        if (lpDst) wr32(lpDst, src ? src : next_fake++);
        c->eax = 1;
        pop_args(c, 28);
        return 1;
    }
    if (!strcasecmp(s->name, "RaiseException")) {
#ifdef _WIN32
        __atomic_fetch_add(&mad2_winprof_raise_calls, 1, __ATOMIC_RELAXED);
#endif
        u32 code = stack_arg(c, 0), flags = stack_arg(c, 1), na = stack_arg(c, 2);
        u32 pa = stack_arg(c, 3);
        fprintf(stderr, "mad2-runtime: RaiseException(code=%08x flags=%08x nargs=%u) args@%08x:",
                code, flags, na, pa);
        for (u32 k = 0; k < na && k < 6; k++)
            fprintf(stderr, " %08x", pa ? rd32(pa + 4 * k) : 0);
        fprintf(stderr, "\n");
        if (code == 0xc0000417u) {   /* CRT invalid parameter: dump guest stack candidates */
            { void *bt[80]; int n = backtrace(bt, 80);
              fprintf(stderr, "mad2-runtime: invalid-parameter host backtrace (%d):\n", n);
              backtrace_symbols_fd(bt, n, 2); }
            fprintf(stderr, "mad2-runtime: invalid-parameter guest stack:");
            for (u32 k = 0; k < 160; k++) {
                u32 v = rd32(c->esp + 4 * k);
                if (v >= 0x10000000u && v < 0x80000000u) fprintf(stderr, " %08x", v);
            }
            fprintf(stderr, "\n");
        }
        if (code == 0xe06d7363u && pa && na >= 3) {
            /* C++ throw args: {magic, pObject, pTypeInfo, pDtor, pThrowInfo}.
             * The MSVC type_info name is the decorated class name. */
            u32 obj = rd32(pa + 4), ti = rd32(pa + 8);
            char nm[160] = {0};
            if (ti) {
                u32 np = rd32(ti + 4);
                for (int k = 0; np && k < 150 && xrc_mem[np + k]; k++) nm[k] = (char)xrc_mem[np + k];
            }
            fprintf(stderr, "mad2-dbg: throw obj=%08x vt=%08x typeinfo=%08x name=%s\n",
                    obj, obj ? rd32(obj) : 0, ti, nm[0] ? nm : "?");
            if (obj) {
                fprintf(stderr, "mad2-dbg: _com_error dwords:");
                for (int k = 0; k < 12; k++) fprintf(stderr, " %08x", rd32(obj + 4 * k));
                fprintf(stderr, "\n");
            }
        }
        if (code == 0x406d1388u) {
            /* MSVC `SetThreadName`: a purely informational exception, raised
             * only so a debugger can label the thread. Nothing in game code
             * handles it, so continue at the return address. Letting it fall
             * through to the generic path walks a SEH chain that has no
             * handler for it and the process dies in this debug helper. */
            c->eip = rd32(c->esp);
            c->esp += 4 + 16;              /* return slot + 4 stdcall args */
            return 1;
        }
        if (code == 0xe06d7363u) {
            /* MSVC C++ throw: walk the FS:[0] SEH chain and honor the
             * frame handlers' disposition, kernel-style. */
            u32 rec = guest_alloc(0x60);
            wr32(rec + 0x00, code);
            wr32(rec + 0x04, 0);           /* flags: continuable first pass */
            wr32(rec + 0x08, 0);
            wr32(rec + 0x0c, c->eip);       /* exception address */
            wr32(rec + 0x10, na > 5 ? 5 : na);
            for (u32 k = 0; k < na && k < 5; k++)
                wr32(rec + 0x14 + 4 * k, stack_arg(c, 3 + k));
            u32 ctx = guest_alloc(0x2d0);   /* x86 CONTEXT */
            wr32(ctx + 0x00, 0x10007u);     /* ContextFlags: CONTROL|INTEGER|FULL */
            /* x86 CONTEXT offsets: Esp=0xC4, Ebp=0xB4, Eip=0xB8, Ebx=0xA0,
             * Esi=0xA4, Edi=0x9C, Eax=0xB0-> actually Eax=0xB0, Ecx=0xA8,
             * Edx=0xAC, Ebp=0xB4, Eip=0xB8, Esp=0xC4 */
            wr32(ctx + 0xB0, c->eax); wr32(ctx + 0xA8, c->ecx); wr32(ctx + 0xAC, c->edx);
            wr32(ctx + 0xA0, c->ebx); wr32(ctx + 0xA4, c->esi); wr32(ctx + 0x9C, c->edi);
            wr32(ctx + 0xB4, c->ebp); wr32(ctx + 0xB8, c->eip); wr32(ctx + 0xC4, c->esp);
            u32 chain = rd32(xrc_seg_fs);
            u32 scratch = c->esp - 0x800;
            u32 catch_frame = 0;
            int links = 0;
            while (chain && chain != 0xffffffffu && links < 24) {
                u32 handler = rd32(chain + 4);
                u32 disp = call_guest(handler, rec, chain, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: SEH frame %08x handler %08x -> %u\n",
                        chain, handler, disp);
                if (disp == 1) { catch_frame = chain; break; }   /* ExecuteHandler */
                if (disp == 2) break;                            /* ContinueExecution */
                chain = rd32(chain);
                links++;
            }
            if (catch_frame) {
                /* Second pass: unwind inner frames; the catching frame's
                 * handler runs the local unwinds and calls its EXCEPT
                 * funclet, whose tail-jump continues the establishment to
                 * its return — the sentinel longjmps back to us. */
                u32 inner = rd32(xrc_seg_fs);
                wr32(rec + 0x04, 6);   /* EXCEPTION_UNWINDING|EXIT_UNWIND */
                while (inner && inner != 0xffffffffu && inner != catch_frame) {
                    u32 h = rd32(inner + 4);
                    call_guest(h, rec, inner, ctx, 0, scratch);
                    inner = rd32(inner);
                }
                wr32(rec + 0x04, 6);
                u32 h = rd32(catch_frame + 4);
                u32 rv = call_guest(h, rec, catch_frame, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: except pass returned %08x\n", rv);
                /* The establishment has now completed inside our nested
                 * call. Resume in ITS caller: the MSVC registration record
                 * sits at ebp-0x10, so ebp = catch_frame + 0x10 and
                 * [ebp+4] is the caller's return address. */
                u32 est_ebp = catch_frame + 0x10;   /* [ebp]=saved, [ebp+4]=RA */
                u32 ret = rd32(est_ebp + 4);
                {
                    fprintf(stderr, "  frame dump at %08x:\n", catch_frame);
                    for (int k = -6; k <= 12; k++)
                        fprintf(stderr, "   [%08x] %08x\n", catch_frame + 4 * k,
                                rd32(catch_frame + 4 * k));
                }
                if (!(ret > 0x400000u && ret < 0xf0000000u)) {
                    /* FPO catcher (no ebp frame): the registration record
                     * sits at entry_esp - 12 (push -1, push handler, push
                     * chain), so the function's return address is at
                     * catch_frame + 0xC and its post-call esp is
                     * catch_frame + 0x10. (Observed: the retail AWL walk
                     * helper 420078a0, frame 6ffbedc4, RA 4200833d.) */
                    u32 fpo_ret = rd32(catch_frame + 0x0c);
                    if (fpo_ret > 0x400000u && fpo_ret < 0xf0000000u) {
                        ret = fpo_ret;
                        est_ebp = catch_frame + 0x0c;
                        c->esp = est_ebp + 4;
                    }
                }
                if (ret > 0x400000u && ret < 0xf0000000u) {
                    c->eax = rv;
                    if (c->esp != est_ebp + 4) c->ebp = est_ebp;
                    c->eip = ret;
                    if (c->esp != est_ebp + 4) c->esp = est_ebp + 8;
                    wr32(xrc_seg_fs, rd32(catch_frame));
                    fprintf(stderr, "mad2-runtime: SEH resume in caller eip=%08x esp=%08x eax=%08x\n",
                            c->eip, c->esp, c->eax);
                    pop_args(c, 16);
                    return 1;
                }
                fprintf(stderr, "mad2-runtime: bad establishment return %08x\n", ret);
            }
            fprintf(stderr, "mad2-runtime: unhandled C++ throw (no frame caught it)\n");
        }
        c->eax = 0;
        pop_args(c, 16);
        return 1;   /* no SEH: the engine flow continues past the raise */
    }
    if (!strcasecmp(s->name, "ResumeThread") || !strcasecmp(s->name, "SuspendThread")) {
        c->eax = 0;  /* previous suspend count: not suspended */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetExitCodeThread")) {
        u32 pc = stack_arg(c, 1);
        if (pc) wr32(pc, 0);
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "SHCreateDirectoryExW") || !strcasecmp(s->name, "SHCreateDirectoryExA")) {
        u32 pdir = stack_arg(c, 1);
        char d[1024];
        u32 n = 0;
        if (pdir) {
            while (n < sizeof d - 1) {
                u32 ch = !strcasecmp(s->name, "SHCreateDirectoryExW")
                             ? rd16(pdir + 2 * n) : xrc_mem[pdir + n];
                if (!ch) break;
                d[n++] = (char)ch;
            }
        }
        d[n] = 0;
        for (u32 k = 0; k < n; k++) if (d[k] == '\\') d[k] = '/';
        c->eax = (mkdir(d, 0755) == 0) ? 0 : 183u;   /* S_OK / already exists */
        fprintf(stderr, "mad2-runtime: SHCreateDirectory(%s) -> %u\n", d, c->eax);
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "SHGetSpecialFolderPathA") || !strcasecmp(s->name, "SHGetSpecialFolderPathW")) {
        /* (hwnd, pszPath, csidl, fCreate): stdcall 4. The original game saves under Documents; like the mod
         * (SaveDir=saves) we use <game dir>/saves, or MAD2_SAVE_DIR. Returns TRUE. */
        u32 p = stack_arg(c, 1);
        char dir[1024]; mad2_save_dir(dir, sizeof dir);
        fprintf(stderr, "mad2-runtime: %s(csidl=%x buf=%08x) -> %s\n", s->name, stack_arg(c, 2), p, dir);
        if (p) for (u32 k = 0; k <= strlen(dir); k++) {
            if (!strcasecmp(s->name, "SHGetSpecialFolderPathW")) wr16(p + 2 * k, (u16)(u8)dir[k]); else xrc_mem[p + k] = (u8)dir[k];
        }
        c->eax = 1;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "SHGetFolderPathW") || !strcasecmp(s->name, "SHGetFolderPathA")) {
        /* (hwnd, folder, token, flags, path): stdcall 5. Give the engine a
         * real writable directory for its saves/settings. */
        u32 p = stack_arg(c, 4);
        fprintf(stderr, "mad2-runtime: %s(folder=%x buf=%08x) ra=%08x\n", s->name, stack_arg(c, 1), p, rd32(c->esp));
        char dir[1024]; mad2_save_dir(dir, sizeof dir);
        if (p) {
            for (u32 k = 0; k <= strlen(dir); k++) {
                if (!strcasecmp(s->name, "SHGetFolderPathW"))
                    wr16(p + 2 * k, (u16)(u8)dir[k]);
                else
                    xrc_mem[p + k] = dir[k];
            }
        }
        c->eax = 0;   /* S_OK */
        pop_args(c, 20);
        return 1;
    }
    return 0;
}
