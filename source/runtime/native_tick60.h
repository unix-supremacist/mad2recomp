/* An option to compare with, off by default: the game's logic runs at a fixed rate whatever the frame rate, and the pictures in between show moving things and the camera
 * part of the way. MAD2_TICK60=N: N steps a second, 10 to 1000; 1 = 60 (launcher: Game logic; menu: Graphics). MAD2_TICK60_SMOOTH=0: no pictures in between.
 * The recomp's own way is one step per picture and every line that counted pictures corrected (docs/PHYSICS-NOTES.md).
 * One thing works in both ways: the landing speed boost of the original is kept by default (t60_run; mad2patch Boost=1). MAD2_LANDING_SLIDE=0 removes it (menu: Graphics, "No speed boost out of a landing", off by default); MAD2_LANDING_LOG=1 lists the landings.
 * After mad2fps.dll, a mod for the original game by setlore (its way of doing it, its checks and its numbers); here without its sound fixes, which the recomp has in its own way.
 *
 * The main loop calls igInsightCore::handleEvents (clock, input, then all managers: scripts, characters, physics, camera, sprites), then drawFrame. The first is left out until 1/60 s is over;
 * the second gets matrices from between the last two ticks and has them put back afterwards. With fewer pictures than about the rate + 8 % and while nothing is drawn (loading) everything runs as without it.
 * mad2_eng_hook() is also where native_charswitch.h does its work: between two ticks nothing of the game is running. */
#ifndef NATIVE_TICK60_H
#define NATIVE_TICK60_H
static struct { u32 tick, draw, place, timer, viewport, scene, state; int on, smooth, slide; } mad2_eng;      /* on (0 or the steps a second), smooth, slide may change at any time (menu) */
static u32 mad2_place_mgr;      /* PlacementRTManager whose update ran last */
static inline int mad2_eng_hooked(u32 t) { return t && (t == mad2_eng.tick || t == mad2_eng.draw || t == mad2_eng.place); }
#define GF(a) (*(float *)(xrc_mem + (u32)(a)))
static double t60_step(void) { return 1.0 / (mad2_eng.on > 1 ? mad2_eng.on : 60); }
#define T60 t60_step()
static int mad2_t60_rate(const char *e) { int n = e ? atoi(e) : 0; return n == 1 ? 60 : n < 10 ? 0 : n > 1000 ? 1000 : n; }
static double mad2_t60_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static int t60_ok(u32 a, u32 n) {
    if (a >= 0x80000000u) return g_heap_top > 0x80000000u && (u64)a + n <= g_heap_top;
    for (unsigned i = 0; i < nmodules; i++) if (a >= modules[i].base && (u64)a + n <= (u64)modules[i].base + modules[i].size) return 1;
    return 0;
}
static void mad2_eng_init(void) {
    const char *e; const char *core = "igInsight.dll", *al = "AlchemyCommonLib.dll";
    mad2_eng.on = mad2_t60_rate(getenv("MAD2_TICK60")); mad2_eng.smooth = !((e = getenv("MAD2_TICK60_SMOOTH")) && *e == '0'); mad2_eng.slide = 1; if (((e = getenv("MAD2_LANDING_SLIDE")) || (e = getenv("MAD2_TICK60_SLIDE"))) && *e) mad2_eng.slide = *e != '0';
    u32 t = mad2_oob_export(core, "?handleEvents@igInsightCore@Insight@Gap@@QAEXXZ"), d = mad2_oob_export(core, "?drawFrame@igInsightCore@Insight@Gap@@QAEXXZ");
    mad2_eng.timer = mad2_oob_export("igCore.dll", "?getElapsedTicks@igTimer@Core@Gap@@QBEIXZ"); mad2_eng.scene = mad2_oob_export(al, "?_curScene@sceneState@AlchemyCommonLib@Gap@@0PAV123@A");
    mad2_eng.state = mad2_oob_export(al, "?_traverseStateVec@sceneState@AlchemyCommonLib@Gap@@0HA"); mad2_eng.viewport = mad2_oob_export("ViewportInfoLib.dll", "?getDefaultViewport@ViewportInfo@TFBViewportInfo@Gap@@SAPAV123@XZ");
    if (!t || !d || !mad2_eng.timer || !mad2_eng.scene || !mad2_eng.state || !mad2_eng.viewport || rd32(t) != 0x5608ec83u || rd32(d) != 0x560cec83u) { fprintf(stderr, "mad2-tick60: another engine, not available\n"); return; }
    mad2_eng.tick = t; mad2_eng.draw = d; mad2_eng.place = mad2_oob_export("PlacementRTLib.dll", "?update@PlacementRTManager@TFBPlacement@Gap@@UAEXXZ");
    if (mad2_eng.on) fprintf(stderr, "mad2-tick60: %d steps a second%s\n", mad2_eng.on, mad2_eng.smooth ? ", smooth pictures" : "");
    if (mad2_eng.slide) fprintf(stderr, "mad2-tick60: speed boosts out of a landing as in the original\n");
}
static double t60_base, t60_last, t60_avg = 1.0 / 60; static int t60_fast, t60_drawn = 1; static u32 t60_ticks; static unsigned long t60_skipped;
static float t60_dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* The landing slide (jump boost) of the original: when a step ends exactly at the ground, the next one turns the whole fall into speed forward. Seen from outside: falling before, not after, faster sideways,
 * and as fast in all as before. Then the speed sideways is put back. */
static u32 t60_speed(void) {      /* of the player: current level -> ... -> its ActorInfo -> body */
    static const u32 way[] = { 0x1a030, 0x1c, 0x20, 0x148, 8, 0x160 }; static Module *m; if (!m && !(m = module_by_name("ActorInfoLib.dll"))) return 0;
    u32 a = m->base; for (int i = 0; i < 6; i++) { if (!t60_ok(a + way[i], 4)) return 0; a = rd32(a + way[i]); if (a < 0x10000u) return 0; }
    return t60_ok(a + 0x58, 12) ? a + 0x58 : 0;
}
static void t60_run(XCtx *c, u32 target, void (*call)(XCtx *, u32)) {
    u32 v = t60_speed(); float w[3], n[3]; if (v) memcpy(w, xrc_mem + v, 12);
    call(c, target);
    if (!v || !(w[1] < -6) || t60_speed() != v) return;
    memcpy(n, xrc_mem + v, 12); if (!(n[1] > 0.4f * w[1] && n[1] < 4)) return;
    float h = sqrtf(w[0] * w[0] + w[2] * w[2]), g = sqrtf(n[0] * n[0] + n[2] * n[2]); int boost = g > h + 1 && t60_dot(n, n) > 0.6f * t60_dot(w, w);
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_LANDING_LOG") != NULL;
    if (lg) fprintf(stderr, "mad2-landing: down %.1f, sideways %.1f -> %.1f%s\n", -w[1], h, g, !boost ? "" : mad2_eng.slide ? " BOOST" : " boost taken out");
    if (boost && !mad2_eng.slide) { h /= g; for (int i = 0; i < 3; i++) n[i] *= h; memcpy(xrc_mem + v, n, 12); }
}
static void t60_tick(XCtx *c, u32 target, void (*call)(XCtx *, u32)) {
    mad2_pace_tick();
    double t = mad2_t60_now(), f = t - t60_last; t60_last = t; u32 core = c->ecx;
    if (f > 0 && f < 0.1) t60_avg += (f - t60_avg) * 0.05;
    if (t60_fast ? t60_avg > 0.948 * T60 : t60_avg < 0.888 * T60) { t60_fast = !t60_fast; t60_base = t - T60; }
    if (!mad2_eng.on || !t60_fast || !t60_drawn) {
        t60_base = t; t60_drawn = 0; t60_ticks++;
        mad2_mouse_tick_begin(0, 1.0, !mad2_eng.on && t60_fast);
        t60_run(c, target, call);
        mad2_mouse_tick_end();
        return;
    }
    double due = t - t60_base;
    if (due < T60) { t60_skipped++; c->eip = rd32(c->esp); c->esp += 4; return; }      /* not yet */
    double share = 1.0;
    if (due < 3 * T60) { share = due / T60; t60_base += T60; due = T60; if (share < 1) share = 1; }
    else t60_base = t;                 /* behind by a little: one tick per picture until even. By a lot: one long step, like the game */
    u32 el = call_guest_ecx(mad2_eng.timer, rd32(core + 0x30), 0, 0, 0, 0, (c->esp - 0x800) & ~15u);
    GF(core + 0x38) = (float)(el * 3.814697265625e-6 - due);                                /* the game takes the time since this as the length of the frame */
    t60_drawn = 0; t60_ticks++;
    if (mad2_eng.on > 60) mad2_mouse_tick_begin(0, 1.0, 1);      /* more than 60 steps a second: use the 60 Hz mouse allocation */
    else { mad2_mouse_tick_begin(1, share, 0); }
    t60_run(c, target, call);
    mad2_mouse_tick_end();
}

/* The matrices of the last tick and the one before, by object */
struct t60_seen { u32 obj, mesh; float was[16], is[16]; };
enum { T60N = 8192 }; static struct t60_seen t60_tab[2][T60N], t60_cam; static int t60_cur; static u32 t60_seen_tick; static float t60_fov_was, t60_fov_is;
static struct t60_seen *t60_find(struct t60_seen *t, u32 o, int add) {
    u32 h = (o >> 4) * 2654435761u >> 19;
    for (int i = 0; i < 64; i++, h = (h + 1) & (T60N - 1)) { if (t[h].obj == o) return t + h; if (!t[h].obj) { if (!add) return 0; t[h].obj = o; return t + h; } }
    return 0;
}
static int t60_far(const float *a, const float *b) { float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; double far_ = 180 * T60; return !(t60_dot(d, d) < far_ * far_); }      /* 3 m in 1/60 s: put somewhere else */
static int t60_axes(float *o, const float *p, const float *q, float a) {      /* the three axes part of the way, lengths kept; 0: turned too far */
    for (int r = 0; r < 12; r += 4) {
        float lp = sqrtf(t60_dot(p + r, p + r)), lq = sqrtf(t60_dot(q + r, q + r)), v[3], l;
        if (!(t60_dot(p + r, q + r) >= 0.5f * lp * lq)) return 0;
        for (int i = 0; i < 3; i++) v[i] = p[r + i] + (q[r + i] - p[r + i]) * a;
        l = sqrtf(t60_dot(v, v)); l = l > 1e-9f ? (lp + (lq - lp) * a) / l : 1;
        for (int i = 0; i < 3; i++) o[r + i] = v[i] * l;
    }
    return 1;
}
static void t60_between(float *o, const float *p, const float *q, float a) {      /* o holds q */
    if (t60_far(p + 12, q + 12)) return;
    float m[16]; memcpy(m, q, 64); if (t60_axes(m, p, q, a)) memcpy(o, m, 48);
    for (int i = 12; i < 15; i++) o[i] = p[i] + (q[i] - p[i]) * a;
}
static void t60_eye(float *c, const float *m) { for (int i = 0; i < 3; i++) c[i] = -t60_dot(m + 12, m + 4 * i); }
static void t60_view(float *o, const float *p, const float *q, float a) {
    float c[3], d[3], m[16] = { 0 };
    for (int i = 0; i < 12; i += 4) { float x = sqrtf(t60_dot(q + i, q + i)), y = sqrtf(t60_dot(p + i, p + i)); if (!(x > 0.99f && x < 1.01f && y > 0.99f && y < 1.01f)) return; }
    t60_eye(c, p); t60_eye(d, q);
    if (t60_far(c, d) || !t60_axes(m, p, q, a) || t60_dot(p, q) < 0.9f || t60_dot(p + 4, q + 4) < 0.9f || t60_dot(p + 8, q + 8) < 0.9f) return;      /* a cut */
    for (int i = 0; i < 3; i++) c[i] += (d[i] - c[i]) * a;
    float s = t60_dot(m, m + 4); for (int i = 0; i < 3; i++) m[4 + i] -= s * m[i];      /* right angles again */
    s = 1 / sqrtf(t60_dot(m + 4, m + 4)); for (int i = 0; i < 3; i++) m[4 + i] *= s;
    float x[3] = { m[1] * m[6] - m[2] * m[5], m[2] * m[4] - m[0] * m[6], m[0] * m[5] - m[1] * m[4] }; s = t60_dot(x, m + 8) < 0 ? -1 : 1;
    for (int i = 0; i < 3; i++) m[8 + i] = s * x[i];
    for (int r = 0; r < 12; r += 4) for (int i = 0; i < 3; i++) o[r + i] = m[r + i];
    for (int i = 0; i < 3; i++) o[12 + i] = -(c[0] * m[i] + c[1] * m[4 + i] + c[2] * m[8 + i]);
}
/* A white fade (the flash of a reached goal) is drawn only if its strength is not the one drawn last (ViewerCommonLib +0xcae3): in all pictures of a tick but the first it was missing */
static void t60_fades(int fresh) {
    static u32 white; static int looked; static float was;
    if (!white) { if (looked) return; looked = 1; Module *m = module_by_name("ViewerCommonLib.dll"); if (!m || (rd32(m->base + 0xcae3) & 0xffff) != 0x05d9 || rd32(m->base + 0xcae5) != m->base + 0xb1f44) return; white = m->base + 0xb1f44; was = GF(white); }
    if (fresh) was = GF(white); else GF(white) = was;
}
/* Movie clips in the picture (the logos): drawing a clip that is not loaded yet hides its sprite until the next tick, and drawing a hidden sprite closes its clip (flushSprite, ViewerCommonLib +0x1d760).
 * The game draws once a tick, so by then the clip is loaded. With a second picture in the same tick it was closed again before it could load, over and over: black. So in the pictures of a tick after
 * the first a hidden sprite is left alone (source/patches/ViewerCommonLib.clips.edit). After setlore's mad2fps.dll as well. */
u32 mad2_t60_again;
static void t60_draw(XCtx *c, u32 target, void (*call)(XCtx *, u32)) {
    static u32 put[T60N], faded; static float keep[T60N][16]; int n = 0; u32 fovat = 0; float fov = 0;
    if (!mad2_eng.on) { t60_seen_tick = 0; mad2_names_enter(); call(c, target); mad2_names_leave(); t60_drawn = 1; return; }
    int fresh = t60_seen_tick != t60_ticks, next = t60_seen_tick + 1 == t60_ticks; float a = (float)((mad2_t60_now() - t60_base) / T60);
    if (a < 0) a = 0; if (a > 1 || !t60_fast || !mad2_eng.smooth) a = 1;
    t60_fades(faded != t60_ticks); faded = t60_ticks;
    u32 scene = rd32(mad2_eng.scene), st = rd32(mad2_eng.state);
    if (scene && st < 8 && t60_ok(scene, 0x50)) {
        struct t60_seen *old = t60_tab[t60_cur], *t = fresh ? t60_tab[t60_cur ^ 1] : old;
        if (fresh) { memset(t, 0, sizeof t60_tab[0]); t60_cur ^= 1; t60_seen_tick = t60_ticks; }
        for (u32 l = 0x44; l <= 0x48; l += 4) {       /* the scene's objects with a model; particles */
            u32 list = rd32(scene + l); if (!list || !t60_ok(list, 0x18)) continue;
            u32 cnt = rd32(list + 8), o = rd32(list + 0x14); if (!cnt || cnt > 65536 || !t60_ok(o, cnt * 4)) continue;
            for (u32 i = 0; i < cnt; i++) {
                u32 ob = rd32(o + 4 * i); if (!ob || !t60_ok(ob, 0x3c + 20 * st)) continue;
                u32 m = rd32(ob + 0x24); if (!m || !t60_ok(m + 64 * st, 64)) continue; m += 64 * st;
                struct t60_seen *s = t60_find(t, ob, fresh); if (!s) continue;
                u32 fl = ob + 0x28 + 20 * st;         /* 4 = "build the particles' mesh": set by every tick, used up by drawing, and without it the mesh is gone */
                if (fresh) s->mesh = rd32(fl) & 4; else if (s->mesh) wr32(fl, rd32(fl) | s->mesh);
                if (fresh) { struct t60_seen *b = next ? t60_find(old, ob, 0) : 0; memcpy(s->is, xrc_mem + m, 64); memcpy(s->was, b ? b->is : s->is, 64); }
                if (a >= 1 || n >= T60N || !memcmp(s->was, s->is, 64) || memcmp(xrc_mem + m, s->is, 64)) continue;
                put[n] = m; memcpy(keep[n++], xrc_mem + m, 64); t60_between((float *)(xrc_mem + m), s->was, s->is, a);
            }
        }
        u32 v = call_guest(mad2_eng.viewport, 0, 0, 0, 0, (c->esp - 0x800) & ~15u);
        if (v && t60_ok(v, 0x160 + 20 * st) && rd32(v + 0x13c) && t60_ok(rd32(v + 0x13c) + 64 * st, 64)) {
            u32 w = rd32(v + 0x13c) + 64 * st, f = v + 0x140 + 20 * st + 8;
            if (fresh) { int k = next && t60_cam.obj == v; memcpy(t60_cam.was, k ? (void *)t60_cam.is : xrc_mem + w, 64); t60_fov_was = k ? t60_fov_is : GF(f); memcpy(t60_cam.is, xrc_mem + w, 64); t60_fov_is = GF(f); t60_cam.obj = v; }
            if (a < 1 && t60_cam.obj == v && n < T60N && !memcmp(xrc_mem + w, t60_cam.is, 64)) {
                put[n] = w; memcpy(keep[n++], xrc_mem + w, 64); t60_view((float *)(xrc_mem + w), t60_cam.was, t60_cam.is, a);
                if (fabsf(t60_fov_was - t60_fov_is) < 3) { fovat = f; fov = GF(f); GF(f) = t60_fov_was + (t60_fov_is - t60_fov_was) * a; }
            }
        }
    }
    mad2_t60_again = !fresh; mad2_names_enter(); call(c, target); mad2_names_leave(); mad2_t60_again = 0;
    if (fovat) GF(fovat) = fov;
    while (n) { n--; memcpy(xrc_mem + put[n], keep[n], 64); }
    t60_drawn = 1;
    static int lg = -1; static u32 k, k0; static unsigned long s0; if (lg < 0) lg = getenv("MAD2_STEP_LOG") != NULL;
    if (lg && ++k % 1000 == 0) { fprintf(stderr, "mad2-tick60: 1000 pictures, %u ticks, %lu calls left out, last picture %.2f of the way\n", t60_ticks - k0, t60_skipped - s0, a); k0 = t60_ticks; s0 = t60_skipped; }
}
static void mad2_ch_service(XCtx *c);      /* native_charswitch.h */
static void mad2_ob_service(XCtx *c);      /* native_objects.h */
static void mad2_tp_service(XCtx *c);      /* native_twoplayers.h */
static void mad2_drop_service(XCtx *c);      /* native_camdrop.h */
static void mad2_cl_service(void);      /* native_cheatlend.h */
static void mad2_ach_service(XCtx *c);      /* native_achievements.h */
static void mad2_door_place(XCtx *c, u32 mgr), mad2_door_service(XCtx *c);      /* native_doors.h */
static void mad2_rh_service(XCtx *c), mad2_rh_after_place(XCtx *c);      /* native_romhack.h */
static void mad2_clock_before(u32 core), mad2_clock_after(u32 core);      /* native_clockfix.h (test hook) */
#include "native_bench.h"
static int mad2_eng_hook(XCtx *c, u32 target, void (*call)(XCtx *, u32)) {      /* 1: the call is done */
    static __thread int in_tick, in_draw, in_place;
    if (target == mad2_eng.place) { if (in_place) return 0; mad2_place_mgr = c->ecx; mad2_door_place(c, c->ecx); in_place = 1; call(c, target); in_place = 0; mad2_rh_after_place(c); return 1; }
    if (target == mad2_eng.tick) { if (in_tick) return 0; mad2_ch_service(c); mad2_tp_service(c); mad2_ob_service(c); mad2_drop_service(c); mad2_cl_service(); mad2_ach_service(c); mad2_door_service(c); mad2_rh_service(c); mad2_view_service(c); in_tick = 1; mad2_fmod_asked((c->esp - 0x800) & ~15u); { u32 core = c->ecx; mad2_clock_before(core); if (!bn_tick(c, target, call)) t60_tick(c, target, call); mad2_clock_after(core); } mad2_view_after(c); in_tick = 0; return 1; }
    if (in_draw) return 0;
    if (bn_draw(c)) return 1;
    in_draw = 1; t60_draw(c, target, call); in_draw = 0; return 1;
}
#endif
