/* runtime import handlers: CreateFile/ReadFile/WriteFile/SetFilePointer, memory-mapped files and path helpers.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_io(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "CreateFileA") || !strcasecmp(s->name, "CreateFileW")) {
        const int cf_wide = !strcasecmp(s->name, "CreateFileW");
        /* (path, access, share, sec, disp, flags, template): stdcall 7.
         * Open the real file host-side: try $MAD2_GAME_DIR (default the
         * retail game dir), then the raw path. Guest handle -> FILE* table. */
        u32 path = stack_arg(c, 0);
        u32 disp = stack_arg(c, 4);
        const char *mode = (disp == 2 /* CREATE_ALWAYS */ || disp == 1 /* CREATE_NEW */) ? "wb"
                 : (disp == 4 /* OPEN_ALWAYS */) ? "ab"
                 : (disp == 5 /* TRUNCATE_EXISTING */) ? "wb"
                 : ((stack_arg(c, 1) & 0x40000000u) && disp == 3) ? "r+b" : "rb";   /* OPEN_EXISTING + GENERIC_WRITE */
        char buf[512];
        u32 n = 0;
        if (cf_wide) { while (n < sizeof buf - 1 && rd16(path + 2 * n)) { buf[n] = (char)rd16(path + 2 * n); n++; } }
        else { while (n < sizeof buf - 1 && xrc_mem[path + n]) { buf[n] = xrc_mem[path + n]; n++; } }
        buf[n] = 0;
        for (u32 k = 0; k < n; k++) if (buf[k] == '\\') buf[k] = '/';
        if (n > 4 && (!strcasecmp(buf + n - 4, ".bld") || !strcasecmp(buf + n - 4, ".arc") || !strcasecmp(buf + n - 4, ".pak"))) mad2_test_vars(0, 1);
        /* Saves: the engine builds "<dir>/save_gameN" and "<dir>/banner.bin" from a directory string that is never filled
         * on this host (the original asks the shell for Documents), so the path arrives as stack garbage and every save/load
         * failed. Redirect those two names to the save directory (<game dir>/saves, as the SaveLoader mod does). */
        int save_redir = 0;
        { const char *bn = strrchr(buf, '/'); bn = bn ? bn + 1 : buf;
          if (!getenv("MAD2_NO_SAVE_REDIRECT") && (!strncmp(bn, "save_game", 9) || !strcmp(bn, "banner.bin"))) {
              save_redir = 1;
              char sd[1024], nb[512]; mad2_save_dir(sd, sizeof sd);
              snprintf(nb, sizeof nb, "%s/%s", sd, bn); memcpy(buf, nb, sizeof nb); n = (u32)strlen(buf);
              if (disp != 3) {   /* about to (re)write: keep one backup of whatever is there, once per run */
                  char bk[600]; snprintf(bk, sizeof bk, "%s.recomp_bak", buf);
                  struct stat sb; if (stat(buf, &sb) == 0 && sb.st_size > 0 && stat(bk, &sb) != 0) {
                      FILE *fi = fopen(buf, "rb"), *fo = fi ? fopen(bk, "wb") : NULL;
                      if (fi && fo) { char tmp[4096]; size_t k; while ((k = fread(tmp, 1, sizeof tmp, fi)) > 0) fwrite(tmp, 1, k, fo); }
                      if (fi) fclose(fi); if (fo) fclose(fo); } }
              { const char *sb_ = strrchr(buf, '/'); mad2_cv_note_save(sb_ ? sb_ + 1 : buf); mad2_cv_writing = disp != 3 && sb_ && !strncmp(sb_ + 1, "save_game", 9) ? mad2_cv_open_slot : -1; }
              static unsigned nl; if (nl++ < 20) fprintf(stderr, "mad2-save: -> %s (disp=%u)\n", buf, disp); } }
        mad2_cv_note_open(buf);   /* current-level tracking for the cheat-gated mods */
        mad2_lua_event_push("file_open", buf);   /* generic engine event for Lua mods */
        mad2_ml_arc(buf, sizeof buf);
        mad2_rd_apply(buf, sizeof buf);   /* patch-pack redirects (native_redirect.h), after the open was reported under its own name */
        /* Write saves to <name>.tmp and rename it over the real file on CloseHandle, so a cut-off write never
         * leaves an empty or half save in its place. Read 0-byte save files as missing. Adapted from setLore's
         * mad2patch v1.1 saves research (MIT, licenses/mad2patch.txt). */
        int save_atomic = 0;
        char save_final[512] = "";
        if (save_redir && !strcmp(mode, "wb")) {
            const char *bn2 = strrchr(buf, '/'); bn2 = bn2 ? bn2 + 1 : buf;
            size_t bl = strlen(buf);
            int can_atomic = 1;
            /* Keep the original open failure for a read-only or directory target instead of replacing it. */
#ifdef _WIN32
            DWORD fa = mad2_win_attrs_u8(buf);
            if (fa != INVALID_FILE_ATTRIBUTES && (fa & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) can_atomic = 0;
#else
            struct stat sb0;
            if (lstat(buf, &sb0) == 0 && (!S_ISREG(sb0.st_mode) || access(buf, W_OK) != 0)) can_atomic = 0;
#endif
            if (can_atomic && !strncmp(bn2, "save_game", 9) && bl + 5u <= sizeof buf) {
                snprintf(save_final, sizeof save_final, "%s", buf);
                memcpy(buf + bl, ".tmp", 5);
                n = (u32)(bl + 4u);
                save_atomic = 1;
            }
        }
        /* Windows absolute paths arrive as C:\... ; normalize to a relative
         * path under the game directory and resolve case-insensitively. */
        char rel[512];
        const char *src = buf;
#ifdef _WIN32
        /* "C:" is the guest's fake root; a host drive path (Z:/home/..., D:/Games/...) keeps its drive. */
        if (src[0] && src[1] == ':' && !strncasecmp(src + 2, "/TFB/", 5)) src += 2;   /* only the engine's fake install root */
#else
        if (src[0] && src[1] == ':') src += 2;
#endif
        const char *abs_path = src;          /* keep the leading '/' */
        while (*src == '/') src++;
        snprintf(rel, sizeof rel, "%s", src);
        /* collapse duplicate slashes */
        { char *w = rel; for (char *r = rel; *r; r++) { if (*r == '/' && w > rel && w[-1] == '/') continue; *w++ = *r; } *w = 0; }
        /* The engine prefixes its own install root (C:/TFB/bin) to shader and
         * data paths. That root does not exist on this host, and the game is
         * laid out with <game_dir> as that root, so strip the prefix. */
        if (!strncasecmp(rel, "TFB/bin/", 8)) memmove(rel, rel + 8, strlen(rel + 8) + 1);
        else if (!strncasecmp(rel, "TFB/", 4)) memmove(rel, rel + 4, strlen(rel + 4) + 1);
        const char *gd = getenv("MAD2_GAME_DIR");
        FILE *fp = NULL;
        char full[768];
        int open_err = 0;
        mad2_mg_open(buf);      /* forgets the last level's teleporters */
        if (mad2_ml_open(buf, full, sizeof full)) fp = mad2_try_fopen(NULL, full, mode, &open_err);      /* sees every level, to forget the last one's gates */
        if (!fp && mad2_mg_swap(buf, full, sizeof full)) { fp = mad2_try_fopen(NULL, full, mode, &open_err); if (fp) mad2_mg_open(full); }
        /* Optional writable overlay for config/data files (the retail install
         * is read-only): MAD2_OVERRIDE_DIR/<rel> wins when it exists. */
        const char *ov = getenv("MAD2_OVERRIDE_DIR");
        if (!fp && ov && *ov) {
            const char *rel2 = rel;
            size_t glen = gd ? strlen(gd) : 0;
            /* Absolute guest paths inside the game dir still honour the
             * overlay, so a read-only install can be reconfigured. */
#ifdef _WIN32
            if (glen && !strncasecmp(abs_path, gd, glen)) {
#else
            if (glen && !strncmp(abs_path, gd, glen)) {
#endif
                const char *t = abs_path + glen;
                while (*t == '/') t++;
                rel2 = t;
            }
            snprintf(full, sizeof full, "%s/%s", ov, rel2);
            fp = mad2_try_fopen(fp, full, mode, &open_err);
            mad2_mg_open(full);
        }
        /* "C:" maps to the host root here: a stripped absolute guest path IS
         * the host path. Relative paths resolve under the game directory. */
#ifdef _WIN32
        if (!fp && (abs_path[0] == '/' || abs_path[1] == ':')) fp = mad2_try_fopen(fp, abs_path, mode, &open_err);
#else
        if (!fp && abs_path[0] == '/') fp = mad2_try_fopen(fp, abs_path, mode, &open_err);
#endif
        if (!fp && gd && *gd) {
            snprintf(full, sizeof full, "%s/%s", gd, rel);
            fp = mad2_try_fopen(fp, full, mode, &open_err);
        }
        if (!fp) fp = mad2_try_fopen(fp, rel, mode, &open_err);
        if (!fp) {
            snprintf(full, sizeof full, "./%s", rel);
            fp = mad2_try_fopen(fp, full, mode, &open_err);
        }
        Mad2Pk *pk = NULL;
        size_t reln = strlen(rel);
        if (!fp && reln > 4 && (!strcasecmp(rel + reln - 4, ".bld") || !strcasecmp(rel + reln - 4, ".arc")) && !strcmp(mode, "rb")) {   /* last: a plain file, wherever it is, comes first */
            snprintf(full, sizeof full, "%s.pieces", abs_path);
#ifdef _WIN32
            if (abs_path[0] == '/' || abs_path[1] == ':') fp = mad2_try_fopen(fp, full, "rb", &open_err);
#else
            if (abs_path[0] == '/') fp = mad2_try_fopen(fp, full, "rb", &open_err);
#endif
            if (!fp && gd && *gd) { snprintf(full, sizeof full, "%s/%s.pieces", gd, rel); fp = mad2_try_fopen(fp, full, "rb", &open_err); }
            if (fp && !(pk = mad2_pk_open(fp, full))) { fclose(fp); fp = NULL; }
        }
        if (fp && save_redir && !strcmp(mode, "rb")) {
            const char *bn2 = strrchr(buf, '/'); bn2 = bn2 ? bn2 + 1 : buf;
            struct stat sb;
            if (!strncmp(bn2, "save_game", 9) && fstat(fileno(fp), &sb) == 0 && sb.st_size == 0) {
                fclose(fp); fp = NULL; open_err = 2;
                mad2_savefix_init();
                if (mad2_sv.trace) fprintf(stderr, "mad2-save: 0-byte %s treated as missing\n", bn2);
            }
        }
        static FILE *fh[64];
        static u32 nfh;
        if (!fp) { c->eax = 0xffffffffu;   /* INVALID_HANDLE_VALUE */
            g_tl_last_error = (u32)(open_err ? open_err : 2);
            fprintf(stderr, "mad2-runtime: CreateFileA(\"%s\") FAILED (guest %s)\n",
                    buf, stack_arg(c, 0) ? gstr(stack_arg(c, 0)) : "?");
            if (strstr(buf, "save_game")) { static int sg_; if (sg_++ < 2) { u32 pa = stack_arg(c, 0);
                fprintf(stderr, "mad2-sg: path@%08x ra=%08x bytes:", pa, rd32(c->esp));
                for (u32 k = 0; k < 96; k++) fprintf(stderr, " %02x", xrc_mem[pa + k]);
                fprintf(stderr, "\n"); } } }
        else {
            u32 idx = 0xffffffffu;
            for (u32 k = 0; k < MAD2_MAX_FH; k++) {   /* several threads open streams at once: claim the slot atomically */
                FILE *none = NULL;
                if (__atomic_compare_exchange_n(&g_fh[k], &none, fp, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) { idx = k; break; }
            }
            if (idx == 0xffffffffu) { fclose(fp); mad2_pk_close(pk); if (save_atomic) remove(buf); g_tl_last_error = 4; c->eax = 0xffffffffu; }
            else {
                g_tl_last_error = 0;
                g_pk[idx] = pk;   /* the game has no handle to it yet */
                if (save_atomic) {
                    snprintf(g_fh_atomic_tmp[idx], sizeof g_fh_atomic_tmp[idx], "%s", buf);
                    snprintf(g_fh_atomic_final[idx], sizeof g_fh_atomic_final[idx], "%s", save_final);
                } else g_fh_atomic_tmp[idx][0] = 0;
                snprintf(g_fh_name[idx], sizeof g_fh_name[idx], "%s", buf);
                (void)fh; (void)nfh;
                c->eax = 0x70020000u + idx * 4;
                fprintf(stderr, "mad2-runtime: CreateFileA(\"%s\") -> handle %08x (caller ra=%08x)\n",
                        buf, c->eax, rd32(c->esp));
                if (getenv("MAD2_OPEN_STACK")) {
                    static unsigned on, ndump;
                    unsigned every = (unsigned)atoi(getenv("MAD2_OPEN_STACK"));
                    if (every && ++on % every == 0 && ndump++ < 4) {
                        fprintf(stderr, "mad2-openstack tid=%lu n=%u:", (unsigned long)pthread_self(), on);
                        for (u32 q = 0; q < 160; q++) fprintf(stderr, " %08x", rd32(c->esp + 4 * q));
                        fprintf(stderr, "\n");
                    }
                }
                /* Boot progress: level archives stream for most of the load.
                 * Track them per handle so the user sees how far along we are. */
                if (strstr(buf, ".BLD") || strstr(buf, ".ARC") ||
                    strstr(buf, ".bld") || strstr(buf, ".arc")) {
                    mad2_cave_level(buf);
                    struct stat st;
                    fh_stream_flag[idx] = 1;
                    fh_stream_done[idx] = 0;
                    fh_stream_pct[idx] = 0;
                    fh_stream_size[idx] = pk ? pk->size : (!fstat(fileno(fp), &st) && st.st_size > 0)
                        ? (unsigned long long)st.st_size : 0;
                    const char *base = strrchr(buf, '/');
                    base = base ? base + 1 : buf; mad2_level_opened(base);
                    mad2_boot_stage("loading %s%s", base,
                            fh_stream_size[idx] ? "" : " (size unknown)");
                }
            }
        }
        pop_args(c, 28);
        return 1;
    }
    if (!strcasecmp(s->name, "CreateFileMappingA") || !strcasecmp(s->name, "CreateFileMappingW")) {
        /* (hFile, sec, protect, maxHi, maxLo, name): file-backed mapping handle. FMOD maps sound banks. */
        u32 h = stack_arg(c, 0), hi = stack_arg(c, 3), lo = stack_arg(c, 4);
        FILE *fp = mad2_fh(h); int idx = -1;
        for (int q = 0; q < MAD2_MAPN; q++) if (!mapfp[q] && !mapanon[q]) { idx = q; break; }
        if (h == 0xffffffffu && idx >= 0 && lo) {   /* anonymous (pagefile-backed) mapping, e.g. FMOD's shared-memory semaphore */
            u32 base = guest_alloc(lo + 16);
            if (base) { memset(xrc_mem + base, 0, lo + 16); mapanon[idx] = base; mapanon_seen[mapanon_seen_n++ % 512] = base; mapsz[idx] = lo; c->eax = 0x70070000u + (u32)idx * 4;
                fprintf(stderr, "mad2-runtime: CreateFileMapping(anon) size=%u -> %08x\n", lo, c->eax); }
            else c->eax = 0;
        } else if (fp && idx >= 0) {
            long cur = ftell(fp); fseek(fp, 0, SEEK_END); long end = ftell(fp); fseek(fp, cur, SEEK_SET);
            mapfp[idx] = fp; mapsz[idx] = (hi || lo) ? lo : (u32)end;
            c->eax = 0x70070000u + (u32)idx * 4;
            fprintf(stderr, "mad2-runtime: CreateFileMapping h=%08x size=%u -> %08x\n", h, mapsz[idx], c->eax);
        } else { c->eax = 0; static unsigned nx_; if (nx_++ < 20) fprintf(stderr, "mad2-runtime: CreateFileMapping FAILED (no free slot or bad handle) h=%08x idx=%d\n", h, idx); }
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->name, "MapViewOfFile") || !strcasecmp(s->name, "MapViewOfFileEx")) {
        /* (hMap, access, offHi, offLo, bytes[, base]) */
        extern FILE *mad2_map_fp(u32 idx); extern u32 mad2_map_sz(u32 idx);
        u32 hm = stack_arg(c, 0), off = stack_arg(c, 3), bytes = stack_arg(c, 4);
        u32 idx = (hm - 0x70070000u) / 4;
        FILE *fp = (hm >= 0x70070000u && idx < MAD2_MAPN) ? mad2_map_fp(idx) : NULL;
        c->eax = 0;
        if (hm >= 0x70070000u && idx < MAD2_MAPN && mapanon[idx]) c->eax = mapanon[idx];
        else if (fp) {
            u32 sz = mad2_map_sz(idx); u32 n = bytes ? bytes : (sz > off ? sz - off : 0);
            u32 p = n ? guest_alloc(n + 16) : 0;
            if (p) { long cur = ftell(fp); fseek(fp, off, SEEK_SET); size_t r = fread(xrc_mem + p, 1, n, fp); fseek(fp, cur, SEEK_SET); (void)r; c->eax = p; }
            fprintf(stderr, "mad2-runtime: MapViewOfFile map=%08x off=%u bytes=%u -> %08x\n", hm, off, n, c->eax);
        }
        pop_args(c, !strcasecmp(s->name, "MapViewOfFileEx") ? 24 : 20);
        return 1;
    }
    if (!strcasecmp(s->name, "UnmapViewOfFile")) {
        u32 p = stack_arg(c, 0); int anon_ = 0; for (int q = 0; q < MAD2_MAPN; q++) if (mapanon[q] == p) anon_ = 1; for (int q = 0; q < 512; q++) if (mapanon_seen[q] == p) anon_ = 1; if (p > 0x10000u && !anon_) guest_free(p);
        c->eax = 1; pop_args(c, 4); return 1;
    }
    if (!strcasecmp(s->name, "ReadFile")) {
        /* (hFile, buf, toRead, *read, overlapped): stdcall 5. With an
         * OVERLAPPED struct, seek to ovl->Offset first and record the
         * transferred count at ovl->InternalHigh so the engine's
         * GetOverlappedResult polling sees a completed operation. */
        u32 h = stack_arg(c, 0), buf = stack_arg(c, 1),
            want = stack_arg(c, 2), pread = stack_arg(c, 3),
            ovl = stack_arg(c, 4);
        FILE *fp = mad2_fh(h);
        Mad2Pk *pk = fp ? g_pk[(h - 0x70020000u) / 4] : NULL;
        u32 done = 0;
        int rerr = 0;
        long trace_offset = -1;
        int trace_io = getenv("MAD2_TRACE_IO") != NULL;
        if (fp && buf) {
            static unsigned bld_reads, bld_bytes;
            /* match by name: the .BLD handle slot shifts between runs */
            static u32 bld_handle;
            {
                u32 bidx = (h - 0x70020000u) / 4;
                if (bidx < MAD2_MAX_FH && g_fh_name[bidx][0]) {
                    if (!bld_handle && strstr(g_fh_name[bidx], ".BLD"))
                        bld_handle = h;
                }
            }
            if (h == bld_handle) {
                if (bld_reads++ < 3 || (bld_reads % 500) == 0)
                    fprintf(stderr, "mad2-dbg: BLD read #%u size=%u total=%u\n",
                            bld_reads, want, bld_bytes);
                bld_bytes += want;
            }
            /* Boot progress: report archive stream completion every 10%. */
            {
                u32 bidx2 = (h - 0x70020000u) / 4;
                if (bidx2 < MAD2_MAX_FH && fh_stream_flag[bidx2]) {
                    fh_stream_done[bidx2] += want;
                    unsigned long long tot = fh_stream_size[bidx2];
                    if (tot) {
                        unsigned pct = (unsigned)(fh_stream_done[bidx2] * 100 / tot);
                        if (pct >= fh_stream_pct[bidx2] + 10) {
                            fh_stream_pct[bidx2] = pct;
                            const char *base = strrchr(g_fh_name[bidx2], '\\');
                            base = base ? base + 1 : g_fh_name[bidx2];
                            const char *slash = strrchr(base, '/');
                            base = slash ? slash + 1 : base;
                            mad2_boot_stage("streaming %s: %u%% (%u MB)", base, pct,
                                    (unsigned)(fh_stream_done[bidx2] >> 20));
                        }
                    }
                }
            }
            if (ovl && pk) pk->pos = rd32(ovl + 8);
            else if (ovl) fseek(fp, (long)rd32(ovl + 8), SEEK_SET);  /* ovl->Offset */
            if (trace_io) trace_offset = pk ? (long)pk->pos : ftell(fp);
            /* 4 KB stack buffer only: the XCtx dispatch frames have little
             * headroom, and a 64 KB local smashed the host stack (early
             * garbage quit). memcpy per chunk is fine; the load pace is the
             * game's own block loop, not this copy. */
            u8 tmp[4096];
            /* File IO is host-side and the guest buffer is private until the
             * call returns: let other guest threads run while this thread
             * reads (the GIL otherwise serializes every chunk read and made
             * level loads ~8x slower). */
            mad2_gil_release();
            if (pk) done = mad2_pk_read(pk, &xrc_mem[buf], want);
            else {
                errno = 0;
                while (done < want) {
                    u32 chunk = want - done > sizeof tmp ? sizeof tmp : want - done;
                    size_t got = fread(tmp, 1, chunk, fp);
                    if (!got) break;
                    memcpy(&xrc_mem[buf + done], tmp, got);
                    done += got;
                    if (got < chunk) break;
                }
                if (ferror(fp)) rerr = (int)mad2_winerr(errno ? errno : EIO);
            }
            mad2_gil_acquire();
        }
        if (trace_io) {
            { struct timespec _ts; clock_gettime(CLOCK_MONOTONIC, &_ts);
              fprintf(stderr, "[DEBUG-waterhole-io] t=%ld.%03ld thread=%lu h=%08x offset=%ld want=%u done=%u ovl=%08x error=%d eof=%d\n",
                    _ts.tv_sec, _ts.tv_nsec / 1000000,
                    (unsigned long)pthread_self(), h, trace_offset, want, done, ovl,
                    fp ? ferror(fp) : -1, fp ? feof(fp) : -1); }
        }
        { static int rl_ = -1; static unsigned nrl_; if (rl_ < 0) rl_ = getenv("MAD2_AUDIO_TELEMETRY") != NULL;
          if (rl_ && (done == 0 || !fp) && want > 0 && nrl_++ < 400) {   /* short read / EOF / bad handle: what a stream or loader would see as a failure */
              u32 bi_ = (h - 0x70020000u) / 4;
              fprintf(stderr, "mad2-io: [%5.1fs] ReadFile %s h=%08x want=%u got=%u file='%s' ra=%08x\n", mad2_boot_elapsed(), fp ? "SHORT" : "BADHANDLE", h, want, done,
                      (fp && bi_ < MAD2_MAX_FH) ? g_fh_name[bi_] : "?", rd32(c->esp)); } }
        if (ovl) { wr32(ovl + 0, (u32)rerr); wr32(ovl + 4, done); }  /* Internal (error), InternalHigh (transferred) */
        if (pread) wr32(pread, done);
        if (rerr) { g_tl_last_error = (u32)rerr; c->eax = 0; pop_args(c, 20); return 1; }
        if (ovl && fp && getenv("MAD2_OVL_PENDING")) {
            /* Real Windows (and Wine, verified by relay trace) completes an
             * overlapped ReadFile on a FILE_FLAG_OVERLAPPED handle as pending:
             * FALSE + ERROR_IO_PENDING, then the app calls GetOverlappedResult
             * (bWait) or waits on ovl->hEvent. The data is already in place. */
            u32 hev = rd32(ovl + 16);
            if (hev) mad2_event_set(hev, 1);
            g_tl_last_error = 997;   /* ERROR_IO_PENDING */
            c->eax = 0;
            pop_args(c, 20);
            return 1;
        }
        c->eax = 1;
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "GetOverlappedResult")) {
        /* (hFile, lpOverlapped, *transferred, bWait): stdcall 4. Our operations complete at once:
         * ovl+0 is the Windows error code when one failed (set by ReadFile/WriteFile), else 0. */
        u32 ovl = stack_arg(c, 1), ptr = stack_arg(c, 2);
        u32 err = ovl ? rd32(ovl + 0) : 0, done = ovl ? rd32(ovl + 4) : 0;
        if (ptr) wr32(ptr, done);
        if (err) { g_tl_last_error = err; c->eax = 0; }
        else c->eax = 1;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "SetFilePointer")) {
        /* (hFile, low, high, method): stdcall 4 */
        u32 h = stack_arg(c, 0), low = stack_arg(c, 1), meth = stack_arg(c, 3);
        FILE *fp = mad2_fh(h);
        Mad2Pk *pk = fp ? g_pk[(h - 0x70020000u) / 4] : NULL;
        if (pk) c->eax = pk->pos = low + (meth == 0 ? 0 : meth == 1 ? pk->pos : pk->size);
        else if (fp) {
            long off = (long)low;
            int w = (meth == 0) ? SEEK_SET : (meth == 1) ? SEEK_CUR : SEEK_END;
            fseek(fp, off, w);
            c->eax = (u32)ftell(fp);
        } else c->eax = 0xffffffffu;
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "GetFileSize") || !strcasecmp(s->name, "GetFileSizeEx")) {
        u32 h = stack_arg(c, 0);
        FILE *fp = mad2_fh(h);
        u32 sz = 0;
        Mad2Pk *pk = fp ? g_pk[(h - 0x70020000u) / 4] : NULL;
        if (fp) {
            long cur = ftell(fp);
            fseek(fp, 0, SEEK_END);
            long end = pk ? (long)pk->size : ftell(fp);
            fseek(fp, cur, SEEK_SET);
            sz = (u32)end;
            if (!strcasecmp(s->name, "GetFileSizeEx")) {
                u32 hi = stack_arg(c, 1);   /* PLARGE_INTEGER */
                if (hi) { wr32(hi, sz); wr32(hi + 4, 0); }
                c->eax = 1;
                pop_args(c, 8);
                return 1;
            }
        }
        c->eax = sz;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetDriveTypeA") || !strcasecmp(s->name, "GetDriveTypeW")) {
        c->eax = 3;  /* DRIVE_FIXED */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "GetLogicalDriveStringsA")) {
        /* (nBufferLength, lpBuffer): fill "C:\\",NUL then an empty terminator. */
        u32 n = stack_arg(c, 0), buf = stack_arg(c, 1);
        u32 need = 4 + 1;   /* "C:\\" + NUL + final NUL */
        if (buf && n >= need) {
            xrc_mem[buf+0]='C'; xrc_mem[buf+1]=':'; xrc_mem[buf+2]='\\';
            xrc_mem[buf+3]=0; xrc_mem[buf+4]=0;
            c->eax = 4;
        } else {
            c->eax = need;
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetCurrentDirectoryA")) {
        u32 n = stack_arg(c, 0), buf = stack_arg(c, 1);
        const char *gd = getenv("MAD2_GAME_DIR");
        if (!gd || !*gd) gd = ".";
        char win[512];
#ifdef _WIN32
        snprintf(win, sizeof win, "%s%s", gd[0] && gd[1] == ':' ? "" : "C:", gd);
#else
        snprintf(win, sizeof win, "C:%s", gd);
#endif
        for (char *p = win; *p; p++) if (*p == '/') *p = '\\';
        u32 len = (u32)strlen(win);
        if (buf && n > len) {
            for (u32 k = 0; k <= len; k++) xrc_mem[buf + k] = (u8)win[k];
            c->eax = len;
        } else {
            c->eax = len + 1;  /* required size */
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "QueryPerformanceFrequency")) {
        u32 p = stack_arg(c, 0);
        if (p) { wr32(p, 10000000u); wr32(p + 4, 0); }  /* 10 MHz */
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "QueryPerformanceCounter")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            /* Real monotonic time at 10 MHz, matching QueryPerformanceFrequency
             * above. A counter that advances per call makes the engine believe
             * almost no time passes between frames, which stalls time-driven
             * fades, animation and streaming logic. */
            /* Counted from process start (+1 s), not from host boot: fmod.dll's FMOD_OS_Time_GetNs (100865c0) computes
             * QPC * 1000000 / QPF in signed 64-bit, which overflows once QPC passes 9.2e12 = 10.7 days of host uptime
             * -> FMOD's clock goes negative/jumps and its update/stream timing breaks. */
            u64 qpc = mad2_qpc();
            wr32(p, (u32)qpc);
            wr32(p + 4, (u32)(qpc >> 32));
        }
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    return 0;
}
