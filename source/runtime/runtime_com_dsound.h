/* IDirectSound8 buffer creation/caps and fake IDirectSoundBuffer8 play-cursor/unlock handling.
 * Included by runtime_dispatch.h; part of xrc_dispatch_slow. */
static int mad2_com_dsound(XCtx *c, u32 target, int m, u32 self, int ls) {
    {
        /* IDirectSound8::CreateSoundBuffer(self, desc, **ppbuf, unk):
         * hand out a fake IDirectSoundBuffer8. Slot 3. */
        u32 vtself = self ? rd32(self) : 0;
        int is_ds = 0;
        for (unsigned k = 0; k < 12; k++)
            if (vtself && rd32(vtself + 4 * k) == target) is_ds = 1;
        if (is_ds && ls == 3) {
            u32 desc = stack_arg(c, 1), ppbuf = stack_arg(c, 2);
            if (ppbuf) {
                u32 vtb = com_vtbl_new(24, argc_dsb8);
                u32 buf = guest_alloc(0x40);
                u32 dflags = desc ? rd32(desc + 4) : 0, bytes = desc ? rd32(desc + 8) : 0;
                u32 wfx = desc ? rd32(desc + 0x10) : 0;
                wr32(buf, vtb);
                wr32(buf + 4, 1);
                wr32(buf + 8, bytes);                 /* size */
                wr32(buf + 0x1c, 0x38425344u);        /* 'DSB8' */
                wr32(buf + 0x20, dflags);
                wr32(buf + 0x24, wfx ? rd32(wfx + 8) : 176400u);   /* byte rate */
                wr32(buf + 0x30, wfx ? (rd32(wfx) >> 16) & 0xffffu : 2u);        /* channels */
                u32 brate = wfx ? rd32(wfx + 4) : 44100u;
                if (!(dflags & 1u) && g_fmod_mixrate >= 8000u && g_fmod_mixrate <= 192000u && brate != g_fmod_mixrate) {
                    /* FMOD mixes at the software rate it was given but sizes the DS buffer for 44.1k;
                     * pace and play the ring at the rate the data was really mixed at. */
                    fprintf(stderr, "mad2-runtime: DSB rate %u -> FMOD mix rate %u\n", brate, g_fmod_mixrate);
                    brate = g_fmod_mixrate;
                    wr32(buf + 0x24, brate * (wfx ? ((rd32(wfx) >> 16) & 0xffffu) : 2u) * ((wfx ? ((rd32(wfx + 12) >> 16) & 0xffffu) : 16u) / 8u));
                }
                wr32(buf + 0x34, brate);                                          /* sample rate */
                wr32(buf + 0x38, wfx ? (rd32(wfx + 12) >> 16) & 0xffffu : 16u);  /* bits */
                if (bytes && bytes <= 0x1000000u && !(dflags & 1u))
                    wr32(buf + 0x18, guest_alloc(bytes));
                wr32(ppbuf, buf);
                fprintf(stderr, "mad2-runtime: DS8 CreateSoundBuffer -> %08x flags=%08x bytes=%u rate=%u\n",
                        buf, dflags, bytes, rd32(buf + 0x24));
            }
            c->eax = 0;
        }
    }
    {   /* IDirectSound8::GetCaps (slot 4) / GetSpeakerConfig (slot 8): report a plain
         * stereo 16-bit device. Left unanswered, FMOD's getDriverCaps never wrote its
         * control-panel speaker mode and the caller consumed an uninitialised stack slot. */
        u32 vtself2 = (self > 0x10000u && self < 0xf0000000u) ? rd32(self) : 0;
        int is_ds2 = vtself2 && mad2_is_ds8_vt(vtself2);
        if (is_ds2 && ls == 4) {
            u32 caps = stack_arg(c, 1);
            if (caps && rd32(caps) >= 96) {
                u32 sz = rd32(caps); memset(xrc_mem + caps, 0, sz); wr32(caps, sz);
                wr32(caps + 4, 0x00000a1au);     /* PRIMARYSTEREO|PRIMARY16BIT|CONTINUOUSRATE|SECONDARYSTEREO|SECONDARY16BIT */
                wr32(caps + 8, 100); wr32(caps + 12, 200000);   /* min/max secondary sample rate */
                wr32(caps + 16, 32); wr32(caps + 20, 32); wr32(caps + 24, 32);     /* max buffers */
                wr32(caps + 0x1c, 32); wr32(caps + 0x2c, 32);
                wr32(caps + 0x30, 0x7fffffffu); wr32(caps + 0x34, 0x7fffffffu);
                wr32(caps + 0x38, 0x7fffffffu); wr32(caps + 0x3c, 0x7fffffffu);
            }
            c->eax = 0; c->eip = rd32(c->esp); c->esp += 4 + 4u * com_argc[m]; return 1;
        }
        if (is_ds2 && ls == 8) {
            u32 pcfg = stack_arg(c, 1);
            if (pcfg) wr32(pcfg, 4u);            /* DSSPEAKER_STEREO */
            c->eax = 0; c->eip = rd32(c->esp); c->esp += 4 + 4u * com_argc[m]; return 1;
        }
    }
    if (self > 0x10000 && rd32(self + 0x1c) == 0x38425344u && ls >= 0) {
        /* fake IDirectSoundBuffer8: real-time play cursor over a backing buffer.
         * obj: +8 size +c playing +10 start(ns) +14 start pos +18 backing
         *      +24 byterate +28 looping */
        u32 size = rd32(self + 8), rate = rd32(self + 0x24) ? rd32(self + 0x24) : 176400u;
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
        u64 now = (u64)ts.tv_sec * 1000000000ull + ts.tv_nsec;
        u32 hr = 0;
        u32 pos = rd32(self + 0x14);
        if (rd32(self + 0xc) && size) {
            u64 adv = ((now - ((u64)rd32(self + 0x10) | ((u64)rd32(self + 0x2c) << 32))) * rate) / 1000000000ull;
            pos = (u32)((rd32(self + 0x14) + adv) % size);
        }
        if (getenv("MAD2_DSB_LOG")) { static unsigned cnt_[24]; if (ls < 24 && (cnt_[ls]++ < 3 || cnt_[ls] % 2000 == 0))
            fprintf(stderr, "mad2-dsb: buf=%08x slot=%d n=%u size=%u playing=%u pos=%u\n", self, ls, cnt_[ls], size, rd32(self + 0xc), pos); }
        if (ls == 19) {   /* repair: FMOD's mixer leaves frame 0 of every 1024-frame output block as exact zero (root cause not found;
                           * see FMOD-STATUS.md). On loud material that is a click 47x/s = constant hiss. Replace such a frame
                           * with the average of its neighbours. MAD2_DSB_NOFIX=1 disables. */
            static int fix_ = -1; static unsigned long nfix_;
            if (fix_ < 0) fix_ = getenv("MAD2_DSB_NOFIX") == NULL;
            u32 back_ = rd32(self + 0x18);
            for (int sg = 0; fix_ && sg < 2; sg++) {
                u32 p = stack_arg(c, 1 + 2 * sg), nb = stack_arg(c, 2 + 2 * sg);
                if (!p || !back_ || nb < 8 || p < back_ || p + nb > back_ + size) continue;
                int16_t *f0 = (int16_t *)(xrc_mem + p);
                if (f0[0] != 0 || f0[1] != 0) continue;
                const int16_t *pv = (p == back_) ? (const int16_t *)(xrc_mem + back_ + size - 4) : (const int16_t *)(xrc_mem + p - 4);
                const int16_t *nx = f0 + 2;
                if ((pv[0] == 0 && pv[1] == 0) || (nx[0] == 0 && nx[1] == 0)) continue;   /* real silence/edge: leave */
                f0[0] = (int16_t)(((int)pv[0] + (int)nx[0]) / 2); f0[1] = (int16_t)(((int)pv[1] + (int)nx[1]) / 2);
                if (!(nfix_++ % 20000)) fprintf(stderr, "mad2-runtime: repaired %lu zeroed block-start frames\n", nfix_);
            }
        }
        switch (ls) {
        case 0: { u32 ppv = stack_arg(c, 2); if (ppv) wr32(ppv, 0); hr = 0x80004002u; break; }   /* E_NOINTERFACE: no 3D listener/FX */
        case 1: wr32(self + 4, rd32(self + 4) + 1); hr = rd32(self + 4); break;
        case 2: hr = rd32(self + 4) ? (wr32(self + 4, rd32(self + 4) - 1), rd32(self + 4)) : 0; break;
        case 3: { u32 pc = stack_arg(c, 1); if (pc) { memset(xrc_mem + pc, 0, 16);
                    wr32(pc, 16); wr32(pc + 4, rd32(self + 0x20)); wr32(pc + 8, size); } break; }
        case 4: { u32 pp = stack_arg(c, 1), pw = stack_arg(c, 2);
                  u32 lead = size ? (rate / 20) % size : 0;   /* write cursor 50 ms ahead */
                  if (pp) wr32(pp, pos);
                  if (pw) wr32(pw, size ? (pos + lead) % size : 0); break; }
        case 5: { u32 w = stack_arg(c, 3); if (w) wr32(w, 0);
                  fprintf(stderr, "mad2-runtime: DSB GetFormat self=%08x p=%08x cb=%u (unfilled)\n", self, stack_arg(c, 1), stack_arg(c, 2)); break; }
        case 9: { u32 st = stack_arg(c, 1); if (st) wr32(st, rd32(self + 0xc) ? (1u | (rd32(self + 0x28) ? 4u : 0u)) : 0u); break; }
        case 11: { /* Lock(off, bytes, **p1, *b1, **p2, *b2, flags) */
            u32 off = stack_arg(c, 1), nb = stack_arg(c, 2);
            u32 pp1 = stack_arg(c, 3), pb1 = stack_arg(c, 4), pp2 = stack_arg(c, 5), pb2 = stack_arg(c, 6);
            u32 fl = stack_arg(c, 7), back = rd32(self + 0x18);
            g_sink_locks++; if (off < size) { g_sink_lockend = (off + nb) % size; g_sink_lockns = mad2_sink_now_ns(); }
            { static int rl_ = -1; static unsigned rc_; if (rl_ < 0) rl_ = getenv("MAD2_DSB_ZEROS") != NULL;
              if (rl_ && rc_++ < 3) fprintf(stderr, "mad2-zero: Lock wrapper caller = %08x\n", rd32(c->esp + 0x28)); }
            { static int ll_ = -1; static unsigned lc_; if (ll_ < 0) ll_ = getenv("MAD2_DSB_LOCKLOG") != NULL;
              if (ll_ && lc_++ < 400 && lc_ > 150) fprintf(stderr, "mad2-lock: #%u off=%u (frame %u) bytes=%u (%u frames) flags=%x pos=%u(frame %u)\n", lc_, off, off / 4, nb, nb / 4, fl, pos, pos / 4); }
            if (!back || !size) { hr = 0x88780032u; break; }          /* DSERR_INVALIDCALL-ish */
            if (fl & 2u) { off = 0; nb = size; }
            if (off >= size || nb > size) { hr = 0x80070057u; break; }
            if (off + nb <= size) {
                if (pp1) wr32(pp1, back + off); if (pb1) wr32(pb1, nb);
                if (pp2) wr32(pp2, 0); if (pb2) wr32(pb2, 0);
            } else {
                u32 first = size - off;
                if (pp1) wr32(pp1, back + off); if (pb1) wr32(pb1, first);
                if (pp2) wr32(pp2, back); if (pb2) wr32(pb2, nb - first);
            }
            break; }
        case 12: { /* Play(res, prio, flags) */
            u32 fl = stack_arg(c, 3);
            wr32(self + 0x14, pos);
            wr32(self + 0x10, (u32)now); wr32(self + 0x2c, (u32)(now >> 32));
            wr32(self + 0xc, 1); wr32(self + 0x28, (fl & 1u) ? 1u : 0u);
            mad2_sink_play(self, (fl & 1u) != 0);
            break; }
        case 13: wr32(self + 0x14, size ? stack_arg(c, 1) % size : 0);
                 wr32(self + 0x10, (u32)now); wr32(self + 0x2c, (u32)(now >> 32)); break;
        case 14: { u32 w = stack_arg(c, 1);
                  if (w) fprintf(stderr, "mad2-runtime: DSB SetFormat self=%08x tag=%u ch=%u rate=%u bytes/s=%u bits=%u\n", self, rd32(w) & 0xffff, rd32(w) >> 16, rd32(w + 4), rd32(w + 8), rd32(w + 12) >> 16);
                  if (w) wr32(self + 0x24, rd32(w + 8) ? rd32(w + 8) : 176400u); break; }
        case 18: wr32(self + 0x14, pos); wr32(self + 0xc, 0); break;
        case 19: {   /* Unlock(p1,b1,p2,b2) -- MAD2_DSB_ZEROS=1: histogram of where all-zero frames sit inside each unlocked block */
            static int zon_ = -1; if (zon_ < 0) zon_ = getenv("MAD2_DSB_ZEROS") != NULL;
            if (zon_) { static unsigned ucall_; if (ucall_++ < 3) fprintf(stderr, "mad2-zero: Unlock#%u wrapper caller=%08x p1=%08x b1=%u p2=%08x b2=%u backing=%08x\n", ucall_, rd32(c->esp + 0x28), stack_arg(c, 1), stack_arg(c, 2), stack_arg(c, 3), stack_arg(c, 4), rd32(self + 0x18)); }
            if (zon_) { static unsigned nblk_, z0_, zl_, zmid_, zz1_, zlast1_; static unsigned long zpos_[1024 / 64 + 1];
                for (int seg = 0; seg < 2; seg++) {
                    u32 p = stack_arg(c, 1 + 2 * seg), nb = stack_arg(c, 2 + 2 * seg);
                    if (!p || nb != 4096) continue;
                    const int16_t *fr = (const int16_t *)(xrc_mem + p); nblk_++;
                    int loud = 0; for (int i = 0; i < 1024; i++) if (abs(fr[2*i]) > 1500) { loud = 1; break; }
                    if (!loud) { nblk_--; continue; }
                    for (u32 i = 0; i < 1024; i++) if (fr[2*i] == 0 && fr[2*i+1] == 0) { zpos_[i / 64]++; if (i == 0) z0_++; else if (i == 1023) zl_++; else zmid_++; }
                    if (nblk_ % 200 == 0) { fprintf(stderr, "mad2-zero: loud blocks=%u  zero-frame at first=%u last=%u middle=%u ; per-64-frame bins:", nblk_, z0_, zl_, zmid_);
                        for (int b = 0; b < 16; b++) fprintf(stderr, " %lu", zpos_[b]); fprintf(stderr, "\n"); }
                } }
            break; }
        default: break;
        }
        c->eax = hr;
        c->eip = rd32(c->esp);
        c->esp += 4 + 4u * com_argc[m];
        return 1;
    }
    return 0;
}
