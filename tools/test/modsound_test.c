/* Headless tests for native_modsound.h: WAV/OGG decoding, caching, voice
 * status, duck flag, stop/release and wall-clock finish.  Includes the real
 * native_modsound.h and stb_vorbis.c with tiny mixer stubs.
 *
 * cc -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections \
 *    tools/test/modsound_test.c -o /tmp/opencode/modsound_test -lm -lpthread
 */
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include <pthread.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int16_t s16;

#include "../../source/runtime/third_party/stb/stb_vorbis.c"

/* Minimal shuffleboard voice table / mixer stubs matching native_mad1shuffle.h. */
struct sb_voice { const s16 *d; u32 len; double pos, step; float vol, want, fade; int loop, music; int ms; double ms_start, ms_dur; int duck; };
static struct sb_voice sb_v[12];
static pthread_mutex_t sb_mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_sink_extra;
static void mad2_sb_volumes(void) {}

#include "../../source/runtime/native_modsound.h"

static int failures;
static void check(int cond, const char *what) {
    if (!cond) { failures++; fprintf(stderr, "FAIL: %s\n", what); }
}
static void near(double got, double want, double eps, const char *what) {
    if (!(fabs(got - want) <= eps)) { failures++; fprintf(stderr, "FAIL: %s (got %g, want %g)\n", what, got, want); }
}

static void put16(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)((v >> 8) & 255), f); }
static void put32(FILE *f, unsigned v) { put16(f, v & 0xffff); put16(f, (v >> 16) & 0xffff); }
static int write_wav(const char *path, int rate, int ch, int bits, int format, const void *data, int frames, int junk) {
    FILE *f = fopen(path, "wb"); if (!f) return 0;
    unsigned datalen = (unsigned)frames * (unsigned)ch * (unsigned)(bits / 8);
    fwrite("RIFF", 1, 4, f); put32(f, 36 + datalen + (junk ? 12 : 0)); fwrite("WAVE", 1, 4, f);
    if (junk) { fwrite("JUNK", 1, 4, f); put32(f, 5); fwrite("abcde", 1, 5, f); fputc(0, f); }
    fwrite("fmt ", 1, 4, f); put32(f, 16); put16(f, (unsigned)format); put16(f, (unsigned)ch); put32(f, (unsigned)rate);
    put32(f, (unsigned)(rate * ch * bits / 8)); put16(f, (unsigned)(ch * bits / 8)); put16(f, (unsigned)bits);
    fwrite("data", 1, 4, f); put32(f, datalen); fwrite(data, 1, datalen, f);
    fclose(f); return 1;
}

/* Synthetic stereo 0.2 s 440 Hz Ogg Vorbis fixture (generated with ffmpeg/lavfi; public-domain test tone). */
static const char ogg_b64[] =
    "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"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAEAAAECAAwBAgIVQaMiKACBOAMDgOJYFAACOZWkWAAA4lmVZ"
    "AABgWZYoAgCAZVmiCAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAgAABgwAEAIMCEMlBoyEoAIAoAwKAYmgewLIBlATQNoGkAzwN4HkAUAYAAAIACBwCAABs0JRYHKDRkJQAQBQBgUBTL"
    "sizPg6ZpmudB0zTN86BpnieK0DTPE0V4oueZJjzP80wTpimKpglE0TQFAAAUOAAABNigKbE4QKEhKwGAkAAAg+JYlqZ5nueJ"
    "ommqKjTN80RRFE3TVFUVluV5oiiKpqmqqgpN8zxRFEXTVFXXhaZ5niiKommqquvC80TRNE1TVV3XdeF5omiapqmqruvKEEVR"
    "NE3TVFXXlWVgmqZpmqrqurIMRNE0VdV1ZVmWgSiapqq6rizLNjBNU1VV15Vl2QaYpqq6rizbNkBVXVeWZdm2Aarquq4s27oN"
    "cF3XlWXZtnUArivLtmzbAgAADhwAAAKMoJOMKouw0YQLD0ChISsCgCgAAMAYpRRTyjBGpaRUGsaklFRKJSWllFKpIKTWUggV"
    "lNRaCiWjlFJqsVVQUiktxkpCKiW1WAAA2IEDANiBhVBoyEoAIA8AACBGKcacc05KyZhzDkIopVTMOeegk1Iy5hyEEEopGXMO"
    "QgellM5BCCGElFLnIIQQSkkphBBCCCWlVFIIIZSQUiqplBBKSSmlFEIIpRQAAFTgAAAQYKPI5gQjQYWGrAQAUgEADI6jaZqm"
    "WZ5nmpZkeZ7neZ4nmqZmWZ7neZ7neabJ8zxP9ERRNE2T6HmeKHqeKJomV/U8URRF01RNrux5oimKqqq68DzPM0VXdm14niea"
    "puvKNmRZFFUVG2zbNF3VtW0bqKos27JtA1eWXdm2bQEA4AkOAEAFNqyOcFI0FlhoyEoAIAMAADAEIcaYUowxhBhjSjHGlBIA"
    "ADDgAAAQYEIZKDRkRQAQBQAAOOecc84555xzzjnnnHPOOeecc84xxhhjjDHGGGOMMcYYY4wxxhhjjDHGGGOMMcYYY4wJANiJ"
    "cADYibAQCg1ZCQCEAwAACCEEKZVSSiklU0opKaWUUkopmVJKSSillFJKKRlzUEoppZRSSumYlBJKKaWUUkoppZRSSimllFJK"
    "KaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSiml"
    "lFJKKaWUUkoppZQCAEweHACgEmycYSXprHA0uNCQlQBAbgAAgBBzjkEIraXWSkmttdRaBx2DUlIqqZVWWmuppdA5KKGD0lpK"
    "LZXUUmsdhFBSSy2llFpLqbWUQuggpBBKSCmlllJprYWWSkoptdZSSq201koJJZQSQiillZRCSiWlVEoJoZQQSkollVRSKiml"
    "EkoJJYQUQiolpVJSSR2kVEJJqaRUSkkllJJCKSGVUkoqKYVUUikplVJCKSmlUEopJZVSQimplFJKKKmUUlJKpZRSUkkllVJC"
    "SqWUlEoppZRSUgqllFRSKSWFkkoqJZRSUkmllFJSKimVklIJoZRSSkihlJJSKaWklEoIpaRSSikppVJKSimUUkoooaSSSkmp"
    "pJRSKqmUElIqKaWUUkqppFJKSaWkUEopAADowAEAIMCISgux04wrj8ARhQwTUAAAIAgAMBAhM4FAARQYyACAA4QEKQCgsMBQ"
    "utAFIUSQLoIsHrhw4sYTN5zQoQ0AMBAhMwFCMURIyAaACYoK6QBgcYFRutAFIUSQLoIsHrhw4sYTN5zQoQUEAAAAAMAHAD4A"
    "ABIMICAimrkMjQ2ODo8PkBCRERIAAEAAAQAAAAAAAAAABE9nZ1MABDoRAAAAAAAAcDbI8QIAAACQBU0pCiclJCQjJSIkJCwu"
    "UW5vUgDKo3CJcnuTAlAeBWOQWakKAAAAAAAAIDQiNwsFiNFkNCg+V8lOVgDJ1+BzlexkBZB8DRgQAAAAAAAAICQACOmZNoMM"
    "kwEAPlfJTukAkg/C5yrZKR1A8kFgQAAAAAAAAIAUIwASSekNyREAPlfJTqkAkk+Az1WyUyqA5BOAAQEAAAAAAAAUBACkbyqR"
    "SAEAPlfJTpsAJK/B5yrZaROA5DVgQAAAAAAAAIAsACApJjKMAAA+V8lOVgDJx+BzlexkBZB8DBgQAAAAAAAAIBYAgJg+GZlh"
    "umQAPlfJjlcAyRfgc5XseAWQfAHYEA00UAYAAAAAAABIuZUAAD5XyY5XAMkX4HOV7HgFkHwBGBAAAAAAAAAg5AiAkB6JmP4U"
    "ADpXYSdoAPGJ0LkKO0EDiE8EtpDFBgsAAAAAAACANuXmDMA+GxJL6s4VgVOOIpJYUneuCJxyFBH9egEAgAAAAICmt9umv1FN"
    "pYA04zQOpSkm";

static int b64v(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}
static u8 *b64decode(const char *s, size_t *outn) {
    size_t cap = strlen(s) * 3 / 4 + 4, n = 0; u8 *out = (u8 *)malloc(cap); if (!out) return NULL;
    int val = 0, bits = 0;
    for (; *s; s++) {
        if (*s == '=') break;
        int v = b64v((unsigned char)*s); if (v < 0) continue;
        val = (val << 6) | v; bits += 6;
        if (bits >= 8) { bits -= 8; out[n++] = (u8)((val >> bits) & 255); }
    }
    *outn = n; return out;
}

int main(void) {
    char dir[] = "/tmp/opencode/modsound-XXXXXX";
    if (!mkdtemp(dir)) { fprintf(stderr, "mkdtemp failed\n"); return 2; }
    char path[512], path2[512];

    /* ---- WAV decoding and channel averaging ---- */
    snprintf(path, sizeof path, "%s/mono16.wav", dir);
    s16 mono16[4] = { 1000, -1000, 2000, -2000 };
    check(write_wav(path, 8000, 1, 16, 1, mono16, 4, 1), "write mono16 wav");
    int h = mad2_ms_load(path);
    check(h > 0, "load 16-bit mono wav with JUNK chunk");
    if (h > 0) {
        check(ms_s[h - 1].rate == 8000, "wav sample rate");
        check(ms_s[h - 1].len == 4, "wav frame count");
        check(ms_s[h - 1].d[0] == 1000 && ms_s[h - 1].d[1] == -1000 && ms_s[h - 1].d[2] == 2000 && ms_s[h - 1].d[3] == -2000, "wav pcm values");
        near(mad2_ms_duration(h), 4.0 / 8000.0, 1e-9, "wav duration");
    }
    check(mad2_ms_load(path) == h, "same path returns same handle");

    snprintf(path2, sizeof path2, "%s/stereo8.wav", dir);
    u8 s8[8] = { 255, 255, 0, 0, 200, 200, 50, 50 };
    check(write_wav(path2, 11025, 2, 8, 1, s8, 4, 0), "write stereo8 wav");
    int h8 = mad2_ms_load(path2);
    check(h8 > 0, "load 8-bit stereo wav");
    if (h8 > 0) {
        check(ms_s[h8 - 1].rate == 11025 && ms_s[h8 - 1].len == 4, "stereo 8-bit rate/len");
        check(ms_s[h8 - 1].d[0] == 32512 && ms_s[h8 - 1].d[1] == -32768 && ms_s[h8 - 1].d[2] == 18432 && ms_s[h8 - 1].d[3] == -19968, "8-bit stereo averaging");
    }

    snprintf(path, sizeof path, "%s/stereo16.wav", dir);
    s16 st16[4] = { 1000, -1000, 3000, 1000 };
    check(write_wav(path, 16000, 2, 16, 1, st16, 2, 0), "write stereo16 wav");
    int h16 = mad2_ms_load(path);
    check(h16 > 0, "load 16-bit stereo wav");
    if (h16 > 0) check(ms_s[h16 - 1].d[0] == 0 && ms_s[h16 - 1].d[1] == 2000, "16-bit stereo averaging");

    /* Unsupported / malformed files fail cleanly. */
    snprintf(path, sizeof path, "%s/float.wav", dir);
    check(write_wav(path, 8000, 1, 16, 3, mono16, 4, 0), "write float-tag wav");
    check(mad2_ms_load(path) == 0, "unsupported WAV format tag rejected");
    snprintf(path, sizeof path, "%s/bits24.wav", dir);
    check(write_wav(path, 8000, 1, 24, 1, mono16, 2, 0), "write 24-bit wav");
    check(mad2_ms_load(path) == 0, "24-bit WAV rejected");
    snprintf(path, sizeof path, "%s/empty.wav", dir);
    FILE *f = fopen(path, "wb"); fclose(f);
    check(mad2_ms_load(path) == 0, "empty file rejected");
    snprintf(path, sizeof path, "%s/garbage.ogg", dir);
    f = fopen(path, "wb"); fwrite("OggSnot really vorbis", 1, 21, f); fclose(f);
    check(mad2_ms_load(path) == 0, "corrupt OGG rejected");
    check(mad2_ms_load("/tmp/opencode/definitely-missing-clip.wav") == 0, "missing file rejected");
    check(mad2_ms_duration(0) == 0 && mad2_ms_duration(-1) == 0 && mad2_ms_duration(999) == 0, "invalid duration handle 0");

    /* ---- Ogg Vorbis decoding ---- */
    size_t oggn = 0; u8 *ogg = b64decode(ogg_b64, &oggn);
    check(ogg && oggn > 100, "decode OGG fixture base64");
    snprintf(path, sizeof path, "%s/tone.ogg", dir);
    f = fopen(path, "wb"); if (f && ogg) { fwrite(ogg, 1, oggn, f); fclose(f); }
    free(ogg);
    int ho = mad2_ms_load(path);
    check(ho > 0, "load stereo OGG Vorbis");
    if (ho > 0) {
        check(ms_s[ho - 1].rate == 22050, "OGG sample rate");
        check(ms_s[ho - 1].len > 4000 && ms_s[ho - 1].len < 4800, "OGG decoded frame count");
        near(mad2_ms_duration(ho), 0.2, 0.05, "OGG duration");
        int nonzero = 0;
        for (u32 i = 0; i < ms_s[ho - 1].len; i++) if (ms_s[ho - 1].d[i] != 0) nonzero++;
        check(nonzero > ms_s[ho - 1].len / 2, "OGG decoded non-silent samples");
        check(mad2_ms_unload(ho) == 1, "unload idle OGG");
        check(mad2_ms_duration(ho) == 0, "duration cleared after unload");
    }

    /* ---- playback voice status, duck flag, stop and unload protection ---- */
    snprintf(path, sizeof path, "%s/long.wav", dir);
    s16 longdata[8000]; for (int i = 0; i < 8000; i++) longdata[i] = (s16)(i & 255);
    check(write_wav(path, 8000, 1, 16, 1, longdata, 8000, 0), "write long wav");
    int hl = mad2_ms_load(path);
    check(hl > 0, "load long wav");
    g_sink_extra = 0;
    int id = mad2_ms_play(hl, 2.0f, 1);
    check(id > 0, "play returns voice id");
    check(g_sink_extra == 1, "play marks sink extra");
    int slot = -1;
    for (int k = 0; k < 12; k++) if (sb_v[k].d == ms_s[hl - 1].d && sb_v[k].ms == id) slot = k;
    check(slot >= 0, "voice recorded in shuffleboard table");
    if (slot >= 0) {
        check(sb_v[slot].duck == 1, "duck flag set");
        near(sb_v[slot].vol, 1.0, 1e-6, "volume clamped to 1");
        check(sb_v[slot].loop == 0 && sb_v[slot].music == 0, "podcast voice is one-shot sfx");
    }
    check(mad2_ms_playing(id) == 1, "voice is playing");
    check(mad2_ms_unload(hl) == 0, "cannot unload while playing");
    check(mad2_ms_stop(id) == 1, "stop active voice");
    check(mad2_ms_stop(id) == 0, "second stop returns false");
    check(mad2_ms_playing(id) == 0, "stopped voice not playing");
    check(mad2_ms_unload(hl) == 1, "unload after stop");
    check(mad2_ms_play(hl, 1.0f, 0) == 0, "unloaded handle cannot play");
    check(mad2_ms_play(-5, 1.0f, 0) == 0 && mad2_ms_play(9999, 1.0f, 0) == 0, "invalid handle cannot play");

    snprintf(path, sizeof path, "%s/duckless.wav", dir);
    check(write_wav(path, 8000, 1, 16, 1, longdata, 8000, 0), "write duckless wav");
    int hd = mad2_ms_load(path);
    int idd = mad2_ms_play(hd, 0.25f, 0);
    check(idd > 0, "play without duck");
    for (int k = 0; k < 12; k++) if (sb_v[k].d == ms_s[hd - 1].d && sb_v[k].ms == idd) check(sb_v[k].duck == 0, "duck flag clear when not requested");
    check(mad2_ms_play(hd, 0.0f, 0) == 0, "zero volume refused");
    check(mad2_ms_play(hd, -1.0f, 0) == 0, "negative volume refused");
    check(mad2_ms_stop(idd) == 1, "stop duckless voice");
    check(mad2_ms_unload(hd) == 1, "unload duckless");

    /* Up to 11 voices, the 12th is refused. */
    int hpill = mad2_ms_load(path);
    check(hpill > 0, "load clip for voice pool");
    int ids[11];
    for (int i = 0; i < 11; i++) { ids[i] = mad2_ms_play(hpill, 0.1f, 0); check(ids[i] > 0, "play fills voice pool"); }
    check(mad2_ms_play(hpill, 0.1f, 0) == 0, "twelfth voice refused");
    for (int i = 0; i < 11; i++) check(mad2_ms_stop(ids[i]) == 1, "stop pooled voice");
    check(mad2_ms_unload(hpill) == 1, "unload pooled clip");

    /* ---- wall-clock finish when the audio mixer is not running ---- */
    snprintf(path, sizeof path, "%s/short.wav", dir);
    s16 shortdata[240]; for (int i = 0; i < 240; i++) shortdata[i] = (s16)(i * 100);
    check(write_wav(path, 8000, 1, 16, 1, shortdata, 240, 0), "write 30ms wav");
    int hs = mad2_ms_load(path);
    check(hs > 0, "load short wav");
    int sid = mad2_ms_play(hs, 1.0f, 0);
    check(sid > 0, "play short wav");
    check(mad2_ms_playing(sid) == 1, "short voice playing immediately");
    usleep(120000);
    check(mad2_ms_playing(sid) == 1, "short voice still playing at 120 ms");
    usleep(240000);
    check(mad2_ms_playing(sid) == 0, "short voice finished by wall clock after ~360 ms");
    check(mad2_ms_unload(hs) == 1, "unload short wav after finish");

    sid = mad2_ms_play(hs, 1.0f, 0); /* unloaded: refused */
    check(sid == 0, "unloaded short wav refused");
    hs = mad2_ms_load(path);
    sid = mad2_ms_play(hs, 1.0f, 0);
    check(sid > 0, "replay short wav");
    usleep(360000);
    check(mad2_ms_unload(hs) == 1, "unload reaps a wall-clock-finished voice");

    /* ---- cache size: 32 entries, freed slots reused ---- */
    for (int k = 0; k < 12; k++) if (sb_v[k].d && sb_v[k].ms > 0) mad2_ms_stop(sb_v[k].ms);
    for (int i = 0; i < ms_n; i++) if (ms_s[i].d) mad2_ms_unload(i + 1);
    int handles[33];
    for (int i = 0; i < 33; i++) {
        snprintf(path, sizeof path, "%s/cache%02d.wav", dir, i);
        check(write_wav(path, 8000, 1, 16, 1, mono16, 4, 0), "write cache wav");
        handles[i] = mad2_ms_load(path);
        if (i < 32) check(handles[i] > 0, "cache accepts 32 clips");
        else check(handles[i] == 0, "cache refuses 33rd clip");
    }
    check(mad2_ms_unload(handles[0]) == 1, "unload first cached clip");
    check(mad2_ms_unload(handles[1]) == 1, "unload second cached clip");
    snprintf(path, sizeof path, "%s/cache32.wav", dir);
    int he = mad2_ms_load(path);
    check(he > 0, "freed cache slot reused");
    check(mad2_ms_unload(he) == 1, "unload reused slot");

    char rm[600]; snprintf(rm, sizeof rm, "rm -rf '%s'", dir); if (system(rm) != 0) {}
    if (failures) { fprintf(stderr, "%d modsound check(s) failed\n", failures); return 1; }
    printf("modsound checks passed\n");
    return 0;
}
