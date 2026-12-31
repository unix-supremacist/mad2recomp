/* Another body for a player's double (native_twoplayers.h). The bodies are in global.bld (tools/fold/figures_global.py).
 * The double plays and is not seen; a figure without a script (Cutscene_lion ...) stands where it stands and takes its pose. The two skeletons have other bones with other axes, so no rotation is
 * copied: for each bone that both have, how far it has turned away from its rest in the double (as the body sees it) turns the figure's bone away from its own rest. Rests come from the skeletons' inverse
 * joint matrices. Arms and legs that rest in another direction are first turned into the double's. Bones only the figure has keep their rest (face, some fingers).
 * Bones are relative to their parent when mad2_tp_posehook sees them (source/patches/ModelInfoLib.pose.edit); row vectors, 4x4. */
#ifndef NATIVE_FIGURES_H
#define NATIVE_FIGURES_H
#define FG_BONES 128
struct fg_rig { u32 sk; int n, parent[FG_BONES], num[FG_BONES]; char raw[FG_BONES][24], base[FG_BONES][20], side[FG_BONES]; float bind[FG_BONES][9], at[FG_BONES][3], off[FG_BONES][3]; };
static struct fg_rig fg_rig[24]; static int fg_rigs;
static struct fg_map { u32 s, t; int got, from[FG_BONES]; float fix[FG_BONES][9]; } fg_map[24]; static int fg_maps;
u32 mad2_tp_pose;
static struct fg_one { u32 comb, figcomb; int have, ok, bad; float w[FG_BONES][9], root[3]; const struct fg_rig *src; } fg_one[3];
static void fg_mul(const float *a, const float *b, float *o) { float r[9]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[3 * i + j] = a[3 * i] * b[j] + a[3 * i + 1] * b[3 + j] + a[3 * i + 2] * b[6 + j]; memcpy(o, r, 36); }
static void fg_mult(const float *a, const float *b, float *o) { float r[9]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[3 * i + j] = a[3 * i] * b[3 * j] + a[3 * i + 1] * b[3 * j + 1] + a[3 * i + 2] * b[3 * j + 2]; memcpy(o, r, 36); }      /* a * b turned over */
static void fg_tmul(const float *a, const float *b, float *o) { float r[9]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[3 * i + j] = a[i] * b[j] + a[3 + i] * b[3 + j] + a[6 + i] * b[6 + j]; memcpy(o, r, 36); }      /* a turned over * b */
static void fg_unit(float *m) { for (int i = 0; i < 3; i++) { float l = sqrtf(m[3 * i] * m[3 * i] + m[3 * i + 1] * m[3 * i + 1] + m[3 * i + 2] * m[3 * i + 2]); if (l > 1e-8f) for (int j = 0; j < 3; j++) m[3 * i + j] /= l; } }
static void fg_name(const char *raw, char *base, char *side, int *num) {      /* "g_index_1_L" and "J_Index_L1" are both index, L, 1 */
    char w[4][20]; int n = 0; *base = 0; *side = 0; *num = -1; if ((raw[0] == 'g' || raw[0] == 'J') && raw[1] == '_') raw += 2; if (!strncmp(raw, "Gloria_", 7)) raw += 7;
    for (const char *p = raw; *p && n < 4;) { int l = 0; while (*p && *p != '_' && l < 19) w[n][l++] = *p++; w[n++][l] = 0; while (*p && *p != '_') p++; if (*p) p++; }
    for (int i = 0; i < n; i++) { char *q = w[i]; if (i && (*q == 'L' || *q == 'R') && (!q[1] || isdigit((unsigned char)q[1]))) { *side = *q; if (q[1]) *num = atoi(q + 1); continue; } if (isdigit((unsigned char)*q)) { *num = atoi(q); continue; }
        size_t l = strlen(q); while (l && isdigit((unsigned char)q[l - 1])) l--; if (q[l]) *num = atoi(q + l); q[l] = 0; size_t b = strlen(base); for (size_t j = 0; q[j] && b < 19; j++) base[b++] = (char)tolower((unsigned char)q[j]); base[b] = 0; }
}
static struct fg_rig *fg_get(u32 sk) {
    for (int i = 0; i < fg_rigs; i++) if (fg_rig[i].sk == sk) return fg_rig + i;
    u32 bl = ch_rd(sk + 0xc), inv = ch_rd(sk + 0x14), size = ch_rd(sk + 0x10) & 0xfffffff; int n = ch_count(bl); if (n < 3 || n > FG_BONES || !inv || !t60_ok(inv, size) || fg_rigs >= 24) return 0;
    struct fg_rig *r = &fg_rig[fg_rigs]; memset(r, 0, sizeof *r); r->sk = sk; r->n = n;
    for (int i = 0; i < n; i++) { u32 b = ch_get(bl, i); if (!b || !t60_ok(b, 0x20)) return 0; snprintf(r->raw[i], sizeof r->raw[i], "%s", ch_name(b)); fg_name(r->raw[i], r->base[i], &r->side[i], &r->num[i]); r->parent[i] = (int)rd32(b + 0xc); memcpy(r->off[i], xrc_mem + b + 0x14, 12);
        int k = (int)rd32(b + 0x10); float *B = r->bind[i]; if (k < 0 || (u32)k * 64 + 64 > size) { B[0] = B[4] = B[8] = 1; continue; } if (r->parent[i] >= i) return 0;
        const float *m = (const float *)(xrc_mem + inv + 64 * k); float q[9] = { m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10] }, l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); if (l < 1e-6f) return 0;
        for (int a = 0; a < 3; a++) for (int c = 0; c < 3; c++) B[3 * a + c] = q[3 * c + a] / l;      /* the inverse of a turn */
        for (int a = 0; a < 3; a++) r->at[i][a] = -(m[12] * B[a] + m[13] * B[3 + a] + m[14] * B[6 + a]) / l; }
    if (mad2_tp.lg) fprintf(stderr, "mad2-two: skeleton %08x, %d bones, %s rests at %.3f %.3f %.3f (its own offset %.3f %.3f %.3f)\n", sk, n, r->raw[1], r->at[1][0], r->at[1][1], r->at[1][2], r->off[1][0], r->off[1][1], r->off[1][2]);
    fg_rigs++; return r;
}
static int fg_find(const struct fg_rig *r, const char *base, char side, int num) { for (int i = 1; i < r->n; i++) if (r->side[i] == side && (r->num[i] == num || (num <= 0 && r->num[i] <= 0)) && !strcmp(r->base[i], base)) return i; return 0; }
static int fg_tail(const struct fg_rig *r, int nth) { for (int i = 1; i < r->n; i++) if (!strncmp(r->base[i], "tail", 4) && nth-- == 0) return i; return 0; }
static void fg_turn(const float *a, const float *b, float *o) {      /* the turn that brings direction a to b */
    float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0], c = a[0] * b[0] + a[1] * b[1] + a[2] * b[2], k = c > -.999f ? 1 / (1 + c) : 0;
    float m[9] = { c + x * x * k, x * y * k + z, x * z * k - y, x * y * k - z, c + y * y * k, y * z * k + x, x * z * k + y, y * z * k - x, c + z * z * k }; memcpy(o, m, 36); }
static struct fg_map *fg_pair(const struct fg_rig *s, const struct fg_rig *t) {
    for (int i = 0; i < fg_maps; i++) if (fg_map[i].s == s->sk && fg_map[i].t == t->sk) return fg_map + i; if (fg_maps >= 24) return 0;
    struct fg_map *m = &fg_map[fg_maps++]; memset(m, 0, sizeof *m); m->s = s->sk; m->t = t->sk; int tails = 0, got = 0; char left[600] = "";
    for (int i = 1; i < t->n; i++) { float *F = m->fix[i]; F[0] = F[4] = F[8] = 1; int f = 0; for (int j = 1; j < s->n && !f; j++) if (!strcmp(s->raw[j], t->raw[i])) f = j; const char *b = t->base[i]; char d = t->side[i]; int k = t->num[i];
        if (!strncmp(b, "tail", 4)) { if (!f) f = fg_tail(s, tails); tails++; } if (!f && !strcmp(b, "toe")) f = fg_find(s, "ball", d, k); if (!f && !strcmp(b, "toeend") && fg_find(s, "ball", d, k)) f = fg_find(s, "toe", d, k);
        if (!f) f = fg_find(s, b, d, k); if (!f && !strcmp(b, "middle")) f = fg_find(s, "ring", d, k); m->from[i] = f; if (f) got++; else { size_t l = strlen(left); snprintf(left + l, sizeof left - l, " %s", t->raw[i]); } }
    static const char *const limb[][2] = { { "shoulder", "elbow" }, { "elbow", "wrist" }, { "hip", "knee" }, { "knee", "ankle" } }; static const char *const follow[][2] = { { "wrist", "elbow" }, { "ankle", 0 } };
    for (int q = 0; q < 2; q++) for (int l = 0; l < 4; l++) { char d = q ? 'R' : 'L'; int a = fg_find(t, limb[l][0], d, -1), b = fg_find(t, limb[l][1], d, -1), x = a ? m->from[a] : 0, y = b ? m->from[b] : 0; if (!x || !y) continue; float u[3], v[3], lu = 0, lv = 0;
        for (int c = 0; c < 3; c++) { u[c] = t->at[b][c] - t->at[a][c]; v[c] = s->at[y][c] - s->at[x][c]; lu += u[c] * u[c]; lv += v[c] * v[c]; } lu = sqrtf(lu); lv = sqrtf(lv); if (lu < 1e-5f || lv < 1e-5f) continue; for (int c = 0; c < 3; c++) { u[c] /= lu; v[c] /= lv; }
        fg_turn(u, v, m->fix[a]); if (mad2_tp.lg) fprintf(stderr, "mad2-two: %s rests %.0f degrees from %s\n", t->raw[a], acosf(fminf(1, u[0] * v[0] + u[1] * v[1] + u[2] * v[2])) * 57.2958f, s->raw[x]);
        if (l == 1) { int w = fg_find(t, follow[0][0], d, -1); if (w) for (int i = w; i < t->n; i++) { int g = i; while (g > w) g = t->parent[g]; if (g == w) memcpy(m->fix[i], m->fix[a], 36); } } }
    m->got = got; fprintf(stderr, "mad2-two: %d of %d bones of the figure follow; at rest:%s\n", got, t->n - 1, left); return m;
}
static u32 fg_comb(u32 a) { u32 h = a ? ch_rd(a + CH_BODY) : 0; return h ? ch_rd(h + 0x6c) : 0; }
void mad2_tp_posehook(u32 comb) {
    for (int k = 0; k < 3; k++) { struct fg_one *o = &fg_one[k]; if (!o->comb || !o->figcomb || (comb != o->comb && comb != o->figcomb)) continue;
        u32 sk = rd32(comb + 0xc), arr = rd32(comb + 0x14); const struct fg_rig *r = sk && arr ? fg_get(sk) : 0; if (!r) { o->bad = 1; return; } float *M = (float *)(xrc_mem + arr);
        if (comb == o->comb) {
            static const float one[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; memcpy(o->w[0], one, 36); for (int i = 1; i < r->n; i++) { const float *m = M + 16 * i; float l[9] = { m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10] }; fg_unit(l); fg_mul(l, o->w[r->parent[i]], o->w[i]); }
            memcpy(o->root, M + 28, 12); o->src = r; o->have = 1; if (o->ok) for (int i = 1; i < r->n; i++) for (int j = 0; j < 11; j++) M[16 * i + j] = 0;      /* itself not seen */
            return; }
        if (!o->have || !o->src) return; struct fg_map *m = fg_pair(o->src, r); if (!m || m->got < 20) { o->bad = 1; return; } o->ok = 1; static float W[FG_BONES][9]; memcpy(W[0], o->w[0], 36);
        for (int i = 1; i < r->n; i++) { int f = m->from[i], p = r->parent[i]; float L[9], *D = M + 16 * i;
            if (f) { float d[9]; fg_tmul(o->src->bind[f], o->w[f], d); fg_mul(r->bind[i], m->fix[i], W[i]); fg_mul(W[i], d, W[i]); fg_mult(W[i], W[p], L); }
            else if (p) { fg_mult(r->bind[i], r->bind[p], L); fg_mul(L, W[p], W[i]); } else { memcpy(L, r->bind[i], 36); memcpy(W[i], L, 36); }
            for (int a = 0; a < 3; a++) memcpy(D + 4 * a, L + 3 * a, 12); memcpy(D + 12, r->off[i], 12); }
        float up = o->src->at[1][1] > .01f ? r->at[1][1] / o->src->at[1][1] : 1; for (int a = 0; a < 3; a++) M[28 + a] = r->off[1][a] + (o->root[a] - o->src->off[1][a]) * up; return; }
}
/* the figures for a character: actors without a script whose model is another lion, hippo, giraffe or penguin, a different one for each player as far as there are any.
 * Exact priority order per character (model filenames in global.bld):
 *   Alex: Lion_Waterhole_Cutscene, Zuba_RitesOfPassage, Makunga_RitesOfPassage, Lion1_RitesOfPassage, Lion2_RitesOfPassage
 *   Gloria: Hippo1_WG_Cutscene, Hippo2_WG_Cutscene, Moto_WG_Cutscene, Moto_Waterhole_Cutscene
 *   Melman: Giraffe_Waterhole_Cutscene (the only other giraffe; repeated with a tint once the list is exhausted)
 *   Private: Skipper_PenguinSafari_Cutscene, Kowalski_PenguinSafari_Cutscene, Rico_PenguinSafari_Cutscene
 * Marty is the documented exception: no entry, so his doubles keep player 1's zebra body and are never cloned or tinted from another zebra variant.
 * An incompatible rig rejects that body and the next candidate is tried; with none left the double keeps the first player's looks. */
static const char *const fg_models[][8] = { { "Player_Alex", "Lion_Waterhole_Cutscene.mdl", "Zuba_RitesOfPassage.mdl", "Makunga_RitesOfPassage.mdl", "Lion1_RitesOfPassage.mdl", "Lion2_RitesOfPassage.mdl", 0 },
    { "Player_Gloria", "Hippo1_WG_Cutscene.mdl", "Hippo2_WG_Cutscene.mdl", "Moto_WG_Cutscene.mdl", "Moto_Waterhole_Cutscene.mdl", 0 },
    { "Player_Melman", "Giraffe_Waterhole_Cutscene.mdl", 0 },
    { "Player_Private", "Skipper_PenguinSafari_Cutscene.mdl", "Kowalski_PenguinSafari_Cutscene.mdl", "Rico_PenguinSafari_Cutscene.mdl", 0 } };
static const char *fg_want; static u32 fg_got;
static struct { char nm[64]; u32 a; } fg_seen[24]; static int fg_nseen;
static u32 fg_cached(const char *nm) { for (int i = 0; i < fg_nseen; i++) if (!strcasecmp(fg_seen[i].nm, nm)) return fg_seen[i].a; return 0; }
static void fg_remember(const char *nm, u32 a) { for (int i = 0; i < fg_nseen; i++) if (!strcasecmp(fg_seen[i].nm, nm)) { fg_seen[i].a = a; return; } if (fg_nseen < 24) { snprintf(fg_seen[fg_nseen].nm, sizeof fg_seen[fg_nseen].nm, "%s", nm); fg_seen[fg_nseen++].a = a; } }
static int fg_valid(const char *nm, u32 a) { return a && ch_isactor(a) && !rd32(a + CH_SCRIPT) && rd32(a + CH_MODEL) && !strcasecmp(ch_base(ch_name(rd32(a + CH_MODEL))), nm); }
static void fg_look(u32 a) { if (fg_got || !ch_isactor(a) || rd32(a + CH_SCRIPT) || !rd32(a + CH_MODEL)) return;
    for (int j = 0; j < TP_MAX; j++) if (a == mad2_tp.one[j].fig || a == mad2_tp.one[j].ges) return;      /* never take a clone we made as the template */
    if (!strcasecmp(ch_base(ch_name(rd32(a + CH_MODEL))), fg_want)) fg_got = a; }
/* The engine drops the global file's actor instances from the level's placement lists on every level load (their objects stay in global.bld, state 4).
 * Remember the pointers once, from the start on, so every later level can still clone them; a level's own copies are only templates until then. */
static void fg_find_one(const char *nm) { if (fg_valid(nm, fg_cached(nm))) return; fg_got = 0; fg_want = nm; ch_walk(fg_look); if (fg_got) fg_remember(nm, fg_got); }
static void mad2_fg_cache_service(void) {
    static unsigned calls; if (!mad2_ch.ready || !mad2_place_mgr) return;
    int missing = 0; for (int r = 0; r < 4 && !missing; r++) for (int j = 1; j < 8 && fg_models[r][j]; j++) if (!fg_valid(fg_models[r][j], fg_cached(fg_models[r][j]))) { missing = 1; break; }
    if (!missing || ++calls % 15 != 1) return;
    for (int r = 0; r < 4; r++) for (int j = 1; j < 8 && fg_models[r][j]; j++) fg_find_one(fg_models[r][j]);
}
static u32 fg_template(u32 p1, int k, int *again, u8 rej, u32 *slot, const u32 *used) {      /* again: how many other players already use this same body */
    const char *s = ch_base(ch_name(rd32(p1 + CH_SCRIPT))); int row = -1;
    for (int i = 0; i < 4; i++) if (!strncasecmp(s, fg_models[i][0], strlen(fg_models[i][0]))) { row = i; break; }
    if (row < 0) return 0;
    u32 have[7]; int pri[7], n = 0;
    for (int j = 1; j < 8 && fg_models[row][j]; j++) { const char *nm = fg_models[row][j]; u32 c = fg_cached(nm);
        if (!fg_valid(nm, c)) { fg_find_one(nm); c = fg_cached(nm); }
        if (c) { have[n] = c; pri[n] = j; n++; } }
    if (!n) return 0;
    int start = k % n;
    for (int pass = 0; pass < 2; pass++) for (int step = 0; step < n; step++) {
        int i = (start + step) % n; if (rej & (1u << (pri[i] - 1))) continue;
        const char *m = ch_base(ch_name(rd32(have[i] + CH_MODEL))); int cnt = 0;
        for (int j = 0; j < TP_MAX; j++) if (j != k && used && used[j] && !strcasecmp(ch_base(ch_name(rd32(used[j] + CH_MODEL))), m)) cnt++;
        if (!pass && cnt) continue;      /* first pass: a model nobody else uses; then repeat with a tint */
        *again = cnt; *slot = (u32)(pri[i] - 1); return have[i];
    }
    return 0; }
static void fg_forget(void) { fg_rigs = fg_maps = 0; memset(fg_one, 0, sizeof fg_one); mad2_tp_pose = 0; }
#endif
