/* Objects of the level by their script: found in the lists of the engine and moved by its own function (table of an AbstractPlacement: +0x70 = where it is, +0x74 = put there), between two ticks (mad2_eng_hook).
 * No level file is changed for this, so it works in every level.
 *
 * Repulser cheats (Cheat_CoinRepulser ... == 2), the reverse of the magnets: what the player comes close to runs away from them, over the ground, slower than somebody running, and at most OB_LEASH from its place, so
 * everything can still be caught. It goes back when the player is gone. Of a magnet and its repulser only the one switched on last works. Bodies (durians, cubs) have no such place: they go in small steps, and the
 * physics pushes them out of walls. */
#ifndef NATIVE_OBJECTS_H
#define NATIVE_OBJECTS_H
enum { OB_COIN, OB_MONKEY, OB_DURIAN, OB_CUB, OB_FRUIT, OB_KINDS };
#define OB_MAX 1024
#define OB_RANGE 8.f       /* meters */
#define OB_LEASH 12.f
static const struct { const char *script; int kind; } ob_scripts[] = { { "Generic_Coin.ai", OB_COIN }, { "MonkeyPickup.ai", OB_MONKEY }, { "Veggie5.ai", OB_DURIAN }, { "RoP_Cub.ai", OB_CUB }, { "Pepper.ai", OB_FRUIT }, { "Marty_GrassPickup.ai", OB_FRUIT } };
static const struct { int cheat, magnet; float speed, reach; int leash; } ob_kind[OB_KINDS] = {      /* reach: from here on it is caught (a coin slides to the player from 7 feet on by itself) */
    { CV_COINREPULSER, CV_COINMAGNET, 8.f, 2.2f, 1 }, { CV_MONKEYREPULSER, CV_MONKEYMAGNET, 8.f, 1.6f, 1 }, { CV_DURIANREPULSER, CV_DURIAN, 4.f, 1.f, 0 }, { CV_CUBREPULSER, CV_CUBMAGNET, 3.f, 1.2f, 0 }, { CV_FRUITREPULSER, CV_FRUITMAGNET, 8.f, 1.2f, 1 } };
static struct { struct ob_one { u32 a; int kind; float home[3]; } o[OB_MAX]; int n, on; unsigned loads; u32 mgr, vec; } mad2_ob;

/* a level is being played: no title, no menu, not paused, no scene */
static int g_mouse_capture_want;
static int mad2_in_play(void) {
    static u32 o, s; static double next; int scene = 0;
    if (o && o < g_heap_top - 0x40u && rd32(o + 8) == s && s < g_heap_top - 16u && !memcmp(xrc_mem + s, "Cutscene State", 15)) scene = (s32)rd32(o + 0x24) > 0;
    else { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); double now = t.tv_sec + t.tv_nsec / 1e9; if (now >= next) { next = now + 2; o = mad2_cv_find("Cutscene State", 0xffff, &s); if (o) scene = (s32)rd32(o + 0x24) > 0; } }
    return g_mouse_capture_want && !scene && !mad2_paused();
}
static float *ob_at(u32 a) { return (float *)(xrc_mem + a + CH_WORLD + 0x30); }
static void ob_put(u32 a, const float *p) { u32 f = rd32(rd32(a) + 0x74); if (!translation_of(f)) return; memcpy(xrc_mem + mad2_ob.vec, p, 12); CH_CALL(f, a, mad2_ob.vec, 0); }
static void ob_look(u32 a) {
    if (!ch_isactor(a) || mad2_ob.n >= OB_MAX) return;
    const char *s = ch_base(ch_name(ch_rd(a + CH_SCRIPT))); if (!*s) return;
    for (unsigned k = 0; k < sizeof ob_scripts / sizeof *ob_scripts; k++) if (!strcasecmp(s, ob_scripts[k].script)) {
        for (int i = 0; i < mad2_ob.n; i++) if (mad2_ob.o[i].a == a) return;
        struct ob_one *o = &mad2_ob.o[mad2_ob.n++]; o->a = a; o->kind = ob_scripts[k].kind; memcpy(o->home, xrc_mem + a + CH_ORIGIN + 0x30, 12); return; }
}
static void ob_repulse(const float *pl, float dt) {
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_OBJECT_LOG") ? atoi(getenv("MAD2_OBJECT_LOG")) : 0; static double next; int say = lg && mad2_game_clock >= next; if (say) next = mad2_game_clock + 1;
    if (say && lg > 1) { int t[OB_KINDS][5] = { { 0 } }; for (int i = 0; i < mad2_ob.n; i++) t[mad2_ob.o[i].kind][(unsigned)ch_state(mad2_ob.o[i].a) % 5]++;
        for (int k = 0; k < OB_KINDS; k++) if (mad2_ob.on >> k & 1) fprintf(stderr, "mad2-objects: kind %d by state: %d %d %d %d %d\n", k, t[k][0], t[k][1], t[k][2], t[k][3], t[k][4]); }
    for (int i = 0; i < mad2_ob.n; i++) {
        struct ob_one *o = &mad2_ob.o[i]; if (!(mad2_ob.on >> o->kind & 1) || !t60_ok(o->a, 0x170)) continue;
        float p[3]; memcpy(p, ob_at(o->a), 12); float x = p[0] - pl[0], z = p[2] - pl[2], d = sqrtf(x * x + z * z); int moved = 0;
        if (say && lg > 1 && d < 12) fprintf(stderr, "mad2-objects: %s state %d, %.1f m away, %.1f above\n", ch_name(o->a), ch_state(o->a), d, p[1] - pl[1]);
        if ((unsigned)ch_state(o->a) > 1) continue;
        if (d < OB_RANGE && fabsf(p[1] - pl[1]) < 6.f && d > ob_kind[o->kind].reach) {
            float s = ob_kind[o->kind].speed * dt / d; p[0] += x * s; p[2] += z * s; moved = 1;
            if (ob_kind[o->kind].leash) { float hx = p[0] - o->home[0], hz = p[2] - o->home[2], h = sqrtf(hx * hx + hz * hz); if (h > OB_LEASH) { p[0] = o->home[0] + hx * OB_LEASH / h; p[2] = o->home[2] + hz * OB_LEASH / h; } }
            if (ob_kind[o->kind].leash) {          /* as high as in its place, or over the ground the player is on where that is higher (the scripts' own hovering would add up) */
                float y = o->home[1]; if (y < pl[1] + .3f) y = pl[1] + .3f; if (y > o->home[1] + 4.f) y = o->home[1] + 4.f; float f = y - p[1], m = 4.f * dt; p[1] += f > m ? m : f < -m ? -m : f; }
        } else if (d > OB_RANGE * 1.5f && ob_kind[o->kind].leash) {
            float hx = o->home[0] - p[0], hz = o->home[2] - p[2], h = sqrtf(hx * hx + hz * hz), s = 4.f * dt; if (h > .05f && h < OB_LEASH + 2.f) { if (s > h) s = h; p[1] += (o->home[1] - p[1]) * s / h; p[0] += hx * s / h; p[2] += hz * s / h; moved = 1; }
        }
        if (moved) ob_put(o->a, p);
        if (say && moved) fprintf(stderr, "mad2-objects: %s kind %d %.1f m away, %.1f from its place, at %.1f %.1f %.1f\n", ch_name(o->a), o->kind, d, hypotf(p[0] - o->home[0], p[2] - o->home[2]), p[0], p[1], p[2]);
    }
}
static void mad2_ob_service(XCtx *c) {      /* before every handleEvents of the main loop */
    static int was; static double clock; int on = 0; double dt = mad2_game_clock - clock; clock = mad2_game_clock;
    for (int k = 0; k < OB_KINDS; k++) {
        static int r0[OB_KINDS], m0[OB_KINDS]; int r = mad2_cv_on(ob_kind[k].cheat), m = mad2_cv_on(ob_kind[k].magnet);
        if (r && m) { int off = r0[k] && !m0[k] ? ob_kind[k].cheat : ob_kind[k].magnet; wr32(mad2_cv[off].obj + 0x24, 1); r = off != ob_kind[k].cheat; m = !r; }      /* the one switched on last */
        r0[k] = r; m0[k] = m; if (r) on |= 1 << k;
    }
    mad2_ob.on = on; if (!on && !was) return;
    ch_init(); if (!mad2_ch.ready) return; ch_sp = (c->esp - 0x800) & ~15u;
    if (mad2_ob.loads != (unsigned)mad2_cv_loads || mad2_ob.mgr != mad2_place_mgr) { mad2_ob.loads = (unsigned)mad2_cv_loads; mad2_ob.mgr = mad2_place_mgr; mad2_ob.n = 0; was = 0; return; }      /* another level */
    if (!mad2_place_mgr) return;
    if (!mad2_ob.vec && !(mad2_ob.vec = guest_try_alloc(16))) return;
    static int tick; if (!was || ++tick >= 60) { tick = 0; mad2_ob.n = 0; ch_walk(ob_look); }      /* (new ones come up, others end) */
    was = 1; u32 p = ch_player(); if (!p || dt <= 0 || !mad2_in_play()) return;
    ob_repulse(ob_at(p), dt > .1 ? .1f : (float)dt); was = on != 0;
}
#endif
