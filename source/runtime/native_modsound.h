/* Sounds of mods (sound.* in native_lua.h): WAV (8/16 bit PCM) and Ogg Vorbis files, played by the mixer of the first
 * game's shuffleboard (native_mad1shuffle.h) over the game's own sound, at the effects volume. A voice may duck the
 * game's own audio (PodcastBreak) and can be queried/stopped while it plays. */
#ifndef NATIVE_MODSOUND_H
#define NATIVE_MODSOUND_H
#include <time.h>
#define MS_MAX 32
#define MS_MAX_FRAMES (32u * 1024u * 1024u)      /* decoded mono samples per file, about 11 min at 48 kHz */
#define MS_MAX_CACHED_FRAMES (64u * 1024u * 1024u) /* about 128 MB of decoded mono data across all cached sounds */
static struct { char path[1400]; s16 *d; u32 len, rate; } ms_s[MS_MAX]; static int ms_n; static int ms_seq;
static int mad2_ms_slot(const char *path) {
    for (int i = 0; i < ms_n; i++) if (ms_s[i].d && !strcmp(ms_s[i].path, path)) return i;
    return -1;
}
static int mad2_ms_read_ogg(const u8 *mem, size_t n, s16 **out, u32 *olen, u32 *orate) {
    if (n > (64u << 20)) return 0;
    int err = 0; stb_vorbis *v = stb_vorbis_open_memory(mem, (int)n, &err, NULL); if (!v) return 0;
    stb_vorbis_info in = stb_vorbis_get_info(v);
    int ch = in.channels; u32 rate = in.sample_rate;
    if (ch < 1 || ch > 8 || rate < 4000 || rate > 192000) { stb_vorbis_close(v); return 0; }
    s16 *d = NULL; u32 len = 0, cap = 0; short tmp[4096];
    for (;;) {
        int frames = stb_vorbis_get_samples_short_interleaved(v, ch, tmp, (4096 / ch) * ch);
        if (frames <= 0) break;
        if (len + (u32)frames > MS_MAX_FRAMES) { free(d); stb_vorbis_close(v); return 0; }
        if (len + (u32)frames > cap) {
            u32 nc = cap ? cap : 32768; while (nc < len + (u32)frames) nc = nc > MS_MAX_FRAMES / 2 ? MS_MAX_FRAMES : nc * 2;
            s16 *nd = (s16 *)realloc(d, (size_t)nc * sizeof *nd); if (!nd) { free(d); stb_vorbis_close(v); return 0; }
            d = nd; cap = nc;
        }
        for (int i = 0; i < frames; i++) { int sum = 0; for (int c = 0; c < ch; c++) sum += tmp[i * ch + c]; d[len + (u32)i] = (s16)(sum / ch); }
        len += (u32)frames;
    }
    stb_vorbis_close(v);
    if (!len) { free(d); return 0; }
    *out = d; *olen = len; *orate = rate; return 1;
}
static int mad2_ms_read_wav(FILE *f, s16 **out, u32 *olen, u32 *orate) {
    u8 h[24]; u32 rate = 0, ch = 0, bits = 0, len = 0; u8 *raw = NULL;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return 0;
    while (fread(h, 1, 8, f) == 8) {
        u32 z; memcpy(&z, h + 4, 4);
        if (!memcmp(h, "fmt ", 4) && z >= 16) { if (fread(h, 1, 16, f) != 16) break; u16 t, c, b; memcpy(&t, h, 2); memcpy(&c, h + 2, 2); memcpy(&rate, h + 4, 4); memcpy(&b, h + 14, 2); if (t == 1 || t == 0xfffe) ch = c, bits = b; fseek(f, (long)(z - 16 + (z & 1)), SEEK_CUR); }
        else if (!memcmp(h, "data", 4)) { if (z > 40000000u) z = 40000000u; raw = malloc(z + 4); len = raw ? (u32)fread(raw, 1, z, f) : 0; break; }
        else if (fseek(f, (long)(z + (z & 1)), SEEK_CUR)) break;
    }
    u32 fr = ch * bits / 8, n = fr ? len / fr : 0;
    if (!raw || !n || ch > 8 || (bits != 8 && bits != 16) || rate < 4000 || rate > 192000 || n > MS_MAX_FRAMES) { free(raw); return 0; }
    s16 *d = malloc((n + 1) * sizeof *d); if (!d) { free(raw); return 0; }
    for (u32 i = 0; i < n; i++) { int v = 0; for (u32 c = 0; c < ch; c++) if (bits == 8) v += (raw[i * ch + c] - 128) * 256; else { s16 x; memcpy(&x, raw + (i * ch + c) * 2, 2); v += x; } d[i] = (s16)(v / (int)ch); }
    free(raw); *out = d; *olen = n; *orate = rate; return 1;
}
static int mad2_ms_load(const char *path) {          /* 1.. or 0 */
    int have = mad2_ms_slot(path); if (have >= 0) return have + 1;
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    s16 *d = NULL; u32 len = 0, rate = 0; int ok = 0;
    u8 magic[4]; if (fread(magic, 1, 4, f) == 4) {
        rewind(f);
        if (!memcmp(magic, "RIFF", 4)) ok = mad2_ms_read_wav(f, &d, &len, &rate);
        else if (!memcmp(magic, "OggS", 4)) {
            fseek(f, 0, SEEK_END); long sz = ftell(f); rewind(f);
            if (sz > 12 && sz <= (64l << 20)) {
                u8 *buf = (u8 *)malloc((size_t)sz);
                if (buf && fread(buf, 1, (size_t)sz, f) == (size_t)sz) ok = mad2_ms_read_ogg(buf, (size_t)sz, &d, &len, &rate);
                free(buf);
            }
        }
    }
    fclose(f); if (!ok) return 0;
    u64 cached = len; for (int i = 0; i < ms_n; i++) if (ms_s[i].d) cached += ms_s[i].len;
    if (cached > MS_MAX_CACHED_FRAMES) { free(d); return 0; }
    int slot = -1; for (int i = 0; i < ms_n; i++) if (!ms_s[i].d) { slot = i; break; }
    if (slot < 0) { if (ms_n >= MS_MAX) { free(d); return 0; } slot = ms_n++; }
    snprintf(ms_s[slot].path, sizeof ms_s[0].path, "%s", path); ms_s[slot].d = d; ms_s[slot].len = len; ms_s[slot].rate = rate;
    return slot + 1;
}
static double mad2_ms_duration(int h) { return (h >= 1 && h <= ms_n && ms_s[h - 1].d && ms_s[h - 1].rate) ? (double)ms_s[h - 1].len / (double)ms_s[h - 1].rate : 0.0; }
static double mad2_ms_now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6; }
static int mad2_ms_play(int h, float vol, int duck) {
    if (h < 1 || h > ms_n || !ms_s[h - 1].d || vol <= 0) return 0; if (vol > 1) vol = 1;
    mad2_sb_volumes(); pthread_mutex_lock(&sb_mu); int k = 0; while (k < 11 && sb_v[k].d) k++;
    if (k >= 11) { pthread_mutex_unlock(&sb_mu); return 0; }
    int id = ++ms_seq; if (id <= 0) { ms_seq = 1; id = 1; }
    sb_v[k] = (struct sb_voice){ ms_s[h - 1].d, ms_s[h - 1].len, 0, ms_s[h - 1].rate, vol, vol, 0, 0, 0, id, mad2_ms_now_ms(), (double)ms_s[h - 1].len / (double)ms_s[h - 1].rate, duck ? 1 : 0 };
    g_sink_extra = 1; pthread_mutex_unlock(&sb_mu); return id;
}
/* A voice normally clears itself at the end of the clip in the mixer; the wall-clock limit also lets a status query or
 * cleanup finish the voice when no audio device is mixing (headless runs, suspended audio, a failed device open). */
static void mad2_ms_reap_locked(double now) {
    for (int k = 0; k < 12; k++) {
        struct sb_voice *v = &sb_v[k];
        if (v->d && v->ms > 0 && now >= v->ms_start + v->ms_dur * 1000.0 + 250.0) { v->d = NULL; v->want = 0; }
    }
}
static int mad2_ms_playing(int id) {
    if (id <= 0) return 0; int playing = 0; pthread_mutex_lock(&sb_mu); double now = mad2_ms_now_ms();
    mad2_ms_reap_locked(now);
    for (int k = 0; k < 12; k++) if (sb_v[k].d && sb_v[k].ms == id) playing = 1;
    pthread_mutex_unlock(&sb_mu); return playing;
}
static int mad2_ms_stop(int id) {
    if (id <= 0) return 0; int found = 0; pthread_mutex_lock(&sb_mu);
    for (int k = 0; k < 12; k++) if (sb_v[k].d && sb_v[k].ms == id) { sb_v[k].d = NULL; sb_v[k].want = 0; found = 1; }
    pthread_mutex_unlock(&sb_mu); return found;
}
static int mad2_ms_unload(int h) {
    if (h < 1 || h > ms_n || !ms_s[h - 1].d) return 0;
    pthread_mutex_lock(&sb_mu); mad2_ms_reap_locked(mad2_ms_now_ms());
    for (int k = 0; k < 12; k++) if (sb_v[k].d == ms_s[h - 1].d) { pthread_mutex_unlock(&sb_mu); return 0; }
    free(ms_s[h - 1].d); ms_s[h - 1].d = NULL; ms_s[h - 1].len = 0; ms_s[h - 1].rate = 0; ms_s[h - 1].path[0] = 0;
    pthread_mutex_unlock(&sb_mu); return 1;
}
#endif
