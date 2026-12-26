/* Mad2 32-bit Windows in-process recomp runtime.
 *
 * The translated exe runs with XM=0 (guest addresses are real 32-bit addresses)
 * against the original 32-bit Alchemy DLLs. This is the shortest path to an
 * in-game build: Windows/Wine loads the native engine, while xrc replaces the
 * game executable's code.  Calls from translated code to native code go through
 * native_bridge(), which switches to the guest register set and guest stack.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "xrc_rt.h"

extern const XrcFn xrc_fns[];
extern const unsigned xrc_nfns;

u8 *xrc_mem = 0; /* XM == 0: guest addresses are host addresses */
u32 xrc_image_base, xrc_image_end, xrc_low_base, xrc_low_end;
u32 g_last_dispatch_eip;
static CRITICAL_SECTION g_native_lock;
static int g_native_lock_ready;
volatile int xrc_gil_waiters;
XRC_THREAD u32 xrc_seg_fs, xrc_seg_gs;
XRC_THREAD XrcTls xrc_tls_v;

static void *g_image;
static u32 g_image_base;
static int g_loader_loaded;
static u32 g_guest_stack_top;

static u32 map_low_image(const u8 *file, DWORD n) {
    u32 pe = *(u32 *)(file + 0x3c);
    unsigned ns = *(u16 *)(file + pe + 6);
    unsigned osz = *(u16 *)(file + pe + 20);
    const u8 *opt = file + pe + 24;
    u32 ib = *(u32 *)(opt + 28);
    u32 size = *(u32 *)(opt + 56);
    u32 hdr = *(u32 *)(opt + 60);
    u32 want = size > 0x00600000u ? 0x00600000u : size;
    u32 mapped = 0;
    for (u32 off = 0x1000; off < want; off += 0x10000u) {
        u32 chunk = want - off; if (chunk > 0x10000u) chunk = 0x10000u;
        void *p = VirtualAlloc((LPVOID)(uintptr_t)(ib + off), chunk,
                               MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!p) {
            fprintf(stderr, "runtime: low chunk %08x+%x failed: %lu\n", ib + off, chunk, GetLastError());
            break;
        }
        mapped = off + chunk;
    }
    if (!mapped) return 0;
    const u8 *st = file + pe + 24 + osz;
    for (unsigned i = 0; i < ns; i++, st += 40) {
        u32 vsz = *(u32 *)(st + 8), va = *(u32 *)(st + 12);
        u32 rsz = *(u32 *)(st + 16), ro = *(u32 *)(st + 20);
        if (va < 0x1000u || va >= mapped) continue;
        if (vsz > mapped - va) vsz = mapped - va;
        if (rsz > vsz) rsz = vsz;
        if (ro + rsz > n) break;
        memcpy((void *)(uintptr_t)(ib + va), file + ro, rsz);
    }
    fprintf(stderr, "runtime: low image %08x..%08x (of %x) self=%p\n", ib, ib + mapped, want, GetModuleHandleA(NULL));
    return mapped;
}

/* Saved state for the native-call bridge. */
u32 g_bridge_c;
u32 g_target;
u32 g_host_esp;
u32 g_guest_ret;
u32 g_guest_after;
u32 g_res_eax, g_res_ecx, g_res_edx, g_res_ebx, g_res_esi, g_res_edi, g_res_ebp;

void native_bridge(XCtx *c, u32 target);


typedef struct BridgeFrame {
    u32 c, target, host_esp, guest_ret, guest_after;
    u32 res_eax, res_ecx, res_edx, res_ebx, res_esi, res_edi, res_ebp;
    u32 pad[4];
} BridgeFrame; /* 64 bytes */

typedef struct BridgeTls {
    u32 depth;
    u32 pad[3];
    BridgeFrame frames[32];
} BridgeTls;

static DWORD g_bridge_tls = TLS_OUT_OF_INDEXES;

static BridgeTls *bridge_tls_get(void) {
    if (g_bridge_tls == TLS_OUT_OF_INDEXES)
        g_bridge_tls = TlsAlloc();
    if (g_bridge_tls == TLS_OUT_OF_INDEXES) return NULL;
    BridgeTls *t = (BridgeTls *)TlsGetValue(g_bridge_tls);
    if (!t) {
        t = (BridgeTls *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(BridgeTls));
        if (t) TlsSetValue(g_bridge_tls, t);
    }
    static int once;
    if (!once) {
        once = 1;
        fprintf(stderr, "runtime: bridge tls idx=%lu ptr=%p tebslot=%08x\n",
                (unsigned long)g_bridge_tls, (void *)t,
                (unsigned)__readfsdword(0xE10 + 4 * g_bridge_tls));
    }
    return t;
}

static void die(const char *msg) {
    fprintf(stderr, "runtime: FATAL: %s (GetLastError=%lu)\n", msg, GetLastError());
    fflush(stderr);
    MessageBoxA(NULL, msg, "Mad2 recomp", MB_ICONERROR);
    ExitProcess(127);
}

static u32 rd32(u32 a) { return *(volatile u32 *)(uintptr_t)a; }
static void wr32(u32 a, u32 v) { *(volatile u32 *)(uintptr_t)a = v; }

static u8 *read_file(const char *path, DWORD *out_size) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(h, NULL);
    u8 *p = (u8 *)VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    DWORD got = 0;
    if (!p || !ReadFile(h, p, n, &got, NULL) || got != n) {
        CloseHandle(h);
        return NULL;
    }
    CloseHandle(h);
    *out_size = n;
    return p;
}

static void load_original_exe(void) {
    DWORD n = 0;
    u8 *file = read_file("Mad2.exe", &n);
    if (!file) die("Cannot read Mad2.exe from the game directory.");
    u32 low = map_low_image(file, n);
    xrc_low_base = 0x00400000u;
    xrc_low_end = low ? 0x00400000u + low : 0;
    if (!low) fprintf(stderr, "runtime: low image unavailable; self=%p\n", GetModuleHandleA(NULL));
    VirtualFree(file, 0, MEM_RELEASE);

    /* Map the original exe without running its entry point or resolving imports;
     * the recomp binds imports itself. DONT_RESOLVE keeps the game's SecuROM/CRT
     * init from executing inside the loader. */
    HMODULE h = LoadLibraryExA("Mad2.exe", NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!h) die("LoadLibraryEx(Mad2.exe) failed.");
    g_image = (void *)h;
    g_image_base = (u32)(uintptr_t)h;
    u8 *b = (u8 *)(uintptr_t)g_image_base;
    u32 pe = *(u32 *)(b + 0x3c);
    u8 *opt = b + pe + 24;
    u32 size = *(u32 *)(opt + 56);
    DWORD old;
    if (!VirtualProtect((LPVOID)(uintptr_t)g_image_base, size,
                        PAGE_EXECUTE_READWRITE, &old))
        fprintf(stderr, "runtime: VirtualProtect(image) failed: %lu\n", GetLastError());
    xrc_image_base = g_image_base;
    xrc_image_end = g_image_base + size;
    xrc_mem = 0;
    fprintf(stderr, "runtime: LoadLibraryEx(DONT_RESOLVE) Mad2.exe -> %08x..%08x\n",
            xrc_image_base, xrc_image_end);
}

static XFn translation_of(u32 a);
static void guest_thread_entry(void *arg);

typedef struct GuestThread {
    u32 guest;
    u32 param;
} GuestThread;

static HANDLE WINAPI my_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T stack,
                                     LPTHREAD_START_ROUTINE start, LPVOID param,
                                     DWORD flags, LPDWORD tid) {
    static HANDLE (WINAPI *real)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE,
                                 LPVOID, DWORD, LPDWORD);
    if (!real) real = (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateThread");
    u32 a = (u32)(uintptr_t)start;
    if (xrc_image_base && a >= 0x00400000u && a < xrc_image_end &&
        translation_of(a) != 0) {
        /* guest callback: run it through the translated function */
        GuestThread *g = (GuestThread *)HeapAlloc(GetProcessHeap(), 0, sizeof *g);
        if (!g) return NULL;
        g->guest = a;
        g->param = (u32)(uintptr_t)param;
        HANDLE h = real(sa, stack, (LPTHREAD_START_ROUTINE)guest_thread_entry, g, flags, tid);
        if (!h) HeapFree(GetProcessHeap(), 0, g);
        return h;
    }
    return real(sa, stack, start, param, flags, tid);
}

static u32 host_esp(void) {
    u32 sp;
    __asm__ volatile("movl %%esp, %0" : "=r"(sp));
    return sp;
}

static void guest_thread_entry(void *arg) {
    GuestThread *g = (GuestThread *)arg;
    XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = (host_esp() - 0x800u) & ~0xfu;
    c.fcw = 0x37f;
    c.mxcsr = 0x1f80;
    wr32(c.esp + 0x00, 0xfffffff0u);
    wr32(c.esp + 0x04, g->param);
    XFn f = translation_of(g->guest);
    if (f) f(&c);
    HeapFree(GetProcessHeap(), 0, g);
}

static void bind_image(u32 base, const char *label) {
    if (!base) return;
    u8 *b = (u8 *)(uintptr_t)base;
    u32 pe = *(u32 *)(b + 0x3c);
    u8 *opt = b + pe + 24;
    u32 irva = *(u32 *)(opt + 96 + 8);
    if (!irva) return;
    u8 *d = b + irva;
    unsigned nloaded = 0, nimports = 0, nmissing = 0;
    for (unsigned di = 0; di < 128; di++, d += 20) {
        u32 name_rva = *(u32 *)(d + 12), ft = *(u32 *)(d + 16);
        if (!name_rva || !ft) break;
        const char *dll = (const char *)(b + name_rva);
        HMODULE h = LoadLibraryA(dll);
        if (!h) {
            fprintf(stderr, "runtime: %s LoadLibrary(%s) failed: %lu\n", label, dll, GetLastError());
            nmissing++;
            continue;
        }
        nloaded++;
        u32 oft = *(u32 *)(d);
        u32 thunks = base + (oft ? oft : ft);
        u32 slots = base + ft;
        for (unsigned j = 0; j < 8192; j++) {
            u32 th = rd32(thunks + 4 * j);
            if (!th) break;
            FARPROC p;
            const char *iname = NULL;
            if (th & 0x80000000u)
                p = GetProcAddress(h, (LPCSTR)(uintptr_t)(th & 0xffffu));
            else {
                iname = (const char *)(uintptr_t)(base + (th & 0x7fffffffu) + 2);
                p = GetProcAddress(h, iname);
            }
            if (iname && !strcmp(iname, "CreateThread") &&
                (!_stricmp(dll, "kernel32.dll") || !_stricmp(dll, "kernel32")))
                p = (FARPROC)my_CreateThread;
            if (!p) {
                fprintf(stderr, "runtime: %s missing import %s!%u/%08x\n", label, dll, th & 0xffffu, th);
                nmissing++;
                p = (FARPROC)(uintptr_t)0;
            }
            wr32(slots + 4 * j, (u32)(uintptr_t)p);
            nimports++;
        }
    }
    fprintf(stderr, "runtime: %s loaded %u DLLs, bound %u imports, %u missing\n",
            label, nloaded, nimports, nmissing);
}

static void bind_imports(void) {
    bind_image(xrc_low_base, "low");
    bind_image(g_image_base, "image");
}

static void my_exit(int code) {
    void *ra = __builtin_return_address(0);
    fprintf(stderr, "runtime: exit(%d) called from %p\n", code, ra);
    fflush(stderr);
    static void (*real)(int);
    if (!real) real = (void *)GetProcAddress(GetModuleHandleA("msvcrt.dll"), "exit");
    if (!real) real = (void *)GetProcAddress(GetModuleHandleA("msvcr80.dll"), "exit");
    if (real) real(code);
    ExitProcess((UINT)code);
}

static BOOL WINAPI my_TerminateProcess(HANDLE h, UINT code) {
    void *ra = __builtin_return_address(0);
    fprintf(stderr, "runtime: TerminateProcess(%p,%u) called from %p\n", h, code, ra);
    fflush(stderr);
    static BOOL (WINAPI *real)(HANDLE, UINT);
    if (!real) real = (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "TerminateProcess");
    real(h, code);
    for (;;) Sleep(1000);
}

static void WINAPI my_ExitProcess(UINT code) {
    void *ra = __builtin_return_address(0);
    fprintf(stderr, "runtime: ExitProcess(%u) called from %p\n", code, ra);
    fflush(stderr);
    static void (WINAPI *real)(UINT);
    if (!real) real = (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "ExitProcess");
    real(code);
    for (;;) Sleep(1000);
}

static void patch_module_create_thread(HMODULE mod) {
    u8 *b = (u8 *)mod;
    u32 pe = *(u32 *)(b + 0x3c);
    u8 *opt = b + pe + 24;
    u32 irva = *(u32 *)(opt + 96 + 8);
    if (!irva) return;
    u8 *d = b + irva;
    for (unsigned di = 0; di < 128; di++, d += 20) {
        u32 name_rva = *(u32 *)(d + 12), ft = *(u32 *)(d + 16);
        if (!name_rva || !ft) break;
        const char *dll = (const char *)(b + name_rva);
        if (_stricmp(dll, "kernel32.dll") && _stricmp(dll, "kernel32") &&
            _stricmp(dll, "msvcrt.dll") && _stricmp(dll, "msvcr80.dll") &&
            _stricmp(dll, "msvcr80")) continue;
        u32 oft = *(u32 *)(d);
        u32 thunks = (u32)(uintptr_t)b + (oft ? oft : ft);
        u32 slots = (u32)(uintptr_t)b + ft;
        for (unsigned j = 0; j < 8192; j++) {
            u32 th = *(u32 *)(uintptr_t)(thunks + 4 * j);
            if (!th) break;
            if (th & 0x80000000u) continue;
            const char *name = (const char *)(uintptr_t)((u32)(uintptr_t)b + (th & 0x7fffffffu) + 2);
            void *repl = NULL;
            if (!strcmp(name, "CreateThread")) repl = (void *)my_CreateThread;
            if (!strcmp(name, "ExitProcess")) repl = (void *)my_ExitProcess;
            if (!strcmp(name, "TerminateProcess")) repl = (void *)my_TerminateProcess;
            if (!strcmp(name, "exit")) repl = (void *)my_exit;
            if (!repl) continue;
            DWORD old;
            if (VirtualProtect((void *)(uintptr_t)(slots + 4 * j), 4, PAGE_READWRITE, &old)) {
                *(u32 *)(uintptr_t)(slots + 4 * j) = (u32)(uintptr_t)repl;
                VirtualProtect((void *)(uintptr_t)(slots + 4 * j), 4, old, &old);
            }
        }
    }
}

static void patch_all_create_thread(void) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return;
    MODULEENTRY32 me;
    me.dwSize = sizeof me;
    if (Module32First(snap, &me)) {
        do {
            patch_module_create_thread((HMODULE)me.modBaseAddr);
        } while (Module32Next(snap, &me));
    }
    CloseHandle(snap);
}

static void setup_guest(void) {
    /* Guest TEB for xrc's fs: accesses. */
    u8 *teb = (u8 *)VirtualAlloc(NULL, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!teb) die("Cannot allocate guest TEB.");
    memset(teb, 0, 0x2000);
    u32 teb_addr = (u32)(uintptr_t)teb;
    *(u32 *)(teb + 0x00) = 0xffffffffu;
    *(u32 *)(teb + 0x04) = 0;
    *(u32 *)(teb + 0x08) = 0;
    *(u32 *)(teb + 0x18) = teb_addr;
    *(u32 *)(teb + 0x2c) = teb_addr;
    xrc_tls_v.teb = teb_addr;
    xrc_seg_fs = teb_addr;
    xrc_seg_gs = 0;
    /* Guest stack. */
    void *stk = VirtualAlloc(NULL, 0x00100000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!stk) die("Cannot allocate guest stack.");
    u32 stack_top = ((u32)(uintptr_t)stk + 0x00100000u - 0x1000u) & ~0xfu;
    *(u32 *)(teb + 0x04) = stack_top;
    *(u32 *)(teb + 0x08) = (u32)(uintptr_t)stk;
    g_guest_stack_top = stack_top;
}

static u32 guest_str(const char *s) {
    static u32 p = 0;
    static u32 end = 0;
    if (!p) {
        p = (u32)(uintptr_t)VirtualAlloc(NULL, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!p) die("Cannot allocate guest strings.");
        end = p + 0x10000;
    }
    u32 r = p;
    size_t n = strlen(s) + 1;
    if (p + n > end) die("Guest string area exhausted.");
    memcpy((void *)(uintptr_t)p, s, n);
    p += (u32)n;
    return r;
}

static XFn translation_of(u32 a) {
    unsigned lo = 0, hi = xrc_nfns;
    while (lo < hi) {
        unsigned m = (lo + hi) / 2;
        if (xrc_fns[m].addr == a) return xrc_fns[m].fn;
        if (xrc_fns[m].addr < a) lo = m + 1; else hi = m;
    }
    return 0;
}

void xrc_dispatch(XCtx *c, u32 target) {
    g_last_dispatch_eip = c->eip;
#ifdef MAD2_DLL
    static int dbg;
    if (dbg < 80) {
        char mod[MAX_PATH] = "?";
        HMODULE m = NULL;
        if (GetModuleHandleExA(4 /*FROM_ADDRESS*/, (LPCSTR)(uintptr_t)target, &m) && m)
            GetModuleFileNameA(m, mod, sizeof mod);
        fprintf(stderr, "runtime: dispatch target=%08x eip=%08x esp=%08x ra=%08x args=%08x,%08x,%08x,%08x mod=%s base=%p off=%x\n",
                target, c->eip, c->esp, (c->esp ? *(u32 *)(uintptr_t)c->esp : 0),
                (c->esp ? *(u32 *)(uintptr_t)(c->esp + 4) : 0),
                (c->esp ? *(u32 *)(uintptr_t)(c->esp + 8) : 0),
                (c->esp ? *(u32 *)(uintptr_t)(c->esp + 12) : 0),
                (c->esp ? *(u32 *)(uintptr_t)(c->esp + 16) : 0),
                mod, (void *)m, m ? target - (u32)(uintptr_t)m : 0);
        dbg++;
    }
#endif
    if (target == 0) {
        fprintf(stderr, "runtime: null dispatch target (eip=%08x)\n", c->eip);
        ExitProcess(52);
    }
    /* x87/CRT helpers around 0x403d00: not translated. */
    if (target >= 0x00403d00u && target < 0x00403e00u) {
        c->eip = *(u32 *)(uintptr_t)c->esp;
        c->esp += 4;
        c->eax = 0;
        return;
    }
    XFn f = translation_of(target);
    if (f) { f(c); return; }
    if (xrc_low_end && target >= xrc_low_base && target < xrc_low_end)
        target = xrc_low_base + (target - 0x00400000u);
    else if (target >= 0x00400000u && target < xrc_image_end)
        target = xrc_image_base + (target - 0x00400000u);
    bridge_tls_get();
    if (g_native_lock_ready) EnterCriticalSection(&g_native_lock);
    native_bridge(c, target);
    if (g_native_lock_ready) LeaveCriticalSection(&g_native_lock);
#ifdef MAD2_DLL
    static int rdbg;
    if (rdbg < 40) {
        fprintf(stderr, "runtime: ret target=%08x eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
                target, c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
        rdbg++;
    }
#endif
}

void xrc_dispatch_ic(XCtx *c, u32 target, XIc *ic) {
    XFn f = translation_of(target);
    if (f) { ic->addr = target; ic->fn = f; ic->imp = 0; }
    xrc_dispatch(c, target);
}

void xrc_imp_enter(u32 slot) { (void)slot; }
void xrc_preempt_n(XCtx *c) { c->pre_n = 0; }
void xrc_spin_yield(void) { }
void xrc_preempt(void) { }
void xrc_bad_return(XCtx *c, u32 target) {
    fprintf(stderr, "runtime: bad return from %08x (eip=%08x)\n", target, c->eip);
    ExitProcess(44);
}
void xrc_stack_bad(XCtx *c, u32 target, u32 esp, u32 want) {
    (void)c;
    fprintf(stderr, "runtime: stack mismatch after %08x: %08x != %08x\n", target, esp, want);
    ExitProcess(45);
}
void xrc_ud(XCtx *c, u32 a) {
    fprintf(stderr, "runtime: undefined instruction at %08x (eip=%08x)\n", a, c->eip);
    ExitProcess(46);
}
void xrc_int(XCtx *c, u32 n) { (void)c; fprintf(stderr, "runtime: int %02x\n", n); ExitProcess(47); }
void xrc_set_seg(XCtx *c, u32 seg, u32 sel) { (void)c; (void)seg; (void)sel; }
void xrc_flbad(u32 a) { (void)a; }

/* x86 ABI bridge. Self-contained and no C prologue. */
__attribute__((naked)) void native_bridge(XCtx *c, u32 target) {
    __asm__ volatile(
        "movl 4(%esp), %eax\n\t"            /* c */
        "movl 8(%esp), %ecx\n\t"            /* target */
        "pushl %ebx\n\t"                    /* host callee-saved */
        "pushl %esi\n\t"
        "pushl %edi\n\t"
        "pushl %ebp\n\t"
        "movl %eax, %esi\n\t"               /* c (host esi saved) */
        "movl _g_bridge_tls, %edx\n\t"
        "cmpl $64, %edx\n\t"
        "jb 10f\n\t"
        "movl %fs:0x0F94, %eax\n\t"         /* TlsExpansionSlots */
        "testl %eax, %eax\n\t"
        "jz 9f\n\t"
        "movl _g_bridge_tls, %edx\n\t"
        "subl $64, %edx\n\t"
        "movl (%eax,%edx,4), %edx\n\t"
        "jmp 11f\n\t"
        "10:\n\t"
        "movl %fs:0xE10(,%edx,4), %edx\n\t"
        "11:\n\t"
        "testl %edx, %edx\n\t"
        "jz 9f\n\t"
        "movl 0(%edx), %eax\n\t"            /* depth */
        "movl %eax, %ebx\n\t"
        "shll $6, %ebx\n\t"
        "addl $16, %ebx\n\t"
        "addl %edx, %ebx\n\t"               /* frame */
        "incl 0(%edx)\n\t"
        "movl %esi, 0(%ebx)\n\t"            /* frame.c */
        "movl %ecx, 4(%ebx)\n\t"            /* frame.target */
        "leal 16(%esp), %eax\n\t"           /* original host esp */
        "movl %eax, 8(%ebx)\n\t"
        "movl 12(%esp), %eax\n\t"
        "movl %eax, 48(%ebx)\n\t"           /* host ebx */
        "movl 8(%esp), %eax\n\t"
        "movl %eax, 52(%ebx)\n\t"           /* host esi */
        "movl 4(%esp), %eax\n\t"
        "movl %eax, 56(%ebx)\n\t"           /* host edi */
        "movl 0(%esp), %eax\n\t"
        "movl %eax, 60(%ebx)\n\t"           /* host ebp */
        "addl $16, %esp\n\t"                /* drop host saves */
        "movl 16(%esi), %ecx\n\t"           /* guest esp */
        "movl (%ecx), %eax\n\t"             /* guest ret */
        "movl %eax, 12(%ebx)\n\t"
        "movl 4(%ebx), %eax\n\t"
        "movl %eax, -4(%ecx)\n\t"           /* target below guest return slot */
        "movl %ecx, %esp\n\t"
        "addl $4, %esp\n\t"                 /* native args start at [esp+4] */
        "movl %esi, %edi\n\t"               /* c */
        "movl 0(%edi), %eax\n\t"
        "movl 4(%edi), %ecx\n\t"
        "movl 8(%edi), %edx\n\t"
        "movl 20(%edi), %ebp\n\t"
        "movl 24(%edi), %esi\n\t"
        "movl 12(%edi), %ebx\n\t"
        "movl 28(%edi), %edi\n\t"
        "call *-8(%esp)\n\t"
        "1:\n\t"
        "pushal\n\t"                        /* save native regs on guest stack */
        "movl _g_bridge_tls, %eax\n\t"
        "cmpl $64, %eax\n\t"
        "jb 12f\n\t"
        "movl %fs:0x0F94, %edx\n\t"
        "testl %edx, %edx\n\t"
        "jz 9f\n\t"
        "movl _g_bridge_tls, %eax\n\t"
        "subl $64, %eax\n\t"
        "movl (%edx,%eax,4), %edx\n\t"
        "jmp 13f\n\t"
        "12:\n\t"
        "movl %fs:0xE10(,%eax,4), %edx\n\t"
        "13:\n\t"
        "decl 0(%edx)\n\t"
        "movl 0(%edx), %eax\n\t"
        "shll $6, %eax\n\t"
        "addl $16, %eax\n\t"
        "addl %edx, %eax\n\t"               /* frame */
        "leal 32(%esp), %ecx\n\t"           /* guest_after (return slot popped) */
        "movl %ecx, 16(%eax)\n\t"
        "movl 28(%esp), %ecx\n\t"
        "movl %ecx, 20(%eax)\n\t"           /* res_eax */
        "movl 24(%esp), %ecx\n\t"
        "movl %ecx, 24(%eax)\n\t"           /* res_ecx */
        "movl 20(%esp), %ecx\n\t"
        "movl %ecx, 28(%eax)\n\t"           /* res_edx */
        "movl 16(%esp), %ecx\n\t"
        "movl %ecx, 32(%eax)\n\t"           /* res_ebx */
        "movl 4(%esp), %ecx\n\t"
        "movl %ecx, 36(%eax)\n\t"           /* res_esi */
        "movl 0(%esp), %ecx\n\t"
        "movl %ecx, 40(%eax)\n\t"           /* res_edi */
        "movl 8(%esp), %ecx\n\t"
        "movl %ecx, 44(%eax)\n\t"           /* res_ebp */
        "movl 0(%eax), %edi\n\t"            /* c */
        "movl 16(%eax), %ecx\n\t"
        "movl %ecx, 16(%edi)\n\t"           /* c->esp */
        "movl 12(%eax), %ecx\n\t"
        "movl %ecx, 32(%edi)\n\t"           /* c->eip */
        "movl 20(%eax), %ecx\n\t"
        "movl %ecx, 0(%edi)\n\t"            /* c->eax */
        "movl 24(%eax), %ecx\n\t"
        "movl %ecx, 4(%edi)\n\t"
        "movl 28(%eax), %ecx\n\t"
        "movl %ecx, 8(%edi)\n\t"
        "movl 32(%eax), %ecx\n\t"
        "movl %ecx, 12(%edi)\n\t"
        "movl 36(%eax), %ecx\n\t"
        "movl %ecx, 24(%edi)\n\t"           /* c->esi */
        "movl 40(%eax), %ecx\n\t"
        "movl %ecx, 28(%edi)\n\t"           /* c->edi */
        "movl 44(%eax), %ecx\n\t"
        "movl %ecx, 20(%edi)\n\t"           /* c->ebp */
        "movl 48(%eax), %ebx\n\t"           /* restore host callee-saved */
        "movl 52(%eax), %esi\n\t"
        "movl 56(%eax), %edi\n\t"
        "movl 60(%eax), %ebp\n\t"
        "movl 8(%eax), %esp\n\t"            /* host esp */
        "ret\n\t"
        "9:\n\t"
        "popl %ebp\n\t"
        "popl %edi\n\t"
        "popl %esi\n\t"
        "popl %ebx\n\t"
        "ret\n\t"
    );
}

static volatile XCtx *g_main_ctx;
static DWORD WINAPI watchdog_thread(LPVOID p) {
    (void)p;
    Sleep(5000);
    XCtx *c = (XCtx *)g_main_ctx;
    if (c) {
        fprintf(stderr, "runtime: watchdog: eip=%08x esp=%08x eax=%08x ecx=%08x\n",
                c->eip, c->esp, c->eax, c->ecx);
        fflush(stderr);
    }
    ExitProcess(55);
    return 0;
}

static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *r = ep->ExceptionRecord;
    CONTEXT *c = ep->ContextRecord;
    fprintf(stderr, "runtime: CRASH code=%08x addr=%p eip=%08x esp=%08x eax=%08x ecx=%08x edx=%08x info0=%p info1=%p\n",
            (unsigned)r->ExceptionCode, r->ExceptionAddress,
            (unsigned)c->Eip, (unsigned)c->Esp, (unsigned)c->Eax,
            (unsigned)c->Ecx, (unsigned)c->Edx,
            r->NumberParameters > 0 ? (void *)(uintptr_t)r->ExceptionInformation[0] : NULL,
            r->NumberParameters > 1 ? (void *)(uintptr_t)r->ExceptionInformation[1] : NULL);
    u32 *sp = (u32 *)(uintptr_t)c->Esp;
    for (int i = 0; i < 8; i++)
        fprintf(stderr, "  stack[%d]=%08x\n", i, sp ? sp[i] : 0);
    char mod[MAX_PATH] = "?";
    HMODULE m = NULL;
    if (GetModuleHandleExA(4, (LPCSTR)(uintptr_t)c->Eip, &m) && m)
        GetModuleFileNameA(m, mod, sizeof mod);
    fprintf(stderr, "runtime: crash module=%s base=%p off=%x\n", mod, (void *)m,
            m ? (unsigned)(c->Eip - (u32)(uintptr_t)m) : 0);
    if (g_main_ctx)
        fprintf(stderr, "runtime: guest ctx eip=%08x esp=%08x eax=%08x\n",
                g_main_ctx->eip, g_main_ctx->esp, g_main_ctx->eax);
    {
        FILE *g = fopen("Z:\\home\\hermes\\mad2-recomp\\work\\image_crash.bin", "wb");
        if (g) {
            fwrite((void *)(uintptr_t)0x00400000u, 1, 0x00fd14c8u, g);
            fclose(g);
        }
    }
    fflush(stderr);
    return EXCEPTION_EXECUTE_HANDLER;
}

/* Native DLLs sometimes call an exe callback through a raw guest address
 * (0x004xxxxx). Demand-map the guest page from the ASLR image and retry the
 * faulting instruction. */
static void ret_one(void);
__attribute__((naked)) static void ret_one(void) {
    __asm__ volatile("movb $1, %al\n\tret\n\t");
}

static LONG CALLBACK guest_exec_veh(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *r = ep->ExceptionRecord;
    if (r->ExceptionCode != 0xc0000005u) return EXCEPTION_CONTINUE_SEARCH;
    u32 a = (u32)(uintptr_t)r->ExceptionAddress;
    if (a == 0x00401360u) {
        ep->ContextRecord->Eip = (DWORD)(uintptr_t)ret_one;
        static volatile LONG n;
        if (InterlockedIncrement(&n) < 8)
            fprintf(stderr, "runtime: guest 401360 -> host ret_one\n");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (a > 0x00100000u && a < 0x30000000u) {
        fprintf(stderr, "runtime: VEH fault addr=%08x info0=%p info1=%p eip=%08x esp=%08x ret=%08x last_disp_eip=%08x\n",
                a, r->NumberParameters > 0 ? (void *)(uintptr_t)r->ExceptionInformation[0] : NULL,
                r->NumberParameters > 1 ? (void *)(uintptr_t)r->ExceptionInformation[1] : NULL,
                (unsigned)ep->ContextRecord->Eip, (unsigned)ep->ContextRecord->Esp,
                *(u32 *)(uintptr_t)ep->ContextRecord->Esp, g_last_dispatch_eip);
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (a >= 0x00400000u && a < xrc_image_end && xrc_image_base) {
        u32 page = a & ~0xfffu;
        u32 off = page - 0x00400000u;
        if (off + 0x1000u <= xrc_image_end - xrc_image_base) {
            void *p = VirtualAlloc((LPVOID)(uintptr_t)page, 0x1000u,
                                   MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (p) {
                memcpy(p, (void *)(uintptr_t)(xrc_image_base + off), 0x1000u);
                static volatile LONG n;
                if (InterlockedIncrement(&n) < 40)
                    fprintf(stderr, "runtime: demand-map guest page %08x (image +%x)\n", page, off);
                return EXCEPTION_CONTINUE_EXECUTION;
            }
            static volatile LONG nf;
            if (InterlockedIncrement(&nf) < 10)
                fprintf(stderr, "runtime: guest page %08x alloc failed: %lu\n", page, GetLastError());
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void call_game_main(void) {
    XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = (host_esp() - 0x800u) & ~0xfu;
    c.fcw = 0x37f;
    c.mxcsr = 0x1f80;
    wr32(c.esp + 0x00, 0xfffffff0u);
    wr32(c.esp + 0x04, 1);
    wr32(c.esp + 0x08, guest_str("Mad2.exe"));
    wr32(c.esp + 0x0c, 0);
    XFn f = translation_of(0x004021d0u);
    if (!f) die("No translation for game_main 004021d0.");
    g_main_ctx = &c;
    CreateThread(NULL, 0, watchdog_thread, NULL, 0, NULL);
    fprintf(stderr, "runtime: entering game_main 004021d0\n");
    f(&c);
    g_main_ctx = NULL;
    fprintf(stderr, "runtime: game_main returned eax=%08x eip=%08x\n", c.eax, c.eip);
}

#ifndef MAD2_DLL
int main(int argc, char **argv) {
    (void)argc; (void)argv;
    load_original_exe();
    fprintf(stderr, "runtime: original image base=%08x\n", g_image_base);
    setup_guest();
    bind_imports();
    patch_all_create_thread();
    call_game_main();
    return 0;
}

/* No CRT startup: map the low image before any CRT/heap allocation can take the
 * 0x400000 region. The rest of the runtime uses only Win32 and msvcrt calls. */
void entry(void) {
    SetUnhandledExceptionFilter(crash_filter);
    AddVectoredExceptionHandler(1, guest_exec_veh);
    if (!g_native_lock_ready) { InitializeCriticalSection(&g_native_lock); g_native_lock_ready = 1; }
    int rc = main(1, NULL);
    ExitProcess((UINT)rc);
}
#else
/* Win32Utils.dll proxy: the original exe is already mapped at 0x400000. */
__declspec(dllexport) void RunRecomp(void);
/* CRT calls this in place of the original main. Give the translated game its
 * own guest stack; the game never needs to return into CRT startup. */

typedef void (WINAPI *RaiseExceptionFn)(DWORD, DWORD, DWORD, const ULONG_PTR *);
static RaiseExceptionFn g_real_RaiseException;

static void WINAPI my_RaiseException(DWORD code, DWORD flags, DWORD nargs,
                                     const ULONG_PTR *args) {
    if (code == 0x406D1388u) return; /* MSVC SetThreadName: not needed */
    if (g_real_RaiseException)
        g_real_RaiseException(code, flags, nargs, args);
}

__attribute__((naked)) static void ret_stub(void) {
    __asm__ volatile("ret");
}

static void patch_iat_slot(u32 slot, void *target) {
    DWORD old;
    if (!VirtualProtect((void *)(uintptr_t)slot, 4, PAGE_EXECUTE_READWRITE, &old)) return;
    *(u32 *)(uintptr_t)slot = (u32)(uintptr_t)target;
    VirtualProtect((void *)(uintptr_t)slot, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)slot, 4);
    fprintf(stderr, "runtime: patched IAT %08x -> %p\n", slot, target);
}

static void dump_securom(void) {
    FILE *f = fopen("Z:\\home\\hermes\\mad2-recomp\\work\\securom.bin", "wb");
    if (!f) return;
    fwrite((void *)(uintptr_t)0x00a2d000u, 1, 0x00fd14c8u - 0x00a2d000u, f);
    fclose(f);
    FILE *g = fopen("Z:\\home\\hermes\\mad2-recomp\\work\\image_runtime.bin", "wb");
    if (!g) return;
    fwrite((void *)(uintptr_t)0x00400000u, 1, 0x00fd14c8u, g);
    fclose(g);
    fprintf(stderr, "runtime: dumped .securom and image\n");
}

static void hook_raise_exception(void) {
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    fprintf(stderr, "runtime: RaiseException hook: k32=%p\n", (void*)k32);
    if (!k32) return;
    void *p = (void *)GetProcAddress(k32, "RaiseException");
    fprintf(stderr, "runtime: RaiseException hook: p=%p err=%lu\n", p, GetLastError());
    if (!p) return;
    HMODULE kb = GetModuleHandleA("kernelbase.dll");
    g_real_RaiseException = kb ? (RaiseExceptionFn)GetProcAddress(kb, "RaiseException") : 0;
    if (!g_real_RaiseException) g_real_RaiseException = (RaiseExceptionFn)p;
    DWORD old;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return;
    unsigned char *b = (unsigned char *)p;
    b[0] = 0xe9;
    int32_t rel = (int32_t)((intptr_t)my_RaiseException - (intptr_t)(b + 5));
    memcpy(b + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    fprintf(stderr, "runtime: RaiseException hook installed at %p\n", p);
}


static u8 g_bp_orig;
static int g_bp_logs;
static LONG CALLBACK bp_veh(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *r = ep->ExceptionRecord;
    CONTEXT *c = ep->ContextRecord;
    if (r->ExceptionCode == EXCEPTION_BREAKPOINT && (u32)c->Eip == 0x004034acu) {
        if (g_bp_logs < 12) {
            fprintf(stderr, "runtime: BP 4034ac hit esp=%08x eax=%08x ecx=%08x edx=%08x\n",
                    (unsigned)c->Esp, (unsigned)c->Eax, (unsigned)c->Ecx, (unsigned)c->Edx);
            u32 *sp = (u32 *)(uintptr_t)c->Esp;
            for (int i = 0; i < 24; i++)
                fprintf(stderr, "  bpstack[%d]=%08x\n", i, sp ? sp[i] : 0);
            fflush(stderr);
            g_bp_logs++;
        }
        DWORD old;
        VirtualProtect((void *)(uintptr_t)0x004034acu, 1, PAGE_EXECUTE_READWRITE, &old);
        *(u8 *)(uintptr_t)0x004034acu = g_bp_orig;
        FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)0x004034acu, 1);
        c->EFlags |= 0x100u; /* single-step so we can put the breakpoint back */
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r->ExceptionCode == EXCEPTION_SINGLE_STEP && g_bp_orig) {
        DWORD old;
        VirtualProtect((void *)(uintptr_t)0x004034acu, 1, PAGE_EXECUTE_READWRITE, &old);
        *(u8 *)(uintptr_t)0x004034acu = 0xcc;
        FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)0x004034acu, 1);
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void install_bp_4034ac(void) {
    DWORD old;
    if (!VirtualProtect((void *)(uintptr_t)0x004034acu, 1, PAGE_EXECUTE_READWRITE, &old)) return;
    g_bp_orig = *(u8 *)(uintptr_t)0x004034acu;
    *(u8 *)(uintptr_t)0x004034acu = 0xcc;
    FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)0x004034acu, 1);
    AddVectoredExceptionHandler(1, bp_veh);
    fprintf(stderr, "runtime: breakpoint at 4034ac installed (orig=%02x)\n", g_bp_orig);
}

static void RunGame(void) {
    fprintf(stderr, "runtime: RunGame entered\n");
    dump_securom();
    install_bp_4034ac();
    XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = (host_esp() - 0x800u) & ~0xfu;
    c.fcw = 0x37f;
    c.mxcsr = 0x1f80;
    wr32(c.esp + 0x00, 0xfffffff0u);
    wr32(c.esp + 0x04, 1);
    wr32(c.esp + 0x08, guest_str("Mad2.exe"));
    XFn f = translation_of(0x004021d0u);
    if (!f) ExitProcess(71);
    f(&c);
    ExitProcess(0);
}

static void patch_entry_at(u32 addr, void *target) {
    unsigned char *p = (unsigned char *)(uintptr_t)addr;
    DWORD old;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) {
        fprintf(stderr, "runtime: patch %08x protect failed %lu\n", addr, GetLastError());
        return;
    }
    fprintf(stderr, "runtime: patch %08x old=%02x%02x%02x%02x%02x\n", addr, p[0],p[1],p[2],p[3],p[4]);
    p[0] = 0xe9;
    int32_t rel = (int32_t)((intptr_t)target - (intptr_t)(p + 5));
    memcpy(p + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    fprintf(stderr, "runtime: patch %08x now=%02x%02x%02x%02x%02x\n", addr, p[0],p[1],p[2],p[3],p[4]);
}

static void patch_game_entry(void) {
    patch_entry_at(0x004040b7u, RunRecomp);
    patch_entry_at(0x004021d0u, RunGame);
}

__declspec(dllexport) void RunRecomp(void) {
    SetUnhandledExceptionFilter(crash_filter);
    AddVectoredExceptionHandler(1, guest_exec_veh);
    if (!g_native_lock_ready) { InitializeCriticalSection(&g_native_lock); g_native_lock_ready = 1; }
    xrc_image_base = 0x00400000u;
    xrc_image_end = 0x00400000u + 0x00fd14c8u;
    xrc_low_base = 0x00400000u;
    xrc_low_end = 0;
    xrc_mem = 0;
    patch_iat_slot(0x00405140u, (void *)ret_stub);
    hook_raise_exception();
    setup_guest();
    patch_all_create_thread();
    fprintf(stderr, "runtime: calling translated main directly\n");
    RunGame();
    ExitProcess(0);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID reserved) {
    (void)h; (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        fprintf(stderr, "runtime: DllMain attach, patching entry/main\n");
        patch_game_entry();
        fprintf(stderr, "runtime: DllMain patched\n");
    }
    return TRUE;
}
#endif
