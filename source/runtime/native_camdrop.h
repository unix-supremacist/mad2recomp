/* The debug camera's "Drop Player" (FlyaroundCamController.ai, global.level.bld): the game puts the player 15 feet in front of the camera, whatever is there. Over a gap, behind the edge of the level or inside
 * a rock he then falls out of the world for good. Here he gets ground under his feet, between two ticks (native_tick60.h: mad2_eng_hook), in every level and without a changed level file:
 * - something solid between the camera and the place: in front of it;
 * - ground below: he falls there, as before;
 * - none: on the nearest firm ground, above or around (the place was inside a hill or beside the level);
 * - none at all: back to where he was when the camera was opened.
 * Also dr_link(): that the camera knows of a player at all after the first level.
 * For two seconds afterwards somebody who goes through that ground anyway is put on it again. MAD2_DROP=0: as the game does it. */
#ifndef NATIVE_CAMDROP_H
#define NATIVE_CAMDROP_H
#define DR_DOWN 120.f      /* meters */
#define DR_UP 60.f
static float m1_ray(const float *a, const float *b, float *n);      /* native_mad1moves.h: 0..1 = part of the way, 1 = free */
static struct { u32 cam, mode, vec; unsigned loads; u32 mgr; int open, watch, again, link; float eye[3], home[3], spot[3], floor; int have_home, have_eye, have_floor; } mad2_dr;

static void dr_look(u32 a) { if (!mad2_dr.cam && ch_isactor(a) && !strncasecmp(ch_base(ch_name(ch_rd(a + CH_SCRIPT))), "FlyaroundCam", 12)) mad2_dr.cam = a; }
/* A level's PlayerUIController.ai tells the camera script at its start who the player's display and the "Player Switcher" are. When a level is loaded after another one (Restart, the map), the
 * camera script gets its variables only after that: it then believes that there is no player, and offers neither "Drop Player" nor "Reset". So this is made up for here. */
static u32 dr_ui[2];
static void dr_look2(u32 a) { static const char *const N[2] = { "Player UI Controller", "Player Switcher" }; for (int k = 0; k < 2; k++) if (ch_isactor(a) && !strcmp(ch_name(a), N[k])) if (!dr_ui[k]) dr_ui[k] = a; }
static int dr_link(void) {      /* 1 = nothing left to do */
    static const char *const V[2] = { "player UI controller", "player switcher ref" }; u32 at[2] = { 0, 0 }, l = ch_rd(mad2_dr.cam + CH_VARS);
    for (int i = 0, n = ch_count(l); i < n; i++) { u32 v = ch_get(l, i); if (v && t60_ok(v, 0x28)) for (int k = 0; k < 2; k++) if (!strcmp(ch_name(v), V[k])) at[k] = v; }
    if (!at[0] || !at[1]) return 1;
    if (rd32(at[0] + 0x24) && rd32(at[1] + 0x24)) return 1;
    dr_ui[0] = dr_ui[1] = 0; ch_walk(dr_look2); if (!dr_ui[0] || !dr_ui[1]) return 0;
    for (int k = 0; k < 2; k++) if (!rd32(at[k] + 0x24)) ch_assign(at[k] + 0x24, dr_ui[k]);
    fprintf(stderr, "mad2-camera: the level's player made known to the debug camera\n"); return 1;
}
static u32 dr_mode(void) {      /* the script's variable "cam flyaround mode" */
    u32 l = ch_rd(mad2_dr.cam + CH_VARS); int n = ch_count(l);
    for (int i = 0; i < n; i++) { u32 v = ch_get(l, i); if (v && t60_ok(v, 0x28) && !strcmp(ch_name(v), "cam flyaround mode")) return v; }
    return 0;
}
static int dr_floor(float x, float z, float top, float low, float *y) {      /* the first floor from top to low that can be stood on */
    float a[3] = { x, top, z }, b[3] = { x, low, z }, n[3];
    for (int i = 0; i < 8 && a[1] > low + .1f; i++) { float r = m1_ray(a, b, n); if (r >= 1) return 0; float h = a[1] + (b[1] - a[1]) * r; if (n[1] >= .7f) { *y = h; return 1; } a[1] = h - .05f; }
    return 0;
}
static int dr_firm(float x, float z, float y) {      /* not on the brink: ground on all four sides too */
    float h; for (int i = 0; i < 4; i++) if (!dr_floor(x + (i == 0) - (i == 1), z + (i == 2) - (i == 3), y + 1.5f, y - 1.5f, &h)) return 0;
    return 1;
}
static int dr_place(const float *eye, const float *want, float *o, float *ground) {      /* 0 = as it is, 1 = o is better, -1 = no ground anywhere */
    static const struct { float r; int n; } ring[] = { { 1.5f, 8 }, { 3, 12 }, { 5, 14 }, { 8, 18 }, { 12, 22 }, { 17, 26 }, { 24, 30 }, { 33, 34 }, { 45, 36 }, { 60, 40 }, { 80, 44 }, { 110, 48 } };
    float p[3], n[3], y, best = 1e9f; memcpy(p, want, 12); int moved = 0;
    if (!(fabsf(p[1] - eye[1]) < 200.f)) { p[1] = eye[1]; moved = 1; }      /* (the game's own height for "no ground" is -1.7e38) */
    float d[3] = { p[0] - eye[0], p[1] - eye[1], p[2] - eye[2] }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), r = l > .01f ? m1_ray(eye, p, n) : 1;
    if (r < 1) { r -= .9f / l; if (r < 0) r = 0; for (int k = 0; k < 3; k++) p[k] = eye[k] + d[k] * r; moved = 1; }
    memcpy(o, p, 12);
    if (dr_floor(p[0], p[2], p[1] + .4f, p[1] - DR_DOWN, &y)) { *ground = y; if (p[1] < y + .1f) { o[1] = y + .1f; moved = 1; } return moved; }
    if (dr_floor(p[0], p[2], p[1] + DR_UP, p[1], &y)) { best = y - p[1]; *ground = y; o[1] = y + .3f; }      /* the place is inside a hill: its top, unless something is nearer */
    for (unsigned k = 0; k < sizeof ring / sizeof *ring && ring[k].r < best; k++) for (int i = 0; i < ring[k].n; i++) {
        float w = 6.2831853f * i / ring[k].n, x = p[0] + ring[k].r * sinf(w), z = p[2] + ring[k].r * cosf(w);
        for (int up = 0; up < 2; up++) {      /* at about this height or lower; from high above */
            if (!dr_floor(x, z, p[1] + (up ? 40 : 4), p[1] - DR_DOWN, &y)) continue;
            float e = y - p[1], q = sqrtf(ring[k].r * ring[k].r + e * e); if (q >= best || !dr_firm(x, z, y)) continue;
            best = q; o[0] = x; o[1] = y + .3f; o[2] = z; *ground = y; }
    }
    return best < 1e9f ? 1 : -1;
}
static void dr_put(u32 a, const float *p) {
    u32 f = rd32(rd32(a) + 0x74); if (!mad2_dr.vec && !(mad2_dr.vec = guest_try_alloc(16))) return;
    if (!translation_of(f)) return;
    memcpy(xrc_mem + mad2_dr.vec, p, 12); CH_CALL(f, a, mad2_dr.vec, 0);
}
static float dr_far(const float *a, const float *b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
static int mad2_put_on; static u32 mad2_put_who; static float mad2_put_at[3];
static void mad2_drop_service(XCtx *c) {      /* before every handleEvents of the main loop */
    if (mad2_put_on) { ch_init(); if (mad2_ch.ready && t60_ok(mad2_put_who, 0x170) && ch_isactor(mad2_put_who)) { ch_sp = (c->esp - 0x800) & ~15u; dr_put(mad2_put_who, mad2_put_at); } mad2_put_on = 0; }          /* native_mad1play.h: the game's own "set position", a body at rest does not notice a place written into it */
    static int on = -1; if (on < 0) on = !getenv("MAD2_DROP") || *getenv("MAD2_DROP") != '0'; if (!on) return;
    static unsigned tick, seen; if (seen == t60_ticks) return; seen = t60_ticks; tick++;
    if (mad2_dr.loads != (unsigned)mad2_cv_loads || mad2_dr.mgr != mad2_place_mgr) { u32 v = mad2_dr.vec; memset(&mad2_dr, 0, sizeof mad2_dr); mad2_dr.vec = v; mad2_dr.loads = (unsigned)mad2_cv_loads; mad2_dr.mgr = mad2_place_mgr; tick = 1; return; }      /* another level */
    if (!mad2_place_mgr || (!mad2_dr.mode && tick % 60)) return;
    ch_init(); if (!mad2_ch.ready) return; ch_sp = (c->esp - 0x800) & ~15u;
    if (!mad2_dr.mode) { mad2_dr.cam = 0; ch_walk(dr_look); if (mad2_dr.cam) mad2_dr.mode = dr_mode(); if (!mad2_dr.mode) return; }
    if (!t60_ok(mad2_dr.mode, 0x28) || strcmp(ch_name(mad2_dr.mode), "cam flyaround mode")) { mad2_dr.mode = 0; return; }
    if (mad2_dr.link < 1200 && ++mad2_dr.link % 60 == 0 && dr_link()) mad2_dr.link = 1200;
    int open = rd32(mad2_dr.mode + 0x24) != 0; u32 p = ch_player(); if (p && !t60_ok(p, 0x170)) p = 0;
    float at[3]; if (p) memcpy(at, xrc_mem + p + CH_WORLD + 0x30, 12);
    if (open) { mad2_dr.watch = 0; mad2_dr.have_eye = ch_eye(mad2_dr.eye); if (!mad2_dr.open && !mad2_dr.have_home && p) { memcpy(mad2_dr.home, at, 12); mad2_dr.have_home = 1; } mad2_dr.open = 1; return; }
    if (mad2_dr.open) { mad2_dr.open = 0; mad2_dr.watch = 240; mad2_dr.have_floor = mad2_dr.again = 0; }
    if (!mad2_dr.watch) { if (p) { memcpy(mad2_dr.home, at, 12); mad2_dr.have_home = 1; } return; }
    mad2_dr.watch--; if (!p) return;
    if (!mad2_dr.have_floor) {
        if (!mad2_dr.have_eye || (mad2_dr.have_home && dr_far(at, mad2_dr.home) < 1.f)) return;      /* not dropped yet, or put back to where he was */
        float o[3], g = 0; int r = dr_place(mad2_dr.eye, at, o, &g);
        if (r < 0 && !mad2_dr.have_home) { mad2_dr.watch = 0; return; }
        if (r < 0) { memcpy(o, mad2_dr.home, 12); g = o[1]; }
        fprintf(stderr, "mad2-camera: dropped at %.1f %.1f %.1f, ground at %.1f%s", at[0], at[1], at[2], g, r ? "" : "\n"); if (r) fprintf(stderr, "; %s: %.1f %.1f %.1f, %.1f m away\n", r < 0 ? "none around, back to" : "put to", o[0], o[1], o[2], dr_far(at, o));
        if (r) dr_put(p, o);
        memcpy(mad2_dr.spot, o, 12); mad2_dr.floor = g; mad2_dr.have_floor = 1; if (mad2_dr.watch > 150) mad2_dr.watch = 150; return;
    }
    if (at[1] < mad2_dr.floor - 2.5f && hypotf(at[0] - mad2_dr.spot[0], at[2] - mad2_dr.spot[2]) < 4.f) {      /* through the ground */
        float o[3]; memcpy(o, mad2_dr.spot, 12); o[1] = mad2_dr.floor + .5f; if (++mad2_dr.again > 3 && mad2_dr.have_home) memcpy(o, mad2_dr.home, 12);
        fprintf(stderr, "mad2-camera: went through the ground at %.1f %.1f %.1f, put to %.1f %.1f %.1f\n", at[0], at[1], at[2], o[0], o[1], o[2]); dr_put(p, o); if (mad2_dr.again > 3) mad2_dr.watch = 0; else mad2_dr.watch = 150; }
}
#endif
