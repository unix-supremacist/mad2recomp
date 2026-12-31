/* UWP/Xbox gamepad input: the built-in backend uses XInputGetState directly
 * (xinputuap); the optional SDL3 backend uses a cached SDL3 gamepad state.
 * Same game-facing state layout and Lua input overrides as native_xinput.h,
 * but without the SDL worker thread, virtual pad or touchpad support. */
#ifndef MAD2_NATIVE_XINPUT_UWP_H
#define MAD2_NATIVE_XINPUT_UWP_H
#ifdef MAD2_UWP
#include <xinput.h>
#ifdef __cplusplus
extern "C" {
#endif
DWORD __cdecl mad2_uwp_xinput_get_state(DWORD index, XINPUT_STATE *state);
DWORD __cdecl mad2_uwp_xinput_set_state(DWORD index, XINPUT_VIBRATION *vib);
#ifdef __cplusplus
}
#endif
int mad2_tp_index, mad2_tp_pads, mad2_tp_keys;
static s16 mad2_xi_invert_y(s16 v) {
    return v == (s16)-32768 ? (s16)32767 : (s16)-v;
}
static void mad2_xi_put16(u8 *p,u16 v) { p[0]=(u8)v; p[1]=(u8)(v>>8); }
static void mad2_xi_put32(u8 *p,u32 v) { p[0]=(u8)v; p[1]=(u8)(v>>8); p[2]=(u8)(v>>16); p[3]=(u8)(v>>24); }
static u16 mad2_xi_ld16(const u8 *p) { return (u16)(p[0] | ((u16)p[1] << 8)); }
static s16 mad2_xi_lds16(const u8 *p) { return (s16)mad2_xi_ld16(p); }

/* ---- generic layered input overrides (exposed to Lua as input.*_override) ----
 * Modelled on mad2xinput's Mad2XInputOverride: every layer is applied in order
 * to the game-facing XInput state; the raw state is kept available separately
 * for input displays and hotkey detection. */
#ifndef MAD2_XI_MAX_OVERRIDE_LAYERS
#define MAD2_XI_MAX_OVERRIDE_LAYERS 64
#endif
#define MAD2_XI_BLOCK_LEFT_UP 0x0001
#define MAD2_XI_BLOCK_LEFT_DOWN 0x0002
#define MAD2_XI_BLOCK_LEFT_LEFT 0x0004
#define MAD2_XI_BLOCK_LEFT_RIGHT 0x0008
#define MAD2_XI_BLOCK_RIGHT_UP 0x0010
#define MAD2_XI_BLOCK_RIGHT_DOWN 0x0020
#define MAD2_XI_BLOCK_RIGHT_LEFT 0x0040
#define MAD2_XI_BLOCK_RIGHT_RIGHT 0x0080

typedef struct {
    u32 handle;
    int player;                 /* 0..3, -1 = all controllers, -2 = keep on update */
    u16 force_hold_buttons;
    u16 force_block_buttons;
    int swap_ab, swap_xy, swap_sticks;
    int invert_lx, invert_ly, invert_rx, invert_ry;
    int enable_scale_l, enable_scale_r;
    float scale_l, scale_r;
    int bias_lx, bias_ly, bias_rx, bias_ry;
    u16 block_stick_directions;
    int enable_force_lx, enable_force_ly, enable_force_rx, enable_force_ry;
    s16 force_lx, force_ly, force_rx, force_ry;
    u8 map[16];                 /* button bit i counts as bit map[i] - 1; 0 = as it is */
    u16 invert_buttons;         /* these are down while they are up */
    int lag_ms;                 /* everything comes so much later, 2000 at most */
    u8 remap[26], has_remap;    /* control i (mad2_xi_ctl) counts as remap[i] - 1; 0 = as it is, 255 = as nothing. Done before everything else */
    int snap;                   /* sticks: eight directions, all the way or not at all */
    int pads_only;              /* not for the keyboard and the mouse */
} Mad2XiOverrideLayer;
#define MAD2_XI_CTL 26
static const char *const mad2_xi_ctl[MAD2_XI_CTL] = { "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT", "START", "BACK", "L3", "R3", "LB", "RB", "", "", "A", "B", "X", "Y",
    "LEFT_UP", "LEFT_DOWN", "LEFT_LEFT", "LEFT_RIGHT", "RIGHT_UP", "RIGHT_DOWN", "RIGHT_LEFT", "RIGHT_RIGHT", "LT", "RT" };
static Mad2XiOverrideLayer mad2_xi_layers[MAD2_XI_MAX_OVERRIDE_LAYERS];
static int mad2_xi_layer_count;
static u32 mad2_xi_next_layer_handle = 1;
static pthread_mutex_t mad2_xi_layers_mu = PTHREAD_MUTEX_INITIALIZER;

static s16 mad2_xi_clamp16(int v) {
    if (v < -32768) return (s16)-32768;
    if (v > 32767) return (s16)32767;
    return (s16)v;
}
static s16 mad2_xi_inv16(s16 v) { return v == (s16)-32768 ? (s16)32767 : (s16)-v; }

static void mad2_xi_lag(u32 index, int lag, u8 *gp) {
    static struct { u32 t; u8 gp[12]; } h[5][2048]; static unsigned n[5];          /* the fifth: the keyboard */ struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); u32 now = (u32)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000); if (index > 4) index = 0;
    unsigned k = n[index]; if (!k || h[index][(k - 1) & 2047].t != now) { h[index][k & 2047].t = now; memcpy(h[index][k & 2047].gp, gp, 12); n[index] = ++k; }
    unsigned i = k - 1; while (i > 0 && k - i < 2048 && now - h[index][i & 2047].t < (u32)lag) i--;
    if (now - h[index][i & 2047].t >= (u32)lag) memcpy(gp, h[index][i & 2047].gp, 12); else memset(gp, 0, 12);
}
static void mad2_xi_remap(const u8 *m, u8 *gp) {
    float v[MAD2_XI_CTL], o[MAD2_XI_CTL] = { 0 }; const u16 b = mad2_xi_ld16(gp); u16 q = 0; int i;
    for (i = 0; i < 16; i++) v[i] = b >> i & 1;
    for (i = 0; i < 4; i++) { float x = mad2_xi_lds16(gp + (i & 1 ? 4 : 6) + (i & 2 ? 4 : 0)) / 32767.f; int k = 16 + (i & 2) * 2 + (i & 1) * 2; int up = !(i & 1); v[k + (up ? 0 : 1)] = x > 0 ? x : 0; v[k + (up ? 1 : 0)] = x < 0 ? -x : 0; }
    v[24] = gp[2] / 255.f; v[25] = gp[3] / 255.f;
    for (i = 0; i < MAD2_XI_CTL; i++) { int to = m[i] == 255 ? -1 : m[i] ? m[i] - 1 : i; if (to >= 0 && to < MAD2_XI_CTL && v[i] > o[to]) o[to] = v[i]; }
    for (i = 0; i < 16; i++) if (o[i] > .5f) q |= (u16)(1u << i);
    mad2_xi_put16(gp, q); gp[2] = (u8)(o[24] > 1 ? 255 : o[24] * 255); gp[3] = (u8)(o[25] > 1 ? 255 : o[25] * 255);
    for (i = 0; i < 2; i++) { const float *s = o + 16 + 4 * i; mad2_xi_put16(gp + 6 + 4 * i, (u16)mad2_xi_clamp16((int)((s[0] - s[1]) * 32767))); mad2_xi_put16(gp + 4 + 4 * i, (u16)mad2_xi_clamp16((int)((s[3] - s[2]) * 32767))); }
}
static void mad2_xi_eight(s16 *x, s16 *y) {
    float fx = *x, fy = *y; if (fx * fx + fy * fy < 9000.f * 9000.f) { *x = *y = 0; return; }
    float ax = fabsf(fx), ay = fabsf(fy); int X = ax > .4142f * ay, Y = ay > .4142f * ax; float l = X && Y ? 23170.f : 32767.f;
    *x = (s16)(X ? fx > 0 ? l : -l : 0); *y = (s16)(Y ? fy > 0 ? l : -l : 0);
}
static void mad2_xi_apply_layer_gp(const Mad2XiOverrideLayer *ov, u32 index, u8 *gp) {
    if (ov->has_remap) mad2_xi_remap(ov->remap, gp);
    if (ov->lag_ms > 0) mad2_xi_lag(index, ov->lag_ms > 2000 ? 2000 : ov->lag_ms, gp);
    u16 b = mad2_xi_ld16(gp);
    { u16 q = 0; for (int i = 0; i < 16; i++) if (b >> i & 1) q |= (u16)(1u << (ov->map[i] ? (ov->map[i] - 1) & 15 : i)); b = (u16)(q ^ ov->invert_buttons); }
    s16 lx = mad2_xi_lds16(gp + 4), ly = mad2_xi_lds16(gp + 6);
    s16 rx = mad2_xi_lds16(gp + 8), ry = mad2_xi_lds16(gp + 10);
    b = (u16)((b | ov->force_hold_buttons) & (u16)~ov->force_block_buttons);
    if (ov->swap_ab) {
        u16 a = (u16)(b & 0x1000u), bb = (u16)(b & 0x2000u);
        b = (u16)((b & (u16)~0x3000u) | (a ? 0x2000u : 0u) | (bb ? 0x1000u : 0u));
    }
    if (ov->swap_xy) {
        u16 x = (u16)(b & 0x4000u), y = (u16)(b & 0x8000u);
        b = (u16)((b & (u16)~0xC000u) | (x ? 0x8000u : 0u) | (y ? 0x4000u : 0u));
    }
    if (ov->swap_sticks) { s16 t = lx; lx = rx; rx = t; t = ly; ly = ry; ry = t; }
    if (ov->invert_lx) lx = mad2_xi_inv16(lx);
    if (ov->invert_ly) ly = mad2_xi_inv16(ly);
    if (ov->invert_rx) rx = mad2_xi_inv16(rx);
    if (ov->invert_ry) ry = mad2_xi_inv16(ry);
    if (ov->enable_scale_l) { lx = (s16)(lx * ov->scale_l); ly = (s16)(ly * ov->scale_l); }
    if (ov->enable_scale_r) { rx = (s16)(rx * ov->scale_r); ry = (s16)(ry * ov->scale_r); }
    if (ov->bias_lx || ov->bias_ly || ov->bias_rx || ov->bias_ry) {
        lx = mad2_xi_clamp16((int)lx + ov->bias_lx);
        ly = mad2_xi_clamp16((int)ly + ov->bias_ly);
        rx = mad2_xi_clamp16((int)rx + ov->bias_rx);
        ry = mad2_xi_clamp16((int)ry + ov->bias_ry);
    }
    if (ov->snap) { mad2_xi_eight(&lx, &ly); mad2_xi_eight(&rx, &ry); }
    u16 blk = ov->block_stick_directions;
    if (blk) {
        if ((blk & MAD2_XI_BLOCK_LEFT_UP) && ly > 0) ly = 0;
        if ((blk & MAD2_XI_BLOCK_LEFT_DOWN) && ly < 0) ly = 0;
        if ((blk & MAD2_XI_BLOCK_LEFT_LEFT) && lx < 0) lx = 0;
        if ((blk & MAD2_XI_BLOCK_LEFT_RIGHT) && lx > 0) lx = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_UP) && ry > 0) ry = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_DOWN) && ry < 0) ry = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_LEFT) && rx < 0) rx = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_RIGHT) && rx > 0) rx = 0;
    }
    if (ov->enable_force_lx) lx = ov->force_lx;
    if (ov->enable_force_ly) ly = ov->force_ly;
    if (ov->enable_force_rx) rx = ov->force_rx;
    if (ov->enable_force_ry) ry = ov->force_ry;
    mad2_xi_put16(gp, b);
    mad2_xi_put16(gp + 4, (u16)lx);
    mad2_xi_put16(gp + 6, (u16)ly);
    mad2_xi_put16(gp + 8, (u16)rx);
    mad2_xi_put16(gp + 10, (u16)ry);
}
static void mad2_xi_apply_overrides(u32 index, u8 *gp) {
    pthread_mutex_lock(&mad2_xi_layers_mu);
    for (int i = 0; i < mad2_xi_layer_count; i++) {
        const Mad2XiOverrideLayer *ov = &mad2_xi_layers[i];
        if (ov->player >= 0 && ov->player != (int)index) continue;
        mad2_xi_apply_layer_gp(ov, index, gp);
    }
    pthread_mutex_unlock(&mad2_xi_layers_mu);
}
/* The same layers for the game's own keys and the mouse, while they are what is played with (called from DirectInput's GetDeviceState with what is held; player 1's layers). The keys are read as a controller
 * (movement = left stick, arrow keys = right stick and D-pad), changed like one, and pressed again. A stick pushed half the way is a key pressed half of the time. */
static u16 mad2_kb_mouse;                                  /* the mouse buttons, as pad buttons: they come in with the keys */
static int mad2_kb_layers(void) { int n = 0; if (!mad2_xi_layer_count || !mad2_kb_used) return 0; for (int i = 0; i < mad2_xi_layer_count; i++) n += mad2_xi_layers[i].player <= 0 && !mad2_xi_layers[i].pads_only; return n; }
static void mad2_kb_override(u8 *d, unsigned cb) {
    static const struct { u8 k; u16 b; } T[] = { { 0x39, 0x1000 }, { 0x21, 0x2000 }, { 0x10, 0x4000 }, { 0x12, 0x8000 }, { 0x01, 0x10 },      /* these five are pressed; the rest means the same */
        { 0x2e, 0x1000 }, { 0x31, 0x1000 }, { 0x52, 0x1000 }, { 0x4f, 0x1000 }, { 0x1c, 0x1000 }, { 0x23, 0x2000 }, { 0x9c, 0x2000 }, { 0x51, 0x2000 }, { 0x0e, 0x2000 },
        { 0x2a, 0x4000 }, { 0x16, 0x4000 }, { 0x36, 0x4000 }, { 0x47, 0x4000 }, { 0x4e, 0x4000 }, { 0x18, 0x8000 }, { 0x49, 0x8000 }, { 0xc8, 1 }, { 0xd0, 2 }, { 0xcb, 4 }, { 0xcd, 8 } };
    static const u8 mv[4][4] = { { 0x11, 0x17, 0x48, 0xc8 }, { 0x1f, 0x25, 0x4c, 0xd0 }, { 0x1e, 0x24, 0x4b, 0xcb }, { 0x20, 0x26, 0x4d, 0xcd } };      /* up, down, left, right: three sets, then the camera */
    u8 gp[12] = { 0 }; int h[8] = { 0 }; u16 b = mad2_kb_mouse; if (cb < 256 || !mad2_kb_layers()) return;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (d[T[i].k]) b |= T[i].b;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) if (d[mv[i][k]]) h[i + (k == 3 ? 4 : 0)] = 1;
    mad2_xi_put16(gp, b); for (int i = 0; i < 2; i++) { const int *s = h + 4 * i; mad2_xi_put16(gp + 6 + 4 * i, (u16)(s16)((s[0] - s[1]) * 32767)); mad2_xi_put16(gp + 4 + 4 * i, (u16)(s16)((s[3] - s[2]) * 32767)); }
    pthread_mutex_lock(&mad2_xi_layers_mu);
    for (int i = 0; i < mad2_xi_layer_count; i++) if (mad2_xi_layers[i].player <= 0 && !mad2_xi_layers[i].pads_only) mad2_xi_apply_layer_gp(&mad2_xi_layers[i], 4, gp);
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) d[T[i].k] = 0;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d[mv[i][k]] = 0;
    b = mad2_xi_ld16(gp); for (int i = 0; i < 5; i++) if (b & T[i].b) d[T[i].k] = 0x80;
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); const float now = (ts.tv_nsec / 1000000) % 125 / 125.f;
    for (int i = 0; i < 4; i++) { float x = mad2_xi_lds16(gp + (i & 1 ? 4 : 6) + (i & 2 ? 4 : 0)) / 32767.f, a = fabsf(x); if (a < .06f || (a < .94f && now >= a)) continue;
        d[mv[(i & 1 ? 2 : 0) + ((i & 1) == (x > 0))][i & 2 ? 3 : 0]] = 0x80; }
}
static void mad2_kb_override_mouse(int *dx, int *dy, u8 *btn, unsigned nb) {
    static const u16 M[4] = { 0x4000, 0x8000, 0x2000, 0x1000 }; static float cx, cy; u16 m = 0; for (unsigned i = 0; i < 4 && i < nb; i++) if (btn[i]) m |= M[i];
    if (!mad2_kb_layers()) { mad2_kb_mouse = 0; return; }
    mad2_kb_mouse = m; memset(btn, 0, nb);          /* they go through the keys */
    float x = (float)*dx, y = (float)*dy; pthread_mutex_lock(&mad2_xi_layers_mu);
    for (int i = 0; i < mad2_xi_layer_count; i++) { const Mad2XiOverrideLayer *o = &mad2_xi_layers[i]; const u16 k = o->block_stick_directions; if (o->player > 0 || o->pads_only) continue;
        if (o->invert_rx) x = -x; if (o->invert_ry) y = -y; if (o->enable_scale_r) { x *= o->scale_r; y *= o->scale_r; } x += o->bias_rx / 4000.f; y -= o->bias_ry / 4000.f;
        if ((k & MAD2_XI_BLOCK_RIGHT_LEFT && x < 0) || (k & MAD2_XI_BLOCK_RIGHT_RIGHT && x > 0) || o->enable_force_rx) x = 0; if ((k & MAD2_XI_BLOCK_RIGHT_UP && y < 0) || (k & MAD2_XI_BLOCK_RIGHT_DOWN && y > 0) || o->enable_force_ry) y = 0; }
    pthread_mutex_unlock(&mad2_xi_layers_mu); cx += x; cy += y; *dx = (int)cx; *dy = (int)cy; cx -= *dx; cy -= *dy;
}
static u32 mad2_xi_add_override(int player, const Mad2XiOverrideLayer *cfg) {
    if (!cfg || player < -1 || player > 3) return 0;
    pthread_mutex_lock(&mad2_xi_layers_mu);
    if (mad2_xi_layer_count >= MAD2_XI_MAX_OVERRIDE_LAYERS) {
        pthread_mutex_unlock(&mad2_xi_layers_mu);
        return 0;
    }
    u32 handle = mad2_xi_next_layer_handle++;
    if (!handle) handle = mad2_xi_next_layer_handle++;
    Mad2XiOverrideLayer *dst = &mad2_xi_layers[mad2_xi_layer_count++];
    *dst = *cfg;
    dst->handle = handle;
    dst->player = player;
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    return handle;
}
static int mad2_xi_find_layer_locked(u32 handle) {
    for (int i = 0; i < mad2_xi_layer_count; i++)
        if (mad2_xi_layers[i].handle == handle) return i;
    return -1;
}
static int mad2_xi_update_override(u32 handle, const Mad2XiOverrideLayer *cfg) {
    if (!cfg) return 0;
    pthread_mutex_lock(&mad2_xi_layers_mu);
    int i = mad2_xi_find_layer_locked(handle);
    if (i < 0) { pthread_mutex_unlock(&mad2_xi_layers_mu); return 0; }
    int player = cfg->player;
    if (player == -2) player = mad2_xi_layers[i].player;
    if (player < -1 || player > 3) player = mad2_xi_layers[i].player;
    Mad2XiOverrideLayer tmp = *cfg;
    tmp.handle = handle;
    tmp.player = player;
    mad2_xi_layers[i] = tmp;
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    return 1;
}
static int mad2_xi_remove_override(u32 handle) {
    pthread_mutex_lock(&mad2_xi_layers_mu);
    int i = mad2_xi_find_layer_locked(handle);
    if (i < 0) { pthread_mutex_unlock(&mad2_xi_layers_mu); return 0; }
    for (int j = i; j + 1 < mad2_xi_layer_count; j++) mad2_xi_layers[j] = mad2_xi_layers[j + 1];
    mad2_xi_layer_count--;
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    return 1;
}

/* ERROR_DEVICE_NOT_CONNECTED=1167, ERROR_BAD_ARGUMENTS=160. */
static u32 mad2_xi_get_state_ex(u32 index, u32 output, int apply_overrides) {
    if (index >= 4) return 1167u;
    if (!output) return 160u;
    XINPUT_STATE xs;
    memset(&xs, 0, sizeof xs);
    DWORD result = mad2_uwp_xinput_get_state((DWORD)index, &xs);
    static volatile LONG last[4];
    LONG status = result == ERROR_SUCCESS ? 1 : 2;
    if (InterlockedExchange(&last[index], status) != status) {
        fprintf(stderr, "mad2-xinput: pad %u %s (GetState=%lu)\n", index,
                status == 1 ? "connected" : "unavailable", (unsigned long)result);
        mad2_xi_pad_count = (int)((last[0] == 1) + (last[1] == 1) + (last[2] == 1) + (last[3] == 1));
    }
    if (result != ERROR_SUCCESS) {
        if (apply_overrides) memset(&mad2_ui_pad[index], 0, sizeof mad2_ui_pad[index]);
        return result;
    }
    u8 gp[12] = {0};
    mad2_xi_put16(gp, xs.Gamepad.wButtons);
    gp[2] = xs.Gamepad.bLeftTrigger;
    gp[3] = xs.Gamepad.bRightTrigger;
    mad2_xi_put16(gp + 4, (u16)xs.Gamepad.sThumbLX);
    mad2_xi_put16(gp + 6, (u16)xs.Gamepad.sThumbLY);
    mad2_xi_put16(gp + 8, (u16)xs.Gamepad.sThumbRX);
    mad2_xi_put16(gp + 10, (u16)xs.Gamepad.sThumbRY);
    if (apply_overrides) mad2_xi_apply_overrides(index, gp);
    if (mad2_mirror_in_play()) {
        mad2_xi_put16(gp + 4, (u16)mad2_xi_inv16(mad2_xi_lds16(gp + 4)));
        mad2_xi_put16(gp + 8, (u16)mad2_xi_inv16(mad2_xi_lds16(gp + 8)));
    }
    if (apply_overrides) {
        u16 bm; memcpy(&bm, gp, 2);
        mad2_ui_pad[index & 3].b = bm;
        mad2_ui_pad[index & 3].ly = mad2_xi_lds16(gp + 6);
        mad2_ui_pad[index & 3].ry = mad2_xi_lds16(gp + 10);
    }
    if (mad2_menu_is_open()) memset(gp, 0, 12);
    u8 state[16] = {0};
    mad2_xi_put32(state, xs.dwPacketNumber ? xs.dwPacketNumber : 1);
    memcpy(state + 4, gp, 12);
    {   /* the first game's level host reads the pads and their sticks itself (native_mad1play.h / native_mad1shuffle.h) */
        extern u16 mad2_m1_pad[4], mad2_m1_hide[4]; extern int mad2_m1_hold, mad2_mp_own; extern int mad2_sb_own; extern s16 mad2_sb_stick[4][3];
        u16 bm; memcpy(&bm, gp, 2); mad2_m1_pad[index & 3] = bm;
        for (int i = 0; i < 3; i++) mad2_sb_stick[index & 3][i] = mad2_xi_lds16(gp + 4 + 2 * i);
        if (mad2_m1_hold) mad2_m1_hide[index & 3] = 0xf000; else mad2_m1_hide[index & 3] &= bm;
        if (mad2_mp_own) mad2_m1_hide[index & 3] |= bm & 0xe000;
        if (mad2_m1_hide[index & 3]) mad2_xi_put16(state + 4, bm & (u16)~mad2_m1_hide[index & 3]);
        if (mad2_sb_own) mad2_xi_put16(state + 4, bm & 0x10);
    }
    memcpy(xrc_mem + output, state, sizeof(state));   /* directly: see native_xinput.h */
    if (index == 0 && mad2_pad_family != ICON_XBOX) mad2_pad_family = ICON_XBOX;
    return 0u;
}
static u32 mad2_xi_set_state(u32 index, u32 motors) {
    if (index >= 4) return 1167u;
    XINPUT_VIBRATION v; v.wLeftMotorSpeed = (WORD)(motors & 0xffffu); v.wRightMotorSpeed = (WORD)(motors >> 16);
    if (mad2_env_on("MAD2_NO_RUMBLE")) v.wLeftMotorSpeed = v.wRightMotorSpeed = 0;
    return mad2_uwp_xinput_set_state((DWORD)index, &v) == ERROR_SUCCESS ? 0u : 1167u;
}
static u32 mad2_xi_get_state(u32 index, u32 output) { return mad2_xi_get_state_ex(index, output, 1); }
static u32 mad2_xi_get_state_raw(u32 index, u32 output) { return mad2_xi_get_state_ex(index, output, 0); }
static int mad2_xi_trackpad(float *dx, float *dy, unsigned *btn) { if (dx) *dx = 0; if (dy) *dy = 0; if (btn) *btn = 0; return 0; }
void mad2_xi_attach_virtual(void) { }
static void mad2_xi_start_worker(void) { }
#endif
#endif
