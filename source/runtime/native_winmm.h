/* native_winmm.h - WINMM waveOut/waveIn/timer + MSACM service for the
 * translated fmod.dll (FMOD Ex 4.x). FMOD's Windows output driver talks
 * waveOut: it opens the device, streams a small ring of WAVEHDR buffers and
 * paces its software mixer off waveOutGetPosition + a timeSetEvent timer.
 *
 * This is a NULL OUTPUT DEVICE WITH REAL TIMING: buffers are consumed at the
 * format's byte rate against a monotonic clock, WAVEHDRs are marked
 * WHDR_DONE exactly when their audio would have finished playing, and the
 * open-time callback (function/event) is delivered then. FMOD therefore
 * drives its mixer, channel lifetimes and end-of-sound cues in real time -
 * the cutscene audio cues depend on exactly this - while the samples go
 * nowhere. No audio hardware is required; a real ALSA sink can replace the
 * discard later without touching FMOD.
 */
#ifndef MAD2_NATIVE_WINMM_H
#define MAD2_NATIVE_WINMM_H

/* ---- winmm constants (winuser/mmsystem.h) ---- */
#define MMSYSERR_NOERROR     0
#define MMSYSERR_ERROR       1
#define MMSYSERR_BADDEVICEID 2
#define MMSYSERR_INVALHANDLE 5
#define MMSYSERR_NODRIVER    6
#define MMSYSERR_NOMEM       7
#define MMSYSERR_NOTSUPPORTED 8
#define MMSYSERR_INVALPARAM  11
#define WAVERR_UNPREPARED    34
#define WAVERR_STILLPLAYING  33

#define WOM_OPEN  0x3BBu
#define WOM_CLOSE 0x3BCu
#define WOM_DONE  0x3BDu

#define WHDR_DONE      0x00000001u
#define WHDR_PREPARED  0x00000002u
#define WHDR_INQUEUE   0x00000004u

#define CALLBACK_NULL    0x00000000u
#define CALLBACK_WINDOW  0x00010000u
#define CALLBACK_THREAD  0x00020000u
#define CALLBACK_FUNCTION 0x00030000u
#define CALLBACK_EVENT   0x00050000u

#define TIME_ONESHOT  0
#define TIME_PERIODIC 1
#define TIME_CALLBACK_FUNCTION 0x0000u
#define TIME_CALLBACK_EVENT_SET  0x0010u
#define TIME_CALLBACK_EVENT_PULSE 0x0020u

#define TIME_MS    1
#define TIME_SAMPLES 2
#define TIME_BYTES 4
#define TIME_TICKS 32

#define WAVE_FORMAT_PCM 1
#define WAVE_MAPPER ((u32)0xffffffffu)

/* WAVEOUTCAPSA: wMid, wPid, vDriverVersion, szPname[32], dwFormats,
 * wChannels, wReserved1, dwSupport = 52 bytes */
#define WAVEOUTCAPSA_SIZE 52

/* ---- device state ---- */
#define MAD2_WAVE_MAXQ 64

typedef struct {
    int in_use;
    u32 format_tag, channels, rate, avg_bytes_sec, block_align, bits;
    u32 cb_kind, cb_target, cb_instance;
    /* byte-clocked virtual play cursor */
    u64 written_bytes;     /* total bytes accepted by waveOutWrite          */
    u64 played_base;       /* played_bytes anchor (reset restarts at 0)    */
    u64 wall_base_ms;      /* monotonic ms of the anchor                   */
    int open;
    u32 guest_hwo;         /* the handle value we handed out               */
    struct {
        int used;
        u32 hdr;           /* guest address of WAVEHDR                     */
        u64 end_bytes;     /* cumulative stream bytes when it finishes     */
        u32 length;
    } q[MAD2_WAVE_MAXQ];
} Mad2WaveDev;

static Mad2WaveDev g_wave[2];       /* one playback device is plenty       */
static pthread_mutex_t g_wave_mu = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_wave_hwo_next = 0xFAB00001u;

static u64 mad2_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000u + (u64)ts.tv_nsec / 1000000u;
}

/* 5-argument guest callback (waveOutProc / TIMECALLBACK both take five
 * DWORDs; call_guest marshals four). */
static u32 call_guest5(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 scratch_esp) {
    if (com_method_of(fn) >= 0 || fn >= STUB_BASE) return 0;
    XFn f = translation_of(fn);
    if (!f) return 0;
    XCtx t;
    memset(&t, 0, sizeof t);
    t.esp = scratch_esp;
    t.fcw = 0x37f;
    t.mxcsr = 0x1f80;
    wr32(t.esp + 0x00, 0xfffffff0u);
    wr32(t.esp + 0x04, a0);
    wr32(t.esp + 0x08, a1);
    wr32(t.esp + 0x0c, a2);
    wr32(t.esp + 0x10, a3);
    wr32(t.esp + 0x14, a4);
    int fi = guest_frame_push();
    struct mad2_guest_frame *fr = &g_guest_frames[fi];
    mad2_gil_acquire();
    if (setjmp(fr->jb) == 0) {
        f(&t);
        mad2_gil_release();
        guest_frame_pop();
        return t.eax;
    }
    mad2_gil_release();
    guest_frame_pop();
    return fr->return_eax;
}

typedef struct {
    u32 hdr, cb_kind, cb_target, cb_instance, guest_hwo;
} Mad2WaveDone;

/* Consume every buffer whose audio would have finished. Caller holds no
 * lock; callbacks run outside the device lock (guest code may re-enter). */
static void mad2_wave_pump(Mad2WaveDev *d, Mad2WaveDone *done, int *ndone, int maxdone) {
    u64 now = mad2_now_ms();
    u64 played = d->played_base + ((now - d->wall_base_ms) * d->avg_bytes_sec) / 1000u;
    u64 cap = d->written_bytes;
    if (played > cap) played = cap;
    for (int i = 0; i < MAD2_WAVE_MAXQ; i++) {
        if (!d->q[i].used) continue;
        if (d->q[i].end_bytes > played) continue;
        u32 hdr = d->q[i].hdr;
        d->q[i].used = 0;
        u32 flags = rd32(hdr + 16);
        wr32(hdr + 16, (flags & ~WHDR_INQUEUE) | WHDR_DONE);
        if (*ndone < maxdone) {
            Mad2WaveDone *w = &done[(*ndone)++];
            w->hdr = hdr;
            w->cb_kind = d->cb_kind;
            w->cb_target = d->cb_target;
            w->cb_instance = d->cb_instance;
            w->guest_hwo = d->guest_hwo;
        }
    }
}

/* Per-host-thread scratch stack for waveOut callbacks; returns its TOP (guest stacks grow down). Was a fresh
 * guest_alloc(0x4000) per callback, passed as the base: it leaked 16 KB per buffer and pushed into the heap block
 * below it. */
static _Thread_local int g_wave_cb_depth;
static u32 mad2_wave_scratch(void) {
    static _Thread_local u32 top;
    if (g_wave_cb_depth > 0) return guest_alloc(0x4000) + 0x4000u - 0x40u;   /* nested callback: own stack */
    if (!top) top = guest_alloc(0x4000) + 0x4000u - 0x40u;
    return top;
}

static void mad2_wave_deliver(const Mad2WaveDone *w) {
    switch (w->cb_kind & 0x00070000u) {
    case CALLBACK_FUNCTION:
    {   u32 sp = mad2_wave_scratch();
        g_wave_cb_depth++;
        call_guest5(w->cb_target, w->guest_hwo, WOM_DONE, w->cb_instance, w->hdr, 0, sp);
        g_wave_cb_depth--;
    }
        break;
    case CALLBACK_EVENT:
        mad2_event_set(w->cb_target, 1);
        break;
    default:
        break;   /* CALLBACK_NULL / WINDOW / THREAD: mark-and-advance only */
    }
}

static Mad2WaveDev *mad2_wave_by_hwo(u32 hwo) {
    for (int i = 0; i < 2; i++)
        if (g_wave[i].in_use && g_wave[i].guest_hwo == hwo) return &g_wave[i];
    return NULL;
}

static u32 mad2_wave_units(const Mad2WaveDev *d, u64 played_bytes, u32 wtype) {
    switch (wtype) {
    case TIME_BYTES:   return (u32)played_bytes;
    case TIME_SAMPLES: return d->block_align ? (u32)(played_bytes / d->block_align) : 0;
    case TIME_TICKS:   return (u32)(played_bytes / (d->avg_bytes_sec ? d->avg_bytes_sec / 1000u : 1u));
    case TIME_MS:
    default:           return d->avg_bytes_sec ? (u32)((played_bytes * 1000u) / d->avg_bytes_sec) : 0;
    }
}

/* ---- MM timer service (timeSetEvent) --------------------------------- *
 * One host thread per timer; the callback is guest code (FMOD's mixer
 * heartbeat) and is invoked through call_guest5 on a private scratch
 * stack. TIME_CALLBACK_EVENT_SET/_PULSE set a Win32 event handle. */
typedef struct {
    int active, oneshot, periodic;
    u32 delay_ms;
    u32 cb_kind, fn, user, event;
    pthread_t th;
    u32 scratch;
} Mad2Timer;

#define MAD2_TIMERS_MAX 16
static Mad2Timer g_timers[MAD2_TIMERS_MAX];
static pthread_mutex_t g_timer_mu = PTHREAD_MUTEX_INITIALIZER;

static void *mad2_timer_thread(void *p) {
    Mad2Timer *t = (Mad2Timer *)p;
    for (;;) {
        struct timespec ts = { (time_t)(t->delay_ms / 1000u),
                               (long)(t->delay_ms % 1000u) * 1000000L };
        nanosleep(&ts, NULL);
        if (!t->active) break;
        if (t->cb_kind == TIME_CALLBACK_EVENT_SET) {
            mad2_event_set(t->event, 1);
        } else if (t->cb_kind == TIME_CALLBACK_EVENT_PULSE) {
            mad2_event_set(t->event, 1);
            mad2_event_set(t->event, 0);
        } else {
            call_guest5(t->fn, (u32)(t - g_timers) + 1u, 0, t->user, 0, 0, t->scratch);
        }
        if (!t->periodic) break;
    }
    return NULL;
}

/* ---- import dispatch -------------------------------------------------- */

static void mad2_winmm_log(const char *fmt, ...) {
    static unsigned nlog;
    if (__atomic_fetch_add(&nlog, 1, __ATOMIC_RELAXED) >= 200) return;
    va_list ap;
    va_start(ap, fmt);
    fputs("mad2-winmm: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

static int mad2_winmm_import(XCtx *c, Import *s) {
    const char *n = s->name;

    /* ============ WINMM: waveOut ============ */
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutGetNumDevs")) {
        c->eax = 1;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutGetDevCapsA")) {
        u32 pwoc = stack_arg(c, 1);
        if (pwoc) {
            for (int i = 0; i < WAVEOUTCAPSA_SIZE; i += 4) wr32(pwoc + i, 0);
            wr32(pwoc + 0, 0x00010001u);      /* wMid=1 wPid=1             */
            wr32(pwoc + 4, 0x00010000u);      /* vDriverVersion            */
            /* szPname[32] "Mad2 Null WaveOut" */
            static const char pname[] = "Mad2 Null WaveOut";
            for (unsigned i = 0; i < sizeof pname; i++)
                ((u8 *)xrc_mem)[pwoc + 8 + i] = (u8)pname[i];
            wr32(pwoc + 40, 0xFFFu);          /* dwFormats: all PCM rates  */
            wr32(pwoc + 44, 0x00020002u);     /* wChannels=2 wReserved=2   */
            wr32(pwoc + 48, 0x0000000Fu);     /* dwSupport: pitch|volume|... */
        }
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutOpen")) {
        u32 pout = stack_arg(c, 0), pwfx = stack_arg(c, 2);
        u32 cb = stack_arg(c, 3), inst = stack_arg(c, 4), fdw = stack_arg(c, 5);
        if (!pwfx) { c->eax = MMSYSERR_INVALPARAM; pop_args(c, 24); return 1; }
        Mad2WaveDev *d = &g_wave[0];   /* single device */
        pthread_mutex_lock(&g_wave_mu);
        memset(d, 0, sizeof *d);
        d->format_tag = rd32(pwfx) & 0xffffu;
        d->channels = (rd32(pwfx) >> 16) & 0xffffu;
        d->rate = rd32(pwfx + 4);
        d->avg_bytes_sec = rd32(pwfx + 8);
        if (!d->avg_bytes_sec) d->avg_bytes_sec = d->rate * 2u * d->channels ? : 44100u;
        d->block_align = rd32(pwfx + 12) & 0xffffu;
        if (!d->block_align) d->block_align = 2u * (d->channels ? d->channels : 1u);
        d->bits = (rd32(pwfx + 12) >> 16) & 0xffffu;
        d->cb_kind = fdw & 0x00070000u;
        d->cb_target = cb;
        d->cb_instance = inst;
        d->in_use = 1;
        d->open = 1;
        d->guest_hwo = g_wave_hwo_next++;
        d->wall_base_ms = mad2_now_ms();
        u32 hwo = d->guest_hwo;
        u32 lg_tag = d->format_tag, lg_ch = d->channels,
            lg_rate = d->rate, lg_avg = d->avg_bytes_sec;
        pthread_mutex_unlock(&g_wave_mu);
        if (pout) wr32(pout, hwo);
        mad2_winmm_log("waveOutOpen hwo=%08x tag=%u ch=%u rate=%u avg=%u cb=%08x kind=%x",
                       hwo, lg_tag, lg_ch, lg_rate, lg_avg, cb, fdw & 0x00070000u);
        if (d->cb_kind == CALLBACK_FUNCTION)
        {   u32 sp = mad2_wave_scratch();
            g_wave_cb_depth++;
            call_guest5(cb, hwo, WOM_OPEN, inst, 0, 0, sp);
            g_wave_cb_depth--;
        }
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutPrepareHeader")) {
        u32 hdr = stack_arg(c, 1);
        if (hdr) wr32(hdr + 16, rd32(hdr + 16) | WHDR_PREPARED);
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutUnprepareHeader")) {
        u32 hdr = stack_arg(c, 1);
        if (hdr) {
            u32 f = rd32(hdr + 16);
            if (f & WHDR_INQUEUE) { c->eax = WAVERR_STILLPLAYING; pop_args(c, 12); return 1; }
            wr32(hdr + 16, f & ~WHDR_PREPARED);
        }
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutWrite")) {
        u32 hwo = stack_arg(c, 0), hdr = stack_arg(c, 1);
        Mad2WaveDone done[16];
        int ndone = 0;
        pthread_mutex_lock(&g_wave_mu);
        Mad2WaveDev *d = mad2_wave_by_hwo(hwo);
        if (!d || !hdr) {
            pthread_mutex_unlock(&g_wave_mu);
            c->eax = MMSYSERR_INVALHANDLE;
            pop_args(c, 12);
            return 1;
        }
        u32 len = rd32(hdr + 4);
        d->written_bytes += len;
        int slot = -1;
        for (int i = 0; i < MAD2_WAVE_MAXQ; i++) if (!d->q[i].used) { slot = i; break; }
        if (slot >= 0) {
            d->q[slot].used = 1;
            d->q[slot].hdr = hdr;
            d->q[slot].end_bytes = d->written_bytes;
            d->q[slot].length = len;
        }
        wr32(hdr + 16, (rd32(hdr + 16) & ~WHDR_DONE) | WHDR_INQUEUE | WHDR_PREPARED);
        mad2_wave_pump(d, done, &ndone, 16);
        pthread_mutex_unlock(&g_wave_mu);
        for (int i = 0; i < ndone; i++) mad2_wave_deliver(&done[i]);
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutGetPosition")) {
        u32 hwo = stack_arg(c, 0), pmmt = stack_arg(c, 1), cbmmt = stack_arg(c, 2);
        Mad2WaveDone done[16];
        int ndone = 0;
        pthread_mutex_lock(&g_wave_mu);
        Mad2WaveDev *d = mad2_wave_by_hwo(hwo);
        u64 played = 0;
        if (d) {
            u64 now = mad2_now_ms();
            played = d->played_base + ((now - d->wall_base_ms) * d->avg_bytes_sec) / 1000u;
            if (played > d->written_bytes) played = d->written_bytes;
            mad2_wave_pump(d, done, &ndone, 16);
        }
        u32 avg = d ? d->avg_bytes_sec : 44100u;
        pthread_mutex_unlock(&g_wave_mu);
        for (int i = 0; i < ndone; i++) mad2_wave_deliver(&done[i]);
        if (!d) { c->eax = MMSYSERR_INVALHANDLE; pop_args(c, 12); return 1; }
        if (pmmt && cbmmt >= 8) {
            u32 wtype = rd32(pmmt);
            wr32(pmmt + 4, mad2_wave_units(d, played, wtype));
            wr32(pmmt, wtype);   /* echo the type answered */
        }
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutReset")) {
        u32 hwo = stack_arg(c, 0);
        Mad2WaveDone done[MAD2_WAVE_MAXQ];
        int ndone = 0;
        pthread_mutex_lock(&g_wave_mu);
        Mad2WaveDev *d = mad2_wave_by_hwo(hwo);
        if (d) {
            u64 now = mad2_now_ms();
            u64 played = d->played_base + ((now - d->wall_base_ms) * d->avg_bytes_sec) / 1000u;
            if (played > d->written_bytes) played = d->written_bytes;
            /* the device position restarts at zero */
            d->played_base = 0;
            d->written_bytes = 0;
            d->wall_base_ms = now;
            /* every queued buffer is returned marked done */
            for (int i = 0; i < MAD2_WAVE_MAXQ; i++) {
                if (!d->q[i].used) continue;
                u32 hdr = d->q[i].hdr;
                d->q[i].used = 0;
                wr32(hdr + 16, (rd32(hdr + 16) & ~WHDR_INQUEUE) | WHDR_DONE);
                if (ndone < MAD2_WAVE_MAXQ) {
                    Mad2WaveDone *w = &done[ndone++];
                    w->hdr = hdr;
                    w->cb_kind = d->cb_kind;
                    w->cb_target = d->cb_target;
                    w->cb_instance = d->cb_instance;
                    w->guest_hwo = d->guest_hwo;
                }
            }
        }
        pthread_mutex_unlock(&g_wave_mu);
        for (int i = 0; i < ndone; i++) mad2_wave_deliver(&done[i]);
        c->eax = d ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveOutClose")) {
        u32 hwo = stack_arg(c, 0);
        pthread_mutex_lock(&g_wave_mu);
        Mad2WaveDev *d = mad2_wave_by_hwo(hwo);
        int busy = 0;
        if (d) {
            for (int i = 0; i < MAD2_WAVE_MAXQ; i++) if (d->q[i].used) busy = 1;
            if (!busy) {
                d->open = 0;
                d->in_use = 0;
            }
        }
        pthread_mutex_unlock(&g_wave_mu);
        c->eax = !d ? MMSYSERR_INVALHANDLE : (busy ? MMSYSERR_ERROR : MMSYSERR_NOERROR);
        pop_args(c, 4);
        return 1;
    }

    /* ============ WINMM: waveIn (recording; no device here) ============ */
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveInGetNumDevs")) {
        c->eax = 0;
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveInGetDevCapsA")) {
        c->eax = MMSYSERR_BADDEVICEID;
        pop_args(c, 12);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "waveInOpen")) {
        c->eax = MMSYSERR_BADDEVICEID;
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") &&
        (!strcasecmp(n, "waveInStart") || !strcasecmp(n, "waveInReset") ||
         !strcasecmp(n, "waveInClose"))) {
        c->eax = MMSYSERR_INVALHANDLE;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") &&
        (!strcasecmp(n, "waveInAddBuffer") || !strcasecmp(n, "waveInPrepareHeader") ||
         !strcasecmp(n, "waveInUnprepareHeader"))) {
        c->eax = MMSYSERR_INVALHANDLE;
        pop_args(c, 12);
        return 1;
    }

    /* ============ WINMM: time services ============ */
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "timeGetTime")) {
        c->eax = (u32)(mad2_now_ms() + (u64)(mad2_clock_ahead * 1e3));
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "timeSetEvent")) {
        u32 delay = stack_arg(c, 0), fn = stack_arg(c, 2),
            user = stack_arg(c, 3), fu = stack_arg(c, 4);
        int idx = -1;
        pthread_mutex_lock(&g_timer_mu);
        for (int i = 0; i < MAD2_TIMERS_MAX; i++) if (!g_timers[i].active) { idx = i; break; }
        if (idx >= 0) {
            Mad2Timer *t = &g_timers[idx];
            memset(t, 0, sizeof *t);
            t->active = 1;
            t->delay_ms = delay ? delay : 10;
            t->periodic = (fu & 1u) != 0;
            t->oneshot = !t->periodic;
            t->cb_kind = fu & 0x0030u;
            t->fn = fn;
            t->user = user;
            t->event = user;   /* EVENT_SET/_PULSE: dwUser is the event HANDLE */
            t->scratch = guest_alloc(0x8000) + 0x8000u - 0x40u;   /* stack TOP: guest stacks grow down (the base trampled the previous heap block) */
            if (pthread_create(&t->th, NULL, mad2_timer_thread, t) != 0) {
                t->active = 0;
                idx = -1;
            }
        }
        pthread_mutex_unlock(&g_timer_mu);
        mad2_winmm_log("timeSetEvent delay=%u periodic=%u fn=%08x -> id=%d",
                       delay, (fu & 1u) != 0, fn, idx + 1);
        c->eax = idx >= 0 ? (u32)idx + 1u : 0;
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") && !strcasecmp(n, "timeKillEvent")) {
        u32 id = stack_arg(c, 0);
        if (id >= 1 && id <= MAD2_TIMERS_MAX) {
            Mad2Timer *t = &g_timers[id - 1];
            t->active = 0;   /* the thread notices and exits */
            pthread_mutex_lock(&g_timer_mu);
            pthread_detach(t->th);
            pthread_mutex_unlock(&g_timer_mu);
        }
        c->eax = MMSYSERR_NOERROR;
        pop_args(c, 4);
        return 1;
    }

    /* ============ MSACM: sound-card compression (FMOD uses it for mp3).
     * Fail softly with a log; FSB3 PCM/ADPCM banks never reach this. ===== */
    if (!strcasecmp(s->dll, "MSACM32.dll")) {
        mad2_winmm_log("MSACM %s -> MMSYSERR_NOTSUPPORTED (compressed sources unavailable)", n);
        c->eax = MMSYSERR_NOTSUPPORTED;
        /* acmStreamOpen = 8 args; the rest 3-5. Pop the maximum and let
         * over-popping never happen: unknown arities are handled per-name. */
        if (!strcasecmp(n, "acmStreamOpen")) pop_args(c, 32);
        else if (!strcasecmp(n, "acmFormatSuggest")) pop_args(c, 32);
        else if (!strcasecmp(n, "acmStreamSize")) pop_args(c, 16);
        else pop_args(c, 12);
        return 1;
    }

    /* ============ trivial USER32 / ole32 gaps ============ */
    if (!strcasecmp(s->dll, "USER32.dll") && !strcasecmp(n, "GetDesktopWindow")) {
        c->eax = 0x70050002u;               /* fake HWND, same family as CreateWindowEx */
        pop_args(c, 0);
        return 1;
    }
    if (!strcasecmp(s->dll, "ole32.dll") && !strcasecmp(n, "PropVariantClear")) {
        u32 p = stack_arg(c, 0);
        if (p) for (int i = 0; i < 16; i += 4) wr32(p + i, 0);
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }

    return 0;
}

#endif /* MAD2_NATIVE_WINMM_H */
