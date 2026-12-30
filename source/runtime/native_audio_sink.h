/* native_audio_sink.h - real audio output for the translated fmod.dll.
 *
 * FMOD Ex's DirectSound output runs a looping streaming secondary buffer: it
 * keeps mixing PCM into the ring ahead of the play cursor. The fake
 * IDirectSoundBuffer8 in linux_runtime.c already provides a wall-clock play
 * cursor over a backing store in guest memory. This sink follows that same
 * cursor on a host thread and pushes the bytes it passes into an SDL3 audio
 * stream, so what FMOD mixed is what comes out of the speakers.
 *
 * Push model only: the host thread reads guest memory and never calls guest
 * code. If no device opens (headless), the DSB keeps its null-device timing.
 *
 * Env: MAD2_SND_OFF=1 disables the sink; MAD2_SND_LOG=1 logs peak levels.
 */
#ifdef _WIN32
#define MAD2_SDL_DEFAULT_LIB "SDL3.dll"
#else
#define MAD2_SDL_DEFAULT_LIB "tools/native32/usr/lib32/libSDL3.so.0"
#endif
#ifndef MAD2_NATIVE_AUDIO_SINK_H
#define MAD2_NATIVE_AUDIO_SINK_H

#include <SDL3/SDL.h>

typedef struct {
    u32 self;                 /* guest DSB object                          */
    u32 back, size, rate, ch, bits;
    volatile int run;
    pthread_t th;
    int started;
} Mad2Sink;

static Mad2Sink g_sink;
static pthread_mutex_t g_sink_mu = PTHREAD_MUTEX_INITIALIZER;
static SDL_AudioStream *g_sink_stream;
static int g_sink_failed;
static volatile u32 g_sink_locks, g_sink_lockend;
static volatile u64 g_sink_lockns;
static __typeof__(&SDL_InitSubSystem) snk_init;
static __typeof__(&SDL_OpenAudioDeviceStream) snk_open;
static __typeof__(&SDL_ResumeAudioStreamDevice) snk_resume;
static __typeof__(&SDL_PutAudioStreamData) snk_put;
static __typeof__(&SDL_GetAudioStreamQueued) snk_queued;
static __typeof__(&SDL_DestroyAudioStream) snk_destroy;
static __typeof__(&SDL_GetCurrentAudioDriver) snk_driver;
static __typeof__(&SDL_GetError) snk_err;
static __typeof__(&SDL_SetAudioStreamFrequencyRatio) snk_ratio;
static __typeof__(&SDL_SetAudioStreamGain) snk_gain;                  /* these three: the movies (native_bink.h) */
static __typeof__(&SDL_PauseAudioStreamDevice) snk_pause;
static __typeof__(&SDL_ClearAudioStream) snk_clear;

static volatile int g_sink_extra;                                     /* 1 = the first game's shuffleboard mixes in (native_mad1shuffle.h) */
static void mad2_sb_mix(s16 *pcm, u32 frames, u32 ch, u32 rate);
static void mad2_sink_feed(const Mad2Sink *s, const u8 *b, int n) {
    static s16 t[4096]; if (!g_sink_extra || s->bits != 16 || s->ch < 1 || s->ch > 2) { snk_put(g_sink_stream, b, n); return; }
    while (n > 0) { int k = n > (int)sizeof t ? (int)sizeof t : n; memcpy(t, b, k); mad2_sb_mix(t, k / (2 * s->ch), s->ch, s->rate); snk_put(g_sink_stream, t, k); b += k; n -= k; }
}

static u64 mad2_sink_now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000000000ull + ts.tv_nsec;
}

/* g_sink_failed: 1 = permanent (MAD2_SND_OFF, SDL library/symbols missing). A failed SDL init/device open (no device
 * yet, Bluetooth headset reconnecting, audio server restarting) is transient: the sink thread retries every
 * MAD2_SINK_RETRY_NS instead of the old behaviour of going silent for the rest of the session. */
#define MAD2_SINK_RETRY_NS 2000000000ull
static int g_sink_libs;
#ifdef MAD2_UWP
#ifdef __cplusplus
extern "C" {
#endif
int mad2_uwp_sdl_active(void);
void *mad2_uwp_sdl_sym(const char *name);
bool SDLCALL mad2_uwp_xa_InitSubSystem(SDL_InitFlags flags);
const char *SDLCALL mad2_uwp_xa_GetCurrentAudioDriver(void);
const char *SDLCALL mad2_uwp_xa_GetError(void);
SDL_AudioStream *SDLCALL mad2_uwp_xa_OpenAudioDeviceStream(SDL_AudioDeviceID devid,
        const SDL_AudioSpec *spec, SDL_AudioStreamCallback callback, void *userdata);
bool SDLCALL mad2_uwp_xa_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len);
int SDLCALL mad2_uwp_xa_GetAudioStreamQueued(SDL_AudioStream *stream);
bool SDLCALL mad2_uwp_xa_ResumeAudioStreamDevice(SDL_AudioStream *stream);
bool SDLCALL mad2_uwp_xa_PauseAudioStreamDevice(SDL_AudioStream *stream);
bool SDLCALL mad2_uwp_xa_ClearAudioStream(SDL_AudioStream *stream);
bool SDLCALL mad2_uwp_xa_SetAudioStreamFrequencyRatio(SDL_AudioStream *stream, float ratio);
bool SDLCALL mad2_uwp_xa_SetAudioStreamGain(SDL_AudioStream *stream, float gain);
void SDLCALL mad2_uwp_xa_DestroyAudioStream(SDL_AudioStream *stream);
#ifdef __cplusplus
}
#endif
#endif

/* the library and its sound part; 0 = no sound (now) */
static int mad2_sink_ready(void) {
    if (g_sink_failed || getenv("MAD2_SND_OFF")) { g_sink_failed = 1; return 0; }
#ifdef MAD2_UWP
    /* Built-in Xbox backend: source/uwp/uwp_sound.cpp provides these functions
     * over XAudio2.  SDL3 backend: resolve SDL3.dll's own WASAPI audio API. */
    if (!g_sink_libs) {
        if (mad2_uwp_sdl_active()) {
            const char *missing = NULL;
#define SNK_UWP(dst, name) do { *(void **)(&(dst)) = mad2_uwp_sdl_sym(name); \
            if (!(dst) && !missing) missing = name; } while (0)
            SNK_UWP(snk_init, "SDL_InitSubSystem"); SNK_UWP(snk_open, "SDL_OpenAudioDeviceStream");
            SNK_UWP(snk_resume, "SDL_ResumeAudioStreamDevice"); SNK_UWP(snk_put, "SDL_PutAudioStreamData");
            SNK_UWP(snk_queued, "SDL_GetAudioStreamQueued"); SNK_UWP(snk_destroy, "SDL_DestroyAudioStream");
            SNK_UWP(snk_ratio, "SDL_SetAudioStreamFrequencyRatio"); SNK_UWP(snk_gain, "SDL_SetAudioStreamGain");
            SNK_UWP(snk_pause, "SDL_PauseAudioStreamDevice"); SNK_UWP(snk_clear, "SDL_ClearAudioStream");
            SNK_UWP(snk_driver, "SDL_GetCurrentAudioDriver"); SNK_UWP(snk_err, "SDL_GetError");
#undef SNK_UWP
            if (missing) {
                fprintf(stderr, "mad2-snd: SDL3 backend is missing audio symbol %s\n", missing);
                g_sink_failed = 1;
                return 0;
            }
        } else {
            snk_init = mad2_uwp_xa_InitSubSystem; snk_open = mad2_uwp_xa_OpenAudioDeviceStream;
            snk_resume = mad2_uwp_xa_ResumeAudioStreamDevice; snk_put = mad2_uwp_xa_PutAudioStreamData;
            snk_queued = mad2_uwp_xa_GetAudioStreamQueued; snk_destroy = mad2_uwp_xa_DestroyAudioStream;
            snk_ratio = mad2_uwp_xa_SetAudioStreamFrequencyRatio; snk_gain = mad2_uwp_xa_SetAudioStreamGain;
            snk_pause = mad2_uwp_xa_PauseAudioStreamDevice; snk_clear = mad2_uwp_xa_ClearAudioStream;
            snk_driver = mad2_uwp_xa_GetCurrentAudioDriver; snk_err = mad2_uwp_xa_GetError;
        }
        g_sink_libs = 1;
    }
    static int init_ok;
    if (!init_ok && !snk_init(SDL_INIT_AUDIO)) {
        fprintf(stderr, "mad2-snd: UWP audio init failed: %s\n", snk_err());
        return 0;
    }
    init_ok = 1;
    return 1;
#else
    if (!g_sink_libs) {
        const char *path = getenv("MAD2_SDL_LIB");
        if (!path) path = MAD2_SDL_DEFAULT_LIB;
        void *h = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
        if (!h) { g_sink_failed = 1; return 0; }
#define SNK_LOAD(dst, name) do { *(void **)(&(dst)) = dlsym(h, "SDL_" #name); \
            if (!(dst)) { g_sink_failed = 1; return 0; } } while (0)
        SNK_LOAD(snk_init, InitSubSystem); SNK_LOAD(snk_open, OpenAudioDeviceStream);
        SNK_LOAD(snk_resume, ResumeAudioStreamDevice); SNK_LOAD(snk_put, PutAudioStreamData);
        SNK_LOAD(snk_queued, GetAudioStreamQueued); SNK_LOAD(snk_destroy, DestroyAudioStream);
        SNK_LOAD(snk_ratio, SetAudioStreamFrequencyRatio); SNK_LOAD(snk_gain, SetAudioStreamGain); SNK_LOAD(snk_pause, PauseAudioStreamDevice); SNK_LOAD(snk_clear, ClearAudioStream);
        SNK_LOAD(snk_driver, GetCurrentAudioDriver); SNK_LOAD(snk_err, GetError);
#undef SNK_LOAD
        g_sink_libs = 1;
    }
    static int init_ok;
    if (!init_ok && !snk_init(SDL_INIT_AUDIO)) {
        fprintf(stderr, "mad2-snd: SDL audio init failed: %s (will retry)\n", snk_err());
        return 0;
    }
    init_ok = 1;
    return 1;
#endif
}
static int mad2_sink_open_device(u32 rate, u32 ch, u32 bits) {
    if (g_sink_stream) return 1;
    if (!mad2_sink_ready()) return 0;
    SDL_AudioSpec spec;
    memset(&spec, 0, sizeof spec);
    spec.format = bits == 8 ? SDL_AUDIO_U8 : (bits == 32 ? SDL_AUDIO_S32 : SDL_AUDIO_S16);
    spec.channels = (int)ch;
    spec.freq = (int)rate;
    g_sink_stream = snk_open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!g_sink_stream) {
        fprintf(stderr, "mad2-snd: SDL_OpenAudioDeviceStream failed: %s (will retry)\n", snk_err());
        return 0;
    }
    {   /* Jitter margin: the thread below only keeps ~5 ms queued, so one late scheduler tick starves the device
         * (heard as a click). Start the stream with this much silence queued ahead; it stays as the queue's floor. */
        const char *pb = getenv("MAD2_SND_PREBUFFER_MS"); int ms = pb ? atoi(pb) : 80;
        if (ms > 0 && ms < 400) {
            int bytes = (int)(rate * ch * (bits / 8u) / 1000u) * ms; static u8 z[1 << 17];
            for (int left = bytes; left > 0; left -= (int)sizeof z) snk_put(g_sink_stream, z, left < (int)sizeof z ? left : (int)sizeof z);
        }
    }
    snk_resume(g_sink_stream);
    fprintf(stderr, "mad2-snd: output open driver=%s %uHz %uch %ubit\n",
            snk_driver() ? snk_driver() : "?", rate, ch, bits);
    return 1;
}

static void *mad2_sink_thread(void *p) {
    Mad2Sink *s = (Mad2Sink *)p;
    u32 bpf = s->ch * (s->bits / 8u);
    if (!bpf) bpf = 4;
    u32 rate_b = s->rate * bpf;
    /* Read this many ms behind the (wall-clock) play cursor. FMOD mixes close to the cursor, so
     * reading right at it can catch a block that is still being written. */
    const char *lagenv = getenv("MAD2_SND_LAG_MS");
    u32 lag_b = (u32)((lagenv ? atoi(lagenv) : 0) * (u64)rate_b / 1000u); lag_b -= lag_b % bpf; if (lag_b >= s->size) lag_b = 0;
    u32 last = rd32(s->self + 0x14);
    u64 lastns = mad2_sink_now_ns();
    int lag_applied = 0;
    u64 carry = 0, fed = 0, dropped = 0, logns = lastns;
    int peak = 0, qmin = 1 << 30; u32 ahmin = ~0u, ahmax = 0; unsigned overrun = 0, ticks = 0;
    /* Clock-drift control: the device clock (pipewire etc.) is not CLOCK_MONOTONIC, so a fixed prebuffer drains (or
     * grows) steadily and after ~1 min the queue sits at 0 = constant underruns. PI controller on the smoothed queue
     * level adjusts the stream's frequency ratio (ratio < 1 stretches = more output per input byte). MAD2_SND_DRIFT_OFF=1 disables. */
    const int drift_on = getenv("MAD2_SND_DRIFT_OFF") == NULL;
    const char *tgt_env = getenv("MAD2_SND_PREBUFFER_MS"); int tgt_ms = tgt_env ? atoi(tgt_env) : 80; if (tgt_ms < 20 || tgt_ms >= 400) tgt_ms = 80;
    const double target_b = (double)rate_b * tgt_ms / 1000.0;
    double qema = target_b, integ = 0.0, ratio = 1.0;
    const int snd_log = getenv("MAD2_SND_LOG") != NULL || getenv("MAD2_AUDIO_TELEMETRY") != NULL;
    FILE *snd_dump = getenv("MAD2_SND_DUMP") ? fopen(getenv("MAD2_SND_DUMP"), "wb") : NULL;
    while (s->run) {
        struct timespec ts = { 0, 5 * 1000 * 1000 };
        nanosleep(&ts, NULL);
        if (!rd32(s->self + 0xc)) { last = rd32(s->self + 0x14); lastns = mad2_sink_now_ns(); carry = 0; lag_applied = 0; continue; }
        if (!lag_applied) { last = (last + s->size - lag_b) % s->size; lag_applied = 1; }
        u64 now = mad2_sink_now_ns();
        /* Whole frames only, with the fractional frame carried to the next tick. (Truncating bytes to a frame multiple
         * each tick and dropping the remainder lost ~300 B/s: the read pointer slid behind the play cursor, so audio got
         * steadily later and eventually read stale ring data.) */
        u64 want = ((now - lastns) * s->rate + carry) / 1000000000ull;
        carry = ((now - lastns) * s->rate + carry) % 1000000000ull;
        lastns = now;
        want *= bpf;
        if (want > s->size) want = s->size - (s->size % bpf);
        if (!want) continue;
        if (!g_sink_stream) {   /* device not open (yet): retry now and then, keep following the cursor meanwhile */
            static u64 retry_ns;
            if (now >= retry_ns) {
                retry_ns = now + MAD2_SINK_RETRY_NS;
                if (mad2_sink_open_device(s->rate, s->ch, s->bits)) fprintf(stderr, "mad2-snd: output device opened on retry\n");
            }
            if (!g_sink_stream) { last = (u32)((last + want) % s->size); continue; }
        }
        if (snd_dump) {   /* MAD2_SND_DUMP=file: raw copy of exactly what FMOD wrote, in play order */
            u32 f1 = (u32)want; if (last + f1 > s->size) f1 = s->size - last;
            fwrite(xrc_mem + s->back + last, 1, f1, snd_dump);
            if (want > f1) fwrite(xrc_mem + s->back, 1, (size_t)(want - f1), snd_dump);
            fflush(snd_dump);
        }
        { u32 le = g_sink_lockend; u32 rd_end = (last + (u32)want) % s->size;   /* read pointer after this feed */
          u32 ahead = (le + s->size - rd_end) % s->size;                            /* data FMOD wrote beyond what we read; ~size = we overran it */
          if (ahead < ahmin) ahmin = ahead; if (ahead > ahmax) ahmax = ahead;
          if (ahead > s->size / 2) overrun++; ticks++; }
        int queued = snk_queued(g_sink_stream); if (queued < qmin) qmin = queued;
        if (drift_on) {
            qema += 0.02 * ((double)queued - qema);
            double e = (target_b - qema) / target_b;           /* >0: queue low -> stretch */
            integ += 0.0004 * e; if (integ > 0.01) integ = 0.01; if (integ < -0.01) integ = -0.01;
            double r = 1.0 - (0.03 * e + integ);
            if (r > 1.02) r = 1.02; if (r < 0.98) r = 0.98;
            if (r - ratio > 1e-5 || ratio - r > 1e-5) { ratio = r; snk_ratio(g_sink_stream, (float)ratio); }
        }
        if (queued > (int)(rate_b / 4) + (int)(rate_b / 5)) { dropped += want; last = (u32)((last + want) % s->size); continue; }
        u32 first = (u32)want;
        if (last + first > s->size) first = s->size - last;
        const u8 *b = xrc_mem + s->back;
        mad2_sink_feed(s, b + last, (int)first);
        if (want > first) mad2_sink_feed(s, b, (int)(want - first));
        if (s->bits == 16) {
            for (u32 i = 0; i + 1 < first; i += 2) {
                int v = (int16_t)(b[last + i] | (b[last + i + 1] << 8));
                if (v < 0) v = -v;
                if (v > peak) peak = v;
            }
        }
        fed += want;
        last = (u32)((last + want) % s->size);
        if (snd_log && now - logns > 1000000000ull) {
            fprintf(stderr, "mad2-snd: fed=%llu dropped=%llu queued=%d (min %d = %d ms) peak=%d ratio=%.5f\n",
                    (unsigned long long)fed, (unsigned long long)dropped, queued, qmin, (int)((u64)qmin * 1000 / rate_b), peak, ratio); qmin = 1 << 30;
            fprintf(stderr, "mad2-snd: ahead min=%u max=%u bytes (%d..%d ms) overrun-ticks=%u/%u lockage=%llu ms\n", ahmin, ahmax,
                    (int)((u64)ahmin * 1000 / rate_b), (int)((u64)ahmax * 1000 / rate_b), overrun, ticks, (unsigned long long)((now - g_sink_lockns) / 1000000ull));
            ahmin = ~0u; ahmax = 0; overrun = 0; ticks = 0;
            int ringpeak = 0; u32 nz = 0;
            for (u32 i = 0; i + 1 < s->size; i += 2) {
                int v = (int16_t)(b[i] | (b[i + 1] << 8)); if (v < 0) v = -v;
                if (v > ringpeak) ringpeak = v; if (v) nz++;
            }
            fprintf(stderr, "mad2-snd: ring peak=%d nonzero=%u/%u cursor=%u lastfed=%u locks=%u\n",
                    ringpeak, nz, s->size / 2, rd32(s->self + 0x14), last, g_sink_locks);
            peak = 0; logns = now;
        }
    }
    return NULL;
}

/* Called from the DSB Play handler for a looping secondary buffer. */
static void mad2_sink_play(u32 self, int looping) {
    if (!looping) return;                       /* only the streaming mixer buffer */
    u32 back = rd32(self + 0x18), size = rd32(self + 0x8);
    u32 ch = rd32(self + 0x30), rate = rd32(self + 0x34), bits = rd32(self + 0x38);
    if (!back || !size || !ch || !rate || !bits) return;
    pthread_mutex_lock(&g_sink_mu);
    /* The sink used to bind to the first looping buffer for the life of the process. If FMOD is shut down and
     * re-initialised (level change, audio restart) it creates a NEW streaming buffer; the sink kept following the dead
     * one and all audio went silent. Rebind when the buffer we follow has been stopped (never steal from one still
     * playing, so a second looping buffer cannot make the sink flip-flop). MAD2_SND_NOREBIND=1 disables. */
    if (g_sink.started && g_sink.self != self && !rd32(g_sink.self + 0xc) && !getenv("MAD2_SND_NOREBIND")) {
        fprintf(stderr, "mad2-snd: rebinding output %08x -> %08x (%uHz %uch %ubit)\n", g_sink.self, self, rate, ch, bits);
        g_sink.run = 0;
        pthread_join(g_sink.th, NULL);
        if (g_sink_stream) { snk_destroy(g_sink_stream); g_sink_stream = NULL; }
        g_sink.started = 0;
    }
    /* Start the thread even when the first open fails transiently; it retries (see MAD2_SINK_RETRY_NS). */
    if (!g_sink.started && (mad2_sink_open_device(rate, ch, bits) || !g_sink_failed)) {
        g_sink.self = self; g_sink.back = back; g_sink.size = size;
        g_sink.rate = rate; g_sink.ch = ch; g_sink.bits = bits; g_sink.run = 1;
        if (pthread_create(&g_sink.th, NULL, mad2_sink_thread, &g_sink) == 0) g_sink.started = 1;
    }
    pthread_mutex_unlock(&g_sink_mu);
}

#endif
