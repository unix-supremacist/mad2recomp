/* Hand-written versions of a few of the engine's functions that are plain arithmetic and run about a thousand times in every picture. They calculate in the
 * same precision and order as the original (x87 with 53 bits), two numbers at a time: the results are the same bit for bit.
 * Included by build/gen/hot/hot.c. launcher/hot.go looks for the names here: xn_ADDRESS takes the place of the translated function (which is xt_ADDRESS then).
 * MAD2_HOT_NATIVE=0: the translated ones. MAD2_HOT_NATIVE=check: both, compared (xk_ADDRESS); what differs is reported, and the numbers at the end of a
 * measurement (native_bench.h). */
#ifndef NATIVE_HOT_H
#define NATIVE_HOT_H
extern int mad2_hot_native;                       /* 0 off, 1 on, 2 check (linux_runtime.c) */
extern unsigned mad2_hot_checked, mad2_hot_wrong;
#if defined(__SSE2__) && defined(MAD2_NATIVE32)
#define MAD2_HOT_NATIVE 1
#include <emmintrin.h>
typedef u32 (XRC_CC *XtFn)(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
#pragma push_macro("XM")
#if defined(XRC_PAGE) && !defined(XRC_FIXED_BASE)      /* 64 bits: the translated functions have a copy of the base, these do not */
#undef XM
#define XM xrc_mem
#endif
#define HN_P(a) ((float *)(xrc_mem + (u32)(a)))
#define HN_LO(v) _mm_cvtps_pd(v)
#define HN_HI(v) _mm_cvtps_pd(_mm_movehl_ps(v, v))
#define HN_PS(l, h) _mm_movelh_ps(_mm_cvtpd_ps(l), _mm_cvtpd_ps(h))
#define HN_ALL(v, i) _mm_shuffle_ps(v, v, (i) * 0x55)
void mad2_hot_differs(u32 fn, u32 is, u32 should);

/* igSg 2601a750: a box (edi: its lower corner, on the stack: its upper one) against the view (esi: box -> clip space).
 * 0 outside, 2 inside, 1 across its edge, 5 across it but inside a wider one (the scale at 0x260b53f4; not asked when that is 1) */
static inline u32 xn_2601a750(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    const float *m = HN_P(c->esi), *a = HN_P(c->edi), *b = HN_P(MX32(e + 4)); (void)x_c; (void)x_d;
    const __m128 lo = _mm_setr_ps(a[0], a[1], a[2], 0), d = _mm_sub_ps(_mm_setr_ps(b[0], b[1], b[2], 0), lo);
    const __m128 r0 = _mm_loadu_ps(m), r1 = _mm_loadu_ps(m + 4), r2 = _mm_loadu_ps(m + 8), r3 = _mm_loadu_ps(m + 12);
    const __m128 ex = _mm_mul_ps(HN_ALL(d, 0), r0), ey = _mm_mul_ps(HN_ALL(d, 1), r1), ez = _mm_mul_ps(HN_ALL(d, 2), r2);
    const __m128d ax = _mm_set1_pd(a[0]), ay = _mm_set1_pd(a[1]), az = _mm_set1_pd(a[2]);
#define HN_ROW(H) _mm_add_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(ax, H(r0)), _mm_mul_pd(ay, H(r1))), _mm_mul_pd(az, H(r2))), H(r3))
    __m128 p[8]; p[0] = HN_PS(HN_ROW(HN_LO), HN_ROW(HN_HI));
#undef HN_ROW
    const __m128d no = _mm_setzero_pd(); __m128 h[2][8];
#define HN_HALF(i, H) { \
    const __m128d q = H(p[0]), x = H(ex), y = H(ey), z = H(ez), y0 = _mm_mul_pd(y, no), z0 = _mm_mul_pd(z, no), q1 = _mm_add_pd(q, _mm_mul_pd(x, no)), q2 = _mm_add_pd(q1, y), q4 = _mm_add_pd(q, x), \
        q5 = _mm_add_pd(q4, y0), q6 = _mm_add_pd(q4, y); \
    h[i][1] = _mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(q1, y0), z)); h[i][2] = _mm_cvtpd_ps(_mm_add_pd(q2, z0)); h[i][3] = _mm_cvtpd_ps(_mm_add_pd(q2, z)); h[i][4] = _mm_cvtpd_ps(_mm_add_pd(q5, z0)); \
    h[i][5] = _mm_cvtpd_ps(_mm_add_pd(q5, z)); h[i][6] = _mm_cvtpd_ps(_mm_add_pd(q6, z0)); h[i][7] = _mm_cvtpd_ps(_mm_add_pd(q6, z)); }
    HN_HALF(0, HN_LO) HN_HALF(1, HN_HI)
#undef HN_HALF
    for (int i = 1; i < 8; i++) p[i] = _mm_movelh_ps(h[0][i], h[1][i]);
    _MM_TRANSPOSE4_PS(p[0], p[1], p[2], p[3]); _MM_TRANSPOSE4_PS(p[4], p[5], p[6], p[7]);      /* now x, y, z, w of four corners each */
    if ((_mm_movemask_ps(p[3]) & _mm_movemask_ps(p[7])) == 15) return 0;      /* all behind the eye */
    const __m128 sg = _mm_castsi128_ps(_mm_set1_epi32((int)0x80000000)), w0 = _mm_xor_ps(p[3], sg), w1 = _mm_xor_ps(p[7], sg);
    int all = 0xff;
#define HN_SIDES(a, b) const int u = _mm_movemask_ps(_mm_sub_ps(w0, a)) | _mm_movemask_ps(_mm_sub_ps(w1, b)) << 4, v = _mm_movemask_ps(_mm_add_ps(a, w0)) | _mm_movemask_ps(_mm_add_ps(b, w1)) << 4; all &= u & v;
    for (int i = 0; i < 3; i++) { HN_SIDES(p[i], p[i + 4]) if (!u || !v) return 0; }
    if (all == 0xff) return 2;
    const float k = *HN_P(0x260b53f4u); if (!(__builtin_fabsf((float)(1.0 - k)) > *HN_P(0x26045528u))) return 1;
    const __m128 kk = _mm_set1_ps(k); all = 0xff;
    for (int i = 0; i < 3 && all == 0xff; i++) { const __m128 a4 = _mm_mul_ps(p[i], kk), b4 = _mm_mul_ps(p[i + 4], kk); HN_SIDES(a4, b4) }
#undef HN_SIDES
    return all == 0xff ? 5 : 1;
}
static u32 xk_2601a750(XCtx *c, XEA_T e, u32 x_c, u32 x_d, XtFn org) {
    const u32 a = xn_2601a750(c, e, x_c, x_d), b = org(c, e, x_c, x_d); mad2_hot_checked++; if (a != b) mad2_hot_differs(0x2601a750u, a, b); return b;
}

/* igMath 2402a6a0: igResult igMatrix44f::invert(const igMatrix44f &): 1 / determinant times the adjoint. The determinant's four parts are the adjoint's first column. */
static inline int hn_invert(const float *s, __m128 *o) {
    const __m128 r0 = _mm_loadu_ps(s), r1 = _mm_loadu_ps(s + 4), r2 = _mm_loadu_ps(s + 8), r3 = _mm_loadu_ps(s + 12);
    const __m128 a = _mm_unpacklo_ps(r1, r0), b = _mm_unpackhi_ps(r1, r0), g = _mm_unpacklo_ps(r3, r2), h = _mm_unpackhi_ps(r3, r2);
    const __m128d u0 = HN_LO(a), u1 = HN_HI(a), u2 = HN_LO(b), u3 = HN_HI(b), w0 = HN_LO(g), w1 = HN_HI(g), w2 = HN_LO(h), w3 = HN_HI(h);      /* u: rows 1 and 0, w: rows 3 and 2 */
#define HN_A(v) _mm_unpacklo_pd(v, v)
#define HN_B(v) _mm_unpackhi_pd(v, v)
#define HN_X(p, q, r, t) _mm_sub_pd(_mm_mul_pd(p, q), _mm_mul_pd(r, t))
    const __m128d b0 = HN_A(u0), b1 = HN_A(u1), b2 = HN_A(u2), b3 = HN_A(u3), v0 = HN_B(u0), v1 = HN_B(u1), v2 = HN_B(u2), v3 = HN_B(u3);      /* row 1, row 0 */
    const __m128d q1 = HN_X(b2, w3, b3, w2), q2 = HN_X(b1, w3, b3, w1), q3 = HN_X(b1, w2, b2, w1), q4 = HN_X(b0, w3, b3, w0), q5 = HN_X(b0, w2, b2, w0), q6 = HN_X(b0, w1, b1, w0);
    const __m128d f01 = HN_X(HN_A(w3), _mm_unpackhi_pd(w2, w1), HN_B(w3), _mm_unpacklo_pd(w2, w1)), f45 = HN_X(HN_B(w0), _mm_unpacklo_pd(w3, w2), HN_A(w0), _mm_unpackhi_pd(w3, w2)),
        f28 = HN_X(_mm_unpackhi_pd(w1, w0), _mm_unpacklo_pd(w2, w1), _mm_unpackhi_pd(w2, w1), _mm_unpacklo_pd(w1, w0));
#define HN_C(p, q, r, t, i, j) _mm_add_pd(HN_X(p, q, r, t), _mm_mul_pd(i, j))
    __m128 t0 = HN_PS(HN_C(u1, HN_A(f01), u2, HN_B(f01), u3, HN_A(f28)), HN_C(v1, q1, v2, q2, v3, q3)), t1 = HN_PS(HN_C(u0, HN_A(f01), u2, HN_A(f45), u3, HN_B(f45)), HN_C(v0, q1, v2, q4, v3, q5)),
        t2 = HN_PS(HN_C(u0, HN_B(f01), u1, HN_A(f45), u3, HN_B(f28)), HN_C(v0, q2, v1, q4, v3, q6)), t3 = HN_PS(HN_C(u0, HN_A(f28), u1, HN_B(f45), u2, HN_B(f28)), HN_C(v0, q3, v1, q5, v2, q6));
#undef HN_A
#undef HN_B
#undef HN_X
#undef HN_C
#define HN_1(v) ((double)_mm_cvtss_f32(v))
    const float det = (float)(((HN_1(t0) * s[0] - HN_1(t1) * s[1]) + HN_1(t2) * s[2]) - HN_1(t3) * s[3]);
#undef HN_1
    if (*HN_P(0x24044e00u) > __builtin_fabsf(det)) return 0;
    const __m128 k = _mm_set1_ps((float)(1.0 / det)), pn = _mm_castsi128_ps(_mm_setr_epi32(0, (int)0x80000000, 0, (int)0x80000000)), np = _mm_castsi128_ps(_mm_setr_epi32((int)0x80000000, 0, (int)0x80000000, 0));
    o[0] = _mm_mul_ps(_mm_xor_ps(t0, pn), k); o[1] = _mm_mul_ps(_mm_xor_ps(t1, np), k); o[2] = _mm_mul_ps(_mm_xor_ps(t2, pn), k); o[3] = _mm_mul_ps(_mm_xor_ps(t3, np), k);
    return 1;
}
static inline u32 xn_2402a6a0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    const u32 r = MX32(e + 4); __m128 o[4]; const int ok = hn_invert(HN_P(MX32(e + 8)), o); (void)c; (void)x_d;
    if (ok) for (int i = 0; i < 4; i++) _mm_storeu_ps(HN_P(x_c) + 4 * i, o[i]);
    M32(r) = M32(ok ? 0x240b08c0u : 0x240aec44u); return r;
}
static u32 xk_2402a6a0(XCtx *c, XEA_T e, u32 x_c, u32 x_d, XtFn org) {
    __m128 o[4]; const int ok = hn_invert(HN_P(MX32(e + 8)), o); const u32 r = org(c, e, x_c, x_d), is = M32(r) == M32(0x240b08c0u); mad2_hot_checked++;
    if (ok != (int)is) mad2_hot_differs(0x2402a6a0u, (u32)ok, is);
    else if (ok) for (int i = 0; i < 16; i++) if (((u32 *)o)[i] != M32(x_c + 4 * i)) { mad2_hot_differs(0x2402a6a0u, ((u32 *)o)[i], M32(x_c + 4 * i)); break; }
    return r;
}

/* igMath 24029650: void igMatrix44f::transpose() */
static inline u32 xn_24029650(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    float *m = HN_P(x_c); __m128 a = _mm_loadu_ps(m), b = _mm_loadu_ps(m + 4), d = _mm_loadu_ps(m + 8), f = _mm_loadu_ps(m + 12); (void)e; (void)x_d;
    _MM_TRANSPOSE4_PS(a, b, d, f); _mm_storeu_ps(m, a); _mm_storeu_ps(m + 4, b); _mm_storeu_ps(m + 8, d); _mm_storeu_ps(m + 12, f); (void)c; return x_c;
}
static u32 xk_24029650(XCtx *c, XEA_T e, u32 x_c, u32 x_d, XtFn org) {
    float m[16]; for (int i = 0; i < 16; i++) m[i] = HN_P(x_c)[(i & 3) * 4 + (i >> 2)];
    const u32 r = org(c, e, x_c, x_d); mad2_hot_checked++;
    for (int i = 0; i < 16; i++) if (((u32 *)m)[i] != M32(x_c + 4 * i)) { mad2_hot_differs(0x24029650u, ((u32 *)m)[i], M32(x_c + 4 * i)); break; }
    return r;
}
/* ViewerCommonLib 56023120: float calculateDistanceFromCamera(igNode *, igMatrix44f &, bool depth): the square of the distance of the middle of the node's
 * bound (igVec3f::combine, igVec4f::transformPoint, igVec4f::length2), or of its depth alone */
static inline float hn_distance(XEA_T e) {
    const u32 node = MX32(e + 4), bound = node ? M32(node + 0xc) : 0; const float *m = HN_P(MX32(e + 8)); __m128 p = _mm_setr_ps(0, 0, 0, 1);
    if (bound) {
        const float *v = HN_P(bound + 8), *w = HN_P(bound + 0x14); const double k = *HN_P(0x5605e4a8u);
        p = _mm_setr_ps((float)(v[0] * k + w[0] * k), (float)(v[1] * k + w[1] * k), (float)(v[2] * k + w[2] * k), 1);
    }
    p = _mm_add_ps(_mm_add_ps(_mm_mul_ps(HN_ALL(p, 3), _mm_loadu_ps(m + 12)), _mm_mul_ps(HN_ALL(p, 2), _mm_loadu_ps(m + 8))),
        _mm_add_ps(_mm_mul_ps(HN_ALL(p, 1), _mm_loadu_ps(m + 4)), _mm_mul_ps(HN_ALL(p, 0), _mm_loadu_ps(m))));
    if (M8(e + 12)) { const double z = _mm_cvtss_f32(HN_ALL(p, 2)); return (float)(z * z); }
    p = _mm_mul_ps(p, p); return _mm_cvtss_f32(_mm_add_ss(_mm_add_ss(HN_ALL(p, 2), HN_ALL(p, 1)), p));
}
static inline u32 xn_56023120(XCtx *c, XEA_T e, u32 x_c, u32 x_d) { (void)x_c; (void)x_d; c->st0 = (double)hn_distance(e); return 0; }
static u32 xk_56023120(XCtx *c, XEA_T e, u32 x_c, u32 x_d, XtFn org) {
    const float a = hn_distance(e); const u32 r = org(c, e, x_c, x_d); const float b = (float)c->st0; mad2_hot_checked++;
    const u32 i = (u32)_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(a))), j = (u32)_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(b))); if (i != j) mad2_hot_differs(0x56023120u, i, j);
    return r;
}
#pragma pop_macro("XM")
#define HOT_NATIVE(a) { return __builtin_expect(mad2_hot_native == 1, 1) ? xn_##a(c, e, x_c, x_d) : mad2_hot_native ? xk_##a(c, e, x_c, x_d, xt_##a) : xt_##a(c, e, x_c, x_d); }
#endif
#endif
