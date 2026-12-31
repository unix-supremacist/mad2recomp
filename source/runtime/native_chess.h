/* Technoblade Animal Chess AI (>=6 search depth in animalChessRTLib's AI::service).
 *
 * Animal Chess / Jungle Chess is a small 7x9 game.  The game's own Sun-Tzu AI runs in animalChessRTLib (0x64000000):
 * AI::getBestMove (0x64001490) allocates a root search node at AI+8, fills its 32 move slots at node+0x30 with
 * getAllValidMoves (0x64002080), sets the chosen index node+0x18 = -1 and sets thinking (AI+0x3eb0) = 1.  Each frame
 * AI::service (0x64001590) advances the search; when it clears thinking, the manager (update 0x64001ad0) calls getResult,
 * consumes the chosen move and applies it to the board.
 *
 * A Technoblade match is identified by the script's who_controls = 14, which passes depth = 6 to getBestMove (Sun-Tzu is
 * who_controls = 13, depth = 5).  For depth == 6 the service entry (source/patches/animalChessRTLib.technoblade.edit)
 * calls mad2_chess_service(): it runs a synchronous iterative-deepening alpha-beta search over a pure copy of the board
 * with a stronger positional evaluation and weighted choice among near-best root moves (private PRNG, MAD2_CHESS_SEED
 * for reproducible tests), writes the matched root move index and clears thinking.  The manager then consumes the move
 * in the same frame.  Sun-Tzu and every other depth run the original code untouched.
 *
 * Moves follow the rules decoded from animalChessRTLib::getValidMoveInternal (0x64001da0) and getAllValidMoves
 * (0x64002080): orthogonal steps one square; rats may enter the water; lions/tigers jump across water (3 columns or
 * 4 rows, intermediates must be empty); own den forbidden; entering the opponent den wins; a rat in water cannot
 * capture an elephant on land; a defender on the attacker's trap square can be captured by any rank; otherwise rank
 * atk >= def, except rat beats elephant and elephant cannot beat rat.
 *
 * Pure code (NcState/NcMove/m2c_*) is also compiled by a standalone test/benchmark harness.  Guest glue is guarded by
 * MAD2_CHESS_LIVE (set in source/runtime/linux_runtime.c just before the include). */
#ifndef NATIVE_CHESS_H
#define NATIVE_CHESS_H

#define NC_W 7
#define NC_H 9
#define NC_N 63
#define NC_INF 1000000
#define NC_WIN 100000

typedef struct { unsigned char sq[NC_N]; unsigned char side; unsigned long long hash; } NcState;
typedef struct { unsigned char from, to, piece, captured, win; } NcMove;   /* captured = 0xff when empty */
typedef struct { NcMove m; int root_idx; int score; } NcRoot;

typedef struct {
    double start_sec;
    double limit_sec;
    unsigned long long nodes;
    int aborted;
    int ply;
    int depth_completed;
    int margin;
    unsigned long long rng;
} NcSearch;

/* ---- Zobrist hashing, transposition table and move-ordering history (search only) ---- */
static unsigned long long nc_zob[2][8][NC_N], nc_zside;
static int nc_zinit;
static int nc_hist[2][NC_N][NC_N];
static unsigned char nc_killer[64][2][2];

static unsigned long long nc_mix64(unsigned long long x) {
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

static void nc_zinit_fn(void) {
    if (nc_zinit) return;
    nc_zinit = 1;
    unsigned long long x = 0x243f6a8885a308d3ull;
    for (int a = 0; a < 2; a++) for (int b = 0; b < 8; b++) for (int c = 0; c < NC_N; c++) {
        x = nc_mix64(x + (unsigned long long)(a * 8 * NC_N + b * NC_N + c + 1));
        nc_zob[a][b][c] = x;
    }
    nc_zside = nc_mix64(x ^ 0xdeadbeefcafebabeull);
}

static void nc_hash_state(NcState *s) {
    nc_zinit_fn();
    unsigned long long h = 0;
    for (int i = 0; i < NC_N; i++) {
        int v = s->sq[i];
        if (v) h ^= nc_zob[v >> 4][(v & 15) - 1][i];
    }
    if (s->side) h ^= nc_zside;
    s->hash = h;
}

#define NC_TT_BITS 18
#define NC_TT_SIZE (1u << NC_TT_BITS)
#define NC_TT_EXACT 1
#define NC_TT_LOWER 2
#define NC_TT_UPPER 3
typedef struct {
    unsigned long long key;
    int score;
    short depth;
    unsigned char flag, from, to, piece, captured, win;
} NcTT;
static NcTT nc_tt[NC_TT_SIZE];

static int nc_val(int type) {
    static const unsigned short v[8] = { 430, 155, 300, 440, 590, 740, 870, 1000 };
    return type >= 0 && type < 8 ? v[type] : 0;
}

static int nc_is_water(int x, int y) {
    return y >= 3 && y <= 5 && (x == 1 || x == 2 || x == 4 || x == 5);
}

/* trap squares around side's own den: enemy pieces standing there are weakened against side's pieces */
static int nc_is_trap(int side, int x, int y) {
    if (!side) return (y == 0 && (x == 2 || x == 4)) || (y == 1 && x == 3);
    return (y == 8 && (x == 2 || x == 4)) || (y == 7 && x == 3);
}

static int nc_can_capture(int atk, int def) {
    if (atk == 0 && def == 7) return 1;      /* rat takes elephant */
    if (atk == 7 && def == 0) return 0;      /* elephant cannot take rat */
    return atk >= def;
}

/* all legal moves of st->side; cap_only keeps captures and den wins (for quiescence) */
static int nc_gen_moves(const NcState *s, NcMove *out, int max, int cap_only) {
    int n = 0, side = s->side;
    for (int y = 0; y < NC_H; y++) for (int x = 0; x < NC_W; x++) {
        int idx = y * NC_W + x;
        int v = s->sq[idx];
        if (!v || (v >> 4) != side) continue;
        int type = (v & 15) - 1;
        for (int d = 0; d < 4; d++) {
            int dx = d == 0 ? 1 : d == 1 ? -1 : 0;
            int dy = d == 2 ? 1 : d == 3 ? -1 : 0;
            int tx = x + dx, ty = y + dy;
            if (tx < 0 || tx >= NC_W || ty < 0 || ty >= NC_H) continue;
            if (nc_is_water(tx, ty)) {
                if (type == 0) {
                    /* rat swims */
                } else if (type == 5 || type == 6) {
                    if (dx) {
                        int ok = 1;
                        for (int k = 1; k <= 2; k++) {
                            int cx = x + dx * k;
                            if (cx < 0 || cx >= NC_W || s->sq[y * NC_W + cx]) { ok = 0; break; }
                        }
                        if (!ok) continue;
                        tx = x + 3 * dx; ty = y;
                    } else {
                        int ok = 1;
                        for (int k = 1; k <= 3; k++) {
                            int cy = y + dy * k;
                            if (cy < 0 || cy >= NC_H || s->sq[cy * NC_W + x]) { ok = 0; break; }
                        }
                        if (!ok) continue;
                        tx = x; ty = y + 4 * dy;
                    }
                    if (tx < 0 || tx >= NC_W || ty < 0 || ty >= NC_H) continue;
                } else continue;      /* only the rat may enter water */
            }
            int own_den_y = side ? 8 : 0;
            int opp_den_y = side ? 0 : 8;
            if (tx == 3 && ty == own_den_y) continue;
            int tidx = ty * NC_W + tx;
            int tv = s->sq[tidx];
            int is_win = (tx == 3 && ty == opp_den_y);
            int cap = 0xff;
            if (tv) {
                if ((tv >> 4) == side) continue;
                int dt = (tv & 15) - 1;
                if (type == 0 && nc_is_water(x, y) && !nc_is_water(tx, ty) && dt == 7) continue;
                if (!nc_is_trap(side, tx, ty) && !nc_can_capture(type, dt)) continue;
                cap = dt;
            }
            if (cap_only && cap == 0xff && !is_win) continue;
            if (n < max) {
                NcMove *m = &out[n];
                m->from = (unsigned char)idx; m->to = (unsigned char)tidx;
                m->piece = (unsigned char)type; m->captured = (unsigned char)cap; m->win = (unsigned char)is_win;
            }
            n++;
        }
    }
    return n;
}

static void nc_apply(NcState *s, const NcMove *m) {
    int side = s->side;
    s->hash ^= nc_zob[side][m->piece][m->from] ^ nc_zob[side][m->piece][m->to] ^ nc_zside;
    if (m->captured != 0xff) s->hash ^= nc_zob[side ^ 1][m->captured][m->to];
    s->sq[m->to] = s->sq[m->from];
    s->sq[m->from] = 0;
    s->side ^= 1;
}

static void nc_unapply(NcState *s, const NcMove *m) {
    s->side ^= 1;
    int side = s->side;
    s->hash ^= nc_zside ^ nc_zob[side][m->piece][m->from] ^ nc_zob[side][m->piece][m->to];
    if (m->captured != 0xff) s->hash ^= nc_zob[side ^ 1][m->captured][m->to];
    unsigned char p = s->sq[m->to];
    s->sq[m->from] = p;
    s->sq[m->to] = m->captured == 0xff ? 0 : (unsigned char)(((side ^ 1) << 4) | (m->captured + 1));
}

/* side 0's point of view */
static int nc_eval0(const NcState *s) {
    int score = 0, rat[2] = { 0, 0 };
    for (int i = 0; i < NC_N; i++) {
        int v = s->sq[i];
        if (v) rat[(v >> 4)] |= (int)(((v & 15) - 1) == 0);
    }
    for (int y = 0; y < NC_H; y++) for (int x = 0; x < NC_W; x++) {
        int v = s->sq[y * NC_W + x];
        if (!v) continue;
        int side = v >> 4, type = (v & 15) - 1;
        int val = nc_val(type);
        int pos = 0;
        int adv = side ? 8 - y : y;
        pos += adv * (type == 0 ? 6 : 7);
        int edy = side ? y : 8 - y;
        int dist = (x > 3 ? x - 3 : 3 - x) + (edy < 0 ? 0 : edy);
        /* Distance to the opponent's den decides Jungle Chess (entering it wins at once): a piece next to the den
         * threatens an immediate win, and an enemy piece close to our own den must be stopped.  This dominates
         * material far beyond the search horizon, unlike the old small (10-dist)*4 nudge. */
        if (dist == 1) pos += 1500;
        else if (dist == 2) pos += 450;
        else if (dist == 3) pos += 200;
        else if (dist == 4) pos += 100;
        else if (dist < 10) pos += (10 - dist) * (type == 0 ? 3 : 4);
        if (type == 0 && nc_is_water(x, y)) pos += 50;
        if (side == 0 && nc_is_trap(1, x, y)) pos -= 90;
        if (side == 1 && nc_is_trap(0, x, y)) pos -= 90;
        if (type == 7 && rat[side ^ 1]) val -= 160;      /* elephant is threatened while the enemy rat lives */
        score += side ? -(val + pos) : (val + pos);
    }
    return score;
}

static int nc_eval_side(const NcState *s) {
    int e = nc_eval0(s);
    return s->side ? -e : e;
}

static int nc_move_order(const NcMove *m, int side, int ply, int ttf, int ttt) {
    if (m->win) return 100000000;
    if (m->captured != 0xff) return 10000000 + nc_val(m->captured) * 16 - nc_val(m->piece);
    int sc = nc_hist[side][m->from][m->to];
    if (m->from == ttf && m->to == ttt) sc += 20000000;
    if (ply >= 0 && ply < 64) {
        if (m->from == nc_killer[ply][0][0] && m->to == nc_killer[ply][0][1]) sc += 2000000;
        else if (m->from == nc_killer[ply][1][0] && m->to == nc_killer[ply][1][1]) sc += 1500000;
    }
    return sc;
}

static void nc_sort_moves(NcMove *m, int n, int side, int ply, int ttf, int ttt) {
    for (int i = 1; i < n; i++) {
        NcMove k = m[i];
        int ks = nc_move_order(&k, side, ply, ttf, ttt), j = i - 1;
        while (j >= 0 && nc_move_order(&m[j], side, ply, ttf, ttt) < ks) { m[j + 1] = m[j]; j--; }
        m[j + 1] = k;
    }
}

static int nc_time_up(NcSearch *ctx) {
    ctx->nodes++;
    if ((ctx->nodes & 63u) != 0) return 0;
    double t = (double)clock() / (double)CLOCKS_PER_SEC - ctx->start_sec;
    if (t >= ctx->limit_sec) { ctx->aborted = 1; return 1; }
    return 0;
}

static int nc_qsearch(NcState *s, int alpha, int beta, NcSearch *ctx, int qdepth) {
    if (nc_time_up(ctx)) return 0;
    int stand = nc_eval_side(s);
    if (qdepth <= 0 || stand >= beta) return stand;
    if (stand > alpha) alpha = stand;
    NcMove moves[64];
    int n = nc_gen_moves(s, moves, 64, 1);
    if (n > 64) n = 64;
    if (!n) return stand;
    nc_sort_moves(moves, n, s->side, ctx->ply, -1, -1);
    int best = stand;
    for (int i = 0; i < n; i++) {
        NcMove *m = &moves[i];
        int sc;
        if (m->win) sc = NC_WIN - (ctx->ply + 1);
        else {
            nc_apply(s, m); ctx->ply++;
            sc = -nc_qsearch(s, -beta, -alpha, ctx, qdepth - 1);
            ctx->ply--; nc_unapply(s, m);
            if (ctx->aborted) return 0;
        }
        if (sc > best) best = sc;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    return best;
}

static int nc_adjust_tt(int score, int ply, int store) {
    if (score > NC_WIN / 2) return store ? score + ply : score - ply;
    if (score < -NC_WIN / 2) return store ? score - ply : score + ply;
    return score;
}

static int nc_negamax(NcState *s, int depth, int alpha, int beta, NcSearch *ctx) {
    if (nc_time_up(ctx)) return 0;
    if (depth <= 0) return nc_qsearch(s, alpha, beta, ctx, 4);
    int alpha_orig = alpha;
    unsigned int tti = (unsigned int)(s->hash ^ (s->hash >> 29)) & (NC_TT_SIZE - 1u);
    NcTT *te = &nc_tt[tti];
    int ttf = -1, ttt = -1;
    if (te->key == s->hash) {
        ttf = te->from; ttt = te->to;
        if (te->depth >= depth) {
            int sc = nc_adjust_tt(te->score, ctx->ply, 0);
            if (te->flag == NC_TT_EXACT) return sc;
            if (te->flag == NC_TT_LOWER && sc >= beta) return sc;
            if (te->flag == NC_TT_UPPER && sc <= alpha) return sc;
        }
    }
    NcMove moves[64];
    int n = nc_gen_moves(s, moves, 64, 0);
    if (n > 64) n = 64;
    if (!n) return -NC_WIN + ctx->ply;      /* side to move has no move: loses (manager state 6) */
    nc_sort_moves(moves, n, s->side, ctx->ply, ttf, ttt);
    int best = -NC_INF, besti = 0;
    for (int i = 0; i < n; i++) {
        NcMove *m = &moves[i];
        int sc;
        if (m->win) sc = NC_WIN - (ctx->ply + 1);
        else {
            nc_apply(s, m); ctx->ply++;
            if (i == 0) sc = -nc_negamax(s, depth - 1, -beta, -alpha, ctx);
            else {
                sc = -nc_negamax(s, depth - 1, -alpha - 1, -alpha, ctx);
                if (!ctx->aborted && sc > alpha && sc < beta)
                    sc = -nc_negamax(s, depth - 1, -beta, -alpha, ctx);
            }
            ctx->ply--; nc_unapply(s, m);
            if (ctx->aborted) return 0;
        }
        if (sc > best) { best = sc; besti = i; }
        if (best > alpha) alpha = best;
        if (alpha >= beta) {
            if (m->captured == 0xff && !m->win && ctx->ply < 64) {
                if (!(nc_killer[ctx->ply][0][0] == m->from && nc_killer[ctx->ply][0][1] == m->to)) {
                    nc_killer[ctx->ply][1][0] = nc_killer[ctx->ply][0][0]; nc_killer[ctx->ply][1][1] = nc_killer[ctx->ply][0][1];
                    nc_killer[ctx->ply][0][0] = m->from; nc_killer[ctx->ply][0][1] = m->to;
                }
                int h = nc_hist[s->side][m->from][m->to] + depth * depth;
                nc_hist[s->side][m->from][m->to] = h > 1000000 ? 1000000 : h;
            }
            break;
        }
    }
    NcTT *se = &nc_tt[tti];
    se->key = s->hash;
    se->score = nc_adjust_tt(best, ctx->ply, 1);
    se->depth = (short)depth;
    se->flag = best <= alpha_orig ? NC_TT_UPPER : best >= beta ? NC_TT_LOWER : NC_TT_EXACT;
    NcMove *bm = &moves[besti];
    se->from = bm->from; se->to = bm->to; se->piece = bm->piece; se->captured = bm->captured; se->win = bm->win;
    return best;
}

static unsigned long long nc_rng_next(NcSearch *ctx) {
    unsigned long long x = ctx->rng;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    ctx->rng = x;
    return x * 2685821657736338717ull;
}

/* Scores root candidates with iterative-deepening alpha-beta.  A first pass (true alpha-beta at the root) finds
 * the exact best score quickly; a second, null-window pass tests the remaining moves against best-margin and
 * re-searches only near-best candidates exactly, so weighted choice has real scores without paying full-window
 * search for every root move. */
static void nc_search_roots(NcState *st, NcRoot *roots, int nr, NcSearch *ctx, int max_depth) {
    nc_hash_state(st);
    int prev[64];
    for (int i = 0; i < nr; i++) {
        NcMove *m = &roots[i].m;
        int sc = m->win ? NC_WIN - 1 : m->captured != 0xff ? nc_val(m->captured) * 4 : 0;
        prev[i] = roots[i].score = sc;
    }
    ctx->depth_completed = 0;
    for (int d = 1; d <= max_depth && d <= 12; d++) {
        int order[64], cur[64], exact[64];
        for (int i = 0; i < nr && i < 64; i++) { order[i] = i; cur[i] = -NC_INF; exact[i] = 0; }
        for (int i = 1; i < nr && i < 64; i++) {
            int k = order[i], j = i - 1;
            while (j >= 0 && prev[order[j]] < prev[k]) { order[j + 1] = order[j]; j--; }
            order[j + 1] = k;
        }
        int alpha = -NC_INF, completed = 1, best_i = order[0];
        for (int k = 0; k < nr && k < 64; k++) {
            int i = order[k];
            NcMove *m = &roots[i].m;
            int sc;
            if (m->win) { sc = NC_WIN - 1; cur[i] = sc; exact[i] = 1; if (sc > alpha) alpha = sc; continue; }
            NcState work = *st;
            nc_apply(&work, m);
            ctx->ply = 1;
            sc = -nc_negamax(&work, d - 1, -NC_INF, -alpha, ctx);
            ctx->ply = 0;
            if (ctx->aborted) { completed = 0; break; }
            if (sc > alpha) { alpha = sc; best_i = i; cur[i] = sc; exact[i] = 1; }
        }
        if (!completed) break;
        int best = alpha;
        int mg = ctx->margin > 0 ? ctx->margin : 0;
        int K = -(best - mg);
        int sentinel = best - mg - 1;
        /* Never let the out-of-range sentinel look like a mate/win score to nc_pick_root. */
        if (best >= NC_WIN / 2 && sentinel >= NC_WIN / 2) sentinel = NC_WIN / 2 - 1;
        /* candidate test/re-search (moves outside best-margin are stored as sentinel and never picked) */
        for (int k = 0; k < nr && k < 64; k++) {
            int i = order[k];
            if (exact[i]) continue;
            NcMove *m = &roots[i].m;
            if (m->win) { cur[i] = NC_WIN - 1; exact[i] = 1; continue; }
            NcState work = *st;
            nc_apply(&work, m);
            ctx->ply = 1;
            int v = nc_negamax(&work, d - 1, K, K + 1, ctx);
            ctx->ply = 0;
            if (ctx->aborted) { completed = 0; break; }
            if (v <= K) {
                /* candidate: re-search with a window covering [best-margin, best] exactly */
                v = nc_negamax(&work, d - 1, -best - 1, K + 1, ctx);
                ctx->ply = 0;
                if (ctx->aborted) { completed = 0; break; }
                cur[i] = -v;
                exact[i] = 1;
            } else cur[i] = sentinel;
        }
        if (!completed) break;
        for (int i = 0; i < nr && i < 64; i++) { prev[i] = cur[i]; roots[i].score = cur[i]; }
        ctx->depth_completed = d;
        (void)best_i;
        double used = (double)clock() / (double)CLOCKS_PER_SEC - ctx->start_sec;
        if (used >= ctx->limit_sec) { ctx->aborted = 1; break; }
    }
}

/* Weighted choice among root candidates within margin of the best score (winning moves preferred). */
static int nc_pick_root(const NcRoot *roots, int nr, NcSearch *ctx, int margin) {
    int best = -NC_INF;
    for (int i = 0; i < nr; i++) if (roots[i].score > best) best = roots[i].score;
    if (best >= NC_WIN / 2) {
        long long total = 0, weights[64];
        for (int i = 0; i < nr; i++) {
            weights[i] = 0;
            if (roots[i].score < NC_WIN / 2) continue;
            int gap = best - roots[i].score;
            weights[i] = gap <= 0 ? 128 : gap == 1 ? 48 : 16;
            total += weights[i];
        }
        if (total <= 0) return 0;
        unsigned long long roll = nc_rng_next(ctx) % (unsigned long long)total;
        for (int i = 0; i < nr; i++) {
            if (weights[i] <= 0) continue;
            if (roll < (unsigned long long)weights[i]) return i;
            roll -= (unsigned long long)weights[i];
        }
        return 0;
    }
    long long total = 0, weights[64];
    for (int i = 0; i < nr; i++) {
        weights[i] = 0;
        int gap = best - roots[i].score;
        if (gap < 0 || gap > margin) continue;
        weights[i] = 16 + (long long)(margin - gap) * 3;
        total += weights[i];
    }
    if (total <= 0) return 0;
    unsigned long long roll = nc_rng_next(ctx) % (unsigned long long)total;
    for (int i = 0; i < nr; i++) {
        if (weights[i] <= 0) continue;
        if (roll < (unsigned long long)weights[i]) return i;
        roll -= (unsigned long long)weights[i];
    }
    return 0;
}

#ifdef MAD2_CHESS_LIVE
/* ---- guest glue (linux_runtime.c includes this after native_tick60.h / native_achievements.h) ---- */
static int m2ch_init;
static int m2ch_log, m2ch_ms = 250, m2ch_margin = 40, m2ch_maxdepth = 10, m2ch_verify;
static unsigned long long m2ch_seed;
static int m2ch_seed_set;
static unsigned long long m2ch_moves;

/* Per-game position history, used to keep Technoblade from repeating a position or move line forever (the game has
 * no repetition draw).  A move that returns to a position already seen after an earlier Technoblade move, or reuses a
 * move already played from this exact position, is heavily penalised unless every legal move repeats. */
#define M2CH_HIST_MAX 256
static struct { unsigned long long pos, after; unsigned short mv; } m2ch_hist[M2CH_HIST_MAX];
static int m2ch_hist_n, m2ch_hist_next;
static unsigned char m2ch_init_sq[NC_N];
static int m2ch_init_done;

static int m2ch_is_initial(const NcState *st) {
    if (!m2ch_init_done) {
        m2ch_init_done = 1;
        static const int side0[8][2] = { {6,2},{5,1},{2,2},{1,1},{4,2},{0,0},{6,0},{0,2} };
        memset(m2ch_init_sq, 0, sizeof m2ch_init_sq);
        for (int t = 0; t < 8; t++) {
            int x = side0[t][0], y = side0[t][1];
            m2ch_init_sq[y * NC_W + x] = (unsigned char)(t + 1);
            m2ch_init_sq[(8 - y) * NC_W + (6 - x)] = (unsigned char)(16 | (t + 1));
        }
    }
    return !memcmp(st->sq, m2ch_init_sq, NC_N);
}

static void m2ch_config(void) {
    if (m2ch_init) return;
    m2ch_init = 1;
    const char *e = getenv("MAD2_CHESS_LOG"); if (e && *e) m2ch_log = atoi(e);
    e = getenv("MAD2_CHESS_MS"); if (e && *e) { int v = atoi(e); if (v >= 1 && v <= 10000) m2ch_ms = v; }
    e = getenv("MAD2_CHESS_MARGIN"); if (e && *e) { int v = atoi(e); if (v >= 0 && v <= 5000) m2ch_margin = v; }
    e = getenv("MAD2_CHESS_DEPTH"); if (e && *e) { int v = atoi(e); if (v >= 1 && v <= 12) m2ch_maxdepth = v; }
    e = getenv("MAD2_CHESS_SEED"); if (e && *e) { m2ch_seed = strtoull(e, 0, 0); m2ch_seed_set = 1; }
    e = getenv("MAD2_CHESS_VERIFY"); if (e && *e && *e != '0') m2ch_verify = 1;
}

static int m2ch_read_board(u32 board, NcState *st) {
    if (!t60_ok(board, 0x42d0u)) return 0;
    memset(st, 0, sizeof *st);
    int seen[2] = { 0, 0 };
    for (int side = 0; side < 2; side++) for (int type = 0; type < 8; type++) {
        u32 p = board + 0x2fcu + (u32)side * 0x80u + (u32)type * 16u;
        if (!t60_ok(p, 16u)) return 0;
        if (rd8(p + 0xcu)) continue;
        u32 sq = rd32(p + 8u);
        if (!sq || !t60_ok(sq, 0xcu)) return 0;
        int x = (int)rd32(sq + 0u), y = (int)rd32(sq + 4u);
        if (x < 0 || x >= NC_W || y < 0 || y >= NC_H) return 0;
        if ((int)(rd32(p + 4u) & 0xffu) != side || (int)(rd32(p) & 0xffu) != type) return 0;
        if (st->sq[y * NC_W + x]) return 0;
        st->sq[y * NC_W + x] = (unsigned char)((side << 4) | (type + 1));
        seen[side]++;
    }
    if (!seen[0] && !seen[1]) return 0;
    u32 top = rd32(board + 0x2340u);
    int side = 0;
    if (top && t60_ok(top, 0x24u)) side = (int)((rd32(top + 0x14u) + 1u) & 1u);
    st->side = (unsigned char)side;
    return 1;
}

/* Called from getBestMove (0x64001490) before it reads the board's move stack (source/patches/animalChessRTLib.technoblade-getbest.edit).
 * The game normally starts with side 0 (BLUE) to move, and getAllValidMoves derives the side from board->top->ply + 1.  When
 * Technoblade (depth 6) is RED and the script has flipped whose_turn? to TEAM_RED, seed a synthetic top history node at ply 0
 * (hash = the initial board hash) so the board's active side is RED as well; the first real RED move then lands at ply 1 and
 * normal alternation follows.  BLUE Technoblade and every other AI keep the untouched board. */
void mad2_chess_getbest_hook(XCtx *c, XEA_T e, u32 self) {
    (void)c;
    m2ch_config();
    if (!self || !t60_ok(self, 0x3ec8u)) return;
    if (rd32(e + 8u) != 6u) return;                    /* getBestMove arg2 = depth: 6 = Technoblade, 5 = Sun-Tzu */
    u32 board = rd32(self + 0x3ec4u);
    if (!board || !t60_ok(board, 0x42d0u)) return;
    if (rd32(board + 0x2340u)) return;                 /* board already has move history: not the opening turn */
    NcState st;
    if (!m2ch_read_board(board, &st)) return;
    if (!m2ch_is_initial(&st)) return;
    static u32 turn_o, turn_s; static unsigned turn_loads;
    if (turn_loads != mad2_cv_loads || (turn_o && rd32(turn_o + 8u) != turn_s)) {      /* a level load frees the old ValueInfo */
        turn_loads = mad2_cv_loads; turn_o = 0; u32 sp = 0, o = mad2_cv_find("whose_turn?", 1, &sp);
        if (o) { turn_o = o; turn_s = sp; }
    }
    if (!turn_o || rd32(turn_o + 0x24u) != 1u) return; /* whose_turn? == TEAM_RED */
    u32 node = board + 0x400u;                         /* history slot 0: synthetic pre-turn ply 0, no move */
    for (int i = 0; i < 40; i += 4) wr32(node + (u32)i, 0);
    wr32(node + 0x18u, rd32(board + 0x42c8u));
    wr32(node + 0x1cu, rd32(board + 0x42ccu));
    wr32(board + 0x2340u, node);
    /* Keep the committed-move counter (AI+0x3eb8) in step with the synthetic ply-0 node: cancelThinking (0x64001420)
     * undoes history nodes whose ply >= this counter, and the node has no move objects to undo. */
    if (rd32(self + 0x3eb8u) == 0u) wr32(self + 0x3eb8u, 1u);
    if (m2ch_log) fprintf(stderr, "mad2-chess: RED first turn: board active side set to RED\n");
}

/* Called from xs_64001590 (source/patches/animalChessRTLib.technoblade.edit).  Returns 1 when it has finished the
 * Technoblade move itself (caller returns without running the original service), 0 to let the original run. */
int mad2_chess_service(XCtx *c, XEA_T e, u32 self) {
    (void)c; (void)e;
    m2ch_config();
    if (!self || !t60_ok(self, 0x3ec8u)) return 0;
    if (rd32(self + 0x3eb4u) != 6u) return 0;          /* Technoblade = depth 6; Sun-Tzu = 5 */
    if (!rd8(self + 0x3eb0u)) return 0;                /* not thinking: original returns at once */
    u32 root = rd32(self + 0x3ea8u);
    u32 board = rd32(self + 0x3ec4u);
    if (!root || root != self + 8u || !t60_ok(root, 0x538u)) return 0;
    if (!board || !t60_ok(board, 0x42d0u)) return 0;
    u32 cnt = rd32(root + 0x530u);
    if (cnt > 32u) return 0;
    if (!cnt) {
        wr32(root + 0x18u, 0xffffffffu);
        *(volatile u8 *)(xrc_mem + self + 0x3eb0u) = 0;
        if (m2ch_log) fprintf(stderr, "mad2-chess: no legal moves (root count 0)\n");
        return 1;
    }
    NcState st;
    if (!m2ch_read_board(board, &st)) return 0;
    if (m2ch_is_initial(&st)) { m2ch_hist_n = 0; m2ch_hist_next = 0; }  /* a new match/rematch starts from the setup */
    if (m2ch_log >= 2) {
        char fb[NC_N + 1];
        for (int i = 0; i < NC_N; i++) {
            int v = st.sq[i];
            fb[i] = !v ? '.' : (char)((v >> 4 ? 'A' : 'a') + ((v & 15) - 1));
        }
        fb[NC_N] = 0;
        fprintf(stderr, "mad2-chess: board %s side %d\n", fb, st.side);
    }

    NcMove gen[64];
    int ngen = nc_gen_moves(&st, gen, 64, 0);
    if (ngen > 64) ngen = 64;
    NcRoot roots[64];
    int nr = 0, unmatched = 0;
    for (u32 j = 0; j < cnt; j++) {
        u32 mv = root + 0x30u + j * 40u;
        if (!t60_ok(mv, 40u)) return 0;
        u32 fs = rd32(mv + 0u), ts = rd32(mv + 4u);
        if (!fs || !ts || !t60_ok(fs, 0xcu) || !t60_ok(ts, 0xcu)) return 0;
        int fx = (int)rd32(fs + 0u), fy = (int)rd32(fs + 4u);
        int tx = (int)rd32(ts + 0u), ty = (int)rd32(ts + 4u);
        if (fx < 0 || fx >= NC_W || fy < 0 || fy >= NC_H || tx < 0 || tx >= NC_W || ty < 0 || ty >= NC_H) return 0;
        int fi = fy * NC_W + fx, ti = ty * NC_W + tx;
        int found = -1;
        for (int k = 0; k < ngen; k++) if (gen[k].from == fi && gen[k].to == ti) { found = k; break; }
        NcMove m;
        if (found >= 0) m = gen[found];
        else {
            unmatched++;
            int v = st.sq[fi], tv = st.sq[ti];
            if (!v || (v >> 4) != st.side) return 0;
            m.from = (unsigned char)fi; m.to = (unsigned char)ti;
            m.piece = (unsigned char)((v & 15) - 1);
            m.captured = tv ? (unsigned char)((tv & 15) - 1) : 0xff;
            m.win = (unsigned char)(rd8(mv + 0x20u) != 0 || (tx == 3 && ty == (st.side ? 0 : 8)));
        }
        roots[nr].m = m; roots[nr].root_idx = (int)j; roots[nr].score = 0; nr++;
    }
    if (!nr) return 0;
    if (m2ch_log || m2ch_verify) {
        /* The engine may offer only a den-winning move (count 1) while our move generator lists all legal moves. */
        if (unmatched || (int)cnt > ngen)
            fprintf(stderr, "mad2-chess: LEGALITY MISMATCH engine=%u ours=%d unmatched=%d\n", cnt, ngen, unmatched);
        else if (m2ch_verify) fprintf(stderr, "mad2-chess: legality ok engine=%u ours=%d\n", cnt, ngen);
    }

    unsigned long long seed;
    if (m2ch_seed_set) seed = m2ch_seed + (++m2ch_moves);
    else {
        seed = (unsigned long long)time(0) ^ ((unsigned long long)clock() << 17) ^
               ((unsigned long long)(uintptr_t)&st << 7) ^ ((unsigned long long)(uintptr_t)self << 33) ^
               (++m2ch_moves * 0x9e3779b97f4a7c15ull);
        if (!seed) seed = 0x123456789abcdefull;
    }
    NcSearch ctx;
    memset(&ctx, 0, sizeof ctx);
    ctx.rng = seed ? seed : 0x123456789abcdefull;
    ctx.start_sec = (double)clock() / (double)CLOCKS_PER_SEC;
    ctx.limit_sec = m2ch_ms / 1000.0;
    ctx.margin = m2ch_margin >= 0 ? m2ch_margin : 0;
    nc_search_roots(&st, roots, nr, &ctx, m2ch_maxdepth);
    /* Penalise root moves that repeat a position already seen after an earlier Technoblade move, or repeat a move
     * already played from this same position.  Immediate den wins and moves leaving the opponent without a reply are
     * never penalised. */
    int rep_bad[64] = { 0 };
    for (int i = 0; i < nr && i < 64; i++) {
        NcMove *m = &roots[i].m;
        if (m->win) continue;
        NcState aft = st;
        nc_apply(&aft, m);
        NcMove om[64];
        if (!nc_gen_moves(&aft, om, 64, 0)) continue;
        unsigned short mc = (unsigned short)((m->from << 8) | m->to);
        unsigned long long ah = aft.hash;
        for (int h = 0; h < m2ch_hist_n; h++) {
            int idx = (m2ch_hist_next - m2ch_hist_n + h) & (M2CH_HIST_MAX - 1);
            if (m2ch_hist[idx].after == ah || (m2ch_hist[idx].pos == st.hash && m2ch_hist[idx].mv == mc)) {
                rep_bad[i] = 1;
                break;
            }
        }
    }
    int nrep = 0;
    for (int i = 0; i < nr && i < 64; i++) {
        if (rep_bad[i]) { roots[i].score -= 5000000; nrep++; }
    }
    int pick = 0;
    if (m2ch_margin >= 0) pick = nc_pick_root(roots, nr, &ctx, m2ch_margin);
    else {
        int best = -NC_INF;
        for (int i = 0; i < nr; i++) if (roots[i].score > best) { best = roots[i].score; pick = i; }
    }
    for (int i = 0; i < nr && i < 64; i++) if (rep_bad[i]) roots[i].score += 5000000;
    NcMove chosen = roots[pick].m;
    if (nrep && m2ch_log) fprintf(stderr, "mad2-chess: repetition avoided %d/%d roots\n", nrep, nr);
    {
        NcState aft = st;
        nc_apply(&aft, &chosen);
        int idx = m2ch_hist_next & (M2CH_HIST_MAX - 1);
        m2ch_hist[idx].pos = st.hash;
        m2ch_hist[idx].after = aft.hash;
        m2ch_hist[idx].mv = (unsigned short)((chosen.from << 8) | chosen.to);
        m2ch_hist_next++;
        if (m2ch_hist_n < M2CH_HIST_MAX) m2ch_hist_n++;
    }
    wr32(root + 0x18u, (u32)roots[pick].root_idx);
    *(volatile u8 *)(xrc_mem + self + 0x3eb0u) = 0;
    if (m2ch_log >= 2) {
        if (chosen.win) fprintf(stderr, "mad2-chess: gameover technoblade den\n");
        else {
            NcState after = st;
            nc_apply(&after, &chosen);
            NcMove om[64];
            if (!nc_gen_moves(&after, om, 64, 0)) fprintf(stderr, "mad2-chess: gameover technoblade nomoves\n");
        }
    }
    if (m2ch_log) {
        double ms = ((double)clock() / (double)CLOCKS_PER_SEC - ctx.start_sec) * 1000.0;
        fprintf(stderr, "mad2-chess: choose root %d (%d,%d)->(%d,%d) type %d cap %d score %d depth %d nodes %llu %.1fms roots %d%s\n",
                roots[pick].root_idx, chosen.from % NC_W, chosen.from / NC_W, chosen.to % NC_W, chosen.to / NC_W,
                chosen.piece, chosen.captured == 0xff ? -1 : chosen.captured, roots[pick].score, ctx.depth_completed,
                ctx.nodes, ms, nr, unmatched ? " (unmatched engine moves)" : "");
        if (m2ch_log > 1) for (int i = 0; i < nr; i++) {
            NcMove *m = &roots[i].m;
            fprintf(stderr, "mad2-chess:   root %d (%d,%d)->(%d,%d) score %d\n", roots[i].root_idx,
                    m->from % NC_W, m->from / NC_W, m->to % NC_W, m->to / NC_W, roots[i].score);
        }
    }
    return 1;
}
#endif
#endif
