/* Direct3D 9 shader programs (bytecode, models 2 and 3) as HLSL text for shader model 4: what d3d9on11 gives to the compiler.
 * Registers become float4 variables, constants a buffer. What Direct3D 11 no longer has goes into the text: half a pixel of offset (every vertex program), the alpha test (discard), shadow maps
 * that compare when they are read, channels a texture does not have (Direct3D 9: 1, Direct3D 11: 0), whole numbers in vertices. Which of them: Sm3Key, a program is made once for each key in use.
 * Vertex and pixel programs meet in one structure that is always the same (Direct3D 11 goes by place, Direct3D 9 by name). */
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <string>
#include <vector>
struct Sm3Key { uint32_t shadow = 0, fill = 0, alpha = 0 /* D3DCMP_*, 0 = off */, clip = 0 /* vertices: clip planes in use */, ints = 0 /* 2 bits for each input: 1 unsigned, 2 signed */; bool operator==(const Sm3Key &o) const { return !memcmp(this, &o, sizeof o); } };
struct Sm3Input { uint8_t usage, index, reg; };
struct Sm3Info { bool pixel = false; uint32_t samplers = 0; uint8_t dim[16] = {}; /* 2 = 2D, 3 = cube, 4 = volume */ int ninputs = 0, constants = 0; /* how many float constants of the device it can read */ Sm3Input in[16]; struct Def { int n; float v[4]; }; std::vector<Def> defs; /* constants the program defines and reads relatively: they lie over those of the device */ std::string problem; };

#define SM3_LINK "struct Link { float4 pos : SV_Position; float4 c0 : COLOR0; float4 c1 : COLOR1; float4 t0 : TEXCOORD0; float4 t1 : TEXCOORD1; float4 t2 : TEXCOORD2; float4 t3 : TEXCOORD3; " \
    "float4 t4 : TEXCOORD4; float4 t5 : TEXCOORD5; float4 t6 : TEXCOORD6; float4 t7 : TEXCOORD7; float4 t8 : TEXCOORD8; float4 t9 : TEXCOORD9; float4 fog : FOG0; };\n"
#define SM3_CB_VS "cbuffer B0 : register(b0) { float4 c[256]; };\ncbuffer B1 : register(b1) { float4 half_pixel; int4 ic[16]; int4 bc[4]; float4 view; float4 plane[6]; };\n"
#define SM3_CB_PS "cbuffer B0 : register(b0) { float4 c[224]; };\ncbuffer B1 : register(b1) { float4 alpha_ref; float4 tfactor; int4 ic[16]; int4 bc[4]; };\n"

class Sm3Hlsl {
    const uint32_t *w; Sm3Key key; Sm3Info &info; std::string o, decl; int depth = 1, nloop = 0, major = 0; bool ps; float def[256][4]; bool has_def[256] = {}; int idef[16][4]; bool has_idef[16] = {}; bool bdef[16], has_bdef[16] = {};
    uint32_t temps = 0; bool out_used[16] = {}; Sm3Input outs[16]; int nouts = 0; uint32_t in_seen = 0, colors = 0; bool depth_out = false, vpos = false, vface = false, pred = false;
    std::string aL[8]; int naL = 0;
    void put(const char *f, ...) __attribute__((format(printf, 2, 3))) { char b[1400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); o.append(size_t(depth) * 2, ' '); o += b; o += '\n'; }
    static std::string fmt(const char *f, ...) __attribute__((format(printf, 1, 2))) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
    void bad(const std::string &s) { if (info.problem.empty()) info.problem = s; }
    static int type(uint32_t t) { return int((t >> 28 & 7) | (t >> 8 & 0x18)); }
    static std::string num(float f) { uint32_t u; memcpy(&u, &f, 4); if ((u & 0x7f800000) == 0x7f800000) return fmt("asfloat(0x%08xu)", u); return fmt("%.9g", f).find_first_of(".en") == std::string::npos ? fmt("%.9g.0", f) : fmt("%.9g", f); }
    static std::string field(int usage, int index) {      /* place in Link */
        if (usage == 0 || usage == 9) return index == 0 ? "pos" : ""; if (usage == 10) return index < 2 ? fmt("c%d", index) : ""; if (usage == 5) return index < 10 ? fmt("t%d", index) : ""; if (usage == 11) return "fog"; return "";
    }
    /* a register as a float4 without swizzle; rel = the token of the address register or 0 */
    std::string reg(uint32_t t, uint32_t rel) {
        int n = int(t & 0x7ff); std::string at;
        if (t & 0x2000) at = (rel ? (type(rel) == 15 ? (naL ? aL[naL - 1] : std::string("0")) : fmt("a0.%c", "xyzw"[rel >> 16 & 3])) : std::string("a0.x"));
        switch (type(t)) {
        case 0: temps |= 1u << (n & 31); return fmt("r%d", n);
        case 1: if (ps && major < 3) { in_use(10, n, n); return fmt("i.c%d", n); } return fmt("v%d", n);
        case 2: if (!at.empty()) { info.defs.clear(); for (int i = 0; i < 256; i++) if (has_def[i]) { Sm3Info::Def d; d.n = i; for (int k = 0; k < 4; k++) d.v[k] = def[i][k]; info.defs.push_back(d); } info.constants = 256; } if (!at.empty()) return fmt("c[%s + %d]", at.c_str(), n); if (n < 256 && has_def[n]) return "float4(" + num(def[n][0]) + ", " + num(def[n][1]) + ", " + num(def[n][2]) + ", " + num(def[n][3]) + ")"; info.constants = std::max(info.constants, n + 1); return fmt("c[%d]", n);
        case 3: if (ps) return fmt("i.t%d", n); return "float4(a0)";
        case 4: { static const int U[3] = { 0, 11, 4 }; if (n > 2) { bad("output register"); n = 0; } return out(U[n], 0, 12 + n); }
        case 5: return out(10, n, 10 + n);
        case 6: if (ps) break; if (major < 3) return out(5, n, n); if (n < 16) out_used[n] = true; return fmt("o%d", n);
        case 7: if (has_idef[n & 15]) return fmt("float4(%d, %d, %d, %d)", idef[n & 15][0], idef[n & 15][1], idef[n & 15][2], idef[n & 15][3]); return fmt("float4(ic[%d])", n);
        case 8: colors |= 1u << (n & 3); return fmt("oC%d", n & 3);
        case 9: depth_out = true; return "oDepth";
        case 15: return "float4(" + (naL ? aL[naL - 1] : std::string("0")) + ".xxxx)";
        case 17: if (n == 0) { vpos = true; return "vPos"; } vface = true; return "vFace";
        }
        bad(fmt("register type %d", type(t))); return "float4(0, 0, 0, 0)";
    }
    void in_use(int, int, int) {}
    std::string out(int usage, int index, int slot) { if (!out_used[slot]) { out_used[slot] = true; outs[nouts++] = { uint8_t(usage), uint8_t(index), uint8_t(slot) }; } return fmt("o%d", slot); }
    std::string boolean(uint32_t t) { int n = int(t & 15); std::string s = has_bdef[n] ? (bdef[n] ? "true" : "false") : fmt("(bc[%d].%c != 0)", n / 4, "xyzw"[n & 3]); return (t >> 24 & 15) == 13 ? "!" + s : s; }
    std::string src(uint32_t t, uint32_t rel) {
        if (type(t) == 14) return boolean(t);
        std::string s = reg(t, rel); int sw = int(t >> 16 & 255); if (sw != 0xe4) { s += '.'; for (int i = 0; i < 4; i++) s += "xyzw"[sw >> 2 * i & 3]; }
        switch (t >> 24 & 15) { case 0: return s; case 1: return "(-" + s + ")"; case 11: return "abs(" + s + ")"; case 12: return "(-abs(" + s + "))"; } bad(fmt("source modifier %u", t >> 24 & 15)); return s;
    }
    static std::string mask(uint32_t t) { std::string m; for (int i = 0; i < 4; i++) if (t >> 16 & 1u << i) m += "xyzw"[i]; return m; }
    void set(uint32_t d, uint32_t rel, std::string v, const std::string &p) {
        if (type(d) == 9) { reg(d, rel); put("oDepth = %s.x;", v.c_str()); return; }
        std::string m = mask(d), r = reg(d, rel); if (d >> 20 & 1) v = "saturate(" + v + ")"; if (m.empty()) return;
        if (!p.empty()) { put("%s.%s = (%s).%s ? (%s).%s : %s.%s;", r.c_str(), m.c_str(), p.c_str(), m.c_str(), v.c_str(), m.c_str(), r.c_str(), m.c_str()); return; }
        put("%s.%s = (%s).%s;", r.c_str(), m.c_str(), v.c_str(), m.c_str());
    }
    static const char *cmp(uint32_t op) { static const char *const C[8] = { "?", ">", "==", ">=", "<", "!=", "<=", "?" }; return C[op >> 16 & 7]; }
    std::string sample(uint32_t s, const std::string &uv, const char *how, const std::string &extra) {
        int n = int(s & 15), dim = info.dim[n] ? info.dim[n] : 2; info.samplers |= 1u << n; const char *cs = dim == 2 ? "xy" : "xyz"; std::string v;
        if (key.shadow >> n & 1) v = fmt("tx%d.SampleCmpLevelZero(cs%d, (%s).xy, saturate((%s).z)).xxxx", n, n, uv.c_str(), uv.c_str());
        else v = fmt("tx%d.%s(ss%d, (%s).%s%s)", n, how, n, uv.c_str(), cs, extra.c_str());
        if (key.fill >> n & 1) v = "(" + v + " * float4(1, 0, 0, 0) + float4(0, 1, 1, 1))"; else if (key.fill >> (n + 16) & 1) v = "(" + v + " * float4(1, 1, 0, 0) + float4(0, 0, 1, 1))";
        int sw = int(s >> 16 & 255); if (sw != 0xe4) { v += '.'; for (int i = 0; i < 4; i++) v += "xyzw"[sw >> 2 * i & 3]; } return v;
    }
    void body() {
        for (int i = 1; w[i] != 0xffff;) {
            uint32_t t = w[i], op = t & 0xffff; if (op == 0xfffe) { i += 1 + int(t >> 16 & 0x7fff); continue; }
            int len = int(t >> 24 & 15); const uint32_t *a = w + i + 1; i += 1 + len; if (op == 31 || op == 81 || op == 47 || op == 48 || op == 0) continue;
            std::string p; uint32_t d = 0, drel = 0; int k = 0; std::string s[4]; uint32_t raw[4] = {}; int ns = 0;
            const bool writes = !((op >= 25 && op <= 30) || (op >= 38 && op <= 45) || op == 96);
            if (writes && len) { d = a[k++]; if (d & 0x2000 && major >= 3) drel = a[k++]; }
            if (t >> 28 & 1) { pred = true; uint32_t q = a[k++]; p = "p0"; int sw = int(q >> 16 & 255); if (sw != 0xe4) { p += '.'; for (int j = 0; j < 4; j++) p += "xyzw"[sw >> 2 * j & 3]; } if ((q >> 24 & 15) == 13) p = "!" + p; }
            for (; k < len && ns < 4; ns++) { raw[ns] = a[k++]; uint32_t rel = 0; if (raw[ns] & 0x2000) { if (major >= 2) rel = a[k++]; } if (type(raw[ns]) != 10 && type(raw[ns]) != 18) s[ns] = src(raw[ns], rel); }
            const char *A = s[0].c_str(), *B = s[1].c_str(), *C = s[2].c_str(); auto S = [&](const std::string &v) { set(d, drel, v, p); };
            switch (op) {
            case 1: S(s[0]); break; case 2: S(fmt("%s + %s", A, B)); break; case 3: S(fmt("%s - %s", A, B)); break; case 4: S(fmt("%s * %s + %s", A, B, C)); break; case 5: S(fmt("%s * %s", A, B)); break;
            case 6: S(fmt("rcp9(%s.x)", A)); break; case 7: S(fmt("rsq9(%s.x)", A)); break; case 8: S(fmt("dot((%s).xyz, (%s).xyz).xxxx", A, B)); break; case 9: S(fmt("dot(%s, %s).xxxx", A, B)); break;
            case 10: S(fmt("min(%s, %s)", A, B)); break; case 11: S(fmt("max(%s, %s)", A, B)); break;
            case 12: S(fmt("(%s < %s ? float4(1, 1, 1, 1) : float4(0, 0, 0, 0))", A, B)); break; case 13: S(fmt("(%s >= %s ? float4(1, 1, 1, 1) : float4(0, 0, 0, 0))", A, B)); break;
            case 14: case 78: S(fmt("exp2(%s.x).xxxx", A)); break; case 15: case 79: S(fmt("log9(%s.x)", A)); break; case 16: S(fmt("lit(%s.x, %s.y, %s.w)", A, A, A)); break;
            case 17: S(fmt("float4(1, %s.y * %s.y, %s.z, %s.w)", A, B, A, B)); break; case 18: S(fmt("%s * (%s - %s) + %s", A, B, C, C)); break; case 19: S(fmt("frac(%s)", A)); break;
            case 20: case 21: case 22: case 23: case 24: {      /* m4x4 m4x3 m3x4 m3x3 m3x2: rows are the next constants */
                int rows = op == 20 || op == 22 ? 4 : op == 24 ? 2 : 3; bool four = op == 20 || op == 21; std::string r[4]; for (int j = 0; j < 4; j++) r[j] = j < rows ? (four ? fmt("dot(%s, %s)", A, src(raw[1] + unsigned(j), 0).c_str()) : fmt("dot((%s).xyz, (%s).xyz)", A, src(raw[1] + unsigned(j), 0).c_str())) : "0";
                S("float4(" + r[0] + ", " + r[1] + ", " + r[2] + ", " + r[3] + ")"); break; }
            case 27: case 38: {      /* loop aL, i#  rep i# */
                uint32_t c = op == 27 ? raw[1] : raw[0]; int n = int(c & 15), id = nloop++; std::string cnt = has_idef[n] ? fmt("%d", idef[n][0]) : fmt("ic[%d].x", n);
                if (op == 27) { put("int aL%d = %s;", id, has_idef[n] ? fmt("%d", idef[n][1]).c_str() : fmt("ic[%d].y", n).c_str()); std::string step = has_idef[n] ? fmt("%d", idef[n][2]) : fmt("ic[%d].z", n);
                    put("for (int n%d = 0; n%d < %s; n%d++, aL%d += %s) {", id, id, cnt.c_str(), id, id, step.c_str()); if (naL < 8) aL[naL++] = fmt("aL%d", id); } else put("for (int n%d = 0; n%d < %s; n%d++) {", id, id, cnt.c_str(), id);
                depth++; break; }
            case 29: if (naL) naL--; depth--; put("}"); break; case 39: case 43: depth--; put("}"); break;
            case 32: S(fmt("pow(abs(%s.x), %s.x).xxxx", A, B)); break; case 33: S(fmt("float4(cross((%s).xyz, (%s).xyz), 0)", A, B)); break; case 34: S(fmt("(%s < 0 ? float4(-1, -1, -1, -1) : (%s > 0 ? float4(1, 1, 1, 1) : float4(0, 0, 0, 0)))", A, A)); break;
            case 35: S(fmt("abs(%s)", A)); break; case 36: S(fmt("%s * rsq9(dot((%s).xyz, (%s).xyz))", A, A, A)); break; case 37: S(fmt("float4(cos(%s.x), sin(%s.x), 0, 0)", A, A)); break;
            case 40: if (type(raw[0]) == 19) { pred = true; put("if (p0.%c) {", "xyzw"[raw[0] >> 16 & 3]); } else put("if (%s) {", A); depth++; break;
            case 41: put("if (%s.x %s %s.x) {", A, cmp(t), B); depth++; break; case 42: depth--; put("} else {"); depth++; break; case 44: put("break;"); break; case 45: put("if (%s.x %s %s.x) break;", A, cmp(t), B); break;
            case 46: put("a0.%s = int4(floor(%s + 0.5)).%s;", mask(d).c_str(), A, mask(d).c_str()); break;
            case 65: { std::string m = mask(d).substr(0, 3); put("if (any((%s).%s < 0)) discard;", reg(d, 0).c_str(), m.c_str()); break; }
            case 66: { uint32_t how = t >> 16 & 3; std::string uv = how == 1 ? fmt("(%s / %s.w)", A, A) : s[0]; if (!ps) S(sample(raw[1], uv, "SampleLevel", ", 0")); else if (how == 2) S(sample(raw[1], uv, "SampleBias", fmt(", %s.w", A))); else S(sample(raw[1], uv, "Sample", "")); break; }
            case 80: S(fmt("(%s.x > 0.5 ? %s : %s)", A, B, C)); break; case 88: S(fmt("(%s >= 0 ? %s : %s)", A, B, C)); break; case 90: S(fmt("(dot((%s).xy, (%s).xy) + %s.x).xxxx", A, B, C)); break;
            case 91: S(fmt("ddx(%s)", A)); break; case 92: S(fmt("ddy(%s)", A)); break;
            case 93: { int n = int(raw[1] & 15); const char *x = info.dim[n] > 2 ? "xyz" : "xy"; S(sample(raw[1], s[0], "SampleGrad", fmt(", (%s).%s, (%s).%s", C, x, s[3].c_str(), x))); break; }
            case 94: pred = true; put("p0.%s = (%s %s %s).%s;", mask(d).c_str(), A, cmp(t), B, mask(d).c_str()); break; case 95: S(sample(raw[1], s[0], "SampleLevel", fmt(", %s.w", A))); break;
            case 96: pred = true; put("if (p0.%c) break;", "xyzw"[raw[0] >> 16 & 3]); break; case 28: break;
            default: bad(fmt("instruction %u", op));
            }
        }
    }
    void scan() {
        for (int i = 1; w[i] != 0xffff;) {
            uint32_t t = w[i], op = t & 0xffff; if (op == 0xfffe) { i += 1 + int(t >> 16 & 0x7fff); continue; } const uint32_t *a = w + i + 1; int n = i + 1 < 0 ? 0 : int(t >> 24 & 15);
            if (op == 81) { memcpy(def[a[0] & 255], a + 1, 16); has_def[a[0] & 255] = true; } else if (op == 48) { memcpy(idef[a[0] & 15], a + 1, 16); has_idef[a[0] & 15] = true; } else if (op == 47) { bdef[a[0] & 15] = a[1] != 0; has_bdef[a[0] & 15] = true; }
            else if (op == 31) { int ty = type(a[1]), r = int(a[1] & 0x7ff); uint8_t u = uint8_t(a[0] & 31), x = uint8_t(a[0] >> 16 & 15); if (ty == 10) { info.dim[r & 15] = uint8_t(a[0] >> 27 & 15); info.samplers |= 1u << (r & 15); }
                else if (ty == 1 && major >= 3 && ps) { std::string f = field(u, x); if (f.empty()) bad(fmt("pixel input usage %d.%d", u, x)); else decl += fmt("  float4 v%d = i.%s;\n", r, f.c_str()); }
                else if (ty == 1 && !ps) { if (info.ninputs < 16) info.in[info.ninputs++] = { u, x, uint8_t(r) }; } else if (ty == 6 && !ps && r < 16) { outs[nouts++] = { u, x, uint8_t(r) }; out_used[r] = true; } }
            i += 1 + n;
        }
    }
public:
    Sm3Hlsl(const uint32_t *words, const Sm3Key &k, Sm3Info &inf) : w(words), key(k), info(inf) { ps = w[0] >> 16 == 0xffff; info.pixel = ps; major = int(w[0] >> 8 & 255); }
    std::string text() {
        if (major < 2 || major > 3) { bad(fmt("shader model %d", major)); return ""; }
        scan(); body(); std::string h = SM3_LINK; if (key.clip) h.insert(h.rfind("};"), "float4 clip : SV_ClipDistance0; float2 clip2 : SV_ClipDistance1; "); h += ps ? SM3_CB_PS : SM3_CB_VS;
        h += "float4 rcp9(float x) { return (x == 0 ? 3.402823466e38 : 1.0 / x).xxxx; }\nfloat4 rsq9(float x) { x = abs(x); return (x == 0 ? 3.402823466e38 : rsqrt(x)).xxxx; }\nfloat4 log9(float x) { x = abs(x); return (x == 0 ? -3.402823466e38 : log2(x)).xxxx; }\n";
        for (int n = 0; n < 16; n++) if (info.samplers >> n & 1) { const char *T = info.dim[n] == 3 ? "TextureCube" : info.dim[n] == 4 ? "Texture3D" : "Texture2D"; h += fmt("%s tx%d : register(t%d);\n", T, n, n); h += key.shadow >> n & 1 ? fmt("SamplerComparisonState cs%d : register(s%d);\n", n, n) : fmt("SamplerState ss%d : register(s%d);\n", n, n); }
        std::string v; for (int n = 0; n < 32; n++) if (temps >> n & 1) v += fmt("  float4 r%d = float4(0, 0, 0, 0);\n", n); if (pred) v += "  bool4 p0 = bool4(false, false, false, false);\n"; if (!ps) v += "  int4 a0 = int4(0, 0, 0, 0);\n";
        if (ps) {
            h += "struct Out {"; for (int n = 0; n < 4; n++) if (colors >> n & 1) h += fmt(" float4 c%d : SV_Target%d;", n, n); if (depth_out) h += " float d : SV_Depth;"; h += " };\n";
            h += vface ? "Out main(Link i, bool front : SV_IsFrontFace) {\n" : "Out main(Link i) {\n"; h += decl; if (vpos) h += "  float4 vPos = float4(i.pos.xy - 0.5, 0, 0);\n"; if (vface) h += "  float4 vFace = (front ? 1.0 : -1.0).xxxx;\n";
            for (int n = 0; n < 4; n++) if (colors >> n & 1) v += fmt("  float4 oC%d = float4(0, 0, 0, 0);\n", n); if (depth_out) v += "  float oDepth = 0;\n"; h += v; h += o;
            static const char *const FAIL[9] = { "", "true", ">=", "!=", ">", "<=", "==", "<", "" }; if (key.alpha == 1) h += "  discard;\n"; else if (key.alpha > 1 && key.alpha < 8 && (colors & 1)) h += fmt("  if (oC0.a %s alpha_ref.x) discard;\n", FAIL[key.alpha]);
            h += "  Out q;"; for (int n = 0; n < 4; n++) if (colors >> n & 1) h += fmt(" q.c%d = oC%d;", n, n); if (depth_out) h += " q.d = oDepth;"; h += " return q;\n}\n";
        } else {
            h += "struct In {"; for (int n = 0; n < info.ninputs; n++) h += fmt(" %s v%d : I%d_%d;", (key.ints >> 2 * n & 3) == 1 ? "uint4" : (key.ints >> 2 * n & 3) == 2 ? "int4" : "float4", info.in[n].reg, info.in[n].usage, info.in[n].index + 100); h += " };\nLink main(In u) {\n";
            for (int n = 0; n < info.ninputs; n++) h += fmt("  float4 v%d = float4(u.v%d);\n", info.in[n].reg, info.in[n].reg);
            bool seen[16] = {}; for (int n = 0; n < nouts; n++) if (!seen[outs[n].reg]) { seen[outs[n].reg] = true; h += fmt("  float4 o%d = float4(0, 0, 0, 0);\n", outs[n].reg); } h += v; h += o;
            h += "  Link q = (Link)0;\n"; for (int n = 0; n < nouts; n++) { std::string f = field(outs[n].usage, outs[n].index); if (outs[n].usage == 4) continue; if (f.empty()) { bad(fmt("vertex output usage %d.%d", outs[n].usage, outs[n].index)); continue; } h += fmt("  q.%s = o%d;\n", f.c_str(), outs[n].reg); }
            if (key.clip) h += "  q.clip = float4(dot(q.pos, plane[0]), dot(q.pos, plane[1]), dot(q.pos, plane[2]), dot(q.pos, plane[3])); q.clip2 = float2(dot(q.pos, plane[4]), dot(q.pos, plane[5]));\n"; h += "  q.pos.xy += half_pixel.xy * q.pos.w;\n  return q;\n}\n";
        }
        return h;
    }
};
