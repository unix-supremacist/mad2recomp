/* Early diagnostic and environment-gated FMOD/debug hooks of the slow dispatcher.
 * Included by runtime_dispatch.h; part of xrc_dispatch_slow. */
static int mad2_dispatch_debug(XCtx *c, u32 target) {
    { static int hist_on = -1; if (hist_on < 0) hist_on = getenv("MAD2_SLOW_HIST") != NULL;
      if (hist_on) { static u32 tg[1u<<18]; static unsigned cnt[1u<<18], total; unsigned h = (target * 2654435761u) >> 14, pr = 0;
        while (tg[h] && tg[h] != target && pr++ < 4096) h = (h + 1) & ((1u<<18)-1);
        if (pr < 4096) { tg[h] = target; cnt[h]++; }
        if (++total % 400000 == 0) { fprintf(stderr, "mad2-slow-hist:"); for (int k = 0; k < 10; k++) { unsigned b = 0, bi = 0; for (unsigned q = 0; q < (1u<<18); q++) if (cnt[q] > b) { b = cnt[q]; bi = q; }
            if (!b) break; fprintf(stderr, " %08x=%u", tg[bi], b); cnt[bi] = 0; } fprintf(stderr, "\n"); memset(cnt, 0, sizeof cnt); } } }
    if (c->esp > 0x10000u && rd32(c->esp) == 0x4a01e836u && getenv("MAD2_TRACE_E800") && c->ecx > 0x10000u) {
        u32 x = rd32(c->ecx + 0x35a4u), pp = x > 0x10000u ? rd32(x + 0x98u) : 0;
        { u32 L = x > 0x10000u ? rd32(x + 0x8cu) : 0, n = L > 0x10000u ? rd32(L + 8u) : 0xffffffffu, arr = L > 0x10000u ? rd32(L + 0x14u) : 0;
          fprintf(stderr, "mad2-e800: modelist L=%08x count=%d arr=%08x", L, (int)n, arr);
          for (u32 i = 0; i < 6 && i < n && arr > 0x10000u; i++) fprintf(stderr, " [%ux%u]", rd32(arr + i * 16), rd32(arr + i * 16 + 4));
          fprintf(stderr, "\n"); }
        fprintf(stderr, "mad2-e800: chain obj=%08x X=%08x [X+98]=%08x byte=%02x\n", c->ecx, x, pp, pp > 0x10000u ? (unsigned)rd8(pp) : 0xffu);
    }
    if (c->esp > 0x10000u && (rd32(c->esp) == 0x4a01e810u || rd32(c->esp) == 0x4a01e826u || rd32(c->esp) == 0x4a01e836u) && getenv("MAD2_TRACE_E800")) {
        u32 sp0 = rd32(0x4a0a26c0u), o = c->ecx;
        fprintf(stderr, "mad2-e800: ra=%08x target=%08x ecx=%08x [4a0a26c0]=%08x vt=%08x [obj+4]=%08x [obj+8]=%08x\n", rd32(c->esp), target, o, sp0,
                o > 0x10000u ? rd32(o) : 0, o > 0x10000u ? rd32(o + 4) : 0, o > 0x10000u ? rd32(o + 8) : 0);
    }
    if (c->esp > 0x10000u && rd32(c->esp) == 0x4a01e88du && !getenv("MAD2_NO_FIX_DEMO_PLAYBACK")) {
        /* ScriptInfoLib (retail) attract-mode playback step 4a01e800: a checked std::vector subscript into the recorded-input
         * vector (begin 0x4a0a28bc, end 0x4a0a28c0, 12-byte entries) at index [0x4a0a2890] fails and calls the CRT's
         * invalid-parameter handler (this call, return address 4a01e88d), after which the code reads through a null
         * vector pointer and the process dies (idle on the title screen). The function is reached by direct calls, so it
         * cannot be hooked at entry; instead unwind its frame here as it would on the "playback off" path: reset the
         * index, restore the saved edi/esi, drop the 0x14-byte locals and return to its caller.
         * Frame at this call: [esp]=ret(4a01e88d) [esp+4]=saved edi [esp+8]=saved esi [+0xc..+0x20]=locals [+0x20]=ret. */
        u32 sp = c->esp;
        static unsigned nl; if (nl++ < 5) fprintf(stderr, "mad2-patch: attract-mode playback with empty/exhausted input list skipped (index=%u)\n", rd32(0x4a0a2890u));
        wr32(0x4a0a2890u, 0); wr32(0x4a0a277cu, 0);
        c->edi = rd32(sp + 4); c->esi = rd32(sp + 8);
        c->eip = rd32(sp + 4 + 4 + 4 + 0x14);
        c->esp = sp + 4 + 4 + 4 + 0x14 + 4;
        return 1;
    }
    if (mad2_fast_enabled()) { XFn ff_ = mad2_fast_lookup(target);
        if (ff_ && !(g_fast_anylvl && c->esp > 0x10000u && rd32(c->esp) == 0x00401b82u)) {
            if (mad2_gil_on()) mad2_gil_yield();
            g_trace_eip = c->eip;
            { u32 k_ = g_disp_n++ & (MAD2_RING_N-1); g_disp_ring[k_] = target; g_disp_ra[k_] = c->eip; }
            if ((++g_dhist_n & 511u) == 0) { g_dhist_t[(target >> 20) & 4095u]++; g_dhist_r[(c->eip >> 20) & 4095u]++; }
            ff_(c); return 1;
        } }
    if (target == 0x24022140u) mad2_shadow_box(c);      /* igMatrix44f::makeOrthographicProjection */
    if (target == 0x20076d50u && getenv("MAD2_TRACE_POOL7")) {
        static unsigned np_; static u32 lastvt_;
        u32 a0 = stack_arg(c, 0);
        if (a0 == 7u) { u32 p = call_guest(target, a0, 0, 0, 0, c->esp - 0x40000); u32 vt = p > 0x10000u ? rd32(p) : 0;
            if (vt != lastvt_ || np_++ < 3) { fprintf(stderr, "mad2-pool7: ra=%08x pool=%08x vt=%08x (was %08x)\n", rd32(c->esp), p, vt, lastvt_); lastvt_ = vt; } }
    }
    if (target == 0x624028c0u && getenv("MAD2_TRACE_SND")) {
        static unsigned ns_; u32 m = stack_arg(c, 0);
        if (ns_++ < 40 && m > 0x10000u) { fprintf(stderr, "mad2-snd: handleSoundCommand #%u this=%08x msg=%08x vt=%08x:", ns_, c->ecx, m, rd32(m));
            for (int q = 2; q < 14; q++) fprintf(stderr, " %08x", rd32(m + 4 * q)); fprintf(stderr, "\n"); }
    }
    {   /* MAD2_FMOD_DECTEST=file@off,len: decode that Ogg through FMOD alone (no mixer), dump PCM16 to /tmp/mad2_dectest.raw */
        static int dt_ = -1; if (dt_ < 0) dt_ = getenv("MAD2_FMOD_DECTEST") != NULL;
        static u32 dsys_; if (dt_ && target == 0x1005c1c0u) dsys_ = stack_arg(c, 0);
        static int dt_done_;
        if (dt_ && dsys_ && !dt_done_ && target == 0x10014530u) {
            dt_done_ = 1; char path[512]; unsigned long off = 0, len = 0; strncpy(path, getenv("MAD2_FMOD_DECTEST"), 511); path[511] = 0;
            char *at = strchr(path, '@'); if (at) { *at = 0; sscanf(at + 1, "%lx,%lx", &off, &len); }
            FILE *af = fopen(path, "rb"); FILE *of = fopen("/tmp/mad2_dectest.raw", "wb");
            if (af && of && len) {
                u32 dat = guest_alloc((u32)len), ex = guest_alloc(0x80), snd = guest_alloc(16), rb = guest_alloc(0x8000), rd = guest_alloc(16), e = c->esp - 0x40000;
                fseek(af, (long)off, SEEK_SET); size_t got = fread(xrc_mem + dat, 1, len, af);
                memset(xrc_mem + ex, 0, 0x80); wr32(ex, 0x6c); wr32(ex + 4, (u32)len);
                u32 dmode = getenv("MAD2_FMOD_DECMODE") ? (u32)strtoul(getenv("MAD2_FMOD_DECMODE"), NULL, 16) : 0x2848u;
                u32 cr = call_guest5(0x10060e90u, dsys_, dat, dmode, ex, snd, e); u32 sp = rd32(snd);
                fprintf(stderr, "mad2-dectest: read %zu createSound r=%u snd=%08x\n", got, cr, sp);
                for (int k = 0; sp && k < 40; k++) { wr32(rd, 0); u32 rr = call_guest(0x100537c0u, sp, rb, 0x8000, rd, e); u32 nb = rd32(rd);
                    if (rr || !nb) { fprintf(stderr, "mad2-dectest: readData r=%u n=%u at chunk %d\n", rr, nb, k); break; } fwrite(xrc_mem + rb, 1, nb, of); }
            }
            if (af) fclose(af); if (of) fclose(of);
        }
    }
    if ((target == 0x10055c70u || target == 0x10001710u) && getenv("MAD2_FMOD_MIXRATE")) {   /* experiment: override the engine's mixer rate */
        u32 nr = (u32)atoi(getenv("MAD2_FMOD_MIXRATE")); fprintf(stderr, "mad2-fmod: overriding mixer rate %d -> %u\n", (int)stack_arg(c, 1), nr);
        wr32(c->esp + 8, nr); }
    if (target == 0x10055d10u || target == 0x10001770u)
        fprintf(stderr, "mad2-fmod: setDSPBufferSize(this=%08x bufferlength=%d numbuffers=%d)\n", stack_arg(c, 0), (int)stack_arg(c, 1), (int)stack_arg(c, 2));
    {   /* MAD2_FMOD_MUTE=1: volume 0 for every sound (the test scripts); =substr[,substr]: only for sounds whose name contains a substring */
        static const char *mu_; static int mu_init_;
        if (!mu_init_) { mu_init_ = 1; mu_ = getenv("MAD2_FMOD_MUTE"); }
        if (mu_ && !strcmp(mu_, "1")) { if (target == 0x10014530u) wr32(c->esp + 8, 0); }      /* 1: everything */
        else if (mu_ && *mu_ && target == 0x10014530u) {
            u32 ch = stack_arg(c, 0), o = guest_alloc(128), e = c->esp - 0x40000;
            wr32(o + 16, 0); call_guest(0x100151f0u, ch, o + 16, 0, 0, e); u32 snd = rd32(o + 16);
            if (snd) { memset(xrc_mem + o + 64, 0, 40); call_guest(0x10053620u, snd, o + 64, 36, 0, e);
                char nm[40]; memcpy(nm, xrc_mem + o + 64, 36); nm[36] = 0;
                char list[256]; strncpy(list, mu_, 255); list[255] = 0;
                for (char *t = strtok(list, ","); t; t = strtok(NULL, ",")) if (strstr(nm, t)) { wr32(c->esp + 8, 0); break; } }
        }
    }
    if ((target == 0x10055c70u || target == 0x10001710u) && getenv("MAD2_FMOD_RESAMPLER")) {   /* 0 nointerp 1 linear 2 cubic 3 spline */
        u32 nr = (u32)atoi(getenv("MAD2_FMOD_RESAMPLER")); fprintf(stderr, "mad2-fmod: overriding resampler %d -> %u\n", (int)stack_arg(c, 5), nr);
        wr32(c->esp + 24, nr); }
    if (target == 0x10055c70u || target == 0x10001710u) g_fmod_mixrate = stack_arg(c, 1);
    if (target == 0x10055c70u || target == 0x10001710u)
        fprintf(stderr, "mad2-fmod: setSoftwareFormat(this=%08x rate=%d fmt=%d outch=%d maxin=%d resampler=%d)\n",
                stack_arg(c, 0), (int)stack_arg(c, 1), (int)stack_arg(c, 2), (int)stack_arg(c, 3), (int)stack_arg(c, 4), (int)stack_arg(c, 5));
    if ((target == 0x10060ed0u || target == 0x10060e90u) && getenv("MAD2_FMOD_SYNCOPEN")) {
        /* (opt-in; made the music retry-storm and hard-lock in testing) System::createSound/createStream with FMOD_NONBLOCKING (0x10000): FMOD opens the sound on its own thread and the game plays it
         * once getOpenState says READY. After a while (~6 min, many level loads) that async opener stops completing: later voice lines and
         * music were created but never played, while blocking in-memory .wav sounds kept working. Open synchronously instead.
         * MAD2_FMOD_SYNCOPEN=1 enables this. */
        u32 md = stack_arg(c, 2);
        if (md & 0x10000u) wr32(c->esp + 4 + 4 * 2, md & ~0x10000u);
    }
    {   /* MAD2_AUDIO_TELEMETRY / MAD2_FMOD_PEAKS: timestamped log of the FMOD calls that start, stop, pause or fade sound, on the
         * same clock as the mad2-boot lines, so "the music stopped" can be traced to the call that did it (and its caller). */
        static int evon_ = -1; if (evon_ < 0) evon_ = getenv("MAD2_AUDIO_HOOKS") != NULL || getenv("MAD2_FMOD_PEAKS") != NULL;
        static u32 cpend_[32], cpend_n_; static double cpend_t_[32];
        if (evon_ && cpend_n_ && target != 0x10060ed0u && target != 0x10060e90u) {   /* results of earlier creates: *ppSound was zeroed before the call, so 0 = failed */
            for (u32 q = 0; q < cpend_n_; q++) { u32 snd = rd32(cpend_[q]);
                fprintf(stderr, "mad2-audio: [%5.1fs] create-result (from %.1fs) -> %s sound=%08x\n", mad2_boot_elapsed(), cpend_t_[q], snd ? "OK" : "FAILED/NULL", snd); }
            cpend_n_ = 0; }
        if (evon_ && (target == 0x10060ed0u || target == 0x10060e90u) ) {   /* System::createStream / createSound(this, name|data, mode, exinfo, ppSound) */
            static unsigned nc_;
            if (nc_++ < 6000) {
                u32 nm = stack_arg(c, 1), md = stack_arg(c, 2), ex = stack_arg(c, 3);
                char nb[72] = "(memory)";
                if (!(md & 0x800u) && nm > 0x10000u) { memcpy(nb, xrc_mem + nm, 70); nb[70] = 0; for (int q = 0; nb[q]; q++) if ((unsigned char)nb[q] < 32 || (unsigned char)nb[q] > 126) nb[q] = '?'; }
                fprintf(stderr, "mad2-audio: [%5.1fs] %s name='%s' mode=%08x exinfo: length=%u fileoffset=%u ra=%08x\n", mad2_boot_elapsed(),
                        target == 0x10060ed0u ? "System::createStream" : "System::createSound", nb, md,
                        ex > 0x10000u ? rd32(ex + 4) : 0, ex > 0x10000u ? rd32(ex + 8) : 0, rd32(c->esp));
            }
        }
        if (evon_ && (target == 0x1005c1c0u || target == 0x1001e370u || target == 0x10020370u || target == 0x1001e310u ||
                      target == 0x1001f930u || target == 0x1001b3b0u)) {
            static unsigned ne_; static int busy_;
            if (!busy_ && ne_ < 400000) {   /* busy_: the name lookups below enter guest code; never log recursively */
                busy_ = 1; ne_++;
                const char *what = target == 0x1005c1c0u ? "System::playSound" : target == 0x1001e370u ? "ChannelGroup::setPaused" :
                    target == 0x10020370u ? "ChannelGroup::stop" : target == 0x1001e310u ? "ChannelGroup::setVolume" :
                    target == 0x1001f930u ? "Channel::stop" : "Channel::setPaused";
                char nm_[40] = ""; unsigned mode_ = 0;
                if (target == 0x1005c1c0u || (target == 0x1001b3b0u && stack_arg(c, 1) == 0u)) {   /* never look a name up on Channel::stop or a pause: the sound may already be released (dangling) and the lookup corrupted the guest stack */
                    u32 o = guest_alloc(128), e = c->esp - 0x40000, snd = 0;
                    if (target == 0x1005c1c0u) snd = stack_arg(c, 2);
                    else { wr32(o + 16, 0); call_guest(0x100151f0u, stack_arg(c, 0), o + 16, 0, 0, e); snd = rd32(o + 16); }   /* Channel::getCurrentSound */
                    if (snd > 0x10000u) { memset(xrc_mem + o + 64, 0, 40); call_guest(0x10053620u, snd, o + 64, 36, 0, e);
                        memcpy(nm_, xrc_mem + o + 64, 36); nm_[36] = 0;
                        wr32(o + 20, 0); call_guest(0x10053a20u, snd, o + 20, 0, 0, e); mode_ = rd32(o + 20); }
                    guest_free(o);
                }
                u32 a1 = stack_arg(c, 1); float fv_; memcpy(&fv_, &a1, 4);
                char as_[32]; if (target == 0x1001e310u) snprintf(as_, sizeof as_, "vol=%.2f", fv_); else snprintf(as_, sizeof as_, "arg=%d", (int)a1);
                fprintf(stderr, "mad2-audio: [%5.1fs] %s this=%08x %s ra=%08x%s%s%s\n", mad2_boot_elapsed(), what, stack_arg(c, 0), as_,
                        rd32(c->esp), nm_[0] ? " sound='" : "", nm_, nm_[0] ? "'" : "");
                (void)mode_;
                busy_ = 0;
            }
        }
    }
    {   /* MAD2_FMOD_PEAKS=1: every 5 s print, per playing stream sound, FMOD's own post-volume wave peak. */
        static int on_ = -1, tel_ = 0; if (on_ < 0) { tel_ = getenv("MAD2_AUDIO_HOOKS") != NULL && !getenv("MAD2_FMOD_PEAKS"); on_ = getenv("MAD2_FMOD_PEAKS") != NULL || tel_; }
        static u32 sys_; static struct { char nm[40]; float mx, vmax, e0, e1; unsigned n; } pk_[16]; static int npk_; static long lastms_, lastprint_;
        {   static int mon_ = -1; static u32 mv_[2]; if (mon_ < 0) mon_ = getenv("MAD2_FMOD_VOL") != NULL;      /* ... and of the engine's master volumes (SoundResolver +0x20 effects, +0x2c streams) */
            u32 rs_ = mon_ ? rd32(0x4c00f0d8u) : 0; if (rs_ > 0x10000u) for (int q = 0; q < 2; q++) { u32 v = rd32(rs_ + (q ? 0x2c : 0x20)); if (v != mv_[q]) { mv_[q] = v; float f; memcpy(&f, &v, 4);
                fprintf(stderr, "mad2-vol: [%5.2fs] MASTER %s=%.4f near target=%08x ra=%08x\n", mad2_boot_elapsed(), q ? "streams" : "effects", f, target, rd32(c->esp)); } } }
        if (target == 0x10014530u) {      /* MAD2_FMOD_VOL=1: every change of a channel's volume with its caller */
            static int von_ = -1; static struct { u32 ch, v; } lv_[64]; if (von_ < 0) von_ = getenv("MAD2_FMOD_VOL") != NULL;
            if (von_) { u32 ch = stack_arg(c, 0), v = stack_arg(c, 1); unsigned q = ch & 63; if (lv_[q].ch != ch || lv_[q].v != v) { lv_[q].ch = ch; lv_[q].v = v; float f; memcpy(&f, &v, 4);
                fprintf(stderr, "mad2-vol: [%5.2fs] ch=%08x volume=%.4f ra=%08x own=%.3f obj=%08x\n", mad2_boot_elapsed(), ch, f, rd32(c->esp + 12), c->esi > 0x10000u ? ({ float o_; memcpy(&o_, xrc_mem + c->esi + 0x3c, 4); (double)o_; }) : -1.0, c->esi); } } }
        if (on_ && target == 0x1005c1c0u) sys_ = stack_arg(c, 0);   /* playSound: this = the FMOD system (System::update is never dispatched by the game) */
        if (on_ && sys_ && target == 0x10014530u) {
            struct timespec np_; clock_gettime(CLOCK_MONOTONIC, &np_);
            long ms_ = np_.tv_sec * 1000L + np_.tv_nsec / 1000000L;
            if (ms_ - lastms_ >= (tel_ ? 250 : 40)) { lastms_ = ms_;
                u32 o = guest_alloc(256), e = c->esp - 0x40000, wb = guest_alloc(1024);
                int seenM_ = 0, nplay_ = 0; char mname_[40] = "";
                for (int i = 0; i < 64; i++) {
                    wr32(o, 0); if (call_guest(0x10056500u, sys_, (u32)i, o, 0, e)) continue; u32 ch = rd32(o); if (!ch) continue;
                    wr32(o + 4, 0xdead); if (call_guest(0x10015110u, ch, o + 4, 0, 0, e) || !xrc_mem[o + 4]) continue;
                    wr32(o + 16, 0); call_guest(0x100151f0u, ch, o + 16, 0, 0, e); u32 snd = rd32(o + 16); if (!snd) continue;
                    wr32(o + 20, 0); call_guest(0x10053a20u, snd, o + 20, 0, 0, e);
                    memset(xrc_mem + o + 64, 0, 40); call_guest(0x10053620u, snd, o + 64, 36, 0, e);
                    float mx = 0, se0 = 0, se1 = 0, pf_ = 0; call_guest(0x100152b0u, ch, wb, 256, 0, e); for (int q = 0; q < 256; q++) { float f0; memcpy(&f0, xrc_mem + wb + 4 * q, 4); float f = f0 < 0 ? -f0 : f0; if (f > mx) mx = f; se0 += f0 * f0; if (q) { float dq = f0 - pf_; se1 += dq * dq; } pf_ = f0; }
                    wr32(o + 12, 0); call_guest(0x10014560u, ch, o + 12, 0, 0, e); float vol; memcpy(&vol, xrc_mem + o + 12, 4);
                    char tag[40]; snprintf(tag, sizeof tag, "%c%.34s", (rd32(o + 20) & 0x80u) ? ((rd32(o + 20) & 0x2u) ? 'M' : 'V') : 'm', (char *)xrc_mem + o + 64);
                    nplay_++; if (tag[0] == 'M' && !seenM_) { seenM_ = 1; snprintf(mname_, sizeof mname_, "%.34s", tag + 1); }
                    int k = -1; for (int j = 0; j < npk_; j++) if (!strcmp(pk_[j].nm, tag)) k = j;
                    if (k < 0 && npk_ < 16) { k = npk_++; memcpy(pk_[k].nm, tag, 40); }
                    if (k >= 0) { pk_[k].e0 += se0; pk_[k].e1 += se1; if (mx > pk_[k].mx) pk_[k].mx = mx; if (vol > pk_[k].vmax) pk_[k].vmax = vol; pk_[k].n++; }
                }
                guest_free(o); guest_free(wb);
                { static int prevM_ = -1; static long t0e_; if (!t0e_) t0e_ = ms_;
                  if (seenM_ != prevM_) { fprintf(stderr, "mad2-audio: t=%.1fs music %s %s (%d channel(s) playing)\n", (ms_ - t0e_) / 1000.0,
                        seenM_ ? "PLAYING" : "NOT PLAYING", seenM_ ? mname_ : "", nplay_); prevM_ = seenM_; } }
                if (ms_ - lastprint_ > 5000) { lastprint_ = ms_; for (int j = 0; j < npk_; j++) { if (pk_[j].n) fprintf(stderr, "mad2-peaks: %-36s wavepeak=%.3f volmax=%.3f n=%u noisiness=%.3f\n", pk_[j].nm, pk_[j].mx, pk_[j].vmax, pk_[j].n, pk_[j].e0 > 0 ? pk_[j].e1 / pk_[j].e0 : 0.f); pk_[j].mx = 0; pk_[j].vmax = 0; pk_[j].n = 0; pk_[j].e0 = pk_[j].e1 = 0; } { static long t0_; if (!t0_) t0_ = ms_; fprintf(stderr, "mad2-peaks: ---- t=%lds\n", (ms_ - t0_) / 1000); } }
            }
        }
    }
    if (target == 0x4a0199e0u && getenv("MAD2_FTD")) {
        static struct timespec last_; static int have_; struct timespec now_; clock_gettime(CLOCK_MONOTONIC, &now_);
        float dt_ = have_ ? (float)((now_.tv_sec - last_.tv_sec) + (now_.tv_nsec - last_.tv_nsec) * 1e-9) : 0.0f;
        last_ = now_; have_ = 1; if (dt_ > 0.1f) dt_ = 0.1f;
        float fix_ = (float)atof(getenv("MAD2_FTD")); if (fix_ > 0.0f) dt_ = fix_;
        memcpy(&xrc_mem[0x4a0a2760u], &dt_, 4);
        static unsigned nd_; if (nd_++ % 500 == 0) fprintf(stderr, "mad2-ftd: set dt=%g\n", dt_);
    }
    if (target == 0x10060e90u && getenv("MAD2_FMOD_BLOCKING")) {
        u32 md_ = stack_arg(c, 2); wr32(c->esp + 4 + 4 * 2, md_ & ~0x10000u);
    }
    if (target == 0x10060e90u && getenv("MAD2_MEMSETTEST")) {
        static int done_; if (!done_) { done_ = 1;
            for (u32 off = 0; off < 32; off += 4) for (u32 len = 0xe0; len <= 0x1c0; len += 4) {
                u32 buf = guest_alloc(0x400);
                memset(xrc_mem + buf, 0xaa, 0x400);
                call_guest(0x1009cc40u, buf + off, 0, len, 0, c->esp - 0x40000);
                u32 bad = 0; for (u32 q = 0; q < len; q++) if (xrc_mem[buf + off + q]) { bad = q + 1; break; }
                if (bad || xrc_mem[buf + off + len] != 0xaa) fprintf(stderr, "mad2-memset: BAD off=%u len=%#x first-nonzero=%u tail=%02x\n", off, len, bad, xrc_mem[buf + off + len]);
            }
            fprintf(stderr, "mad2-memset: test done\n"); }
    }
    if (target == 0x10060e90u && getenv("MAD2_FMODCS")) {
        u32 nm = stack_arg(c, 1), md = stack_arg(c, 2), ex = stack_arg(c, 3);
        fprintf(stderr, "mad2-cs: createSound this=%08x mode=%08x name='%.80s' exinfo=%08x", c->ecx, md, (md & 0x800u) ? "(memory)" : (const char *)(xrc_mem + nm), ex);
        if (ex > 0x10000u) for (int q = 0; q < 8; q++) fprintf(stderr, " %08x", rd32(ex + 4 * q));
        if (md & 0x800u) { fprintf(stderr, " data@%08x:", nm); for (int q = 0; q < 8; q++) fprintf(stderr, " %08x", rd32(nm + 4 * q)); }
        fprintf(stderr, "\n");
    }
    if (target == 0x4a0213f0u && getenv("MAD2_FINDSUB")) {
        static unsigned nf_; if (nf_++ < 3 || nf_ % 2000 == 0) { u32 o = c->ecx;
            fprintf(stderr, "mad2-findsub: #%u op=%08x", nf_, o);
            for (int q = 5; q < 15; q++) fprintf(stderr, " %08x", rd32(o + 4 * q)); fprintf(stderr, "\n");
            u32 r = rd32(o + 0x28); if (r > 0x10000u) { fprintf(stderr, "mad2-findsub:   ref obj=%08x vt=%08x fields:", r, rd32(r));
                for (int q = 1; q < 12; q++) fprintf(stderr, " %08x", rd32(r + 4 * q)); fprintf(stderr, "\n"); } }
    }
    {   /* MAD2_TRACE_CALL=hexaddr: log the first 12 calls (+every 4000th) with ra, ecx and 3 stack args (hex and as float). */
        static u32 tc_; static int init_; static unsigned n_;
        if (!init_) { const char *e = getenv("MAD2_TRACE_CALL"); init_ = 1; tc_ = e ? (u32)strtoul(e, NULL, 16) : 0; }
        if (tc_ && target == tc_ && (n_++ < 12 || rd32(c->esp) < 0x410000u || (n_ % 150) == 0)) {
            u32 a0 = stack_arg(c, 0), a1 = stack_arg(c, 1), a2 = stack_arg(c, 2); float f0, f1; memcpy(&f0, &a0, 4); memcpy(&f1, &a1, 4);
            fprintf(stderr, "mad2-call: #%u %08x ra=%08x ecx=%08x a0=%08x(%g) a1=%08x(%g) a2=%08x\n", n_, target, rd32(c->esp), c->ecx, a0, f0, a1, f1, a2);
            if (target == 0x20056770u && rd32(c->esp) < 0x410000u) fprintf(stderr, "mad2-call:   isOfType obj=%08x vt=%08x meta_arg=%08x [bidirMeta]=%08x [poolMeta]=%08x\n", c->ecx, c->ecx > 0x10000u ? rd32(c->ecx) : 0, a0, rd32(0x20196424u), rd32(0x201963a8u));
            if (target == 0x20076d50u && rd32(c->esp) < 0x410000u) fprintf(stderr, "mad2-call:   igGetMemoryPool(%u) -> %08x\n", a0, call_guest(target, a0, 0, 0, 0, c->esp - 0x40000));
            if (0) {
                u32 e = rd32(c->ecx + 0x5c), d = rd32(c->ecx + 0x60), m = rd32(c->ecx + 0x28); float fe, fd; memcpy(&fe, &e, 4); memcpy(&fd, &d, 4);
                fprintf(stderr, "mad2-call:   seq mode=%u elapsed=%g duration=%g vt=%08x\n", m, fe, fd, rd32(c->ecx));
            }
        }
    }

    {   /* MAD2_TRACE_UNIQ=hexlo-hexhi: log each distinct dispatch target in range once, in order. */
        static u32 lo_, hi_, seen_[4096]; static unsigned ns_; static int init_;
        if (!init_) { const char *e = getenv("MAD2_TRACE_UNIQ"); init_ = 1;
            if (e) { char *d; lo_ = (u32)strtoul(e, &d, 16); hi_ = *d == '-' ? (u32)strtoul(d + 1, NULL, 16) : 0; } }
        if (hi_ && target >= lo_ && target < hi_) {
            unsigned q; for (q = 0; q < ns_; q++) if (seen_[q] == target) break;
            if (q == ns_ && ns_ < 4096) { seen_[ns_++] = target; fprintf(stderr, "mad2-uniq: #%u %08x ra=%08x\n", ns_, target, c->eip); }
        }
    }

    /* MAD2_FMOD_TRACE: probe the audio bring-up (see the fmod work report). */
    { static int tr = -1; if (tr < 0) tr = getenv("MAD2_FMOD_TRACE") ? 1 : 0;
      if (tr) {
        { static u32 prev_, pt_[8], pr_[8], pn_; u32 cur_ = rd32(0x804206acu);
          if (cur_ != prev_) { fprintf(stderr, "mad2-fmod: SLOT28 %08x->%08x at dispatch target=%08x ra=%08x; recent:", prev_, cur_, target, rd32(c->esp));
            for (int q=0;q<8;q++){ unsigned i=(pn_+q)&7; fprintf(stderr," %08x/%08x%s%s", pt_[i], pr_[i], (pt_[i]>=STUB_BASE&&pt_[i]<STUB_BASE+STUB_STRIDE*nstubs)?":":"", (pt_[i]>=STUB_BASE&&pt_[i]<STUB_BASE+STUB_STRIDE*nstubs)?stubs[(pt_[i]-STUB_BASE)/STUB_STRIDE].name:"");} fprintf(stderr,"\n"); prev_ = cur_; }
          pt_[pn_&7]=target; pr_[pn_&7]=rd32(c->esp); pn_++;
          if (getenv("MAD2_WP") && !g_wp_armed && g_wp_hits < 40) {
              if (!g_wp_lo) { g_wp_lo = (u32)strtoul(getenv("MAD2_WP"), 0, 16); g_wp_hi = g_wp_lo + 4; }
              if (rd32(g_wp_lo)) { g_wp_armed = 1; mprotect((void *)(uintptr_t)(g_wp_lo & ~0xfffu), 0x1000, PROT_READ); } } }
        { u32 ra2_ = rd32(c->esp);
          if (ra2_ >= 0x403400u && ra2_ < 0x403600u)
            fprintf(stderr, "mad2-loop: target=%08x ra=%08x esp=%08x\n", target, ra2_, c->esp); }
        if (target == 0x100863a0u || target == 0x100621a0u) {
            static unsigned nu; if (nu++ < 6)
            fprintf(stderr, "mad2-upd: target=%08x esp=%08x [esp]=%08x [esp+4]=%08x [esp+8]=%08x\n", target, c->esp, rd32(c->esp), rd32(c->esp+4), rd32(c->esp+8)); }
        if (target == 0x1008f3d0u) {
            fprintf(stderr, "mad2-fmod: DSOUND-INIT args:");
            for (int q = 0; q < 13; q++) fprintf(stderr, " %08x", stack_arg(c, q));
            fprintf(stderr, " [4dc]=%08x [4d8]=%08x\n", rd32(stack_arg(c,0) ? stack_arg(c,0)-0x18+0x4dc : 0), rd32(stack_arg(c,0) ? stack_arg(c,0)-0x18+0x4d8 : 0));
        }
        if (target == 0x100012a0u) {  /* FMOD_Memory_Initialize */
            u32 mgr = rd32(0x100db458u);
            u32 head = mgr ? rd32(mgr) : 0;
            fprintf(stderr, "mad2-fmod: Memory_Initialize args %08x %08x %08x %08x %08x %08x ra=%08x"
                            " mgr=%08x head=%08x next=%08x prev=%08x\n",
                    stack_arg(c, 0), stack_arg(c, 1), stack_arg(c, 2), stack_arg(c, 3),
                    stack_arg(c, 4), stack_arg(c, 5), rd32(c->esp),
                    mgr, head, head ? rd32(head) : 0, head ? rd32(head + 4) : 0);
        }
        if (target == 0x10047f30u)    /* the allocator-dispatch method */
            fprintf(stderr, "mad2-fmod: alloc-method ecx=%08x field138=%08x ra=%08x\n",
                    c->ecx, c->ecx ? rd32(c->ecx + 0x138) : 0u, rd32(c->esp));
        if (target == 0x20035910u || target == 0x200357c0u || target == 0x200209e0u) {
            fprintf(stderr, "mad2-fmod: meta-chain %08x ra=%08x kstatic=%08x kboot=%08x\n",
                    target, rd32(c->esp), rd32(0x201967c4u), rd32(0x20195f74u));
        }
        if (target == 0x20063ed0u || target == 0x2000b980u) { /* userRegister (+ its thunk) */
            fprintf(stderr, "mad2-fmod: userRegister CALLED via=%08x reglist=%08x kstatic=%08x\n",
                    target, rd32(0x2019df78u), rd32(0x201967c4u));
        }
        if (target == 0x2005f060u)    /* the meta type-registration API */
            fprintf(stderr, "mad2-fmod: meta-register cb=%08x ra=%08x\n",
                    stack_arg(c, 3), rd32(c->esp));
        if (target == 0x20075910u)    /* igMemoryContext::allocate-ish */
            fprintf(stderr, "mad2-fmod: igalloc ecx=%08x [ecx+18]=%08x size=%08x ra=%08x"
                            " adaptor=%08x kstatic=%08x kboot=%08x singleton=%08x\n",
                    c->ecx, c->ecx ? rd32(c->ecx + 0x18) : 0u,
                    stack_arg(c, 0), rd32(c->esp),
                    rd32(0x201949c4u), rd32(0x201967c4u), rd32(0x20195f74u),
                    rd32(0x3201f234u));
      } }
    return 0;
}
