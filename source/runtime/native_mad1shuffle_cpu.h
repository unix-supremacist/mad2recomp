/* The computer plays shuffleboard (native_mad1shuffle.h). It tries tosses in a copy of the game with the rules' own physics, a few in each picture, and rates each by what would be left on the board if its hand were as
 * unsteady as it really is: the best toss for somebody who hits everything goes for the edge. Then it moves and turns like a player and lets go. No game around it: tools/test/shuffle_rules_test.c lets it play whole games. */
#ifndef MAD2_NATIVE_MAD1SHUFFLE_CPU_H
#define MAD2_NATIVE_MAD1SHUFFLE_CPU_H
#include <stdlib.h>
#include "native_mad1shuffle_rules.h"
enum { SBC_OFF, SBC_EASY, SBC_MEDIUM, SBC_HARD, SBC_LEVELS };
#define SBC_TRY 5                            /* each toss is tried so often, every time a little different */
#define SBC_STEPS 4800                       /* 20 seconds, no puck slides that long */
/* how unsteady: power (.01 = 3 m at the far end), aim in degrees, place in meters; how many tosses it thinks of */
static const struct sbc_level { float power, aim, x; int think; } sbc_level[SBC_LEVELS] = { { 0, 0, 0, 0 }, { .040f, 1.8f, .5f, 10 }, { .016f, .8f, .25f, 28 }, { .006f, .3f, .1f, 60 } };
static struct sb_cpu { int turn, n, k; unsigned seed; float x, aim, power, cx, ca, cp, sum, best; double t; int ready; } sbc;          /* turn: which toss of the game this is for; c.: the toss being tried */
static float sbc_rand(void) { sbc.seed = sbc.seed * 1103515245u + 12345u; return (float)(sbc.seed >> 8 & 0xffff) / 65535.f; }
static float sbc_bell(void) { return (sbc_rand() + sbc_rand() + sbc_rand() + sbc_rand() - 2) * 1.73f; }          /* about 1 on average, never more than 3.5 */
static float sbc_in(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
/* what the board is worth for this side after the toss */
static float sbc_toss(const struct sb_game *now, float x, float aim, float power) {
    static struct sb_game g; g = *now; struct sb_puck *p = g.p + g.now; float v = SB_VMIN + power * power * SB_VRANGE, a = aim * .01745329f; int i, me = g.side;
    memset(p, 0, sizeof *p); p->st = SBP_LIVE; p->side = me; p->x = x; p->vx = v * sinf(a); p->vz = v * cosf(a); for (i = 0; i < SBC_STEPS && sbg_step(&g); i++) {}
    float r = (float)(sbg_worth(&g, me) - sbg_worth(&g, !me)); if (p->st == SBP_LIVE && sbg_points(&g, p->x, p->z)) r += .1f + .004f * p->z;          /* of two that are worth the same the one that lies deeper */
    return r;
}
/* the next toss to think about: the far fields from everywhere, the other side's pucks, and around the best one so far */
static void sbc_next(const struct sb_game *g, const struct sbc_level *l) {
    int foe[8], n = 0; for (int i = 0; i < 8; i++) if (g->p[i].st == SBP_LIVE && g->p[i].side != g->side) foe[n++] = i;
    float r = sbc_rand(), z; sbc.k = 0; sbc.sum = 0;
    if (sbc.n > l->think * 2 / 3) { sbc.cx = sbc.x + sbc_bell() * .5f; sbc.ca = sbc.aim + sbc_bell() * .6f; sbc.cp = sbc.power + sbc_bell() * .012f; }
    else {
        sbc.cx = (sbc_rand() * 2 - 1) * SB_SIDE;
        if (n && r < .45f) { const struct sb_puck *q = g->p + foe[(int)(sbc_rand() * .999f * n)]; sbc.ca = atan2f(q->x + (sbc_rand() - .5f) * SB_R - sbc.cx, q->z) * 57.29578f; z = q->z + sbc_rand() * 35; }          /* off with it */
        else { sbc.ca = atan2f((sbc_rand() * 2 - 1) * SB_SIDE - sbc.cx, 90) * 57.29578f; z = 80 + sbc_rand() * 15; }
        float v = sqrtf(2 * SB_BRAKE * z); sbc.cp = sqrtf(sbc_in((v - SB_VMIN) / SB_VRANGE, 0, 1));
    }
    sbc.cx = sbc_in(sbc.cx, -SB_SIDE, SB_SIDE); sbc.ca = sbc_in(sbc.ca, -SB_AIM, SB_AIM); sbc.cp = sbc_in(sbc.cp, .3f, 1);
}
/* one toss tried; 1 = it knows what it wants */
static int sbc_think(const struct sb_game *g, int level) {
    const struct sbc_level *l = sbc_level + level; const int id = g->round * 8 + g->thrown + 1;
    if (sbc.turn != id) { unsigned s = sbc.seed; memset(&sbc, 0, sizeof sbc); sbc.seed = s; sbc.turn = id; sbc.best = -1e9f; sbc_next(g, l); }
    if (sbc.ready) return 1;
    sbc.sum += sbc_toss(g, sbc_in(sbc.cx + sbc_bell() * l->x, -SB_SIDE, SB_SIDE), sbc.ca + sbc_bell() * l->aim, sbc_in(sbc.cp + sbc_bell() * l->power, 0, 1));
    if (++sbc.k < SBC_TRY) return 0;
    if (sbc.sum > sbc.best) sbc.best = sbc.sum, sbc.x = sbc.cx, sbc.aim = sbc.ca, sbc.power = sbc.cp;
    if (++sbc.n < l->think) { sbc_next(g, l); return 0; }
    sbc.x = sbc_in(sbc.x + sbc_bell() * l->x, -SB_SIDE, SB_SIDE); sbc.aim = sbc_in(sbc.aim + sbc_bell() * l->aim, -SB_AIM, SB_AIM); sbc.power = sbc_in(sbc.power + sbc_bell() * l->power, .05f, 1); return sbc.ready = 1;          /* its hand */
}
/* the turn of the computer: what sbg_run gets for move, turn and press. The toss itself does not wait for a picture (one is .014 of the meter, 4 m): the power is put in as it was wanted */
static void sbc_play(struct sb_game *g, int level, float dt, int tries, float *move, float *turn, int *press) {
    *move = *turn = 0; *press = 0;
    if (g->state == SBG_AIM) {
        while (tries-- > 0 && !sbc_think(g, level)) {}
        if (!sbc.ready || sbc.turn != g->round * 8 + g->thrown + 1 || g->t < .7) return;
        const float vx = 20 * SB_FT * dt, va = SB_TURN / 3 * dt, dx = sbc.x - g->x, da = sbc.aim - g->aim;
        if (fabsf(dx) > vx) { *move = dx > 0 ? 1 : -1; return; } g->x = sbc.x;
        if (fabsf(da) > va) { *turn = da > 0 ? 1.f / 3 : -1.f / 3; return; } g->aim = sbc.aim;
        sbc.t += dt; if (sbc.t > .35) *press = 1;
    } else if (g->state == SBG_POWER && g->t >= sbc.power * SB_METER) { g->meter = g->power = sbc.power; g->state = SBG_RUN; g->t = 0; }
}
#endif
