/* runtime import handlers: Environment/command line, string and locale helpers, CRT/Wine/file I/O fallbacks.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_crt(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "GetEnvironmentStringsW")) {
        /* MSVC's __crtGetEnvironmentStringsA returns NULL for an EMPTY
         * block (it sizes by walking strings; zero strings -> bail), which
         * real Windows never produces. Return one real variable. */
        static const char env[] = "PATH=C:\\";
        u32 p = guest_str("");
        u32 k = 0;
        for (const char *s = env; *s; s++, k += 2) {
            wr16(p + k, (u16)(u8)*s);
        }
        wr16(p + k, 0);       /* terminate "PATH=C:\" */
        wr16(p + k + 2, 0);   /* empty string = block terminator */
        c->eax = p;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetEnvironmentStringsA")) {
        c->eax = guest_str("");
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "FreeEnvironmentStringsA") || !strcasecmp(s->name, "FreeEnvironmentStringsW")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCommandLineW")) {
        c->eax = guest_str("Mad2.exe");
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetModuleFileNameA") || !strcasecmp(s->name, "GetModuleFileNameW")) {
        u32 h = stack_arg(c, 0), buf = stack_arg(c, 1), n = stack_arg(c, 2);
        int wide = !strcasecmp(s->name, "GetModuleFileNameW");
        Module *m = h ? module_for(h) : NULL;
        const char *name = m ? m->name : host_dll_name(h);
        if (!name) name = "Mad2.exe";
        const char *dir = getenv("MAD2_GAME_DIR");
        if (!dir) dir = ".";
        char path[768];
        snprintf(path, sizeof path, "%s/%s", dir, name);
        /* Guest code splits Windows backslashes; the file boundary converts
         * them back to Linux paths. No drive letter or Wine dependency. */
        for (char *p = path; *p; ++p) if (*p == '/') *p = '\\';
        size_t len = strlen(path);
        c->eax = 0;
        if (buf && n) {
            u32 copy = len < n ? (u32)len : n - 1;
            for (u32 i = 0; i <= copy; ++i) {
                u32 ch = i < copy ? (u8)path[i] : 0;
                if (wide) wr16(buf + 2 * i, ch);
                else xrc_mem[buf + i] = (u8)ch;
            }
            c->eax = len < n ? (u32)len : n;
        }
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "WideCharToMultiByte")) {
        u32 w = stack_arg(c, 2), wl = stack_arg(c, 3), m = stack_arg(c, 4), ml = stack_arg(c, 5);
        int term = (wl == 0xffffffffu);  /* NUL-terminated input: Windows counts the terminator */
        u32 n = 0;
        if (w) {
            for (u32 i = 0; term || i < wl; i++) {
                u32 ch = xrc_mem[w + i * 2] | ((u32)xrc_mem[w + i * 2 + 1] << 8);
                if (!ch) break;
                if (m && (!ml || n < ml)) xrc_mem[m + n] = ch < 128 ? (u8)ch : '?';
                n++;
            }
            if (m && (!ml || n < ml)) xrc_mem[m + n] = 0;
            if (term) n++;  /* include the terminating NUL in the return */
        }
        c->eax = n;
        pop_args(c, 32);
        return 1;
    }
    if (!strcasecmp(s->name, "MultiByteToWideChar")) {
        u32 m = stack_arg(c, 2), ml = stack_arg(c, 3), w = stack_arg(c, 4), wl = stack_arg(c, 5);
        int term = (ml == 0xffffffffu);  /* NUL-terminated input: Windows counts the terminator */
        u32 n = 0;
        if (m) {
            for (u32 i = 0; term || i < ml; i++) {
                u8 ch = xrc_mem[m + i];
                if (!ch) break;
                if (w && (!wl || n < wl)) {
                    xrc_mem[w + n * 2] = ch;
                    xrc_mem[w + n * 2 + 1] = 0;
                }
                n++;
            }
            if (w && (!wl || n < wl)) {
                xrc_mem[w + n * 2] = 0;
                xrc_mem[w + n * 2 + 1] = 0;
            }
            if (term) n++;  /* include the terminating NUL in the return */
        }
        c->eax = n;
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->name, "GetStdHandle")) {
        u32 n = stack_arg(c, 0);
        c->eax = (n == 0xfffffff6u || n == 0xfffffff5u || n == 0xfffffff4u) ? n : 0xfffffff4u;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "WriteFile") && mad2_fh(stack_arg(c, 0))) {
        /* (hFile, buf, n, &written, overlapped): a real file handle from CreateFileA: write to the host file. */
        FILE *wf = mad2_fh(stack_arg(c, 0)); u32 b = stack_arg(c, 1), n = stack_arg(c, 2), done = stack_arg(c, 3), ovl = stack_arg(c, 4);
        size_t w = 0; int werr = 0;
        errno = 0;
        if (b && n) {
            w = fwrite(xrc_mem + b, 1, n, wf);
            if (w != n) werr = (int)mad2_winerr(errno ? errno : EIO);
            else if (fflush(wf) != 0) werr = (int)mad2_winerr(errno ? errno : EIO);
        }
        { u32 k = (stack_arg(c, 0) - 0x70020000u) / 4; if (k < MAD2_MAX_FH && strstr(g_fh_name[k], "save_game")) mad2_save_open = (int)k + 1; }      /* until it is closed: native_close.h */
        if (n && w == n && !werr) mad2_cv_note_write(xrc_mem + b, n);
        if (ovl) { wr32(ovl + 0, (u32)werr); wr32(ovl + 4, (u32)w); }
        if (done) wr32(done, (u32)w);
        if (werr) {
            g_tl_last_error = (u32)werr;
            c->eax = 0;
            { static unsigned nl; if (nl++ < 12) fprintf(stderr, "mad2-save: WriteFile h=%08x %u bytes FAILED error=%d\n", stack_arg(c, 0), n, werr); }
            pop_args(c, 20);
            return 1;
        }
        if (ovl && getenv("MAD2_OVL_PENDING")) {
            u32 hev = rd32(ovl + 16);
            if (hev) mad2_event_set(hev, 1);
            g_tl_last_error = 997;   /* ERROR_IO_PENDING */
            c->eax = 0;
            pop_args(c, 20);
            return 1;
        }
        c->eax = 1;
        { static unsigned nl; if (nl++ < 12) fprintf(stderr, "mad2-save: WriteFile h=%08x %u bytes -> %zu\n", stack_arg(c, 0), n, w); }
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "WriteFile") || !strcasecmp(s->name, "ReadFile")) {
        if (!strcasecmp(s->name, "WriteFile")) {
            u32 b = stack_arg(c, 1), n = stack_arg(c, 2);
            u32 done = stack_arg(c, 4);
            if (b && n <= 0x10000) {
                /* Real output for console/unknown handles: the MSVC CRT's
                 * io layer aborts (R600x-family, silent exit 255) when its
                 * own _write reports failure; writing the bytes to the host
                 * stderr and reporting the true count keeps it alive and
                 * makes any later CRT fatal message visible. */
                fwrite(xrc_mem + b, 1, n, stderr);
                fflush(stderr);
                if (done) wr32(done, n);
                c->eax = 1;
                pop_args(c, 20);
                return 1;
            }
        }
        u32 done = stack_arg(c, 4);
        if (done) wr32(done, 0);
        c->eax = 1;
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "GetFileType")) {
        c->eax = 2;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetACP")) {
        c->eax = 1252;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "SetHandleCount")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetStartupInfoA") || !strcasecmp(s->name, "GetStartupInfoW")) {
        u32 p = stack_arg(c, 0);
        if (p) memset(xrc_mem + p, 0, 68);
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "IsValidCodePage") || !strcasecmp(s->name, "IsValidLocale")) {
        c->eax = 1;
        pop_args(c, strcasecmp(s->name, "IsValidLocale") ? 4 : 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCPInfo")) {
        u32 p = stack_arg(c, 1);
        if (p) {
            memset(xrc_mem + p, 0, 20);
            xrc_mem[p] = 1;       /* MaxCharSize */
            xrc_mem[p + 2] = '?'; /* DefaultChar */
        }
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetOEMCP")) {
        c->eax = 437;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetSystemDefaultLCID") || !strcasecmp(s->name, "GetUserDefaultLCID")) {
        c->eax = 0x0409;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetStringTypeW") || !strcasecmp(s->name, "GetStringTypeA")) {
        int a = !strcasecmp(s->name, "GetStringTypeA");
        u32 cch = stack_arg(c, a ? 2 : 2);
        u32 out = stack_arg(c, a ? 4 : 3);
        if (out) memset(xrc_mem + out, 0, cch * 2 + 2);
        c->eax = 1;
        pop_args(c, a ? 20 : 16);
        return 1;
    }
    if (!strcasecmp(s->name, "LCMapStringW") || !strcasecmp(s->name, "LCMapStringA")) {
        int a = !strcasecmp(s->name, "LCMapStringA");
        u32 src = stack_arg(c, a ? 2 : 2), cch = stack_arg(c, a ? 3 : 3);
        u32 dst = stack_arg(c, a ? 4 : 4), cchd = stack_arg(c, a ? 5 : 5);
        u32 n = cch < cchd ? cch : cchd;
        if (dst && src) memcpy(xrc_mem + dst, xrc_mem + src, a ? n : n * 2);
        c->eax = n;
        pop_args(c, a ? 24 : 24);
        return 1;
    }
    if (!strcasecmp(s->name, "GetLocaleInfoA") || !strcasecmp(s->name, "GetLocaleInfoW")) {
        u32 buf = stack_arg(c, 2), cch = stack_arg(c, 3);
        if (buf && cch) {
            xrc_mem[buf] = '1';
            if (cch > 1) xrc_mem[buf + 1] = 0;
        }
        c->eax = 1;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "_malloc_crt") || !strcasecmp(s->name, "malloc") ||
        !strcasecmp(s->name, "_calloc_crt") || !strcasecmp(s->name, "calloc")) {
        int is_malloc = !strcasecmp(s->name, "_malloc_crt");
        int is_calloc = !strcasecmp(s->name, "calloc");
        if (!is_malloc && !is_calloc) {
            u32 n = stack_arg(c, 0);
            c->eax = guest_try_alloc(n);
            pop_args(c, 4);
            return 1;
        }
        u32 n = is_malloc ? stack_arg(c, 0) : stack_arg(c, 0) * stack_arg(c, 1);
        c->eax = guest_try_alloc(n);
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "_free_crt") || !strcasecmp(s->name, "free") ||
        !strcasecmp(s->name, "_realloc_crt") || !strcasecmp(s->name, "realloc")) {
        if (!strcasecmp(s->name, "_realloc_crt") || !strcasecmp(s->name, "realloc")) {
            c->eax = guest_realloc(stack_arg(c, 0), stack_arg(c, 1), 0);
            pop_args(c, 8);
        } else {
            guest_free(stack_arg(c, 0));
            c->eax = 0;
            pop_args(c, 4);
        }
        return 1;
    }
    if (!strcasecmp(s->name, "DisableThreadLibraryCalls")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "LoadLibraryA") || !strcasecmp(s->name, "LoadLibraryW") ||
        !strcasecmp(s->name, "LoadLibraryExA") || !strcasecmp(s->name, "LoadLibraryExW")) {
        u32 p = stack_arg(c, 0);
        Module *m = p ? module_by_name(gstr(p)) : NULL;
        c->eax = m ? m->base : (p ? host_dll_handle(gstr(p)) : 0);
        if (!m && !c->eax) fprintf(stderr, "mad2-runtime: LoadLibrary failed for %s\n", p ? gstr(p) : "(null)");
        pop_args(c, (!strcasecmp(s->name, "LoadLibraryExA") || !strcasecmp(s->name, "LoadLibraryExW")) ? 12 : 4);
        return 1;
    }
    if (!strcasecmp(s->name, "FreeLibrary")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "EncodePointer") || !strcasecmp(s->name, "DecodePointer")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetProcessWindowStation") || !strcasecmp(s->name, "GetThreadDesktop")) {
        c->eax = 1;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "GetUserObjectInformationA") || !strcasecmp(s->name, "GetUserObjectInformationW")) {
        u32 out = stack_arg(c, 2), lenp = stack_arg(c, 3);
        if (out) memset(xrc_mem + out, 0, stack_arg(c, 1));
        if (lenp) wr32(lenp, 0);
        c->eax = 1;
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "MessageBoxA")) {
        u32 text = stack_arg(c, 1), cap = stack_arg(c, 2);
        fprintf(stderr, "mad2-runtime: MessageBoxA: [%s] %s\n",
                cap ? gstr(cap) : "", text ? gstr(text) : "");
        c->eax = 1;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "MessageBoxW")) {
        fprintf(stderr, "mad2-runtime: MessageBoxW (wide)\n");
        c->eax = 1;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "GetSystemInfo")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            memset(xrc_mem + p, 0, 36);
            wr16(p + 0, 0);            /* PROCESSOR_ARCHITECTURE_INTEL */
            wr32(p + 4, 4096);          /* dwPageSize */
            wr32(p + 8, 0x10000u);      /* lpMinimumApplicationAddress */
            wr32(p + 12, 0x7ffeffffu);  /* lpMaximumApplicationAddress */
            {
                unsigned ncpu = getenv("MAD2_NCPU") ? (unsigned)atoi(getenv("MAD2_NCPU")) : 1u;
                if (ncpu < 1) ncpu = 1;
                if (ncpu > 32) ncpu = 32;
                wr32(p + 16, ncpu >= 32 ? 0xffffffffu : ((1u << ncpu) - 1u));  /* dwActiveProcessorMask */
                wr32(p + 20, ncpu);         /* dwNumberOfProcessors */
            }
            wr32(p + 24, 586u);         /* dwProcessorType: Pentium */
            wr32(p + 28, 0x10000u);     /* dwAllocationGranularity */
            wr16(p + 32, 6);            /* wProcessorLevel */
            wr16(p + 34, 0);            /* wProcessorRevision */
        }
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "IsBadStringPtrA") || !strcasecmp(s->name, "IsBadStringPtrW") ||
        !strcasecmp(s->name, "IsBadReadPtr") || !strcasecmp(s->name, "IsBadWritePtr")) {
        /* guest memory is one flat arena; every pointer the CRT passes is
         * either a mapped guest address or a runtime stub. Call it good. */
        c->eax = 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "IsBadCodePtr")) {
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "NtQuerySystemTime")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            u64 t = (u64)time(NULL) * 10000000ull + 116444736000000000ull;
            wr32(p, (u32)t);
            wr32(p + 4, (u32)(t >> 32));
        }
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "PeekMessageA") || !strcasecmp(s->name, "PeekMessageW")) {
        /* Keep SDL's event queue drained so the X11 window stays healthy;
         * the guest sees "no message pending" and proceeds with its frame. */
        static unsigned peek_count;
        if ((++peek_count % 240) == 0)
            fprintf(stderr, "mad2-dbg: launcher state=%u frame=%u\n",
                    rd32(0x40a020u), peek_count);
#ifdef MAD2_NATIVE32
        if (mad2_native_window && mad2_sdl_pump) {
            /* ONE serialized SDL service per few ms, on the same lock as
             * Present's pump and title updates: pumping from arbitrary guest
             * threads raced the DXVK presenter on SDL's shared non-blocking
             * XCB socket and corrupted the request stream (XIO 11/14 = the
             * "X connection broken" deaths). */
            static unsigned long long svc_last;
            unsigned long long now = mad2_sync_now_ms();
            mad2_sdl_lock();
            if (now - svc_last >= 4) {
                svc_last = now;
                mad2_mouse_apply_capture(); double wh = wh_in();
                mad2_sdl_pump();
                bool (*poll)(void *) = dlsym(mad2_native_sdl, "SDL_PollEvent");
                unsigned char ev[128];
                if (poll) while (poll(ev)) mad2_close_event(ev);
                wh_out(WH_EVENTS, wh);
            }
            mad2_sdl_unlock();
            /* One shared keyboard snapshot drives menus, DirectInput and the
             * pad mapping; transitions are queued and drained at a safe
             * import boundary. (X keymap sampling: no SDL involved.) */
            mad2_pump_keys(c->esp - 0x4000u);
        }
        /* Window messages reach the engine's window proc only from inside igWin32Window's pump (2a009720), as on Windows. It sets the manager,
         * window and mouse objects the proc uses (2a03a498/49c/4a0) before the loop and clears them after it: delivered from any import on any
         * thread, a mouse move could find them cleared halfway (null write at 2a00bac7, a crash when the mouse moved while a level loaded). */
        if (rd32(c->esp) - 0x2a009720u < 0x110u && pthread_equal(pthread_self(), g_guest_main_tid)) {
            g_pump_seen = 1;
            if (g_keyq_head != g_keyq_tail) mad2_keyq_drain(c->esp - 0x4000u);
            if (g_bootq_head != g_bootq_tail) mad2_bootq_drain(c->esp - 0x4000u);
        }
#endif
        c->eax = 0;
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "GetMessageA") || !strcasecmp(s->name, "GetMessageW")) {
        c->eax = 0;   /* 0 = WM_QUIT: the pump loop terminates cleanly */
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "TranslateMessage") || !strcasecmp(s->name, "DispatchMessageA") ||
        !strcasecmp(s->name, "DispatchMessageW")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "PostQuitMessage")) {
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "VerifyConsoleIoHandle")) {
        c->eax = 0;   /* no console attached to the native process */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetConsoleMode") || !strcasecmp(s->name, "SetConsoleMode")) {
        c->eax = 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "SetConsoleCtrlHandler")) {
        c->eax = 1;  /* "registered"; the runtime never sends console events */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "IsProcessorFeaturePresent")) {
        c->eax = 1;  /* the host is x86-64: SSE/SSE2/CX16 etc. all present */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "LocaleNameToLCID")) {
        c->eax = 0x0409u;  /* en-US (matches GetUserDefaultLocaleName) */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "LCIDToLocaleName")) {
        u32 buf = stack_arg(c, 1), cch = stack_arg(c, 2);
        static const char loc[] = "en-US";
        u32 len = sizeof loc - 1;
        if (buf && cch > len) {
            for (u32 k = 0; k <= len; k++)
                wr16(buf + 2 * k, (u16)loc[k]);
            c->eax = len + 1;
        } else c->eax = 0;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "GetLocaleInfoW") || !strcasecmp(s->name, "GetLocaleInfoA")) {
        /* not implemented: return failure; Wine's create_locinfo falls back
         * to "C"-locale defaults, which the log shows it accepts. */
        c->eax = 0;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "GetUserDefaultLocaleName") ||
        !strcasecmp(s->name, "GetSystemDefaultLocaleName")) {
        /* "en-US" as UTF-16, stdcall(wbuf, cch); returns the length. */
        u32 buf = stack_arg(c, 0), cch = stack_arg(c, 1);
        static const char loc[] = "en-US";
        u32 len = sizeof loc - 1;
        if (buf && cch > len) {
            for (u32 k = 0; k <= len; k++)
                wr16(buf + 2 * k, (u16)loc[k]);  /* includes the NUL */
            c->eax = len;
        } else {
            c->eax = 0;
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetUserDefaultUILanguage") ||
        !strcasecmp(s->name, "GetSystemDefaultUILanguage") ||
        !strcasecmp(s->name, "GetUserDefaultLangID") ||
        !strcasecmp(s->name, "GetSystemDefaultLangID")) {
        c->eax = 0x0409u;  /* LANGID en-US */
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "IsValidCodePage")) {
        u32 cp = stack_arg(c, 0);
        c->eax = (cp == 0 || cp == 1252 || cp == 20127 || cp == 437 || cp == 65001) ? 1 : 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CorExitProcess")) {
        fprintf(stderr, "mad2-runtime: ignoring CorExitProcess (continuing)\n");
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    /* Wine debug-log plumbing (Wine's msvcr80 has WARN/TRACE paths compiled
     * in; __wine_dbg_header gates output, __wine_dbg_output prints it).
     * Shown with MAD2_VERBOSE=1. */
    if (!strcasecmp(s->name, "__wine_dbg_header")) {
        u32 channel = stack_arg(c, 1), func = stack_arg(c, 2);
        if (MAD2_VERBOSE) fprintf(stderr, "wine-dbg(%u,%s): ", stack_arg(c, 0),
                channel ? gstr(channel + 4) : "?");  /* name[] at +4 of __wine_debug_channel */
        if (func && MAD2_VERBOSE) fprintf(stderr, "%s ", gstr(func));
        c->eax = func;
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "__wine_dbg_output") || !strcasecmp(s->name, "__wine_dbg_printf")) {
        u32 s1 = stack_arg(c, 0);
        const char *t = s1 ? gstr(s1) : "";
        if (MAD2_VERBOSE) fprintf(stderr, "%s", t);
        c->eax = (u32)strlen(t);
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "__wine_dbg_vlog") || !strcasecmp(s->name, "__wine_dbg_strdup")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 0);   /* cdecl */
        return 1;
    }
    if (!strcasecmp(s->name, "FlsAlloc")) {
        c->eax = fls_next < 64 ? fls_next++ : 0xffffffffu;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "FlsFree")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "FlsSetValue")) {
        u32 i = stack_arg(c, 0), v = stack_arg(c, 1);
        if (i < 64) fls_values[i] = v;
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "FlsGetValue")) {
        /* Honest semantics: stored value or NULL. The CRT allocates its own
         * _ptd on NULL; do not fabricate one (see TlsGetValue). */
        u32 i = stack_arg(c, 0);
        c->eax = i < 64 ? fls_values[i] : 0;
        pop_args(c, 4);
        return 1;
    }
    return 0;
}
