/* Cheat "Alex's Claws" (Cheat_AlexClaws == 2): B swipes, as in the first game, with Alex's ordinary movement and with the first game's.
 * The first game's numbers (Alex_RunAsPlayer.ai: Claw attacks; feet, seconds): up to three swipes one after the other, each throws him forward, 50, 70 and 80 a second, brake 220, the third a little upwards; in the
 * air one dive towards somebody near, else ahead and down. A hit is what the roar does: the victim's value attacked_roared (or the first it has of the others below) = 1; -1 means it cannot be hurt that way.
 * This game has no animation for it: chest and arms are turned here, over whatever he is doing, just before the bones are chained together (native_mad1pose.h). The sound is made here as well.
 * MAD2_CLAWS=1 forces it on, MAD2_CLAWLOG=1 says what is hit, MAD2_CLAWHOLD=k:t test: holds swipe k (4 = dive) at t seconds. */
#ifndef NATIVE_CLAWS_H
#define NATIVE_CLAWS_H
#define CW_REACH 2.3f      /* meters */
static struct { int k, next, dived, snd; double t0, last; float s0, d[3], acc; u32 a, m, comb; float w; u32 hit[32]; int nh; int side; } cw;
static const float cw_len[5] = { 0, .4f, .4f, .5f, .7f }, cw_push[5] = { 0, 50, 70, 80, 60 };
static int cw_lg(void) { static int l = -1; if (l < 0) l = getenv("MAD2_CLAWLOG") != NULL; return l; }

/* ---- who is hit */
static const char *const cw_values[] = { "attacked_roared", "attacked_spin", "attacked_kicked", "attacked_buttbounced_knockdown" };
static u32 cw_l[256]; static int cw_ln;
static u32 cw_value(u32 a) { u32 l = ch_rd(a + CH_VARS), r = 0; int n = ch_count(l), best = 9; for (int i = 0; i < n; i++) { u32 v = ch_get(l, i); if (!v || !t60_ok(v, 0x28)) continue; const char *s = ch_name(v); if (strncmp(s, "attacked_", 9)) continue; for (int k = 0; k < best && k < 4; k++) if (!strcmp(s, cw_values[k])) best = k, r = v; } return r; }
static void cw_near(u32 a) {
    if (cw_ln >= 256 || a == cw.a || !ch_isactor(a) || ch_state(a) > 1) return; const float *p = (float *)(xrc_mem + cw.a + CH_WORLD + 0x30), *q = (float *)(xrc_mem + a + CH_WORLD + 0x30);
    float x = q[0] - p[0], y = q[1] - p[1], z = q[2] - p[2]; if (x * x + z * z > 49 || y > 4 || y < -4) return; for (int i = 0; i < cw_ln; i++) if (cw_l[i] == a) return; cw_l[cw_ln++] = a;
}
static void cw_strike(const float *f) {
    const float *p = (float *)(xrc_mem + cw.a + CH_WORLD + 0x30); cw_ln = 0; ch_walk(cw_near);
    for (int i = 0; i < cw_ln; i++) {
        u32 a = cw_l[i]; const float *q = (float *)(xrc_mem + a + CH_WORLD + 0x30); float x = q[0] - p[0], z = q[2] - p[2], d = sqrtf(x * x + z * z), y = q[1] - p[1]; if (d > CW_REACH || y > 2.5f || y < -2.f || (d > .7f && (x * f[0] + z * f[2]) / d < .35f)) continue;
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
    if (cw.snd > 0) mad2_ms_play(cw.snd, k == 3 ? .8f : .6f);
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
    if (!comb || comb != cw.comb || cw.w <= 0 || !cw.k) return 0; u32 sk = rd32(comb + 0xc), arr = rd32(comb + 0x14), bl = sk ? rd32(sk + 0xc) : 0; if (!arr || !bl || rd32(bl + 8) != 75) return 0;
    float *M = (float *)(xrc_mem + arr), W[4][12], L[12], C[12], R[9], t = (float)(mad2_game_clock - cw.t0); static const int up[4] = { 1, 18, 19, 20 }; static int hk = -1; static float ht; if (hk < 0) { const char *e = getenv("MAD2_CLAWHOLD"); hk = e && sscanf(e, "%d:%f", &hk, &ht) == 2 ? hk : 0; } if (hk > 0) t = ht;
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
    cw.k = k; cw.t0 = mad2_game_clock; cw.next = 0; cw.nh = 0; cw.s0 = cw_push[k] * M1_FT; if (k < 4) memcpy(cw.d, f, 12); cw.side = k == 2 ? 1 : -1;
    if (m != cw.m) { cw.m = m; memcpy(&cw.acc, xrc_mem + m + 0x10, 4); } cw_sound(k); if (cw_lg()) { fprintf(stderr, "mad2-claws: swipe %d at %.2f s, frame %lu\n", k, mad2_game_clock, mad2_native_presents); if (atoi(getenv("MAD2_CLAWLOG")) > 1 && k == 1) ch_walk(cw_who); }
}
static void cw_frame(void) {
    extern int mad2_sb_level; static int force = -1; if (force < 0) { const char *e = getenv("MAD2_CLAWS"); force = e && *e != '0'; } static u32 obt; static double was; double now = mad2_game_clock; float dt = (float)(now - was); was = now;
    if ((!force && !mad2_cv_on(CV_ALEXCLAWS)) || mad2_mp_own || mad2_sb_level) { if (cw.k) cw_end(1); cw.w = 0; cw.comb = 0; return; }
    if (dt <= 0) return; if (dt > .1f) dt = .1f; u32 top = g_heap_top - 0x400u, a = rd32(0x44000000u + 0x1A030u), m, b, h, ph;
    #define NEXT(x, at) (x = rd32(at), x >= 0x80000000u && x < top)
    if (a < 0x10000u || !NEXT(a, a + 0x1C) || !NEXT(a, a + 0x20) || !NEXT(m, a + 0x148) || strcmp(ch_name(a), "Alex") || !NEXT(b, m + 8) || !NEXT(h, b + 0x160) || (ph = rd32(h + 0x54)) < 0x10000u) { cw_end(0); cw.w = 0; cw.comb = 0; return; }
    #undef NEXT
    if (cw.a != a) { cw_end(0); cw.a = a; } u32 bt = mad2_m1_pad[0] | mad2_m1_pad[1] | mad2_m1_pad[2] | mad2_m1_pad[3] | mad2_m1_keys_ | mad2_m1_mouse_, dn = bt & ~obt; obt = bt; if (!mad2_in_play()) { cw.t0 += dt; obt = ~0u; return; }
    float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *S = (float *)(xrc_mem + m + 0xc), *A = (float *)(xrc_mem + b + 0x60), f[3] = { A[8], 0, A[10] }, l = sqrtf(f[0] * f[0] + f[2] * f[2]); if (l < 1e-3f) return; f[0] /= l; f[2] /= l;
    float p[3] = { P[0], A[13], P[2] }, up[3] = { p[0], p[1] + .3f, p[2] }, lo[3] = { p[0], p[1] - .3f, p[2] }; int ground = m1_ray(up, lo, NULL) < 1 && V[1] < 1.5f, ctl = rd32(a + 0x140) != 0, press = (dn & 0x2000) != 0, free_ = ctl && m1.st == M1_NONE && S[8] > 50 && S[9] > 50;      /* on a wall, a vine, a swing the script takes his weight away */
    static double air; if (ground) { air = now; cw.dived = 0; } float t = (float)(now - cw.t0);
    if (cw.k && !ctl) cw_end(1);
    if (!cw.k && press && free_) { if (ground || now - air < .1) cw_begin(1, f, m); else if (!cw.dived && now - air > .1) { cw.dived = 1; if (!cw_aim(p, f, cw.d)) { cw.d[0] = f[0] * .85f; cw.d[1] = -.35f; cw.d[2] = f[2] * .85f; } cw_begin(4, f, m); } t = 0; }
    else if (cw.k && cw.k < 3 && press) cw.next = 1;
    if (cw.k) {
        float zero = 0; if (S[1] != 0) cw.acc = S[1]; if (cw.k < 4) memcpy(&S[1], &zero, 4);
        if (cw.k < 4) { float s = cw.s0 - 220 * M1_FT * t; if (s > 0) { V[0] = cw.d[0] * s; V[2] = cw.d[2] * s; if (cw.k == 3 && t < dt * 1.5f && ground) V[1] = cw.s0 * .30f; } else if (ground) V[0] = V[2] = 0; }
        else { for (int i = 0; i < 3; i++) V[i] = cw.d[i] * cw.s0; if (ground && t > .06f) { V[0] *= .4f; V[1] = 0; V[2] *= .4f; } }
        if (cw.k == 4 ? 1 : t > .07f && t < .24f) cw_strike(f);
        if (cw.k < 3 && cw.next && t > .22f) { float g[3] = { f[0], 0, f[2] }; cw_begin(cw.k + 1, g, m); t = 0; }
        else if (t > cw_len[cw.k] || (cw.k == 4 && ground && t > .06f)) { cw.last = now; cw_end(1); }
    }
    static int lk; if (cw.k) lk = cw.k; int k = cw.k; float in = k ? (t > cw_len[k] - .12f ? (cw_len[k] - t) / .12f : 1) : 0; static int hold = -1; if (hold < 0) { hold = 0; if (getenv("MAD2_CLAWHOLD")) hold = atoi(getenv("MAD2_CLAWHOLD")); } if (hold && force) { cw.k = hold; cw.side = hold == 2 ? 1 : -1; cw.w = 1; cw.comb = rd32(h + 0x6c); mad2_pose_for = cw.comb; cw.t0 = now; return; }
    (void)lk; if (cw.w < in) { cw.w += dt / .05f; if (cw.w > in) cw.w = in; } else cw.w = in < 0 ? 0 : in;
    cw.comb = cw.w > 0 ? rd32(h + 0x6c) : 0; if (cw.comb) mad2_pose_for = cw.comb; else if (mad2_pose_for > 1 && m1_pose.w <= 0) mad2_pose_for = 0;
}
#endif
