/* native_touch.h - a controller drawn on a touch screen (phones, tablets).
 * SDL reports the fingers (0..1 across the window). Left side: a stick that appears where the thumb lands for walking. The rest of the screen is one
 * big trackpad, like a Steam Controller's: dragging a finger moves the game's mouse (the camera handler) by the same distance. With
 * MAD2_TOUCH_CAMERA_STICK=1 the free right side is the old right stick instead (player 1's right-stick axes). The buttons are always there.
 * The stick and buttons are mixed into player 1's controller (mad2_xi_worker), so the game, its button pictures and the mods see an ordinary pad; the
 * trackpad goes into the mouse state machine (mad2_mouse_poll_locked in linux_runtime.c).
 * While the recomp menu is open the fingers work the menu instead: tap = click, up and down = scroll, sideways = drag (sliders).
 *   MAD2_TOUCH=auto|1|0     auto (Android): there until a real controller is used, back with the next touch; 1: always; 0 (PC): never
 *   MAD2_TOUCH_SIZE=100     percent     MAD2_TOUCH_ALPHA=45  how solid it is, percent
 *   MAD2_TOUCH_CAMERA_STICK=0|1  0 (default): right-side trackpad; 1: old right-side camera stick (forced in Volcano Rave)
 *   MAD2_TOUCH_SCRIPT       tests: ms+length=x,y[>x,y];... with x and y from 0 to 1 */
#ifndef MAD2_NATIVE_TOUCH_H
#define MAD2_NATIVE_TOUCH_H
enum { TC_MENU = 100, TC_LSTICK, TC_RSTICK, TC_TRACKPAD };
struct Mad2TouchKey { const char *name; float ax, dx, ay, dy, r; int what; };      /* place: ax, ay = which edge (0 left/top, 1 right/bottom); dx, dy, r in units of the size */
static const struct Mad2TouchKey mad2_touch_keys[] = {      /* the ones the game uses (as in mods/input_display.lua; not LT, RT, RB), and SEL for the achievements */
    { "A", 1, -.24f, 1, -.135f, .068f, 0x1000 }, { "B", 1, -.115f, 1, -.26f, .068f, 0x2000 }, { "X", 1, -.365f, 1, -.26f, .068f, 0x4000 }, { "Y", 1, -.24f, 1, -.385f, .068f, 0x8000 },
    { "LB", 0, .12f, 1, -.56f, .06f, 0x0100 },
    { "START", 1, -.13f, 0, .075f, .055f, 0x0010 }, { "MENU", 0, .13f, 0, .075f, .055f, TC_MENU }, { "SEL", 0, .29f, 0, .075f, .055f, 0x0020 },
    { "^", 0, .62f, 1, -.215f, .042f, 0x0001 }, { "v", 0, .62f, 1, -.065f, .042f, 0x0002 }, { "<", 0, .545f, 1, -.14f, .042f, 0x0004 }, { ">", 0, .695f, 1, -.14f, .042f, 0x0008 } };
#define MAD2_TOUCH_NKEYS (int)(sizeof mad2_touch_keys / sizeof *mad2_touch_keys)
#define MAD2_TOUCH_STICK .15f
struct Mad2Finger { u64 id; int used, what, menu; float x, y, x0, y0; };      /* what: a key + 1, or a stick; menu: 1 not decided, 2 drags, 3 scrolls */
static struct { pthread_mutex_t mu; struct Mad2Finger f[10]; int mode, size, alpha, shown, ready, screen, mouse, stick, stick_set, volcano; float w, h, mdx, mdy; struct { float x, y; int n; } tap; long long hold[MAD2_TOUCH_NKEYS]; int nudge; } g_touch = { PTHREAD_MUTEX_INITIALIZER, .size = 100, .alpha = 45, .w = 1280, .h = 720 };
/* The setting, or Volcano Rave's dance prompts which need the right stick. Call with g_touch.mu held. */
static void mad2_touch_sync_stick(void) {
    int want = g_touch.stick_set || g_touch.volcano;
    if (want == g_touch.stick) return;
    g_touch.stick = want; g_touch.mdx = g_touch.mdy = 0;
    for (int i = 0; i < 10; i++) if (g_touch.f[i].used && (g_touch.f[i].what == TC_RSTICK || g_touch.f[i].what == TC_TRACKPAD)) g_touch.f[i].used = 0;
    fprintf(stderr, "mad2-touch: camera stick %s%s\n", want ? "on" : "off", g_touch.volcano ? " (Volcano Rave)" : "");
}
/* Called when the game opens a level .bld: Volcano Rave always gets the right stick on the touch screen. */
static void mad2_touch_level(const char *base) {
    if (!base) return;
    const char *s = strrchr(base, '/'); if (s) base = s + 1;
    s = strrchr(base, '\\'); if (s) base = s + 1;
    const char *dot = strrchr(base, '.');
    int v = dot && (size_t)(dot - base) == 11 && !strcasecmp(dot, ".bld") && !strncasecmp(base, "volcanorave", 11);
    pthread_mutex_lock(&g_touch.mu);
    if (v != g_touch.volcano) { g_touch.volcano = v; mad2_touch_sync_stick(); }
    pthread_mutex_unlock(&g_touch.mu);
}

static long long mad2_touch_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
static float mad2_touch_unit(void) { float u = g_touch.w * .5625f < g_touch.h ? g_touch.w * .5625f : g_touch.h; return u * g_touch.size / 100.f; }
static void mad2_touch_place(const struct Mad2TouchKey *k, float *x, float *y, float *r) { float u = mad2_touch_unit(); *x = k->ax * g_touch.w + k->dx * u; *y = k->ay * g_touch.h + k->dy * u; *r = k->r * u; }
static void mad2_touch_settings(void) {      /* also when the settings page changes one */
    const char *e = (getenv)("MAD2_TOUCH");
#ifdef __ANDROID__
    g_touch.mode = 2;
#endif
    if (e && *e) g_touch.mode = !strcmp(e, "auto") ? 2 : atoi(e) != 0;
    g_touch.shown = g_touch.mode != 0; if (!g_touch.ready && g_touch.mode == 2) g_touch.nudge = 200;
    if ((e = (getenv)("MAD2_TOUCH_SIZE")) && atoi(e) >= 50 && atoi(e) <= 150) g_touch.size = atoi(e);
    if ((e = (getenv)("MAD2_TOUCH_ALPHA")) && atoi(e) >= 5 && atoi(e) <= 100) g_touch.alpha = atoi(e);
    e = (getenv)("MAD2_TOUCH_CAMERA_STICK");
    int stick = e && *e && atoi(e) != 0;
    pthread_mutex_lock(&g_touch.mu);
    g_touch.stick_set = stick;
    mad2_touch_sync_stick();
    pthread_mutex_unlock(&g_touch.mu);
}
static void mad2_touch_init(void) {
    if (g_touch.ready) return; mad2_touch_settings(); g_touch.ready = 1;
#ifdef __ANDROID__
    g_touch.screen = 1;
#else
    g_touch.screen = g_touch.mode != 0;
#endif
    __typeof__(&SDL_SetHint) hint = mad2_native_sdl ? (__typeof__(&SDL_SetHint))dlsym(mad2_native_sdl, "SDL_SetHint") : NULL;
    if (hint && g_touch.screen) hint("SDL_TOUCH_MOUSE_EVENTS", "0"), hint("SDL_ANDROID_TRAP_BACK_BUTTON", "1");      /* else every touch would also move the game's mouse */
}
static int mad2_touch_screen(void) { return g_touch.ready && g_touch.screen; }
/* Finger motion of the trackpad since the last mouse poll, in picture pixels; 1 = touch controls are on. No deltas in camera-stick mode. */
static int mad2_touch_mouse(float *dx, float *dy) {
    int on; pthread_mutex_lock(&g_touch.mu); on = g_touch.ready && g_touch.mode;
    if (on && !g_touch.stick && !g_menu.open) { *dx = g_touch.mdx; *dy = g_touch.mdy; } else *dx = *dy = 0;
    g_touch.mdx = g_touch.mdy = 0; pthread_mutex_unlock(&g_touch.mu); return on;
}
static int mad2_touch_hit(float x, float y) {      /* the nearest key within reach of a thumb, + 1 */
    int best = 0; float bd = 1.35f; for (int i = 0; i < MAD2_TOUCH_NKEYS; i++) { float kx, ky, r; mad2_touch_place(&mad2_touch_keys[i], &kx, &ky, &r); float d = hypotf(x - kx, y - ky) / r; if (d < bd) bd = d, best = i + 1; }
    return best;
}
static void mad2_touch_menu_push(Mad2MenuEv me) { pthread_mutex_lock(&g_menu.ev_mu); if (g_menu.ev_count < MAD2_MENU_EVQ) g_menu.evq[(g_menu.ev_head + g_menu.ev_count++) % MAD2_MENU_EVQ] = me; pthread_mutex_unlock(&g_menu.ev_mu); }
static void mad2_touch_menu_btn(float x, float y, int down) {
    float s = g_menu.scale > 0 ? g_menu.scale : 1; Mad2MenuEv m = { 0 }; m.type = MAD2_MEV_MOTION; m.x = x / s; m.y = y / s; mad2_touch_menu_push(m);
    if (down >= 0) { m.type = MAD2_MEV_BUTTON; m.button = SDL_BUTTON_LEFT; m.down = (unsigned)down; m.clicks = 1; mad2_touch_menu_push(m); }
}
static void mad2_touch_finger(u64 id, int kind, float x, float y) {      /* kind: 0 down, 1 moved, 2 up */
    pthread_mutex_lock(&g_touch.mu);
    struct Mad2Finger *f = NULL; for (int i = 0; i < 10 && !f; i++) if (g_touch.f[i].used && g_touch.f[i].id == id) f = &g_touch.f[i];
    if (kind == 0 && !f) for (int i = 0; i < 10 && !f; i++) if (!g_touch.f[i].used) f = &g_touch.f[i];
    if (!f || (kind && !f->used)) goto out;
    x *= g_touch.w; y *= g_touch.h; const float u = mad2_touch_unit();
    if (kind == 0) {
        memset(f, 0, sizeof *f); f->id = id; f->used = 1; f->x = f->x0 = x; f->y = f->y0 = y;
        if (g_menu.open) { f->menu = 1; g_touch.mdx = g_touch.mdy = 0; goto out; }
        if (!g_touch.mode) goto out;      /* switched off: only the menu */
        if (!g_touch.shown) { g_touch.shown = 1; goto out; }      /* the first touch only brings the controls */
        f->what = mad2_touch_hit(x, y);
        if (f->what && mad2_touch_keys[f->what - 1].what == TC_MENU) { if (g_menu.enabled == 1) g_menu.toggle_pending = 1; f->what = 0; goto out; }
        if (f->what) g_touch.hold[f->what - 1] = mad2_touch_ms() + 80;      /* a tap can be shorter than the time between two looks at the controller */
        if (!f->what) {
            if (g_touch.stick) {
                /* Classic: left side walks, right side turns the camera; an extra finger on a held side does nothing. */
                f->what = x < g_touch.w * .45f ? TC_LSTICK : TC_RSTICK;
                for (int i = 0; i < 10; i++) if (&g_touch.f[i] != f && g_touch.f[i].used && g_touch.f[i].what == f->what) f->what = 0;
            } else {
                /* Left side (while free): the walking stick. Everywhere else, or any extra finger: the trackpad. */
                int left = x < g_touch.w * .45f;
                for (int i = 0; left && i < 10; i++) if (&g_touch.f[i] != f && g_touch.f[i].used && g_touch.f[i].what == TC_LSTICK) left = 0;
                f->what = left ? TC_LSTICK : TC_TRACKPAD;
                if (!left) for (int i = 0; i < 10; i++) if (&g_touch.f[i] != f && g_touch.f[i].used && g_touch.f[i].what == TC_TRACKPAD) { f->what = 0; break; }
            }
        }
    } else if (f->menu) {
        if (!g_menu.open) { if (kind == 2) f->used = 0; goto out; }
        if (f->menu == 1 && hypotf(x - f->x0, y - f->y0) > .035f * u) { f->menu = fabsf(x - f->x0) > fabsf(y - f->y0) ? 2 : 3; if (f->menu == 2) mad2_touch_menu_btn(f->x0, f->y0, 1); else mad2_touch_menu_btn(f->x0, f->y0, -1); }
        if (f->menu == 2) mad2_touch_menu_btn(x, y, kind == 2 ? 0 : -1);
        if (f->menu == 3) { Mad2MenuEv m = { 0 }; m.type = MAD2_MEV_WHEEL; m.wy = (y - f->y) / (.05f * u); mad2_touch_menu_push(m); }
        if (f->menu == 1 && kind == 2) { mad2_touch_menu_btn(f->x0, f->y0, 1); g_touch.tap.x = f->x0; g_touch.tap.y = f->y0; g_touch.tap.n = 2; }      /* let go two pictures later: Nuklear counts a click by picture */
        f->x = x; f->y = y;
    } else {
        float px = f->x, py = f->y; f->x = x; f->y = y;
        if (f->what == TC_TRACKPAD) { if (!g_touch.stick && !g_menu.open && g_touch.mode) { g_touch.mdx += x - px; g_touch.mdy += y - py; } }
        else if (f->what && f->what < TC_MENU) { int k = mad2_touch_hit(x, y); if (k && mad2_touch_keys[k - 1].what != TC_MENU) f->what = k; }      /* a thumb slides from button to button */
        else if (f->what == TC_LSTICK || f->what == TC_RSTICK) { float dx = x - f->x0, dy = y - f->y0, d = hypotf(dx, dy), m = MAD2_TOUCH_STICK * u * 1.25f; if (d > m) { f->x0 += dx * (1 - m / d); f->y0 += dy * (1 - m / d); } }      /* the stick comes along */
    }
    if (kind == 2) f->used = 0;
out:
    pthread_mutex_unlock(&g_touch.mu);
}
/* from the event watch; 1 = it was a finger */
static int mad2_touch_event(const SDL_Event *ev) {
    if (ev->type == SDL_EVENT_MOUSE_MOTION && ev->motion.which != SDL_TOUCH_MOUSEID && (ev->motion.xrel != 0 || ev->motion.yrel != 0)) g_touch.mouse = 1;
    if (ev->type != SDL_EVENT_FINGER_DOWN && ev->type != SDL_EVENT_FINGER_MOTION && ev->type != SDL_EVENT_FINGER_UP && ev->type != SDL_EVENT_FINGER_CANCELED) return 0;
#ifndef __ANDROID__
    if (g_touch.mode)
#endif
    mad2_touch_finger(ev->tfinger.fingerID, ev->type == SDL_EVENT_FINGER_DOWN ? 0 : ev->type == SDL_EVENT_FINGER_MOTION ? 1 : 2, ev->tfinger.x, ev->tfinger.y);
    return 1;
}
static void mad2_touch_script(void) {
    static struct { int at, len, state; float x, y, x1, y1; } s[64]; static int n = -1; static long long t0;
    long long now = mad2_touch_ms();
    if (n < 0) { n = 0; t0 = now; const char *e = getenv("MAD2_TOUCH_SCRIPT");
        while (e && *e && n < 64) { int k = sscanf(e, "%d+%d=%f,%f>%f,%f", &s[n].at, &s[n].len, &s[n].x, &s[n].y, &s[n].x1, &s[n].y1); if (k < 4) break; if (k < 6) s[n].x1 = s[n].x, s[n].y1 = s[n].y; n++; e = strchr(e, ';'); if (e) e++; } }
    for (int i = 0; i < n; i++) {
        int p = (int)(now - t0) - s[i].at; if (p < 0 || s[i].state == 2) continue; float k = s[i].len > 0 ? (float)p / s[i].len * 2 : 1; if (k > 1) k = 1;
        mad2_touch_finger(1000u + i, s[i].state == 0 ? 0 : p >= s[i].len ? 2 : 1, s[i].state ? s[i].x + (s[i].x1 - s[i].x) * k : s[i].x, s[i].state ? s[i].y + (s[i].y1 - s[i].y) * k : s[i].y);
        s[i].state = s[i].state == 0 ? 1 : p >= s[i].len ? 2 : 1;
    }
}
/* What the fingers hold, added to player 1's controller; 1 = the touch controls are there. pad_used: a real controller is being used. */
static int mad2_touch_pad(u16 *mask, s16 *ax, int pad_used) {
    if (!g_touch.mode) return 0;
    mad2_touch_script(); int any = 0; pthread_mutex_lock(&g_touch.mu); const float full = MAD2_TOUCH_STICK * mad2_touch_unit();
    for (int i = 0; i < 10; i++) { const struct Mad2Finger *f = &g_touch.f[i]; if (!f->used || !f->what) continue; any = 1;
        if (f->what == TC_LSTICK || f->what == TC_RSTICK) { float x = (f->x - f->x0) / full, y = (f->y - f->y0) / full, d = hypotf(x, y); if (d > 1) x /= d, y /= d; if (d < .12f) x = y = 0;
            int o = f->what == TC_RSTICK ? 2 : 0; ax[o] = (s16)(x * 32767); ax[o + 1] = (s16)(y * 32767); continue; }
        if (f->what == TC_TRACKPAD) continue;
        *mask |= (u16)mad2_touch_keys[f->what - 1].what; }
    {   long long now = mad2_touch_ms(); for (int i = 0; i < MAD2_TOUCH_NKEYS; i++) if (g_touch.hold[i] > now) any = 1, *mask |= (u16)mad2_touch_keys[i].what; }
    if (any || (g_touch.mode == 2 && g_touch.shown)) mad2_kb_used = 0;
    if (g_touch.mode == 2 && pad_used && !any) g_touch.shown = 0;
    int shown = g_touch.shown; pthread_mutex_unlock(&g_touch.mu); return shown;
}
#elif defined(MAD2_TOUCH_DRAW)      /* second part: after native_lua.h, whose drawing it uses */
static void mad2_touch_circle(u32 dev, float x, float y, float r, float in, u32 fill, u32 edge) {
    Mad2LuaColorVertex v[66]; enum { N = 32 }; mad2_lua_hud_use_untextured(dev);
    if (fill >> 24) { v[0] = (Mad2LuaColorVertex){ x, y, 0, 1, fill }; for (int i = 0; i <= N; i++) v[i + 1] = (Mad2LuaColorVertex){ x + r * cosf(i * 6.2831853f / N), y + r * sinf(i * 6.2831853f / N), 0, 1, fill };
        mad2_lua_hud_draw_color(dev, 6 /* TRIANGLEFAN */, v, N + 2, N); }
    for (int i = 0; i <= N; i++) { float c = cosf(i * 6.2831853f / N), s = sinf(i * 6.2831853f / N); v[2 * i] = (Mad2LuaColorVertex){ x + r * c, y + r * s, 0, 1, edge }; v[2 * i + 1] = (Mad2LuaColorVertex){ x + r * in * c, y + r * in * s, 0, 1, edge }; }
    mad2_lua_hud_draw_color(dev, MAD2_D3DPT_TRIANGLESTRIP, v, 2 * N + 2, 2 * N);
}
static void mad2_touch_draw(u32 dev, u32 w, u32 h) {
    if (!g_touch.ready) return;
    struct Mad2Finger f[10]; int taps = 0; float tx = 0, ty = 0; pthread_mutex_lock(&g_touch.mu); g_touch.w = w; g_touch.h = h; memcpy(f, g_touch.f, sizeof f); int shown = g_touch.shown;
    if (g_touch.tap.n && --g_touch.tap.n == 0) taps = 1, tx = g_touch.tap.x, ty = g_touch.tap.y; pthread_mutex_unlock(&g_touch.mu);
    if (taps) { mad2_touch_menu_btn(tx, ty, 0); mad2_touch_menu_btn(-1000, -1000, -1); }      /* (no finger, no pointer) */
    if (!shown || !g_touch.mode || g_menu.open) return;
    Mad2LuaHudState st; mad2_lua_begin_hud(dev, (int)w, (int)h, &st); const float u = mad2_touch_unit(); const u32 a = (u32)g_touch.alpha * 255 / 100; int font = mad2_lua_ensure_font_tex();
    static const u32 colour[4] = { 0x6cc24a, 0xe04b3f, 0x4a8fe0, 0xe8c33c };
    for (int i = 0; i < MAD2_TOUCH_NKEYS; i++) {
        const struct Mad2TouchKey *k = &mad2_touch_keys[i]; float x, y, r; mad2_touch_place(k, &x, &y, &r); int held = 0; for (int j = 0; j < 10; j++) if (f[j].used && f[j].what == i + 1) held = 1;
        u32 c = i < 4 ? colour[i] : 0xffffff; mad2_touch_circle(dev, x, y, r, .9f, (held ? a : a / 3) << 24 | (held ? c : 0x101418), (a + (255 - a) / 3) << 24 | c);
        if (font) { float s = r * (strlen(k->name) > 2 ? .043f : .10f), tw = strlen(k->name) * 8 * s; mad2_lua_text_raw(dev, x - tw / 2, y - 6 * s, k->name, (a + (255 - a) / 2) << 24 | c, s, 0); }
    }
    int left = 0; for (int j = 0; j < 10; j++) if (f[j].used && (f[j].what == TC_LSTICK || f[j].what == TC_RSTICK)) { const float R = MAD2_TOUCH_STICK * u; float dx = f[j].x - f[j].x0, dy = f[j].y - f[j].y0, d = hypotf(dx, dy); if (d > R) dx *= R / d, dy *= R / d;
        if (f[j].what == TC_LSTICK) left = 1; mad2_touch_circle(dev, f[j].x0, f[j].y0, R, .95f, 0, a << 24 | 0xffffff); mad2_touch_circle(dev, f[j].x0 + dx, f[j].y0 + dy, .065f * u, .85f, a << 24 | 0xffffff, a << 24 | 0xffffff); }
    if (!left) { mad2_touch_circle(dev, .26f * u, h - .26f * u, MAD2_TOUCH_STICK * u, .95f, 0, (a / 2) << 24 | 0xffffff); mad2_touch_circle(dev, .26f * u, h - .26f * u, .065f * u, .85f, (a / 3) << 24 | 0xffffff, (a / 2) << 24 | 0xffffff); }
    mad2_lua_end_hud(dev, &st);
}
#endif
