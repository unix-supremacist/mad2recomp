/* Rules and physics of the first game's shuffleboard, without any of the game around it (test: tools/test/shuffle_rules_test.c).
 * From the first game's scripts: the toss formula, turn order, 9 or 15 points, how far one can aim, and what a puck is worth (StoppedPuck_RED/BLUE.AI, PuckTurnMasterNEW.AI: sbg_points, sbg_counts with `front`, the count). Measured in the running original (tools/mad1/run_original.sh shuffle, tools/test/wine_track.py, pool board,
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
#define SB_AIM 35.f                          /* degrees to either side */
#define SB_TURN 45.f                         /* degrees a second with the stick all the way; a button turns a third as fast */
#define SB_BOX (2.375f * SB_FT)              /* half a puck's box, the thing that touches the fields */
#define SB_AHEAD (1.5f * SB_FT)              /* so much deeper a puck may lie before the other side's stops counting */
#define SB_TALLY 1.15f                       /* seconds for each puck that is counted */
#define SB_SIDE (SB_HALF - SB_R)             /* how far a puck may be moved before the toss */
#define SB_NZ 53
#define SB_Z0 -10.32f
#define SB_DZ 2.064f
enum { SBB_POOL, SBB_TIKI, SBB_ICE };
enum { SBP_WAIT, SBP_LIVE, SBP_FALL, SBP_FOUL, SBP_GONE };          /* FALL: over the edge; FOUL: being taken away */
enum { SBG_AIM, SBG_POWER, SBG_RUN, SBG_SLIDE, SBG_SHOW, SBG_COUNT, SBG_WIN };
enum { SBE_HIT = 1, SBE_RAIL = 2, SBE_HEAD = 4, SBE_SPLASH = 8, SBE_FOUL = 16, SBE_REST = 32, SBE_ROUND = 64, SBE_WIN = 128, SBE_TOSS = 256, SBE_ADD = 512 };
struct sb_field { int points; float x0, x1, z0, z1; };
struct sb_puck { int st, side; float x, z, y, vx, vz, vy, yaw, t, ox, oz, oy; };      /* o.: a step earlier, for drawing between two steps */
struct sb_game {
    int board, target, state, side, first, hammer, thrown, now, score[2], won, round, gain, gainer, events, tally[8], ntally, at, added; double t, acc;      /* tally: the pucks that count, nearest first; at = the one whose turn it is */
    float x, aim, meter, power;
    struct sb_puck p[8]; struct sb_field f[12]; int nf, front, got[2];       /* front: 1 = only the side whose puck lies deepest counts (the first game's rule), 0 = both sides do. got: this round's points */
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
/* what a puck is worth that lies here. The fields it touches are asked in the order of the first game's scripts, and the first one decides: foul, 1, 2, hanger (4), 3, 4, 5. So a puck on a line has the lower number,
 * and the hanger is a strip behind the end of the lane that a puck touches as soon as it sticks out over the edge. 0 = foul, or not even that far */
static int sbg_points(const struct sb_game *g, float x, float z) {
    static const signed char order[] = { 0, 1, 2, 9, 3, 4, 5 };
    for (int k = 0; k < 7; k++) for (int i = 0; i < g->nf; i++) {
        const struct sb_field *f = g->f + i; if (f->points != order[k] || x + SB_BOX < f->x0 || x - SB_BOX > f->x1 || z + SB_BOX < f->z0 || z - SB_BOX > f->z1) continue;
        return order[k] == 9 ? 4 : order[k];
    }
    return 0;
}
/* what puck k counts right now: the field it lies on. By the first game's rule nothing while a puck of the other side lies deeper (or slides past it), as at table shuffleboard: a round then gives points to one side only */
static int sbg_counts(const struct sb_game *g, int k) {
    const struct sb_puck *p = g->p + k; if (p->st != SBP_LIVE) return 0;
    if (g->front) for (int i = 0; i < 8; i++) if (g->p[i].st == SBP_LIVE && g->p[i].side != p->side && g->p[i].z >= p->z + SB_AHEAD) return 0;
    return sbg_points(g, p->x, p->z);
}
static int sbg_worth(const struct sb_game *g, int side) { int n = 0; for (int i = 0; i < 8; i++) if (g->p[i].side == side) n += sbg_counts(g, i); return n; }
/* end of a round: the pucks that count, one after the other, the nearest first */
static void sbg_tally(struct sb_game *g) {
    g->ntally = g->at = g->added = g->got[0] = g->got[1] = 0; g->gainer = -1; g->gain = 0;
    for (int i = 0; i < 8; i++) if (sbg_counts(g, i)) { int k = g->ntally++; for (; k > 0 && g->p[g->tally[k - 1]].z > g->p[i].z; k--) g->tally[k] = g->tally[k - 1]; g->tally[k] = i; }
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
            g->aim += turn * SB_TURN * d; if (g->aim > SB_AIM) g->aim = SB_AIM; if (g->aim < -SB_AIM) g->aim = -SB_AIM; break;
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
            sbg_tally(g); g->state = SBG_COUNT; g->t = 0; g->events |= SBE_ROUND; break; }
        case SBG_COUNT:
            if (g->at < g->ntally) {
                struct sb_puck *p = g->p + g->tally[g->at];
                if (!g->added && g->t >= .5) { g->added = 1; g->gainer = p->side; g->gain = sbg_points(g, p->x, p->z); g->score[p->side] += g->gain; g->got[p->side] += g->gain; g->events |= SBE_ADD; }
                if (g->t < SB_TALLY) break;
                p->st = SBP_GONE; g->at++; g->added = 0; g->t = 0;
                /* one side alone scores: over at once, as in the first game. Both do: everything is counted first, or the order would decide; the one with more wins, level = another round */
                if (g->front ? g->score[p->side] >= g->target : g->at == g->ntally && g->score[0] != g->score[1] && (g->score[0] >= g->target || g->score[1] >= g->target)) {
                    g->won = g->front ? p->side : g->score[1] > g->score[0]; g->state = SBG_WIN; g->events |= SBE_WIN; return; }
                break;
            }
            if (g->t < (g->ntally ? .4 : 2.6)) break;
            /* who scored (more) in this round begins, the other one has the hammer; nobody, or both the same: the one with the hammer begins */
            if (g->got[0] != g->got[1]) { g->first = g->got[1] > g->got[0]; g->hammer = !g->first; } else g->first = g->hammer;
            sbg_round(g); break;
        }
    }
}
#endif
