/* Interface-aware COM dispatch for DirectInput devices, D3D9 surfaces/textures/buffers and the D3D9 device.
 * Included by runtime_dispatch.h; part of xrc_dispatch_slow. */
static int mad2_com_interface(XCtx *c, u32 target, int m, u32 self, int ls) {
    {
        /* interface-aware COM dispatch: identify the callee's vtable
         * among the ones the runtime created, then decode by slot. */
        int dslot = -1;
        u32 vtself = self ? rd32(self) : 0;
        /* IDirectInputDevice8: slot 11 is GetDeviceState. Keyboard state is
         * a 256-byte DIK array; mouse/other devices just get zeros. */
        if (vtself && vtself == g_didev_vt) {
            int s = vt_slot_of(g_didev_vt, target, DIDEV8_SLOTS);
            {
                static unsigned devlog;
                if (devlog++ < 40)
                    fprintf(stderr, "mad2-runtime: DI8 device method slot=%d ra=%08x tgt=%08x vt=%08x e18=%08x args=%08x %08x %08x %08x %08x\n",
                            s, c->eip, target, g_didev_vt,
                            (g_didev_vt > 0x10000u) ? rd32(g_didev_vt + 0x48u) : 0,
                            stack_arg(c,0), stack_arg(c,1), stack_arg(c,2), stack_arg(c,3), stack_arg(c,4));
            }
            if (s == 9) {                   /* GetDeviceState(cb, lpData) */
                u32 cb = stack_arg(c, 1), lp = stack_arg(c, 2);
                static unsigned gs_calls;
                if (gs_calls++ < 3)
                    fprintf(stderr, "mad2-runtime: DI8 GetDeviceState cb=%u lp=%08x\n", cb, lp);
                if (lp && cb && lp + cb <= 0xf0000000u) {
                    unsigned char *out = (unsigned char *)(xrc_mem + lp);
                    memset(out, 0, cb);
                    if (cb == 256) { extern void mad2_m1_keys(u8 *); mad2_fill_dik(out, cb); mad2_m1_keys(out); }
                    else if (rd32(self + 8) == 2 && (cb == 16 || cb == 20)) { extern void mad2_m1_mouse(u8 *); mad2_fill_dimouse(out, cb); mad2_m1_mouse(out + 12); }
                }
                c->eax = 0;                 /* DI_OK */
                pop_args(c, 12);            /* self + cb + lpData */
                return 1;
            }
            if (s == 25) {                  /* Poll(self): keyboards and mice have nothing to poll */
                c->eax = 0;                 /* DI_OK */
                pop_args(c, 4);
                return 1;
            }
            if (s == 10) {                  /* GetDeviceData(self, cbObjData, rgdod, *pdwInOut, flags): buffered mode, none queued */
                u32 pn = stack_arg(c, 3);
                if (pn > 0x10000u && pn < 0xf0000000u) wr32(pn, 0);
                c->eax = 0;
                pop_args(c, 20);
                return 1;
            }
            if (s == 8) {                   /* Unacquire */
                c->eax = 0;
                pop_args(c, 4);
                return 1;
            }
            if (s == 7) {                   /* Acquire */
                c->eax = 0;
                pop_args(c, 4);             /* self */
                return 1;
            }
            if (s == 11 || s == 13) {       /* SetDataFormat / SetCooperativeLevel */
                c->eax = 0;                 /* DI_OK */
                pop_args(c, s == 11 ? 8 : 12);
                return 1;
            }
            if (s == 3) {                   /* GetCapabilities(DIDEVCAPS*) */
                u32 p = stack_arg(c, 1);
                if (p) {
                    memset(xrc_mem + p, 0, 0x2c);
                    wr32(p, 0x2c);
                    wr32(p + 4, 0x00000005u);   /* DIDC_ATTACHED|DIDC_EMULATED */
                    if (rd32(self + 8) == 3) {
                        wr32(p + 8, 256);       /* keyboard buttons */
                        wr32(p + 0x0c, 0);      /* no POVs */
                        wr32(p + 0x10, 0);      /* no axes */
                    } else {
                        wr32(p + 8, 8);         /* mouse buttons */
                        wr32(p + 0x0c, 0);      /* no POVs */
                        wr32(p + 0x10, 3);      /* X,Y,W axes */
                    }
                }
                c->eax = 0;
                pop_args(c, 8);             /* self + caps */
                return 1;
            }
            if (s == 15) {                  /* GetDeviceInfo(DIDEVICEINSTANCEA*) */
                u32 p = stack_arg(c, 1);
                u32 dt = rd32(self + 8);
                if (p) {
                    memset(xrc_mem + p, 0, 0x244);
                    wr32(p, 0x244);
                    wr32(p + 0x24, dt);
                    if (dt == 3) {
                        wr32(p + 0x04, 0x6f1d2b61u); wr32(p + 0x08, 0xd5a011cfu);
                        wr32(p + 0x0c, 0xbfc74445u); wr32(p + 0x10, 0x53540000u);
                        snprintf((char *)(xrc_mem + p + 0x28), 260, "Keyboard");
                        snprintf((char *)(xrc_mem + p + 0x12c), 260,
                                 "Standard 101/102-Key or Microsoft Natural PS/2 Keyboard");
                    } else {
                        wr32(p + 0x04, 0x6f1d2b60u); wr32(p + 0x08, 0xd5a011cfu);
                        wr32(p + 0x0c, 0xbfc74445u); wr32(p + 0x10, 0x53540000u);
                        snprintf((char *)(xrc_mem + p + 0x28), 260, "Mouse");
                        snprintf((char *)(xrc_mem + p + 0x12c), 260, "Microsoft PS/2 Mouse");
                    }
                }
                c->eax = 0;
                pop_args(c, 8);
                return 1;
            }
            if (s == 14) {                  /* GetObjectInfo: not supported */
                c->eax = 0x80070057u;       /* DIERR_OBJECTNOTFOUND */
                pop_args(c, 16);
                return 1;
            }
            if (s == 4) {                   /* EnumObjects: no objects */
                c->eax = 0x80070015u;       /* DIERR_NOTINITIALIZED */
                pop_args(c, 16);
                return 1;
            }
            if (s == 6) {                   /* SetProperty (buffer size, axis mode, ...): accept */
                c->eax = 0;
                pop_args(c, 12);
                return 1;
            }
            if (s == 5) {                   /* GetProperty(rguidProp, DIPROPHEADER*) */
                u32 prop = stack_arg(c, 1), ph = stack_arg(c, 2); char nm[64];
                c->eax = 0x80070057u;       /* only the key name is supported */
                if (prop == 0x14u /* DIPROP_KEYNAME */ && ph > 0x10000u && ph < 0xf0000000u && rd32(ph) >= 0x218u && rd32(self + 8) == 3) {
                    if (mad2_dik_name(rd32(ph + 8), nm, sizeof nm)) {     /* DIPROPSTRING: header, then WCHAR[260] */
                        unsigned k = 0;
                        do { xrc_mem[ph + 0x10 + 2 * k] = (u8)nm[k]; xrc_mem[ph + 0x11 + 2 * k] = 0; } while (nm[k++]);
                        c->eax = 0;
                    } else c->eax = 0x80070002u;   /* DIERR_OBJECTNOTFOUND */
                    static unsigned kn; if (kn++ < 40) fprintf(stderr, "mad2-input: key name dik=%02x -> %s\n", rd32(ph + 8), c->eax ? "(none)" : nm);
                }
                pop_args(c, 12);
                return 1;
            }
        }
        if (vtself == g_dev_vt && g_dev_vt) {
            dslot = vt_slot_of(g_dev_vt, target, 120);
            switch (dslot) {
            case 6: {  /* GetDirect3D(self, **pp) */
                u32 pp = stack_arg(c, 1);
                if (pp) wr32(pp, g_d3d9_obj);
                c->eax = 0;
                break; }
            case 7: {  /* GetDeviceCaps(self, *caps) */
                u32 pcaps = stack_arg(c, 1);
                if (pcaps) {
                    memset(xrc_mem + pcaps, 0, 0x108);
                    wr32(pcaps + 0x00, 1);
                    wr32(pcaps + 0x0c, 0x00000200u);
                    wr32(pcaps + 0x14, 0x08000000u);
                    wr32(pcaps + 0x1c, 0x0200c11fu);
                    wr32(pcaps + 0x20, 0x7fffffffu);
                    wr32(pcaps + 0x24, 0x000ff0ffu);
                    wr32(pcaps + 0x28, 0x0000ffffu);
                    wr32(pcaps + 0x38, 0x00000f08u);
                    wr32(pcaps + 0x3c, 0x00018b5fu);
                    wr32(pcaps + 0x40, 0x000fffffu);
                    wr32(pcaps + 0x4c, 0x0000000fu);
                    wr32(pcaps + 0x54, 0x000007ffu);
                    wr32(pcaps + 0x58, 4096);
                    wr32(pcaps + 0x5c, 4096);
                    wr32(pcaps + 0x64, 4096);
                    wr32(pcaps + 0x6c, 16);
                    wr32(pcaps + 0x88, 0x000fffffu);
                    wr32(pcaps + 0x90, 0x0000010fu);
                    wr32(pcaps + 0xb8, 0x0200);
                    wr32(pcaps + 0xbc, 0x0200);
                }
                c->eax = 0;
                break; }
            case 8: {  /* GetDisplayMode(self, chain, *mode) */
                u32 pmode = stack_arg(c, 2);
                if (pmode) {
                    memset(xrc_mem + pmode, 0, 0x10);
                    wr32(pmode + 0x00, 1024);
                    wr32(pmode + 0x04, 768);
                    wr32(pmode + 0x08, 60);
                    wr32(pmode + 0x0c, 21);
                }
                c->eax = 0;
                break; }
            case 18: case 31: case 28: case 29: {
                /* GetBackBuffer(**pp@4) / GetRenderTarget(**pp@1) /
                 * CreateRenderTarget|DepthStencilSurface(**pp@7) */
                u32 pp = stack_arg(c, dslot == 18 ? 4 : (dslot == 31 ? 1 : 7));
                if (pp) {
                    u32 obj = guest_alloc(8);
                    wr32(obj, g_surf_vt);
                    wr32(obj + 4, 1);
                    wr32(pp, obj);
                }
                c->eax = 0;
                break; }
            case 23: { /* CreateTexture(... **ppTexture at arg 7) */
                u32 pp = stack_arg(c, 7);
                if (pp) {
                    u32 obj = guest_alloc(8);
                    wr32(obj, g_tex_vt);
                    wr32(obj + 4, 1);
                    wr32(pp, obj);
                }
                c->eax = 0;
                break; }
            case 26: case 27: {
                /* CreateVertexBuffer / CreateIndexBuffer (**pp at arg 6) */
                u32 pp = stack_arg(c, 6);
                if (pp) {
                    u32 obj = guest_alloc(8);
                    wr32(obj, g_buf_vt);
                    wr32(obj + 4, 1);
                    wr32(pp, obj);
                }
                c->eax = 0;
                break; }
            case 32: { /* GetDepthStencilSurface(self, **pp) */
                u32 pp = stack_arg(c, 1);
                if (pp) {
                    u32 obj = guest_alloc(8);
                    wr32(obj, g_surf_vt);
                    wr32(obj + 4, 1);
                    wr32(pp, obj);
                }
                c->eax = 0;
                break; }
            default:
                c->eax = 0;  /* D3D_OK for the rest */
                break;
            }
            u32 n_argc = com_argc[com_method_of(target)];
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * n_argc;
            return 1;
        }
        if (vtself == g_surf_vt && g_surf_vt) dslot = vt_slot_of(g_surf_vt, target, 14);
        else if (vtself == g_tex_vt && g_tex_vt) dslot = vt_slot_of(g_tex_vt, target, 22);
        else if (vtself == g_buf_vt && g_buf_vt) dslot = vt_slot_of(g_buf_vt, target, 13);
        if (dslot >= 0 && (vtself == g_surf_vt || vtself == g_tex_vt || vtself == g_buf_vt)) {
            /* surface/texture/buffer methods: succeed, out-params zeroed */
            c->eax = 0;
            u32 n_argc = com_argc[com_method_of(target)];
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * n_argc;
            return 1;
        }
        /* Only the real IDirect3D9 object gets the adapter-method decode;
         * ungated, IDirectSound8::Initialize (slot 8) hit the
         * GetAdapterDisplayMode branch and stamped 1024x768 over whatever
         * its arg pointed to (the igAudio context: the FMOD system handle). */
        if (vtself && g_d3d9_obj && vtself == rd32(g_d3d9_obj)) {
            for (unsigned k = 0; k < 17; k++) {
                if (rd32(vtself + 4 * k) == target) { dslot = (int)k; break; }
            }
        }
        if (dslot == 4) {          /* GetAdapterCount */
            c->eax = 1;
        } else if (dslot == 5) {   /* GetAdapterIdentifier(self,ad,flags,*id) */
            u32 pid = stack_arg(c, 3);
            if (pid) {
                memset(xrc_mem + pid, 0, 0x2a0);
                memcpy(xrc_mem + pid + 0x24, "Hermes Virtual D3D Adapter", 26);
                /* D3D_IDENTIFIER: DriverVersion quad at +0x28 */
            }
            c->eax = 0;            /* D3D_OK */
        } else if (dslot == 6) {   /* GetAdapterModeCount(self, ad, fmt) */
            fprintf(stderr, "mad2-d3d: GetAdapterModeCount ad=%u fmt=%u\n", stack_arg(c,1), stack_arg(c,2));
            c->eax = 8;   /* see mad2_modes below; the game's video-settings list indexes it */
        } else if (dslot == 7) {   /* EnumAdapterModes(self, ad, fmt, index, *mode) */
            static const unsigned mad2_modes[8][2] = {
                {640,480},{800,600},{1024,768},{1280,720},
                {1280,1024},{1366,768},{1600,900},{1920,1080}};
            u32 idx = stack_arg(c, 3), pmode = stack_arg(c, 4);
            fprintf(stderr, "mad2-d3d: EnumAdapterModes ad=%u fmt=%u idx=%u\n", stack_arg(c,1), stack_arg(c,2), idx);
            if (idx >= 8) { c->eax = 0x8876086c; /* D3DERR_INVALIDCALL */ }
            else {
                if (pmode) {
                    memset(xrc_mem + pmode, 0, 0x10);   /* D3DDISPLAYMODE is 16 bytes */
                    wr32(pmode + 0x00, mad2_modes[idx][0]);   /* Width */
                    wr32(pmode + 0x04, mad2_modes[idx][1]);   /* Height */
                    wr32(pmode + 0x08, 60);     /* RefreshRate */
                    wr32(pmode + 0x0c, stack_arg(c, 2) ? stack_arg(c, 2) : 21); /* Format */
                }
                c->eax = 0;
            }
        } else if (dslot == 8) {   /* GetAdapterDisplayMode */
            u32 pmode = stack_arg(c, 2);
            if (pmode) {
                memset(xrc_mem + pmode, 0, 0x10);   /* D3DDISPLAYMODE is 16 bytes */
                wr32(pmode + 0x00, 1024);
                wr32(pmode + 0x04, 768);
                wr32(pmode + 0x08, 60);
                wr32(pmode + 0x0c, 21);
            }
            c->eax = 0;
        } else if (dslot == 14) {  /* GetDeviceCaps(self, ad, devtype, *caps) */
            u32 pcaps = stack_arg(c, 3);
            if (pcaps) {
                /* Real D3DCAPS9 field offsets */
                memset(xrc_mem + pcaps, 0, 0x108);
                wr32(pcaps + 0x00, 1);              /* DeviceType: HAL */
                wr32(pcaps + 0x08, 0x00000200u);   /* Caps: ReadDriverData? off */
                wr32(pcaps + 0x0c, 0x00000200u);   /* Caps2: CanRenderIntoWindow */
                wr32(pcaps + 0x10, 0x00000040u);   /* Caps3: DeltaParameter? */
                wr32(pcaps + 0x14, 0x08000000u);   /* PresentationIntervals: IMMEDIATE|ONE */
                wr32(pcaps + 0x1c, 0x0200c11fu);   /* DevCaps: HWTL|HWRASTER|... */
                wr32(pcaps + 0x20, 0x7fffffffu);   /* PrimitiveMiscCaps: generic */
                wr32(pcaps + 0x24, 0x000ff0ffu);   /* RasterCaps */
                wr32(pcaps + 0x28, 0x0000ffffu);   /* ZCmpCaps: all compares */
                wr32(pcaps + 0x38, 0x00000f08u);   /* ShadeCaps: color|alpha */
                wr32(pcaps + 0x3c, 0x00018b5fu);   /* TextureCaps: pow2-ish? MAD2 era */
                wr32(pcaps + 0x40, 0x000fffffu);   /* TextureFilterCaps */
                wr32(pcaps + 0x4c, 0x0000000fu);   /* TextureAddressCaps */
                wr32(pcaps + 0x54, 0x000007ffu);   /* LineCaps */
                wr32(pcaps + 0x58, 4096);          /* MaxTextureWidth */
                wr32(pcaps + 0x5c, 4096);          /* MaxTextureHeight */
                wr32(pcaps + 0x64, 4096);          /* MaxTextureRepeat */
                wr32(pcaps + 0x6c, 16);            /* MaxAnisotropy */
                /* guard the tail block: MaxStreams etc. zeroed */
                /* D3D9 shader versions live later: VertexShaderVersion
                 * at +0xb8 (0x0200 = vs_2_0), Pixel +0xbc (ps_2_0) */
                wr32(pcaps + 0xb8, 0x0200);
                wr32(pcaps + 0xbc, 0x0200);
                /* fixed-function era surface/texture stage caps */
                wr32(pcaps + 0x88, 0x000fffffu);   /* TextureOpCaps-ish */
                wr32(pcaps + 0x90, 0x0000010fu);   /* FVFCaps: 8 lights? */
                wr32(pcaps + 0x94, 0x00000003u);   /* MaxActiveLights-ish */
            }
            c->eax = 0;            /* D3D_OK */
            fprintf(stderr, "mad2-runtime: D3D9 GetDeviceCaps filled\n");
        } else if (dslot == 15 || dslot == 16) {  /* CreateDevice(self,ad,dev,hwnd,flags,pp,
                                      *pparams,**ppdev) */
            u32 ppdev = stack_arg(c, 6);
            if (ppdev) {
                u32 vtd = com_vtbl_new(120, argc_d3d9dev);
                u32 dev = guest_alloc(8);
                wr32(dev, vtd);
                wr32(dev + 4, 1);
                wr32(ppdev, dev);
                g_dev_obj = dev;
                g_dev_vt = vtd;
                /* resource vtables, created once */
                if (!g_surf_vt) {
                    g_surf_vt = com_vtbl_new(14, argc_d3d9surf);
                    g_tex_vt  = com_vtbl_new(22, argc_d3d9tex);
                    g_buf_vt  = com_vtbl_new(13, argc_d3d9buf);
                }
                fprintf(stderr, "mad2-runtime: D3D9 CreateDevice -> device %08x (vt %08x)\n", dev, vtd);
            }
            c->eax = 0;
        }
    }
    return 0;
}
