// Mad2 recomp UWP audio: the small SDL3-shaped audio-stream API the runtime's
// FMOD sink and movie player (native_audio_sink.h, native_bink.h) call, backed
// by XAudio2 directly for the built-in Xbox backend.  When the optional SDL3-UWP
// backend is active, native_audio_sink.h resolves the real SDL3.dll audio
// functions instead and these wrappers are unused.  Only the functions those
// two headers load are provided; streams map one-to-one to XAudio2 source
// voices on a shared mastering voice.  Built with -DMAD2_UWP; not used elsewhere.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <xaudio2.h>
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_error.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

struct UwpPending;

struct UwpCallbackVtbl {
    void (STDMETHODCALLTYPE *pass_start)(IXAudio2VoiceCallback *, UINT32);
    void (STDMETHODCALLTYPE *pass_end)(IXAudio2VoiceCallback *);
    void (STDMETHODCALLTYPE *stream_end)(IXAudio2VoiceCallback *);
    void (STDMETHODCALLTYPE *buffer_start)(IXAudio2VoiceCallback *, void *);
    void (STDMETHODCALLTYPE *buffer_end)(IXAudio2VoiceCallback *, void *);
    void (STDMETHODCALLTYPE *stream_loop_end)(IXAudio2VoiceCallback *, void *);
    void (STDMETHODCALLTYPE *voice_error)(IXAudio2VoiceCallback *, void *, HRESULT);
};
struct UwpCallback { UwpCallbackVtbl *lpVtbl; };

struct SDL_AudioStream {
    IXAudio2SourceVoice *voice;
    WAVEFORMATEX fmt;
    float gain, ratio;
    int wanted, started;              /* protected by the API lock only */
    unsigned long long played_frames;  /* source frames consumed, monotonic */
    unsigned long long sp_seen;        /* last SamplesPlayed from XAudio2 */
    unsigned long long active_start;   /* played_frames at active_head start */
    unsigned long long active_bytes;   /* bytes in buffers still queued */
    UwpPending *all_head, *all_tail;   /* every buffer awaiting OnBufferEnd */
    UwpPending *active_head, *active_tail;
    UwpCallback cb;
};

struct UwpPending {
    UwpPending *prev, *next;           /* all list */
    UwpPending *aprev, *anext;         /* active list */
    SDL_AudioStream *stream;
    UINT32 bytes;
    int active;
    BYTE data[1];
};

/* Recursive API lock serialises stream operations; the state lock is only
 * held around list/counter changes and may therefore be taken by XAudio2's
 * callback thread (never hold it across an XAudio2 call: DestroyVoice etc.
 * wait for the audio thread and could deadlock against a waiting callback). */
static CRITICAL_SECTION g_snd_api_cs, g_snd_state_cs;
static LONG g_snd_cs_state;
static IXAudio2 *g_xa;
static IXAudio2MasteringVoice *g_master;
static bool g_suspended;
static char g_last_error[256] = "no error";
static int g_logged_stream;

static void snd_cs_init(void) {
    if (InterlockedCompareExchange(&g_snd_cs_state, 1, 0) == 0) {
        InitializeCriticalSection(&g_snd_api_cs);
        InitializeCriticalSection(&g_snd_state_cs);
        InterlockedExchange(&g_snd_cs_state, 2);
    } else {
        while (InterlockedCompareExchange(&g_snd_cs_state, 2, 2) != 2) Sleep(0);
    }
}
static void api_lock(void) { snd_cs_init(); EnterCriticalSection(&g_snd_api_cs); }
static void api_unlock(void) { LeaveCriticalSection(&g_snd_api_cs); }
static void state_lock(void) { snd_cs_init(); EnterCriticalSection(&g_snd_state_cs); }
static void state_unlock(void) { LeaveCriticalSection(&g_snd_state_cs); }
static void set_error(const char *s) {
    if (!s) s = "audio error";
    strncpy(g_last_error, s, sizeof g_last_error - 1);
    g_last_error[sizeof g_last_error - 1] = 0;
}

static void STDMETHODCALLTYPE cb_pass_start(IXAudio2VoiceCallback *self, UINT32 n) { (void)self; (void)n; }
static void STDMETHODCALLTYPE cb_pass_end(IXAudio2VoiceCallback *self) { (void)self; }
static void STDMETHODCALLTYPE cb_stream_end(IXAudio2VoiceCallback *self) { (void)self; }
static void STDMETHODCALLTYPE cb_buffer_start(IXAudio2VoiceCallback *self, void *ctx) { (void)self; (void)ctx; }
static void STDMETHODCALLTYPE cb_loop_end(IXAudio2VoiceCallback *self, void *ctx) { (void)self; (void)ctx; }
static void STDMETHODCALLTYPE cb_voice_error(IXAudio2VoiceCallback *self, void *ctx, HRESULT hr) {
    (void)self; (void)ctx;
    fprintf(stderr, "mad2-uwp-sound: voice error %08x\n", (unsigned)hr);
}
static void STDMETHODCALLTYPE cb_buffer_end(IXAudio2VoiceCallback *self, void *ctx) {
    (void)self;
    UwpPending *p = (UwpPending *)ctx;
    if (!p) return;
    state_lock();
    SDL_AudioStream *st = p->stream;
    if (st) {
        if (p->active) {
            if (p->aprev) p->aprev->anext = p->anext;
            else if (st->active_head == p) st->active_head = p->anext;
            if (p->anext) p->anext->aprev = p->aprev;
            else if (st->active_tail == p) st->active_tail = p->aprev;
            p->active = 0;
            if (st->active_bytes >= p->bytes) st->active_bytes -= p->bytes;
            else st->active_bytes = 0;
            WORD align = st->fmt.nBlockAlign ? st->fmt.nBlockAlign : 1;
            st->active_start += p->bytes / align;
        }
        if (p->prev) p->prev->next = p->next;
        else if (st->all_head == p) st->all_head = p->next;
        if (p->next) p->next->prev = p->prev;
        else if (st->all_tail == p) st->all_tail = p->prev;
        p->prev = p->next = NULL;
        p->stream = NULL;
    }
    state_unlock();
    free(p);
}
static UwpCallbackVtbl g_cb_vtbl = {
    cb_pass_start, cb_pass_end, cb_stream_end, cb_buffer_start, cb_buffer_end, cb_loop_end, cb_voice_error
};

static int ensure_engine_locked(void) {
    if (g_xa && g_master) return 1;
    g_xa = NULL; g_master = NULL;
    HRESULT hr = XAudio2Create(&g_xa, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr) || !g_xa) {
        set_error("XAudio2Create failed");
        fprintf(stderr, "mad2-uwp-sound: XAudio2Create failed: %08x\n", (unsigned)hr);
        if (g_xa) { g_xa->Release(); g_xa = NULL; }
        return 0;
    }
    hr = g_xa->CreateMasteringVoice(&g_master);
    if (FAILED(hr) || !g_master) {
        set_error("CreateMasteringVoice failed");
        fprintf(stderr, "mad2-uwp-sound: CreateMasteringVoice failed: %08x\n", (unsigned)hr);
        g_xa->Release(); g_xa = NULL; g_master = NULL;
        return 0;
    }
    fprintf(stderr, "mad2-uwp-sound: XAudio2 mastering voice ready\n");
    if (g_suspended) g_xa->StopEngine();
    return 1;
}

extern "C" int mad2_uwp_sdl_active(void);

extern "C" void mad2_uwp_sound_suspend(bool suspended) {
    if (mad2_uwp_sdl_active()) return;
    api_lock();
    g_suspended = suspended;
    if (g_xa) {
        if (suspended) g_xa->StopEngine();
        else {
            HRESULT hr = g_xa->StartEngine();
            if (FAILED(hr)) fprintf(stderr, "mad2-uwp-sound: StartEngine after resume failed: %08x\n", (unsigned)hr);
        }
    }
    api_unlock();
}

extern "C" void mad2_uwp_sound_init(void) {
    if (mad2_uwp_sdl_active()) return;
    api_lock();
    ensure_engine_locked();
    api_unlock();
}

/* Poll XAudio2's SamplesPlayed counter, folding it into a monotonic source
 * frame count.  Some XAudio2 versions reset the counter on stop/start, so a
 * decrease means a reset and the new value is all that was played in the new
 * epoch.  Called with the API lock held; never with the state lock held. */
static void sync_played(SDL_AudioStream *st) {
    IXAudio2SourceVoice *v = st->voice;
    if (!v) return;
    XAUDIO2_VOICE_STATE vs;
    memset(&vs, 0, sizeof vs);
    v->GetState(&vs, 0);
    unsigned long long sp = (unsigned long long)vs.SamplesPlayed;
    state_lock();
    if (sp >= st->sp_seen) st->played_frames += sp - st->sp_seen;
    else st->played_frames += sp;
    st->sp_seen = sp;
    state_unlock();
}

extern "C" bool SDLCALL mad2_uwp_xa_InitSubSystem(SDL_InitFlags flags) {
    (void)flags;
    return true;
}
extern "C" const char *SDLCALL mad2_uwp_xa_GetCurrentAudioDriver(void) { return "xaudio2"; }
extern "C" const char *SDLCALL mad2_uwp_xa_GetError(void) { return g_last_error; }

extern "C" SDL_AudioStream *SDLCALL mad2_uwp_xa_OpenAudioDeviceStream(SDL_AudioDeviceID devid,
        const SDL_AudioSpec *spec, SDL_AudioStreamCallback callback, void *userdata) {
    (void)devid; (void)callback; (void)userdata;
    if (!spec) { set_error("no audio spec"); return NULL; }
    int bits;
    switch (spec->format) {
    case SDL_AUDIO_U8: bits = 8; break;
    case SDL_AUDIO_S16: bits = 16; break;
    case SDL_AUDIO_S32: bits = 32; break;
    default: set_error("unsupported audio format"); return NULL;
    }
    if (spec->channels < 1 || spec->channels > 8 || spec->freq < 1000 || spec->freq > 192000) {
        set_error("unsupported audio format"); return NULL;
    }
    SDL_AudioStream *st = (SDL_AudioStream *)calloc(1, sizeof *st);
    if (!st) { set_error("out of memory"); return NULL; }
    st->fmt.wFormatTag = WAVE_FORMAT_PCM;
    st->fmt.nChannels = (WORD)spec->channels;
    st->fmt.nSamplesPerSec = (DWORD)spec->freq;
    st->fmt.wBitsPerSample = (WORD)bits;
    st->fmt.nBlockAlign = (WORD)(spec->channels * (bits / 8));
    st->fmt.nAvgBytesPerSec = st->fmt.nSamplesPerSec * st->fmt.nBlockAlign;
    st->fmt.cbSize = 0;
    st->gain = 1.0f; st->ratio = 1.0f;
    st->cb.lpVtbl = &g_cb_vtbl;
    api_lock();
    if (!ensure_engine_locked()) { api_unlock(); free(st); return NULL; }
    HRESULT hr = g_xa->CreateSourceVoice(&st->voice, &st->fmt, 0, XAUDIO2_DEFAULT_FREQ_RATIO,
            reinterpret_cast<IXAudio2VoiceCallback *>(&st->cb), NULL, NULL);
    if (FAILED(hr) || !st->voice) {
        fprintf(stderr, "mad2-uwp-sound: CreateSourceVoice failed: %08x\n", (unsigned)hr);
        set_error("CreateSourceVoice failed");
        api_unlock(); free(st); return NULL;
    }
    if (!g_logged_stream++) {
        fprintf(stderr, "mad2-uwp-sound: first stream %uHz %dch %dbit\n",
                (unsigned)spec->freq, spec->channels, bits);
    }
    api_unlock();
    return st;
}

extern "C" bool SDLCALL mad2_uwp_xa_PutAudioStreamData(SDL_AudioStream *st, const void *buf, int len) {
    if (!st || len < 0 || (!buf && len)) return false;
    if (len == 0) return true;
    if ((unsigned)len % (st->fmt.nBlockAlign ? st->fmt.nBlockAlign : 1)) {
        set_error("audio data is not frame aligned");
        return false;
    }
    UwpPending *p = (UwpPending *)calloc(1, sizeof(UwpPending) + (size_t)len);
    if (!p) { set_error("out of memory"); return false; }
    p->stream = st; p->bytes = (UINT32)len;
    memcpy(p->data, buf, (size_t)len);
    api_lock();
    if (!st->voice) { api_unlock(); free(p); return false; }
    sync_played(st);
    state_lock();
    if (!st->active_head) st->active_start = st->played_frames;
    p->prev = st->all_tail; p->next = NULL;
    if (st->all_tail) st->all_tail->next = p; else st->all_head = p;
    st->all_tail = p;
    p->aprev = st->active_tail; p->anext = NULL;
    if (st->active_tail) st->active_tail->anext = p; else st->active_head = p;
    st->active_tail = p;
    p->active = 1;
    st->active_bytes += (unsigned)len;
    state_unlock();
    /* From here on a fast callback may already free p; do not touch it again. */
    XAUDIO2_BUFFER xb;
    memset(&xb, 0, sizeof xb);
    xb.AudioBytes = (UINT32)len;
    xb.pAudioData = p->data;
    xb.pContext = p;
    HRESULT hr = st->voice->SubmitSourceBuffer(&xb, NULL);
    if (FAILED(hr)) {
        state_lock();
        if (p->active) {
            if (p->aprev) p->aprev->anext = p->anext;
            else if (st->active_head == p) st->active_head = p->anext;
            if (p->anext) p->anext->aprev = p->aprev;
            else if (st->active_tail == p) st->active_tail = p->aprev;
            p->active = 0;
            if (st->active_bytes >= p->bytes) st->active_bytes -= p->bytes;
            else st->active_bytes = 0;
        }
        if (p->prev) p->prev->next = p->next; else if (st->all_head == p) st->all_head = p->next;
        if (p->next) p->next->prev = p->prev; else if (st->all_tail == p) st->all_tail = p->prev;
        p->prev = p->next = NULL;
        state_unlock();
        fprintf(stderr, "mad2-uwp-sound: SubmitSourceBuffer failed: %08x\n", (unsigned)hr);
        set_error("SubmitSourceBuffer failed");
        api_unlock(); free(p); return false;
    }
    int ok = 1;
    if (st->wanted && !st->started) {
        sync_played(st);
        HRESULT sr = st->voice->Start(0);
        if (SUCCEEDED(sr)) { st->started = 1; sync_played(st); }
        else { fprintf(stderr, "mad2-uwp-sound: Start failed: %08x\n", (unsigned)sr); ok = 0; }
    }
    api_unlock();
    return ok != 0;
}

extern "C" int SDLCALL mad2_uwp_xa_GetAudioStreamQueued(SDL_AudioStream *st) {
    if (!st) return 0;
    api_lock();
    if (!st->voice) { api_unlock(); return 0; }
    sync_played(st);
    state_lock();
    unsigned long long consumed_frames = st->played_frames > st->active_start
        ? st->played_frames - st->active_start : 0;
    WORD align = st->fmt.nBlockAlign ? st->fmt.nBlockAlign : 1;
    unsigned long long consumed = consumed_frames * (unsigned long long)align;
    int q;
    if (consumed >= st->active_bytes) q = 0;
    else q = (int)(st->active_bytes - consumed);
    state_unlock();
    api_unlock();
    return q;
}

extern "C" bool SDLCALL mad2_uwp_xa_ResumeAudioStreamDevice(SDL_AudioStream *st) {
    if (!st) return false;
    api_lock();
    if (!st->voice) { api_unlock(); return false; }
    st->wanted = 1;
    HRESULT hr = S_OK;
    if (!st->started) {
        sync_played(st);
        hr = st->voice->Start(0);
        if (SUCCEEDED(hr)) { st->started = 1; sync_played(st); }
        else fprintf(stderr, "mad2-uwp-sound: Resume failed: %08x\n", (unsigned)hr);
    }
    api_unlock();
    return SUCCEEDED(hr);
}

extern "C" bool SDLCALL mad2_uwp_xa_PauseAudioStreamDevice(SDL_AudioStream *st) {
    if (!st) return false;
    api_lock();
    if (!st->voice) { api_unlock(); return false; }
    sync_played(st);
    st->wanted = 0;
    HRESULT hr = S_OK;
    if (st->started) {
        hr = st->voice->Stop(0, XAUDIO2_COMMIT_NOW);
        if (SUCCEEDED(hr)) st->started = 0;
        else fprintf(stderr, "mad2-uwp-sound: Pause failed: %08x\n", (unsigned)hr);
    }
    api_unlock();
    return SUCCEEDED(hr);
}

extern "C" bool SDLCALL mad2_uwp_xa_ClearAudioStream(SDL_AudioStream *st) {
    if (!st) return false;
    api_lock();
    if (!st->voice) { api_unlock(); return false; }
    sync_played(st);
    state_lock();
    for (UwpPending *p = st->active_head; p; ) {
        UwpPending *next = p->anext;
        p->active = 0;
        p->aprev = p->anext = NULL;
        p = next;
    }
    st->active_head = st->active_tail = NULL;
    st->active_bytes = 0;
    state_unlock();
    /* FlushSourceBuffers leaves the playing buffer alone unless stopped first;
     * Stop is asynchronous, but XAudio2 orders the subsequent flush/start
     * operations against it.  Restarting is deferred to Put/Resume so a clear
     * leaves the voice quiet until new audio arrives. */
    HRESULT hrs = st->voice->Stop(0, XAUDIO2_COMMIT_NOW);
    HRESULT hrf = st->voice->FlushSourceBuffers();
    st->started = 0;
    sync_played(st);
    state_lock();
    st->active_start = st->played_frames;
    state_unlock();
    if (FAILED(hrs)) {
        fprintf(stderr, "mad2-uwp-sound: Clear Stop failed: %08x\n", (unsigned)hrs);
        set_error("Stop failed");
    }
    if (FAILED(hrf)) {
        fprintf(stderr, "mad2-uwp-sound: Clear FlushSourceBuffers failed: %08x\n", (unsigned)hrf);
        set_error("FlushSourceBuffers failed");
    }
    api_unlock();
    return SUCCEEDED(hrs) && SUCCEEDED(hrf);
}

extern "C" bool SDLCALL mad2_uwp_xa_SetAudioStreamFrequencyRatio(SDL_AudioStream *st, float ratio) {
    if (!st || !(ratio > 0.01f)) return false;
    api_lock();
    if (!st->voice) { api_unlock(); return false; }
    HRESULT hr = st->voice->SetFrequencyRatio(ratio, XAUDIO2_COMMIT_NOW);
    if (SUCCEEDED(hr)) st->ratio = ratio;
    api_unlock();
    return SUCCEEDED(hr);
}

extern "C" bool SDLCALL mad2_uwp_xa_SetAudioStreamGain(SDL_AudioStream *st, float gain) {
    if (!st || gain < 0.0f) return false;
    api_lock();
    if (!st->voice) { api_unlock(); return false; }
    HRESULT hr = st->voice->SetVolume(gain, XAUDIO2_COMMIT_NOW);
    if (SUCCEEDED(hr)) st->gain = gain;
    api_unlock();
    return SUCCEEDED(hr);
}

extern "C" void SDLCALL mad2_uwp_xa_DestroyAudioStream(SDL_AudioStream *st) {
    if (!st) return;
    api_lock();
    IXAudio2SourceVoice *v = st->voice;
    st->voice = NULL;
    st->wanted = 0; st->started = 0;
    /* DestroyVoice waits for the audio thread to go idle and guarantees no
     * callbacks or buffer reads after it returns; callbacks that do arrive
     * meanwhile only touch st's lists under the state lock. */
    if (v) v->DestroyVoice();
    state_lock();
    UwpPending *p = st->all_head;
    st->all_head = st->all_tail = NULL;
    st->active_head = st->active_tail = NULL;
    st->active_bytes = 0;
    state_unlock();
    api_unlock();
    while (p) {
        UwpPending *next = p->next;
        free(p);
        p = next;
    }
    free(st);
}
