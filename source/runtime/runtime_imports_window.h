/* runtime import handlers: GDI, USER32 window, message-loop, cursor and window-position import handlers.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_window(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "GetDeviceCaps")) {
        u32 idx = stack_arg(c, 1);
        u32 v = 0;
        switch (idx) {
        case 8: v = 1024; break;   /* HORZRES */
        case 10: v = 768; break;   /* VERTRES */
        case 12: v = 32; break;   /* BITSPIXEL */
        case 14: v = 1; break;    /* PLANES */
        case 2: v = 1; break;     /* TECHNOLOGY: DT_RASTER_DISPLAY */
        case 88: v = 1024; break; /* LOGPIXELSX */
        case 90: v = 1024; break; /* LOGPIXELSY */
        default: v = 1; break;
        }
        c->eax = v;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetDC") || !strcasecmp(s->name, "GetWindowDC")) {
        c->eax = 0x70060001u;  /* a fake HDC */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "ReleaseDC")) {
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "ChoosePixelFormat") || !strcasecmp(s->name, "SetPixelFormat") ||
        !strcasecmp(s->name, "GetPixelFormat")) {
        c->eax = 1;  /* a simple pixel format index */
        pop_args(c, !strcasecmp(s->name, "ChoosePixelFormat") ? 12 : 8);
        return 1;
    }
    if (!strcasecmp(s->name, "DescribePixelFormat") || !strcasecmp(s->name, "DescribePixelFormatW")) {
        u32 n = stack_arg(c, 1);
        c->eax = 1;
        pop_args(c, 16);
        (void)n;
        return 1;
    }
    if (!strcasecmp(s->name, "SwapBuffers")) {
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "LoadIconA") || !strcasecmp(s->name, "LoadIconW")) {
        c->eax = 0x70040001u;  /* a fake icon handle */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "LoadCursorA") || !strcasecmp(s->name, "LoadCursorW")) {
        c->eax = 0x70040002u;  /* a fake cursor handle */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "RegisterClassA") || !strcasecmp(s->name, "RegisterClassExA") ||
        !strcasecmp(s->name, "RegisterClassW") || !strcasecmp(s->name, "RegisterClassExW")) {
        /* WNDCLASSA: style@0, lpfnWndProc@4; WNDCLASSEXA: cbSize@0, lpfnWndProc@8.
         * The engine drives its launcher state machine by SendMessage-ing
         * WM_APP codes into this proc; it must be callable, not discarded. */
        u32 wc = stack_arg(c, 0);
        int ex = strcasestr(s->name, "Ex") != NULL;
        if (wc) {
            u32 proc = rd32(wc + (ex ? 8 : 4));
            if (proc) g_wnd_proc = proc;
        }
        fprintf(stderr, "mad2-runtime: RegisterClass -> wndproc %08x\n", g_wnd_proc);
        c->eax = 0x0c0c;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CreateWindowExA") || !strcasecmp(s->name, "CreateWindowExW")) {
        /* (exStyle, class, name, style, x, y, w, h, parent, menu, hinst, param):
         * stdcall 12. Return a fake HWND; DXVK creates the real window.
         * Real USER32 sends WM_CREATE (0x0001) and WM_SIZE (0x0005) to the
         * class proc during creation; the engine's init waits for them. */
        u32 w = stack_arg(c, 6), h = stack_arg(c, 7), param = stack_arg(c, 11);
        c->eax = 0x70050001u;
        g_hwnd = c->eax;
        g_wnd_created = 1;
        fprintf(stderr, "mad2-runtime: CreateWindowEx -> fake HWND %08x\n", c->eax);
        if (g_wnd_proc) {
            /* WM_CREATE's lParam is a CREATESTRUCTA*, whose first field is
             * lpCreateParams (the CreateWindowEx lpParam). */
            u32 cs = guest_alloc(0x30);
            wr32(cs + 0, param);
            wr32(cs + 16, h);
            wr32(cs + 20, w);
            wr32(cs + 28, (u32)(s32)stack_arg(c, 4));
            wr32(cs + 24, (u32)(s32)stack_arg(c, 5));
            wr32(cs + 32, stack_arg(c, 3));
            wr32(cs + 44, stack_arg(c, 0));
            call_guest(g_wnd_proc, c->eax, 0x0001u, 0, cs, c->esp - 0x4000);
            call_guest(g_wnd_proc, c->eax, 0x0005u, 0, (h << 16) | (w & 0xffff),
                       c->esp - 0x4000);
        }
        pop_args(c, 48);
        return 1;
    }
    if (!strcasecmp(s->name, "SetWindowTextA")) {
        u32 hwnd = stack_arg(c, 0), ptr = stack_arg(c, 1);
        c->eax = 0;
        if (g_wnd_created && hwnd == 0x70050001u) {
            char *title = strdup(ptr ? gstr(ptr) : "");
            if (title) {
#ifdef MAD2_NATIVE32
                int ok = mad2_native_set_title(title);
#else
                int ok = 1; /* the non-native platform has only a virtual HWND */
#endif
                if (ok) { free(g_wnd_title); g_wnd_title = title; c->eax = 1; }
                else free(title);
            }
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "SendMessageA") || !strcasecmp(s->name, "SendMessageW") ||
        !strcasecmp(s->name, "CallWindowProcA") || !strcasecmp(s->name, "CallWindowProcW")) {
        /* (hwnd, msg, wParam, lParam) -- or (proc, hwnd, msg, w, l) for CallWindowProc. */
        int cwp = strcasestr(s->name, "CallWindowProc") != NULL;
        u32 proc = cwp ? stack_arg(c, 0) : g_wnd_proc;
        u32 args0 = cwp ? stack_arg(c, 1) : stack_arg(c, 0);
        u32 msg = stack_arg(c, cwp ? 2 : 1);
        u32 wp = stack_arg(c, cwp ? 3 : 2);
        u32 lp = stack_arg(c, cwp ? 4 : 3);
        u32 rv = 0;
        if (proc)
            rv = call_guest(proc, args0, msg, wp, lp, c->esp - 0x4000);
        else if (!strcasecmp(s->name, "SendMessageA") || !strcasecmp(s->name, "SendMessageW"))
            rv = 0;
        fprintf(stderr, "mad2-runtime: SendMessage proc=%08x msg=%03x w=%08x l=%08x -> %08x\n",
                proc, msg, wp, lp, rv);
        c->eax = rv;
        pop_args(c, cwp ? 20 : 16);
        return 1;
    }
    if (!strcasecmp(s->name, "PostMessageA") || !strcasecmp(s->name, "PostMessageW")) {
        /* No queued custom messages observed yet; deliver synchronously so a
         * self-post cannot stall the engine's state machine. */
        u32 hwnd = stack_arg(c, 0), msg = stack_arg(c, 1),
            wp = stack_arg(c, 2), lp = stack_arg(c, 3);
        if (g_wnd_proc) call_guest(g_wnd_proc, hwnd, msg, wp, lp, c->esp - 0x4000);
        c->eax = 1;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "GetActiveWindow") || !strcasecmp(s->name, "GetForegroundWindow")) {
        c->eax = 0x70050001u;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "EnumDisplaySettingsA") || !strcasecmp(s->name, "EnumDisplaySettingsW")) {
        u32 mode = stack_arg(c, 1), dm = stack_arg(c, 2);
        if (!dm || mode != 0) { c->eax = 0; pop_args(c, 12); return 1; }
        memset(xrc_mem + dm, 0, 156);
        wr16(dm + 36, 156);                  /* dmSize */
        wr32(dm + 40, 0x001C0000u);          /* dmFields: bits|width|height|freq */
        wr32(dm + 104, 32);                  /* dmBitsPerPel */
        wr32(dm + 108, 1024);                /* dmPelsWidth */
        wr32(dm + 112, 768);                 /* dmPelsHeight */
        wr32(dm + 120, 60);                  /* dmDisplayFrequency */
        c->eax = 1;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "MoveWindow")) {   /* (hWnd, x, y, w, h, bRepaint): host window is fixed-size; report success */
        c->eax = 1;
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->name, "ChangeDisplaySettingsA") || !strcasecmp(s->name, "ChangeDisplaySettingsW")) {
        c->eax = 0;                          /* DISP_CHANGE_SUCCESSFUL */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "ShowCursor")) {
        /* Model the Win32 per-input-thread display count used by guest code.
         * Attached input-thread queues and host cursor visibility are not yet
         * implemented. Unsigned arithmetic preserves the 32-bit bit pattern
         * without invoking signed-overflow undefined behavior. */
        static volatile u32 cursor_count;   /* process-wide: the engine's UI and render threads share one input queue here */
        u32 cc = __atomic_add_fetch(&cursor_count, stack_arg(c, 0) ? 1u : 0xffffffffu, __ATOMIC_SEQ_CST);
        g_mouse_hidden = (int)cc < 0;   /* mad2_mouse_apply_capture waits until this settles */
        { static unsigned sl; if (sl++ < 12) fprintf(stderr, "mad2-input: ShowCursor(%u) -> count %d\n", stack_arg(c, 0), (int)cc); }
        c->eax = cc;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "SetCursor") || !strcasecmp(s->name, "GetCursor")) {
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCursorPos")) {
        u32 pt = stack_arg(c, 0);
        if (pt) {
            int x, y, wx = 0, wy = 0; unsigned b; mad2_mouse_sample(&x, &y, &b);
#ifdef MAD2_NATIVE32
            if (mad2_native_window) {
                bool (*getpos)(void *, int *, int *) = dlsym(mad2_native_sdl, "SDL_GetWindowPosition");
                if (getpos) getpos(MAD2_SDLWIN, &wx, &wy);
            }
#endif
            wr32(pt, (u32)(x + wx)); wr32(pt + 4, (u32)(y + wy));
        }
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "ClipCursor") || !strcasecmp(s->name, "SetCapture")) {
        c->eax = !strcasecmp(s->name, "ClipCursor");
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "ReleaseCapture")) {
        c->eax = 1;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "UnregisterClassA") || !strcasecmp(s->name, "UnregisterClassW")) {
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetParent")) {
        /* igDisplay walks GetParent() to find the top-level window. Our
         * virtual HWND is already top-level, so report "no parent". */
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "DestroyWindow")) {
        /* The demo tears down its window when the front end/level ends. Our
         * SDL window is host-owned, so acknowledge the request without
         * destroying it; the process exits through its normal path. */
        fprintf(stderr, "mad2-runtime: DestroyWindow(%08x) acknowledged\n", stack_arg(c, 0));
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "ShowWindow") || !strcasecmp(s->name, "UpdateWindow") ||
        !strcasecmp(s->name, "SetForegroundWindow") || !strcasecmp(s->name, "SetFocus")) {
        c->eax = 1;
        if (g_wnd_proc) {
            u32 hwnd = 0x70050001u;
            if (!strcasecmp(s->name, "ShowWindow")) {
                call_guest(g_wnd_proc, hwnd, 0x0018u, 1, 0, c->esp - 0x4000);   /* WM_SHOWWINDOW */
                call_guest(g_wnd_proc, hwnd, 0x0006u, 1, 0, c->esp - 0x4000);   /* WM_ACTIVATE */
                call_guest(g_wnd_proc, hwnd, 0x0007u, 0, 0, c->esp - 0x4000);   /* WM_SETFOCUS */
            }
            call_guest(g_wnd_proc, hwnd, 0x0005u, 0, (768u << 16) | 1024u, c->esp - 0x4000);
            call_guest(g_wnd_proc, hwnd, 0x000fu, 0, 0, c->esp - 0x4000);       /* WM_PAINT */
        }
        pop_args(c, !strcasecmp(s->name, "ShowWindow") ? 8 : 4);
        return 1;
    }
    if (!strcasecmp(s->name, "SetClassLongA") || !strcasecmp(s->name, "SetClassLongW")) {
        /* (hwnd, index, new-value): returns the PREVIOUS value; writing 0
         * queries without changing it (engine probes icons/cursors this way). */
        s32 index = (s32)stack_arg(c, 1);
        u32 value = stack_arg(c, 2), *slot = NULL;
        switch (index) {
        case -14: slot = &g_class_hicon; break;
        case -12: slot = &g_class_hcursor; break;
        default: break;
        }
        if (slot) {
            c->eax = *slot;
            if (value) *slot = value;
        } else c->eax = 0;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "GetClassLongA") || !strcasecmp(s->name, "GetClassLongW")) {
        s32 index = (s32)stack_arg(c, 1);
        c->eax = index == -14 ? g_class_hicon : index == -12 ? g_class_hcursor
                : index == -26 ? g_wnd_style : 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetWindowLongA") || !strcasecmp(s->name, "GetWindowLongW")) {
        s32 index = (s32)stack_arg(c, 1);
        switch (index) {
        case -16: c->eax = g_wnd_style; break;
        case -20: c->eax = g_wnd_exstyle; break;
        case -21: c->eax = g_wnd_userdata; break;
        case -4: c->eax = g_wnd_proc; break;
        default: c->eax = 0; break;
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "SetWindowPos")) {
        /* HWND, insert-after, x, y, outer-width, outer-height, flags. */
        s32 x = (s32)stack_arg(c, 2), y = (s32)stack_arg(c, 3);
        s32 w = (s32)stack_arg(c, 4), h = (s32)stack_arg(c, 5);
        u32 flags = stack_arg(c, 6);
        c->eax = 1;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*setpos)(void *, int, int) = dlsym(mad2_native_sdl, "SDL_SetWindowPosition");
            bool (*setsize)(void *, int, int) = dlsym(mad2_native_sdl, "SDL_SetWindowSize");
            /* Match the border expansion in our AdjustWindowRect handler;
             * SDL_SetWindowSize takes client dimensions, not outer ones. */
            /* Ignore guest resize requests: the window stays at
             * MAD2_WINDOW_SIZE so software Vulkan is not asked to render the
             * whole multi-monitor bounding box. Position is clamped on-screen. */
            (void)setsize; (void)w; (void)h;
            if (mad2_window_mode()) { pop_args(c, 28); return 1; }      /* fullscreen: stays where it is */
            { int mx, my, mw, mh; if (mad2_native_monitor_bounds(&mx, &my, &mw, &mh)) {
                /* A monitor was chosen (MAD2_MONITOR*): keep the window centred there instead of wherever the guest asks. */
                if (!(flags & 2u)) mad2_native_place_on_monitor(MAD2_SDLWIN);
                pop_args(c, 28); return 1; } }
            if (!(flags & 2u) && setpos) {
                if (x < 0) x = 0;
                if (y < 0) y = 0;
                if (x > 8192) x = 0;
                if (y > 8192) y = 0;
                c->eax &= setpos(MAD2_SDLWIN, x, y);
            }
        }
#endif
        pop_args(c, 28);
        return 1;
    }
    if (!strcasecmp(s->name, "GetClientRect")) {
        u32 out = stack_arg(c, 1);
        int w = 1024, h = 768;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) mad2_native_game_window_size(&w, &h);
#endif
        if (out) {
            wr32(out, 0); wr32(out + 4, 0);
            wr32(out + 8, (u32)w); wr32(out + 12, (u32)h);
        }
        c->eax = out != 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "ScreenToClient")) {
        u32 point = stack_arg(c, 1);
        int x = 0, y = 0;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*getpos)(void *, int *, int *) = dlsym(mad2_native_sdl, "SDL_GetWindowPosition");
            if (getpos) getpos(MAD2_SDLWIN, &x, &y);
        }
#endif
        if (point) {
            wr32(point, rd32(point) - (u32)x);
            wr32(point + 4, rd32(point + 4) - (u32)y);
        }
        c->eax = point != 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "ClientToScreen")) {
        u32 point = stack_arg(c, 1);
        int x = 0, y = 0;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*getpos)(void *, int *, int *) = dlsym(mad2_native_sdl, "SDL_GetWindowPosition");
            if (getpos) getpos(MAD2_SDLWIN, &x, &y);
        }
#endif
        if (point) {
            wr32(point, rd32(point) + (u32)x);
            wr32(point + 4, rd32(point + 4) + (u32)y);
        }
        c->eax = point != 0;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "ClipCursor")) {
        c->eax = 1;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*grab)(void *, bool) = dlsym(mad2_native_sdl, "SDL_SetWindowMouseGrab");
            if (grab) c->eax = grab(MAD2_SDLWIN, stack_arg(c, 0) != 0);
        }
#endif
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetMenu")) {
        /* The SDL window has no Win32 menu attached. GetMenu(HWND). */
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetSystemMetrics")) {
        u32 n = stack_arg(c, 0);
        /* Desktop metrics drive the guest's backbuffer size. Report the
         * configured window size for screen and virtual-screen queries so a
         * multi-monitor desktop cannot make it allocate a huge surface. */
        int mw, mh;
        mad2_native_window_size(&mw, &mh);
        c->eax = (n == 0 || n == 76 || n == 78) ? (u32)mw :
                 (n == 1 || n == 77 || n == 79) ? (u32)mh : 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "AdjustWindowRect") || !strcasecmp(s->name, "AdjustWindowRectEx")) {
        /* (lpRect, style, menu, exStyle): widen by the classic 3D frame */
        u32 r = stack_arg(c, 0);
        if (r) {
            wr32(r, (s32)rd32(r) - 8);
            wr32(r + 4, (s32)rd32(r + 4) - 30);
            wr32(r + 8, (s32)rd32(r + 8) + 8);
            wr32(r + 12, (s32)rd32(r + 12) + 30);
        }
        c->eax = 1;
        pop_args(c, !strcasecmp(s->name, "AdjustWindowRectEx") ? 16 : 12);
        return 1;
    }
    return 0;
}
