/* Picture filters for the mods (Lua table "fx", mods/chaos.lua): they run on the finished picture, before the drawings of the mods and before this program's own menu. The shaders are tools/gfx/fx.hlsl, compiled ahead
 * of time. A mod sets its list anew whenever it likes; the lists of all mods run one after the other, each filter on the result of the one before. Nothing is done and nothing is allocated while no list is set. */
#include "native_fx_shaders.h"
#define FX_N (int)(sizeof mad2_fx_all / sizeof *mad2_fx_all)
#define FX_HOLD 1000                                  /* "hold": the picture stands still */
#define FX_INSIDE 1001                                /* "inside_out": not a filter, the next picture is drawn that way (native_mirror.h) */
#define FX_PS(i) (mad2_fx.l[i].id < FX_HOLD ? mad2_fx.ps[mad2_fx.l[i].id] : 0)
static struct {
    int n; struct { int mod, id; float p[8]; } l[16];
    u32 dev, vs, ps[sizeof mad2_fx_all / sizeof *mad2_fx_all], block; GfxRT t[2], old; int w, h, have_old, failed, scale_mod;          /* scale_mod: who has set mad2_time_scale */
} mad2_fx;

static u32 fx_get(u32 obj, unsigned slot, unsigned n, u32 a, u32 b, u32 c) { u32 r = 0; if (n == 4) gfx_call(obj, slot, 5, a, b, c, GP(&r), 0, 0, 0, 0); else if (n == 1) gfx_call(obj, slot, 3, a, GP(&r), 0, 0, 0, 0, 0, 0); else gfx_call(obj, slot, 2, GP(&r), 0, 0, 0, 0, 0, 0, 0); return r; }
static void fx_drop(void)          /* before a Reset, and when the window changes */
{
    for (int i = 0; i < 2; i++) gfx_free_rt(&mad2_fx.t[i]); gfx_free_rt(&mad2_fx.old); gfx_release(&mad2_fx.block); gfx_release(&mad2_fx.vs); for (int i = 0; i < FX_N; i++) gfx_release(&mad2_fx.ps[i]);
    mad2_fx.w = mad2_fx.h = mad2_fx.have_old = 0;
}
static int fx_rt(u32 dev, GfxRT *r, int w, int h) { r->w = w; r->h = h; return gfx_call(dev, 23, 9, (u32)w, (u32)h, 1, 1, 21, 0, GP(&r->tex), 0) || GFX3(r->tex, 18, 0, GP(&r->surf)); }
static int fx_make(u32 dev, int w, int h)
{
    fx_drop(); mad2_fx.dev = dev; if (!(mad2_fx.vs = sm3_make(dev, mad2_gfx_vs_main, "vs"))) return -1;
    for (int i = 0; i < FX_N; i++) mad2_fx.ps[i] = sm3_make(dev, mad2_fx_all[i].code, mad2_fx_all[i].name);       /* one the driver refuses is left out */
    if (fx_rt(dev, &mad2_fx.t[0], w, h) || fx_rt(dev, &mad2_fx.t[1], w, h) || fx_rt(dev, &mad2_fx.old, w, h) || GFX3(dev, 59, 1, GP(&mad2_fx.block))) return -1;
    mad2_fx.w = w; mad2_fx.h = h; return 0;
}
static void fx_copy(u32 dev, u32 from, u32 to) { gfx_call(dev, 34, 6, from, 0, to, 0, 1, 0, 0, 0); }
static void mad2_fx_run(u32 dev)
{
    { int in = 0; for (int i = 0; i < mad2_fx.n; i++) in |= mad2_fx.l[i].id == FX_INSIDE; mad2_inside_out = in; }
    if (!mad2_fx.n || mad2_fx.failed > 3) { mad2_fx.have_old = 0; return; }
    u32 bb = fx_get(dev, 18, 4, 0, 0, 0), d[8] = {0}; if (!bb) return; GFX2(bb, 12, GP(d)); int w = (int)d[6], h = (int)d[7], i, k = 0, hold = 0, last = -1; if (w < 16 || h < 16) { gfx_release(&bb); return; }
    if ((dev != mad2_fx.dev || w != mad2_fx.w || h != mad2_fx.h) && fx_make(dev, w, h)) { fx_drop(); if (++mad2_fx.failed > 3) fprintf(stderr, "mad2-fx: the filters could not be set up\n"); gfx_release(&bb); return; }
    for (i = 0; i < mad2_fx.n; i++) if (mad2_fx.l[i].id == FX_HOLD) hold = 1; else if (FX_PS(i)) last = i;
    if (hold && mad2_fx.have_old) { fx_copy(dev, mad2_fx.old.surf, bb); gfx_release(&bb); return; }
    if (last >= 0) {
        u32 rt = fx_get(dev, 38, 1, 0, 0, 0), ds = fx_get(dev, 40, 0, 0, 0, 0); GFX1(mad2_fx.block, 4);
        static const u32 rs[][2] = { {7, 0}, {14, 0}, {15, 0}, {22, 1}, {27, 0}, {28, 0}, {52, 0}, {168, 15}, {174, 0}, {194, 0}, {161, 1}, {206, 0} };
        static float q[4][5] = { { -1, 1, 0, 0, 0 }, { 1, 1, 0, 1, 0 }, { -1, -1, 0, 0, 1 }, { 1, -1, 0, 1, 1 } }; float s[20] = { 1.f / w, 1.f / h, (float)w, (float)h, 1.f / w, 1.f / h, (float)w, (float)h };
        for (i = 0; i < (int)(sizeof rs / sizeof *rs); i++) GFX3(dev, 57, rs[i][0], rs[i][1]);
        for (u32 z = 0; z < 2; z++) { GFX4(dev, 69, z, 1, 3); GFX4(dev, 69, z, 2, 3); GFX4(dev, 69, z, 5, 2); GFX4(dev, 69, z, 6, 2); GFX4(dev, 69, z, 7, 0); GFX4(dev, 69, z, 11, 0); }
        GFX2(dev, 89, 0x102); GFX2(dev, 92, mad2_fx.vs); GFX2(dev, 39, 0); fx_copy(dev, bb, mad2_fx.t[0].surf); if (!mad2_fx.have_old) fx_copy(dev, bb, mad2_fx.old.surf); s[16] = (float)fmod(mad2_game_clock, 1000);
        for (i = 0; i <= last; i++) {
            if (!FX_PS(i)) continue; memcpy(s + 8, mad2_fx.l[i].p, 32); GFX3(dev, 37, 0, i == last ? bb : mad2_fx.t[!k].surf); GFX3(dev, 65, 0, mad2_fx.t[k].tex); GFX3(dev, 65, 1, mad2_fx.old.tex);
            GFX2(dev, 107, mad2_fx.ps[mad2_fx.l[i].id]); GFX4(dev, 94, 1, GP(s + 4), 1); GFX4(dev, 109, 0, GP(s), 5); gfx_call(dev, 83, 5, 5, 2, GP(q), 20, 0, 0, 0, 0); k = !k; }
        GFX3(dev, 65, 0, 0); GFX3(dev, 65, 1, 0); GFX3(dev, 37, 0, rt); GFX2(dev, 39, ds); GFX1(mad2_fx.block, 5); gfx_release(&rt); gfx_release(&ds);
    }
    fx_copy(dev, bb, mad2_fx.old.surf); mad2_fx.have_old = 1; gfx_release(&bb);
}
static void mad2_fx_clear(int mod) { int i, n = 0; for (i = 0; i < mad2_fx.n; i++) if (mad2_fx.l[i].mod != mod) mad2_fx.l[n++] = mad2_fx.l[i]; mad2_fx.n = n; if (mad2_fx.scale_mod == mod) mad2_time_scale = 1; }
static int mad2_fx_add(int mod, const char *name, const float *p)
{
    int i, id = !strcmp(name, "hold") ? FX_HOLD : !strcmp(name, "inside_out") ? FX_INSIDE : -1; for (i = 0; i < FX_N; i++) if (!strcmp(mad2_fx_all[i].name, name)) id = i;
    if (id < 0) return -1; if (mad2_fx.n < 16) { mad2_fx.l[mad2_fx.n].mod = mod; mad2_fx.l[mad2_fx.n].id = id; memcpy(mad2_fx.l[mad2_fx.n++].p, p, 32); } return 0;
}
