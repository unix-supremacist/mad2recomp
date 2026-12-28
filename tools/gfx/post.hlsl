// Post-processing of the native renderer (source/runtime/native_gfx.h). Shader model 3, compiled ahead of time by tools/gfx/build.sh into
// source/runtime/native_gfx_shaders.h, so the game needs no compiler for them.
// Everything here is written for this project except EASU and RCAS, which follow AMD FidelityFX Super Resolution 1.0:
//   Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved. MIT licence, full text in tools/gfx/LICENSE-FSR1.txt.
sampler2D s0 : register(s0);    // the picture
sampler2D s1 : register(s1);    // history / bloom
sampler2D s2 : register(s2);    // depth
sampler2D s3 : register(s3);    // motion (ps_motion below)
float4 src : register(c0);      // 1/w, 1/h, w, h of s0
float4 dst : register(c1);      // 1/w, 1/h, w, h of the target
float4 k0 : register(c2);
float4 k1 : register(c3);
float4x4 reproject : register(c4);

#define LUMA float3(0.299, 0.587, 0.114)
#define P(x, y) tex2Dlod(s0, float4(uv + float2(x, y) * src.xy, 0, 0))

void vs_main(float4 pos : POSITION, float2 uv : TEXCOORD0, out float4 opos : POSITION, out float2 ouv : TEXCOORD0)
{
    opos = pos;
    opos.xy += float2(-dst.x, dst.y);       // D3D9 pixel centres
    ouv = uv;
}

float4 ps_copy(float2 uv : TEXCOORD0) : COLOR { return float4(tex2D(s0, uv).rgb, 1); }

// ---- FXAA-style edge smoothing: find how far the edge runs both ways, shift the sample by the pixel's place in the step -----------------
float lum(float2 uv) { return dot(tex2Dlod(s0, float4(uv, 0, 0)).rgb, LUMA); }

float4 ps_fxaa(float2 uv : TEXCOORD0) : COLOR
{
    float3 mid = P(0, 0).rgb;
    float m = dot(mid, LUMA);
    float n = dot(P(0, -1).rgb, LUMA), s = dot(P(0, 1).rgb, LUMA), w = dot(P(-1, 0).rgb, LUMA), e = dot(P(1, 0).rgb, LUMA);
    float hi = max(m, max(max(n, s), max(w, e))), lo = min(m, min(min(n, s), min(w, e))), range = hi - lo;
    float nw = dot(P(-1, -1).rgb, LUMA), ne = dot(P(1, -1).rgb, LUMA), sw = dot(P(-1, 1).rgb, LUMA), se = dot(P(1, 1).rgb, LUMA);
    float horz = abs(nw + sw - 2 * w) + 2 * abs(n + s - 2 * m) + abs(ne + se - 2 * e);
    float vert = abs(nw + ne - 2 * n) + 2 * abs(w + e - 2 * m) + abs(sw + se - 2 * s);
    float ish = step(vert, horz);                                       // 1: the edge runs horizontally
    float a = lerp(w, n, ish), b = lerp(e, s, ish);
    float ga = abs(a - m), gb = abs(b - m), side = ga >= gb ? -1 : 1;    // towards the steeper neighbour
    float2 across = lerp(float2(src.x, 0), float2(0, src.y), ish) * side, along = lerp(float2(0, src.y), float2(src.x, 0), ish);
    float mean = 0.5 * (m + (ga >= gb ? a : b)), grad = 0.25 * max(ga, gb);
    float2 base = uv + across * 0.5, pp = base + along, pn = base - along;
    float lp = lum(pp) - mean, ln = lum(pn) - mean, dp, dn;
    dp = step(grad, abs(lp)); dn = step(grad, abs(ln));
    [unroll] for (int i = 0; i < 7; i++) {
        float stepsize = i < 2 ? 1 : (i < 5 ? 2 : 4);
        pp += along * stepsize * (1 - dp); pn -= along * stepsize * (1 - dn);
        lp = lerp(lum(pp) - mean, lp, dp); ln = lerp(lum(pn) - mean, ln, dn);
        dp = max(dp, step(grad, abs(lp))); dn = max(dn, step(grad, abs(ln)));
    }
    float2 tp = abs(pp - base), tn = abs(pn - base);
    float lenp = max(tp.x * src.z, tp.y * src.w), lenn = max(tn.x * src.z, tn.y * src.w);
    float nearest = min(lenp, lenn), end = lenp < lenn ? lp : ln;
    float good = (end < 0) != (m - mean < 0) ? 1 : 0;                    // the pixel lies on the other side than the end of the step
    float shift = good * (0.5 - nearest / max(lenp + lenn, 1e-4));
    float low = (2 * (n + s + w + e) + nw + ne + sw + se) / 12;          // single bright or dark pixels
    float sub = smoothstep(0, 1, saturate(abs(low - m) / max(range, 1e-4)));
    shift = max(shift, sub * sub * 0.6);
    float3 c = tex2Dlod(s0, float4(uv + across * shift, 0, 0)).rgb;
    return float4(range < max(0.04, hi * 0.11) ? mid : c, 1);
}

// ---- TAA: this frame is drawn with a sub-pixel offset; the last result is looked up where the camera saw the point then -----------------
float3 ycc(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); }
float3 rgb(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

float4 taa(float2 uv, bool err)            // k0.xy: this frame's offset in uv, k0.z: 1 = the history can be used, k0.w: 1 = s3 is there
{
    float2 c0 = uv;
    float3 mid = P(0, 0).rgb, lo = 9, hi = -9, sum = 0, sq = 0, sharp = 0;
    float z = 1, wsum = 0; float2 zp = 0;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++) {
        float3 t = ycc(P(x, y).rgb);
        lo = min(lo, t); hi = max(hi, t); sum += t; sq += t * t;
        float2 o = float2(x, y) - k0.xy * src.zw;        // the pixel without the offset
        float w = exp(-2.29 * dot(o, o)); sharp += t * w; wsum += w;
        float d = tex2Dlod(s2, float4(uv + float2(x, y) * src.xy, 0, 0)).r;
        if (d < z) { z = d; zp = float2(x, y); }         // the nearest neighbour's motion keeps the outline of things in front
    }
    sharp /= wsum;
    float2 p = uv + zp * src.xy;
    float4 h = mul(float4(p.x * 2 - 1, 1 - p.y * 2, z, 1), reproject);
    float2 was = float2(h.x / h.w * 0.5 + 0.5, 0.5 - h.y / h.w * 0.5) - zp * src.xy;
    if (k0.w > 0) { float2 v = tex2Dlod(s3, float4(p, 0, 0)).rg; if (v.x < 0.95) was = uv + v; }      // moved by itself
    // history, bicubic (5 taps) so it does not blur a little more every frame
    float2 pos = was * src.zw, c = floor(pos - 0.5) + 0.5, f = pos - c, f2 = f * f, f3 = f2 * f;
    float2 w0 = f2 - 0.5 * (f3 + f), w1 = 1.5 * f3 - 2.5 * f2 + 1, w3 = 0.5 * (f3 - f2), w2 = 1 - w0 - w1 - w3, w12 = w1 + w2;
    float2 t0 = (c - 1) * src.xy, t3 = (c + 2) * src.xy, t12 = (c + w2 / w12) * src.xy;
    float4 hist = float4(tex2Dlod(s1, float4(t12.x, t0.y, 0, 0)).rgb, 1) * (w12.x * w0.y) + float4(tex2Dlod(s1, float4(t0.x, t12.y, 0, 0)).rgb, 1) * (w0.x * w12.y)
                + float4(tex2Dlod(s1, float4(t12, 0, 0)).rgb, 1) * (w12.x * w12.y) + float4(tex2Dlod(s1, float4(t3.x, t12.y, 0, 0)).rgb, 1) * (w3.x * w12.y)
                + float4(tex2Dlod(s1, float4(t12.x, t3.y, 0, 0)).rgb, 1) * (w12.x * w3.y);
    if (err) return float4(was.x > 0 && was.x < 1 && was.y > 0 && was.y < 1 ? abs(mid - saturate(hist.rgb / hist.a)) * 4 : 0, 1);
    float3 old = ycc(saturate(hist.rgb / hist.a));
    // keep it inside what is around the pixel now: things that moved or came into view do not leave a trail
    float3 mean = sum / 9, dev = sqrt(max(0, sq / 9 - mean * mean)) * 1.25;
    float3 a = max(lo, mean - dev), b = min(hi, mean + dev);
    old = clamp(old, min(a, b), max(a, b));
    float inside = (was.x > 0 && was.x < 1 && was.y > 0 && was.y < 1) ? k0.z : 0;
    float speed = saturate(length((was - uv) * src.zw) / 24);
    float keep = inside * lerp(0.92, 0.80, speed);
    float wn = (1 - keep) / (1 + sharp.x), wo = keep / (1 + old.x);      // bright flickering pixels count less
    return float4(saturate(rgb((sharp * wn + old * wo) / (wn + wo))), 1);
}

float4 ps_taa(float2 uv : TEXCOORD0) : COLOR { return taa(uv, false); }
float4 ps_taaerr(float2 uv : TEXCOORD0) : COLOR { return taa(uv, true); }      // a test: how far the old picture is from this one where the vectors say it was

// ---- motion vectors (native_motion.h): what moved is drawn once more, with this picture's and the last one's matrices and bones --------------
float4 mo_now[4] : register(c0);
float4 mo_was[4] : register(c4);
float4 mo_a : register(c8);     // jitter; how far the fur stands out now and then
float4 mo_b : register(c9);     // the rows of the bones now and then, 1/width
sampler2D mo_bones : register(s0);
float4 mo_place(float4 p, float4 m0, float4 m1, float4 m2, float4 m3) { return p.x * m0 + p.y * m1 + p.z * m2 + m3; }
void mo_out(float4 now, float4 was, out float4 opos, out float4 a, out float4 b)
{
    a = now; b = was; opos = now; opos.xy += mo_a.xy * now.w;
}
void vs_motion(float4 pos : POSITION, out float4 opos : POSITION, out float4 a : TEXCOORD0, out float4 b : TEXCOORD1)
{
    mo_out(mo_place(pos, mo_now[0], mo_now[1], mo_now[2], mo_now[3]), mo_place(pos, mo_was[0], mo_was[1], mo_was[2], mo_was[3]), opos, a, b);
}
float3 mo_bone(float4 p, float i, float row)
{
    float u = (floor(i * 255.002 + 0.5) * 3 + 0.5) * mo_b.z;
    return float3(dot(tex2Dlod(mo_bones, float4(u, row, 0, 0)), p), dot(tex2Dlod(mo_bones, float4(u + mo_b.z, row, 0, 0)), p), dot(tex2Dlod(mo_bones, float4(u + 2 * mo_b.z, row, 0, 0)), p));
}
float4 mo_skin(float4 p, float4 w, float4 i, float row)
{
    p.w = 1; return float4(mo_bone(p, i.z, row) * w.x + mo_bone(p, i.y, row) * w.y + mo_bone(p, i.x, row) * w.z + mo_bone(p, i.w, row) * w.w, 1);
}
void vs_motionskin(float4 pos : POSITION, float4 w : BLENDWEIGHT, float4 i : BLENDINDICES, out float4 opos : POSITION, out float4 a : TEXCOORD0, out float4 b : TEXCOORD1)
{
    float4 p = mo_skin(pos, w, i, mo_b.x), q = mo_skin(pos, w, i, mo_b.y);
    mo_out(mo_place(p, mo_now[0], mo_now[1], mo_now[2], mo_now[3]), mo_place(q, mo_was[0], mo_was[1], mo_was[2], mo_was[3]), opos, a, b);
}
float3 mo_boned(float3 n, float i, float row)
{
    float u = (floor(i * 255.002 + 0.5) * 3 + 0.5) * mo_b.z;
    return float3(dot(tex2Dlod(mo_bones, float4(u, row, 0, 0)).xyz, n), dot(tex2Dlod(mo_bones, float4(u + mo_b.z, row, 0, 0)).xyz, n), dot(tex2Dlod(mo_bones, float4(u + 2 * mo_b.z, row, 0, 0)).xyz, n));
}
float4 mo_furred(float4 p, float3 n, float4 w, float4 i, float row, float out_)
{
    float4 r = mo_skin(p, w, i, row); r.xyz += out_ * (mo_boned(n, i.z, row) * w.x + mo_boned(n, i.y, row) * w.y + mo_boned(n, i.x, row) * w.z + mo_boned(n, i.w, row) * w.w); return r;
}
void vs_motionfur(float4 pos : POSITION, float3 n : NORMAL, float4 w : BLENDWEIGHT, float4 i : BLENDINDICES, out float4 opos : POSITION, out float4 a : TEXCOORD0, out float4 b : TEXCOORD1)
{
    float4 p = mo_furred(pos, n, w, i, mo_b.x, mo_a.z), q = mo_furred(pos, n, w, i, mo_b.y, mo_a.w);
    mo_out(mo_place(p, mo_now[0], mo_now[1], mo_now[2], mo_now[3]), mo_place(q, mo_was[0], mo_was[1], mo_was[2], mo_was[3]), opos, a, b);
}
// k0.xy: A, B of z/w = A + B/w. Only what is really seen there: the holes of a leaf show what is behind it. Fur (k0.z) writes no depth: it counts wherever nothing is in front of it.
float4 ps_motion(float4 a : TEXCOORD0, float4 b : TEXCOORD1, float2 at : VPOS) : COLOR
{
    float there = k0.y / (tex2Dlod(s2, float4((at + 0.5) * src.xy, 0, 0)).r - k0.x), far_ = 0.02 + 0.004 * a.w, d = there - a.w;
    if (there < 0) d = 1e6;
    clip(far_ + d); if (k0.z == 0) clip(far_ - d);
    return float4(clamp((b.xy / max(b.w, 0.01) - a.xy / max(a.w, 0.01)) * float2(0.5, -0.5), -0.9, 0.9), 0, 1);
}
float4 ps_motionview(float2 uv : TEXCOORD0) : COLOR { float2 v = tex2Dlod(s3, float4(uv, 0, 0)).rg; return v.x > 0.95 ? float4(P(0, 0).rgb * 0.4, 1) : float4(0.5 + v * 20, 0.5, 1); }

// ---- FSR 1.0 ---------------------------------------------------------------------------------------------------------------------------
void easu_set(inout float2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE)
{
    float dc = lD - lC, cb = lC - lB, dx = lD - lB;
    float lx = saturate(abs(dx) / max(max(abs(dc), abs(cb)), 1e-5)); dir.x += dx * w; len += lx * lx * w;
    float ec = lE - lC, ca = lC - lA, dy = lE - lA;
    float ly = saturate(abs(dy) / max(max(abs(ec), abs(ca)), 1e-5)); dir.y += dy * w; len += ly * ly * w;
}
void easu_tap(inout float4 acc, float2 off, float2 dir, float2 len, float lob, float clp, float3 c)
{
    float2 v = float2(off.x * dir.x + off.y * dir.y, off.x * -dir.y + off.y * dir.x) * len;
    float d2 = min(dot(v, v), clp), wB = 0.4 * d2 - 1, wA = lob * d2 - 1;
    wB *= wB; wA *= wA; wB = 25.0 / 16.0 * wB - (25.0 / 16.0 - 1);
    acc += float4(c, 1) * (wB * wA);
}
#define T(x, y) tex2Dlod(s0, float4((fp + float2(x, y)) * src.xy, 0, 0)).rgb
#define L(c) dot(c, float3(0.5, 1, 0.5))
float4 ps_easu(float2 uv : TEXCOORD0) : COLOR
{
    float2 pp = uv * src.zw - 0.5, fp = floor(pp); pp -= fp; fp += 0.5;
    float3 b = T(0, -1), c = T(1, -1), e = T(-1, 0), f = T(0, 0), g = T(1, 0), h = T(2, 0), i = T(-1, 1), j = T(0, 1), k = T(1, 1), l = T(2, 1), n = T(0, 2), o = T(1, 2);
    float bL = L(b), cL = L(c), eL = L(e), fL = L(f), gL = L(g), hL = L(h), iL = L(i), jL = L(j), kL = L(k), lL = L(l), nL = L(n), oL = L(o);
    float2 dir = 0; float len = 0;
    easu_set(dir, len, (1 - pp.x) * (1 - pp.y), bL, eL, fL, gL, jL);
    easu_set(dir, len, pp.x * (1 - pp.y), cL, fL, gL, hL, kL);
    easu_set(dir, len, (1 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    easu_set(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);
    float d2 = dot(dir, dir); float zro = d2 < 1.0 / 32768.0 ? 1 : 0;
    dir = zro > 0 ? float2(1, dir.y) : dir / sqrt(max(d2, 1e-9));
    len *= 0.5; len *= len;
    float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
    float2 len2 = float2(1 + (stretch - 1) * len, 1 - 0.5 * len);
    float lob = 0.5 + (0.25 - 0.04 - 0.5) * len, clp = 1 / lob;
    float4 acc = 0;
    easu_tap(acc, float2(0, -1) - pp, dir, len2, lob, clp, b); easu_tap(acc, float2(1, -1) - pp, dir, len2, lob, clp, c);
    easu_tap(acc, float2(-1, 1) - pp, dir, len2, lob, clp, i); easu_tap(acc, float2(0, 1) - pp, dir, len2, lob, clp, j);
    easu_tap(acc, float2(0, 0) - pp, dir, len2, lob, clp, f); easu_tap(acc, float2(-1, 0) - pp, dir, len2, lob, clp, e);
    easu_tap(acc, float2(1, 1) - pp, dir, len2, lob, clp, k); easu_tap(acc, float2(2, 1) - pp, dir, len2, lob, clp, l);
    easu_tap(acc, float2(2, 0) - pp, dir, len2, lob, clp, h); easu_tap(acc, float2(1, 0) - pp, dir, len2, lob, clp, g);
    easu_tap(acc, float2(1, 2) - pp, dir, len2, lob, clp, o); easu_tap(acc, float2(0, 2) - pp, dir, len2, lob, clp, n);
    return float4(clamp(acc.rgb / acc.a, min(min(f, g), min(j, k)), max(max(f, g), max(j, k))), 1);
}
float4 ps_rcas(float2 uv : TEXCOORD0) : COLOR           // k0.x: strength 0..1
{
    float3 b = P(0, -1).rgb, d = P(-1, 0).rgb, e = P(0, 0).rgb, f = P(1, 0).rgb, h = P(0, 1).rgb;
    float bL = L(b), dL = L(d), eL = L(e), fL = L(f), hL = L(h);
    float nz = 0.25 * (bL + dL + fL + hL) - eL;
    nz = saturate(abs(nz) / max(max(max(max(bL, dL), max(eL, fL)), hL) - min(min(min(bL, dL), min(eL, fL)), hL), 1e-4)); nz = 1 - 0.5 * nz;
    float3 mn = min(min(b, d), min(f, h)), mx = max(max(b, d), max(f, h));
    float3 hitn = min(mn, e) / max(4 * mx, 1e-4), hitx = (1 - max(mx, e)) / min(4 * mn - 4, -1e-4);
    float3 lobe3 = max(-hitn, hitx);
    float lobe = max(-(0.25 - 1.0 / 16.0), min(max(lobe3.r, max(lobe3.g, lobe3.b)), 0)) * k0.x * nz;
    return float4(saturate((lobe * (b + d + f + h) + e) / (4 * lobe + 1)), 1);
}

// ---- the look: soft bloom, thin dark outlines, contrast, vibrance, vignette -------------------------------------------------------------
float4 ps_bright(float2 uv : TEXCOORD0) : COLOR         // 4x4 average of the bright parts, a quarter of the size
{
    float3 c = 0.25 * (P(-1, -1).rgb + P(1, -1).rgb + P(-1, 1).rgb + P(1, 1).rgb);
    float l = max(c.r, max(c.g, c.b));
    return float4(c * pow(saturate(l), k0.x), 1);
}
float4 ps_blur(float2 uv : TEXCOORD0) : COLOR           // k0.xy: step in uv
{
    float3 c = tex2D(s0, uv).rgb * 0.1964;
    c += (tex2D(s0, uv + k0.xy * 1.4118).rgb + tex2D(s0, uv - k0.xy * 1.4118).rgb) * 0.2969;
    c += (tex2D(s0, uv + k0.xy * 3.2941).rgb + tex2D(s0, uv - k0.xy * 3.2941).rgb) * 0.0945;
    c += (tex2D(s0, uv + k0.xy * 5.1765).rgb + tex2D(s0, uv - k0.xy * 5.1765).rgb) * 0.0104;
    return float4(c, 1);
}
// How bright the scene is, 0 night .. 1 day: one pixel that remembers. Taken from the whole picture and changed slowly (k0.x: how much of this frame);
// nine points of the current picture alone made the screen brighter and darker while walking.
float4 ps_day(float2 uv : TEXCOORD0) : COLOR            // s0: the blurred bright parts, s1: the last value
{
    float3 all = 0;
    [unroll] for (int y = 0; y < 8; y++) [unroll] for (int x = 0; x < 12; x++) all += tex2Dlod(s0, float4((x + 0.5) / 12.0, (y + 0.5) / 8.0, 0, 0)).rgb;
    float now = dot(all, LUMA) / 96, old = tex2Dlod(s1, float4(0.5, 0.5, 0, 0)).r;
    return float4(now < 0.0005 ? old : lerp(old, smoothstep(0.0, 0.06, now), k0.x), 0, 0, 1);      // a black picture (fade) says nothing
}
float4 ps_look(float2 uv : TEXCOORD0) : COLOR           // k0: bloom, outline, vibrance, vignette; k1: contrast, gamma, saturation, -
{
    float3 c = P(0, 0).rgb;
    float3 g = tex2D(s1, uv).rgb;
    c = 1 - (1 - c) * (1 - g * k0.x);
    // Outlines deepen the dark side of an edge only. Small bright or coloured things between dark ones (an iris!) keep their colour.
    float4 n = float4(dot(P(-1, -1).rgb, LUMA), dot(P(1, 1).rgb, LUMA), dot(P(1, -1).rgb, LUMA), dot(P(-1, 1).rgb, LUMA));
    float a = n.x - n.y, b = n.z - n.w, lo = min(min(n.x, n.y), min(n.z, n.w)), hi = max(max(n.x, n.y), max(n.z, n.w));
    float dark = saturate(1 - 1.6 * (dot(c, LUMA) - lo) / (hi - lo + 0.02));
    c *= 1 - min(pow(a * a + b * b + 1e-6, 0.75) * k0.y, 0.55) * dark;
    float day = lerp(0.35, 1, tex2D(s2, float2(0.5, 0.5)).r);            // caves and nights are not darkened as much
    c = pow(saturate(c), lerp(1, k1.y, day));
    float3 curve = c * c * (3 - 2 * c);
    c = lerp(c, curve, k1.x * day);
    float l = dot(c, LUMA), sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    c = lerp(l.xxx, c, k1.z + k0.z * (1 - sat));
    float2 v = uv - 0.5;
    c *= 1 - k0.w * day * dot(v, v);
    return float4(saturate(c), 1);
}
