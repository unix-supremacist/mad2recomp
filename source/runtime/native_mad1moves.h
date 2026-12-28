/* Cheat "First Game Moves" (one per character, variables Cheat_Mad1Moves_* == 2): Alex, Marty, Gloria and Melman run, turn, fall and jump with the numbers of the first game.
 * Marty also gets his long jump, slide and crawl, and Marty, Gloria and Melman grab ledges (further down).
 * MAD2_MAD1MOVES=1 forces it on, MAD2_M1LOG=1 prints the values as they change. Notes: MAD1-PORT-NOTES.md.
 *
 * Both games come from the same studio and keep the same settings per character, in feet and seconds. First game: block 1 of the CProtoActor "<Name> Actor"
 * in every Levels/x.stream (the same in all levels). Here: ActorInfo +0x148, set from the level file and changed by the player scripts all the time (gravity 0 on the ground,
 * more grip while sprinting ...). So a value is replaced only while it is exactly the character's normal one, and put back the same way when the cheat goes off;
 * scripts that remember a value and restore it later do no harm. The jump is no setting: the script gives the actor an upward speed. It is scaled in the frame it appears. */
#ifndef MAD2_NATIVE_MAD1MOVES_H
#define MAD2_NATIVE_MAD1MOVES_H
#include "native_mad1pose.h"
/*                      ground: speed accel brake turn | air: speed accel brake turn | fall: max accel | jump */
static const struct { const char *name; float m2[11], m1[11]; } mad2_m1[4] = {
    { "Alex",   { 30, 180, 120, 380,  30, 80, 50, 480,  100, 150,  52 }, { 40, 220, 140, 480,  40, 300, 140, 720,  100, 140,  58.7f } },
    { "Marty",  { 30, 165, 125, 380,  30, 80, 50, 140,  100, 150,  51 }, { 40, 220, 140, 480,  40, 300, 140, 720,  100, 125,  38 } },
    { "Gloria", { 23,  55,  36, 400,  23, 40, 16, 180,  120, 155,  45.85f }, { 40, 220, 140, 480,  40, 300, 140, 720,  100, 120,  45.7f } },
    { "Melman", { 25,  80,  50, 380,  25, 40, 16, 180,  100, 155,  45.85f }, { 40, 220, 140, 480,  40, 300, 140, 720,  100, 120,  45.7f } },
};
/* ---- the moves ----------------------------------------------------------------------------------------------------------------------------------------
 * Numbers and rules from the first game's scripts (Marty_RunAsPlayer.AI, pr_edge_climb_master.AI; MAD1-PORT-NOTES.md):
 *   long jump   Marty, jump pressed again in the air: 100 ft/s, 20 degrees up, air brake 50, turn 60; half speed at the landing
 *   slide       Marty, Y while running: +100 ft/s, brake 250, at least 0.25 s; becomes a crawl if Y is still held; next one after 0.5 s
 *   crawl       Marty, Y held: 12 ft/s, turn 250
 *   ledge       everybody (Alex has this game's own): falling along a wall with an edge in reach, facing it: hang; jump climbs up, Y or B lets go
 * All positions are meters here, y up. The actor is held and moved by writing its place and speed after every step. */
#define M1_FT 0.3048f
enum { M1_NONE, M1_GRAB, M1_HANG, M1_CLIMB, M1_LONG, M1_SLIDE, M1_CRAWL };
static struct { int st; double t0, no_grab, no_slide, no_long; float e[3], n[3], a0[3], a1[3], v0, d[2], keep[10], put[10]; int over, jumped, tap; u32 actor, ctl, set, want; float at[3]; } m1;
/* edge above the feet from..to, wall needed below the edge (the body hangs that deep), height of the body, distance from the wall while hanging, how far behind the edge the climb ends, all in meters; order of mad2_m1 */
static const float m1_reach[4][6] = { { 0 }, { 0.75f, 1.9f, 1.5f, 1.8f, 0.5f, 0.42f }, { 0.75f, 2.0f, 1.5f, 1.8f, 0.5f, 0.42f }, { 1.0f, 3.2f, 2.4f, 4.0f, 0.95f, 1.0f } };
u16 mad2_m1_pad[4], mad2_m1_hide[4], mad2_m1_keys_, mad2_m1_mouse_; int mad2_m1_hold;          /* pad / keyboard / mouse buttons as pressed (all as pad buttons), and what is hidden from the game */
int mad2_mp_own;          /* the first game's scripts have the player (native_mad1play.h): 1 = on the ground, 2 = in the air. X, Y and B are the script's, and a jump begun in the air is too */
#define M1_LOCK(now, was) (mad2_mp_own ? (u16)(((now) & 0xe000) | (mad2_mp_own > 1 ? (now) & ~(was) & 0x1000 : 0)) : 0)
/* The game reads the keyboard itself (igDisplay 1000a720, DirectInput state): its keys for the four buttons. Called with every state it asks for. */
static int m1_cheat(void) { static int f = -2; if (f == -2) { const char *e = getenv("MAD2_MAD1MOVES"); f = e ? *e != '0' : -1; } if (f >= 0) return f; for (int i = 0; i < 4; i++) if (mad2_cv_on(CV_MOVES + i)) return 1; return mad2_cv_on(CV_ALEXCLAWS) || getenv("MAD2_CLAWS"); }
void mad2_m1_keys(u8 *d) {
    static const struct { u8 k; u16 b; } T[] = { { 0x39, 0x1000 }, { 0x2e, 0x1000 }, { 0x31, 0x1000 }, { 0x52, 0x1000 }, { 0x4f, 0x1000 }, { 0x1c, 0x1000 }, { 0x21, 0x2000 }, { 0x23, 0x2000 }, { 0x9c, 0x2000 }, { 0x51, 0x2000 }, { 0x0e, 0x2000 },
        { 0x10, 0x4000 }, { 0x2a, 0x4000 }, { 0x16, 0x4000 }, { 0x36, 0x4000 }, { 0x47, 0x4000 }, { 0x4e, 0x4000 }, { 0x12, 0x8000 }, { 0x18, 0x8000 }, { 0x49, 0x8000 } };
    static const u8 mv[] = { 0x11, 0x1e, 0x1f, 0x20, 0x17, 0x24, 0x25, 0x26, 0x48, 0x4b, 0x4c, 0x4d }; static u8 hid[256]; u16 b = 0;
    if (!m1_cheat() && !mad2_mp_own) { mad2_m1_keys_ = 0; return; }
    static u16 was; u16 lock;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (d[T[i].k]) b |= T[i].b;
    lock = M1_LOCK(b, was); was = b; mad2_m1_keys_ = b;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) { u8 k = T[i].k; if (mad2_m1_hold || (d[k] && T[i].b & lock)) hid[k] = 1; else if (!d[k]) hid[k] = 0; if (hid[k]) d[k] = 0; }
    if (mad2_m1_hold) for (unsigned i = 0; i < sizeof mv; i++) d[mv[i]] = 0;
}
void mad2_m1_mouse(u8 *b) {                                 /* the four mouse buttons: X, Y, B, A */
    static const u16 M[4] = { 0x4000, 0x8000, 0x2000, 0x1000 }; static u8 hid[4]; u16 m = 0;
    if (!m1_cheat() && !mad2_mp_own) { mad2_m1_mouse_ = 0; return; }
    static u16 was; u16 lock; for (int i = 0; i < 4; i++) if (b[i]) m |= M[i]; lock = M1_LOCK(m, was); was = m;
    for (int i = 0; i < 4; i++) { if (mad2_m1_hold || (b[i] && M[i] & lock)) hid[i] = 1; else if (!b[i]) hid[i] = 0; if (hid[i]) b[i] = 0; }
    mad2_m1_mouse_ = m;
}
static u32 m1_mem;                                          /* own guest stack for the calls, vectors behind it */
static float m1_ray(const float *a, const float *b, float *n) {      /* igHavokFramework::CastRay gives meters; here 0..1 = part of the way, 1 = free */
    XFn f = translation_of(0x5a033670u); if (!f) return 1;
    if (!m1_mem) m1_mem = (guest_alloc(0x10100) + 15) & ~15u;
    u32 v = m1_mem + 0x10000; memcpy(xrc_mem + v, a, 12); memcpy(xrc_mem + v + 16, b, 12); memset(xrc_mem + v + 32, 0, 32);
    XCtx t; memset(&t, 0, sizeof t); t.esp = m1_mem + 0xff00; t.fcw = mad2_fcw_init(); t.mxcsr = 0x1f80;
    u32 arg[8] = { 0xfffffff0u, v, v + 16, v + 48, v + 32, v + 52, 0, 0 }; memcpy(xrc_mem + t.esp, arg, sizeof arg);
    int fi = guest_frame_push(); struct mad2_guest_frame *fr = &g_guest_frames[fi]; float r = 1;
    mad2_gil_acquire(); if (setjmp(fr->jb) == 0) { f(&t); r = (float)t.st0; } mad2_gil_release(); guest_frame_pop();
    float w[3]; memcpy(w, xrc_mem + v + 32, 12); if (n) memcpy(n, w, 12);
    if (w[0] == 0 && w[1] == 0 && w[2] == 0) return 1;                                    /* the normal is only written on a hit */
    float l = sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2])); r = l > 0 ? r / l : 0;
    return r < 0 ? 0 : r > 0.9999f ? 0.9999f : r;
}
static float m1_ease(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
/* an edge in front: e = point on the edge, n = level direction out of the wall */
static int m1_why[24];                                      /* how often each check of m1_edge said no (shown by the scan) */
static int m1_edge(const float *p, const float *f, const float *reach, float *e, float *n) {
    float a[3], b[3], q[3], m[3], lo = reach[0], hi = reach[1];
    memcpy(a, p, 12); memcpy(b, p, 12); a[1] += 0.6f; b[1] += hi + 0.3f; if (m1_ray(a, b, NULL) < 1) { m1_why[1]++; return 0; }             /* room above the head */
    for (int i = 0; i < 4; i++) {
        float d = 0.45f + 0.2f * i;
        for (int k = 0; k < 3; k++) a[k] = b[k] = p[k] + f[k] * d; a[1] = p[1] + hi + 0.25f; b[1] = p[1] + lo;
        memcpy(q, p, 12); q[1] = a[1]; if (m1_ray(q, a, NULL) < 1) { m1_why[2]++; return 0; }                                               /* a wall higher than the reach */
        float r = m1_ray(a, b, m); if (r >= 1 || m[1] < 0.75f) { m1_why[7]++; continue; }
        float top = a[1] + (b[1] - a[1]) * r; if (top > p[1] + hi) { m1_why[3]++; return 0; }
        memcpy(q, p, 12); q[1] = top - 0.15f; for (int k = 0; k < 3; k++) b[k] = q[k] + f[k] * (d + 0.3f);
        r = m1_ray(q, b, m); if (r >= 1 || fabsf(m[1]) > 0.6f) { m1_why[8]++; continue; }
        float l = sqrtf(m[0] * m[0] + m[2] * m[2]); if (l < 0.1f) { m1_why[9]++; continue; }
        n[0] = m[0] / l; n[1] = 0; n[2] = m[2] / l; if (n[0] * f[0] + n[2] * f[2] > -0.7f) { m1_why[4]++; return 0; }                       /* facing it within 45 degrees */
        for (int k = 0; k < 3; k++) e[k] = q[k] + (b[k] - q[k]) * r; e[1] = top;
        for (int k = 0; k < 3; k++) { a[k] = e[k] - n[k] * reach[5]; b[k] = a[k]; } a[1] = top + 1.2f; b[1] = top - 0.4f;      /* room to stand up there */
        r = m1_ray(a, b, m); if (r < 0.5f || r >= 1 || m[1] < 0.7f) { m1_why[5]++; return 0; }
        for (int k = 0; k < 3; k++) a[k] = b[k] = e[k] + n[k] * 0.4f; a[1] = top - 0.4f; b[1] = top - reach[2]; if (m1_ray(a, b, NULL) < 1) { m1_why[10]++; return 0; }      /* deep enough to hang */
        for (int i = 0; i < 2; i++) { for (int k = 0; k < 3; k++) a[k] = b[k] = e[k] + n[k] * (i ? -reach[5] : reach[4]); a[1] = top + 0.2f; b[1] = top + reach[3] + 0.3f; if (m1_ray(a, b, NULL) < 1) { m1_why[11]++; return 0; } }   /* headroom, on the way and up there */
        return 1;
    }
    { m1_why[6]++; return 0; }
}
/* test: MAD2_M1SCAN=1 lists places around the start where a jump would reach an edge ("ledge" = where to stand, which way, edge) */
static int m1_sw = 1;
static void m1_scan(const float *o) {
    int n = 0;
    for (int i = 0; i < 3; i++) { float a[3] = { o[0], o[1] + (i ? 25 : 1), o[2] }, b[3] = { o[0], o[1] - (i > 1 ? 15 : 1), o[2] }, m[3] = { 9, 9, 9 }, r = m1_ray(a, b, m); u32 v = m1_mem + 0x10000;
        fprintf(stderr, "mad2-m1: ray %d: %.4f normal %.3f %.3f %.3f raw", i, r, m[0], m[1], m[2]); for (int k = 0; k < 16; k++) fprintf(stderr, " %08x", rd32(v + 4 * k)); fprintf(stderr, "\n"); }
    for (int ix = -40; ix <= 40; ix++) for (int iz = -40; iz <= 40; iz++) {
        float a[3] = { o[0] + ix * 2.0f, o[1] + 25, o[2] + iz * 2.0f }, b[3] = { a[0], o[1] - 15, a[2] }, m[3], r = m1_ray(a, b, m); if (r >= 1 || m[1] < 0.9f) { m1_why[20]++; continue; } m1_why[21]++;
        float g = a[1] + (b[1] - a[1]) * r;
        for (int d = 0; d < 8; d++) {
            float f[3] = { sinf(d * 0.785398f), 0, cosf(d * 0.785398f) }, p[3] = { a[0], g + 0.8f, a[2] }, e[3], w[3];
            if (m1_edge(p, f, m1_reach[m1_sw], e, w) && n++ < 60) fprintf(stderr, "mad2-m1: ledge stand %.2f,%.2f,%.2f dir %.2f %.2f edge %.2f %.2f %.2f height %.2f\n", a[0], g, a[2], f[0], f[2], e[0], e[1], e[2], e[1] - g);
        }
    }
    fprintf(stderr, "mad2-m1: ledge checks:"); for (int i = 0; i < 24; i++) fprintf(stderr, " %d", m1_why[i]); fprintf(stderr, "\n");
    fprintf(stderr, "mad2-m1: %d ledges around %.1f %.1f %.1f\n", n, o[0], o[1], o[2]);
}
static void m1_set(float *f, int i, float v) { f[i] = m1.put[i] = v; m1.over |= 1 << i; }
/* the actor's own settings back, but not over something its script has written since */
static void m1_unset(float *f) { for (int i = 0; i < 10; i++) if (m1.over >> i & 1 && f[i] == m1.put[i]) f[i] = m1.keep[i]; m1.over = 0; }
static void m1_play(const char *who, const char *name, float t, int loop) {
    const struct m1clip *c = m1_find(who, name); if (!c) return;
    if (m1_pose.c != c) { m1_pose.pc = m1_pose.w > 0 ? m1_pose.c : NULL; m1_pose.pt = m1_pose.t; m1_pose.ploop = m1_pose.loop; memcpy(m1_pose.poff, m1_pose.off, 12); m1_pose.in = 0; m1_pose.c = c; }
    m1_pose.t = t; m1_pose.loop = loop; m1_pose.on = 1;
}
static void m1_enter(int st, const char *who) {
    static const char *const nm[] = { "none", "grab", "hang", "climb", "long jump", "slide", "crawl" };
    if (getenv("MAD2_M1LOG")) fprintf(stderr, "mad2-m1: %.3f %s: %s -> %s\n", mad2_game_clock, who, nm[m1.st], nm[st]);
    m1.st = st; m1.t0 = mad2_game_clock;
}
/* Melman grabbed an edge out of his flight: his script ends that (rotor, spinning) only when "my ground, vertical offset" is exactly 0. While he hangs, and until the script has given
 * back the normal fall (100 ft/s; 6.5 = flight), the function behind it says 0 for his ContactInfo (body +0x64): source/patches/ScriptInfoLib.ledge.edit */
u32 mad2_m1_ground;
static void m1_land(u32 h, int on, int lg) {
    static int n; u32 g = on ? rd32(h + 0x64) : 0;
    if (lg && !g && n) fprintf(stderr, "mad2-m1: %.3f flight over after %d frames\n", mad2_game_clock, n);
    if (lg && g && !n) fprintf(stderr, "mad2-m1: %.3f grabbed in flight\n", mad2_game_clock);
    n = g ? n + 1 : 0; mad2_m1_ground = g;
}
/* everything back to normal; write = the actor is still there, give it its settings back */
static void m1_stop(int write) {
    mad2_m1_ground = 0;
    if (write && m1.set) m1_unset((float *)(xrc_mem + m1.set + 0xc));
    mad2_m1_hold = m1.tap = 0; m1.over = 0; m1.set = 0; m1.actor = 0; m1.st = M1_NONE; mad2_pose_for = 0; m1_pose.w = 0; m1_pose.c = m1_pose.pc = NULL; m1_pose.on = 0;
}
/* w: character, a: actor, m: settings, b: game actor, h: body */
static void m1_moves(int w, u32 a, u32 m, u32 b, u32 h) {
    static double last; double now = mad2_game_clock; float dt = (float)(now - last); last = now; if (dt <= 0) return; if (dt > 0.1f) dt = 0.1f;
    const char *who = mad2_m1[w].name; u32 ph = rd32(h + 0x54); if (ph < 0x10000u) return;
    float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *S = (float *)(xrc_mem + m + 0xc), *A = (float *)(xrc_mem + b + 0x60);
    float feet = A[13] - P[1], p[3] = { P[0], P[1] + feet, P[2] }, f[3] = { A[8], 0, A[10] }, l = sqrtf(f[0] * f[0] + f[2] * f[2]); if (l < 1e-3f) return; f[0] /= l; f[2] /= l;
    static u32 obt; u32 ctl = rd32(a + 0x140), bt = mad2_m1_pad[0] | mad2_m1_pad[1] | mad2_m1_pad[2] | mad2_m1_pad[3] | mad2_m1_keys_ | mad2_m1_mouse_;
    if (mad2_paused()) { obt = ~0u; m1.t0 += dt; return; }      /* the buttons belong to the menu; this clock runs on behind it */
    u32 dn = bt & ~obt; obt = bt;
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_M1LOG") != NULL;
    if (lg) { static u32 ob; static int k; if (ob != bt && k++ < 60) { ob = bt; fprintf(stderr, "mad2-m1: buttons %05x\n", bt); } }
    const u32 bJ = 0x1000, bB = 0x2000, bD = 0x8000;           /* A, B, Y */
    float lo[3] = { p[0], p[1] - 0.25f, p[2] }, up[3] = { p[0], p[1] + 0.3f, p[2] }; int ground = m1_ray(up, lo, NULL) < 1 && V[1] < 1.5f; float sp = sqrtf(V[0] * V[0] + V[2] * V[2]);
    static double air; if (ground) air = now;
    static int sc = -1; if (sc < 0) sc = getenv("MAD2_M1SCAN") != NULL; if (sc && now > 8) { sc = 0; m1_sw = w ? w : 1; m1_scan(p); }
    if (m1.actor != a || m1.set != m) { m1_stop(0); m1.actor = a; m1.set = m; }
    m1_unset(S);
    memcpy(m1.keep, S, 40);
    float t = (float)(now - m1.t0); m1_pose.on = 0;
    {   /* test: MAD2_M1PUT="seconds:x,y,z,dx,dz" puts the feet there once, facing (dx, dz), and holds them there for .4 s like a gate of native_mad1level.h */
        static float q[6]; static int qs = -1; if (qs < 0) { const char *x = getenv("MAD2_M1PUT"); qs = x && sscanf(x, "%f:%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4, q + 5) == 6; }
        if (qs == 1 && now > q[0] && ctl) {
            P[0] = q[1]; P[1] = q[2] + 0.05f - feet; P[2] = q[3]; V[0] = V[2] = 0; V[1] = 0.05f; float dg = atan2f(q[4], q[5]) * 57.29578f; memcpy(xrc_mem + h + 0x50, &dg, 4);
            if (now > q[0] + 0.4) { qs = 0; if (lg) fprintf(stderr, "mad2-m1: put at %.2f %.2f %.2f, facing %.2f %.2f\n", p[0], p[1], p[2], f[0], f[2]); }
        }
    }
    if (ground) m1.jumped = 0; else if (V[1] > 3) m1.jumped = 1;
    if (m1.st >= M1_GRAB && m1.st <= M1_CLIMB) {           /* somebody else moves the player: a hit, a checkpoint, a scene */
        float dx = P[0] - m1.at[0], dy = P[1] - m1.at[1], dz = P[2] - m1.at[2]; int why = dx * dx + dy * dy + dz * dz > 2.6f ? 1 : m1.st == M1_CLIMB || t < 0.15f ? 0 : sp > 3 ? 2 : ctl != m1.ctl ? 3 : 0;   /* on the way up the own script lands and takes the controller for a moment */
        if (why) { if (lg) fprintf(stderr, "mad2-m1: let go, %s (%.2f %.2f %.2f after %.2f s)\n", why == 1 ? "moved" : why == 2 ? "pushed" : "other controller", dx, dy, dz, t); m1.no_grab = now + 0.8; m1_enter(M1_NONE, who); }
    } else if (m1.st != M1_NONE && ctl != m1.ctl) m1_enter(M1_NONE, who);
    if (m1.st == M1_NONE) m1.ctl = ctl;
    switch (ctl || m1.st == M1_CLIMB ? m1.st : -1) {
    case M1_NONE:
        if (!ground && w != 0 && now > m1.no_grab && now - air > 0.12 && V[1] < 1.5f) {
            float e[3], n[3], g[3] = { p[0], p[1] - 0.45f, p[2] };
            if (m1_ray(p, g, NULL) >= 1 && m1_edge(p, f, m1_reach[w], e, n)) {
                memcpy(m1.e, e, 12); memcpy(m1.n, n, 12); memcpy(m1.a0, p, 12);
                for (int k = 0; k < 3; k++) m1.a1[k] = e[k] + n[k] * m1_reach[w][4]; m1.a1[1] = e[1] - 4.2f * M1_FT;
                if (lg) fprintf(stderr, "mad2-m1: edge %.2f %.2f %.2f out %.2f %.2f, feet %.2f %.2f %.2f\n", e[0], e[1], e[2], n[0], n[2], p[0], p[1], p[2]);
                m1_enter(M1_GRAB, who); break;
            }
        }
        if (w == 1 && !ground && m1.jumped && (dn & bJ) && now - air > 0.1 && now > m1.no_long) {
            float s = 100 * M1_FT; V[0] = f[0] * s * cosf(20 * 0.0174533f); V[2] = f[2] * s * cosf(20 * 0.0174533f); V[1] = s * sinf(20 * 0.0174533f); m1_enter(M1_LONG, who); m1.v0 = s * cosf(20 * 0.0174533f); break;
        }
        if (w == 1 && ground && (bt & bD)) {
            if ((dn & bD) && sp > 0.5f * m1.keep[0] * M1_FT && now > m1.no_slide) { m1.v0 = sp + 100 * M1_FT; m1.d[0] = V[0] / sp; m1.d[1] = V[2] / sp; m1_enter(M1_SLIDE, who); }
            else m1_enter(M1_CRAWL, who);
        }
        break;
    case M1_GRAB: case M1_HANG: {
        float u = m1.st == M1_GRAB ? m1_ease(t / 0.2f) : 1;
        for (int k = 0; k < 3; k++) {     /* a resting body goes on from its own place, not from the one written here: what is off is also made up by speed */
            float z = m1.a0[k] + (m1.a1[k] - m1.a0[k]) * u - (k == 1 ? feet : 0), off = z - P[k]; P[k] = z; V[k] = fabsf(off) > 0.004f ? off / dt * 0.7f : 0; if (V[k] > 2) V[k] = 2; if (V[k] < -2) V[k] = -2; }
        for (int i = 0; i < 8; i++) m1_set(S, i, 0);                                        /* no walking, no turning on the spot */
        if (m1.st == M1_GRAB) { m1_play(who, "grab", t, 0); const struct m1clip *c = m1_find(who, "grab"); if (t > (c ? m1_len(c) : 0.3f)) m1_enter(M1_HANG, who); } else m1_play(who, "climb", 0, 0);
        if (m1.st == M1_GRAB && t < dt * 1.5f) m1.want = 0;
        m1.want |= dn & bJ;                                                                /* pressed during the grab counts as well */
        if (m1.st == M1_HANG && m1.want) m1_enter(M1_CLIMB, who);
        else if (dn & (bD | bB)) { m1.no_grab = now + 0.6; m1_enter(M1_NONE, who); V[0] = m1.n[0] * 1.5f; V[2] = m1.n[2] * 1.5f; }
        break; }
    case M1_CLIMB: {
        const struct m1clip *c = m1_find(who, "climb"); float len = c ? m1_len(c) : 0.8f, u = m1_ease((t / len - 0.55f) / 0.4f), up_ = m1_ease((t / len - 0.15f) / 0.4f), over = 0.2f * (1 - m1_ease((t / len - 0.85f) / 0.12f));   /* up first, then in: not through the corner */
        float was[3]; memcpy(was, m1.at, 12);
        for (int k = 0; k < 3; k++) { float z = m1.e[k] - m1.n[k] * m1_reach[w][5]; P[k] = m1.a1[k] + (z - m1.a1[k]) * u; } P[1] = m1.a1[1] + (m1.e[1] + 0.02f + over - m1.a1[1]) * up_ - feet;
        for (int k = 0; k < 3; k++) { V[k] = t < len ? (P[k] - was[k]) / dt : 0; if (V[k] > 8) V[k] = 8; if (V[k] < -8) V[k] = -8; } if (t < len && fabsf(V[1]) < 0.05f) V[1] = 0.05f;     /* a resting body ignores its place */
        m1_play(who, "climb", t, 0); if (t >= len) { m1.no_grab = now + 0.3; m1_enter(M1_NONE, who); }
        break; }
    case M1_LONG:
        m1_set(S, 5, 0); m1_set(S, 6, 50); m1_set(S, 7, 60); m1_play(who, "long", t, 0);
        if (sp > 0.1f) { float s = m1.v0 - 50 * M1_FT * t, lim = m1.keep[4] * M1_FT; if (s < lim) s = lim; if (sp > 0.5f * s) { V[0] *= s / sp; V[2] *= s / sp; } }
        if (ground && t > 0.1f) { V[0] *= 0.5f; V[2] *= 0.5f; m1.no_long = now + 0.125; m1_enter(M1_NONE, who); }
        else if (t > 4) m1_enter(M1_NONE, who);
        break;
    case M1_SLIDE: {
        float s = m1.v0 - 250 * M1_FT * t; m1_set(S, 1, 0); m1_play(who, "slide", t, 1);
        if (!ground && now - air > 0.15) { m1_enter(M1_NONE, who); break; }
        if (s > 0.05f) { V[0] = m1.d[0] * s; V[2] = m1.d[1] * s; } else V[0] = V[2] = 0;
        if (s <= 0.05f || (t > 0.25f && !(bt & bD))) { m1.no_slide = now + 0.5; m1_enter(bt & bD ? M1_CRAWL : M1_NONE, who); }
        break; }
    case M1_CRAWL: {
        static float ph_; m1_set(S, 0, 12); m1_set(S, 3, 250); ph_ += dt * sp / (12 * M1_FT);
        if (sp > 0.4f) m1_play(who, "crawl", fmodf(ph_, 1.0f), 1); else m1_play(who, "crawlidle", t, 1);
        if (!(bt & bD) || (!ground && now - air > 0.15)) m1_enter(M1_NONE, who);
        break; }
    }
    if (m1.st >= M1_GRAB && m1.st <= M1_CLIMB) {            /* the clips are made around the edge: tell them where it is from the actor */
        memcpy(m1.at, P, 12); float g[3] = { m1.e[0] - P[0], m1.e[1] - (P[1] + feet), m1.e[2] - P[2] }; float hd = atan2f(-m1.n[0], -m1.n[2]); m1_set(S, 9, 0); m1_set(S, 8, 0);
        m1_pose.off[1] = g[1]; m1_pose.off[2] = -(g[0] * m1.n[0] + g[2] * m1.n[2]); m1_pose.off[0] = 0; float dg = hd * 57.29578f; memcpy(xrc_mem + h + 0x50, &dg, 4);
        float s = sinf(hd), c = cosf(hd); A[0] = c; A[1] = 0; A[2] = -s; A[8] = s; A[9] = 0; A[10] = c;
    } else if (m1_pose.on) memset(m1_pose.off, 0, 12);
    mad2_m1_hold = m1.st >= M1_GRAB && m1.st <= M1_CLIMB;
    m1_land(h, mad2_m1_hold && w == 3 && m1.keep[8] < 10, lg);
    m1_pose.in += dt / 0.1f; if (m1_pose.in >= 1) { m1_pose.in = 1; m1_pose.pc = NULL; }
    m1_pose.w += (m1_pose.on ? dt : -dt) / 0.12f; if (m1_pose.w > 1) m1_pose.w = 1; if (m1_pose.w <= 0) { m1_pose.w = 0; m1_pose.c = m1_pose.pc = NULL; }
    mad2_pose_for = m1_pose.w > 0 ? rd32(h + 0x6c) : 0;
}
static int m1_frame(void) {                       /* once per presented frame, on the game's thread */
    static int force = -1, lg; if (force < 0) { const char *e = getenv("MAD2_MAD1MOVES"); force = e ? (*e != '0') : 2; lg = getenv("MAD2_M1LOG") != NULL; }
    static int was_[4]; int any = 0; for (int i = 0; i < 4; i++) any |= was_[i] || (force == 2 ? mad2_cv_on(CV_MOVES + i) : force); if (!any && !lg) return 1;
    if (mad2_mp_own) { if (m1.actor) m1_stop(1); return 1; }
    u32 top = g_heap_top - 0x400u;
    #define IN(p) ((p) >= 0x80000000u && (p) < top)
    u32 a = rd32(0x44000000u + 0x1A030u); if (a < 0x10000u) return 0; a = rd32(a + 0x1C); if (!IN(a)) return 0; a = rd32(a + 0x20); if (!IN(a)) return 0;
    u32 m = rd32(a + 0x148), nm = rd32(a + 8); if (!IN(m) || !IN(nm)) return 0;
    int w = 0; while (w < 4 && strcmp((char *)xrc_mem + nm, mad2_m1[w].name)) w++;
    if (w == 4) return 0;
    int on = force == 2 ? mad2_cv_on(CV_MOVES + w) : force, was = was_[w];
    float f[10], v; memcpy(f, xrc_mem + m + 0xc, 40); int ch = 0; const float *from = on ? mad2_m1[w].m2 : mad2_m1[w].m1, *to = on ? mad2_m1[w].m1 : mad2_m1[w].m2;
    /* A special move of the game's own scripts (Melman's glide, Marty's sprint, Gloria's charge) sets its own speed and grip and counts on this game's normal brake and turn for the rest:
     * the first game's air brake (140 against 16) stopped the glide on the spot. So a group (ground 0..3, air 4..7) with a speed or grip of its own is this game's altogether. */
    const float *o1 = mad2_m1[w].m1, *o2 = mad2_m1[w].m2; int own[2] = { 0 };
    #define M1_IS(i, t) (fabsf(f[i] - (t)[i]) < 1e-3f)
    for (int g = 0; g < 2; g++) for (int i = 4 * g; i < 4 * g + 2; i++) if (!M1_IS(i, o1) && !M1_IS(i, o2)) own[g] = 1;
    if (on || was) for (int i = 0; i < 10; i++) {
        int back = on && i < 8 && own[i / 4]; const float *a_ = back ? o1 : from, *b_ = back ? o2 : to;
        if (M1_IS(i, a_) && a_[i] != b_[i]) { f[i] = b_[i]; ch = 1; }
    }
    #undef M1_IS
    if (ch) memcpy(xrc_mem + m + 0xc, f, 40);
    was_[w] = on;
    u32 b = rd32(m + 8), h = IN(b) ? rd32(b + 0x160) : 0; if (!IN(h)) return 0;                                  /* its physics; +0x58 = velocity, m/s, y up */
    static u32 pa; static float pv; memcpy(&v, xrc_mem + h + 0x5c, 4); float j = mad2_m1[w].m2[10] * 0.3048f, k = mad2_m1[w].m1[10] / mad2_m1[w].m2[10];
    if (on && pa == a && pv < 0.4f * j && v > 0.8f * j && v < 1.02f * j) { if (lg) fprintf(stderr, "mad2-m1: jump %.2f m/s -> %.2f\n", v, v * k); v *= k; memcpy(xrc_mem + h + 0x5c, &v, 4); }
    pa = a; pv = v;
    if (on) m1_moves(w, a, m, b, h); else if (m1.actor) m1_stop(1);
    static const char *cl; if (!cl) { cl = getenv("MAD2_M1CLIP"); if (!cl) cl = ""; }                         /* test: play one animation all the time */
    if (*cl) { const struct m1clip *c = m1_find(mad2_m1[w].name, cl); struct timespec n; clock_gettime(CLOCK_MONOTONIC, &n);
        static int pr; if (!pr++) { u32 cb = rd32(h + 0x6c), sk = rd32(cb + 0xc); float *M = (float *)(xrc_mem + rd32(cb + 0x14)); fprintf(stderr, "mad2-m1: clip %p bones %u bone0 %g %g %g / %g %g %g\n", (void *)c, rd32(rd32(sk + 0xc) + 8), M[0], M[5], M[10], M[12], M[13], M[14]); }
        if (c) { m1_pose.c = c; m1_pose.t = fmodf(n.tv_sec % 1000 + n.tv_nsec * 1e-9f, m1_len(c)); m1_pose.loop = 1; m1_pose.w = 1; m1_pose.pc = NULL; mad2_pose_for = rd32(h + 0x6c); } }
    if (lg) { static float old[10]; if (memcmp(old, f, 40)) { memcpy(old, f, 40); fprintf(stderr, "mad2-m1: %s", mad2_m1[w].name); for (int i = 0; i < 10; i++) fprintf(stderr, " %g", f[i]); fprintf(stderr, "\n"); }
        static int n; if (v > 5 && n++ < 60) fprintf(stderr, "mad2-m1: up %.2f\n", v); }
    #undef IN
    return 1;
}
static void cw_frame(void);      /* native_claws.h */
static void mad2_mad1_moves(void) { extern int mad2_sb_level; if (mad2_sb_level) return; /* shuffleboard: the buttons mean something else */ if (!m1_frame() && (m1.actor || mad2_pose_for > 1)) m1_stop(0); cw_frame(); }          /* 1: native_mad1play.h hides the body */        /* no player any more: level change, menu */
#endif
