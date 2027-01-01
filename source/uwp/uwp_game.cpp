// Mad2 recomp UWP app host: CoreWindow (IFrameworkView), LocalState log, and the
// bridge from the WinRT window to the runtime (u32 guest addresses) and to
// d3d9on11's UWP swap chain.  Built with the store import libraries only; the
// game itself is the translated runtime (linux_runtime64.c with MAD2_UWP).
//
// The built-in backend creates its own CoreApplication/IFrameworkView window
// and uses XInput/XAudio2.  An optional SDL3-UWP backend (--xbox-backend sdl3
// or a marker file) lets SDL3.dll own CoreApplication, the window, gamepads and
// WASAPI audio; it falls back to the built-in backend when SDL3.dll cannot be
// loaded.  Like the probe app (uwp_test.cpp), WinRT is called through manual
// ABI tables because mingw-w64's C++/WinRT headers do not compile here.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <hstring.h>
#include <winstring.h>
#include <inspectable.h>
#include <roapi.h>
#include <xinput.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_error.h>

extern "C" int mad2_uwp_log_init(void);
extern "C" int mad2_uwp_env_defaults(void);
extern "C" int mad2_game_main(void);
extern "C" void mad2_uwp_sound_init(void);
extern "C" void mad2_uwp_sound_suspend(bool suspended);
extern "C" int mad2_uwp_local_folder(char *out, size_t n);
extern "C" int mad2_uwp_package_dir(char *out, size_t n);
extern "C" int mad2_uwp_file_exists(const char *path);
extern "C" DWORD __cdecl mad2_uwp_xinput_get_state(DWORD index, XINPUT_STATE *state);
extern "C" DWORD __cdecl mad2_uwp_xinput_set_state(DWORD index, XINPUT_VIBRATION *vib);

typedef int (__cdecl *FnD3dInit)(void *coreWindow, int logFailed);
typedef void (__cdecl *FnD3dSuspend)(int suspended);
typedef void (__cdecl *FnD3dPump)(void);
typedef int (*SdlMainFunc)(int, char **);

typedef struct Sdl3Api {
    int (*runApp)(int, char **, SdlMainFunc, void *);
    bool (*init)(Uint32 flags);
    bool (*initSubSystem)(Uint32 flags);
    SDL_Window *(*createWindow)(const char *, int, int, SDL_WindowFlags);
    SDL_PropertiesID (*getWindowProperties)(SDL_Window *);
    void *(*getPointerProperty)(SDL_PropertiesID, const char *, void *);
    bool (*pollEvent)(SDL_Event *);
    bool (*updateGamepads)(void);
    const char *(*getError)(void);
    SDL_JoystickID *(*getGamepads)(int *);
    SDL_Gamepad *(*openGamepad)(SDL_JoystickID);
    void (*closeGamepad)(SDL_Gamepad *);
    bool (*gamepadConnected)(SDL_Gamepad *);
    bool (*getGamepadButton)(SDL_Gamepad *, SDL_GamepadButton);
    Sint16 (*getGamepadAxis)(SDL_Gamepad *, SDL_GamepadAxis);
    bool (*rumbleGamepad)(SDL_Gamepad *, Uint16, Uint16, Uint32);
    void (*freeMemory)(void *);
} Sdl3Api;

static const GUID IID_IUnknown_local = {0x00000000, 0x0000, 0x0000,
                                        {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID IID_IInspectable_local = {0xaf86e2e0, 0xb12d, 0x4c6a,
                                            {0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90}};
static const GUID IID_ICoreApplication = {0x0aacf7a4, 0x5e1d, 0x49df,
                                          {0x80, 0x34, 0xfb, 0x6a, 0x68, 0xbc, 0x5e, 0xd1}};
static const GUID IID_IFrameworkViewSource = {0xcd770614, 0x65c4, 0x426c,
                                              {0x94, 0x94, 0x34, 0xfc, 0x43, 0x55, 0x48, 0x62}};
static const GUID IID_IFrameworkView = {0xfaab5cd0, 0x8924, 0x45ac,
                                         {0xad, 0x0f, 0xa0, 0x8f, 0xae, 0x5d, 0x03, 0x24}};
static const GUID IID_SuspendingHandler = {0x338579bf, 0x1a35, 0x5cc4,
                                            {0xa6, 0x22, 0xa6, 0xf3, 0x84, 0xfd, 0x89, 0x2c}};
static const GUID IID_ResumingHandler = {0xc50898f6, 0xc536, 0x5f47,
                                          {0x85, 0x83, 0x8b, 0x2c, 0x24, 0x38, 0xa1, 0x3b}};

static void **vt(void *o) { return o ? *(void ***)o : NULL; }
typedef ULONG (STDMETHODCALLTYPE *FnRelease)(void *);
typedef HRESULT (STDMETHODCALLTYPE *FnQI)(void *, REFIID, void **);
typedef HRESULT (STDMETHODCALLTYPE *FnGet)(void *, void **);
static void rel(void *o) { if (o) ((FnRelease)vt(o)[2])(o); }
static void *activate(const wchar_t *cls, REFIID iid) {
    HSTRING h = NULL;
    if (FAILED(WindowsCreateString(cls, (UINT32)wcslen(cls), &h))) return NULL;
    void *p = NULL;
    HRESULT hr = RoGetActivationFactory(h, iid, &p);
    WindowsDeleteString(h);
    return SUCCEEDED(hr) ? p : NULL;
}

struct RectF { float x, y, w, h; };

struct App;
struct AppSource { void **lpVtbl; App *owner; };
struct AppView { void **lpVtbl; App *owner; };

struct App {
    AppSource src;
    AppView view;
    LONG ref;
};
static App g_app;
static void *g_coreWindow;
static void *g_dispatcher;
static int g_boundsW, g_boundsH;
static FnD3dSuspend g_d3dSuspend;
static FnD3dPump g_d3dPump;
static bool g_log_ready;
static int g_exit_code = 1;

static HMODULE g_sdlLib;
static Sdl3Api g_sdl;
static int g_sdlActive;
static bool g_sdlMainRan;
static SDL_Window *g_sdlWindow;

struct SdlPadSlot {
    SDL_Gamepad *pad;
    SDL_JoystickID id;
    XINPUT_GAMEPAD gamepad;
    Uint32 packet;
    int connected;
    volatile LONG seq;
};
static SdlPadSlot g_sdlPads[4];
static volatile LONG g_sdlMotor[4];
static ULONGLONG g_sdlPadScanAt;
static Uint32 g_sdlRumbleSent[4];
static ULONGLONG g_sdlRumbleSentAt[4];

static void logLine(const char *s) { fprintf(stderr, "mad2-uwp: %s\n", s); fflush(stderr); }

extern "C" void *mad2_uwp_core_window(void) { return g_coreWindow; }
extern "C" int mad2_uwp_window_bounds(int *w, int *h) {
    if (w) *w = g_boundsW > 0 ? g_boundsW : 1920;
    if (h) *h = g_boundsH > 0 ? g_boundsH : 1080;
    return g_boundsW > 0 && g_boundsH > 0;
}

static void adoptCoreWindow(void *cw) {
    if (!cw) return;
    ((FnRelease)vt(cw)[1])(cw); // IUnknown::AddRef
    rel(g_coreWindow);
    g_coreWindow = cw;
}

static void readCoreWindowBounds() {
    if (!g_coreWindow) return;
    RectF r = {0, 0, 0, 0};
    typedef HRESULT (STDMETHODCALLTYPE *FnBounds)(void *, RectF *);
    HRESULT hb = ((FnBounds)vt(g_coreWindow)[7])(g_coreWindow, &r);
    if (SUCCEEDED(hb) && r.w > 0 && r.h > 0) {
        g_boundsW = (int)r.w; g_boundsH = (int)r.h;
        char sz[40]; snprintf(sz, sizeof sz, "%dx%d", g_boundsW, g_boundsH);
        _putenv_s("MAD2_WINDOW_SIZE", sz);
    }
    fprintf(stderr, "mad2-uwp: CoreWindow bounds hr=0x%08x %dx%d (env %s)\n", (unsigned)hb, g_boundsW, g_boundsH,
            g_boundsW > 0 ? "set" : "default"); fflush(stderr);
}

static bool initRendererForCoreWindow() {
    /* Pre-create the D3D11 device and CoreWindow swap chain on this UI thread:
     * the same order as the probe app that ran on the Xbox. d3d9on11 keeps
     * them for the game thread to draw with. */
    HMODULE renderer = LoadPackagedLibrary(L"d3d9on11.dll", 0);
    if (!renderer) {
        fprintf(stderr, "mad2-uwp: LoadPackagedLibrary(d3d9on11.dll) failed err=%lu\n", (unsigned long)GetLastError()); fflush(stderr);
        return false;
    }
    FnD3dInit init = (FnD3dInit)(void *)GetProcAddress(renderer, "mad2_uwp_d3d_init");
    if (!init) { logLine("d3d9on11.dll has no mad2_uwp_d3d_init"); return false; }
    int dr = init(g_coreWindow, !g_log_ready);
    auto suspend = (FnD3dSuspend)(void *)GetProcAddress(renderer, "mad2_uwp_d3d_suspend");
    __atomic_store_n(&g_d3dSuspend, suspend, __ATOMIC_RELEASE);
    auto pump = (FnD3dPump)(void *)GetProcAddress(renderer, "mad2_uwp_d3d_pump");
    __atomic_store_n(&g_d3dPump, pump, __ATOMIC_RELEASE);
    fprintf(stderr, "mad2-uwp: d3d9on11 mad2_uwp_d3d_init -> %d\n", dr); fflush(stderr);
    return dr == 0;
}

static bool sdlBackendRequested() {
    const char *e = getenv("MAD2_UWP_BACKEND");
    if (e && *e) {
        if (!_stricmp(e, "sdl3") || !_stricmp(e, "sdl") || !_stricmp(e, "1") || !_stricmp(e, "on")) return true;
        if (!_stricmp(e, "own") || !_stricmp(e, "builtin") || !_stricmp(e, "0") || !_stricmp(e, "off")) return false;
        fprintf(stderr, "mad2-uwp: unknown MAD2_UWP_BACKEND=%s, ignoring\n", e); fflush(stderr);
    }
    char dir[1024], path[1300];
    if (mad2_uwp_package_dir(dir, sizeof dir)) {
        snprintf(path, sizeof path, "%s/uwp-backend-sdl3.txt", dir);
        if (mad2_uwp_file_exists(path)) return true;
    }
    if (mad2_uwp_local_folder(dir, sizeof dir)) {
        for (char *q = dir; *q; q++) if (*q == '\\') *q = '/';
        snprintf(path, sizeof path, "%s/mad2-uwp-backend-sdl3.txt", dir);
        if (mad2_uwp_file_exists(path)) return true;
    }
    return false;
}

static bool loadSdlApi() {
    g_sdlLib = LoadPackagedLibrary(L"SDL3.dll", 0);
    if (!g_sdlLib) {
        fprintf(stderr, "mad2-uwp: LoadPackagedLibrary(SDL3.dll) failed err=%lu\n", (unsigned long)GetLastError()); fflush(stderr);
        return false;
    }
#define UWP_SDL_LOAD(field, name) do { \
        *(void **)(&g_sdl.field) = (void *)GetProcAddress(g_sdlLib, name); \
        if (!g_sdl.field) { fprintf(stderr, "mad2-uwp: SDL3.dll has no %s\n", name); fflush(stderr); return false; } \
    } while (0)
    UWP_SDL_LOAD(runApp, "SDL_RunApp");
    UWP_SDL_LOAD(init, "SDL_Init");
    UWP_SDL_LOAD(initSubSystem, "SDL_InitSubSystem");
    UWP_SDL_LOAD(createWindow, "SDL_CreateWindow");
    UWP_SDL_LOAD(getWindowProperties, "SDL_GetWindowProperties");
    UWP_SDL_LOAD(getPointerProperty, "SDL_GetPointerProperty");
    UWP_SDL_LOAD(pollEvent, "SDL_PollEvent");
    UWP_SDL_LOAD(updateGamepads, "SDL_UpdateGamepads");
    UWP_SDL_LOAD(getError, "SDL_GetError");
    UWP_SDL_LOAD(getGamepads, "SDL_GetGamepads");
    UWP_SDL_LOAD(openGamepad, "SDL_OpenGamepad");
    UWP_SDL_LOAD(closeGamepad, "SDL_CloseGamepad");
    UWP_SDL_LOAD(gamepadConnected, "SDL_GamepadConnected");
    UWP_SDL_LOAD(getGamepadButton, "SDL_GetGamepadButton");
    UWP_SDL_LOAD(getGamepadAxis, "SDL_GetGamepadAxis");
    UWP_SDL_LOAD(rumbleGamepad, "SDL_RumbleGamepad");
    UWP_SDL_LOAD(freeMemory, "SDL_free");
#undef UWP_SDL_LOAD
    return true;
}

extern "C" int mad2_uwp_sdl_active(void) { return __atomic_load_n(&g_sdlActive, __ATOMIC_ACQUIRE); }

extern "C" void *mad2_uwp_sdl_sym(const char *name) {
    if (!name || !mad2_uwp_sdl_active() || !g_sdlLib) return NULL;
    return (void *)GetProcAddress(g_sdlLib, name);
}

static void sdlPadPublish(int i, int connected, const XINPUT_GAMEPAD *g, Uint32 packet) {
    SdlPadSlot *s = &g_sdlPads[i];
    InterlockedIncrement(&s->seq);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    s->connected = connected;
    s->packet = packet;
    if (g) s->gamepad = *g; else memset(&s->gamepad, 0, sizeof s->gamepad);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    InterlockedIncrement(&s->seq);
}

static bool sdlPadRead(int i, XINPUT_STATE *out) {
    SdlPadSlot *s = &g_sdlPads[i];
    for (int tries = 0; tries < 1000; tries++) {
        LONG s1 = __atomic_load_n(&s->seq, __ATOMIC_ACQUIRE);
        if (s1 & 1) continue;
        int connected = s->connected;
        Uint32 packet = s->packet;
        XINPUT_GAMEPAD gp = s->gamepad;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        LONG s2 = __atomic_load_n(&s->seq, __ATOMIC_SEQ_CST);
        if (s1 == s2) {
            if (!connected) return false;
            out->dwPacketNumber = packet ? packet : 1;
            out->Gamepad = gp;
            return true;
        }
    }
    return false;
}

static SHORT sdlInvertY(Sint16 v) {
    if (v == (Sint16)-32768) return (SHORT)32767;
    return (SHORT)-v;
}

static XINPUT_GAMEPAD sdlReadGamepad(SDL_Gamepad *pad) {
    XINPUT_GAMEPAD g;
    memset(&g, 0, sizeof g);
    static const struct { SDL_GamepadButton b; WORD mask; } buttons[] = {
        { SDL_GAMEPAD_BUTTON_DPAD_UP, 0x0001 }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x0002 },
        { SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x0004 }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x0008 },
        { SDL_GAMEPAD_BUTTON_START, 0x0010 }, { SDL_GAMEPAD_BUTTON_BACK, 0x0020 },
        { SDL_GAMEPAD_BUTTON_LEFT_STICK, 0x0040 }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0x0080 },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x0100 }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x0200 },
        { SDL_GAMEPAD_BUTTON_SOUTH, 0x1000 }, { SDL_GAMEPAD_BUTTON_EAST, 0x2000 },
        { SDL_GAMEPAD_BUTTON_WEST, 0x4000 }, { SDL_GAMEPAD_BUTTON_NORTH, 0x8000 },
    };
    for (unsigned i = 0; i < sizeof buttons / sizeof buttons[0]; i++)
        if (g_sdl.getGamepadButton(pad, buttons[i].b)) g.wButtons |= buttons[i].mask;
    Sint16 lt = g_sdl.getGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    Sint16 rt = g_sdl.getGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    g.bLeftTrigger = lt > 0 ? (BYTE)((unsigned)lt >= 32767u ? 255u : (unsigned)lt * 255u / 32767u) : 0;
    g.bRightTrigger = rt > 0 ? (BYTE)((unsigned)rt >= 32767u ? 255u : (unsigned)rt * 255u / 32767u) : 0;
    g.sThumbLX = g_sdl.getGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    g.sThumbLY = sdlInvertY(g_sdl.getGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY));
    g.sThumbRX = g_sdl.getGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
    g.sThumbRY = sdlInvertY(g_sdl.getGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
    return g;
}

static void sdlPadsRefresh(ULONGLONG now) {
    g_sdl.updateGamepads();
    if (!g_sdlPadScanAt || now - g_sdlPadScanAt >= 500) {
        g_sdlPadScanAt = now ? now : 1;
        for (int i = 0; i < 4; i++) {
            SdlPadSlot *s = &g_sdlPads[i];
            if (s->pad && !g_sdl.gamepadConnected(s->pad)) {
                fprintf(stderr, "mad2-uwp: SDL3 gamepad %d disconnected\n", i); fflush(stderr);
                sdlPadPublish(i, 0, NULL, 0);
                g_sdl.closeGamepad(s->pad);
                s->pad = NULL; s->id = 0; s->packet = 0;
                memset(&s->gamepad, 0, sizeof s->gamepad);
            }
        }
        int count = 0;
        SDL_JoystickID *ids = g_sdl.getGamepads(&count);
        if (ids) {
            for (int j = 0; j < count; j++) {
                bool known = false;
                for (int i = 0; i < 4; i++) if (g_sdlPads[i].pad && g_sdlPads[i].id == ids[j]) { known = true; break; }
                if (known) continue;
                int slot = -1;
                for (int i = 0; i < 4; i++) if (!g_sdlPads[i].pad) { slot = i; break; }
                if (slot < 0) break;
                SDL_Gamepad *pad = g_sdl.openGamepad(ids[j]);
                if (!pad) continue;
                SdlPadSlot *s = &g_sdlPads[slot];
                s->pad = pad; s->id = ids[j]; s->packet = 1;
                memset(&s->gamepad, 0, sizeof s->gamepad);
                sdlPadPublish(slot, 1, &s->gamepad, s->packet);
                fprintf(stderr, "mad2-uwp: SDL3 gamepad %d attached (id %u)\n", slot, (unsigned)ids[j]); fflush(stderr);
            }
            g_sdl.freeMemory(ids);
        }
    }
    for (int i = 0; i < 4; i++) {
        SdlPadSlot *s = &g_sdlPads[i];
        if (!s->pad) continue;
        XINPUT_GAMEPAD g = sdlReadGamepad(s->pad);
        if (memcmp(&g, &s->gamepad, sizeof g) != 0) {
            s->gamepad = g;
            s->packet++;
            if (!s->packet) s->packet = 1;
            sdlPadPublish(i, 1, &s->gamepad, s->packet);
        }
        Uint32 want = (Uint32)InterlockedCompareExchange(&g_sdlMotor[i], 0, 0);
        if (want != g_sdlRumbleSent[i] || (want && now - g_sdlRumbleSentAt[i] >= 500)) {
            g_sdl.rumbleGamepad(s->pad, (Uint16)(want & 0xffff), (Uint16)(want >> 16), want ? 1000 : 0);
            g_sdlRumbleSent[i] = want;
            g_sdlRumbleSentAt[i] = now;
        }
    }
}

static void sdlPumpEvents() {
    if (!g_sdlActive) return;
    SDL_Event ev;
    int n = 0;
    while (g_sdl.pollEvent(&ev) && n++ < 512) { }
    static ULONGLONG lastPad;
    ULONGLONG now = GetTickCount64();
    if (!lastPad || now - lastPad >= 2) {
        lastPad = now;
        sdlPadsRefresh(now);
    }
}

extern "C" void mad2_uwp_pump_events(void) {
    auto d3dPump = __atomic_load_n(&g_d3dPump, __ATOMIC_ACQUIRE);
    if (d3dPump) d3dPump();
    if (g_sdlActive) { sdlPumpEvents(); return; }
    if (!g_dispatcher) return;
    typedef HRESULT (STDMETHODCALLTYPE *FnProcess)(void *, int);
    ((FnProcess)vt(g_dispatcher)[7])(g_dispatcher, 3 /* ProcessAllIfPresent */);
}

extern "C" DWORD __cdecl mad2_uwp_xinput_get_state(DWORD index, XINPUT_STATE *state) {
    if (index >= 4) return ERROR_DEVICE_NOT_CONNECTED;
    if (!state) return ERROR_BAD_ARGUMENTS;
    if (!mad2_uwp_sdl_active()) return XInputGetState(index, state);
    XINPUT_STATE xs;
    memset(&xs, 0, sizeof xs);
    if (!sdlPadRead((int)index, &xs)) return ERROR_DEVICE_NOT_CONNECTED;
    *state = xs;
    return ERROR_SUCCESS;
}

extern "C" DWORD __cdecl mad2_uwp_xinput_set_state(DWORD index, XINPUT_VIBRATION *vib) {
    if (index >= 4) return ERROR_DEVICE_NOT_CONNECTED;
    if (!vib) return ERROR_BAD_ARGUMENTS;
    if (!mad2_uwp_sdl_active()) return XInputSetState(index, vib);
    Uint32 packed = ((Uint32)vib->wRightMotorSpeed << 16) | (Uint32)vib->wLeftMotorSpeed;
    InterlockedExchange(&g_sdlMotor[index], (LONG)packed);
    return ERROR_SUCCESS;
}

static int sdlMain(int argc, char **argv) {
    (void)argc; (void)argv;
    g_sdlMainRan = true;
    logLine("SDL3 view Run: start");
    if (!g_sdl.init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "mad2-uwp: SDL3 video/gamepad init failed: %s\n", g_sdl.getError ? g_sdl.getError() : "?"); fflush(stderr);
        g_exit_code = 1; return 1;
    }
    if (!g_sdl.initSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "mad2-uwp: SDL3 audio init failed: %s (game continues without sound)\n", g_sdl.getError ? g_sdl.getError() : "?"); fflush(stderr);
    }
    g_sdlWindow = g_sdl.createWindow("Madagascar 2 Recomp", 0, 0, SDL_WINDOW_FULLSCREEN);
    if (!g_sdlWindow) {
        fprintf(stderr, "mad2-uwp: SDL3 CreateWindow failed: %s\n", g_sdl.getError ? g_sdl.getError() : "?"); fflush(stderr);
        g_exit_code = 1; return 1;
    }
    SDL_PropertiesID props = g_sdl.getWindowProperties(g_sdlWindow);
    void *cw = props ? g_sdl.getPointerProperty(props, "SDL.window.winrt.window", NULL) : NULL;
    if (!cw) {
        logLine("SDL3 window has no WinRT CoreWindow");
        g_exit_code = 1; return 1;
    }
    adoptCoreWindow(cw);
    readCoreWindowBounds();
    fprintf(stderr, "mad2-uwp: SDL3 CoreWindow %p %dx%d\n", g_coreWindow, g_boundsW, g_boundsH); fflush(stderr);
    if (!initRendererForCoreWindow()) {
        OutputDebugStringA("mad2-uwp: window or renderer setup failed; check LocalState/mad2-uwp-log.txt");
        g_exit_code = 1; return 1;
    }
    if (!g_log_ready) {
        // Leave the red error screen visible long enough to be reported.
        ULONGLONG end = GetTickCount64() + 10000;
        while (GetTickCount64() < end) { mad2_uwp_pump_events(); Sleep(10); }
        g_exit_code = 1; return 1;
    }
    if (!mad2_uwp_env_defaults()) { g_exit_code = 1; return 1; }
    mad2_uwp_sound_init();
    logLine("entering game runtime");
    g_exit_code = mad2_game_main();
    fprintf(stderr, "mad2-uwp: game runtime returned %d\n", g_exit_code); fflush(stderr);
    logLine("SDL3 view Run: end");
    return g_exit_code;
}

static bool setupWindow() {
    if (!g_coreWindow) { logLine("no CoreWindow in SetWindow"); return false; }
    readCoreWindowBounds();
    HRESULT hd = ((FnGet)vt(g_coreWindow)[9])(g_coreWindow, &g_dispatcher);
    fprintf(stderr, "mad2-uwp: dispatcher hr=0x%08x ptr=%p\n", (unsigned)hd, g_dispatcher); fflush(stderr);
    if (FAILED(hd) || !g_dispatcher) return false;
    typedef HRESULT (STDMETHODCALLTYPE *FnActivate)(void *);
    HRESULT ha = ((FnActivate)vt(g_coreWindow)[18])(g_coreWindow);
    fprintf(stderr, "mad2-uwp: CoreWindow Activate hr=0x%08x\n", (unsigned)ha); fflush(stderr);
    if (FAILED(ha)) return false;
    return initRendererForCoreWindow();
}

static void appRun() {
    logLine("view Run: start");
    if (!setupWindow()) {
        OutputDebugStringA("mad2-uwp: window or renderer setup failed; check LocalState/mad2-uwp-log.txt");
        return;
    }
    if (!g_log_ready) {
        // Leave the red error screen visible long enough to be reported.
        ULONGLONG end = GetTickCount64() + 10000;
        while (GetTickCount64() < end) { mad2_uwp_pump_events(); Sleep(10); }
        return;
    }
    if (!mad2_uwp_env_defaults()) return;
    mad2_uwp_sound_init();
    logLine("entering game runtime");
    g_exit_code = mad2_game_main();
    fprintf(stderr, "mad2-uwp: game runtime returned %d\n", g_exit_code); fflush(stderr);
    logLine("view Run: end");
}

// WinRT delegates implement IUnknown plus Invoke. These two live for the whole app.
struct LifecycleHandler {
    struct Vtbl {
        HRESULT (STDMETHODCALLTYPE *query)(LifecycleHandler *, REFIID, void **);
        ULONG (STDMETHODCALLTYPE *addRef)(LifecycleHandler *);
        ULONG (STDMETHODCALLTYPE *release)(LifecycleHandler *);
        HRESULT (STDMETHODCALLTYPE *invoke)(LifecycleHandler *, void *, void *);
    };
    const Vtbl *lpVtbl;
    const GUID *iid;
    bool suspend;
    LONG refs;
};
static ULONG STDMETHODCALLTYPE lifecycle_addref(LifecycleHandler *self) { return InterlockedIncrement(&self->refs); }
static ULONG STDMETHODCALLTYPE lifecycle_release(LifecycleHandler *self) { return InterlockedDecrement(&self->refs); }
static HRESULT STDMETHODCALLTYPE lifecycle_query(LifecycleHandler *self, REFIID iid, void **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, *self->iid) && !IsEqualGUID(iid, IID_IUnknown_local)) return E_NOINTERFACE;
    *out = self;
    lifecycle_addref(self);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lifecycle_invoke(LifecycleHandler *self, void *, void *) {
    logLine(self->suspend ? "suspending" : "resuming");
    auto fn = __atomic_load_n(&g_d3dSuspend, __ATOMIC_ACQUIRE);
    if (fn) fn(self->suspend);
    mad2_uwp_sound_suspend(self->suspend);
    return S_OK;
}
static const LifecycleHandler::Vtbl kLifecycleVtbl = {
    lifecycle_query, lifecycle_addref, lifecycle_release, lifecycle_invoke
};
static LifecycleHandler g_suspend = {&kLifecycleVtbl, &IID_SuspendingHandler, true, 1};
static LifecycleHandler g_resume = {&kLifecycleVtbl, &IID_ResumingHandler, false, 1};

static HRESULT STDMETHODCALLTYPE app_qi(void *self, REFIID riid, void **ppv);
static ULONG STDMETHODCALLTYPE app_addref(void *self);
static ULONG STDMETHODCALLTYPE app_release(void *self);
static HRESULT STDMETHODCALLTYPE app_getiids(void *self, ULONG *n, IID **iids);
static HRESULT STDMETHODCALLTYPE app_getclass(void *self, HSTRING *name);
static HRESULT STDMETHODCALLTYPE app_gettrust(void *self, TrustLevel *level);
static HRESULT STDMETHODCALLTYPE app_createview(void *self, void **view);
static HRESULT STDMETHODCALLTYPE app_initialize(void *self, void *view);
static HRESULT STDMETHODCALLTYPE app_setwindow(void *self, void *window);
static HRESULT STDMETHODCALLTYPE app_load(void *self, HSTRING entry);
static HRESULT STDMETHODCALLTYPE app_run(void *self);
static HRESULT STDMETHODCALLTYPE app_uninitialize(void *self);

static void *kSourceVtbl[7] = {
    (void *)app_qi, (void *)app_addref, (void *)app_release, (void *)app_getiids,
    (void *)app_getclass, (void *)app_gettrust, (void *)app_createview
};
static void *kViewVtbl[11] = {
    (void *)app_qi, (void *)app_addref, (void *)app_release, (void *)app_getiids,
    (void *)app_getclass, (void *)app_gettrust, (void *)app_initialize,
    (void *)app_setwindow, (void *)app_load, (void *)app_run, (void *)app_uninitialize
};
static App *ownerOf(void *self) { return ((AppSource *)self)->owner; }
static HRESULT STDMETHODCALLTYPE app_qi(void *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    App *a = ownerOf(self);
    if (IsEqualGUID(riid, IID_IUnknown_local) || IsEqualGUID(riid, IID_IInspectable_local)) { *ppv = self; app_addref(self); return S_OK; }
    if (IsEqualGUID(riid, IID_IFrameworkViewSource)) { *ppv = &a->src; app_addref(self); return S_OK; }
    if (IsEqualGUID(riid, IID_IFrameworkView)) { *ppv = &a->view; app_addref(self); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE app_addref(void *self) { App *a = ownerOf(self); return (ULONG)InterlockedIncrement(&a->ref); }
static ULONG STDMETHODCALLTYPE app_release(void *self) { App *a = ownerOf(self); return (ULONG)InterlockedDecrement(&a->ref); }
static HRESULT STDMETHODCALLTYPE app_getiids(void *, ULONG *n, IID **iids) { if (n) *n = 0; if (iids) *iids = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE app_getclass(void *, HSTRING *name) { if (name) *name = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE app_gettrust(void *, TrustLevel *level) { if (level) *level = BaseTrust; return S_OK; }
static HRESULT STDMETHODCALLTYPE app_createview(void *self, void **view) {
    if (!view) return E_POINTER;
    App *a = ownerOf(self); app_addref(&a->src); *view = &a->view; return S_OK;
}
static HRESULT STDMETHODCALLTYPE app_initialize(void *, void *) { logLine("view Initialize"); return S_OK; }
static HRESULT STDMETHODCALLTYPE app_setwindow(void *, void *window) {
    if (window) ((FnRelease)vt(window)[1])(window); // IUnknown::AddRef
    rel(g_coreWindow);
    g_coreWindow = window;
    fprintf(stderr, "mad2-uwp: SetWindow %p\n", window); fflush(stderr);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE app_load(void *, HSTRING) { logLine("view Load"); return S_OK; }
static HRESULT STDMETHODCALLTYPE app_run(void *) { appRun(); return S_OK; }
static HRESULT STDMETHODCALLTYPE app_uninitialize(void *) {
    rel(g_dispatcher);
    g_dispatcher = NULL;
    rel(g_coreWindow);
    g_coreWindow = NULL;
    logLine("view Uninitialize");
    return S_OK;
}

int main() {
    HRESULT ri = RoInitialize(RO_INIT_MULTITHREADED);
    g_log_ready = mad2_uwp_log_init() != 0;
    if (!g_log_ready) OutputDebugStringA("mad2-uwp: could not open LocalState/mad2-uwp-log.txt");
    fprintf(stderr, "\nmad2-uwp: start (RoInitialize=0x%08x)\n", (unsigned)ri);
    fflush(stderr);
    void *ca = activate(L"Windows.ApplicationModel.Core.CoreApplication", IID_ICoreApplication);
    if (!ca) { logLine("FATAL: CoreApplication activation failed"); return 3; }
    typedef HRESULT (STDMETHODCALLTYPE *FnAddHandler)(void *, LifecycleHandler *, INT64 *);
    typedef HRESULT (STDMETHODCALLTYPE *FnRemoveHandler)(void *, INT64);
    INT64 suspendToken = 0, resumeToken = 0;
    HRESULT suspendResult = ((FnAddHandler)vt(ca)[7])(ca, &g_suspend, &suspendToken);
    HRESULT resumeResult = ((FnAddHandler)vt(ca)[9])(ca, &g_resume, &resumeToken);
    if (FAILED(suspendResult) || FAILED(resumeResult)) {
        fprintf(stderr, "mad2-uwp: lifecycle callbacks unavailable (suspend=%08x resume=%08x)\n",
                (unsigned)suspendResult, (unsigned)resumeResult);
    }
    if (sdlBackendRequested()) {
        fprintf(stderr, "mad2-uwp: backend requested: SDL3\n"); fflush(stderr);
        if (loadSdlApi()) {
            __atomic_store_n(&g_sdlActive, 1, __ATOMIC_RELEASE);
            fprintf(stderr, "mad2-uwp: using SDL3 backend (SDL3.dll)\n"); fflush(stderr);
            int sr = g_sdl.runApp(0, NULL, reinterpret_cast<SdlMainFunc>(&sdlMain), NULL);
            if (g_sdlMainRan) {
                fprintf(stderr, "mad2-uwp: SDL3 RunApp returned %d\n", sr); fflush(stderr);
                if (SUCCEEDED(suspendResult)) ((FnRemoveHandler)vt(ca)[8])(ca, suspendToken);
                if (SUCCEEDED(resumeResult)) ((FnRemoveHandler)vt(ca)[10])(ca, resumeToken);
                rel(ca);
                logLine("exit");
                if (SUCCEEDED(ri)) RoUninitialize();
                return g_exit_code;
            }
            fprintf(stderr, "mad2-uwp: SDL3 RunApp did not start the game (%d): %s\n", sr,
                    g_sdl.getError ? g_sdl.getError() : "?"); fflush(stderr);
            __atomic_store_n(&g_sdlActive, 0, __ATOMIC_RELEASE);
        } else {
            fprintf(stderr, "mad2-uwp: SDL3 backend unavailable; using built-in backend\n"); fflush(stderr);
        }
    } else {
        fprintf(stderr, "mad2-uwp: backend: built-in\n"); fflush(stderr);
    }
    ZeroMemory(&g_app, sizeof g_app);
    g_app.src.lpVtbl = kSourceVtbl; g_app.src.owner = &g_app;
    g_app.view.lpVtbl = kViewVtbl; g_app.view.owner = &g_app;
    g_app.ref = 1;
    typedef HRESULT (STDMETHODCALLTYPE *FnRun)(void *, void *);
    HRESULT rr = ((FnRun)vt(ca)[13])(ca, &g_app.src);
    fprintf(stderr, "mad2-uwp: CoreApplication::Run hr=0x%08x\n", (unsigned)rr); fflush(stderr);
    if (SUCCEEDED(suspendResult)) ((FnRemoveHandler)vt(ca)[8])(ca, suspendToken);
    if (SUCCEEDED(resumeResult)) ((FnRemoveHandler)vt(ca)[10])(ca, resumeToken);
    rel(ca);
    logLine("exit");
    if (SUCCEEDED(ri)) RoUninitialize();
    return FAILED(rr) ? 3 : g_exit_code;
}
