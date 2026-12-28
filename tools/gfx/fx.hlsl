// Picture filters for mods (source/runtime/native_fx.h, Lua table "fx"). Shader model 3, compiled ahead of time by tools/gfx/build.sh into source/runtime/native_fx_shaders.h.
// Every filter has up to eight numbers, p[0..7] = a.xyzw, b.xyzw. Written for this project.
sampler2D s0 : register(s0);    // the picture
sampler2D s1 : register(s1);    // the picture of the frame before, with its filters
float4 src : register(c0);      // 1/w, 1/h, w, h
float4 dst : register(c1);
float4 a : register(c2);
float4 b : register(c3);
float4 t : register(c4);        // seconds, 0, 0, 0

#define LUMA float3(0.299, 0.587, 0.114)
#define PIC(p) tex2Dlod(s0, float4(p, 0, 0)).rgb
#define OUT(c) return float4(c, 1)
#define FX(name) float4 fx_##name(float2 uv : TEXCOORD0) : COLOR

float inside(float2 p) { float2 q = step(0, p) * step(p, 1); return q.x * q.y; }

FX(invert) { OUT(lerp(PIC(uv), 1 - PIC(uv), a.x)); }

// turned by a.x (radians), a.y times as big, moved by a.zw, stretched by b.xy; b.z = 1: outside is black, else mirrored
FX(view)
{
    float asp = src.z * src.y, s = sin(a.x), c = cos(a.x);
    float2 p = (uv - 0.5) * float2(asp, 1);
    p = float2(p.x * c + p.y * s, p.y * c - p.x * s) / a.y / b.xy;
    p = p * float2(1 / asp, 1) + 0.5 + a.zw;
    float2 m = 1 - abs(1 - 2 * frac(p * 0.5));
    OUT(lerp(PIC(m), PIC(p) * inside(p), b.z));
}

// brightness a.w first, then times a.rgb, plus b.rgb; b.w = 1 full colors, 0 grey
FX(tint)
{
    float3 c = saturate(PIC(uv) * a.w); c = lerp(dot(c, LUMA), c, b.w);
    OUT(saturate(c * a.rgb + b.rgb));
}

// red and green out of the three colors (rows a, b); blue takes what is left
FX(mix) { float3 c = PIC(uv); OUT(saturate(float3(dot(c, a.xyz), dot(c, b.xyz), dot(c, 1 - a.xyz - b.xyz)))); }

FX(pixels) { float2 n = src.zw / max(a.x, 1); OUT(PIC((floor(uv * n) + 0.5) / n)); }

// each color moved: red by a.xy, green by a.zw, blue by b.xy (points)
FX(split) { OUT(float3(PIC(uv + a.xy * src.xy).r, PIC(uv + a.zw * src.xy).g, PIC(uv + b.xy * src.xy).b)); }

FX(vignette) { float2 p = (uv - 0.5) * 2; OUT(PIC(uv) * saturate(1 - a.x * smoothstep(a.y, a.y + 0.7, length(p)))); }

FX(waves) { float2 p = uv + float2(sin(uv.y * a.y + a.z) * a.x, sin(uv.x * a.y * 1.3 + a.z * 0.8) * a.x * 0.6); OUT(PIC(1 - abs(1 - abs(p)))); }

// columns run down, each at its own speed, a.x = how long
FX(melt) { float k = floor(uv.x * 160), r = frac(sin(k * 12.9898) * 43758.5453); OUT(PIC(float2(uv.x, frac(uv.y - a.x * (0.03 + 0.19 * r))))); }

// eight mirrored pieces, turned by a.x
FX(kaleidoscope)
{
    float asp = src.z * src.y; float2 p = (uv - 0.5) * float2(asp, 1);
    float r = length(p), w = atan2(p.y, p.x + 0.00001) + a.x, seg = 0.78539816;
    w = abs(frac(w / seg * 0.5) * 2 - 1) * seg - a.x;
    p = float2(cos(w), sin(w)) * r * float2(1 / asp, 1) + 0.5;
    OUT(PIC(1 - abs(1 - abs(p))));
}

FX(echo) { OUT(lerp(tex2Dlod(s1, float4(uv, 0, 0)).rgb, PIC(uv), a.x)); }

FX(lines) { OUT(PIC(uv) * (1 - a.z * step(0.5, frac(uv.y * a.y + a.x)))); }

FX(twice) { OUT(lerp(PIC(uv), PIC(1 - abs(1 - abs(uv + a.xy))), a.z)); }

FX(tiles) { float2 p = uv * a.x; OUT(PIC(1 - abs(1 - 2 * frac(p * 0.5)))); }

// cut in the middle: the upper half moved by a.x, the lower one the other way
FX(chop) { float2 p = float2(uv.x + (uv.y < 0.5 ? a.x : -a.x), uv.y); OUT(PIC(1 - abs(1 - abs(p)))); }

// a whirl: turned by a.x (radians) in the middle, not at all from a.y (1 = half the height) on
FX(whirl)
{
    float asp = src.z * src.y; float2 p = (uv - 0.5) * float2(asp, 1);
    float k = saturate(1 - length(p) * 2 / a.y), s = sin(a.x * k * k), c = cos(a.x * k * k);
    p = float2(p.x * c + p.y * s, p.y * c - p.x * s) * float2(1 / asp, 1) + 0.5; OUT(PIC(p));
}

// black bars: a.x of the height at the top and the bottom, a.y of the width at the sides
FX(bars) { float2 q = step(a.yx, uv) * step(uv, 1 - a.yx); OUT(PIC(uv) * q.x * q.y); }

// eyelids: a.x = 1 open, 0 closed
FX(eyelids) { float x = uv.x * 2 - 1, h = a.x * 0.62 * (1 - 0.35 * x * x); OUT(PIC(uv) * smoothstep(0, 0.03, h - abs(uv.y - 0.5))); }

// the whole picture small in the rectangle a (x, y, w, h), over itself or over black (b.x = 0)
FX(small)
{
    float2 p = (uv - a.xy) / a.zw, e = src.xy * 3 / a.zw;
    float in0 = inside(p), rim = inside((p + e) / (1 + 2 * e)) - in0;
    OUT(lerp(PIC(uv) * b.x * (1 - rim), PIC(p), in0));
}

// a bulge (a.x > 0) or a dent in the middle
FX(lens) { float2 p = uv - 0.5; float r = dot(p, p); OUT(PIC(1 - abs(1 - abs(0.5 + p * (1 - a.x * (0.5 - r)))))); }

// few colors, a.x steps each
FX(steps) { OUT(floor(PIC(uv) * a.x + 0.5) / a.x); }

// edges as if drawn on paper
FX(sketch)
{
    float n = dot(PIC(uv + float2(0, -src.y)), LUMA), s = dot(PIC(uv + float2(0, src.y)), LUMA), w = dot(PIC(uv + float2(-src.x, 0)), LUMA), e = dot(PIC(uv + float2(src.x, 0)), LUMA);
    float k = saturate(1 - 5 * (abs(n - s) + abs(w - e))); float3 c = PIC(uv);
    OUT(lerp(k * (0.75 + 0.25 * dot(c, LUMA)) * float3(1, 0.98, 0.93), c * k, a.x));
}
