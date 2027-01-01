/* Objects of the level by their script: found in the lists of the engine and moved by its own function (table of an AbstractPlacement: +0x70 = where it is, +0x74 = put there), between two ticks (mad2_eng_hook).
 * No level file is changed for this, so it works in every level.
 *
 * Repulser cheats (Cheat_CoinRepulser ... == 2), the reverse of the magnets: what the player comes close to runs away from them, over the ground, slower than somebody running, and at most OB_LEASH from its place, so
 * everything can still be caught. It goes back when the player is gone. Of a magnet and its repulser only the one switched on last works. Bodies (durians, cubs) have no such place: they go in small steps, and the
 * physics pushes them out of walls. Monkey and Cub share the Monkey family, Durian and Fruit share the Fruit family (issue #1). */
#ifndef NATIVE_OBJECTS_H
#define NATIVE_OBJECTS_H
extern void mad2_ach_repulsed(int kind);      /* native_achievements.h: 0 coin, 1 monkey, 2 durian, 3 cub, 4 pepper, 5 carrot, 6 mango */
static int mad2_rh_is_extra_actor(u32 a);      /* native_romhack.h */
enum { OB_COIN, OB_MONKEY, OB_DURIAN, OB_CUB, OB_FRUIT, OB_MANGO, OB_KINDS };
enum { OB_FAM_COIN, OB_FAM_MONKEY, OB_FAM_FRUIT, OB_FAMS };
#define OB_MAX 1024
#define OB_RANGE 8.f       /* meters */
#define OB_LEASH 12.f
static const struct { const char *script; int kind; const char *name; } ob_scripts[] = {
    { "Generic_Coin.ai", OB_COIN, 0 }, { "MonkeyPickup.ai", OB_MONKEY, 0 }, { "Veggie5.ai", OB_DURIAN, 0 }, { "RoP_Cub.ai", OB_CUB, 0 },
    { "Pepper.ai", OB_FRUIT, 0 }, { "Marty_GrassPickup.ai", OB_FRUIT, 0 },
    { "Mango_Thrown.ai", OB_MANGO, 0 }, { "Fruit_bullets.ai", OB_MANGO, "Fruit_Bullet_Mango" } };      /* own held/just-thrown ones are filtered by motion below */
static const struct { int cheat, magnet; } ob_fam[OB_FAMS] = {
    { CV_COINREPULSER, CV_COINMAGNET }, { CV_MONKEYREPULSER, CV_MONKEYMAGNET }, { CV_FRUITREPULSER, CV_FRUITMAGNET } };
static const struct { int fam; float speed, reach; int leash; } ob_kind[OB_KINDS] = {      /* reach: from here on it is caught (a coin slides to the player from 7 feet on by itself) */
    { OB_FAM_COIN, 8.f, 2.2f, 1 }, { OB_FAM_MONKEY, 8.f, 1.6f, 1 }, { OB_FAM_FRUIT, 4.f, 1.f, 0 }, { OB_FAM_MONKEY, 3.f, 1.2f, 0 }, { OB_FAM_FRUIT, 8.f, 1.2f, 1 },
    { OB_FAM_FRUIT, 6.f, 0.f, 0 } };
static struct { struct ob_one { u32 a; int kind; u32 id; float home[3], last[3]; unsigned ev, prev; } o[OB_MAX]; int n, on; unsigned loads; u32 mgr, vec; volatile int ask, done; unsigned seed; } mad2_ob;      /* ask: a shuffle is wanted; done: how many changed places in the last one */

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
    for (unsigned k = 0; k < sizeof ob_scripts / sizeof *ob_scripts; k++) if (!strcasecmp(s, ob_scripts[k].script) && (!ob_scripts[k].name || strstr(ch_name(a), ob_scripts[k].name))) {
        for (int i = 0; i < mad2_ob.n; i++) if (mad2_ob.o[i].a == a) return;
        struct ob_one *o = &mad2_ob.o[mad2_ob.n++]; memset(o, 0, sizeof *o); o->a = a; o->kind = ob_scripts[k].kind; o->id = rd32(a + 0xe4); memcpy(o->home, xrc_mem + a + CH_ORIGIN + 0x30, 12); memcpy(o->last, xrc_mem + a + CH_WORLD + 0x30, 12); return; }
}
static int ob_num(u32 p) { float f; memcpy(&f, &p, 4); s32 i = (s32)p; if (i > -(1 << 20) && i < 1 << 20) return i; return f == f && fabsf(f) < 1e9f ? (int)floorf(f) : 0; }
static u32 ob_var(u32 a, const char *name) {
    u32 l = ch_rd(a + CH_VARS); int n = ch_count(l);
    for (int i = 0; i < n; i++) { u32 v = ch_get(l, i); if (v && t60_ok(v, 0x28) && !strcmp(ch_name(v), name)) return v; }
    return 0;
}
static int ob_vn(u32 a, const char *name) { u32 v = ob_var(a, name); return v ? ob_num(rd32(v + 0x24)) : 0; }
static u32 ob_vr(u32 a, const char *name) { u32 v = ob_var(a, name); return v ? rd32(v + 0x24) : 0; }

/* a coin that the player gets in spite of the repulser (achievement). Its number becomes 1000 then; those of an earlier visit are marked when the level has begun, wherever the player is */
static void ob_caught(const float *pl) {
    if (!(mad2_ob.on >> OB_COIN & 1) || mad2_cv_lent[CV_COINREPULSER]) return;
    for (int i = 0; i < mad2_ob.n; i++) { struct ob_one *o = &mad2_ob.o[i]; if (o->kind != OB_COIN || !t60_ok(o->a, 0x170)) continue; u32 id = rd32(o->a + 0xe4); const float *p = ob_at(o->a);
        if (id == 1000 && o->id != 1000 && !mad2_rh_is_extra_actor(o->a) && hypotf(p[0] - pl[0], p[2] - pl[2]) < 6) { extern void mad2_ach_repulsed(int); mad2_ach_repulsed(0); } o->id = id; }
    static double at = -1; if (at < 0) { const char *e = getenv("MAD2_COIN_TEST"); at = e ? atof(e) : 1e9; } if (mad2_game_clock > at && mad2_game_clock < at + 2) for (int k = 0; k < 2; k++) for (int i = 0; i < mad2_ob.n; i++) if (mad2_ob.o[i].kind == OB_COIN && (k || ch_state(mad2_ob.o[i].a) < 2) && mad2_ob.o[i].id != 1000) { ob_put(mad2_ob.o[i].a, pl); return; }      /* test: from that second on a coin comes to the player */
}
static void ob_events(const float *pl, int fresh, float dt, int lg, int say) {
    static unsigned loads; static u32 sprint, sprint_s; static int prev_sprint, prev_ok; static double next_sprint;
    int fruit = (mad2_ob.on >> OB_DURIAN & 1) && !mad2_cv_lent[CV_FRUITREPULSER];
    int animal = (mad2_ob.on >> OB_MONKEY & 1) && !mad2_cv_lent[CV_MONKEYREPULSER];
    for (int i = 0; i < mad2_ob.n; i++) {
        struct ob_one *o = &mad2_ob.o[i]; if (!t60_ok(o->a, 0x170)) continue;
        if (o->kind == OB_CUB) {
            int col = ob_vn(o->a, "collected") > 0, bit = o->prev & 1;
            if (col && !bit) { o->prev |= 1; if (!fresh && animal) mad2_ach_repulsed(3); }
            else if (!col && bit) o->prev &= ~1u;
            if (col && fresh) o->prev |= 1;
        } else if (o->kind == OB_DURIAN) {
            u32 who = ob_vr(o->a, "Current Hippo"); int mine = who && (who == ch_player() || !strcmp(ch_name(who), "Gloria")), bit = o->prev & 1;
            if (mine && !bit) { o->prev |= 1; if (!fresh && fruit) mad2_ach_repulsed(2); }
            else if (!mine && bit) o->prev &= ~1u;
            if (mine && fresh) o->prev |= 1;
        } else if (o->kind == OB_FRUIT) {
            const char *scr = ch_base(ch_name(ch_rd(o->a + CH_SCRIPT)));
            if (!strcasecmp(scr, "Pepper.ai")) {
                int eaten = ob_vn(o->a, "reset time") > 0, bit = o->prev & 2;
                if (eaten && !bit) { o->prev |= 2; if (!fresh && fruit) mad2_ach_repulsed(4); }
                else if (!eaten && bit) o->prev &= ~2u;
                if (eaten && fresh) o->prev |= 2;
            }
        }
    }
    if (mad2_cv_loads != loads) { loads = (unsigned)mad2_cv_loads; sprint = 0; prev_sprint = 0; prev_ok = 0; next_sprint = 0; }
    if (fresh || mad2_game_clock >= next_sprint) {
        next_sprint = mad2_game_clock + .25;
        if (!sprint || rd32(sprint + 8) != sprint_s) { u32 sp = 0; sprint = mad2_cv_find("sprint meter", 0xffffffffu, &sp); sprint_s = sp; }
        if (sprint) { float f; u32 raw = rd32(sprint + 0x24); memcpy(&f, &raw, 4); int now = (int)(f * 1000.f);
            if (!prev_ok) prev_sprint = now, prev_ok = 1;
            else { if (fruit && !fresh && now > prev_sprint + 50 && f > 0.f && f <= 1.f) mad2_ach_repulsed(5); prev_sprint = now; }
        }
    }
    (void)dt; (void)lg; (void)say; (void)pl;
}
static void ob_repulse(const float *pl, float dt, int fresh) {
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_OBJECT_LOG") ? atoi(getenv("MAD2_OBJECT_LOG")) : 0; static double next; int say = lg && mad2_game_clock >= next; if (say) next = mad2_game_clock + 1;
    if (say && lg > 1) { int t[OB_KINDS][5] = { { 0 } }; for (int i = 0; i < mad2_ob.n; i++) t[mad2_ob.o[i].kind][(unsigned)ch_state(mad2_ob.o[i].a) % 5]++;
        for (int k = 0; k < OB_KINDS; k++) if (mad2_ob.on >> k & 1) fprintf(stderr, "mad2-objects: kind %d by state: %d %d %d %d %d\n", k, t[k][0], t[k][1], t[k][2], t[k][3], t[k][4]); }
    ob_events(pl, fresh, dt, lg, say);
    for (int i = 0; i < mad2_ob.n; i++) {
        struct ob_one *o = &mad2_ob.o[i]; if (!t60_ok(o->a, 0x170)) continue;
        float p[3]; memcpy(p, ob_at(o->a), 12); int have = o->prev & 0x100;
        float lx = p[0] - o->last[0], lz = p[2] - o->last[2]; memcpy(o->last, p, 12); o->prev |= 0x100;
        if (!(mad2_ob.on >> o->kind & 1)) continue;
        float x = p[0] - pl[0], z = p[2] - pl[2], d = sqrtf(x * x + z * z); int moved = 0;
        if (say && lg > 1 && d < 12) fprintf(stderr, "mad2-objects: %s state %d, %.1f m away, %.1f above\n", ch_name(o->a), ch_state(o->a), d, p[1] - pl[1]);
        if ((unsigned)ch_state(o->a) > 1) continue;
        if (o->kind == OB_MANGO) {
            if (d < 2.5f || d > OB_RANGE || fabsf(p[1] - pl[1]) > 6.f) continue;
            if (have && (lx * x + lz * z) >= 0.f) continue;      /* own/just-thrown mango flying away, not one coming at the player */
            if (d > .05f) { float s = ob_kind[OB_MANGO].speed * dt / d; p[0] += x * s; p[2] += z * s; moved = 1; }
        } else if (d < OB_RANGE && fabsf(p[1] - pl[1]) < 6.f && d > ob_kind[o->kind].reach) {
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
/* The whole level: every object trades places with another one of its own script, coins with coins, crocodiles with crocodiles, also the sleeping ones: its place of origin, so it stays that way when it starts anew, and at
 * once where it is. The order comes from the seed and the names alone. What has no model (triggers, helpers of the scripts) stays, and so does whoever can be played. */
static struct ob_sh { u32 a; const char *script, *name; float o[16]; } ob_sh[2048]; static int ob_shn;
static void ob_gather(u32 a) {
    if (!ch_isactor(a) || mad2_rh_is_extra_actor(a) || ob_shn >= 2048 || !ch_rd(a + CH_MODEL) || ch_rd(a + CH_CTRL) || ch_state(a) == 3) return;
    const char *s = ch_base(ch_name(ch_rd(a + CH_SCRIPT))); if (!*s || !strncasecmp(s, "Player", 6) || strcasestr(s, "camera") || strcasestr(s, "switch")) return;
    for (int i = 0; i < ob_shn; i++) if (ob_sh[i].a == a) return;
    struct ob_sh *o = &ob_sh[ob_shn++]; o->a = a; o->script = s; o->name = ch_name(a);
}
static int ob_order(const void *x, const void *y) { const struct ob_sh *a = x, *b = y; int d = strcasecmp(a->script, b->script); if (!d) d = strcmp(a->name, b->name); return d ? d : a->a < b->a ? -1 : a->a > b->a; }
static int ob_shuffle(unsigned seed) {
    int moved = 0; ob_shn = 0; ch_walk(ob_gather); for (int i = 0; i < ob_shn; i++) { char *t = strdup(ob_sh[i].script); ob_sh[i].script = t; t = strdup(ob_sh[i].name); ob_sh[i].name = t; memcpy(ob_sh[i].o, xrc_mem + ob_sh[i].a + CH_ORIGIN, 64); }
    qsort(ob_sh, ob_shn, sizeof *ob_sh, ob_order); u32 x = seed * 2654435761u + 1;
    for (int i = 0, e; i < ob_shn; i = e) {
        for (e = i + 1; e < ob_shn && !strcasecmp(ob_sh[e].script, ob_sh[i].script); e++) { }
        int n = e - i, to[2048]; for (int k = 0; k < n; k++) to[k] = k;
        for (int k = n - 1; k > 0; k--) { x = x * 1664525u + 1013904223u; int j = (int)((x >> 8) % (unsigned)k), t = to[k]; to[k] = to[j]; to[j] = t; }      /* one round trip: nobody stays */
        for (int k = 0; n > 1 && k < n; k++) {
            u32 a = ob_sh[i + k].a; const float *o = ob_sh[i + to[k]].o; memcpy(xrc_mem + a + CH_ORIGIN, o, 64);
            if ((unsigned)ch_state(a) > 1) memcpy(xrc_mem + a + CH_WORLD, o, 64); else ob_put(a, o + 12);
            moved++;
        }
        if (getenv("MAD2_OBJECT_LOG") && n > 1) fprintf(stderr, "mad2-objects: %d of %s changed places\n", n, ob_sh[i].script);
    }
    for (int i = 0; i < ob_shn; i++) { free((void *)ob_sh[i].script); free((void *)ob_sh[i].name); }
    mad2_ob.n = 0; return moved;
}
static void mad2_ob_service(XCtx *c) {      /* before every handleEvents of the main loop */
    static int was; static double clock; int on = 0; double dt = mad2_game_clock - clock; clock = mad2_game_clock;
    static int fam_r[OB_FAMS], fam_m[OB_FAMS];
    for (int f = 0; f < OB_FAMS; f++) {
        int r = mad2_cv_on(ob_fam[f].cheat), m = mad2_cv_on(ob_fam[f].magnet);
        if (r && m) { int off = fam_r[f] && !fam_m[f] ? ob_fam[f].cheat : ob_fam[f].magnet; wr32(mad2_cv[off].obj + 0x24, 1); r = off != ob_fam[f].cheat; m = !r; }      /* the one switched on last */
        fam_r[f] = r; fam_m[f] = m;
    }
    for (int k = 0; k < OB_KINDS; k++) if (fam_r[ob_kind[k].fam]) on |= 1 << k;
    mad2_ob.on = on; if (!on && !was && !mad2_ob.ask) return;
    ch_init(); if (!mad2_ch.ready) return; ch_sp = (c->esp - 0x800) & ~15u;
    if (mad2_ob.loads != (unsigned)mad2_cv_loads || mad2_ob.mgr != mad2_place_mgr) { mad2_ob.loads = (unsigned)mad2_cv_loads; mad2_ob.mgr = mad2_place_mgr; mad2_ob.n = 0; was = 0; return; }      /* another level */
    if (!mad2_place_mgr) return;
    if (!mad2_ob.vec && !(mad2_ob.vec = guest_try_alloc(16))) return;
    if (mad2_ob.ask) { mad2_ob.ask = 0; if (mad2_in_play()) { mad2_ob.done = ob_shuffle(mad2_ob.seed); fprintf(stderr, "mad2-objects: %d objects changed places\n", mad2_ob.done); } if (!on) return; }
    if (was && mad2_in_play()) { u32 q = ch_player(); if (q) ob_caught(ob_at(q)); }
    static int tick; if (!was || ++tick >= 60) { tick = 0; mad2_ob.n = 0; ch_walk(ob_look); }      /* (new ones come up, others end) */
    was = 1; u32 p = ch_player(); if (!p || dt <= 0 || !mad2_in_play()) return;
    ob_repulse(ob_at(p), dt > .1 ? .1f : (float)dt, !was); was = on != 0;
}
#endif
