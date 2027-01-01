/* Cheat "Alex's Claws" (Cheat_AlexClaws == 2): B swipes, as in the first game, with Alex's ordinary movement and with the first game's.
 * The first game's numbers (Alex_RunAsPlayer.ai: Claw attacks; feet, seconds): up to three swipes one after the other, each throws him forward, 50, 70 and 80 a second, brake 220, the third a little upwards; in the
 * air one dive towards somebody near, else ahead and down. A hit is what the roar does: the victim's value attacked_roared (or the first it has and its script reads, of the others below) = 1; -1 means it cannot be hurt that way.
 * Names are matched without regard to case (some scripts call it Attacked_roared), and a value that a script only declares and never reads is skipped (Water_Patrolling_Crocs declares Attacked_roared; Acitvator Bowling declares
 * it too, and both answer attacked_buttbounced_knockdown). A hit is worked out once per swipe and once per dive, in the swipe's own direction. Swipes and dives stop at walls (rays ahead at the legs and chest), the third swipe does
 * not lift under a ceiling, and a dive ends when it lands, so pushing into terrain cannot build up a launch. The pose checks its rig and array before touching any bone and falls back to the game's own animation on another rig.
 * This game has no animation for it: chest and arms are turned here, over whatever he is doing, just before the bones are chained together (native_mad1pose.h). The sound is made here as well.
 * MAD2_CLAWS=1 forces it on, MAD2_CLAWLOG=1|2 says what is hit, MAD2_CLAWHOLD=k:t test: holds swipe k (4 = dive) at t seconds. */
#ifndef NATIVE_CLAWS_H
#define NATIVE_CLAWS_H
#define CW_REACH 2.3f      /* meters */
static struct { int k, next, dived, snd, blocked; double t0, last; float s0, d[3], acc; u32 a, m, comb; float w; u32 hit[32]; int nh; int side; } cw;
static const float cw_len[5] = { 0, .4f, .4f, .5f, .7f }, cw_push[5] = { 0, 50, 70, 80, 60 };
static int cw_lg(void) { static int l = -1; if (l < 0) { const char *e = getenv("MAD2_CLAWLOG"); l = e ? atoi(e) : 0; } return l; }

/* ---- who is hit */
static const char *const cw_values[] = { "attacked_roared", "attacked_spin", "attacked_kicked", "attacked_buttbounced_knockdown" };
static u32 cw_l[256]; static int cw_ln;
static int cw_same_name(u32 a, u32 b) {
    if (a == b) return a != 0;
    if (!a || !b || !t60_ok(a, 1) || !t60_ok(b, 1)) return 0;
    const char *x = (const char *)(xrc_mem + a), *y = (const char *)(xrc_mem + b);
    for (int i = 0; i < 200; i++) { if (!t60_ok(a + i, 1) || !t60_ok(b + i, 1)) return 0; char c = x[i], d = y[i]; if (c >= 'A' && c <= 'Z') c += 32; if (d >= 'A' && d <= 'Z') d += 32; if (c != d) return 0; if (!c) return 1; }
    return 0;
}
static int cw_isvar(u32 x, u32 v, u32 namep) {      /* a script variable definition for v (at +0x2c it has v's name string) */
    if (x == v) return 1; if (x < 0x80000000u || x >= g_heap_top - 0x400u || !t60_ok(x, 0x30)) return 0;
    return cw_same_name(rd32(x + 0x2c), namep);
}
static int cw_has(u32 p, u32 v, u32 namep, int depth) {
    if (!p) return 0; if (cw_isvar(p, v, namep)) return 1;
    if (depth > 3 || p < 0x80000000u || p >= g_heap_top - 0x400u || !t60_ok(p, 0x18)) return 0;
    u32 n = rd32(p + 8), d = rd32(p + 0x14);
    if (n > 0 && n <= 4096 && d >= 0x80000000u && d < g_heap_top && t60_ok(d, 4u * n)) {
        for (u32 i = 0; i < n; i++) { u32 x = rd32(d + 4u * i); if (cw_isvar(x, v, namep) || cw_has(x, v, namep, depth + 1)) return 1; }
        return 0;
    }
    u32 f[3] = { rd32(p + 8), rd32(p + 0x10), rd32(p + 0x18) };
    for (int i = 0; i < 3; i++) if (f[i] >= 0x80000000u && f[i] < g_heap_top && cw_has(f[i], v, namep, depth + 1)) return 1;
    return 0;
}
static int cw_var_read(u32 script, u32 v) {      /* referenced by an op other than the ChangeMembership that creates it */
    if (!script || !t60_ok(script, 0x24) || !t60_ok(v, 0x28)) return 0;
    u32 namep = rd32(v + 8), ol = rd32(script + 0x20); if (!ol || !t60_ok(ol, 0x18)) return 0;
    u32 n = rd32(ol + 8), d = rd32(ol + 0x14);
    if (!n || n > 20000 || d < 0x80000000u || !t60_ok(d, 4u * n)) return 0;
    for (u32 i = 0; i < n; i++) {
        u32 o = rd32(d + 4u * i); if (!o || o < 0x80000000u || !t60_ok(o, 0x38)) continue;
        u32 p24 = rd32(o + 0x24), p28 = rd32(o + 0x28), p2c = rd32(o + 0x2c), p30 = rd32(o + 0x30), p34 = rd32(o + 0x34);
        int more = (p28 >= 0x80000000u && p28 < g_heap_top) || (p30 >= 0x80000000u && p30 < g_heap_top) || (p34 >= 0x80000000u && p34 < g_heap_top);
        if (!more && p24 && p2c && cw_has(p2c, v, namep, 0)) continue;      /* ChangeMembership [{CreateVariableArray}] [$v] */
        static const u32 off[5] = { 0x24, 0x28, 0x2c, 0x30, 0x34 };
        for (int k = 0; k < 5; k++) { u32 p = rd32(o + off[k]); if (p && cw_has(p, v, namep, 0)) return 1; }
    }
    return 0;
}
static struct { u32 script, var; unsigned gen; int yes; } cw_vc[128]; static int cw_vr;
static int cw_var_read_cached(u32 script, u32 v) {
    unsigned gen = mad2_cv_loads;
    for (int i = 0; i < 128; i++) if (cw_vc[i].script && cw_vc[i].gen == gen && cw_vc[i].script == script && cw_vc[i].var == v) return cw_vc[i].yes;
    int yes = cw_var_read(script, v);
    cw_vc[cw_vr].script = script; cw_vc[cw_vr].var = v; cw_vc[cw_vr].gen = gen; cw_vc[cw_vr].yes = yes; cw_vr = (cw_vr + 1) % 128; return yes;
}
static u32 cw_value(u32 a) {
    u32 l = ch_rd(a + CH_VARS), script = ch_rd(a + CH_SCRIPT); int n = ch_count(l);
    for (int k = 0; k < 4; k++) for (int i = 0; i < n; i++) {
        u32 v = ch_get(l, i); if (!v || !t60_ok(v, 0x28) || strcasecmp(ch_name(v), cw_values[k])) continue;
        if (cw_var_read_cached(script, v)) return v;
    }
    return 0;
}
static void cw_near(u32 a) {
    if (cw_ln >= 256 || a == cw.a || !ch_isactor(a) || ch_state(a) > 1) return; const float *p = (float *)(xrc_mem + cw.a + CH_WORLD + 0x30), *q = (float *)(xrc_mem + a + CH_WORLD + 0x30);
    float x = q[0] - p[0], y = q[1] - p[1], z = q[2] - p[2]; if (x * x + z * z > 49 || y > 4 || y < -4) return; for (int i = 0; i < cw_ln; i++) if (cw_l[i] == a) return; cw_l[cw_ln++] = a;
}
static int cw_wall(const float *p, const float *d, float reach) {      /* a wall in the way of a push: rays at the legs and chest (metres) */
    float a[3], b[3], n[3];
    for (int h = 0; h < 2; h++) {
        a[0] = p[0]; a[1] = p[1] + (h ? 1.0f : 0.35f); a[2] = p[2];
        b[0] = a[0] + d[0] * reach; b[1] = a[1]; b[2] = a[2] + d[2] * reach;
        if (m1_ray(a, b, n) < 1) return 1;
    }
    return 0;
}
static int cw_ceiling(const float *p) {      /* no upward swipe or dive into a ceiling above the head */
    float a[3] = { p[0], p[1] + .8f, p[2] }, b[3] = { p[0], p[1] + 3.2f, p[2] };
    return m1_ray(a, b, NULL) < 1;
}
static void cw_strike(const float *f) {
    const float *p = (float *)(xrc_mem + cw.a + CH_WORLD + 0x30); cw_ln = 0; ch_walk(cw_near);
    if (cw_lg() > 1) fprintf(stderr, "mad2-claws: strike at %.2f %.2f %.2f, %d near\n", p[0], p[1], p[2], cw_ln);
    for (int i = 0; i < cw_ln; i++) {
        u32 a = cw_l[i]; const float *q = (float *)(xrc_mem + a + CH_WORLD + 0x30); float x = q[0] - p[0], z = q[2] - p[2], d = sqrtf(x * x + z * z), y = q[1] - p[1];
        if (cw_lg() > 1) fprintf(stderr, "mad2-claws: near %s state %d d %.2f y %.2f dot %.2f\n", ch_name(a), ch_state(a), d, y, d > 0 ? (x * f[0] + z * f[2]) / d : 1.f);
        if (d > CW_REACH || y > 2.5f || y < -2.f || (d > .7f && (x * f[0] + z * f[2]) / d < .35f)) continue;
        if (cw.nh >= 32 || ch_in(cw.hit, cw.nh, a)) continue; u32 v = cw_value(a); if (!v) continue; float now; memcpy(&now, xrc_mem + v + 0x24, 4); cw.hit[cw.nh++] = a;
        int no = now == -1 || rd32(v + 0x24) == 0xffffffffu; if (cw_lg()) fprintf(stderr, "mad2-claws: %s %.1f m, %s = %08x (type %08x)%s\n", ch_name(a), d, ch_name(v), rd32(v + 0x24), ch_rd(v + 0x20), no ? ", cannot be hurt" : ""); if (no) continue;
        float one = 1; memcpy(xrc_mem + v + 0x24, &one, 4);
    }
}
static int cw_aim(const float *p, const float *f, float *d) {      /* the dive: somebody within 6 meters and 35 degrees */
    float best = 6; int r = 0; cw_ln = 0; ch_walk(cw_near);
    for (int i = 0; i < cw_ln; i++) { const float *q = (float *)(xrc_mem + cw_l[i] + CH_WORLD + 0x30); float x = q[0] - p[0], y = q[1] + .5f - p[1], z = q[2] - p[2], h = sqrtf(x * x + z * z), l = sqrtf(h * h + y * y); if (l >= best || l < .1f || (h > .3f && (x * f[0] + z * f[2]) / h < .82f)) continue; u32 v = cw_value(cw_l[i]); if (!v || rd32(v + 0x24) == 0xffffffffu) continue; best = l; d[0] = x / l; d[1] = y / l; d[2] = z / l; r = 1; }
    return r;
}
static void cw_sound(int k) {      /* a swish: noise through a band that falls */
    if (!cw.snd) { cw.snd = -1; if (ms_n < MS_MAX) { u32 n = 11025; s16 *d = malloc(n * 2); if (d) { unsigned s = 7; float lo = 0, bd = 0; for (u32 i = 0; i < n; i++) { s = s * 1103515245u + 12345u; float x = ((s >> 16 & 0x7fff) / 16384.f - 1), t = (float)i / n, e = t < .18f ? t / .18f : (1 - t) / .82f, c = .30f - .20f * t; lo += c * bd; bd += c * (x - lo - .45f * bd); float o = bd * e * e * 15000; d[i] = (s16)(o > 32000 ? 32000 : o < -32000 ? -32000 : o); }
        snprintf(ms_s[ms_n].path, sizeof ms_s[0].path, "(claws)"); ms_s[ms_n].d = d; ms_s[ms_n].len = n; ms_s[ms_n].rate = 44100; cw.snd = ++ms_n; } } }
    if (cw.snd > 0) mad2_ms_play(cw.snd, k == 3 ? .8f : .6f, 0);
}
/* ---- the pose: row vectors, model space: y up, z ahead; the chest is bone 20, the arms 22 23 24 (towards +x) and 38 39 40 (towards -x) */
static float cw_mix(float a, float b, float u) { u = u < 0 ? 0 : u > 1 ? 1 : u; return a + (b - a) * u * u * (3 - 2 * u); }
static void cw_get(const float *M, int b, float *o) { const float *m = M + 16 * b; for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) o[3 * i + j] = m[4 * i + j]; }
static void cw_turn(float *M, int b, const float *want, const float *parent, float w) {      /* the bone stands as "want" in the model: back into its parent's space, mixed with what it has */
    float l[9], a[16] = { 0 }, q[4], g[4], *m = M + 16 * b; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) l[3 * i + j] = want[3 * i] * parent[3 * j] + want[3 * i + 1] * parent[3 * j + 1] + want[3 * i + 2] * parent[3 * j + 2];
    for (int c = 0; c < 9; c++) a[c / 3 * 4 + c % 3] = l[c]; m1_m2q(a, q); m1_m2q(m, g); m1_nlerp(g, q, w); m1_q2m(g, m);
}
static void cw_arm(float *M, const float *chest, int c, int s, float az, float el, float az2, float el2, float w) {      /* degrees: az outwards from ahead, el up; the second pair: from the elbow on */
    float P[12], U[12], F[12], H[12], L[12], T[9], R[9]; cw_get(M, c, L); mp_mul(P, L, chest);
    for (int k = 0; k < 2; k++) {
        cw_get(M, c + 1, L); mp_mul(U, L, P); cw_get(M, c + 2, L); mp_mul(F, L, U); cw_get(M, c + 3, L); mp_mul(H, L, F);
        const float *from = k ? F : U, *to = k ? H : F; float A = (k ? az2 : az) * .0174533f, E = (k ? el2 : el) * .0174533f, now[3] = { to[9] - from[9], to[10] - from[10], to[11] - from[11] }, d[3] = { s * sinf(A) * cosf(E), sinf(E), cosf(A) * cosf(E) }; if (mv_len(now[0], now[1], now[2]) < 1e-4f) return;
        mp_turnab(now, d, T); mp_m3(R, from, T, 0); cw_turn(M, c + 1 + k, R, k ? U : P, w);
    }
}
static int cw_pose(u32 comb) {
    if (!comb || comb != cw.comb || cw.w <= 0 || !cw.k) return 0;
    if (!t60_ok(comb, 0x18)) return 0; u32 sk = rd32(comb + 0xc), arr = rd32(comb + 0x14), bl = sk && t60_ok(sk, 0x10) ? rd32(sk + 0xc) : 0;
    if (!arr || !bl || !t60_ok(bl, 0x10) || !t60_ok(arr, 16u * 75u * 4u) || rd32(bl + 8) != 75) return 0;
    float *M = (float *)(xrc_mem + arr), W[4][12], L[12], C[12], R[9], t = (float)(mad2_game_clock - cw.t0); static const int up[4] = { 1, 18, 19, 20 }; static int hk = -1; static float ht; if (hk < 0) { const char *e = getenv("MAD2_CLAWHOLD"); hk = e && sscanf(e, "%d:%f", &hk, &ht) == 2 ? hk : 0; } if (hk > 0) t = ht;
    { static int said; if (!said && cw_lg() > 1) { said = 1; fprintf(stderr, "mad2-claws: pose on 75-bone rig, swipe %d at %.2f\n", cw.k, t); } }
    cw_get(M, 0, C); for (int i = 0; i < 4; i++) { cw_get(M, up[i], L); mp_mul(W[i], L, i ? W[i - 1] : C); }
    float u = (t - .06f) / .15f, tw, tl = 0; int s = cw.side; u = u < 0 ? 0 : u > 1 ? 1 : u; if (cw.k == 3) tw = 0, tl = cw_mix(-14, 26, u); else if (cw.k == 4) tw = 0, tl = 22; else tw = s * cw_mix(38, -34, u);      /* the chest swings with the arm */
    float a = tw * .0174533f, b = tl * .0174533f, Y[9] = { cosf(a), 0, -sinf(a), 0, 1, 0, sinf(a), 0, cosf(a) }, X[9] = { 1, 0, 0, 0, cosf(b), sinf(b), 0, -sinf(b), cosf(b) }, r[9]; mp_m3(r, X, Y, 0); mp_m3(R, W[3], r, 0); cw_turn(M, 20, R, W[2], cw.w); cw_get(M, 20, L); mp_mul(C, L, W[2]);
    for (int k = 0; k < 2; k++) {
        int c = k ? 37 : 21, d = k ? -1 : 1; float w = cw.w;
        if (cw.k == 3) cw_arm(M, C, c, d, cw_mix(35, 4, u), cw_mix(88, -32, u), cw_mix(10, -4, u), cw_mix(110, -40, u), w);
        else if (cw.k == 4) cw_arm(M, C, c, d, 14, 12, 2, 4, w);
        else if (d == s) cw_arm(M, C, c, d, cw_mix(105, -48, u), cw_mix(42, -18, u), cw_mix(65, -78, u), cw_mix(62, -28, u), w);
        else cw_arm(M, C, c, d, 62, -48, 25, -5, w * .75f);
    }
    return 1;
}
/* ---- once per presented frame, behind the first game's moves */
static void cw_end(int back) { if (back && cw.m && t60_ok(cw.m, 0x40)) { float z = 0; if (!memcmp(xrc_mem + cw.m + 0x10, &z, 4) && cw.acc > 0) memcpy(xrc_mem + cw.m + 0x10, &cw.acc, 4); } cw.k = 0; cw.next = 0; cw.m = 0; cw.acc = 0; }
static void cw_who(u32 a) { if (a != cw.a && ch_isactor(a) && ch_state(a) <= 1) { u32 v = cw_value(a); const float *q = (float *)(xrc_mem + a + CH_WORLD + 0x30); if (v) fprintf(stderr, "mad2-claws: there is %s at %.2f,%.2f,%.2f: %s %08x\n", ch_name(a), q[0], q[1], q[2], ch_name(v), rd32(v + 0x24)); } }
static void cw_begin(int k, const float *f, u32 m) {
    cw.k = k; cw.t0 = mad2_game_clock; cw.next = 0; cw.nh = 0; cw.blocked = 0; cw.s0 = cw_push[k] * M1_FT; if (k < 4) memcpy(cw.d, f, 12); cw.side = k == 2 ? 1 : -1;
    if (m != cw.m) { cw.m = m; memcpy(&cw.acc, xrc_mem + m + 0x10, 4); } cw_sound(k); if (cw_lg()) { fprintf(stderr, "mad2-claws: swipe %d at %.2f s, frame %lu\n", k, mad2_game_clock, mad2_native_presents); if (atoi(getenv("MAD2_CLAWLOG")) > 1 && (k == 1 || k == 4)) ch_walk(cw_who); }
}
static void cw_frame(void) {
    extern int mad2_sb_level; static int force = -1; if (force < 0) { const char *e = getenv("MAD2_CLAWS"); force = e && *e != '0'; } static u32 obt; static double was; double now = mad2_game_clock; float dt = (float)(now - was); was = now;
    if ((!force && !mad2_cv_on(CV_ALEXCLAWS)) || mad2_mp_own || mad2_sb_level) { if (cw.k) cw_end(1); cw.w = 0; cw.comb = 0; return; }
    if (dt <= 0) return; if (dt > .1f) dt = .1f; u32 top = g_heap_top - 0x400u, a = rd32(0x44000000u + 0x1A030u), m, b, h, ph;
    #define NEXT(x, at) (x = rd32(at), x >= 0x80000000u && x < top)
    if (a < 0x10000u || !NEXT(a, a + 0x1C) || !NEXT(a, a + 0x20) || !NEXT(m, a + 0x148) || strcmp(ch_name(a), "Alex") || !NEXT(b, m + 8) || !NEXT(h, b + 0x160) || (ph = rd32(h + 0x54)) < 0x10000u) { cw_end(0); cw.w = 0; cw.comb = 0; return; }
    #undef NEXT
    if (cw.a != a) { cw_end(0); cw.a = a; } u32 bt = mad2_m1_pad[0] | mad2_m1_pad[1] | mad2_m1_pad[2] | mad2_m1_pad[3] | mad2_m1_keys_ | mad2_m1_mouse_, dn = bt & ~obt; obt = bt;
    if (!mad2_in_play()) { if (cw.k || cw.w > 0) { cw_end(1); cw.w = 0; cw.comb = 0; } cw.t0 += dt; obt = ~0u; return; }
    float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *S = (float *)(xrc_mem + m + 0xc), *A = (float *)(xrc_mem + b + 0x60), f[3] = { A[8], 0, A[10] }, l = sqrtf(f[0] * f[0] + f[2] * f[2]); if (l < 1e-3f) return; f[0] /= l; f[2] /= l;
    float p[3] = { P[0], A[13], P[2] }, up[3] = { p[0], p[1] + .3f, p[2] }, lo[3] = { p[0], p[1] - .3f, p[2] }; int ground = m1_ray(up, lo, NULL) < 1 && V[1] < 1.5f, ctl = rd32(a + 0x140) != 0, press = (dn & 0x2000) != 0, free_ = ctl && m1.st == M1_NONE && S[8] > 50 && S[9] > 50;      /* on a wall, a vine, a swing the script takes his weight away */
    static double air; if (ground) { air = now; cw.dived = 0; } float t = (float)(now - cw.t0);
    if (cw.k && !ctl) cw_end(1);
    if (!cw.k && press && free_) { if (ground || now - air < .1) cw_begin(1, f, m); else if (!cw.dived && now - air > .1) { cw.dived = 1; if (!cw_aim(p, f, cw.d)) { cw.d[0] = f[0] * .85f; cw.d[1] = -.35f; cw.d[2] = f[2] * .85f; } cw_begin(4, f, m); } t = 0; }
    else if (cw.k && cw.k < 3 && press) cw.next = 1;
    if (cw.k) {
        float zero = 0; if (S[1] != 0) cw.acc = S[1]; if (cw.k < 4) memcpy(&S[1], &zero, 4);
        float hd[3] = { cw.d[0], 0, cw.d[2] }, hl = sqrtf(hd[0] * hd[0] + hd[2] * hd[2]); if (hl > 1e-3f) { hd[0] /= hl; hd[2] /= hl; } else { hd[0] = f[0]; hd[2] = f[2]; }
        if (cw.k < 4) {
            float s = cw.s0 - 220 * M1_FT * t;
            if (s > 0) {
                float look = .45f + s * dt * 1.5f; if (cw_wall(p, hd, look)) {
                    if (!cw.blocked && cw_lg()) fprintf(stderr, "mad2-claws: swipe %d stopped by a wall at %.2f s\n", cw.k, mad2_game_clock);
                    cw.blocked = 1; V[0] = V[2] = 0;
                } else { V[0] = cw.d[0] * s; V[2] = cw.d[2] * s; }
                if (cw.k == 3 && t < dt * 1.5f && ground && !cw.blocked) {
                    if (!cw_ceiling(p)) V[1] = cw.s0 * .30f; else if (cw_lg()) fprintf(stderr, "mad2-claws: third swipe ceiling, no lift\n");
                }
            } else if (ground) V[0] = V[2] = 0;
        } else {
            for (int i = 0; i < 3; i++) V[i] = cw.d[i] * cw.s0;
            if (cw.d[0] * cw.d[0] + cw.d[2] * cw.d[2] > .01f && cw_wall(p, hd, .45f + cw.s0 * dt * 1.5f)) {
                if (!cw.blocked && cw_lg()) fprintf(stderr, "mad2-claws: dive stopped by a wall at %.2f s\n", mad2_game_clock);
                cw.blocked = 1; V[0] = V[2] = 0;
            }
            if (cw.d[1] > 0 && cw_ceiling(p)) V[1] = 0;
            if (ground) { V[0] *= .4f; V[1] = 0; V[2] *= .4f; }
        }
        if (cw.k == 4 ? 1 : t > .07f && t < .24f) cw_strike(hd);
        if (cw.k < 3 && cw.next && t > .22f) { float g[3] = { hd[0], 0, hd[2] }; cw_begin(cw.k + 1, g, m); t = 0; }
        else if (t > cw_len[cw.k] || (cw.k == 4 && ground && t > 0)) { cw.last = now; cw_end(1); }
    }
    int k = cw.k; float in = k ? (t > cw_len[k] - .12f ? (cw_len[k] - t) / .12f : 1) : 0; static int hold = -1; if (hold < 0) { hold = 0; if (getenv("MAD2_CLAWHOLD")) hold = atoi(getenv("MAD2_CLAWHOLD")); } if (hold && force) { cw.k = hold; cw.side = hold == 2 ? 1 : -1; cw.w = 1; cw.comb = rd32(h + 0x6c); mad2_pose_for = cw.comb; cw.t0 = now; return; }
    if (cw.w < in) { cw.w += dt / .05f; if (cw.w > in) cw.w = in; } else cw.w = in < 0 ? 0 : in;
    cw.comb = cw.w > 0 ? rd32(h + 0x6c) : 0; if (cw.comb) mad2_pose_for = cw.comb; else if (mad2_pose_for > 1 && m1_pose.w <= 0) mad2_pose_for = 0;
}
#endif
