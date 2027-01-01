/* Mouse state machine feeding DirectInput, cursor position and synthesized mouse messages.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- mouse core ------------------------------------------------------------------------------------------------
 * One state machine feeds every mouse consumer (DirectInput GetDeviceState deltas, GetCursorPos, GetAsyncKeyState,
 * WM_MOUSE* messages): the real pointer plus, when the active gamepad has a touchpad (Steam Deck, Steam Controller, DualShock/
 * DualSense), finger motion on it (the right pad when there are two).
 *  - Normal mode: SDL's absolute window position; deltas are the difference between polls.
 *  - Capture mode: while the game hides the cursor (ShowCursor(FALSE), the gameplay camera case) SDL runs in relative mouse
 *    mode so motion is unbounded, like an exclusive-mode DirectInput mouse; the cursor position then stays frozen.
 * MAD2_MOUSE_CAPTURE=off|auto|always (default auto). Buttons use Win32 order (0 left, 1 right, 2 middle, 3 x1, 4 x2). */
static pthread_mutex_t g_ms_mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_mouse_hidden;             /* ShowCursor count below 0 right now (the game reads the count by moving it up and down every frame) */
static int g_mouse_capture_want;                /* the settled value: hidden cursor == gameplay camera */
static int g_mouse_capture_on;                  /* what SDL is actually doing */
static struct { int have; float rx, ry; float padx, pady; double accx, accy; unsigned btn; int w, h; } g_ms;
static int mad2_mouse_capture_mode(void) {      /* 0 off, 1 auto, 2 always */
    static int m = -1;
    if (m < 0) { const char *e = getenv("MAD2_MOUSE_CAPTURE"); m = !e ? 1 : (!strcmp(e, "off") || !strcmp(e, "0")) ? 0 : !strcmp(e, "always") ? 2 : 1; }
    return m;
}
#include "native_cursor.h"
/* Switch SDL's relative mode to what the game wants. Called from the serialized SDL service point only (it talks to X). */
static void mad2_mouse_apply_capture(void) {
    static bool (*setrel)(void *, bool);
    static int tried;
    int mode = mad2_mouse_capture_mode();
    static int same;      /* the game's up-and-down lasts microseconds: ten equal samples in a row are the real state */
    if (g_mouse_hidden == g_mouse_capture_want) same = 0;
    else if (++same >= 10) {
        same = 0; g_mouse_capture_want = !g_mouse_capture_want;
        static unsigned nw; if (nw++ < 60) fprintf(stderr, "mad2-input: pointer %s at present %u\n", g_mouse_capture_want ? "hidden" : "shown", mad2_native_presents);
    }
    int want = mode == 2 || (mode == 1 && g_mouse_capture_want);
    if (mad2_menu_is_open()) want = 0;   /* free the OS cursor for the Nuklear menu */
    mad2_cursor_apply(!g_mouse_capture_want || mad2_menu_is_open());
    if (want == g_mouse_capture_on || !mad2_native_window || !mad2_native_sdl) return;
    if (!tried) { tried = 1; setrel = (bool (*)(void *, bool))dlsym(mad2_native_sdl, "SDL_SetWindowRelativeMouseMode"); }
    if (!setrel) return;
    if (setrel(MAD2_SDLWIN, want != 0)) {
        g_mouse_capture_on = want;
        fprintf(stderr, "mad2-input: mouse capture (SDL relative mode) %s\n", want ? "ON (game hid the cursor)" : "OFF");
    }
}
static void mad2_mouse_poll_locked(void) {
    static unsigned (*gms)(float *, float *);
    static unsigned (*grms)(float *, float *);
    static bool (*gws)(void *, int *, int *);
    static int tried;
    if (!tried) {
        tried = 1;
        if (mad2_native_sdl) {
            gms = (unsigned (*)(float *, float *))dlsym(mad2_native_sdl, "SDL_GetMouseState");
            grms = (unsigned (*)(float *, float *))dlsym(mad2_native_sdl, "SDL_GetRelativeMouseState");
            gws = (bool (*)(void *, int *, int *))dlsym(mad2_native_sdl, "SDL_GetWindowSize");
        }
    }
    if (gws && mad2_native_window) gws(MAD2_SDLWIN, &g_ms.w, &g_ms.h);
    if (g_ms.w <= 0) { g_ms.w = 1024; g_ms.h = 768; }
    float fx = g_ms.rx, fy = g_ms.ry; unsigned m = 0; int rw = g_ms.w, rh = g_ms.h;
    if (mad2_native_window) mad2_native_game_window_size(&g_ms.w, &g_ms.h);      /* fullscreen modes: the picture can be smaller than the window */
    if (mad2_sdl_pump) mad2_sdl_pump_throttled();
    if (gms) { m = gms(&fx, &fy); if (rw != g_ms.w || rh != g_ms.h) { fx *= (float)g_ms.w / rw; fy *= (float)g_ms.h / rh; } } else { fx = (float)g_ms.w / 2; fy = (float)g_ms.h / 2; }
    if (g_mouse_capture_on && grms) {
        float dx = 0, dy = 0; grms(&dx, &dy);       /* unbounded relative motion; absolute position stays where it was */
        g_ms.accx += dx; g_ms.accy += dy;
    } else if (g_ms.have) {
        g_ms.accx += fx - g_ms.rx; g_ms.accy += fy - g_ms.ry;
        g_ms.rx = fx; g_ms.ry = fy;
    } else { g_ms.rx = fx; g_ms.ry = fy; }
    g_ms.have = 1;
    /* touchpad: finger motion moves the pointer offset and is also a delta, exactly like a mouse */
    float pdx = 0, pdy = 0; unsigned pb = 0;
    if (mad2_xi_trackpad(&pdx, &pdy, &pb)) {
        g_ms.accx += pdx; g_ms.accy += pdy;
        g_ms.padx += pdx; g_ms.pady += pdy;
        float vx = g_ms.rx + g_ms.padx, vy = g_ms.ry + g_ms.pady;     /* keep the virtual pointer inside the window */
        if (vx < 0) g_ms.padx -= vx; else if (vx > g_ms.w - 1) g_ms.padx -= vx - (g_ms.w - 1);
        if (vy < 0) g_ms.pady -= vy; else if (vy > g_ms.h - 1) g_ms.pady -= vy - (g_ms.h - 1);
    }
    /* the touch screen's trackpad: the same mouse deltas and pointer motion as a Steam Controller touchpad */
    { float tdx = 0, tdy = 0;
      if (mad2_touch_mouse(&tdx, &tdy) && (tdx != 0 || tdy != 0)) {
        g_ms.accx += tdx; g_ms.accy += tdy; g_ms.padx += tdx; g_ms.pady += tdy;
        float vx = g_ms.rx + g_ms.padx, vy = g_ms.ry + g_ms.pady;
        if (vx < 0) g_ms.padx -= vx; else if (vx > g_ms.w - 1) g_ms.padx -= vx - (g_ms.w - 1);
        if (vy < 0) g_ms.pady -= vy; else if (vy > g_ms.h - 1) g_ms.pady -= vy - (g_ms.h - 1);
      } }
    {   /* Test driver, like MAD2_KEY_SCRIPT: MAD2_MOUSE_SCRIPT="t_ms+dur_ms=DX,DY,BUTTONS;..." moves DX,DY pixels per second and holds buttons */
        static struct { double t, d; float dx, dy; unsigned b; } ev[64]; static int nev = -1; static struct timespec t0, tl;
        struct timespec n; clock_gettime(CLOCK_MONOTONIC, &n);
        if (nev < 0) {
            const char *p = getenv("MAD2_MOUSE_SCRIPT"); nev = 0; t0 = tl = n;
            while (p && *p && nev < 64) {
                int k = 0;
                if (sscanf(p, "%lf+%lf=%f,%f,%u%n", &ev[nev].t, &ev[nev].d, &ev[nev].dx, &ev[nev].dy, &ev[nev].b, &k) < 5) break;
                nev++; p += k; if (*p == ';') p++;
            }
        }
        double el = (double)(n.tv_sec - t0.tv_sec) * 1e3 + (double)(n.tv_nsec - t0.tv_nsec) / 1e6, dt = (double)(n.tv_sec - tl.tv_sec) + (double)(n.tv_nsec - tl.tv_nsec) / 1e9;
        tl = n;
        for (int i = 0; i < nev; i++) if (el >= ev[i].t && el < ev[i].t + ev[i].d) {
            g_ms.accx += ev[i].dx * dt; g_ms.accy += ev[i].dy * dt; g_ms.padx += (float)(ev[i].dx * dt); g_ms.pady += (float)(ev[i].dy * dt); pb |= ev[i].b;
        }
        if (nev > 0) {   /* keep the scripted pointer inside the window, so "far left/up, then x,y" reaches a known place */
            float vx = g_ms.rx + g_ms.padx, vy = g_ms.ry + g_ms.pady;
            if (vx < 0) g_ms.padx -= vx; else if (vx > g_ms.w - 1) g_ms.padx -= vx - (g_ms.w - 1);
            if (vy < 0) g_ms.pady -= vy; else if (vy > g_ms.h - 1) g_ms.pady -= vy - (g_ms.h - 1);
        }
    }
    /* SDL: 1=left 2=middle 4=right 8=x1 16=x2  ->  bit0 left, bit1 right, bit2 middle, bit3 x1, bit4 x2 */
    g_ms.btn = (m & 1u) | ((m & 4u) >> 1) | ((m & 2u) << 1) | (m & 8u) | (m & 16u) | pb;
}
static void mad2_mouse_sample(int *cx, int *cy, unsigned *btn) {
    if (mad2_menu_is_open()) {   /* game-facing mouse is neutral while the overlay is open */
        int w = 1024, h = 768;
        if (g_ms.w > 0 && g_ms.h > 0) { w = g_ms.w; h = g_ms.h; }
        if (cx) *cx = w / 2;
        if (cy) *cy = h / 2;
        if (btn) *btn = 0;
        return;
    }
    pthread_mutex_lock(&g_ms_mu);
    mad2_mouse_poll_locked();
    float vx = g_ms.rx + g_ms.padx, vy = g_ms.ry + g_ms.pady;
    if (vx < 0) vx = 0; if (vy < 0) vy = 0;
    if (cx) *cx = (int)vx;
    if (cy) *cy = (int)vy;
    if (btn) *btn = g_ms.btn;
    pthread_mutex_unlock(&g_ms_mu);
}
static volatile unsigned long long g_mouse_move_ns;
static void mad2_fill_dimouse(unsigned char *out, unsigned cb) {
    /* DIMOUSESTATE: lX lY lZ rgbButtons[4]; DIMOUSESTATE2: lX lY lZ rgbButtons[8] */
    if (cb < 16) return;
    if (mad2_menu_is_open()) { memset(out, 0, cb); return; }
    pthread_mutex_lock(&g_ms_mu);
    mad2_mouse_poll_locked();
    int dx = (int)g_ms.accx, dy = (int)g_ms.accy;          /* whole counts out, keep the fraction */
    g_ms.accx -= dx; g_ms.accy -= dy;
    if (mad2_mirror_in_play()) dx = -dx;
    { extern int mad2_sb_own; if (mad2_sb_own) dx = dy = 0; }                                             /* its camera stands where it wants */
    unsigned b = g_ms.btn;
    if (dx || dy) { struct timespec mts; clock_gettime(CLOCK_MONOTONIC, &mts); g_mouse_move_ns = (unsigned long long)mts.tv_sec * 1000000000ull + mts.tv_nsec; }
    { static unsigned nl; if ((dx || dy || b) && nl++ < 30) fprintf(stderr, "mad2-input: DI mouse dx=%d dy=%d buttons=%x capture=%d cb=%u\n", dx, dy, b, g_mouse_capture_on, cb); }
    pthread_mutex_unlock(&g_ms_mu);
    memcpy(out, &dx, 4); memcpy(out + 4, &dy, 4);
    unsigned nb = cb >= 20 ? 8 : 4;
    for (unsigned i = 0; i < nb; i++) out[12 + i] = (b >> i) & 1u ? 0x80 : 0;
    mad2_kb_override_mouse(&dx, &dy, out + 12, nb); memcpy(out, &dx, 4); memcpy(out + 4, &dy, 4);
}
static int mad2_vk_from_scancode(unsigned sc) {
    if (sc >= 4 && sc <= 29) return 0x41 + (int)(sc - 4);    /* A-Z */
    if (sc >= 30 && sc <= 38) return 0x31 + (int)(sc - 30);  /* 1-9 */
    if (sc == 39) return 0x30;                               /* 0 */
    if (sc >= 58 && sc <= 69) return 0x70 + (int)(sc - 58);  /* F1-F12 */
    if (sc == 224 || sc == 228) return 0x11;                 /* WM_KEY* carries the generic code; the side is in lParam */
    if (sc == 225 || sc == 229) return 0x10;
    if (sc == 226 || sc == 230) return 0x12;
    for (unsigned i = 0; i < sizeof mad2_vk_map / sizeof mad2_vk_map[0]; i++) if (mad2_vk_map[i].sc == sc) return mad2_vk_map[i].vk;
    return 0;
}
static int mad2_x11_keys_enabled(void) {
    static int e = -1;
    if (e < 0) e = getenv("MAD2_X11_KEYS") != NULL;
    return e;
}
/* SDL sampling used to call into guest code directly from Present. It is
 * superseded by mad2_pump_keys below, which only queues transitions. */
static int mad2_x11_key_down(const char *name) {
    static void *x11, *dpy;
    static unsigned long (*s2k)(const char *);
    static unsigned char (*k2c)(void *, unsigned long);
    static int (*qk)(void *, char *);
    if (!dpy) {
        x11 = mad2_x11_handle();
        if (!x11) return 0;
        s2k = dlsym(x11, "XStringToKeysym");
        k2c = dlsym(x11, "XKeysymToKeycode");
        qk = dlsym(x11, "XQueryKeymap");
        if (!s2k || !k2c || !qk) return 0;
        dpy = mad2_x11_open();
        if (!dpy) return 0;
    }
    unsigned long sym = s2k(name);
    if (!sym) return 0;
    unsigned char kc = k2c(dpy, sym);
    if (!kc) return 0;
    char keys[32];
    if (qk(dpy, keys) != 1) return 0;
    return (keys[kc >> 3] >> (kc & 7)) & 1;
}
/* Opt-in test hook: read the physical key state from the X server with
 * XQueryKeymap instead of SDL. SDL only accepts keys for a window it believes
 * is focused, and a headless X server has no window manager to grant focus, so
 * automated input testing is impossible through SDL. Opt-in (MAD2_X11_KEYS) so
 * normal runs keep SDL's focus semantics. */
/* Key events are queued by the per-frame sampler and drained from the import
 * dispatcher. Calling into guest code directly from Present is reentrant and
 * intermittently corrupts guest state, so the two are kept separate. */
struct mad2_keyev { unsigned char vk, down; unsigned short sc; unsigned msg, wp, lp; };   /* msg != 0: a non-key window message (mouse) */
static struct mad2_keyev g_keyq[256];
static volatile unsigned g_keyq_head, g_keyq_tail;
static volatile int g_pump_seen;        /* the engine's own message pump has run: window messages are delivered there and nowhere else */
static unsigned g_keyq_log;
static u32 g_input_mgr;
u32 g_real_mgr, g_real_win;
static volatile int g_reactivate;

static void mad2_keyq_push_msg(unsigned msg, unsigned wp, unsigned lp) {
    unsigned h = g_keyq_head;
    if (msg == 0x0200u && h != g_keyq_tail && g_keyq[(h - 1) & 255].msg == 0x0200u) {   /* moves merge, as in a Windows queue: a load must not fill it */
        g_keyq[(h - 1) & 255].wp = wp; g_keyq[(h - 1) & 255].lp = lp; return;
    }
    if (h - g_keyq_tail >= 256) return;
    g_keyq[h & 255].vk = 0; g_keyq[h & 255].down = 0; g_keyq[h & 255].sc = 0;
    g_keyq[h & 255].msg = msg; g_keyq[h & 255].wp = wp; g_keyq[h & 255].lp = lp;
    g_keyq_head = h + 1;
}
static void mad2_keyq_push(unsigned vk, int down, unsigned sc) {
    unsigned h = g_keyq_head;
    if (h - g_keyq_tail >= 256) return;      /* full: drop, never block */
    g_keyq[h & 255].vk = (unsigned char)vk;
    g_keyq[h & 255].down = (unsigned char)down;
    g_keyq[h & 255].sc = (unsigned short)sc;
    g_keyq[h & 255].msg = 0;
    g_keyq_head = h + 1;
}
static u32 call_guest_ecx(u32 fn, u32 this_ecx, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp);
static void mad2_keyq_drain_impl(unsigned esp_scratch);
static void mad2_keyq_drain(unsigned esp_scratch) {
    /* The guest window proc can reach the import dispatcher, which drains again: every queued mouse message then nests
     * another guest call and a burst of mouse motion overflowed the 32-frame guest call stack. Drain only at depth 0. */
    static _Thread_local int in_drain;
    if (in_drain) return;
    in_drain = 1; mad2_keyq_drain_impl(esp_scratch); in_drain = 0;
}
static void mad2_keyq_drain_impl(unsigned esp_scratch) {
    if (mad2_menu_is_open()) { g_keyq_tail = g_keyq_head; return; }   /* drop input queued before/while the overlay opened */
    if (g_reactivate && g_wnd_proc) {
        g_reactivate = 0;
        fprintf(stderr, "mad2-input: re-activating window (a498=%08x a49c=%08x)\n",
                rd32(0x2a03a498u), rd32(0x2a03a49cu));
        call_guest(g_wnd_proc, g_hwnd, 6u /* WM_ACTIVATE */, 1u, 0, esp_scratch);
        fprintf(stderr, "mad2-input: after WM_ACTIVATE a498=%08x a49c=%08x key=%02x\n",
                rd32(0x2a03a498u), rd32(0x2a03a49cu), rd32(0x2a03a4a4u));
    }
    while (g_keyq_tail != g_keyq_head) {
        unsigned t = g_keyq_tail;
        struct mad2_keyev e = g_keyq[t & 255];
        g_keyq_tail = t + 1;
        if (!g_wnd_proc) continue;
        if (getenv("MAD2_DIRECT_KEY")) {
            u32 act = call_guest(0x2a007a70u, (u32)e.vk, 1, 0, 0, esp_scratch);
            fprintf(stderr, "mad2-input: direct vk=%02x act=%08x mgr=%08x\n", e.vk, act, g_real_mgr);
            if (act && g_real_mgr) {
                u32 lst = rd32(g_real_mgr + 0x0cu);
                u32 arr = lst ? rd32(lst + 0x14u) : 0;
                u32 obj = 0;
                if (arr > 0x10000u && arr < 0xf0000000u) obj = rd32(arr);
                if (!obj && lst) obj = call_guest(0x2e01f238u, lst, 0, 0, 0, (STACK_TOP - 0x1000u));
                fprintf(stderr, "mad2-input: handler list=%08x arr=%08x obj=%08x\n", lst, arr, obj);
                if (obj > 0x10000u && obj < 0xf0000000u) {
                    u32 vt = rd32(obj), fn = (vt > 0x10000u) ? rd32(vt + 0x4cu) : 0;
                    fprintf(stderr, "mad2-input: handler vt=%08x fn=%08x\n", vt, fn);
                    if (fn) call_guest_ecx(fn, obj, act, 1, 0, 0, (STACK_TOP - 0x1000u));
                }
            }
            continue;
        }
        if (e.msg) {   /* mouse: same activation fix-up as keys, then straight to the window proc */
            u32 saved_cb2 = 0;
            if (g_real_mgr && g_real_win) {
                wr32(0x2a03a498u, g_real_mgr); wr32(0x2a03a49cu, g_real_win);
                *(volatile u8 *)(xrc_mem + 0x2a03a4a4u) = 1;
                saved_cb2 = rd32(g_real_win + 0x54u); wr32(g_real_win + 0x54u, 0);
            }
            call_guest(g_wnd_proc, g_hwnd, e.msg, e.wp, e.lp, esp_scratch);
            if (g_real_win) wr32(g_real_win + 0x54u, saved_cb2);
            continue;
        }
        u32 dik = mad2_dik_from_scancode(e.sc);
        u32 lp = 1u | ((dik & 0x7fu) << 16) | (dik & 0x80u ? 0x01000000u : 0u) | (e.down ? 0u : 0xC0000000u);
        { static unsigned kd; if (kd++ < 6) fprintf(stderr, "mad2-input: key vk=%02x a498=%08x a49c=%08x flag=%02x\n", e.vk, rd32(0x2a03a498u), rd32(0x2a03a49cu), rd32(0x2a03a4a4u)); }
        u32 saved_cb = 0;
        if (g_real_mgr && g_real_win) {
            wr32(0x2a03a498u, g_real_mgr);
            wr32(0x2a03a49cu, g_real_win);
            *(volatile u8 *)(xrc_mem + 0x2a03a4a4u) = 1;
            saved_cb = rd32(g_real_win + 0x54u);
            wr32(g_real_win + 0x54u, 0);
        }
        call_guest(g_wnd_proc, g_hwnd, e.down ? 0x0100u : 0x0101u,
                   (u32)e.vk, lp, esp_scratch);
        if (g_real_win) wr32(g_real_win + 0x54u, saved_cb);
    }
}
static void mad2_pump_keys(unsigned esp_scratch) {
    /* Sampler: refresh the authoritative snapshot and queue WM_KEY transitions.
     * Guest code is entered later from the import dispatcher. */
    static unsigned char prev[512];
    if (mad2_menu_is_open()) { memset(prev, 0, sizeof prev); return; }
    mad2_refresh_key_snapshot();
    for (unsigned scv = 0; scv < 512; scv++) {
        int down = mad2_keysnap[scv] != 0;
        if (down == prev[scv]) continue;
        prev[scv] = (unsigned char)down;
        int vk = mad2_vk_from_scancode(scv);
        if (!vk) continue;
        if (g_keyq_log++ < 24)
            fprintf(stderr, "mad2-input: sc=%u vk=%02x %s -> queued\n",
                    scv, (unsigned)vk, down ? "DOWN" : "UP");
        mad2_keyq_push((unsigned)vk, down, scv);
    }
    /* The engine's WM_MOUSE* path hands window+0x50 (igMouse) to its handler. That is only valid when the window
     * recorded "mouse present" during DirectInput enumeration, which the safe-callback subset in EnumDevices now
     * answers; with MAD2_DI_NOENUM=1 posting these crashes with a null `this`, so keep both switches in step.
     * MAD2_NO_MOUSE_MSGS=1 disables posting. */
    if (!getenv("MAD2_NO_MOUSE_MSGS")) {   /* mouse -> WM_MOUSEMOVE / WM_xBUTTONDOWN/UP, client coordinates */
        static int px = -1, py = -1; static unsigned pb;
        int x, y; unsigned b; mad2_mouse_sample(&x, &y, &b);
        unsigned mk = (b & 1u ? 0x0001u : 0) | (b & 2u ? 0x0002u : 0) | (b & 4u ? 0x0010u : 0);
        unsigned lp = ((unsigned)(y & 0xffff) << 16) | (unsigned)(x & 0xffff);
        static const unsigned dn[3] = {0x0201u, 0x0204u, 0x0207u};   /* L R M */
        if (px < 0) { px = x; py = y; pb = b; }
        if (x != px || y != py) { px = x; py = y; mad2_keyq_push_msg(0x0200u, mk, lp); }
        for (int i = 0; i < 3; i++) {
            if (((b ^ pb) >> i) & 1u) {
                mad2_keyq_push_msg(((b >> i) & 1u) ? dn[i] : dn[i] + 1, mk, lp);
                if (g_keyq_log++ < 40) fprintf(stderr, "mad2-input: mouse button %d %s at %d,%d\n", i, ((b >> i) & 1u) ? "DOWN" : "UP", x, y);
            }
        }
        pb = b;
    }
    (void)esp_scratch;
}
