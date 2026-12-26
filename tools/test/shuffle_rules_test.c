/* gcc -O2 -Wall -o /tmp/t tools/test/shuffle_rules_test.c -lm && /tmp/t : rules and physics of the first game's shuffleboard (source/runtime/native_mad1shuffle_rules.h) */
#include <stdio.h>
#include <stdlib.h>
#include "../../source/runtime/native_mad1shuffle_rules.h"
static int bad; static struct sb_game g;
#define OK(c, ...) do { if (!(c)) { bad++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void fields(int board) {
    static const struct sb_field pool[] = { { 0, -4.7f, 4.59f, 10.76f, 32.44f }, { 1, -4.6f, 4.67f, 32.91f, 85.54f }, { 2, -4.6f, 4.7f, 85.84f, 90.18f }, { 3, -4.7f, 4.6f, 90.5f, 94.83f }, { 9, -4.5f, 4.7f, 95, 96.6f } };
    static const struct sb_field tiki[] = { { 0, -4.8f, 4.5f, 9.8f, 32.7f }, { 1, -4.7f, 4.6f, 33.69f, 83.76f }, { 2, -4.6f, 4.7f, 84.16f, 87.72f }, { 3, -4.6f, 4.7f, 87.94f, 91.81f }, { 4, -4.48f, -1.54f, 91.97f, 94.9f }, { 4, 1.74f, 4.68f, 91.99f, 94.93f }, { 5, -1.14f, 1.33f, 92.19f, 94.82f } };
    memset(&g, 0, sizeof g); g.nf = board == SBB_TIKI ? 7 : 5; memcpy(g.f, board == SBB_TIKI ? tiki : pool, sizeof(struct sb_field) * g.nf);
    if (board == SBB_ICE) for (int i = 0; i < SB_NZ; i++) for (int j = 0; j < 9; j++) { float z = (SB_Z0 + i * SB_DZ - 48) / 40, k = z * z < 1 ? 1 - z * z : 0; g.h[i][j] = .16f + k * .026f * (j - 4) * (j - 4); }      /* about what the level has */
}
static int seen;
/* a toss with the given power; returns the puck */
static struct sb_puck *toss(float x, float aim, float power, float fps) {
    OK(g.state == SBG_AIM, "not aiming but %d", g.state); int k = g.now; g.x = x; g.aim = aim; g.t = 1; sbg_run(&g, 1 / fps, 0, 0, 1, 0); OK(g.state == SBG_POWER, "no meter");
    g.t = 1; sbg_run(&g, 0, 0, 0, 1, 0); OK(g.state == SBG_RUN, "no run"); g.power = power;
    for (int i = 0; i < 60 * fps && (g.state == SBG_RUN || g.state == SBG_SLIDE); i++) { sbg_run(&g, 1 / fps, 0, 0, 0, 0); seen |= g.events; }
    OK(g.state == SBG_SHOW, "still moving"); return g.p + k;
}
static void next(float fps) { for (int i = 0; i < 20 * fps && g.state != SBG_AIM && g.state != SBG_WIN; i++) { sbg_run(&g, 1 / fps, 0, 0, 0, 0); seen |= g.events; } }
int main(void) {
    /* the first game: a toss at 58 % ends 116 feet away, 97 % goes over the end, about 83 % ends on the three */
    fields(SBB_POOL); sbg_start(&g, SBB_POOL, 9); OK(g.side == 0, "red begins");
    struct sb_puck *p = toss(0, 0, 1, 60); OK(p->st == SBP_GONE, "full power stays on");
    sbg_start(&g, SBB_POOL, 9); p = toss(0, 0, .583f, 60); OK(fabsf(p->z / SB_FT - 116) < 8, "58 %%: %.1f ft", p->z / SB_FT);
    sbg_start(&g, SBB_POOL, 9); p = toss(0, 0, .835f, 60); OK(sbg_points(&g, p->x, p->z) == 3, "83 %%: %.2f m", p->z);
    /* the same toss at different frame rates */
    float ref = 0; for (int f = 0; f < 4; f++) { static const float F[] = { 30, 60, 144, 240 }; fields(SBB_ICE); sbg_start(&g, SBB_ICE, 9); toss(1, 3, .7f, F[f]); next(F[f]); p = toss(1.2f, 3, .72f, F[f]); float s = 0; for (int i = 0; i < 2; i++) s += g.p[i].x * 7 + g.p[i].z; if (!f) ref = s; printf("fps %3.0f: %.5f %.5f\n", F[f], p->x, p->z); OK(s == ref, "differs"); }
    /* power against field */
    fields(SBB_POOL); int last = 0; for (int i = 0; i <= 100; i++) { sbg_start(&g, SBB_POOL, 9); p = toss(0, 0, i / 100.f, 60); int n = sbg_points(&g, p->x, p->z); if (n != last) printf("power %.2f -> %.1f m, %d points\n", i / 100., p->z, n), last = n; OK(n || p->st == SBP_FOUL || (p->st == SBP_GONE && i > 80), "short toss is no foul"); }
    /* over the side of the pool; held by the rails on tiki */
    seen = 0; sbg_start(&g, SBB_POOL, 9); p = toss(3, 6, .9f, 60); OK(p->st == SBP_GONE && (seen & SBE_SPLASH), "over the side: %d", p->st);
    fields(SBB_TIKI); seen = 0; sbg_start(&g, SBB_TIKI, 9); p = toss(3, 6, .8f, 60); OK(p->st == SBP_LIVE && (seen & SBE_RAIL), "rails: %d", p->st); printf("rails: %.2f %.2f\n", p->x, p->z);
    seen = 0; sbg_start(&g, SBB_TIKI, 9); p = toss(.1f, 0, .8f, 60); OK(seen & SBE_HEAD, "tiki head"); printf("head: %.2f %.2f\n", p->x, p->z);
    OK(sbg_points(&g, 0, 93) == 5 && sbg_points(&g, -3, 93) == 4 && sbg_points(&g, 3, 93) == 4 && sbg_points(&g, 1.5f, 93) == 3 && sbg_points(&g, 0, 30) == 0, "tiki fields");
    /* ice: comes back from the side */
    fields(SBB_ICE); sbg_start(&g, SBB_ICE, 9); p = toss(0, 4, .75f, 60); printf("ice: %.2f %.2f (straight line: %.2f)\n", p->x, p->z, tanf(4 * .01745f) * p->z); OK(p->st == SBP_LIVE, "ice lost %d", p->st);
    /* one puck knocks another one on */
    fields(SBB_POOL); seen = 0; sbg_start(&g, SBB_POOL, 9); toss(0, 0, .7f, 60); float z0 = g.p[0].z; next(60); OK(g.side == 1, "blue next"); toss(.1f, 0, .8f, 60); OK((seen & SBE_HIT) && g.p[0].z > z0, "no hit"); printf("hit: %.2f -> %.2f, the other %.2f\n", z0, g.p[0].z, g.p[1].z);
    /* scoring: only what lies deeper than the other side's best */
    int s; memset(g.p, 0, sizeof g.p); for (int i = 0; i < 5; i++) { static const float Z[] = { 92, 87, 60, 50, 94.7f }; g.p[i].st = SBP_LIVE; g.p[i].side = i == 2 || i == 3; g.p[i].z = Z[i]; }
    OK(sbg_count(&g, &s) == 9 && s == 0, "count"); g.p[2].z = 88; OK(sbg_count(&g, &s) == 7 && s == 0, "count 2"); g.p[2].z = 94.9f; OK(sbg_count(&g, &s) == 4 && s == 1, "count 3"); memset(g.p, 0, sizeof g.p); OK(sbg_count(&g, &s) == 0 && s == -1, "nobody");
    /* a round without points: who begins next */
    sbg_start(&g, SBB_POOL, 9); for (int i = 0; i < 8; i++) { toss(0, 0, 0, 60); next(60); } OK(g.round == 2 && g.score[0] + g.score[1] == 0 && g.first == 1 && g.side == 1, "empty round %d %d", g.round, g.first);
    /* whole games with random tosses */
    int won[2] = { 0 }, rounds = 0, big = 0; srand(1);
    for (int n = 0; n < 60; n++) for (int b = 0; b < 3; b++) { fields(b); sbg_start(&g, b, n & 1 ? 15 : 9); int k = 0; while (g.state != SBG_WIN && k++ < 4000) { toss((rand() % 200 - 100) / 40.f, (rand() % 200 - 100) / 70.f, .6f + rand() % 30 / 100.f, 60); next(60); } OK(g.state == SBG_WIN && g.score[g.won] >= g.target, "no end"); won[g.won]++; rounds += g.round; if (g.gain > big) big = g.gain; }
    printf("180 games: red %d, blue %d, %.1f rounds each, best round %d\n", won[0], won[1], rounds / 180., big); OK(won[0] > 50 && won[1] > 50, "one side always wins");
    printf(bad ? "%d FAILED\n" : "all fine\n", bad); return bad != 0;
}
