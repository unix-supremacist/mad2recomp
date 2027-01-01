/* runtime import handlers: D3DX helpers, DirectSound stubs, GetFullPathName/GetSystemDirectory and unhandled path.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_d3dx(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "DefWindowProcA") || !strcasecmp(s->name, "DefWindowProcW")) {
        c->eax = 0;   /* default processing for the lifecycle messages we send */
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "D3DXCheckTextureRequirements")) {
        /* (dev, *w, *h, *mips, usage, format, pool): report the caller's own
         * dimensions as acceptable instead of failing texture creation. The
         * device accepts the formats the engine uses (see CheckDeviceFormat
         * above), so this is a size/count query, not a capability decision. */
        u32 pw = stack_arg(c, 1), ph = stack_arg(c, 2), pm = stack_arg(c, 3);
        if (pw && !rd32(pw)) wr32(pw, 1024);
        if (ph && !rd32(ph)) wr32(ph, 1024);
        if (pm) wr32(pm, 1);
        c->eax = 0;   /* D3D_OK */
        pop_args(c, 28);
        return 1;
    }
    if (!strcasecmp(s->name, "D3DXCreateTexture")) {
        /* stdcall 8 args; the native bridge performs the real device call. */
        if (mad2_native_d3dx_create_texture(c)) { pop_args(c, 32); return 1; }
    }
    if (!strcasecmp(s->name, "D3DXLoadSurfaceFromMemory")) {
        fprintf(stderr, "mad2-native-d3d: LSFM enter surf=%08x\n", stack_arg(c, 0));
        /* stdcall 10 args; the native bridge locks the DXVK surface and copies
         * the source pixels. */
        if (mad2_native_load_surface(c)) { pop_args(c, 40); return 1; }
    }
    if (!strcasecmp(s->name, "D3DXGetShaderConstantTable")) {
        if (getenv("MAD2_TRACE_SHADER")) {
            static unsigned traced;
            unsigned n = __atomic_fetch_add(&traced, 1, __ATOMIC_RELAXED);
            u32 p = stack_arg(c, 0);
            if (n < 12 && p && (p & 0xfffu) <= 0xfe0u) {
                fprintf(stderr, "[DEBUG-waterhole-shader] return=%08x p=%08x words=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",
                        rd32(c->esp), p, rd32(p), rd32(p+4), rd32(p+8), rd32(p+12), rd32(p+16), rd32(p+20), rd32(p+24), rd32(p+28));
                fprintf(stderr, "[DEBUG-waterhole-shader-frame] return=%08x caller=%08x saved_ptr=%08x byte_count=%u pointer_match=%u\n",
                        rd32(c->esp), rd32(c->esp+0x38), rd32(c->esp+0x3c), rd32(c->esp+0x40), rd32(c->esp+0x3c)==p);
#ifdef MAD2_NATIVE32
                if (getenv("MAD2_DUMP_FULL_SHADER") && n < 2 && rd32(c->esp+0x3c)==p) {
                    u32 ra = rd32(c->esp), caller = rd32(c->esp+0x38), len = rd32(c->esp+0x40);
                    const char *path = ra==0x22061270u && caller==0x2801b41eu ? "reports/waterhole-runtime-vertex.bin" :
                                       ra==0x22061630u && caller==0x28018eeeu ? "reports/waterhole-runtime-pixel.bin" : NULL;
                    unsigned char copy[4096];
                    if (path && len && len <= sizeof copy) {
                        ngc_result copied = ngc_read((uintptr_t)xrc_mem, p, copy, len);
                        if (copied.status == NGC_OK) {
                            FILE *f = fopen(path, "wb");
                            if (f) { size_t k = fwrite(copy, 1, len, f); int closed=fclose(f);
                                fprintf(stderr, "[DEBUG-waterhole-shader-full] path=%s size=%zu close=%d\n", path, k, closed); }
                        } else fprintf(stderr, "[DEBUG-waterhole-shader-full] copy_status=%d bytes=%zu\n", copied.status, copied.transferred);
                    }
                }
#endif
                u32 words = (rd32(p + 4) >> 16) & 0x7fffu;
                u32 bytes = 8u + words * 4u;
                if (getenv("MAD2_DUMP_SHADER") && n < 2 && (rd32(p+4) & 0xffffu) == 0xfffeu &&
                    rd32(p+8) == 0x42415443u && bytes <= 4096u - (p & 0xfffu)) {
                    const char *path = rd32(p) == 0xfffe0300u ? "reports/waterhole-vertex-ctab.bin" :
                                       rd32(p) == 0xffff0300u ? "reports/waterhole-pixel-ctab.bin" : NULL;
                    FILE *out = path ? fopen(path, "wb") : NULL;
                    if (out) {
                        size_t wrote = fwrite(xrc_mem + p, 1, bytes, out);
                        int closed = fclose(out);
                        fprintf(stderr, "[DEBUG-waterhole-shader] dump=%s bytes=%zu close=%d\n", path, wrote, closed);
                    }
                }
            }
        }
        /* (pFunction, **ppConstantTable) stdcall 8. Returning no table sends
         * the caller down its own error path (igGfx checks the pointer and
         * stores an error igResult); it never dereferences a half-built COM
         * object. A real constant table would need the shader bytecode parsed
         * and the D3DXCONSTANTTABLE interface implemented. */
#ifdef MAD2_NATIVE32
        int d3dx_output_attempted = 0;
        if (getenv("MAD2_NATIVE_D3DX_CTAB")) {
            /* Static-shader path: the original helper's saved pointer and
             * logical byte count remain on this frame (verified for exactly
             * these two chains in native32-shader-length.log). Any other
             * chain, mismatch or malformed shader falls through to E_FAIL. */
            u32 p = stack_arg(c, 0);
            u32 ra = rd32(c->esp), caller = rd32(c->esp + 0x38);
            u32 saved = rd32(c->esp + 0x3c), len = rd32(c->esp + 0x40);
            int chain = (ra == 0x22061270u && caller == 0x2801b41eu) ||
                        (ra == 0x22061630u && caller == 0x28018eeeu);
            if (p && chain && saved == p && len && len <= 65536u) {
                unsigned char *bytes = (unsigned char *)malloc(len);
                u32 tg = 0;
                if (bytes) {
                    ngc_result rr = ngc_read((uintptr_t)xrc_mem, p, bytes, len);
                    if (rr.status == NGC_OK) tg = mad2_d3dx_table_create(bytes, len);
                    else fprintf(stderr, "mad2-d3dx: shader copy status=%d got=%zu\n",
                                 rr.status, rr.transferred);
                    free(bytes);
                }
                u32 pp2 = stack_arg(c, 1);
                if (tg && pp2) {
                    d3dx_output_attempted = 1;
                    ngc_result wr = ngc_write((uintptr_t)xrc_mem, pp2, &tg, sizeof tg);
                    if (wr.status == NGC_OK) {
                        c->eax = 0;
                        pop_args(c, 8);
                        return 1;
                    }
                    /* A short checked write may already have committed a prefix.
                     * Never retry or pretend publishing succeeded. */
                }
                if (tg) {           /* never publish without an output slot */
                    pthread_mutex_lock(&g_d3dxct_mu);
                    for (unsigned i = 0; i < MAD2_D3DX_REG; i++)
                        if (g_d3dxct_reg[i].live && g_d3dxct_reg[i].t.guest == tg) {
                            g_d3dxct_reg[i].live = 0;
                            d3dx_com_release(&g_d3dxct_reg[i].t);
                            break;
                        }
                    pthread_mutex_unlock(&g_d3dxct_mu);
                }
            }
        }
#endif
        u32 pp = stack_arg(c, 1);
#ifdef MAD2_NATIVE32
        if (pp && !d3dx_output_attempted) {
            const u32 zero = 0;
            (void)ngc_write((uintptr_t)xrc_mem, pp, &zero, sizeof zero);
        }
#else
        if (pp) wr32(pp, 0);
#endif
        c->eax = 0x80004005u;            /* E_FAIL */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "D3DXGetShaderInputSemantics")) {
#ifdef MAD2_NATIVE32
        if (!strcasecmp(s->dll,"d3dx9_35.dll") && getenv("MAD2_NATIVE_D3DX_SEMANTICS")) {
            c->eax=mad2_d3dx_input_semantics(c);pop_args(c,12);return 1;
        }
#endif
        /* (pFunction, pSemantics, *pCount) stdcall 12. Unsupported fallback
         * reports failure rather than inventing vertex declarations. */
        u32 pp = stack_arg(c, 1), pc = stack_arg(c, 2);
        if (pp) wr32(pp, 0);
        if (pc) wr32(pc, 0);
        c->eax = 0x80004005u;
        pop_args(c, 12);
        return 1;
    }
#ifdef MAD2_NATIVE32
    if (!strcasecmp(s->dll, "d3dx9_35.dll") && !strcmp(s->name, "D3DXCompileShader")) {
        const char *native_compiler=getenv("MAD2_NATIVE_D3DX_COMPILER");
        if(native_compiler && *native_compiler) {
            c->eax=mad2_d3dx_compile_native(c,native_compiler);
            if(getenv("MAD2_D3DX_COMPILER_TRACE"))
                fprintf(stderr,"mad2-d3dx: native compile HRESULT=%08x\n",c->eax);
            pop_args(c,40);return 1;
        }
        /* No native HLSL-to-D3D9 compiler is wired up. Honor the observed
         * caller's error path rather than claiming a compiled shader exists.
         * Output writes are best-effort checked copies and may be partial. */
        if (getenv("MAD2_D3DX_DUMP_SOURCE")) {
            static unsigned source_count;
            unsigned id = __sync_fetch_and_add(&source_count, 1);
            u32 src = stack_arg(c, 0), len = stack_arg(c, 1);
            char entry[65] = {0}, profile[65] = {0}, path[128];
            u32 ep = stack_arg(c, 4), pp = stack_arg(c, 5);
            for (unsigned k = 0; k < 64; ++k) {
                if (!ep || ep > UINT32_MAX - k || ngc_read((uintptr_t)xrc_mem, ep + k, entry + k, 1).status != NGC_OK || !entry[k]) break;
            }
            for (unsigned k = 0; k < 64; ++k) {
                if (!pp || pp > UINT32_MAX - k || ngc_read((uintptr_t)xrc_mem, pp + k, profile + k, 1).status != NGC_OK || !profile[k]) break;
            }
            int dumped = 0;
            if (id < 32 && src && len && len <= NGC_MAX_COPY) {
                u8 *copy = malloc(len);
                if (copy && ngc_read((uintptr_t)xrc_mem, src, copy, len).status == NGC_OK) {
                    snprintf(path, sizeof path, "reports/d3dx-source-%03u.hlsl", id);
                    FILE *outf = fopen(path, "wb");
                    if (outf) { dumped = fwrite(copy, 1, len, outf) == len; if (fclose(outf)) dumped = 0; }
                }
                free(copy);
            }
            fprintf(stderr, "mad2-d3dx: compile source=%u bytes=%u entry=%s profile=%s flags=%08x dumped=%d\n",
                    id, len, entry, profile, stack_arg(c, 6), dumped);
        }
        const u32 zero = 0;
        for (unsigned i = 7; i <= 9; ++i) {
            u32 out = stack_arg(c, i);
            if (out) (void)ngc_write((uintptr_t)xrc_mem, out, &zero, sizeof zero);
        }
        c->eax = 0x80004001u; /* E_NOTIMPL */
        pop_args(c, 40);
        return 1;
    }
#endif
    if (!strcasecmp(s->name, "D3DXGetVertexShaderProfile") ||
        !strcasecmp(s->name, "D3DXGetPixelShaderProfile")) {
        /* (device) -> profile name. The device caps reported by this runtime
         * advertise vs_2_0/ps_2_0 (0x0200 at D3DCAPS9 +0xb8/+0xbc), so report
         * the matching baseline profile. The engine compares profile strings
         * when choosing shader models; whether it tolerates NULL is untested. */
        c->eax = guest_str(!strcasecmp(s->name, "D3DXGetVertexShaderProfile")
                           ? "vs_2_0" : "ps_2_0");
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "DirectSoundCreate8")) {
        /* (GUID*, IDirectSound8**, IUnknown*): stdcall 3. FMOD's output init
         * creates the playback device through this entry (not CoCreateInstance).
         * Same fake IDirectSound8 as the COM path: methods are served by the
         * COM fake table (audio stays silent but well-formed). */
        u32 out = stack_arg(c, 1);
        static int ds_calls; ds_calls++;
        if (getenv("MAD2_DS_FAIL") && ds_calls >= atoi(getenv("MAD2_DS_FAIL"))) {   /* DSERR_NODRIVER: let FMOD fall back to WINMM */
            if (out) wr32(out, 0);
            c->eax = 0x88780078u;
            pop_args(c, 12);
            return 1;
        }
        u32 vt = com_vtbl_new(12, argc_ds8); mad2_ds8_vt_note(vt);
        u32 obj = guest_alloc(8);
        wr32(obj, vt);
        wr32(obj + 4, 1);
        if (out) wr32(out, obj);
        c->eax = 0;   /* DS_OK */
        fprintf(stderr, "mad2-runtime: DirectSoundCreate8 -> %08x (vt %08x)\n", obj, vt);
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->name, "DirectSoundEnumerateA")) {
        /* (pCallback, pContext): stdcall 2. Enumerate the primary driver only
         * - fmod takes the first usable output device. The Win32 callback is
         * (lpGuid, desc, module, lpContext) stdcall 4, BOOL result. */
        u32 cb = stack_arg(c, 0), ctx = stack_arg(c, 1);
        fprintf(stderr, "mad2-runtime: DirectSoundEnumerateA cb=%08x ctx=%08x\n", cb, ctx);
        if (cb) {
            /* FMOD's registration callback (0x1008d300) rejects NULL lpGuid
             * (test edi; je ret 1), so enumerate with a real (zero) GUID
             * pointer - on Windows sound devices always have GUIDs. */
            u32 guid = guest_alloc(16);   /* guest_alloc zeroes */
            u32 desc = guest_str("Primary Sound Driver");
            call_guest(cb, guid, desc, 0, ctx, (STACK_TOP - 0x1000u));
        }
        c->eax = 0;   /* S_OK */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetFullPathNameA") || !strcasecmp(s->name, "GetFullPathNameW")) {
        /* (name, bufsz, buf, *filepart): stdcall 4. fmod resolves the
         * dsound.dll path it built from GetSystemDirectoryA; the name is
         * already absolute in this tree, so echo it back. Returns the copied
         * length excluding the null, or the required size when too small. */
        u32 name = stack_arg(c, 0), sz = stack_arg(c, 1), buf = stack_arg(c, 2), part = stack_arg(c, 3);
        int wide = !!strchr(s->name, 'W');
        if (!name) { c->eax = 0; pop_args(c, 16); return 1; }
        u32 len = 0;
        if (wide) { while (rd16(name + 2 * len)) len++; } else { while (xrc_mem[name + len]) len++; }
        u32 need = wide ? (len + 1) * 2 : len + 1;
        if (!buf || sz < need) { c->eax = need; pop_args(c, 16); return 1; }
        u32 last = 0;
        for (u32 i = 0; i <= len; i++) {
            u16 ch = wide ? rd16(name + 2 * i) : xrc_mem[name + i];
            if (wide) wr16(buf + 2 * i, ch); else xrc_mem[buf + i] = (u8)ch;
            if (ch == '\\' || ch == '/') last = i + 1;
        }
        if (part) wr32(part, buf + (wide ? 2 * last : last));
        c->eax = len;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "GetSystemDirectoryA") || !strcasecmp(s->name, "GetSystemDirectoryW")) {
        /* (buf, size): stdcall 2. fmod locates dsound.dll through this when
         * creating the output device; a fake Windows path is enough since
         * LoadLibrary is served by the runtime. Returns the copied length
         * excluding the null, or the required size (including null) when the
         * buffer is too small - the real Win32 contract. */
        u32 buf = stack_arg(c, 0), sz = stack_arg(c, 1);
        static const char sysd[] = "C:\\Windows\\System32";
        const u32 len = sizeof sysd - 1;
        int wide = !!strchr(s->name, 'W');
        u32 need = wide ? (len + 1) * 2 : len + 1;
        if (!buf || sz < need) { c->eax = need; pop_args(c, 8); return 1; }
        if (wide) {
            for (u32 i = 0; i <= len; i++) wr16(buf + 2 * i, (u16)(u8)sysd[i]);
            c->eax = len;
        } else {
            for (u32 i = 0; i <= len; i++) xrc_mem[buf + i] = (u8)sysd[i];
            c->eax = len;
        }
        pop_args(c, 8);
        return 1;
    }
    return 0;
}
