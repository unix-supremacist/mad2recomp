/* MSAA, render scale, FXAA / TAA / FSR 1 and the "look" shaders for the native renderer.
 *
 * What the game draws every frame (MAD2_GFX_TRACE=<present number> prints it):
 *     shadow map (1024x1024 R32F)
 *     back buffer: clear, sky, clear depth, world, clear depth, HUD and menus (orthographic), Present
 * The world goes straight into the back buffer, so there is nothing to hook but the calls themselves. When any option is on, sky and world
 * are drawn into a target of our own instead (multisampled and/or another size). At the first orthographic draw after the last depth
 * clear, or at Present, that picture is put through the effects into the real back buffer, and the HUD follows there at full resolution,
 * untouched. The depth clear before the HUD is held back until then, because TAA needs the world's depth.
 *
 * Which draws are "world" comes from native_mirror.h (a perspective view-projection in the shader's transform slot).
 * Our own calls go straight to the driver (mad2_native_invoke), around the hooks and the state-dedupe cache; a state block puts the
 * game's state back, so neither has to know about them.
 *
 * Environment (the launcher sets these):
 *   MAD2_AA=msaa2|msaa4|msaa8|fxaa|taa      MAD2_RENDER_SCALE=0.5 .. 2   (below 1: FSR 1 upscaling; above 1: supersampling)
 *   MAD2_LOOK=1                             MAD2_SHARPEN=0 .. 1 (default 0.8 when upscaling, 0.35 with TAA)
 *   MAD2_LOOK_ARGS=bloom,outline,vibrance,vignette,contrast,gamma,saturation     MAD2_GFX_OFF=1 */
#ifndef MAD2_NATIVE_GFX_H
#define MAD2_NATIVE_GFX_H
#include "native_gfx_shaders.h"
#include <math.h>

#define GFX_INTZ 0x5a544e49u
enum { GFX_COPY, GFX_FXAA, GFX_TAA, GFX_EASU, GFX_RCAS, GFX_BRIGHT, GFX_BLUR, GFX_LOOK, GFX_DAY, GFX_NPS };
typedef struct { u32 tex, surf; int w, h; } GfxRT;

static struct {
    int init, on, failed;
    int day_cur; double day_from, day_last;         /* see GFX_DAY */
    int msaa, fxaa, taa, look, want_msaa; float scale, sharpen, la[7], want_scale; int up, up_drew;      /* up: Mad2Upscale.kind, see native_upscale.h; up_drew: its picture is the last one */
    u32 dev, bb, bbds; int w, h, rw, rh;             /* back buffer size, world size */
    u32 msrt, ds, dstex, fmt, block, made, vs, ps[GFX_NPS];      /* made: the device the programs belong to */
    GfxRT color, tmp[2], hist[2], q[3], day[2], out, full;
    /* what the game believes */
    u32 g_rt, g_ds; u32 vp[6]; s32 sc[4]; int have_sc;
    int world, redirected;                            /* world: this frame's sky/world part is not finished; redirected: our target is bound */
    int persp, persp_since_clear, held_clear; u32 clear_z;
    /* TAA */
    int have_hist, cur; unsigned frame; float jx, jy; double vpm[16], prev[16]; int have_vp, have_prev;
    int atest, a2c;
    unsigned long n_frames, n_late, n_none;
    int trace; u32 desc;
} mad2_gfx;

/* MAD2_TRACE_FX=1: every frame whose world was drawn without the effects, or with a part of it behind them */
static struct { int on, fx, before, behind, first2d; } mad2_fxt = { -1, 0, 0, 0, 0 };
static void gfx_fx_frame(void) {
    static int was = -1; static unsigned long since; int st = !(mad2_fxt.before + mad2_fxt.behind) ? 0 : !mad2_fxt.fx ? 1 : mad2_fxt.behind > 8 ? 2 : 3;
    if (st != was) { if (was >= 0) fprintf(stderr, "fx: %s for %lu frames up to %u; now %s (world draws before %d, behind %d, flat ones first %d)\n", was == 0 ? "2D" : was == 1 ? "NO EFFECTS" : was == 2 ? "PART WITHOUT" : "ok",
        mad2_native_presents - since, mad2_native_presents, st == 0 ? "2D" : st == 1 ? "NO EFFECTS" : st == 2 ? "PART WITHOUT" : "ok", mad2_fxt.before, mad2_fxt.behind, mad2_fxt.first2d); was = st; since = mad2_native_presents; }
    mad2_fxt.fx = mad2_fxt.before = mad2_fxt.behind = mad2_fxt.first2d = 0;
}
static u32 gfx_call(u32 obj, unsigned slot, unsigned n, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7, u32 a8) {
    u32 a[9] = { obj, a1, a2, a3, a4, a5, a6, a7, a8 };
    return mad2_native_invoke(rd32(rd32(obj) + slot * 4), a, n);
}
#define GFX1(o, s) gfx_call(o, s, 1, 0, 0, 0, 0, 0, 0, 0, 0)
#define GFX2(o, s, a) gfx_call(o, s, 2, (u32)(a), 0, 0, 0, 0, 0, 0, 0)
#define GFX3(o, s, a, b) gfx_call(o, s, 3, (u32)(a), (u32)(b), 0, 0, 0, 0, 0, 0)
#define GFX4(o, s, a, b, d) gfx_call(o, s, 4, (u32)(a), (u32)(b), (u32)(d), 0, 0, 0, 0, 0)
#define GFX5(o, s, a, b, d, e) gfx_call(o, s, 5, (u32)(a), (u32)(b), (u32)(d), (u32)(e), 0, 0, 0, 0)
#define GP(p) H2G(p)
static void gfx_release(u32 *o) { if (*o) GFX1(*o, 2); *o = 0; }
static void gfx_free_rt(GfxRT *r) { gfx_release(&r->surf); gfx_release(&r->tex); }

static void gfx_settings(void) {
    const char *e;
    mad2_gfx.init = 1; mad2_gfx.scale = 1;
    if (getenv("MAD2_GFX_OFF")) return;
    if ((e = getenv("MAD2_AA"))) {
        if (!strncmp(e, "msaa", 4)) mad2_gfx.msaa = atoi(e + 4);
        else if (!strcmp(e, "fxaa")) mad2_gfx.fxaa = 1;
        else if (!strcmp(e, "taa")) mad2_gfx.taa = 1;
        if (mad2_gfx.msaa < 2 || mad2_gfx.msaa > 16) mad2_gfx.msaa = 0;
    }
    if ((e = getenv("MAD2_UPSCALER")) && *e) { mad2_gfx.up = !strcmp(e, "fsr") ? 1 : !strcmp(e, "xess") ? 2 : !strcmp(e, "dlss") ? 3 : !strcmp(e, "copy") ? 9 : 0; if (mad2_gfx.up) mad2_gfx.taa = 1, mad2_gfx.msaa = mad2_gfx.fxaa = 0; }
    if ((e = getenv("MAD2_RENDER_SCALE")) && atof(e) >= 0.25 && atof(e) <= 3) mad2_gfx.scale = (float)atof(e);
    if (fabsf(mad2_gfx.scale - 1) < 0.01f) mad2_gfx.scale = 1;
    if (mad2_gfx.scale > 1) mad2_gfx.up = 0;
    mad2_gfx.look = (e = getenv("MAD2_LOOK")) && *e == '1';
    mad2_gfx.sharpen = (e = getenv("MAD2_SHARPEN")) ? (float)atof(e) : mad2_gfx.up ? 0.35f : mad2_gfx.scale < 1 ? 0.8f : mad2_gfx.taa ? 0.35f : 0;
    static const float def[7] = { 0.35f, 1.5f, 0.24f, 0.4f, 0.38f, 1.14f, 1.05f };
    memcpy(mad2_gfx.la, def, sizeof def);
    if ((e = getenv("MAD2_LOOK_ARGS"))) for (int i = 0; i < 7 && *e; i++) { char *q; float v = strtof(e, &q); if (q != e) mad2_gfx.la[i] = v; e = *q ? q + 1 : q; }
    mad2_gfx.on = mad2_gfx.msaa || mad2_gfx.fxaa || mad2_gfx.taa || mad2_gfx.look || mad2_gfx.scale != 1 || mad2_gfx.sharpen > 0;
    if (mad2_gfx.on) fprintf(stderr, "mad2-gfx: msaa=%d fxaa=%d taa=%d scale=%.2f look=%d sharpen=%.2f\n", mad2_gfx.msaa, mad2_gfx.fxaa, mad2_gfx.taa,
                             mad2_gfx.scale, mad2_gfx.look, mad2_gfx.sharpen);
}

static int gfx_make_rt_as(GfxRT *r, int w, int h, u32 format) {
    r->w = w; r->h = h;
    u32 rv = gfx_call(mad2_gfx.dev, 23, 9, (u32)w, (u32)h, 1, 1 /* RENDERTARGET */, format, 0, GP(&r->tex), 0);
    return rv || GFX3(r->tex, 18, 0, GP(&r->surf)) ? -1 : 0;
}

static void gfx_free_rt(GfxRT *r);
#include "native_motion.h"
static int gfx_make_rt(GfxRT *r, int w, int h) { return gfx_make_rt_as(r, w, h, 21 /* A8R8G8B8 */); }

/* Does the last pass arrive in the back buffer? On one Windows PC (2026-12-27) it did not, while plain copies did: the world stood still under the menus. So on a few pictures after the start the back buffer gets a colour
 * first and is read back, small, afterwards. When nothing arrived twice, the world is only copied from then on (no effects). MAD2_GFX_TESTDROP=1 leaves the passes out, to try this. */
static struct { u32 rt, mem; int seen, bad, plain, drop; } gfx_st;
static int gfx_arrived(void) {      /* of 256 points; -1 = cannot tell */
    u32 d = mad2_gfx.dev; struct { s32 pitch; u32 bits; } l = { 0, 0 }; int n = 0;
    if (!gfx_st.rt && gfx_call(d, 28, 9, 16, 16, mad2_gfx.fmt, 0, 0, 0, GP(&gfx_st.rt), 0)) return -1;
    if (!gfx_st.mem && gfx_call(d, 36, 7, 16, 16, mad2_gfx.fmt, 2 /* SYSTEMMEM */, GP(&gfx_st.mem), 0, 0, 0)) return -1;
    if (gfx_call(d, 34, 6, mad2_gfx.bb, 0, gfx_st.rt, 0, 1, 0, 0, 0) || GFX3(d, 32, gfx_st.rt, gfx_st.mem) || GFX4(gfx_st.mem, 13, GP(&l), 0, 0x10) || !l.bits) return -1;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) n += (*(u32 *)(G2H(l.bits) + y * l.pitch + 4 * x) & 0xffffffu) != 0xff00ffu;
    GFX1(gfx_st.mem, 14); return n;
}
static void co_say(void) {
    double *m = mad2_cost.ms, n = mad2_cost.pics ? mad2_cost.pics : 1; mad2_cost.state = 0;
    fprintf(stderr, "mad2-cost: the graphics card needs %.1f ms for a picture: shadows %.1f, world %.1f, effects %.1f, displays %.1f (world %dx%d, multisampling %d, shadow map %u)\n", (m[0] + m[1] + m[2] + m[3]) / n, m[CO_SHADOW] / n, m[CO_WORLD] / n,
            m[CO_EFFECTS] / n, m[CO_FLAT] / n, mad2_gfx.rw, mad2_gfx.rh, mad2_gfx.msaa, mad2_shadow_res());
}
/* the graphics card, for the log: right after the device is made, so also when nothing else works */
static void gfx_card(u32 dev) {
    static u32 id[300], caps[80]; u32 d3d = 0; if (!GFX2(dev, 7, GP(caps))) fprintf(stderr, "mad2-gfx: shader model %u.%u, programs up to %u slots (vertex %u), textures up to %u\n", caps[51] >> 8 & 255, caps[51] & 255, caps[75], caps[74], caps[22]);
    if (GFX2(dev, 6, GP(&d3d)) || !d3d) return;
    if (!gfx_call(d3d, 5, 4, 0, 0, GP(id), 0, 0, 0, 0, 0)) fprintf(stderr, "mad2-gfx: graphics card %.200s (%04x:%04x), driver %u.%u.%u.%u\n", (const char *)id + 512, id[266], id[267], id[265] >> 16, id[265] & 0xffff, id[264] >> 16, id[264] & 0xffff);
    GFX1(d3d, 2);
}
static void gfx_drop(void) {
    mo_drop();
    gfx_release(&gfx_st.rt); gfx_release(&gfx_st.mem); gfx_st.seen = gfx_st.bad = 0;
    gfx_release(&mad2_gfx.msrt); gfx_release(&mad2_gfx.ds); gfx_release(&mad2_gfx.dstex); gfx_release(&mad2_gfx.block);
    gfx_free_rt(&mad2_gfx.color); gfx_free_rt(&mad2_gfx.out); gfx_free_rt(&mad2_gfx.full); mad2_gfx.up_drew = 0;
    for (int i = 0; i < 2; i++) { gfx_free_rt(&mad2_gfx.tmp[i]); gfx_free_rt(&mad2_gfx.hist[i]); }
    for (int i = 0; i < 3; i++) gfx_free_rt(&mad2_gfx.q[i]);
    gfx_free_rt(&mad2_gfx.day[0]); gfx_free_rt(&mad2_gfx.day[1]); mad2_gfx.day_from = 0;
    mad2_gfx.bb = 0; mad2_gfx.redirected = mad2_gfx.world = 0; mad2_gfx.have_hist = 0;
}

/* The programs, once for a device. One the driver refuses costs only the effect that needs it (up to rc7 the first refused one took all later ones with it, and the world stayed black on Windows). */
static void gfx_programs(u32 dev) {
    static const struct { const char *name; const unsigned *code; } p[GFX_NPS] = { { "copy", mad2_gfx_ps_copy }, { "fxaa", mad2_gfx_ps_fxaa }, { "taa", mad2_gfx_ps_taa }, { "easu", mad2_gfx_ps_easu }, { "rcas", mad2_gfx_ps_rcas },
        { "bright", mad2_gfx_ps_bright }, { "blur", mad2_gfx_ps_blur }, { "look", mad2_gfx_ps_look }, { "day", mad2_gfx_ps_day } };
    if (mad2_gfx.made == dev) return;
    mad2_gfx.made = dev; mad2_gfx.vs = sm3_make(dev, mad2_gfx_vs_main, "vs"); const u32 *ps = mad2_gfx.ps;
    for (int i = 0; i < GFX_NPS; i++) mad2_gfx.ps[i] = mad2_gfx.vs ? sm3_make(dev, p[i].code, p[i].name) : 0;
    if (!ps[GFX_COPY]) { gfx_st.plain = 1; mad2_gfx.fxaa = mad2_gfx.taa = mad2_gfx.look = 0; mad2_gfx.sharpen = 0; fprintf(stderr, "mad2-gfx: no picture effects with this graphics driver\n"); }
    if (mad2_gfx.look && !(ps[GFX_BRIGHT] && ps[GFX_BLUR] && ps[GFX_LOOK] && ps[GFX_DAY])) { mad2_gfx.look = 0; fprintf(stderr, "mad2-gfx: Shaders are off with this graphics driver\n"); }
    if (mad2_gfx.taa && !ps[GFX_TAA]) { mad2_gfx.taa = 0; mad2_gfx.fxaa = 1; fprintf(stderr, "mad2-gfx: FXAA instead of TAA with this graphics driver\n"); }
    if (mad2_gfx.fxaa && !ps[GFX_FXAA]) mad2_gfx.fxaa = 0;
    if (!ps[GFX_RCAS]) mad2_gfx.sharpen = 0;
}
static u32 *gfx_descbuf(u32 surf) { static u32 d[16]; return GFX2(surf, 12, GP(d)) ? NULL : d; }

static int gfx_create(u32 dev) {
    u32 bb = 0, ds = 0, *d;
    mad2_gfx.dev = dev; gfx_programs(dev);
    if (gfx_call(dev, 18, 5, 0, 0, 0, GP(&bb), 0, 0, 0, 0) || !bb) return -1;
    GFX1(bb, 2); mad2_gfx.bb = bb;                    /* the swap chain keeps it alive */
    if (!(d = gfx_descbuf(bb))) return -1;
    mad2_gfx.fmt = d[0]; mad2_gfx.w = (int)d[6]; mad2_gfx.h = (int)d[7];
    if (!GFX2(dev, 40, GP(&ds)) && ds) { GFX1(ds, 2); mad2_gfx.bbds = ds; }
    mad2_gfx.rw = (int)(mad2_gfx.w * mad2_gfx.scale + 0.5f); mad2_gfx.rh = (int)(mad2_gfx.h * mad2_gfx.scale + 0.5f);
    int rw = mad2_gfx.rw, rh = mad2_gfx.rh;
    if (gfx_make_rt(&mad2_gfx.color, rw, rh) || gfx_make_rt(&mad2_gfx.tmp[0], rw, rh) || gfx_make_rt(&mad2_gfx.tmp[1], rw, rh)) return -1;
    if (mad2_gfx.msaa) {
        while (mad2_gfx.msaa > 1) {                   /* the driver may not have as many samples: take the next lower number */
            u32 rv = gfx_call(dev, 28, 9, (u32)rw, (u32)rh, 21, (u32)mad2_gfx.msaa, 0, 0, GP(&mad2_gfx.msrt), 0);
            if (!rv) rv = gfx_call(dev, 29, 9, (u32)rw, (u32)rh, 75 /* D24S8 */, (u32)mad2_gfx.msaa, 0, 0, GP(&mad2_gfx.ds), 0);
            if (!rv) break;
            gfx_release(&mad2_gfx.msrt); gfx_release(&mad2_gfx.ds); mad2_gfx.msaa /= 2;
        }
        if (mad2_gfx.msaa < 2) mad2_gfx.msaa = 0;
        fprintf(stderr, "mad2-gfx: multisampling %dx\n", mad2_gfx.msaa);
    }
    if (mad2_gfx.taa) {
        if (gfx_call(dev, 23, 9, (u32)rw, (u32)rh, 1, 2 /* DEPTHSTENCIL */, GFX_INTZ, 0, GP(&mad2_gfx.dstex), 0) || GFX3(mad2_gfx.dstex, 18, 0, GP(&mad2_gfx.ds))) {
            fprintf(stderr, "mad2-gfx: no readable depth, TAA is off\n"); gfx_release(&mad2_gfx.dstex); mad2_gfx.taa = 0; mad2_gfx.fxaa = 1;
        } else if (gfx_make_rt(&mad2_gfx.hist[0], rw, rh) || gfx_make_rt(&mad2_gfx.hist[1], rw, rh)) return -1;
    }
    if (!mad2_gfx.ds && gfx_call(dev, 29, 9, (u32)rw, (u32)rh, 75, 0, 0, 0, GP(&mad2_gfx.ds), 0)) return -1;
    if (mad2_gfx.look) for (int i = 0; i < 3; i++) if (gfx_make_rt(&mad2_gfx.q[i], (rw + 3) / 4, (rh + 3) / 4)) return -1;
    if (mad2_gfx.look && (gfx_make_rt_as(&mad2_gfx.day[0], 1, 1, 113 /* A16B16G16R16F */) || gfx_make_rt_as(&mad2_gfx.day[1], 1, 1, 113))) return -1;
    if ((mad2_gfx.scale != 1 || mad2_gfx.up) && gfx_make_rt(&mad2_gfx.out, mad2_gfx.w, mad2_gfx.h)) return -1;
    if (mad2_gfx.up && gfx_make_rt(&mad2_gfx.full, mad2_gfx.w, mad2_gfx.h)) return -1;
    if (GFX3(dev, 59, 1 /* D3DSBT_ALL */, GP(&mad2_gfx.block))) return -1;
    fprintf(stderr, "mad2-gfx: world %dx%d -> %dx%d\n", rw, rh, mad2_gfx.w, mad2_gfx.h); { const char *e = getenv("MAD2_GFX_TESTDROP"); gfx_st.drop = e && *e == '1'; }
    return 0;
}

/* ---- passes -------------------------------------------------------------------------------------------------------- */
static void gfx_ps_const(unsigned reg, const float *v, unsigned n) { GFX4(mad2_gfx.dev, 109, reg, GP(v), n); }
static void gfx_state(void) {
    u32 d = mad2_gfx.dev;
    static const u32 rs[][2] = { {7, 0}, {14, 0}, {15, 0}, {22, 1}, {27, 0}, {28, 0}, {52, 0}, {168, 15}, {174, 0}, {194, 0}, {161, 1}, {206, 0}, {8, 3 /* solid */}, {152, 0 /* clip planes */}, {162, 0xffffffffu /* samples */} };
    for (unsigned i = 0; i < sizeof rs / sizeof *rs; i++) GFX3(d, 57, rs[i][0], rs[i][1]);
    for (u32 s = 0; s < 4; s++) {
        u32 filter = s >= 2 ? 1 : 2;
        GFX4(d, 69, s, 1, 3); GFX4(d, 69, s, 2, 3);
        GFX4(d, 69, s, 5, filter); GFX4(d, 69, s, 6, filter); GFX4(d, 69, s, 7, 0); GFX4(d, 69, s, 11, 0);
    }
    GFX2(d, 89, 0x102 /* XYZ | TEX1 */); GFX2(d, 92, mad2_gfx.vs);
}
static void gfx_pass(int ps, u32 tex, int sw, int sh, u32 target, int tw, int th) {
    u32 d = mad2_gfx.dev;
    float s[4] = { 1.f / sw, 1.f / sh, (float)sw, (float)sh }, t[4] = { 1.f / tw, 1.f / th, (float)tw, (float)th };
    static float q[4][5] = { { -1, 1, 0, 0, 0 }, { 1, 1, 0, 1, 0 }, { -1, -1, 0, 0, 1 }, { 1, -1, 0, 1, 1 } };
    GFX3(d, 37, 0, target);
    GFX3(d, 65, 0, tex); GFX2(d, 107, mad2_gfx.ps[ps]);
    GFX4(d, 94, 1, GP(t), 1); gfx_ps_const(0, s, 1); gfx_ps_const(1, t, 1);
    gfx_call(d, 83, 5, 5 /* TRIANGLESTRIP */, 2, GP(q), 20, 0, 0, 0, 0);
}

static int gfx_invert(const double m[16], double inv[16]) {
    double a[4][8];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { a[i][j] = m[i * 4 + j]; a[i][4 + j] = i == j; }
    for (int i = 0; i < 4; i++) {
        int p = i; for (int r = i + 1; r < 4; r++) if (fabs(a[r][i]) > fabs(a[p][i])) p = r;
        if (fabs(a[p][i]) < 1e-12) return 0;
        for (int j = 0; j < 8; j++) { double t = a[i][j]; a[i][j] = a[p][j]; a[p][j] = t; }
        double s = 1 / a[i][i]; for (int j = 0; j < 8; j++) a[i][j] *= s;
        for (int r = 0; r < 4; r++) if (r != i) { double f = a[r][i]; for (int j = 0; j < 8; j++) a[r][j] -= f * a[i][j]; }
    }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) inv[i * 4 + j] = a[i][4 + j];
    return 1;
}

static float gfx_halton(unsigned i, unsigned b) { float f = 1, r = 0; for (; i; i /= b) { f /= b; r += f * (i % b); } return r; }
static void gfx_next_jitter(void) {
    mad2_gfx.frame++;
    if (!mad2_gfx.taa) return;
    unsigned n = 8; if (mad2_gfx.up) { float s = (float)mad2_gfx.w / mad2_gfx.rw; n = (unsigned)(8 * s * s + .5f); }
    unsigned i = mad2_gfx.frame % n + 1;
    mad2_gfx.jx = (gfx_halton(i, 2) - 0.5f) * 2 / mad2_gfx.rw; mad2_gfx.jy = (gfx_halton(i, 3) - 0.5f) * 2 / mad2_gfx.rh;
    if (mad2_gfx.up == 9) mad2_gfx.jx = mad2_gfx.jy = 0;      /* the copy test: has to be the plain picture */
}

/* our target -> back buffer. effects = 0 only copies (the game reads the back buffer in the middle of the world). */
static void gfx_leaf_edges(int on);
/* The look belongs to quality High, as in the launcher: who takes a lower one in the game's video options wants a faster game. The level was loaded with this quality (0..2, System::_videoQuality). */
static int gfx_look(void) {
    static unsigned loads; static int q = 2; if (!mad2_gfx.look) return 0;
    if (!mad2_cv_loads || loads != (unsigned)mad2_cv_loads) { int n = (int)rd32(0x4a0a2768u); if (n != q) fprintf(stderr, "mad2-gfx: quality %d, Shaders %s\n", n, n == 2 ? "on" : "off"); q = n; loads = (unsigned)mad2_cv_loads; }
    return q == 2;
}
#include "native_upscale.h"
static void gfx_resolve(int effects) {
    u32 d = mad2_gfx.dev; int rw = mad2_gfx.rw, rh = mad2_gfx.rh;
    if (mad2_gfx.msrt) gfx_call(d, 34, 6, mad2_gfx.msrt, 0, mad2_gfx.color.surf, 0, 1, 0, 0, 0);
    if (!effects) { gfx_call(d, 34, 6, mad2_gfx.color.surf, 0, mad2_gfx.bb, 0, 2, 0, 0, 0); return; }
    if (gfx_st.drop) return;
    gfx_leaf_edges(0);                                /* the passes below have no coverage of their own (DXVK looks after that itself, other Direct3D may not) */
    GFX1(mad2_gfx.block, 4);                          /* Capture */
    GFX2(d, 39, 0);
    gfx_state();
    u32 cur = mad2_gfx.color.tex; int t = 0;
    int down = mad2_gfx.scale > 1, up = mad2_gfx.scale < 1, sharp = mad2_gfx.sharpen > 0;
    /* the last pass of all writes the back buffer: count them */
    int look = gfx_look(), left = mad2_gfx.fxaa + mad2_gfx.taa + look + (up || down) + sharp;
#define NEXT(ps_, sw_, sh_, full_) do { int last = --left <= 0; GfxRT *o_ = (full_) ? &mad2_gfx.out : &mad2_gfx.tmp[t ^= 1]; \
        gfx_pass(ps_, cur, sw_, sh_, last ? mad2_gfx.bb : o_->surf, last ? mad2_gfx.w : o_->w, last ? mad2_gfx.h : o_->h); cur = last ? 0 : o_->tex; } while (0)
    if (left == 0) { left = 1; NEXT(GFX_COPY, rw, rh, 0); }
    if (mad2_gfx.fxaa) NEXT(GFX_FXAA, rw, rh, 0);
    if (mad2_gfx.taa) {
        GfxRT *now = &mad2_gfx.hist[mad2_gfx.cur], *old = &mad2_gfx.hist[!mad2_gfx.cur];
        double inv[16]; float m[16]; int ok = (mad2_gfx.have_hist || mad2_gfx.up_drew) && mad2_gfx.have_prev && mad2_gfx.have_vp && mo.cam == mo.waswas /* else one is the sky's */ && gfx_invert(mad2_gfx.vpm, inv);
        memset(m, 0, sizeof m); m[0] = m[5] = m[10] = m[15] = 1;
        if (ok) for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) {     /* HLSL mul(v, M), column-major registers */
            double s = 0; for (int j = 0; j < 4; j++) s += inv[r * 4 + j] * mad2_gfx.prev[j * 4 + k];
            m[k * 4 + r] = (float)s;
        }
        int motion = ok && mo_draw(); if (motion) gfx_state();
        float k0[4] = { mad2_gfx.jx * 0.5f, -mad2_gfx.jy * 0.5f, ok ? 1.f : 0.f, motion ? 1.f : 0.f };
        gfx_ps_const(2, k0, 1); gfx_ps_const(4, m, 4);
        int upped = mad2_gfx.up && up_draw(m, ok, motion ? mo.rt.tex : 0); if (upped) gfx_state();
        if (upped) { cur = mad2_gfx.full.tex; rw = mad2_gfx.w; rh = mad2_gfx.h; left -= 1 + (up || down); up = down = 0; }
        else { GFX3(d, 65, 1, old->tex); GFX3(d, 65, 2, mad2_gfx.dstex); GFX3(d, 65, 3, motion ? mo.rt.tex : 0);
            gfx_pass(GFX_TAA, cur, rw, rh, now->surf, rw, rh); cur = now->tex; left--; }
        if (mo.view && (motion || mo.view == 2) && mo_programs(d) && mo.ps_view && mo.ps_err) { u32 keep = mad2_gfx.ps[GFX_COPY]; mad2_gfx.ps[GFX_COPY] = mo.view == 2 ? mo.ps_err : mo.ps_view; GFX3(d, 65, 1, old->tex); gfx_pass(GFX_COPY, mad2_gfx.color.tex, rw, rh, mad2_gfx.tmp[0].surf, rw, rh); mad2_gfx.ps[GFX_COPY] = keep; cur = mad2_gfx.tmp[0].tex; }
        GFX3(d, 65, 2, 0); GFX3(d, 65, 3, 0); mo_done();
        mad2_gfx.cur ^= 1; mad2_gfx.have_hist = !upped; mad2_gfx.up_drew = upped; memcpy(mad2_gfx.prev, mad2_gfx.vpm, sizeof mad2_gfx.prev); mad2_gfx.have_prev = mad2_gfx.have_vp;
        if (left <= 0) { left = 1; NEXT(GFX_COPY, rw, rh, 0); }
    }
    if (look) {
        GfxRT *q = mad2_gfx.q; float k[4] = { 2.3f, 0, 0, 0 };
        gfx_ps_const(2, k, 1); GFX3(d, 65, 1, 0); gfx_pass(GFX_BRIGHT, cur, rw, rh, q[0].surf, q[0].w, q[0].h);
        for (int i = 0; i < 3; i++) {
            float s = i == 0 ? 1.f : i == 1 ? 2.2f : 4.5f, a[4] = { s / q[0].w, 0, 0, 0 }, b[4] = { 0, s / q[0].h, 0, 0 };
            gfx_ps_const(2, a, 1); gfx_pass(GFX_BLUR, q[0].tex, q[0].w, q[0].h, q[1].surf, q[1].w, q[1].h);
            gfx_ps_const(2, b, 1); gfx_pass(GFX_BLUR, q[1].tex, q[0].w, q[0].h, q[0].surf, q[0].w, q[0].h);
        }
        {   /* day or cave: known quickly in a new place (after half a second without a world: loading), then it changes over 20 seconds, too slowly to be seen */
            struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); double now = ts.tv_sec + ts.tv_nsec * 1e-9, dt = now - mad2_gfx.day_last;
            int fresh = !mad2_gfx.day_from || dt > .5; if (fresh) mad2_gfx.day_from = now;
            float a[4] = { fresh ? 1.f : now - mad2_gfx.day_from < 3 ? .05f : (float)(dt / 20), 0, 0, 0 }; mad2_gfx.day_last = now;
            GfxRT *old = &mad2_gfx.day[mad2_gfx.day_cur], *to = &mad2_gfx.day[mad2_gfx.day_cur ^= 1];
            gfx_ps_const(2, a, 1); GFX3(d, 65, 1, old->tex); gfx_pass(GFX_DAY, q[0].tex, q[0].w, q[0].h, to->surf, 1, 1); GFX3(d, 65, 2, to->tex);
        }
        gfx_ps_const(2, mad2_gfx.la, 1); float k1[4] = { mad2_gfx.la[4], mad2_gfx.la[5], mad2_gfx.la[6], 0 }; gfx_ps_const(3, k1, 1);
        GFX3(d, 65, 1, q[0].tex); NEXT(GFX_LOOK, rw, rh, rw != mad2_gfx.rw); GFX3(d, 65, 1, 0); GFX3(d, 65, 2, 0);
    }
    if (up) NEXT(mad2_gfx.ps[GFX_EASU] ? GFX_EASU : GFX_COPY, rw, rh, 1); else if (down) NEXT(GFX_COPY, rw, rh, 1);
    if (sharp) { float k[4] = { mad2_gfx.sharpen, 0, 0, 0 }; gfx_ps_const(2, k, 1); NEXT(GFX_RCAS, up || down ? mad2_gfx.w : rw, up || down ? mad2_gfx.h : rh, 0); }
#undef NEXT
    GFX3(d, 65, 0, 0);
    GFX1(mad2_gfx.block, 5);                          /* Apply */
}

static void gfx_set_vp(int scaled) {
    u32 v[6]; memcpy(v, mad2_gfx.vp, sizeof v);
    if (scaled && mad2_gfx.scale != 1) {
        u32 x1 = v[0] + v[2], y1 = v[1] + v[3];
        v[0] = (u32)(v[0] * mad2_gfx.scale); v[1] = (u32)(v[1] * mad2_gfx.scale);
        v[2] = (u32)(x1 * mad2_gfx.scale + 0.5f) - v[0]; v[3] = (u32)(y1 * mad2_gfx.scale + 0.5f) - v[1];
        if (v[0] + v[2] > (u32)mad2_gfx.rw) v[2] = (u32)mad2_gfx.rw - v[0];
        if (v[1] + v[3] > (u32)mad2_gfx.rh) v[3] = (u32)mad2_gfx.rh - v[1];
    }
    GFX2(mad2_gfx.dev, 47, GP(v));
    if (mad2_gfx.have_sc) {                           /* SetRenderTarget resets the scissor rectangle too */
        s32 r[4]; float s = scaled ? mad2_gfx.scale : 1;
        for (int i = 0; i < 4; i++) r[i] = (s32)(mad2_gfx.sc[i] * s + 0.5f);
        GFX2(mad2_gfx.dev, 75, GP(r));
    }
}
static void gfx_default_vp(void) { union { float f; u32 u; } one = { .f = 1 }; u32 v[6] = { 0, 0, (u32)mad2_gfx.w, (u32)mad2_gfx.h, 0, one.u }; memcpy(mad2_gfx.vp, v, sizeof v); }

/* Alpha to coverage while alpha-tested things (leaves, grass, fences) are drawn, so multisampling smooths their edges too. */
static void gfx_leaf_edges(int on) {
    if (!mad2_gfx.msrt || on == mad2_gfx.a2c) return;
    mad2_gfx.a2c = on; GFX3(mad2_gfx.dev, 57, 154 /* D3DRS_POINTSIZE */, on ? 0x314d3241u /* A2M1 */ : 0x304d3241u /* A2M0 */);
}
static void gfx_bind(int ours) {
    u32 d = mad2_gfx.dev;
    GFX3(d, 37, 0, ours ? (mad2_gfx.msrt ? mad2_gfx.msrt : mad2_gfx.color.surf) : mad2_gfx.g_rt);
    GFX2(d, 39, ours ? (mad2_gfx.g_ds ? mad2_gfx.ds : 0) : mad2_gfx.g_ds);
    gfx_leaf_edges(ours && mad2_gfx.atest);
    mad2_gfx.redirected = ours;
    gfx_set_vp(ours);
}

static void gfx_show(int effects) {
    if (!effects || gfx_st.plain) { gfx_resolve(0); return; }
    int k = ++gfx_st.seen, test = k == 10 || k == 40 || k == 200; if (test) GFX4(mad2_gfx.dev, 35, mad2_gfx.bb, 0, 0xffff00ffu);
    gfx_resolve(1); if (!test) return;
    int n = gfx_arrived(); fprintf(stderr, "mad2-gfx: check %d: %d of 256 points of the finished picture arrived\n", k, n);
    if (n) { gfx_st.bad = 0; return; }
    gfx_resolve(0); if (++gfx_st.bad >= 2) { gfx_st.plain = 1; fprintf(stderr, "mad2-gfx: the effects do not reach the screen with this graphics driver, they are left out\n"); }
}

/* The world is complete: show it, and let the HUD go into the real back buffer. */
static void gfx_finish(int effects) {
    if (!mad2_gfx.world) return;
    mad2_fxt.fx |= effects;
    u32 d = mad2_gfx.dev; int held = mad2_gfx.held_clear, was = mad2_gfx.redirected;
    mad2_gfx.world = 0; mad2_gfx.held_clear = 0;
    co_mark(CO_EFFECTS); gfx_show(effects); co_mark(CO_FLAT);
    if (!was) { GFX3(d, 37, 0, mad2_gfx.g_rt); GFX2(d, 39, mad2_gfx.g_ds); gfx_set_vp(0); return; }
    gfx_bind(0);
    if (mad2_gfx.g_ds) { u32 v[6]; memcpy(v, mad2_gfx.vp, sizeof v); gfx_default_vp(); gfx_set_vp(0); memcpy(mad2_gfx.vp, v, sizeof v);
        gfx_call(d, 43, 7, 0, 0, 2 /* depth */, 0, held ? mad2_gfx.clear_z : 0x3f800000u, 0, 0, 0); gfx_set_vp(0); }
}
static void gfx_run_held_clear(void) {
    if (!mad2_gfx.held_clear) return;
    mad2_gfx.held_clear = 0; mad2_gfx.persp_since_clear = 0;
    gfx_call(mad2_gfx.dev, 43, 7, 0, 0, 2, 0, mad2_gfx.clear_z, 0, 0, 0);
}

/* ---- debugging ------------------------------------------------------------------------------------------------------- */
static void gfx_desc(u32 surf, char *out, size_t n) {
    u32 *d = surf ? gfx_descbuf(surf) : NULL; char f[5] = {0};
    if (!d) { snprintf(out, n, "none"); return; }
    if (d[0] > 1000) memcpy(f, &d[0], 4); else snprintf(f, 5, "%u", d[0]);
    snprintf(out, n, "%08x %ux%u fmt=%s ms=%u", surf, d[6], d[7], f, d[4]);
}
static void gfx_trace(int kind, unsigned slot, u32 *args) {
    static unsigned np, no; char b[128], b2[128];
    static u32 rs[256]; static unsigned nat, nbl;
    if (kind == 1 && slot == 57 && args[1] < 256) rs[args[1]] = args[2];
    if (kind == 1 && slot >= 81 && slot <= 84 && (int)mad2_native_presents == mad2_gfx.trace) { nat += rs[15] != 0; nbl += rs[27] != 0; }
    { static unsigned cu[4][3]; if (kind == 1 && slot >= 81 && slot <= 84 && (int)mad2_native_presents == mad2_gfx.trace) cu[rs[22] & 3][rs[27] ? 2 : rs[15] ? 1 : 0]++;
      if (kind == 1 && slot == 17 && (int)mad2_native_presents == mad2_gfx.trace) for (int i = 1; i < 4; i++) fprintf(stderr, "gfx: cull mode %d (1 none, 2 clockwise, 3 the other): %u solid, %u with holes, %u blended draws\n", i, cu[i][0], cu[i][1], cu[i][2]); }
    if (kind == 1 && slot == 17 && (int)mad2_native_presents == mad2_gfx.trace) fprintf(stderr, "gfx: %u draws alpha-tested (func %u ref %u), %u blended\n", nat, rs[25], rs[24], nbl);
    if (kind != 1 || (int)mad2_native_presents != mad2_gfx.trace) return;
    if (slot >= 81 && slot <= 84) { if (mad2_mirror_effective_persp()) np++; else no++; return; }
    if (slot != 37 && slot != 39 && slot != 34 && slot != 43 && slot != 17 && slot != 47 && slot != 41 && slot != 42 && slot != 32 && slot != 18) return;
    if (np || no) { fprintf(stderr, "gfx:   draws perspective=%u other=%u\n", np, no); np = no = 0; }
    switch (slot) {
    case 37: gfx_desc(args[2], b, sizeof b); if (args[1] == 0) fprintf(stderr, "gfx: SetRenderTarget %s\n", b); break;
    case 39: gfx_desc(args[1], b, sizeof b); fprintf(stderr, "gfx: SetDepthStencil %s\n", b); break;
    case 34: gfx_desc(args[1], b, sizeof b); gfx_desc(args[3], b2, sizeof b2); fprintf(stderr, "gfx: StretchRect %s -> %s\n", b, b2); break;
    case 43: fprintf(stderr, "gfx: Clear flags=%x color=%08x\n", args[3], args[4]); break;
    case 47: fprintf(stderr, "gfx: Viewport %u,%u %ux%u\n", rd32(args[1]), rd32(args[1] + 4), rd32(args[1] + 8), rd32(args[1] + 12)); break;
    default: fprintf(stderr, "gfx: %s\n", slot == 41 ? "BeginScene" : slot == 42 ? "EndScene" : slot == 17 ? "Present" : slot == 18 ? "GetBackBuffer" : "GetRenderTargetData"); break;
    }
}

#include "native_cave.h"

/* ---- the hook: before every device call, after the mirror's. Returns 1 when the call must not be made (result D3D_OK). ---- */
static int mp_hidden(unsigned slot, const u32 *args);                            /* native_mad1level.h */
static void mad2_mp_hook(int kind, unsigned slot, u32 self, u32 *args);          /* native_mad1play.h */
static int mad2_no2d;                                  /* 1 = the game's own displays (everything flat after the world, in the back buffer) are left out: a scene of the first game is on */
static int mad2_drop2d(unsigned slot, const u32 *args) {
    static u32 rt, bb; static int seen;
    if (slot == 37) { if (!args[1]) rt = args[2]; } else if (slot == 17) { bb = rt; seen = 0; }
    else if (slot >= 81 && slot <= 84 && mad2_no2d && rt == bb) { if (mad2_mirror_effective_persp()) seen = 1; else return seen; }
    return 0;
}
static int gfx_testfail;      /* MAD2_GFX_TESTFAIL=n: the first n tries to set up fail; -n: the first n after a Reset */
static int mad2_gfx_hook(XCtx *c, int kind, unsigned slot, u32 self, u32 *args) {
    (void)c; mad2_mp_hook(kind, slot, self, args);
    if (!mad2_gfx.init) { gfx_settings(); mad2_gfx.want_msaa = mad2_gfx.msaa; mad2_gfx.want_scale = mad2_gfx.scale; const char *e = getenv("MAD2_GFX_TESTFAIL"); gfx_testfail = e ? atoi(e) : 0; e = getenv("MAD2_GFX_TRACE"); mad2_gfx.trace = e ? atoi(e) : -1; mad2_dq.plain = mad2_gfx.trace < 0; }
    if (mad2_gfx.trace >= 0) gfx_trace(kind, slot, args);
    if (kind == 1 && mad2_drop2d(slot, args)) return 1;
    if (kind == 1 && mp_hidden(slot, args)) return 1;
    mad2_cave_hook(kind, slot, self, args);
    if (!mad2_gfx.on) return 0;
    if (kind == 1 && slot == 16) {                    /* Reset: nothing of ours may be left, and the player's own settings get a new chance */
        gfx_drop(); co_forget(); mad2_gfx.msaa = mad2_gfx.want_msaa; mad2_gfx.scale = mad2_gfx.want_scale; mad2_gfx.failed = 0; if (gfx_testfail < 0) gfx_testfail = -gfx_testfail; return 0;
    }
    if (mad2_gfx.failed) return 0;
    if (kind == 2 && (slot == 13 || slot == 15) && self == mad2_gfx.bb && mad2_gfx.world && mad2_gfx.redirected) { gfx_resolve(0); return 0; }  /* back buffer read directly */
    if (kind != 1) return 0;
    if (!mad2_gfx.bb) {
        if (slot != 41) return 0;                     /* start with a whole frame */
        if (gfx_testfail > 0 ? gfx_testfail-- : gfx_create(self)) {   /* too little memory, also after a change of the window: again next frame with less, instead of nothing until the next start */
            gfx_drop();
            if (mad2_gfx.msaa > 2) mad2_gfx.msaa = 2; else if (mad2_gfx.scale > 1) mad2_gfx.scale = 1; else if (mad2_gfx.msaa) mad2_gfx.msaa = 0; else mad2_gfx.failed = 1;
            if (mad2_gfx.failed) fprintf(stderr, "mad2-gfx: could not set up, effects are off\n");
            else fprintf(stderr, "mad2-gfx: could not set up, trying msaa=%d scale=%.2f\n", mad2_gfx.msaa, mad2_gfx.scale);
            return 0; }
        u32 rt = 0; GFX3(self, 38, 0, GP(&rt)); if (rt) GFX1(rt, 2);
        mad2_gfx.g_rt = rt; mad2_gfx.g_ds = mad2_gfx.bbds; gfx_default_vp(); mad2_gfx.world = 1; gfx_next_jitter();
        if (rt == mad2_gfx.bb) gfx_bind(1);
        return 0;
    }
    int on_bb = mad2_gfx.g_rt == mad2_gfx.bb;
    switch (slot) {
    case 37:                                          /* SetRenderTarget */
        if (args[1]) return 0;
        gfx_run_held_clear();
        mad2_gfx.g_rt = args[2]; mad2_gfx.redirected = 0; mad2_gfx.have_sc = 0; gfx_leaf_edges(0);
        if (args[2] == mad2_gfx.bb) {
            gfx_default_vp();
            if (mad2_gfx.world) { args[2] = mad2_gfx.msrt ? mad2_gfx.msrt : mad2_gfx.color.surf; mad2_gfx.redirected = 1; gfx_leaf_edges(mad2_gfx.atest); }
        }
        return 0;
    case 39:                                          /* SetDepthStencilSurface */
        mad2_gfx.g_ds = args[1];
        if (mad2_gfx.redirected && args[1]) args[1] = mad2_gfx.ds;
        return 0;
    case 47:                                          /* SetViewport */
        if (!on_bb || args[1] <= 0x10000) return 0;
        for (int i = 0; i < 6; i++) mad2_gfx.vp[i] = rd32(args[1] + 4u * (u32)i);
        if (mad2_gfx.redirected && mad2_gfx.scale != 1) { gfx_run_held_clear(); gfx_set_vp(1); return 1; }
        return 0;
    case 57:                                          /* SetRenderState */
        if (args[1] == 15) { mad2_gfx.atest = args[2] != 0; gfx_leaf_edges(mad2_gfx.atest && mad2_gfx.redirected); }
        return 0;
    case 75:                                          /* SetScissorRect */
        if (!on_bb || args[1] <= 0x10000) return 0;
        for (int i = 0; i < 4; i++) mad2_gfx.sc[i] = (s32)rd32(args[1] + 4u * (u32)i);
        mad2_gfx.have_sc = 1;
        if (mad2_gfx.redirected && mad2_gfx.scale != 1) { gfx_set_vp(1); return 1; }
        return 0;
    case 43:                                          /* Clear: hold a depth clear back, it may be the HUD's */
        if (mad2_gfx.redirected && args[3] == 2 && !args[1] && mad2_gfx.persp_since_clear) { gfx_run_held_clear(); mad2_gfx.held_clear = 1; mad2_gfx.clear_z = args[5]; return 1; }
        gfx_run_held_clear();
        return 0;
    case 81: case 82: case 83: case 84: {             /* Draw* */
        if (mad2_fxt.on < 0) mad2_fxt.on = getenv("MAD2_TRACE_FX") != NULL;
        if (mad2_fxt.on && on_bb) { if (!mad2_mirror_effective_persp()) { if (!mad2_fxt.before) mad2_fxt.first2d++; } else if (mad2_gfx.world) mad2_fxt.before++; else mad2_fxt.behind++; }
        if (!on_bb || !mad2_gfx.world) return 0;
        if (mad2_mirror_effective_persp()) { gfx_run_held_clear(); mad2_gfx.persp++; mad2_gfx.persp_since_clear++; if (mad2_gfx.taa) mo_note(slot, args); return 0; }
        if (!mad2_gfx.persp) { gfx_finish(0); mad2_gfx.n_none++; }      /* a 2D-only frame (loading screen, movie) */
        else if (mad2_gfx.held_clear) gfx_finish(1);
        return 0;
    }
    case 87: case 100: case 104: if (mo_wanted()) mo_set(slot, args); return 0;
    case 94:                                          /* SetVertexShaderConstantF: the camera, and the sub-pixel offset for TAA */
        if (mad2_gfx.taa) mo_set(slot, args);
        if (!mad2_gfx.taa || !on_bb || !mad2_gfx.world || args[2] <= 0x10000 || args[3] < 4 || args[1] >= 253) return 0;
        {
            static float t[256 * 4]; unsigned reg = args[1], n = args[3], hit = 0; if (reg + n > 256) return 0;
            memcpy(t, (const void *)G2H(args[2]), n * 16u);
            for (unsigned b = 0; b + 4 <= n; b += 4) {
                if (!mad2_mirror_slot_active(reg + b)) continue;
                float *m = t + b * 4;
                if (reg + b == 0 && !mad2_gfx.have_vp) { for (int i = 0; i < 16; i++) mad2_gfx.vpm[i] = m[i]; mad2_gfx.have_vp = 1; }
                for (int r = 0; r < 4; r++) { m[r * 4] += mad2_gfx.jx * m[r * 4 + 3]; m[r * 4 + 1] += mad2_gfx.jy * m[r * 4 + 3]; }
                hit = 1;
            }
            if (hit) args[2] = GP(t);
        }
        return 0;
    case 34:                                          /* StretchRect from or to the back buffer */
        if (mad2_gfx.world && mad2_gfx.redirected && args[1] == mad2_gfx.bb) gfx_resolve(0);
        return 0;
    case 32: if (mad2_gfx.world && mad2_gfx.redirected && args[1] == mad2_gfx.bb) gfx_resolve(0); return 0;
    case 38:                                          /* GetRenderTarget: never show our own */
        if (args[1] == 0 && mad2_gfx.redirected && args[2]) { GFX1(mad2_gfx.bb, 1); wr32(args[2], mad2_gfx.bb); return 1; }
        return 0;
    case 40:
        if (mad2_gfx.redirected && args[1] && mad2_gfx.g_ds) { GFX1(mad2_gfx.g_ds, 1); wr32(args[1], mad2_gfx.g_ds); return 1; }
        return 0;
    case 42:                                          /* EndScene: no HUD this frame */
        if (mad2_gfx.world && mad2_gfx.persp && on_bb) { gfx_finish(1); mad2_gfx.n_late++; }
        return 0;
    case 17:                                          /* Present */
        if (mad2_gfx.world && mad2_gfx.redirected) gfx_finish(mad2_gfx.persp > 0);
        mad2_gfx.n_frames++;
        return 0;
    default: return 0;
    }
}
/* After Present: the next frame starts in our target again. */
static void mad2_gfx_presented(void) {
    if (!mad2_gfx.on || mad2_gfx.failed || !mad2_gfx.bb) return;
    if (mad2_fxt.on > 0) gfx_fx_frame();
    if (!mad2_gfx.persp) mad2_gfx.have_hist = 0;      /* a 2D frame in between: the old picture is no use */
    mad2_gfx.world = 1; mad2_gfx.persp = mad2_gfx.persp_since_clear = mad2_gfx.held_clear = 0; mad2_gfx.have_vp = 0;
    if (mo.init) mo_start();
    gfx_next_jitter();
    if (mad2_gfx.g_rt == mad2_gfx.bb) gfx_bind(1);
}
#endif
