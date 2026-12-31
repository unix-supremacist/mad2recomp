/* Native i386 DXVK bridge. Guest pointers are real pointers only in
 * MAD2_NATIVE32. Never execute any address from the original PE images.
 * Only method pointers from explicitly registered native COM objects run here.
 * Signatures and out-interface types come from DXVK's installed d3d9.h. */
#ifndef MAD2_NATIVE_D3D9_H
#define MAD2_NATIVE_D3D9_H
#ifndef _WIN32
#include <dlfcn.h>
#endif
#include <stdbool.h>
#include "d3d9_abi_generated.h"
#define mad2_native_invoke mad2_native_invoke_plain
#if __SIZEOF_POINTER__ == 8
#include "native_d3d9_64.h"
#else
#include "native_d3d9_calls_generated.h"
#endif
#undef mad2_native_invoke
static u32 mad2_native_invoke_timed(u32 target, const u32 *a, unsigned n) { double t = wh_in(); u32 rv = mad2_native_invoke_plain(target, a, n); wh_call(target, t); return rv; }
static u32 mad2_native_invoke(u32 target, const u32 *a, unsigned n) { return __builtin_expect(mad2_where.on, 0) ? mad2_native_invoke_timed(target, a, n) : mad2_native_invoke_plain(target, a, n); }
#include "native_sm3.h"
#include "native_cost.h"
static int mad2_ph_on(void);                                                    /* native_photos.h */
static int mad2_ph_frame(u8 *bits, s32 pitch, u32 w, u32 h, int put);
void mad2_scan_key_obj(void);
void mad2_trim_input_list(void);
void mad2_xi_attach_virtual(void);
void mad2_create_keyboard_once(void);
void mad2_log_input_globals(void);
void mad2_inject_test(unsigned frame);


typedef struct { u32 obj; unsigned kind; } Mad2NativeObject;
static Mad2NativeObject mad2_native_objects[131072];
static unsigned mad2_native_nobjects;
/* obj -> index+1 open-addressing hash; the registry only ever grows. */
static u32 mad2_native_hash[262144];
static inline unsigned mad2_native_hslot(u32 obj) { return (obj * 2654435761u) >> 14; }
static u32 mad2_native_window;
#ifdef MAD2_HOST64      /* the guest and the bridge know the window by a number */
#define MAD2_SDLWIN mad2_native_sdlwin
#else
#define MAD2_SDLWIN ((void *)(uintptr_t)mad2_native_window)
#endif
/* The handle D3D9 sees as hDeviceWindow/hFocusWindow: DXVK Native takes the SDL_Window* itself, the real Windows d3d9.dll
 * needs the window's HWND. */
#if defined(_WIN32) && !defined(MAD2_HOST64)
static u32 mad2_native_hwnd;
#else
#define mad2_native_hwnd mad2_native_window
#endif
#include "native_view.h"
/* D3DPRESENT_PARAMETERS.PresentationInterval (offset 52; offset 48 is the refresh rate). The game asks for
 * D3DPRESENT_INTERVAL_IMMEDIATE from its config, which DXVK honours, so vsync never engaged. Force the default interval
 * (= one vblank) unless MAD2_NOVSYNC=1. */
static u32 mad2_present_interval(void) {
    const char *nv = getenv("MAD2_NOVSYNC");
    return nv && *nv && *nv != '0' ? 0x80000000u : 0u;
}
static void mad2_ws_vptrace(int kind, unsigned slot, const u32 *args);   /* native_widescreen.h */
static unsigned mad2_native_slot_count[128];
static void *mad2_native_sdl, *mad2_native_dxvk;
static void (*mad2_sdl_pump)(void);
#ifdef MAD2_UWP
extern void *mad2_uwp_core_window(void);
extern int mad2_uwp_window_bounds(int *w, int *h);
#endif
/* SDL is not safe to drive from several guest/loader threads at once. The
 * render thread pumps SDL in Present while a loader/input thread can poll
 * keys, mouse or boot progress (SDL_PumpEvents, SDL_PollEvent, SDL_SetWindowTitle)
 * on the same X11 connection. Keep every such call behind one lock: a mixed
 * pump can corrupt the XCB request stream or leave the presenter waiting. */
static pthread_mutex_t mad2_sdl_mu = PTHREAD_MUTEX_INITIALIZER;
static void mad2_sdl_lock(void) { pthread_mutex_lock(&mad2_sdl_mu); }
static void mad2_sdl_unlock(void) { pthread_mutex_unlock(&mad2_sdl_mu); }
/* The guest polls keyboard/mouse/pad many times per frame and every poll pumped SDL (a poll(2) syscall each time).
 * Input state only needs to be fresh to ~2ms. MAD2_SDL_PUMP_US=0 restores pump-on-every-poll. */
static void mad2_sdl_pump_throttled(void) {
    static long long last_ns; static long gap_ns = -1;
    if (gap_ns < 0) { const char *e = getenv("MAD2_SDL_PUMP_US"); gap_ns = (e ? atol(e) : 2000) * 1000L; }
    mad2_sdl_lock();
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    long long now = t.tv_sec * 1000000000LL + t.tv_nsec;
    if (now - last_ns >= gap_ns) {
        last_ns = now; double wh = wh_in(); mad2_sdl_pump(); wh_out(WH_EVENTS, wh);
    }
    mad2_sdl_unlock();
}
static const char *(*mad2_sdl_error)(void);
static unsigned mad2_native_presents;

/* Recent texture binds, mirrored into a small ring so the composite draw can
 * report which object each stage actually received and from which caller. */
typedef struct { u32 stage, tex, ra; } Mad2TexBind;
static Mad2TexBind mad2_tex_ring[32];
static unsigned mad2_tex_ring_pos;

static void mad2_native_note_vtable(u32 obj, unsigned kind);
static int mad2_bb_now;      /* save the next picture (MAD2_D3D_DUMP_BB) */
static unsigned mad2_pad_or;      /* buttons held down by native_bench.h */
static double mad2_clock_ahead;      /* seconds the clocks of the game are ahead of the real one (native_bench.h hurries it; 0 for players) */
static int mad2_native_is_target(u32 t);
static int mad2_native_kind(u32 obj) {
    for (unsigned h = mad2_native_hslot(obj), k; (k = __atomic_load_n(&mad2_native_hash[h], __ATOMIC_ACQUIRE)); h = (h + 1) & 262143u) {
        const Mad2NativeObject *o = &mad2_native_objects[k - 1];
        if (o->obj == obj) return (int)o->kind;
    }
    return -1;
}
/* SetTexture dedupe cache; cleared whenever a wrapper is (re)registered, since guest wrapper addresses get recycled. */
static u64 mad2_dd_c65[16];
static void mad2_native_register(u32 obj, unsigned kind) {
    memset(mad2_dd_c65, 0, sizeof mad2_dd_c65);
    if (!obj || kind >= MAD2_D3D_NIFACES) return;
    int old = mad2_native_kind(obj);
    if (old >= 0) {
        /* DXVK frees and reuses host addresses, and the registry never forgets
         * a released object. A new object at a known address must replace the
         * stale kind, or its methods dispatch through the wrong interface
         * table and pop the wrong number of argument bytes. */
        if ((unsigned)old != kind) {
            for (unsigned h = mad2_native_hslot(obj), k; (k = __atomic_load_n(&mad2_native_hash[h], __ATOMIC_ACQUIRE)); h = (h + 1) & 262143u) {
                Mad2NativeObject *o = &mad2_native_objects[k - 1];
                if (o->obj == obj) { o->kind = kind; break; }
            }
            static unsigned nlog;
            if (nlog++ < 40)
                fprintf(stderr, "mad2-native-d3d: registry kind change obj=%08x old=%d new=%u\n", obj, old, kind);
        }
        mad2_native_note_vtable(obj, kind);
        return;
    }
    if (mad2_native_nobjects >= 131072) die("native COM object registry exhausted");
    mad2_native_objects[mad2_native_nobjects++] = (Mad2NativeObject){obj, kind};
    mad2_native_note_vtable(obj, kind);
    { unsigned h = mad2_native_hslot(obj);
      while (mad2_native_hash[h]) h = (h + 1) & 262143u;
      __atomic_store_n(&mad2_native_hash[h], mad2_native_nobjects, __ATOMIC_RELEASE); }      /* (readers on other threads: the entry before its number) */
}

/* MAD2_MONITOR=<n> (0-based index into SDL's display list) and/or MAD2_MONITOR_NAME=<display name> pick the monitor the
 * window opens on (the name wins when both are given and it matches). Returns 1 and the display's bounds, or 0 = unset /
 * no such display (then the window goes wherever the window manager puts it, as before). */
static int mad2_native_monitor_bounds(int *bx, int *by, int *bw, int *bh) {
    static int done, ok, r[4];
    if (!done) {
        done = 1;
        const char *si = getenv("MAD2_MONITOR"), *sn = getenv("MAD2_MONITOR_NAME"), *sr = getenv("MAD2_MONITOR_RECT");
        if (sr && *sr) {
            /* The launcher passes the chosen monitor's exact rectangle. It wins: the game's own SDL may enumerate fewer displays
             * than the launcher's (an X screen without RandR is one "Generic X11 Display" spanning every monitor), so an index or
             * name lookup here could silently pick the wrong thing. */
            int a[4];
            if (sscanf(sr, "%d,%d,%d,%d", &a[0], &a[1], &a[2], &a[3]) == 4 && a[2] > 0 && a[3] > 0) {
                memcpy(r, a, sizeof r); ok = 1;
                fprintf(stderr, "mad2-native-d3d: monitor from MAD2_MONITOR_RECT %d,%d %dx%d\n", r[0], r[1], r[2], r[3]);
            }
        }
        if (!ok && ((si && *si) || (sn && *sn)) && mad2_native_sdl) {
            unsigned *(*getd)(int *) = (unsigned *(*)(int *))dlsym(mad2_native_sdl, "SDL_GetDisplays");
            const char *(*getname)(unsigned) = (const char *(*)(unsigned))dlsym(mad2_native_sdl, "SDL_GetDisplayName");
            bool (*getb)(unsigned, int *) = (bool (*)(unsigned, int *))dlsym(mad2_native_sdl, "SDL_GetDisplayBounds");
            void (*sfree)(void *) = (void (*)(void *))dlsym(mad2_native_sdl, "SDL_free");
            int n = 0; unsigned *ids = getd ? getd(&n) : NULL;
            int pick = -1;
            { const char *(*drv)(void) = (const char *(*)(void))dlsym(mad2_native_sdl, "SDL_GetCurrentVideoDriver");
              fprintf(stderr, "mad2-native-d3d: SDL video driver %s sees %d display(s):", drv && drv() ? drv() : "?", n);
              for (int i = 0; ids && i < n && getb; i++) { int rr[4] = {0, 0, 0, 0}; getb(ids[i], rr);
                  fprintf(stderr, " [%d %s %d,%d %dx%d]", i, getname && getname(ids[i]) ? getname(ids[i]) : "?", rr[0], rr[1], rr[2], rr[3]); }
              fprintf(stderr, "\n"); }
            if (ids && getb) {
                if (sn && *sn && getname)
                    for (int i = 0; i < n && pick < 0; i++) { const char *nm = getname(ids[i]); if (nm && !strcmp(nm, sn)) pick = i; }
                if (pick < 0 && si && *si) { int i = atoi(si); if (i >= 0 && i < n) pick = i; }
                if (pick >= 0 && getb(ids[pick], r) && r[2] > 0 && r[3] > 0) ok = 1;
                fprintf(stderr, "mad2-native-d3d: monitor %s (index %d of %d) -> %s %d,%d %dx%d\n", sn ? sn : (si ? si : ""), pick, n,
                        ok ? "using" : "not found, default placement", r[0], r[1], r[2], r[3]);
            }
            if (ids && sfree) sfree(ids);
        }
    }
    if (ok) { *bx = r[0]; *by = r[1]; *bw = r[2]; *bh = r[3]; }
    return ok;
}
/* Centre the window on the chosen monitor. */
static void mad2_native_place_on_monitor(void *win) {
    int bx, by, bw, bh;
    if (!win || !mad2_native_monitor_bounds(&bx, &by, &bw, &bh)) return;
    bool (*setpos)(void *, int, int) = (bool (*)(void *, int, int))dlsym(mad2_native_sdl, "SDL_SetWindowPosition");
    bool (*getsize)(void *, int *, int *) = (bool (*)(void *, int *, int *))dlsym(mad2_native_sdl, "SDL_GetWindowSize");
    int w = 0, h = 0; if (getsize) getsize(win, &w, &h);
    if (!setpos) return;
    int x = bx + (bw - w) / 2, y = by + (bh - h) / 2;
    if (x < bx) x = bx;
    if (y < by) y = by;
    setpos(win, x, y);
}

/* MAD2_WINDOW_MODE: "" or "window" = a window of MAD2_WINDOW_SIZE; "borderless" = the whole monitor without changing its mode, the picture (still
 * MAD2_WINDOW_SIZE) is stretched over it, so the launcher only passes sizes of the monitor's shape; "fullscreen" = the monitor is switched to
 * MAD2_WINDOW_SIZE; when it has no such mode (or nobody may change it, as on Wayland) it is borderless instead.
 * The D3D device stays a windowed one in every mode: SDL does the switching and undoes it when the window loses the focus or closes. */
static int mad2_window_mode(void) {
    static int m = -1;
    if (m < 0) { const char *e = getenv("MAD2_WINDOW_MODE"); m = !e ? 0 : !strcasecmp(e, "borderless") ? 1 : !strcasecmp(e, "fullscreen") ? 2 : 0; }
    return m;
}
static void mad2_native_leave_fullscreen(void) {      /* at exit: X11 would keep the changed monitor mode */
    bool (*setfs)(void *, bool) = (bool (*)(void *, bool))dlsym(mad2_native_sdl, "SDL_SetWindowFullscreen"); if (setfs) setfs(MAD2_SDLWIN, false);
}
static void mad2_native_enter_fullscreen(void *win, int w, int h) {
    if (!mad2_window_mode()) return;
    bool (*setfs)(void *, bool) = (bool (*)(void *, bool))dlsym(mad2_native_sdl, "SDL_SetWindowFullscreen");
    bool (*sync)(void *) = (bool (*)(void *))dlsym(mad2_native_sdl, "SDL_SyncWindow");
    if (!setfs) return;
    int own = 0;
    if (mad2_window_mode() == 2) {
        unsigned (*disp)(void *) = (unsigned (*)(void *))dlsym(mad2_native_sdl, "SDL_GetDisplayForWindow");
        bool (*closest)(unsigned, int, int, float, bool, void *) = (bool (*)(unsigned, int, int, float, bool, void *))dlsym(mad2_native_sdl, "SDL_GetClosestFullscreenDisplayMode");
        bool (*setmode)(void *, const void *) = (bool (*)(void *, const void *))dlsym(mad2_native_sdl, "SDL_SetWindowFullscreenMode");
        union { struct { unsigned display, format; int w, h; float density, hz; } m; char room[128]; } dm; memset(&dm, 0, sizeof dm);      /* SDL_DisplayMode */
        if (disp && closest && setmode && closest(disp(win), w, h, 0.0f, false, &dm) && dm.m.w == w && dm.m.h == h) own = setmode(win, &dm);
        fprintf(stderr, "mad2-native-d3d: fullscreen %dx%d: %s\n", w, h, own ? "display mode found" : "no such mode of the monitor (or the 32-bit libXrandr is missing), borderless instead");
    }
    bool ok = setfs(win, true); if (sync) sync(win);
    if (ok && own) atexit(mad2_native_leave_fullscreen);
    int rw = 0, rh = 0; bool (*getsize)(void *, int *, int *) = (bool (*)(void *, int *, int *))dlsym(mad2_native_sdl, "SDL_GetWindowSize"); if (getsize) getsize(win, &rw, &rh);
    fprintf(stderr, "mad2-native-d3d: %s %s, window %dx%d, picture %dx%d\n", own ? "fullscreen" : "borderless", ok ? "on" : "failed", rw, rh, w, h);
}
/* The window the game knows always has the size of the picture; in the fullscreen modes the real one can be bigger. */
static void mad2_native_game_window_size(int *w, int *h) {
    mad2_native_window_size(w, h);
}
/* Once a picture: how big is the window now? */
static void mad2_view_poll(void) {
    static bool (*getsize)(void *, int *, int *), (*setsize)(void *, int, int); static struct { unsigned at; int w, h; } ev[64]; static int n = -1;
    if (n < 0) {
        getsize = (bool (*)(void *, int *, int *))dlsym(mad2_native_sdl, "SDL_GetWindowSize"); setsize = (bool (*)(void *, int, int))dlsym(mad2_native_sdl, "SDL_SetWindowSize"); n = 0;
        for (const char *p = getenv("MAD2_TEST_RESIZE"); p && *p && n < 64 && sscanf(p, "%u:%dx%d", &ev[n].at, &ev[n].w, &ev[n].h) == 3; p = strchr(p, ';') ? strchr(p, ';') + 1 : "") n++;
    }
    if (setsize) for (int i = 0; i < n; i++) if (ev[i].at == mad2_native_presents) { fprintf(stderr, "mad2-view: test, window %dx%d\n", ev[i].w, ev[i].h); setsize(MAD2_SDLWIN, ev[i].w, ev[i].h); }
    int w = 0, h = 0; if (!getsize || !getsize(MAD2_SDLWIN, &w, &h) || w < 64 || h < 64) return;      /* minimised */
    mad2_view.ww = w; mad2_view.wh = h;
    if (w != mad2_view.tw || h != mad2_view.th) { mad2_view.tw = w; mad2_view.th = h; mad2_view.since = view_now(); }
}
/* The game's own video options want this size (source/patches/ScriptInfoLib.video1.edit). mad2_view_service() carries it out between two ticks. */
int mad2_view_ask(int w, int h) {
    if (!mad2_view.own) return 0; if (w < 320 || h < 240 || (w == mad2_view.w && h == mad2_view.h)) return 1;
    mad2_view.aw = w; mad2_view.ah = h; mad2_view.asked = 0; fprintf(stderr, "mad2-view: the video options ask for %dx%d\n", w, h); return 1;
}
static void mad2_view_window(int w, int h) {
    bool (*setsize)(void *, int, int) = (bool (*)(void *, int, int))dlsym(mad2_native_sdl, "SDL_SetWindowSize"), (*restore)(void *) = (bool (*)(void *))dlsym(mad2_native_sdl, "SDL_RestoreWindow");
    if (restore) restore(MAD2_SDLWIN); if (setsize) setsize(MAD2_SDLWIN, w, h); mad2_native_place_on_monitor(MAD2_SDLWIN);
}

static u32 mad2_native_ensure_window(void) {
    if (mad2_native_window) return mad2_native_window;
#ifdef MAD2_UWP
    /* UWP: no SDL3. The host app (source/uwp/uwp_game.cpp) owns the CoreWindow
     * and pumps its dispatcher; the window handle given to d3d9on11 is the
     * ICoreWindow pointer itself (native_d3d9_64.h: mad2_native_wnd). */
    mad2_native_wnd = mad2_uwp_core_window();
    if (!mad2_native_wnd) { fprintf(stderr, "mad2-native-d3d: no CoreWindow\n"); die("CoreWindow"); }
    mad2_native_window = 0x00c0de00u;
    { int ww = 1920, wh = 1080; mad2_uwp_window_bounds(&ww, &wh); fprintf(stderr, "mad2-native-d3d: CoreWindow %p %dx%d\n", mad2_native_wnd, ww, wh); }
    mad2_boot_stage("window created");
    return mad2_native_window;
#endif
    const char *lib = getenv("MAD2_SDL_LIB");
#ifdef _WIN32
    if (!lib) lib = "SDL3.dll";
#else
    if (!lib) lib = "tools/native32/usr/lib32/libSDL3.so.0";
#endif
    mad2_native_sdl = dlopen(lib, RTLD_NOW | RTLD_GLOBAL);
    if (!mad2_native_sdl) { fprintf(stderr, "SDL3: %s\n", dlerror()); die("load native32 SDL3"); }
    bool (*init)(u32) = dlsym(mad2_native_sdl, "SDL_Init");
    void *(*create)(const char *, int, int, unsigned long long) = dlsym(mad2_native_sdl, "SDL_CreateWindow");
    mad2_sdl_pump = dlsym(mad2_native_sdl, "SDL_PumpEvents");
    mad2_sdl_error = dlsym(mad2_native_sdl, "SDL_GetError");
    if (!init || !create || !mad2_sdl_pump || !mad2_sdl_error) die("SDL3 entry point missing");
    if (!init(0x20u)) { fprintf(stderr, "SDL3: %s\n", mad2_sdl_error()); die("SDL3 video init"); }
    int win_w, win_h;
    mad2_native_window_size(&win_w, &win_h);
    const char *wt = (g_wnd_title && *g_wnd_title) ? g_wnd_title : "MAD2 native recomp";
#ifdef _WIN32
    /* No SDL_WINDOW_VULKAN: the real d3d9.dll renders into the plain Win32 window. */
#ifdef MAD2_HOST64
    mad2_native_sdlwin = create(wt, win_w, win_h, mad2_window_mode() ? 0ull : 0x20ull); mad2_native_window = mad2_native_sdlwin ? 0x00c0de00u : 0;
#else
    mad2_native_window = (u32)(uintptr_t)create(wt, win_w, win_h, mad2_window_mode() ? 0ull : 0x20ull /* resizable */);
#endif
    if (!mad2_native_window) { fprintf(stderr, "SDL3: %s\n", mad2_sdl_error()); die("SDL3 window"); }
    {
        unsigned (*getprops)(void *) = (unsigned (*)(void *))dlsym(mad2_native_sdl, "SDL_GetWindowProperties");
        void *(*getptr)(unsigned, const char *, void *) = (void *(*)(unsigned, const char *, void *))dlsym(mad2_native_sdl, "SDL_GetPointerProperty");
        if (getprops && getptr)
#ifdef MAD2_HOST64
            mad2_native_wnd = getptr(getprops(MAD2_SDLWIN), "SDL.window.win32.hwnd", NULL);
        if (!mad2_native_wnd) die("SDL3 window has no Win32 HWND");
#else
            mad2_native_hwnd = (u32)(uintptr_t)getptr(getprops(MAD2_SDLWIN), "SDL.window.win32.hwnd", NULL);
        if (!mad2_native_hwnd) die("SDL3 window has no Win32 HWND");
        fprintf(stderr, "mad2-native-d3d: HWND %08x\n", mad2_native_hwnd);
#endif
    }
#else
#ifdef MAD2_HOST64
    mad2_native_sdlwin = create(wt, win_w, win_h, 0x10000000ull | (mad2_window_mode() ? 0ull : 0x20ull /* resizable */));
    mad2_native_window = mad2_native_sdlwin ? 0x00c0de00u : 0;
#else
    mad2_native_window = (u32)(uintptr_t)create(wt, win_w, win_h, 0x10000000ull | (mad2_window_mode() ? 0ull : 0x20ull /* resizable */));
#endif
    if (!mad2_native_window) { fprintf(stderr, "SDL3: %s\n", mad2_sdl_error()); die("SDL3 Vulkan window"); }
#endif
    mad2_native_place_on_monitor(MAD2_SDLWIN);
    /* SDL_CreateWindow returns a hidden window; without SDL_ShowWindow the X
     * server never maps it and a root-window capture is black even though
     * DXVK presents every frame. */
    {
        bool (*show)(void *) = dlsym(mad2_native_sdl, "SDL_ShowWindow");
        bool (*raise_win)(void *) = dlsym(mad2_native_sdl, "SDL_RaiseWindow");
        if (show) show(MAD2_SDLWIN);
        if (raise_win) raise_win(MAD2_SDLWIN);
        mad2_native_enter_fullscreen(MAD2_SDLWIN, win_w, win_h);
        fprintf(stderr, "SDL3: window shown (%s)\n", show ? "SDL_ShowWindow" : "missing");
    }
    fprintf(stderr, "mad2-native-d3d: SDL3 window %08x\n", mad2_native_window);
    mad2_boot_stage("window created");
    return mad2_native_window;
}

static int mad2_native_set_title(const char *title) {
    /* Keep a non-empty, findable title: an empty WM_NAME makes the window
     * impossible to target for focus/key injection on a headless X server. */
    if (!title || !*title) title = "MAD2 native recomp";
    if (!mad2_native_window) return 1; /* applied when the SDL window is created */
#ifdef MAD2_UWP
    return 1;                            /* no window title on an Xbox */
#endif
    /* SDL routes this to Xlib (XSetTextProperty) over the SAME non-blocking
     * XCB socket SDL presents on. Under render load the write returns EAGAIN
     * and Xlib tears down the connection ("X connection broken", XIO 11/14).
     * Observed death stacks: guest SetWindowTextA -> SDL_SetWindowTitle ->
     * XChangeProperty -> _XFlush -> _XIOError. So: apply title updates only
     * while the connection is quiet (before the first present - exactly the
     * long boot window where progress titles matter); afterwards just record
     * the pending value. MAD2_TITLE_UPDATES=1 forces live updates, =0
     * disables them entirely (stderr progress always works). */
    const char *tu = getenv("MAD2_TITLE_UPDATES");
    int live = tu ? atoi(tu) : (mad2_native_presents ? 0 : 1);
    if (!live) return 1;
    bool (*set_title)(void *, const char *) = dlsym(mad2_native_sdl, "SDL_SetWindowTitle");
    if (!set_title) return 0;
    /* Same lock as the event pumps: guest/loader threads call SetWindowTextA
     * while the render thread presents on the same SDL/X11 connection. */
    mad2_sdl_lock();
    int ok = set_title(MAD2_SDLWIN, title);
    mad2_sdl_unlock();
    return ok;
}

static u32 mad2_native_create9(u32 sdk) {
    mad2_native_ensure_window();
    const char *lib = getenv("MAD2_DXVK_LIB");
#ifdef MAD2_UWP
    if (!lib) lib = "d3d9on11.dll";      /* our Direct3D 11 backend, packaged */
#elif defined(_WIN32)
    if (!lib) lib = "d3d9.dll";   /* the system/Wine d3d9: real Windows D3D9, no DXVK Native */
#else
    if (!lib) lib = "tools/dxvk-native/usr/lib32/libdxvk_d3d9.so.0";
#endif
    /* DXVK Native's exported Linux entry points use cdecl, unlike Win32. */
    u32 obj = 0;
#if defined(_WIN32) && !defined(MAD2_UWP)
    char own[MAX_PATH + 16]; UINT sl = GetSystemDirectoryA(own, MAX_PATH); snprintf(own + sl, sizeof own - sl, "\\d3d9.dll");
    if (getenv("MAD2_DXVK_LIB") && !mad2_win_d3d_works(lib)) { fprintf(stderr, "mad2-native-d3d: %s does not work on this PC (no graphics driver with what it needs?), taking Windows' own Direct3D 9\n", lib); lib = own; }
#endif
    mad2_native_dxvk = dlopen(lib, RTLD_NOW | RTLD_GLOBAL);
#ifdef MAD2_HOST64
    void *(*fn)(u32) = mad2_native_dxvk ? (void *(*)(u32))dlsym(mad2_native_dxvk, "Direct3DCreate9") : NULL;
    if (fn) obj = d9_guest(fn(sdk), 0);
#else
    typedef u32 (MAD2_HOSTCALL *Create9)(u32);
    Create9 fn = mad2_native_dxvk ? (Create9)dlsym(mad2_native_dxvk, "Direct3DCreate9") : NULL;
    if (fn) obj = fn(sdk);
#endif
    if (!obj) fprintf(stderr, "mad2-native-d3d: %s: %s\n", lib, !mad2_native_dxvk ? dlerror() : !fn ? "no Direct3DCreate9" : "Direct3DCreate9 gave nothing");
#ifdef _WIN32
    fprintf(stderr, "mad2-native-d3d: drawing with %s\n", lib);
#endif
    if (!mad2_native_dxvk) die("load native32 DXVK");
    if (!obj) die("real DXVK Direct3DCreate9 returned NULL");
    mad2_native_register(obj, 0);
    fprintf(stderr, "mad2-native-d3d: real Direct3DCreate9 sdk=%u object=%08x\n", sdk, obj);
    return obj;
}

/* MAD2_SHADOW_RES=2048 or 4096: a finer shadow map. The game draws all shadows into one 1024x1024 texture; its size is also written into every pixel
 * shader that reads it (they filter 4x4 texels by hand), so texture, depth buffer, viewport and those constants change together. */
static u32 mad2_shadow_res(void) {
    static u32 n;
    if (!n) { const char *e = getenv("MAD2_SHADOW_RES"); n = e ? (u32)atoi(e) : 1024u; if (n != 2048u && n != 4096u && n != 8192u) n = 1024u; if (n != 1024u) fprintf(stderr, "mad2-shadow: %ux%u shadow map\n", n, n); }
    return n;
}
static void mad2_shadow_size(u32 *w, u32 *h, u32 fmt) {      /* R32F, or a depth format */
    if (*w == 1024u && *h == 1024u && (fmt == 114u || fmt == 71u || fmt == 75u || fmt == 77u || fmt == 79u || fmt == 80u)) *w = *h = mad2_shadow_res();
}
/* the constants 1024, 1/1024 and 2/1024 of a pixel shader that has the shadow map; returns a changed copy (valid until the next call) or p */
static u32 mad2_shadow_shader(u32 p) {
    static u32 buf; u32 q = p + 4, n, k = mad2_shadow_res() / 1024u; int uses = 0;
    if (k == 1 || p < 0x10000u || (rd32(p) >> 16) != 0xffffu) return p;
    for (; rd32(q) != 0x0000ffffu && q - p < 65532u; q += 4) if ((rd32(q) & 0xffffu) == 0xfffeu) {
        u32 len = 4 * ((rd32(q) >> 16) & 0x7fffu); if (memmem(xrc_mem + q + 4, len, "DepthTex", 9)) uses = 1; q += len; }
    n = q + 4 - p;
    if (!uses || n > 65536u) return p;
    if (!buf) buf = guest_alloc(65536);
    memcpy(xrc_mem + buf, xrc_mem + p, n);
    for (q = 4; q < n; ) {
        u32 t = rd32(buf + q), op = t & 0xffffu;
        if (op == 0xffffu) break;
        if (op == 0xfffeu) { q += 4 + 4 * ((t >> 16) & 0x7fffu); continue; }
        if (op == 81u) for (int i = 0; i < 4; i++) {
            float f; memcpy(&f, xrc_mem + buf + q + 8 + 4 * i, 4);
            if (f == 1024.0f) f *= (float)k; else if (fabsf(f) == 1.0f / 1024 || fabsf(f) == 2.0f / 1024) f /= (float)k;
            memcpy(xrc_mem + buf + q + 8 + 4 * i, &f, 4); }
        q += 4 + 4 * ((t >> 24) & 15u);
    }
    return buf;
}


/* D3DX helpers the engine calls instead of the device methods. They are not
 * IDirect3DDevice9 methods, so they cannot go through the vtable bridge; do
 * the equivalent call on the real device and report the same HRESULT. */
static u32 mad2_native_d3dx_create_texture(XCtx *c) {
    /* D3DXCreateTexture(device, width, height, mipLevels, usage, format, pool,
     *                        **texture) */
    u32 dev = stack_arg(c, 0), w = stack_arg(c, 1), h = stack_arg(c, 2);
    u32 mips = stack_arg(c, 3), usage = stack_arg(c, 4), fmt = stack_arg(c, 5);
    u32 pool = stack_arg(c, 6), pp = stack_arg(c, 7);
    if (mad2_native_kind(dev) != 1 || !pp) { c->eax = 0x8876086cu; return 1; }
    if (!w) w = 1;
    if (!h) h = 1;
    if (!mips) mips = 1;
    wr32(pp, 0);
    /* Go through the registered-device bridge, exactly as a guest call to
     * IDirect3DDevice9::CreateTexture would: the vtable slot holds a thunk
     * that the dispatcher resolves, and the native call uses DXVK's Linux
     * cdecl convention. Calling the DXVK slot directly crashes. */
    u32 vt = rd32(dev);
    u32 thunk = vt ? rd32(vt + 23 * 4) : 0;
    if (!thunk) { c->eax = 0x8876086cu; return 1; }
    u32 saved_esp = c->esp, saved_eip = c->eip;
    u32 sp = c->esp - 0x100;
    /* IDirect3DDevice9::CreateTexture takes a trailing pSharedHandle. Passing
     * only the D3DX arguments made DXVK read a garbage handle from the stack
     * and reject the call with D3DERR_INVALIDCALL. */
    if (usage & 1u) mad2_shadow_size(&w, &h, fmt);
    u32 args[9] = {dev, w, h, mips, usage, fmt, pool, pp, 0};
    wr32(sp, 0xfffffff0u);
    for (unsigned i = 0; i < 9; i++) wr32(sp + 4 + 4 * i, args[i]);
    c->esp = sp;
    c->eip = 0xfffffff0u;
    xrc_dispatch(c, thunk);
    u32 rv = c->eax;
    c->esp = saved_esp;
    c->eip = saved_eip;
    if ((s32)rv >= 0 && rd32(pp)) mad2_native_register(rd32(pp), 3); /* 3 = IDirect3DTexture9 (4 is the vertex buffer) */
    if (MAD2_VERBOSE) fprintf(stderr, "mad2-native-d3d: D3DXCreateTexture %ux%u fmt=%u -> HRESULT=%08x tex=%08x\n",
            w, h, fmt, rv, rd32(pp));
    c->eax = rv;
    return 1;
}

/* D3DXLoadSurfaceFromMemory: copy pixels into a real DXVK surface through its
 * LockRect/UnlockRect, which is what the engine expects from the D3DX helper.
 * Only the common uncompressed formats are sized here; an unknown format is
 * refused rather than guessed. */
static u32 mad2_native_bytes_per_pixel(u32 fmt) {
    switch (fmt) {
    case 21: case 22: case 31: case 32: case 33: case 35: return 4; /* 32-bit */
    case 36: return 8;                                             /* A16B16G16R16 */
    case 111: return 2;                                            /* R16F */
    case 112: case 114: return 4;                                  /* G16R16F, R32F */
    case 113: case 115: return 8;                                  /* A16B16G16R16F, G32R32F */
    case 116: return 16;                                           /* A32B32G32R32F */
    case 23: case 24: case 25: case 26: case 30: case 34: return 2;
    case 51: case 60: case 61: case 62: return 2;
    case 27: case 28: case 50: case 52: case 20: case 41: return 1;
    default: return 0;
    }
}

/* Row geometry for an upload: compressed formats advance by 4x4 blocks. */
static int mad2_native_upload_geometry(u32 fmt, u32 sw, u32 sh,
                                       u32 *row_bytes, u32 *rows, u32 *pixel_bpp) {
    switch (fmt) {
    case 0x31545844u: case 0x32545844u:        /* DXT1, DXT2 */
        *row_bytes = ((sw + 3) / 4) * 8;
        *rows = (sh + 3) / 4;
        *pixel_bpp = 0;
        return 1;
    case 0x33545844u: case 0x34545844u: case 0x35545844u:  /* DXT3/4/5 */
        *row_bytes = ((sw + 3) / 4) * 16;
        *rows = (sh + 3) / 4;
        *pixel_bpp = 0;
        return 1;
    default: break;
    }
    u32 bpp = mad2_native_bytes_per_pixel(fmt);
    if (!bpp) return 0;
    *row_bytes = sw * bpp;
    *rows = sh;
    *pixel_bpp = bpp;
    return 1;
}

/* MAD2_POSTRACE=file: one line per frame: seconds, player x y z (frame-rate tests: tools/test/physics.sh) */
static u32 g_heap_top;      /* linux_runtime.c */
static void mad2_mad1_moves(void);       /* native_mad1moves.h */
static void mad2_cm_frame(void);         /* native_coinmagnet.h */
static void mad2_mad1_golf(void); static void mad2_mad1_level(void);        /* native_mad1golf.h */
static void mad2_postrace(void) {
    static FILE *f; static int init; static const u32 ch[6] = { 0x1C, 0x20, 0x148, 0x8, 0x160, 0x54 };
    if (!init) { const char *e = getenv("MAD2_POSTRACE"); init = 1; if (e && *e) { f = fopen(e, "w"); if (f) setvbuf(f, NULL, _IOLBF, 4096); } }
    if (!f) return;
    u32 a = rd32(0x44000000u + 0x1A030u);
    {   u32 a = rd32(0x44000000u + 0x1A030u); for (int i = 0; i < 6 && a >= 0x10000u; i++) a = rd32(a + ch[i]);
        if (a >= 0x10000u && getenv("MAD2_POSSET"))
    {   /* MAD2_POSSET="ms:x,y,z": put the player there once (ms since the first position); MAD2_POSHOLD=1: keep them there */
        static int st; static float ms, q[3]; static struct timespec t0; struct timespec n; clock_gettime(CLOCK_MONOTONIC, &n);
        if (!st) { const char *e = getenv("MAD2_POSSET"); t0 = n; st = e && sscanf(e, "%f:%f,%f,%f", &ms, q, q + 1, q + 2) == 4 ? 1 : 2; }
        if (st == 1 && (n.tv_sec - t0.tv_sec) * 1e3 + (n.tv_nsec - t0.tv_nsec) / 1e6 >= ms) { memcpy(xrc_mem + a + 0xd0, q, 12); if (!getenv("MAD2_POSHOLD")) st = 2; }
    }
    }
    static int ball = -1; static const char *nm; if (ball < 0) { ball = getenv("MAD2_POSBALL") != NULL; nm = getenv("MAD2_POSACTOR"); if (nm && !*nm) nm = NULL; }
    if (nm) {   /* MAD2_POSACTOR=name: every copy of this actor instead of the player, "time id x y z"; looked for in the guest heap every 10 s */
        static u32 act[64]; static int na; static time_t n; time_t now = time(NULL); u32 end = g_heap_top - 0x400u; size_t l = strlen(nm);
        #define MAD2_IN(p) ((p) >= 0x80000000u && (p) < end)
        if (now - n >= 10) {     /* (the search holds the game up for a third of a second) */
            n = now; na = 0; u32 lo = ~0u, hi = 0; static u8 is[1 << 16]; memset(is, 0, sizeof is);
            for (u8 *q = xrc_mem + 0x80000000u, *z = xrc_mem + end; (q = memmem(q, (size_t)(z - q), nm, l)); q++) { u32 p = (u32)(q - xrc_mem); if (p < lo) lo = p; if (p > hi) hi = p; is[(p >> 2) & 0xffff] = 1; }
            if (hi) for (u32 w = 0x80000000u; na < 64 && w < end; w += 4) { u32 v = rd32(w + 8); if (v < lo || v > hi || !is[(v >> 2) & 0xffff] || memcmp(xrc_mem + v, nm, l) || rd32(w) - 0x44000000u >= 0x20000u || !MAD2_IN(rd32(w + 0x148))) continue; act[na++] = w; }
        }
        struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
        for (int i = 0; i < na; i++) { float p[3]; memcpy(p, xrc_mem + act[i] + 0x90, 12);      /* where it is drawn (coins have no body that moves) */
            if (p[0] || p[2]) fprintf(f, "%.4f %x %.3f %.3f %.3f\n", t.tv_sec + t.tv_nsec * 1e-9, act[i], p[0], p[1], p[2]); }
        for (int i = 0; i < 6 && a >= 0x10000u; i++) a = rd32(a + ch[i]);      /* and the player, as actor 0 */
        if (a >= 0x10000u) { float p[3]; memcpy(p, xrc_mem + a + 0xd0, 12); fprintf(f, "%.4f 0 %.3f %.3f %.3f\n", t.tv_sec + t.tv_nsec * 1e-9, p[0], p[1], p[2]); }
        #undef MAD2_IN
        return;
    } else for (int i = 0; i < 5 && a >= 0x10000u; i++) a = rd32(a + ch[i]);
    if (a < 0x10000u) return;
    if (ball) { a = rd32(a + 0x6c); if (a >= 0x10000u) a += 0x1c8 - 0xd0; }       /* MAD2_POSBALL=1: golf, the ball */
    else a = rd32(a + ch[5]);
    if (a < 0x10000u) return;
    float p[3]; memcpy(p, xrc_mem + a + 0xd0, 12);
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); fprintf(f, "%.4f %.4f %.4f %.4f\n", t.tv_sec + t.tv_nsec * 1e-9, p[0], p[1], p[2]);
}

/* Call a registered native COM method through the same guest-thunk dispatcher
 * the engine uses. The vtable entries are guest thunks, not raw DXVK pointers,
 * so they must be entered with a synthetic stack (ret, this, args...). */
static u32 mad2_native_method32(XCtx *c, u32 obj, unsigned slot,
                                const u32 *argv, unsigned argc) {
    u32 vt = rd32(obj);
    u32 thunk = vt ? rd32(vt + slot * 4) : 0;
    if (!thunk) return 0x8876086cu;
    u32 saved_esp = c->esp, saved_eip = c->eip;
    u32 sp = c->esp - 0x100;
    wr32(sp, 0xfffffff0u);
    wr32(sp + 4, obj);
    for (unsigned i = 0; i < argc; i++) wr32(sp + 8 + 4 * i, argv[i]);
    c->esp = sp;
    c->eip = 0xfffffff0u;
    xrc_dispatch(c, thunk);
    u32 rv = c->eax;
    c->esp = saved_esp;
    c->eip = saved_eip;
    return rv;
}

static int mad2_native_load_surface(XCtx *c) {
    u32 surf = stack_arg(c, 0), srcmem = stack_arg(c, 3), srcfmt = stack_arg(c, 4);
    u32 srcpitch = stack_arg(c, 5), psrc = stack_arg(c, 7);
    if (mad2_native_kind(surf) < 0) { c->eax = 0x8876086cu; return 1; }

    u32 desc = guest_alloc(32);
    u32 a1[1] = { desc };
    u32 rv = mad2_native_method32(c, surf, 12, a1, 1);     /* GetDesc */
    if ((s32)rv < 0) { c->eax = rv; return 1; }

    u32 row_bytes = 0, rows = 0, bpp = 0;
    u32 w = rd32(desc + 24), h = rd32(desc + 28);
    if (getenv("MAD2_TRACE_UPLOAD")) {
        u32 pdst = stack_arg(c, 2);
        fprintf(stderr, "[DEBUG-waterhole-upload] surface=%08x dstfmt=%u dst=%ux%u srcfmt=%u pitch=%u src=%08x srcrect=%08x dstrect=%08x filter=%08x key=%08x\n",
                surf, rd32(desc), w, h, srcfmt, srcpitch, srcmem, psrc, pdst,
                stack_arg(c, 8), stack_arg(c, 9));
        if (psrc) fprintf(stderr, "[DEBUG-waterhole-upload] srcrect=%u,%u,%u,%u\n", rd32(psrc), rd32(psrc+4), rd32(psrc+8), rd32(psrc+12));
        if (pdst) fprintf(stderr, "[DEBUG-waterhole-upload] dstrect=%u,%u,%u,%u\n", rd32(pdst), rd32(pdst+4), rd32(pdst+8), rd32(pdst+12));
    }
    u32 sx = 0, sy = 0, sw = w, sh = h;
    if (psrc) {
        u32 x1 = rd32(psrc), y1 = rd32(psrc + 4), x2 = rd32(psrc + 8), y2 = rd32(psrc + 12);
        if (x2 > x1) { sx = x1; sw = x2 - x1; }
        if (y2 > y1) { sy = y1; sh = y2 - y1; }
    }
    if (sw > w) sw = w;
    if (sh > h) sh = h;
    if (!w || !h || !mad2_native_upload_geometry(srcfmt, sw, sh, &row_bytes, &rows, &bpp)) {
        fprintf(stderr, "mad2-native-d3d: D3DXLoadSurfaceFromMemory: unsupported "
                "upload fmt=%u size=%ux%u\n", srcfmt, w, h);
        c->eax = 0x8876086cu;
        return 1;
    }

    u32 lr = guest_alloc(8);
    u32 a2[3] = { lr, 0, 0 };
    rv = mad2_native_method32(c, surf, 13, a2, 3);         /* LockRect */
    if ((s32)rv < 0) { c->eax = rv; return 1; }

    s32 dpitch = (s32)rd32(lr);
    u32 bits = rd32(lr + 4);
    if (!bits || dpitch == 0) {
        fprintf(stderr, "mad2-native-d3d: LoadSurface locked pitch=%d bits=%08x rv=%08x\n",
                dpitch, bits, rv);
        mad2_native_method32(c, surf, 14, NULL, 0);
        c->eax = 0x8876086cu;
        return 1;
    }
    u32 row = row_bytes;
    u32 dstride = (u32)(dpitch < 0 ? -dpitch : dpitch);
    if (row > dstride) row = dstride;
    for (u32 y = 0; y < rows; y++) {
        u32 dst = dpitch < 0 ? (bits + (h - 1 - (sy + y)) * dstride)
                             : (bits + (sy + y) * dstride);
        u32 s = srcmem + (sy + y) * srcpitch + sx * bpp;
        memcpy(xrc_mem + dst, xrc_mem + s, row);
    }
    if (srcfmt == 0x35545844u && !sx && !sy && sw == w && sh == h) mad2_icons_upload(surf, w, h, bits, dpitch);
    mad2_native_method32(c, surf, 14, NULL, 0);            /* UnlockRect */
    if (MAD2_VERBOSE) fprintf(stderr, "mad2-native-d3d: D3DXLoadSurfaceFromMemory %ux%u fmt=%u "
            "pitch=%u -> copied %ux%u\n", w, h, srcfmt, srcpitch, sw, sh);
    c->eax = 0;
    return 1;
}

/* Every function pointer that appears in a registered D3D object's vtable. A native method call can only target one of
 * these, so dispatch can reject everything else (imports, translated code) without the object-registry lookup. */
static u32 mad2_native_tset[16384];
static void mad2_native_note_vtable(u32 obj, unsigned kind) {
    u32 vt = rd32(obj);
    if (!vt || kind >= MAD2_D3D_NIFACES) return;
    for (unsigned i = 0; i < mad2_d3d_ifaces[kind].n; i++) {
        u32 t = rd32(vt + i * 4);
        if (!t) continue;
        unsigned h = (t * 2654435761u) >> 18;
        for (unsigned n = 0; n < 16384; n++, h = (h + 1) & 16383u) {
            u32 cur = __atomic_load_n(&mad2_native_tset[h], __ATOMIC_ACQUIRE);
            if (cur == t) break;
            if (!cur) { __atomic_store_n(&mad2_native_tset[h], t, __ATOMIC_RELEASE); break; }
        }
    }
}
static int mad2_native_is_target(u32 t) {
    unsigned h = (t * 2654435761u) >> 18;
    for (unsigned n = 0; n < 16384; n++, h = (h + 1) & 16383u) {
        u32 cur = __atomic_load_n(&mad2_native_tset[h], __ATOMIC_ACQUIRE);
        if (cur == t) return 1;
        if (!cur) return 0;
    }
    return 0;
}
/* ---- shadow fix (ported from the mad2shadowfix mod) -------------------------------------------------------------------
 * On DXVK/RADV the engine's shadow pass alpha-tests every fragment and the 1024x1024 R32F shadow map comes out blank, so
 * (1) while render target 0 is a 1024x1024 R32F surface, SetRenderState(D3DRS_ALPHATESTENABLE, nonzero) is rewritten to 0
 *     (cutout casters such as hair and foliage then cast solid silhouettes - the mod's documented trade-off);
 * (2) D3DFMT_D32 -> D3DFMT_D24X8 and D3DFMT_D24X4S4 -> D3DFMT_D24S8 on texture/render-target/depth-surface creation
 *     (DXVK has no mapping for those two depth formats).
 * It lives here, on the host side of the D3D9 layer, so it is independent of the XRC-generated code: re-translating the
 * modules with a newer XRC never touches it. Defaults match the mod (both on); MAD2_SHADOW_FIX=0 and MAD2_DEPTH_REMAP=0
 * switch the two halves off for A/B. Slots are resolved by method name, so a regenerated ABI table cannot shift them. */
static struct {
    int init, alpha_on, remap_on, in_pass;
    unsigned s_rs, s_rt, s_present, s_reset, s_ctex, s_cvol, s_ccube, s_crt, s_cds, s_cps, s_cvs, s_vp;
    u32 desc, vp;
    unsigned long n_passes, n_alpha, n_remap;
} mad2_sf;

static unsigned mad2_sf_slot(const char *name) {
    const Mad2D3DInterface *d = &mad2_d3d_ifaces[1];   /* IDirect3DDevice9 */
    for (unsigned i = 0; i < d->n; i++)
        if (!strcmp(d->methods[i].name, name)) return i;
    return ~0u;
}

static void mad2_sf_remap(u32 *fmt, const char *what) {
    u32 to = *fmt == 71u ? 77u : *fmt == 79u ? 75u : 0u;   /* D32 -> D24X8, D24X4S4 -> D24S8 */
    if (!to) return;
    if (mad2_sf.n_remap++ < 4)
        fprintf(stderr, "mad2-shadowfix: %s depth format %u -> %u\n", what, *fmt, to);
    *fmt = to;
}

static inline void mad2_shadowfix(XCtx *c, int kind, unsigned slot, u32 *args) {
    if (kind != 1) return;
    if (!mad2_sf.init) {
        const char *a = getenv("MAD2_SHADOW_FIX"), *r = getenv("MAD2_DEPTH_REMAP");
        mad2_sf.alpha_on = !(a && !strcmp(a, "0"));
        mad2_sf.remap_on = !(r && !strcmp(r, "0"));
        mad2_sf.s_rs = mad2_sf_slot("SetRenderState");
        mad2_sf.s_rt = mad2_sf_slot("SetRenderTarget");
        mad2_sf.s_present = mad2_sf_slot("Present");
        mad2_sf.s_reset = mad2_sf_slot("Reset");
        mad2_sf.s_ctex = mad2_sf_slot("CreateTexture");
        mad2_sf.s_cvol = mad2_sf_slot("CreateVolumeTexture");
        mad2_sf.s_ccube = mad2_sf_slot("CreateCubeTexture");
        mad2_sf.s_crt = mad2_sf_slot("CreateRenderTarget");
        mad2_sf.s_cds = mad2_sf_slot("CreateDepthStencilSurface");
        mad2_sf.s_cps = mad2_sf_slot("CreatePixelShader"); mad2_sf.s_cvs = mad2_sf_slot("CreateVertexShader"); mad2_sf.s_vp = mad2_sf_slot("SetViewport");
        mad2_sf.desc = guest_alloc(32);
        mad2_sf.init = 1;
        fprintf(stderr, "mad2-shadowfix: alpha-test fix %s, depth remap %s\n",
                mad2_sf.alpha_on ? "on" : "off", mad2_sf.remap_on ? "on" : "off");
    }
    if (slot == mad2_sf.s_cps || slot == mad2_sf.s_cvs) {      /* (MAD2_DUMP_SHADERS: native_sm3.h) */
        if (slot == mad2_sf.s_cps) args[1] = mad2_shadow_shader(args[1]);
        if (args[1] > 0x10000u) sm3_seen((const u32 *)G2H(args[1]));
        return;
    }
    if (slot == mad2_sf.s_rs) {                       /* SetRenderState(self, State, Value) - the hot one */
        if (mad2_sf.in_pass && args[1] == 15u /* D3DRS_ALPHATESTENABLE */ && args[2]) {
            args[2] = 0;
            unsigned long n = ++mad2_sf.n_alpha;
            if (n == 1 || n == 10 || n == 100 || n == 1000 || n == 10000 || n == 100000)
                fprintf(stderr, "mad2-shadowfix: alpha test forced off in the shadow pass (%lu so far)\n", n);
        }
    } else if (slot == mad2_sf.s_rt) {                /* SetRenderTarget(self, index, surface) */
        if (!mad2_sf.alpha_on || args[1] != 0) return;
        int shadow = 0;
        if (args[2]) {
            u32 da[1] = { mad2_sf.desc };
            if (mad2_native_method32(c, args[2], 12 /* IDirect3DSurface9::GetDesc */, da, 1) == 0)
                shadow = rd32(mad2_sf.desc) == 114u /* D3DFMT_R32F */ && rd32(mad2_sf.desc + 24) == mad2_shadow_res() &&
                         rd32(mad2_sf.desc + 28) == mad2_shadow_res();
        }
        if (shadow && !mad2_sf.in_pass) {
            if (mad2_sf.n_passes++ == 0) fprintf(stderr, "mad2-shadowfix: shadow pass detected (RT %ux%u R32F)\n", mad2_shadow_res(), mad2_shadow_res());
            mad2_sf.in_pass = 1; co_mark(CO_SHADOW);
        } else if (!shadow) {
            if (mad2_sf.in_pass) co_mark(CO_WORLD);
            mad2_sf.in_pass = 0;
        }
    } else if (slot == mad2_sf.s_vp) {
        if (mad2_sf.in_pass && mad2_shadow_res() != 1024u && args[1] > 0x10000u && rd32(args[1] + 8) <= 1024u && rd32(args[1] + 12) <= 1024u) {
            if (!mad2_sf.vp) mad2_sf.vp = guest_alloc(24);
            for (u32 i = 0; i < 6; i++) wr32(mad2_sf.vp + 4 * i, rd32(args[1] + 4 * i) * (i < 4 ? mad2_shadow_res() / 1024u : 1u));
            args[1] = mad2_sf.vp;
        }
    } else if (slot == mad2_sf.s_present || slot == mad2_sf.s_reset) {
        mad2_sf.in_pass = 0;                          /* never carry the pass across a frame / device reset */
    } else if (mad2_sf.remap_on) {
        if (slot == mad2_sf.s_ctex) mad2_shadow_size(&args[1], &args[2], args[5]);
        else if (slot == mad2_sf.s_crt || slot == mad2_sf.s_cds) mad2_shadow_size(&args[1], &args[2], args[3]);
        if (slot == mad2_sf.s_ctex) mad2_sf_remap(&args[5], "CreateTexture");
        else if (slot == mad2_sf.s_crt) mad2_sf_remap(&args[3], "CreateRenderTarget");
        else if (slot == mad2_sf.s_cds) mad2_sf_remap(&args[3], "CreateDepthStencilSurface");
        else if (slot == mad2_sf.s_cvol) mad2_sf_remap(&args[6], "CreateVolumeTexture");
        else if (slot == mad2_sf.s_ccube) mad2_sf_remap(&args[4], "CreateCubeTexture");
    }
}

/* State-set dedupe cache (defined at file scope so the Nuklear overlay can invalidate it after its own
 * direct D3D calls; see mad2_d3d_dedupe_reset below). */
static u64 mad2_dd_c57[256], mad2_dd_c67[16 * 64], mad2_dd_c69[16 * 16];
static int mad2_dd_recording, mad2_dd_off = -1;
static void mad2_d3d_dedupe_reset(void) {
    memset(mad2_dd_c57, 0, sizeof mad2_dd_c57);
    memset(mad2_dd_c67, 0, sizeof mad2_dd_c67);
    memset(mad2_dd_c69, 0, sizeof mad2_dd_c69);
    memset(mad2_dd_c65, 0, sizeof mad2_dd_c65);
}

#if __clang_major__ >= 15
#define MAD2_INLINE_CALL [[clang::always_inline]]
#else
#define MAD2_INLINE_CALL /* clang 14 (Ubuntu 22.04, Debian 12) does not know it: a little slower */
#endif
/* The device calls that make up nearly all of a frame (states, textures, constants, shaders, buffers, draws). A call site remembers the handler of its
 * method (xrc_dispatch_ic), so the call does not go through both dispatchers. The handler does what the fast lane of mad2_native_dispatch does, in the
 * same order: a state that is set already is answered at once (about half of them), then the hooks, then the real method. Everything out of the ordinary
 * (another object, diagnostics, alpha test, which the shadow fix changes) goes the long way. */
static void mad2_mirror_hook(XCtx *c, int kind, unsigned slot, u32 self, u32 *args);
static void mad2_mirror_new_vs(u32 vs, u32 fn);
static void mad2_cave_made(u32 rv);
static int mad2_gfx_hook(XCtx *c, int kind, unsigned slot, u32 self, u32 *args);
static void mad2_dq_watch(void);
int mad2_mo_sees(void);      /* native_motion.h */
#define MAD2_DQ_LIST(X) X(44,3) X(49,2) X(51,3) X(53,3) X(57,3) X(65,3) X(67,4) X(69,4) X(81,4) X(82,7) X(83,5) X(84,9) X(87,2) X(89,2) X(92,2) X(94,4) X(100,5) X(104,2) X(107,2) X(109,4)
static struct { u32 self, vt; int lane, plain, quiet, cave; u32 t[128]; } mad2_dq = { .cave = 2 };      /* lane: the fast lane is on (no diagnostics); plain: nothing is traced */
/* Does a hook want to see this call? quiet: nobody has to know what is being drawn (no Mirror Mode, no effects, no scene of the first game); cave: 2 = all
 * constants and textures (Water Caves in the Wii's colours), 1 = only the constant its changed shaders read, 0 = none. Set by mad2_dq_watch, once per picture. */
static inline __attribute__((always_inline)) int mad2_dq_seen(unsigned slot, const u32 *g) {
    if (!mad2_dq.plain) return 1;
    switch (slot) {
    case 44: return !mad2_dq.quiet && g[1] == 3;                             /* the projection */
    case 57: return !mad2_dq.quiet && (g[1] == 22 || g[1] == 15);            /* the side that is left out, alpha test */
    case 81: case 82: case 83: case 84: case 92: case 94: return !mad2_dq.quiet;
    case 87: case 100: case 104: return !mad2_dq.quiet && mad2_mo_sees();
    case 65: case 107: return mad2_dq.cave == 2;
    case 109: return mad2_dq.cave == 2 || (mad2_dq.cave && g[1] <= 103 && g[1] + g[3] > 103);
    default: return 0;
    }
}
static int mad2_native_dispatch(XCtx *c, u32 target);
static __attribute__((noinline)) void mad2_dq_slow(XCtx *c, u32 target) { if (!mad2_native_dispatch(c, target)) xrc_dispatch(c, target); }
void mad2_check_bind(void);
static __attribute__((noinline)) void mad2_dq_failed(unsigned slot, u32 rv) { fprintf(stderr, "mad2-native-d3d: %s::%s HRESULT=%08x\n", mad2_d3d_ifaces[1].name, mad2_d3d_ifaces[1].methods[slot].name, rv); }
static inline __attribute__((always_inline)) void mad2_dq_call(XCtx *c, unsigned slot, unsigned argc) {
    const u32 e = c->esp; const u32 *const g = (const u32 *)(xrc_mem + e + 4);
    if (g[0] != mad2_dq.self || !mad2_dq.lane || (slot == 57 && g[1] == 15 && mad2_sf.in_pass)) { mad2_dq_slow(c, mad2_dq.t[slot]); return; }
    mad2_native_slot_count[slot]++;
    if (!mad2_dd_recording) {
        u64 *cell = NULL; u32 val = 0;
        if (slot == 57) { if (g[1] < 256) { cell = &mad2_dd_c57[g[1]]; val = g[2]; } }
        else if (slot == 67) { if (g[1] < 16 && g[2] < 64) { cell = &mad2_dd_c67[g[1] * 64 + g[2]]; val = g[3]; } }
        else if (slot == 69) { if (g[1] < 16 && g[2] < 16) { cell = &mad2_dd_c69[g[1] * 16 + g[2]]; val = g[3]; } }
        else if (slot == 65) { if (g[1] < 16) { cell = &mad2_dd_c65[g[1]]; val = g[2]; } }
        if (cell) { const u64 nv = (1ull << 32) | val; if (*cell == nv) { c->eax = 0; c->eip = rd32(e); c->esp = e + 4 + 4 * argc; return; } *cell = nv; }
    }
    if (!mad2_dq_seen(slot, g)) {
        u32 ra = rd32(e), rv; if (__builtin_expect(mad2_where.on, 0)) rv = mad2_native_invoke_timed(mad2_dq.t[slot], g, argc); else MAD2_INLINE_CALL rv = mad2_native_invoke_plain(mad2_dq.t[slot], g, argc);
        if ((s32)rv < 0) mad2_dq_failed(slot, rv);
        c->eax = rv; c->eip = ra; c->esp = e + 4 + 4 * argc; return;
    }
    u32 args[16], ra = rd32(e); for (unsigned i = 0; i < argc; i++) args[i] = g[i];
    mad2_mirror_hook(c, 1, slot, args[0], args);
    u32 rv = mad2_gfx_hook(c, 1, slot, args[0], args) ? 0 : mad2_native_invoke(mad2_dq.t[slot], args, argc);
    if ((s32)rv < 0) mad2_dq_failed(slot, rv);
    c->eax = rv; c->eip = ra; c->esp = e + 4 + 4 * argc;
}
#define X(slot, n_) static void XRC_CC mad2_dq_##slot(XCtx *c) { mad2_dq_call(c, slot, n_); }
MAD2_DQ_LIST(X)
#undef X
static XFn mad2_dq_handler(u32 target) {
    if (!mad2_dq.lane) return (XFn)0;
#define X(slot, n_) if (mad2_dq.t[slot] == target && mad2_d3d_ifaces[1].methods[slot].argc == n_) return mad2_dq_##slot;
    MAD2_DQ_LIST(X)
#undef X
    return (XFn)0;
}
static void mad2_dq_device(u32 self, u32 vt, int lane) {
    if (mad2_dq.self == self && mad2_dq.vt == vt) return;
    for (unsigned i = 0; i < 128 && i < mad2_d3d_ifaces[1].n; i++) mad2_dq.t[i] = rd32(vt + 4 * i);
    mad2_dq.self = self; mad2_dq.vt = vt; mad2_dq.lane = lane && mad2_dd_off == 0;
}
static int mad2_native_dispatch(XCtx *c, u32 target) {
    if (!mad2_native_is_target(target)) return 0;   /* not an entry of any registered D3D vtable: no registry lookup */
    u32 self = stack_arg(c, 0);
    int kind = mad2_native_kind(self);
    if (kind < 0) return 0;
    const Mad2D3DInterface *iface = &mad2_d3d_ifaces[kind];
    u32 vt = rd32(self);
    unsigned slot;
    /* Direct-mapped (kind,target)->slot cache in front of the vtable scan; the cached slot is re-validated against
     * this object's vtable, and only the first match of the scan is ever stored, so results are unchanged. */
    static struct { u32 target; unsigned short slot; unsigned char kind; } sc[2048];
    unsigned sh = ((target >> 2) * 2654435761u >> 21) & 2047u;
    if (sc[sh].target == target && sc[sh].kind == (unsigned char)(kind + 1) && sc[sh].slot < iface->n &&
        rd32(vt + sc[sh].slot * 4) == target) {
        slot = sc[sh].slot;
    } else {
        for (slot = 0; slot < iface->n; ++slot)
            if (rd32(vt + slot * 4) == target) break;
        if (slot == iface->n) return 0;
        sc[sh].target = target; sc[sh].slot = (unsigned short)slot; sc[sh].kind = (unsigned char)(kind + 1);
    }
    const Mad2D3DMethod *m = &iface->methods[slot];
    if (kind == 1 && slot < 128) mad2_native_slot_count[slot]++;
    wh_name(target, iface->name, m->name);
    u32 args[16] = {0};
    for (unsigned i = 0; i < m->argc; ++i) args[i] = stack_arg(c, i);
    u32 ra = rd32(c->esp), esp = c->esp;
    mad2_ws_vptrace(kind, slot, args);
    mad2_shadowfix(c, kind, slot, args);   /* before the state-dedupe cache below, so the cache sees what DXVK sees */
    /* Redundant state-set elimination. The engine re-sets sampler/texture-stage/render state and texture bindings on every
     * draw (measured ~6600 device calls a frame, ~53% of them repeating the previous value). A Set* call that repeats the
     * last value for the same slot is a no-op in D3D9, so answer D3D_OK without crossing into DXVK. The cache is dropped
     * on anything that can change device state behind our back (Reset, state-block record/apply) and is bypassed while a
     * state block records. MAD2_NO_D3D_DEDUP=1 disables it. */
    if (kind == 1 || kind == 13) {
        u64 *const c65 = mad2_dd_c65;
        if (mad2_dd_off < 0) mad2_dd_off = getenv("MAD2_NO_D3D_DEDUP") != NULL;
        if (kind == 13 || slot == 16 || slot == 59 || slot == 61) {
            mad2_d3d_dedupe_reset();
            if (slot == 61) mad2_dd_recording = 0;
        } else if (slot == 60) { mad2_dd_recording = 1; }
        else if (!mad2_dd_off && !mad2_dd_recording) {
            u64 *cell = NULL; u32 val = 0;
            switch (slot) {
            case 57: if (args[1] < 256) { cell = &mad2_dd_c57[args[1]]; val = args[2]; } break;
            case 67: if (args[1] < 16 && args[2] < 64) { cell = &mad2_dd_c67[args[1] * 64 + args[2]]; val = args[3]; } break;
            case 69: if (args[1] < 16 && args[2] < 16) { cell = &mad2_dd_c69[args[1] * 16 + args[2]]; val = args[3]; } break;
            case 65: if (args[1] < 16) { cell = &c65[args[1]]; val = args[2]; } break;
            default: break;
            }
            if (cell && kind == 1) {
                u64 nv = (1ull << 32) | val;
                if (*cell == nv) { c->eax = 0; c->eip = rd32(c->esp); c->esp += 4u + 4u * m->argc; return 1; }
                *cell = nv;
            }
        }
    }
    /* DXVK Native SDL3 WSI uses SDL_Window* as its HWND. Keep rendering
     * windowed for Xvfb; do not replace the game's textures or draw data. */
    if (kind == 0 && slot == 16) {
        u32 pp = args[5];
        mad2_native_ensure_window();
        args[3] = mad2_native_hwnd;
        if (pp) {
            wr32(pp + 28, mad2_native_hwnd);
            wr32(pp + 32, 1);
            wr32(pp + 48, 0);
            wr32(pp + 52, mad2_present_interval());
            {   /* the game passes 0x0 (use the window): default to the configured window size, not a fixed 1024x768 */
                int dw, dh;
                mad2_native_window_size(&dw, &dh);
                /* The launcher's resolution (MAD2_WINDOW_SIZE) is the starting size; the game's own request (it falls back to
                 * 1024x768 / the first synthesised mode) only counts if no size was configured. */
                if (getenv("MAD2_WINDOW_SIZE") || !rd32(pp)) wr32(pp, (u32)dw);
                if (getenv("MAD2_WINDOW_SIZE") || !rd32(pp + 4)) wr32(pp + 4, (u32)dh);
            }
            if (!getenv("MAD2_NO_CLAMP_DISPLAY")) {
                int cw, ch;
                mad2_native_window_size(&cw, &ch);
                if (rd32(pp) > (u32)cw) wr32(pp, (u32)cw);
                if (rd32(pp + 4) > (u32)ch) wr32(pp + 4, (u32)ch);
            }
            fprintf(stderr, "mad2-native-d3d: CreateDevice %ux%u format=%u flags=%08x\n",
                    rd32(pp), rd32(pp + 4), rd32(pp + 8), args[4]);
            mad2_boot_stage("graphics device ready (%ux%u)", rd32(pp), rd32(pp + 4));
            {
                FILE *st = fopen("/proc/self/status", "r");
                char ln[256];
                while (st && fgets(ln, sizeof ln, st)) {
                    if (!strncmp(ln, "VmSize:", 7) || !strncmp(ln, "VmPeak:", 7) ||
                        !strncmp(ln, "VmRSS:", 6))
                        fprintf(stderr, "mad2-native-d3d: %s", ln);
                }
                if (st) fclose(st);
            }
        }
    }
    if (kind == 1 && slot == 77) { static u32 was; static int n; if (args[1] != was && n++ < 6) fprintf(stderr, "mad2-native-d3d: vertex work by the %s\n", args[1] ? "PROCESSOR (slow)" : "graphics card"); was = args[1]; }       /* SetSoftwareVertexProcessing */
    if (kind == 1 && slot == 17) { if (mad2_native_presents == 1500) mad2_check_bind(); mad2_framelog(0); mad2_postrace(); mad2_cm_frame(); mad2_mad1_moves(); mad2_mad1_golf(); mad2_mad1_level(); mad2_winprof_present(); mad2_cost_step(0, self); mad2_fps_limit(); mad2_cost_step(1, self); }      /* the wait counts as "present" in the log */
    if (kind == 1 && slot == 17) {
        mad2_view_poll();
        if (args[3]) args[3] = mad2_native_hwnd;
        if (mad2_sdl_pump) { mad2_sdl_lock(); double wh = wh_in(); mad2_sdl_pump(); wh_out(WH_EVENTS, wh); mad2_sdl_unlock(); }   /* once per Present: always pump */
    }
    if (kind == 1 && slot == 16 && args[1]) { /* Reset */
        { int w, h; mad2_native_window_size(&w, &h); wr32(args[1], (u32)w); wr32(args[1] + 4, (u32)h); }      /* 0x0 = like the window, but in the fullscreen modes that is bigger than the picture */
        wr32(args[1] + 28, mad2_native_hwnd);
        wr32(args[1] + 32, 1);
        wr32(args[1] + 48, 0);
        wr32(args[1] + 52, mad2_present_interval());
    }
    u32 rv = 0;
    if (getenv("MAD2_D3D_TRACE")) {
        static unsigned traced;
        unsigned limit = (unsigned)atoi(getenv("MAD2_D3D_TRACE"));
        if (!limit) limit = 60;
        if (traced < limit) {
            traced++;
            fprintf(stderr, "mad2-native-d3d: call %s argc=%u a1=%08x a2=%08x a3=%08x a4=%08x\n",
                    m->name, m->argc, args[1], args[2], args[3], args[4]);
        }
    }
    if (getenv("MAD2_D3D_DRAWS")) {
        static unsigned logged;
        unsigned lim = 4000;
        const char *lv = getenv("MAD2_D3D_DRAWS");
        if (lv && *lv) { unsigned v = (unsigned)atoi(lv); if (v > 16) lim = v; }
        if (slot == 43 && logged < lim) {     /* Clear: Count, pRects, Flags, Color */
            logged++;
            fprintf(stderr, "mad2-native-d3d: clear count=%u flags=%x color=%08x ra=%08x\n",
                    args[1], args[3], args[4], c->eip);
        } else if ((slot == 81 || slot == 82) && logged < lim) {
            logged++;
            fprintf(stderr, "mad2-native-d3d: draw slot=%u type=%u base=%u count=%u numv=%u start=%u prims=%u ra=%08x\n",
                    slot, args[1], args[2], args[3], slot == 82 ? args[4] : 0, slot == 82 ? args[5] : 0, slot == 82 ? args[6] : 0, c->eip);
        }
    }
    static u32 mad2_tex0;
    /* Fast lane: device state-setting calls (render/sampler/texture-stage state, textures, streams, shaders, constants)
     * only feed diagnostics in the full path below, so with no MAD2_D3D_ or MAD2_DBG diagnostic variable set they go straight
     * to DXVK. MAD2_NO_D3D_FASTLANE=1 disables it. */
    if (kind == 1) {
        static int fast_ok = -1;
        if (fast_ok < 0) {
#ifdef MAD2_UWP
            extern int mad2_uwp_diag_env(void);
            fast_ok = !getenv("MAD2_NO_D3D_FASTLANE") && !mad2_uwp_diag_env();
#else
            extern char **environ;
            fast_ok = !getenv("MAD2_NO_D3D_FASTLANE");
            for (char **e = environ; fast_ok && *e; ++e)
                if ((!strncmp(*e, "MAD2_D3D_", 9) && strncmp(*e, "MAD2_D3D_DUMP_BB", 16)) /* pictures of finished frames: the tests must see what the player sees */ || !strncmp(*e, "MAD2_DBG", 8)) fast_ok = 0;
#endif
        }
        mad2_dq_device(self, vt, fast_ok);
        if (fast_ok) switch (slot) {
        case 44: case 49: case 51: case 53: case 57: case 65: case 67: case 69: case 81: case 82: case 83: case 84: case 87: case 89: case 92: case 94: case 100: case 104: case 107: case 109: {
            mad2_mirror_hook(c, kind, slot, self, args);
            u32 rv = mad2_gfx_hook(c, kind, slot, self, args) ? 0 : mad2_native_invoke(target, args, m->argc);
            if ((s32)rv < 0) fprintf(stderr, "mad2-native-d3d: %s::%s HRESULT=%08x\n", iface->name, m->name, rv);
            if (!m->ret_void) c->eax = rv;
            c->eip = ra;
            c->esp = esp + 4u + 4u * m->argc;
            return 1;
        }
        default: break;
        }
    }
    if (slot == 65 && args[1] == 0) mad2_tex0 = args[2];   /* SetTexture(0, tex) */
    /* Per-draw state at the composite quad: FVF/VS/texture identify whether the
     * gray fullscreen rectangle is a blit of an empty RT or a stray overlay. */
    static u32 mad2_fvf, mad2_vs, mad2_ps, mad2_str0_vb, mad2_str0_off, mad2_str0_stride;
    static u32 mad2_vdecl;
    if (slot == 87) mad2_vdecl = args[1];   /* SetVertexDeclaration(pDecl) */
    static float mad2_vsc[8][4];
    if (slot == 94 && args[1] < 8 && args[2] > 0x10000) {   /* SetVertexShaderConstantF: reg, data, count */
        unsigned reg = args[1], cnt = args[3];
        for (unsigned k = 0; k < cnt && reg + k < 8; k++)
            for (int e = 0; e < 4; e++) {
                union { u32 u; float f; } cv; cv.u = rd32(args[2] + 4u * (4u * k + (u32)e));
                mad2_vsc[reg + k][e] = cv.f;
            }
    }
    if (slot == 89) mad2_fvf = args[1];
    if (slot == 92) mad2_vs = args[1];
    if (slot == 107) mad2_ps = args[1];
    if (slot == 100 && args[1] == 0) { mad2_str0_vb = args[2]; mad2_str0_off = args[3]; mad2_str0_stride = args[4]; }
    if (getenv("MAD2_D3D_DRAWSTATE") && (slot == 81 || slot == 82 || slot == 83 || slot == 84)) {
        static unsigned ds;
        if (ds++ < 80) {
            fprintf(stderr, "mad2-draw: %s type=%u count=%u fvf=%08x vs=%08x ps=%08x tex0=%08x vb=%08x off=%u stride=%u decl=%08x\n",
                    m->name, args[1], args[slot == 83 || slot == 84 ? 2 : 3], mad2_fvf, mad2_vs, mad2_ps,
                    mad2_tex0, mad2_str0_vb, mad2_str0_off, mad2_str0_stride, mad2_vdecl);
            fprintf(stderr, "mad2-draw: vsc0=%g,%g,%g,%g vsc1=%g,%g,%g,%g\n",
                    mad2_vsc[0][0], mad2_vsc[0][1], mad2_vsc[0][2], mad2_vsc[0][3],
                    mad2_vsc[1][0], mad2_vsc[1][1], mad2_vsc[1][2], mad2_vsc[1][3]);
            fprintf(stderr, "mad2-draw: vsc2=%g,%g,%g,%g vsc3=%g,%g,%g,%g\n",
                    mad2_vsc[2][0], mad2_vsc[2][1], mad2_vsc[2][2], mad2_vsc[2][3],
                    mad2_vsc[3][0], mad2_vsc[3][1], mad2_vsc[3][2], mad2_vsc[3][3]);
            fprintf(stderr, "mad2-draw: vsc4=%g,%g,%g,%g vsc5=%g,%g,%g,%g\n",
                    mad2_vsc[4][0], mad2_vsc[4][1], mad2_vsc[4][2], mad2_vsc[4][3],
                    mad2_vsc[5][0], mad2_vsc[5][1], mad2_vsc[5][2], mad2_vsc[5][3]);
            if (mad2_str0_vb) {
                /* 2-vertex fullscreen quad: position + diffuse colour. */
                for (int v = 0; v < 2; v++) {
                    u32 base = mad2_str0_vb + mad2_str0_off + (u32)v * mad2_str0_stride;
                    fprintf(stderr, "mad2-draw: v%d raw=%08x %08x %08x %08x %08x\n", v,
                            rd32(base), rd32(base + 4), rd32(base + 8), rd32(base + 12), rd32(base + 16));
                }
            }
        }
    }
    if (getenv("MAD2_D3D_FRAME") && (slot == 81 || slot == 82 || slot == 83 || slot == 84 || slot == 43 || slot == 41 || slot == 42) && kind == 1) {
        static unsigned fcount;
        unsigned want = (unsigned)atoi(getenv("MAD2_D3D_FRAME"));
        /* Count PRESENTs implicitly: dump everything in a window around the
         * requested frame by tracking BeginScene count. */
        if (slot == 41) { if (++fcount >= want && fcount <= want + 1) fprintf(stderr, "mad2-frame: == frame %u begin ==\n", fcount); }
        if (fcount >= want && fcount <= want + 1) {
            if (slot == 43) fprintf(stderr, "mad2-frame: Clear cnt=%u flags=%x color=%08x\n", args[1], args[3], args[4]);
            else if (slot == 42) fprintf(stderr, "mad2-frame: EndScene\n");
            else fprintf(stderr, "mad2-frame: %s prim=%u base=%u count=%u tex0=%08x ps=%08x vs=%08x\n",
                         m->name, args[1], args[2], args[slot == 83 || slot == 84 ? 2 : 3], mad2_tex0, mad2_ps, mad2_vs);
        }
    }
    /* Render-target flow: which surface is current at each draw/clear and which
     * surface gets drawn later. An empty/never-rendered RT here explains gray. */
    static u32 mad2_rt;
    static unsigned rt_seen[8]; static unsigned rt_count;
    if (kind == 1 && slot == 37 && args[1] == 0) mad2_rt = args[2];   /* SetRenderTarget(0, surf) */
    /* Vertex/index buffer traffic around the composite quad: the quad's
     * vertices must come from a successful Lock/write, not readback garbage. */
    if (getenv("MAD2_D3D_VB") && kind == 4) {
        u32 obj = self;
        if (slot == 11) fprintf(stderr, "mad2-vb: Lock vb=%08x off=%u size=%u flags=%x ra=%08x\n", obj, args[1], args[2], args[3], c->eip);
        else if (slot == 12) fprintf(stderr, "mad2-vb: Unlock vb=%08x ra=%08x\n", obj, c->eip);
        else if (slot == 13) fprintf(stderr, "mad2-vb: GetDesc vb=%08x ra=%08x\n", obj, c->eip);
    }
    if (getenv("MAD2_D3D_RT") && kind == 1) {
        if (slot == 37 && args[1] == 0) {
            int known = 0;
            for (unsigned i = 0; i < rt_count; i++) if (rt_seen[i] == args[2]) known = 1;
            if (!known && rt_count < 8) rt_seen[rt_count++] = args[2];
            fprintf(stderr, "mad2-rt: SetRenderTarget(0,%08x) ra=%08x\n", args[2], c->eip);
        } else if (slot == 43) {
            fprintf(stderr, "mad2-rt: Clear on %08x flags=%x color=%08x\n", mad2_rt, args[3], args[4]);
        } else if (slot == 81 || slot == 82 || slot == 83 || slot == 84) {
            fprintf(stderr, "mad2-rt: %s on %08x count=%u\n", m->name, mad2_rt, args[slot == 83 || slot == 84 ? 2 : 3]);
        } else if (slot == 34 || slot == 30 || slot == 31 || slot == 32 || slot == 35) {
            fprintf(stderr, "mad2-rt: %s a1=%08x a2=%08x a3=%08x\n", m->name, args[1], args[2], args[3]);
        }
    }
    if (getenv("MAD2_D3D_DUMP_TEX") && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2 && mad2_tex0) {
        /* Dump the texture bound to s0 at the composite draw: if it does not
         * contain the scene, the screen texture is not what is being sampled. */
        static unsigned tdumps;
        if (tdumps < 2) {
            u32 level = 0;
            u32 ga[2] = { 0, H2G(&level) };
            if (mad2_native_method32(c, mad2_tex0, 18, ga, 2) == 0 && level) {
                u32 desc = guest_alloc(32);
                u32 da[1] = { desc };
                if (mad2_native_method32(c, level, 12, da, 1) == 0) {
                    u32 w = rd32(desc + 24), h = rd32(desc + 28);
                    u32 lr = guest_alloc(8);
                    u32 la[3] = { lr, 0, 0 };
                    if (mad2_native_method32(c, level, 13, la, 3) == 0) {
                        s32 pitch = (s32)rd32(lr);
                        u32 bits = rd32(lr + 4);
                        if (bits && pitch && w && h && w < 4096 && h < 4096) {
                            char path[96];
                            snprintf(path, sizeof path, "reports/tex-dump-%u.ppm", tdumps);
                            FILE *f = fopen(path, "wb");
                            if (f) {
                                u32 stride = (u32)(pitch < 0 ? -pitch : pitch);
                                fprintf(f, "P6\n%u %u\n255\n", w, h);
                                const unsigned char *row = (const unsigned char *)G2H(bits);
                                for (u32 y = 0; y < h; y++, row += stride)
                                    for (u32 x = 0; x < w; x++) {
                                        const unsigned char *pp = row + 4 * x;
                                        unsigned char rgb[3] = { pp[2], pp[1], pp[0] };
                                        fwrite(rgb, 1, 3, f);
                                    }
                                fclose(f);
                                fprintf(stderr, "mad2-tex: dumped bound s0 %s %ux%u\n", path, w, h);
                            }
                        }
                        mad2_native_method32(c, level, 14, NULL, 0);
                    }
                }
            }
            tdumps++;
        }
    }
    if (getenv("MAD2_D3D_TEXTURES") && kind == 1 && slot == 65)
        fprintf(stderr, "mad2-tex: SetTexture stage=%u tex=%08x ra=%08x\n", args[1], args[2], c->eip);
    if (getenv("MAD2_D3D_COMPOSITE_TEX") && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2) {
        static unsigned ct;
        if (ct++ < 6) {
            u32 level = 0;
            u32 ga[2] = { 0, H2G(&level) };
            u32 s = mad2_native_method32(c, mad2_tex0, 18, ga, 2);
            u32 w = 0, h = 0;
            if (s == 0 && level) {
                u32 desc = guest_alloc(32);
                u32 da[1] = { desc };
                if (mad2_native_method32(c, level, 12, da, 1) == 0) { w = rd32(desc + 24); h = rd32(desc + 28); }
            }
            fprintf(stderr, "mad2-composite: tex0=%08x surf_hr=%08x level=%08x dims=%ux%u\n", mad2_tex0, s, level, w, h);
        }
    }
    if (getenv("MAD2_D3D_SHADEROBJ") && kind == 1 && (slot == 91 || slot == 106)) {
        /* Log created shader objects with their first bytecode words so the
         * pixel shader bound at the final composite draw can be identified. */
        u32 src = args[1];
        if ((s32)rv >= 0 && args[2] > 0x10000) {
            u32 tok = src > 0x10000 ? rd32(src) : 0;
            fprintf(stderr, "mad2-shobj: %s obj=%08x src=%08x tok0=%08x tok1=%08x tok2=%08x\n",
                    m->name, rd32(args[2]), src, tok,
                    src > 0x10000 ? rd32(src + 4) : 0, src > 0x10000 ? rd32(src + 8) : 0);
        }
    }
    if (kind == 1 && slot == 65) {
        mad2_tex_ring[mad2_tex_ring_pos % 32] = (Mad2TexBind){ args[1], args[2], c->eip };
        mad2_tex_ring_pos++;
    }
    if (getenv("MAD2_D3D_TEXRING") && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2) {
        static unsigned shown;
        if (shown++ < 2) {
            fprintf(stderr, "mad2-texring: last %u texture binds before composite:\n", 16u);
            for (unsigned k = 0; k < 16; k++) {
                unsigned idx = (mad2_tex_ring_pos + 32 - 16 + k) % 32;
                fprintf(stderr, "mad2-texring:   stage=%u tex=%08x ra=%08x\n",
                        mad2_tex_ring[idx].stage, mad2_tex_ring[idx].tex, mad2_tex_ring[idx].ra);
            }
        }
    }
    if (getenv("MAD2_D3D_DUMP_BB") && kind == 1 && slot == 17 && rv == 0) {
        /* Dump the back buffer itself, right before Present. If it already
         * holds the grey overlay, the overlay is drawn by the engine into the
         * back buffer; if it holds the scene, the loss happens at present. */
        static unsigned bb;
        const char *bat = getenv("MAD2_D3D_DUMP_BB_AT");   /* dump only the frame with this Present number */
        int hit = !bat && bb < 2;
        if (mad2_bb_now) { mad2_bb_now = 0; hit = 1; }      /* native_bench.h */
        for (const char *q = bat; q && *q && !hit;) { char *e; if (strtoul(q, &e, 10) == mad2_native_presents) hit = 1; if (e == q) break; q = *e == ',' ? e + 1 : e; }   /* a comma list */
        if (hit) {
            u32 srf = 0;
            u32 ba[4] = { 0, 0, 0, H2G(&srf) };
            if (mad2_native_method32(c, self, 18, ba, 4) == 0 && srf) {
                u32 desc = guest_alloc(32);
                u32 da[1] = { desc };
                if (mad2_native_method32(c, srf, 12, da, 1) == 0) {
                    u32 w = rd32(desc + 24), h = rd32(desc + 28);
                    u32 lr = guest_alloc(8);
                    u32 la[3] = { lr, 0, 1 };
                    if (mad2_native_method32(c, srf, 13, la, 3) == 0) {
                        s32 pitch = (s32)rd32(lr);
                        u32 bits = rd32(lr + 4);
                        if (bits && pitch && w && h && w < 4096 && h < 4096) {
                            char path[512];
                            snprintf(path, sizeof path, "%s/bb-dump-%u.ppm", getenv("MAD2_D3D_DUMP_BB_DIR") ? getenv("MAD2_D3D_DUMP_BB_DIR") : "reports", mad2_native_presents);
                            FILE *f = fopen(path, "wb");
                            if (f) {
                                u32 stride = (u32)(pitch < 0 ? -pitch : pitch);
                                fprintf(f, "P6\n%u %u\n255\n", w, h);
                                const unsigned char *row = (const unsigned char *)G2H(bits);
                                for (u32 y = 0; y < h; y++, row += stride)
                                    for (u32 x = 0; x < w; x++) {
                                        const unsigned char *pp = row + 4 * x;
                                        unsigned char rgb[3] = { pp[2], pp[1], pp[0] };
                                        fwrite(rgb, 1, 3, f);
                                    }
                                fclose(f);
                                fprintf(stderr, "mad2-bb: dumped %s %ux%u\n", path, w, h);
                            }
                        }
                        mad2_native_method32(c, srf, 14, NULL, 0);
                        bb++;
                    }
                }
                mad2_native_method32(c, srf, 2, NULL, 0);      /* a reference that is kept makes every later Reset fail */
            }
        }
    }
    if (getenv("MAD2_D3D_VBLOCK") && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2 && mad2_str0_vb) {
        /* Read the quad's vertices through the API (not raw memory): a projection
         * scale applied to pixel-sized coordinates squeezes the scene into an
         * edge stripe. */
        static unsigned vl;
        if (vl++ < 3) {
            u32 lk = guest_alloc(8);
            u32 la[4] = { mad2_str0_off, 2u * mad2_str0_stride, lk, 0x10u };
            u32 hr = mad2_native_method32(c, mad2_str0_vb, 11, la, 4);
            fprintf(stderr, "mad2-vblock: vb=%08x stride=%u lock_hr=%08x\n", mad2_str0_vb, mad2_str0_stride, hr);
            if (hr == 0) {
                u32 bits = rd32(lk);
                for (int v = 0; v < 2 && bits; v++) {
                    u32 base = bits + (u32)v * mad2_str0_stride;
                    fprintf(stderr, "mad2-vblock: v%d pos=%g,%g,%g,%g uv=%g,%g diffuse=%08x\n", v,
                            *(float *)&(union { u32 u; float f; }){rd32(base)}.f,
                            *(float *)&(union { u32 u; float f; }){rd32(base + 4)}.f,
                            *(float *)&(union { u32 u; float f; }){rd32(base + 8)}.f,
                            *(float *)&(union { u32 u; float f; }){rd32(base + 12)}.f,
                            *(float *)&(union { u32 u; float f; }){rd32(base + 16)}.f,
                            *(float *)&(union { u32 u; float f; }){rd32(base + 20)}.f,
                            rd32(base + 24));
                }
                mad2_native_method32(c, mad2_str0_vb, 12, NULL, 0);
            }
        }
    }
    if (getenv("MAD2_D3D_CONTAINER") && kind == 2) {
        /* IDirect3DSurface9::GetContainer (slot 11). A render target is sampled
         * by binding the texture that owns it; if this fails, the engine can
         * fall back to a placeholder texture and the composite shows that. */
        if (slot == 11) {
            static unsigned gc;
            if (gc++ < 24)
                fprintf(stderr, "mad2-container: GetContainer surf=%08x riid=%08x rv=%08x out=%08x ra=%08x\n",
                        self, args[1], rv, args[2] ? rd32(args[2]) : 0, c->eip);
        }
    }
    /* Remember the render target the engine itself copies out with
     * GetRenderTargetData: that surface is the one holding the rendered scene. */
    static u32 mad2_scene_rt;
    if (kind == 1 && slot == 32 && (s32)rv >= 0) mad2_scene_rt = args[1];
    /* Textures created with D3DUSAGE_RENDERTARGET: the engine renders the world
     * into one of these and then samples it. Track the largest so the composite
     * can be pointed at the real scene instead of a 4x4 placeholder. */
    static u32 mad2_rt_texture, mad2_rt_tex_w, mad2_rt_tex_h;
    if (kind == 1 && slot == 23 && (s32)rv >= 0 && (args[4] & 1u) && args[7]) {
        /* CreateTexture(self, W, H, Levels, Usage, Format, Pool, **ppTex, pShared)
         * -> Usage is args[4], ppTexture is args[7]. */
        u32 tex = *(u32 *)G2H(args[7]);
        u32 w = args[1], h = args[2];
        if (tex && w >= 320 && w <= 4096 && h >= 240 && h <= 4096) {
            mad2_rt_texture = tex; mad2_rt_tex_w = w; mad2_rt_tex_h = h;
            if (getenv("MAD2_D3D_RTTEX"))
                fprintf(stderr, "mad2-rtex: RT texture %08x %ux%u usage=%08x ra=%08x\n",
                        tex, w, h, args[3], c->eip);
        }
    }
    if (getenv("MAD2_D3D_PRESENT_RT") && kind == 1 && slot == 17 && rv == 0) {
        /* Diagnostic: blit the scene render target onto the back buffer right
         * before Present, bypassing whatever overlays the frame. */
        static unsigned blits;
        if (mad2_scene_rt && blits < 2000) {
            u32 bbuf = 0;
            u32 ba[4] = { 0, 0, 0, H2G(&bbuf) };
            if (mad2_native_method32(c, self, 18, ba, 4) == 0 && bbuf) {
                u32 sr[2] = { mad2_scene_rt, bbuf };
                u32 h2 = mad2_native_method32(c, self, 34, sr, 2);
                if (blits < 3)
                    fprintf(stderr, "mad2-present: StretchRect rt=%08x -> bb=%08x hr=%08x\n",
                            mad2_scene_rt, bbuf, h2);
                blits++;
            }
        }
    }
    /* Log every device call in the EndScene..Present window: the scene is
     * already correct in the render target, so whatever runs here replaces it. */
    if (getenv("MAD2_D3D_PRESENTWINDOW") && kind == 1) {
        static int armed; static unsigned frames;
        if (slot == 42) armed = 1;                       /* EndScene */
        else if (slot == 17) { if (armed && frames++ < 3) fprintf(stderr, "mad2-pw: --- Present ---\n"); armed = 0; }
        else if (armed)
            fprintf(stderr, "mad2-pw: %s a1=%08x a2=%08x a3=%08x a4=%08x\n",
                    m->name, args[1], args[2], args[3], args[4]);
    }
    if (getenv("MAD2_D3D_RT_AT_PRESENT") && kind == 1 && slot == 17 && rv == 0) {
        /* At present time: which surface is the current render target, and does
         * it still hold the scene? Then compare the back buffer we actually show. */
        static unsigned n;
        if (n < 3) {
            u32 rt = 0, sys = 0;
            u32 ga[2] = { 0, H2G(&rt) };
            if (mad2_native_method32(c, self, 38, ga, 2) == 0 && rt) {
                u32 sc[6] = { 1024, 768, 21, 2, H2G(&sys), 0 };
                if (mad2_native_method32(c, self, 36, sc, 6) == 0 && sys &&
                    mad2_native_method32(c, self, 32, (u32[]){ rt, sys }, 2) == 0) {
                    u32 lr = guest_alloc(8);
                    u32 la[3] = { lr, 0, 1 };
                    if (mad2_native_method32(c, sys, 13, la, 3) == 0) {
                        s32 pitch = (s32)rd32(lr);
                        u32 bits = rd32(lr + 4);
                        if (pitch && bits && pitch >= 4096) {
                            char path[512];
                            snprintf(path, sizeof path, "reports/rtp-dump-%u.ppm", n);
                            FILE *f = fopen(path, "wb");
                            if (f) {
                                fprintf(f, "P6\n1024 768\n255\n");
                                const unsigned char *row = (const unsigned char *)G2H(bits);
                                for (u32 y = 0; y < 768; y++, row += (u32)pitch)
                                    for (u32 x = 0; x < 1024; x++) {
                                        const unsigned char *pp = row + 4 * x;
                                        unsigned char rgb[3] = { pp[2], pp[1], pp[0] };
                                        fwrite(rgb, 1, 3, f);
                                    }
                                fclose(f);
                                fprintf(stderr, "mad2-rtp: dump %s rt=%08x pitch=%d\n", path, rt, pitch);
                            }
                        }
                        mad2_native_method32(c, sys, 14, NULL, 0);
                    }
                }
            }
            n++;
        }
    }
    if (getenv("MAD2_D3D_VBHEX") && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2 && mad2_str0_vb) {
        /* Raw hexdump of the composite quad's vertex data plus the bound
         * declaration, instead of guessing a layout. */
        static unsigned vh;
        if (vh++ < 2) {
            u32 lk = guest_alloc(8);
            u32 la[4] = { mad2_str0_off, 160u, lk, 0x10u };
            u32 hr = mad2_native_method32(c, mad2_str0_vb, 11, la, 4);
            u32 decl = 0;
            u32 ga[2] = { 0, H2G(&decl) };
            mad2_native_method32(c, self, 88, ga, 2);   /* GetVertexDeclaration */
            fprintf(stderr, "mad2-vbhex: stride=%u off=%u lock_hr=%08x decl=%08x\n",
                    mad2_str0_stride, mad2_str0_off, hr, decl);
            if (hr == 0) {
                u32 bits = rd32(lk);
                if (bits) {
                    for (unsigned r = 0; r < 8; r++) {
                        fprintf(stderr, "mad2-vbhex: %03u:", r * 16u);
                        for (unsigned k = 0; k < 16; k++)
                            fprintf(stderr, " %02x", rd8(bits + r * 16u + k));
                        fprintf(stderr, "\n");
                    }
                }
                mad2_native_method32(c, mad2_str0_vb, 12, NULL, 0);
            }
        }
    }
    if (getenv("MAD2_D3D_BB2") && kind == 1 && slot == 17 && rv == 0 &&
        mad2_native_presents >= (unsigned)atoi(getenv("MAD2_D3D_BB2"))) {
        /* Dump the swapchain back buffer itself (not RT0) just before Present,
         * via GetBackBuffer + GetRenderTargetData. This is what the user sees. */
        static unsigned n;
        if (n < 3) {
            u32 srf = 0, sys = 0;
            u32 ba[4] = { 0, 0, 0, H2G(&srf) };
            u32 sc[6] = { 1024, 768, 21, 2, H2G(&sys), 0 };
            u32 ok = (mad2_native_method32(c, self, 18, ba, 4) == 0 && srf) &&
                     (mad2_native_method32(c, self, 36, sc, 6) == 0 && sys) &&
                     (mad2_native_method32(c, self, 32, (u32[]){ srf, sys }, 2) == 0);
            fprintf(stderr, "mad2-bb2: bb=%08x sys=%08x ok=%u\n", srf, sys, ok);
            if (ok) {
                u32 lr = guest_alloc(8);
                u32 la[3] = { lr, 0, 1 };
                if (mad2_native_method32(c, sys, 13, la, 3) == 0) {
                    s32 pitch = (s32)rd32(lr);
                    u32 bits = rd32(lr + 4);
                    fprintf(stderr, "mad2-bb2: pitch=%d bits=%08x\n", pitch, bits);
                    if (pitch && bits && pitch >= 4096) {
                        char path[96];
                        snprintf(path, sizeof path, "reports/bb2-%u.ppm", n);
                        FILE *f = fopen(path, "wb");
                        if (f) {
                            fprintf(f, "P6\n1024 768\n255\n");
                            const unsigned char *row = (const unsigned char *)G2H(bits);
                            for (u32 y = 0; y < 768; y++, row += (u32)pitch)
                                for (u32 x = 0; x < 1024; x++) {
                                    const unsigned char *pp = row + 4 * x;
                                    unsigned char rgb[3] = { pp[2], pp[1], pp[0] };
                                    fwrite(rgb, 1, 3, f);
                                }
                            fclose(f);
                            fprintf(stderr, "mad2-bb2: wrote %s\n", path);
                        }
                    }
                    mad2_native_method32(c, sys, 14, NULL, 0);
                }
            }
            n++;
        }
    }
    if (getenv("MAD2_D3D_TEXOWNER") && kind == 1 && slot == 65 && args[1] == 0 && args[2]) {
        /* For each distinct stage-0 texture, ask which surface its level 0 is.
         * The composite needs the texture that owns the scene render target; if
         * the engine binds a texture that owns nothing (or a 4x4), that is the
         * overwrite. */
        static u32 seen[24]; static u32 seen_lvl[24]; static unsigned nseen;
        unsigned i;
        for (i = 0; i < nseen; i++) if (seen[i] == args[2]) break;
        if (i == nseen && nseen < 24) {
            u32 level = 0;
            u32 ga[2] = { 0, H2G(&level) };
            u32 hr = mad2_native_method32(c, args[2], 18, ga, 2);
            u32 w = 0, h = 0;
            if (hr == 0 && level) {
                u32 desc = guest_alloc(32);
                u32 da[1] = { desc };
                if (mad2_native_method32(c, level, 12, da, 1) == 0) { w = rd32(desc + 24); h = rd32(desc + 28); }
            }
            seen[nseen] = args[2]; seen_lvl[nseen] = level; nseen++;
            fprintf(stderr, "mad2-texowner: tex=%08x level0=%08x hr=%08x dims=%ux%u ra=%08x\n",
                    args[2], level, hr, w, h, c->eip);
        }
    }
    if (getenv("MAD2_D3D_RT_AT") && kind == 1 && slot == 17 && rv == 0 &&
        mad2_native_presents >= (unsigned)atoi(getenv("MAD2_D3D_RT_AT"))) {
        static unsigned done;
        if (!done) {
            u32 rt = 0, sys = 0;
            u32 ga[2] = { 0, H2G(&rt) };
            if (mad2_native_method32(c, self, 38, ga, 2) == 0 && rt) {
                u32 sc[6] = { 1024, 768, 21, 2, H2G(&sys), 0 };
                if (mad2_native_method32(c, self, 36, sc, 6) == 0 && sys &&
                    mad2_native_method32(c, self, 32, (u32[]){ rt, sys }, 2) == 0) {
                    u32 lr = guest_alloc(8);
                    u32 la[3] = { lr, 0, 1 };
                    if (mad2_native_method32(c, sys, 13, la, 3) == 0) {
                        s32 pitch = (s32)rd32(lr);
                        u32 bits = rd32(lr + 4);
                        if (pitch >= 3000 && bits) {
                            FILE *f = fopen("reports/rt-at.ppm", "wb");
                            if (f) {
                                fprintf(f, "P6\n1024 768\n255\n");
                                const unsigned char *row = (const unsigned char *)G2H(bits);
                                for (u32 y = 0; y < 768; y++, row += (u32)pitch)
                                    for (u32 x = 0; x < 1024; x++) {
                                        const unsigned char *q = row + 4 * x;
                                        unsigned char rgb[3] = { q[2], q[1], q[0] };
                                        fwrite(rgb, 1, 3, f);
                                    }
                                fclose(f);
                                fprintf(stderr, "mad2-rtat: wrote rt-at.ppm at present=%u\n", mad2_native_presents);
                            }
                        }
                        mad2_native_method32(c, sys, 14, NULL, 0);
                    }
                }
            }
            done = 1;
        }
    }
    if (getenv("MAD2_D3D_RT_SAMPLES") && kind == 1 && slot == 17 && rv == 0) {
        /* Sample the current render target every N presents and save a small
         * thumbnail, to tell "scene rendered then lost" from "world never drawn
         * again after loading". */
        static unsigned n;
        unsigned every = 60;
        if (n < 12 && mad2_native_presents % every == 0) {
            u32 rt = 0, sys = 0;
            u32 ga[2] = { 0, H2G(&rt) };
            if (mad2_native_method32(c, self, 38, ga, 2) == 0 && rt) {
                u32 sc[6] = { 1024, 768, 21, 2, H2G(&sys), 0 };
                if (mad2_native_method32(c, self, 36, sc, 6) == 0 && sys &&
                    mad2_native_method32(c, self, 32, (u32[]){ rt, sys }, 2) == 0) {
                    u32 lr = guest_alloc(8);
                    u32 la[3] = { lr, 0, 1 };
                    if (mad2_native_method32(c, sys, 13, la, 3) == 0) {
                        s32 pitch = (s32)rd32(lr);
                        u32 bits = rd32(lr + 4);
                        if (pitch >= 3000 && bits) {
                            const unsigned char *px = (const unsigned char *)G2H(bits);
                            unsigned distinct = 0;
                            u32 first = 0; unsigned seen_same = 1;
                            for (u32 y = 40; y < 728; y += 32)
                                for (u32 x = 40; x < 984; x += 32) {
                                    const unsigned char *q = px + (y * (u32)pitch) + 4 * x;
                                    u32 c0 = (u32)q[0] | (u32)q[1] << 8 | (u32)q[2] << 16;
                                    if (!first) first = c0;
                                    else if (c0 != first && seen_same) seen_same = 0;
                                    distinct += 1;
                                }
                            fprintf(stderr, "mad2-rts: present=%u rt=%08x first=%06x uniform=%u\n",
                                    mad2_native_presents, rt, first, seen_same);
                        }
                        mad2_native_method32(c, sys, 14, NULL, 0);
                    }
                }
            }
            n++;
        }
    }
    if (getenv("MAD2_D3D_DRAWCOUNT") && kind == 1) {
        /* Per-frame 3D draw count, printed every 30 frames: shows whether the
         * world stops being drawn (loading/menu state) or is drawn and lost. */
        static unsigned frame_draws, frames;
        if (slot == 81 || slot == 82 || slot == 83 || slot == 84) frame_draws++;
        else if (slot == 17) {
            if (frames % 30 == 0)
                fprintf(stderr, "mad2-dc: present=%u draws_this_frame=%u\n", frames, frame_draws);
            frames++; frame_draws = 0;
        }
    }
    if (getenv("MAD2_D3D_SEQUENCE")) {
        /* Frame-level ordering: what runs between one Present and the next. */
        static unsigned frames, draws, clears;
        if (kind == 1) {
            if (slot == 41 || slot == 42) fprintf(stderr, "mad2-seq: %s\n", m->name);
            else if (slot == 43) { clears++; fprintf(stderr, "mad2-seq: Clear flags=%x color=%08x rects=%u\n", args[3], args[4], args[1]); }
            else if (slot == 81 || slot == 82 || slot == 83 || slot == 84) { draws++; if (draws <= 60) fprintf(stderr, "mad2-seq: %s count=%u\n", m->name, args[slot == 83 || slot == 84 ? 2 : 3]); }
            else if (slot == 89) fprintf(stderr, "mad2-seq: SetFVF %08x\n", args[1]);
            else if (slot == 90 || slot == 112) fprintf(stderr, "mad2-seq: %s %08x\n", m->name, args[1]);
            else if (slot == 17 && frames++ < 40) fprintf(stderr, "mad2-seq: --- PRESENT draws=%u clears=%u ---\n", draws, clears);
        }
    }
    /* Matrix dump: cache SetTransform(2=view, 3=projection, 0x100=world) and
     * print them at the first few real scene draws, to tell a broken camera
     * (update() math) from a broken composite. */
    static float mad2_mats[3][16];
    static float mad2_psc[8][4];
    const int mad2_dbgmat = !!getenv("MAD2_D3D_MATRICES");
    if (mad2_dbgmat && slot == 44 && args[1] != 0) {  /* SetTransform: State, pMatrix */
        int mi = args[1] == 2 ? 0 : args[1] == 3 ? 1 : args[1] == 0x100 ? 2 : -1;
        if (mi >= 0 && args[2] > 0x10000) {
            for (int k = 0; k < 16; k++) {
                union { u32 u; float f; } cv;
                cv.u = rd32(args[2] + 4u * (u32)k);
                mad2_mats[mi][k] = cv.f;
            }
        }
    }
    if (mad2_dbgmat && slot == 109 && args[3] > 0 && args[2] > 0x10000) {  /* SetPixelShaderConstantF: reg, data, count */
        unsigned reg = args[1], n = args[3];
        if (reg < 8) for (unsigned k = 0; k < n && reg + k < 8; k++) {
            for (int e = 0; e < 4; e++) {
                union { u32 u; float f; } cv;
                cv.u = rd32(args[2] + 4u * (4u * k + (u32)e));
                mad2_psc[reg + k][e] = cv.f;
            }
        }
    }
    /* Viewport diagnosis: a tiny/offset viewport or a collapsed X scale in the
     * projection matrix squeezes the whole scene into an edge stripe. */
    static u32 mad2_vp[6];
    static unsigned mad2_vpn;
    if (getenv("MAD2_D3D_VIEWPORT") && slot == 47 && args[1] > 0x10000) {
        for (int k = 0; k < 6; k++) mad2_vp[k] = rd32(args[1] + 4u * (u32)k);
        /* Report every unusual viewport plus the first few normally-sized ones;
         * a tiny/offset viewport would squeeze the world into an edge stripe. */
        if (mad2_vpn < 400 && (mad2_vpn < 6 || mad2_vp[0] || mad2_vp[1] ||
                               mad2_vp[2] < 100 || mad2_vp[3] < 100)) {
            mad2_vpn++;
            fprintf(stderr, "mad2-native-d3d: SetViewport x=%d y=%d w=%u h=%u minz=%g maxz=%g ra=%08x\n",
                    (int)mad2_vp[0], (int)mad2_vp[1], mad2_vp[2], mad2_vp[3],
                    *(float *)&mad2_vp[4], *(float *)&mad2_vp[5], c->eip);
        }
    }
    if (getenv("MAD2_D3D_VIEWPORT") && (slot == 81 || slot == 82)) {
        static unsigned vpd;
        if (vpd++ < 6)
            fprintf(stderr, "mad2-native-d3d: draw with viewport x=%d y=%d w=%u h=%u\n",
                    (int)mad2_vp[0], (int)mad2_vp[1], mad2_vp[2], mad2_vp[3]);
    }
    if (mad2_dbgmat && slot == 48 && args[1] > 0x10000) {  /* GetViewport: pViewport */
        for (int k = 0; k < 6; k++) mad2_vp[k] = rd32(args[1] + 4u * (u32)k);
        if (mad2_vpn++ < 12)
            fprintf(stderr, "mad2-native-d3d: GetViewport x=%d y=%d w=%u h=%u minz=%g maxz=%g ra=%08x\n",
                    (int)mad2_vp[0], (int)mad2_vp[1], mad2_vp[2], mad2_vp[3],
                    *(float *)&mad2_vp[4], *(float *)&mad2_vp[5], c->eip);
    }
    if (mad2_dbgmat && (slot == 81 || slot == 82)) {
        static unsigned mdumped;
        if (mdumped < 4 || (mdumped % 60) == 0) {
            mdumped++;
            fprintf(stderr, "mad2-native-d3d: matrices at %s #%u:\n",
                    slot == 82 ? "DrawIndexedPrimitive" : "DrawPrimitive", mdumped);
            static const char *nm[3] = {"view", "proj", "world"};
            for (int mi = 0; mi < 3; mi++) {
                fprintf(stderr, "  %s:", nm[mi]);
                for (int k = 0; k < 16; k++) fprintf(stderr, " %g", mad2_mats[mi][k]);
                fprintf(stderr, "\n");
            }
            fprintf(stderr, "  psc0: %g %g %g %g | psc1: %g %g %g %g\n",
                    mad2_psc[0][0], mad2_psc[0][1], mad2_psc[0][2], mad2_psc[0][3],
                    mad2_psc[1][0], mad2_psc[1][1], mad2_psc[1][2], mad2_psc[1][3]);
        }
    }
    if (getenv("MAD2_D3D_NO_FADE") && kind == 1 && slot == 109 && args[1] == 1 && args[3] >= 1 && args[2] > 0x10000) {
        /* The screen-blend shader emits a solid colour when its fade amount
         * (c1.x) reaches 1, which hides the scene. Clamp that one value to 0
         * for this call and restore the guest constant afterwards. */
        union { u32 u; float f; } x;
        x.u = rd32(args[2]);
        if (x.f >= 0.9999f) {
            wr32(args[2], 0);
            u32 rv2 = mad2_native_invoke(target, args, m->argc);
            wr32(args[2], x.u);
            static unsigned fd;
            if (fd++ < 6) fprintf(stderr, "mad2-native-d3d: clamped fade c1.x %g -> 0\n", x.f);
            if (!m->ret_void) c->eax = rv2;
            goto after_invoke;
        }
    }
    if (kind == 1 && slot == 16) { fx_drop(); mad2_menu_on_reset_before(self); }
    if (kind == 1 && slot == 42) { mad2_gfx_hook(c, kind, slot, self, args); mad2_fx_run(self); mad2_menu_on_endscene(self); }   /* the recomp's own menu goes on top of the finished picture */
    if (kind == 1 && slot == 17) { mad2_cursor_draw(self); mad2_menu_on_present(self); }      /* the pointer last: photos are taken between the end of the scene and here */
    if (m->ret_float) {
#ifdef MAD2_HOST64
        c->st0 = d9_getfloat(self, slot);
#else
        typedef float (*GetFloat)(u32);
        c->st0 = ((GetFloat)(uintptr_t)target)(self);
#endif
    } else {
        /* Diagnostic only: skip the 2-vertex full-screen composite quad to see
         * whether the scene render target contains the level underneath. */
        /* Skip the full-screen overlay quad only after the given Present count.
         * Gating on draws-within-frame does NOT work: the overlay is issued at
         * the start of the frame, before the world draws that follow it. */
        static unsigned draws_seen;
        if (slot == 81 || slot == 82 || slot == 83 || slot == 84) draws_seen++;
        if (slot == 17) draws_seen = 0;
        const char *ov = getenv("MAD2_D3D_SKIP_OVERLAY");
        if (ov && *ov && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2 &&
            mad2_native_presents >= (unsigned)atoi(ov)) {
            /* Keep the draw (dropping it corrupts device state and crashes) but
             * stop it writing colour: D3DRS_COLORWRITEENABLE (168) = 0 around the
             * call, restored after. Reveals whatever is underneath the overlay. */
            static unsigned skipped;
            u32 st0[2] = { 168u, 0u }, st1[2] = { 168u, 0xFu };
            mad2_native_method32(c, self, 57, st0, 2);
            u32 rv2 = mad2_native_invoke(target, args, m->argc);
            mad2_native_method32(c, self, 57, st1, 2);
            if (skipped++ < 6)
                fprintf(stderr, "mad2-native-d3d: overlay colour-write off (present=%u draws_seen=%u)\n",
                        mad2_native_presents, draws_seen);
            if (!m->ret_void) c->eax = rv2;
            goto after_invoke;
        }
        const char *sk = getenv("MAD2_D3D_SKIP_COMPOSITE");
        static unsigned check_draws;
        if (kind == 1 && slot == 81 && check_draws++ < 12)
            fprintf(stderr, "mad2-native-d3d: drawcheck kind=%d slot=%u prim=%u count=%u skipenv=%s\n",
                    kind, slot, args[2], args[3], sk ? sk : "(null)");
        if (sk && *sk && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2) {
            static unsigned skipped;
            if (skipped++ < 8)
                fprintf(stderr, "mad2-native-d3d: SKIPPED composite quad draw\n");
            c->eip = ra;
            return 1;
        }
        const char *bs = getenv("MAD2_D3D_BIND_SCENE");
        if (bs && *bs && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2 &&
            mad2_scene_rt && mad2_native_presents >= 400) {
            /* Decisive test: bind the texture that owns the scene render target
             * to s0 (instead of the 4x4 placeholder the engine picked) and give
             * it the 640x480 screen ortho. If the level appears, the composite
             * inputs are the whole bug. */
            u32 tex = mad2_rt_texture;
            u32 chr = 0;
            if (!tex) {
                /* Fall back to asking the surface for its container, but only
                 * when we never saw a render-target texture at creation. */
                u32 gc[2] = { 0u, H2G(&tex) };
                chr = mad2_native_method32(c, mad2_scene_rt, 11, gc, 2);
            }
            float m[16] = { 2.0f/640.0f, 0, 0, 0,
                            0, -2.0f/480.0f, 0, 0,
                            0, 0, 1.0f, 0,
                            -1.0f, 1.0f, 0, 1.0f };
            u32 ca[3] = { 0u, H2G(m), 4u };
            mad2_native_method32(c, self, 94, ca, 3);
            if (tex) {
                u32 st[2] = { 0u, tex };
                mad2_native_method32(c, self, 65, st, 2);   /* SetTexture(0, tex) */
            }
            static unsigned bsd;
            if (bsd++ < 4)
                fprintf(stderr, "mad2-native-d3d: bind-scene rt=%08x GetContainer=%08x tex=%08x\n",
                        mad2_scene_rt, chr, tex);
        }
        const char *fx = getenv("MAD2_D3D_FIX_COMPOSITE");
        if (fx && *fx && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2) {
            /* Decisive test: the composite's own constant block reads
             * c1.y = 1.82e-10 where a 640x480 ortho needs -2/480. Feed the
             * correct screen projection and see whether the scene fills the
             * frame; that isolates a corrupted constant upload. */
            float m[16] = { 2.0f/640.0f, 0, 0, 0,
                            0, -2.0f/480.0f, 0, 0,
                            0, 0, 1.0f, 0,
                            -1.0f, 1.0f, 0, 1.0f };
            u32 ca[3] = { 0u, H2G(m), 4u };
            u32 hr = mad2_native_method32(c, self, 94, ca, 3);
            static unsigned fxd;
            if (fxd++ < 4)
                fprintf(stderr, "mad2-native-d3d: forced composite projection (hr=%08x)\n", hr);
        }
        const char *fc = getenv("MAD2_D3D_FORCE_COLOR");
        if (fc && *fc && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2) {
            /* Diagnostic: override the composite quad's vertex-shader colour so
             * we can prove this draw paints the frame and which constant it uses. */
            float fcv[4] = {0, 1, 0, 1};
            u32 reg = 0;
            sscanf(fc, "%u,%f,%f,%f,%f", &reg, &fcv[0], &fcv[1], &fcv[2], &fcv[3]);
            u32 a3[4] = { reg, H2G(fcv), 1, 0 };
            mad2_native_method32(c, self, 94, a3, 3);
            static unsigned fcd;
            if (fcd++ < 4)
                fprintf(stderr, "mad2-native-d3d: forced VS c%u = %g,%g,%g,%g before composite\n",
                        reg, fcv[0], fcv[1], fcv[2], fcv[3]);
        }
        const char *pf = getenv("MAD2_D3D_FORCE_PS_FADE");
        if (pf && *pf && kind == 1 && slot == 81 && args[1] == 4 && args[3] == 2) {
            /* Force the composite pixel shader's fade register (c1) so its
             * "cmp oC0, -|c1.x-1|, c0, r0" picks the sampled texture instead of
             * the solid colour. Decides whether the texture actually holds the
             * scene or a placeholder. */
            float pc[4] = {0, 0, 0, 0};
            u32 reg = 1;
            sscanf(pf, "%u,%f,%f,%f,%f", &reg, &pc[0], &pc[1], &pc[2], &pc[3]);
            u32 pa[3] = { reg, H2G(pc), 1 };
            mad2_native_method32(c, self, 109, pa, 3);
            static unsigned pfd;
            if (pfd++ < 4)
                fprintf(stderr, "mad2-native-d3d: forced PS c%u = %g,%g,%g,%g before composite\n",
                        reg, pc[0], pc[1], pc[2], pc[3]);
        }
        mad2_mirror_hook(c, kind, slot, self, args);
        rv = mad2_gfx_hook(c, kind, slot, self, args) ? 0 : mad2_native_invoke(target, args, m->argc);
        if (kind == 1 && (slot == 23 || slot == 91 || slot == 106)) mad2_cave_made(rv);
        if (kind == 1 && slot == 91 && !rv && args[2] > 0x10000u) mad2_mirror_new_vs(rd32(args[2]), args[1]);
        if (!m->ret_void) c->eax = rv;
    }
after_invoke:
    if (kind == 1 && slot == 32 && (s32)rv >= 0 && mad2_ph_on()) {      /* the game takes a picture (native_photos.h) */
        u32 desc[8] = {0}, lr[2] = {0}, eax = c->eax;
        if (mad2_native_method32(c, args[2], 12, (u32[]){ H2G(desc) }, 1) == 0 && (desc[0] == 21 || desc[0] == 22))
            for (int put = 0; put < 2; put++) {      /* D3DLOCK_READONLY first, like the game: it waits until the frame is there */
                if (mad2_native_method32(c, args[2], 13, (u32[]){ H2G(lr), 0, put ? 0 : 0x10 }, 3)) break;
                int more = lr[0] && lr[1] ? mad2_ph_frame((u8 *)G2H(lr[1]), (s32)lr[0], desc[6], desc[7], put) : 0;
                mad2_native_method32(c, args[2], 14, NULL, 0); if (!more) break;
            }
        c->eax = eax;
    }
    if (kind == 1 && slot == 16 && (s32)rv >= 0 && args[1])
        mad2_menu_on_reset_after(self, rd32(args[1]), rd32(args[1] + 4));
    if (getenv("MAD2_D3D_DUMP_RT") && kind == 1 && slot == 32 && rv == 0) {
        /* Read back what the engine just copied out of its render target: this
         * shows whether the world pass actually rendered or the RT is blank. */
        static unsigned dumps;
        if (dumps < 3) {
            u32 sys = args[2];
            u32 desc = guest_alloc(32);
            u32 da[1] = { desc };
            if (mad2_native_method32(c, sys, 12, da, 1) == 0) {
                u32 w = rd32(desc + 24), h = rd32(desc + 28);
                u32 lr = guest_alloc(8);
                u32 la[3] = { lr, 0, 0 };
                if (mad2_native_method32(c, sys, 13, la, 3) == 0) {
                    s32 pitch = (s32)rd32(lr);
                    u32 bits = rd32(lr + 4);
                    if (bits && pitch && w && h && w < 4096 && h < 4096) {
                        char path[128];
                        snprintf(path, sizeof path, "reports/rt-dump-%u.ppm", dumps);
                        FILE *f = fopen(path, "wb");
                        if (f) {
                            u32 stride = (u32)(pitch < 0 ? -pitch : pitch);
                            fprintf(f, "P6\n%u %u\n255\n", w, h);
                            const unsigned char *row = (const unsigned char *)G2H(bits);
                            for (u32 y = 0; y < h; y++, row += stride)
                                for (u32 x = 0; x < w; x++) {
                                    const unsigned char *p = row + 4 * x;
                                    unsigned char rgb[3] = { p[2], p[1], p[0] };
                                    fwrite(rgb, 1, 3, f);
                                }
                            fclose(f);
                            fprintf(stderr, "mad2-rt: dumped %s %ux%u pitch=%d\n", path, w, h, pitch);
                        }
                    }
                    mad2_native_method32(c, sys, 14, NULL, 0);
                    dumps++;
                }
            }
        }
    }
    static u32 mad2_backbuffer;
    if (kind == 1 && slot == 18 && (s32)rv >= 0 && m->out_arg >= 0) {
        u32 pp = args[(unsigned)m->out_arg];
        if (pp) mad2_backbuffer = *(u32 *)G2H(pp);
    }
    if (getenv("MAD2_D3D_CHECKFMT") && kind == 0 && (slot == 10 || slot == 13)) {
        /* CheckDeviceFormat(adapter, devtype, adapterfmt, usage, rtype, fmt):
         * a rejection here makes the engine skip a whole rendering path (e.g.
         * render-to-texture), which leaves the composite sampling nothing.
         * Must run AFTER the call, where rv is final. */
        if (slot == 10) {
            { static unsigned seen, shown;
              u32 key = (args[3] << 16) ^ (args[4] << 8) ^ args[5];
              static u32 keys[64];
              int dup = 0;
              for (unsigned i = 0; i < seen && i < 64; i++) if (keys[i] == key) dup = 1;
              if (!dup && seen < 64) keys[seen++] = key;
              if (!dup && shown++ < 64)
                  fprintf(stderr, "mad2-chkfmt: %s usage=%x rtype=%u fmt=%u hr=%08x\n",
                          (s32)rv < 0 ? "FAIL" : "ok  ", args[3], args[4], args[5], rv); }
        } else {
            fprintf(stderr, "mad2-chkfmt: conversion src=%u dst=%u %s hr=%08x\n",
                    args[4], args[5], (s32)rv < 0 ? "FAIL" : "ok", rv);
        }
    }
    if ((s32)rv >= 0 && m->out_arg >= 0) {
        u32 pp = args[(unsigned)m->out_arg];
        if (pp) mad2_native_register(*(u32 *)G2H(pp), (unsigned)m->out_kind);
    }
    if (kind == 0 && slot == 16 && (s32)rv >= 0 && args[6]) {
        u32 ndev = rd32(args[6]), npp = args[5];
        if (ndev) mad2_menu_on_device(ndev, npp ? rd32(npp) : 0, npp ? rd32(npp + 4) : 0);
    }
    if (slot == 0 && rv == 0 && args[2])
        mad2_native_register(*(u32 *)G2H(args[2]), (unsigned)kind);
    /* Real DXVK reports the whole X desktop (every monitor) as the display
     * mode; the guest sizes its backbuffer and composite targets from it.
     * Clamp to the configured window size (see mad2_native_window_size). */
    if (kind == 0 && (slot == 8 || slot == 7) && (s32)rv >= 0 && !getenv("MAD2_NO_CLAMP_DISPLAY")) {
        u32 pm = args[slot == 8 ? 2 : 4];
        int cw, ch;
        mad2_native_window_size(&cw, &ch);
        if (pm && (rd32(pm) > (u32)cw || rd32(pm + 4) > (u32)ch)) {
            wr32(pm, (u32)cw);
            wr32(pm + 4, (u32)ch);
        }
    }
    /* DXVK Native can report zero display modes (no SDL fullscreen modes under some X setups). The engine
     * builds its Video-menu resolution list from GetAdapterModeCount/EnumAdapterModes; an empty list makes the
     * menu's apply step index an empty vector and crash (ScriptInfoLib 0x4a01e800). Synthesise a list then. */
    if (kind == 0 && (slot == 6 || slot == 7) && !getenv("MAD2_NO_FAKE_MODES")) {
        static const unsigned fm[12][2] = {{640,480},{800,600},{1024,768},{1280,720},{1280,1024},{1366,768},{1600,900},{1920,1080},
                                       {2560,1080},{3440,1440},{3840,1080},{2560,1440}};
        static int fake;
        if (slot == 6 && rv == 0) { fake = 1; rv = 12; c->eax = rv; fprintf(stderr, "mad2-native-d3d: DXVK reported 0 display modes, synthesising 12\n"); }
        else if (slot == 7 && fake) {
            u32 idx = args[3], pm = args[4];
            if (idx < 12 && pm) {
                memset(xrc_mem + pm, 0, 16);
                wr32(pm, fm[idx][0]); wr32(pm + 4, fm[idx][1]); wr32(pm + 8, 60); wr32(pm + 12, args[2] ? args[2] : 22);
                rv = 0;
            } else rv = 0x8876086c;
            c->eax = rv;
        }
    }
    if (kind == 0 && slot == 16)
        { fprintf(stderr, "mad2-native-d3d: real CreateDevice HRESULT=%08x\n", rv); if (!rv && args[6]) gfx_card(rd32(args[6])); }
    if ((s32)rv < 0)
        fprintf(stderr, "mad2-native-d3d: %s::%s HRESULT=%08x\n", iface->name, m->name, rv);
    if (kind == 1 && slot == 17 && rv == 0) {
        ++mad2_native_presents;
        mad2_dq_watch();
        mad2_framelog(1);
        mad2_gfx_presented(); mad2_cost_step(2, self);
        mad2_icons_presented();
        /* Sample input every frame. The engine stops calling PeekMessage once
         * it is past the front end, so a pump tied to that handler delivered
         * exactly one key and then went dead during gameplay. */
        /* Sampling only queues events; guest code is entered from the import
         * dispatcher, never from inside Present (reentrancy corrupts state). */
        if (getenv("MAD2_TRIM_INPUT_LIST")) mad2_trim_input_list();
        if (getenv("MAD2_INJECT_KEYS")) { static unsigned injf; mad2_inject_test(++injf); }
        mad2_log_input_globals();
        if (getenv("MAD2_CREATE_KB")) mad2_create_keyboard_once();
        if (getenv("MAD2_SCAN_KEYS")) mad2_scan_key_obj();
        if (getenv("MAD2_VIRTUAL_GAMEPAD_DELAY")) {
            static unsigned vpframe;
            if (++vpframe == 150) mad2_xi_attach_virtual();
        }
        mad2_pump_keys(c->esp - 0x800u);
        if (mad2_native_presents == 1)
            mad2_boot_stage("first frame presented - rendering");
        if (mad2_native_presents <= 3 || !(mad2_native_presents % 60))
            fprintf(stderr, "mad2-native-d3d: PRESENT %u\n", mad2_native_presents);
        /* Framerate readout: one line every 5 s, so it costs nothing. */
        {
            static struct timespec t0;
            static unsigned f0;
            struct timespec tn;
            clock_gettime(CLOCK_MONOTONIC, &tn);
            if (!t0.tv_sec) { t0 = tn; f0 = mad2_native_presents; }
            else {
                double dt = (double)(tn.tv_sec - t0.tv_sec) + (tn.tv_nsec - t0.tv_nsec) / 1e9;
                if (dt >= 5.0) {
                    fprintf(stderr, "mad2-native-d3d: fps=%.1f (%u frames in %.1fs) sched_yield/s=%.0f%s\n",
                            (mad2_native_presents - f0) / dt, mad2_native_presents - f0, dt, g_yield_calls / dt, mad2_cost_line((mad2_native_presents - f0) / dt)); g_yield_calls = 0;
                    if (getenv("MAD2_IMPORT_HIST")) {
                        static unsigned prev[MAX_STUBS]; unsigned best[8] = {0}, bi[8] = {0};
                        for (unsigned q = 0; q < nstubs; q++) { unsigned d = g_stub_calls[q] - prev[q]; prev[q] = g_stub_calls[q];
                            for (int k = 0; k < 8; k++) if (d > best[k]) { for (int m = 7; m > k; m--) { best[m] = best[m-1]; bi[m] = bi[m-1]; } best[k] = d; bi[k] = q; break; } }
                        fprintf(stderr, "mad2-imports/frame:");
                        for (int k = 0; k < 8; k++) fprintf(stderr, " %s=%.1f", stubs[bi[k]].name, best[k] / (double)(mad2_native_presents - f0 ? mad2_native_presents - f0 : 1));
                        fprintf(stderr, "\n");
                        static unsigned sp[128]; unsigned sb[8] = {0}, si[8] = {0};
                        for (unsigned q = 0; q < 128; q++) { unsigned d = mad2_native_slot_count[q] - sp[q]; sp[q] = mad2_native_slot_count[q];
                            for (int k = 0; k < 8; k++) if (d > sb[k]) { for (int m = 7; m > k; m--) { sb[m] = sb[m-1]; si[m] = si[m-1]; } sb[k] = d; si[k] = q; break; } }
                        fprintf(stderr, "mad2-d3d-slots/frame:");
                        for (int k = 0; k < 8; k++) fprintf(stderr, " %u=%.1f", si[k], sb[k] / (double)(mad2_native_presents - f0 ? mad2_native_presents - f0 : 1));
                        fprintf(stderr, "\n"); }
                    t0 = tn; f0 = mad2_native_presents;
                }
            }
        }
        /* On hardware the engine signals "device ready" to the app by firing
         * the registered 0xB2 hotkey. Our boot never reaches that signal
         * (its producer is still unidentified), so deliver it once here —
         * the earliest point where the device genuinely exists. */
        if (mad2_native_presents == 1 && getenv("MAD2_DEMO") &&
            !getenv("MAD2_NO_BOOT_EVENTS")) {
            fprintf(stderr, "mad2-native-d3d: deferring app boot event 0xB2\n");
            mad2_bootq_push(0xB2u);
        }
        if (mad2_native_presents == 60 && getenv("MAD2_DEMO") &&
            !getenv("MAD2_NO_BOOT_EVENTS")) {
            /* Second boot event; overridable while diagnosing which of
             * 0xB0/0xB1/0xB2 leaves the game unpaused (B0/B1 unpause, B2
             * pauses; B1 also enters the main-loop state==2 branch). */
            const char *ev = getenv("MAD2_BOOT_EVENT2");
            u32 msg = ev ? (u32)strtoul(ev, NULL, 0) : 0xB1u;
            fprintf(stderr, "mad2-native-d3d: deferring app boot event 0x%X\n", msg);
            mad2_bootq_push(msg);
        }
    /* Third, late boot event: configurable present + message, so the
         * main-loop entry (0xB1 -> state 2) can be delivered AFTER the level
         * has streamed instead of only at frame 60 during loading. */
        if (getenv("MAD2_BOOT_EVENT3") && getenv("MAD2_DEMO") &&
            !getenv("MAD2_NO_BOOT_EVENTS")) {
            static unsigned fired3, last_fire_at;
            u32 at3 = 420u;
            const char *a3 = getenv("MAD2_BOOT_EVENT3_AT");
            if (a3 && *a3) at3 = (u32)strtoul(a3, NULL, 0);
            /* Optional repeat interval: the launcher state machine only steps
             * on each message, so one late event moves it 0 -> 1 and a second
             * is needed to reach the gameplay state. */
            const char *ev3 = getenv("MAD2_BOOT_EVENT3_EVERY");
            u32 every3 = (ev3 && *ev3) ? (u32)strtoul(ev3, NULL, 0) : 0u;
            int due = 0;
            /* MAD2_BOOT_EVENT3_MAX=n: stop repeating after n deliveries (A/B test: the endless 2 s unpause may cancel cutscene waits) */
            const char *mx3 = getenv("MAD2_BOOT_EVENT3_MAX");
            if (mx3 && *mx3 && fired3 >= (unsigned)strtoul(mx3, NULL, 0)) every3 = 0xFFFFFFFFu, at3 = 0xFFFFFFFFu;
            if (!every3) due = !fired3 && mad2_native_presents >= at3;
            else if (mad2_native_presents >= at3 &&
                     (!fired3 || mad2_native_presents - last_fire_at >= every3)) due = 1;
            if (due) {
                u32 msg = (u32)strtoul(getenv("MAD2_BOOT_EVENT3"), NULL, 0);
                fired3++; last_fire_at = mad2_native_presents;
                fprintf(stderr, "mad2-native-d3d: deferring LATE boot event 0x%X at present=%u (n=%u state=%u)\n",
                        msg, mad2_native_presents, fired3, rd32(0x40a020u));
                mad2_bootq_push(msg);
            }
        }
    }
    c->eip = ra;
    c->esp = esp + 4u + 4u * m->argc;
    return 1;
}
#endif
