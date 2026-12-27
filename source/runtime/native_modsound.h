/* Sounds of mods (sound.load, sound.play in native_lua.h): .wav files, 8 or 16 bit, played by the mixer of the first game's shuffleboard (native_mad1shuffle.h) over the game's own sound, as loud as its effects are set. */
#ifndef NATIVE_MODSOUND_H
#define NATIVE_MODSOUND_H
#define MS_MAX 32
static struct { char path[1400]; s16 *d; u32 len, rate; } ms_s[MS_MAX]; static int ms_n;
static int mad2_ms_load(const char *path) {          /* 1.. or 0 */
    for (int i = 0; i < ms_n; i++) if (!strcmp(ms_s[i].path, path)) return i + 1;
    if (ms_n >= MS_MAX) return 0;
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    u8 h[24]; u32 rate = 0, ch = 0, bits = 0, len = 0; u8 *raw = NULL;
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4)) while (fread(h, 1, 8, f) == 8) {
        u32 z; memcpy(&z, h + 4, 4);
        if (!memcmp(h, "fmt ", 4) && z >= 16) { if (fread(h, 1, 16, f) != 16) break; u16 t, c, b; memcpy(&t, h, 2); memcpy(&c, h + 2, 2); memcpy(&rate, h + 4, 4); memcpy(&b, h + 14, 2); if (t == 1 || t == 0xfffe) ch = c, bits = b; fseek(f, (long)(z - 16 + (z & 1)), SEEK_CUR); }
        else if (!memcmp(h, "data", 4)) { if (z > 40000000u) z = 40000000u; raw = malloc(z + 4); len = raw ? (u32)fread(raw, 1, z, f) : 0; break; }
        else if (fseek(f, (long)(z + (z & 1)), SEEK_CUR)) break;
    }
    fclose(f); u32 fr = ch * bits / 8, n = fr ? len / fr : 0;
    if (!raw || !n || ch > 8 || (bits != 8 && bits != 16) || rate < 4000 || rate > 192000) { free(raw); return 0; }
    s16 *d = malloc((n + 1) * sizeof *d); if (!d) { free(raw); return 0; }
    for (u32 i = 0; i < n; i++) { int v = 0; for (u32 c = 0; c < ch; c++) if (bits == 8) v += (raw[i * ch + c] - 128) * 256; else { s16 x; memcpy(&x, raw + (i * ch + c) * 2, 2); v += x; } d[i] = (s16)(v / (int)ch); }
    free(raw); snprintf(ms_s[ms_n].path, sizeof ms_s[0].path, "%s", path); ms_s[ms_n].d = d; ms_s[ms_n].len = n; ms_s[ms_n].rate = rate; return ++ms_n;
}
static void mad2_ms_play(int h, float vol) {
    if (h < 1 || h > ms_n || vol <= 0) return; if (vol > 1) vol = 1;
    mad2_sb_volumes(); pthread_mutex_lock(&sb_mu); int k = 0; while (k < 11 && sb_v[k].d) k++;
    sb_v[k] = (struct sb_voice){ ms_s[h - 1].d, ms_s[h - 1].len, 0, ms_s[h - 1].rate, vol, vol, 0, 0, 0 }; g_sink_extra = 1; pthread_mutex_unlock(&sb_mu);
}
#endif
