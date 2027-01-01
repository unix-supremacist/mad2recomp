/* native_menu.h - Nuklear debug menu overlay for the native32 recomp runtime.
 *
 * A recomp-side counterpart to mad2modloader's mad2debugmenu mod: an in-game
 * Nuklear window drawn over the frame on the D3D9 bridge, with live controls
 * for the runtime features and the cheat systems. The UI is driven by SDL3
 * events observed through SDL_AddEventWatch (the runtime already pumps SDL to
 * keep the window alive, so nothing is consumed from the game's event queue),
 * and the menu owns all keyboard/mouse/pad input while it is open.
 *
 * Rendering uses only D3D9 fixed-function calls through the existing native
 * D3D9 bridge (no D3DX, no shaders), saving and restoring every device state
 * it touches and invalidating the runtime's state-set dedupe cache afterwards.
 *
 * Controls / environment:
 *   MAD2_MENU=0          disable the overlay completely
 *   MAD2_MENU_OPEN=1     start with the menu already open (also for testing)
 *   MAD2_MENU_KEY=grave  toggle key: SDL scancode name ("grave", "F9", "tab",
 *                        "`" ...) or a 0xNN scancode; default grave/tilde
 *   MAD2_MENU_DUMP=path  debug: dump one backbuffer PPM while the menu is open
 *   MAD2_MENU_DUMP_AT=N  debug: only dump once present count >= N (default 1)
 */
#ifndef MAD2_NATIVE_MENU_H
#define MAD2_NATIVE_MENU_H

#include <SDL3/SDL.h>

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_INCLUDE_STANDARD_VARARGS
/* Nuklear relies on getenv() in a couple of places? Keep the runtime's cached
 * getenv macro intact; only literal environment lookups are used here. */
#define NK_IMPLEMENTATION
#include "third_party/nuklear/nuklear.h"
#include "native_uitext.h"

/* ---- D3D9 fixed-function constants (values from the D3D9 SDK) ---------- */
#define MAD2_D3DFVF_XYZ_DIFFUSE_TEX1 0x00000142u /* XYZ | DIFFUSE | TEX1 */
#define MAD2_D3DPT_TRIANGLELIST 4u
#define MAD2_D3DFMT_A8R8G8B8 21u
#define MAD2_D3DFMT_INDEX16 101u
#define MAD2_D3DPOOL_DEFAULT 0u
#define MAD2_D3DUSAGE_DYNAMIC 0x00000200u

#define MAD2_D3DTS_VIEW 2u
#define MAD2_D3DTS_PROJECTION 3u
#define MAD2_D3DTS_WORLD 256u

#define MAD2_D3DRS_ZENABLE 7u
#define MAD2_D3DRS_ZWRITEENABLE 14u
#define MAD2_D3DRS_ALPHATESTENABLE 15u
#define MAD2_D3DRS_SRCBLEND 19u
#define MAD2_D3DRS_DESTBLEND 20u
#define MAD2_D3DRS_CULLMODE 22u
#define MAD2_D3DRS_ALPHABLENDENABLE 27u
#define MAD2_D3DRS_FOGENABLE 28u
#define MAD2_D3DRS_STENCILENABLE 52u
#define MAD2_D3DRS_LIGHTING 137u
#define MAD2_D3DRS_COLORWRITEENABLE 168u
#define MAD2_D3DRS_BLENDOP 171u
#define MAD2_D3DRS_SCISSORTESTENABLE 174u
#define MAD2_D3DRS_SRGBWRITEENABLE 194u
#define MAD2_D3DRS_SEPARATEALPHABLENDENABLE 206u
#define MAD2_D3DRS_BLENDOPALPHA 209u
#define MAD2_D3DBLEND_SRCALPHA 5u
#define MAD2_D3DBLEND_INVSRCALPHA 6u
#define MAD2_D3DBLENDOP_ADD 1u
#define MAD2_D3DCULL_NONE 1u

#define MAD2_D3DSAMP_ADDRESSU 1u
#define MAD2_D3DSAMP_ADDRESSV 2u
#define MAD2_D3DSAMP_MAGFILTER 5u
#define MAD2_D3DSAMP_MINFILTER 6u
#define MAD2_D3DSAMP_MIPFILTER 7u
#define MAD2_D3DTADDRESS_CLAMP 3u
#define MAD2_D3DTEXF_LINEAR 2u

#define MAD2_D3DTSS_COLOROP 1u
#define MAD2_D3DTSS_COLORARG1 2u
#define MAD2_D3DTSS_COLORARG2 3u
#define MAD2_D3DTSS_ALPHAOP 4u
#define MAD2_D3DTSS_ALPHAARG1 5u
#define MAD2_D3DTSS_ALPHAARG2 6u
#define MAD2_D3DTSS_TEXCOORDINDEX 11u
#define MAD2_D3DTOP_MODULATE 4u
#define MAD2_D3DTOP_DISABLE 1u
#define MAD2_D3DTA_TEXTURE 2u
#define MAD2_D3DTA_DIFFUSE 0u

typedef struct {
    u32 X, Y, Width, Height;
    float MinZ, MaxZ;
} Mad2D3DViewport9;
typedef struct {
    int Pitch;
    u32 pBits;     /* a guest address */
} Mad2D3DLockedRect;
typedef struct {
    int left, top, right, bottom;
} Mad2D3DRect;
typedef struct {
    float m[4][4];
} Mad2D3DMatrix;
typedef struct {
    float position[3];
    u8 col[4];
    float uv[2];
} Mad2MenuVertex;

/* ---- state ------------------------------------------------------------- */
#define MAD2_MENU_EVQ 512
#define MAD2_MENU_MAX_SLOTS 10

typedef struct {
    u32 type;
    u32 scancode, key, mod, down, repeat;
    u32 button, clicks;
    float x, y, wx, wy;
    char text[32];
} Mad2MenuEv;

enum { MAD2_MEV_KEY = 1, MAD2_MEV_TEXT, MAD2_MEV_MOTION, MAD2_MEV_BUTTON, MAD2_MEV_WHEEL };

typedef struct {
    int enabled;
    int inited;
    int ui_ready;
    int gfx_ready;
    volatile int open;
    volatile int toggle_pending;
    u32 toggle_sc;
    char toggle_name[32];

    u32 dev, dev_w, dev_h;
    struct nk_context ctx;
    struct nk_buffer cmds;
    struct nk_font_atlas atlas;
    struct nk_font *font, *bold;
    float scale;          /* the menu is laid out for a picture of 720 lines and grows with it */
    u32 cup_tex;
    struct nk_draw_null_texture tex_null;
    u32 texture;

    /* SDL function pointers resolved from the runtime's loaded SDL3. */
    SDL_EventFilter dummy_filter_unused;
    bool (SDLCALL *add_event_watch)(SDL_EventFilter, void *);
    bool (SDLCALL *start_text_input)(SDL_Window *);
    bool (SDLCALL *stop_text_input)(SDL_Window *);
    SDL_MouseButtonFlags (SDLCALL *get_mouse_state)(float *, float *);
    bool (SDLCALL *get_window_size)(SDL_Window *, int *, int *);
    SDL_Scancode (SDLCALL *get_scancode_from_name)(const char *);
    const char *(SDLCALL *get_scancode_name)(SDL_Scancode);

    pthread_mutex_t ev_mu;
    Mad2MenuEv evq[MAD2_MENU_EVQ];
    unsigned ev_head, ev_count;

    char category[64];
    int dump_done;
    int which;               /* 0 = the recomp menu, 1 = the achievements, a window of their own */
    u32 ach_sc; char ach_name[32]; volatile u32 armed; volatile int ach_pending, ach_close;      /* its key; opens and closes when a key is let go, so that the game never sees it */
    unsigned long long last_frame_ns;
    float fps;
} Mad2MenuState;

static Mad2MenuState g_menu;
static int mad2_touch_event(const SDL_Event *ev); static void mad2_touch_init(void); static void mad2_touch_draw(u32 dev, u32 w, u32 h); static int mad2_touch_screen(void);
static int mad2_settings_on(void); static void mad2_menu_render_settings(struct nk_context *ctx);      /* native_settings.h */
           /* native_touch.h */
static struct { u16 b; s16 ly, ry; } mad2_ui_pad[4];      /* what the controllers hold, also while a menu keeps it from the game (native_xinput.h) */

/* Lua modloader hooks (native_lua.h is included after native_menu.h). */
static int mad2_lua_page_count(void);
static int mad2_lua_page_active(int i);
static const char *mad2_lua_page_title(int i);
static int mad2_lua_page_find(const char *title);
static void mad2_lua_page_render(int i, struct nk_context *ctx);
static void mad2_lua_on_device(u32 dev, u32 w, u32 h);
static void mad2_lua_on_reset_before(u32 dev);
static void mad2_lua_on_reset_after(u32 dev, u32 w, u32 h);
static void mad2_lua_on_frame(u32 dev, u32 w, u32 h, double dt);
static void mad2_mp_hud(u32 dev, u32 w, u32 h);          /* native_mad1play.h */
static void mad2_sb_hud(u32 dev, u32 w, u32 h);          /* native_mad1shuffle.h */
static void mad2_ach_hud(u32 dev, u32 w, u32 h, double dt);      /* native_achievements.h */
static void mad2_ach_window(struct nk_context *ctx, int w, int h, float dt);
static int mad2_ach_on(void);
static void mad2_ach_key(u32 scancode, int down);
static void mad2_ach_pad(u16 held, u16 pressed, float stick);
static int mad2_lua_mod_count(void);
static const char *mad2_lua_mod_id(int i);
static const char *mad2_lua_mod_name(int i);
static const char *mad2_lua_mods_dir(void);
static int mad2_lua_mod_enabled(int i);
static int mad2_lua_mod_errors(int i);
static int mad2_lua_mod_set_enabled(int i, int enable);
static int mad2_lua_mod_reload(int i);
static int mad2_lua_mods_reload_all(void);
static int mad2_lua_mods_set_all(int enable);

static unsigned mad2_menu_dx_slot(int iface, const char *name);
static void mad2_mouse_apply_capture(void);

static void mad2_menu_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void mad2_menu_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "mad2-menu: ");
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

static int mad2_menu_is_open(void) { return g_menu.open; }

/* ---- tiny helpers ------------------------------------------------------ */
static int mad2_menu_clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ---- D3D9 bridge calls ------------------------------------------------- */
typedef struct {
    unsigned GetFVF, SetFVF, GetRenderState, SetRenderState;
    unsigned GetTextureStageState, SetTextureStageState;
    unsigned GetSamplerState, SetSamplerState;
    unsigned GetTexture, SetTexture;
    unsigned GetTransform, SetTransform;
    unsigned SetViewport, GetViewport, SetScissorRect, GetScissorRect;
    unsigned DrawIndexedPrimitiveUP, DrawPrimitiveUP, CreateTexture, GetRenderTarget;
    unsigned GetVertexShader, SetVertexShader, GetPixelShader, SetPixelShader;
    unsigned GetVertexDeclaration, SetVertexDeclaration;
    unsigned TexLockRect, TexUnlockRect, Release;
} Mad2MenuDxSlots;
static Mad2MenuDxSlots g_dxslot;

static unsigned mad2_menu_dx_slot(int iface, const char *name) {
    const Mad2D3DInterface *d = &mad2_d3d_ifaces[iface];
    for (unsigned i = 0; i < d->n; i++)
        if (!strcmp(d->methods[i].name, name)) return i;
    return ~0u;
}
static void mad2_menu_dx_resolve_slots(void) {
    g_dxslot.GetFVF = mad2_menu_dx_slot(1, "GetFVF");
    g_dxslot.SetFVF = mad2_menu_dx_slot(1, "SetFVF");
    g_dxslot.GetRenderState = mad2_menu_dx_slot(1, "GetRenderState");
    g_dxslot.SetRenderState = mad2_menu_dx_slot(1, "SetRenderState");
    g_dxslot.GetTextureStageState = mad2_menu_dx_slot(1, "GetTextureStageState");
    g_dxslot.SetTextureStageState = mad2_menu_dx_slot(1, "SetTextureStageState");
    g_dxslot.GetSamplerState = mad2_menu_dx_slot(1, "GetSamplerState");
    g_dxslot.SetSamplerState = mad2_menu_dx_slot(1, "SetSamplerState");
    g_dxslot.GetTexture = mad2_menu_dx_slot(1, "GetTexture");
    g_dxslot.SetTexture = mad2_menu_dx_slot(1, "SetTexture");
    g_dxslot.GetTransform = mad2_menu_dx_slot(1, "GetTransform");
    g_dxslot.SetTransform = mad2_menu_dx_slot(1, "SetTransform");
    g_dxslot.SetViewport = mad2_menu_dx_slot(1, "SetViewport");
    g_dxslot.GetViewport = mad2_menu_dx_slot(1, "GetViewport");
    g_dxslot.SetScissorRect = mad2_menu_dx_slot(1, "SetScissorRect");
    g_dxslot.GetScissorRect = mad2_menu_dx_slot(1, "GetScissorRect");
    g_dxslot.DrawIndexedPrimitiveUP = mad2_menu_dx_slot(1, "DrawIndexedPrimitiveUP");
    g_dxslot.DrawPrimitiveUP = mad2_menu_dx_slot(1, "DrawPrimitiveUP");
    g_dxslot.CreateTexture = mad2_menu_dx_slot(1, "CreateTexture");
    g_dxslot.GetRenderTarget = mad2_menu_dx_slot(1, "GetRenderTarget");
    g_dxslot.GetVertexShader = mad2_menu_dx_slot(1, "GetVertexShader");
    g_dxslot.SetVertexShader = mad2_menu_dx_slot(1, "SetVertexShader");
    g_dxslot.GetPixelShader = mad2_menu_dx_slot(1, "GetPixelShader");
    g_dxslot.SetPixelShader = mad2_menu_dx_slot(1, "SetPixelShader");
    g_dxslot.GetVertexDeclaration = mad2_menu_dx_slot(1, "GetVertexDeclaration");
    g_dxslot.SetVertexDeclaration = mad2_menu_dx_slot(1, "SetVertexDeclaration");
    g_dxslot.TexLockRect = mad2_menu_dx_slot(3, "LockRect");
    g_dxslot.TexUnlockRect = mad2_menu_dx_slot(3, "UnlockRect");
    g_dxslot.Release = mad2_menu_dx_slot(1, "Release");
}

static u32 mad2_menu_dx_invoke(u32 obj, unsigned slot, const u32 *args, unsigned argc) {
    if (!obj || slot == ~0u) return 0x8876086cu;
    u32 vt = rd32(obj);
    if (vt < 0x10000u) return 0x8876086cu;
    u32 fn = rd32(vt + slot * 4u);
    if (fn < 0x10000u) return 0x8876086cu;
    return mad2_native_invoke(fn, args, argc);
}
static void mad2_menu_dx_release(u32 obj) {
    if (!obj || g_dxslot.Release == ~0u) return;
    u32 a[1] = { obj };
    mad2_menu_dx_invoke(obj, g_dxslot.Release, a, 1);
}
static void mad2_menu_set_rs(u32 dev, u32 state, u32 value) {
    u32 a[3] = { dev, state, value };
    mad2_menu_dx_invoke(dev, g_dxslot.SetRenderState, a, 3);
}
static u32 mad2_menu_get_rs(u32 dev, u32 state, u32 *out) {
    u32 a[3] = { dev, state, H2G(out) };
    return mad2_menu_dx_invoke(dev, g_dxslot.GetRenderState, a, 3);
}
static void mad2_menu_set_tss(u32 dev, u32 stage, u32 type, u32 value) {
    u32 a[4] = { dev, stage, type, value };
    mad2_menu_dx_invoke(dev, g_dxslot.SetTextureStageState, a, 4);
}
static u32 mad2_menu_get_tss(u32 dev, u32 stage, u32 type, u32 *out) {
    u32 a[4] = { dev, stage, type, H2G(out) };
    return mad2_menu_dx_invoke(dev, g_dxslot.GetTextureStageState, a, 4);
}
static void mad2_menu_set_ss(u32 dev, u32 sampler, u32 type, u32 value) {
    u32 a[4] = { dev, sampler, type, value };
    mad2_menu_dx_invoke(dev, g_dxslot.SetSamplerState, a, 4);
}
static u32 mad2_menu_get_ss(u32 dev, u32 sampler, u32 type, u32 *out) {
    u32 a[4] = { dev, sampler, type, H2G(out) };
    return mad2_menu_dx_invoke(dev, g_dxslot.GetSamplerState, a, 4);
}

/* ---- graphics resources ------------------------------------------------ */
static void mad2_menu_release_texture(void) {
    if (g_menu.texture) {
        mad2_menu_dx_release(g_menu.texture);
        g_menu.texture = 0;
    }
    if (g_menu.cup_tex) { mad2_menu_dx_release(g_menu.cup_tex); g_menu.cup_tex = 0; }
    if (g_menu.gfx_ready) {
        nk_font_atlas_clear(&g_menu.atlas);
        if (g_menu.ui_ready) g_menu.ctx.style.font = NULL;
        g_menu.font = g_menu.bold = NULL;
    }
    g_menu.gfx_ready = 0;
}

static int mad2_menu_create_font_texture(void) {
    if (!g_menu.dev || !g_menu.ui_ready) return 0;
    int w = 0, h = 0;
    nk_font_atlas_init_default(&g_menu.atlas);
    nk_font_atlas_begin(&g_menu.atlas);
    { const char *e = getenv("MAD2_MENU_SCALE"); float s = e ? (float)atof(e) : 0; g_menu.scale = s >= .5f && s <= 6 ? s : mad2_touch_screen() ? g_menu.dev_h / 460.0f /* for fingers */ : g_menu.dev_h > 720 ? g_menu.dev_h / 720.0f : 1; }
    const float px = floorf(15.0f * g_menu.scale + .5f);
    g_menu.font = ui_font_add(&g_menu.atlas, 0, px); g_menu.bold = ui_font_add(&g_menu.atlas, 1, px);
    const void *image = nk_font_atlas_bake(&g_menu.atlas, &w, &h, NK_FONT_ATLAS_RGBA32);
    if (!image || w <= 0 || h <= 0) {
        mad2_menu_log("font atlas bake failed (%dx%d)\n", w, h);
        nk_font_atlas_clear(&g_menu.atlas);
        return 0;
    }
    u32 tex = 0;
    u32 ca[9] = { g_menu.dev, (u32)w, (u32)h, 1u, MAD2_D3DUSAGE_DYNAMIC, MAD2_D3DFMT_A8R8G8B8,
                  MAD2_D3DPOOL_DEFAULT, H2G(&tex), 0u };
    u32 hr = mad2_menu_dx_invoke(g_menu.dev, g_dxslot.CreateTexture, ca, 9);
    if ((s32)hr < 0 || !tex) {
        mad2_menu_log("CreateTexture %dx%d failed hr=%08x\n", w, h, hr);
        nk_font_atlas_clear(&g_menu.atlas);
        return 0;
    }
    Mad2D3DLockedRect lr;
    memset(&lr, 0, sizeof lr);
    u32 la[5] = { tex, 0u, H2G(&lr), 0u, 0u };
    hr = mad2_menu_dx_invoke(tex, g_dxslot.TexLockRect, la, 5);
    if ((s32)hr < 0 || !lr.pBits) {
        mad2_menu_log("LockRect font texture failed hr=%08x\n", hr);
        mad2_menu_dx_release(tex);
        nk_font_atlas_clear(&g_menu.atlas);
        return 0;
    }
    for (int y = 0; y < h; y++)
        memcpy((char *)G2H(lr.pBits) + (size_t)y * (size_t)lr.Pitch,
               (const char *)image + (size_t)y * (size_t)w * 4u, (size_t)w * 4u);
    u32 ua[2] = { tex, 0u };
    mad2_menu_dx_invoke(tex, g_dxslot.TexUnlockRect, ua, 2);
    g_menu.texture = tex;
    nk_font_atlas_end(&g_menu.atlas, nk_handle_ptr((void *)(uintptr_t)tex), &g_menu.tex_null);
    if (g_menu.font) g_menu.font->handle.height = px / g_menu.scale;      /* laid out small, seen big */
    if (g_menu.bold) g_menu.bold->handle.height = px / g_menu.scale;
    if (g_menu.font) g_menu.ctx.style.font = &g_menu.font->handle;
    else if (g_menu.atlas.default_font) g_menu.ctx.style.font = &g_menu.atlas.default_font->handle;
    g_menu.gfx_ready = 1;
    mad2_menu_log("font atlas %dx%d tex=%08x\n", w, h, tex);
    return 1;
}

static void mad2_menu_init_ui(void) {
    if (g_menu.ui_ready) return;
    g_menu.ui_ready = 1;
    nk_init_default(&g_menu.ctx, NULL);
    nk_buffer_init_default(&g_menu.cmds);
    g_menu.ctx.delta_time_seconds = 1.0f / 60.0f;
    /* Default checkbox cursor color is nearly indistinguishable from its background. */
    g_menu.ctx.style.checkbox.cursor_normal = nk_style_item_color(nk_rgb(255, 215, 90));
    g_menu.ctx.style.checkbox.cursor_hover = nk_style_item_color(nk_rgb(255, 235, 140));
    g_menu.ctx.style.checkbox.text_background = nk_rgba(0, 0, 0, 0);
    nk_input_begin(&g_menu.ctx);
    snprintf(g_menu.category, sizeof g_menu.category, "%s", mad2_settings_on() ? "Settings" : "Graphics");
    const char *page = getenv("MAD2_MENU_PAGE");
    if (page && !strcasecmp(page, "Achievements")) g_menu.which = 1;
    else if (page && *page) snprintf(g_menu.category, sizeof g_menu.category, "%s", page);
}

/* ---- SDL event capture ------------------------------------------------- */
/* window position -> place in the picture (the fullscreen modes stretch the picture over the monitor) */
static void mad2_menu_mouse(float *x, float *y) {
    int rw = 0, rh = 0, w = 0, h = 0;
    if (!g_menu.get_window_size || !g_menu.get_window_size((SDL_Window *)MAD2_SDLWIN, &rw, &rh) || rw <= 0 || rh <= 0) return;
    mad2_native_window_size(&w, &h); *x *= (float)w / rw; *y *= (float)h / rh;
}

static void mad2_menu_mouse_ui(float *x, float *y) { mad2_menu_mouse(x, y); if (g_menu.scale > 0) { *x /= g_menu.scale; *y /= g_menu.scale; } }      /* -> place in the menu's layout */

static bool SDLCALL mad2_menu_event_watch(void *userdata, SDL_Event *ev) {
    (void)userdata;
    if (ev && mad2_touch_event(ev)) return true;
    if (!g_menu.enabled || !ev) return true;
    if (ev->type == SDL_EVENT_KEY_DOWN && (ev->key.scancode == g_menu.toggle_sc || ev->key.scancode == SDL_SCANCODE_AC_BACK /* Android: back */)) {
        if (!ev->key.repeat) { if (ev->key.scancode == SDL_SCANCODE_AC_BACK && g_menu.open && g_menu.which == 1) g_menu.ach_close = 1; else g_menu.toggle_pending = 1; }
        return true;
    }
    {   /* the achievements: Tab, and Esc closes them */
        int k = ev->type == SDL_EVENT_KEY_DOWN || ev->type == SDL_EVENT_KEY_UP, here = g_menu.open && g_menu.which == 1; u32 sc = k ? (u32)ev->key.scancode : 0;
        if (k && ((sc == g_menu.ach_sc && (!g_menu.open || here)) || (sc == SDL_SCANCODE_ESCAPE && here)) && mad2_ach_on()) {
            if (ev->type == SDL_EVENT_KEY_UP) { if (g_menu.armed == sc) { g_menu.armed = 0; if (here) g_menu.ach_close = 1; else g_menu.ach_pending = 1; } }
            else if (!ev->key.repeat) g_menu.armed = ev->key.mod & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI) ? 0 : sc;      /* (Alt+Tab is the desktop's) */
            return true;
        }
    }
    if (!g_menu.open) return true;
    Mad2MenuEv me;
    memset(&me, 0, sizeof me);
    switch (ev->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        me.type = MAD2_MEV_KEY;
        me.scancode = (u32)ev->key.scancode;
        me.key = (u32)ev->key.key;
        me.mod = (u32)ev->key.mod;
        me.down = ev->key.down ? 1u : 0u;
        me.repeat = ev->key.repeat ? 1u : 0u;
        break;
    case SDL_EVENT_TEXT_INPUT: {
        me.type = MAD2_MEV_TEXT;
        const char *s = ev->text.text ? ev->text.text : "";
        size_t n = 0;
        while (s[n] && n + 1 < sizeof me.text) { me.text[n] = s[n]; n++; }
        me.text[n] = 0;
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        me.type = MAD2_MEV_MOTION;
        me.x = ev->motion.x; me.y = ev->motion.y; mad2_menu_mouse_ui(&me.x, &me.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        me.type = MAD2_MEV_BUTTON;
        me.button = ev->button.button;
        me.down = ev->button.down ? 1u : 0u;
        me.clicks = ev->button.clicks;
        me.x = ev->button.x; me.y = ev->button.y; mad2_menu_mouse_ui(&me.x, &me.y);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        me.type = MAD2_MEV_WHEEL;
        me.wx = ev->wheel.x; me.wy = ev->wheel.y;
        break;
    default:
        return true;
    }
    pthread_mutex_lock(&g_menu.ev_mu);
    if (g_menu.ev_count < MAD2_MENU_EVQ) {
        g_menu.evq[(g_menu.ev_head + g_menu.ev_count) % MAD2_MENU_EVQ] = me;
        g_menu.ev_count++;
    }
    pthread_mutex_unlock(&g_menu.ev_mu);
    return true;
}

static unsigned mad2_menu_evq_drain(Mad2MenuEv *out, unsigned max) {
    unsigned n = 0;
    pthread_mutex_lock(&g_menu.ev_mu);
    while (n < max && g_menu.ev_count > 0) {
        out[n++] = g_menu.evq[g_menu.ev_head];
        g_menu.ev_head = (g_menu.ev_head + 1) % MAD2_MENU_EVQ;
        g_menu.ev_count--;
    }
    pthread_mutex_unlock(&g_menu.ev_mu);
    return n;
}
static void mad2_menu_evq_clear(void) {
    pthread_mutex_lock(&g_menu.ev_mu);
    g_menu.ev_head = 0;
    g_menu.ev_count = 0;
    pthread_mutex_unlock(&g_menu.ev_mu);
}

static void mad2_menu_set_open(int open) {
    if (!g_menu.enabled) return;
    open = open ? 1 : 0;
    if (g_menu.open == open) return;
    g_menu.open = open;
    if (open) {
        mad2_menu_evq_clear();
        g_menu.toggle_pending = 0;
        if (g_menu.start_text_input && mad2_native_window && !g_menu.which && !mad2_touch_screen() /* the phone's keyboard would cover it all */)
            g_menu.start_text_input((SDL_Window *)MAD2_SDLWIN);
        mad2_mouse_apply_capture();
        /* Seed Nuklear's pointer with the current SDL mouse position. */
        if (g_menu.get_mouse_state && g_menu.ui_ready) {
            float fx = 0, fy = 0;
            g_menu.get_mouse_state(&fx, &fy); mad2_menu_mouse_ui(&fx, &fy);
            nk_input_motion(&g_menu.ctx, (int)fx, (int)fy);
        }
        mad2_menu_log("menu opened (%ux%u, toggle sc=%u)\n", g_menu.dev_w, g_menu.dev_h, g_menu.toggle_sc);
    } else {
        if (g_menu.stop_text_input && mad2_native_window)
            g_menu.stop_text_input((SDL_Window *)MAD2_SDLWIN);
        mad2_menu_evq_clear();
        if (g_menu.ui_ready) {
            for (int k = 0; k < NK_KEY_MAX; k++) nk_input_key(&g_menu.ctx, (enum nk_keys)k, nk_false);
            for (int b = 0; b < NK_BUTTON_MAX; b++)
                nk_input_button(&g_menu.ctx, (enum nk_buttons)b, g_menu.ctx.input.mouse.pos.x,
                                g_menu.ctx.input.mouse.pos.y, nk_false);
        }
        mad2_mouse_apply_capture();
        mad2_menu_log("menu closed\n");
    }
}

/* The achievements with a controller: Select opens and closes them, when it is let go; together with Start it belongs to others (igt_timer.lua). */
static void mad2_menu_pad(void) {
    static u16 was; static int sel, back; u16 b = 0; int ly = 0; for (int i = 0; i < 4; i++) { b |= mad2_ui_pad[i].b; if (abs(mad2_ui_pad[i].ly) > abs(ly)) ly = mad2_ui_pad[i].ly; if (abs(mad2_ui_pad[i].ry) > abs(ly)) ly = mad2_ui_pad[i].ry; }
    u16 down = b & ~was, up = was & ~b; was = b; const int here = g_menu.open && g_menu.which == 1; if (!mad2_ach_on()) return;
    if (down & 0x20) sel = 1; if (b & 0x10) sel = 0;
    if (up & 0x20 && sel) { sel = 0; if (here) g_menu.ach_close = 1; else if (!g_menu.open) g_menu.ach_pending = 1; }
    if (!here) { back = 0; return; }
    if (down & 0x2000) back = 1; if (up & 0x2000 && back) back = 0, g_menu.ach_close = 1;
    mad2_ach_pad(b, down, abs(ly) < 8000 ? 0 : ly / 32767.f);
}

/* ---- key parsing ------------------------------------------------------- */
static u32 mad2_menu_parse_key(const char *s, char *name_out, size_t name_n) {
    u32 sc = 53; /* SDL_SCANCODE_GRAVE */
    if (s && *s) {
        const char *p = s;
        while (*p == ' ' || *p == '\t') p++;
        if (!strcasecmp(p, "grave") || !strcasecmp(p, "backtick") || !strcasecmp(p, "tilde") || !strcmp(p, "`") ||
            !strcasecmp(p, "`/~") || !strcasecmp(p, "keygrave")) {
            sc = 53;
        } else if (!strcasecmp(p, "tab")) sc = 43;
        else if (!strcasecmp(p, "space")) sc = 44;
        else if (!strcasecmp(p, "home")) sc = 74;
        else if (!strcasecmp(p, "insert")) sc = 73;
        else if (!strcasecmp(p, "pause")) sc = 72;
        else if (!strcasecmp(p, "delete")) sc = 76;
        else if (p[0] == 'F' || p[0] == 'f') {
            char *end = NULL;
            long n = strtol(p + 1, &end, 10);
            if (end && *end == 0 && n >= 1 && n <= 12) sc = (u32)(58 + n - 1);
            else if (g_menu.get_scancode_from_name && g_menu.get_scancode_from_name(p) != SDL_SCANCODE_UNKNOWN)
                sc = (u32)g_menu.get_scancode_from_name(p);
        } else if ((p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))) {
            char *end = NULL;
            unsigned long v = strtoul(p, &end, 0);
            if (end && *end == 0 && v > 0 && v < 512) sc = (u32)v;
        } else if (g_menu.get_scancode_from_name) {
            SDL_Scancode got = g_menu.get_scancode_from_name(p);
            if (got != SDL_SCANCODE_UNKNOWN) sc = (u32)got;
        }
    }
    if (name_out && name_n) {
        const char *nm = NULL;
        if (g_menu.get_scancode_name) nm = g_menu.get_scancode_name((SDL_Scancode)sc);
        if (!nm || !*nm) nm = sc == 53 ? "`" : "?";
        snprintf(name_out, name_n, "%s", nm);
    }
    return sc;
}

static void mad2_menu_init_sdl(void) {
    if (!mad2_native_sdl) return;
    g_menu.add_event_watch = (bool (SDLCALL *)(SDL_EventFilter, void *))dlsym(mad2_native_sdl, "SDL_AddEventWatch");
    g_menu.start_text_input = (bool (SDLCALL *)(SDL_Window *))dlsym(mad2_native_sdl, "SDL_StartTextInput");
    g_menu.stop_text_input = (bool (SDLCALL *)(SDL_Window *))dlsym(mad2_native_sdl, "SDL_StopTextInput");
    g_menu.get_mouse_state = (SDL_MouseButtonFlags (SDLCALL *)(float *, float *))dlsym(mad2_native_sdl, "SDL_GetMouseState");
    g_menu.get_window_size = (bool (SDLCALL *)(SDL_Window *, int *, int *))dlsym(mad2_native_sdl, "SDL_GetWindowSize");
    g_menu.get_scancode_from_name = (SDL_Scancode (SDLCALL *)(const char *))dlsym(mad2_native_sdl, "SDL_GetScancodeFromName");
    g_menu.get_scancode_name = (const char *(SDLCALL *)(SDL_Scancode))dlsym(mad2_native_sdl, "SDL_GetScancodeName");
    (void)g_menu.dummy_filter_unused; mad2_touch_init();
    if (g_menu.add_event_watch) g_menu.add_event_watch(mad2_menu_event_watch, NULL);
}

static void mad2_menu_on_device(u32 dev, u32 w, u32 h) {
    if (!g_menu.inited) {
        g_menu.inited = 1;
        const char *off = getenv("MAD2_MENU");
        int menu_on = !(off && (!strcmp(off, "0") || !strcasecmp(off, "off")));
        g_menu.enabled = menu_on ? 1 : 0;
        mad2_menu_dx_resolve_slots();
        if (menu_on) {
            pthread_mutex_init(&g_menu.ev_mu, NULL);
            mad2_menu_init_sdl();
            g_menu.toggle_sc = mad2_menu_parse_key(getenv("MAD2_MENU_KEY"), g_menu.toggle_name, sizeof g_menu.toggle_name);
            { const char *k = getenv("MAD2_ACH_KEY"); g_menu.ach_sc = mad2_menu_parse_key(k && *k ? k : "tab", g_menu.ach_name, sizeof g_menu.ach_name); }
            mad2_menu_init_ui();
            mad2_d3d_dedupe_reset();
            mad2_menu_log("overlay ready: toggle=%s (sc=%u)\n", g_menu.toggle_name, g_menu.toggle_sc);
        } else {
            snprintf(g_menu.toggle_name, sizeof g_menu.toggle_name, "`");
            g_menu.toggle_sc = 53;
            snprintf(g_menu.category, sizeof g_menu.category, "%s", mad2_settings_on() ? "Settings" : "Graphics");
        }
    }
    g_menu.dev = dev;
    if (w && h) { g_menu.dev_w = w; g_menu.dev_h = h; }
    if (!g_menu.dev_w) { g_menu.dev_w = 1024; g_menu.dev_h = 768; }
    if (g_menu.enabled == 1 && !g_menu.open) {
        /* MAD2_MENU_OPEN=1: start opened for automated checks / screenshots. */
        const char *o = getenv("MAD2_MENU_OPEN");
        if (o && *o && strcmp(o, "0") && !g_menu.dump_done) {
            mad2_menu_set_open(1);
        }
    }
    mad2_lua_on_device(dev, g_menu.dev_w, g_menu.dev_h);
}

static void mad2_menu_on_reset_before(u32 dev) {
    mad2_lua_on_reset_before(dev);
    if (g_menu.enabled != 1) return;
    mad2_menu_release_texture();
}
static void mad2_menu_on_reset_after(u32 dev, u32 w, u32 h) {
    if (dev) g_menu.dev = dev;
    if (w && h) { g_menu.dev_w = w; g_menu.dev_h = h; }
    g_menu.gfx_ready = 0;
    mad2_lua_on_reset_after(dev, g_menu.dev_w, g_menu.dev_h);
    if (g_menu.enabled == 1)
        mad2_menu_log("device reset, backbuffer %ux%u\n", g_menu.dev_w, g_menu.dev_h);
}

/* ---- UI: Graphics ------------------------------------------------------ */
static void mad2_menu_render_graphics(struct nk_context *ctx) {
    int ws_ok = mad2_ws_nsites > 0 && mad2_ws.iface != 0;
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Widescreen / HUD", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    {
        int v = mad2_ws.on ? 1 : 0, before = v;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "Widescreen (Hor+)", NK_TEXT_LEFT);
        if (ws_ok) {
            nk_checkbox_label(ctx, v ? "On" : "Off", &v);
            if (v != before) {
                mad2_ws.on = v;
                mad2_menu_log("widescreen %s\n", v ? "ON" : "off");
            }
        } else nk_label_colored(ctx, "unavailable", NK_TEXT_LEFT, nk_rgb(180, 120, 120));
    }
    {
        int v = mad2_ws.hud_unstretched ? 1 : 0, before = v;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "Unstretched HUD canvas", NK_TEXT_LEFT);
        if (ws_ok) {
            nk_checkbox_label(ctx, v ? "On" : "Off", &v);
            if (v != before) { mad2_ws.hud_unstretched = v; mad2_menu_log("widescreen HUD %s\n", v ? "unstretched" : "stretched"); }
        } else nk_label_colored(ctx, "unavailable", NK_TEXT_LEFT, nk_rgb(180, 120, 120));
    }
    {
        float f = mad2_ws.fov_scale > 0.1f ? mad2_ws.fov_scale : 1.0f, before = f;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "Vertical FOV scale", NK_TEXT_LEFT);
        if (ws_ok) {
            nk_property_float(ctx, "#", 0.50f, &f, 1.50f, 0.05f, 0.005f);
            if (f != before) {
                if (f < 0.5f) f = 0.5f;
                mad2_ws.fov_scale = f;
                mad2_menu_log("widescreen FOV scale = %.2f\n", f);
            }
        } else nk_label(ctx, "-", NK_TEXT_LEFT);
    }
    {
        float f = mad2_ws.aspect_override, before = f;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "Aspect override (0=window)", NK_TEXT_LEFT);
        if (ws_ok) {
            nk_property_float(ctx, "#", 0.0f, &f, 3.50f, 0.01f, 0.002f);
            if (f != before) {
                if (f < 0.1f) f = 0.0f;
                mad2_ws.aspect_override = f;
                mad2_menu_log("widescreen aspect override = %.3f\n", f);
            }
        } else nk_label(ctx, "-", NK_TEXT_LEFT);
    }
    {
        char buf[96];
        snprintf(buf, sizeof buf, "Window aspect: %.3f (sites=%u, hfov updates=%lu, hud updates=%lu)",
                 (double)(ws_ok ? mad2_ws_target_aspect() : 0.0f), mad2_ws_nsites, mad2_ws.n_fov, mad2_ws.n_hud);
        nk_layout_row_dynamic(ctx, 16, 1);
        nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(160, 160, 160));
    }
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Game logic", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    {
        static int rate = 60; if (mad2_eng.on) rate = mad2_eng.on; int v = mad2_eng.on != 0, on = v, n = rate;
        nk_layout_row_dynamic(ctx, 24, 2); nk_label(ctx, "Fixed rate (to compare)", NK_TEXT_LEFT);
        if (mad2_eng.tick) nk_checkbox_label(ctx, v ? "On" : "Off", &v); else nk_label_colored(ctx, "unavailable", NK_TEXT_LEFT, nk_rgb(180, 120, 120));
        nk_layout_row_dynamic(ctx, 24, 2); nk_label(ctx, "  steps a second", NK_TEXT_LEFT); nk_property_int(ctx, "#", 10, &n, 1000, 5, 1.0f);
        if (n != rate || v != on) { rate = n; mad2_eng.on = v ? rate : 0; if (v) mad2_menu_log("game logic: %d steps a second\n", rate); else mad2_menu_log("game logic: a step for every picture\n"); }
        struct { const char *t; int *v; int inv; } o[] = { { "  smooth pictures in between", &mad2_eng.smooth, 0 }, { "No speed boost out of a landing", &mad2_eng.slide, 1 } };
        for (int i = 0; i < 2; i++) {
            int v = *o[i].v ^ o[i].inv, before = v; nk_layout_row_dynamic(ctx, 24, 2); nk_label(ctx, o[i].t, NK_TEXT_LEFT);
            if (mad2_eng.tick) nk_checkbox_label(ctx, v ? "On" : "Off", &v); else nk_label_colored(ctx, "unavailable", NK_TEXT_LEFT, nk_rgb(180, 120, 120));
            if (v != before) { *o[i].v = v ^ o[i].inv; mad2_menu_log("%s: %s\n", o[i].t, v ? "on" : "off"); }
        }
    }
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Renderer workarounds", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    {
        int v = mad2_sf.alpha_on ? 1 : 0, before = v;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "Shadow fix: alpha-test off in pass", NK_TEXT_LEFT);
        nk_checkbox_label(ctx, v ? "On" : "Off", &v);
        if (v != before) { mad2_sf.alpha_on = v; mad2_menu_log("shadow alpha-test fix %s\n", v ? "ON" : "off"); }
    }
    {
        int v = mad2_sf.remap_on ? 1 : 0, before = v;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "Depth format remap", NK_TEXT_LEFT);
        nk_checkbox_label(ctx, v ? "On" : "Off", &v);
        if (v != before) { mad2_sf.remap_on = v; mad2_menu_log("depth remap %s\n", v ? "ON" : "off"); }
    }
    nk_layout_row_dynamic(ctx, 18, 1);
    nk_label_colored(ctx, "Depth remap applies to new surfaces; alpha-test fix is immediate.",
                     NK_TEXT_LEFT, nk_rgb(160, 160, 160));
    {
        char buf[96];
        snprintf(buf, sizeof buf, "Backbuffer: %ux%u   Shadow passes seen: %lu", g_menu.dev_w, g_menu.dev_h, mad2_sf.n_passes);
        nk_layout_row_dynamic(ctx, 16, 1);
        nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(160, 160, 160));
    }
    nk_layout_row_dynamic(ctx, 24, 1);
    if (nk_button_label(ctx, "Reset graphics defaults")) {
        mad2_ws.on = 1; mad2_ws.hud_unstretched = 1; mad2_ws.fov_scale = 1.0f; mad2_ws.aspect_override = 0.0f;
        mad2_sf.alpha_on = 1; mad2_sf.remap_on = 1;
        mad2_eng.on = 0; mad2_eng.smooth = 1; mad2_eng.slide = 1;
        mad2_menu_log("graphics defaults restored\n");
    }
}

/* ---- UI: Runtime ------------------------------------------------------- */
static void mad2_menu_render_runtime(struct nk_context *ctx) {
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Recomp runtime options (live)", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    int oob_ok = mad2_oob.t_cfg != 0;
    {
        int mode = !mad2_oob.on ? 0 : (mad2_oob_gate.always ? 2 : 1);
        int before = mode;
        nk_layout_row_dynamic(ctx, 24, 2);
        nk_label(ctx, "PS2 OOB Warp (0=Off 1=Gated 2=Always)", NK_TEXT_LEFT);
        if (oob_ok) {
            nk_property_int(ctx, "#", 0, &mode, 2, 1, 1.0f);
            if (mode != before) {
                mad2_oob.on = mode != 0 ? 1 : 0;
                mad2_oob_gate.always = mode == 2 ? 1 : 0;
                mad2_menu_log("OOB warp mode = %d (%s)\n", mode, mode == 0 ? "off" : mode == 1 ? "cheat-gated" : "always");
            }
        } else {
            nk_label_colored(ctx, "unavailable", NK_TEXT_LEFT, nk_rgb(180, 120, 120));
        }
    }
    nk_layout_row_dynamic(ctx, 18, 1);
    nk_label_colored(ctx, "Gated: needs Cheat_Debug_Upwarp=2. Always: ignores the cheat.",
                     NK_TEXT_LEFT, nk_rgb(160, 160, 160));
    {
        char buf[160];
        snprintf(buf, sizeof buf, "OOB probes: %lu  player: %lu  no-ground: %lu  warps: %lu",
                 mad2_oob.n_calls, mad2_oob.n_player, mad2_oob.n_none, mad2_oob.n_warps);
        nk_layout_row_dynamic(ctx, 16, 1);
        nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(150, 150, 150));
    }
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Settings", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    {
        char buf[128];
        snprintf(buf, sizeof buf, "Menu toggle key: %s (scancode %u; env MAD2_MENU_KEY)", g_menu.toggle_name, g_menu.toggle_sc);
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, buf, NK_TEXT_LEFT);
    }
    {
        int found = 0;
        for (int i = 0; i < CV_N; i++) {
            u32 o = mad2_cv[i].obj;
            if (o && rd32(o + 8) == mad2_cv[i].strp) found++;
        }
        char buf[128];
        snprintf(buf, sizeof buf, "Cheatvars thread: %s   Cheats found: %d/%d",
                 mad2_cv_on_flag ? "running" : "disabled", found, CV_N);
        nk_layout_row_dynamic(ctx, 18, 1);
        nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(160, 160, 160));
    }
    {
        char lv[96], buf[160];
        pthread_mutex_lock(&mad2_cv_lvl_mu);
        snprintf(lv, sizeof lv, "%s", mad2_cv_level[0] ? mad2_cv_level : "(none)");
        pthread_mutex_unlock(&mad2_cv_lvl_mu);
        snprintf(buf, sizeof buf, "Current level: %s", lv);
        nk_layout_row_dynamic(ctx, 32, 1);
        nk_label_colored_wrap(ctx, buf, nk_rgb(160, 160, 160));
    }
    {
        char sd[1024], buf[1200];
        mad2_save_dir(sd, sizeof sd);
        snprintf(buf, sizeof buf, "Save directory: %s", sd);
        nk_layout_row_dynamic(ctx, 56, 1);
        nk_label_colored_wrap(ctx, buf, nk_rgb(160, 160, 160));
    }
    nk_layout_row_dynamic(ctx, 24, 1);
    if (nk_button_label(ctx, "Reset runtime defaults")) {
        mad2_oob.on = oob_ok ? 1 : 0;
        mad2_oob_gate.always = 0;
        mad2_menu_log("runtime defaults restored\n");
    }
}

/* ---- UI: Diagnostics --------------------------------------------------- */
static void mad2_menu_render_diagnostics(struct nk_context *ctx) {
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Diagnostics", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    char buf[256];
    snprintf(buf, sizeof buf, "FPS: %.1f   Present count: %u   Backbuffer: %ux%u",
             (double)g_menu.fps, mad2_native_presents, g_menu.dev_w, g_menu.dev_h);
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label(ctx, buf, NK_TEXT_LEFT);
    if (g_menu.get_window_size && mad2_native_window) {
        int ww = 0, wh = 0;
        g_menu.get_window_size((SDL_Window *)MAD2_SDLWIN, &ww, &wh);
        snprintf(buf, sizeof buf, "SDL window: %dx%d   Toggle: %s   Menu build: %s %s", ww, wh,
                 g_menu.toggle_name, __DATE__, __TIME__);
        nk_layout_row_dynamic(ctx, 18, 1);
        nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(160, 160, 160));
    }
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label_colored(ctx, "Modules", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    static const char *names[] = {
        "AlchemyCommonLib.dll", "ActorInfoLib.dll", "ViewerCommonLib.dll", "ScriptInfoLib.dll",
        "ViewportInfoLib.dll", "TfbHavokLibrary.dll",
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        Module *m = module_by_name(names[i]);
        if (m) snprintf(buf, sizeof buf, "%-24s base=%08x size=%08x", names[i], m->base, m->size);
        else snprintf(buf, sizeof buf, "%-24s not loaded", names[i]);
        nk_layout_row_dynamic(ctx, 17, 1);
        nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(170, 170, 170));
    }
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label_colored(ctx, "Feature status", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    snprintf(buf, sizeof buf, "Widescreen: %s (sites=%u)  HUD unstretched: %s  FOVscale: %.2f  Aspect override: %.2f",
             mad2_ws.on ? "on" : "off", mad2_ws_nsites, mad2_ws.hud_unstretched ? "on" : "off",
             (double)mad2_ws.fov_scale, (double)mad2_ws.aspect_override);
    nk_layout_row_dynamic(ctx, 34, 1);
    nk_label_colored_wrap(ctx, buf, nk_rgb(170, 170, 170));
    snprintf(buf, sizeof buf, "Shadow fix: alpha=%s remap=%s  passes=%lu remaps=%lu",
             mad2_sf.alpha_on ? "on" : "off", mad2_sf.remap_on ? "on" : "off", mad2_sf.n_passes, mad2_sf.n_remap);
    nk_layout_row_dynamic(ctx, 18, 1);
    nk_label_colored_wrap(ctx, buf, nk_rgb(170, 170, 170));
    snprintf(buf, sizeof buf, "OOB: on=%d gated=%d probes=%lu warps=%lu",
             mad2_oob.on, !mad2_oob_gate.always, mad2_oob.n_calls, mad2_oob.n_warps);
    nk_layout_row_dynamic(ctx, 34, 1);
    nk_label_colored_wrap(ctx, buf, nk_rgb(170, 170, 170));
    {
        char modlist[512];
        size_t pos = 0;
        modlist[0] = 0;
        int nm = mad2_lua_mod_count();
        for (int i = 0; i < nm && pos + 8 < sizeof modlist; i++)
            pos += (size_t)snprintf(modlist + pos, sizeof modlist - pos, "%s%s", i ? ", " : "", mad2_lua_mod_id(i));
        snprintf(buf, sizeof buf, "Lua mods loaded: %d%s%s", nm, nm ? " -- " : "", modlist);
        nk_layout_row_dynamic(ctx, 34, 1);
        nk_label_colored_wrap(ctx, buf, nk_rgb(170, 170, 170));
    }
}

/* ---- UI: Mods (Lua modloader management) ------------------------------- */
static void mad2_menu_render_mods(struct nk_context *ctx) {
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Lua mods (live enable/disable/reload)", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    char buf[256];
    snprintf(buf, sizeof buf, "Directory: %s   Mods: %d", mad2_lua_mods_dir(), mad2_lua_mod_count());
    nk_layout_row_dynamic(ctx, 34, 1);
    nk_label_colored_wrap(ctx, buf, nk_rgb(160, 160, 160));
    nk_layout_row_dynamic(ctx, 58, 1);
    nk_label_colored_wrap(ctx, "Toggle a mod checkbox to live-unload it or load/reload it from disk. Reload re-reads the .lua file and runs init() again. Mods are off until switched on; the choice is kept (mods/data/enabled_mods.txt) and is the same as in the launcher.", nk_rgb(160, 160, 160));
    nk_layout_row_dynamic(ctx, 6, 1);
    nk_spacing(ctx, 1);
    int nmods = mad2_lua_mod_count();
    if (nmods == 0) {
        nk_layout_row_dynamic(ctx, 24, 1);
        nk_label_colored(ctx, "No Lua mods found (put .lua files in mods/ or set MAD2_MODS_DIR).", NK_TEXT_LEFT, nk_rgb(180, 120, 120));
    } else {
        float ratios[3] = { 0.34f, 0.42f, 0.24f };
        for (int i = 0; i < nmods; i++) {
            nk_layout_row(ctx, NK_DYNAMIC, 25.0f, 3, ratios);
            const char *name = mad2_lua_mod_name(i);
            const char *id = mad2_lua_mod_id(i);
            int enabled = mad2_lua_mod_enabled(i);
            int before = enabled;
            nk_bool active = (nk_bool)(enabled ? 1 : 0);
            nk_checkbox_label(ctx, name, &active);
            int want = active ? 1 : 0;
            if (want != before) {
                mad2_lua_mod_set_enabled(i, want);
                enabled = mad2_lua_mod_enabled(i);
            }
            int errs = mad2_lua_mod_errors(i);
            if (errs > 0) {
                snprintf(buf, sizeof buf, "%s (errors %d)", id, errs);
                nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(220, 140, 100));
            } else if (enabled) {
                snprintf(buf, sizeof buf, "%s [enabled]", id);
                nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(160, 210, 160));
            } else {
                snprintf(buf, sizeof buf, "%s [disabled]", id);
                nk_label_colored(ctx, buf, NK_TEXT_LEFT, nk_rgb(150, 150, 150));
            }
            if (nk_button_label(ctx, "Reload")) mad2_lua_mod_reload(i);
        }
        nk_layout_row_dynamic(ctx, 6, 1);
        nk_spacing(ctx, 1);
        nk_layout_row_dynamic(ctx, 24, 3);
        if (nk_button_label(ctx, "Enable all")) mad2_lua_mods_set_all(1);
        if (nk_button_label(ctx, "Disable all")) mad2_lua_mods_set_all(0);
        if (nk_button_label(ctx, "Reload all")) mad2_lua_mods_reload_all();
    }
    nk_layout_row_dynamic(ctx, 6, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 34, 1);
    nk_label_colored_wrap(ctx, "Tip: use Reload after editing a mod's .lua file in another window; state is recreated by init().", nk_rgb(160, 160, 160));
}

/* ---- UI: Help ---------------------------------------------------------- */
static void mad2_menu_help_para(struct nk_context *ctx, const char *text, float h) {
    nk_layout_row_dynamic(ctx, h, 1);
    nk_label_colored_wrap(ctx, text, nk_rgb(190, 190, 190));
}
static void mad2_menu_render_help(struct nk_context *ctx) {
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "Mad2 Recomp Nuklear menu", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    mad2_menu_help_para(ctx, "Press the toggle key (default: grave/tilde `) to open or close this menu. While it is open, keyboard, mouse and gamepad input are blocked from the game.", 48);
    mad2_menu_help_para(ctx, "Drag the title bar to move the window; drag the bottom-right corner to resize it; use the mouse wheel to scroll long pages.", 34);
    mad2_menu_help_para(ctx, "Click a value in a property widget and drag it, or click the arrows, or click it to type a number and press Enter.", 34);
    nk_layout_row_dynamic(ctx, 6, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label_colored(ctx, "Environment variables", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    mad2_menu_help_para(ctx, "MAD2_MENU=0 disables the Nuklear menu (Lua mods and HUDs still run). MAD2_MENU_OPEN=1 starts with the menu open.", 34);
    mad2_menu_help_para(ctx, "MAD2_MENU_KEY=grave|F1..F12|tab|0xNN selects the toggle key.", 18);
    mad2_menu_help_para(ctx, "MAD2_MENU_PAGE=Live Cheats starts on a given page.", 18);
    mad2_menu_help_para(ctx, "MAD2_MENU_DUMP=<path.ppm> dumps one backbuffer frame (debugging).", 18);
    mad2_menu_help_para(ctx, "MAD2_MODS_DIR=<dir> overrides the Lua mods directory (default ./mods; see MODS.md).", 34);
    nk_layout_row_dynamic(ctx, 6, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label_colored(ctx, "Pages", NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    mad2_menu_help_para(ctx, "Graphics: live widescreen/HUD/FOV and renderer workaround switches.", 18);
    mad2_menu_help_para(ctx, "Achievements: the list, what is unlocked and how far you are; switches the notices off.", 18);
    mad2_menu_help_para(ctx, "Runtime: OOB warp mode, current level, save dir and status.", 18);
    mad2_menu_help_para(ctx, "Mods: toggle Lua mods live (unload/load from disk), Reload re-reads a .lua file and runs init(); disabled mods persist in mods/data/disabled_mods.txt.", 46);
    mad2_menu_help_para(ctx, "Lua mod pages (from mods/*.lua; shared libraries in mods/lib/): the shipped Lua mods add Live Cheats, Player Coords editor + HUD, Save Editor, IGT Timer, Input Display, Game Effects and Input Chaos pages plus HUD overlays.", 58);
    mad2_menu_help_para(ctx, "Diagnostics: FPS, module bases, feature counters and loaded Lua mods.", 34);
}

/* ---- main UI ----------------------------------------------------------- */
#define MAD2_MENU_MAX_CATEGORIES 32

static void mad2_menu_build_ui(struct nk_context *ctx, int screen_w, int screen_h) {
    float w = 860.0f, h = 580.0f;
    if (w > screen_w - 40) w = (float)(screen_w - 40);
    if (h > screen_h - 40) h = (float)(screen_h - 40);
    if (w < 320.0f) w = 320.0f;
    if (h < 240.0f) h = 240.0f;
    float x = (screen_w - w) * 0.5f, y = (screen_h - h) * 0.5f;
    static int of_w, of_h; if (of_w != screen_w || of_h != screen_h) { if (of_w && nk_window_find(ctx, "Mad2 Debug Menu (Recomp)")) nk_window_set_bounds(ctx, "Mad2 Debug Menu (Recomp)", nk_rect(x, y, w, h)); of_w = screen_w; of_h = screen_h; }      /* another size of the picture: into the middle, and it fits */
    if (nk_begin(ctx, "Mad2 Debug Menu (Recomp)", nk_rect(x, y, w, h),
                 NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE)) {
        struct nk_rect bounds = nk_window_get_bounds(ctx);
        float content_h = bounds.h - 56.0f;
        if (content_h < 100.0f) content_h = 100.0f;
        const char *cats[MAD2_MENU_MAX_CATEGORIES];
        int ncat = 0;
        if (mad2_settings_on()) cats[ncat++] = "Settings";
        cats[ncat++] = "Graphics";
        cats[ncat++] = "Mods";
        int npages = mad2_lua_page_count();
        for (int i = 0; i < npages && ncat < MAD2_MENU_MAX_CATEGORIES - 6; i++)
            if (mad2_lua_page_active(i)) cats[ncat++] = mad2_lua_page_title(i);
        cats[ncat++] = "Runtime";
        cats[ncat++] = "Diagnostics";
        cats[ncat++] = "Help";
        int found_sel = 0;
        for (int i = 0; i < ncat; i++) if (!strcmp(cats[i], g_menu.category)) found_sel = 1;
        if (!found_sel) snprintf(g_menu.category, sizeof g_menu.category, "%s", mad2_settings_on() ? "Settings" : "Graphics");
        float ratios[2] = { 0.27f, 0.73f };
        nk_layout_row(ctx, NK_DYNAMIC, content_h, 2, ratios);
        if (nk_group_begin(ctx, "categories", NK_WINDOW_BORDER)) {
            nk_layout_row_dynamic(ctx, 25, 1);
            if (mad2_touch_screen() && nk_button_label(ctx, "Back to the game")) g_menu.toggle_pending = 1;
            for (int i = 0; i < ncat; i++) {
                int selected = !strcmp(g_menu.category, cats[i]);
                if (nk_selectable_label(ctx, cats[i], NK_TEXT_LEFT, &selected) && selected)
                    snprintf(g_menu.category, sizeof g_menu.category, "%s", cats[i]);
            }
            nk_group_end(ctx);
        }
        if (nk_group_begin(ctx, "content", NK_WINDOW_BORDER)) {
            if (!strcmp(g_menu.category, "Settings")) mad2_menu_render_settings(ctx);
            else if (!strcmp(g_menu.category, "Graphics")) mad2_menu_render_graphics(ctx);
            else if (!strcmp(g_menu.category, "Mods")) mad2_menu_render_mods(ctx);
            else if (!strcmp(g_menu.category, "Runtime")) mad2_menu_render_runtime(ctx);
            else if (!strcmp(g_menu.category, "Diagnostics")) mad2_menu_render_diagnostics(ctx);
            else if (!strcmp(g_menu.category, "Help")) mad2_menu_render_help(ctx);
            else {
                int pi = mad2_lua_page_find(g_menu.category);
                if (pi >= 0) mad2_lua_page_render(pi, ctx);
                else mad2_menu_render_help(ctx);
            }
            nk_group_end(ctx);
        }
    }
    nk_end(ctx);
}

/* ---- input translation ------------------------------------------------- */
static void mad2_menu_feed_text(struct nk_context *ctx, const char *s) {
    while (*s) {
        const unsigned char *p = (const unsigned char *)s;
        nk_rune r = p[0];
        int n = 1;
        if ((p[0] & 0xE0) == 0xC0 && p[1]) { r = p[0] & 0x1F; n = 2; }
        else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) { r = p[0] & 0x0F; n = 3; }
        else if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { r = p[0] & 0x07; n = 4; }
        for (int i = 1; i < n; i++) r = (r << 6) | (p[i] & 0x3F);
        s += n;
        nk_input_unicode(ctx, r);
    }
}

static void mad2_menu_feed_event(struct nk_context *ctx, const Mad2MenuEv *e) {
    if (e->type == MAD2_MEV_TEXT) {
        mad2_menu_feed_text(ctx, e->text);
    } else if (e->type == MAD2_MEV_MOTION) {
        nk_input_motion(ctx, (int)e->x, (int)e->y);
    } else if (e->type == MAD2_MEV_WHEEL) {
        nk_input_scroll(ctx, nk_vec2(e->wx, e->wy));
    } else if (e->type == MAD2_MEV_BUTTON) {
        enum nk_buttons btn = NK_BUTTON_LEFT;
        switch (e->button) {
        case SDL_BUTTON_LEFT: btn = NK_BUTTON_LEFT; break;
        case SDL_BUTTON_MIDDLE: btn = NK_BUTTON_MIDDLE; break;
        case SDL_BUTTON_RIGHT: btn = NK_BUTTON_RIGHT; break;
        case SDL_BUTTON_X1: btn = NK_BUTTON_X1; break;
        case SDL_BUTTON_X2: btn = NK_BUTTON_X2; break;
        default: return;
        }
        nk_input_button(ctx, btn, (int)e->x, (int)e->y, e->down ? nk_true : nk_false);
        if (btn == NK_BUTTON_LEFT && e->down && e->clicks >= 2)
            nk_input_button(ctx, NK_BUTTON_DOUBLE, (int)e->x, (int)e->y, nk_true);
        if (btn == NK_BUTTON_LEFT && !e->down)
            nk_input_button(ctx, NK_BUTTON_DOUBLE, (int)e->x, (int)e->y, nk_false);
    } else if (e->type == MAD2_MEV_KEY) {
        int down = e->down ? 1 : 0;
        int ctrl = (e->mod & SDL_KMOD_CTRL) != 0;
        enum nk_keys key = NK_KEY_NONE;
        if (ctrl) {
            switch (e->key) {
            case SDLK_A: key = NK_KEY_TEXT_SELECT_ALL; break;
            case SDLK_C: key = NK_KEY_COPY; break;
            case SDLK_V: key = NK_KEY_PASTE; break;
            case SDLK_X: key = NK_KEY_CUT; break;
            case SDLK_Z: key = NK_KEY_TEXT_UNDO; break;
            case SDLK_Y: key = NK_KEY_TEXT_REDO; break;
            case SDLK_LEFT: key = NK_KEY_TEXT_WORD_LEFT; break;
            case SDLK_RIGHT: key = NK_KEY_TEXT_WORD_RIGHT; break;
            default: break;
            }
        }
        if (key == NK_KEY_NONE) {
            switch (e->key) {
            case SDLK_LSHIFT: case SDLK_RSHIFT: key = NK_KEY_SHIFT; break;
            case SDLK_LCTRL: case SDLK_RCTRL: key = NK_KEY_CTRL; break;
            case SDLK_LALT: case SDLK_RALT: key = NK_KEY_ALT; break;
            case SDLK_DELETE: key = NK_KEY_DEL; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: key = NK_KEY_ENTER; break;
            case SDLK_TAB: key = NK_KEY_TAB; break;
            case SDLK_BACKSPACE: key = NK_KEY_BACKSPACE; break;
            case SDLK_UP: key = NK_KEY_UP; break;
            case SDLK_DOWN: key = NK_KEY_DOWN; break;
            case SDLK_LEFT: key = NK_KEY_LEFT; break;
            case SDLK_RIGHT: key = NK_KEY_RIGHT; break;
            case SDLK_HOME: nk_input_key(ctx, NK_KEY_TEXT_START, down); nk_input_key(ctx, NK_KEY_SCROLL_START, down); return;
            case SDLK_END: nk_input_key(ctx, NK_KEY_TEXT_END, down); nk_input_key(ctx, NK_KEY_SCROLL_END, down); return;
            case SDLK_PAGEUP: key = NK_KEY_SCROLL_UP; break;
            case SDLK_PAGEDOWN: key = NK_KEY_SCROLL_DOWN; break;
            case SDLK_F1: key = NK_KEY_F1; break;
            case SDLK_F2: key = NK_KEY_F2; break;
            case SDLK_F3: key = NK_KEY_F3; break;
            case SDLK_F4: key = NK_KEY_F4; break;
            case SDLK_F5: key = NK_KEY_F5; break;
            case SDLK_F6: key = NK_KEY_F6; break;
            case SDLK_F7: key = NK_KEY_F7; break;
            case SDLK_F8: key = NK_KEY_F8; break;
            case SDLK_F9: key = NK_KEY_F9; break;
            case SDLK_F10: key = NK_KEY_F10; break;
            case SDLK_F11: key = NK_KEY_F11; break;
            case SDLK_F12: key = NK_KEY_F12; break;
            default: break;
            }
        }
        if (key != NK_KEY_NONE) {
            if (e->repeat && down) nk_input_key(ctx, key, nk_false);
            nk_input_key(ctx, key, down ? nk_true : nk_false);
        }
    }
}

/* ---- D3D9 render ------------------------------------------------------- */
static void mad2_menu_get_projection(int width, int height, Mad2D3DMatrix *out) {
    memset(out, 0, sizeof *out);
    const float L = 0.5f, R = (float)width + 0.5f, T = 0.5f, B = (float)height + 0.5f;
    out->m[0][0] = 2.0f / (R - L);
    out->m[1][1] = 2.0f / (T - B);
    out->m[3][0] = (R + L) / (L - R);
    out->m[3][1] = (T + B) / (B - T);
    out->m[3][3] = 1.0f;
}
static void mad2_menu_identity(Mad2D3DMatrix *m) {
    memset(m, 0, sizeof *m);
    m->m[0][0] = m->m[1][1] = m->m[2][2] = m->m[3][3] = 1.0f;
}

static void mad2_menu_dump_backbuffer(u32 dev, unsigned present) {
    const char *path = getenv("MAD2_MENU_DUMP");
    if (!path || !*path || g_menu.dump_done) return;
    const char *at = getenv("MAD2_MENU_DUMP_AT");
    unsigned want = at && *at ? (unsigned)strtoul(at, NULL, 0) : 1u;
    if (present < want) return;
    u32 srf = 0;
    u32 ra[5] = { dev, 0u, 0u, 0u, H2G(&srf) };
    if (mad2_menu_dx_invoke(dev, mad2_menu_dx_slot(1, "GetBackBuffer"), ra, 5) != 0 || !srf) return;
    u32 desc[8] = {0};
    u32 da[2] = { srf, H2G(desc) };
    if (mad2_menu_dx_invoke(srf, mad2_menu_dx_slot(2, "GetDesc"), da, 2) == 0) {
        u32 w = desc[6], h = desc[7];
        Mad2D3DLockedRect lr;
        memset(&lr, 0, sizeof lr);
        u32 la[4] = { srf, H2G(&lr), 0u, 1u };
        u32 lock_slot = mad2_menu_dx_slot(2, "LockRect");
        if (w && h && w < 4096 && h < 4096 && mad2_menu_dx_invoke(srf, lock_slot, la, 4) == 0 && lr.pBits && lr.Pitch) {
            FILE *f = fopen(path, "wb");
            if (f) {
                u32 stride = (u32)(lr.Pitch < 0 ? -lr.Pitch : lr.Pitch);
                fprintf(f, "P6\n%u %u\n255\n", w, h);
                const unsigned char *row = (const unsigned char *)G2H(lr.pBits);
                for (u32 y = 0; y < h; y++, row += stride)
                    for (u32 x = 0; x < w; x++) {
                        const unsigned char *q = row + 4u * x;
                        unsigned char rgb[3] = { q[2], q[1], q[0] };
                        fwrite(rgb, 1, 3, f);
                    }
                fclose(f);
                mad2_menu_log("dumped backbuffer %ux%u to %s (present=%u)\n", w, h, path, present);
            }
            mad2_menu_dx_invoke(srf, mad2_menu_dx_slot(2, "UnlockRect"), (u32[]){ srf }, 1);
        }
    }
    mad2_menu_dx_release(srf);
    g_menu.dump_done = 1;
}

static void *mad2_menu_pages(void *p, size_t n, int get) {      /* whole pages, apart from the heap */
#ifdef _WIN32
    if (get) return VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    VirtualFree(p, 0, MEM_RELEASE); return NULL;
#else
    if (get) { void *q = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return q == MAP_FAILED ? NULL : q; }
    munmap(p, n); return NULL;
#endif
}

static void mad2_menu_draw(struct nk_context *ctx, u32 dev, u32 w, u32 h) {
    struct nk_buffer vbuf, ebuf;
    nk_buffer_init_default(&vbuf);
    nk_buffer_init_default(&ebuf);
    struct nk_convert_config config;
    memset(&config, 0, sizeof config);
    static const struct nk_draw_vertex_layout_element layout[] = {
        { NK_VERTEX_POSITION, NK_FORMAT_FLOAT, NK_OFFSETOF(Mad2MenuVertex, position) },
        { NK_VERTEX_COLOR, NK_FORMAT_B8G8R8A8, NK_OFFSETOF(Mad2MenuVertex, col) },
        { NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT, NK_OFFSETOF(Mad2MenuVertex, uv) },
        { NK_VERTEX_LAYOUT_END }
    };
    config.vertex_layout = layout;
    config.vertex_size = sizeof(Mad2MenuVertex);
    config.vertex_alignment = NK_ALIGNOF(Mad2MenuVertex);
    config.global_alpha = 1.0f;
    config.shape_AA = NK_ANTI_ALIASING_ON;
    config.line_AA = NK_ANTI_ALIASING_ON;
    config.circle_segment_count = 22;
    config.curve_segment_count = 22;
    config.arc_segment_count = 22;
    config.tex_null = g_menu.tex_null;
    nk_flags conv = nk_convert(ctx, &g_menu.cmds, &vbuf, &ebuf, &config);
    if (conv != NK_CONVERT_SUCCESS) {
        mad2_menu_log("nk_convert failed (%u)\n", (unsigned)conv);
        nk_buffer_free(&vbuf);
        nk_buffer_free(&ebuf);
        nk_clear(ctx);
        nk_buffer_clear(&g_menu.cmds);
        return;
    }

    /* Draw from a copy (z has to be set, see below), and hand over only the vertices of each command. */
    static unsigned char *arena; static size_t arena_size;
    size_t vbytes = vbuf.needed, ebytes = ebuf.needed, need = ((vbytes + 63) & ~(size_t)63) + 2 * ebytes + 128;
    if (need > arena_size) {
        if (arena) mad2_menu_pages(arena, arena_size, 0);
        arena_size = (need * 2 + 65535) & ~(size_t)65535; arena = mad2_menu_pages(NULL, arena_size, 1);
        if (!arena) { arena_size = 0; nk_buffer_free(&vbuf); nk_buffer_free(&ebuf); nk_clear(ctx); nk_buffer_clear(&g_menu.cmds); return; }
    }
    unsigned char *vsrc = arena; nk_draw_index *isrc = (nk_draw_index *)(arena + ((vbytes + 63) & ~(size_t)63)), *irel = (nk_draw_index *)((unsigned char *)isrc + ((ebytes + 15) & ~(size_t)15));
    memcpy(vsrc, nk_buffer_memory_const(&vbuf), vbytes); memcpy(isrc, nk_buffer_memory_const(&ebuf), ebytes);
    /* Nuklear writes x and y only. z was whatever the memory held before, and a z that is not a number makes the card drop the triangle: letters and buttons with holes. */
    for (size_t q = 0; q < vbytes / sizeof(Mad2MenuVertex); q++) ((Mad2MenuVertex *)vsrc)[q].position[2] = 0;
    /* To the size of the picture; letters and pictures (four corners in a row that have a place in a texture) on whole dots, everything else as it comes. */
    { Mad2MenuVertex *v = (Mad2MenuVertex *)vsrc; size_t nv = vbytes / sizeof *v; const float s = g_menu.scale, nu = g_menu.tex_null.uv.x, nw = g_menu.tex_null.uv.y;
      for (size_t q = 0; q < nv; q++) { v[q].position[0] *= s; v[q].position[1] *= s; }
      for (size_t q = 0; q + 4 <= nv; ) {
          int img = 1; for (int k = 0; k < 4 && img; k++) img = v[q + k].uv[0] != nu || v[q + k].uv[1] != nw; if (!img) { q++; continue; }
          float dx = floorf(v[q].position[0] + .5f) - v[q].position[0], dy = floorf(v[q].position[1] + .5f) - v[q].position[1];
          for (int k = 0; k < 4; k++) { v[q + k].position[0] = floorf(v[q + k].position[0] + dx + .5f); v[q + k].position[1] = floorf(v[q + k].position[1] + dy + .5f); } q += 4; } }

    /* Save state. */
    static const u32 rs_ids[] = {
        MAD2_D3DRS_ZENABLE, MAD2_D3DRS_ZWRITEENABLE, MAD2_D3DRS_ALPHATESTENABLE,
        MAD2_D3DRS_SRCBLEND, MAD2_D3DRS_DESTBLEND, MAD2_D3DRS_CULLMODE,
        MAD2_D3DRS_ALPHABLENDENABLE, MAD2_D3DRS_FOGENABLE, MAD2_D3DRS_STENCILENABLE,
        MAD2_D3DRS_LIGHTING, MAD2_D3DRS_COLORWRITEENABLE,
        MAD2_D3DRS_BLENDOP, MAD2_D3DRS_SCISSORTESTENABLE, MAD2_D3DRS_SRGBWRITEENABLE,
        MAD2_D3DRS_SEPARATEALPHABLENDENABLE, MAD2_D3DRS_BLENDOPALPHA,
    };
    enum { RS_N = sizeof rs_ids / sizeof rs_ids[0] };
    u32 saved_rs[RS_N];
    for (unsigned i = 0; i < RS_N; i++) saved_rs[i] = 0, mad2_menu_get_rs(dev, rs_ids[i], &saved_rs[i]);
    static const u32 tss0_ids[] = {
        MAD2_D3DTSS_COLOROP, MAD2_D3DTSS_COLORARG1, MAD2_D3DTSS_COLORARG2,
        MAD2_D3DTSS_ALPHAOP, MAD2_D3DTSS_ALPHAARG1, MAD2_D3DTSS_ALPHAARG2, MAD2_D3DTSS_TEXCOORDINDEX,
    };
    enum { TSS0_N = sizeof tss0_ids / sizeof tss0_ids[0] };
    u32 saved_tss0[TSS0_N];
    for (unsigned i = 0; i < TSS0_N; i++) saved_tss0[i] = 0, mad2_menu_get_tss(dev, 0, tss0_ids[i], &saved_tss0[i]);
    u32 saved_tss1_color = 0, saved_tss1_alpha = 0;
    mad2_menu_get_tss(dev, 1, MAD2_D3DTSS_COLOROP, &saved_tss1_color);
    mad2_menu_get_tss(dev, 1, MAD2_D3DTSS_ALPHAOP, &saved_tss1_alpha);
    static const u32 ss0_ids[] = {
        MAD2_D3DSAMP_ADDRESSU, MAD2_D3DSAMP_ADDRESSV,
        MAD2_D3DSAMP_MAGFILTER, MAD2_D3DSAMP_MINFILTER, MAD2_D3DSAMP_MIPFILTER,
    };
    enum { SS0_N = sizeof ss0_ids / sizeof ss0_ids[0] };
    u32 saved_ss0[SS0_N];
    for (unsigned i = 0; i < SS0_N; i++) saved_ss0[i] = 0, mad2_menu_get_ss(dev, 0, ss0_ids[i], &saved_ss0[i]);
    u32 saved_fvf = 0, saved_vs = 0, saved_ps = 0, saved_vdecl = 0, saved_tex0 = 0;
    u32 tmp[2];
    tmp[1] = H2G(&saved_fvf);
    { u32 a[2] = { dev, H2G(&saved_fvf) }; mad2_menu_dx_invoke(dev, g_dxslot.GetFVF, a, 2); }
    { u32 a[2] = { dev, H2G(&saved_vs) }; mad2_menu_dx_invoke(dev, g_dxslot.GetVertexShader, a, 2); }
    { u32 a[2] = { dev, H2G(&saved_ps) }; mad2_menu_dx_invoke(dev, g_dxslot.GetPixelShader, a, 2); }
    { u32 a[2] = { dev, H2G(&saved_vdecl) }; mad2_menu_dx_invoke(dev, g_dxslot.GetVertexDeclaration, a, 2); }
    { u32 a[3] = { dev, 0u, H2G(&saved_tex0) }; mad2_menu_dx_invoke(dev, g_dxslot.GetTexture, a, 3); }
    Mad2D3DViewport9 saved_vp;
    memset(&saved_vp, 0, sizeof saved_vp);
    { u32 a[2] = { dev, H2G(&saved_vp) }; mad2_menu_dx_invoke(dev, g_dxslot.GetViewport, a, 2); }
    Mad2D3DRect saved_scissor;
    memset(&saved_scissor, 0, sizeof saved_scissor);
    { u32 a[2] = { dev, H2G(&saved_scissor) }; mad2_menu_dx_invoke(dev, g_dxslot.GetScissorRect, a, 2); }
    Mad2D3DMatrix saved_world, saved_view, saved_proj;
    memset(&saved_world, 0, sizeof saved_world); memset(&saved_view, 0, sizeof saved_view); memset(&saved_proj, 0, sizeof saved_proj);
    { u32 a[3] = { dev, MAD2_D3DTS_WORLD, H2G(&saved_world) }; mad2_menu_dx_invoke(dev, g_dxslot.GetTransform, a, 3); }
    { u32 a[3] = { dev, MAD2_D3DTS_VIEW, H2G(&saved_view) }; mad2_menu_dx_invoke(dev, g_dxslot.GetTransform, a, 3); }
    { u32 a[3] = { dev, MAD2_D3DTS_PROJECTION, H2G(&saved_proj) }; mad2_menu_dx_invoke(dev, g_dxslot.GetTransform, a, 3); }
    (void)tmp;

    /* Set fixed-function overlay state. */
    { u32 a[2] = { dev, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexShader, a, 2); }
    { u32 a[2] = { dev, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetPixelShader, a, 2); }
    { u32 a[2] = { dev, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexDeclaration, a, 2); }
    { u32 a[2] = { dev, MAD2_D3DFVF_XYZ_DIFFUSE_TEX1 }; mad2_menu_dx_invoke(dev, g_dxslot.SetFVF, a, 2); }

    static const u32 set_rs[][2] = {
        { MAD2_D3DRS_ZENABLE, 0 }, { MAD2_D3DRS_ZWRITEENABLE, 0 }, { MAD2_D3DRS_ALPHATESTENABLE, 0 },
        { MAD2_D3DRS_SRCBLEND, MAD2_D3DBLEND_SRCALPHA }, { MAD2_D3DRS_DESTBLEND, MAD2_D3DBLEND_INVSRCALPHA },
        { MAD2_D3DRS_CULLMODE, MAD2_D3DCULL_NONE }, { MAD2_D3DRS_ALPHABLENDENABLE, 1 },
        { MAD2_D3DRS_FOGENABLE, 0 }, { MAD2_D3DRS_STENCILENABLE, 0 },
        { MAD2_D3DRS_LIGHTING, 0 }, { MAD2_D3DRS_COLORWRITEENABLE, 0xF },
        { MAD2_D3DRS_BLENDOP, MAD2_D3DBLENDOP_ADD }, { MAD2_D3DRS_SCISSORTESTENABLE, 1 },
        { MAD2_D3DRS_SRGBWRITEENABLE, 0 }, { MAD2_D3DRS_SEPARATEALPHABLENDENABLE, 0 },
        { MAD2_D3DRS_BLENDOPALPHA, MAD2_D3DBLENDOP_ADD },
    };
    for (unsigned i = 0; i < sizeof set_rs / sizeof set_rs[0]; i++) mad2_menu_set_rs(dev, set_rs[i][0], set_rs[i][1]);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_COLOROP, MAD2_D3DTOP_MODULATE);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_COLORARG1, MAD2_D3DTA_TEXTURE);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_COLORARG2, MAD2_D3DTA_DIFFUSE);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_ALPHAOP, MAD2_D3DTOP_MODULATE);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_ALPHAARG1, MAD2_D3DTA_TEXTURE);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_ALPHAARG2, MAD2_D3DTA_DIFFUSE);
    mad2_menu_set_tss(dev, 0, MAD2_D3DTSS_TEXCOORDINDEX, 0);
    mad2_menu_set_tss(dev, 1, MAD2_D3DTSS_COLOROP, MAD2_D3DTOP_DISABLE);
    mad2_menu_set_tss(dev, 1, MAD2_D3DTSS_ALPHAOP, MAD2_D3DTOP_DISABLE);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_ADDRESSU, MAD2_D3DTADDRESS_CLAMP);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_ADDRESSV, MAD2_D3DTADDRESS_CLAMP);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_MAGFILTER, MAD2_D3DTEXF_LINEAR);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_MINFILTER, MAD2_D3DTEXF_LINEAR);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_MIPFILTER, MAD2_D3DTEXF_LINEAR);

    Mad2D3DMatrix ident, proj;
    mad2_menu_identity(&ident);
    mad2_menu_get_projection((int)w, (int)h, &proj);
    { u32 a[3] = { dev, MAD2_D3DTS_WORLD, H2G(&ident) }; mad2_menu_dx_invoke(dev, g_dxslot.SetTransform, a, 3); }
    { u32 a[3] = { dev, MAD2_D3DTS_VIEW, H2G(&ident) }; mad2_menu_dx_invoke(dev, g_dxslot.SetTransform, a, 3); }
    { u32 a[3] = { dev, MAD2_D3DTS_PROJECTION, H2G(&proj) }; mad2_menu_dx_invoke(dev, g_dxslot.SetTransform, a, 3); }
    Mad2D3DViewport9 vp;
    memset(&vp, 0, sizeof vp);
    vp.Width = w; vp.Height = h; vp.MinZ = 0.0f; vp.MaxZ = 1.0f;
    { u32 a[2] = { dev, H2G(&vp) }; mad2_menu_dx_invoke(dev, g_dxslot.SetViewport, a, 2); }

    /* Draw commands. */
    const struct nk_draw_command *cmd;
    const nk_draw_index *offset = isrc; nk_draw_index *rel = irel;
    nk_draw_foreach(cmd, ctx, &g_menu.cmds) {
        if (!cmd->elem_count) continue;
        u32 tex = (u32)(uintptr_t)cmd->texture.ptr;
        if (!tex) tex = g_menu.texture;
        { u32 a[3] = { dev, 0u, tex }; mad2_menu_dx_invoke(dev, g_dxslot.SetTexture, a, 3); }
        Mad2D3DRect sc;
        const float cs = g_menu.scale; int x1 = (int)(cmd->clip_rect.x * cs), y1 = (int)(cmd->clip_rect.y * cs);
        int x2 = (int)ceilf((cmd->clip_rect.x + cmd->clip_rect.w) * cs), y2 = (int)ceilf((cmd->clip_rect.y + cmd->clip_rect.h) * cs);
        x1 = mad2_menu_clampi(x1, 0, (int)w); x2 = mad2_menu_clampi(x2, 0, (int)w);
        y1 = mad2_menu_clampi(y1, 0, (int)h); y2 = mad2_menu_clampi(y2, 0, (int)h);
        sc.left = x1; sc.top = y1; sc.right = x2; sc.bottom = y2;
        { u32 a[2] = { dev, H2G(&sc) }; mad2_menu_dx_invoke(dev, g_dxslot.SetScissorRect, a, 2); }
        unsigned lo = ~0u, hi = 0;
        for (unsigned q = 0; q < cmd->elem_count; q++) { if (offset[q] < lo) lo = offset[q]; if (offset[q] > hi) hi = offset[q]; }
        for (unsigned q = 0; q < cmd->elem_count; q++) rel[q] = (nk_draw_index)(offset[q] - lo);
        u32 da[9] = {
            dev, MAD2_D3DPT_TRIANGLELIST, 0u, hi - lo + 1u, (u32)(cmd->elem_count / 3u),
            H2G(rel), MAD2_D3DFMT_INDEX16,
            H2G(vsrc + lo * sizeof(Mad2MenuVertex)), (u32)sizeof(Mad2MenuVertex),
        };
        mad2_menu_dx_invoke(dev, g_dxslot.DrawIndexedPrimitiveUP, da, 9);
        offset += cmd->elem_count; rel += cmd->elem_count;
    }
    /* Restore state. */
    { u32 a[3] = { dev, 0u, saved_tex0 }; mad2_menu_dx_invoke(dev, g_dxslot.SetTexture, a, 3); }
    for (unsigned i = 0; i < TSS0_N; i++) mad2_menu_set_tss(dev, 0, tss0_ids[i], saved_tss0[i]);
    mad2_menu_set_tss(dev, 1, MAD2_D3DTSS_COLOROP, saved_tss1_color);
    mad2_menu_set_tss(dev, 1, MAD2_D3DTSS_ALPHAOP, saved_tss1_alpha);
    for (unsigned i = 0; i < SS0_N; i++) mad2_menu_set_ss(dev, 0, ss0_ids[i], saved_ss0[i]);
    for (unsigned i = 0; i < RS_N; i++) mad2_menu_set_rs(dev, rs_ids[i], saved_rs[i]);
    { u32 a[2] = { dev, saved_vdecl }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexDeclaration, a, 2); }
    { u32 a[2] = { dev, saved_vs }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexShader, a, 2); }
    { u32 a[2] = { dev, saved_ps }; mad2_menu_dx_invoke(dev, g_dxslot.SetPixelShader, a, 2); }
    { u32 a[2] = { dev, saved_fvf }; mad2_menu_dx_invoke(dev, g_dxslot.SetFVF, a, 2); }
    { u32 a[3] = { dev, MAD2_D3DTS_WORLD, H2G(&saved_world) }; mad2_menu_dx_invoke(dev, g_dxslot.SetTransform, a, 3); }
    { u32 a[3] = { dev, MAD2_D3DTS_VIEW, H2G(&saved_view) }; mad2_menu_dx_invoke(dev, g_dxslot.SetTransform, a, 3); }
    { u32 a[3] = { dev, MAD2_D3DTS_PROJECTION, H2G(&saved_proj) }; mad2_menu_dx_invoke(dev, g_dxslot.SetTransform, a, 3); }
    { u32 a[2] = { dev, H2G(&saved_vp) }; mad2_menu_dx_invoke(dev, g_dxslot.SetViewport, a, 2); }
    { u32 a[2] = { dev, H2G(&saved_scissor) }; mad2_menu_dx_invoke(dev, g_dxslot.SetScissorRect, a, 2); }
    if (saved_tex0) mad2_menu_dx_release(saved_tex0);
    if (saved_vs) mad2_menu_dx_release(saved_vs);
    if (saved_ps) mad2_menu_dx_release(saved_ps);
    if (saved_vdecl) mad2_menu_dx_release(saved_vdecl);
    mad2_d3d_dedupe_reset(); /* invalidate runtime state dedupe cache after our direct D3D calls */

    nk_buffer_free(&vbuf);
    nk_buffer_free(&ebuf);
    nk_clear(ctx);
    nk_buffer_clear(&g_menu.cmds);
}

/* ---- frame entry called from the D3D9 Dispatch (EndScene) -------------- */
static void mad2_menu_on_endscene(u32 dev) {
    if (!g_menu.dev) {
        g_menu.dev = dev;
        if (!g_menu.dev_w) { g_menu.dev_w = 1024; g_menu.dev_h = 768; }
    }
    g_menu.dev = dev;
    /* Frame timing (Diagnostics + Lua on_frame dt). */
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    unsigned long long now = (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
    double dt = 1.0 / 60.0;
    if (g_menu.last_frame_ns) {
        double d = (double)(now - g_menu.last_frame_ns) / 1e9;
        if (d > 0.0001 && d < 1.0) {
            float inst = (float)(1.0 / d);
            g_menu.fps = g_menu.fps > 0.0f ? g_menu.fps * 0.9f + inst * 0.1f : inst;
            g_menu.ctx.delta_time_seconds = (float)d;
            dt = d;
        }
    }
    g_menu.last_frame_ns = now;
    u32 w = g_menu.dev_w ? g_menu.dev_w : 1024, h = g_menu.dev_h ? g_menu.dev_h : 768;

    /* what the first game's minigames and story levels write on the screen; the mods' display comes on top of it */
    mad2_sb_hud(dev, w, h);
    mad2_mp_hud(dev, w, h);
    /* Lua mods run every frame even when the Nuklear menu is closed/disabled. */
    mad2_lua_on_frame(dev, w, h, dt);
    mad2_ach_hud(dev, w, h, dt);
    mad2_touch_draw(dev, w, h);

    if (g_menu.enabled != 1) return;
    if (g_menu.toggle_pending) {
        g_menu.toggle_pending = 0;
        int swap = g_menu.open && g_menu.which; if (swap) mad2_menu_set_open(0); g_menu.which = 0;
        mad2_menu_set_open(swap || !g_menu.open);
    }
    mad2_menu_pad();
    if (g_menu.ach_pending) { g_menu.ach_pending = g_menu.ach_close = 0; if (!g_menu.open) { g_menu.which = 1; mad2_menu_set_open(1); } }
    if (g_menu.ach_close) { g_menu.ach_close = 0; if (g_menu.which == 1) mad2_menu_set_open(0); }
    if (!g_menu.open) return;
    if (!g_menu.ui_ready || !g_menu.dev) return;
    if (!g_menu.gfx_ready) {
        if (!mad2_menu_create_font_texture()) return;
    }

    /* Drain SDL events queued by the event watch. */
    Mad2MenuEv evs[64];
    unsigned n;
    while ((n = mad2_menu_evq_drain(evs, 64)) > 0)
        for (unsigned i = 0; i < n; i++) if (g_menu.which && evs[i].type == MAD2_MEV_KEY) mad2_ach_key(evs[i].scancode, evs[i].down); else mad2_menu_feed_event(&g_menu.ctx, &evs[i]);

    nk_input_end(&g_menu.ctx);
    if (g_menu.which) mad2_ach_window(&g_menu.ctx, (int)(w / g_menu.scale), (int)(h / g_menu.scale), (float)dt);
    else mad2_menu_build_ui(&g_menu.ctx, (int)(w / g_menu.scale), (int)(h / g_menu.scale));
    mad2_menu_draw(&g_menu.ctx, dev, w, h);
    nk_input_begin(&g_menu.ctx);
}

/* Called from the Present dispatch after the game's EndScene has been submitted to DXVK;
 * the debug backbuffer dump lives here so the readback sees the completed frame. */
static void mad2_menu_on_present(u32 dev) {
    if (!getenv("MAD2_MENU_DUMP")) return;
    if (!g_menu.dev) g_menu.dev = dev;
    mad2_menu_dump_backbuffer(dev ? dev : g_menu.dev, mad2_native_presents);
}

#endif
