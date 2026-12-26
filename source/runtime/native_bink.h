/* native_bink.h - the game's movies: what igBinkMovie.dll calls in binkw32.dll (17 functions), on top of the decoder in third_party/bink.
 *
 * igBinkMovie does the drawing itself: it asks how large the planes are, allocates them, turns each into a texture after every frame and has the
 * shader for the colours. So a "HBINK" is a block of guest memory in which it reads a few fields (offsets below), and the planes are copied to
 * where it says. A movie lies in an .arc: the engine opens the archive once more, sets the position to the movie's start and passes the handle.
 *
 * Time: frame n is due at n * div / fps after the first one was asked for. The sound goes into an SDL stream of its own; the first frame of a movie
 * brings 0.76 s of it in advance, so small hitches are not heard. If picture and sound come apart (a long hitch) silence is put in or sound is left out.
 *
 * The engine stretches the picture over the whole window. On a window that is not 16:9 the picture it gets has black sides (or black above and below).
 *
 * MAD2_MOVIES=0: no movie can be opened, the game goes on without (as it does when a file is missing). MAD2_MOVIE_LOG=1: one line every 100 frames. */
#ifndef MAD2_NATIVE_BINK_H
#define MAD2_NATIVE_BINK_H
#include "third_party/bink/bink.h"
enum { BK_W = 0, BK_H = 4, BK_FRAMES = 8, BK_NUM = 0xc /* from 1 */, BK_LAST = 0x10, BK_FPS = 0x14, BK_DIV = 0x18, BK_TRACKS = 0xe0, BK_PAUSED = 0xec, BK_SIZE = 0x200 };
enum { FB_COUNT = 0, FB_YW = 4, FB_YH = 8, FB_CW = 0xc, FB_CH = 0x10, FB_NUM = 0x14, FB_PLANE = 0x18 /* Y, cR, cB, A: in use, address, bytes per line */ };
#define BK_MAX 4
typedef struct {
    u32 g, bufs; Bik *b; FILE *fp; Mad2Pk *pk; u32 base;
    int track, vol, video, have;      /* track: its place in the file; have: the last frame decoded (from 0), -1 none */
    u64 t0, tpause, pos;              /* pos: samples of the movie given to the stream or left out */
    SDL_AudioStream *st; int noaudio;
    u32 w, h, x, y;                   /* the picture with its black sides, and where the movie is in it (even numbers) */
} Mad2Movie;
static Mad2Movie mad2_movie[BK_MAX];
static u32 mad2_movie_want[16]; static int mad2_movie_nwant;      /* BinkSetSoundTrack: the track ids for the next movie */

static int mad2_movie_read(void *p, uint32_t at, void *to, uint32_t n) {
    Mad2Movie *m = p;
    if (m->pk) { m->pk->pos = m->base + at; return mad2_pk_read(m->pk, to, n) == n; }
    return fseek(m->fp, (long)(m->base + at), SEEK_SET) == 0 && fread(to, 1, n, m->fp) == n;
}
static Mad2Movie *mad2_movie_of(u32 g) { for (int i = 0; g && i < BK_MAX; i++) if (mad2_movie[i].g == g) return &mad2_movie[i]; return NULL; }
static double mad2_movie_dt(const Mad2Movie *m) { return (double)m->b->div / m->b->fps; }

static float mad2_ws_target_aspect(void);
static void mad2_movie_shape(Mad2Movie *m) {
    float a = mad2_ws_target_aspect(); u32 w = (u32)m->b->width, h = (u32)m->b->height; double own = (double)w / h;
    m->w = w; m->h = h; m->x = m->y = 0; if (a < .5f || a > 8 || (a < own * 1.01 && a > own * .99)) return;
    if (a > own) { m->w = (u32)(h * a + 2) & ~3u; m->x = (m->w - w) / 2 & ~1u; } else { m->h = (u32)(w / a + 2) & ~3u; m->y = (m->h - h) / 2 & ~1u; }
}
static u32 mad2_movie_open(u32 h, u32 flags) {
    const char *e = getenv("MAD2_MOVIES"); FILE *fp = flags & 0x800000u ? mad2_fh(h) : NULL; Mad2Movie *m = NULL;
    if (e && !strcmp(e, "0")) return 0;
    if (!fp) { fprintf(stderr, "mad2-movie: not in an archive (%08x flags %08x)\n", h, flags); return 0; }
    for (int i = 0; i < BK_MAX; i++) if (!mad2_movie[i].g) { m = &mad2_movie[i]; break; }
    if (!m) return 0;
    memset(m, 0, sizeof *m); m->fp = fp; m->pk = g_pk[(h - 0x70020000u) / 4]; m->base = m->pk ? m->pk->pos : (u32)ftell(fp); m->video = 1; m->vol = 32768; m->have = -1; m->track = -1;
    if (!(m->b = bik_open(mad2_movie_read, m))) { fprintf(stderr, "mad2-movie: %s at %u is not a movie\n", g_fh_name[(h - 0x70020000u) / 4], m->base); return 0; }
    u32 g = guest_alloc(BK_SIZE); if (!g) { bik_close(m->b); return 0; }
    memset(xrc_mem + g, 0, BK_SIZE); m->g = g;
    mad2_movie_shape(m); wr32(g + BK_W, m->w); wr32(g + BK_H, m->h); wr32(g + BK_FRAMES, (u32)m->b->frames); wr32(g + BK_NUM, 1);
    wr32(g + BK_FPS, m->b->fps); wr32(g + BK_DIV, m->b->div); wr32(g + BK_TRACKS, (u32)m->b->tracks);
    for (int i = 0; i < mad2_movie_nwant; i++) for (int t = 0; t < m->b->tracks; t++) if (m->b->id[t] == mad2_movie_want[i]) m->track = t;      /* the last one that is there: the language, else 0 */
    bik_set_track(m->b, m->track);
    fprintf(stderr, "mad2-movie: %s at %u: %dx%d, %d frames, %.2f fps, sound track %d of %d\n", g_fh_name[(h - 0x70020000u) / 4], m->base, m->b->width, m->b->height, m->b->frames, 1 / mad2_movie_dt(m), m->track, m->b->tracks);
    return g;
}
static void mad2_movie_close(Mad2Movie *m) { if (m->st) snk_destroy(m->st); bik_close(m->b); guest_free(m->g); memset(m, 0, sizeof *m); }

static void mad2_movie_sound(Mad2Movie *m) {
    const BikSound *s = &m->b->s; int n = m->b->npcm, k = 0; if (!n || m->noaudio) return;
    if (!m->st) {
        SDL_AudioSpec spec; memset(&spec, 0, sizeof spec); spec.format = SDL_AUDIO_S16; spec.channels = s->ch; spec.freq = s->rate;
        if (!mad2_sink_ready() || !(m->st = snk_open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL))) { m->noaudio = 1; return; }
        snk_gain(m->st, m->vol / 32768.f); if (!rd32(m->g + BK_PAUSED)) snk_resume(m->st);
    }
    int bpf = 2 * s->ch; double heard = (double)(int64_t)(mad2_sink_now_ns() - m->t0) / 1e9 + (double)snk_queued(m->st) / (bpf * s->rate), off = (double)m->pos / s->rate - heard;
    if (off > .1) { static const u8 z[4096]; for (int left = (int)(off * s->rate) * bpf; left > 0; left -= (int)sizeof z) snk_put(m->st, z, left < (int)sizeof z ? left : (int)sizeof z); }
    else if (off < -.1) { k = (int)(-off * s->rate); if (k > n) k = n; }
    m->pos += (u64)n; if (k < n) snk_put(m->st, m->b->pcm + k * s->ch, (n - k) * bpf);
}

/* decode up to the current frame and copy its planes */
static void mad2_movie_frame(Mad2Movie *m) {
    int want = (int)rd32(m->g + BK_NUM) - 1; if (want == m->have) return;
    if (want < m->have) { m->have = -1; m->pos = 0; m->b->s.first = 1; }
    if (!m->t0) m->t0 = mad2_sink_now_ns();
    mad2_gil_release();
    int ok = 1; while (m->have < want) { m->have++; if (!bik_frame(m->b, m->have, m->video)) ok = 0; mad2_movie_sound(m); }
    if (m->bufs && m->video) {
        u32 f = m->bufs + FB_PLANE + 0x30 * rd32(m->bufs + FB_NUM); const BinkFrame *s = m->b->v.last; static const u8 src[4] = { 0, 2, 1, 3 };      /* Y, cR (V), cB (U), A */
        for (int p = 0; p < 4; p++) {
            u32 d = f + 12 * (u32)p, to = rd32(d + 4), pitch = rd32(d + 8), w = rd32(m->bufs + (p == 1 || p == 2 ? FB_CW : FB_YW)), h = rd32(m->bufs + (p == 1 || p == 2 ? FB_CH : FB_YH));
            if (!rd32(d) || !to || pitch < w) continue;
            int sub = p == 1 || p == 2, black = p == 0 ? 16 : p == 3 ? 255 : 128; u32 x0 = m->x >> sub, y0 = m->y >> sub, mw = (u32)(m->b->width + sub) >> sub, mh = (u32)(m->b->height + sub) >> sub;
            for (u32 y = 0; y < h; y++) {
                u8 *q = xrc_mem + to + y * pitch;
                if (y < y0 || y >= y0 + mh) memset(q, black, w);
                else { memset(q, black, x0); memcpy(q + x0, s->data[src[p]] + (y - y0) * (u32)s->linesize[src[p]], mw); memset(q + x0 + mw, black, w - x0 - mw); }
                if (pitch > w) q[w] = q[w - 1];
            }
            if (h & (h - 1)) memcpy(xrc_mem + to + h * pitch, xrc_mem + to + (h - 1) * pitch, pitch > w ? w + 1 : w);      /* the texture goes on behind the picture (powers of two): without this the filter draws a dark edge */
        }
    }
    mad2_gil_acquire();
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_MOVIE_LOG") != NULL;
    if (!ok) { static int n; if (n++ < 10) fprintf(stderr, "mad2-movie: frame %d is damaged\n", want); }
    if (lg && want % 100 == 0) fprintf(stderr, "mad2-movie: frame %d at %.3f s (due %.3f), sound queued %.3f s, given %.3f s, volume %d\n", want, (double)(mad2_sink_now_ns() - m->t0) / 1e9, want * mad2_movie_dt(m),
                                       m->st ? (double)snk_queued(m->st) / (2 * m->b->s.ch * m->b->s.rate) : 0., m->b->s.rate ? (double)m->pos / m->b->s.rate : 0., m->vol);
}

/* 1 = handled. name: "_BinkOpen@8" */
static int mad2_movie_call(const char *name, XCtx *c) {
    const char *n = name + 5; u32 a0 = stack_arg(c, 0), a1 = stack_arg(c, 1), r = 0; size_t l = strcspn(n, "@"); Mad2Movie *m = mad2_movie_of(a0);
#define IS(s) (l == sizeof s - 1 && !memcmp(n, s, sizeof s - 1))
    if (IS("Open")) r = mad2_movie_open(a0, a1);
    else if (IS("SetSoundTrack")) { mad2_movie_nwant = 0; for (u32 i = 0; i < a0 && i < 16 && a1; i++) mad2_movie_want[mad2_movie_nwant++] = rd32(a1 + 4 * i); r = 1; }
    else if (IS("SetSoundSystem")) r = 1;
    else if (IS("SetMemory") || IS("OpenDirectSound")) r = 0;
    else if (!m) r = IS("Wait");
    else if (IS("Close")) mad2_movie_close(m);
    else if (IS("GetTrackID")) r = a1 < (u32)m->b->tracks ? m->b->id[a1] : 0xffffffffu;
    else if (IS("SetVideoOnOff")) { m->video = a1 != 0; r = a1; }
    else if (IS("SetVolume")) {      /* (movie, track id, 0..32768) */
        int v = (int)stack_arg(c, 2); if (v < 0) v = 0; if (v > 65536) v = 65536;
        if (m->track >= 0 && m->b->id[m->track] == a1 && v != m->vol) { m->vol = v; if (m->st) snk_gain(m->st, v / 32768.f); }
    }
    else if (IS("GetFrameBuffersInfo")) {
        memset(xrc_mem + a1, 0, FB_PLANE + 2 * 0x30); wr32(a1 + FB_COUNT, 1);
        wr32(a1 + FB_YW, m->w); wr32(a1 + FB_YH, m->h); wr32(a1 + FB_CW, (m->w + 1) / 2); wr32(a1 + FB_CH, (m->h + 1) / 2);
        for (u32 p = 0; p < (m->b->v.has_alpha ? 4u : 3u); p++) wr32(a1 + FB_PLANE + 12 * p, 1);
    }
    else if (IS("RegisterFrameBuffers")) { m->bufs = a1; r = 1; }
    else if (IS("Pause")) {
        if (a1 && !rd32(m->g + BK_PAUSED)) { m->tpause = mad2_sink_now_ns(); if (m->st) snk_pause(m->st); }
        if (!a1 && rd32(m->g + BK_PAUSED)) { if (m->t0) m->t0 += mad2_sink_now_ns() - m->tpause; if (m->st) snk_resume(m->st); }
        wr32(m->g + BK_PAUSED, a1 ? 1 : 0); r = a1;
    }
    else if (IS("Wait")) {      /* 1 = the current frame is not due yet */
        double due = (rd32(m->g + BK_NUM) - 1) * mad2_movie_dt(m), at = m->t0 ? (double)(int64_t)(mad2_sink_now_ns() - m->t0) / 1e9 : due;
        if (rd32(m->g + BK_PAUSED) || at < due) r = 1;
        else if (at > due + 1) m->t0 += (u64)((at - due) * 1e9);      /* held up for long (loading): go on from here */
    }
    else if (IS("DoFrame")) mad2_movie_frame(m);
    else if (IS("ShouldSkip")) r = m->t0 && (double)(int64_t)(mad2_sink_now_ns() - m->t0) / 1e9 > (rd32(m->g + BK_NUM) + 1) * mad2_movie_dt(m);
    else if (IS("NextFrame")) { u32 k = rd32(m->g + BK_NUM); wr32(m->g + BK_LAST, k); wr32(m->g + BK_NUM, k < (u32)m->b->frames ? k + 1 : 1); }
    else if (IS("Goto")) {      /* only ever back to the start (a movie that repeats): the time goes on without a gap */
        u32 k = a1 ? a1 : 1; if (k > (u32)m->b->frames) k = (u32)m->b->frames;
        if (m->t0) m->t0 += (u64)((int64_t)(((double)rd32(m->g + BK_NUM) - (k - 1)) * mad2_movie_dt(m) * 1e9));
        wr32(m->g + BK_NUM, k); m->have = -1; m->pos = 0; m->b->s.first = 1;
    }
    else return 0;
#undef IS
    c->eax = r; return 1;
}
#endif
