/* Shuffleboard of the first game (level built by the launcher from the player's own copy, launcher/shuffle.go; runs on top of native_mad1level.h). */
#ifndef MAD2_NATIVE_MAD1SHUFFLE_H
#define MAD2_NATIVE_MAD1SHUFFLE_H
#include "native_mad1shuffle_rules.h"
#include "native_mad1shuffle_cpu.h"
enum { SB_TUBE_BLUE, SB_TUBE_RED, SB_TURTLE_BLUE, SB_TURTLE_RED, SB_ICE_BLUE, SB_ICE_RED, SB_POINTER, SB_CLAW, SB_BEAR, SB_TIKI, SB_EEL, SB_PARTS };
#define SB_FIG 18
static struct { int on, nk; double seek; int tries; float part[SB_PARTS][3], tag[SB_FIG][3], org[3][3]; u32 at[SB_FIG], block[SB_FIG], cam[8]; int nc; } mad2_sb;
extern int mad2_sb_level;                              /* 1 = the level that is loaded is the shuffleboard */
static void mad2_sb_line(const char *s);
static void mad2_sb_openreset(void);
static void mad2_sb_open(const char *area) {
    memset(&mad2_sb, 0, sizeof mad2_sb); mad2_sb_openreset(); FILE *f = fopen(area, "r"); if (!f) return;
    char s[300]; float v[6];
    while (fgets(s, sizeof s, f)) {
        mad2_sb_line(s); int m = sscanf(s + 1, "%f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5), k = (int)v[0];
        if (m < 3 || k < 0) continue;
        if (s[0] == 'K' && k < SB_FIG) { memcpy(mad2_sb.tag[k], v + 1, 12); if (k >= mad2_sb.nk) mad2_sb.nk = k + 1; }
        if (s[0] == 'M' && k < SB_PARTS) memcpy(mad2_sb.part[k], v + 1, 12);
        if (s[0] == 'B' && k < 3) { memcpy(mad2_sb.org[k], v + 1, 12); mad2_sb.on = 1; }
    }
    fclose(f); mad2_sb_level = mad2_sb.on; if (mad2_sb.on) fprintf(stderr, "mad1shuffle: %d figures\n", mad2_sb.nk);
}
/* the figures lie where the launcher put them; the level is in one of the game's large pools */
static void mad2_sb_find(void) {
    /* the ones found before stay: they are moved away from the place this looks at, so a second search never found them again and those pucks stayed invisible */
    int left = 0; mad2_sb.nc = 0; for (int k = 0; k < mad2_sb.nk; k++) left += !mad2_sb.at[k];
    for (u32 b = 0x80000000u; b + 16 < g_heap_top && (rd32(b) == GUEST_HEAP_MAGIC || rd32(b) == GUEST_HEAP_DEAD); ) {
        u32 n = rd32(b + 4), z = b + GUEST_HDR + (rd32(b + 8) ? rd32(b + 8) : (n + 15) & ~15u);
        if (rd32(b) == GUEST_HEAP_MAGIC && n >= 0x100000u)
            for (u32 q = b + GUEST_HDR, e = q + n - 0x170; q < e; q += 4)
                if (rd32(q + 0x5c) == 0x3f800000u && rd32(q + 0x9c) == 0x3f800000u) for (int k = 0; k < mad2_sb.nk; k++)
                    if (!mad2_sb.at[k] && mad2_mg_near(q + 0x50, mad2_sb.tag[k]) && mad2_mg_near(q + 0x90, mad2_sb.tag[k])) {
                        if (getenv("MAD2_SB_AUTO")) fprintf(stderr, "mad1shuffle: figure %d at %08x: %08x %08x, model %08x, body %08x, block %08x + %x\n", k, q, rd32(q), rd32(q + 4), rd32(q + 0x144), rd32(q + 0x160), b, n);
                        mad2_sb.at[k] = q, mad2_sb.block[k] = b, left--;
                    }
        if (rd32(b) == GUEST_HEAP_MAGIC && n >= 0x1000000u) for (u32 q = b + GUEST_HDR, e = q + n - 0x170; q < e; q += 4) if (rd32(q) == 0x6300d450u && mad2_sb.nc < 8) mad2_sb.cam[mad2_sb.nc++] = q;
        if (z <= b) break;
        b = z;
    }
    fprintf(stderr, "mad1shuffle: %d of %d figures found, %d cameras\n", mad2_sb.nk - left, mad2_sb.nk, mad2_sb.nc);
}
/* figure k shows a part at p, turned by yaw a; part < 0 = away */
static void mad2_sb_put(int k, int part, const float *p, float a) {
    u32 q = mad2_sb.at[k]; if (!q) return;
    if (rd32(mad2_sb.block[k]) != GUEST_HEAP_MAGIC || rd32(q + 0x5c) != 0x3f800000u) { mad2_sb.at[k] = 0; return; }
    float c = cosf(a), s = sinf(a), m[16] = { c, 0, -s, 0,  0, 1, 0, 0,  s, 0, c, 0,  0, 0, 0, 1 };
    if (part < 0) { memcpy(m + 12, mad2_sb.tag[k], 12); }
    else if (part >= SB_PARTS) memcpy(m + 12, p, 12);      /* a figure with a model of its own */
    else { const float *o = mad2_sb.part[part]; m[12] = p[0] - (o[0] * c + o[2] * s); m[13] = p[1] - o[1]; m[14] = p[2] - (-o[0] * s + o[2] * c); }
    memcpy(xrc_mem + q + 0x20, m, 64); memcpy(xrc_mem + q + 0x60, m, 64);      /* its own place too: what is far away by that is not drawn */
}
static int mad2_sb_player(u32 *who, u32 *b, u32 *h, u32 *ph) {
    static const u32 ch[3] = { 0x1C, 0x20, 0x148 }; u32 top = g_heap_top - 0x400u, a = rd32(0x44000000u + 0x1A030u);
    for (int i = 0; i < 3; i++) { if (a < 0x10000u || a >= top) return 0; if (i == 2) *who = a; a = rd32(a + ch[i]); }
    if (a < 0x80000000u || a >= top) return 0;
    *b = rd32(a + 8); *h = *b >= 0x80000000u && *b < top ? rd32(*b + 0x160) : 0; *ph = *h >= 0x80000000u && *h < top ? rd32(*h + 0x54) : 0; return *ph >= 0x10000u;
}
/* the riders: doubles of the four friends, moved by the first game's animations */
static struct m1clip sb_clip[64]; static int sb_clips;
static struct { u32 comb; const struct m1clip *c, *pc; float t, pt, in; int loop, ploop; } sb_rider[4];
static const char *const sb_who[8] = { "Alex", "Marty", "Gloria", "Melman", "Big Louie", "Crocky", "Wilbur", "King Foosa" }, *const sb_voice_of[8] = { "alex", "marty", "gloria", "melman", "biglouie", "croc", "wilbur", "kingfoosa" };
/* the last four have no figure in this game: the first game's own models and animations (native_mad1riders.h, after native_mad1play.h) */
static int mad2_sr_open(void); static void mad2_sr_play(int i, const char *name, int loop, int again), mad2_sr_put(int i, const float *p, const float *ground, float yaw), mad2_sr_tick(float dt), mad2_sr_close(void); static int sr_n;
static void mad2_sb_play(int i, const char *name, int loop, int again) {
    for (int k = 0; k < sb_clips; k++) if (!strcmp(sb_clip[k].who, sb_who[i]) && !strcmp(sb_clip[k].name, name)) {
        if (sb_rider[i].c == sb_clip + k && !again) { sb_rider[i].loop = loop; return; }
        sb_rider[i].pc = sb_rider[i].c; sb_rider[i].pt = sb_rider[i].t; sb_rider[i].ploop = sb_rider[i].loop; sb_rider[i].c = sb_clip + k; sb_rider[i].t = 0; sb_rider[i].in = 0; sb_rider[i].loop = loop; return;
    }
}
static u32 sb_hide;                                    /* the skeleton of the player's own body: every bone shrunk to nothing */
int mad2_mp_pose(u32 comb, float *M, u32 bones);          /* native_mad1play.h: this game's characters in the first game's levels */
int mad2_sb_pose(u32 comb, float *M, u32 bones) {
    if (comb == sb_hide && comb) { for (u32 i = 1; i < bones; i++) for (int j = 0; j < 11; j++) M[16 * i + j] = 0; return 1; }
    if (mad2_mp_pose(comb, M, bones)) return 1;
    static const float no[3]; for (int i = 0; i < 4; i++) if (sb_rider[i].comb == comb && sb_rider[i].c && sb_rider[i].c->bones == bones) {
        if (sb_rider[i].pc && sb_rider[i].in < 1) m1_apply(sb_rider[i].pc, sb_rider[i].pt, sb_rider[i].ploop, 1, no, M);
        m1_apply(sb_rider[i].c, sb_rider[i].t, sb_rider[i].loop, sb_rider[i].pc && sb_rider[i].in < 1 ? sb_rider[i].in : 1, no, M); return 1;
    }
    return 0;
}
static void mad2_sb_riders(float dt) {
    mad2_pose_for = 1;
    for (int i = 0; i < 4; i++) {
        u32 q = 14 + i < mad2_sb.nk ? mad2_sb.at[14 + i] : 0, h = q ? rd32(q + 0x160) : 0; sb_rider[i].comb = h >= 0x80000000u && h < g_heap_top - 0x400u ? rd32(h + 0x6c) : 0;
        if (!sb_rider[i].comb || !sb_rider[i].c) continue;
        sb_rider[i].t += dt; sb_rider[i].pt += dt; sb_rider[i].in += dt / .12f; if (sb_rider[i].in >= 1) sb_rider[i].in = 1, sb_rider[i].pc = NULL;
    }
}
/* ---- sound: the first game's own (Waterhole.snd, launcher/shuffle.go), mixed in at the output; this game's sounds are off meanwhile ---- */
static volatile int g_sink_extra;          /* native_audio_sink.h */
static struct { int tried, n; struct { char name[24]; u32 rate, len; } *e; const s16 **d; } sb_s;
static struct sb_voice { const s16 *d; u32 len; double pos, step; float vol, want, fade; int loop, music; int ms; double ms_start, ms_dur; int duck; } sb_v[12]; static float sb_quiet = 1, sb_mvol = .5f, sb_evol = .5f; static volatile int sb_hush, sb_pause; static pthread_mutex_t sb_mu = PTHREAD_MUTEX_INITIALIZER;
static void mad2_sb_mix(s16 *pcm, u32 frames, u32 ch, u32 rate) {          /* on the output's thread */
    pthread_mutex_lock(&sb_mu); const float dt = 1.f / rate;
    float duck = 1.f; for (int k = 0; k < 12; k++) if (sb_v[k].d && sb_v[k].duck) { duck = .25f; break; }
    for (u32 i = 0; i < frames; i++) {
        float g = sb_hush ? 0 : 1, m = 0; sb_quiet += g > sb_quiet ? fminf(dt * 2, g - sb_quiet) : -fminf(dt * 2, sb_quiet - g);
        for (int k = 0; k < 12; k++) {
            struct sb_voice *v = sb_v + k; if (!v->d || (sb_pause && (!v->music || sb_pause == 2))) continue;
            float w = v->want * (sb_pause ? .4f : 1); if (v->fade > 0) { float s = dt / v->fade; v->vol += w > v->vol ? fminf(s, w - v->vol) : -fminf(s, v->vol - w); } else v->vol = w;
            if (v->want <= 0 && v->vol <= 0) { v->d = NULL; continue; }
            u32 a = (u32)v->pos; float f = (float)(v->pos - a); s16 p = v->d[a], q = v->d[a + 1 < v->len ? a + 1 : v->loop ? 0 : a]; m += (p + (q - p) * f) * v->vol * (v->music ? sb_mvol * duck : sb_evol);
            v->pos += v->step / rate; if (v->pos >= v->len) { if (v->loop) v->pos -= v->len; else v->d = NULL; }
        }
        for (u32 c = 0; c < ch; c++) { float x = pcm[i * ch + c] * sb_quiet * duck + m; pcm[i * ch + c] = x > 32767 ? 32767 : x < -32768 ? -32768 : (s16)x; }
    }
    int busy = sb_hush || sb_quiet < 1; for (int k = 0; k < 12; k++) busy |= sb_v[k].d != NULL;
    if (!busy) g_sink_extra = 0;
    pthread_mutex_unlock(&sb_mu);
}
static void mad2_sb_sounds(void) {
    sb_s.tried = 1; char b[1200]; snprintf(b, sizeof b, "%s/Waterhole.snd", mad2_ml_dir); FILE *f = fopen(b, "rb"); if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f), o; rewind(f); u8 *d = n > 8 && n < (64 << 20) ? malloc(n) : NULL; u32 k = 0;
    if (d && fread(d, 1, n, f) == (size_t)n && !memcmp(d, "SBSN", 4)) memcpy(&k, d + 4, 4);
    fclose(f); if (k < 1 || k > 200 || (o = 8 + 32 * (long)k) > n || !(sb_s.d = calloc(k, sizeof *sb_s.d))) { free(d); return; }
    sb_s.e = (void *)(d + 8); for (u32 i = 0; i < k; i++) { sb_s.d[i] = (const s16 *)(d + o); o += 2l * sb_s.e[i].len; if (o > n || sb_s.e[i].len < 2) break; sb_s.n = i + 1; }
    fprintf(stderr, "mad1shuffle: %d sounds\n", sb_s.n);
}
/* a sound at volume vol; loop 1 = until told otherwise (vol 0 ends it); the same looping sound is not started twice, only set to vol */
static void mad2_sb_snd(const char *name, float vol, int loop) {
    if (!sb_s.tried) mad2_sb_sounds();
    for (int i = 0; i < sb_s.n; i++) if (!strcmp(sb_s.e[i].name, name)) {
        int k = 0, music = !strncmp(name, "level", 5); pthread_mutex_lock(&sb_mu);
        if (loop) for (; k < 12; k++) if (sb_v[k].d == sb_s.d[i]) { sb_v[k].want = vol; pthread_mutex_unlock(&sb_mu); return; }
        if (vol > 0) { for (k = 0; k < 11 && sb_v[k].d; k++) {} sb_v[k] = (struct sb_voice){ sb_s.d[i], sb_s.e[i].len, 0, sb_s.e[i].rate, loop ? 0 : vol, vol, loop ? music ? 1.5f : .12f : 0, loop, music }; g_sink_extra = 1; }
        pthread_mutex_unlock(&sb_mu); return;
    }
}
static void mad2_sb_silence(void) { pthread_mutex_lock(&sb_mu); for (int k = 0; k < 12; k++) sb_v[k].want = 0, sb_v[k].fade = .3f; pthread_mutex_unlock(&sb_mu); sb_hush = 0; sb_pause = 0; }
static void mad2_sb_volumes(void) {                 /* the engine's master volumes: what the sliders in the options do */
    u32 r = rd32(0x4c00f0d8u); if (r < 0x10000u || r >= g_heap_top) return;
    float a, b; memcpy(&a, xrc_mem + r + 0x20, 4); memcpy(&b, xrc_mem + r + 0x2c, 4); if (a >= 0 && a <= 1.01f) sb_evol = a; if (b >= 0 && b <= 1.01f) sb_mvol = b * .5f;
}
/* ---- the game ---- */
static struct sb_game sb_g; static struct sb_field sb_f[3][12]; static int sb_nf[3]; static float sb_h[3][SB_NZ][9];
static struct { int ui, row, board, pts, front, who[2], shown, live, msgside; float eye[3], look[3], cut, t, msgt; char msg[40]; u16 was; double last; int cpu[2]; } sb_u = { .who = { 0, 1 }, .pts = 9 };
int mad2_sb_level, mad2_sb_own; s16 mad2_sb_stick[4][3];          /* 1 = the pad belongs to this game (native_xinput.h) / left x, left y, right x */
enum { SBU_MENU, SBU_PLAY }; enum { SBR_BOARD, SBR_POINTS, SBR_SCORING, SBR_FOE, SBR_RED, SBR_BLUE, SBR_START, SBR_ROWS };
static void mad2_sb_music(int board) { static const char *const M[3] = { "levelmusicpool", "levelmusictiki", "levelmusicice" }; for (int i = 0; i < 3; i++) mad2_sb_snd(M[i], i == board ? sb_u.ui == SBU_PLAY && sb_g.state == SBG_WIN && sb_g.t < 6.5 ? .2f : 1 : 0, 1); }
static void mad2_sb_say(int side, const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(sb_u.msg, sizeof sb_u.msg, fmt, a); va_end(a); sb_u.msgside = side; sb_u.msgt = 2.2f; }
static void mad2_sb_line(const char *s) {          /* the fields and heights of the boards */
    float v[12]; int m = sscanf(s + 1, "%f %f %f %f %f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9, v + 10), b = m > 0 ? (int)v[0] : -1; if (b < 0 || b > 2) return;
    if (s[0] == 'Z' && m == 6 && sb_nf[b] < 12) sb_f[b][sb_nf[b]++] = (struct sb_field){ (int)v[1], v[2], v[3], v[4], v[5] };
    if (s[0] == 'S' && m == 11) { int i = (int)lrintf((v[1] - SB_Z0) / SB_DZ); if (i >= 0 && i < SB_NZ) memcpy(sb_h[b][i], v + 2, 36); }
}
/* another level: no rider and no hidden body is left */
static void mad2_sb_leave(void) { if (mad2_sb_level || mad2_pose_for == 1) mad2_pose_for = 0; mad2_sb_level = 0; sb_hide = 0; for (int i = 0; i < 4; i++) sb_rider[i].comb = 0; mad2_sr_close(); }
static int sb_a_again, sb_wait; static unsigned long sb_steps;
static void mad2_sb_openreset(void) { m1_stop(0); mad2_sr_close(); sb_wait = 1; sb_steps = mad2_oob.n_calls; if (sb_clips < 0) sb_clips = 0; if (!sb_s.n) sb_s.tried = 0;  sb_a_again = 1; memset(sb_nf, 0, sizeof sb_nf); sb_u.live = sb_u.shown = 0; sb_u.last = 0; mad2_sb_own = 0; /* the level sets up its display by the size of the 2D layer */ }
static void mad2_sb_start(void) {
    int b = sb_u.board; memcpy(sb_g.f, sb_f[b], sizeof sb_g.f); sb_g.nf = sb_nf[b]; sb_g.front = sb_u.front; memcpy(sb_g.h, sb_h[b], sizeof sb_g.h); sbg_start(&sb_g, b, sb_u.pts); sbc.turn = 0; sbc.seed ^= (unsigned)time(NULL); sb_u.ui = SBU_PLAY; sb_u.cut = 1; sb_u.msgt = 0;
}
static float sb_drawn;                            /* where the puck of this toss was drawn last (MAD2_SB_LOG) */
static void mad2_sb_camput(void) {                 /* the game's own camera writes here every frame */
    for (int i = 0; i < mad2_sb.nc; i++) { float *f = (float *)(xrc_mem + mad2_sb.cam[i]); if (rd32(mad2_sb.cam[i]) != 0x6300d450u) continue; memcpy(f + 6, sb_u.eye, 12); for (int j = 0; j < 4; j++) memcpy(f + 15 + 3 * j, sb_u.look, 12); }
}
/* the camera goes to eye e, looking at l, both given from a point that moves along the lane (z = ride): what it follows takes it along at once, only the way around it is smooth */
static float sb_ride;
static void mad2_sb_cam(float ex, float ey, float ez, float lx, float ly, float lz, float ride, float dt, float speed) {
    sb_u.eye[2] += ride - sb_ride; sb_u.look[2] += ride - sb_ride; sb_ride = ride; ez += ride; lz += ride;
    const float *o = mad2_sb.org[sb_u.board], e[3] = { o[0] + ex, o[1] + ey, o[2] + ez }, l[3] = { o[0] + lx, o[1] + ly, o[2] + lz }; float k = sb_u.cut ? 1 : 1 - expf(-dt * speed); sb_u.cut = 0;
    for (int j = 0; j < 3; j++) sb_u.eye[j] += (e[j] - sb_u.eye[j]) * k, sb_u.look[j] += (l[j] - sb_u.look[j]) * k;
    mad2_sb_camput();
}
/* a figure at x, z of the lane, up meters above it */
static void mad2_sb_at(int k, int part, float x, float up, float z, float yaw) {
    const float *o = mad2_sb.org[sb_u.board]; float p[3] = { o[0] + x, o[1] + sbg_h(&sb_g, x, z) + up, o[2] + z }; mad2_sb_put(k, part, p, yaw);
}
/* the one who plays: "who" moves so, stands there (else nobody sees them) */
static int sb_used[SB_FIG];
static void mad2_sb_act(int who, const char *name, int loop, int again) { if (who < 4) mad2_sb_play(who, name, loop, again); else mad2_sr_play(who - 4, name, loop, again); }
static void mad2_sb_stand(int who, float x, float up, float z, float yaw) {
    if (who < 4) { mad2_sb_at(14 + who, SB_PARTS, x, up, z, yaw); sb_used[14 + who] = 1; return; }
    const float *o = mad2_sb.org[sb_u.board]; float h = o[1] + sbg_h(&sb_g, x, z), p[3] = { o[0] + x, h + up, o[2] + z }, g[4] = { h, 0, 1, 0 };
    if (fabsf(x) > SB_HALF || z > SB_END) g[2] = 0;          /* nothing below them */
    else { g[1] = sbg_h(&sb_g, x - .1f, z) - sbg_h(&sb_g, x + .1f, z); g[2] = .2f; float l = sqrtf(g[1] * g[1] + .04f); g[1] /= l; g[2] /= l; }
    mad2_sr_put(who - 4, p, g, yaw);
}
/* what they say: a good shot, the victory */
static void mad2_sb_voice(int who, int won) {
    char n[24]; static int last; if (won) snprintf(n, sizeof n, "victory1_%s", who == 5 ? "crocky" : who == 6 ? "wilburr" : who == 7 ? "foosa" : sb_voice_of[who]);
    else if (who > 5) snprintf(n, sizeof n, "goodshot_%s123", sb_voice_of[who]); else snprintf(n, sizeof n, "goodshot_%s%d", sb_voice_of[who], (last = (last + 1 + rand() % 2) % 3) + 1);
    mad2_sb_snd(n, 1, 0);
}
/* test: MAD2_SB_WHO="4,7": these two play. MAD2_SB_CPU="3,1": the computer plays red and blue, as well as this. MAD2_SB_AUTO="board points x:aim:power x:aim:power ..." plays by itself, the tosses again and again; ends in the winner's picture and starts anew after 6 s. MAD2_SB_LEAD=N: red begins that game with N points */
static int mad2_sb_auto(int *press) {
    static const char *e; static float t[32][3]; static int n = -1, b, pts, k; if (n < 0) { n = 0; e = getenv("MAD2_SB_AUTO"); int c = 0; if (e && sscanf(e, "%d %d%n", &b, &pts, &c) == 2) for (e += c; n < 32 && sscanf(e, "%f:%f:%f%n", t[n], t[n] + 1, t[n] + 2, &c) == 3; e += c) n++; }
    if (!n) return 0;
    if (sb_u.ui == SBU_MENU) { if (sb_u.t > 4) sb_u.board = b % 3, sb_u.pts = pts, k = 0, mad2_sb_start(), sb_g.score[0] = getenv("MAD2_SB_LEAD") ? atoi(getenv("MAD2_SB_LEAD")) : 0; return 1; }
    if (sb_u.cpu[!!sb_g.side] && sb_g.state < SBG_WIN) return 1;
    if (sb_g.state == SBG_AIM && sb_g.t > 1) { sb_g.x = t[k % n][0]; sb_g.aim = t[k % n][1]; *press = 1; }
    if (sb_g.state == SBG_POWER && sb_g.t > .4) { sb_g.state = SBG_RUN; sb_g.t = 0; sb_g.power = t[k % n][2]; k++; }
    if (sb_g.state == SBG_WIN && sb_g.t > 6) mad2_sb_start(), k = 1;
    return 1;
}
static void mad2_mad1_shuffle(void) {
    if (!mad2_sb.on || !mad2_ml.on) { if (sb_hush) mad2_sb_silence(); mad2_sb_own = 0; return; }
    /* the physics clock runs on while the level is still being loaded (the title's), and the figures may be found by then: taking over the pad and the display that early left the level
       hanging, 1 start in 5 */
    if (sb_wait) { if (mad2_oob.on && mad2_oob.n_calls - sb_steps < 20) return; sb_wait = 0; mad2_sb.seek = 0; mad2_sb.tries = 0; fprintf(stderr, "mad1shuffle: the level runs (%lu)\n", mad2_oob.n_calls - sb_steps); }
    mad2_sb_volumes();
    { static int lg = -1; if (lg < 0) lg = getenv("MAD2_SB_LOG") != NULL; if (lg && sb_u.ui == SBU_PLAY) { struct timespec q; clock_gettime(CLOCK_MONOTONIC, &q); fprintf(stderr, "sblog %.5f %.5f %d %.4f %.4f %.4f\n", q.tv_sec % 1000 + q.tv_nsec / 1e9, mad2_game_clock, sb_g.state, sb_drawn, sb_u.eye[2] - mad2_sb.org[sb_u.board][2], sb_u.eye[1]); } }
    double now = mad2_game_clock; static int still; float dt = (float)(now - sb_u.last); sb_u.last = now;
    if (dt < 0) { mad2_sb.seek = 0; mad2_sb.tries = 0; memset(mad2_sb.at, 0, sizeof mad2_sb.at); sb_u.ui = SBU_MENU; sb_u.live = 0; sb_u.t = 0; dt = 0; }          /* the level begins again */
    #define SB_KEY(k) (mad2_keysnap[k] != 0)          /* SDL's numbers: the place on the keyboard */
    u16 bt = mad2_m1_pad[0] | mad2_m1_pad[1] | mad2_m1_pad[2] | mad2_m1_pad[3]; int keys = mad2_keysnap_ready && !mad2_menu_is_open() && !mad2_env_on("MAD2_KEYBOARD_PAD"), menu = sb_u.ui == SBU_MENU;
    if (keys) {          /* WASD move, Q E and the arrows turn (in the menu they choose), Enter or space, backspace */
        if (SB_KEY(4) || (menu && SB_KEY(80))) bt |= 4;
        if (SB_KEY(7) || (menu && SB_KEY(79))) bt |= 8;
        if (SB_KEY(26) || SB_KEY(82)) bt |= 1;
        if (SB_KEY(22) || SB_KEY(81)) bt |= 2;
        if (SB_KEY(20) || SB_KEY(80)) bt |= 0x100;
        if (SB_KEY(8) || SB_KEY(79)) bt |= 0x200;
        if (SB_KEY(40) || SB_KEY(88) || SB_KEY(44)) bt |= 0x1000;
        if (SB_KEY(42)) bt |= 0x2000;
    }
    if (!menu && mad2_mirror_in_play()) bt = (u16)((bt & ~0x30cu) | (bt & 4) << 1 | (bt & 8) >> 1 | (bt & 0x100) << 1 | (bt & 0x200) >> 1);          /* the sticks are swapped already */
    u16 down = bt & (u16)~sb_u.was;
    if (mad2_paused()) { still = 9; mad2_sb_own = 0; sb_u.shown = 0; sb_u.was = 0xffff; sb_pause = 1; return; }
    static unsigned long calls; static double t_calls; if (calls != mad2_oob.n_calls || now < t_calls) calls = mad2_oob.n_calls, t_calls = now;
    if (mad2_oob.on && now - t_calls > .15) { mad2_sb_own = 0; sb_u.shown = 0; sb_u.was = 0xffff; sb_pause = 1; return; }          /* nobody walks: the level is on its way out (Exit Minigame) */
    if (dt <= 0) { if (++still > 5) mad2_sb_own = 0, sb_u.shown = 0, sb_u.was = 0xffff, sb_pause = 1; else if (sb_u.live) mad2_sb_camput(); return; }             /* pause menu */
    if (still > 5) down = 0;
    sb_u.was = bt; still = 0; if (dt > .1f) dt = .1f;
    int have = 0; for (int k = 0; k < mad2_sb.nk; k++) have += mad2_sb.at[k] != 0;
    if (have < mad2_sb.nk && mad2_sb.tries < 16 && now > mad2_sb.seek) { mad2_sb.seek = now + .25; mad2_sb.tries++; mad2_sb_find(); }
    if (!mad2_sb.at[0] || !mad2_sb.nc) return;
    if (!sb_clips) { char b[1200]; snprintf(b, sizeof b, "%s/Waterhole.anim", mad2_ml_dir); sb_clips = m1_read(b, sb_clip, 64); fprintf(stderr, "mad1shuffle: %d animations\n", sb_clips); if (sb_clips < 1) sb_clips = -1; }
    if (!sr_n) sr_n = mad2_sr_open(); const int who_n = sr_n > 0 ? 8 : 4; if (sb_u.who[0] >= who_n || sb_u.who[1] >= who_n) sb_u.who[0] = 0, sb_u.who[1] = 1;
    { static int tw = -1; const char *e = tw < 0 ? getenv("MAD2_SB_WHO") : NULL; int a, b; tw = 1; if (e && sscanf(e, "%d,%d", &a, &b) == 2 && a >= 0 && b >= 0 && a < who_n && b < who_n && a != b) sb_u.who[0] = a, sb_u.who[1] = b; }
    { static int tc; const char *e = tc ? NULL : getenv("MAD2_SB_CPU"); int a, b; tc = 1; if (e && sscanf(e, "%d,%d", &a, &b) == 2) sb_u.cpu[0] = a & 3, sb_u.cpu[1] = b & 3; }
    if (!sb_u.live) { sb_u.live = 1; sb_u.ui = SBU_MENU; sb_u.cut = 1; sb_u.t = 0; sb_u.board = getenv("MAD2_MAD1AREA") ? abs(atoi(getenv("MAD2_MAD1AREA"))) % 3 : 0; memcpy(sb_g.h, sb_h[sb_u.board], sizeof sb_g.h); }
    if (!sb_s.tried) mad2_sb_sounds();
    if (sb_s.n) { sb_hush = 1; sb_pause = 0; g_sink_extra = 1; mad2_sb_music(sb_u.board); }
    mad2_sb_own = 1; sb_u.shown = 1; sb_u.t += dt; if (sb_u.msgt > 0) sb_u.msgt -= dt;
    float mx = 0, my = 0, tx = 0; for (int i = 0; i < 4; i++) { float a = mad2_sb_stick[i][0] / 32767.f, b = mad2_sb_stick[i][1] / 32767.f, c = mad2_sb_stick[i][2] / 32767.f; if (fabsf(a) > .25f) mx = a; if (fabsf(b) > .25f) my = b; if (fabsf(c) > .25f) tx = c; }
    if (bt & 4) mx = -1;
    if (bt & 8) mx = 1;
    if (bt & 0x100) tx = -1.f / 3;
    if (bt & 0x200) tx = 1.f / 3;
    static int hx, hy; int sx = mx > .5f ? 1 : mx < -.5f ? -1 : 0, sy = bt & 1 || my > .5f ? -1 : bt & 2 || my < -.5f ? 1 : 0, ex = sx != hx ? sx : 0, ey = sy != hy ? sy : 0; hx = sx; hy = sy;
    int press = (down & 0x1000) != 0, back = (down & 0x2000) != 0; mad2_sb_auto(&press);
    { u32 who, b, h, ph; const float *o = mad2_sb.org[sb_u.board]; if (mad2_sb_player(&who, &b, &h, &ph)) {                  /* the player's own body comes along unseen; below the board the game would take it for lost and stop its camera */
        float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *A = (float *)(xrc_mem + b + 0x60), feet = A[13] - P[1]; if (fabsf(feet) > 3) feet = 0;
        const struct sb_puck *q = sb_g.p + sb_g.now; float z = sb_u.ui == SBU_PLAY && sb_g.state >= SBG_SLIDE && sb_g.state <= SBG_COUNT ? (q->z > 85 ? 85 : q->z) : 0;
        P[0] = o[0]; P[1] = o[1] + .5f - feet; P[2] = o[2] + z; V[0] = V[1] = V[2] = 0; sb_hide = h >= 0x80000000u ? rd32(h + 0x6c) : 0; } }
    int *const used = sb_used, red = sb_u.who[0], blue = sb_u.who[1], N = 2 * sb_u.board; memset(sb_used, 0, sizeof sb_used);
    if (sb_u.ui == SBU_MENU) {
        if (ey || (ex && sb_u.row < SBR_START)) mad2_sb_snd("ui_select", 1, 0);
        if (press) mad2_sb_snd(sb_u.row == SBR_START ? "minigame_start" : "ui_accept", .8f, 0);
        if (ey) sb_u.row = (sb_u.row + ey + SBR_ROWS) % SBR_ROWS;
        if (ex) switch (sb_u.row) {
        case SBR_BOARD: sb_u.board = (sb_u.board + ex + 3) % 3; memcpy(sb_g.h, sb_h[sb_u.board], sizeof sb_g.h); sb_u.cut = 1; break;
        case SBR_POINTS: sb_u.pts = sb_u.pts == 9 ? 15 : 9; break;
        case SBR_SCORING: sb_u.front = !sb_u.front; break;
        case SBR_FOE: sb_u.cpu[0] = 0; sb_u.cpu[1] = (sb_u.cpu[1] + ex + SBC_LEVELS) % SBC_LEVELS; break;
        case SBR_RED: case SBR_BLUE: { int i = sb_u.row - SBR_RED; do sb_u.who[i] = (sb_u.who[i] + ex + who_n) % who_n; while (sb_u.who[i] == sb_u.who[!i]); break; }
        }
        if (press) { if (sb_u.row == SBR_START) mad2_sb_start(); else sb_u.row++; }
        red = sb_u.who[0]; blue = sb_u.who[1]; N = 2 * sb_u.board;
        if (sb_u.ui == SBU_MENU) {
            mad2_sb_cam(1.9f, 2.5f, -6.4f, 1.9f, 1.3f, 0, 0, dt, 5);          /* both players look into the camera, the lane is behind them; +x is on the left of the picture */
            mad2_sb_act(red, "ready", 1, 0); mad2_sb_stand(red, 1.1f, 0, 0, 3.1416f); mad2_sb_act(blue, "ready", 1, 0); mad2_sb_stand(blue, -1.9f, 0, 0, 3.1416f);          /* (Crocky lies beside his puck) */
            mad2_sb_at(0, N + 1, 1.1f, 0, 0, 0); mad2_sb_at(1, N, -1.9f, 0, 0, 0); used[0] = used[1] = 1;
        }
    }
    if (sb_u.ui == SBU_PLAY) {
        struct sb_game *g = &sb_g; int st = g->state, me = sb_u.who[!!g->side]; struct sb_puck *p = g->p + g->now;
        if (st == SBG_WIN && g->t > 1.5 && (press || back)) { mad2_sb_snd(press ? "minigame_start" : "ui_cancel", .8f, 0); if (press) mad2_sb_start(); else sb_u.ui = SBU_MENU, sb_u.cut = 1, sb_u.row = SBR_START; mad2_sb_riders(dt); return; }
        if (sb_u.cpu[!!g->side] && st <= SBG_SHOW) {          /* its turn: nobody else has a hand in it */
            float mv = 0, tu = 0; mx = tx = 0; press = back = 0; if (st <= SBG_POWER) sbc_play(g, sb_u.cpu[!!g->side], dt, 4, &mv, &tu, &press); mx = -mv; tx = -tu;
        }
        sbg_run(g, dt, -mx, -tx, press, back); me = sb_u.who[!!g->side]; p = g->p + g->now;                    /* the camera looks along +z, so +x is on the left */
        if (g->state != st && (g->state == SBG_AIM || g->state == SBG_WIN)) sb_u.cut = 1;
        if (g->events && getenv("MAD2_SB_AUTO")) fprintf(stderr, "mad1shuffle: %.2f round %d toss %d side %d: events %x, puck %.3f %.3f state %d, score %d:%d\n", now, g->round, g->thrown, g->side, g->events, p->x, p->z, p->st, g->score[0], g->score[1]);
        if (st == SBG_POWER && g->state == SBG_AIM) mad2_sb_snd("ui_cancel", 1, 0);
        if (st == SBG_AIM && g->state == SBG_POWER) mad2_sb_snd("moveintopositiondrums", .6f, 0);
        { float v = sqrtf(p->vx * p->vx + p->vz * p->vz) / 60; mad2_sb_snd("puckslide", g->state == SBG_SLIDE && p->st == SBP_LIVE && v > .01f ? .25f + v : 0, 1); }
        if (g->events & SBE_HIT) mad2_sb_snd("puckhit", 1, 0);
        if (g->events & (SBE_RAIL | SBE_HEAD)) mad2_sb_snd("bumperhit", .9f, 0);
        if (g->events & SBE_HEAD) mad2_sb_snd("tikiroar", 1, 0);
        if (g->events & SBE_SPLASH) mad2_sb_snd("splash", .9f, 0);
        if (g->events & SBE_FOUL) mad2_sb_snd("foul_puck", 1, 0);
        { static double tf; double t = g->state == SBG_SHOW ? g->t : 9; int foul = 0; for (int i = 0; i < 8; i++) foul |= g->p[i].st == SBP_FOUL;          /* what fetches the puck */
          #define SB_AT(x) (foul && tf < (x) && t >= (x))
          if (g->board == SBB_POOL) { if (SB_AT(.15)) mad2_sb_snd("cranemove", .7f, 0); if (SB_AT(1.)) mad2_sb_snd("cranehit", .8f, 0); if (SB_AT(1.3)) mad2_sb_snd("cranemove", .7f, 0); }
          if (g->board == SBB_ICE) { if (SB_AT(.2)) mad2_sb_snd("icebeargrumble", .8f, 0); if (SB_AT(1.)) mad2_sb_snd("icebearsmack", 1, 0); }
          if (g->board == SBB_TIKI && SB_AT(.6)) mad2_sb_snd("puckflameout", .8f, 0);
          tf = t < 9 ? t : 0; }
        if (g->events & SBE_ADD) { char c[12] = "chaching"; if (g->gain > 1) snprintf(c, sizeof c, "chaching%d", g->gain > 5 ? 5 : g->gain); mad2_sb_snd(c, .9f, 0); }
        { static int zone; int n = g->state == SBG_SLIDE || g->state == SBG_SHOW ? sbg_counts(g, g->now) : 0; if (g->events & SBE_TOSS) zone = 0; if (n && n != zone) mad2_sb_snd("chachingscoreareas", .7f, 0), zone = n; }          /* over the next field */
        if (g->events & SBE_WIN && !sb_u.cpu[0] && sb_u.cpu[1] == 3 && !g->won) { extern void mad2_ach_shuffle(int); mad2_ach_shuffle(g->board); }
        if (g->events & SBE_WIN) mad2_sb_snd("victorymusic", 1, 0), mad2_sb_voice(sb_u.who[g->won], 1);
        if (g->events & SBE_REST) {
            int n = sbg_counts(g, g->now);          /* only what it is really worth: by the first game's rule that is nothing behind a puck of the other side */
            if (n == (g->board == SBB_TIKI ? 5 : 4)) mad2_sb_voice(me, 0);          /* as in the first game: the hanger, Tiki's five */
            if (n == 4 && g->board != SBB_TIKI) mad2_sb_say(g->side, "Hanger! 4 points");
            else if (n) mad2_sb_say(g->side, n > 1 ? "%d points" : "%d point", n);
            else if (p->st == SBP_LIVE) mad2_sb_say(g->side, "Behind %s", sb_who[sb_u.who[!g->side]]);
            else mad2_sb_say(g->side, p->st == SBP_FOUL ? "Foul!" : "Off the board!");
        }
        if (g->events & SBE_ROUND && !g->ntally) mad2_sb_say(-1, "No points");
        if (g->events & SBE_ADD) { mad2_sb_say(g->gainer, "%s +%d", sb_who[sb_u.who[g->gainer]], g->gain); sb_u.msgt = 1.1f; }
        if (g->state == SBG_AIM && st != SBG_AIM && g->thrown == 7) mad2_sb_say(g->side, "The Hammer!");          /* the round's last puck, as the first game calls it */
        for (int i = 0; i < 8; i++) {
            const struct sb_puck seen = sbg_seen(g, g->p + i), *q = &seen; if (q->st == SBP_WAIT ? i != g->now : q->st == SBP_GONE) continue;
            float x = q->st == SBP_WAIT ? g->x : q->x, z = q->z, up = q->y, yaw = q->st == SBP_WAIT ? g->aim * .01745f : q->yaw;
            if (q->st == SBP_WAIT && !(i == g->now && g->state <= SBG_RUN)) continue;
            if (g->state == SBG_COUNT && g->added && g->at < g->ntally && i == g->tally[g->at]) up += sinf((float)(g->t - .5) / (SB_TALLY - .5f) * 3.1416f) * .6f;          /* this one is being counted */
            if (q->st == SBP_FOUL) {
                float t = q->t; int k = 9 + (i & 3); used[k] = 1;
                if (g->board == SBB_POOL) { float c = t < .9f ? 7 * (1 - t / .9f) : t < 1.2f ? 0 : (t - 1.2f) * 6; if (t > 1.2f) up = c; mad2_sb_at(k, SB_CLAW, x, c + .3f, z, 0); }
                else if (g->board == SBB_ICE) { float c = t * 7 - 8.5f; mad2_sb_at(k, SB_BEAR, c, 0, z, 1.5708f); if (c + 1.6f > x) x = c + 1.6f; if (x > SB_HALF) up -= (x - SB_HALF) * 1.2f; }
                else { used[k] = 0; x += sinf(t * 60) * .04f; up = t < 1 ? 0 : -(t - 1) * .8f; }
            }
            if (i == g->now) sb_drawn = z;
            mad2_sb_at(i, N + !q->side, x, up, z, yaw); used[i] = 1;          /* side 0 = red */
        }
        if (g->board == SBB_TIKI) { static float roar = 9; if (g->events & SBE_HEAD) roar = 0; roar += dt; mad2_sb_at(13, SB_TIKI, 0, roar < 1.5f ? sinf(roar * 2.094f) * .5f + sinf(roar * 70) * .03f : 0, 53.25f, 3.1416f); used[13] = 1; }
        switch (g->state) {
        case SBG_AIM: case SBG_POWER: {
            float a = g->aim * .01745f; mad2_sb_act(me, g->state == SBG_POWER || !mx ? "ready" : mx > 0 ? "right" : "left", 1, 0); mad2_sb_stand(me, g->x, 0, 0, a);          /* the animations are made for a puck at the figure's place: they stand behind it, jump on and ride */
            mad2_sb_at(8, SB_POINTER, g->x + sinf(a) * 1.1f, .04f, cosf(a) * 1.1f, a); used[8] = 1; mad2_sb_cam(g->x * .7f - sinf(a) * 2.5f, 5.0f, -7.2f, g->x * .85f + sinf(a) * 8, -.6f, 8, 0, dt, 9); break; }
        case SBG_RUN: { float a = g->aim * .01745f; mad2_sb_act(me, "fire", 0, 0); mad2_sb_stand(me, g->x, 0, 0, a); mad2_sb_cam(g->x * .7f - sinf(a) * 2.5f, 5.0f, -7.2f, g->x * .85f + sinf(a) * 8, -.6f, 8, 0, dt, 9); break; }
        case SBG_SLIDE: case SBG_SHOW: {
            struct sb_puck seen = sbg_seen(g, p); p = &seen;
            float v = sqrtf(p->vx * p->vx + p->vz * p->vz), a = v > .5f ? atan2f(p->vx, p->vz) : 0, z = p->z; static float ya; ya += (a - ya) * (1 - expf(-dt * 8));
            static float bump; bump = g->events & SBE_TOSS ? 9 : bump + dt; if (g->events & (SBE_HIT | SBE_RAIL | SBE_HEAD) && v > .5f && bump > .3f) bump = 0;
            if (g->state == SBG_SLIDE && p->st == SBP_LIVE && v > 0) mad2_sb_act(me, bump < .5f ? "front" : "ride", bump >= .5f, bump == 0);
            else if (p->st == SBP_LIVE || p->st == SBP_FOUL) mad2_sb_act(me, g->state == SBG_SHOW && g->t > .5 ? "ready" : "settle", g->state == SBG_SHOW && g->t > .5, 0);
            else if (p->st == SBP_FALL) mad2_sb_act(me, "drop", 0, 0);
            if (p->st != SBP_GONE && !(p->st == SBP_FOUL && p->t > 1)) mad2_sb_stand(me, p->x, p->y, z, ya);
            if (g->state == SBG_SLIDE) { float c = z > 86 ? 86 : z; mad2_sb_cam(p->x * .6f, 3.6f + (z > 60 ? (z - 60) * .05f : 0), -7.2f, p->x * .8f, .5f, 7, c, dt, 9); }
            else if (p->st == SBP_FOUL) mad2_sb_cam(p->x * .5f, 4.5f, z - 9, p->x, .8f, z, 0, dt, 4);
            else mad2_sb_cam(0, 8.5f, 76, 0, 0, 89, 0, dt, 3);
            break; }
        case SBG_COUNT:          /* from puck to puck */
            if (g->at < g->ntally) { const struct sb_puck *q = g->p + g->tally[g->at]; mad2_sb_cam(q->x * .5f, 4.2f, q->z - 8, q->x, .4f, q->z, 0, dt, 9); }
            else if (!g->ntally) mad2_sb_cam(0, 8.5f, 76, 0, 0, 89, 0, dt, 3);
            break;
        case SBG_WIN: { me = sb_u.who[g->won]; mad2_sb_act(me, "win", 1, 0); mad2_sb_stand(me, 0, 0, 0, 3.1416f); if (me == 5) mad2_sb_cam(0, 3.2f, -9.5f, 0, 2.4f, 0, 0, dt, 5); else mad2_sb_cam(0, 1.9f, -5.5f, 0, 1.3f, 0, 0, dt, 5);          /* (Crocky stands up) */
            for (int i = 0; i < 9; i++) used[i] = 0; break; }
        }
    }
    for (int k = 0; k < mad2_sb.nk; k++) if (!used[k]) mad2_sb_put(k, -1, NULL, 0);
    mad2_sb_riders(dt); mad2_sr_tick(dt);
}
/* ---- what is written on the screen: pictures and letters of the first game (Waterhole.hud, launcher/shuffle.go) ---- */
static struct { int tried, n, w, h; unsigned char *px; struct { char name[24]; u16 x, y, w, h; } e[160]; } sb_a; static u32 sb_dev, sb_tex; static float sb_k, sb_W, sb_H;
static int mad2_sb_texture(void) {                 /* the overlay's own table looks after it: gone at a reset of the device, made again here */
    static int slot = -1;
    if (!sb_a.tried || (sb_a_again && !sb_a.n)) {
        sb_a_again = 0;
        sb_a.tried = 1; char b[1200]; snprintf(b, sizeof b, "%s/Waterhole.hud", mad2_ml_dir); FILE *f = fopen(b, "rb"); u32 h[4];
        if (f && fread(h, 4, 4, f) == 4 && h[0] == 0x55484253u && h[1] <= 2048 && h[2] <= 2048 && h[3] <= 160 && fread(sb_a.e, 32, h[3], f) == h[3] && (sb_a.px = malloc(h[1] * h[2] * 4)) && fread(sb_a.px, 4, h[1] * h[2], f) == h[1] * h[2]) sb_a.w = h[1], sb_a.h = h[2], sb_a.n = h[3];
        if (f) fclose(f);
    }
    if (!sb_a.n) return 0;
    if (slot < 0 || slot >= g_lua.ntex || !g_lua.tex[slot].used || strcmp(g_lua.tex[slot].path, ":shuffle")) {
        for (slot = 0; slot < MAD2_LUA_MAX_TEXTURES && g_lua.tex[slot].used; slot++) {}
        if (slot >= MAD2_LUA_MAX_TEXTURES) { slot = -1; return 0; }
        Mad2LuaTex *t = g_lua.tex + slot; memset(t, 0, sizeof *t); if (!(t->pixels = malloc(sb_a.w * sb_a.h * 4))) return 0;
        memcpy(t->pixels, sb_a.px, sb_a.w * sb_a.h * 4); t->used = 1; t->w = sb_a.w; t->h = sb_a.h; strcpy(t->path, ":shuffle"); if (slot >= g_lua.ntex) g_lua.ntex = slot + 1;
    }
    {   static int shown = -1; int set = mad2_icons_button(0, NULL); Mad2LuaTex *t = g_lua.tex + slot;          /* the buttons: this game's pictures in the set in use */
        static unsigned char *done; if (set >= 0 && (set != shown || done != t->pixels)) {
            static unsigned char px[128 * 128 * 4]; shown = set; done = t->pixels;
            for (int k = 0; k < 4; k++) {
                char n[8] = "btnA"; n[3] = "ABXY"[k]; int i = -1; for (int j = 0; j < sb_a.n; j++) if (!strcmp(sb_a.e[j].name, n)) i = j; if (i < 0) continue; mad2_icons_button(k, px); int w = sb_a.e[i].w, h = sb_a.e[i].h;
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {          /* average of the points under it, weighted with their alpha */
                    int x0 = x * 128 / w, x1 = (x + 1) * 128 / w, y0 = y * 128 / h, y1 = (y + 1) * 128 / h; if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1; unsigned c[4] = {0};
                    for (int b = y0; b < y1; b++) for (int a = x0; a < x1; a++) { const unsigned char *q = px + 4 * (b * 128 + a); for (int j = 0; j < 3; j++) c[j] += (unsigned)q[j] * q[3]; c[3] += q[3]; }
                    unsigned char *o = t->pixels + 4 * ((sb_a.e[i].y + y) * sb_a.w + sb_a.e[i].x + x); for (int j = 0; j < 3; j++) o[j] = (unsigned char)(c[3] ? c[j] / c[3] : 0); o[3] = (unsigned char)(c[3] / (unsigned)((x1 - x0) * (y1 - y0)));
                }
            }
            gfx_release(&t->tex);
        }
    }
    if (!mad2_lua_ensure_tex(slot)) return 0;
    sb_tex = g_lua.tex[slot].tex; return 1;
}
static int mad2_sb_entry(const char *name) { for (int i = 0; i < sb_a.n; i++) if (!strcmp(sb_a.e[i].name, name)) return i; return -1; }
static void mad2_sb_quad(int i, float x, float y, float w, float h, u32 col) {          /* in 480ths of the height */
    if (i < 0) return;
    float u = 1.f / sb_a.w, v = 1.f / sb_a.h; mad2_lua_draw_tex_quad_raw(sb_dev, sb_tex, x * sb_k, y * sb_k, w * sb_k, h * sb_k, sb_a.e[i].x * u, sb_a.e[i].y * v, (sb_a.e[i].x + sb_a.e[i].w) * u, (sb_a.e[i].y + sb_a.e[i].h) * v, col);
}
static void mad2_sb_pic(const char *name, float x, float y, float w, float h, u32 col) { mad2_sb_quad(mad2_sb_entry(name), x, y, w, h, col); }
/* a line of text, `size` high; at = 0 left, .5 middle, 1 right edge; {A} = picture of the button */
static float mad2_sb_text(float x, float y, float size, float at, u32 col, const char *s) {
    float k = size / 51, w = 0;
    for (int pass = 0; pass < 3; pass++) {
        float q = x - w * at, sh = pass == 1 ? size * .05f : 0; if (pass) w = 0;
        for (const char *c = s; *c; c++) {
            char n[8] = { *c, 0 }; if (*c == '{') { snprintf(n, 8, "btn%c", c[1]); while (c[1] && *c != '}') c++; }
            int i = *c == ' ' ? -1 : mad2_sb_entry(n); int btn = n[1] != 0; float gw = i < 0 ? 14 * k : btn ? 40 * k : sb_a.e[i].w * k;
            if (pass == 1 && i >= 0 && !btn) mad2_sb_quad(i, q + w + sh, y + sh, gw, size, 0xd0101828u), mad2_sb_quad(i, q + w - sh, y, gw, size, 0xd0101828u);
            if (pass == 2 && i >= 0) { if (btn) mad2_sb_quad(i, q + w, y + size * .1f, gw, gw, 0xffffffffu); else mad2_sb_quad(i, q + w, y, gw, size, col); }
            w += gw + 2 * k;
        }
    }
    return w;
}
/* the size at which it is no wider than `most` */
static float mad2_sb_fit(float size, float most, const char *s) { float w = 0; for (const char *c = s; *c; c++) { const char n[2] = { *c, 0 }; int i = *c == ' ' ? -1 : mad2_sb_entry(n); w += ((i < 0 ? 14 : sb_a.e[i].w)) * size / 51 + 2 * size / 51; } return w > most ? size * most / w : size; }
#define SB_RED 0xffff6a5au
#define SB_BLUE 0xff7fbcffu
#define SB_GOLD 0xffffd860u
/* where a point of the lane is in the picture, in 480ths of the height; returns the size of a meter there, 0 = behind the camera. With the view the picture was drawn with (sb_u.eye is a picture ahead) */
static float mad2_sb_see(float x, float up, float z, float *sx, float *sy) {
    const float *o = mad2_sb.org[sb_u.board], *m = mad2_ws_view, p[3] = { o[0] + x, o[1] + sbg_h(&sb_g, x, z) + up, o[2] + z }; float v[3];
    for (int i = 0; i < 3; i++) v[i] = p[0] * m[i] + p[1] * m[4 + i] + p[2] * m[8 + i] + m[12 + i];
    if (mad2_ws_tanv < .05f || v[2] > -.5f) return 0;          /* (it looks along -z) */
    float k = 240 / (-v[2] * mad2_ws_tanv); *sx = sb_W / 2 + (mad2_mirror_active() ? -v[0] : v[0]) * k; *sy = 240 - v[1] * k; return k;
}
static void mad2_sb_panel(float x, float y, float w, float h) { mad2_sb_pic("top", x, y, w, h * .4f, 0xf0ffffffu); mad2_sb_pic("mid", x, y + h * .4f, w, h * .3f, 0xf0ffffffu); mad2_sb_pic("bottom", x, y + h * .7f, w, h * .3f, 0xf0ffffffu); }
static void mad2_sb_draw(void) {
    static const char *const bn[3] = { "Pool", "Tiki", "Ice" }; const u32 sc[2] = { SB_RED, SB_BLUE }, W = 0xffffffffu; char s[80], pk[8];
    float L = 24, Rr = sb_W - 24, mid = sb_W / 2;
    if (sb_u.ui == SBU_MENU) {
        float x = L + 4, y = 90; mad2_sb_text(x + 120, 30, 50, .5f, SB_GOLD, "Shuffleboard");
        for (int i = 0; i < SBR_ROWS; i++, y += 48) {
            int on = sb_u.row == i; u32 c = i == SBR_RED ? SB_RED : i == SBR_BLUE ? SB_BLUE : W; if (!on) c = (c & 0xffffff) | 0xb0000000u;
            mad2_sb_pic("bamboo", x, y, 250, 42, on ? 0xffffffffu : 0x90b0b0b0u);
            if (i == SBR_BOARD) snprintf(s, sizeof s, "%s", bn[sb_u.board]); else if (i == SBR_POINTS) snprintf(s, sizeof s, "%d points", sb_u.pts); else if (i == SBR_SCORING) strcpy(s, sb_u.front ? "Leader scores" : "Both score");
            else if (i == SBR_FOE) { static const char *const F[] = { "2 players", "CPU: Easy", "CPU: Medium", "CPU: Hard" }; strcpy(s, F[sb_u.cpu[1]]); }
            else if (i < SBR_START) snprintf(s, sizeof s, "%s", sb_who[sb_u.who[i - SBR_RED]]); else strcpy(s, "Start");
            if (on && i < SBR_START) { char q[90]; snprintf(q, sizeof q, "< %s >", s); strcpy(s, q); }
            if (i == SBR_RED || i == SBR_BLUE) { snprintf(pk, sizeof pk, "puck%d%c", sb_u.board, i == SBR_RED ? 'r' : 'b'); mad2_sb_pic(pk, x + 8, y + 5, 32, 32, 0xffffffffu); }
            mad2_sb_text(x + 125, y + 4, 34, .5f, c, s);
        }
        return;
    }
    const struct sb_game *g = &sb_g;
    for (int i = 0; i < 2; i++) {                  /* left red, right blue: name, points, pucks still to come */
        int left = 4; for (int k = 0; k < g->thrown; k++) left -= ((g->first + k) & 1) == i;
        float x = i ? Rr - 176 : L; int now = g->side == i && g->state <= SBG_SLIDE; mad2_sb_pic("bamboo", x, 18, 176, 40, now ? 0xffffffffu : 0xa0c0c0c0u);
        { const char *nm = sb_who[sb_u.who[i]]; float z = mad2_sb_fit(32, g->score[i] > 9 ? 100 : 116, nm); mad2_sb_text(x + 12, 21 + (32 - z) * .55f, z, 0, sc[i], nm); } snprintf(s, sizeof s, "%d", g->score[i]); mad2_sb_text(x + 164, 14, 46, 1, W, s);
        snprintf(pk, sizeof pk, "puck%d%c", g->board, i ? 'b' : 'r'); for (int k = 0; k < left; k++) mad2_sb_pic(pk, x + 10 + k * 30, 62, 26, 26, 0xffffffffu);
    }
    if (g->state != SBG_COUNT && g->state != SBG_WIN) for (int i = 0; i < 2; i++) { int n = sbg_worth(g, i); if (n) snprintf(s, sizeof s, "+%d", n), mad2_sb_text(i ? Rr - 12 : L + 164, 58, 32, 1, sc[i], s); }          /* what the board is worth now */
    for (int i = 0; i < 8; i++) {          /* over every puck that counts now: its number, as in the first game */
        const struct sb_puck q = sbg_seen(g, g->p + i); int n = g->state == SBG_WIN ? 0 : sbg_counts(g, i), at = 0; float x, y, k; if (!n) continue;
        if (g->state == SBG_COUNT) { for (at = 0; at < g->ntally && g->tally[at] != i; at++) {} if (at < g->at || at >= g->ntally || (at == g->at && g->added)) continue; }          /* (added: the big number says it) */
        if (!(k = mad2_sb_see(q.x, (i == g->now && (g->state == SBG_SLIDE || g->state == SBG_SHOW) ? 2.9f : 1.1f) + q.y, q.z, &x, &y))) continue;          /* (above the head of the one who rides on it) */
        float z = k * .95f; z = z < 20 ? 20 : z > 58 ? 58 : z; snprintf(s, sizeof s, "%d", n); mad2_sb_text(x, y - z * .8f, z, .5f, sc[q.side], s);
    }
    snprintf(s, sizeof s, "to %d", g->target); mad2_sb_text(mid, 16, 34, .5f, W, s);
    if (g->state == SBG_POWER || g->state == SBG_RUN) {
        float w = 220, x = mid + (g->side ? -180 : 180) - w / 2, y = 352, m = g->state == SBG_RUN ? g->power : g->meter; mad2_sb_pic("bamboo", x - 8, y - 5, w + 16, 34, 0xffffffffu);
        mad2_lua_draw_rect_raw(sb_dev, x * sb_k, y * sb_k, w * sb_k, 24 * sb_k, 0xb0203040u);
        for (int i = 0; i < 48; i++) { float t = (i + .5f) / 48; if (t > m) break; int hot = (int)(t * 255); mad2_lua_draw_rect_raw(sb_dev, (x + i * w / 48) * sb_k, y * sb_k, (w / 48 - 1) * sb_k, 24 * sb_k, 0xff000000u | (u32)(80 + hot * 175 / 255) << 16 | (u32)(220 - hot * 150 / 255) << 8 | 48u); }
        { float z = 33; for (int i = 0; i < g->nf; i++) if (g->f[i].points == 0) z = g->f[i].z1 + SB_BOX; float v = sqrtf(2 * SB_BRAKE * z), one = sqrtf((v - SB_VMIN) / SB_VRANGE); mad2_lua_draw_rect_raw(sb_dev, (x + one * w - 1) * sb_k, (y - 3) * sb_k, 3 * sb_k, 30 * sb_k, 0xffffffffu); }          /* from here on it is no foul */
        mad2_sb_pic("marker", x + m * w - 13, y - 25, 26, 26, 0xffffffffu);
    }
    const int cpu = sb_u.cpu[!!g->side];
    if (g->state == SBG_AIM && !cpu) { const int first = g->round == 1 && g->thrown < 2; mad2_sb_text(mid, 440, 30, .5f, W, mad2_kb_used ? first ? "A / D: move    Q / E: turn    Enter: Power" : "Enter: Power" : first ? "Stick: move    LB / RB: turn    {A} Power" : "{A} Power"); }
    if (g->state == SBG_POWER && !cpu) mad2_sb_text(mid, 440, 30, .5f, W, mad2_kb_used ? "Enter: Throw    Backspace: Back" : "{A} Throw    {B} Back");
    if (sb_u.msgt > 0 && sb_u.msg[0] && g->state != SBG_WIN) mad2_sb_text(mid, 110, 54, .5f, sb_u.msgside < 0 ? W : sc[sb_u.msgside], sb_u.msg);
    if (g->state == SBG_WIN) { snprintf(s, sizeof s, "%s wins!", sb_who[sb_u.who[g->won]]); mad2_sb_text(mid, 90, 64, .5f, sc[g->won], s); if (g->t > 1.5) mad2_sb_text(mid, 430, 34, .5f, W, mad2_kb_used ? "Enter: Again    Backspace: Menu" : "{A} Again    {B} Menu"); }
}
static void mad2_sb_hud(u32 dev, u32 w, u32 h) {
    if (!mad2_sb.on || !sb_u.shown || !mad2_ml.on || w < 64 || h < 64) return;
    if (!g_lua.dev) g_lua.dev = dev;
    if (!mad2_sb_texture()) return;
    sb_dev = dev; sb_k = h / 480.f; sb_W = w / sb_k; sb_H = 480; Mad2LuaHudState st; mad2_lua_begin_hud(dev, (int)w, (int)h, &st); mad2_sb_draw(); mad2_lua_end_hud(dev, &st);
}
#endif
