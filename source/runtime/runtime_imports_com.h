/* runtime import handlers: XInput ordinals, OLEAUT/COM, Direct3D9 creation and DirectInput8 imports.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_com(XCtx *c, Stub *s) {
    if (strcasestr(s->dll, "xinput") && s->name[0] == '#') {
        /* XInput1_3 ordinals (verified against its export table):
         * 1 DllMain, 2 GetState, 3 SetState, 4 GetCapabilities, 5 Enable,
         * 6 GetDSoundAudioDeviceGuids, 7 GetBatteryInformation,
         * 8 GetKeystroke, 100 GetStateEx. No pad here: report disconnected. */
        unsigned ord = (unsigned)atoi(s->name + 1);
#ifdef MAD2_NATIVE32
        if (ord == 2 && getenv("MAD2_NATIVE_XINPUT")) {
            c->eax = mad2_xi_get_state(stack_arg(c, 0), stack_arg(c, 1));
            pop_args(c, 8);
            return 1;
        }
#endif
#ifdef MAD2_NATIVE32
        if (ord == 3 && getenv("MAD2_NATIVE_XINPUT")) {          /* XInputSetState(index, {u16 left motor, u16 right motor}) */
            u32 v = stack_arg(c, 1);
            c->eax = mad2_xi_set_state(stack_arg(c, 0), v ? rd32(v) : 0);
            pop_args(c, 8);
            return 1;
        }
#endif
        unsigned nargc = ord == 1 ? 3 : ord == 5 ? 1 : ord == 2 || ord == 3 || ord == 100 ? 2 : 3;
        c->eax = ord == 5 ? 0 : 1167u;   /* XInputEnable no-op; else ERROR_DEVICE_NOT_CONNECTED */
        pop_args(c, nargc * 4);
        return 1;
    }
    if (!strcmp(s->name, "#2") && strcasestr(s->dll, "oleaut")) {  /* SysAllocString */
        u32 src = stack_arg(c, 0);
        u32 n = 0;
        while (src && rd16(src + 2 * n) && n < 4096) n++;
        u32 dst = guest_alloc(2 * (n + 1) + 4);
        for (u32 k = 0; k <= n; k++) wr16(dst + 2 * k, rd16(src + 2 * k));
        c->eax = dst;
        pop_args(c, 4);
        return 1;
    }
    if (!strcmp(s->name, "#3") && strcasestr(s->dll, "oleaut")) {  /* SysAllocStringLen-ish */
        u32 src = stack_arg(c, 0), len = stack_arg(c, 1);
        u32 dst = guest_alloc(2 * (len + 1) + 4);
        for (u32 k = 0; k < len; k++) wr16(dst + 2 * k, src ? rd16(src + 2 * k) : 0);
        wr16(dst + 2 * len, 0);
        c->eax = dst;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->dll, "OLEAUT32.dll") && s->name[0] == '#') {
        /* Ordinal imports (AWL: 2 SysAllocString, 6 SysFreeString,
         * 8 VariantInit, 9 VariantClear, 12 VariantChangeType,
         * 200 VariantChangeTypeEx). Return empty-but-valid results so the
         * config parser's variant conversions succeed. */
        int ord = atoi(s->name + 1);
        switch (ord) {
        case 2: {   /* SysAllocString(LPCOLESTR) */
            u32 p = stack_arg(c, 0);
            char buf[256] = {0};
            if (p > 0x10000) bstr_to_ansi(p, buf, sizeof buf);
            c->eax = guest_bstr(buf);
            pop_args(c, 4);
            return 1;
        }
        case 6:     /* SysFreeString */
            c->eax = 0;
            pop_args(c, 4);
            return 1;
        case 7: {   /* SysStringLen(BSTR) */
            u32 p = stack_arg(c, 0);
            c->eax = p > 0x10000 ? rd32(p - 4) : 0;
            pop_args(c, 4);
            return 1;
        }
        case 8:     /* VariantInit(p) */
        case 9: {   /* VariantClear(p) */
            u32 p = stack_arg(c, 0);
            if (p > 0x10000) memset(xrc_mem + p, 0, 16);
            c->eax = 0;
            pop_args(c, 4);
            return 1;
        }
        case 12: {  /* VariantChangeType(dest, src, flags, vt) */
            u32 dst = stack_arg(c, 0);
            if (dst > 0x10000) {
                memset(xrc_mem + dst, 0, 16);
                wr16(dst, 8);                       /* VT_BSTR */
                wr32(dst + 8, guest_bstr(""));
            }
            c->eax = 0;
            pop_args(c, 16);
            return 1;
        }
        case 200: { /* VariantChangeTypeEx(dest, src, lcid, flags, vt) */
            u32 dst = stack_arg(c, 0);
            if (dst > 0x10000) {
                memset(xrc_mem + dst, 0, 16);
                wr16(dst, 8);
                wr32(dst + 8, guest_bstr(""));
            }
            c->eax = 0;
            pop_args(c, 20);
            return 1;
        }
        default:
            c->eax = 0;
            pop_args(c, 4);
            return 1;
        }
    }
    if ((!strcmp(s->name, "#4") || !strcmp(s->name, "#6") || !strcmp(s->name, "#7")) &&
        strcasestr(s->dll, "oleaut")) {
        c->eax = 0;   /* SysFreeString / SysStringLen-ish */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "OleRun")) {
        c->eax = 0;   /* S_OK */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CoSetProxyBlanket")) {
        /* (pProxy, authn, authz, principal, authnLevel, impLevel, authInfo, caps):
         * 8 args; the fake DirectInput proxy needs no security setup. */
        c->eax = 0;
        pop_args(c, 32);
        return 1;
    }
    if (!strcasecmp(s->name, "CoInitializeEx")) {
        c->eax = 0;   /* S_OK */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "CoInitialize")) {
        /* CoInitialize(lpReserved): stdcall 1 — NOT the CoInitializeEx arity.
         * Over-popping here shifted the guest esp by 4 on every COM init
         * (fmod's CoInitialize at 0x1008694e) and cascaded into the audio
         * bring-up crash. */
        c->eax = 0;   /* S_OK */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CoUninitialize")) {
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "CoCreateInstance")) {
        /* (clsid, outer, ctx, iid, **ppv): stdcall 5. DirectSound8 gets a
         * fake COM object (audio stays silent, no failure throw); anything
         * else reports the class as unregistered. */
        u32 clsid = stack_arg(c, 0), ppv = stack_arg(c, 4);
        c->eax = 0x80040154u;   /* REGDB_E_CLASSNOTREG by default */
        if (ppv) wr32(ppv, 0);
        if (clsid && ppv && (rd32(clsid) == 0x88d96a05u || rd32(clsid) == 0xf5078f32u)) {
            /* MSXML DOMDocument-ish CLSIDs: hand a fake empty document so
             * the engine's XML config parse takes its "nothing there" path
             * instead of throwing on a missing class. */
            /* IXMLDOMDocument (kernel32-side dual interface), full 76-slot
             * vtable from mingw msxml.h so no call can run off the fake. */
            /* DWORD counts (VARIANTs by value are 4 dwords): load/loadXML
             * and the typed-value/transform methods take VARIANTs inline. */
            static const u8 argc_xmldoc[76] = {
                3,1,1,2,4,6,9,2,5,2,2,2,2,2,2,2,2,2,4,4,3,3,2,2,3,2,2,2,2,2,
                2,5,2,2,2,3,3,3,2,2,2,2,6,2,2,2,2,3,2,3,3,3,4,3,3,3,8,3,6,2,
                2,2,2,2,1,3,5,2,2,2,2,2,2,2,2,2};
            u32 vt = com_vtbl_new(76, argc_xmldoc);
            g_xmldoc_vt = vt;
            /* The DOM tree AWL walks decides whether the level's native
             * game logic builds its map/actors: with an empty doc AWL's
             * map comes up BLANK (scene renders, no character). Load the
             * real alchemy.xml and serve its parsed tree; fall back to
             * the empty-but-valid doc only if the file is missing. */
            u32 obj = guest_alloc(12);
            u32 node = guest_alloc(12);
            u32 list = guest_alloc(12);
            wr32(node, vt);
            wr32(node + 4, 2);
            wr32(node + 8, guest_str("root"));
            wr32(list, vt);
            wr32(list + 4, 3);
            wr32(list + 8, 0);
            g_xmllist = list;
            wr32(obj, vt);
            wr32(obj + 4, 1);
            wr32(obj + 8, node);
            wr32(ppv, obj);
            c->eax = 0;   /* S_OK */
            fprintf(stderr, "mad2-runtime: CoCreateInstance MSXML -> fake doc %08x\n", obj);
            pop_args(c, 20);
            return 1;
        }
        if (clsid && rd32(clsid) == 0x4590f811u) {
            /* CLSID_DirectInput8 {4590F811-1D3A-11D0-891F-00AA004B2E24}:
             * igDisplay creates a second DirectInput8 this way for gamepads. */
            u32 vt = com_vtbl_new(12, argc_dinput8);
            g_di8_vt = vt;
            u32 obj = guest_alloc(8);
            wr32(obj, vt);
            wr32(obj + 4, 1);
            if (ppv) wr32(ppv, obj);
            c->eax = 0;   /* S_OK */
            fprintf(stderr, "mad2-runtime: CoCreateInstance DirectInput8 -> %08x (vt %08x)\n", obj, vt);
            pop_args(c, 20);
            return 1;
        }
        if (clsid && rd32(clsid + 8) == 0x84b54fa4u && rd32(clsid + 12) == 0x35aab8a0u) {
            /* CLSID_DirectSound8 {3901CC3F-84B5-4FA4-BA35-AA8172B8A09B} */
            u32 vt = com_vtbl_new(12, argc_ds8); mad2_ds8_vt_note(vt);
            u32 obj = guest_alloc(8);
            wr32(obj, vt);
            wr32(obj + 4, 1);
            if (ppv) wr32(ppv, obj);
            c->eax = 0;   /* S_OK */
            fprintf(stderr, "mad2-runtime: CoCreateInstance DirectSound8 -> %08x (vt %08x)\n", obj, vt);
        }
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "CoTaskMemAlloc")) {
        u32 n = stack_arg(c, 0);
        c->eax = n ? guest_alloc(n) : guest_alloc(8);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CoTaskMemFree")) {
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "Direct3DCreate9")) {
#ifdef MAD2_NATIVE32
        c->eax = mad2_native_create9(stack_arg(c, 0));
        pop_args(c, 4);
        return 1;
#endif
        /* SDK version in, fake IDirect3D9 out. The engine will probe
         * caps and create a device; both are emulated until the 32-bit
         * DXVK pivot lands. */
        u32 vt = com_vtbl_new(17, argc_d3d9);
        u32 obj = guest_alloc(8);
        wr32(obj, vt);
        wr32(obj + 4, 1);
        g_d3d9_obj = obj;
        c->eax = obj;
        fprintf(stderr, "mad2-runtime: Direct3DCreate9 -> IDirect3D9 %08x (vt %08x)\n", obj, vt);
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CoInitialize")) {
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "CoUninitialize")) {
        c->eax = 0;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->name, "CoCreateInstance")) {
        /* (rclsid, outer, ctx, riid, ppv): stdcall 5. igDisplay creates a
         * second DirectInput8 via CoCreateInstance for gamepad enumeration. */
        u32 rclsid = stack_arg(c, 0), ppv = stack_arg(c, 4);
        u32 cls0 = rclsid ? rd32(rclsid) : 0;
        if (cls0 == 0x4590f811u) {
            u32 vt = com_vtbl_new(12, argc_dinput8);
            g_di8_vt = vt;
            u32 obj = guest_alloc(8);
            wr32(obj, vt);
            wr32(obj + 4, 1);
            if (ppv) wr32(ppv, obj);
            c->eax = 0;
            fprintf(stderr, "mad2-runtime: CoCreateInstance DirectInput8 -> %08x (vt %08x)\n", obj, vt);
        } else {
            c->eax = 0x80040111u;   /* CLASS_E_CLASSNOTAVAILABLE */
            fprintf(stderr, "mad2-runtime: CoCreateInstance clsid=%08x -> unavailable\n", cls0);
        }
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "DirectInput8Create")) {
        if (getenv("MAD2_CREATE_KB")) mad2_create_keyboard_once();
        /* (hinst, ver, riid, **ppDI, outer): stdcall 5. A minimal COM:
         * an IDirectInput8 whose methods all succeed; CreateDevice hands
         * out an IDirectInputDevice8 in the same style. Input is inert
         * during bring-up (no real device data); the renderer is what
         * matters for the first screenshot. */
        u32 ppdi = stack_arg(c, 3);
        u32 vt = com_vtbl_new(12, argc_dinput8);
        g_di8_vt = vt;
        u32 obj = guest_alloc(8);
        wr32(obj, vt);                      /* lpvtbl */
        wr32(obj + 4, 1);                   /* refcount */
        if (ppdi) wr32(ppdi, obj);
        c->eax = 0;                         /* DI_OK */
        fprintf(stderr, "mad2-runtime: DirectInput8Create -> IDirectInput8 %08x (vt %08x)\n", obj, vt);
        pop_args(c, 20);
        return 1;
    }
    return 0;
}
