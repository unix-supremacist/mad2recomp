/* Picture filters for the mods (Lua table "fx", mods/chaos.lua): they run on the finished picture, before the drawings of the mods and before this program's own menu. The built-in shaders are tools/gfx/fx.hlsl, compiled ahead of time; mods may add namespaced custom shaders with fx.define (compiled when defined with the bundled vkd3d-shader compiler), see docs/MODS.md. A mod sets its list anew whenever it likes; the lists of all mods run one after the other, each filter on the result of the one before. Nothing is done and nothing is allocated while no list is set. */
#include "native_fx_shaders.h"
#include "native_vkd3d_compiler.h"
#define FX_N (int)(sizeof mad2_fx_all / sizeof *mad2_fx_all)
#define FX_HOLD 1000                                  /* "hold": the picture stands still */
#define FX_INSIDE 1001                                /* "inside_out": not a filter, the next picture is drawn that way (native_mirror.h) */
#define FX_CUSTOM_MAX 32
#define FX_CUSTOM_BASE 4096
#define FX_SRC_MAX 65536
typedef struct {
    int used, mod;
    char name[80], owner[64];
    unsigned seq;
    u32 *code;
    int nwords;
    u32 ps;
} Mad2FxCustom;
static struct {
    int n; struct { int mod, id; float p[8]; } l[16];
    u32 dev, vs, ps[sizeof mad2_fx_all / sizeof *mad2_fx_all], block; GfxRT t[2], old; int w, h, have_old, failed, scale_mod;          /* scale_mod: who has set mad2_time_scale */
} mad2_fx;
static Mad2FxCustom mad2_fx_custom[FX_CUSTOM_MAX];
static unsigned mad2_fx_defseq;
static int fx_custom_slot(int id) { int i = id - FX_CUSTOM_BASE; return i >= 0 && i < FX_CUSTOM_MAX && mad2_fx_custom[i].used ? i : -1; }
static u32 fx_ps_of(int id) { if (id >= 0 && id < FX_N) return mad2_fx.ps[id]; int i = fx_custom_slot(id); return i >= 0 ? mad2_fx_custom[i].ps : 0; }
#define FX_PS(i) fx_ps_of(mad2_fx.l[i].id)
static int fx_custom_find(const char *name) { for (int i = 0; i < FX_CUSTOM_MAX; i++) if (mad2_fx_custom[i].used && !strcmp(mad2_fx_custom[i].name, name)) return i; return -1; }
static void fx_remove_active_id(int id) { int n = 0; for (int i = 0; i < mad2_fx.n; i++) if (mad2_fx.l[i].id != id) { if (n != i) mad2_fx.l[n] = mad2_fx.l[i]; n++; } mad2_fx.n = n; }
static void fx_custom_free(int i, int drop_active)
{
    Mad2FxCustom *d = &mad2_fx_custom[i];
    if (!d->used) return;
    if (drop_active) fx_remove_active_id(FX_CUSTOM_BASE + i);
    if (d->ps) gfx_release(&d->ps);
    free(d->code);
    memset(d, 0, sizeof *d);
    mad2_fx.w = 0;                    /* recreate the pipeline for the changed filter table on the next frame */
}

static u32 fx_get(u32 obj, unsigned slot, unsigned n, u32 a, u32 b, u32 c) { u32 r = 0; if (n == 4) gfx_call(obj, slot, 5, a, b, c, GP(&r), 0, 0, 0, 0); else if (n == 1) gfx_call(obj, slot, 3, a, GP(&r), 0, 0, 0, 0, 0, 0); else gfx_call(obj, slot, 2, GP(&r), 0, 0, 0, 0, 0, 0, 0); return r; }
static void fx_drop(void)          /* before a Reset, and when the window changes */
{
    for (int i = 0; i < 2; i++) gfx_free_rt(&mad2_fx.t[i]); gfx_free_rt(&mad2_fx.old); gfx_release(&mad2_fx.block); gfx_release(&mad2_fx.vs); for (int i = 0; i < FX_N; i++) gfx_release(&mad2_fx.ps[i]);
    for (int i = 0; i < FX_CUSTOM_MAX; i++) if (mad2_fx_custom[i].ps) gfx_release(&mad2_fx_custom[i].ps);
    mad2_fx.w = mad2_fx.h = mad2_fx.have_old = 0;
}
static int fx_rt(u32 dev, GfxRT *r, int w, int h) { r->w = w; r->h = h; return gfx_call(dev, 23, 9, (u32)w, (u32)h, 1, 1, 21, 0, GP(&r->tex), 0) || GFX3(r->tex, 18, 0, GP(&r->surf)); }
static int fx_make(u32 dev, int w, int h)
{
    fx_drop(); mad2_fx.dev = dev; if (!(mad2_fx.vs = sm3_make(dev, mad2_gfx_vs_main, "vs"))) return -1;
    for (int i = 0; i < FX_N; i++) mad2_fx.ps[i] = sm3_make(dev, mad2_fx_all[i].code, mad2_fx_all[i].name);       /* one the driver refuses is left out */
    for (int i = 0; i < FX_CUSTOM_MAX; i++) if (mad2_fx_custom[i].used && mad2_fx_custom[i].code) mad2_fx_custom[i].ps = sm3_make(dev, mad2_fx_custom[i].code, mad2_fx_custom[i].name);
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
            GFX2(dev, 107, fx_ps_of(mad2_fx.l[i].id)); GFX4(dev, 94, 1, GP(s + 4), 1); GFX4(dev, 109, 0, GP(s), 5); gfx_call(dev, 83, 5, 5, 2, GP(q), 20, 0, 0, 0, 0); k = !k; }
        GFX3(dev, 65, 0, 0); GFX3(dev, 65, 1, 0); GFX3(dev, 37, 0, rt); GFX2(dev, 39, ds); GFX1(mad2_fx.block, 5); gfx_release(&rt); gfx_release(&ds);
    }
    fx_copy(dev, bb, mad2_fx.old.surf); mad2_fx.have_old = 1; gfx_release(&bb);
}
static void mad2_fx_clear(int mod) { int i, n = 0; for (i = 0; i < mad2_fx.n; i++) if (mad2_fx.l[i].mod != mod) mad2_fx.l[n++] = mad2_fx.l[i]; mad2_fx.n = n; if (mad2_fx.scale_mod == mod) mad2_time_scale = 1; }
static int mad2_fx_add(int mod, const char *name, const float *p)
{
    int i, id = !strcmp(name, "hold") ? FX_HOLD : !strcmp(name, "inside_out") ? FX_INSIDE : -1;
    for (i = 0; i < FX_N; i++) if (!strcmp(mad2_fx_all[i].name, name)) id = i;
    if (id < 0) { i = fx_custom_find(name); if (i >= 0) id = FX_CUSTOM_BASE + i; }
    if (id < 0) return -1; if (mad2_fx.n >= 16) return -2;
    mad2_fx.l[mad2_fx.n].mod = mod; mad2_fx.l[mad2_fx.n].id = id; memcpy(mad2_fx.l[mad2_fx.n++].p, p, 32); return 0;
}
/* ---- mod-authored filters (docs/MODS.md): namespaced names, compiled once at fx.define, created per device in fx_make ---- */
static unsigned mad2_fx_stamp(void) { return mad2_fx_defseq; }
static void mad2_fx_unregister_owner(const char *owner, unsigned keep_lo, unsigned keep_hi)
{
    if (!owner || !*owner) return;
    for (int i = 0; i < FX_CUSTOM_MAX; i++) {
        Mad2FxCustom *d = &mad2_fx_custom[i];
        if (!d->used || strcmp(d->owner, owner)) continue;
        int keep = keep_hi > keep_lo && d->seq > keep_lo && d->seq <= keep_hi;
        if (!keep) fx_custom_free(i, 1);
    }
}
static void mad2_fx_rollback_stamp(unsigned lo, unsigned hi)
{
    if (hi <= lo) return;
    for (int i = 0; i < FX_CUSTOM_MAX; i++) if (mad2_fx_custom[i].used && mad2_fx_custom[i].seq > lo && mad2_fx_custom[i].seq <= hi) fx_custom_free(i, 1);
}
static const char *fx_compiler_library(char *buf, size_t n)
{
    const char *e = getenv("MAD2_NATIVE_D3DX_COMPILER");
    if (e && *e) { snprintf(buf, n, "%s", e); return buf; }
#ifdef _WIN32
    return "libvkd3d-shader-1.dll";
#elif defined(__ANDROID__)
    return "libvkd3d-shader.so";
#else
    snprintf(buf, n, "%s", "libvkd3d-shader.so.1"); return buf;
#endif
}
static int mad2_fx_define(const char *owner, const char *name, const char *source, size_t len, char *err, size_t errn)
{
    static const char prologue[] =
        "sampler2D s0 : register(s0);\n"
        "sampler2D s1 : register(s1);\n"
        "float4 src : register(c0);\n"
        "float4 dst : register(c1);\n"
        "float4 a : register(c2);\n"
        "float4 b : register(c3);\n"
        "float4 t : register(c4);\n"
        "#define LUMA float3(0.299, 0.587, 0.114)\n"
        "#define PIC(p) tex2Dlod(s0, float4(p, 0, 0)).rgb\n"
        "#define OUT(c) return float4(c, 1)\n";
    err[0] = 0;
    if (!owner || !*owner) { snprintf(err, errn, "must be called from a mod"); return -1; }
    if (!name || !*name || strlen(name) > 70 || strpbrk(name, " \t\r\n#")) { snprintf(err, errn, "name must be 1..70 characters without spaces, tabs, newlines or #"); return -1; }
    size_t ol = strlen(owner);
    if (strncmp(name, owner, ol) || name[ol] != '.' || !name[ol + 1]) { snprintf(err, errn, "name must begin with the mod id followed by a dot"); return -1; }
    if (name[ol + 1] == '.') { snprintf(err, errn, "name has an empty part after the mod id"); return -1; }
    if (!source || !len) { snprintf(err, errn, "source is empty"); return -1; }
    if (len > FX_SRC_MAX) { snprintf(err, errn, "source is too long (at most %d bytes)", FX_SRC_MAX); return -1; }
    if (memchr(source, 0, len)) { snprintf(err, errn, "source contains a NUL byte"); return -1; }
    for (int i = 0; i < FX_N; i++) if (!strcmp(mad2_fx_all[i].name, name)) { snprintf(err, errn, "name is a built-in filter"); return -1; }
    if (!strcmp(name, "hold") || !strcmp(name, "inside_out")) { snprintf(err, errn, "name is a built-in filter"); return -1; }
    int slot = fx_custom_find(name), fresh = 0;
    if (slot >= 0) {
        if (strcmp(mad2_fx_custom[slot].owner, owner)) { snprintf(err, errn, "filter \"%s\" belongs to another mod", name); return -1; }
    } else {
        for (slot = 0; slot < FX_CUSTOM_MAX; slot++) if (!mad2_fx_custom[slot].used) break;
        if (slot >= FX_CUSTOM_MAX) { snprintf(err, errn, "filter table is full (at most %d custom filters)", FX_CUSTOM_MAX); return -1; }
        fresh = 1;
    }
    size_t total = sizeof prologue - 1 + len;
    if (total > NVC_MAX_SOURCE) { snprintf(err, errn, "source is too long"); return -1; }
    char *src = (char *)malloc(total + 1);
    if (!src) { snprintf(err, errn, "out of memory"); return -1; }
    memcpy(src, prologue, sizeof prologue - 1);
    memcpy(src + sizeof prologue - 1, source, len);
    src[total] = 0;
    char libbuf[1200]; const char *lib = fx_compiler_library(libbuf, sizeof libbuf);
    nvc_result r = {0};
    int rc = nvc_compile(lib, src, total, "fx_main", "ps_3_0", 0, NULL, 0, &r);
    free(src);
    if (rc != NVC_OK) {
        const char *why = r.messages && *r.messages ? r.messages : NULL;
        if (rc == NVC_NO_LIBRARY) snprintf(err, errn, "shader compiler library not found (%s; set MAD2_NATIVE_D3DX_COMPILER)", lib);
        else if (rc == NVC_INCLUDE_UNSUPPORTED) snprintf(err, errn, "#include is not allowed in a mod filter");
        else if (rc == NVC_NO_MEMORY) snprintf(err, errn, "out of memory while compiling");
        else if (why) { size_t n = strlen(why); while (n && (why[n - 1] == '\n' || why[n - 1] == '\r')) n--; if (n > 360) n = 360; snprintf(err, errn, "compile failed: %.*s", (int)n, why); }
        else snprintf(err, errn, "compile failed (HLSL source must define float4 fx_main(float2 uv : TEXCOORD0) : COLOR)");
        nvc_result_free(&r); return -1;
    }
    size_t rsize = r.size;
    if (rsize < 8 || (rsize & 3) || rsize > (size_t)SM3_WORDS * 4) { snprintf(err, errn, "shader is too large (at most %d bytes of D3D9 bytecode)", SM3_WORDS * 4); nvc_result_free(&r); return -1; }
    u32 *code = (u32 *)malloc(rsize);
    if (!code) { snprintf(err, errn, "out of memory"); nvc_result_free(&r); return -1; }
    memcpy(code, r.code, rsize);
    nvc_result_free(&r);
    u32 legal[SM3_WORDS]; const u32 *w = sm3_legal(code, legal); int slots = 0; const char *why = sm3_refused(w, &slots);
    if (why) { snprintf(err, errn, "shader is not accepted by Direct3D 9: %s", why); free(code); return -1; }
    Mad2FxCustom *d = &mad2_fx_custom[slot];
    if (!fresh) free(d->code);        /* keep d->ps until fx_make/fx_drop releases it (replaced slot or rebuild) */
    d->used = 1; d->code = code; d->nwords = (int)(rsize / 4); d->seq = ++mad2_fx_defseq;
    if (fresh) { d->ps = 0; d->mod = -1; snprintf(d->owner, sizeof d->owner, "%s", owner); snprintf(d->name, sizeof d->name, "%s", name); }
    else { snprintf(d->name, sizeof d->name, "%s", name); }
    mad2_fx.w = 0;
    return 0;
}
static int mad2_fx_undefine(const char *owner, const char *name, char *err, size_t errn)
{
    err[0] = 0;
    if (!owner || !*owner) { snprintf(err, errn, "must be called from a mod"); return -1; }
    if (!name || !*name) { snprintf(err, errn, "name is missing"); return -1; }
    int slot = fx_custom_find(name);
    if (slot < 0) return 0;
    if (strcmp(mad2_fx_custom[slot].owner, owner)) { snprintf(err, errn, "filter \"%s\" belongs to another mod", name); return -1; }
    fx_custom_free(slot, 1);
    return 1;
}
static int mad2_fx_names_lua_count(void) { int n = 0; for (int i = 0; i < FX_CUSTOM_MAX; i++) n += mad2_fx_custom[i].used != 0; return n; }
