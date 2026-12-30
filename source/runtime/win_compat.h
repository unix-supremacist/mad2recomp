/* Windows (mingw-w64, PE32/i386) host layer for the native32 runtime. linux_runtime.c stays the single runtime source;
 * this header supplies the POSIX pieces it uses. Included only when _WIN32 is defined.
 * Diagnostics that depend on POSIX signals / glibc backtraces (hang alarm, crash backtrace, worker sampler) are compiled
 * to no-ops; the crash report is replaced by a vectored exception handler (mad2_win_install_crash_handler). */
#ifndef MAD2_WIN_COMPAT_H
#define MAD2_WIN_COMPAT_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <direct.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <unistd.h>
#include <malloc.h>
#include <dirent.h>
#include <wchar.h>

/* the 32-bit program: the game's addresses are its own (the 64-bit one has a block of 4 GB for them: native_host64.h) */
#if __SIZEOF_POINTER__ == 4
#define MAD2_WIN32PC 1
#endif

#ifdef MAD2_UWP
/* UWP: only the ...FromApp memory calls are in WindowsApp.lib.  No code is made at
 * run time (the translated code is already host machine code), so the executable
 * page restriction of VirtualAllocFromApp/VirtualProtectFromApp is fine. */
extern int mad2_uwp_local_folder(char *out, size_t n);
extern HMODULE mad2_uwp_load_a(const char *name);
extern HMODULE mad2_uwp_load_w(const wchar_t *name);
#define VirtualAlloc VirtualAllocFromApp
#define VirtualProtect VirtualProtectFromApp
#define LoadLibraryA(n) mad2_uwp_load_a(n)
#define LoadLibraryW(n) mad2_uwp_load_w(n)
#define LoadLibraryExA(n, h, f) mad2_uwp_load_a(n)
#define LoadLibraryExW(n, h, f) mad2_uwp_load_w(n)
#endif

/* ---- signals (no-op: the Linux build uses them for diagnostics only) ---- */
typedef struct { int si_signo; void *si_addr; } siginfo_t;
typedef int mad2_sigset_t;
#define sigset_t mad2_sigset_t
struct sigaction { void (*sa_sigaction)(int, siginfo_t *, void *); int sa_flags; sigset_t sa_mask; };
#define SA_SIGINFO 4
#define SA_RESTART 0
#ifndef SIGALRM
#define SIGALRM 14
#endif
#ifndef SIGBUS
#define SIGBUS 7
#endif
#ifndef SIGUSR1
#define SIGUSR1 10
#endif
#ifndef SIGRTMIN
#define SIGRTMIN 34
#endif
/* glibc has it, mingw does not */
static inline void *memmem(const void *h, size_t n, const void *k, size_t m) {
    const unsigned char *p = h;
    if (!m) return (void *)h;
    for (; n >= m; p++, n--) if (*p == *(const unsigned char *)k && !memcmp(p, k, m)) return (void *)p;
    return NULL;
}
static inline int sigemptyset(sigset_t *s) { *s = 0; return 0; }
static inline int sigaction(int sig, const struct sigaction *a, struct sigaction *o) { (void)sig; (void)a; (void)o; return 0; }
#define alarm(n) ((unsigned)0)
#define backtrace(buf, n) 0
#define backtrace_symbols_fd(buf, n, fd) ((void)0)
typedef struct { struct { unsigned long gregs[32]; } uc_mcontext; } ucontext_t;
#define REG_RIP 0
#define REG_EIP 0

/* ---- misc POSIX ---- */
#define SYS_gettid 0
#define syscall(...) ((long)GetCurrentThreadId())
#define _exit(c) (fprintf(stderr, "mad2-runtime: _exit(%d)\n", (int)(c)), fflush(stderr), ExitProcess((UINT)(c)))

/* ---- UTF-8 environment and paths ----
 * The launcher passes folders as Unicode; the CRT's narrow environment replaces letters outside the
 * system code page with '?'. Keep the MAD2_* environment in UTF-8 from the wide block, and convert
 * paths back to UTF-16 for file calls so a save folder with Cyrillic or Polish letters works.
 * Adapted from setLore's mad2patch v1.1 saves research (MIT, licenses/mad2patch.txt). */
static char *mad2_mbdup(const char *s) {
    size_t n = strlen(s) + 1; char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}
static char *mad2_wide_to_u8(const wchar_t *w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0) return NULL;
    char *s = malloc((size_t)n);
    if (!s || !WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL)) { free(s); return NULL; }
    return s;
}
static wchar_t *mad2_u8_to_wide(const char *s) {
    if (!s) return NULL;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
    UINT cp = CP_UTF8; DWORD fl = MB_ERR_INVALID_CHARS;
    if (n <= 0) { cp = CP_ACP; fl = 0; n = MultiByteToWideChar(cp, fl, s, -1, NULL, 0); }
    if (n <= 0) return NULL;
    wchar_t *w = malloc((size_t)n * sizeof *w);
    if (!w || MultiByteToWideChar(cp, fl, s, -1, w, n) <= 0) { free(w); return NULL; }
    return w;
}
static int mad2_win_to_errno(DWORD e) {
    switch (e) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: case ERROR_INVALID_NAME: return ENOENT;
    case ERROR_ACCESS_DENIED: case ERROR_WRITE_PROTECT: case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: return EACCES;
    case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return ENOSPC;
    case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS: return EEXIST;
    case ERROR_DIRECTORY: return EISDIR;
    case ERROR_FILENAME_EXCED_RANGE: return ENAMETOOLONG;
    case ERROR_NOT_ENOUGH_MEMORY: case ERROR_OUTOFMEMORY: return ENOMEM;
    case ERROR_TOO_MANY_OPEN_FILES: return EMFILE;
    default: return EIO;
    }
}
static struct { char *name, *val; } mad2_env_u8[256];
static int mad2_env_u8_n;
static void mad2_env_u8_load(void) {
    LPWCH env = GetEnvironmentStringsW();
    if (!env) return;
    for (const wchar_t *p = env; *p; p += wcslen(p) + 1) {
        if (wcsncmp(p, L"MAD2_", 5)) continue;
        const wchar_t *q = wcschr(p, L'=');
        if (!q || q == p || q - p >= 60) continue;
        char name[64]; int k = 0; for (; p + k < q; k++) name[k] = (char)p[k]; name[k] = 0;
        char *val = mad2_wide_to_u8(q + 1);
        if (!val) continue;
        if (val[1] == ':' && strchr(val, '\\')) {
            for (char *c = val; *c; c++) if (*c == '\\') *c = '/';
            size_t l = strlen(val); while (l > 3 && val[l - 1] == '/') val[--l] = 0;
        }
        int i; for (i = 0; i < mad2_env_u8_n; i++) if (!strcmp(mad2_env_u8[i].name, name)) {
            free(mad2_env_u8[i].val); mad2_env_u8[i].val = val; break;
        }
        if (i == mad2_env_u8_n) {
            if (mad2_env_u8_n < 256 && (mad2_env_u8[mad2_env_u8_n].name = mad2_mbdup(name))) {
                mad2_env_u8[mad2_env_u8_n].val = val; mad2_env_u8_n++;
            } else free(val);
        }
    }
    FreeEnvironmentStringsW(env);
}
static const char *mad2_getenv_u8(const char *name) {
    for (int i = 0; i < mad2_env_u8_n; i++) if (!strcmp(mad2_env_u8[i].name, name)) return mad2_env_u8[i].val;
    return getenv(name);
}
#define getenv(name) mad2_getenv_u8(name)
static int mad2_env_u8_put(const char *k, const char *v) {
    int at = -1;
    for (int i = 0; i < mad2_env_u8_n; i++) if (!strcmp(mad2_env_u8[i].name, k)) { at = i; break; }
    if (at >= 0) {
        char *nv = mad2_mbdup(v);
        if (!nv) return -1;
        free(mad2_env_u8[at].val); mad2_env_u8[at].val = nv;
    } else if (mad2_env_u8_n < 256) {
        char *nm = mad2_mbdup(k), *nv = mad2_mbdup(v);
        if (nm && nv) { mad2_env_u8[mad2_env_u8_n].name = nm; mad2_env_u8[mad2_env_u8_n].val = nv; mad2_env_u8_n++; }
        else { free(nm); free(nv); }
    }
    return _putenv_s(k, v);
}

static wchar_t *mad2_mode_wide(const char *mode) {
    size_t n = strlen(mode) + 1; wchar_t *w = malloc(n * sizeof *w);
    if (!w) return NULL;
    for (size_t i = 0; i < n; i++) w[i] = (wchar_t)(unsigned char)mode[i];
    return w;
}
static FILE *mad2_fopen_u8(const char *path, const char *mode) {
    wchar_t *wp = mad2_u8_to_wide(path), *wm = mad2_mode_wide(mode);
    if (!wp || !wm) { free(wp); free(wm); errno = EINVAL; return NULL; }
    SetLastError(0); errno = 0;
    FILE *f = _wfopen(wp, wm);
    if (!f && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wp); free(wm); return f;
}
static FILE *mad2_freopen_u8(const char *path, const char *mode, FILE *stream) {
    wchar_t *wp = mad2_u8_to_wide(path), *wm = mad2_mode_wide(mode);
    if (!wp || !wm) { free(wp); free(wm); errno = EINVAL; return NULL; }
    SetLastError(0); errno = 0;
    FILE *f = _wfreopen(wp, wm, stream);
    if (!f && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wp); free(wm); return f;
}
static int mad2_stat_u8(const char *path, struct stat *st) {
    wchar_t *wp = mad2_u8_to_wide(path);
    if (!wp) { errno = EINVAL; return -1; }
    SetLastError(0); errno = 0;
    int r = wstat(wp, st);
    if (r && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wp); return r;
}
static int mad2_mkdir_u8(const char *path, int mode) {
    (void)mode;
    wchar_t *wp = mad2_u8_to_wide(path);
    if (!wp) { errno = EINVAL; return -1; }
    SetLastError(0); errno = 0;
    int r = _wmkdir(wp);
    if (r && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wp); return r;
}
static int mad2_rename_u8(const char *from, const char *to) {
    wchar_t *wf = mad2_u8_to_wide(from), *wt = mad2_u8_to_wide(to);
    if (!wf || !wt) { free(wf); free(wt); errno = EINVAL; return -1; }
    SetLastError(0); errno = 0;
    int r = _wrename(wf, wt);
    if (r && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wf); free(wt); return r;
}
static int mad2_remove_u8(const char *path) {
    wchar_t *wp = mad2_u8_to_wide(path);
    if (!wp) { errno = EINVAL; return -1; }
    SetLastError(0); errno = 0;
    int r = _wremove(wp);
    if (r && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wp); return r;
}
static int mad2_access_u8(const char *path, int mode) {
    wchar_t *wp = mad2_u8_to_wide(path);
    if (!wp) { errno = EINVAL; return -1; }
    SetLastError(0); errno = 0;
    int r = _waccess(wp, mode);
    if (r && !errno) { DWORD e = GetLastError(); errno = e ? mad2_win_to_errno(e) : EIO; }
    free(wp); return r;
}
static DWORD mad2_win_attrs_u8(const char *path) {
    wchar_t *wp = mad2_u8_to_wide(path);
    if (!wp) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_FILE_ATTRIBUTES; }
    DWORD a = GetFileAttributesW(wp);
    if (a == INVALID_FILE_ATTRIBUTES) { DWORD e = GetLastError(); free(wp); SetLastError(e); return INVALID_FILE_ATTRIBUTES; }
    free(wp); return a;
}
static BOOL mad2_win_move_replace_u8(const char *from, const char *to) {
    wchar_t *wf = mad2_u8_to_wide(from), *wt = mad2_u8_to_wide(to);
    if (!wf || !wt) { free(wf); free(wt); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    BOOL r = MoveFileExW(wf, wt, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!r) { DWORD e = GetLastError(); free(wf); free(wt); SetLastError(e); return FALSE; }
    free(wf); free(wt); return TRUE;
}
#define mkdir(p, m) mad2_mkdir_u8(p, m)
#define fopen(p, m) mad2_fopen_u8(p, m)
#define freopen(p, m, s) mad2_freopen_u8(p, m, s)
#define stat(p, s) mad2_stat_u8(p, s)
#define lstat(p, s) mad2_stat_u8(p, s)
#define rename(a, b) mad2_rename_u8(a, b)
#define remove(p) mad2_remove_u8(p)
#define access(p, m) mad2_access_u8(p, m)

/* ---- mmap family: only the fixed-address anonymous mapping is used (native32_map); VirtualAlloc reserves+commits it ---- */
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_PRIVATE 1
#define MAP_ANONYMOUS 2
#define MAP_NORESERVE 4
#define MAP_FIXED_NOREPLACE 8
#define MAP_FAILED ((void *)-1)
static inline void *mmap(void *addr, size_t len, int prot, int flags, int fd, long off) {
    (void)flags; (void)fd; (void)off;
    if (prot == PROT_NONE) { void *r = VirtualAlloc(addr, len, MEM_RESERVE, PAGE_READWRITE); return r ? r : MAP_FAILED; }      /* only the room; mprotect makes parts of it usable */
    void *p = VirtualAlloc(addr, len, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (p) return p;
    if (addr && (p = VirtualAlloc(addr, len, MEM_COMMIT, PAGE_READWRITE))) return p;          /* claimed at the start (mad2_win_claim) */
    if (addr && VirtualFree(addr, 0, MEM_RELEASE) && (p = VirtualAlloc(addr, len, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))) return p;
    /* The guest Mad2.exe range (0x400000..0x13d3000), the stacks, strings and thread blocks are the host image's own .gx section (see below): already committed. */
    MEMORY_BASIC_INFORMATION m;
    if (addr && VirtualQuery(addr, &m, sizeof m) && m.State == MEM_COMMIT && m.Type == MEM_IMAGE &&
        (char *)addr + len <= (char *)m.AllocationBase + 0x06000000)
        return addr;
    return MAP_FAILED;
}
#define mprotect(a, n, p) (VirtualAlloc(a, n, MEM_COMMIT, PAGE_READWRITE) ? 0 : -1)
/* what is in the way at an address the game needs: for last-run.log */
static void mad2_win_who(unsigned at, size_t len) {
    MEMORY_BASIC_INFORMATION m; unsigned long long a = at, e = a + len; int n = 0;
    while (a < e && n < 12 && VirtualQuery((void *)(uintptr_t)a, &m, sizeof m)) {
        if (m.State != MEM_FREE) { char f[MAX_PATH] = ""; if (m.Type == MEM_IMAGE) GetModuleFileNameA((HMODULE)m.AllocationBase, f, sizeof f);
            fprintf(stderr, "mad2-runtime: in the way: %p, %u KB, %s %s\n", m.BaseAddress, (unsigned)(m.RegionSize >> 10), m.Type == MEM_IMAGE ? "library" : m.Type == MEM_MAPPED ? "mapped" : "private", f); n++; }
        a = (unsigned long long)(uintptr_t)m.BaseAddress + m.RegionSize; if (!m.RegionSize) break; }
    MEMORYSTATUSEX s = { sizeof s }; if (GlobalMemoryStatusEx(&s)) fprintf(stderr, "mad2-runtime: memory: %llu MB of %llu MB free, with the paging file %llu of %llu, address space %llu MB\n", s.ullAvailPhys >> 20, s.ullTotalPhys >> 20, s.ullAvailPageFile >> 20, s.ullTotalPageFile >> 20, s.ullTotalVirtual >> 20);
}

/* ---- dlfcn -> LoadLibrary/GetProcAddress ---- */
#define RTLD_NOW 0
#define RTLD_GLOBAL 0
#define RTLD_LOCAL 0
#define RTLD_LAZY 0
static inline void *dlopen(const char *name, int flags) { (void)flags; return (void *)LoadLibraryA(name); }
static inline void *dlsym(void *h, const char *sym) { return (void *)GetProcAddress((HMODULE)h, sym); }
static inline int dlclose(void *h) { return FreeLibrary((HMODULE)h) ? 0 : -1; }
static inline const char *dlerror(void) {
    static char buf[128];
    snprintf(buf, sizeof buf, "Win32 error %lu", GetLastError());
    return buf;
}

#define fsync(fd) _commit(fd)
static inline char *strcasestr(const char *h, const char *n) {
    size_t nl = strlen(n);
    if (!nl) return (char *)h;
    for (; *h; h++) if (!strncasecmp(h, n, nl)) return (char *)h;
    return NULL;
}

/* The guest executable image lives at its real addresses 0x401000..0x13d3000. Windows would put heaps there, so the host PE
 * owns the range: this bss section is linked at 0x401000 (launcher/build.go: --section-start=.gx=0x401000 with the image
 * base at 0x400000 and the host's own sections from 0x6400000). Behind the game's exe it holds the thread blocks (0x13e0000),
 * the strings (0x1400000) and the stacks (0x2400000). It must reach exactly to .text at 0x6400000: Windows starts no
 * program with a gap between two sections ("not a valid Win32 application"; Wine does). Checked after linking (checkSections). */
#ifdef MAD2_WIN32PC
__asm__(".section .gx,\"bw\"\n.p2align 12\n.globl _mad2_gx\n_mad2_gx:\n.space 0x05fff000\n.text\n");
#endif

/* GUI-launched Windows processes (and Wine's explorer) have no usable stderr: MAD2_STDERR_FILE redirects it. */
__attribute__((constructor)) static void mad2_win_stderr_init(void) {
    mad2_env_u8_load();                  /* before any getenv()/path use in constructors or main */
    const char *f = getenv("MAD2_STDERR_FILE");
    if (f && *f) { freopen(f, "w", stderr); setvbuf(stderr, NULL, _IONBF, 0); }
}

/* Crash report: the Linux build prints a glibc backtrace from a SIGSEGV handler; here a vectored handler logs the fault. */
#ifdef MAD2_WIN32PC
#define MAD2_PC_OF(c) ((c)->Eip)
#define MAD2_SP_OF(c) ((c)->Esp)
#define MAD2_FP_OF(c) ((c)->Ebp)
#else
#define MAD2_PC_OF(c) ((c)->Rip)
#define MAD2_SP_OF(c) ((c)->Rsp)
#define MAD2_FP_OF(c) ((c)->Rbp)
#endif
/* Counters for the Windows profiler (native_winprof.h): VEH calls and guest RaiseException calls. */
static unsigned mad2_winprof_veh_calls, mad2_winprof_veh_faults, mad2_winprof_veh_debug, mad2_winprof_raise_calls;
static LONG CALLBACK mad2_win_veh(PEXCEPTION_POINTERS ep) {
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code == 0x406D1388 /* SetThreadName */ || code == DBG_PRINTEXCEPTION_C || code == 0x4001000A || (code & 0xF0000000) == 0x40000000) {
        __atomic_fetch_add(&mad2_winprof_veh_debug, 1, __ATOMIC_RELAXED);
        return EXCEPTION_CONTINUE_SEARCH;
    }
    __atomic_fetch_add(&mad2_winprof_veh_calls, 1, __ATOMIC_RELAXED);
    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_STACK_OVERFLOW ||
        code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_PRIV_INSTRUCTION) __atomic_fetch_add(&mad2_winprof_veh_faults, 1, __ATOMIC_RELAXED);
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_PRIV_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT *c = ep->ContextRecord;
    HMODULE mod = NULL; char name[260] = "?";
#ifndef MAD2_UWP
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)MAD2_PC_OF(c), &mod);
    if (mod) GetModuleFileNameA(mod, name, sizeof name);
#else
    GetModuleFileNameA(NULL, name, sizeof name);
#endif
#ifndef MAD2_WIN32PC
    fprintf(stderr, "\nmad2-runtime: CRASH code=%08lx at rip=%p, %llx from the start of (%s) fault_addr=%p(%s) thread=%lu\n  rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx rsp=%llx r8=%llx r9=%llx\n",
            code, (void *)c->Rip, c->Rip - (DWORD64)mod, name, (void *)(ep->ExceptionRecord->NumberParameters > 1 ? ep->ExceptionRecord->ExceptionInformation[1] : 0),
            ep->ExceptionRecord->NumberParameters > 0 ? (ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read") : "-",
            GetCurrentThreadId(), c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi, c->Rdi, c->Rbp, c->Rsp, c->R8, c->R9);
#else
    fprintf(stderr, "\nmad2-runtime: CRASH code=%08lx at eip=%08lx (%s) fault_addr=%08lx(%s) thread=%lu\n"
            "  eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx ebp=%08lx esp=%08lx\n",
            code, c->Eip, name, (unsigned long)(ep->ExceptionRecord->NumberParameters > 1 ? ep->ExceptionRecord->ExceptionInformation[1] : 0),
            ep->ExceptionRecord->NumberParameters > 0 ? (ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read") : "-",
            GetCurrentThreadId(), c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
#endif
    fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}
#ifdef MAD2_UWP
__attribute__((constructor)) static void mad2_win_crash_init(void) { SetUnhandledExceptionFilter((LPTOP_LEVEL_EXCEPTION_FILTER)mad2_win_veh); }
#else
__attribute__((constructor)) static void mad2_win_crash_init(void) { AddVectoredExceptionHandler(1, mad2_win_veh); }
#endif

/* MAD2_HANG_ALARM=<secs>: the Windows stand-in for the Linux SIGALRM backtrace. After N seconds every thread is suspended
 * and its eip plus the code-looking words on its stack are printed (resolve with i686-w64-mingw32-addr2line / nm). */
#ifndef MAD2_UWP
#include <tlhelp32.h>
static DWORD WINAPI mad2_win_hang_thread(LPVOID arg) {
    Sleep((DWORD)(uintptr_t)arg * 1000);
    for (int round = 0; round < 3; round++) {
        DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        THREADENTRY32 te = { sizeof te };
        fprintf(stderr, "\nmad2-runtime: MAD2_HANG_ALARM round %d\n", round);
        if (snap != INVALID_HANDLE_VALUE && Thread32First(snap, &te)) do {
            if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
            HANDLE th = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
            if (!th) continue;
            if (SuspendThread(th) != (DWORD)-1) {
                CONTEXT cx; cx.ContextFlags = CONTEXT_FULL;
                if (GetThreadContext(th, &cx)) {
                    fprintf(stderr, "  thread %lu eip=%p esp=%p ebp=%p stack:", te.th32ThreadID, (void *)MAD2_PC_OF(&cx), (void *)MAD2_SP_OF(&cx), (void *)MAD2_FP_OF(&cx));
                    int shown = 0;
                    for (int k = 0; k < 400 && shown < 14; k++) {
                        DWORD v = 0; SIZE_T got = 0;
                        if (!ReadProcessMemory(GetCurrentProcess(), (void *)(MAD2_SP_OF(&cx) + 4 * k), &v, 4, &got) || got != 4) break;
                        if ((v >= 0x01400000 && v < 0x04a40000) || (v >= 0x76000000 && v < 0x7c000000)) { fprintf(stderr, " %08lx", v); shown++; }
                    }
                    fprintf(stderr, "\n");
                }
                ResumeThread(th);
            }
            CloseHandle(th);
        } while (Thread32Next(snap, &te));
        if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
        fflush(stderr);
        Sleep(2000);
    }
    return 0;
}
#endif
#ifndef setenv
static int setenv(const char *k, const char *v, int overwrite) { if (!overwrite && getenv(k)) return 0; return mad2_env_u8_put(k, v); }
#endif
/* Does this d3d9.dll work here? DXVK ends the whole program when no graphics card has what it needs (an exception nobody catches), so a second
 * process of this program tries it first: with MAD2_D3D_PROBE set it only makes the object, asks how many cards it knows, and ends. */
#ifndef MAD2_UWP
static void mad2_win_probe_abort(int sig) { (void)sig; TerminateProcess(GetCurrentProcess(), 3); }
__attribute__((constructor(101))) static void mad2_win_d3d_probe(void) {
    char lib[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("MAD2_D3D_PROBE", lib, sizeof lib);
    if (!n || n >= sizeof lib) return;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    HMODULE m = LoadLibraryA(lib);
    const char *crt[] = { "ucrtbase.dll", "msvcrt.dll" };          /* abort() must not show its window */
    for (int i = 0; i < 2; i++) {
        HMODULE c = GetModuleHandleA(crt[i]);
        void *(__cdecl *sig)(int, void (*)(int)) = c ? (void *(__cdecl *)(int, void (*)(int)))GetProcAddress(c, "signal") : NULL;
        if (sig) sig(22 /* SIGABRT */, mad2_win_probe_abort);
    }
    void *(WINAPI *make)(UINT) = m ? (void *(WINAPI *)(UINT))GetProcAddress(m, "Direct3DCreate9") : NULL;
    void *o = make ? make(32) : NULL;
    UINT cards = o ? ((UINT (WINAPI *)(void *))(*(void ***)o)[4])(o) : 0;       /* IDirect3D9::GetAdapterCount */
    TerminateProcess(GetCurrentProcess(), cards ? 0 : 2);
}
#endif
static int mad2_win_d3d_works(const char *lib) {
#ifdef MAD2_UWP
    (void)lib; return 1;                                            /* no second process in UWP */
#else
    char exe[MAX_PATH]; STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi; DWORD code = 1;
    if (!GetModuleFileNameA(NULL, exe, sizeof exe)) return 1;
    SetEnvironmentVariableA("MAD2_D3D_PROBE", lib);
    BOOL ok = CreateProcessA(exe, NULL, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    SetEnvironmentVariableA("MAD2_D3D_PROBE", NULL);
    if (!ok) return 1;                                             /* cannot ask: then just try */
    if (WaitForSingleObject(pi.hProcess, 20000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 4);
    else GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    if (code) fprintf(stderr, "mad2-native-d3d: trying %s gave code %lu\n", lib, (unsigned long)code);
    return code == 0;
#endif
}

/* Windows has no run.sh: apply the same defaults it exports (never overriding what the caller already set) and make the
 * recomp root (the folder above bin\\) the working directory so input/ and override/ resolve. Layout:
 *   <root>\\bin\\mad2.exe | mad2-retail.exe, SDL3.dll, libvkd3d-shader-1.dll   <root>\\input\\  <root>\\override[-retail]\\
 *   <root>\\Mad2Demo.exe   game files: MAD2_GAME_DIR, else <root>\\game */
#ifdef MAD2_UWP
int mad2_uwp_env_defaults(void) {
    extern int mad2_uwp_local_folder(char *out, size_t n);
    extern int mad2_uwp_package_dir(char *out, size_t n);
    extern int mad2_uwp_file_exists(const char *path);
    extern int mad2_uwp_ensure_local_dirs(void);
    char pkg[1024], local[1024], game[1200], exe[1200], b[1600];
    if (!mad2_uwp_package_dir(pkg, sizeof pkg) || !mad2_uwp_local_folder(local, sizeof local)) {
        fprintf(stderr, "mad2-uwp: cannot locate the package or LocalState\n");
        return 0;
    }
    if (!mad2_uwp_ensure_local_dirs()) return 0;
    for (char *q = local; *q; q++) if (*q == '\\') *q = '/';
    snprintf(game, sizeof game, "%s/game", pkg);
    if (!mad2_uwp_file_exists(game)) snprintf(game, sizeof game, "%s/game", local);
    snprintf(exe, sizeof exe, "%s/Mad2Demo.exe", game);
    int demo = mad2_uwp_file_exists(exe);
    if (!demo) {
        snprintf(exe, sizeof exe, "%s/Mad2.exe", game);
        if (!mad2_uwp_file_exists(exe)) {
            fprintf(stderr, "mad2-uwp: no game executable image in %s\n", game);
            return 0;
        }
    }
    setenv("MAD2_GAME_DIR", game, 0);
    setenv("MAD2_EXE_IMAGE", exe, 0);
    _putenv_s("MAD2_DEMO", demo ? "1" : "");
    snprintf(b, sizeof b, "%s/override-retail", pkg); setenv("MAD2_OVERRIDE_DIR", b, 0);
    snprintf(b, sizeof b, "%s/input/recomp-retail", pkg); setenv("MAD2_RECOMP_DIR", b, 0);
    snprintf(b, sizeof b, "%s/saves", local); setenv("MAD2_SAVE_DIR", b, 0);
    snprintf(b, sizeof b, "%s/mods", local); setenv("MAD2_MODS_DIR", b, 0);
    snprintf(b, sizeof b, "%s/my-settings.txt", local); setenv("MAD2_SETTINGS_FILE", b, 0);
    snprintf(b, sizeof b, "%s/icons/icons.bin", pkg); setenv("MAD2_ICONS_FILE", b, 0);
    snprintf(b, sizeof b, "%s/d3d11cache", local); setenv("MAD2_D3D11_CACHE", b, 0);
    setenv("MAD2_DXVK_LIB", "d3d9on11.dll", 0);
    setenv("MAD2_WINDOW_SIZE", "1920x1080", 0);
    setenv("MAD2_RETAIL", "1", 0); setenv("MAD2_ANY_LEVEL", "1", 0);
    setenv("MAD2_HAVOK_REAL", "1", 0); setenv("MAD2_AWL_INIT_FORCEC", "1", 0);
    setenv("MAD2_NATIVE_D3DX_CTAB", "1", 0); setenv("MAD2_NATIVE_D3DX_SEMANTICS", "1", 0);
    setenv("MAD2_NATIVE_D3DX_COMPILER", "libvkd3d-shader-1.dll", 0);
    setenv("MAD2_NATIVE_XINPUT", "1", 0); setenv("MAD2_KEYBOARD_PAD", "0", 0);
    setenv("MAD2_MOUSE_CAPTURE", "off", 0);
    setenv("MAD2_BOOT_EVENT2", "0xB0", 0); setenv("MAD2_BOOT_EVENT3", "0xB0", 0); setenv("MAD2_ARK_FORCE", "0", 0);
    setenv("MAD2_BOOT_EVENT3_AT", "150", 0); setenv("MAD2_BOOT_EVENT3_EVERY", "120", 0);
    return 1;
}
#else
__attribute__((constructor)) static void mad2_win_env_defaults(void) {
    wchar_t wexe[MAX_PATH];
    if (!GetModuleFileNameW(NULL, wexe, MAX_PATH)) return;
    char *wx = mad2_wide_to_u8(wexe);
    if (!wx) return;
    char exe[MAX_PATH * 4], root[MAX_PATH * 4], b[MAX_PATH * 4 + 32];
    snprintf(exe, sizeof exe, "%s", wx); free(wx);
    for (char *q = exe; *q; q++) if (*q == '\\') *q = '/';
    char *sl = strrchr(exe, '/');
    if (!sl) return;
    int retail = strstr(sl, "retail") != NULL;
    *sl = 0;
    snprintf(root, sizeof root, "%s", exe);
    char *up = strrchr(root, '/');
    if (up && (!strcasecmp(up, "/bin") || !strcasecmp(up, "/bin64"))) *up = 0; else snprintf(root, sizeof root, "%s", exe);
    if (!getenv("MAD2_ROOT_KEEPCWD")) { wchar_t *wr = mad2_u8_to_wide(root); if (wr) { SetCurrentDirectoryW(wr); free(wr); } }
    /* The launcher passes folders as Windows writes them (C:\\Games\\..). The path code compares them with '/': a '\\' kept the game
     * from finding its own folder, so nothing of the override (alchemy.xml first) was used: level "TEST", black picture. */
    for (int i = 0; _environ && _environ[i]; i++) {
        const char *e = _environ[i], *v = strchr(e, '=');
        char k[64], n[2048]; size_t l;
        if (strncmp(e, "MAD2_", 5) || !v || (size_t)(v - e) >= sizeof k || !v[1] || v[2] != ':' || (l = strlen(v + 1)) >= sizeof n || !strchr(v, '\\')) continue;
        memcpy(k, e, v - e); k[v - e] = 0; memcpy(n, v + 1, l + 1);
        for (char *q = n; *q; q++) if (*q == '\\') *q = '/';
        while (l > 3 && n[l - 1] == '/') n[--l] = 0;
        setenv(k, n, 1); i = -1;                               /* (the list may have moved; what is changed has no '\\' left) */
    }
#define D(k, v) setenv(k, v, 0)
    snprintf(b, sizeof b, "%s/game", root);                 D("MAD2_GAME_DIR", b);
    snprintf(b, sizeof b, "%s/Mad2Demo.exe", root);         D("MAD2_EXE_IMAGE", b);
    snprintf(b, sizeof b, "%s/override%s", root, retail ? "-retail" : ""); D("MAD2_OVERRIDE_DIR", b);
    D("MAD2_WINDOW_SIZE", "1024x768"); D("MAD2_DEMO", "1"); D("MAD2_HAVOK_REAL", "1"); D("MAD2_AWL_INIT_FORCEC", "1");
    D("MAD2_NATIVE_D3DX_CTAB", "1"); D("MAD2_NATIVE_D3DX_SEMANTICS", "1");
    D("MAD2_NATIVE_D3DX_COMPILER", "libvkd3d-shader-1.dll");
    D("MAD2_NATIVE_XINPUT", "1"); D("MAD2_VIRTUAL_GAMEPAD", "1"); D("MAD2_KEYBOARD_PAD", "0");
    D("MAD2_BOOT_EVENT2", "0xB0"); D("MAD2_BOOT_EVENT3", "0xB0"); D("MAD2_ARK_FORCE", "0");
    D("MAD2_BOOT_EVENT3_AT", "150"); D("MAD2_BOOT_EVENT3_EVERY", "120");
    if (retail) { D("MAD2_RETAIL", "1"); D("MAD2_ANY_LEVEL", "1"); }
#undef D
}
#endif
static void mad2_win_atexit(void) { fprintf(stderr, "mad2-runtime: process exiting (atexit) tid=%lu\n", GetCurrentThreadId()); fflush(stderr); }
__attribute__((constructor)) static void mad2_win_hang_init(void) {
    atexit(mad2_win_atexit);
#ifndef MAD2_UWP
    const char *h = getenv("MAD2_HANG_ALARM");
    if (h && atoi(h) > 0) CreateThread(NULL, 0, mad2_win_hang_thread, (LPVOID)(uintptr_t)atoi(h), 0, NULL);
#endif
}
#endif
