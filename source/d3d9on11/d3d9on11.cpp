/* Direct3D 9 on Direct3D 11: a library with the interface of d3d9.dll (Direct3DCreate9) that draws with Direct3D 11. The game's runtime loads it like DXVK (MAD2_DXVK_LIB); it knows nothing of the game.
 * Under it is Windows' own d3d11.dll or DXVK's. What the game and its runtime use is there; everything else says so in the log ("mad2-d3d11: not done: ...") instead of failing silently.
 *   MAD2_D3D11_LIB=file     which d3d11 library (its dxgi is taken from beside it)
 *   MAD2_D3D11_DUMP=dir     every shader program as HLSL text     MAD2_D3D11_DEBUG=1   Direct3D's own checks (needs Microsoft's debug layer) */
#ifndef _WIN32
#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#endif
#include <windows.h>
#include <d3d9.h>
#include <d3d11_1.h>
#include <dxgi1_5.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
#include "sm3_hlsl.h"
#include "compiler.h"
#define SAY(...) (fprintf(stderr, "mad2-d3d11: " __VA_ARGS__), fputc('\n', stderr))
#define NOT_DONE(...) do { static int said; if (!said++) SAY("not done: " __VA_ARGS__); } while (0)
template <class T> static void drop(T *&p) { if (p) p->Release(); p = nullptr; }
static constexpr UINT FCC(const char (&s)[5]) { return UINT(uint8_t(s[0])) | UINT(uint8_t(s[1])) << 8 | UINT(uint8_t(s[2])) << 16 | UINT(uint8_t(s[3])) << 24; }

/* ---- formats */
struct Fmt { UINT d3d9; DXGI_FORMAT tex, view, depth; uint8_t bytes /* a point, or a block of 4x4 */, block, fill /* channels there are, if the others have to be 1 */, conv; bool target; };
enum { CONV_NONE, CONV_L8, CONV_A8L8, CONV_L16, CONV_ARGB10 };
static const Fmt FORMATS[] = {
    { D3DFMT_A8R8G8B8, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 0, 0, true }, { D3DFMT_X8R8G8B8, DXGI_FORMAT_B8G8R8X8_UNORM, DXGI_FORMAT_B8G8R8X8_UNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 0, 0, true },
    { D3DFMT_R5G6B5, DXGI_FORMAT_B5G6R5_UNORM, DXGI_FORMAT_B5G6R5_UNORM, DXGI_FORMAT_UNKNOWN, 2, 0, 0, 0, false }, { D3DFMT_A1R5G5B5, DXGI_FORMAT_B5G5R5A1_UNORM, DXGI_FORMAT_B5G5R5A1_UNORM, DXGI_FORMAT_UNKNOWN, 2, 0, 0, 0, false },
    { D3DFMT_A4R4G4B4, DXGI_FORMAT_B4G4R4A4_UNORM, DXGI_FORMAT_B4G4R4A4_UNORM, DXGI_FORMAT_UNKNOWN, 2, 0, 0, 0, false }, { D3DFMT_A8, DXGI_FORMAT_A8_UNORM, DXGI_FORMAT_A8_UNORM, DXGI_FORMAT_UNKNOWN, 1, 0, 0, 0, false },
    { D3DFMT_A8B8G8R8, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 0, 0, true }, { D3DFMT_G16R16, DXGI_FORMAT_R16G16_UNORM, DXGI_FORMAT_R16G16_UNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 2, 0, true },
    { D3DFMT_A2B10G10R10, DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 0, 0, true }, { D3DFMT_A2R10G10B10, DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 0, CONV_ARGB10, true },
    { D3DFMT_A16B16G16R16, DXGI_FORMAT_R16G16B16A16_UNORM, DXGI_FORMAT_R16G16B16A16_UNORM, DXGI_FORMAT_UNKNOWN, 8, 0, 0, 0, true },
    { D3DFMT_L8, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_UNKNOWN, 1, 0, 0, CONV_L8, true }, { D3DFMT_A8L8, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_UNKNOWN, 2, 0, 0, CONV_A8L8, true },
    { D3DFMT_L16, DXGI_FORMAT_R16G16B16A16_UNORM, DXGI_FORMAT_R16G16B16A16_UNORM, DXGI_FORMAT_UNKNOWN, 2, 0, 0, CONV_L16, true }, { D3DFMT_V8U8, DXGI_FORMAT_R8G8_SNORM, DXGI_FORMAT_R8G8_SNORM, DXGI_FORMAT_UNKNOWN, 2, 0, 2, 0, false },
    { D3DFMT_Q8W8V8U8, DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 0, 0, false }, { D3DFMT_V16U16, DXGI_FORMAT_R16G16_SNORM, DXGI_FORMAT_R16G16_SNORM, DXGI_FORMAT_UNKNOWN, 4, 0, 2, 0, false },
    { FCC("DXT1"), DXGI_FORMAT_BC1_UNORM, DXGI_FORMAT_BC1_UNORM, DXGI_FORMAT_UNKNOWN, 8, 1, 0, 0, false }, { FCC("DXT2"), DXGI_FORMAT_BC2_UNORM, DXGI_FORMAT_BC2_UNORM, DXGI_FORMAT_UNKNOWN, 16, 1, 0, 0, false },
    { FCC("DXT3"), DXGI_FORMAT_BC2_UNORM, DXGI_FORMAT_BC2_UNORM, DXGI_FORMAT_UNKNOWN, 16, 1, 0, 0, false }, { FCC("DXT4"), DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_UNKNOWN, 16, 1, 0, 0, false },
    { FCC("DXT5"), DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_UNKNOWN, 16, 1, 0, 0, false },
    { D3DFMT_R16F, DXGI_FORMAT_R16_FLOAT, DXGI_FORMAT_R16_FLOAT, DXGI_FORMAT_UNKNOWN, 2, 0, 1, 0, true }, { D3DFMT_G16R16F, DXGI_FORMAT_R16G16_FLOAT, DXGI_FORMAT_R16G16_FLOAT, DXGI_FORMAT_UNKNOWN, 4, 0, 2, 0, true },
    { D3DFMT_A16B16G16R16F, DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_UNKNOWN, 8, 0, 0, 0, true }, { D3DFMT_R32F, DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_UNKNOWN, 4, 0, 1, 0, true },
    { D3DFMT_G32R32F, DXGI_FORMAT_R32G32_FLOAT, DXGI_FORMAT_R32G32_FLOAT, DXGI_FORMAT_UNKNOWN, 8, 0, 2, 0, true }, { D3DFMT_A32B32G32R32F, DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_UNKNOWN, 16, 0, 0, 0, true },
    { D3DFMT_D24S8, DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_R24_UNORM_X8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT, 4, 0, 0, 0, false }, { D3DFMT_D24X8, DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_R24_UNORM_X8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT, 4, 0, 0, 0, false },
    { FCC("INTZ"), DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_R24_UNORM_X8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT, 4, 0, 0, 0, false }, { D3DFMT_D16, DXGI_FORMAT_R16_TYPELESS, DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_D16_UNORM, 2, 0, 0, 0, false },
    { D3DFMT_D32F_LOCKABLE, DXGI_FORMAT_R32_TYPELESS, DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_D32_FLOAT, 4, 0, 0, 0, false } };
static const Fmt *format_of(UINT f) { for (const Fmt &x : FORMATS) if (x.d3d9 == f) return &x; return nullptr; }

/* ---- Direct3D 11 */
static ID3D11Device *dev; static ID3D11DeviceContext *ctx; static ID3D11DeviceContext1 *ctx1; static IDXGIFactory1 *factory; static IDXGIAdapter1 *adapter;
static bool g_device_lost; static HRESULT g_lost_reason = S_OK; static unsigned g_d3d_gen = 1;
/* Most Direct3D calls come from the game's one thread, thousands a frame. A recursive lock that is one atomic load and a counter on its
 * own thread (no library call), and only yields to another thread when one really holds it. */
struct RecursiveLock {
    std::atomic<uintptr_t> owner{0}; unsigned depth = 0;
    static uintptr_t me() {
#ifdef _WIN32
        return uintptr_t(GetCurrentThreadId());
#else
        return uintptr_t(pthread_self());
#endif
    }
    void lock() {
        const uintptr_t t = me(); if (owner.load(std::memory_order_relaxed) == t) { depth++; return; }
        uintptr_t z = 0; int n = 0;
        while (!owner.compare_exchange_weak(z, t, std::memory_order_acquire, std::memory_order_relaxed)) {
            z = 0;
#ifdef _WIN32
            if (++n > 80) { SwitchToThread(); n = 0; }
#else
            if (++n > 80) { sched_yield(); n = 0; }
#endif
        }
        depth = 1;
    }
    void unlock() { if (--depth) return; owner.store(0, std::memory_order_release); }
    unsigned release_all() { unsigned d = depth; depth = 0; owner.store(0, std::memory_order_release); return d; }
    void acquire_all(unsigned d) { if (!d) return; lock(); if (d > 1) depth = d; }
};
static RecursiveLock big_lock;
struct LockHold { RecursiveLock &l; explicit LockHold(RecursiveLock &m) : l(m) { l.lock(); } ~LockHold() { l.unlock(); } };
#define LOCK LockHold hold(big_lock)
struct Image; struct AnyTexture; struct Data; struct Program; struct Query; class Device;
template <class T> struct Registry {
    std::vector<T *> v;
    void add(T *p) { v.push_back(p); }
    void remove(T *p) { for (size_t i = 0; i < v.size(); i++) if (v[i] == p) { v[i] = v.back(); v.pop_back(); return; } }
};
static Registry<Image> g_images; static Registry<AnyTexture> g_anytextures; static Registry<Data> g_datas;
static Registry<Program> g_programs; static Registry<Query> g_queries; static Registry<Device> g_devices;
static bool test_device_loss_due(); static void mark_device_lost(HRESULT hr); static void release11(); static void device_reset_extra_teardown();
#ifdef MAD2_UWP
static void *g_uwp_window; static int make_uwp_swap(void *coreWindow, int logFailed);
#endif
static std::string own_folder() {
#if defined(_WIN32) && defined(MAD2_UWP)
    char b[MAX_PATH] = ""; UINT n = GetModuleFileNameA(NULL, b, MAX_PATH); std::string s(b, n); return s.substr(0, s.find_last_of("\\/") + 1);
#elif defined(_WIN32)
    HMODULE m = nullptr; char b[MAX_PATH] = ""; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(&own_folder), &m); GetModuleFileNameA(m, b, MAX_PATH); std::string s = b; return s.substr(0, s.find_last_of("\\/") + 1);
#else
    Dl_info i; if (!dladdr(reinterpret_cast<void *>(&own_folder), &i) || !i.dli_fname) return ""; std::string s = i.dli_fname; size_t p = s.rfind('/'); return p == std::string::npos ? "" : s.substr(0, p + 1);
#endif
}
#ifdef MAD2_UWP
static IDXGISwapChain1 *g_uwp_swap;
static volatile LONG g_uwp_suspended;
static std::atomic<int> g_uwp_ui_req{0};     /* 0 idle, 1 requested, 2 done */
static int g_uwp_ui_rc;
static bool start11() {
    if (dev) return true;
    /* the same call that worked in the probe app on the Xbox: hardware device, level 11_0 */
    static const D3D_FEATURE_LEVEL L[] = { D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, L, 1, D3D11_SDK_VERSION, &dev, &got, &ctx);
    if (FAILED(hr)) { SAY("D3D11CreateDevice: %08x", unsigned(hr)); return false; }
    ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void **>(&ctx1));
    SAY("Direct3D 11, level %x.%x", got >> 12, got >> 8 & 15);
    return true;
}
#else
static bool start11() {
    if (dev) return true; typedef HRESULT (WINAPI *Factory)(REFIID, void **); Factory cf = nullptr; PFN_D3D11_CREATE_DEVICE cd = nullptr; const char *lib = getenv("MAD2_D3D11_LIB");
#ifdef _WIN32
    HMODULE g = nullptr, d; if (lib && *lib) { char full[MAX_PATH]; if (!GetFullPathNameA(lib, MAX_PATH, full, nullptr)) return false; std::string s = full, f = s.substr(0, s.find_last_of("\\/") + 1); g = LoadLibraryA((f + "dxgi.dll").c_str()); if (!g) SAY("no dxgi.dll beside %s", full); d = LoadLibraryA(full); }
    else { char sys[MAX_PATH]; GetSystemDirectoryA(sys, MAX_PATH); g = LoadLibraryA((std::string(sys) + "\\dxgi.dll").c_str()); d = LoadLibraryA((std::string(sys) + "\\d3d11.dll").c_str()); }
    for (HMODULE m : { g, d }) { char b[MAX_PATH] = "none"; if (m) GetModuleFileNameA(m, b, MAX_PATH); SAY("library %s", b); } if (!g || !d) return false;
    cf = reinterpret_cast<Factory>(reinterpret_cast<void *>(GetProcAddress(g, "CreateDXGIFactory1"))); cd = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(reinterpret_cast<void *>(GetProcAddress(d, "D3D11CreateDevice")));
#else
    std::string s = lib && *lib ? lib : own_folder() + "libdxvk_d3d11.so.0", f = s.substr(0, s.rfind('/') + 1); void *g = dlopen((f + "libdxvk_dxgi.so.0").c_str(), RTLD_NOW | RTLD_GLOBAL), *d = g ? dlopen(s.c_str(), RTLD_NOW | RTLD_GLOBAL) : nullptr; if (!d) { SAY("%s", dlerror()); return false; }
    cf = reinterpret_cast<Factory>(dlsym(g, "CreateDXGIFactory1")); cd = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(dlsym(d, "D3D11CreateDevice"));
#endif
    if (!cf || !cd || FAILED(cf(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory)))) { SAY("no DXGI"); return false; }
    IDXGIAdapter1 *a = nullptr; for (UINT i = 0; !adapter && factory->EnumAdapters1(i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 ad; a->GetDesc1(&ad); if (ad.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) a->Release(); else adapter = a; }
    static const D3D_FEATURE_LEVEL L[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 }; D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_10_1; const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | (getenv("MAD2_D3D11_DEBUG") ? D3D11_CREATE_DEVICE_DEBUG : 0);
    HRESULT hr = E_FAIL; for (int from = 0; from < 2 && FAILED(hr); from++) hr = cd(adapter, adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, L + from, UINT(3 - from), D3D11_SDK_VERSION, &dev, &got, &ctx);
    if (FAILED(hr)) { SAY("D3D11CreateDevice: %08x", unsigned(hr)); return false; } ctx->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void **>(&ctx1)); SAY("Direct3D 11, level %x.%x", got >> 12, got >> 8 & 15); return true;
}
#endif
/* Release the Direct3D 11 objects themselves. Live wrappers are released first (device.h, teardown_devices). */
static void release11() {
#ifdef MAD2_UWP
    drop(g_uwp_swap);
#endif
    drop(ctx1); drop(ctx); drop(dev); drop(factory); drop(adapter);
}
static void mark_device_lost(HRESULT hr) {
    if (g_device_lost) return;
    g_device_lost = true;
    HRESULT reason = dev ? dev->GetDeviceRemovedReason() : S_OK;
    if (FAILED(reason)) hr = reason;
    g_lost_reason = hr;
    SAY("device lost (%08x%s)", unsigned(hr),
        hr == DXGI_ERROR_DEVICE_REMOVED ? ", the graphics driver stopped" :
        hr == DXGI_ERROR_DEVICE_RESET ? ", the graphics driver reset" :
        hr == DXGI_ERROR_DEVICE_HUNG ? ", the graphics driver hung" : "");
}
/* MAD2_D3D11_TEST_LOST=N: report the device lost at the Nth Present, to exercise the recovery path without a real GPU reset. */
static bool test_device_loss_due() {
    static unsigned long at = 0, seen = 0; static int parsed = 0;
    if (!parsed) { parsed = 1; const char *e = getenv("MAD2_D3D11_TEST_LOST"); if (e && *e) at = strtoul(e, nullptr, 10); }
    if (!at) return false;
    if (++seen == at) { SAY("test device loss at Present %lu", at); return true; }
    return false;
}

static bool lod_changed;      /* a texture that may be in a slot got another first level */
/* ---- one picture in memory: a texture with all its levels, or a surface */
struct Image {
    const Fmt *f = nullptr; UINT w = 0, h = 0, d = 1, levels = 1, layers = 1, samples = 1, quality = 0; DWORD usage = 0; D3DPOOL pool = D3DPOOL_DEFAULT; int kind = 2; bool gpu = false, mips = false;
    ID3D11Resource *res = nullptr; ID3D11ShaderResourceView *srv = nullptr; std::vector<ID3D11RenderTargetView *> rtv; std::vector<ID3D11DepthStencilView *> dsv, dsv_read;
    struct Sub { uint8_t *mem = nullptr; int locks = 0; bool filled = false; D3D11_BOX box; DWORD flags; bool locked = false; }; std::vector<Sub> sub;
    UINT lw(UINT l) const { return std::max(1u, w >> l); } UINT lh(UINT l) const { return std::max(1u, h >> l); } UINT ld(UINT l) const { return std::max(1u, d >> l); }
    UINT pitch(UINT l) const { return f->block ? (lw(l) + 3) / 4 * f->bytes : (lw(l) * f->bytes + 3) & ~3u; } UINT rows(UINT l) const { return f->block ? (lh(l) + 3) / 4 : lh(l); } UINT slice(UINT l) const { return pitch(l) * rows(l); }
    bool depth() const { return f->depth != DXGI_FORMAT_UNKNOWN; }
    Image() { g_images.add(this); }
    ~Image() { g_images.remove(this); release_gpu(); for (Sub &s : sub) free(s.mem); }
    void release_gpu() {
        for (auto *v : rtv) if (v) v->Release(); rtv.clear();
        for (auto *v : dsv) if (v) v->Release(); dsv.clear();
        for (auto *v : dsv_read) if (v) v->Release(); dsv_read.clear();
        drop(srv); drop(res);
    }
    HRESULT make() {
        if (!levels) { UINT m = std::max(w, std::max(h, d)); for (levels = 1; m > 1; m >>= 1) levels++; } sub.resize(size_t(levels) * layers); gpu = pool == D3DPOOL_DEFAULT || pool == D3DPOOL_MANAGED; if (!gpu) return D3D_OK;
        mips = (usage & D3DUSAGE_AUTOGENMIPMAP) && f->target; UINT bind = 0; if (usage & D3DUSAGE_DEPTHSTENCIL) bind |= D3D11_BIND_DEPTH_STENCIL; if (((usage & D3DUSAGE_RENDERTARGET) || mips) && !depth()) bind |= D3D11_BIND_RENDER_TARGET; if (samples == 1 || !depth()) bind |= D3D11_BIND_SHADER_RESOURCE; if (mips && levels == 1) { UINT m = std::max(w, h); for (; m > 1; m >>= 1) levels++; sub.resize(size_t(levels) * layers); }
        HRESULT hr;
        if (kind == 4) { D3D11_TEXTURE3D_DESC t = { w, h, d, levels, f->tex, D3D11_USAGE_DEFAULT, bind, 0, 0 }; ID3D11Texture3D *x = nullptr; hr = dev->CreateTexture3D(&t, nullptr, &x); res = x; }
        else { D3D11_TEXTURE2D_DESC t = { w, h, levels, layers, f->tex, { samples, quality }, D3D11_USAGE_DEFAULT, bind, 0, UINT((kind == 3 ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0) | (mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0)) }; ID3D11Texture2D *x = nullptr; hr = dev->CreateTexture2D(&t, nullptr, &x); res = x; }
        if (FAILED(hr)) { SAY("texture %ux%ux%u, format %u (%x), %u levels, usage %x, %u samples: %08x", w, h, d, unsigned(f->tex), f->d3d9, levels, unsigned(usage), samples, unsigned(hr)); return D3DERR_INVALIDCALL; } return D3D_OK;
    }
    HRESULT rebuild() {
        release_gpu();
        HRESULT hr = make();
        if (FAILED(hr) || !res) return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        if (gpu && !depth() && !(usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL))) {
            for (UINT s = 0; s < sub.size(); s++) if (sub[s].mem) upload(s, full(s % levels));
            if (mips && view()) ctx->GenerateMips(srv);
        }
        return D3D_OK;
    }
    ID3D11ShaderResourceView *view() {
        if (srv || !res) return srv; D3D11_SHADER_RESOURCE_VIEW_DESC v = {}; v.Format = f->view;
        if (kind == 3) { v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE; v.TextureCube.MipLevels = levels; } else if (kind == 4) { v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D; v.Texture3D.MipLevels = levels; } else if (samples > 1) v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DMS; else { v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; v.Texture2D.MipLevels = levels; }
        if (FAILED(dev->CreateShaderResourceView(res, &v, &srv))) SAY("no view of a texture (%x)", f->d3d9); return srv;
    }
    ID3D11RenderTargetView *target(UINT s) {
        if (!res || depth()) return nullptr; if (rtv.size() < sub.size()) rtv.resize(sub.size()); if (rtv[s]) return rtv[s]; D3D11_RENDER_TARGET_VIEW_DESC v = {}; v.Format = f->view; const UINT l = s % levels, a = s / levels;
        if (kind == 3) { v.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY; v.Texture2DArray = { l, a, 1 }; } else if (samples > 1) v.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DMS; else { v.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; v.Texture2D.MipSlice = l; }
        if (FAILED(dev->CreateRenderTargetView(res, &v, &rtv[s]))) SAY("no target view (%x)", f->d3d9); return rtv[s];
    }
    ID3D11DepthStencilView *depth_view(UINT s, bool read) {
        if (!res || !depth()) return nullptr; auto &list = read ? dsv_read : dsv; if (list.size() < sub.size()) list.resize(sub.size()); if (list[s]) return list[s]; D3D11_DEPTH_STENCIL_VIEW_DESC v = {}; v.Format = f->depth; const UINT l = s % levels, a = s / levels;
        if (read) v.Flags = D3D11_DSV_READ_ONLY_DEPTH | (f->depth == DXGI_FORMAT_D24_UNORM_S8_UINT ? D3D11_DSV_READ_ONLY_STENCIL : 0);
        if (kind == 3) { v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY; v.Texture2DArray = { l, a, 1 }; } else if (samples > 1) v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMS; else { v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; v.Texture2D.MipSlice = l; }
        if (FAILED(dev->CreateDepthStencilView(res, &v, &list[s]))) SAY("no depth view (%x)", f->d3d9); return list[s];
    }
    uint8_t *memory(UINT s) { Sub &x = sub[s]; if (!x.mem) { const UINT l = s % levels; x.mem = static_cast<uint8_t *>(calloc(1, size_t(slice(l)) * ld(l) + 16)); } return x.mem; }
    /* what the card has, into our memory */
    HRESULT read_back(UINT s) {
        if (!res) return D3D_OK; const UINT l = s % levels; uint8_t *out = memory(s); if (kind == 4 || depth()) { NOT_DONE("reading a volume or depth texture back"); return D3D_OK; }
        ID3D11Texture2D *from = static_cast<ID3D11Texture2D *>(res), *one = nullptr, *st = nullptr; D3D11_TEXTURE2D_DESC t = { lw(l), lh(l), 1, 1, f->tex, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0 }; if (f->block) t.Width = (t.Width + 3) & ~3u, t.Height = (t.Height + 3) & ~3u; UINT fs = s;
        if (samples > 1) { if (FAILED(dev->CreateTexture2D(&t, nullptr, &one))) return D3DERR_INVALIDCALL; ctx->ResolveSubresource(one, 0, from, s, f->view); from = one; fs = 0; }
        t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; HRESULT hr = dev->CreateTexture2D(&t, nullptr, &st); if (SUCCEEDED(hr)) { ctx->CopySubresourceRegion(st, 0, 0, 0, 0, from, fs, nullptr); D3D11_MAPPED_SUBRESOURCE m;
            if (SUCCEEDED(hr = ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) { const UINT p = pitch(l); for (UINT y = 0; y < rows(l); y++) { const uint8_t *a = static_cast<uint8_t *>(m.pData) + size_t(m.RowPitch) * y; uint8_t *b = out + size_t(p) * y;
                switch (f->conv) { case CONV_L8: for (UINT x = 0; x < lw(l); x++) b[x] = a[4 * x + 2]; break; case CONV_A8L8: for (UINT x = 0; x < lw(l); x++) b[2 * x] = a[4 * x + 2], b[2 * x + 1] = a[4 * x + 3]; break; case CONV_L16: for (UINT x = 0; x < lw(l); x++) memcpy(b + 2 * x, a + 8 * x, 2); break;
                case CONV_ARGB10: for (UINT x = 0; x < lw(l); x++) { uint32_t v; memcpy(&v, a + 4 * x, 4); v = (v & 0xc00ffc00) | (v >> 20 & 1023) | (v & 1023) << 20; memcpy(b + 4 * x, &v, 4); } break; default: memcpy(b, a, std::min<UINT>(p, m.RowPitch)); } } ctx->Unmap(st, 0); } }
        if (st) st->Release(); if (one) one->Release(); return SUCCEEDED(hr) ? D3D_OK : D3DERR_INVALIDCALL;
    }
    void upload(UINT s, D3D11_BOX b) {
        if (!res) return; const UINT l = s % levels; const uint8_t *m = sub[s].mem; if (!m || samples > 1 || depth()) return; if (f->block) { b.left &= ~3u; b.top &= ~3u; b.right = std::min((b.right + 3) & ~3u, (lw(l) + 3) & ~3u); b.bottom = std::min((b.bottom + 3) & ~3u, (lh(l) + 3) & ~3u); } if (b.right <= b.left || b.bottom <= b.top) return;
        const UINT p = pitch(l), sl = slice(l); const uint8_t *a = m + size_t(sl) * b.front + size_t(p) * (f->block ? b.top / 4 : b.top) + size_t(f->bytes) * (f->block ? b.left / 4 : b.left); const bool whole = !b.left && !b.top && !b.front && b.right >= lw(l) && b.bottom >= lh(l) && b.back >= ld(l); sub[s].filled = true;
        if (!f->conv) { ctx->UpdateSubresource(res, s, whole ? nullptr : &b, a, p, sl); return; }
        const UINT n = b.right - b.left, r = b.bottom - b.top, z = b.back - b.front, q = f->conv == CONV_L16 ? 8 : 4; std::vector<uint8_t> t(size_t(n) * r * z * q);
        for (UINT k = 0; k < z; k++) for (UINT y = 0; y < r; y++) { const uint8_t *i = a + size_t(sl) * k + size_t(p) * y; uint8_t *o = t.data() + (size_t(k) * r + y) * n * q;
            for (UINT x = 0; x < n; x++, o += q) switch (f->conv) { case CONV_L8: o[0] = o[1] = o[2] = i[x]; o[3] = 255; break; case CONV_A8L8: o[0] = o[1] = o[2] = i[2 * x]; o[3] = i[2 * x + 1]; break; case CONV_L16: for (int c = 0; c < 3; c++) memcpy(o + 2 * c, i + 2 * x, 2); o[6] = o[7] = 255; break;
                default: { uint32_t v; memcpy(&v, i + 4 * x, 4); v = (v & 0xc00ffc00) | (v >> 20 & 1023) | (v & 1023) << 20; memcpy(o, &v, 4); } } }
        ctx->UpdateSubresource(res, s, whole ? nullptr : &b, t.data(), n * q, n * q * r);
    }
    D3D11_BOX full(UINT l) const { return { 0, 0, 0, lw(l), lh(l), ld(l) }; }
    HRESULT lock(UINT s, void **bits, INT *row, INT *sl, const D3D11_BOX *b, DWORD flags) {
        if (s >= sub.size()) return D3DERR_INVALIDCALL; Sub &x = sub[s]; const UINT l = s % levels; const bool had = x.mem != nullptr; if (!memory(s)) return E_OUTOFMEMORY;
        if (gpu && !(flags & D3DLOCK_DISCARD) && ((usage & D3DUSAGE_RENDERTARGET) || (!had && x.filled))) read_back(s);
        x.box = b ? *b : full(l); x.flags = flags; x.locked = true; x.locks++; *row = INT(pitch(l)); if (sl) *sl = INT(slice(l)); *bits = x.mem + size_t(slice(l)) * x.box.front + size_t(pitch(l)) * (f->block ? x.box.top / 4 : x.box.top) + size_t(f->bytes) * (f->block ? x.box.left / 4 : x.box.left); return D3D_OK;
    }
    HRESULT unlock(UINT s) {
        if (s >= sub.size() || !sub[s].locked) return D3DERR_INVALIDCALL; Sub &x = sub[s]; x.locked = false; if (!gpu) return D3D_OK; if (!(x.flags & D3DLOCK_READONLY)) { upload(s, x.box); if (mips && s % levels == 0) { if (view()) ctx->GenerateMips(srv); } }
        if (x.locks < 2 && !(usage & D3DUSAGE_DYNAMIC) && !depth() && pool != D3DPOOL_MANAGED) { free(x.mem); x.mem = nullptr; } return D3D_OK;      /* managed textures keep their CPU copy for device-loss restore; default-pool resources are volatile */
    }
};

/* ---- COM */
class Device; struct Surface;
template <class I> struct Object : I {
    ULONG pub = 1, priv = 0; Device *owner; explicit Object(Device *d) : owner(d) {} virtual ~Object() {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override { if (!out) return E_POINTER; if (id == __uuidof(IUnknown) || id == __uuidof(I) || other(id)) { this->AddRef(); *out = this; return S_OK; } *out = nullptr; return E_NOINTERFACE; }
    virtual bool other(REFIID) { return false; }
    ULONG STDMETHODCALLTYPE AddRef() override { return __atomic_add_fetch(&pub, 1, __ATOMIC_SEQ_CST); }
    ULONG STDMETHODCALLTYPE Release() override { LOCK; ULONG n = pub ? --pub : 0; if (!n && !priv) delete this; return n; }
    void keep() { priv++; } void let() { if (!--priv && !pub) delete this; }
};
template <class T> static void bind(T *&slot, T *v) { if (slot == v) return; if (v) v->keep(); if (slot) slot->let(); slot = v; }
#define GET_DEVICE HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9 **d) override;
#define PRIVATE_DATA HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void *, DWORD, DWORD) override { return D3D_OK; } HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void *, DWORD *) override { return D3DERR_NOTFOUND; } HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override { return D3D_OK; }
#define RESOURCE(T) GET_DEVICE PRIVATE_DATA DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return 0; } DWORD STDMETHODCALLTYPE GetPriority() override { return 0; } void STDMETHODCALLTYPE PreLoad() override {} D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return T; }

struct Surface final : Object<IDirect3DSurface9> {
    std::shared_ptr<Image> img; UINT s; IUnknown *box; void (*hold_box)(IUnknown *, bool);
    Surface(Device *d, std::shared_ptr<Image> i, UINT n, IUnknown *container, void (*h)(IUnknown *, bool)) : Object(d), img(std::move(i)), s(n), box(container), hold_box(h) { if (box) pub = 0; }
    bool other(REFIID id) override { return id == __uuidof(IDirect3DResource9); }
    ULONG STDMETHODCALLTYPE AddRef() override { return box ? box->AddRef() : Object::AddRef(); } ULONG STDMETHODCALLTYPE Release() override { return box ? box->Release() : Object::Release(); }
    void keep() { priv++; if (box) hold_box(box, true); } void let() { priv--; if (box) hold_box(box, false); else if (!priv && !pub) delete this; }
    UINT w() const { return img->lw(s % img->levels); } UINT h() const { return img->lh(s % img->levels); }
    RESOURCE(D3DRTYPE_SURFACE)
    HRESULT STDMETHODCALLTYPE GetContainer(REFIID id, void **o) override { if (box) return box->QueryInterface(id, o); return GetDevice(reinterpret_cast<IDirect3DDevice9 **>(o)); }
    HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC *d) override { *d = { D3DFORMAT(img->f->d3d9), D3DRTYPE_SURFACE, img->usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL | D3DUSAGE_DYNAMIC), img->pool, D3DMULTISAMPLE_TYPE(img->samples > 1 ? img->samples : 0), 0, w(), h() }; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT *o, const RECT *r, DWORD f) override { LOCK; D3D11_BOX b; if (r) b = { UINT(r->left), UINT(r->top), 0, UINT(r->right), UINT(r->bottom), 1 }; return img->lock(s, &o->pBits, &o->Pitch, nullptr, r ? &b : nullptr, f); }
    HRESULT STDMETHODCALLTYPE UnlockRect() override { LOCK; return img->unlock(s); }
    HRESULT STDMETHODCALLTYPE GetDC(HDC *) override { NOT_DONE("Surface::GetDC"); return D3DERR_INVALIDCALL; } HRESULT STDMETHODCALLTYPE ReleaseDC(HDC) override { return D3DERR_INVALIDCALL; }
};
struct AnyTexture { std::shared_ptr<Image> img; DWORD lod = 0; Image *image = nullptr; const Fmt *fmt = nullptr; ID3D11ShaderResourceView *srv = nullptr; UINT samples = 1; void setup_any() { image = img.get(); fmt = img->f; samples = img->samples; } virtual void keep_it() = 0; virtual void let_it() = 0; virtual IDirect3DBaseTexture9 *face() = 0; AnyTexture() { g_anytextures.add(this); } virtual ~AnyTexture() { g_anytextures.remove(this); } };
#define TEXTURE(I, T) RESOURCE(T) bool other(REFIID id) override { return id == __uuidof(IDirect3DResource9) || id == __uuidof(IDirect3DBaseTexture9); } void keep_it() override { keep(); } void let_it() override { let(); } IDirect3DBaseTexture9 *face() override { return this; } \
    DWORD STDMETHODCALLTYPE SetLOD(DWORD l) override { DWORD o = lod; lod = l; if (o != l) lod_changed = true; return o; } DWORD STDMETHODCALLTYPE GetLOD() override { return lod; } DWORD STDMETHODCALLTYPE GetLevelCount() override { return img->mips ? 1 : img->levels; } \
    HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE) override { return D3D_OK; } D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override { return D3DTEXF_LINEAR; } void STDMETHODCALLTYPE GenerateMipSubLevels() override { LOCK; if (img->mips && img->view()) ctx->GenerateMips(img->srv); }
struct Texture2 final : Object<IDirect3DTexture9>, AnyTexture {
    std::vector<Surface *> surf; Texture2(Device *d, std::shared_ptr<Image> i) : Object(d) { img = std::move(i); setup_any(); surf.resize(img->levels); } ~Texture2() override { for (auto *x : surf) delete x; }
    static void hold(IUnknown *u, bool on) { auto *t = static_cast<Texture2 *>(static_cast<IDirect3DTexture9 *>(u)); if (on) t->keep(); else t->let(); }
    Surface *at(UINT l) { if (!surf[l]) surf[l] = new Surface(owner, img, l, static_cast<IDirect3DTexture9 *>(this), hold); return surf[l]; }
    TEXTURE(IDirect3DTexture9, D3DRTYPE_TEXTURE)
    HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT l, D3DSURFACE_DESC *d) override { LOCK; if (l >= img->levels) return D3DERR_INVALIDCALL; HRESULT r = at(l)->GetDesc(d); d->Usage = img->usage; return r; }
    HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT l, IDirect3DSurface9 **o) override { LOCK; if (l >= img->levels) return D3DERR_INVALIDCALL; *o = at(l); (*o)->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE LockRect(UINT l, D3DLOCKED_RECT *o, const RECT *r, DWORD f) override { LOCK; if (l >= img->levels) return D3DERR_INVALIDCALL; return at(l)->LockRect(o, r, f); } HRESULT STDMETHODCALLTYPE UnlockRect(UINT l) override { LOCK; return img->unlock(l); }
    HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT *) override { return D3D_OK; }
};
struct TextureCube final : Object<IDirect3DCubeTexture9>, AnyTexture {
    std::vector<Surface *> surf; TextureCube(Device *d, std::shared_ptr<Image> i) : Object(d) { img = std::move(i); setup_any(); surf.resize(size_t(img->levels) * 6); } ~TextureCube() override { for (auto *x : surf) delete x; }
    static void hold(IUnknown *u, bool on) { auto *t = static_cast<TextureCube *>(static_cast<IDirect3DCubeTexture9 *>(u)); if (on) t->keep(); else t->let(); }
    Surface *at(UINT s) { if (!surf[s]) surf[s] = new Surface(owner, img, s, static_cast<IDirect3DCubeTexture9 *>(this), hold); return surf[s]; }
    TEXTURE(IDirect3DCubeTexture9, D3DRTYPE_CUBETEXTURE)
    HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT l, D3DSURFACE_DESC *d) override { LOCK; if (l >= img->levels) return D3DERR_INVALIDCALL; HRESULT r = at(l)->GetDesc(d); d->Usage = img->usage; return r; }
    HRESULT STDMETHODCALLTYPE GetCubeMapSurface(D3DCUBEMAP_FACES f, UINT l, IDirect3DSurface9 **o) override { LOCK; if (l >= img->levels || UINT(f) > 5) return D3DERR_INVALIDCALL; *o = at(UINT(f) * img->levels + l); (*o)->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE LockRect(D3DCUBEMAP_FACES f, UINT l, D3DLOCKED_RECT *o, const RECT *r, DWORD fl) override { LOCK; if (l >= img->levels || UINT(f) > 5) return D3DERR_INVALIDCALL; return at(UINT(f) * img->levels + l)->LockRect(o, r, fl); }
    HRESULT STDMETHODCALLTYPE UnlockRect(D3DCUBEMAP_FACES f, UINT l) override { LOCK; return img->unlock(UINT(f) * img->levels + l); } HRESULT STDMETHODCALLTYPE AddDirtyRect(D3DCUBEMAP_FACES, const RECT *) override { return D3D_OK; }
};
struct Texture3 final : Object<IDirect3DVolumeTexture9>, AnyTexture {
    Texture3(Device *d, std::shared_ptr<Image> i) : Object(d) { img = std::move(i); setup_any(); }
    TEXTURE(IDirect3DVolumeTexture9, D3DRTYPE_VOLUMETEXTURE)
    HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT l, D3DVOLUME_DESC *d) override { if (l >= img->levels) return D3DERR_INVALIDCALL; *d = { D3DFORMAT(img->f->d3d9), D3DRTYPE_VOLUME, img->usage, img->pool, img->lw(l), img->lh(l), img->ld(l) }; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetVolumeLevel(UINT, IDirect3DVolume9 **o) override { NOT_DONE("GetVolumeLevel"); *o = nullptr; return D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE LockBox(UINT l, D3DLOCKED_BOX *o, const D3DBOX *b, DWORD f) override { LOCK; if (l >= img->levels) return D3DERR_INVALIDCALL; D3D11_BOX x; if (b) x = { b->Left, b->Top, b->Front, b->Right, b->Bottom, b->Back }; return img->lock(l, &o->pBits, &o->RowPitch, &o->SlicePitch, b ? &x : nullptr, f); }
    HRESULT STDMETHODCALLTYPE UnlockBox(UINT l) override { LOCK; return img->unlock(l); } HRESULT STDMETHODCALLTYPE AddDirtyBox(const D3DBOX *) override { return D3D_OK; }
};
/* Every texture object has Object<...> as its first base and AnyTexture right after it, so the cast does not need the virtual GetType. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static_assert(__builtin_offsetof(Texture2, img) == sizeof(Object<IDirect3DBaseTexture9>) + __builtin_offsetof(AnyTexture, img), "texture layout");
static_assert(__builtin_offsetof(TextureCube, img) == sizeof(Object<IDirect3DBaseTexture9>) + __builtin_offsetof(AnyTexture, img), "cubemap layout");
static_assert(__builtin_offsetof(Texture3, img) == sizeof(Object<IDirect3DBaseTexture9>) + __builtin_offsetof(AnyTexture, img), "volume layout");
#pragma GCC diagnostic pop
static AnyTexture *any(IDirect3DBaseTexture9 *t) { if (!t) return nullptr; return reinterpret_cast<AnyTexture *>(reinterpret_cast<char *>(t) + sizeof(Object<IDirect3DBaseTexture9>)); }

/* vertices and indices: our copy and the card's */
struct Data {
    UINT size; DWORD usage; D3DPOOL pool; UINT bind; std::vector<uint8_t> mem; ID3D11Buffer *buf = nullptr; bool dynamic; UINT from = 0, to = 0; DWORD flags = 0; int locks = 0;
    Data(UINT n, DWORD u, D3DPOOL p, UINT b) : size(n), usage(u), pool(p), bind(b), mem(n + 16), dynamic(u & D3DUSAGE_DYNAMIC) { mem.resize((n + 15) & ~15u); g_datas.add(this); create(); }
    void create() {
        drop(buf);
        D3D11_BUFFER_DESC d = { UINT(mem.size()), dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT, bind, dynamic ? UINT(D3D11_CPU_ACCESS_WRITE) : 0u, 0, 0 };
        if (dynamic) {
            if (FAILED(dev->CreateBuffer(&d, nullptr, &buf))) { SAY("buffer of %u bytes", size); return; }
            D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(ctx->Map(buf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, mem.data(), mem.size()); ctx->Unmap(buf, 0); }
        } else {
            D3D11_SUBRESOURCE_DATA i = { mem.data(), 0, 0 };
            if (FAILED(dev->CreateBuffer(&d, &i, &buf))) SAY("buffer of %u bytes", size);
        }
    }
    void recreate() { create(); }
    ~Data() { g_datas.remove(this); drop(buf); }
    HRESULT lock(UINT off, UINT n, void **o, DWORD f) { LOCK; if (off > size) return D3DERR_INVALIDCALL; if (!n || off + n > size) n = size - off; if (!locks++) { from = off; to = off + n; flags = f; } else { from = std::min(from, off); to = std::max(to, off + n); if (!(f & D3DLOCK_NOOVERWRITE)) flags &= ~DWORD(D3DLOCK_NOOVERWRITE); flags &= f | ~DWORD(D3DLOCK_READONLY); } *o = mem.data() + off; return D3D_OK; }
    HRESULT unlock() {
        LOCK; if (!locks || --locks) return D3D_OK; if ((flags & D3DLOCK_READONLY) || !buf || to <= from) return D3D_OK;
        if (!dynamic) { D3D11_BOX b = { from, 0, 0, to, 1, 1 }; ctx->UpdateSubresource(buf, 0, &b, mem.data() + from, 0, 0); return D3D_OK; }
        D3D11_MAPPED_SUBRESOURCE m; const bool no = flags & D3DLOCK_NOOVERWRITE; if (FAILED(ctx->Map(buf, 0, no ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD, 0, &m))) return D3D_OK; const UINT a = no || (flags & D3DLOCK_DISCARD) ? from : 0, b = no || (flags & D3DLOCK_DISCARD) ? to : size; memcpy(static_cast<uint8_t *>(m.pData) + a, mem.data() + a, b - a); ctx->Unmap(buf, 0); return D3D_OK;
    }
};
struct VertexBuffer final : Object<IDirect3DVertexBuffer9> {
    Data d; DWORD fvf; VertexBuffer(Device *o, UINT n, DWORD u, DWORD v, D3DPOOL p) : Object(o), d(n, u, p, D3D11_BIND_VERTEX_BUFFER), fvf(v) {} RESOURCE(D3DRTYPE_VERTEXBUFFER) bool other(REFIID id) override { return id == __uuidof(IDirect3DResource9); }
    HRESULT STDMETHODCALLTYPE Lock(UINT o, UINT n, void **p, DWORD f) override { return d.lock(o, n, p, f); } HRESULT STDMETHODCALLTYPE Unlock() override { return d.unlock(); }
    HRESULT STDMETHODCALLTYPE GetDesc(D3DVERTEXBUFFER_DESC *o) override { *o = { D3DFMT_VERTEXDATA, D3DRTYPE_VERTEXBUFFER, d.usage, d.pool, d.size, fvf }; return D3D_OK; }
};
struct IndexBuffer final : Object<IDirect3DIndexBuffer9> {
    Data d; D3DFORMAT f; IndexBuffer(Device *o, UINT n, DWORD u, D3DFORMAT x, D3DPOOL p) : Object(o), d(n, u, p, D3D11_BIND_INDEX_BUFFER), f(x) {} RESOURCE(D3DRTYPE_INDEXBUFFER) bool other(REFIID id) override { return id == __uuidof(IDirect3DResource9); }
    HRESULT STDMETHODCALLTYPE Lock(UINT o, UINT n, void **p, DWORD fl) override { return d.lock(o, n, p, fl); } HRESULT STDMETHODCALLTYPE Unlock() override { return d.unlock(); }
    HRESULT STDMETHODCALLTYPE GetDesc(D3DINDEXBUFFER_DESC *o) override { *o = { f, D3DRTYPE_INDEXBUFFER, d.usage, d.pool, d.size }; return D3D_OK; }
};
struct Declaration final : Object<IDirect3DVertexDeclaration9> {
    std::vector<D3DVERTEXELEMENT9> e; DWORD fvf = 0; bool transformed = false; UINT serial; Declaration(Device *d, const D3DVERTEXELEMENT9 *p) : Object(d) { static UINT next; serial = ++next; for (; p->Stream != 0xff; p++) { e.push_back(*p); if (p->Usage == D3DDECLUSAGE_POSITIONT) transformed = true; } } GET_DEVICE
    HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9 *o, UINT *n) override { if (o) { for (size_t i = 0; i < e.size(); i++) o[i] = e[i]; o[e.size()] = D3DDECL_END(); } *n = UINT(e.size() + 1); return D3D_OK; }
};

/* ---- programs */
struct Variant { Sm3Key key; ID3D11VertexShader *vs = nullptr; ID3D11PixelShader *ps = nullptr; Blob code; std::map<UINT, ID3D11InputLayout *> layouts; bool pixel = false; unsigned gen = 0; };
struct Program {
    std::vector<DWORD> words; Sm3Info info; std::vector<std::unique_ptr<Variant>> made; Variant *last = nullptr; bool bad = false, scanned = false;
    explicit Program(const DWORD *w) { g_programs.add(this); if (!w) return; UINT i = 1; while (w[i] != 0xffff) i += 1 + ((w[i] & 0xffff) == 0xfffe ? w[i] >> 16 & 0x7fff : w[i] >> 24 & 15); words.assign(w, w + i + 1); }
    ~Program() { g_programs.remove(this); for (auto &v : made) { if (v->vs) v->vs->Release(); if (v->ps) v->ps->Release(); for (auto &l : v->layouts) if (l.second) l.second->Release(); } }
    void release_gpu() {
        for (auto &v : made) {
            for (auto &l : v->layouts) if (l.second) l.second->Release();
            v->layouts.clear(); drop(v->vs); drop(v->ps); v->gen = 0;
        }
        last = nullptr; bad = false;
    }
    void look() { if (scanned) return; scanned = true; Sm3Key k; Sm3Hlsl(reinterpret_cast<const uint32_t *>(words.data()), k, info).text(); }
    Variant *ensure(Variant *v) {
        if (!v) return nullptr;
        if (v->gen == g_d3d_gen && (v->pixel ? v->ps != nullptr : v->vs != nullptr)) return v;
        for (auto &l : v->layouts) if (l.second) l.second->Release(); v->layouts.clear(); drop(v->vs); drop(v->ps);
        HRESULT hr = v->pixel ? dev->CreatePixelShader(v->code.data(), v->code.size(), nullptr, &v->ps) : dev->CreateVertexShader(v->code.data(), v->code.size(), nullptr, &v->vs);
        if (FAILED(hr)) { SAY("a program is refused: %08x", unsigned(hr)); return nullptr; }
        v->gen = g_d3d_gen; return v;
    }
    Variant *get(const Sm3Key &k, const std::string *given = nullptr, bool pixel = false) {
        if (last && last->key == k) { Variant *e = ensure(last); if (!e) bad = true; return e; }
        for (auto &v : made) if (v->key == k) { Variant *e = ensure(v.get()); if (!e) bad = true; else last = e; return e; }
        if (bad) return nullptr;
        std::string t; if (given) t = *given; else { Sm3Info i; t = Sm3Hlsl(reinterpret_cast<const uint32_t *>(words.data()), k, i).text(); pixel = i.pixel; if (!i.problem.empty()) SAY("program: %s", i.problem.c_str()); }
        auto v = std::make_unique<Variant>(); v->key = k; v->pixel = pixel; std::string msg; if (!compile_hlsl(t, pixel ? "ps_4_1" : "vs_4_1", v->code, msg)) { SAY("a program does not compile: %.600s", msg.c_str()); bad = true; return nullptr; }
        HRESULT hr = pixel ? dev->CreatePixelShader(v->code.data(), v->code.size(), nullptr, &v->ps) : dev->CreateVertexShader(v->code.data(), v->code.size(), nullptr, &v->vs); if (FAILED(hr)) { SAY("a program is refused: %08x", unsigned(hr)); bad = true; return nullptr; }
        v->gen = g_d3d_gen; made.push_back(std::move(v)); return last = made.back().get();
    }
};
#define SHADER(NAME, I) struct NAME final : Object<I> { Program p; NAME(Device *d, const DWORD *w) : Object(d), p(w) {} GET_DEVICE HRESULT STDMETHODCALLTYPE GetFunction(void *o, UINT *n) override { UINT b = UINT(p.words.size() * 4); if (o) memcpy(o, p.words.data(), std::min(b, *n)); *n = b; return D3D_OK; } };
SHADER(VertexShader, IDirect3DVertexShader9)
SHADER(PixelShader, IDirect3DPixelShader9)

struct Query final : Object<IDirect3DQuery9> {
    D3DQUERYTYPE t; ID3D11Query *q = nullptr; bool begun = false; Query(Device *d, D3DQUERYTYPE k) : Object(d), t(k) { g_queries.add(this); create(); }
    void create() { D3D11_QUERY_DESC x = { t == D3DQUERYTYPE_EVENT ? D3D11_QUERY_EVENT : t == D3DQUERYTYPE_OCCLUSION ? D3D11_QUERY_OCCLUSION : t == D3DQUERYTYPE_TIMESTAMP ? D3D11_QUERY_TIMESTAMP : D3D11_QUERY_TIMESTAMP_DISJOINT, 0 }; drop(q); if (FAILED(dev->CreateQuery(&x, &q))) q = nullptr; }
    void recreate() { begun = false; create(); }
    ~Query() override { g_queries.remove(this); drop(q); } GET_DEVICE
    D3DQUERYTYPE STDMETHODCALLTYPE GetType() override { return t; } DWORD STDMETHODCALLTYPE GetDataSize() override { return t == D3DQUERYTYPE_TIMESTAMP || t == D3DQUERYTYPE_TIMESTAMPFREQ ? 8 : 4; }
    HRESULT STDMETHODCALLTYPE Issue(DWORD f) override { LOCK; if (!q) return D3D_OK; const bool pair = t == D3DQUERYTYPE_OCCLUSION || t == D3DQUERYTYPE_TIMESTAMPFREQ || t == D3DQUERYTYPE_TIMESTAMPDISJOINT; if (f & D3DISSUE_BEGIN) { if (pair) ctx->Begin(q); begun = true; } else { if (pair && !begun) ctx->Begin(q); ctx->End(q); begun = false; } return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetData(void *o, DWORD n, DWORD f) override { LOCK; const UINT g = f & D3DGETDATA_FLUSH ? 0 : D3D11_ASYNC_GETDATA_DONOTFLUSH; if (!q) { if (o) memset(o, 1, n); return S_OK; }
        if (t == D3DQUERYTYPE_TIMESTAMPFREQ || t == D3DQUERYTYPE_TIMESTAMPDISJOINT) { D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d = {}; HRESULT r = ctx->GetData(q, &d, sizeof d, g); if (r != S_OK) return r; if (o) { BOOL b = d.Disjoint; if (t == D3DQUERYTYPE_TIMESTAMPFREQ) memcpy(o, &d.Frequency, std::min<DWORD>(n, 8)); else memcpy(o, &b, std::min<DWORD>(n, 4)); } return S_OK; }
        UINT64 v = 0; BOOL e = TRUE; HRESULT r = t == D3DQUERYTYPE_EVENT ? ctx->GetData(q, &e, sizeof e, g) : ctx->GetData(q, &v, 8, g); if (r != S_OK) return r; if (o) { if (t == D3DQUERYTYPE_EVENT) memcpy(o, &e, std::min<DWORD>(n, 4)); else if (t == D3DQUERYTYPE_OCCLUSION) { DWORD k = DWORD(std::min<UINT64>(v, 0xffffffffu)); memcpy(o, &k, std::min<DWORD>(n, 4)); } else memcpy(o, &v, std::min<DWORD>(n, 8)); } return S_OK; }
};
#include "device.h"
