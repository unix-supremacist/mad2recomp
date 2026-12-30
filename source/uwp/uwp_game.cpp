// Mad2 recomp UWP app host: CoreWindow (IFrameworkView), LocalState log, and the
// bridge from the WinRT window to the runtime (u32 guest addresses) and to
// d3d9on11's UWP swap chain.  Built with the store import libraries only; the
// game itself is the translated runtime (linux_runtime64.c with MAD2_UWP).
//
// Like the probe app (uwp_test.cpp), WinRT is called through manual ABI tables
// because mingw-w64's C++/WinRT headers do not compile here.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <hstring.h>
#include <winstring.h>
#include <inspectable.h>
#include <roapi.h>
#include <stdio.h>
#include <string.h>

extern "C" int mad2_uwp_log_init(void);
extern "C" int mad2_uwp_env_defaults(void);
extern "C" int mad2_game_main(void);
extern "C" void mad2_uwp_sound_init(void);
extern "C" void mad2_uwp_sound_suspend(bool suspended);

typedef int (__cdecl *FnD3dInit)(void *coreWindow, int logFailed);
typedef void (__cdecl *FnD3dSuspend)(int suspended);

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
static bool g_log_ready;
static int g_exit_code = 1;

extern "C" void *mad2_uwp_core_window(void) { return g_coreWindow; }
extern "C" int mad2_uwp_window_bounds(int *w, int *h) {
    if (w) *w = g_boundsW > 0 ? g_boundsW : 1920;
    if (h) *h = g_boundsH > 0 ? g_boundsH : 1080;
    return g_boundsW > 0 && g_boundsH > 0;
}
extern "C" void mad2_uwp_pump_events(void) {
    if (!g_dispatcher) return;
    typedef HRESULT (STDMETHODCALLTYPE *FnProcess)(void *, int);
    ((FnProcess)vt(g_dispatcher)[7])(g_dispatcher, 3 /* ProcessAllIfPresent */);
}

static void logLine(const char *s) { fprintf(stderr, "mad2-uwp: %s\n", s); fflush(stderr); }

static bool setupWindow() {
    if (!g_coreWindow) { logLine("no CoreWindow in SetWindow"); return false; }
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
    HRESULT hd = ((FnGet)vt(g_coreWindow)[9])(g_coreWindow, &g_dispatcher);
    fprintf(stderr, "mad2-uwp: dispatcher hr=0x%08x ptr=%p\n", (unsigned)hd, g_dispatcher); fflush(stderr);
    if (FAILED(hd) || !g_dispatcher) return false;
    typedef HRESULT (STDMETHODCALLTYPE *FnActivate)(void *);
    HRESULT ha = ((FnActivate)vt(g_coreWindow)[18])(g_coreWindow);
    fprintf(stderr, "mad2-uwp: CoreWindow Activate hr=0x%08x\n", (unsigned)ha); fflush(stderr);
    if (FAILED(ha)) return false;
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
    fprintf(stderr, "mad2-uwp: d3d9on11 mad2_uwp_d3d_init -> %d\n", dr); fflush(stderr);
    return dr == 0;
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
    ZeroMemory(&g_app, sizeof g_app);
    g_app.src.lpVtbl = kSourceVtbl; g_app.src.owner = &g_app;
    g_app.view.lpVtbl = kViewVtbl; g_app.view.owner = &g_app;
    g_app.ref = 1;
    typedef HRESULT (STDMETHODCALLTYPE *FnAddHandler)(void *, LifecycleHandler *, INT64 *);
    typedef HRESULT (STDMETHODCALLTYPE *FnRemoveHandler)(void *, INT64);
    INT64 suspendToken = 0, resumeToken = 0;
    HRESULT suspendResult = ((FnAddHandler)vt(ca)[7])(ca, &g_suspend, &suspendToken);
    HRESULT resumeResult = ((FnAddHandler)vt(ca)[9])(ca, &g_resume, &resumeToken);
    if (FAILED(suspendResult) || FAILED(resumeResult)) {
        fprintf(stderr, "mad2-uwp: lifecycle callbacks unavailable (suspend=%08x resume=%08x)\n",
                (unsigned)suspendResult, (unsigned)resumeResult);
    }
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
