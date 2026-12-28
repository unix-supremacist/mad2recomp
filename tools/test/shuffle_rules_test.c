/* gcc -O2 -Wall -o /tmp/t tools/test/shuffle_rules_test.c -lm && /tmp/t : rules and physics of the first game's shuffleboard (source/runtime/native_mad1shuffle_rules.h) */
#include <stdio.h>
#include <stdlib.h>
#include "../../source/runtime/native_mad1shuffle_cpu.h"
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
int main(int argc, char **argv) {
    /* the first game: a toss at 58 % ends 116 feet away, 97 % goes over the end, about 84 % ends on the three */
    fields(SBB_POOL); sbg_start(&g, SBB_POOL, 9); OK(g.side == 0, "red begins");
    struct sb_puck *p = toss(0, 0, 1, 60); OK(p->st == SBP_GONE, "full power stays on");
    sbg_start(&g, SBB_POOL, 9); p = toss(0, 0, .583f, 60); OK(fabsf(p->z / SB_FT - 116) < 8, "58 %%: %.1f ft", p->z / SB_FT);
    sbg_start(&g, SBB_POOL, 9); p = toss(0, 0, .842f, 60); OK(sbg_points(&g, p->x, p->z) == 3, "84 %%: %.2f m", p->z);
    /* the same toss at different frame rates */
    float ref = 0; for (int f = 0; f < 4; f++) { static const float F[] = { 30, 60, 144, 240 }; fields(SBB_ICE); sbg_start(&g, SBB_ICE, 9); toss(1, 3, .7f, F[f]); next(F[f]); p = toss(1.2f, 3, .72f, F[f]); float s = 0; for (int i = 0; i < 2; i++) s += g.p[i].x * 7 + g.p[i].z; if (!f) ref = s; printf("fps %3.0f: %.5f %.5f\n", F[f], p->x, p->z); OK(s == ref, "differs"); }
    /* power against field */
    fields(SBB_POOL); int last = 0; for (int i = 0; i <= 100; i++) { sbg_start(&g, SBB_POOL, 9); p = toss(0, 0, i / 100.f, 60); int n = sbg_points(&g, p->x, p->z); if (n != last) printf("power %.2f -> %.1f m, %d points\n", i / 100., p->z, n), last = n; OK(n || p->st == SBP_FOUL || (p->st == SBP_GONE && i > 80), "short toss is no foul"); }
    /* over the side of the pool; held by the rails on tiki */
    seen = 0; sbg_start(&g, SBB_POOL, 9); p = toss(3, 6, .9f, 60); OK(p->st == SBP_GONE && (seen & SBE_SPLASH), "over the side: %d", p->st);
    fields(SBB_TIKI); seen = 0; sbg_start(&g, SBB_TIKI, 9); p = toss(3, 6, .8f, 60); OK(p->st == SBP_LIVE && (seen & SBE_RAIL), "rails: %d", p->st); printf("rails: %.2f %.2f\n", p->x, p->z);
    seen = 0; sbg_start(&g, SBB_TIKI, 9); p = toss(.1f, 0, .8f, 60); OK(seen & SBE_HEAD, "tiki head"); printf("head: %.2f %.2f\n", p->x, p->z);
    OK(sbg_points(&g, 0, 93) == 5 && sbg_points(&g, -3, 93) == 4 && sbg_points(&g, 3, 93) == 4 && sbg_points(&g, 1.5f, 93) == 4 && sbg_points(&g, -1.3f, 93) == 4 && sbg_points(&g, 0, 92.4f) == 3 && sbg_points(&g, 0, 30) == 0, "tiki fields");
    /* on a line the lower number counts, on the foul line it is a foul; sticking out over the end = hanger */
    fields(SBB_POOL); { static const float Z[][2] = { { 8, 0 }, { 33.1f, 0 }, { 33.25f, 1 }, { 86.2f, 1 }, { 86.35f, 2 }, { 90.85f, 2 }, { 91, 3 }, { 94.2f, 3 }, { 94.35f, 4 }, { 95, 4 } }; for (int i = 0; i < 10; i++) OK(sbg_points(&g, 0, Z[i][0]) == Z[i][1], "pool at %.2f: %d", Z[i][0], sbg_points(&g, 0, Z[i][0])); }
    /* ice: comes back from the side */
    fields(SBB_ICE); sbg_start(&g, SBB_ICE, 9); p = toss(0, 4, .75f, 60); printf("ice: %.2f %.2f (straight line: %.2f)\n", p->x, p->z, tanf(4 * .01745f) * p->z); OK(p->st == SBP_LIVE, "ice lost %d", p->st);
    /* one puck knocks another one on */
    fields(SBB_POOL); seen = 0; sbg_start(&g, SBB_POOL, 9); toss(0, 0, .7f, 60); float z0 = g.p[0].z; next(60); OK(g.side == 1, "blue next"); toss(.1f, 0, .8f, 60); OK((seen & SBE_HIT) && g.p[0].z > z0, "no hit"); printf("hit: %.2f -> %.2f, the other %.2f\n", z0, g.p[0].z, g.p[1].z);
    /* scoring: every puck counts for its side; by the first game's rule only what has no puck of the other side in front of it (half a meter is not in front) */
    memset(g.p, 0, sizeof g.p); for (int i = 0; i < 5; i++) { static const float Z[] = { 92, 87, 60, 50, 94.7f }; g.p[i].st = SBP_LIVE; g.p[i].side = i == 2 || i == 3; g.p[i].z = Z[i]; }
    #define COUNT(a, b) (sbg_worth(&g, 0) == (a) && sbg_worth(&g, 1) == (b))
    g.front = 0; OK(COUNT(9, 2), "both sides count: %d %d", sbg_worth(&g, 0), sbg_worth(&g, 1)); sbg_tally(&g); OK(g.ntally == 5 && g.tally[0] == 3 && g.tally[1] == 2 && g.tally[2] == 1 && g.tally[3] == 0 && g.tally[4] == 4, "all five, nearest first");
    g.front = 1; OK(COUNT(9, 0), "count"); g.p[2].z = 88; OK(COUNT(7, 0), "count 2"); g.p[2].z = 94.9f; OK(COUNT(4, 4), "both within half a meter"); g.p[4].z = 94.4f; OK(COUNT(0, 4), "count 3"); sbg_tally(&g); OK(g.ntally == 1 && g.tally[0] == 2, "tally");
    g.p[2].z = 60; g.p[4].z = 94.7f; sbg_tally(&g); OK(g.ntally == 3 && g.tally[0] == 1 && g.tally[1] == 0 && g.tally[2] == 4, "nearest first"); memset(g.p, 0, sizeof g.p); OK(COUNT(0, 0), "nobody");
    /* a round that is counted: puck by puck, the score is what was shown before, the one with more points begins */
    for (int front = 0; front < 2; front++) {
        static const float P[] = { .8f, .7f, .81f, .75f, .6f, .82f, .5f, .84f }; int w[2] = { 0 }, adds = 0; g.front = front; sbg_start(&g, SBB_POOL, 15); OK(g.front == front, "the choice is gone");
        for (int i = 0; i < 8; i++) { toss((i % 5 - 2) * 1.6f, 0, P[i], 60); if (i < 7) next(60); }
        while (g.state == SBG_SHOW) { w[0] = sbg_worth(&g, 0); w[1] = sbg_worth(&g, 1); sbg_run(&g, 1 / 60.f, 0, 0, 0, 0); } while (g.state == SBG_COUNT) { sbg_run(&g, 1 / 60.f, 0, 0, 0, 0); adds += (g.events & SBE_ADD) != 0; }
        printf("round, %s: red %d, blue %d in %d pucks\n", front ? "leader scores" : "both score", g.score[0], g.score[1], adds);
        OK(g.score[0] == w[0] && g.score[1] == w[1] && adds && !(w[0] && w[1]) == front && w[0] != w[1] && g.first == (w[1] > w[0]) && g.hammer == !g.first && g.round == 2, "round %d:%d for %d:%d, %d begins", g.score[0], g.score[1], w[0], w[1], g.first);
    }
    /* both reach the goal in the same round: the one with more wins, not the one who is counted first; level: another round */
    for (int k = 0; k < 3; k++) {
        static const float Z[3][2] = { { 60, 92 }, { 92, 60 }, { 88, 89 } }; g.front = 0; sbg_start(&g, SBB_POOL, 9); g.score[0] = g.score[1] = 8; g.thrown = 8; g.now = 7; g.state = SBG_SHOW; g.t = 0;
        for (int i = 0; i < 2; i++) g.p[i].st = SBP_LIVE, g.p[i].side = i, g.p[i].z = Z[k][i];
        for (int i = 0; i < 1200 && g.state != SBG_WIN && g.state != SBG_AIM; i++) sbg_run(&g, 1 / 60.f, 0, 0, 0, 0);
        OK(k == 2 ? g.state == SBG_AIM && g.score[0] == 10 && g.score[1] == 10 : g.state == SBG_WIN && g.won == (k == 0) && g.score[k == 0] == 11 && g.score[k] == 9, "both over the goal %d: state %d, won %d, %d:%d", k, g.state, g.won, g.score[0], g.score[1]);
    }
    /* a round without points: who begins next */
    sbg_start(&g, SBB_POOL, 9); for (int i = 0; i < 8; i++) { toss(0, 0, 0, 60); next(60); } OK(g.round == 2 && g.score[0] + g.score[1] == 0 && g.first == 1 && g.side == 1, "empty round %d %d", g.round, g.first);
    /* whole games with random tosses */
    int won[2] = { 0 }, rounds = 0, big = 0; srand(1);
    for (int n = 0; n < 60; n++) for (int b = 0; b < 3; b++) { fields(b); g.front = n / 2 & 1; sbg_start(&g, b, n & 1 ? 15 : 9); int k = 0; while (g.state != SBG_WIN && k++ < 4000) { toss((rand() % 200 - 100) / 40.f, (rand() % 200 - 100) / 70.f, .6f + rand() % 30 / 100.f, 60); next(60); } OK(g.state == SBG_WIN && g.score[g.won] >= g.target, "no end"); won[g.won]++; rounds += g.round; if (g.gain > big) big = g.gain; }
    printf("180 games: red %d, blue %d, %.1f rounds each, best round %d\n", won[0], won[1], rounds / 180., big); OK(won[0] > 50 && won[1] > 50, "one side always wins");
    /* the computer: every level finishes its games, a better one wins more often and fouls less */
    static const int pair[][2] = { { SBC_EASY, SBC_MEDIUM }, { SBC_MEDIUM, SBC_HARD }, { SBC_EASY, SBC_HARD } }; int N = argc > 1 ? atoi(argv[1]) : 8, lost[4] = { 0 }, all[4] = { 0 }, pts[4] = { 0 }, slow = 0;
    for (int k = 0; k < 3; k++) { int w = 0, m = 0; for (int b = 0; b < 3; b++) for (int n = 0; n < N; n++, m++) {
        int lv[2] = { pair[k][n & 1], pair[k][!(n & 1)] }, was = 0; fields(b); g.front = n >> 1 & 1; sbg_start(&g, b, 9); sbc.seed = (unsigned)(n * 77 + b * 7 + k); sbc.turn = 0; const float fps = n % 3 ? 60 : 30; long i = 0;
        for (; g.state != SBG_WIN && i < 60 * 60 * 40; i++) { float mv = 0, tu = 0; int pr = 0, L = lv[g.side]; if (g.state <= SBG_POWER) sbc_play(&g, L, 1 / fps, 4, &mv, &tu, &pr); if (g.state == SBG_AIM && g.t > slow / 100.) slow = (int)(g.t * 100);
            sbg_run(&g, 1 / fps, mv, tu, pr, 0); if (g.events & SBE_TOSS) was = g.now, all[L]++; if (g.events & SBE_REST) { int p = sbg_points(&g, g.p[was].x, g.p[was].z); if (g.p[was].st == SBP_LIVE && p) pts[L] += p; else lost[L]++; } }
        OK(g.state == SBG_WIN, "level %d against %d on board %d never ends", lv[0], lv[1], b); w += lv[g.won] == pair[k][1]; }
        printf("computer %d against %d: %d of %d games to %d\n", pair[k][0], pair[k][1], w, m, pair[k][1]); OK(w > m / 2, "the better one loses"); }
    for (int l = 1; l < 4; l++) printf("level %d: %.2f points a toss, %d %% wasted\n", l, (float)pts[l] / all[l], 100 * lost[l] / all[l]); printf("longest turn %.1f s\n", slow / 100.);
    printf(bad ? "%d FAILED\n" : "all fine\n", bad); return bad != 0;
}
