/* Rules and physics of the first game's shuffleboard, without any of the game around it (test: tools/test/shuffle_rules_test.c).
 * From the first game's scripts: the toss formula, fields, turn order, scoring, foul zone, 9 or 15 points. Measured in the running original (tools/mad1/run_original.sh shuffle, tools/test/wine_track.py, pool board,
 * 2026-12-24): 0.46 of the formula's speed really comes out, braking, the meter's course, the time before the toss, how much speed pucks keep when they hit each other. Mine: the same for the rails and the tiki head, and the
 * pull of the ice board's sides. Meters from the middle of the starting line; z leads down the lane, y up. Time runs in steps of SB_DT, so a toss ends the same at every frame rate. */
#ifndef MAD2_NATIVE_MAD1SHUFFLE_RULES_H
#define MAD2_NATIVE_MAD1SHUFFLE_RULES_H
#include <math.h>
#include <stddef.h>
#include <string.h>
#define SB_DT (1 / 240.)
#define SB_FT 0.3096f                        /* a foot of the first game, 12 units */
#define SB_R 0.7224f                         /* puck: 28 units */
#define SB_VMIN (.46f * 40 * SB_FT)          /* 85 % of the meter reaches the end of the lane, more goes over it */
#define SB_VRANGE (.46f * 174 * SB_FT)
#define SB_BRAKE (9.4f * SB_FT)
#define SB_METER 1.2f                        /* seconds up, and down again */
#define SB_RUNUP .3f
#define SB_PULL 9.8f                         /* ice: along the slope */
#define SB_HALF 4.644f                       /* half the lane's width */
#define SB_END 95.0f                         /* where the lane ends */
#define SB_AIM 15.f                          /* degrees to either side */
#define SB_SIDE (SB_HALF - SB_R)             /* how far a puck may be moved before the toss */
#define SB_NZ 53
#define SB_Z0 -10.32f
#define SB_DZ 2.064f
enum { SBB_POOL, SBB_TIKI, SBB_ICE };
enum { SBP_WAIT, SBP_LIVE, SBP_FALL, SBP_FOUL, SBP_GONE };          /* FALL: over the edge; FOUL: being taken away */
enum { SBG_AIM, SBG_POWER, SBG_RUN, SBG_SLIDE, SBG_SHOW, SBG_COUNT, SBG_WIN };
enum { SBE_HIT = 1, SBE_RAIL = 2, SBE_HEAD = 4, SBE_SPLASH = 8, SBE_FOUL = 16, SBE_REST = 32, SBE_ROUND = 64, SBE_WIN = 128, SBE_TOSS = 256 };
struct sb_field { int points; float x0, x1, z0, z1; };
struct sb_puck { int st, side; float x, z, y, vx, vz, vy, yaw, t, ox, oz, oy; };      /* o.: a step earlier, for drawing between two steps */
struct sb_game {
    int board, target, state, side, first, hammer, thrown, now, score[2], won, round, gain, gainer, events; double t, acc;
    float x, aim, meter, power;
    struct sb_puck p[8]; struct sb_field f[12]; int nf;
    float h[SB_NZ][9];                       /* ice: height of the lane, every SB_DZ from SB_Z0 on, x = -4 to 4 (from the level) */
};
/* how high the lane is here: the ice board rises to both sides, so a puck swings back */
static float sbg_h(const struct sb_game *g, float x, float z) {
    float u = (z - SB_Z0) / SB_DZ, v = x + 4; u = u < 0 ? 0 : u > SB_NZ - 1.001f ? SB_NZ - 1.001f : u; int i = (int)u, j = v < 0 ? 0 : v > 7 ? 7 : (int)v; u -= i; v -= j;
    const float *a = g->h[i] + j, *b = g->h[i + 1] + j; float p = a[0] + (a[1] - a[0]) * v, q = b[0] + (b[1] - b[0]) * v; return p + (q - p) * u;
}
/* where a puck is to be drawn: time goes on in steps, pictures come in between (without this it jumped by a whole step, 10 cm, every now and then) */
static struct sb_puck sbg_seen(const struct sb_game *g, const struct sb_puck *p) {
    struct sb_puck q = *p; float u = (float)(g->acc / SB_DT); u = u < 0 ? 0 : u > 1 ? 1 : u; q.x = p->ox + (p->x - p->ox) * u; q.z = p->oz + (p->z - p->oz) * u; q.y = p->oy + (p->y - p->oy) * u; return q;
}
static int sbg_points(const struct sb_game *g, float x, float z) {      /* 0 = foul zone or before it */
    float one = 32.9f; int best = 0, last = 0;
    for (int i = 0; i < g->nf; i++) {
        const struct sb_field *f = g->f + i; if (f->points == 1) one = f->z0;
        if (f->points < 1 || f->points > 5) continue;
        if (f->x1 - f->x0 > 6) { if (z >= f->z0 && f->points > last) last = f->points; }              /* across the whole lane: up to the next one */
        else if (x >= f->x0 && x <= f->x1 && z >= f->z0 && z <= f->z1 && f->points > best) best = f->points;
    }
    if (z < one) return 0;
    if (g->board != SBB_TIKI && z > SB_END - SB_R / 2 && z <= SB_END) return 4;                         /* the hanger: more than a quarter of the puck over the edge */
    return best > last ? best : last ? last : 1;
}
static float sbg_deep(const struct sb_game *g, int side) {
    float d = -1; for (int i = 0; i < 8; i++) if (g->p[i].st == SBP_LIVE && g->p[i].side == side && sbg_points(g, g->p[i].x, g->p[i].z) > 0 && g->p[i].z > d) d = g->p[i].z; return d;
}
/* what the board is worth right now: the side in front gets the fields of all its pucks that lie deeper than the other side's best */
static int sbg_count(const struct sb_game *g, int *side) {
    float a = sbg_deep(g, 0), b = sbg_deep(g, 1); int s = a > b ? 0 : 1, n = 0; float lim = s ? a : b; *side = -1; if (a < 0 && b < 0) return 0;
    for (int i = 0; i < 8; i++) if (g->p[i].st == SBP_LIVE && g->p[i].side == s && g->p[i].z > lim) n += sbg_points(g, g->p[i].x, g->p[i].z);
    if (n) *side = s;
    return n;
}
static void sbg_turn(struct sb_game *g) {
    g->now = g->thrown; g->side = (g->first + g->thrown) & 1; struct sb_puck *p = g->p + g->now; memset(p, 0, sizeof *p); p->side = g->side; p->st = SBP_WAIT;
    g->x = 0; g->aim = 0; g->meter = 0; g->state = SBG_AIM; g->t = 0;
}
static void sbg_round(struct sb_game *g) { memset(g->p, 0, sizeof g->p); g->thrown = 0; g->round++; sbg_turn(g); }
static void sbg_start(struct sb_game *g, int board, int target) {       /* side 0 = red = player 1, begins; if nobody scores then, blue is next (the script's start value) */
    memset(g, 0, offsetof(struct sb_game, f)); g->board = board; g->target = target; g->won = -1; g->hammer = 1; sbg_round(g);
}
static void sbg_circle(struct sb_puck *p, float cx, float cz, float r, float keep, struct sb_game *g, int ev) {
    float dx = p->x - cx, dz = p->z - cz, d = sqrtf(dx * dx + dz * dz); if (d >= r) return;
    if (d < 1e-5f) { dx = 0; dz = -1; d = 1; } dx /= d; dz /= d; p->x = cx + dx * r; p->z = cz + dz * r;
    float v = p->vx * dx + p->vz * dz; if (v < 0) { p->vx -= (1 + keep) * v * dx; p->vz -= (1 + keep) * v * dz; if (v < -.5f) g->events |= ev; }
}
static int sbg_step(struct sb_game *g) {           /* one step of everything that slides or falls; 1 = something still does */
    const float dt = (float)SB_DT; int busy = 0;
    for (int i = 0; i < 8; i++) {
        struct sb_puck *p = g->p + i;
        if (p->st == SBP_FALL) {
            p->t += dt; p->vy -= 20 * dt; p->x += p->vx * dt; p->z += p->vz * dt; float w = p->y; p->y += p->vy * dt; if (w > -1.2f && p->y <= -1.2f) g->events |= SBE_SPLASH;
            if (p->t > 1.2f) p->st = SBP_GONE;
            busy = 1; continue;
        }
        if (p->st != SBP_LIVE) continue;
        float s = sqrtf(p->vx * p->vx + p->vz * p->vz); if (s <= 0) continue;
        if (g->board == SBB_ICE) { float e = .02f; p->vx -= SB_PULL * (sbg_h(g, p->x + e, p->z) - sbg_h(g, p->x - e, p->z)) / (2 * e) * dt; s = sqrtf(p->vx * p->vx + p->vz * p->vz); }
        float b = SB_BRAKE * dt; if (s <= b) { p->vx = p->vz = 0; continue; }
        p->vx *= (s - b) / s; p->vz *= (s - b) / s; p->x += p->vx * dt; p->z += p->vz * dt; p->yaw += p->vx * .1f * dt; busy = 1;
        if (g->board == SBB_TIKI) {
            if (p->z > 9.5f && p->z < 74.8f) { float w = SB_HALF - SB_R; if (p->x > w || p->x < -w) { p->x = p->x > 0 ? w : -w; if (p->vx * p->x > 0) { if (fabsf(p->vx) > .3f) g->events |= SBE_RAIL; p->vx *= -.7f; } } }
            sbg_circle(p, 0, 53.25f, .955f + SB_R, .7f, g, SBE_HEAD);
        }
        if (p->x > SB_HALF || p->x < -SB_HALF || p->z > SB_END) { if (p->z > 10.3f) { p->st = SBP_FALL; p->t = 0; p->vy = 0; } }
    }
    for (int i = 0; i < 8; i++) for (int j = i + 1; j < 8; j++) {
        struct sb_puck *a = g->p + i, *b = g->p + j; if (a->st != SBP_LIVE || b->st != SBP_LIVE) continue;
        float dx = b->x - a->x, dz = b->z - a->z, d2 = dx * dx + dz * dz; if (d2 >= 4 * SB_R * SB_R) continue;
        float d = sqrtf(d2); if (d < 1e-5f) { dx = 0; dz = 1; d = 1; } else { dx /= d; dz /= d; }
        float push = (2 * SB_R - d) / 2; a->x -= dx * push; a->z -= dz * push; b->x += dx * push; b->z += dz * push;
        float v = (a->vx - b->vx) * dx + (a->vz - b->vz) * dz; if (v <= 0) continue;
        float q = v * (1 + .78f) / 2; a->vx -= q * dx; a->vz -= q * dz; b->vx += q * dx; b->vz += q * dz; if (v > .3f) g->events |= SBE_HIT; busy = 1;
    }
    return busy;
}
/* time goes on by dt. move -1..1, turn -1..1; press = the button went down, back = cancel went down */
static void sbg_run(struct sb_game *g, float dt, float move, float turn, int press, int back) {
    g->events = 0; if (g->state == SBG_WIN) { g->t += dt; return; }
    if (g->state == SBG_POWER && back) { g->state = SBG_AIM; g->meter = 0; g->t = 0; press = 0; }
    else if (g->state == SBG_AIM && press && g->t > .25) { g->state = SBG_POWER; g->meter = 0; g->t = 0; press = 0; }
    else if (g->state == SBG_POWER && press && g->t > .1) { g->power = g->meter; g->state = SBG_RUN; g->t = 0; }
    g->acc += dt; if (g->acc > .25) g->acc = .25;
    while (g->acc >= SB_DT) {
        const float d = (float)SB_DT; g->acc -= SB_DT; g->t += SB_DT; for (int i = 0; i < 8; i++) g->p[i].ox = g->p[i].x, g->p[i].oz = g->p[i].z, g->p[i].oy = g->p[i].y;
        switch (g->state) {
        case SBG_AIM:
            g->x += move * 20 * SB_FT * d; if (g->x > SB_SIDE) g->x = SB_SIDE; if (g->x < -SB_SIDE) g->x = -SB_SIDE;
            g->aim += turn * 22.5f * d; if (g->aim > SB_AIM) g->aim = SB_AIM; if (g->aim < -SB_AIM) g->aim = -SB_AIM; break;
        case SBG_POWER: { float m = fmodf((float)g->t / SB_METER, 2); g->meter = m > 1 ? 2 - m : m; break; }
        case SBG_RUN:
            if (g->t < SB_RUNUP) break;
            { struct sb_puck *p = g->p + g->now; float v = SB_VMIN + g->power * g->power * SB_VRANGE, a = g->aim * .01745329f; memset(p, 0, sizeof *p); p->st = SBP_LIVE; p->side = g->side; p->x = p->ox = g->x; p->vx = v * sinf(a); p->vz = v * cosf(a); }
            g->thrown++; g->state = SBG_SLIDE; g->t = 0; g->events |= SBE_TOSS; break;
        case SBG_SLIDE:
            if (sbg_step(g)) { g->t = 0; break; }
            if (g->t < .5) break;
            g->events |= SBE_REST; g->state = SBG_SHOW; g->t = 0;
            for (int i = 0; i < 8; i++) if (g->p[i].st == SBP_LIVE && !sbg_points(g, g->p[i].x, g->p[i].z)) { g->p[i].st = SBP_FOUL; g->p[i].t = 0; g->events |= SBE_FOUL; }
            break;
        case SBG_SHOW: {
            int foul = 0; for (int i = 0; i < 8; i++) if (g->p[i].st == SBP_FOUL) { foul = 1; g->p[i].t += d; if (g->p[i].t > 2.6f) g->p[i].st = SBP_GONE; }
            if (foul || g->t < 1.6) break;
            if (g->thrown < 8) { sbg_turn(g); break; }
            g->gain = sbg_count(g, &g->gainer); if (g->gainer >= 0) { g->score[g->gainer] += g->gain; g->first = g->gainer; g->hammer = g->gainer ? 0 : 1; } else g->first = g->hammer ? 1 : 0;
            g->state = SBG_COUNT; g->t = 0; g->events |= SBE_ROUND; break; }
        case SBG_COUNT:
            if (g->t < 3.5) break;
            if (g->gainer >= 0 && g->score[g->gainer] >= g->target) { g->won = g->gainer; g->state = SBG_WIN; g->t = 0; g->events |= SBE_WIN; return; }
            sbg_round(g); break;
        }
    }
}
#endif
