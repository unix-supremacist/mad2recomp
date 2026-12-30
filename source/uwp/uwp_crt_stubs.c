/* UWP runtime: replacements for the CRT/environment/process functions UWP does
 * not allow (or whose CRT import is not in the UWP list).  Compiled only into
 * the MAD2_UWP x64 build; the ordinary Linux/Windows builds do not use it.
 * Also the tiny WinRT path lookup to the app's LocalFolder (LocalState). */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winstring.h>
#include <roapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <io.h>
#include <fcntl.h>
#include <wchar.h>

/* These *FromApp calls are in WindowsApp.lib but not in mingw-w64's headers
 * of this version (same declarations as source/uwp/uwp_test.cpp). */
extern HANDLE WINAPI CreateFileFromAppW(LPCWSTR, DWORD, DWORD,
                                        LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
extern BOOL WINAPI DeleteFileFromAppW(LPCWSTR);
extern BOOL WINAPI CreateDirectoryFromAppW(LPCWSTR, LPSECURITY_ATTRIBUTES);

/* ---- a small environment table (the CRT's getenv/putenv are not UWP) ---- */
#define ENV_MAX 512
#define ENV_KEY 64
#define ENV_VAL 2048
static struct { int used; char k[ENV_KEY]; char v[ENV_VAL]; } g_env[ENV_MAX];
static int g_ro_inited;

static int env_find(const char *k) {
    if (!k) return -1;
    for (int i = 0; i < ENV_MAX; i++) if (g_env[i].used && !_stricmp(g_env[i].k, k)) return i;
    return -1;
}
char *getenv(const char *k) {
    int i = env_find(k);
    return i < 0 ? NULL : g_env[i].v;
}
errno_t _putenv_s(const char *k, const char *v) {
    if (!k || !*k) return EINVAL;
    int i = env_find(k);
    if (!v || !*v) {
        if (i >= 0) g_env[i].used = 0;
        return 0;
    }
    if (i < 0) {
        for (i = 0; i < ENV_MAX; i++) if (!g_env[i].used) break;
        if (i == ENV_MAX) return ENOMEM;
        g_env[i].used = 1;
        strncpy(g_env[i].k, k, ENV_KEY - 1); g_env[i].k[ENV_KEY - 1] = 0;
    }
    strncpy(g_env[i].v, v, ENV_VAL - 1); g_env[i].v[ENV_VAL - 1] = 0;
    return 0;
}
int setenv(const char *k, const char *v, int overwrite) {
    if (!overwrite && getenv(k)) return 0;
    return _putenv_s(k, v);
}
/* Keeps the Direct3D fast lane on unless an environment diagnostic (the same names the desktop runtime checks) is set. */
int mad2_uwp_diag_env(void) {
    for (int i = 0; i < ENV_MAX; i++) if (g_env[i].used &&
        ((!_strnicmp(g_env[i].k, "MAD2_D3D_", 9) && _strnicmp(g_env[i].k, "MAD2_D3D_DUMP_BB", 16)) || !_strnicmp(g_env[i].k, "MAD2_DBG", 8))) return 1;
    return 0;
}

/* ---- functions UWP forbids as CRT imports ---- */
int system(const char *cmd) { (void)cmd; errno = ENOSYS; return -1; }
FILE *_popen(const char *cmd, const char *mode) { (void)cmd; (void)mode; errno = ENOSYS; return NULL; }
int _pclose(FILE *f) { (void)f; errno = ENOSYS; return -1; }
FILE *tmpfile(void) { errno = ENOSYS; return NULL; }
char *tmpnam(char *s) { if (s) s[0] = 0; errno = ENOSYS; return NULL; }
char *_getcwd(char *buf, int n) { (void)buf; (void)n; errno = ENOSYS; return NULL; }

/* MinGW's pseudo-relocator calls VirtualProtect (not a UWP API); our image only
 * needs the loader's PE base relocations, so this satisfies crt2.o's reference
 * without pulling pseudo-reloc.o in. */
void _pei386_runtime_relocator(void) { }

/* UCRT startup asks for _environ; UWP's CRT page marks environment variables
 * unsupported.  Return an empty environment for the startup and keep our own
 * table in getenv/_putenv_s above. */
static char **g_empty_environ;
char ***__cdecl __p__environ(void) { return &g_empty_environ; }
void *__imp___p__environ = (void *)&__p__environ;

/* Callers compiled with dllimport go through the __imp_ pointer; provide those
 * too so the UCRT import library is never asked for these forbidden names. */
void *__imp_getenv = (void *)&getenv;
void *__imp__putenv_s = (void *)&_putenv_s;
void *__imp__popen = (void *)&_popen;
void *__imp__pclose = (void *)&_pclose;
void *__imp_system = (void *)&system;
void *__imp_tmpfile = (void *)&tmpfile;
void *__imp_tmpnam = (void *)&tmpnam;
void *__imp__getcwd = (void *)&_getcwd;

/* ---- packaged DLL loading (LoadLibrary/Ex are not UWP; LoadPackagedLibrary is) ---- */
static const wchar_t *leaf_w(const wchar_t *p) {
    if (!p) return p;
    const wchar_t *r = p;
    for (const wchar_t *q = p; *q; q++) if (*q == L'\\' || *q == L'/') r = q + 1;
    return r;
}
HMODULE mad2_uwp_load_w(const wchar_t *name) {
    if (!name || !*name) return NULL;
    return LoadPackagedLibrary(leaf_w(name), 0);
}
HMODULE mad2_uwp_load_a(const char *name) {
    if (!name || !*name) return NULL;
    wchar_t w[MAX_PATH];
    int n = MultiByteToWideChar(CP_ACP, 0, name, -1, w, MAX_PATH);
    if (n <= 0) return NULL;
    return mad2_uwp_load_w(w);
}

/* ---- the app's LocalFolder (LocalState) path through WinRT ApplicationData ---- */
static const GUID IID_ADStatics = {0x5612147b, 0xe843, 0x45e3, {0x94, 0xd8, 0x06, 0x16, 0x9e, 0x3c, 0x8e, 0x17}};
static const GUID IID_StorageItem = {0x4207a996, 0xca2f, 0x42f7, {0xbd, 0xe8, 0x8b, 0x10, 0x45, 0x7a, 0x7f, 0x30}};
typedef HRESULT (STDMETHODCALLTYPE *FnGet)(void *, void **);
typedef ULONG (STDMETHODCALLTYPE *FnRelease)(void *);
typedef HRESULT (STDMETHODCALLTYPE *FnQI)(void *, REFIID, void **);
typedef HRESULT (STDMETHODCALLTYPE *FnGetStr)(void *, HSTRING *);
static void **vt(void *o) { return o ? *(void ***)o : NULL; }

int mad2_uwp_local_folder_w(wchar_t *out, size_t n) {
    if (!out || n == 0) return 0;
    out[0] = 0;
    if (!g_ro_inited) { RoInitialize(RO_INIT_MULTITHREADED); g_ro_inited = 1; }
    static const wchar_t cls[] = L"Windows.Storage.ApplicationData";
    HSTRING h = NULL;
    if (FAILED(WindowsCreateString(cls, (UINT32)wcslen(cls), &h))) return 0;
    void *st = NULL;
    HRESULT hr = RoGetActivationFactory(h, &IID_ADStatics, &st);
    WindowsDeleteString(h);
    if (FAILED(hr) || !st) return 0;
    void *ad = NULL;
    hr = ((FnGet)vt(st)[6])(st, &ad);
    ((FnRelease)vt(st)[2])(st);
    if (FAILED(hr) || !ad) return 0;
    void *folder = NULL;
    hr = ((FnGet)vt(ad)[12])(ad, &folder);
    ((FnRelease)vt(ad)[2])(ad);
    if (FAILED(hr) || !folder) return 0;
    void *item = NULL;
    hr = ((FnQI)vt(folder)[0])(folder, &IID_StorageItem, &item);
    ((FnRelease)vt(folder)[2])(folder);
    if (FAILED(hr) || !item) return 0;
    HSTRING ph = NULL;
    hr = ((FnGetStr)vt(item)[12])(item, &ph);
    ((FnRelease)vt(item)[2])(item);
    if (FAILED(hr) || !ph) return 0;
    UINT32 len = 0;
    const wchar_t *ws = WindowsGetStringRawBuffer(ph, &len);
    if (!ws || len == 0 || len >= n) { WindowsDeleteString(ph); out[0] = 0; return 0; }
    memcpy(out, ws, (size_t)len * sizeof(wchar_t)); out[len] = 0;
    WindowsDeleteString(ph);
    while (len > 3 && (out[len - 1] == L'\\' || out[len - 1] == L'/')) out[--len] = 0;
    return 1;
}
int mad2_uwp_local_folder(char *out, size_t n) {
    if (!out || n == 0) return 0;
    out[0] = 0;
    wchar_t w[MAX_PATH * 4];
    if (!mad2_uwp_local_folder_w(w, sizeof w / sizeof w[0])) return 0;
    int got = WideCharToMultiByte(CP_ACP, 0, w, -1, out, (int)n - 1, NULL, NULL);
    if (got <= 0) { out[0] = 0; return 0; }
    out[n - 1] = 0;
    size_t l = strlen(out);
    while (l > 3 && (out[l - 1] == '\\' || out[l - 1] == '/')) out[--l] = 0;
    return 1;
}
/* The installed package folder (the exe's folder), with forward slashes. */
int mad2_uwp_package_dir(char *out, size_t n) {
    if (!out || n < 4) return 0;
    char b[MAX_PATH * 4];
    DWORD got = GetModuleFileNameA(NULL, b, sizeof b);
    if (!got || got >= sizeof b) { out[0] = 0; return 0; }
    for (char *q = b; *q; q++) if (*q == '\\') *q = '/';
    char *sl = strrchr(b, '/');
    if (sl) *sl = 0; else b[0] = 0;
    if (strlen(b) >= n) b[n - 1] = 0;
    strcpy(out, b);
    return out[0] != 0;
}
/* Create the writable folders the runtime uses (saves, mods, cache) inside
 * LocalState before any code calls mkdir/fopen on them.  _mkdir is not a
 * reliable UWP path and CreateDirectoryW is not allowed in an AppContainer;
 * CreateDirectoryFromAppW is in WindowsApp.lib. */
int mad2_uwp_ensure_dir_w(const wchar_t *dir, const wchar_t *name) {
    wchar_t path[MAX_PATH * 4];
    size_t dl = wcslen(dir), nl = wcslen(name);
    if (dl + 1 + nl >= sizeof path / sizeof path[0]) return 0;
    memcpy(path, dir, dl * sizeof(wchar_t));
    path[dl] = L'\\';
    memcpy(path + dl + 1, name, (nl + 1) * sizeof(wchar_t));
    if (CreateDirectoryFromAppW(path, NULL)) return 1;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}
int mad2_uwp_ensure_local_dirs(void) {
    wchar_t dir[MAX_PATH * 4];
    if (!mad2_uwp_local_folder_w(dir, sizeof dir / sizeof dir[0])) return 0;
    static const wchar_t *names[] = { L"saves", L"mods", L"d3d11cache" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!mad2_uwp_ensure_dir_w(dir, names[i])) return 0;
    return 1;
}
/* Redirect stderr (and stdout) to LocalState\name with CreateFileFromAppW and
 * make the stream unbuffered so every line is in the file at once: the log is
 * what comes back from the Xbox. Returns 1 and the full path in out on success. */
int mad2_uwp_log_init(const char *name, char *out, size_t n) {
    if (out && n) out[0] = 0;
    if (!g_ro_inited) { RoInitialize(RO_INIT_MULTITHREADED); g_ro_inited = 1; }
    if (!name || !*name) name = "mad2-uwp-log.txt";
    wchar_t dir[MAX_PATH * 4], path[MAX_PATH * 4];
    const wchar_t *wname = L"mad2-uwp-log.txt";
    wchar_t wnm[128]; int k = 0;
    for (; name[k] && k < 127; k++) wnm[k] = (wchar_t)(unsigned char)name[k];
    wnm[k] = 0; wname = wnm;
    HANDLE h = INVALID_HANDLE_VALUE;
    if (mad2_uwp_local_folder_w(dir, sizeof dir / sizeof dir[0])) {
        size_t dl = wcslen(dir), nl = wcslen(wname);
        if (dl + 1 + nl < sizeof path / sizeof path[0]) {
            memcpy(path, dir, dl * sizeof(wchar_t));
            path[dl] = L'\\';
            memcpy(path + dl + 1, wname, (nl + 1) * sizeof(wchar_t));
        } else path[0] = 0;
        if (path[0]) {
            h = CreateFileFromAppW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        }
    } else {
        path[0] = 0;
    }
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (out && n) WideCharToMultiByte(CP_ACP, 0, path, -1, out, (int)n - 1, NULL, NULL);
    int fd = _open_osfhandle((intptr_t)h, _O_WRONLY | _O_TEXT);
    if (fd < 0) { CloseHandle(h); return 0; }
    fflush(stdout); fflush(stderr);
    _dup2(fd, 1); _dup2(fd, 2);
    if (fd > 2) _close(fd);
    setvbuf(stdout, NULL, _IONBF, 0); setvbuf(stderr, NULL, _IONBF, 0);
    return 1;
}
int mad2_uwp_file_exists(const char *path) {
    if (!path || !*path) return 0;
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES;
}
