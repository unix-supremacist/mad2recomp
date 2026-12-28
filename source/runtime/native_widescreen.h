/* Ultrawide / Hor+ support, ported from the mad2widescreen mod (which hooks the Windows build in-process).
 *
 * The mod did two things; both are reproduced here on the host side of the recompiled game, so nothing in the
 * XRC-generated code is touched and a re-translation with a newer XRC changes nothing about it:
 *
 *  1. 3D field of view (Hor+). After ViewerCommon::ViewerCommonSceneInfoManager::getTraversalContext(ctx&) returns, the
 *     context's horizontal FOV (float degrees at +0x48) and aspect (float at +0x4c) are rewritten so the vertical FOV is
 *     kept and the horizontal one widens to the real aspect:   hfov' = 2*atan(tan(hfov/2) / game_aspect * aspect').
 *  2. 2D canvas ("HUD mode"). ViewportInfo's sprite world (float width/height at +0x118/+0x11c of the object reached by
 *     *_interface -> +0x1c -> +0x134) is 640x480 at 4:3 and 1280x720 otherwise. Unstretched mode widens it to
 *     720*aspect x 720 so the HUD and menus keep their proportions instead of being stretched across the screen.
 *
 * The hook target is found by export name when the modules are bound, never by a hard-coded address, and it is reached
 * through xrc_dispatch (it has no direct callers), so it keeps working whatever the generated code looks like.
 *
 * Environment:  MAD2_WIDESCREEN=0   off (vanilla)           MAD2_WS_HUD=0   stretch the 2D canvas (vanilla 16:9 canvas)
 *               MAD2_ASPECT=2.3333  force an aspect        MAD2_WS_FOVSCALE=1.0  extra vertical FOV multiplier
 *               MAD2_WS_VERBOSE=1   log every aspect update
 * Aspect 0 / unset = the window's, from MAD2_WINDOW_SIZE. */
#ifndef MAD2_NATIVE_WIDESCREEN_H
#define MAD2_NATIVE_WIDESCREEN_H
#include <math.h>

static struct {
    int init, on, hud_unstretched, verbose;
    float aspect_override, fov_scale;
    u32 iface;            /* guest address of ViewportInfo::_interface (an igSmartPointer: one pointer) */
    float last_aspect;
    unsigned long n_fov, n_hud;
} mad2_ws;

static float mad2_ws_f(u32 a) { union { u32 u; float f; } v; v.u = rd32(a); return v.f; }
static void mad2_ws_wf(u32 a, float f) { union { u32 u; float f; } v; v.f = f; wr32(a, v.u); }

static float mad2_ws_env_float(const char *n, float def) {
    const char *s = getenv(n);
    return s && *s ? (float)atof(s) : def;
}

static Export *mad2_ws_export(const char *dll, const char *needle) {
    Module *m = module_by_name(dll);
    if (!m) return NULL;
    for (unsigned i = 0; i < m->nexports; i++)
        if (!m->exports[i].forwarded && strstr(m->exports[i].name, needle)) return &m->exports[i];
    return NULL;
}

/* ViewerCommon's only caller of getTraversalContext reaches it with a direct call, which never passes through xrc_dispatch and so
 * cannot be intercepted. What it does next can: it reads the context and then dispatches (an import, then a virtual call that
 * receives hfov / aspect as stack arguments). So the call sites are located in the ORIGINAL PE image (E8 rel32 to the export:
 * stable whatever XRC generates, and found separately for the demo and retail builds) and every dispatch that returns into the
 * code right after one is a hook point. g_ws_lo/g_ws_span form the quick range test used on the hot dispatch path. */
#define MAD2_WS_WINDOW 0x70u
static struct { u32 ret; s32 disp; } mad2_ws_site[4];
static unsigned mad2_ws_nsites;
static u32 g_ws_lo, g_ws_span;
static inline int mad2_ws_ra(u32 ra) { return (u32)(ra - g_ws_lo) < g_ws_span; }

#include <pthread.h>
#include <time.h>
static float mad2_ws_target_aspect(void);
static void mad2_ws_sprite_world(float t);
static void *mad2_ws_poller(void *arg) {
    (void)arg;
    for (;;) {
        struct timespec ts = {0, 10 * 1000 * 1000};   /* 10 ms */
        nanosleep(&ts, NULL);
        float t = mad2_ws_target_aspect();
        if (t > 0.5f) mad2_ws_sprite_world(t);
    }
    return NULL;
}

/* Called once, right after the modules are bound. */
static void mad2_ws_init(void) {
    if (mad2_ws.init) return;
    mad2_ws.init = 1;
    const char *w = getenv("MAD2_WIDESCREEN");
    Export *gtc = mad2_ws_export("ViewerCommonLib.dll", "?getTraversalContext@ViewerCommonSceneInfoManager@");
    Export *ifc = mad2_ws_export("ViewportInfoLib.dll", "?_interface@ViewportInfo@TFBViewportInfo@Gap@@0");
    Module *vc = module_by_name("ViewerCommonLib.dll");
    if (!gtc || !vc) { fprintf(stderr, "mad2-widescreen: getTraversalContext export not found - widescreen off\n"); return; }
    for (u32 i = 0; i + 5 < vc->size && mad2_ws_nsites < 4; i++) {
        const u8 *q = xrc_mem + vc->base + i;
        if (q[0] != 0xE8) continue;
        s32 rel; memcpy(&rel, q + 1, 4);
        if (vc->base + i + 5 + (u32)rel != gtc->addr) continue;
        /* the argument is `lea reg, [base + disp32]; push reg; call`: take disp32 as the context offset inside `this` */
        s32 disp = 0; int found = 0;
        for (int k = 3; k <= 14 && !found; k++)
            if (q[-k] == 0x8D && (q[-k + 1] & 0xC7) == 0x86) { memcpy(&disp, q - k + 2, 4); found = 1; }
        if (!found) continue;
        mad2_ws_site[mad2_ws_nsites].ret = vc->base + i + 5;
        mad2_ws_site[mad2_ws_nsites].disp = disp;
        mad2_ws_nsites++;
    }
    if (!mad2_ws_nsites) { fprintf(stderr, "mad2-widescreen: no usable call site of getTraversalContext (%08x) - widescreen off\n", gtc->addr); return; }
    u32 lo = ~0u, hi = 0;
    for (unsigned i = 0; i < mad2_ws_nsites; i++) {
        if (mad2_ws_site[i].ret < lo) lo = mad2_ws_site[i].ret;
        if (mad2_ws_site[i].ret + MAD2_WS_WINDOW > hi) hi = mad2_ws_site[i].ret + MAD2_WS_WINDOW;
    }
    const char *h = getenv("MAD2_WS_HUD");
    mad2_ws.hud_unstretched = !(h && !strcmp(h, "0"));
    mad2_ws.aspect_override = mad2_ws_env_float("MAD2_ASPECT", 0.f);
    mad2_ws.fov_scale = mad2_ws_env_float("MAD2_WS_FOVSCALE", 1.f);
    mad2_ws.verbose = getenv("MAD2_WS_VERBOSE") != NULL;
    mad2_ws.iface = ifc ? ifc->addr : 0;
    mad2_ws.on = !(w && !strcmp(w, "0"));   /* hooks always stay installed so the menu can toggle live */
    g_ws_lo = lo; g_ws_span = hi - lo;
    {   /* Like the mod's 50 ms poller: the engine derives its 2D projection from the sprite world when the viewport is set
         * up, so the canvas must be widened the moment the object exists, not on the first Present. */
        pthread_t th;
        if (!pthread_create(&th, NULL, mad2_ws_poller, NULL)) pthread_detach(th);
    }
    fprintf(stderr, "mad2-widescreen: getTraversalContext %08x, %u call site(s), first return %08x ctx offset 0x%x, _interface %08x; hud=%s aspect=%s fovscale=%.2f\n",
            gtc->addr, mad2_ws_nsites, mad2_ws_site[0].ret, (unsigned)mad2_ws_site[0].disp, mad2_ws.iface,
            mad2_ws.hud_unstretched ? "unstretched" : "stretched", mad2_ws.aspect_override > 0.1f ? "forced" : "window", mad2_ws.fov_scale);
}

static float mad2_ws_target_aspect(void) {
    if (mad2_ws.aspect_override > 0.1f) return mad2_ws.aspect_override;
    int w, h;
    mad2_native_window_size(&w, &h);
    return h > 0 ? (float)w / (float)h : 0.f;
}

/* The 2D canvas: 640x480 at 4:3, else 1280x720 (stretched) or 720*aspect x 720 (unstretched). */
static void mad2_ws_sprite_world(float t) {
    if (!mad2_ws.iface) return;
    u32 p = rd32(mad2_ws.iface);                 /* igSmartPointer<ViewportResolver> -> object */
    if (p < 0x10000u) return;
    p = rd32(p + 0x1c);
    if (p < 0x10000u) return;
    u32 sw = rd32(p + 0x134);
    if (sw < 0x10000u) return;
    float tw, th;
    if (fabsf(t - 4.f / 3.f) < 0.01f) { tw = 640.f; th = 480.f; }
    else if (!mad2_ws.on) { tw = 1280.f; th = 720.f; }   /* menu turned widescreen off: vanilla 16:9 canvas */
    else if (mad2_ws.hud_unstretched) { th = 720.f; tw = 720.f * t; }
    else { tw = 1280.f; th = 720.f; }
    if (getenv("MAD2_WS_DUMP")) {
        static unsigned nd;
        if (nd++ < 3) {
            fprintf(stderr, "mad2-widescreen: sprite world obj %08x (vt %08x):", sw, rd32(sw));
            for (u32 o = 0xd0; o < 0x160; o += 4) fprintf(stderr, "%s+%x=%g", (o & 15) == 0 ? "\n   " : " ", o, mad2_ws_f(sw + o));
            fprintf(stderr, "\n");
        }
    }
    extern int mad2_sb_own; const float quiet = mad2_sb_own ? 1e5f : 1;          /* the first game's shuffleboard has its own display: this game's shrinks to nothing meanwhile */
    tw *= quiet; th *= quiet;
    float cw = mad2_ws_f(sw + 0x118), ch = mad2_ws_f(sw + 0x11c);
    if (fabsf(cw - tw) > 0.01f || fabsf(ch - th) > 0.01f) {
        if (mad2_ws.n_hud++ < 8 || mad2_ws.verbose)
            fprintf(stderr, "mad2-widescreen: sprite world %.1fx%.1f -> %.1fx%.1f\n", cw, ch, tw, th);
        mad2_ws_wf(sw + 0x118, tw);
        mad2_ws_wf(sw + 0x11c, th);
    }
    tw /= quiet; th /= quiet;
    /* The mouse has its own copy of the canvas size (igWin32KeyboardMouseController::setMouseViewport, set once to 1280x720 next to the sprite
     * world): without this the menus' pointer is off to the side, more the wider the window. */
    static u32 getter; static int looked;
    if (!looked) { looked = 1; Export *e = mad2_ws_export("igDisplay.dll", "?getControllerManager@igWin32ControllerManager@"); if (e && xrc_mem[e->addr] == 0xA1) getter = e->addr; }
    u32 mgr = getter ? rd32(rd32(getter + 1)) : 0, kb = mgr >= 0x10000u ? rd32(mgr + 0x18) : 0;   /* mov eax,[_controllerManager]; ret */
    if (kb >= 0x10000u && rd32(kb) >= 0x10000u) {
        mad2_kb_set = (int)rd32(kb + 0x2c4);
        float mw = mad2_ws_f(kb + 0x2bc), mh = mad2_ws_f(kb + 0x2c0);
        if (mw >= 640.f && mw < 8000.f && mh >= 480.f && (fabsf(mw - tw) > 0.01f || fabsf(mh - th) > 0.01f)) {
            fprintf(stderr, "mad2-widescreen: mouse canvas %.0fx%.0f -> %.0fx%.0f\n", mw, mh, tw, th);
            mad2_ws_wf(kb + 0x2bc, tw); mad2_ws_wf(kb + 0x2c0, th);
        }
    }
}

static float mad2_ws_tanv, mad2_ws_view[16];         /* of the picture as it is drawn: tangent of half the angle from top to bottom, and the view (numbers over things, native_mad1shuffle.h) */
static float mad2_mp_fov, mad2_mp_view[16];          /* the first game's cameras (native_mad1play.h): degrees across at 4:3, 0 = this game's own; the view, 16 numbers from the start of `ctx` */
/* Widen the context at `ctx` (hfov at +0x48, aspect at +0x4c). Returns 1 when it changed, with the old values in *oh/*oa. */
static int mad2_ws_apply(u32 ctx, float t, float *oh, float *oa) {
    float hfov = mad2_ws_f(ctx + 0x48), game_aspect = mad2_ws_f(ctx + 0x4c);
    if (mad2_mp_fov > 5 && game_aspect > .5f && hfov > 1 && hfov < 179) memcpy(xrc_mem + ctx, mad2_mp_view, 64), hfov = 2 * atanf(tanf(mad2_mp_fov * .00872665f) * .75f * game_aspect) * 57.29578f;
    if (!(game_aspect > 0.5f && hfov > 1.f && hfov < 179.f)) return 0;
    const float d2r = 0.017453292f;
    float tan_v = tanf(hfov * 0.5f * d2r) / game_aspect;            /* tan(vertical half-angle) */
    if (mad2_ws.fov_scale > 0.1f && mad2_ws.fov_scale != 1.f) tan_v = tanf(atanf(tan_v) * mad2_ws.fov_scale);
    float nh = 2.f * atanf(tan_v * t) / d2r; mad2_ws_tanv = tan_v; memcpy(mad2_ws_view, xrc_mem + ctx, 64);
    if (!(nh > 1.f && nh < 179.f)) return 0;
    if (fabsf(nh - hfov) < 1e-4f && fabsf(t - game_aspect) < 1e-5f) return 0;   /* already applied */
    if (mad2_ws.verbose || fabsf(mad2_ws.last_aspect - t) > 0.05f) {
        fprintf(stderr, "mad2-widescreen: fov: game hfov=%.2f aspect=%.4f -> hfov=%.2f aspect=%.4f\n", hfov, game_aspect, nh, t);
        mad2_ws.last_aspect = t;
    }
    *oh = hfov; *oa = game_aspect;
    mad2_ws_wf(ctx + 0x48, nh);
    mad2_ws_wf(ctx + 0x4c, t);
    mad2_ws.n_fov++;
    return 1;
}

/* Called first thing in xrc_dispatch when the return address is in a hook window. Only side effects; the dispatch goes on. */
/* Draw distance: every level has its own far plane (golf 500 ft, Island Fever 850, Waterhole 900: ViewportInfo.farClip), and what is behind it is not drawn. MAD2_DRAW_DIST=2
 * multiplies it in the traversal context (+0x44), which the camera's matrix and the culling are both made from; the game's own value stays as it is for the scripts. */
static float mad2_draw_dist(void) { static float k; if (k == 0) { k = mad2_ws_env_float("MAD2_DRAW_DIST", 1); if (!(k >= .05f && k <= 16 /* below 1 only for tests */)) k = 1; } return k; }
static void mad2_ws_far(XCtx *c, u32 ctx, u32 ra) {
    float k = mad2_draw_dist(), f = mad2_ws_f(ctx + 0x44); static float set; if (k == 1 || !(f > 1 && f < 20000) || f == set) return;
    set = f * k; mad2_ws_wf(ctx + 0x44, set);
    if (ra >= 2 && xrc_mem[ra - 2] == 0xFF && xrc_mem[ra - 1] == 0xD2) for (int i = 1; i <= 5; i++) if (mad2_ws_f(c->esp + 4 * i) == f) mad2_ws_wf(c->esp + 4 * i, set);
}
/* Detail distance: the animals have a simpler model for far away (igLod "lodGroup1", 5 to 23 in a level; from 6 m for butterflies to 40 m for elephants, 32 m for the friends). Scenery has none. MAD2_LOD_DIST=2 = the finer ones are shown twice as far away; source/patches/igSg.lod.edit
 * multiplies the square of the distance with this. */
float mad2_lod_near = 1;
static void mad2_lod_setup(void) { float k = mad2_ws_env_float("MAD2_LOD_DIST", 1); if (k >= .02f && k <= 64 /* below 1 only for tests */) mad2_lod_near = 1 / (k * k); }
/* Shadow distance: moving shadows are drawn into one picture of a square of 30 x 30 m around the player (ViewerCommon's updateMatrices: makeOrthographicProjection(-15, 15, -15, 15, 310, 350)
 * and a second one to 10000). MAD2_SHADOW_DIST=2 makes the square twice as wide and the depth range fit; each metre gets fewer points of the picture, so a finer one (MAD2_SHADOW_RES) goes well with it. */
static void mad2_shadow_box(XCtx *c) {
    static float k; if (k == 0) { k = mad2_ws_env_float("MAD2_SHADOW_DIST", 1); if (!(k >= 1 && k <= 8)) k = 1; } if (k == 1) return;
    u32 a = c->esp + 4; if (mad2_ws_f(a) != -15 || mad2_ws_f(a + 4) != 15 || mad2_ws_f(a + 8) != -15 || mad2_ws_f(a + 12) != 15 || mad2_ws_f(a + 16) != 310) return;
    for (int i = 0; i < 4; i++) mad2_ws_wf(a + 4 * i, mad2_ws_f(a + 4 * i) * k);
    float n = 325 - 15 * k; mad2_ws_wf(a + 16, n < 10 ? 10 : n); if (mad2_ws_f(a + 20) == 350) mad2_ws_wf(a + 20, 325 + 25 * k);
}
static void mad2_ws_dispatch(XCtx *c) {
    if (!mad2_ws.on || c->esp <= 0x10000u) return;
    u32 ra = rd32(c->esp);
    int k = -1;
    for (unsigned i = 0; i < mad2_ws_nsites; i++)
        if (ra - mad2_ws_site[i].ret < MAD2_WS_WINDOW) { k = (int)i; break; }
    if (k < 0 || c->ecx < 0x10000u) return;
    float t = mad2_ws_target_aspect();
    if (t <= 0.5f) return;
    u32 ctx = c->ecx + (u32)mad2_ws_site[k].disp;
    mad2_ws_far(c, ctx, ra);
    float oh = 0.f, oa = 0.f;
    int changed = mad2_ws_apply(ctx, t, &oh, &oa);
    /* A virtual call (`call edx`) just before this took hfov, near, aspect as stack arguments loaded before we got here:
     * patch them in place, but only if they still hold the values we replaced. */
    if (changed && ra >= 2 && xrc_mem[ra - 2] == 0xFF && xrc_mem[ra - 1] == 0xD2) {
        u32 *ah = (u32 *)(xrc_mem + c->esp + 4), *aa = (u32 *)(xrc_mem + c->esp + 12);
        union { float f; u32 u; } vh, va, nh2, na;
        vh.f = oh; va.f = oa; nh2.f = mad2_ws_f(ctx + 0x48); na.f = mad2_ws_f(ctx + 0x4c);
        if (*ah == vh.u && *aa == va.u) { *ah = nh2.u; *aa = na.u; }
    }
    mad2_ws_sprite_world(t);
}

/* Diagnostic: MAD2_WS_VPTRACE=1 logs, for two frames, every SetViewport / Clear / BeginScene / EndScene with the draw count between. */
static void mad2_ws_vptrace(int kind, unsigned slot, const u32 *args) {
    /* Every Present: (re)apply the 2D canvas size, so it is in force from the first frame, before the engine lays out
     * any HUD element, instead of only once the first 3D scene has been traversed. */
    if (kind == 1 && slot == 17 && mad2_ws.on) {
        float t = mad2_ws_target_aspect();
        if (t > 0.5f) mad2_ws_sprite_world(t);
    }
    static int on = -1; static unsigned frame, draws, begin_frame;
    if (on < 0) on = getenv("MAD2_WS_VPTRACE") != NULL;
    if (!on || kind != 1) return;
    unsigned s_vp = 47, s_pres = 17, s_clr = 43, s_bs = 41, s_es = 42;
    int d = slot == 81 || slot == 82 || slot == 83 || slot == 84;
    static u32 vs, ps, fvf, decl, tex0;
    if (slot == 92) vs = args[1]; else if (slot == 107) ps = args[1]; else if (slot == 89) fvf = args[1]; else if (slot == 87) decl = args[1];
    else if (slot == 65 && args[1] == 0) tex0 = args[2];
    if (d) { draws++; if (frame >= 700 && frame < 701 && (draws > 376 || (draws > 17 && draws < 20)))
        fprintf(stderr, "vp:   draw#%u slot=%u prim=%u cnt=%u vs=%08x ps=%08x fvf=%08x decl=%08x tex0=%08x\n", draws, slot, args[1], args[slot == 83 || slot == 84 ? 2 : 3], vs, ps, fvf, decl, tex0); return; }
    if (slot == s_pres) { frame++; draws = 0; if (frame >= 700 && frame < 702) fprintf(stderr, "vp: ---- present (frame %u)\n", frame); return; }
    if (frame < 700 || frame >= 702) return;
    if (slot == s_vp) fprintf(stderr, "vp: SetViewport x=%u y=%u w=%u h=%u (draws so far %u)\n", rd32(args[1]), rd32(args[1] + 4), rd32(args[1] + 8), rd32(args[1] + 12), draws);
    else if (slot == s_clr) fprintf(stderr, "vp: Clear flags=%x (draws so far %u)\n", args[3], draws);
    else if (slot == s_bs) fprintf(stderr, "vp: BeginScene (draws so far %u)\n", draws);
    else if (slot == s_es) fprintf(stderr, "vp: EndScene (draws so far %u)\n", draws);
}
#endif
