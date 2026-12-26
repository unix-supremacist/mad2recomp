/* Minigolf holes of the first game (built by the launcher from the player's own copy, tools/mad1/golf_hole.py): what a level file cannot say.
 * Next to the level lies a text file (golf_x.bld -> golf_x.golf), one thing per line, meters:
 *     T  lower corner  upper corner  target  direction      a teleporter: the ball comes out at the target, rolling that way
 *     O  k  place                                           movable figure k lies here when the level is loaded (found by this)
 *     Q  n  step                                             the claw's mesh holds n stages from open to closed, `step` meters apart in x: the wanted one is moved to the place
 *     C  pad  target  direction                             the ship's crane: figure 0 (the claw) carries a ball that rests on the pad to the target
 *     B  k  place                                           bumper mushroom = figure k
 *     G  k  place  slide  half size                         gate = figure k, sliding open and shut without a pause
 *     V  place  direction  length                           a lane of lemur carts (figures 0..2 share the lanes)
 * A round with them has nine holes, #1 to #9: mad2_eff[] in native_cheatvars.h; the saved best scores stay as they are (there too).
 * The ball: player object -> +0x6c, middle +0x158, speed +0x2a8, physics body +0x2a4 (place +0x110/+0x120/+0x130, speed +0x1a0; 1 there = about 2 m a second).
 * A figure: its ActorInfo in the loaded level, matrix +0x20 (rows; place +0x50), the one that is drawn +0x60 (place +0x90). */
static FILE *fopen_ci(const char *path, const char *mode);      /* linux_runtime.c */
#define MAD2_MG_FIG 3
static struct { float lo[3], hi[3], to[3], dir[3]; } mad2_mg[32];
static struct { float p[3], d[3], len; } mad2_mgv[8];
static struct { u32 at, block; float tag[3]; } mad2_mgo[MAD2_MG_FIG];
static struct { int on; double t0; float r, wait; } mad2_mgb[MAD2_MG_FIG];      /* bumpers: t0 = last hit; carts: on = lane + 1, r = way, wait */
static struct { float pad[3], to[3], dir[3]; int on, phase; double t0; float at[3], step; int poses; } mad2_mgc;
static struct { int on, k; float p[3], s[3], h[3]; } mad2_mgg;
static struct { int on, say; float p[3]; } mad2_mgf;      /* the cup: middle of its floor */
static volatile int mad2_mg_n; static int mad2_mg_on, mad2_mg_no, mad2_mg_nv; static double mad2_mg_wait, mad2_mg_last, mad2_mg_seek; static float mad2_mg_was[3];
static unsigned mad2_mg_seed = 1; static int mad2_mg_tries, mad2_mg_hops;
static float mad2_mg_rnd(void) { mad2_mg_seed = mad2_mg_seed * 1103515245u + 12345u; return (mad2_mg_seed >> 16 & 0x7fff) / 32767.f; }

/* MAD2_MAD1GOLF = folder with levels made by the launcher (golf_3holes.bld ...): they are opened instead of the game's own when the round was chosen as the first
 * game's in the minigame menu (mad2_m1_mode; test: MAD2_MAD1MODE=1). Golf_minigame stays: it has the menu where the players are chosen, and goes on to golf_lovelylumps (hole 1 of the first game,
 * number 101) from there; the others follow by their number. Mode 4 = this game's course first, its last hole goes on to the first game's (mode 5); back in the menu it starts over (4). */
static int mad2_mg_swap(const char *path, char *full, size_t n) {
    const char *dir = getenv("MAD2_MAD1GOLF"), *b = strrchr(path, '/'); b = b ? b + 1 : path; size_t l = strlen(b);
    if (!dir || !*dir || strncasecmp(b, "golf_", 5) || strcasecmp(b + l - 4, ".bld")) return 0;
    if (!strcasecmp(b, "golf_minigame.bld")) { if (mad2_m1_mode(1) == 5) mad2_m1_set(4); return 0; }
    if (mad2_m1_mode(1) == 6) mad2_m1_set(5);          /* this game's course is over, now the first game's (build_framerate.py, course) */
    if (!mad2_m1_golf(1)) return 0;
    snprintf(full, n, "%s/%s", dir, b); FILE *f = fopen_ci(full, "rb"); if (!f) return 0;
    fclose(f); fprintf(stderr, "mad1golf: %s\n", full); return 1;
}
/* the path of a level that is about to be opened (after redirects), already in the host's form */
static int mad2_mg_level;          /* a golf level is open, whichever game's */
static void mad2_mg_open(const char *host) {
    size_t l = strlen(host); if (l < 5 || strcasecmp(host + l - 4, ".bld")) return;
    const char *b = strrchr(host, '/'); if (b && !strncasecmp(b + 1, "global", 6)) return;      /* read along with a level */
    mad2_mg_level = b && !strncasecmp(b + 1, "golf_", 5);
    char p[1200]; if (l > sizeof p - 8) return;
    mad2_mg_on = mad2_mg_n = mad2_mg_no = mad2_mg_nv = 0; memset(mad2_mgo, 0, sizeof mad2_mgo); memset(mad2_mgb, 0, sizeof mad2_mgb); memset(&mad2_mgc, 0, sizeof mad2_mgc); memset(&mad2_mgg, 0, sizeof mad2_mgg); memset(&mad2_mgf, 0, sizeof mad2_mgf);
    memcpy(p, host, l - 4); strcpy(p + l - 4, ".golf");
    FILE *f = fopen_ci(p, "r"); if (!f) return;      /* the game asks for levels in capitals */
    char s[400]; int n = 0, k; float v[12];
    while (fgets(s, sizeof s, f)) {
        int m = sscanf(s + 1, "%f %f %f %f %f %f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9, v + 10, v + 11); k = (int)v[0];
        int fig = m >= 4 && k >= 0 && k < MAD2_MG_FIG;
        if (s[0] == 'T' && m == 12 && n < 32) memcpy(&mad2_mg[n++], v, 48);
        if (s[0] == 'O' && fig) { memcpy(mad2_mgo[k].tag, v + 1, 12); if (k >= mad2_mg_no) mad2_mg_no = k + 1; }
        if (s[0] == 'Q' && m == 2) { mad2_mgc.poses = (int)v[0]; mad2_mgc.step = v[1]; }
        if (s[0] == 'C' && m == 9) { memcpy(mad2_mgc.pad, v, 36); mad2_mgc.on = 1; }
        if (s[0] == 'B' && fig) mad2_mgb[k].on = -1;
        if (s[0] == 'G' && m == 10 && fig) { mad2_mgg.on = 1; mad2_mgg.k = k; memcpy(mad2_mgg.p, v + 1, 36); }
        if (s[0] == 'F' && m == 3) { memcpy(mad2_mgf.p, v, 12); mad2_mgf.on = 1; }
        if (s[0] == 'V' && m == 7 && mad2_mg_nv < 8) memcpy(&mad2_mgv[mad2_mg_nv++], v, 28);
    }
    fclose(f); mad2_mg_n = n; mad2_mg_wait = mad2_mg_last = mad2_mg_seek = 0; mad2_mg_tries = 0; mad2_mg_on = 1; for (k = 0; k < MAD2_MG_FIG; k++) mad2_mgb[k].wait = 1.f + 2 * k;
    fprintf(stderr, "mad1golf: %d teleporters, %d figures, crane %d, gate %d, %d lanes\n", n, mad2_mg_no, mad2_mgc.on, mad2_mgg.on, mad2_mg_nv);
}

static u32 mad2_mg_ball(void) {
    static const u32 ch[6] = { 0x1C, 0x20, 0x148, 0x8, 0x160, 0x6c };
    u32 a = rd32(0x44000000u + 0x1A030u);
    for (int i = 0; i < 6; i++) { if (a < 0x10000u) return 0; a = rd32(a + ch[i]); }
    return a >= 0x80000000u && a < 0xb0000000u ? a : 0;
}
static int mad2_mg_near(u32 q, const float *t) { const float *p = (const float *)(xrc_mem + q); return fabsf(p[0] - t[0]) < .01f && fabsf(p[2] - t[2]) < .01f && fabsf(p[1] - t[1]) < 5.f; }
/* find the figures: the level lies in one of the game's large pools, the newest at the end */
static void mad2_mg_find(void) {
    u32 big[32]; int nb = 0;
    for (u32 b = 0x80000000u; b + 16 < g_heap_top && nb < 32 && (rd32(b) == GUEST_HEAP_MAGIC || rd32(b) == GUEST_HEAP_DEAD); ) {
        u32 n = rd32(b + 4), z = b + GUEST_HDR + (rd32(b + 8) ? rd32(b + 8) : (n + 15) & ~15u);
        if (rd32(b) == GUEST_HEAP_MAGIC && n >= 0x100000u) big[nb++] = b;
        if (z <= b) break;
        b = z;
    }
    int left = 0; for (int k = 0; k < mad2_mg_no; k++) left += !mad2_mgo[k].at;
    while (nb-- && left) {
        u32 b = big[nb];
        for (u32 q = b + GUEST_HDR + ((rd32(b + 4) - 0x170) & ~3u); q > b + GUEST_HDR && left; q -= 4)
            if (rd32(q + 0x5c) == 0x3f800000u) for (int k = 0; k < mad2_mg_no; k++)
                if (!mad2_mgo[k].at && rd32(q + 0x9c) == 0x3f800000u && mad2_mg_near(q + 0x50, mad2_mgo[k].tag) && mad2_mg_near(q + 0x90, mad2_mgo[k].tag)) mad2_mgo[k].at = q, mad2_mgo[k].block = b, left--;
    }
}
/* put figure k at p, facing along f (on the ground plan) */
static void mad2_mg_put(int k, const float *p, float fx, float fz, float sy) {
    u32 q = mad2_mgo[k].at; if (!q) return;
    if (rd32(mad2_mgo[k].block) != GUEST_HEAP_MAGIC || rd32(q + 0x5c) != 0x3f800000u) { mad2_mgo[k].at = 0; return; }
    float m[16] = { fz, 0, -fx, 0,  0, sy, 0, 0,  fx, 0, fz, 0,  p[0], p[1], p[2], 1 }; memcpy(xrc_mem + q + 0x60, m, 64);
}
static void mad2_mg_set(u32 b, u32 r, const float *p, const float *v) {
    if (p) { for (u32 o = 0x110; o <= 0x130; o += 0x10) memcpy(xrc_mem + r + o, p, 12); memcpy(xrc_mem + b + 0x158, p, 12); }
    memcpy(xrc_mem + r + 0x1a0, v, 12); memcpy(xrc_mem + b + 0x2a8, v, 12);
}
#define MG_SAY(...) do { if (getenv("MAD2_TRACE_GOLF")) fprintf(stderr, "mad1golf: " __VA_ARGS__); } while (0)

/* does the way a -> b touch the box c +- h (turned so that its long side lies along d)? */
static int mad2_mg_hit(const float *a, const float *b, const float *c, const float *h, float fx, float fz) {
    float t0 = 0, t1 = 1;
    for (int i = 0; i < 3; i++) {
        float p = i == 1 ? a[1] - c[1] : i ? (a[0] - c[0]) * fx + (a[2] - c[2]) * fz : (a[0] - c[0]) * fz - (a[2] - c[2]) * fx;
        float q = i == 1 ? b[1] - c[1] : i ? (b[0] - c[0]) * fx + (b[2] - c[2]) * fz : (b[0] - c[0]) * fz - (b[2] - c[2]) * fx, d = q - p;
        if (fabsf(d) < 1e-6f) { if (fabsf(p) > h[i]) return 0; continue; }
        float u = (-h[i] - p) / d, w = (h[i] - p) / d; if (u > w) { float x = u; u = w; w = x; }
        if (u > t0) t0 = u;
        if (w < t1) t1 = w;
        if (t0 > t1) return 0;
    }
    return 1;
}

/* the crane: down 1.5 s, grab .5, up 1.2, (over there) down 1.5, open .3, up 1.2; the ball never flies across the course */
/* the claw at p, closed by 0 .. 1 */
static void mad2_mg_claw(const float *p, float shut) {
    float c[3] = { p[0], p[1], p[2] }; if (mad2_mgc.poses > 1) c[0] -= mad2_mgc.step * (float)(int)((shut < 0 ? 0 : shut > 1 ? 1 : shut) * (float)(mad2_mgc.poses - 1) + .5f); mad2_mg_put(0, c, 0, 1, 1);
}
static int mad2_mg_crane(u32 b, u32 r, const float *p, float speed, double now) {
    static const float D[6] = { 1.5f, .5f, 1.2f, 1.5f, .3f, 1.2f }; const float H = 5.5f;
    float hang[3] = { mad2_mgc.pad[0], mad2_mgc.pad[1] + 40, mad2_mgc.pad[2] };
    if (!mad2_mgc.phase) {
        float dx = p[0] - mad2_mgc.pad[0], dz = p[2] - mad2_mgc.pad[2]; mad2_mg_claw(hang, 0);
        if (fabsf(dx) > 1.6f || fabsf(dz) > 1.6f || fabsf(p[1] - mad2_mgc.pad[1]) > 1.f || speed > 1.2f || speed < .02f) return 0;      /* .02: a ball that already lies there waits for its stroke */
        mad2_mgc.phase = 1; mad2_mgc.t0 = now; memcpy(mad2_mgc.at, p, 12); MG_SAY("crane takes the ball\n");
    }
    float t = (float)(now - mad2_mgc.t0); int i = mad2_mgc.phase - 1;
    if (t >= D[i]) { mad2_mgc.phase++; mad2_mgc.t0 += D[i]; t -= D[i]; i++; if (i == 6) { mad2_mgc.phase = 0; return 0; } if (i == 4) MG_SAY("crane lets go\n"); }
    float u = t / D[i]; u = u < 0 ? 0 : u > 1 ? 1 : u; u = u * u * (3 - 2 * u);
    const float *g = i < 3 ? mad2_mgc.at : mad2_mgc.to; float y = i == 0 || i == 3 ? H * (1 - u) : i == 2 || i == 5 ? H * u : 0, c[3] = { g[0], g[1] + y, g[2] }; mad2_mg_claw(c, i == 0 ? 0 : i == 1 ? t / D[1] : i == 5 ? 1 - t / D[4] : 1);          /* claw_grab.anm .5 s, claw_release.anm .33 s */
    if (i >= 3) c[1] += .3f;      /* the middle of the ball stays above the ground, or it falls through */
    if (i == 5) return 0;
    if (i == 4) { float w[3] = { mad2_mgc.dir[0] * 1.5f, -.5f, mad2_mgc.dir[2] * 1.5f }; mad2_mgc.phase = 6; mad2_mgc.t0 = now; mad2_mg_set(b, r, c, w); return 1; }
    /* falling speed: the stroke is not over yet, and golfBall_havok.ai takes a ball that is .1 s in the air for out of bounds unless it falls */
    float v[3] = { 0, -1.5f, 0 }; if (i < 2) c[1] = g[1] + .02f; mad2_mg_set(b, r, c, v); return 1;
}

int mad2_mg_hold;          /* test: MAD2_GOLFHOLD=1 holds B from the moment a teleporter fires, 2 = the same without the push out of the exit below */
static struct { double t0; float to[3], dir[3], s; } mad2_mgx;          /* the teleporter the ball is coming out of */
/* once a frame */
static void mad2_mad1_golf(void) {
    static int put = -1; if (put < 0) put = getenv("MAD2_GOLFPUT") != NULL;
    if (!mad2_mg_on && !put) return;
    u32 b = mad2_mg_ball(), r; if (!b || (r = rd32(b + 0x2a4)) < 0x80000000u || r >= 0xb0000000u) return;
    float p[3], v[3]; memcpy(p, xrc_mem + b + 0x158, 12); memcpy(v, xrc_mem + b + 0x2a8, 12);
    static double lost, seen; double now = mad2_game_clock; if (now < seen) lost = 0; else if (mad2_paused()) lost += now - seen;          /* behind the pause menu everything stands still */
    seen = now; now -= lost; { static double say; if (seen < say || seen > say + 1) { say = seen; MG_SAY("clock %.1f, parts %.1f, paused %d\n", seen, now, mad2_paused()); } }
    float dt = (float)(now - mad2_mg_last), speed = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); mad2_mg_last = now; if (dt < 0 || dt > .2f) dt = 0;
    float was[3]; memcpy(was, mad2_mg_was, 12); memcpy(mad2_mg_was, p, 12); if (fabsf(was[0] - p[0]) + fabsf(was[2] - p[2]) > 3.f) memcpy(was, p, 12);
    if (mad2_mg_on) for (int k = 0; k < mad2_mg_no; k++) if (!mad2_mgo[k].at && mad2_mg_tries < 5 && now >= mad2_mg_seek) { mad2_mg_seek = now + 1; mad2_mg_tries++; mad2_mg_find(); MG_SAY("figures %08x %08x %08x\n", mad2_mgo[0].at, mad2_mgo[1].at, mad2_mgo[2].at); break; }
    {   /* test: MAD2_GOLFPUT="seconds:x,y,z,vx,vy,vz;..." puts the ball there, rolling that way */
        static const char *q; if (!q) { q = getenv("MAD2_GOLFPUT"); if (!q) q = ""; }
        float t, a[6]; int n = 0; if (*q && sscanf(q, "%f:%f,%f,%f,%f,%f,%f%n", &t, a, a + 1, a + 2, a + 3, a + 4, a + 5, &n) == 7 && now >= t) { q += n; if (*q == ';') q++; mad2_mg_set(b, r, a, a + 3); MG_SAY("put at %.2f %.2f %.2f\n", a[0], a[1], a[2]); return; }
    }
    if (!mad2_mg_on) return;          /* (the test works in this game's own holes as well) */
    if (mad2_mgf.on) {      /* The first game's cup is .875 m wide, but the flag's script counts a ball only within 2 feet (.61 m) of the middle (this game's cups: .4 m):
                               one that lay at the wall was in the hole and nothing happened. It rolls to the middle; the cup keeps its steep wall (a funnel throws fast balls out). */
        float x = mad2_mgf.p[0] - p[0], z = mad2_mgf.p[2] - p[2], q = sqrtf(x * x + z * z), h = p[1] - mad2_mgf.p[1];
        /* only when it is slow, before it rests, and just so fast that it stops in the middle (it loses 1.1 m/s a second): the hole ends with a ball that was
           within the 2 feet and then lies still. At most 5 pushes for a ball. */
        if (h > -.3f && h < .4f && q < 1.1f && q > .4f && v[0] * v[0] + v[2] * v[2] < .25f && fabsf(v[1]) < .5f && mad2_mgf.say < 5) {
            float u = sqrtf(2.2f * q), w[3] = { x / q * u, v[1], z / q * u }; mad2_mg_set(b, r, 0, w); mad2_mgf.say++; MG_SAY("in the cup, %.2f from the middle\n", q);
        } else if (h > 1.f) mad2_mgf.say = 0;
    }
    if (speed < .05f) mad2_mg_hops = 0;
    if (mad2_mgc.on && mad2_mg_crane(b, r, p, speed, now)) return;
    if (mad2_mgg.on) {      /* 1 s open, 1 s shut */
        float a = (float)fmod(now, 2.), u = a < 1 ? a : 2 - a, c[3], m[3]; u = u * u * (3 - 2 * u); for (int i = 0; i < 3; i++) c[i] = mad2_mgg.p[i] + mad2_mgg.s[i] * u, m[i] = c[i] + (i == 1 ? mad2_mgg.h[1] : 0);
        mad2_mg_put(mad2_mgg.k, c, mad2_mgg.h[0] > mad2_mgg.h[2], mad2_mgg.h[0] <= mad2_mgg.h[2], 1);
        if (mad2_mg_hit(was, p, m, mad2_mgg.h, 0, 1)) {
            int n = mad2_mgg.h[0] > mad2_mgg.h[2] ? 2 : 0; float side = was[n] < c[n] ? -1.f : 1.f, q[3] = { p[0], p[1], p[2] };
            if (v[n] * side < 0) { q[n] = c[n] + side * (mad2_mgg.h[n] + .02f); v[n] *= -.6f; mad2_mg_set(b, r, q, v); memcpy(mad2_mg_was, q, 12); MG_SAY("gate hit at %.2f %.2f, open %.2f\n", p[0], p[2], u); }
        }
    }
    for (int k = 0; k < mad2_mg_no; k++) if (mad2_mgb[k].on < 0) {      /* a bumper: rests until the ball is near, hops, throws the ball away */
        const float *g = mad2_mgo[k].tag; float dx = p[0] - g[0], dz = p[2] - g[2], d = sqrtf(dx * dx + dz * dz), R = 1.1f + .2f, close = d < 4.6f && speed > .05f, h = close ? fabsf(sinf((float)now * 10.5f)) : 0, e = (float)(now - mad2_mgb[k].t0), c[3] = { g[0], g[1] + .12f * h, g[2] };
        mad2_mg_put(k, c, 0, 1, e < .3f ? 1 - .35f * sinf(e * 10.47f) : 1 + .06f * h);
        float wx = p[0] - was[0], wz = p[2] - was[2], l2 = wx * wx + wz * wz, u = l2 > 1e-9f ? -((was[0] - g[0]) * wx + (was[2] - g[2]) * wz) / l2 : 1; u = u < 0 ? 0 : u > 1 ? 1 : u; float nx = was[0] + u * wx - g[0], nz = was[2] + u * wz - g[2], n = sqrtf(nx * nx + nz * nz);
        if (e > .25f && n < R && p[1] > g[1] - .5f && p[1] < g[1] + 1.3f && speed > .05f) {
            float hv = sqrtf(v[0] * v[0] + v[2] * v[2]) + 2.f, top = 6.f; for (int j = 0; j < mad2_mg_hops; j++) top *= .8f;      /* again and again in one stroke: weaker, or a wall opposite keeps it going forever */
            mad2_mg_hops++; if (hv > top) hv = top; if (n < 1e-3f) nx = 1, nz = 0, n = 1;
            float q[3] = { g[0] + nx / n * (R + .02f), p[1], g[2] + nz / n * (R + .02f) }, w[3] = { nx / n * hv, 1.f, nz / n * hv }; mad2_mg_set(b, r, q, w); mad2_mgb[k].t0 = now; MG_SAY("bumper %d, speed %.1f -> %.1f\n", k, speed, hv); memcpy(mad2_mg_was, q, 12); return;
        }
    }
    if (mad2_mg_nv) for (int k = 0; k < mad2_mg_no; k++) {
        if (!mad2_mgb[k].on) {      /* the next cart after 2 to 6 s, on a lane without one */
            if ((mad2_mgb[k].wait -= dt) > 0) continue;
            int l = (int)(mad2_mg_rnd() * mad2_mg_nv) % mad2_mg_nv, busy = 0; for (int j = 0; j < mad2_mg_no; j++) if (mad2_mgb[j].on == l + 1 && mad2_mgb[j].r < 9) busy = 1;
            if (busy) continue;
            mad2_mgb[k].on = l + 1; mad2_mgb[k].r = 0; mad2_mgb[k].t0 = 0;
        }
        const float *a = mad2_mgv[mad2_mgb[k].on - 1].p, *d = mad2_mgv[mad2_mgb[k].on - 1].d, L = mad2_mgv[mad2_mgb[k].on - 1].len; float R = mad2_mgb[k].r += 6.f * dt, c[3] = { a[0] + d[0] * R, a[1], a[2] + d[2] * R };
        if (R > L) { mad2_mgb[k].on = 0; mad2_mgb[k].wait = 2 + 4 * mad2_mg_rnd(); mad2_mg_put(k, mad2_mgo[k].tag, 0, 1, 1); continue; }
        float s = R < 1 ? R : L - R < 1 ? L - R : 1; mad2_mg_put(k, c, d[0], d[2], s < .05f ? .05f : s);
        float m[3] = { c[0], c[1] + 1.f, c[2] }; const float h[3] = { .95f, 1.3f, 1.9f };
        if (!mad2_mgb[k].t0 && speed > .05f && now >= mad2_mg_wait && mad2_mg_hit(was, p, m, h, d[0], d[2])) {
            float q = 5.f + 2 * mad2_mg_rnd(), w[3] = { d[0] * q, 3.f, d[2] * q }; mad2_mg_set(b, r, 0, w); mad2_mgb[k].t0 = 1; MG_SAY("cart %d hits the ball at %.2f %.2f\n", k, p[0], p[2]); return;
        }
    }
    /* out of the exit: Ball Slow (and Ball Stop) held down stopped the ball inside the thing it comes out of, where it stayed. It keeps its speed until it is clear of it */
    if (mad2_mgx.t0 && now >= mad2_mgx.t0 && now < mad2_mgx.t0 + 2.2 && mad2_mg_hold != 2) {
        const float *x = mad2_mgx.to, *y = mad2_mgx.dir; float way = (p[0] - x[0]) * y[0] + (p[2] - x[2]) * y[2], along = v[0] * y[0] + v[2] * y[2];
        if (way > 3.8f || along < -.3f || p[1] < x[1] - 3) mad2_mgx.t0 = 0;          /* clear of the tunnel (hole 1: 2.9 m), or thrown back by something */
        else if (along < mad2_mgx.s * .9f) { float w[3] = { y[0] * mad2_mgx.s, v[1], y[2] * mad2_mgx.s }; mad2_mg_set(b, r, 0, w); }
    } else mad2_mgx.t0 = 0;
    if (now < mad2_mg_wait) return;
    for (int i = 0; i < mad2_mg_n; i++) {
        const float *lo = mad2_mg[i].lo, *hi = mad2_mg[i].hi, *to = mad2_mg[i].to, *di = mad2_mg[i].dir;
        if (p[0] < lo[0] || p[0] > hi[0] || p[1] < lo[1] || p[1] > hi[1] || p[2] < lo[2] || p[2] > hi[2]) continue;
        float s = sqrtf(v[0] * v[0] + v[2] * v[2]); if (s < 2.f) s = 2.f; if (s > 4.f) s = 4.f;
        float n[3] = { to[0], to[1] + .35f, to[2] }, w[3] = { di[0] * s, 2.f, di[2] * s };
        mad2_mg_set(b, r, n, w); mad2_mg_wait = now + 1.; memcpy(mad2_mgx.to, to, 12); memcpy(mad2_mgx.dir, di, 12); mad2_mgx.s = s; mad2_mgx.t0 = now; MG_SAY("teleporter %d\n", i); { const char *h = getenv("MAD2_GOLFHOLD"); if (h) mad2_mg_hold = atoi(h); }
        return;
    }
}
