// Mad2 UWP test app (our own code): opens a CoreWindow, makes a D3D11 device and
// swap chain, clears the screen in a changing colour, reads a pad, plays a short
// tone, and writes a flushed log of the system and the probes that decide
// whether the Xbox port can work.  No game code is in this file.
//
// Built as a UWP executable (CoreApplication::Run + IFrameworkView, manual
// WinRT ABI declarations because mingw-w64's windows.foundation.h does not
// compile as C++ here).  The probe code is also compiled headless
// (MAD2_UWP_HEADLESS) for running as an ordinary Windows program under Proton.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <hstring.h>
#include <winstring.h>
#include <appmodel.h>
#include <inspectable.h>
#include <roapi.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <xinput.h>
#include <xaudio2.h>
#ifndef MAD2_UWP_HEADLESS
#include <expandedresources.h>
#endif

// The *FromApp declarations are in the store import library but not in the
// mingw-w64 headers of this version.
extern "C" HANDLE WINAPI CreateFileFromAppW(LPCWSTR, DWORD, DWORD,
                                            LPSECURITY_ATTRIBUTES, DWORD, DWORD,
                                            HANDLE);
extern "C" BOOL WINAPI DeleteFileFromAppW(LPCWSTR);

// ---- tiny WinRT ABI (only what this app uses) -------------------------------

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
static const GUID IID_ICoreWindowStatic = {0x4d239005, 0x3c2a, 0x41b1,
                                           {0x90, 0x22, 0x53, 0x6b, 0xb9, 0xcf, 0x93, 0xb1}};
static const GUID IID_ICoreWindow = {0x79b9d5f2, 0x879e, 0x4b89,
                                     {0xb7, 0x98, 0x79, 0xe4, 0x75, 0x98, 0x03, 0x0c}};
static const GUID IID_ICoreDispatcher = {0x60db2fa8, 0xb705, 0x4fde,
                                         {0xa7, 0xd6, 0xeb, 0xbb, 0x18, 0x91, 0xd3, 0x9e}};
static const GUID IID_IAnalyticsInfoStatics = {0x1d5ee066, 0x188d, 0x5ba9,
                                               {0x43, 0x87, 0xac, 0xae, 0xb0, 0xe7, 0xe3, 0x05}};
static const GUID IID_IAnalyticsVersionInfo = {0x926130b8, 0x9955, 0x4c74,
                                               {0xbd, 0xc1, 0x7c, 0xd0, 0xde, 0xcf, 0x9b, 0x03}};
static const GUID IID_IApplicationDataStatics = {0x5612147b, 0xe843, 0x45e3,
                                                 {0x94, 0xd8, 0x06, 0x16, 0x9e, 0x3c, 0x8e, 0x17}};
static const GUID IID_IApplicationData = {0xc3da6fb7, 0xb744, 0x4b45,
                                          {0xb0, 0xb8, 0x22, 0x3a, 0x09, 0x38, 0xd0, 0xdc}};
static const GUID IID_IStorageFolder = {0x72d1cb78, 0xb3ef, 0x4f75,
                                        {0xa8, 0x0b, 0x6f, 0xd9, 0xda, 0xe2, 0x94, 0x4b}};
static const GUID IID_IStorageItem = {0x4207a996, 0xca2f, 0x42f7,
                                      {0xbd, 0xe8, 0x8b, 0x10, 0x45, 0x7a, 0x7f, 0x30}};
static const GUID IID_IMemoryManagerStatics = {0x5c6c279c, 0xd7ca, 0x4779,
                                               {0x91, 0x88, 0x40, 0x57, 0x21, 0x9c, 0xe6, 0x4c}};
static const GUID IID_IMemoryManagerStatics4 = {0xc5a94828, 0xe84e, 0x4886,
                                                {0x8a, 0x0d, 0x44, 0xb3, 0x19, 0x0e, 0x3b, 0x72}};

static void **vt(void *o) { return *(void ***)o; }
typedef ULONG (STDMETHODCALLTYPE *FnRelease)(void *);
typedef HRESULT (STDMETHODCALLTYPE *FnQI)(void *, REFIID, void **);
typedef HRESULT (STDMETHODCALLTYPE *FnGet)(void *, void **);
typedef HRESULT (STDMETHODCALLTYPE *FnGetU64)(void *, unsigned long long *);
typedef HRESULT (STDMETHODCALLTYPE *FnGetStr)(void *, HSTRING *);

static void rel(void *o) { if (o) ((FnRelease)vt(o)[2])(o); }
static void *activate(const wchar_t *cls, REFIID iid) {
    HSTRING h = nullptr;
    if (FAILED(WindowsCreateString(cls, (UINT32)wcslen(cls), &h))) return nullptr;
    void *p = nullptr;
    HRESULT hr = RoGetActivationFactory(h, iid, &p);
    WindowsDeleteString(h);
    return SUCCEEDED(hr) ? p : nullptr;
}

// ---- log --------------------------------------------------------------------

static char g_logName[MAX_PATH * 4] = "mad2-uwp-log.txt";
static wchar_t g_logPathW[MAX_PATH * 4] = L"mad2-uwp-log.txt";
static HANDLE g_log = INVALID_HANDLE_VALUE;

struct Line {
    char b[1200];
    int n;
    Line() : n(0) { b[0] = 0; }
    void s(const char *p) { while (*p && n < (int)sizeof b - 1) b[n++] = *p++; b[n] = 0; }
    void c(char ch) { if (n < (int)sizeof b - 1) { b[n++] = ch; b[n] = 0; } }
    void u(unsigned long long v, int base = 10) {
        char t[32]; int k = 0;
        if (v == 0) t[k++] = '0';
        while (v) {
            unsigned d = (unsigned)(v % (unsigned)base);
            t[k++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
            v /= (unsigned)base;
        }
        while (k > 0) c(t[--k]);
    }
    void kv(const char *k, unsigned long long v, int base = 10) { s(k); s("="); u(v, base); }
    void kvs(const char *k, const char *v) { s(k); s("="); s(v ? v : "(null)"); }
    void pt(const char *k, const void *p) { s(k); s("=0x"); u((unsigned long long)(uintptr_t)p, 16); }
};
static void logLine(Line &l) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    WriteFile(g_log, l.b, (DWORD)l.n, &w, nullptr);
    WriteFile(g_log, "\r\n", 2, &w, nullptr);
    FlushFileBuffers(g_log);
}
static void logStr(const char *s) { Line l; l.s(s); logLine(l); }

static void wideToUtf8(const wchar_t *w, char *out, int cap) {
    int i = 0;
    for (; w && *w && i < cap - 1; w++) {
        unsigned c = (unsigned)*w;
        out[i++] = (c >= 32 && c < 127) ? (char)c : '?';
    }
    out[i] = 0;
}
static void copyW(wchar_t *d, const wchar_t *s, int cap) {
    int i = 0;
    for (; s && s[i] && i < cap - 1; i++) d[i] = s[i];
    d[i] = 0;
}
static void appendW(wchar_t *d, const wchar_t *s, int cap) {
    int n = 0; while (d[n] && n < cap - 1) n++;
    copyW(d + n, s, cap - n);
}
static const wchar_t *hstr(HSTRING h, UINT32 *len = nullptr) {
    if (!h) return L"";
    UINT32 n = 0; const wchar_t *p = WindowsGetStringRawBuffer(h, &n);
    if (len) *len = n;
    return p ? p : L"";
}

// ---- probes ------------------------------------------------------------------

struct Range { unsigned base, size; };
// mad2_modules[] bases and rounded sizes from source/runtime/modules_generated.h,
// with the three retail-size minimums the runtime uses in mad2_win_claim().
static const Range kLowRanges[] = {
    {0x00400000u, 0x1000000u},
    {0x10000000u, 0x1b0000u}, {0x20000000u, 0x1b0000u}, {0x22000000u, 0x1f0000u},
    {0x24000000u, 0xc0000u}, {0x26000000u, 0xd0000u}, {0x28000000u, 0xa0000u},
    {0x2a000000u, 0x50000u}, {0x2c000000u, 0x70000u}, {0x2e000000u, 0x70000u},
    {0x30000000u, 0x50000u}, {0x32000000u, 0x30000u}, {0x34000000u, 0x20000u},
    {0x36000000u, 0x20000u}, {0x38000000u, 0x40000u}, {0x3a000000u, 0xa0000u},
    {0x3c000000u, 0x60000u}, {0x3e000000u, 0x10000u}, {0x40000000u, 0x10000u},
    {0x42000000u, 0x80000u}, {0x44000000u, 0x20000u}, {0x46000000u, 0x30000u},
    {0x48000000u, 0x20000u}, {0x4a000000u, 0xb0000u}, {0x4c000000u, 0x20000u},
    {0x4e000000u, 0x20000u}, {0x50000000u, 0x10000u}, {0x52000000u, 0x50000u},
    {0x54000000u, 0x10000u}, {0x56000000u, 0xb0000u}, {0x58000000u, 0x10000u},
    {0x5a000000u, 0x370000u}, {0x60000000u, 0xf0000u}, {0x62000000u, 0x20000u},
    {0x62400000u, 0x20000u}, {0x62800000u, 0x10000u}, {0x62c00000u, 0x20000u},
    {0x63000000u, 0x20000u}, {0x63400000u, 0x10000u}, {0x63800000u, 0x10000u},
    {0x63c00000u, 0x10000u}, {0x64000000u, 0x10000u},
};

static int g_memoryOk;      // the one that decides: 4 GB + 64 KB reserved and 1 GB of it usable (x64 runtime)

static void probeMemory() {
    logStr("probe memory: start");
    // x64 runtime: one 4 GB + 64 KB reservation, then a 1 GB commit at +2 GB.
    void *block = VirtualAllocFromApp(nullptr, (4ull << 30) + 0x10000, MEM_RESERVE, PAGE_READWRITE);
    {
        Line l; l.s("probe memory: 4GB+64KB reserve ");
        if (block) { l.s("OK"); l.pt(" base", block); }
        else { l.s("FAIL error="); l.u(GetLastError()); }
        logLine(l);
    }
    if (block) {
        unsigned got = 0;
        for (unsigned mb = 1024; mb >= 384; mb -= 128) {
            if (VirtualAllocFromApp((char *)block + 0x80000000u, (size_t)mb << 20, MEM_COMMIT, PAGE_READWRITE)) {
                got = mb; break;
            }
        }
        Line l; l.s("probe memory: commit at +0x80000000 ");
        if (got) {
            volatile unsigned char *p = (volatile unsigned char *)block + 0x80000000u;
            p[0] = 0x5a; unsigned char a = p[0]; p[((size_t)got << 20) - 1] = 0xa5; unsigned char b = p[((size_t)got << 20) - 1];
            g_memoryOk = got == 1024;
            l.s("OK"); l.kv(" mb", got); l.kv(" first", a); l.kv(" last", b);
        } else { l.s("FAIL error="); l.u(GetLastError()); }
        logLine(l);
        BOOL f = VirtualFree(block, 0, MEM_RELEASE);
        Line l2; l2.s("probe memory: free block "); l2.s(f ? "OK" : "FAIL"); logLine(l2);
    }
    // fixed low ranges the 32-bit runtime would claim
    int ok = 0, fail = 0;
    for (unsigned i = 0; i < sizeof kLowRanges / sizeof kLowRanges[0]; i++) {
        void *p = VirtualAllocFromApp((void *)(uintptr_t)kLowRanges[i].base, kLowRanges[i].size, MEM_RESERVE, PAGE_READWRITE);
        if (p) {
            ok++;
            VirtualFree(p, 0, MEM_RELEASE);
        } else {
            fail++;
            Line l; l.s("probe memory: low range FAIL base=0x"); l.u(kLowRanges[i].base, 16); l.s(" size=0x");
            l.u(kLowRanges[i].size, 16); l.kv(" error", GetLastError()); logLine(l);
        }
    }
    { Line l; l.kv("probe memory: low ranges ok", ok); l.kv(" fail", fail); logLine(l); }
    // fixed 0x80000000 heap, 1024 MB as the 32-bit runtime buys it
    {
        void *heap = VirtualAllocFromApp((void *)(uintptr_t)0x80000000u, 1024u << 20, MEM_RESERVE, PAGE_READWRITE);
        Line l; l.s("probe memory: fixed heap 0x80000000 1024MB ");
        if (heap) { l.s("OK"); VirtualFree(heap, 0, MEM_RELEASE); }
        else { l.s("FAIL error="); l.u(GetLastError()); }
        logLine(l);
    }
    // protection changes on committed pages
    void *pg = VirtualAllocFromApp(nullptr, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    {
        Line l; l.s("probe protect: alloc ");
        if (!pg) { l.s("FAIL error="); l.u(GetLastError()); logLine(l); }
        else {
            l.pt(" ptr", pg);
            volatile unsigned *u = (volatile unsigned *)pg; *u = 0x11223344u;
            DWORD old = 0;
            BOOL r1 = VirtualProtectFromApp(pg, 4096, PAGE_READONLY, &old);
            unsigned val = *u;
            DWORD old2 = 0;
            BOOL r2 = VirtualProtectFromApp(pg, 4096, PAGE_READWRITE, &old2);
            *u = 0x55667788u;
            unsigned val2 = *u;
            DWORD old3 = 0;
            BOOL r3 = VirtualProtectFromApp(pg, 4096, PAGE_EXECUTE_READ, &old3);
            if (r3) VirtualProtectFromApp(pg, 4096, PAGE_READWRITE, &old3);
            l.s(" OK"); l.kv(" ro", r1 ? 1 : 0); l.kv(" old", old, 16); l.kv(" val", val, 16);
            l.kv(" rw", r2 ? 1 : 0); l.kv(" old2", old2, 16); l.kv(" val2", val2, 16);
            l.kv(" exec", r3 ? 1 : 0); l.kv(" err", r3 ? 0 : GetLastError()); logLine(l);
            VirtualFree(pg, 0, MEM_RELEASE);
        }
    }
    // file mapping FromApp
    {
        HANDLE m = CreateFileMappingFromApp(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 65536, nullptr);
        Line l; l.s("probe mapping: CreateFileMappingFromApp ");
        if (!m) { l.s("FAIL error="); l.u(GetLastError()); logLine(l); }
        else {
            void *v = MapViewOfFileFromApp(m, FILE_MAP_WRITE | FILE_MAP_READ, 0, 65536);
            if (!v) { l.s("map FAIL error="); l.u(GetLastError()); logLine(l); }
            else {
                ((volatile unsigned *)v)[0] = 0xdeadbeefu;
                l.s("OK"); l.pt(" view", v); l.kv(" val", ((volatile unsigned *)v)[0], 16);
                UnmapViewOfFile(v); logLine(l);
            }
            CloseHandle(m);
        }
    }
    logStr("probe memory: end");
}

extern "C" int mad2_probe_exception_once(void);

static void probeException() {
    logStr("probe exception: start");
    LPTOP_LEVEL_EXCEPTION_FILTER old = SetUnhandledExceptionFilter(nullptr);
    { Line l; l.s("probe exception: SetUnhandledExceptionFilter(null) old=0x"); l.u((unsigned long long)(uintptr_t)old, 16); logLine(l); }
    if (old) SetUnhandledExceptionFilter(old);
    int r = mad2_probe_exception_once();
    Line l; l.s("probe exception: raised 0xE0001234 handled ");
    l.kv(" veh_called", (r >> 1) & 1); l.kv(" seh_caught", r & 1); logLine(l);
    logStr("probe exception: end");
}

static HANDLE probeCreateFile(LPCWSTR p, DWORD access, DWORD share, DWORD disp) {
#ifdef MAD2_UWP_HEADLESS
    return CreateFileW(p, access, share, nullptr, disp, FILE_ATTRIBUTE_NORMAL, nullptr);
#else
    return CreateFileFromAppW(p, access, share, nullptr, disp, FILE_ATTRIBUTE_NORMAL, nullptr);
#endif
}
static BOOL probeDeleteFile(LPCWSTR p) {
#ifdef MAD2_UWP_HEADLESS
    return DeleteFileW(p);
#else
    return DeleteFileFromAppW(p);
#endif
}
static void probeFile(const wchar_t *dir) {
    logStr("probe file: start");
    wchar_t path[MAX_PATH * 4]; copyW(path, dir, MAX_PATH * 4); appendW(path, L"\\probe-file.txt", MAX_PATH * 4);
    char p8[MAX_PATH * 4]; wideToUtf8(path, p8, sizeof p8);
    Line l; l.s("probe file: path="); l.s(p8); logLine(l);
    HANDLE f = probeCreateFile(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, CREATE_ALWAYS);
    if (f == INVALID_HANDLE_VALUE) {
        Line e; e.s("probe file: write FAIL error="); e.u(GetLastError()); logLine(e);
    } else {
        DWORD w = 0; const char *msg = "probe-ok";
        BOOL wr = WriteFile(f, msg, 8, &w, nullptr);
        BOOL fl = FlushFileBuffers(f);
        CloseHandle(f);
        Line e; e.s("probe file: write "); e.kv(" ok", wr ? 1 : 0); e.kv(" bytes", w); e.kv(" flush", fl ? 1 : 0); logLine(e);
    }
    f = probeCreateFile(path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING);
    if (f == INVALID_HANDLE_VALUE) {
        Line e; e.s("probe file: read FAIL error="); e.u(GetLastError()); logLine(e);
    } else {
        char b[16] = {0}; DWORD r = 0;
        BOOL rd = ReadFile(f, b, 8, &r, nullptr);
        CloseHandle(f);
        Line e; e.s("probe file: read "); e.kv(" ok", rd ? 1 : 0); e.kv(" bytes", r);
        e.kvs(" data", b); logLine(e);
    }
    BOOL d = probeDeleteFile(path);
    { Line e; e.s("probe file: delete "); e.kv(" ok", d ? 1 : 0); e.kv(" err", d ? 0 : GetLastError()); logLine(e); }
    logStr("probe file: end");
}

// ---- system information -----------------------------------------------------

static void logSystemInfo() {
    Line l;
    OSVERSIONINFOEXA vi; ZeroMemory(&vi, sizeof vi); vi.dwOSVersionInfoSize = sizeof vi;
    BOOL gv = GetVersionExA((OSVERSIONINFOA *)&vi);
    l.s("info: GetVersionExA "); l.kv(" ok", gv ? 1 : 0); l.kv(" major", vi.dwMajorVersion); l.kv(" minor", vi.dwMinorVersion);
    l.kv(" build", vi.dwBuildNumber); l.kv(" platform", vi.dwPlatformId); logLine(l);

    SYSTEM_INFO si; ZeroMemory(&si, sizeof si); GetSystemInfo(&si);
    l = Line(); l.kv("info: cores", si.dwNumberOfProcessors); l.kv(" pagesize", si.dwPageSize);
    l.kv(" alloc_granularity", si.dwAllocationGranularity); l.kv(" pagesize_min", si.dwPageSize);
    l.kv(" processor_arch", si.wProcessorArchitecture); logLine(l);

    MEMORYSTATUSEX ms; ZeroMemory(&ms, sizeof ms); ms.dwLength = sizeof ms;
    if (GlobalMemoryStatusEx(&ms)) {
        Line m; m.kv("info: total_phys_mb", ms.ullTotalPhys >> 20); m.kv(" avail_phys_mb", ms.ullAvailPhys >> 20);
        m.kv(" total_virtual_mb", ms.ullTotalVirtual >> 20); m.kv(" avail_virtual_mb", ms.ullAvailVirtual >> 20);
        m.kv(" total_pagefile_mb", ms.ullTotalPageFile >> 20); logLine(m);
    } else {
        Line m; m.s("info: GlobalMemoryStatusEx FAIL error="); m.u(GetLastError()); logLine(m);
    }

#ifndef MAD2_UWP_HEADLESS
    BOOL expanded = FALSE; HRESULT hx = HasExpandedResources(&expanded);
    ULONG excl = 0; HRESULT hc = GetExpandedResourceExclusiveCpuCount(&excl);
    Line g; g.s("info: expanded "); g.kv(" hr_has", (unsigned)hx); g.kv(" has", expanded ? 1 : 0);
    g.kv(" hr_count", (unsigned)hc); g.kv(" excl_cores", excl); logLine(g);
#else
    logStr("info: expanded skipped in headless build");
#endif

    void *ai = activate(L"Windows.System.Profile.AnalyticsInfo", IID_IAnalyticsInfoStatics);
    if (ai) {
        void *vi2 = nullptr;
        HRESULT hr = ((FnGet)vt(ai)[6])(ai, &vi2);
        if (SUCCEEDED(hr) && vi2) {
            HSTRING fam = nullptr, ver = nullptr;
            HRESULT hf = ((FnGetStr)vt(vi2)[6])(vi2, &fam);
            HRESULT hv = ((FnGetStr)vt(vi2)[7])(vi2, &ver);
            char f8[128], v8[128];
            wideToUtf8(hstr(fam), f8, sizeof f8);
            wideToUtf8(hstr(ver), v8, sizeof v8);
            Line a; a.s("info: device_family="); a.s(SUCCEEDED(hf) ? f8 : "FAIL");
            a.s(" family_version="); a.s(SUCCEEDED(hv) ? v8 : "FAIL"); logLine(a);
            if (SUCCEEDED(hv)) {
                unsigned long long u = 0; const wchar_t *p = hstr(ver);
                while (p && *p >= '0' && *p <= '9') { u = u * 10 + (unsigned)(*p - '0'); p++; }
                Line d; d.s("info: family_version_decoded ");
                d.kv(" major", (u >> 48) & 0xffff); d.kv(" minor", (u >> 32) & 0xffff);
                d.kv(" build", (u >> 16) & 0xffff); d.kv(" rev", u & 0xffff); logLine(d);
            }
            if (fam) WindowsDeleteString(fam);
            if (ver) WindowsDeleteString(ver);
            rel(vi2);
        } else {
            Line a; a.s("info: AnalyticsInfo get_VersionInfo FAIL hr=0x"); a.u((unsigned)hr, 16); logLine(a);
        }
        rel(ai);
    } else {
        logStr("info: AnalyticsInfo activation FAIL");
    }

    void *mm = activate(L"Windows.System.MemoryManager", IID_IMemoryManagerStatics);
    if (mm) {
        unsigned long long usage = 0, limit = 0;
        HRESULT h1 = ((FnGetU64)vt(mm)[6])(mm, &usage);
        HRESULT h2 = ((FnGetU64)vt(mm)[7])(mm, &limit);
        Line m; m.s("info: memory_manager "); m.kv(" hr_usage", (unsigned)h1); m.kv(" usage_mb", usage >> 20);
        m.kv(" hr_limit", (unsigned)h2); m.kv(" limit_mb", limit >> 20); m.kv(" limit_bytes", limit); logLine(m);
        rel(mm);
    } else {
        logStr("info: MemoryManager activation FAIL");
    }
    void *mm4 = activate(L"Windows.System.MemoryManager", IID_IMemoryManagerStatics4);
    if (mm4) {
        unsigned long long lim = 0; HRESULT h = ((FnGetU64)vt(mm4)[6])(mm4, &lim);
        Line m; m.s("info: expected_memory_limit "); m.kv(" hr", (unsigned)h); m.kv(" mb", lim >> 20); m.kv(" bytes", lim); logLine(m);
        rel(mm4);
    }
    // package identity
    wchar_t pfn[256]; UINT32 plen = 256; LONG pr = GetCurrentPackageFullName(&plen, pfn);
    char p8[256]; wideToUtf8(pfn, p8, sizeof p8);
    Line p; p.s("info: package_full_name "); p.kv(" hr", (unsigned)pr); p.kvs(" name", SUCCEEDED(pr) ? p8 : "none"); logLine(p);
}

// ---- audio ------------------------------------------------------------------

static void playTone() {
    Line l; l.s("audio: start");
    IXAudio2 *xa = nullptr;
    HRESULT hr = XAudio2Create(&xa, 0, XAUDIO2_DEFAULT_PROCESSOR);
    l.kv(" create_hr", (unsigned)hr);
    if (FAILED(hr) || !xa) { logLine(l); logStr("audio: end (no XAudio2)"); return; }
    IXAudio2MasteringVoice *master = nullptr;
    HRESULT hm = xa->CreateMasteringVoice(&master);
    l.kv(" master_hr", (unsigned)hm);
    if (FAILED(hm) || !master) { logLine(l); xa->Release(); logStr("audio: end (no master voice)"); return; }
    WAVEFORMATEX wf = {};
    wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 1; wf.nSamplesPerSec = 48000;
    wf.wBitsPerSample = 16; wf.nBlockAlign = 2; wf.nAvgBytesPerSec = 96000;
    IXAudio2SourceVoice *src = nullptr;
    HRESULT hs = xa->CreateSourceVoice(&src, &wf, 0, XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, nullptr, nullptr);
    l.kv(" source_hr", (unsigned)hs);
    if (SUCCEEDED(hs) && src) {
        static short samples[14400]; // 0.3 s at 48 kHz
        for (int i = 0; i < 14400; i++) {
            int ph = (int)((long long)i * 440 * 65536 / 48000);
            int tri = (ph & 0xffff) < 0x8000 ? ((ph & 0xffff) << 1) : (0x1ffff - ((ph & 0xffff) << 1));
            samples[i] = (short)((tri - 65535) / 4);
        }
        XAUDIO2_BUFFER buf = {};
        buf.Flags = XAUDIO2_END_OF_STREAM;
        buf.AudioBytes = sizeof samples;
        buf.pAudioData = (const BYTE *)samples;
        HRESULT hsub = src->Start(0);
        if (SUCCEEDED(hsub)) hsub = src->SubmitSourceBuffer(&buf);
        l.kv(" play_hr", (unsigned)hsub);
        logLine(l);
        Sleep(450);
        src->Stop(0, 0);
        src->DestroyVoice();
    } else {
        logLine(l);
    }
    master->DestroyVoice();
    xa->Release();
    logStr("audio: end");
}

// ---- window / D3D11 / pad loop ----------------------------------------------

struct App;
struct AppSource { void **lpVtbl; App *owner; };
struct AppView { void **lpVtbl; App *owner; };

struct App {
    AppSource src;
    AppView view;
    LONG ref;
    void *coreWindow;
    void *dispatcher;
    ID3D11Device *dev;
    ID3D11DeviceContext *ctx;
    IDXGISwapChain1 *swap;
    ID3D11RenderTargetView *rtv;
    float w, h;
    int haveD3d;
};
static App g_app;
#ifdef MAD2_UWP_HEADLESS
static wchar_t g_localFolder[MAX_PATH * 4];
#else
static wchar_t g_localFolder[MAX_PATH * 4];
#endif

static DWORD g_startTick;
static int g_padConnected[4];
static unsigned g_padLastButtons[4];
static int g_padLogs;
static int g_frame;
static int g_lastPresent; // HRESULT as int
static int g_toneDone;

static void logPadState(int slot, XINPUT_STATE &st) {
    unsigned b = st.Gamepad.wButtons;
    Line l; l.s("pad: slot="); l.u(slot); l.s(" btn=0x"); l.u(b, 16);
    l.kv(" lt", st.Gamepad.bLeftTrigger); l.kv(" rt", st.Gamepad.bRightTrigger);
    l.kv(" lx", (unsigned short)st.Gamepad.sThumbLX); l.kv(" ly", (unsigned short)st.Gamepad.sThumbLY);
    l.kv(" rx", (unsigned short)st.Gamepad.sThumbRX); l.kv(" ry", (unsigned short)st.Gamepad.sThumbRY);
    logLine(l);
}
static void pollPads() {
    for (int i = 0; i < 4; i++) {
        XINPUT_STATE st; ZeroMemory(&st, sizeof st);
        DWORD r = XInputGetState((DWORD)i, &st);
        int conn = (r == ERROR_SUCCESS);
        if (conn != g_padConnected[i]) {
            g_padConnected[i] = conn;
            Line l; l.s("pad: slot="); l.u(i); l.s(conn ? " connected" : " disconnected");
            if (conn) { l.kv(" buttons", st.Gamepad.wButtons); logLine(l); logPadState(i, st); }
            else logLine(l);
        }
        if (conn) {
            if (st.Gamepad.wButtons != g_padLastButtons[i]) {
                g_padLastButtons[i] = st.Gamepad.wButtons;
                if (g_padLogs < 200) { logPadState(i, st); g_padLogs++; }
            }
        }
    }
}
static int padBackPressed() {
    XINPUT_STATE st;
    for (int i = 0; i < 4; i++) {
        ZeroMemory(&st, sizeof st);
        if (XInputGetState((DWORD)i, &st) == ERROR_SUCCESS &&
            (st.Gamepad.wButtons & XINPUT_GAMEPAD_BACK)) return 1;
    }
    return 0;
}

static void setupD3d() {
    g_app.w = 1280; g_app.h = 720;
    if (g_app.coreWindow) {
        struct RectF { float x, y, w, h; } r = {0, 0, 0, 0};
        typedef HRESULT (STDMETHODCALLTYPE *FnBounds)(void *, RectF *);
        HRESULT hb = ((FnBounds)vt(g_app.coreWindow)[7])(g_app.coreWindow, &r);
        Line l; l.s("d3d: CoreWindow bounds hr=0x"); l.u((unsigned)hb, 16); l.kv(" w", (unsigned long long)r.w); l.kv(" h", (unsigned long long)r.h); logLine(l);
        if (SUCCEEDED(hb) && r.w > 0 && r.h > 0) { g_app.w = r.w; g_app.h = r.h; }
        void *d = nullptr;
        HRESULT hd = ((FnGet)vt(g_app.coreWindow)[9])(g_app.coreWindow, &d);
        if (SUCCEEDED(hd)) g_app.dispatcher = d;
        Line dl; dl.s("d3d: dispatcher hr=0x"); dl.u((unsigned)hd, 16); dl.pt(" ptr", d); logLine(dl);
        typedef HRESULT (STDMETHODCALLTYPE *FnActivate)(void *);
        HRESULT ha = ((FnActivate)vt(g_app.coreWindow)[18])(g_app.coreWindow);
        Line al; al.s("d3d: CoreWindow Activate hr=0x"); al.u((unsigned)ha, 16); logLine(al);
    }
    D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0, D3D_FEATURE_LEVEL_9_3};
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_9_3;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 5, D3D11_SDK_VERSION, &g_app.dev, &fl, &g_app.ctx);
    Line l; l.s("d3d: D3D11CreateDevice hardware hr=0x"); l.u((unsigned)hr, 16);
    if (FAILED(hr)) {
        l.s("; trying WARP");
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 5, D3D11_SDK_VERSION, &g_app.dev, &fl, &g_app.ctx);
        l.s(" warp hr=0x"); l.u((unsigned)hr, 16);
    }
    l.kv(" feature_level", (unsigned)fl, 16); l.kv(" fl_major", (fl >> 12) & 0xf); l.kv(" fl_minor", (fl >> 8) & 0xf);
    logLine(l);
    if (FAILED(hr) || !g_app.dev) return;
    if (!g_app.coreWindow) { logStr("d3d: no CoreWindow, no swap chain"); return; }
    IDXGIDevice *dxdev = nullptr;
    if (FAILED(g_app.dev->QueryInterface(__uuidof(IDXGIDevice), (void **)&dxdev)) || !dxdev) { logStr("d3d: no IDXGIDevice"); return; }
    IDXGIAdapter *adapter = nullptr;
    HRESULT ha = dxdev->GetAdapter(&adapter);
    if (FAILED(ha) || !adapter) { Line x; x.s("d3d: GetAdapter hr=0x"); x.u((unsigned)ha, 16); logLine(x); dxdev->Release(); return; }
    IDXGIFactory2 *factory = nullptr;
    HRESULT hf = adapter->GetParent(__uuidof(IDXGIFactory2), (void **)&factory);
    if (FAILED(hf) || !factory) { Line x; x.s("d3d: GetParent factory2 hr=0x"); x.u((unsigned)hf, 16); logLine(x); adapter->Release(); dxdev->Release(); return; }
    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Width = 0; sd.Height = 0;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.Stereo = FALSE;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.Scaling = DXGI_SCALING_STRETCH;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    HRESULT hc = factory->CreateSwapChainForCoreWindow(g_app.dev, reinterpret_cast<IUnknown *>(g_app.coreWindow), &sd, nullptr, &g_app.swap);
    Line x; x.s("d3d: CreateSwapChainForCoreWindow hr=0x"); x.u((unsigned)hc, 16);
    factory->Release(); adapter->Release(); dxdev->Release();
    if (FAILED(hc) || !g_app.swap) { logLine(x); return; }
    ID3D11Texture2D *back = nullptr;
    HRESULT hb = g_app.swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&back);
    x = Line(); x.s("d3d: GetBuffer hr=0x"); x.u((unsigned)hb, 16);
    if (SUCCEEDED(hb) && back) {
        HRESULT hr2 = g_app.dev->CreateRenderTargetView(back, nullptr, &g_app.rtv);
        x.s(" rtv hr=0x"); x.u((unsigned)hr2, 16);
        g_app.haveD3d = SUCCEEDED(hr2) && g_app.rtv != nullptr;
        back->Release();
    }
    logLine(x);
}

static int g_probed;

static void renderFrame() {
    if (!g_app.haveD3d) return;
    DWORD t = GetTickCount() - g_startTick;
    int sec = (int)(t / 1000);
    int phase = sec % 6;
    unsigned b = 0;
    for (int i = 0; i < 4; i++) b |= g_padLastButtons[i];
    float c[4];
    // changing colour: six clear colours, then flipped by any pad button
    c[0] = phase == 0 ? 0.9f : phase == 2 ? 0.1f : phase == 4 ? 0.1f : 0.9f;
    c[1] = phase == 1 ? 0.9f : phase == 2 ? 0.9f : phase == 4 ? 0.1f : phase == 0 ? 0.1f : 0.2f;
    c[2] = phase == 3 ? 0.9f : phase == 4 ? 0.9f : phase == 5 ? 0.9f : 0.1f;
    c[3] = 1.0f;
    // what hazel can say without the log: grey = tests running, white/black = no log, red/dark red = the memory test failed, else six colours
    if (!g_probed) c[0] = c[1] = c[2] = 0.3f;
    else if (g_log == INVALID_HANDLE_VALUE) c[0] = c[1] = c[2] = (sec & 1) ? 1.0f : 0.0f;
    else if (!g_memoryOk) { c[0] = (sec & 1) ? 0.9f : 0.4f; c[1] = c[2] = 0; }
    if (b) { float t2 = c[0]; c[0] = c[2]; c[2] = t2; }
    g_app.ctx->ClearRenderTargetView(g_app.rtv, c);
    HRESULT hr = g_app.swap->Present(1, 0);
    g_lastPresent = (int)hr;
    g_frame++;
}

static void appRun() {
    g_startTick = GetTickCount();
    logStr("run: start");
    setupD3d();      // first: a window that stays away too long gets the app closed
    renderFrame();
    logSystemInfo();
    probeMemory();
    probeException();
    probeFile(g_localFolder[0] ? g_localFolder : L".");
    g_probed = 1;
    playTone();
    logStr("run: entering loop (60 s, Back button ends early)");
    DWORD lastLog = 0;
    DWORD lastTone = 0;
    while (GetTickCount() - g_startTick < 60000) {
        if (g_app.dispatcher) {
            typedef HRESULT (STDMETHODCALLTYPE *FnProcess)(void *, int);
            ((FnProcess)vt(g_app.dispatcher)[7])(g_app.dispatcher, 3 /* ProcessAllIfPresent */);
        }
        pollPads();
        if (padBackPressed()) { logStr("run: Back pressed"); break; }
        renderFrame();
        DWORD now = GetTickCount() - g_startTick;
        if (now - lastLog >= 1000) {
            lastLog = now;
            Line l; l.s("run: t_ms="); l.u(now); l.kv(" frame", g_frame);
            l.kv(" present_hr", (unsigned)g_lastPresent, 16);
            l.kv(" pad0", g_padConnected[0] ? 1 : 0); l.kv(" pad0_btn", g_padLastButtons[0], 16);
            l.kv(" pad1", g_padConnected[1] ? 1 : 0); l.kv(" pad2", g_padConnected[2] ? 1 : 0); l.kv(" pad3", g_padConnected[3] ? 1 : 0);
            logLine(l);
        }
        if (SUCCEEDED(g_lastPresent) && g_frame == 1) logStr("run: first Present OK");
        (void)lastTone;
        Sleep(16);
    }
    logStr("run: loop done");
    if (g_app.rtv) g_app.rtv->Release();
    if (g_app.swap) g_app.swap->Release();
    if (g_app.ctx) g_app.ctx->Release();
    if (g_app.dev) g_app.dev->Release();
    if (g_app.dispatcher) rel(g_app.dispatcher);
    logStr("run: end");
}

// ---- COM glue for IFrameworkViewSource / IFrameworkView ---------------------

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
static App *ownerOf(void *self) {
    AppSource *s = (AppSource *)self;
    // src and view are the first two pointers of App; owner is the width after each
    return s->owner;
}
static HRESULT STDMETHODCALLTYPE app_qi(void *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    App *a = ownerOf(self);
    if (IsEqualGUID(riid, IID_IUnknown_local) || IsEqualGUID(riid, IID_IInspectable_local)) {
        *ppv = self; app_addref(self); return S_OK;
    }
    if (IsEqualGUID(riid, IID_IFrameworkViewSource)) {
        *ppv = &a->src; app_addref(self); return S_OK;
    }
    if (IsEqualGUID(riid, IID_IFrameworkView)) {
        *ppv = &a->view; app_addref(self); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE app_addref(void *self) { App *a = ownerOf(self); return (ULONG)InterlockedIncrement(&a->ref); }
static ULONG STDMETHODCALLTYPE app_release(void *self) { App *a = ownerOf(self); return (ULONG)InterlockedDecrement(&a->ref); }
static HRESULT STDMETHODCALLTYPE app_getiids(void *, ULONG *n, IID **iids) { if (n) *n = 0; if (iids) *iids = nullptr; return S_OK; }
static HRESULT STDMETHODCALLTYPE app_getclass(void *, HSTRING *name) { if (name) *name = nullptr; return S_OK; }
static HRESULT STDMETHODCALLTYPE app_gettrust(void *, TrustLevel *level) { if (level) *level = BaseTrust; return S_OK; }
static HRESULT STDMETHODCALLTYPE app_createview(void *self, void **view) {
    if (!view) return E_POINTER;
    App *a = ownerOf(self);
    app_addref(&a->src);
    *view = &a->view;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE app_initialize(void *, void *) { logStr("app: Initialize"); return S_OK; }
static HRESULT STDMETHODCALLTYPE app_setwindow(void *self, void *window) {
    App *a = ownerOf(self);
    a->coreWindow = window;
    Line l; l.s("app: SetWindow "); l.pt(" window", window); logLine(l);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE app_load(void *, HSTRING) { logStr("app: Load"); return S_OK; }
static HRESULT STDMETHODCALLTYPE app_run(void *) { appRun(); return S_OK; }
static HRESULT STDMETHODCALLTYPE app_uninitialize(void *) { logStr("app: Uninitialize"); return S_OK; }

// Find the LocalFolder path through WinRT ApplicationData (no WinRT headers).
static int getLocalFolder(wchar_t *out, int cap) {
    void *adstat = activate(L"Windows.Storage.ApplicationData", IID_IApplicationDataStatics);
    if (!adstat) return 0;
    void *ad = nullptr;
    HRESULT hr = ((FnGet)vt(adstat)[6])(adstat, &ad);
    rel(adstat);
    if (FAILED(hr) || !ad) return 0;
    void *folder = nullptr;
    hr = ((FnGet)vt(ad)[12])(ad, &folder);
    rel(ad);
    if (FAILED(hr) || !folder) return 0;
    void *item = nullptr;
    hr = ((FnQI)vt(folder)[0])(folder, IID_IStorageItem, &item);
    rel(folder);
    if (FAILED(hr) || !item) return 0;
    HSTRING h = nullptr;
    hr = ((FnGetStr)vt(item)[12])(item, &h);
    rel(item);
    if (FAILED(hr) || !h) return 0;
    const wchar_t *p = hstr(h, nullptr);
    copyW(out, p, cap);
    WindowsDeleteString(h);
    return out[0] != 0;
}

#ifdef MAD2_UWP_HEADLESS
// Ordinary (non-UWP) harness for Proton: tests the same probe functions.
// argv[1] is the log file (default mad2-uwp-probes.log); argv[2] the folder for
// the file probe (default ".").
int main(int argc, char **argv) {
    if (argc > 1) copyW(g_logPathW, L"", MAX_PATH * 4);
    wchar_t wpath[MAX_PATH * 4];
    if (argc > 2) copyW(g_localFolder, L".", MAX_PATH * 4);
    else copyW(g_localFolder, L".", MAX_PATH * 4);
    wchar_t lpath[MAX_PATH * 4] = L"mad2-uwp-probes.log";
    if (argc > 1) { int i = 0; for (; argv[1][i] && i < MAX_PATH * 4 - 1; i++) lpath[i] = (wchar_t)(unsigned char)argv[1][i]; lpath[i] = 0; }
    copyW(wpath, lpath, MAX_PATH * 4);
    g_log = CreateFileW(wpath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) return 2;
    logStr("headless probes: start");
    logSystemInfo();
    probeMemory();
    probeException();
    probeFile(g_localFolder);
    playTone();
    logStr("headless probes: end");
    CloseHandle(g_log);
    return 0;
}
#else
// UWP executable entry.  The CRT starts main(); CoreApplication runs our view.
int main() {
    HRESULT ri = RoInitialize(RO_INIT_MULTITHREADED);      // before the first WinRT call: without it no folder, and so no log
    if (!getLocalFolder(g_localFolder, MAX_PATH * 4)) {
        logStr("warn: ApplicationData.LocalFolder path not found; logs use working dir");
        copyW(g_localFolder, L".", MAX_PATH * 4);
    }
    copyW(g_logPathW, g_localFolder, MAX_PATH * 4);
    appendW(g_logPathW, L"\\mad2-uwp-log.txt", MAX_PATH * 4);
    g_log = CreateFileFromAppW(g_logPathW, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) {
        g_log = CreateFileW(L"mad2-uwp-log.txt", GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    // without a log the app goes on: the screen says so (white and black)
    logStr("start");
    char folder8[MAX_PATH * 4]; wideToUtf8(g_localFolder, folder8, sizeof folder8);
    { Line l; l.s("log: local_folder="); l.s(folder8); logLine(l); }
    { Line l; l.s("log: RoInitialize hr=0x"); l.u((unsigned)ri, 16); logLine(l); }
    void *ca = activate(L"Windows.ApplicationModel.Core.CoreApplication", IID_ICoreApplication);
    if (!ca) { logStr("FATAL: CoreApplication activation failed"); CloseHandle(g_log); return 3; }
    ZeroMemory(&g_app, sizeof g_app);
    g_app.src.lpVtbl = kSourceVtbl; g_app.src.owner = &g_app;
    g_app.view.lpVtbl = kViewVtbl; g_app.view.owner = &g_app;
    g_app.ref = 1;
    typedef HRESULT (STDMETHODCALLTYPE *FnRun)(void *, void *);
    HRESULT rr = ((FnRun)vt(ca)[13])(ca, &g_app.src);
    { Line l; l.s("log: CoreApplication::Run hr=0x"); l.u((unsigned)rr, 16); logLine(l); }
    rel(ca);
    logStr("exit");
    CloseHandle(g_log);
    return 0;
}
#endif
