/* DLSS through the NGX core of NVIDIA's driver (64-bit Windows, Direct3D 11).
 * Our own small declarations of the public NGX interface and the loader: NVIDIA's headers, static
 * library and DLL are not in this tree.  The core is found the ways NVIDIA's public loader describes
 * them, in our own words: beside the application (_nvngx.dll, then nvngx.dll); else the driver's
 * NGX path through QueryAdapterInfo (gdi32's D3DKMT calls, registry value NGXPath under the service
 * key's Parameters\NGXCore and NGXCore); else the same value through the display driver's service
 * registry key, then the older SOFTWARE\NVIDIA Corporation\Global\NGXCore FullPath (also what
 * Proton/Wine sets).  The feature file nvngx_dlss.dll is handed to NGX only as the upscalers folder
 * in the path list of the init call, never from the application folder.
 *
 * Layout (from the public header, never from a binary):
 *   clang++ --target=x86_64-pc-windows-msvc -S -emit-llvm -o /dev/null
 *           -Xclang -fdump-vtable-layouts -I <NVIDIA public headers> x.cpp
 * x.cpp is outside the repository, includes nvsdk_ngx_params.h (v310.9.1) and derives a Probe
 * class that overrides every virtual method.
 *
 * VFTable for 'NVSDK_NGX_Parameter' (18 entries).
 *    0 | NVSDK_NGX_Parameter RTTI
 *    1 | void NVSDK_NGX_Parameter::Set(const char *, void *) [pure]
 *    2 | void NVSDK_NGX_Parameter::Set(const char *, ID3D12Resource *) [pure]
 *    3 | void NVSDK_NGX_Parameter::Set(const char *, ID3D11Resource *) [pure]
 *    4 | void NVSDK_NGX_Parameter::Set(const char *, int) [pure]
 *    5 | void NVSDK_NGX_Parameter::Set(const char *, unsigned int) [pure]
 *    6 | void NVSDK_NGX_Parameter::Set(const char *, double) [pure]
 *    7 | void NVSDK_NGX_Parameter::Set(const char *, float) [pure]
 *    8 | void NVSDK_NGX_Parameter::Set(const char *, unsigned long long) [pure]
 *    9 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, void **) const [pure]
 *   10 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, ID3D12Resource **) const [pure]
 *   11 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, ID3D11Resource **) const [pure]
 *   12 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, int *) const [pure]
 *   13 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, unsigned int *) const [pure]
 *   14 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, double *) const [pure]
 *   15 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, float *) const [pure]
 *   16 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, unsigned long long *) const [pure]
 *   17 | void NVSDK_NGX_Parameter::Reset() [pure]
 *
 * VFTable indices for 'NVSDK_NGX_Parameter' (17 entries).
 *    0 | void NVSDK_NGX_Parameter::Set(const char *, void *)
 *    1 | void NVSDK_NGX_Parameter::Set(const char *, ID3D12Resource *)
 *    2 | void NVSDK_NGX_Parameter::Set(const char *, ID3D11Resource *)
 *    3 | void NVSDK_NGX_Parameter::Set(const char *, int)
 *    4 | void NVSDK_NGX_Parameter::Set(const char *, unsigned int)
 *    5 | void NVSDK_NGX_Parameter::Set(const char *, double)
 *    6 | void NVSDK_NGX_Parameter::Set(const char *, float)
 *    7 | void NVSDK_NGX_Parameter::Set(const char *, unsigned long long)
 *    8 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, void **) const
 *    9 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, ID3D12Resource **) const
 *   10 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, ID3D11Resource **) const
 *   11 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, int *) const
 *   12 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, unsigned int *) const
 *   13 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, double *) const
 *   14 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, float *) const
 *   15 | NVSDK_NGX_Result NVSDK_NGX_Parameter::Get(const char *, unsigned long long *) const
 *   16 | void NVSDK_NGX_Parameter::Reset()
 *
 * VFTable for 'NVSDK_NGX_Parameter' in 'Probe' (18 entries).
 *    0 | Probe RTTI
 *    1 | void Probe::Set(const char *, void *)
 *    2 | void Probe::Set(const char *, ID3D12Resource *)
 *    3 | void Probe::Set(const char *, ID3D11Resource *)
 *    4 | void Probe::Set(const char *, int)
 *    5 | void Probe::Set(const char *, unsigned int)
 *    6 | void Probe::Set(const char *, double)
 *    7 | void Probe::Set(const char *, float)
 *    8 | void Probe::Set(const char *, unsigned long long)
 *    9 | NVSDK_NGX_Result Probe::Get(const char *, void **) const
 *   10 | NVSDK_NGX_Result Probe::Get(const char *, ID3D12Resource **) const
 *   11 | NVSDK_NGX_Result Probe::Get(const char *, ID3D11Resource **) const
 *   12 | NVSDK_NGX_Result Probe::Get(const char *, int *) const
 *   13 | NVSDK_NGX_Result Probe::Get(const char *, unsigned int *) const
 *   14 | NVSDK_NGX_Result Probe::Get(const char *, double *) const
 *   15 | NVSDK_NGX_Result Probe::Get(const char *, float *) const
 *   16 | NVSDK_NGX_Result Probe::Get(const char *, unsigned long long *) const
 *   17 | void Probe::Reset()
 *
 * The index list starts at 0 for the first function pointer (the RTTI slot above is separate).
 * Microsoft's compiler orders the overloaded virtuals from last declared to first; the MinGW
 * build reaches them through these exact slots, with the parameter types written out again.
 *
 * Calls, checked against the public headers and guide (own words):
 *   NVSDK_NGX_D3D11_Init_ProjectID(const char *projectId, NVSDK_NGX_EngineType, const char *engineVersion,
 *       const wchar_t *appDataPath, ID3D11Device *, NVSDK_NGX_Version, const NVSDK_NGX_FeatureCommonInfo *)
 *     returns NVSDK_NGX_Result: 1 = success, 0xBAD00000 | n = failure.  Project id is GUID-like;
 *     engine type CUSTOM (0), version 0x15.  The feature path list is in FeatureCommonInfo.
 *   NVSDK_NGX_D3D11_GetCapabilityParameters(NVSDK_NGX_Parameter **) -> Result
 *     (fallback NVSDK_NGX_D3D11_GetParameters if the driver says OutOfDate).
 *   NVSDK_NGX_Parameter Set/Get(const char *name, value): see Layout; Get returns Result.
 *   NVSDK_NGX_D3D11_CreateFeature(ID3D11DeviceContext *, NVSDK_NGX_Feature, const NVSDK_NGX_Parameter *,
 *       NVSDK_NGX_Handle **) -> Result; feature SuperSampling = 1.
 *   NVSDK_NGX_D3D11_EvaluateFeature(ID3D11DeviceContext *, const NVSDK_NGX_Handle *,
 *       const NVSDK_NGX_Parameter *, callback) -> Result.  The core export has the C++ callback type
 *       (float, bool &); we always pass null.
 *   NVSDK_NGX_D3D11_ReleaseFeature(NVSDK_NGX_Handle *) -> Result.
 *   NVSDK_NGX_D3D11_DestroyParameters(NVSDK_NGX_Parameter *) -> Result.
 *   NVSDK_NGX_D3D11_Shutdown1(ID3D11Device *, unsigned int &left) -> Result (core adds the count;
 *       the public wrapper drops it). */
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <winreg.h>

/* ---- Microsoft's Direct3D kernel-mode structures used by the driver query (d3dkmthk.h, d3dukmdt.h) */
struct NgxLuid { uint32_t low; int32_t high; };
struct NgxD3dkmtAdapterInfo { uint32_t adapter; NgxLuid luid; uint32_t sources; int32_t present_regions; };
struct NgxD3dkmtEnumAdapters2 { uint32_t count; NgxD3dkmtAdapterInfo *adapters; };
struct NgxD3dkmtCloseAdapter { uint32_t adapter; };
struct NgxD3dkmtQueryAdapterInfo { uint32_t adapter; int32_t type; void *data; uint32_t size; };
struct NgxD3dddiQueryRegistryInfo {
    int32_t query_type, query_flags;           /* 0 = service key, flags 0 */
    wchar_t value_name[MAX_PATH];              /* subkey\value */
    uint32_t value_type, physical_adapter_index, output_size;
    int32_t status;                            /* 0 = success */
    union { uint32_t dword_value; uint64_t qword_value; wchar_t text[1]; uint8_t bytes[1]; };
};
static_assert(sizeof(NgxD3dkmtAdapterInfo) == 20, "adapter info layout");
static_assert(sizeof(NgxD3dkmtEnumAdapters2) == 16, "enum adapters layout");
static_assert(sizeof(NgxD3dkmtQueryAdapterInfo) == 24, "query adapter info layout");
static_assert(offsetof(NgxD3dddiQueryRegistryInfo, text) == 544, "query registry info layout");
static_assert(sizeof(NgxD3dddiQueryRegistryInfo) == 552, "query registry info size");

/* ---- NGX types and names from the public headers, written again */
typedef int32_t NgxResult;
static inline bool ngx_failed(NgxResult r) { return (uint32_t(r) & 0xfff00000u) == 0xbad00000u; }
static const int32_t NGX_SUCCESS = 1, NGX_FEATURE_SUPERSAMPLING = 1, NGX_ENGINE_CUSTOM = 0, NGX_VERSION_API = 0x15;
static const int32_t NGX_QUALITY_MAX_PERF = 0, NGX_QUALITY_BALANCED = 1, NGX_QUALITY_MAX_QUALITY = 2,
    NGX_QUALITY_ULTRA_PERF = 3, NGX_QUALITY_DLAA = 5;
static const int32_t NGX_FLAG_LOW_RES_MV = 1 << 1, NGX_FLAG_AUTO_EXPOSURE = 1 << 6;

struct NgxPathList { const wchar_t *const *path; uint32_t length; };
struct NgxLoggingInfo { void *callback; int32_t minimum_level; bool disable_other_sinks; };
struct NgxFeatureCommonInfo { NgxPathList paths; void *internal_data; NgxLoggingInfo logging; };
static_assert(sizeof(NgxPathList) == 16 && sizeof(NgxLoggingInfo) == 16 && sizeof(NgxFeatureCommonInfo) == 40, "feature info layout");

/* The parameter object is NGX's; we only read its table of function pointers (see Layout). */
struct NgxParameter {
    void **vt;
    void set(const char *n, void *v) const { reinterpret_cast<void (__cdecl *)(const NgxParameter *, const char *, void *)>(vt[0])(this, n, v); }
    void set(const char *n, ID3D11Resource *v) const { reinterpret_cast<void (__cdecl *)(const NgxParameter *, const char *, ID3D11Resource *)>(vt[2])(this, n, v); }
    void set(const char *n, int32_t v) const { reinterpret_cast<void (__cdecl *)(const NgxParameter *, const char *, int32_t)>(vt[3])(this, n, v); }
    void set(const char *n, uint32_t v) const { reinterpret_cast<void (__cdecl *)(const NgxParameter *, const char *, uint32_t)>(vt[4])(this, n, v); }
    void set(const char *n, float v) const { reinterpret_cast<void (__cdecl *)(const NgxParameter *, const char *, float)>(vt[6])(this, n, v); }
    NgxResult get(const char *n, int32_t *v) const { return reinterpret_cast<NgxResult (__cdecl *)(const NgxParameter *, const char *, int32_t *)>(vt[11])(this, n, v); }
    NgxResult get(const char *n, uint32_t *v) const { return reinterpret_cast<NgxResult (__cdecl *)(const NgxParameter *, const char *, uint32_t *)>(vt[12])(this, n, v); }
    NgxResult get(const char *n, uint64_t *v) const { return reinterpret_cast<NgxResult (__cdecl *)(const NgxParameter *, const char *, uint64_t *)>(vt[15])(this, n, v); }
};

typedef NgxResult (__cdecl *NgxInitProjectFn)(const char *, int32_t, const char *, const wchar_t *, ID3D11Device *, int32_t, const NgxFeatureCommonInfo *);
typedef NgxResult (__cdecl *NgxInitProjectWithFn)(const char *, int32_t, const char *, const wchar_t *, ID3D11Device *, const NgxFeatureCommonInfo *, int32_t);
typedef NgxResult (__cdecl *NgxGetParamsFn)(NgxParameter **);
typedef NgxResult (__cdecl *NgxDestroyParamsFn)(NgxParameter *);
typedef NgxResult (__cdecl *NgxCreateFeatureFn)(ID3D11DeviceContext *, int32_t, const NgxParameter *, void **);
typedef void (__cdecl *NgxProgressFn)(float, bool &);
typedef NgxResult (__cdecl *NgxEvaluateFn)(ID3D11DeviceContext *, const void *, const NgxParameter *, NgxProgressFn);
typedef NgxResult (__cdecl *NgxReleaseFn)(void *);
typedef NgxResult (__cdecl *NgxShutdownFn)(ID3D11Device *, uint32_t *);

struct Ngx {
    HMODULE lib = nullptr;
    NgxInitProjectFn init_project = nullptr; NgxInitProjectWithFn init_project_with = nullptr; NgxGetParamsFn get_capability = nullptr, get_parameters = nullptr;
    NgxDestroyParamsFn destroy_parameters = nullptr; NgxCreateFeatureFn create_feature = nullptr; NgxEvaluateFn evaluate = nullptr;
    NgxReleaseFn release_feature = nullptr; NgxShutdownFn shutdown1 = nullptr;
    bool started = false;
    NgxParameter *params = nullptr; bool params_owned = false; void *handle = nullptr;
};

/* ---- finding the driver's NGX core (the public loader's ways) */
static inline bool ngx_is_dir(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }

static bool ngx_registry_dir(const wchar_t *subkey, const wchar_t *value, std::wstring &out) {
    HKEY k = nullptr; if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    wchar_t buf[MAX_PATH] = {}; DWORD bytes = sizeof buf, type = 0;
    LONG r = RegQueryValueExW(k, value, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bytes);
    RegCloseKey(k); if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return false;
    buf[MAX_PATH - 1] = 0; if (!ngx_is_dir(buf)) return false; out = buf; return true;
}

static bool ngx_query_adapter_dir(NgxLuid luid, std::wstring &out) {
    HMODULE g = LoadLibraryW(L"gdi32.dll"); if (!g) return false;
    typedef int32_t (WINAPI *EnumFn)(NgxD3dkmtEnumAdapters2 *);
    typedef int32_t (WINAPI *CloseFn)(NgxD3dkmtCloseAdapter *);
    typedef int32_t (WINAPI *QueryFn)(NgxD3dkmtQueryAdapterInfo *);
    EnumFn enumerate = reinterpret_cast<EnumFn>(reinterpret_cast<void *>(GetProcAddress(g, "D3DKMTEnumAdapters2")));
    CloseFn close = reinterpret_cast<CloseFn>(reinterpret_cast<void *>(GetProcAddress(g, "D3DKMTCloseAdapter")));
    QueryFn query = reinterpret_cast<QueryFn>(reinterpret_cast<void *>(GetProcAddress(g, "D3DKMTQueryAdapterInfo")));
    bool found = false;
    if (enumerate && close && query) {
        NgxD3dkmtEnumAdapters2 e = {}; int32_t st = enumerate(&e);
        if (st >= 0 && e.count > 0) {
            std::vector<NgxD3dkmtAdapterInfo> list(e.count); e.adapters = list.data();
            st = enumerate(&e);
            uint32_t h = 0;
            if (st >= 0) for (uint32_t i = 0; i < e.count; i++) if (list[i].luid.low == luid.low && list[i].luid.high == luid.high) { h = list[i].adapter; break; }
            if (h) {
                static const wchar_t *keys[] = { L"Parameters\\NGXCore\\NGXPath", L"NGXCore\\NGXPath" };
                const size_t total = sizeof(NgxD3dddiQueryRegistryInfo) + MAX_PATH * sizeof(wchar_t);
                std::vector<uint64_t> storage((total + 7) / 8, 0);
                auto *info = reinterpret_cast<NgxD3dddiQueryRegistryInfo *>(storage.data());
                for (const wchar_t *key : keys) {
                    memset(storage.data(), 0, total); info->query_type = 0; info->query_flags = 0; info->value_type = REG_SZ;
                    wcsncpy(info->value_name, key, MAX_PATH - 1);
                    NgxD3dkmtQueryAdapterInfo q = {}; q.adapter = h; q.type = 47 /* KMTQAITYPE_QUERYREGISTRY */;
                    q.data = info; q.size = uint32_t(total);
                    st = query(&q);
                    if (st >= 0 && info->status == 0) {
                        wchar_t dir[MAX_PATH] = {}; size_t n = info->output_size / sizeof(wchar_t);
                        if (n >= MAX_PATH) n = MAX_PATH - 1; wcsncpy(dir, info->text, n); dir[n] = 0;
                        if (ngx_is_dir(dir)) { out = dir; found = true; break; }
                    }
                }
            }
            if (st >= 0) for (uint32_t i = 0; i < e.count; i++) { NgxD3dkmtCloseAdapter c = { list[i].adapter }; close(&c); }
        }
    }
    FreeLibrary(g); return found;
}

static HMODULE ngx_load_core(NgxLuid adapter) {
    static const wchar_t *names[] = { L"\\_nvngx.dll", L"\\nvngx.dll" };
    std::wstring dir;
    wchar_t app[MAX_PATH] = {}; DWORD n = GetModuleFileNameW(nullptr, app, MAX_PATH);
    if (n && n < MAX_PATH) {
        std::wstring s(app); size_t p = s.find_last_of(L"\\/"); if (p != std::wstring::npos) s.resize(p); else s.clear();
        for (const wchar_t *name : names) { HMODULE m = LoadLibraryW((s + name).c_str()); if (m) return m; }
    }
    bool located = ngx_query_adapter_dir(adapter, dir);
    if (!located) {
        if (!ngx_registry_dir(L"System\\CurrentControlSet\\Services\\nvlddmkm\\Parameters\\NGXCore", L"NGXPath", dir) &&
            !ngx_registry_dir(L"System\\CurrentControlSet\\Services\\nvlddmkm\\NGXCore", L"NGXPath", dir) &&
            !ngx_registry_dir(L"SOFTWARE\\NVIDIA Corporation\\Global\\NGXCore", L"FullPath", dir)) return nullptr;
        located = true;
    }
    if (!located) return nullptr;
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
    for (const wchar_t *name : names) { HMODULE m = LoadLibraryW((dir + name).c_str()); if (m) return m; }
    return nullptr;
}

/* Returns null and fills n when ready, else a short reason. */
static const char *ngx_open(Ngx &n, NgxLuid adapter) {
    if (n.lib) return nullptr;
    HMODULE m = ngx_load_core(adapter);
    if (!m) return "no NVIDIA NGX core (_nvngx.dll or nvngx.dll) was found";
    auto sym = [m](const char *name) { return reinterpret_cast<void *>(GetProcAddress(m, name)); };
    n.init_project = reinterpret_cast<NgxInitProjectFn>(sym("NVSDK_NGX_D3D11_Init_ProjectID"));
    if (!n.init_project) n.init_project_with = reinterpret_cast<NgxInitProjectWithFn>(sym("NVSDK_NGX_D3D11_Init_with_ProjectID"));
    n.get_capability = reinterpret_cast<NgxGetParamsFn>(sym("NVSDK_NGX_D3D11_GetCapabilityParameters"));
    n.get_parameters = reinterpret_cast<NgxGetParamsFn>(sym("NVSDK_NGX_D3D11_GetParameters"));
    n.destroy_parameters = reinterpret_cast<NgxDestroyParamsFn>(sym("NVSDK_NGX_D3D11_DestroyParameters"));
    n.create_feature = reinterpret_cast<NgxCreateFeatureFn>(sym("NVSDK_NGX_D3D11_CreateFeature"));
    n.evaluate = reinterpret_cast<NgxEvaluateFn>(sym("NVSDK_NGX_D3D11_EvaluateFeature"));
    if (!n.evaluate) n.evaluate = reinterpret_cast<NgxEvaluateFn>(sym("NVSDK_NGX_D3D11_EvaluateFeature_C"));
    n.release_feature = reinterpret_cast<NgxReleaseFn>(sym("NVSDK_NGX_D3D11_ReleaseFeature"));
    n.shutdown1 = reinterpret_cast<NgxShutdownFn>(sym("NVSDK_NGX_D3D11_Shutdown1"));
    if ((!n.init_project && !n.init_project_with) || !n.get_capability || !n.destroy_parameters || !n.create_feature || !n.evaluate || !n.release_feature) {
        FreeLibrary(m); return "the NVIDIA NGX core does not have the calls DLSS needs (driver too old?)";
    }
    n.lib = m; return nullptr;
}
