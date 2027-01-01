/* Mad2 multi-module recomp bring-up runtime (Linux x86-64).
 *
 * Loads the rebased Alchemy/game DLLs into xrc's 4 GB guest block, resolves
 * imports between translated modules by export name, binds external imports to
 * diagnostic stubs, and calls each module's DllMain. It is intentionally a
 * bring-up harness: an unimplemented external import stops with a precise
 * module/name/address report instead of pretending to run.
 */
/* MAD2_VERBOSE=1: also log what happens many times a second or for every texture */
#define MAD2_VERBOSE ({ static int v_ = -1; if (v_ < 0) { const char *e_ = getenv("MAD2_VERBOSE"); v_ = e_ && *e_ && *e_ != '0'; } v_; })
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <errno.h>
#ifdef _WIN32
#include "win_compat.h"
#else
#include <sys/resource.h>
#include <signal.h>
#include <time.h>
#include <pthread.h>
#include <dirent.h>
#include <sys/stat.h>
#include <setjmp.h>
#include <ucontext.h>
#include <sys/mman.h>
#ifdef __ANDROID__
#include "native_android.h"
#else
#include <execinfo.h>
#endif
#include <unistd.h>
#include <sys/syscall.h>
#endif
#include "xrc_rt.h"
#ifdef __SSE2__
#include <emmintrin.h>
#endif

/* The environment never changes after start (nothing calls setenv), and the
 * dispatcher below is entered for every guest import, so cache getenv() by
 * string-literal address. Profiling showed getenv + strncmp at ~25% of CPU. */
static unsigned short mad2_fcw_init(void);
static const char *mad2_getenv_cached(const char *name) {
    static struct { const char *key; const char *val; } tab[512];
    unsigned h = (unsigned)(((uintptr_t)name >> 2) * 2654435761u) & 511u;
    for (unsigned n = 0; n < 512; ++n, h = (h + 1) & 511u) {
        if (__atomic_load_n(&tab[h].key, __ATOMIC_ACQUIRE) == name) return tab[h].val;
        if (!tab[h].key) {
            /* Publish key only after val is stored (workers read concurrently);
             * the lock serialises inserts, readers stay lock-free. */
            static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
            const char *v = getenv(name);
            pthread_mutex_lock(&mu);
            if (!tab[h].key) {
                tab[h].val = v;
                __atomic_store_n(&tab[h].key, name, __ATOMIC_RELEASE);
                pthread_mutex_unlock(&mu);
                return v;
            }
            pthread_mutex_unlock(&mu);
            /* Slot was taken meanwhile: same key -> done, else keep probing. */
            if (__atomic_load_n(&tab[h].key, __ATOMIC_ACQUIRE) == name) return tab[h].val;
        }
    }
    return getenv(name);
}
/* Literal names: one lazily-filled static per call site (a load + branch), instead of a hash probe per call. */
#define getenv(n) __extension__ ({ const char *_gv; \
    if (__builtin_constant_p(n)) { static const char *_sv; static char _si; \
        if (__atomic_load_n(&_si, __ATOMIC_ACQUIRE)) _gv = _sv; \
        else { _gv = mad2_getenv_cached(n); _sv = _gv; __atomic_store_n(&_si, 1, __ATOMIC_RELEASE); } } \
    else _gv = mad2_getenv_cached(n); _gv; })

#include "modules_generated.h"
#ifdef MAD2_NATIVE32
#include "native_where.h"
#include "native_sync.h"
#endif

/* MAD2_DISPATCH_HIST: sample every 512th dispatch into 1 MB buckets keyed by
 * target and by caller (ra); the alarm dumps the tops. No unwinder can cross
 * XRC's frames, but the dispatcher sees every call - the hot pages name the
 * hot code directly. */
static u32 g_dhist_t[4096], g_dhist_r[4096];
static unsigned g_dhist_n;
static int g_trace_dispatch;


/* Debug aid: MAD2_HANG_ALARM=<secs> dumps a native backtrace (the XRC guest
 * call chain is native frames, so xf_* symbols identify the spinning code)
 * and exits, instead of hanging forever with no diagnostics. */
static void on_debug_alarm(int sig, siginfo_t *si, void *ctx) {
    (void)sig; (void)si; (void)ctx;
    /* MAD2_HANG_SAMPLES: turn the one-shot hang alarm into a self-sampler -
     * N backtraces one second apart, naming what the hot threads run on.
     * The first dump is the armed alarm; the rest are re-armed here. */
    static int samples_left, in_dump;
    if (!samples_left) {
        const char *s = getenv("MAD2_HANG_SAMPLES");
        samples_left = s ? atoi(s) : 1;
    }
    if (in_dump) return;
    in_dump = 1;
    void *bt[80];
    int n = backtrace(bt, 80);
    fprintf(stderr, "\nmad2-runtime: MAD2_HANG_ALARM frame; backtrace (%d frames):\n", n);
    fflush(stderr);
    backtrace_symbols_fd(bt, n, 2);
    mad2_sync_stats_dump("hang alarm");
    in_dump = 0;
    if (--samples_left > 0) {
        alarm(1);
        return;
    }
    if (getenv("MAD2_DISPATCH_HIST")) {
        fprintf(stderr, "mad2-runtime: dispatch histogram (1MB buckets, every 512th call):\n");
        for (int pass = 0; pass < 2; pass++) {
            u32 *h = pass ? g_dhist_r : g_dhist_t;
            fprintf(stderr, pass ? "  callers:\n" : "  targets:\n");
            for (int k = 0; k < 12; k++) {
                u32 best = 0, bi = 0;
                for (u32 i = 0; i < 4096; i++)
                    if (h[i] > best) { best = h[i]; bi = i; }
                if (!best) break;
                fprintf(stderr, "    %08x-%08x: %u\n", bi << 20, (bi + 1) << 20, best);
                h[bi] = 0;
            }
        }
        fflush(stderr);
    }
    _exit(99);
}

#ifdef MAD2_NATIVE32
/* Identity guest pointers, portable XRC dispatcher (NOT XRC_INGAME). */
#define GUEST_BASE 0ull
#ifdef MAD2_WIN32PC   /* all inside this program's own image, behind the game's exe (win_compat.h, .gx): a real Windows puts its libraries at 0x6f000000-0x78000000, at other places after every boot, and what it holds cannot be mapped */
#define STACK_TOP 0x06400000u
#define GUEST_STR_START 0x01400000u
#define GUEST_STR_LIMIT 0x02400000u
#define GUEST_TLS_ARRAY 0x013e0000u
#else
#define STACK_TOP 0x70000000u
#define GUEST_STR_START 0x71000000u
#define GUEST_STR_LIMIT 0x72000000u
#define GUEST_TLS_ARRAY 0x72000000u
#endif
#else
#define GUEST_BASE 0x7fff0000ull
#define STACK_TOP 0xf0000000u
#define GUEST_STR_START 0xfd000000u
#define GUEST_STR_LIMIT 0xfe000000u
#define GUEST_TLS_ARRAY 0xfd800000u
#endif
#define GUEST_SIZE (4ull << 30)
#ifdef MAD2_WIN32PC
#define TEB_ADDR 0x013f0000u
#else
#define TEB_ADDR 0x7ffe0000u
#endif
#define STUB_BASE 0xfe000000u
#define STUB_STRIDE 16u
#define MAX_STUBS 8192u
#define MAX_IMPORTS_PER_MODULE 4096u

u8 *xrc_mem = (u8 *)(uintptr_t)GUEST_BASE;
static pthread_t g_guest_main_tid;
#include "native_host64.h"
volatile int xrc_gil_waiters;
XRC_THREAD u32 xrc_seg_fs, xrc_seg_gs;
XRC_THREAD XrcTls xrc_tls_v;
static time_t start_monotonic;

typedef struct {
    char dll[64];
    char name[160];
    u32 slot;
    u32 target;
} Import;

typedef struct {
    char name[160];
    u32 addr;
    u32 ordinal;
    unsigned forwarded;
} Export;

typedef struct {
    const Mad2ModuleDesc *desc;
    char name[64];
    u32 base, size, entry;
    Import *imports;
    unsigned nimports;
    Export *exports;
    unsigned nexports;
} Module;

static Module modules[MAD2_MODULE_COUNT];
static unsigned nmodules;
static unsigned char *file_images[MAD2_MODULE_COUNT];
static size_t file_sizes[MAD2_MODULE_COUNT];

typedef struct {
    char dll[64];
    char name[160];
    unsigned short nlen, dlen;   /* strlen+1, filled lazily by imported() */
} Stub;
static Stub stubs[MAX_STUBS];
static unsigned g_stub_calls[MAX_STUBS];   /* per-import call counts (reported with the fps line when MAD2_IMPORT_HIST=1) */
static unsigned nstubs;

static volatile u32 g_trace_eip;
/* Guest window state belongs to the platform layer, not a GPU COM object. */
static u32 g_wnd_style = 0x00cf0000u, g_wnd_exstyle, g_wnd_userdata, g_wnd_proc, g_hwnd;
static int g_wnd_created;
static char *g_wnd_title;
static u32 g_class_hicon, g_class_hcursor;
/* dispatch ring: the last 64 call targets, dumped on fatal paths so a
 * silent translated-code misbalance (bad return / no translation) shows
 * its exact call chain. (Dump window is the last DUMP_N entries.) */
#define MAD2_RING_N 1024
static u32 g_disp_ring[MAD2_RING_N];
static u32 g_disp_ra[MAD2_RING_N];
static unsigned g_disp_n;
static void die(const char *msg) {
    fprintf(stderr, "mad2-runtime: %s\n", msg);
    exit(127);
}
#if defined(__i386__)
#define MAD2_HOST_PC(ctx) ((unsigned long)((ucontext_t *)(ctx))->uc_mcontext.gregs[REG_EIP])
#elif defined(__x86_64__)
#define MAD2_HOST_PC(ctx) ((unsigned long)((ucontext_t *)(ctx))->uc_mcontext.gregs[REG_RIP])
#else
#define MAD2_HOST_PC(ctx) ((unsigned long)((ucontext_t *)(ctx))->uc_mcontext.pc)
#endif
static void on_alarm(int sig, siginfo_t *si, void *ctx) {
    (void)sig;
    (void)si;
    ucontext_t *uc = (ucontext_t *)ctx;
#if defined(__x86_64__)
    unsigned long rip = (unsigned long)uc->uc_mcontext.gregs[REG_RIP];
#else
    unsigned long rip = 0;
#endif
    fprintf(stderr, "mad2-runtime: watchdog: last dispatch eip=%08x host_rip=%lx\n",
            g_trace_eip, rip);
    _Exit(53);
}

static u32 rd32(u32 a) { return *(volatile u32 *)(xrc_mem + a); }
static u8 rd8(u32 a) { return *(volatile u8 *)(xrc_mem + a); }
static void wr32(u32 a, u32 v) { *(volatile u32 *)(xrc_mem + a) = v; }
static void wr16(u32 a, u32 v) { *(volatile u16 *)(xrc_mem + a) = (u16)v; }
static u16 rd16(u32 a) { return *(volatile u16 *)(xrc_mem + a); }
/* guest file handles (0x70020000+idx*4) -> host FILE* */
#define MAD2_MAX_FH 1024
static __thread u32 g_tl_last_error;   /* GetLastError: set by failed host file calls, read by the engine (e.g. save open/read/write errors) */
static FILE *g_fh[MAD2_MAX_FH];
static char g_fh_name[MAD2_MAX_FH][256];
/* Save files are written to <name>.tmp and renamed over the real file when closed (source/runtime/linux_runtime.c CreateFile/CloseHandle). */
static char g_fh_atomic_tmp[MAD2_MAX_FH][512], g_fh_atomic_final[MAD2_MAX_FH][512];
#include "native_pool.h"
static Mad2Pk *g_pk[MAD2_MAX_FH];   /* level and stream files of an install: g_fh is the list of pieces, the contents come from here */
/* Boot-progress streaming state per file handle (.BLD/.ARC archives). */
static unsigned char fh_stream_flag[MAD2_MAX_FH];
static unsigned long long fh_stream_done[MAD2_MAX_FH], fh_stream_size[MAD2_MAX_FH];
static unsigned fh_stream_pct[MAD2_MAX_FH];
#define MAD2_MAX_FIND 16
struct find_state { DIR *d; char ext[16]; int want_all; };
static struct find_state g_find[MAD2_MAX_FIND];
static int find_slot_of(u32 h) {
    u32 i = (h - 0x70080000u) / 4;
    return (h >= 0x70080000u && i < MAD2_MAX_FIND && g_find[i].d) ? (int)i : -1;
}
static FILE *mad2_fh(u32 h) {
    u32 idx = (h - 0x70020000u) / 4;
    return (h >= 0x70020000u && idx < MAD2_MAX_FH) ? g_fh[idx] : NULL;
}
static const char *gstr(u32 a) { return (const char *)(xrc_mem + a); }

static u32 guest_str(const char *s) {
    static u32 p = GUEST_STR_START;
    u32 r = p;
    size_t n = strlen(s) + 1;
    if (p + n >= GUEST_STR_LIMIT) die("guest string arena exhausted");
    memcpy(xrc_mem + p, s, n);
    p += (u32)n;
    return r;
}

#ifdef MAD2_NATIVE32
#ifdef _WIN32
static u32 g_heap_limit;
#endif
static void native32_map(u32 base, u32 size, const char *label) {
    size_t length = ((size_t)size + 0xfff) & ~(size_t)0xfff;
#ifdef MAD2_HOST64   /* a part of the block mad2_reserve_guest got */
    void *p = xrc_mem + base;
    if (mprotect(p, length, PROT_READ | PROT_WRITE)) {
#else
    void *p = mmap((void *)(uintptr_t)base, length, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED || (uintptr_t)p != base) {
#endif
        fprintf(stderr, "mad2-runtime: native32 mapping %s at %08x length %zx failed: ", label, base, length);
#ifdef _WIN32
        fprintf(stderr, "Windows error %lu\n", GetLastError()); mad2_win_who(base, length);
#else
        perror("mmap");
#endif
        exit(2);
    }
}
#endif

static void copy_pe(Module *m, unsigned idx) {
    unsigned char *b = file_images[idx];
    size_t n = file_sizes[idx];
    if (n < 0x100) die("PE file too small");
    if (b[0] != 'M' || b[1] != 'Z') die("not a PE image");
    u32 pe = *(u32 *)(b + 0x3c);
    if (memcmp(b + pe, "PE\0\0", 4)) die("bad PE signature");
    unsigned ns = *(u16 *)(b + pe + 6);
    unsigned osz = *(u16 *)(b + pe + 20);
    unsigned char *opt = b + pe + 24;
    u32 size = *(u32 *)(opt + 56);
    u32 hdr = *(u32 *)(opt + 60);
    if (size > m->size) die("PE SizeOfImage exceeds manifest size");
#ifdef MAD2_WIN32PC
    /* The guest exe lives inside the host image (.gx section, see win_compat.h): its first page is the host's own PE header
     * (read-only) and the section is a copy-on-write image mapping. Make the whole range plainly writable. */
    { DWORD old; VirtualProtect((void *)(uintptr_t)m->base, size > 0x13d3000u - 0x400000u && m->base == 0x400000u ? 0x13d3000u - 0x400000u : size, PAGE_READWRITE, &old); }
#endif
    memset(xrc_mem + m->base, 0, m->size);
    memcpy(xrc_mem + m->base, b, hdr < size ? hdr : size);
    unsigned char *st = b + pe + 24 + osz;
    for (unsigned i = 0; i < ns; i++, st += 40) {
        u32 vsz = *(u32 *)(st + 8), va = *(u32 *)(st + 12);
        u32 rsz = *(u32 *)(st + 16), ro = *(u32 *)(st + 20);
        if (va >= size || vsz > size - va) die("section outside image");
        size_t copy = rsz < vsz ? rsz : vsz;
        if (ro + copy > n) die("section outside file");
        memcpy(xrc_mem + m->base + va, b + ro, copy);
    }
}

static void read_exports(Module *m, unsigned idx) {
    unsigned char *b = file_images[idx];
    u32 pe = *(u32 *)(b + 0x3c);
    unsigned char *opt = b + pe + 24;
    u32 drva = *(u32 *)(opt + 96);
    if (!drva) return;
    u32 dsz = *(u32 *)(opt + 100);
    u32 o = m->base + drva;
    u32 n = rd32(o + 0x18);
    u32 funcs = rd32(o + 0x1c), names = rd32(o + 0x20), ords = rd32(o + 0x24);
    if (!n || !funcs || !names || !ords) return;
    u32 fo = m->base + funcs, no = m->base + names, oo = m->base + ords;
    m->exports = calloc(n, sizeof(Export));
    if (!m->exports) die("out of memory for exports");
    for (u32 i = 0; i < n; i++) {
        u32 nr = rd32(no + 4 * i);
        if (!nr) continue;
        const char *name = gstr(m->base + nr);
        u16 ord = *(u16 *)(xrc_mem + oo + 2 * i);
        u32 rva = rd32(fo + 4 * ord);
        Export *e = &m->exports[m->nexports++];
        snprintf(e->name, sizeof e->name, "%s", name);
        e->addr = m->base + rva;
        e->ordinal = ord;
        e->forwarded = (rva >= drva && rva < drva + dsz);
    }
    fprintf(stderr, "  %-28s exports=%u\n", m->name, m->nexports);
}

static const char *leaf_name(const char *name);

static void read_imports(Module *m, unsigned idx) {
    unsigned char *b = file_images[idx];
    u32 pe = *(u32 *)(b + 0x3c);
    unsigned char *opt = b + pe + 24;
    u32 irva = *(u32 *)(opt + 96 + 8);
    if (!irva) return;
    u32 d = m->base + irva;
    m->imports = calloc(MAX_IMPORTS_PER_MODULE, sizeof(Import));
    if (!m->imports) die("out of memory for imports");
    for (unsigned di = 0; di < 64; di++) {
        u32 oft = rd32(d + di * 20);
        u32 name_rva = rd32(d + di * 20 + 12);
        u32 ft = rd32(d + di * 20 + 16);
        if (!name_rva || !ft) break;
        const char *dll = gstr(m->base + name_rva);
        u32 thunks = m->base + (oft ? oft : ft);
        u32 slots = m->base + ft;
        for (unsigned j = 0; thunks && j < 4096; j++) {
            u32 th = rd32(thunks + 4 * j);
            if (!th) break;
            if (m->nimports >= MAX_IMPORTS_PER_MODULE) die("too many imports");
            Import *im = &m->imports[m->nimports++];
            snprintf(im->dll, sizeof im->dll, "%s", leaf_name(dll));
            if (th & 0x80000000u)
                snprintf(im->name, sizeof im->name, "#%u", th & 0xffffu);
            else
                snprintf(im->name, sizeof im->name, "%s", gstr(m->base + (th & 0x7fffffffu) + 2));
            im->slot = slots + 4 * j;
            im->target = 0;
        }
    }
    fprintf(stderr, "  %-28s imports=%u\n", m->name, m->nimports);
}

/* Windows callers pass full paths ("C:\\...\\CommonPlugins\\X.dll") in the
 * import table and to LoadLibrary; only the leaf name identifies a module. */
static const char *leaf_name(const char *name) {
    const char *leaf = name;
    for (const char *p = name; *p; p++)
        if (*p == '\\' || *p == '/') leaf = p + 1;
    return leaf;
}

static Module *module_by_name(const char *name) {
    if (!name) return NULL;
    const char *leaf = leaf_name(name);
    for (unsigned i = 0; i < nmodules; i++)
        if (!strcasecmp(modules[i].name, leaf)) return &modules[i];
    return NULL;
}

static Export *find_export(Module *m, const char *name, u32 ordinal) {
    for (unsigned i = 0; i < m->nexports; i++) {
        if (name && name[0] != '#' && !strcmp(m->exports[i].name, name)) return &m->exports[i];
        if (name && name[0] == '#' && m->exports[i].ordinal == ordinal) return &m->exports[i];
        if (!name && m->exports[i].ordinal == ordinal) return &m->exports[i];
    }
    return NULL;
}

static Module *module_for(u32 a) {
    for (unsigned i = 0; i < nmodules; i++)
        if (a >= modules[i].base && a < modules[i].base + modules[i].size) return &modules[i];
    return NULL;
}

static XFn translation_of(u32 a) {
    Module *m = module_for(a);
    if (!m) return 0;
    unsigned lo = 0, hi = m->desc->nfns;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (m->desc->fns[mid].addr == a) return m->desc->fns[mid].fn;
        if (m->desc->fns[mid].addr < a) lo = mid + 1; else hi = mid;
    }
    return 0;
}

static u32 add_stub(const char *dll, const char *name) {
    if (nstubs >= MAX_STUBS) die("too many import stubs");
    snprintf(stubs[nstubs].dll, sizeof stubs[nstubs].dll, "%s", dll);
    snprintf(stubs[nstubs].name, sizeof stubs[nstubs].name, "%s", name);
    u32 a = STUB_BASE + nstubs * STUB_STRIDE;
    nstubs++;
    return a;
}

static void bind_imports(void) {
    for (unsigned i = 0; i < nmodules; i++) {
        Module *m = &modules[i];
        for (unsigned j = 0; j < m->nimports; j++) {
            Import *im = &m->imports[j];
            Module *dep = module_by_name(im->dll);
            u32 target = 0;
            if (dep) {
                u32 ord = 0;
                if (im->name[0] == '#') ord = (u32)strtoul(im->name + 1, NULL, 10);
                Export *e = find_export(dep, im->name[0] == '#' ? NULL : im->name, ord);
                if (e && !e->forwarded) target = e->addr;
            }
            if (!target) target = add_stub(im->dll, im->name);
            im->target = target;
            wr32(im->slot, target);
        }
    }
    fprintf(stderr, "mad2-runtime: bound %u modules, %u unresolved stub imports\n",
            nmodules, nstubs);
    fprintf(stderr, "mad2-runtime: IAT[0x405120]=%08x IAT[0x405008]=%08x\n",
            rd32(0x405120), rd32(0x405008));
    /* CS-family slots of TfbHavokLibrary: post-bind snapshot for binding
     * diagnostics (expected: fe...... markers in table order). */
    if (module_by_name("TfbHavokLibrary.dll"))
        fprintf(stderr, "mad2-runtime: TFB IAT a39c=%08x a3a0=%08x a3a4=%08x a3a8=%08x\n",
                rd32(0x5a34a39cu), rd32(0x5a34a3a0u), rd32(0x5a34a3a4u), rd32(0x5a34a3a8u));
    /* The exe's launcher slots: RegisterHotkeyFcn (0x40504c, AlchemyUtils
     * ord 6, guest 0x3e001d60), InfoUtility::postMessage (0x405044, ord
     * 0xf), igRegistry::getAttributeValue (0x405240, igCore). If any are 0 or
     * fe-stubbed, the launcher's boot keys never fire and the state machine
     * stays at 0 (the post-load -1 quit). */
    fprintf(stderr, "mad2-runtime: EXE launcher IAT: hotkeyFcn=%08x postMessage=%08x getAttr=%08x SetClassLong=%08x\n",
            rd32(0x40504cu), rd32(0x405044u), rd32(0x405240u), rd32(0x405128u));
}

static void mad2_save_dir(char *out, size_t n) {
    /* MAD2_SAVE_DIR, else <MAD2_GAME_DIR>/saves (the same place the SaveLoader mod uses), else /tmp/mad2-saves. */
    const char *e = getenv("MAD2_SAVE_DIR"), *g = getenv("MAD2_GAME_DIR");
    if (e && *e) snprintf(out, n, "%s", e);
    else if (g && *g) snprintf(out, n, "%s/saves", g);
    else snprintf(out, n, "/tmp/mad2-saves");
    mkdir(out, 0755);
}
static u32 stack_arg(XCtx *c, unsigned i) { return rd32(c->esp + 4 + 4 * i); }
static __thread int g_cdecl;     /* of the import this thread is in (was one for all threads: another thread's import in between left the stack wrong) */

/* MSVC CRT x87 math helpers. XRC cannot translate their dynamic x87 paths,
 * so the runtime performs the operation. The argument arrives on the guest
 * x87 stack (c->fa[0] = st0, c->fa[1] = st1, loaded by the caller's XCALLX)
 * and the result leaves in c->st0. Addresses come from the module maps. */
/* MSVC's _ftol2 family. The body is a fixed instruction sequence:
 *   cmp dword [g], 0 / je slow / push ebp / mov ebp,esp / sub esp,8
 *   and esp,-8 / fstp qword [esp] / cvttsd2si eax,[esp] / leave / ret
 * (the fast path). It takes one x87 value and returns an int in eax. XRC
 * cannot translate an entry that pops a value the caller pushed, so detect
 * the sequence and do the conversion here. */
static u32 mad2_ftol2_pattern(XCtx *c, u32 target) {
    /* Fixed 28-byte fast path; bytes 2..5 are the CRT's control-word global,
     * so they are compared as "cmp dword [imm32], 0" only. */
    static const unsigned char tail[] = {
        0x74, 0x2d,                         /* je slow */
        0x55, 0x8b, 0xec,                   /* push ebp; mov ebp,esp */
        0x83, 0xec, 0x08,                   /* sub esp,8 */
        0x83, 0xe4, 0xf8,                   /* and esp,-8 */
        0xdd, 0x1c, 0x24,                   /* fstp qword [esp] */
        0xf2, 0x0f, 0x2c, 0x04, 0x24,       /* cvttsd2si eax,[esp] */
        0xc9, 0xc3,                         /* leave; ret */
    };
    const u8 *p = xrc_mem + target;
    /* x87 slow path (_ftol2 proper): push ebp; mov ebp,esp; sub esp,20h;
     * and esp,-16; fld st0; fst [esp+18h]; fistp qword [esp+10h] */
    static const unsigned char slow[] = {0x55,0x8b,0xec,0x83,0xec,0x20,0x83,0xe4,0xf0,0xd9,0xc0,0xd9,0x54,0x24,0x18,0xdf,0x7c,0x24,0x10};
    if (!memcmp(p, slow, sizeof slow)) {
        /* _ftol2 proper returns a 64-bit integer in edx:eax (fistp qword, then
         * eax=[lo] edx=[hi]). FMOD builds its 32.32 mixer speed from this, so
         * leaving edx stale put a heap pointer in the speed's high word. */
        double v = c->fa[0];
        s64 r = (v >= 9223372036854775808.0 || v < -9223372036854775808.0) ? (s64)0x8000000000000000ull : (s64)v;
        c->eax = (u32)r; c->edx = (u32)((u64)r >> 32);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    if (p[0] != 0x83 || p[1] != 0x3d) return 0;
    if (memcmp(p + 7, tail, sizeof tail)) return 0;
    double v = c->fa[0];
    c->eax = (v >= 2147483648.0 || v < -2147483648.0) ? 0x80000000u : (u32)(s32)v;
    c->eip = rd32(c->esp);
    c->esp += 4;
    return 1;
}

/* MSVC CRT helpers that cannot be translated because they build a frame with
 * ebp while the caller keeps ebp as a general register (frame-pointer
 * omission). Recognise the exact entry sequence and do the work directly.
 *   fastzero_I(dst, bytes): zero with 128-bit stores, no result.
 * Both igCore and other modules link their own copy, so match the bytes. */
static u32 mad2_crt_helpers(XCtx *c, u32 target) {
    const u8 *p = xrc_mem + target;
    /* push ebp; mov ebp,esp; sub esp,4; mov [ebp-4],edi; mov edi,[ebp+8] */
    static const unsigned char fastzero[] = {
        0x55, 0x8b, 0xec, 0x83, 0xec, 0x04, 0x89, 0x7d, 0xfc, 0x8b, 0x7d, 0x08,
    };
    if (!memcmp(p, fastzero, sizeof fastzero)) {
        /* The x86 function ends in plain ret: both calls and tail jumps
         * enter with the return address at [esp]. The caller cleans args.
         * Its SSE loop requires aligned storage and a positive multiple of
         * 128; leave other inputs to the translated implementation rather
         * than inventing semantics for them. */
        u32 dst = rd32(c->esp + 4), bytes = rd32(c->esp + 8);
        if (!dst || (dst & 15u) || !bytes || (bytes & 127u)) return 0;
        memset(xrc_mem + dst, 0, bytes);
        c->ecx = 0;
        memset(&c->x[0], 0, sizeof c->x[0]);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    return 0;
}

/* Targets the runtime services itself (CRT helpers, x87 math): the inline
 * cache must not bind their translated bodies, or the override is skipped on
 * every call after the first. */
static int mad2_is_host_handled(u32 target) {
    const u8 *p = xrc_mem + target;
    static const unsigned char fastzero[] = {
        0x55, 0x8b, 0xec, 0x83, 0xec, 0x04, 0x89, 0x7d, 0xfc, 0x8b, 0x7d, 0x08,
    };
    if (!memcmp(p, fastzero, sizeof fastzero)) return 1;
    if (target >= 0x6000c238u && target <= 0x6000c604u) return 1;
    if (target == 0x1009c6a0u || target == 0x1009c3e0u || target == 0x1009c420u ||
        target == 0x1009c570u || target == 0x1009c930u || target == 0x1009ca20u ||
        target == 0x1009cb20u || target == 0x1009d240u || target == 0x1009db40u) return 1;
    if (target == 0x600271a0u || target == 0x60027290u ||
        target == 0x6002c090u || target == 0x60042f70u) return 1;
#ifdef MAD2_NATIVE32
    if (target >= 0x2402f4f0u && target <= 0x2402fc50u &&
        (target == 0x2402f4f0u || target == 0x2402f640u || target == 0x2402f790u ||
         target == 0x2402f9f0u || target == 0x2402fc50u || target == 0x2402fe40u ||
         target == 0x2402f87au || target == 0x62401d30u ||
         target == 0x624036b0u || target == 0x62402eb0u)) return 1;
    /* ActorInfoLib's _CIfmod thunk is dispatch-served (math table below). */
    if (target == 0x44006ed8u) return 1;
    /* ViewportRTLib's MSVCR80 __CI* thunks (single `jmp *slot`): served by the
     * runtime forwarder below; the icache must not bind them. */
    if (target == 0x6300baa0u || target == 0x6300baa6u || target == 0x6300baacu ||
        target == 0x6300bab2u || target == 0x6300bab8u || target == 0x6300babeu ||
        target == 0x6300bac4u) return 1;
#endif
    return 0;
}

static u32 mad2_crt_math(XCtx *c, u32 target) {
    /* msvcr80's __CI* family: each takes its arguments on the x87 stack
     * (c->fa[0]=st0, c->fa[1]=st1) and leaves the result in c->st0. */
    static const struct { u32 addr; unsigned kind; } table[] = {
#ifdef MAD2_NATIVE32
        /* igMath static CRT helpers, identified from the exported ig* math
         * wrappers: 2402f9f0=cos, 2402fc50=sin, 2402f640=asin,
         * 2402f4f0=acos, 2402fe40=tan, 2402f790=atan. Host libm is a
         * bring-up approximation; x87 exception/control-word edge cases
         * are not claimed equivalent to the original CRT. */
        {0x2402f9f0u,  5}, {0x2402fc50u, 12},
        {0x2402f640u,  2}, {0x2402f4f0u,  1},
        {0x2402fe40u, 15}, {0x2402f790u,  3}, {0x2402f87au,  4},
        /* ActorInfoLib's _CIfmod thunk (jmp [IAT] to MSVCR80!_CIfmod): with
         * the x87_helper declaration XRC routes the thunk itself here. */
        {0x44006ed8u,  8},
#endif
        /* fmod.dll's own static CRT (demo build). Identified from the SSE2
         * libm workers' constants: c6a0 uses ln2 + log polynomial => pow. */
        {0x1009c6a0u, 11}, {0x1009c3e0u, 2}, {0x1009c420u, 1}, {0x1009c570u, 5},
        {0x1009c930u, 12}, {0x1009ca20u, 14}, {0x1009cb20u, 15}, {0x1009d240u, 3},
        {0x1009db40u,  9},   /* _CIlog: fldln2; fyl2x */
        {0x6000c238u,  1}, {0x6000c278u,  2}, {0x6000c2b8u,  3}, {0x6000c2f8u,  4},
        {0x6000c33cu,  5}, {0x6000c37cu,  6}, {0x6000c3bcu,  7}, {0x6000c3fcu,  8},
        {0x6000c440u,  9}, {0x6000c480u, 10}, {0x6000c4c0u, 11}, {0x6000c504u, 12},
        {0x6000c544u, 13}, {0x6000c584u, 14}, {0x6000c5c4u, 15}, {0x6000c604u, 16},
    };
    for (unsigned i = 0; i < sizeof table / sizeof table[0]; i++) {
        if (table[i].addr != target) continue;
        double a = c->fa[0], b = c->fa[1];
        switch (table[i].kind) {
        case  1: c->st0 = __builtin_acos(a); break;
        case  2: c->st0 = __builtin_asin(a); break;
        case  3: c->st0 = __builtin_atan(a); break;
        /* x87 order: st0 = x, st1 = y (MSVC pushes y then x). */
        case  4: c->st0 = __builtin_atan2(b, a); break;
        case  5: c->st0 = __builtin_cos(a); break;
        case  6: c->st0 = cosh(a); break;
        case  7: c->st0 = __builtin_exp(a); break;
        /* Two-argument CRT helpers (_CIfmod/_CIpow/_CIatan2 all open with
         * fstp [esp+8]; fstp [esp]): the FIRST C argument is st1 (b here) and
         * the second is st0 (a). fmod/pow were previously computed with the
         * operands swapped. */
        case  8: c->st0 = __builtin_fmod(b, a); break;
        case  9: c->st0 = a > 0.0 ? __builtin_log(a) : -__builtin_inf(); break;
        case 10: c->st0 = a > 0.0 ? __builtin_log10(a) : -__builtin_inf(); break;
        case 11: c->st0 = __builtin_pow(b, a); break;
        case 12: c->st0 = __builtin_sin(a); break;
        case 13: c->st0 = sinh(a); break;
        case 14: c->st0 = a < 0.0 ? __builtin_nan("") : __builtin_sqrt(a); break;
        case 15: c->st0 = __builtin_tan(a); break;
        case 16: c->st0 = tanh(a); break;
        default: return 0;
        }
        if (getenv("MAD2_MATH_ALL") && (table[i].kind == 4 || table[i].kind == 8 || table[i].kind == 11)) {
            static unsigned nall; if (rd32(c->esp) != 0x2400128du && __atomic_fetch_add(&nall, 1, __ATOMIC_RELAXED) < 120)
                fprintf(stderr, "mad2-mathall: %08x kind=%u a(st0)=%g b(st1)=%g -> %g ra=%08x\n", target, table[i].kind, a, b, c->st0, rd32(c->esp));
        }
        if (getenv("MAD2_MATH_TRACE")) {
            static unsigned nlog;
            double r = c->st0;
            if ((__builtin_isnan(r) || __builtin_isinf(r) || __builtin_isnan(a) || __builtin_isnan(b)) &&
                __atomic_fetch_add(&nlog, 1, __ATOMIC_RELAXED) < 300)
                fprintf(stderr, "mad2-math: %08x kind=%u a=%g b=%g -> %g ra=%08x\n",
                        target, table[i].kind, a, b, r, rd32(c->esp));
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        return 1;
    }
    return 0;
}

static void pop_args(XCtx *c, unsigned nbytes) {
    c->eip = rd32(c->esp);
    c->esp += 4 + (g_cdecl ? 0u : nbytes);
}
#ifdef MAD2_NATIVE32
static u32 call_guest(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp);
static u32 call_guest_ecx(u32 fn, u32 this_ecx, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp);
static void mad2_fmod_asked(u32 scratch_esp);
static u32 guest_alloc(u32 n);
static u32 guest_try_alloc(u32 n);
#include "native_guest_copy.h"
#include "native_d3dx_buffer_safe.h"
#include "native_vkd3d_guest.h"
#include "native_d3dx_semantics.h"
#include "native_d3dx_com.h"
#ifdef MAD2_NATIVE32
/* Defined after this include; sampled from the per-frame Present path. */
static void mad2_pump_keys(unsigned esp_scratch);
static void mad2_refresh_key_snapshot(void);
static int mad2_key_snapshot_down(int sc);
static int mad2_x11_key_down(const char *name);
static int mad2_x11_keys_enabled(void);
static void mad2_bootq_push(u32 msg);
#endif
static void mad2_boot_stage(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* Nuklear overlay entry points (native_menu.h, included after the runtime headers it uses). */
static void mad2_menu_on_device(u32 dev, u32 w, u32 h);
static void mad2_menu_on_reset_before(u32 dev);
static void mad2_menu_on_reset_after(u32 dev, u32 w, u32 h);
static void mad2_menu_on_endscene(u32 dev);
static void mad2_cursor_draw(u32 dev);
static void mad2_menu_on_present(u32 dev);
static int mad2_menu_is_open(void);
static int mad2_mirror_active(void);
static void mad2_mirror_hook(XCtx *c, int kind, unsigned slot, u32 self, u32 *args);
static int mad2_gfx_hook(XCtx *c, int kind, unsigned slot, u32 self, u32 *args);
static void mad2_gfx_presented(void);
static void mad2_icons_upload(u32 surf, u32 w, u32 h, u32 bits, int pitch);
static void mad2_icons_presented(void);
#include "native_pace.h"
#include "native_framelog.h"
#include "native_winprof.h"
static void fx_drop(void); static void mad2_fx_run(u32 dev); static void gfx_card(u32 dev);
#include "native_d3d9.h"
static volatile int mad2_kb_used = 1, mad2_kb_set;                /* the keyboard was used last (set in mad2_fill_dik), its Key Prompts choice */
static int mad2_env_on(const char *name);
#include "native_widescreen.h"
#include "native_timestep.h"
#include "native_cheatvars.h"
#include "native_redirect.h"
#include "native_mirror.h"
#include "native_gfx.h"
#include "native_fx.h"
#include "native_icons.h"
#include "native_oobwarp.h"
static void mad2_names_enter(void); static void mad2_names_leave(void);
static void mad2_mouse_tick_begin(int fixed, double share, int highfps);
static void mad2_mouse_tick_end(void);
#include "native_tick60.h"
#include "native_mousefix.h"
#include "native_clockfix.h"
#include "native_soundclock.h"
#include "native_sceneblend.h"
#include "native_charswitch.h"
#include "native_objects.h"
#include "native_twoplayers.h"
#include "native_close.h"
#include "native_camdrop.h"
static void mad2_mouse_apply_capture(void);
#include "native_menu.h"
#include "native_touch.h"
#include "native_settings.h"

/* ---- boot progress --------------------------------------------------
 * The demo load streams ~132 MB of level archive and takes 30-120 s; tell
 * the user WHAT is happening and how far along, on stderr and in the window
 * title. MAD2_BOOT_QUIET=1 silences it. */
static int mad2_boot_quiet(void) {
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("MAD2_BOOT_QUIET");
        v = (e && *e && strcmp(e, "0")) ? 1 : 0;
    }
    return v;
}
static double mad2_boot_elapsed(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)(ts.tv_sec - (time_t)start_monotonic) + ts.tv_nsec / 1e9;
}
static void mad2_boot_stage(const char *fmt, ...) {
    char msg[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    if (mad2_boot_quiet()) return;
    fprintf(stderr, "mad2-boot: [%5.1fs] %s\n", mad2_boot_elapsed(), msg);
    fflush(stderr);
    char title[300];
    snprintf(title, sizeof title, "MAD2 demo - %s", msg);
    mad2_native_set_title(title);
}
static void mad2_mouse_sample(int *cx, int *cy, unsigned *btn);
/* A switch that is on when set to anything but "0" or "". */
static int mad2_mirror_in_play(void);
static int mad2_env_on(const char *name) { const char *e = getenv(name); return e && *e && strcmp(e, "0"); }
static int mad2_xi_pad_count;          /* physical gamepads seen by the input backend: controller 2 .. 4 of the first game need one each */
static int mad2_m1_pads;               /* the first game's level host reads every pad on its own (Lemur Rave two players) */
#ifdef MAD2_UWP
#include "native_xinput_uwp.h"
#else
#include "native_xinput.h"
#endif
#endif

#ifdef MAD2_NATIVE32
/* SDL scancode -> DirectInput (PS/2 set 1) scan code. DirectInput keyboard
 * state is a 256-byte array indexed by DIK_*, and the engine polls it; while
 * this was inert the game ignored every key and looked frozen. */
static const struct { unsigned char sdl, dik; } mad2_dik_map[] = {
    {4,0x1E},{5,0x30},{6,0x2E},{7,0x20},{8,0x12},{9,0x21},{10,0x22},{11,0x23},
    {12,0x17},{13,0x24},{14,0x25},{15,0x26},{16,0x32},{17,0x31},{18,0x18},{19,0x19},
    {20,0x10},{21,0x13},{22,0x1F},{23,0x14},{24,0x16},{25,0x2F},{26,0x11},{27,0x2D},
    {28,0x15},{29,0x2C},
    {30,0x02},{31,0x03},{32,0x04},{33,0x05},{34,0x06},{35,0x07},{36,0x08},{37,0x09},
    {38,0x0A},{39,0x0B},
    {40,0x1C},{41,0x01},{42,0x0E},{43,0x0F},{44,0x39},{45,0x0C},{46,0x0D},
    {47,0x1A},{48,0x1B},{49,0x2B},{51,0x27},{52,0x28},{53,0x29},{54,0x33},{55,0x34},
    {56,0x35},{57,0x3A},
    {58,0x3B},{59,0x3C},{60,0x3D},{61,0x3E},{62,0x3F},{63,0x40},{64,0x41},{65,0x42},
    {66,0x43},{67,0x44},{68,0x57},{69,0x58},
    {73,0xD2},{74,0xC7},{75,0xC9},{76,0xD3},{77,0xCF},{78,0xD1},
    {79,0xCD},{80,0xCB},{81,0xD0},{82,0xC8},
    {224,0x1D},{225,0x2A},{226,0x38},{228,0x9D},{229,0x36},{230,0xB8},
    {70,0xB7},{71,0x46},{72,0xC5},{83,0x45},{84,0xB5},{85,0x37},{86,0x4A},{87,0x4E},{88,0x9C},      /* PrtSc Scroll Pause NumLock, numpad */
    {89,0x4F},{90,0x50},{91,0x51},{92,0x4B},{93,0x4C},{94,0x4D},{95,0x47},{96,0x48},{97,0x49},{98,0x52},{99,0x53},
    {100,0x56},{101,0xDD},{227,0xDB},{231,0xDC},
};
/* One authoritative keyboard snapshot, indexed by SDL scancode, shared by
 * PeekMessage/WM_KEY*, DirectInput and keyboard->pad. MAD2_X11_KEYS reads the
 * physical X server keymap (headless test path); otherwise SDL's keyboard
 * state is used. Keeping one source prevents Esc working while movement is
 * inert because DirectInput/pad still read an unfocused SDL state. */
static int mad2_x11_keys_enabled(void);
static unsigned char mad2_keysnap[512];
static int mad2_keysnap_ready;

/* Win32 virtual key <-> SDL scancode for every key that is not a letter, digit or F-key. The first row of a virtual key is the one
 * mad2_sc_from_vk answers; the generic Shift/Ctrl/Alt codes are handled by mad2_vk_down (either side counts). */
static const struct { unsigned char sc, vk; } mad2_vk_map[] = {
    {40,0x0D},{41,0x1B},{42,0x08},{43,0x09},{44,0x20},{79,0x27},{80,0x25},{81,0x28},{82,0x26},      /* Enter Esc Backspace Tab Space arrows */
    {224,0xA2},{225,0xA0},{226,0xA4},{228,0xA3},{229,0xA1},{230,0xA5},{227,0x5B},{231,0x5C},{101,0x5D}, /* L/R Ctrl Shift Alt Win, Menu */
    {45,0xBD},{46,0xBB},{47,0xDB},{48,0xDD},{49,0xDC},{51,0xBA},{52,0xDE},{53,0xC0},{54,0xBC},{55,0xBE},{56,0xBF},{100,0xE2}, /* - = [ ] \ ; ' ` , . / <> */
    {57,0x14},{71,0x91},{72,0x13},{73,0x2D},{74,0x24},{75,0x21},{76,0x2E},{77,0x23},{78,0x22},      /* Caps Scroll Pause Ins Home PgUp Del End PgDn */
    {83,0x90},{84,0x6F},{85,0x6A},{86,0x6D},{87,0x6B},{88,0x0D},{89,0x61},{90,0x62},{91,0x63},{92,0x64},{93,0x65},{94,0x66},
    {95,0x67},{96,0x68},{97,0x69},{98,0x60},{99,0x6E},                                               /* numpad */
};
static int mad2_sc_from_vk(unsigned vk) {
    if (vk >= 'A' && vk <= 'Z') return 4 + (int)(vk - 'A');
    if (vk >= '1' && vk <= '9') return 30 + (int)(vk - '1');
    if (vk == '0') return 39;
    if (vk >= 0x70 && vk <= 0x7B) return 58 + (int)(vk - 0x70); /* F1-F12 */
    if (vk == 0x11) return 224; /* Ctrl */
    if (vk == 0x10) return 225; /* Shift */
    if (vk == 0x12) return 226; /* Alt */
    for (unsigned i = 0; i < sizeof mad2_vk_map / sizeof mad2_vk_map[0]; i++) if (mad2_vk_map[i].vk == vk) return mad2_vk_map[i].sc;
    return -1;
}
/* GetKeyState/GetAsyncKeyState: is this virtual key held in the snapshot? */
static int mad2_vk_down(unsigned vk) {
    if (!mad2_keysnap_ready) return 0;
    if (vk >= 0x10 && vk <= 0x12) { static const unsigned char m[3] = {225, 224, 226}; int a = m[vk - 0x10]; return mad2_keysnap[a] || mad2_keysnap[a + 4]; }
    if (vk == 0x0D) return mad2_keysnap[40] || mad2_keysnap[88];
    int sc = mad2_sc_from_vk(vk);
    return sc >= 0 && mad2_keysnap[sc];
}

/* ---- Xlib hardening -------------------------------------------------
 * Xlib is not thread-safe unless XInitThreads() is called before ANY Xlib
 * call, and its default IO error handler exits(1) with a single
 * "X connection broken" line - the mystery-death signature seen on the
 * GPU path (two loaders/key samplers plus SDL on the same process). Both
 * Xlib call sites share this init so the handlers are installed once. */
static int mad2_x11_io_error(void *dpy) {
    fprintf(stderr,
            "\nmad2-runtime: FATAL Xlib IO error: the X server connection died "
            "(display=%p errno=%d tid=%ld).\n"
            "mad2-runtime: this is the 'X connection to :N broken' exit(1) class: "
            "either the X server went away or something closed/corrupted the "
            "connection fd. See MAD2_TRACE_FDS=1 for fd closes.\n",
            dpy, errno, (long)syscall(SYS_gettid));
    fflush(stderr);
    void *bt[40];
    int n = backtrace(bt, 40);
    backtrace_symbols_fd(bt, n, 2);
    _exit(86);   /* distinctive exit code: X-connection death, not a game exit */
}
static int mad2_x11_error(void *dpy, void *ev) {
    unsigned char code = ev ? *(unsigned char *)ev : 0;
    fprintf(stderr, "mad2-runtime: Xlib protocol error code=%u (non-fatal) dpy=%p\n",
            code, dpy);
    return 0;
}
static void *mad2_x11_handle(void) {
    static void *x11;
    static int ready;
    if (!ready) {
        ready = 1;
        x11 = dlopen("libX11.so.6", RTLD_NOW);
        if (!x11) return NULL;
        int (*init_threads)(void) = (int (*)(void))dlsym(x11, "XInitThreads");
        if (init_threads && !init_threads())
            fprintf(stderr, "mad2-runtime: XInitThreads failed; Xlib use may race\n");
        typedef int (*x_io_handler)(void *);
        typedef x_io_handler (*x_set_io_fn)(x_io_handler);
        typedef int (*x_err_handler)(void *, void *);
        typedef x_err_handler (*x_set_err_fn)(x_err_handler);
        x_set_io_fn set_io = (x_set_io_fn)dlsym(x11, "XSetIOErrorHandler");
        x_set_err_fn set_err = (x_set_err_fn)dlsym(x11, "XSetErrorHandler");
        if (set_io) set_io(mad2_x11_io_error);
        if (set_err) set_err(mad2_x11_error);
    }
    return x11;
}
static void *mad2_x11_open(void) {
    void *x11 = mad2_x11_handle();
    if (!x11) return NULL;
    void *(*open_d)(const char *) = dlsym(x11, "XOpenDisplay");
    return open_d ? open_d(NULL) : NULL;
}

/* Test driver: MAD2_KEY_SCRIPT="t_ms+dur_ms=SCANCODE;..." holds real keys (SDL scancodes) at offsets from process start, so the game's own
 * keyboard handling can be driven without a human. Same clock as MAD2_PAD_SCRIPT. */
static void mad2_key_script(unsigned char *keys) {
    static struct { unsigned long t, d; unsigned sc; } ev[256]; static int nev = -1; static struct timespec t0;
    if (nev == 0) return;
    if (nev < 0) {
        const char *p = getenv("MAD2_KEY_SCRIPT"); nev = 0; clock_gettime(CLOCK_MONOTONIC, &t0);
        while (p && *p && nev < 256) {
            char *e; unsigned long t = strtoul(p, &e, 10); if (*e != '+') break;
            unsigned long d = strtoul(e + 1, &e, 10); if (*e != '=') break;
            unsigned k = (unsigned)strtoul(e + 1, &e, 0);
            if (k < 512) { ev[nev].t = t; ev[nev].d = d; ev[nev].sc = k; nev++; }
            p = e; while (*p == ';' || *p == ' ') p++;
        }
    }
    struct timespec n; clock_gettime(CLOCK_MONOTONIC, &n);
    unsigned long el = (unsigned long)(n.tv_sec - t0.tv_sec) * 1000ul + (unsigned long)((n.tv_nsec - t0.tv_nsec) / 1000000l);
    for (int i = 0; i < nev; i++) if (el >= ev[i].t && el < ev[i].t + ev[i].d) keys[ev[i].sc] = 1;
}
static void mad2_refresh_key_snapshot(void) {
    if (mad2_menu_is_open()) {   /* the overlay owns keyboard input while open */
        memset(mad2_keysnap, 0, sizeof mad2_keysnap);
        mad2_keysnap_ready = 1;
        return;
    }
    if (mad2_x11_keys_enabled()) {
        memset(mad2_keysnap, 0, sizeof mad2_keysnap);
        static void *x11, *dpy;
        static int (*qk)(void *, char *);
        static struct { unsigned char kc, sc; } tab[96];
        static int ntab;
        if (!dpy) {
            x11 = mad2_x11_handle();
            if (!x11) { mad2_keysnap_ready = 1; return; }
            unsigned long (*s2k)(const char *) = dlsym(x11, "XStringToKeysym");
            unsigned char (*k2c)(void *, unsigned long) = dlsym(x11, "XKeysymToKeycode");
            qk = dlsym(x11, "XQueryKeymap");
            if (!s2k || !k2c || !qk) { mad2_keysnap_ready = 1; return; }
            dpy = mad2_x11_open();
            if (!dpy) { mad2_keysnap_ready = 1; return; }
            char name[8];
            for (int c = 'a'; c <= 'z' && ntab < 96; c++) {
                name[0] = (char)c; name[1] = 0;
                unsigned long sym = s2k(name);
                if (!sym) continue;
                unsigned char kc = k2c(dpy, sym);
                if (!kc) continue;
                tab[ntab].kc = kc;
                tab[ntab].sc = (unsigned char)mad2_sc_from_vk((unsigned)(c - 'a' + 'A'));
                ntab++;
            }
            for (int d = '0'; d <= '9' && ntab < 96; d++) {
                name[0] = (char)d; name[1] = 0;
                unsigned long sym = s2k(name);
                if (!sym) continue;
                unsigned char kc = k2c(dpy, sym);
                if (!kc) continue;
                tab[ntab].kc = kc;
                tab[ntab].sc = (unsigned char)mad2_sc_from_vk((unsigned)d);
                ntab++;
            }
            static const struct { const char *name; unsigned vk; } special[] = {
                {"Escape", 0x1B}, {"BackSpace", 0x08}, {"Return", 0x0D}, {"space", 0x20}, {"Tab", 0x09},
                {"Up", 0x26}, {"Down", 0x28}, {"Left", 0x25}, {"Right", 0x27},
                {"F1", 0x70}, {"F2", 0x71}, {"F3", 0x72}, {"F4", 0x73},
                {"F5", 0x74}, {"F6", 0x75}, {"F7", 0x76}, {"F8", 0x77},
                {"F9", 0x78}, {"F10", 0x79}, {"F11", 0x7A}, {"F12", 0x7B},
            };
            for (unsigned i = 0; i < sizeof special / sizeof special[0] && ntab < 96; i++) {
                unsigned long sym = s2k(special[i].name);
                if (!sym) continue;
                unsigned char kc = k2c(dpy, sym);
                if (!kc) continue;
                int sc = mad2_sc_from_vk(special[i].vk);
                if (sc < 0) continue;
                tab[ntab].kc = kc; tab[ntab].sc = (unsigned char)sc; ntab++;
            }
        }
        char keys[32];
        if (qk(dpy, keys) != 1) { mad2_keysnap_ready = 1; return; }
        for (int i = 0; i < ntab; i++)
            if ((keys[tab[i].kc >> 3] >> (tab[i].kc & 7)) & 1)
                mad2_keysnap[tab[i].sc] = 1;
        mad2_keysnap_ready = 1;
        return;
    }
    if (!mad2_native_sdl) { mad2_keysnap_ready = 1; return; }
    if (mad2_sdl_pump) mad2_sdl_pump_throttled();
    typedef const unsigned char *(*kbstate_fn)(int *);
    static kbstate_fn kb;
    if (!kb) kb = (kbstate_fn)dlsym(mad2_native_sdl, "SDL_GetKeyboardState");
    const unsigned char *st = kb ? kb(NULL) : NULL;
    if (!st) { mad2_keysnap_ready = 1; return; }
    /* Filled aside and copied over: several game threads read the shared array, and clearing it first made held keys flicker. */
    unsigned char keys[sizeof mad2_keysnap];
    for (unsigned i = 0; i < sizeof keys; i++)
        keys[i] = st[i] ? 1 : 0;
    mad2_key_script(keys);
    memcpy(mad2_keysnap, keys, sizeof mad2_keysnap);
    mad2_keysnap_ready = 1;
}
/* Used by the XInput keyboard->pad mapping (native_xinput.h). */
static int mad2_key_snapshot_down(int sc) {
    if (!mad2_keysnap_ready) mad2_refresh_key_snapshot();
    return sc >= 0 && sc < 512 && mad2_keysnap[sc];
}

/* Mirror Mode is on and the player is in control. In menus the game shows the pointer, and they are not mirrored. */
static int g_mouse_capture_want;
static int mad2_mirror_in_play(void) { return g_mouse_capture_want && mad2_mirror_active(); }
static unsigned mad2_dik_from_scancode(unsigned sc) {
    for (unsigned i = 0; i < sizeof mad2_dik_map / sizeof mad2_dik_map[0]; i++) if (mad2_dik_map[i].sdl == sc) return mad2_dik_map[i].dik;
    return 0;
}
/* The name Windows gives a key (DIPROP_KEYNAME): the game prints it on the keycap pictures of its prompts. Letters and punctuation
 * follow the user's keyboard layout, like Windows; the others use Windows' English names. Returns 0 for a key we do not know. */
static int mad2_dik_name(unsigned dik, char *out, unsigned n) {
    static const struct { unsigned char dik; const char *name; } nm[] = {
        {0x01,"Esc"},{0x0E,"Backspace"},{0x0F,"Tab"},{0x1C,"Enter"},{0x1D,"Ctrl"},{0x2A,"Shift"},{0x36,"Right Shift"},{0x38,"Alt"},{0x39,"Space"},
        {0x3A,"Caps Lock"},{0x45,"Num Lock"},{0x46,"Scroll Lock"},{0x9C,"Num Enter"},{0x9D,"Right Ctrl"},{0xB5,"Num /"},{0x37,"Num *"},{0xB8,"Right Alt"},
        {0x4A,"Num -"},{0x4E,"Num +"},{0x53,"Num Del"},{0x47,"Num 7"},{0x48,"Num 8"},{0x49,"Num 9"},{0x4B,"Num 4"},{0x4C,"Num 5"},{0x4D,"Num 6"},
        {0x4F,"Num 1"},{0x50,"Num 2"},{0x51,"Num 3"},{0x52,"Num 0"},{0xC5,"Pause"},{0xC7,"Home"},{0xC8,"Up"},{0xC9,"Page Up"},{0xCB,"Left"},{0xCD,"Right"},
        {0xCF,"End"},{0xD0,"Down"},{0xD1,"Page Down"},{0xD2,"Insert"},{0xD3,"Delete"},{0xDB,"Left Windows"},{0xDC,"Right Windows"},{0xDD,"Application"},
    };
    for (unsigned i = 0; i < sizeof nm / sizeof nm[0]; i++) if (nm[i].dik == dik) { snprintf(out, n, "%s", nm[i].name); return 1; }
    int sc = -1;
    for (unsigned i = 0; i < sizeof mad2_dik_map / sizeof mad2_dik_map[0]; i++) if (mad2_dik_map[i].dik == dik) { sc = mad2_dik_map[i].sdl; break; }
    if (sc < 0) return 0;
    if (sc >= 58 && sc <= 69) { snprintf(out, n, "F%d", sc - 57); return 1; }
    unsigned ch = 0;
    if (mad2_native_sdl) {
        unsigned (*kfs)(int, unsigned short, bool) = (unsigned (*)(int, unsigned short, bool))dlsym(mad2_native_sdl, "SDL_GetKeyFromScancode");
        if (kfs) ch = kfs(sc, 0, false);
    }
    if (ch <= 0x20 || ch >= 0x7f) {      /* no answer, or a letter the game's font has no glyph for: the US key */
        if (sc >= 4 && sc <= 29) ch = 'A' + (unsigned)(sc - 4);
        else if (sc >= 30 && sc <= 39) ch = "1234567890"[sc - 30];
        else { static const char us[] = "-=[]\\\\;'`,./"; ch = sc >= 45 && sc <= 56 ? (unsigned char)us[sc - 45] : 0; }
    }
    if (!ch) return 0;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    out[0] = (char)ch; out[1] = 0;
    return 1;
}
static void mad2_fill_dik(unsigned char *out, unsigned cb) {
    if (mad2_menu_is_open()) { memset(out, 0, cb); return; }
    if (mad2_env_on("MAD2_KEYBOARD_PAD")) return;      /* the keyboard is a controller then: every key must not count twice (out is zeroed) */
    mad2_refresh_key_snapshot();
    for (unsigned i = 0; i < sizeof mad2_dik_map / sizeof mad2_dik_map[0]; i++)
        if (mad2_key_snapshot_down(mad2_dik_map[i].sdl) && mad2_dik_map[i].dik < cb)
            out[mad2_dik_map[i].dik] = 0x80, mad2_kb_used = 1;
    mad2_kb_override(out, cb);
    { extern int mad2_sb_own; if (mad2_sb_own) { unsigned char esc = cb > 1 ? out[1] : 0; memset(out, 0, cb); if (cb > 1) out[1] = esc; return; } }      /* shuffleboard reads the keys itself (native_mad1shuffle.h) */
    if (mad2_mirror_in_play()) {   /* the picture is flipped: so are the game's left/right keys (A/D, J/L, numpad 4/6 move, arrows turn the camera) */
        static const unsigned char pair[4][2] = {{0x1E, 0x20}, {0x24, 0x26}, {0x4B, 0x4D}, {0xCB, 0xCD}};
        for (int i = 0; i < 4; i++) { unsigned char t = out[pair[i][0]]; out[pair[i][0]] = out[pair[i][1]]; out[pair[i][1]] = t; }
    }
}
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
#include "native_images.h"
#include "native_net.h"
#include "native_web.h"
#include "native_libretro.h"
#include "native_lua.h"
#define MAD2_TOUCH_DRAW
#include "native_touch.h"
#include "native_cursor_draw.h"
/* Diagnostic engine-hotkey deliveries (MAD2_BOOT_EVENT*). Present enqueues;
 * the import dispatcher drains, so no guest code runs inside Present. */
static u32 g_bootq[8];
static volatile unsigned g_bootq_head, g_bootq_tail;
static void mad2_bootq_push(u32 msg) {
    unsigned h = g_bootq_head;
    if (h - g_bootq_tail >= 8) return;
    g_bootq[h & 7] = msg;
    g_bootq_head = h + 1;
}
static void mad2_bootq_drain(unsigned esp_scratch) {
    static _Thread_local int in_bq; if (in_bq) return; in_bq = 1;
    for (;;) {
        unsigned t = g_bootq_tail;
        if (t == g_bootq_head) break;
        if (!__sync_bool_compare_and_swap(&g_bootq_tail, t, t + 1u)) continue;   /* another thread took it: never let the tail pass the head */
        u32 msg = g_bootq[t & 7];
        fprintf(stderr, "mad2-input: delivery of deferred engine hotkey 0x%X\n", msg);
        call_guest(0x401380u, msg, 0, 0, 0, esp_scratch);
    }
    in_bq = 0;
}
#endif

/* nested-guest-call sentinel: translated flows "returning" to the host
 * (target 0xfffffff0) longjmp back into the innermost call on THIS thread.
 * A single process-global jmp_buf was overwritten by nested or concurrent
 * host->guest calls (an engine callback can re-enter a native import), so
 * each native thread keeps its own stack of frames. */
#define MAD2_GUEST_FRAMES 32
struct mad2_guest_frame {
    jmp_buf jb;
    u32 return_eax;
};
static _Thread_local struct mad2_guest_frame g_guest_frames[MAD2_GUEST_FRAMES];
static _Thread_local unsigned g_guest_depth;

static int guest_frame_push(void) {
    if (g_guest_depth >= MAD2_GUEST_FRAMES) die("guest call nesting overflow");
    return (int)g_guest_depth++;
}
static void guest_frame_pop(void) {
    if (!g_guest_depth) die("guest call frame underflow");
    g_guest_depth--;
}

static XFn translation_of(u32 a);

static void invoke_guest(XCtx *parent, u32 fn) {
    XFn f = translation_of(fn);
    if (!f) {
        fprintf(stderr, "mad2-runtime: initializer %08x has no translation (skipped)\n", fn);
        return;
    }
    XCtx t;
    memset(&t, 0, sizeof t);
    /* Guest stacks grow downward. The parent is suspended in _initterm;
     * starting above its live frame can let callback locals overwrite return
     * addresses. Derive each nested callback from its own caller so separate
     * guest threads use their own stack regions. */
    if (parent->esp < 0x100u) die("initializer callback stack underflow");
    t.esp = (parent->esp - 0x100u) & ~15u;
    t.fcw = mad2_fcw_init();
    t.mxcsr = 0x1f80;
    wr32(t.esp, 0xfffffff0u);
    /* Register a sentinel frame: the callback may tail-return through the
     * host sentinel instead of returning to the C call frame. Catching it
     * here prevents a nested invoke from longjmping into an outer call_guest
     * frame and skipping that callback's stack unwinding. */
    int fi = guest_frame_push();
    mad2_gil_acquire();
    if (setjmp(g_guest_frames[fi].jb) == 0) {
        f(&t);
        mad2_gil_release();
    } else {
        mad2_gil_release();
    }
    guest_frame_pop();
}

static _Thread_local u32 tls_values[64];
/* Slot 0 stays reserved. A module whose DllMain was skipped never calls
 * TlsAlloc, so its TLS-index global still reads 0; handing slot 0 to the CRT
 * made such a module treat the CRT's per-thread data as its own object. */
static u32 tls_next = 1;
#define MAX_HOST_DLLS 32
static char host_dlls[MAX_HOST_DLLS][64];
static int nhost_dlls = 0;

static u32 host_dll_handle(const char *name) {
    for (int i = 0; i < nhost_dlls; i++)
        if (!strcasecmp(host_dlls[i], name)) return 0x70000000u + (u32)i;
    if (nhost_dlls >= MAX_HOST_DLLS) return 0;
    snprintf(host_dlls[nhost_dlls], sizeof host_dlls[0], "%s", name);
    return 0x70000000u + (u32)nhost_dlls++;
}

static const char *host_dll_name(u32 h) {
    if (h >= 0x70000000u && h < 0x70000000u + (u32)nhost_dlls)
        return host_dlls[h - 0x70000000u];
    return NULL;
}

static _Thread_local u32 fls_values[64];
static u32 fls_next = 0;

/* ---- real Win32 critical sections -----------------------------------
 * Enter/LeaveCriticalSection used to be no-ops, so every guest thread raced
 * through the engine's locks: cross-thread object corruption (the Havok
 * virtual-call crash class), lost loader signals, and timing-dependent
 * wedges. A CS is identified by its guest address; ownership by host tid. */
/* Which critical sections are real: every CS initialised from inside fmod.dll (FMOD's mixer, stream, async-loader and
 * game threads share its channel/sound/DSP lists, and with no-op locks they raced: list corruption, use-after-free,
 * lost wakeups). MAD2_FMOD_CS=0 turns that off; MAD2_REAL_CS=1 makes every CS in the process real (old opt-in).
 * igCore's are real too (MAD2_CORE_CS=0 = off): its file request list (lock 0x2019f050) is filled by one loader thread
 * and emptied by another; without the lock an insert could meet the slot a removal had just cleared (crash while loading).
 * Hash table keyed by the guest CS address; DeleteCriticalSection frees the slot (the old 512-slot linear table never
 * did, and once full, Enter silently stopped locking). */
#define MAD2_CS_MAX 8192u               /* power of two */
#define MAD2_FMOD_LO 0x10000000u
#define MAD2_FMOD_HI 0x101a5000u
#define MAD2_CORE_LO 0x20000000u        /* igCore.dll as loaded, image size 0x1b3000 */
#define MAD2_CORE_HI 0x201b3000u
struct mad2_cs {
    u32 addr;
    u32 state;                          /* 0 empty, 1 live, 2 deleted (tombstone) */
    pthread_mutex_t mu;
    u32 owner;                          /* host tid, 0 = free (atomic) */
    unsigned recursion;                 /* touched only by the owner */
};
static struct mad2_cs g_cs_tab[MAD2_CS_MAX];
static unsigned g_cs_live;
static pthread_mutex_t g_cs_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 mad2_host_tid(void) {
    static _Thread_local u32 tid;
    if (!tid) tid = (u32)syscall(SYS_gettid);
    return tid;
}
/* Called by the patched System::update in fmod's page_1004.c (tools/fmod/patch_channel_walk.py) each time it would have
 * followed a freed channel into the free list and hung. */
void mad2_fmod_walk_note(void) {
    static unsigned n;
    unsigned k = __atomic_add_fetch(&n, 1, __ATOMIC_RELAXED);
    if (k <= 20) fprintf(stderr, "mad2-fmod: next channel was freed during the update walk, walk ended early (%u)\n", k);
}
/* FMOD channel lists: two threads change them (B1, adapted from setLore's mad2patch v1.1, MIT, licenses/mad2patch.txt).
 * The main game thread runs System::update (0x10061ca0), its event update (0x100863a0), playSound (0x1005c1c0) and
 * Channel::stop (0x1001ea00); SoundRTLib's own thread (0x624016e0) stops finished streams and walks the playing list
 * in Sound::release (0x10050420). If one takes out the channel the other kept as "next", the walk runs on through the
 * free list for ever, or the two used a slot just emptied (0x15b78 / 0x4e337 / crash). The main thread holds a gate
 * (`busy`) around those calls; the other thread waits for it (`alone`), and Channel::stop from it is handed to the main
 * thread for the next tick (Channel::stop by the main thread asks no one). Every wait has a limit: a timeout runs as
 * shipped, so nothing can deadlock. Source changes: source/patches/fmod.{update,events,play,silence,double-stop}.edit,
 * native_tick60.h (asked each tick). */
enum { FQ_FREE, FQ_ASKED, FQ_RUNNING, FQ_DONE, FQ_LEFT };
static pthread_mutex_t g_fmod_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 g_fmod_main;
static int g_fmod_gate = 1, g_fg_log, g_fg_force_alone, g_fg_stop_delay;
static unsigned g_fmod_busy, g_fmod_alone;
static u32 g_fmod_alone_by;
static double g_fmod_main_seen;
static struct { u32 ch, id; int is; u32 r; } g_fask;
static struct { u32 ch, tid, depth; } g_fstop[16];
static int g_fstall_lo, g_fstall_hi, g_fstall_n;
static unsigned g_fstall_k, g_fg_stalls;
static unsigned g_fg_min_wait, g_fg_min_timeout, g_fg_alone_wait, g_fg_alone_timeout;
static unsigned g_fg_stop_main, g_fg_stop_ask, g_fg_stop_done, g_fg_stop_alone, g_fg_stop_left, g_fg_stop_claim, g_fg_stop_stale;
static unsigned g_fg_upd, g_fg_upd_skip, g_fg_ev, g_fg_play, g_fg_rel, g_fg_tick;
static double fmod_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9; }
static int fmod_gate_main_in(unsigned ms) {
    double t = fmod_now(); int waited = 0;
    for (;;) {
        pthread_mutex_lock(&g_fmod_mu);
        int ok = !g_fmod_gate || !g_fmod_alone || g_fmod_busy;
        if (ok) g_fmod_busy++;
        pthread_mutex_unlock(&g_fmod_mu);
        if (ok) { if (waited) __atomic_add_fetch(&g_fg_min_wait, 1, __ATOMIC_RELAXED); return 1; }
        if ((fmod_now() - t) * 1e3 >= ms) {
            if (waited) __atomic_add_fetch(&g_fg_min_wait, 1, __ATOMIC_RELAXED);
            __atomic_add_fetch(&g_fg_min_timeout, 1, __ATOMIC_RELAXED);
            return 0;
        }
        waited = 1; usleep(1000);
    }
}
static void fmod_gate_main_out(void) { pthread_mutex_lock(&g_fmod_mu); if (g_fmod_busy) g_fmod_busy--; pthread_mutex_unlock(&g_fmod_mu); }
static int fmod_gate_alone_in(void) {
    u32 me = mad2_host_tid();
    pthread_mutex_lock(&g_fmod_mu);
    int ok = !g_fmod_gate || !g_fmod_busy;
    if (ok) { g_fmod_alone++; g_fmod_alone_by = me; }
    pthread_mutex_unlock(&g_fmod_mu);
    return ok;
}
static void fmod_gate_alone_out(void) {
    pthread_mutex_lock(&g_fmod_mu);
    if (g_fmod_alone) { g_fmod_alone--; if (!g_fmod_alone) g_fmod_alone_by = 0; }
    pthread_mutex_unlock(&g_fmod_mu);
}
static int fmod_turn(int from, int to) {
    pthread_mutex_lock(&g_fmod_mu);
    int ok = g_fask.is == from;
    if (ok) g_fask.is = to;
    pthread_mutex_unlock(&g_fmod_mu);
    return ok;
}
/* Channel::stop (0x1001ea00) from two threads at once: 1 = claim taken, 0 = another thread is stopping this channel
 * right now (FMOD's answer is 0); nested calls of the same thread go on. */
static int fmod_stop_claim(u32 ch, u32 me) {
    int r = 1, fr = -1;
    pthread_mutex_lock(&g_fmod_mu);
    for (int i = 0; i < 16; i++) {
        if (!g_fstop[i].depth) { if (fr < 0) fr = i; }
        else if (g_fstop[i].ch == ch) {
            if (g_fstop[i].tid == me) { g_fstop[i].depth++; fr = -2; }
            else { r = 0; fr = -2; }
            break;
        }
    }
    if (fr >= 0) { g_fstop[fr].ch = ch; g_fstop[fr].tid = me; g_fstop[fr].depth = 1; }
    pthread_mutex_unlock(&g_fmod_mu);
    if (!r) {
        static unsigned n; unsigned k = __atomic_add_fetch(&n, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_fg_stop_claim, 1, __ATOMIC_RELAXED);
        if (k <= 20) fprintf(stderr, "mad2-fmod: channel %08x is already being stopped by another thread (%u)\n", ch, k);
    }
    return r;
}
static void fmod_stop_unclaim(u32 ch, u32 me) {
    pthread_mutex_lock(&g_fmod_mu);
    for (int i = 0; i < 16; i++) if (g_fstop[i].depth && g_fstop[i].ch == ch && g_fstop[i].tid == me) {
        if (!--g_fstop[i].depth) { g_fstop[i].ch = 0; g_fstop[i].tid = 0; }
        break;
    }
    pthread_mutex_unlock(&g_fmod_mu);
}
static void mad2_fmod_init(void) {
    if (g_fmod_main) return;
    g_fmod_main = mad2_host_tid();
    const char *e = getenv("MAD2_FMOD_GATE");
    g_fmod_gate = !(e && *e == '0');
    e = getenv("MAD2_FMOD_GATE_LOG"); g_fg_log = e && *e && *e != '0';
    e = getenv("MAD2_FMOD_FORCE_ALONE"); g_fg_force_alone = e && *e && *e != '0';
    e = getenv("MAD2_FMOD_STOP_DELAY"); g_fg_stop_delay = e ? atoi(e) : 0;
    e = getenv("MAD2_FMOD_STALL");
    if (e && *e) {
        char *w = (char *)e; g_fstall_lo = (int)strtol(w, &w, 10);
        if (*w == ':') { w++; g_fstall_hi = (int)strtol(w, &w, 10); }
        if (*w == ':') { w++; g_fstall_n = (int)strtol(w, &w, 10); }
        if (g_fstall_hi < g_fstall_lo) g_fstall_hi = g_fstall_lo;
        if (g_fstall_n <= 0) g_fstall_n = 0;
    }
    if (g_fg_log) fprintf(stderr, "mad2-fmod-gate: %s%s\n", g_fmod_gate ? "on" : "off", g_fstall_n ? ", test stalls on" : "");
}
static void fmod_test_stall(void) {
    if (!g_fstall_n || ++g_fstall_k % (unsigned)g_fstall_n) return;
    static u32 r = 12345;
    r = r * 1103515245u + 12345u;
    int ms = g_fstall_lo + (int)((r >> 16) % (unsigned)(g_fstall_hi - g_fstall_lo + 1));
    double t = fmod_now(), d = ms * 1e-3;
    while (fmod_now() - t < d) usleep(1000);
    __atomic_add_fetch(&g_fg_stalls, 1, __ATOMIC_RELAXED);
}
/* System update entry (0x10061ca0): 1 = main holds the gate, 0 = timed out (skip this call), -1 = another thread. */
int mad2_fmod_update_enter(void) {
    if (!g_fmod_main || mad2_host_tid() != g_fmod_main) return -1;
    fmod_test_stall();
    __atomic_add_fetch(&g_fg_upd, 1, __ATOMIC_RELAXED);
    if (fmod_gate_main_in(20)) return 1;
    __atomic_add_fetch(&g_fg_upd_skip, 1, __ATOMIC_RELAXED);
    return 0;
}
void mad2_fmod_update_leave(int in) { if (in == 1) fmod_gate_main_out(); }
/* event update (0x100863a0): same gate, no test stall */
int mad2_fmod_events_enter(void) {
    if (!g_fmod_main || mad2_host_tid() != g_fmod_main) return -1;
    __atomic_add_fetch(&g_fg_ev, 1, __ATOMIC_RELAXED);
    return fmod_gate_main_in(20) ? 1 : 0;
}
void mad2_fmod_events_leave(int in) { if (in == 1) fmod_gate_main_out(); }
int mad2_fmod_play_enter(void) {
    if (!g_fmod_main || mad2_host_tid() != g_fmod_main) return -1;
    __atomic_add_fetch(&g_fg_play, 1, __ATOMIC_RELAXED);
    return fmod_gate_main_in(50) ? 1 : 0;
}
void mad2_fmod_play_leave(int in) { if (in == 1) fmod_gate_main_out(); }
/* Sound::release walk (0x10050420): 1 = main holds the gate, 2 = the other thread holds it alone, 0 = timed out. */
int mad2_fmod_release_enter(void) {
    __atomic_add_fetch(&g_fg_rel, 1, __ATOMIC_RELAXED);
    int mine = g_fmod_main && mad2_host_tid() == g_fmod_main;
    if (mine) return fmod_gate_main_in(50) ? 1 : 0;
    double t = fmod_now(); int waited = 0;
    for (;;) {
        if (fmod_gate_alone_in()) { if (waited) __atomic_add_fetch(&g_fg_alone_wait, 1, __ATOMIC_RELAXED); return 2; }
        if (!g_fmod_gate || fmod_now() - t >= 0.5) { __atomic_add_fetch(&g_fg_alone_timeout, 1, __ATOMIC_RELAXED); return 0; }
        waited = 1; usleep(1000);
    }
}
void mad2_fmod_release_leave(int in) { if (in == 1) fmod_gate_main_out(); else if (in == 2) fmod_gate_alone_out(); }
/* Channel::stop pre-check: returns 0 = do not run the body, *ret is the answer; 1 = run the body (no gate to release);
 * 2 = run the body, then release the main gate; 3 = run the body, then release the alone gate. */
int mad2_fmod_stop_enter(u32 ch, u32 *ret) {
    u32 me = mad2_host_tid();
    if (!g_fmod_main || me == g_fmod_main) {
        int in = fmod_gate_main_in(50);
        if (!fmod_stop_claim(ch, me)) { if (in) fmod_gate_main_out(); *ret = 0; return 0; }
        __atomic_add_fetch(&g_fg_stop_main, 1, __ATOMIC_RELAXED);
        return in ? 2 : 1;
    }
    int alone;
    pthread_mutex_lock(&g_fmod_mu); alone = g_fmod_alone && g_fmod_alone_by == me; pthread_mutex_unlock(&g_fmod_mu);
    if (alone) {                        /* from Sound::release: that already holds the alone gate */
        if (!fmod_stop_claim(ch, me)) { *ret = 0; return 0; }
        __atomic_add_fetch(&g_fg_stop_alone, 1, __ATOMIC_RELAXED);
        if (g_fg_stop_delay > 0) usleep((useconds_t)g_fg_stop_delay * 1000u);
        return 1;
    }
    u32 id = ch >= 0x10000u ? rd32(ch + 0x70u) : 0;
again:
    if (g_fmod_gate && !g_fg_force_alone) for (;;) {
        double seen;
        pthread_mutex_lock(&g_fmod_mu); seen = g_fmod_main_seen; pthread_mutex_unlock(&g_fmod_mu);
        if (fmod_now() - seen >= 0.1) break;              /* main thread not ticking: do it alone */
        int mine;
        pthread_mutex_lock(&g_fmod_mu);
        mine = g_fask.is == FQ_FREE;
        if (mine) { g_fask.ch = ch; g_fask.id = id; g_fask.is = FQ_ASKED; }
        pthread_mutex_unlock(&g_fmod_mu);
        if (!mine) { usleep(1000); continue; }
        for (;;) {                                        /* wait for the main thread to take it */
            int st; double s2;
            pthread_mutex_lock(&g_fmod_mu); st = g_fask.is; s2 = g_fmod_main_seen; pthread_mutex_unlock(&g_fmod_mu);
            if (st != FQ_ASKED || fmod_now() - s2 >= 0.1) break;
            usleep(1000);
        }
        if (fmod_turn(FQ_ASKED, FQ_FREE)) break;          /* main did not take it: do it alone */
        for (double t = fmod_now(); ; ) {                 /* taken: wait for its result, up to 0.5 s */
            int st;
            pthread_mutex_lock(&g_fmod_mu); st = g_fask.is; pthread_mutex_unlock(&g_fmod_mu);
            if (st != FQ_RUNNING || fmod_now() - t >= 0.5) break;
            usleep(1000);
        }
        if (fmod_turn(FQ_RUNNING, FQ_LEFT)) {
            __atomic_add_fetch(&g_fg_stop_left, 1, __ATOMIC_RELAXED);
            *ret = 0; return 0;
        }
        pthread_mutex_lock(&g_fmod_mu); u32 r = g_fask.r; pthread_mutex_unlock(&g_fmod_mu);
        fmod_turn(FQ_DONE, FQ_FREE);
        __atomic_add_fetch(&g_fg_stop_done, 1, __ATOMIC_RELAXED);
        *ret = r; return 0;
    }
    int in = 1;
    for (double t = fmod_now(); !fmod_gate_alone_in(); usleep(1000)) {
        double ms;
        pthread_mutex_lock(&g_fmod_mu); ms = g_fmod_main_seen; pthread_mutex_unlock(&g_fmod_mu);
        if (fmod_now() - ms < 0.1) goto again;
        if (fmod_now() - t > 0.5) {
            in = 0;
            __atomic_add_fetch(&g_fg_alone_timeout, 1, __ATOMIC_RELAXED);
            break;
        }
    }
    u32 r;
    if (ch < 0x10000u || id != rd32(ch + 0x70u)) {
        __atomic_add_fetch(&g_fg_stop_stale, 1, __ATOMIC_RELAXED);
        r = 0x24;                                         /* FMOD's "no such sound any more" */
    } else if (!fmod_stop_claim(ch, me)) r = 0;
    else {
        *ret = 0;
        __atomic_add_fetch(&g_fg_stop_alone, 1, __ATOMIC_RELAXED);
        if (g_fg_stop_delay > 0) usleep((useconds_t)g_fg_stop_delay * 1000u);
        return in ? 3 : 1;
    }
    if (in) fmod_gate_alone_out();
    *ret = r; return 0;
}
void mad2_fmod_stop_leave(u32 ch, int g) {
    fmod_stop_unclaim(ch, mad2_host_tid());
    if (g == 2) fmod_gate_main_out();
    else if (g == 3) fmod_gate_alone_out();
}
/* The main thread, every tick (native_tick60.h): takes a stop handed over by the sound thread, after letting an
 * alone-holder finish. */
static void mad2_fmod_asked(u32 scratch_esp) {
    if (!g_fmod_main || mad2_host_tid() != g_fmod_main) return;
    __atomic_add_fetch(&g_fg_tick, 1, __ATOMIC_RELAXED);
    pthread_mutex_lock(&g_fmod_mu); g_fmod_main_seen = fmod_now(); pthread_mutex_unlock(&g_fmod_mu);
    if (g_fmod_gate) {
        int alone;
        pthread_mutex_lock(&g_fmod_mu); alone = g_fmod_alone; pthread_mutex_unlock(&g_fmod_mu);
        if (alone && fmod_gate_main_in(50)) fmod_gate_main_out();
        int st;
        pthread_mutex_lock(&g_fmod_mu); st = g_fask.is; pthread_mutex_unlock(&g_fmod_mu);
        if (st == FQ_ASKED && fmod_turn(FQ_ASKED, FQ_RUNNING)) {
            u32 ch, id, r;
            pthread_mutex_lock(&g_fmod_mu); ch = g_fask.ch; id = g_fask.id; pthread_mutex_unlock(&g_fmod_mu);
            if (ch < 0x10000u || id != rd32(ch + 0x70u)) {
                __atomic_add_fetch(&g_fg_stop_stale, 1, __ATOMIC_RELAXED);
                r = 0x24;
            } else r = call_guest_ecx(0x1001ea00u, ch, 0, 0, 0, 0, scratch_esp);
            pthread_mutex_lock(&g_fmod_mu); g_fask.r = r; pthread_mutex_unlock(&g_fmod_mu);
            if (!fmod_turn(FQ_RUNNING, FQ_DONE)) fmod_turn(FQ_LEFT, FQ_FREE);
            __atomic_add_fetch(&g_fg_stop_ask, 1, __ATOMIC_RELAXED);
        }
    }
    static unsigned k;
    if (g_fg_log && ++k % 600 == 0)
        fprintf(stderr, "mad2-fmod-gate: calls tick=%u upd=%u skip=%u ev=%u play=%u rel=%u | stops main=%u asked=%u done=%u alone=%u left=%u claim=%u stale=%u | waits main=%u timeout=%u alone_timeout=%u; stalls=%u\n",
                g_fg_tick, g_fg_upd, g_fg_upd_skip, g_fg_ev, g_fg_play, g_fg_rel,
                g_fg_stop_main, g_fg_stop_ask, g_fg_stop_done, g_fg_stop_alone, g_fg_stop_left, g_fg_stop_claim, g_fg_stop_stale,
                g_fg_min_wait, g_fg_min_timeout, g_fg_alone_timeout, g_fg_stalls);
}
static int mad2_cs_all(void) {
    static int v = -1;
#ifdef __aarch64__      /* ARM may show another thread's writes in another order than x86 does: every lock has to be one there. MAD2_REAL_CS=0 = as on the PC */
    if (v < 0) { const char *e = getenv("MAD2_REAL_CS"); v = !(e && *e == '0'); }
#endif
    if (v < 0) v = getenv("MAD2_REAL_CS") != NULL;
    return v;
}
static int mad2_cs_fmod(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("MAD2_FMOD_CS"); v = !(e && *e == '0'); }
    return v;
}
static int mad2_cs_core(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("MAD2_CORE_CS"); v = !(e && *e == '0'); }
    return v;
}
static int mad2_cs_real(u32 ra) {       /* ra = who initialises the critical section */
    return mad2_cs_all() || (mad2_cs_fmod() && ra >= MAD2_FMOD_LO && ra < MAD2_FMOD_HI)
                         || (mad2_cs_core() && ra >= MAD2_CORE_LO && ra < MAD2_CORE_HI);
}
static unsigned mad2_cs_hash(u32 a) { a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; return a & (MAD2_CS_MAX - 1); }
/* create: 0 = lookup only, 1 = insert if missing, 2 = insert or reset (InitializeCriticalSection on reused memory) */
static struct mad2_cs *mad2_cs_find(u32 addr, int create) {
    struct mad2_cs *tomb = NULL, *hit = NULL;
    if (!create) {   /* hot path (every engine Enter/Leave): lock-free probe; writers publish state last (release) */
        if (!__atomic_load_n(&g_cs_live, __ATOMIC_ACQUIRE)) return NULL;
        unsigned h = mad2_cs_hash(addr);
        for (unsigned n = 0; n < MAD2_CS_MAX; n++, h = (h + 1) & (MAD2_CS_MAX - 1)) {
            struct mad2_cs *e = &g_cs_tab[h];
            u32 st = __atomic_load_n(&e->state, __ATOMIC_ACQUIRE);
            if (st == 0) return NULL;
            if (st == 1 && __atomic_load_n(&e->addr, __ATOMIC_RELAXED) == addr) return e;
        }
        return NULL;
    }
    pthread_mutex_lock(&g_cs_mu);
    unsigned h = mad2_cs_hash(addr);
    for (unsigned n = 0; n < MAD2_CS_MAX; n++, h = (h + 1) & (MAD2_CS_MAX - 1)) {
        struct mad2_cs *e = &g_cs_tab[h];
        if (e->state == 1 && e->addr == addr) { hit = e; break; }
        if (e->state == 2 && !tomb) tomb = e;
        if (e->state == 0) { if (!tomb) tomb = e; break; }
    }
    if (hit && create == 2) {           /* memory reused for a new CS: start over unlocked */
        pthread_mutex_init(&hit->mu, NULL);
        __atomic_store_n(&hit->owner, 0, __ATOMIC_RELEASE); hit->recursion = 0;
    } else if (!hit && create && tomb) {
        hit = tomb;
        hit->addr = addr; hit->recursion = 0;
        __atomic_store_n(&hit->owner, 0, __ATOMIC_RELEASE);
        pthread_mutex_init(&hit->mu, NULL);
        __atomic_store_n(&hit->state, 1, __ATOMIC_RELEASE);
        if (__atomic_add_fetch(&g_cs_live, 1, __ATOMIC_RELEASE) == MAD2_CS_MAX * 3 / 4) fprintf(stderr, "mad2-cs: table 75%% full (%u live)\n", g_cs_live);
    } else if (!hit && create) {
        static int warned; if (!warned++) fprintf(stderr, "mad2-cs: TABLE FULL (%u) - critical section %08x NOT locked\n", MAD2_CS_MAX, addr);
    }
    pthread_mutex_unlock(&g_cs_mu);
    return hit;
}
static void mad2_cs_init(u32 cs, u32 ra) {
    if (mad2_cs_real(ra)) mad2_cs_find(cs, 2);
    else {                              /* a no-op CS reusing a dead real one's memory must not inherit its lock */
        pthread_mutex_lock(&g_cs_mu);
        unsigned h = mad2_cs_hash(cs);
        for (unsigned n = 0; n < MAD2_CS_MAX; n++, h = (h + 1) & (MAD2_CS_MAX - 1)) {
            struct mad2_cs *e = &g_cs_tab[h];
            if (e->state == 0) break;
            if (e->state == 1 && e->addr == cs) { __atomic_store_n(&e->state, 2, __ATOMIC_RELEASE); __atomic_sub_fetch(&g_cs_live, 1, __ATOMIC_RELEASE); break; }
        }
        pthread_mutex_unlock(&g_cs_mu);
    }
}
static void mad2_cs_delete(u32 cs) {
    pthread_mutex_lock(&g_cs_mu);
    unsigned h = mad2_cs_hash(cs);
    for (unsigned n = 0; n < MAD2_CS_MAX; n++, h = (h + 1) & (MAD2_CS_MAX - 1)) {
        struct mad2_cs *e = &g_cs_tab[h];
        if (e->state == 0) break;
        /* Tombstone only; the mutex is not destroyed (Win32 says deleting an owned CS is undefined, and a thread could
         * still be leaving it). */
        if (e->state == 1 && e->addr == cs) { __atomic_store_n(&e->state, 2, __ATOMIC_RELEASE); __atomic_sub_fetch(&g_cs_live, 1, __ATOMIC_RELEASE); break; }
    }
    pthread_mutex_unlock(&g_cs_mu);
}
static void mad2_cs_owned(struct mad2_cs *e, u32 cs, u32 me) {
    __atomic_store_n(&e->owner, me, __ATOMIC_RELEASE);
    e->recursion = 1;
    /* Keep the guest-visible RTL_CRITICAL_SECTION fields consistent for any
     * engine code reading LockCount/RecursionCount/OwningThread directly. */
    wr32(cs + 4, 0); wr32(cs + 8, 1); wr32(cs + 12, me);
}
static void mad2_cs_enter(u32 cs) {
    struct mad2_cs *e = mad2_cs_find(cs, mad2_cs_all());
    if (!e) return;
    u32 me = mad2_host_tid();
    if (__atomic_load_n(&e->owner, __ATOMIC_ACQUIRE) == me) { e->recursion++; wr32(cs + 8, e->recursion); return; }
    if (pthread_mutex_trylock(&e->mu) != 0) {
        /* Blocking: give the guest GIL away while we wait, or the owner (who needs the GIL to reach its Leave)
         * deadlocks against us. No-op when the GIL is off (the default). */
        mad2_gil_release();
        pthread_mutex_lock(&e->mu);
        mad2_gil_acquire();
    }
    mad2_cs_owned(e, cs, me);
}
static void mad2_cs_leave(u32 cs) {
    struct mad2_cs *e = mad2_cs_find(cs, 0);
    if (!e) return;
    if (__atomic_load_n(&e->owner, __ATOMIC_ACQUIRE) != mad2_host_tid()) return;   /* not ours: Win32 would be UB */
    if (--e->recursion == 0) {
        __atomic_store_n(&e->owner, 0, __ATOMIC_RELEASE);
        wr32(cs + 4, 0xffffffffu);   /* LockCount: unlocked */
        wr32(cs + 8, 0);
        wr32(cs + 12, 0);            /* OwningThread */
        pthread_mutex_unlock(&e->mu);
    } else wr32(cs + 8, e->recursion);
}
static int mad2_cs_try(u32 cs) {
    struct mad2_cs *e = mad2_cs_find(cs, mad2_cs_all());
    if (!e) return 1;
    u32 me = mad2_host_tid();
    if (__atomic_load_n(&e->owner, __ATOMIC_ACQUIRE) == me) { e->recursion++; wr32(cs + 8, e->recursion); return 1; }
    if (pthread_mutex_trylock(&e->mu) == 0) { mad2_cs_owned(e, cs, me); return 1; }
    return 0;
}
static u32 ptd_block = 0;

/* ---- guest COM emulation ------------------------------------------
 * Vtables live in the guest arena; entries are fake guest addresses
 * (COM_VT_BASE + n*4) that xrc_dispatch routes into the handlers below. */
#define COM_VT_BASE 0x70090000u
/* Must never wrap: wrapped slots alias other interfaces' argc entries and
 * corrupt every later COM call's stack cleanup. 0x70090000..0x700A0000 is
 * dispatch-magic space (no mapping behind it). */
#define COM_MAX_METHODS 16384
static u32 com_vt_next;
static pthread_mutex_t g_com_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 guest_alloc(u32 n);
/* per-fake-method stdcall arg counts (self included) */
static u8 com_argc[COM_MAX_METHODS];
static u32 g_xmldoc_vt;                 /* fake MSXML DOMDocument vtable */
static u32 g_xmllist;                   /* the one always-empty node list */
static unsigned g_xmldoc_calls;
/* IDirectInput8A: QI,AddRef,Release,CreateDevice,EnumDevices,GetDevStatus,
 * RunControlPanel,Initialize,FindDevice,EnumBySemantics,ConfigureDevices */
static const u8 argc_dinput8[12] = {3,1,1,4,5,2,3,3,4,7,8,0};
/* IDirectInputDevice8A vtable (self included in every count):
 * 0 QI, 1 AddRef, 2 Release, 3 GetCapabilities, 4 EnumObjects,
 * 5 GetProperty, 6 SetProperty, 7 Acquire, 8 Unacquire,
 * 9 GetDeviceState, 10 GetDeviceData, 11 SetDataFormat,
 * 12 SetEventNotification, 13 SetCooperativeLevel, 14 GetObjectInfo,
 * 15 GetDeviceInfo, 16 RunControlPanel, 17 Initialize, 18 Poll. */
/* IDirectInputDevice8A, self included in every count (32 methods; Poll is slot 25). */
static const u8 argc_didev8[32] = {3,1,1,2,4,3,3,1,1,3,5,2,2,3,4,2,3,4,5,4,3,2,2,3,2,1,4,5,4,4,4,2};
#define DIDEV8_SLOTS 32
/* IDirectSound8: QI,AddRef,Release,CreateSoundBuffer,GetCaps,Duplicate,
 * SetCoopLevel,Compact,Initialize,GetCaps2 */
static const u8 argc_ds8[12] = {3,1,1,4,2,3,3,1,2,2,2,2};
static volatile u32 g_fmod_mixrate;   /* rate the engine gave System::setSoftwareFormat */
static u32 g_ds8_vts[16]; static unsigned g_ds8_nvt;
static void mad2_ds8_vt_note(u32 vt) { if (g_ds8_nvt < 16) g_ds8_vts[g_ds8_nvt++] = vt; }
static int mad2_is_ds8_vt(u32 vt) { for (unsigned i = 0; i < g_ds8_nvt; i++) if (g_ds8_vts[i] == vt) return 1; return 0; }
/* IDirectSoundBuffer8: QI,AddRef,Release,GetCaps,GetCurrentPosition,GetFormat,
 * GetStatus,GetVolume,GetPan,GetFrequency,GetPlayPosition?,Play,Stop,Lock,Unlock,
 * Restore,SetFormat,SetVolume,SetPan,SetFrequency,Stop2 */
/* real IDirectSoundBuffer8 order: QI,AddRef,Release,GetCaps,GetCurrentPosition,
 * GetFormat,GetVolume,GetPan,GetFrequency,GetStatus,Initialize,Lock,Play,
 * SetCurrentPosition,SetFormat,SetVolume,SetPan,SetFrequency,Stop,Unlock,
 * Restore,SetFX,AcquireResources,GetObjectInPath (self counted) */
static const u8 argc_dsb8[24] = {3,1,1,2,3,4,2,2,2,2,3,8,4,2,2,2,2,2,1,5,1,4,4,5};
#include "d3d9_abi_generated.h"
/* the live interface handles, set when CreateDevice hands them out */
static u32 g_d3d9_obj, g_dev_obj, g_dev_vt, g_surf_vt, g_tex_vt, g_buf_vt;
static u32 g_didev_vt;   /* IDirectInputDevice8 vtable, for GetDeviceState */
static u32 g_di8_vt;     /* IDirectInput8 vtable, for interface-local slot decode */
static u32 g_di_lasttype; /* dwDevType of the device currently being enumerated */
u32 mad2_di_ref;          /* pvRef for the current EnumDevices callback */
static int vt_slot_of(u32 vt, u32 target, unsigned n) {
    for (unsigned k = 0; k < n; k++)
        if (rd32(vt + 4 * k) == target) return (int)k;
    return -1;
}
static u32 com_vtbl_new(unsigned nmethods, const u8 *argcs) {
    u32 vt;
    /* Slots must never wrap: wrapped slots alias other interfaces' argc
     * entries and corrupt every later COM call's stack cleanup. Also
     * serialize reservation so concurrent interfaces cannot interleave
     * their slot ranges. */
    pthread_mutex_lock(&g_com_mu);
    if (nmethods > COM_MAX_METHODS - com_vt_next) {
        pthread_mutex_unlock(&g_com_mu);
        die("COM vtable slots exhausted");
    }
    vt = guest_alloc(4 * nmethods);
    for (unsigned k = 0; k < nmethods; k++) {
        u32 slot = com_vt_next++;
        wr32(vt + 4 * k, COM_VT_BASE + slot * 4);
        com_argc[slot] = argcs ? argcs[k] : 1;
    }
    pthread_mutex_unlock(&g_com_mu);
    return vt;
}
/* nested-guest-call sentinel frames are defined above invoke_guest. */
static int com_method_of(u32 t) {
    if (t < COM_VT_BASE || t >= COM_VT_BASE + COM_MAX_METHODS * 4) return -1;
    if ((t - COM_VT_BASE) & 3) return -1;
    return (int)((t - COM_VT_BASE) / 4);
}
/* Invoke a guest (translated) function with up to 4 args on a scratch
 * frame; returns its eax. The callee cleans its own args per convention. */
static u32 call_guest(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp) {
    if (com_method_of(fn) >= 0 || fn >= STUB_BASE) return 0;
    XFn f = translation_of(fn);
    if (!f) return 0;
    XCtx t;
    memset(&t, 0, sizeof t);
    t.esp = scratch_esp;
    t.fcw = mad2_fcw_init();
    t.mxcsr = 0x1f80;
    wr32(t.esp + 0x00, 0xfffffff0u);   /* sentinel return */
    wr32(t.esp + 0x04, a0);
    wr32(t.esp + 0x08, a1);
    wr32(t.esp + 0x0c, a2);
    wr32(t.esp + 0x10, a3);
    int fi = guest_frame_push();
    struct mad2_guest_frame *fr = &g_guest_frames[fi];
    mad2_gil_acquire();
    if (setjmp(fr->jb) == 0) {
        f(&t);
        mad2_gil_release();
        guest_frame_pop();
        return t.eax;
    }
    mad2_gil_release();
    guest_frame_pop();
    return fr->return_eax;
}

/* Variant that sets the guest ECX (a thiscall/member callback receives its
 * object in ECX; DirectInput's EnumDevices callback in igDisplay is compiled
 * that way and reads its context object from ECX). */
static u32 call_guest_ecx(u32 fn, u32 this_ecx, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp) {
    if (com_method_of(fn) >= 0 || fn >= STUB_BASE) return 0;
    XFn f = translation_of(fn);
    if (!f) return 0;
    XCtx t;
    memset(&t, 0, sizeof t);
    t.esp = scratch_esp;
    t.ecx = this_ecx;
    t.fcw = mad2_fcw_init();
    t.mxcsr = 0x1f80;
    wr32(t.esp + 0x00, 0xfffffff0u);
    wr32(t.esp + 0x04, a0);
    wr32(t.esp + 0x08, a1);
    wr32(t.esp + 0x0c, a2);
    wr32(t.esp + 0x10, a3);
    int fi = guest_frame_push();
    struct mad2_guest_frame *fr = &g_guest_frames[fi];
    mad2_gil_acquire();
    if (setjmp(fr->jb) == 0) {
        f(&t);
        mad2_gil_release();
        guest_frame_pop();
        return t.eax;
    }
    mad2_gil_release();
    guest_frame_pop();
    return fr->return_eax;
}


#include "native_mad1moves.h"
static volatile int g_wp_armed, g_wp_hits;
static u32 g_wp_lo, g_wp_hi;   /* watched byte range, 0 = unset */
static pthread_mutex_t g_heap_mu = PTHREAD_MUTEX_INITIALIZER;
/* Guest heap blocks carry a 16-byte header so realloc/size/free can work.
 * Guest code only ever sees the pointer past the header. A bump allocator is
 * enough for bring-up: blocks are never reused, and a freed block is marked
 * dead so a double free or use-after-free is detectable rather than silent. */
#define GUEST_HDR 16u
#define GUEST_HEAP_MAGIC 0x4d324841u   /* 'M2HA' */
#define GUEST_HEAP_DEAD  0x4d324844u   /* 'M2HD' */
static u32 g_cur_guest_eip;
static volatile u64 g_heap_dead_bytes;
static void on_crash_signal(int sig, siginfo_t *si, void *ctx);
#define MAD2_ALLOC_RING 512
static struct { u32 addr, size, eip; } g_alloc_ring[MAD2_ALLOC_RING];
static unsigned g_alloc_n;
/* Size classes: 16-byte steps up to 1 KB, then 8 steps per doubling (<= ~12% rounding). Header: +0 magic, +4 requested size
 * (16-rounded, what HeapSize reports), +8 capacity (class size), +12 next-free link while the block sits in a bin.
 * Freed blocks go to their class bin and are reused (zeroed) by later allocations; the old bump-only heap never reused
 * anything, so a few level loads (~150-200 MB freed each) exhausted the 1.75 GB window: HeapAlloc then returned NULL,
 * FMOD could not open its music stream, and cutscenes waiting on sound skipped. MAD2_HEAP_NOREUSE=1 = old behaviour. */
#define GUEST_NBINS 256
static u32 g_heap_bin[GUEST_NBINS];
static u32 g_heap_top = 0x80000000u;
#ifdef MAD2_NATIVE32
#ifdef _WIN32
#define GUEST_HEAP_LIMIT g_heap_limit
#else
#define GUEST_HEAP_LIMIT 0xc0000000u   /* native32_map("guest heap") is only 1 GB; never hand out addresses past it */
#endif
#else
#define GUEST_HEAP_LIMIT 0xf0000000u
#endif
static void guest_size_class(u32 n, u32 *cap, u32 *idx) {
    if (n <= 1024u) { *cap = n; *idx = n / 16u; return; }
    unsigned k = 31u - (unsigned)__builtin_clz(n - 1u);          /* 2^k < n <= 2^(k+1) */
    u32 step = (1u << k) / 8u;
    u32 c = ((n + step - 1u) / step) * step;
    *cap = c; *idx = 64u + (k - 10u) * 8u + (c - (1u << k)) / step;
}
static int guest_heap_reuse(void) { static int v = -1; if (v < 0) v = getenv("MAD2_HEAP_NOREUSE") == NULL; return v; }
static u32 guest_try_alloc(u32 n) {
    if (n > 0xe0000000u) return 0;
    u32 requested = n;
    n = (n + 15u) & ~15u;
    if (!n) n = 16;
    u32 cap, idx; guest_size_class(n, &cap, &idx);
    pthread_mutex_lock(&g_heap_mu);
    u32 base = 0;
    if (guest_heap_reuse() && g_heap_bin[idx]) {
        base = g_heap_bin[idx];
        g_heap_bin[idx] = rd32(base + 12);
        __sync_fetch_and_sub(&g_heap_dead_bytes, (u64)cap + GUEST_HDR);
    } else {
        if ((u64)g_heap_top + GUEST_HDR + cap > (u64)GUEST_HEAP_LIMIT) {
            pthread_mutex_unlock(&g_heap_mu);
            fprintf(stderr, "mad2-heap: EXHAUSTED size=%08x top=%08x free-binned=%u MB eip=%08x\n",
                    requested, g_heap_top, (unsigned)(g_heap_dead_bytes >> 20), g_cur_guest_eip);
            return 0;
        }
        base = g_heap_top;
        g_heap_top = base + GUEST_HDR + cap;
        static u32 lastmb; u32 mb = (g_heap_top - 0x80000000u) >> 25;   /* log every 32 MB of bump growth */
        if (mb != lastmb) { lastmb = mb; fprintf(stderr, "mad2-heap: top=%08x used=%u MB free-binned=%u MB allocs=%u\n", g_heap_top,
            (g_heap_top - 0x80000000u) >> 20, (unsigned)(g_heap_dead_bytes >> 20), g_alloc_n); }
    }
    pthread_mutex_unlock(&g_heap_mu);
    wr32(base, GUEST_HEAP_MAGIC);
    wr32(base + 4, n);
    wr32(base + 8, cap);
    wr32(base + 12, 0);
    memset(xrc_mem + base + GUEST_HDR, 0, n);
    unsigned k = g_alloc_n++ & (MAD2_ALLOC_RING - 1);
    g_alloc_ring[k].addr = base; g_alloc_ring[k].size = n; g_alloc_ring[k].eip = g_cur_guest_eip;
    if (getenv("MAD2_TRACE_ALLOC") && requested >= 0x80)
        fprintf(stderr, "mad2-alloc: %08x size=%08x (req %08x) eip=%08x\n",
                base + GUEST_HDR, n, requested, g_cur_guest_eip);
    return base + GUEST_HDR;
}
static u32 guest_alloc(u32 n) {
    u32 p = guest_try_alloc(n);
    if (!p) die("guest heap exhausted");
    return p;
}
/* 0xffffffff = not one of our live blocks. */
static u32 guest_block_size(u32 p) {
    if (!p || p < 0x80000000u + GUEST_HDR || (p & 15u)) return 0xffffffffu;
    u32 base = p - GUEST_HDR;
    return rd32(base) == GUEST_HEAP_MAGIC ? rd32(base + 4) : 0xffffffffu;
}
static u32 guest_free(u32 p);
static u32 guest_realloc(u32 p, u32 n, u32 flags) {
    if (!p) return guest_try_alloc(n);
    u32 old = guest_block_size(p);
    if (old == 0xffffffffu) return 0;
    u32 base = p - GUEST_HDR, cap = rd32(base + 8);
    u32 nn = (n + 15u) & ~15u; if (!nn) nn = 16;
    if (cap && nn <= cap) {               /* fits in place (also covers HEAP_REALLOC_IN_PLACE_ONLY) */
        if (nn > old) memset(xrc_mem + p + old, 0, nn - old);
        wr32(base + 4, nn);
        return p;
    }
    if (flags & 0x10u) return 0;          /* HEAP_REALLOC_IN_PLACE_ONLY */
    u32 q = guest_try_alloc(n);
    if (!q) return 0;
    memcpy(xrc_mem + q, xrc_mem + p, old < n ? old : n);
    guest_free(p);
    return q;
}
static u32 guest_free(u32 p) {
    if (!p || p < 0x80000000u + GUEST_HDR || (p & 15u)) return 0;
    u32 base = p - GUEST_HDR;
    u32 magic = rd32(base);
    if (magic != GUEST_HEAP_MAGIC) return 0;
    u32 cap = rd32(base + 8);
    pthread_mutex_lock(&g_heap_mu);
    if (rd32(base) != GUEST_HEAP_MAGIC) { pthread_mutex_unlock(&g_heap_mu); return 0; }   /* lost a double-free race */
    wr32(base, GUEST_HEAP_DEAD);
    if (cap && guest_heap_reuse()) {
        u32 c2, idx; guest_size_class(cap, &c2, &idx);
        if (c2 == cap && idx < GUEST_NBINS) {
            wr32(base + 12, g_heap_bin[idx]);
            g_heap_bin[idx] = base;
            __sync_fetch_and_add(&g_heap_dead_bytes, (u64)cap + GUEST_HDR);
        }
    }
    pthread_mutex_unlock(&g_heap_mu);
    return 1;
}

#include "native_mad1golf.h"      /* walks the heap above */
#include "native_mad1level.h"     /* m1_ray of native_mad1moves.h */
#include "native_modsound.h"
#include "native_claws.h"
#include "native_achievements.h"
#define MAD2_CHESS_LIVE 1
#include "native_chess.h"
#undef MAD2_CHESS_LIVE
#include "native_doors.h"
#include "native_romhack.h"
#include "native_loadfast.h"
#include "native_sliders.h"
#include "native_screencopy.h"
#include "native_bones.h"
#include "native_names.h"
#include "native_savefix.h"
#include "native_fallfix.h"
#include "native_bodyworld.h"
#include "native_quiet.h"         /* which device calls the hooks above want to see */

/* ---- native D3DX constant-table bridge (opt-in) ----------------------
 * MAD2_NATIVE_D3DX_CTAB=1: D3DXGetShaderConstantTable builds a real
 * ID3DXConstantTable from the engine's shader bytes, for the two verified
 * static-shader caller chains only (ra/caller/saved-pointer/byte-count all
 * must match the frame evidence; anything else fails closed to the old
 * E_FAIL behavior). Guest maps are created once at startup with
 * MAP_FIXED_NOREPLACE and native32 implements no mprotect/munmap/
 * VirtualProtect/VirtualFree, so range validation against the known regions
 * is stable for the process lifetime. Ranges outside them are refused and
 * the bridge fails closed. This does not pin pages or make writes atomic: a
 * short copy may already have changed a word. All table operations are
 * serialized by g_d3dxct_mu. */
#ifdef MAD2_NATIVE32
#define MAD2_D3DX_REG 32u
static struct { u32 live; d3dx_com_table t; } g_d3dxct_reg[MAD2_D3DX_REG];
static pthread_mutex_t g_d3dxct_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 g_d3dxct_vt, g_d3dxct_first;

static void mad2_d3dx_map_reject(u32 addr, size_t n, int write) {
    static unsigned logged, nseen;
    static u32 seen[16];
    for (unsigned i = 0; i < nseen; i++) if (seen[i] == addr) return;
    if (nseen < 16) seen[nseen++] = addr;
    if (logged++ < 24)
        fprintf(stderr, "mad2-d3dx: map reject addr=%08x size=%zu write=%d\n", addr, n, write);
}

static void *mad2_d3dx_map(void *ctx, u32 addr, size_t n, int write) {
    (void)ctx;
    if (!addr) { mad2_d3dx_map_reject(addr, n, write); return NULL; }
    u64 lo = addr, hi = lo + n;
    if (n && hi > 0x100000000ull) { mad2_d3dx_map_reject(addr, n, write); return NULL; }
    if (!n) return xrc_mem + addr;
    if ((lo >= 0x80000000ull && hi <= 0xc0000000ull) ||
        (lo >= (u64)(STACK_TOP - 0x04000000u) && hi <= (u64)STACK_TOP) ||
        (lo >= GUEST_STR_START && hi <= GUEST_STR_LIMIT) ||
        (lo >= (u64)TEB_ADDR && hi <= (u64)TEB_ADDR + 0x10000ull) ||
        (lo >= GUEST_TLS_ARRAY && hi <= (u64)GUEST_TLS_ARRAY + 0x10000ull))
        return xrc_mem + addr;
    for (unsigned i = 0; i < nmodules; i++)
        if (lo >= modules[i].base && hi <= (u64)modules[i].base + modules[i].size)
            return xrc_mem + addr;
    mad2_d3dx_map_reject(addr, n, write);
    return NULL;
}
static u32 mad2_d3dx_alloc(void *ctx, u32 n) { (void)ctx; return guest_try_alloc(n); }
static void mad2_d3dx_free(void *ctx, u32 p) { (void)ctx; guest_free(p); }

#define MAD2_D3DX_BUFFER_REG 32u
static struct { u32 live; d3dx_buffer_safe b; } g_d3dxbuf_reg[MAD2_D3DX_BUFFER_REG];
static pthread_mutex_t g_d3dxbuf_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 g_d3dxbuf_vt, g_d3dxbuf_first;
/* The registered object's address must remain stable: the copy adapter's
 * callbacks point at the object. Registry, creation and dispatch share a lock. */
static u32 mad2_d3dx_buffer_create(const void *data, size_t len) {
    u32 guest=0;
    pthread_mutex_lock(&g_d3dxbuf_mu);
    if (!g_d3dxbuf_vt) {
        g_d3dxbuf_vt=com_vtbl_new(5,d3dx_buffer_argc);
        g_d3dxbuf_first=(rd32(g_d3dxbuf_vt)-COM_VT_BASE)/4;
    }
    for (unsigned i=0;i<MAD2_D3DX_BUFFER_REG;i++) if (!g_d3dxbuf_reg[i].live) {
        d3dx_buffer_safe_env env={(uintptr_t)xrc_mem,NULL,mad2_d3dx_alloc,mad2_d3dx_free};
        d3dx_buffer_safe *b=&g_d3dxbuf_reg[i].b;
        if (d3dx_buffer_safe_create(b,&env,data,len,g_d3dxbuf_vt)==D3DX_BUFFER_OK) {
            g_d3dxbuf_reg[i].live=1;guest=b->object.guest;
        }
        break;
    }
    pthread_mutex_unlock(&g_d3dxbuf_mu);
    return guest;
}
static void mad2_d3dx_buffer_dispatch(XCtx *c,u32 self,unsigned slot,unsigned argc) {
    u32 a[3]={0},r=D3DX_BUFFER_INVALIDCALL;
    if(argc<=3) {
        for(unsigned i=0;i<argc;i++)a[i]=stack_arg(c,i);
        pthread_mutex_lock(&g_d3dxbuf_mu);
        for(unsigned i=0;i<MAD2_D3DX_BUFFER_REG;i++)
            if(g_d3dxbuf_reg[i].live && g_d3dxbuf_reg[i].b.object.guest==self) {
                r=d3dx_buffer_safe_invoke(&g_d3dxbuf_reg[i].b,slot,a);
                if(slot==2 && !r)g_d3dxbuf_reg[i].live=0;
                break;
            }
        pthread_mutex_unlock(&g_d3dxbuf_mu);
    }
    c->eax=r;c->eip=rd32(c->esp);c->esp+=4+4u*argc;
}

static u32 mad2_d3dx_vtable(void) {
    if (!g_d3dxct_vt) {
        u32 vt = com_vtbl_new(27, d3dx_com_argc);
        g_d3dxct_first = (rd32(vt) - COM_VT_BASE) / 4;
        g_d3dxct_vt = vt;
        fprintf(stderr, "mad2-d3dx: table vtable %08x slots %u..%u\n",
                vt, g_d3dxct_first, g_d3dxct_first + 26);
    }
    return g_d3dxct_vt;
}

static u32 mad2_d3dx_table_create(const unsigned char *shader, u32 len) {
    d3dx_com_env env = { NULL, mad2_d3dx_alloc, mad2_d3dx_free, mad2_d3dx_map };
    d3dx_com_table t;
    memset(&t, 0, sizeof t);
    pthread_mutex_lock(&g_d3dxct_mu);
    u32 hr = d3dx_com_create(&t, &env, shader, len, mad2_d3dx_vtable());
    if (hr != D3DX_COM_OK) {
        pthread_mutex_unlock(&g_d3dxct_mu);
        fprintf(stderr, "mad2-d3dx: create HRESULT=%08x len=%u\n", hr, len);
        return 0;
    }
    for (unsigned i = 0; i < MAD2_D3DX_REG; i++) {
        if (!g_d3dxct_reg[i].live) {
            g_d3dxct_reg[i].live = 1;
            g_d3dxct_reg[i].t = t;
            pthread_mutex_unlock(&g_d3dxct_mu);
            fprintf(stderr, "mad2-d3dx: table %08x constants=%u\n", t.guest, t.ctab.constant_count);
            return t.guest;
        }
    }
    pthread_mutex_unlock(&g_d3dxct_mu);
    d3dx_com_release(&t);   /* never publish an unregistered table */
    fprintf(stderr, "mad2-d3dx: registry full\n");
    return 0;
}

static void mad2_d3dx_buffer_discard(u32 guest) {
    pthread_mutex_lock(&g_d3dxbuf_mu);
    for(unsigned i=0;i<MAD2_D3DX_BUFFER_REG;i++)
        if(g_d3dxbuf_reg[i].live && g_d3dxbuf_reg[i].b.object.guest==guest) {
            (void)d3dx_buffer_release(&g_d3dxbuf_reg[i].b.object);
            g_d3dxbuf_reg[i].live=0;break;
        }
    pthread_mutex_unlock(&g_d3dxbuf_mu);
}
static void mad2_d3dx_table_discard(u32 guest) {
    pthread_mutex_lock(&g_d3dxct_mu);
    for(unsigned i=0;i<MAD2_D3DX_REG;i++)
        if(g_d3dxct_reg[i].live && g_d3dxct_reg[i].t.guest==guest) {
            (void)d3dx_com_release(&g_d3dxct_reg[i].t);
            g_d3dxct_reg[i].live=0;break;
        }
    pthread_mutex_unlock(&g_d3dxct_mu);
}
/* Opt-in native compiler. All arguments are copied before any output write;
 * overlapping output slots are rejected. Checked guest writes are not atomic:
 * if publication fails after writing any part of an object pointer, retain
 * that object rather than creating a dangling guest pointer. */
static u32 mad2_d3dx_compile_native(XCtx *c,const char *library) {
    const u32 invalid=0x80070057u, pointer=0x80004003u, notimpl=0x80004001u;
    u32 out[3]={stack_arg(c,7),stack_arg(c,8),stack_arg(c,9)};
    u32 objects[3]={0,0,0},published[3]={0,0,0};
    nvg_request req={stack_arg(c,0),stack_arg(c,1),stack_arg(c,2),stack_arg(c,3),
                     stack_arg(c,4),stack_arg(c,5),stack_arg(c,6)};
    nvg_input input={0};nvc_result result={0};int gathered,compiled;u32 hr=invalid,zero=0;
    if(!out[0])return invalid;
    for(unsigned i=0;i<3;i++) if(out[i]) {
        if((u64)out[i]+4>0x100000000ull)return invalid;
        for(unsigned j=0;j<i;j++)if(out[j] && (u64)out[i]<(u64)out[j]+4 && (u64)out[j]<(u64)out[i]+4)
            return invalid;
    }
    gathered=nvg_gather((uintptr_t)xrc_mem,&req,&input);
    for(unsigned i=0;i<3;i++)if(out[i] && ngc_write((uintptr_t)xrc_mem,out[i],&zero,4).status!=NGC_OK){hr=pointer;goto done;}
    if(gathered!=NVG_OK){hr=gathered==NVG_NO_MEMORY ? 0x8007000eu : invalid;goto done;}
    compiled=nvc_compile(library,input.source,input.length,input.entry,input.profile,input.flags,
                         input.macros,input.macro_count,&result);
    if(compiled==NVC_NO_MEMORY){hr=0x8007000eu;goto done;}
    if(compiled==NVC_UNSUPPORTED || compiled==NVC_INCLUDE_UNSUPPORTED || compiled==NVC_NO_LIBRARY){hr=notimpl;goto done;}
    if(compiled==NVC_INVALID){hr=invalid;goto done;}
    if(out[1] && result.messages && *result.messages) {
        objects[1]=mad2_d3dx_buffer_create(result.messages,strlen(result.messages)+1);
        if(!objects[1]){hr=0x8007000eu;goto done;}
    }
    if(compiled==NVC_OK) {
        objects[0]=mad2_d3dx_buffer_create(result.code,result.size);
        if(!objects[0]){hr=0x8007000eu;goto done;}
        if(out[2]) {
            objects[2]=mad2_d3dx_table_create(result.code,(u32)result.size);
            if(!objects[2]){hr=D3DX_COM_INVALIDDATA;goto done;}
        }
        hr=0;
    } else hr=D3DX_COM_INVALIDDATA;
    /* Publish the primary shader last. A failed/partial write may already
     * expose a prefix; retain any object whose publication was attempted. */
    const unsigned order[3]={2,1,0};
    for(unsigned j=0;j<3;j++) {
        unsigned i=order[j];if(!out[i] || !objects[i])continue;
        published[i]=1;
        if(ngc_write((uintptr_t)xrc_mem,out[i],&objects[i],4).status!=NGC_OK){hr=pointer;goto done;}
    }
done:
    if(hr) {
        if(objects[0] && !published[0])mad2_d3dx_buffer_discard(objects[0]);
        if(objects[1] && !published[1])mad2_d3dx_buffer_discard(objects[1]);
        if(objects[2] && !published[2])mad2_d3dx_table_discard(objects[2]);
    }
    nvc_result_free(&result);nvg_input_free(&input);return hr;
}

/* D3DX takes a pointer with no byte length. Discover a bounded extent by
 * walking instruction/comment lengths to END using checked guest reads, then
 * make one full copy and parse that copy. No borrowed pointer or speculative
 * reads beyond END; concurrent guest mutation can still change the snapshot.
 * Output commits are checked but not atomic and may partially write. */
static u32 mad2_d3dx_input_semantics(XCtx *c) {
    const size_t max=65536;u32 shader=stack_arg(c,0),out=stack_arg(c,1),countp=stack_arg(c,2);
    struct native_d3dx_semantic semantics[32];size_t count=0,pos=4,len=0;u32 *words=NULL,hr=D3DX_COM_INVALIDDATA;
    if(!shader || !countp)return D3DX_COM_INVALIDCALL;
    while(pos+4<=max) {
        unsigned char raw[4];u32 token,op;size_t advance;
        if((u64)shader+pos+4>0x100000000ull || ngc_read((uintptr_t)xrc_mem,shader+(u32)pos,raw,4).status!=NGC_OK)goto done;
        token=d3dx_ctab_u32(raw);op=token&0xffffu;
        if(token==0x0000ffffu){len=pos+4;break;}
        if(op==0xffffu)goto done;
        if(op==0xfffeu){if(token&0x80000000u)goto done;advance=4u+4u*((token>>16)&0x7fffu);}
        else advance=4u+4u*((token>>24)&15u);
        if(advance>max-pos)goto done;
        pos+=advance;
    }
    if(!len || !(words=malloc(len))){hr=len?D3DX_COM_OUTOFMEMORY:D3DX_COM_INVALIDDATA;goto done;}
    if(ngc_read((uintptr_t)xrc_mem,shader,words,len).status!=NGC_OK)goto done;
    for(size_t i=0;i<len/4;i++) {unsigned char *p=(unsigned char *)words+4*i;words[i]=d3dx_ctab_u32(p);}
    enum native_d3dx_sem_status parsed=native_d3dx_input_semantics(words,len/4,semantics,32,&count);
    if(parsed!=NATIVE_D3DX_SEM_OK) {
        const char *dir=getenv("MAD2_D3DX_SEM_DUMP_DIR");
        if(dir && *dir) {
            static unsigned dumped;unsigned id=__sync_fetch_and_add(&dumped,1);
            if(id<32) {
                char path[1024];int n=snprintf(path,sizeof path,"%s/sem-%03u-%08x.bin",dir,id,shader);
                if(n>0 && (size_t)n<sizeof path) {
                    FILE *f=fopen(path,"wb");
                    if(f) {size_t written=fwrite(words,1,len,f);int closed=fclose(f);
                        fprintf(stderr,"mad2-d3dx: sem-dump %s bytes=%zu status=%d close=%d\n",path,written,(int)parsed,closed);}
                }
            }
        }
        goto done;
    }
    if(out && count) {
        unsigned char bytes[32*8];
        for(size_t i=0;i<count;i++){d3dx_com_put32(bytes+i*8,semantics[i].usage);d3dx_com_put32(bytes+i*8+4,semantics[i].usage_index);}
        if(ngc_write((uintptr_t)xrc_mem,out,bytes,count*8).status!=NGC_OK){hr=D3DX_COM_INVALIDCALL;goto done;}
    }
    { unsigned char bytes[4];d3dx_com_put32(bytes,(u32)count);
      if(ngc_write((uintptr_t)xrc_mem,countp,bytes,4).status!=NGC_OK){hr=D3DX_COM_INVALIDCALL;goto done;} }
    hr=0;
done:
    if(getenv("MAD2_D3DX_SEMANTICS_TRACE"))
        fprintf(stderr,"mad2-d3dx: semantics shader=%08x bytes=%zu count=%zu hr=%08x\n",shader,len,count,hr);
    free(words);return hr;
}

static void mad2_d3dx_dispatch(XCtx *c, u32 self, unsigned slot, unsigned argc) {
    u32 args[27];
    u32 r = D3DX_COM_INVALIDCALL;
    if (argc <= 27) {
        for (unsigned i = 0; i < argc; i++) args[i] = stack_arg(c, i);
        pthread_mutex_lock(&g_d3dxct_mu);
        for (unsigned i = 0; i < MAD2_D3DX_REG; i++) {
            if (g_d3dxct_reg[i].live && g_d3dxct_reg[i].t.guest == self) {
                r = d3dx_com_invoke(&g_d3dxct_reg[i].t, slot, args);
                if (slot == 2 && r == 0) g_d3dxct_reg[i].live = 0;
                break;
            }
        }
        pthread_mutex_unlock(&g_d3dxct_mu);
    }
    c->eax = r;
    c->eip = rd32(c->esp);
    c->esp += 4 + 4u * argc;
}
#endif /* MAD2_NATIVE32 */

/* ---- real guest threads (CreateThread -> pthread) ---- */
struct guest_thread_arg {
    u32 proc, param;
    unsigned long long stack_base;
};
#define MAD2_MAX_TH 64
static pthread_t g_thr[MAD2_MAX_TH + 1];
static volatile int g_guest_teb_next = 1;   /* worker TEB index 1..15 */
static void guest_thread_register(unsigned idx, pthread_t t) {
    if (idx <= MAD2_MAX_TH) g_thr[idx] = t;
}
static int guest_thread_of(u32 h) {
    u32 idx = (h - 0x70030000u) / 4;
    return (h >= 0x70030000u && idx >= 1 && idx <= MAD2_MAX_TH) ? (int)idx : 0;
}
static void on_worker_sample(int sig, siginfo_t *si, void *ctx) {
    (void)sig; (void)si; (void)ctx;
    /* MAD2_HANG_SAMPLES arms a periodic thread-directed timer per guest
     * worker: this dumps the WORKER's own native stack, so the level-load
     * loop's hot frames are named (the main thread's SIGALRM sampler only
     * ever sees pthread_join while a worker owns the game loop). */
    void *bt[80];
    int n = backtrace(bt, 80);
    fprintf(stderr, "\nmad2-runtime: worker sample; backtrace (%d frames):\n", n);
    fflush(stderr);
    backtrace_symbols_fd(bt, n, 2);
}

static void *guest_thread_main(void *arg) {
    struct guest_thread_arg *a = arg;
    u32 proc = a->proc, param = a->param;
    unsigned long long stack = a->stack_base;
    free(a);
    {
        const char *ha = getenv("MAD2_HANG_ALARM");
        const char *hs = getenv("MAD2_HANG_SAMPLES");
#ifndef _WIN32
        if (ha && atoi(ha) > 0 && hs && atoi(hs) > 0) {
            struct sigaction sa;
            memset(&sa, 0, sizeof sa);
            sa.sa_sigaction = on_worker_sample;
            sa.sa_flags = SA_SIGINFO;
            sigemptyset(&sa.sa_mask);
            sigaction(SIGRTMIN, &sa, NULL);
            timer_t tid;
            struct sigevent sev;
            memset(&sev, 0, sizeof sev);
            sev.sigev_notify = SIGEV_THREAD_ID;
            sev.sigev_signo = SIGRTMIN;
            sev._sigev_un._tid = syscall(SYS_gettid);
            if (timer_create(CLOCK_MONOTONIC, &sev, &tid) == 0) {
                struct itimerspec its;
                struct timespec _now;
                memset(&its, 0, sizeof its);
                /* Align every worker's sampler to PROCESS start, not thread
                 * start: the game-loop thread is created ~60 s in and must be
                 * sampled in the same window as the boot threads. */
                clock_gettime(CLOCK_MONOTONIC, &_now);
                time_t elapsed = _now.tv_sec - (time_t)start_monotonic;
                time_t first = (time_t)atoi(ha) - elapsed;
                if (first < 1) first = 1;
                its.it_value.tv_sec = first;
                its.it_interval.tv_sec = 1;
                timer_settime(tid, 0, &its, NULL);
            }
        }
#else
        (void)ha; (void)hs;
#endif
    }
    /* A private TEB region per thread so fs-relative state (Self, PEB, Tls
     * slots, TLS-array pointer) is per-thread like real Win32. The old code
     * gave every worker TEB slot 1 or 2, so workers 3+ shared one TEB and
     * cross-contaminated anything reading fs:[18h]/fs:[0xE10]/fs:[0x2c]. */
    {
        unsigned ti = (unsigned)__sync_fetch_and_add(&g_guest_teb_next, 1);
        ti = ((ti - 1) % 15u) + 1u;
        u32 teb = TEB_ADDR + 0x1000u * ti;
        memset(xrc_mem + teb, 0, 0x1000);
        xrc_seg_fs = teb;
        wr32(teb + 0x00, 0xffffffffu);              /* ExceptionList */
        wr32(teb + 0x04, (u32)stack);               /* StackBase (top) */
        wr32(teb + 0x08, (u32)(stack - 0x40000u));  /* StackLimit */
        wr32(teb + 0x18, teb);                      /* Self pointer */
        wr32(teb + 0x2c, GUEST_TLS_ARRAY + 0x100u * (ti + 1u)); /* own TLS array slice */
        wr32(teb + 0x30, rd32(TEB_ADDR + 0x30u));   /* PEB (shared with main) */
    }
    XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = (u32)stack;
    c.fcw = mad2_fcw_init();
    c.mxcsr = 0x1f80;
    /* Win32 thread start: one arg, callee returns to a sentinel */
    wr32(c.esp + 0x00, 0xfffffff0u);
    wr32(c.esp + 0x04, param);
    fprintf(stderr, "mad2-runtime: guest thread tid=%lu proc=%08x param=%08x esp=%08x\n", (unsigned long)pthread_self(),
            proc, param, c.esp);
    XFn f = translation_of(proc);
    if (f) {
        mad2_gil_acquire();
        f(&c);
        mad2_gil_release();
    }
    if (getenv("MAD2_TRACE_LOADER") && param) {
        u32 a = rd32(param + 0x10);
        fprintf(stderr, "[DEBUG-waterhole-worker] proc=%08x param=%08x target=%08x arg=%08x callback_result=%08x flag=%08x\n",
                proc, param, rd32(param + 0x1c), a,
                rd32(param + 0x24), rd32(param + 0x28));
        if (proc == 0x20073260u && rd32(param + 0x1c) == 0x004015f0u && a) {
            for (unsigned off = 12; off <= 16; off += 4) {
                u32 dir = rd32(a + off);
                if (!dir) continue;
                u32 list = rd32(dir + 8);
                if (!list) continue;
                u32 count = rd32(list + 8), arr = rd32(list + 0x14);
                fprintf(stderr, "[DEBUG-waterhole-dir] arg=%08x offset=%u dir=%08x list=%08x array=%08x count=%u\n", a, off, dir, list, arr, count);
                if (arr && count <= 50000) {
                    u32 base = 0, other = 0;
                    for (u32 i = 0; i < count; i++) {
                        u32 obj = rd32(arr + i * 4);
                        if (obj && rd32(obj) == 0x200932f4u) base++;
                        else other++;
                        if (i < 5 && obj) {
                            u32 vt = rd32(obj), getter = vt ? rd32(vt + 0x48) : 0;
                            fprintf(stderr, "[DEBUG-waterhole-dir-sample] dir=%08x i=%u obj=%08x vt=%08x getter=%08x\n", dir, i, obj, vt, getter);
                            if (getter == 0x58001010u) {
                                u32 scene = rd32(obj + 0x28);
                                fprintf(stderr, "[DEBUG-waterhole-world] obj=%08x scene_info=%08x scene_node=%08x\n", obj, scene, scene ? rd32(scene + 0x14) : 0);
                            }
                        }
                    }
                    fprintf(stderr, "[DEBUG-waterhole-dir] dir=%08x igObject_vtable=%u other_or_null=%u\n", dir, base, other);
                }
            }
        }
    }
    fprintf(stderr, "mad2-runtime: guest thread proc=%08x returned eax=%08x eip=%08x esp=%08x\n", proc, c.eax, c.eip, c.esp);
    return NULL;
}

/* Windows paths are case-insensitive; Linux is not. Resolve component-wise. */
static FILE *fopen_ci(const char *path, const char *mode) {
    FILE *f = fopen(path, mode);
    if (f) return f;
#ifdef _WIN32
    return NULL;   /* Windows paths are case-insensitive already */
#endif
    char lower[1024];
    size_t n = strlen(path);
    if (n >= sizeof lower) return NULL;
    for (size_t i = 0; i <= n; i++) lower[i] = (char)tolower((unsigned char)path[i]);
    if ((f = fopen(lower, mode)) != NULL) return f;
    char cur[1024] = "";
    const char *p = path;
    int absolute = (*p == '/');
    if (absolute) cur[0] = 0;            /* "/" prefix implied when joining */
    while (*p == '/') p++;
    while (*p) {
        const char *slash = strchr(p, '/');
        size_t len = slash ? (size_t)(slash - p) : strlen(p);
        if (!len) { if (!slash) break; p++; continue; }
        char next[1024];
        snprintf(next, sizeof next, "%s/%.*s", cur, (int)len, p);
        FILE *probe = NULL;
        int matched = 0;
        DIR *d = opendir(cur[0] ? cur : (absolute ? "/" : "."));
        if (d) {
            struct dirent *e;
            while ((e = readdir(d))) {
                if (strlen(e->d_name) == len && !strncasecmp(e->d_name, p, len)) {
                    snprintf(next, sizeof next, "%s/%s", cur, e->d_name);
                    matched = 1;
                    break;
                }
            }
            closedir(d);
        }
        if (!matched) return NULL;
        (void)probe;
        snprintf(cur, sizeof cur, "%s", next);
        p += len;
        if (*p == '/') p++;
    }
    return fopen(cur[0] ? cur : "/", mode);
}

/* Windows error code for a failed host file call (errno), so the engine's getOSError sees access
 * denied or a full disk as such, not as a missing file. */
static u32 mad2_winerr(int e) {
    switch (e) {
    case ENOENT: return 2u;                 /* ERROR_FILE_NOT_FOUND */
    case ENOTDIR: return 3u;                /* ERROR_PATH_NOT_FOUND */
    case EACCES: case EPERM: case EISDIR: return 5u;   /* ERROR_ACCESS_DENIED */
    case EMFILE: return 4u;                 /* ERROR_TOO_MANY_OPEN_FILES */
    case EEXIST: return 80u;                /* ERROR_FILE_EXISTS */
    case ENOSPC: return 112u;               /* ERROR_DISK_FULL */
    case EROFS: return 19u;                 /* ERROR_WRITE_PROTECT */
    case EBUSY: return 32u;                 /* ERROR_SHARING_VIOLATION */
    case ENAMETOOLONG: return 206u;         /* ERROR_FILENAME_EXCED_RANGE */
    case ENOMEM: return 8u;                 /* ERROR_NOT_ENOUGH_MEMORY */
    case EIO: default: return 1117u;        /* ERROR_IO_DEVICE */
    }
}
/* Try one candidate path like fopen_ci, remembering the first error that is not just "no such file"
 * (a read-only folder's EACCES must not be replaced by a later fallback's ENOENT). */
static FILE *mad2_try_fopen(FILE *fp, const char *path, const char *mode, int *err) {
    if (fp) return fp;
    errno = 0;
    FILE *f = fopen_ci(path, mode);
    if (!f) {
        int e = errno;
        if (e) {
            u32 w = (u32)mad2_winerr(e);
            if (!*err || (*err == 2 && w != 2u)) *err = (int)w;
        }
    }
    return f;
}

/* Directory enumeration needs the same component-wise case semantics as files. */
static DIR *opendir_ci(const char *path) {
    DIR *d = opendir(path);
    if (d) return d;
    char cur[1024], next[1024];
    const char *p = path;
    snprintf(cur, sizeof cur, "%s", *p == '/' ? "/" : ".");
    while (*p == '/') p++;
    while (*p) {
        const char *end = strchr(p, '/');
        size_t len = end ? (size_t)(end-p) : strlen(p);
        d = opendir(cur);
        if (!d) return NULL;
        struct dirent *e;
        int found = 0;
        while ((e = readdir(d))) {
            if (strlen(e->d_name) == len && !strncasecmp(e->d_name, p, len)) {
                int n = snprintf(next, sizeof next, "%s%s%s", cur,
                    !strcmp(cur, "/") ? "" : "/", e->d_name);
                found = n > 0 && (size_t)n < sizeof next;
                break;
            }
        }
        closedir(d);
        if (!found) return NULL;
        memcpy(cur, next, strlen(next)+1);
        p += len;
        while (*p == '/') p++;
    }
    return opendir(cur);
}

static void find_data_a(DIR *d, const struct dirent *e, u32 fd) {
    if (!fd) return;
    /* WIN32_FIND_DATAA: 44-byte prefix, 260-byte name, 14-byte alternate,
     * padded to 320. Never erase the caller's adjacent return slot. */
    memset(xrc_mem + fd, 0, 320);
    struct stat st;
#ifdef _WIN32
    char full[1100];
    { size_t dl = strlen(d->dd_name); if (dl && d->dd_name[dl - 1] == '*') dl--;
      snprintf(full, sizeof full, "%.*s%s", (int)dl, d->dd_name, e->d_name); }
    if (!stat(full, &st)) {
#else
    if (!fstatat(dirfd(d), e->d_name, &st, 0)) {
#endif
        wr32(fd, S_ISDIR(st.st_mode) ? 0x10u : 0x20u);
        unsigned long long size = (unsigned long long)st.st_size;
        wr32(fd + 28, (u32)(size >> 32));
        wr32(fd + 32, (u32)size);
    }
    for (u32 k = 0; e->d_name[k] && k < 259; k++)
        xrc_mem[fd + 44 + k] = e->d_name[k];
}

/* ---- PE resource lookup: FindResourceW/LoadResource support ----
 * Walks type -> name -> first language in the module's .rsrc and returns a
 * pointer to the raw bytes inside the in-memory PE image. */
static int pe_find_resource(Module *m, u32 name, u32 type, u32 *out_ptr, u32 *out_size) {
    u32 idx = (u32)(m - modules);
    const u8 *img = file_images[idx];
    size_t n = file_sizes[idx];
    if (!img || n < 0x100) return 0;
#define R32(p) ((u32)(p)[0] | ((u32)(p)[1] << 8) | ((u32)(p)[2] << 16) | ((u32)(p)[3] << 24))
#define R16(p) ((u32)(p)[0] | ((u32)(p)[1] << 8))
    u32 pe = R32(img + 0x3c);
    if (pe + 0x100 > n) return 0;
    u32 optsz = R16(img + pe + 20), nsec = R16(img + pe + 6);
    u32 dd = pe + 24 + 96;                    /* PE32 optional header dirs */
    if (dd + 24 > n) return 0;
    u32 rsrc = R32(img + dd + 16);
    if (!rsrc) return 0;
    u32 root = 0;
    for (u32 i = 0; i < nsec; i++) {
        u32 s = pe + 24 + optsz + i * 40;
        if (s + 40 > n) break;
        u32 va = R32(img + s + 12), vs = R32(img + s + 8);
        u32 raw = R32(img + s + 20), rs = R32(img + s + 16);
        if (rsrc >= va && rsrc < va + (vs > rs ? vs : rs)) { root = raw + (rsrc - va); break; }
    }
    if (!root || root >= n) return 0;
    u32 cur = root;
    for (int level = 0; level < 3; level++) {
        u32 want = (level == 0) ? type : name;   /* type, then name, then any lang */
        if (cur + 16 > n) return 0;
        u32 nn = R16(img + cur + 12), ni = R16(img + cur + 14);
        int advanced = 0;
        for (u32 i = 0; i < nn + ni; i++) {
            u32 e = cur + 16 + i * 8;
            if (e + 8 > n) return 0;
            u32 nf = R32(img + e), of = R32(img + e + 4);
            int match = 0;
            if (level == 2) match = 1;
            else if (nf & 0x80000000u) {
                if (want > 0x10000u) {
                    u32 so = root + (nf & 0x7fffffffu);
                    if (so + 2 <= n) {
                        u32 len = R16(img + so);
                        match = 1;
                        for (u32 k = 0; k < len; k++) {
                            if (so + 2 + 2 * k + 2 > n || rd16(want + 2 * k) != R16(img + so + 2 + 2 * k)) { match = 0; break; }
                        }
                        if (match && rd16(want + 2 * len)) match = 0;
                    }
                }
            } else if (want <= 0x10000u && nf == want) {
                match = 1;
            }
            if (!match) continue;
            if (of & 0x80000000u) { cur = root + (of & 0x7fffffffu); advanced = 1; break; }
            u32 de = root + of;               /* IMAGE_RESOURCE_DATA_ENTRY */
            if (de + 8 > n) return 0;
            u32 drva = R32(img + de), dsz = R32(img + de + 4);
            u32 doff = 0;
            for (u32 j = 0; j < nsec; j++) {
                u32 s = pe + 24 + optsz + j * 40;
                u32 va = R32(img + s + 12), vs = R32(img + s + 8);
                u32 raw = R32(img + s + 20), rs = R32(img + s + 16);
                if (drva >= va && drva < va + (vs > rs ? vs : rs)) { doff = raw + (drva - va); break; }
            }
            if (!doff || doff + dsz > n) return 0;
            *out_ptr = (u32)doff;
            *out_size = dsz;
            return 1;
        }
        if (!advanced) return 0;
    }
    return 0;
#undef R32
#undef R16
}

/* ---- config shim: alchemy.xml attributes for AWL GetConfig* exports ----
 * The engine asks AWL for config values ("ScreenWidth", "Tfb/@startLevel",
 * ...). With the fake MSXML DOM empty, AWL's own map is blank; parse the
 * XML straight into a small table so the real values reach the engine. */
#define CFG_MAX 128
static struct { char key[96]; char val[128]; } g_cfg[CFG_MAX];
static unsigned g_ncfg;
static int g_cfg_loaded;

static void cfg_load(void) {
    if (g_cfg_loaded) return;
    g_cfg_loaded = 1;
    const char *gd = getenv("MAD2_GAME_DIR");
    const char *ov = getenv("MAD2_OVERRIDE_DIR");
    char path[512];
    snprintf(path, sizeof path, "%s/alchemy.xml",
             ov && *ov ? ov : (gd && *gd ? gd : "."));
    FILE *f = fopen(path, "rb");
    if (!f && ov && *ov) {
        snprintf(path, sizeof path, "%s/alchemy.xml", gd && *gd ? gd : ".");
        f = fopen(path, "rb");
    }
    if (!f) return;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    char section[48] = "";
    char *p = buf;
    while (*p && g_ncfg < CFG_MAX) {
        if (*p != '<') { p++; continue; }
        p++;
        if (*p == '/' || *p == '?' || *p == '!') { while (*p && *p != '>') p++; if (*p) p++; continue; }
        char tag[48]; int tl = 0;
        while (*p && tl < 47 && (isalnum((unsigned char)*p) || *p == '_')) tag[tl++] = *p++;
        tag[tl] = 0;
        if (tl) snprintf(section, sizeof section, "%s", tag);
        /* attributes on this tag */
        while (*p && *p != '>') {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            char an[48]; int al = 0;
            while (*p && al < 47 && (isalnum((unsigned char)*p) || *p == '_')) an[al++] = *p++;
            an[al] = 0;
            while (*p == ' ') p++;
            if (*p != '=') { if (*p && *p != '>') p++; continue; }
            p++;
            while (*p == ' ') p++;
            char av[128]; int vl = 0;
            if (*p == '"') {
                p++;
                while (*p && *p != '"' && vl < 127) av[vl++] = *p++;
                if (*p == '"') p++;
            } else if (*p == '\'') {
                p++;
                while (*p && *p != '\'' && vl < 127) av[vl++] = *p++;
                if (*p == '\'') p++;
            }
            av[vl] = 0;
            if (al && section[0]) {
                snprintf(g_cfg[g_ncfg].key, sizeof g_cfg[g_ncfg].key, "%s/%s", section, an);
                snprintf(g_cfg[g_ncfg].val, sizeof g_cfg[g_ncfg].val, "%s", av);
                g_ncfg++;
                if (g_ncfg < CFG_MAX) {
                    snprintf(g_cfg[g_ncfg].key, sizeof g_cfg[g_ncfg].key, "%s", an);
                    snprintf(g_cfg[g_ncfg].val, sizeof g_cfg[g_ncfg].val, "%s", av);
                    g_ncfg++;
                }
            }
        }
        if (*p == '>') p++;
    }
    fprintf(stderr, "mad2-runtime: config shim loaded %u keys from %s\n", g_ncfg, path);
}
/* MAD2_QUALITY=0|1|2 (Low|Medium|High) from the recomp menu's settings or the environment: beats the copy in alchemy.xml
 * and works even when that file has no saved video settings (VideoSettingsSet=0). */
static const char *mad2_quality_env(void) {
    const char *e = getenv("MAD2_QUALITY");
    return e && (!strcmp(e, "0") || !strcmp(e, "1") || !strcmp(e, "2")) ? e : NULL;
}
static const char *cfg_get(const char *key) {
    cfg_load();
    if (!key) return NULL;
    { const char *q = mad2_quality_env();
      if (q) {
          if (!strcasecmp(key, "VideoQuality") || !strcasecmp(key, "Gfx/VideoQuality")) return q;
          if (!strcasecmp(key, "VideoSettingsSet") || !strcasecmp(key, "Gfx/VideoSettingsSet")) return "1";
      } }
    for (unsigned i = 0; i < g_ncfg; i++)
        if (!strcasecmp(g_cfg[i].key, key)) return g_cfg[i].val;
    return NULL;
}

static u32 guest_bstr(const char *s) {
    size_t n = strlen(s);
    u32 p = guest_alloc(4 + 2 * ((u32)n + 1));
    wr32(p, (u32)n);                       /* BSTR length prefix */
    for (u32 i = 0; i <= n; i++) wr16(p + 4 + 2 * i, (u8)s[i]);
    return p + 4;
}

/* ---- minimal real DOM over the config XML -------------------------------
 * AWL's config loader creates an MSXML document, loads alchemy.xml, then
 * walks root children and their attributes. The earlier "empty DOM" made
 * every walk null and crashed its map layer. This tiny DOM parses the file
 * at load() time and exposes exactly the node interfaces the loader uses:
 * documentElement, childNodes list (length/item/nextNode), nodeName,
 * get_attributes named map (getNamedItem/get_item/get_length), and
 * attribute node name/nodedValue. All objects live in guest memory. */
typedef struct DomNode {
    struct DomNode *next_sib;
    struct DomNode *first_child;
    struct DomNode *parent;
    char *name;          /* guest ptr to ANSI name */
    char *value;         /* guest ptr to ANSI value (attrs) */
    struct DomNode *attrs;
    u32 is_attr;
} DomNode;
static DomNode *g_dom_root;      /* parsed root element */
static int g_dom_loaded;
static u32 g_dom_doc, g_dom_bookkeeping;

#ifdef MAD2_HOST64      /* guest objects hold a node as its number */
static DomNode *g_dom_nodes[65536];
static u32 g_dom_nnodes = 1;
#define DOM_PTR(i) (g_dom_nodes[(i) & 65535u])
static u32 dom_id(DomNode *n) { if (n) for (u32 i = 1; i < g_dom_nnodes; i++) if (g_dom_nodes[i] == n) return i; return 0; }
#define DOM_ID(n) dom_id(n)
#else
#define DOM_PTR(i) ((DomNode *)(uintptr_t)(i))
#define DOM_ID(n) ((u32)(uintptr_t)(n))
#endif
static DomNode *dom_new(void) {
    DomNode *n = calloc(1, sizeof *n);
#ifdef MAD2_HOST64
    u32 at = __atomic_fetch_add(&g_dom_nnodes, 1, __ATOMIC_RELAXED);
    if (at < 65536u) g_dom_nodes[at] = n; else die("too many XML nodes");
#endif
    return n;
}
static char *dom_strdup(const char *s) {
    u32 p = guest_alloc((u32)strlen(s) + 1);
    strcpy((char *)(xrc_mem + p), s);
    return (char *)p;
}
/* append child */
static void dom_append(DomNode *parent, DomNode *child) {
    child->parent = parent;
    if (!parent->first_child) { parent->first_child = child; return; }
    DomNode *t = parent->first_child;
    while (t->next_sib) t = t->next_sib;
    t->next_sib = child;
}
/* parse: tolerant mini-XML for config files (elements + attributes only) */
static DomNode *dom_parse(const char *buf, size_t n) {
    DomNode *root = dom_new();
    root->name = dom_strdup("root");
    DomNode *cur = root;
    size_t i = 0;
    while (i < n) {
        if (buf[i] != '<') { i++; continue; }
        i++;
        if (i < n && (buf[i] == '/' || buf[i] == '?' || buf[i] == '!')) {
            while (i < n && buf[i] != '>') i++;
            if (i < n) i++;
            if (buf[i - 2] == '/' || (i >= 2 && buf[i - 2] == '/')) {}
            /* closing tag: return to parent */
            if (i >= 2 && buf[i - 3] == '<' && buf[i - 2] == '/'); 
            if (cur && buf[0] && i >= 2) {
                /* detect </name> */
            }
            if (i >= 3 && buf[i - 3 - 0] == '>' ) {}
            if (i >= 2 && 0) {}
            /* pop for closing tags */
            if (i >= 2) {
                size_t k = i - 2;
                while (k > 0 && (buf[k] == '>' || buf[k] == ' ')) k--;
                /* find '<' after "</" */
                size_t j = k;
                while (j > 0 && buf[j] != '<') j--;
                if (j + 1 < n && buf[j + 1] == '/') { if (cur->parent) cur = cur->parent; }
            }
            continue;
        }
        char tag[64]; int tl = 0;
        while (i < n && tl < 63 && (isalnum((unsigned char)buf[i]) || buf[i] == '_')) tag[tl++] = buf[i++];
        tag[tl] = 0;
        DomNode *el = dom_new();
        el->name = dom_strdup(tag);
        dom_append(cur, el);
        /* attributes */
        while (i < n && buf[i] != '>') {
            while (i < n && isspace((unsigned char)buf[i])) i++;
            char an[64]; int al = 0;
            while (i < n && al < 63 && (isalnum((unsigned char)buf[i]) || buf[i] == '_')) an[al++] = buf[i++];
            an[al] = 0;
            while (i < n && isspace((unsigned char)buf[i])) i++;
            if (i < n && buf[i] == '=') {
                i++;
                while (i < n && isspace((unsigned char)buf[i])) i++;
                char av[256]; int vl = 0;
                if (i < n && (buf[i] == '"' || buf[i] == '\'')) {
                    char q = buf[i++];
                    while (i < n && buf[i] != q && vl < 255) av[vl++] = buf[i++];
                    if (i < n) i++;
                }
                av[vl] = 0;
                DomNode *at = dom_new();
                at->is_attr = 1;
                at->name = dom_strdup(an);
                at->value = dom_strdup(av);
                dom_append(el, at);
            } else if (i < n && buf[i] != '>') i++;
        }
        if (i < n && buf[i] == '>') i++;
        if (i > 0 && buf[i - 2] == '/') continue;   /* self-closing */
        cur = el;
    }
    return root;
}
static void dom_load_file(const char *path) {
    if (g_dom_loaded) return;
    g_dom_loaded = 1;
    FILE *f = NULL;
    char p0[512];
    /* alchemy.xml lives in a read-only install; prefer the writable overlay. */
    const char *ov = getenv("MAD2_OVERRIDE_DIR");
    size_t plen = strlen(path);
    if (ov && *ov && plen >= 11 && !strcasecmp(path + plen - 11, "alchemy.xml")) {
        snprintf(p0, sizeof p0, "%s/alchemy.xml", ov);
        f = fopen(p0, "rb");
        if (f) path = p0;
    }
    if (!f) f = fopen(path, "rb");
    if (!f) {
        const char *gd = getenv("MAD2_GAME_DIR");
        char p2[512];
        snprintf(p2, sizeof p2, "%s/alchemy.xml", gd && *gd ? gd : ".");
        f = fopen(p2, "rb");
    }
    if (!f) return;
    char buf[16384];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    g_dom_root = dom_parse(buf, n);
    fprintf(stderr, "mad2-runtime: DOM parsed %s (%zu bytes)\n", path, n);
}

/* guest-side node object layout: [0]=vt [4]=kind(2=node,5=domnode)
 * [8]=DomNode* [12]=DFS index base. We keep a C-side map from guest object
 * to DomNode via a parallel table. */
#define DOM_OBJ_MAX 4096
static struct { u32 obj; DomNode *n; int kind; } g_dom_objs[DOM_OBJ_MAX];
static unsigned g_ndom_objs;
static u32 dom_obj_for(DomNode *n) {
    for (unsigned i = 0; i < g_ndom_objs; i++)
        if (g_dom_objs[i].n == n && g_dom_objs[i].kind == 0) return g_dom_objs[i].obj;
    u32 obj = guest_alloc(16);
    wr32(obj, g_xmldoc_vt);
    wr32(obj + 4, 2);
    wr32(obj + 8, DOM_ID(n));
    wr32(obj + 12, 0);
    g_dom_objs[g_ndom_objs].obj = obj;
    g_dom_objs[g_ndom_objs].n = n;
    g_dom_objs[g_ndom_objs].kind = 0;
    g_ndom_objs++;
    return obj;
}
static DomNode *dom_node_from_obj(u32 self) {
    for (unsigned i = 0; i < g_ndom_objs; i++)
        if (g_dom_objs[i].obj == self) return g_dom_objs[i].n;
    return NULL;
}
/* node list object: [8]=head DomNode* [12]=current index */
static u32 dom_list_for(DomNode *head) {
    u32 obj = guest_alloc(16);
    wr32(obj, g_xmldoc_vt);
    wr32(obj + 4, 3);
    wr32(obj + 8, DOM_ID(head));
    wr32(obj + 12, 0);
    return obj;
}

static char *bstr_to_ansi(u32 bstr, char *buf, size_t cap) {
    size_t i = 0;
    if (bstr > 0x10000)
        for (; i + 1 < cap && rd16(bstr + 2 * i); i++) buf[i] = (char)rd16(bstr + 2 * i);
    buf[i] = 0;
    return buf;
}

void mad2_trim_input_list(void) {
    static int done;
    if (done) return;
    done = 1;
    u32 mgr = rd32(0x2a03a480u);
    if (mgr > 0x10000u && mgr < 0xf0000000u) {
        u32 lst = rd32(mgr + 8u);
        if (lst > 0x10000u && lst < 0xf0000000u) {
            u32 cnt = rd32(lst + 8u);
            u32 arr = rd32(lst + 0x14u);
            if (arr > 0x10000u && arr < 0xf0000000u) {
                fprintf(stderr, "mad2-runtime: input list %08x count %u arr=%08x", lst, cnt, arr);
                for (u32 i = 0; i < cnt && i < 10; i++) {
                    u32 o = rd32(arr + 4u * i);
                    fprintf(stderr, " [%u]=%08x(vt=%08x)", i, o,
                            (o > 0x10000u && o < 0xf0000000u) ? rd32(o) : 0);
                }
                fprintf(stderr, "\n");
                /* The engine builds keyboard/mouse controllers after the
                 * preallocated slots; move the first real controller into
                 * slot 0 and keep a small valid prefix. */
                if (cnt > 4u && rd32(arr + 16u) > 0x10000u) {
                    wr32(arr, rd32(arr + 16u));
                    wr32(arr + 4u, rd32(arr + 16u));
                }
            }
            if (cnt > 2u) wr32(lst + 8u, 2u);
        }
    }
}

void mad2_inject_test(unsigned frame) {
    if (!getenv("MAD2_INJECT_KEYS")) return;
    if (frame != 60 && frame != 180 && frame != 300) return;
    unsigned vk = frame == 60 ? 0x1b : frame == 180 ? 0x0d : 0x57;
    unsigned sc = frame == 60 ? 0x01 : frame == 180 ? 0x1c : 0x11;
    u32 mgr = rd32(0x2a03a480u);
    if (mgr < 0x10000u || mgr > 0xf0000000u) return;
    u32 lst = rd32(mgr + 8u);
    if (lst < 0x10000u || lst > 0xf0000000u) return;
    u32 arr = rd32(lst + 0x14u), cnt = rd32(lst + 8u);
    for (u32 i = 0; i < cnt && i < 16; i++) {
        u32 o = rd32(arr + 4u * i);
        if (o > 0x10000u && o < 0xf0000000u && rd32(o) == 0x2a01dc6cu) {
            fprintf(stderr, "mad2-runtime: keyDown inject vk=%02x into %08x cb=%08x\n",
                    vk, o, rd32(o + 0x44u));
            call_guest_ecx(0x2a005eb0u, o, vk, sc, 0, 0, (STACK_TOP - 0x1000u));
        }
    }
}

void mad2_log_input_globals(void) {
    static int logged, wired;
    static unsigned calls;
    calls++;
    if (!logged) {
        logged = 1;
        fprintf(stderr, "mad2-runtime: input globals a498=%08x a49c=%08x a4a0=%08x a4a4=%02x\n",
                rd32(0x2a03a498u), rd32(0x2a03a49cu), rd32(0x2a03a4a0u), rd8(0x2a03a4a4u));
    }
    if (getenv("MAD2_INIT_DISPLAY") && !wired) {
        u32 disp = 0x805265b0u;
        if (disp > 0x10000u) {
            fprintf(stderr, "mad2-runtime: getEvents disp=%08x +4c(before)=%08x\n",
                    disp, rd32(disp + 0x4cu));
            wr32(disp + 0x4cu, 0);
            u32 wm0 = rd32(0x2a03a480u);
            call_guest_ecx(0x2a009720u, disp, wm0, 0, 0, 0, (STACK_TOP - 0x1000u));
            fprintf(stderr, "mad2-runtime: after getEvents +4c=%08x a498=%08x a49c=%08x\n",
                    rd32(disp + 0x4cu), rd32(0x2a03a498u), rd32(0x2a03a49cu));
            wired = 1;
        }
    }
    { u32 im = rd32(0x2a03a498u); static int ml;
      if (im > 0x10000u && !ml) { ml = 1;
        fprintf(stderr, "mad2-runtime: real manager %08x vt=%08x +44=%08x +60=%08x +64=%08x +68=%08x\n",
            im, rd32(im), rd32(im+0x44u), rd32(im+0x60u), rd32(im+0x64u), rd32(im+0x68u)); } }
    if (wired || calls < 520) return;
    u32 wm = rd32(0x2a03a480u);
    if (!(wm > 0x10000u && wm < 0xf0000000u)) return;
    if (getenv("MAD2_WIRE_INPUT")) {
        u32 wm = rd32(0x2a03a480u);
        if (wm > 0x10000u) {
            u32 lst = rd32(wm + 8u);
            if (lst > 0x10000u) {
                u32 arr = rd32(lst + 0x14u), cnt = rd32(lst + 8u);
                for (u32 i = 0; i < cnt && i < 8; i++) {
                    u32 o = rd32(arr + 4u * i);
                    if (o > 0x10000u && o < 0xf0000000u && rd32(o) == 0x2a01dd14u) {
                        u32 p = rd32(o + 8u);
                        if (p > 0x10000u) { wr32(p + 8u, 0); fprintf(stderr, "mad2-runtime: muted Xenon producer %08x\n", o); }
                    }
                }
                wr32(lst + 8u, 4u);
                fprintf(stderr, "mad2-runtime: trimmed controller list to 4 unified\n");
            }
        }
        if (getenv("MAD2_REACTIVATE")) {
            g_reactivate = 1;
            wired = 1;
            fprintf(stderr, "mad2-runtime: scheduled WM_ACTIVATE re-init\n");
            return;
        }
        static u32 mgr;
        if (!mgr) {
            mgr = call_guest(0x2a0050f0u, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            fprintf(stderr, "mad2-runtime: igDefaultInterfaceManager instantiate -> %08x vt=%08x\n",
                    mgr, mgr ? rd32(mgr) : 0);
            if (mgr) wr32(mgr + 0x44u, 0x2a03ff00u);
            g_input_mgr = mgr;
        }
        u32 target = mgr ? mgr : 0x805265b0u;
        fprintf(stderr, "mad2-runtime: input target %08x vt=%08x slot84=%08x\n",
                target, rd32(target), rd32(rd32(target) + 0x84u));
        wr32(0x2a03a498u, target);
        wr32(0x2a03a49cu, 0x805265b0u);
        wr32(0x805265b0u + 0x54u, 0);
        { u32 l2 = rd32(wm + 8u);
          if (l2 > 0x10000u) { u32 ar = rd32(l2 + 0x14u), c0 = rd32(ar);
            if (c0 > 0x10000u) { wr32(0x805265b0u + 0x4cu, c0);
              fprintf(stderr, "mad2-runtime: window +4c controller=%08x\n", c0); } } }
        *(volatile u8 *)(xrc_mem + 0x2a03a4a4u) = 1;
        wired = 1;
        fprintf(stderr, "mad2-runtime: wired a498=%08x a49c=%08x a4a4=1 target_vt=%08x slot84=%08x\n",
                rd32(0x2a03a498u), rd32(0x2a03a49cu), rd32(target), rd32(rd32(target) + 0x84u));
    }
}

void mad2_create_keyboard_once(void) {
    static int done;
    static u32 kb;
    if (done) return;
    if (!kb) {
        kb = guest_alloc(0x100);
        u32 owner = guest_alloc(0x20);
        memset(xrc_mem + kb, 0, 0x100);
        memset(xrc_mem + owner, 0, 0x20);
        call_guest_ecx(0x2a002370u, kb, owner, 0, 0, 0, (STACK_TOP - 0x1000u));
        fprintf(stderr, "mad2-runtime: igKeyboard ctor -> %08x vt=%08x\n", kb, rd32(kb));
    }
    if (!kb) return;
    u32 mgr = rd32(0x2a03a480u);
    if (mgr > 0x10000u && mgr < 0xf0000000u) {
        fprintf(stderr, "mad2-runtime: window mgr=%08x +18=%08x +1c=%08x\n",
                mgr, rd32(mgr + 0x18u), rd32(mgr + 0x1cu));
        if (!rd32(mgr + 0x18u)) {
            wr32(mgr + 0x18u, kb);
            fprintf(stderr, "mad2-runtime: assigned igKeyboard %08x to window %08x +18\n", kb, mgr);
        }
        u32 lst = rd32(mgr + 8u);
        if (lst > 0x10000u && lst < 0xf0000000u) {
            u32 arr = rd32(lst + 0x14u), cnt = rd32(lst + 8u);
            for (u32 i = 0; i < cnt && i < 16; i++) {
                u32 o = rd32(arr + 4u * i);
                if (o > 0x10000u && o < 0xf0000000u && (rd32(o) == 0x2a01dc6cu || rd32(o) == 0x2a01dd14u)) {
                    wr32(o + 0x18u, kb);
                    wr32(kb + 0x44u, 0x2a03ff00u);
                    fprintf(stderr, "mad2-runtime: assigned igKeyboard %08x to controller %08x\n", kb, o);
                }
            }
        }
    }
}

void mad2_scan_key_obj(void) {
    static int done;
    if (done) return;
    done = 1;
    unsigned hits = 0;
    for (u32 a = 0x80000000u; a < 0xc0000000u && hits < 8; a += 4) {
        if (rd32(a) == 0x2a01ca2cu) {
            fprintf(stderr, "mad2-runtime: igKeyboard object @ %08x cb44=%08x cb48=%08x\n",
                    a, rd32(a + 0x44), rd32(a + 0x48));
            hits++;
        }
    }
    for (u32 a = 0x2a030000u; a < 0x2a040000u && hits < 12; a += 4) {
        if (rd32(a) == 0x2a01ca2cu) {
            fprintf(stderr, "mad2-runtime: static igKeyboard object @ %08x cb44=%08x cb48=%08x\n",
                    a, rd32(a + 0x44), rd32(a + 0x48));
            hits++;
        }
    }
    fprintf(stderr, "mad2-runtime: keyboard object scan hits=%u\n", hits);
}

/* MSVC C++ throw, second entry: the retail AWL's _com_error raise helper
 * (target 0x42032590) needs the RaiseException walker WITHOUT going
 * through the import dispatch (a staged stub re-entry lands in the DK
 * caller's bad-return check). Verbatim copy of the RaiseException
 * 0xE06D7363 block, with the record's exception address from the caller
 * context. Returns 1 = the establishment resumed (c staged); 0 = no frame
 * caught it (the caller does its own continuation). */
static int mad2_cxx_throw(XCtx *c) {
    u32 code = 0xe06d7363u;
    u32 na = 0;
    u32 pa = 0;
    {
        if (code == 0xe06d7363u) {
            /* MSVC C++ throw: walk the FS:[0] SEH chain and honor the
             * frame handlers' disposition, kernel-style. */
            u32 rec = guest_alloc(0x60);
            wr32(rec + 0x00, code);
            wr32(rec + 0x04, 0);           /* flags: continuable first pass */
            wr32(rec + 0x08, 0);
            wr32(rec + 0x0c, c->eip);       /* exception address */
            wr32(rec + 0x10, na > 5 ? 5 : na);
            for (u32 k = 0; k < na && k < 5; k++)
                wr32(rec + 0x14 + 4 * k, stack_arg(c, 3 + k));
            u32 ctx = guest_alloc(0x2d0);   /* x86 CONTEXT */
            wr32(ctx + 0x00, 0x10007u);     /* ContextFlags: CONTROL|INTEGER|FULL */
            /* x86 CONTEXT offsets: Esp=0xC4, Ebp=0xB4, Eip=0xB8, Ebx=0xA0,
             * Esi=0xA4, Edi=0x9C, Eax=0xB0-> actually Eax=0xB0, Ecx=0xA8,
             * Edx=0xAC, Ebp=0xB4, Eip=0xB8, Esp=0xC4 */
            wr32(ctx + 0xB0, c->eax); wr32(ctx + 0xA8, c->ecx); wr32(ctx + 0xAC, c->edx);
            wr32(ctx + 0xA0, c->ebx); wr32(ctx + 0xA4, c->esi); wr32(ctx + 0x9C, c->edi);
            wr32(ctx + 0xB4, c->ebp); wr32(ctx + 0xB8, c->eip); wr32(ctx + 0xC4, c->esp);
            u32 chain = rd32(xrc_seg_fs);
            u32 scratch = c->esp - 0x800;
            u32 catch_frame = 0;
            int links = 0;
            while (chain && chain != 0xffffffffu && links < 24) {
                u32 handler = rd32(chain + 4);
                u32 disp = call_guest(handler, rec, chain, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: SEH frame %08x handler %08x -> %u\n",
                        chain, handler, disp);
                if (disp == 1) { catch_frame = chain; break; }   /* ExecuteHandler */
                if (disp == 2) break;                            /* ContinueExecution */
                chain = rd32(chain);
                links++;
            }
            if (catch_frame) {
                /* Second pass: unwind inner frames; the catching frame's
                 * handler runs the local unwinds and calls its EXCEPT
                 * funclet, whose tail-jump continues the establishment to
                 * its return — the sentinel longjmps back to us. */
                u32 inner = rd32(xrc_seg_fs);
                wr32(rec + 0x04, 6);   /* EXCEPTION_UNWINDING|EXIT_UNWIND */
                while (inner && inner != 0xffffffffu && inner != catch_frame) {
                    u32 h = rd32(inner + 4);
                    call_guest(h, rec, inner, ctx, 0, scratch);
                    inner = rd32(inner);
                }
                wr32(rec + 0x04, 6);
                u32 h = rd32(catch_frame + 4);
                u32 rv = call_guest(h, rec, catch_frame, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: except pass returned %08x\n", rv);
                /* The establishment has now completed inside our nested
                 * call. Resume in ITS caller: the MSVC registration record
                 * sits at ebp-0x10, so ebp = catch_frame + 0x10 and
                 * [ebp+4] is the caller's return address. */
                u32 est_ebp = catch_frame + 0x10;   /* [ebp]=saved, [ebp+4]=RA */
                u32 ret = rd32(est_ebp + 4);
                {
                    fprintf(stderr, "  frame dump at %08x:\n", catch_frame);
                    for (int k = -6; k <= 12; k++)
                        fprintf(stderr, "   [%08x] %08x\n", catch_frame + 4 * k,
                                rd32(catch_frame + 4 * k));
                }
                if (!(ret > 0x400000u && ret < 0xf0000000u)) {
                    /* FPO catcher (no ebp frame): the registration record
                     * sits at entry_esp - 12 (push -1, push handler, push
                     * chain), so the function's return address is at
                     * catch_frame + 0xC and its post-call esp is
                     * catch_frame + 0x10. (Observed: the retail AWL walk
                     * helper 420078a0, frame 6ffbedc4, RA 4200833d.) */
                    u32 fpo_ret = rd32(catch_frame + 0x0c);
                    if (fpo_ret > 0x400000u && fpo_ret < 0xf0000000u) {
                        ret = fpo_ret;
                        est_ebp = catch_frame + 0x0c;
                        c->esp = est_ebp + 4;
                    }
                }
                if (ret > 0x400000u && ret < 0xf0000000u) {
                    c->eax = rv;
                    if (c->esp != est_ebp + 4) c->ebp = est_ebp;
                    c->eip = ret;
                    if (c->esp != est_ebp + 4) c->esp = est_ebp + 8;
                    wr32(xrc_seg_fs, rd32(catch_frame));
                    fprintf(stderr, "mad2-runtime: SEH resume in caller eip=%08x esp=%08x eax=%08x\n",
                            c->eip, c->esp, c->eax);
                    return 1;   /* DK context: esp already staged, no pop */
                }
                fprintf(stderr, "mad2-runtime: bad establishment return %08x\n", ret);
            }
            fprintf(stderr, "mad2-runtime: unhandled C++ throw (no frame caught it)\n");
        }
    }
    return 0;   /* uncaught: the caller stages its own continuation */
}

/* WINMM waveOut/timer + MSACM service (see the header): the translated
 * fmod.dll runs its real mixer against this null-but-timed audio device. */
#include "native_winmm.h"
#include "native_audio_sink.h"
#include "native_bink.h"
void mad2_fpu_24(void) { static int n; if (!n++) fprintf(stderr, "mad2-runtime: the game sets the FPU to 24 bits, which is not modelled (MAD2_FPU_PC in source/XRC/include/xrc.h)\n"); }
static unsigned short mad2_fcw_init(void) {   /* MAD2_FCW_INIT=hex: experiment with the x87 control word new guest contexts start with (its precision bits only count in a program made with -DMAD2_FPU_PC) */
    static int init_; static unsigned short v_ = 0x37f;
    if (!init_) { init_ = 1; const char *e = getenv("MAD2_FCW_INIT"); if (e) v_ = (unsigned short)strtoul(e, NULL, 16); }
    return v_; }

#include "fmod_untrans_generated.h"

#define MAD2_MAPN 4096
static FILE *mapfp[MAD2_MAPN]; static u32 mapsz[MAD2_MAPN]; static u32 mapanon[MAD2_MAPN];
static u32 mapanon_seen[512]; static unsigned mapanon_seen_n;   /* every anon mapping base ever handed out: FMOD may unmap/close in any order, never free these */
FILE *mad2_map_fp(u32 i) { return mapfp[i]; }
u32 mad2_map_sz(u32 i) { return mapsz[i]; }
static u64 mad2_qpc(void) {   /* QueryPerformanceCounter, 10 MHz: see imported() */
    static u64 qpc_base;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    u64 raw = (u64)ts.tv_sec * 10000000ull + (u64)ts.tv_nsec / 100ull;
    u64 b = __atomic_load_n(&qpc_base, __ATOMIC_ACQUIRE);
    if (!b) { u64 want = raw - (raw > 10000000ull ? 10000000ull : 0); __atomic_compare_exchange_n(&qpc_base, &b, want, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); if (!b) b = want; }
    return raw - b + (u64)(mad2_clock_ahead * 1e7);
}
/* imported() tests s->name against ~300 literals with strcasecmp on every import call (was ~27% of CPU in
 * libc locale checks). Reject on the first character before falling back to libc. */
static inline int mad2_fcasecmp(const char *a, const char *b) {
    int x = (unsigned char)*a, y = (unsigned char)*b;
    if (x != y) {
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return x - y;
    }
    return strcasecmp(a, b);
}
static inline int mad2_fncasecmp(const char *a, const char *b, size_t n) {
    if (n == 0) return 0;
    int x = (unsigned char)*a, y = (unsigned char)*b;
    if (x != y) {
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return x - y;
    }
    return strncasecmp(a, b, n);
}
/* Literal compared against the current stub's name/dll: a length mismatch rules it out without touching the string. */
#define strcasecmp(a, b) (__builtin_constant_p(b) && (a) == s->name ? (s->nlen != sizeof(b) ? 1 : mad2_fcasecmp((a), (b))) : \
                          __builtin_constant_p(b) && (a) == s->dll ? (s->dlen != sizeof(b) ? 1 : mad2_fcasecmp((a), (b))) : mad2_fcasecmp((a), (b)))
#define strncasecmp(a, b, n) mad2_fncasecmp((a), (b), (n))
static void imported(XCtx *c, unsigned i) {
    g_cur_guest_eip = c->eip;
#ifdef MAD2_NATIVE32
    /* Safe point: we are already in guest context here, same as SendMessage.
     * Drains keys queued by the per-frame sampler in Present. Until the
     * engine's own message pump has been seen, only the guest main thread may
     * deliver them: a loader thread running the app's hotkeys in the middle
     * of a level load crashed or stalled it (2 of ~120 boots). */
    if (!g_pump_seen && pthread_equal(pthread_self(), g_guest_main_tid)) {
        if (g_keyq_head != g_keyq_tail) mad2_keyq_drain(c->esp - 0x4000);
        if (g_bootq_head != g_bootq_tail) mad2_bootq_drain(c->esp - 0x800);
    }
#endif
    Stub *s = &stubs[i];
    g_stub_calls[i]++;
    if (!s->nlen) { s->dlen = (unsigned short)(strlen(s->dll) + 1); s->nlen = (unsigned short)(strlen(s->name) + 1); }
    g_cdecl = !strcasecmp(s->dll, "MSVCR80.dll");
    /* Per-import tracing is enormously verbose (hundreds of MB per run) and
     * writing it costs most of the framerate, so it is opt-in. */
    static int trace_imports = -1;
    if (trace_imports < 0) trace_imports = getenv("MAD2_TRACE_IMPORTS") != NULL;
    /* MAD2_TRACE_IMPORTS_AFTER=<presents>: start tracing only once the level is
     * rendering, so the trace stays small enough to capture a late crash. */
    static unsigned trace_after = ~0u;
    if (trace_after == ~0u) { const char *ta = getenv("MAD2_TRACE_IMPORTS_AFTER"); trace_after = ta ? (unsigned)strtoul(ta, NULL, 0) : 0; }
#ifdef MAD2_NATIVE32
    if (trace_imports && mad2_native_presents < trace_after) ;
    if (trace_imports && mad2_native_presents >= trace_after)
#else
    if (trace_imports)
#endif
    fprintf(stderr, "mad2-runtime: import %s!%s (esp=%08x ret=%08x eip=%08x)\n",
            s->dll, s->name, c->esp, rd32(c->esp), c->eip);
    if (!strcasecmp(s->name, "GetStartupInfoA") || !strcasecmp(s->name, "GetStartupInfoW")) {
        u32 p = stack_arg(c, 0);
        if (p) memset(xrc_mem + p, 0, 68);
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "RegOpenKeyExA") || !strcasecmp(s->name, "RegOpenKeyExW")) {
        u32 pkey = stack_arg(c, 4);
        if (pkey) wr32(pkey, 0);
        c->eax = 2;  /* ERROR_FILE_NOT_FOUND */
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "RegCreateKeyExA") || !strcasecmp(s->name, "RegCreateKeyExW")) {
        /* (hKey, name, res, class, opts, sam, sec, *phkResult, *ldisp):
         * stdcall NINE args. */
        u32 pkey = stack_arg(c, 7), pldisp = stack_arg(c, 8);
        if (pkey) wr32(pkey, 0x70070000u);
        if (pldisp) wr32(pldisp, 1);   /* REG_OPENED_EXISTING_KEY */
        c->eax = 0;  /* ERROR_SUCCESS: pretend the settings key exists */
        pop_args(c, 36);
        return;
    }
    if (!strcasecmp(s->name, "RegQueryValueExA") || !strcasecmp(s->name, "RegQueryValueExW")) {
        u32 ptype = stack_arg(c, 3), pdata = stack_arg(c, 4), psize = stack_arg(c, 5);
        u32 vn = stack_arg(c, 1);
        char nb[96] = {0};
        if (vn > 0x10000) {
            if (!strcasecmp(s->name, "RegQueryValueExW")) {
                for (int k = 0; k < 90 && rd16(vn + 2*k); k++) nb[k] = (char)rd16(vn + 2*k);
            } else {
                for (int k = 0; k < 90 && xrc_mem[vn + k]; k++) nb[k] = (char)xrc_mem[vn + k];
            }
        } else snprintf(nb, sizeof nb, "#%u", vn);
        fprintf(stderr, "mad2-dbg: RegQueryValue(\"%s\") data=%08x size=%08x\n", nb, pdata, psize);
        if (ptype) wr32(ptype, 0);
        if (psize) wr32(psize, 0);
        (void)pdata;
        c->eax = 2;  /* ERROR_FILE_NOT_FOUND */
        pop_args(c, 24);
        return;
    }
    if (!strcasecmp(s->name, "RegCloseKey") || !strcasecmp(s->name, "RegSetValueExA") ||
        !strcasecmp(s->name, "RegSetValueExW") || !strcasecmp(s->name, "RegDeleteKeyA") ||
        !strcasecmp(s->name, "RegDeleteKeyW")) {
        c->eax = 0;
        pop_args(c, !strcasecmp(s->name, "RegCloseKey") ? 4 :
                     (!strncasecmp(s->name, "RegDeleteKey", 12) ? 8 : 24));
        return;
    }
    if (!strcasecmp(s->name, "FindFirstFileA") || !strcasecmp(s->name, "FindFirstFileW")) {
        /* (pattern, *findData): stdcall 2. Scan the real directory,
         * matching a trailing "*.ext" style pattern. */
        u32 pat = stack_arg(c, 0), fd = stack_arg(c, 1);
        char buf[512];
        u32 n = 0;
        while (n < sizeof buf - 1 && xrc_mem[pat + n]) { buf[n] = xrc_mem[pat + n]; n++; }
        buf[n] = 0;
        for (u32 k = 0; k < n; k++) if (buf[k] == '\\') buf[k] = '/';
#ifdef _WIN32
        /* A real drive stays (the game may be on another one than the recomp: without it no plugin was found, crash in igAudio);
         * only the engine's own C:/TFB root goes, as in CreateFileA. */
        if (isalpha((unsigned char)buf[0]) && buf[1] == ':' && !strncasecmp(buf + 2, "/TFB/", 5)) {
#else
        if (isalpha((unsigned char)buf[0]) && buf[1] == ':') {
#endif
            memmove(buf, buf+2, strlen(buf+2)+1);
        }
        char dir[512];
        const char *base = strrchr(buf, '/');
        const char *leaf;
        if (base) {
            u32 dl = base - buf;
            memcpy(dir, buf, dl < sizeof dir - 1 ? dl : sizeof dir - 1);
            dir[dl < sizeof dir - 1 ? dl : sizeof dir - 1] = 0;
            leaf = base + 1;
        } else {
            snprintf(dir, sizeof dir, ".");
            leaf = buf;
        }
        /* try under the game dir too */
        char gfull[768];
        DIR *d = NULL;
        const char *used_dir = dir;
        if ((d = opendir_ci(dir)) == NULL) {
            const char *gd = getenv("MAD2_GAME_DIR");
            snprintf(gfull, sizeof gfull, "%s%s%s",
                     gd ? gd : ".",
                     dir[0] == '.' && !dir[1] ? "" : "/", dir);
            if ((d = opendir_ci(gfull))) used_dir = gfull;
        }
        if (!d) { c->eax = 0xffffffffu; pop_args(c, 8); return; }
        /* simple pattern: "*.<ext>" or "*" */
        const char *dot = strrchr(leaf, '.');
        char ext[16] = "";
        int want_all = (strcmp(leaf, "*") == 0) || (strcmp(leaf, "*.*") == 0);
        if (dot && dot != leaf) snprintf(ext, sizeof ext, "%s", dot);
        int slot = -1;
        for (int k = 0; k < MAD2_MAX_FIND; k++) if (!g_find[k].d) { slot = k; break; }
        if (slot < 0) { closedir(d); c->eax = 0xffffffffu; pop_args(c, 8); return; }
        g_find[slot].d = d;
        snprintf(g_find[slot].ext, sizeof g_find[slot].ext, "%s", ext);
        g_find[slot].want_all = want_all;
        /* find the first match */
        struct dirent *e;
        while ((e = readdir(d))) {
            const char *ed = strrchr(e->d_name, '.');
            if (want_all || (ed && ext[0] && strcasecmp(ed, ext) == 0)) break;
        }
        if (!e) { closedir(d); g_find[slot].d = NULL; c->eax = 0xffffffffu; pop_args(c, 8); return; }
        find_data_a(d, e, fd);
        c->eax = 0x70080000u + slot * 4;
        fprintf(stderr, "mad2-runtime: FindFirstFile(\"%s\" in %s) -> %s\n", leaf, used_dir, e->d_name);
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "FindNextFileA") || !strcasecmp(s->name, "FindNextFileW")) {
        u32 h = stack_arg(c, 0), fd = stack_arg(c, 1);
        int slot = find_slot_of(h);
        c->eax = 0;
        if (slot >= 0) {
            DIR *d = g_find[slot].d;
            struct dirent *e;
            while ((e = readdir(d))) {
                const char *ed = strrchr(e->d_name, '.');
                if (g_find[slot].want_all ||
                    (ed && g_find[slot].ext[0] && strcasecmp(ed, g_find[slot].ext) == 0)) break;
            }
            if (e) {
                find_data_a(d, e, fd);
                c->eax = 1;
            } else {
                closedir(d);
                g_find[slot].d = NULL;
            }
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "FindClose")) {
        u32 h = stack_arg(c, 0);
        int slot = find_slot_of(h);
        if (slot >= 0) { closedir(g_find[slot].d); g_find[slot].d = NULL; }
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetDeviceCaps")) {
        u32 idx = stack_arg(c, 1);
        u32 v = 0;
        switch (idx) {
        case 8: v = 1024; break;   /* HORZRES */
        case 10: v = 768; break;   /* VERTRES */
        case 12: v = 32; break;   /* BITSPIXEL */
        case 14: v = 1; break;    /* PLANES */
        case 2: v = 1; break;     /* TECHNOLOGY: DT_RASTER_DISPLAY */
        case 88: v = 1024; break; /* LOGPIXELSX */
        case 90: v = 1024; break; /* LOGPIXELSY */
        default: v = 1; break;
        }
        c->eax = v;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetDC") || !strcasecmp(s->name, "GetWindowDC")) {
        c->eax = 0x70060001u;  /* a fake HDC */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "ReleaseDC")) {
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "ChoosePixelFormat") || !strcasecmp(s->name, "SetPixelFormat") ||
        !strcasecmp(s->name, "GetPixelFormat")) {
        c->eax = 1;  /* a simple pixel format index */
        pop_args(c, !strcasecmp(s->name, "ChoosePixelFormat") ? 12 : 8);
        return;
    }
    if (!strcasecmp(s->name, "DescribePixelFormat") || !strcasecmp(s->name, "DescribePixelFormatW")) {
        u32 n = stack_arg(c, 1);
        c->eax = 1;
        pop_args(c, 16);
        (void)n;
        return;
    }
    if (!strcasecmp(s->name, "SwapBuffers")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "LoadIconA") || !strcasecmp(s->name, "LoadIconW")) {
        c->eax = 0x70040001u;  /* a fake icon handle */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "LoadCursorA") || !strcasecmp(s->name, "LoadCursorW")) {
        c->eax = 0x70040002u;  /* a fake cursor handle */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "RegisterClassA") || !strcasecmp(s->name, "RegisterClassExA") ||
        !strcasecmp(s->name, "RegisterClassW") || !strcasecmp(s->name, "RegisterClassExW")) {
        /* WNDCLASSA: style@0, lpfnWndProc@4; WNDCLASSEXA: cbSize@0, lpfnWndProc@8.
         * The engine drives its launcher state machine by SendMessage-ing
         * WM_APP codes into this proc; it must be callable, not discarded. */
        u32 wc = stack_arg(c, 0);
        int ex = strcasestr(s->name, "Ex") != NULL;
        if (wc) {
            u32 proc = rd32(wc + (ex ? 8 : 4));
            if (proc) g_wnd_proc = proc;
        }
        fprintf(stderr, "mad2-runtime: RegisterClass -> wndproc %08x\n", g_wnd_proc);
        c->eax = 0x0c0c;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CreateWindowExA") || !strcasecmp(s->name, "CreateWindowExW")) {
        /* (exStyle, class, name, style, x, y, w, h, parent, menu, hinst, param):
         * stdcall 12. Return a fake HWND; DXVK creates the real window.
         * Real USER32 sends WM_CREATE (0x0001) and WM_SIZE (0x0005) to the
         * class proc during creation; the engine's init waits for them. */
        u32 w = stack_arg(c, 6), h = stack_arg(c, 7), param = stack_arg(c, 11);
        c->eax = 0x70050001u;
        g_hwnd = c->eax;
        g_wnd_created = 1;
        fprintf(stderr, "mad2-runtime: CreateWindowEx -> fake HWND %08x\n", c->eax);
        if (g_wnd_proc) {
            /* WM_CREATE's lParam is a CREATESTRUCTA*, whose first field is
             * lpCreateParams (the CreateWindowEx lpParam). */
            u32 cs = guest_alloc(0x30);
            wr32(cs + 0, param);
            wr32(cs + 16, h);
            wr32(cs + 20, w);
            wr32(cs + 28, (u32)(s32)stack_arg(c, 4));
            wr32(cs + 24, (u32)(s32)stack_arg(c, 5));
            wr32(cs + 32, stack_arg(c, 3));
            wr32(cs + 44, stack_arg(c, 0));
            call_guest(g_wnd_proc, c->eax, 0x0001u, 0, cs, c->esp - 0x4000);
            call_guest(g_wnd_proc, c->eax, 0x0005u, 0, (h << 16) | (w & 0xffff),
                       c->esp - 0x4000);
        }
        pop_args(c, 48);
        return;
    }
    if (!strcasecmp(s->name, "SetWindowTextA")) {
        u32 hwnd = stack_arg(c, 0), ptr = stack_arg(c, 1);
        c->eax = 0;
        if (g_wnd_created && hwnd == 0x70050001u) {
            char *title = strdup(ptr ? gstr(ptr) : "");
            if (title) {
#ifdef MAD2_NATIVE32
                int ok = mad2_native_set_title(title);
#else
                int ok = 1; /* the non-native platform has only a virtual HWND */
#endif
                if (ok) { free(g_wnd_title); g_wnd_title = title; c->eax = 1; }
                else free(title);
            }
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "SendMessageA") || !strcasecmp(s->name, "SendMessageW") ||
        !strcasecmp(s->name, "CallWindowProcA") || !strcasecmp(s->name, "CallWindowProcW")) {
        /* (hwnd, msg, wParam, lParam) -- or (proc, hwnd, msg, w, l) for CallWindowProc. */
        int cwp = strcasestr(s->name, "CallWindowProc") != NULL;
        u32 proc = cwp ? stack_arg(c, 0) : g_wnd_proc;
        u32 args0 = cwp ? stack_arg(c, 1) : stack_arg(c, 0);
        u32 msg = stack_arg(c, cwp ? 2 : 1);
        u32 wp = stack_arg(c, cwp ? 3 : 2);
        u32 lp = stack_arg(c, cwp ? 4 : 3);
        u32 rv = 0;
        if (proc)
            rv = call_guest(proc, args0, msg, wp, lp, c->esp - 0x4000);
        else if (!strcasecmp(s->name, "SendMessageA") || !strcasecmp(s->name, "SendMessageW"))
            rv = 0;
        fprintf(stderr, "mad2-runtime: SendMessage proc=%08x msg=%03x w=%08x l=%08x -> %08x\n",
                proc, msg, wp, lp, rv);
        c->eax = rv;
        pop_args(c, cwp ? 20 : 16);
        return;
    }
    if (!strcasecmp(s->name, "PostMessageA") || !strcasecmp(s->name, "PostMessageW")) {
        /* No queued custom messages observed yet; deliver synchronously so a
         * self-post cannot stall the engine's state machine. */
        u32 hwnd = stack_arg(c, 0), msg = stack_arg(c, 1),
            wp = stack_arg(c, 2), lp = stack_arg(c, 3);
        if (g_wnd_proc) call_guest(g_wnd_proc, hwnd, msg, wp, lp, c->esp - 0x4000);
        c->eax = 1;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "GetActiveWindow") || !strcasecmp(s->name, "GetForegroundWindow")) {
        c->eax = 0x70050001u;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "EnumDisplaySettingsA") || !strcasecmp(s->name, "EnumDisplaySettingsW")) {
        u32 mode = stack_arg(c, 1), dm = stack_arg(c, 2);
        if (!dm || mode != 0) { c->eax = 0; pop_args(c, 12); return; }
        memset(xrc_mem + dm, 0, 156);
        wr16(dm + 36, 156);                  /* dmSize */
        wr32(dm + 40, 0x001C0000u);          /* dmFields: bits|width|height|freq */
        wr32(dm + 104, 32);                  /* dmBitsPerPel */
        wr32(dm + 108, 1024);                /* dmPelsWidth */
        wr32(dm + 112, 768);                 /* dmPelsHeight */
        wr32(dm + 120, 60);                  /* dmDisplayFrequency */
        c->eax = 1;
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "MoveWindow")) {   /* (hWnd, x, y, w, h, bRepaint): host window is fixed-size; report success */
        c->eax = 1;
        pop_args(c, 24);
        return;
    }
    if (!strcasecmp(s->name, "ChangeDisplaySettingsA") || !strcasecmp(s->name, "ChangeDisplaySettingsW")) {
        c->eax = 0;                          /* DISP_CHANGE_SUCCESSFUL */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "ShowCursor")) {
        /* Model the Win32 per-input-thread display count used by guest code.
         * Attached input-thread queues and host cursor visibility are not yet
         * implemented. Unsigned arithmetic preserves the 32-bit bit pattern
         * without invoking signed-overflow undefined behavior. */
        static volatile u32 cursor_count;   /* process-wide: the engine's UI and render threads share one input queue here */
        u32 cc = __atomic_add_fetch(&cursor_count, stack_arg(c, 0) ? 1u : 0xffffffffu, __ATOMIC_SEQ_CST);
        g_mouse_hidden = (int)cc < 0;   /* mad2_mouse_apply_capture waits until this settles */
        { static unsigned sl; if (sl++ < 12) fprintf(stderr, "mad2-input: ShowCursor(%u) -> count %d\n", stack_arg(c, 0), (int)cc); }
        c->eax = cc;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "SetCursor") || !strcasecmp(s->name, "GetCursor")) {
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetCursorPos")) {
        u32 pt = stack_arg(c, 0);
        if (pt) {
            int x, y, wx = 0, wy = 0; unsigned b; mad2_mouse_sample(&x, &y, &b);
#ifdef MAD2_NATIVE32
            if (mad2_native_window) {
                bool (*getpos)(void *, int *, int *) = dlsym(mad2_native_sdl, "SDL_GetWindowPosition");
                if (getpos) getpos(MAD2_SDLWIN, &wx, &wy);
            }
#endif
            wr32(pt, (u32)(x + wx)); wr32(pt + 4, (u32)(y + wy));
        }
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "ClipCursor") || !strcasecmp(s->name, "SetCapture")) {
        c->eax = !strcasecmp(s->name, "ClipCursor");
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "ReleaseCapture")) {
        c->eax = 1;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "UnregisterClassA") || !strcasecmp(s->name, "UnregisterClassW")) {
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetParent")) {
        /* igDisplay walks GetParent() to find the top-level window. Our
         * virtual HWND is already top-level, so report "no parent". */
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "DestroyWindow")) {
        /* The demo tears down its window when the front end/level ends. Our
         * SDL window is host-owned, so acknowledge the request without
         * destroying it; the process exits through its normal path. */
        fprintf(stderr, "mad2-runtime: DestroyWindow(%08x) acknowledged\n", stack_arg(c, 0));
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "ShowWindow") || !strcasecmp(s->name, "UpdateWindow") ||
        !strcasecmp(s->name, "SetForegroundWindow") || !strcasecmp(s->name, "SetFocus")) {
        c->eax = 1;
        if (g_wnd_proc) {
            u32 hwnd = 0x70050001u;
            if (!strcasecmp(s->name, "ShowWindow")) {
                call_guest(g_wnd_proc, hwnd, 0x0018u, 1, 0, c->esp - 0x4000);   /* WM_SHOWWINDOW */
                call_guest(g_wnd_proc, hwnd, 0x0006u, 1, 0, c->esp - 0x4000);   /* WM_ACTIVATE */
                call_guest(g_wnd_proc, hwnd, 0x0007u, 0, 0, c->esp - 0x4000);   /* WM_SETFOCUS */
            }
            call_guest(g_wnd_proc, hwnd, 0x0005u, 0, (768u << 16) | 1024u, c->esp - 0x4000);
            call_guest(g_wnd_proc, hwnd, 0x000fu, 0, 0, c->esp - 0x4000);       /* WM_PAINT */
        }
        pop_args(c, !strcasecmp(s->name, "ShowWindow") ? 8 : 4);
        return;
    }
    if (!strcasecmp(s->name, "SetClassLongA") || !strcasecmp(s->name, "SetClassLongW")) {
        /* (hwnd, index, new-value): returns the PREVIOUS value; writing 0
         * queries without changing it (engine probes icons/cursors this way). */
        s32 index = (s32)stack_arg(c, 1);
        u32 value = stack_arg(c, 2), *slot = NULL;
        switch (index) {
        case -14: slot = &g_class_hicon; break;
        case -12: slot = &g_class_hcursor; break;
        default: break;
        }
        if (slot) {
            c->eax = *slot;
            if (value) *slot = value;
        } else c->eax = 0;
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "GetClassLongA") || !strcasecmp(s->name, "GetClassLongW")) {
        s32 index = (s32)stack_arg(c, 1);
        c->eax = index == -14 ? g_class_hicon : index == -12 ? g_class_hcursor
                : index == -26 ? g_wnd_style : 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetWindowLongA") || !strcasecmp(s->name, "GetWindowLongW")) {
        s32 index = (s32)stack_arg(c, 1);
        switch (index) {
        case -16: c->eax = g_wnd_style; break;
        case -20: c->eax = g_wnd_exstyle; break;
        case -21: c->eax = g_wnd_userdata; break;
        case -4: c->eax = g_wnd_proc; break;
        default: c->eax = 0; break;
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "SetWindowPos")) {
        /* HWND, insert-after, x, y, outer-width, outer-height, flags. */
        s32 x = (s32)stack_arg(c, 2), y = (s32)stack_arg(c, 3);
        s32 w = (s32)stack_arg(c, 4), h = (s32)stack_arg(c, 5);
        u32 flags = stack_arg(c, 6);
        c->eax = 1;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*setpos)(void *, int, int) = dlsym(mad2_native_sdl, "SDL_SetWindowPosition");
            bool (*setsize)(void *, int, int) = dlsym(mad2_native_sdl, "SDL_SetWindowSize");
            /* Match the border expansion in our AdjustWindowRect handler;
             * SDL_SetWindowSize takes client dimensions, not outer ones. */
            /* Ignore guest resize requests: the window stays at
             * MAD2_WINDOW_SIZE so software Vulkan is not asked to render the
             * whole multi-monitor bounding box. Position is clamped on-screen. */
            (void)setsize; (void)w; (void)h;
            if (mad2_window_mode()) { pop_args(c, 28); return; }      /* fullscreen: stays where it is */
            { int mx, my, mw, mh; if (mad2_native_monitor_bounds(&mx, &my, &mw, &mh)) {
                /* A monitor was chosen (MAD2_MONITOR*): keep the window centred there instead of wherever the guest asks. */
                if (!(flags & 2u)) mad2_native_place_on_monitor(MAD2_SDLWIN);
                pop_args(c, 28); return; } }
            if (!(flags & 2u) && setpos) {
                if (x < 0) x = 0;
                if (y < 0) y = 0;
                if (x > 8192) x = 0;
                if (y > 8192) y = 0;
                c->eax &= setpos(MAD2_SDLWIN, x, y);
            }
        }
#endif
        pop_args(c, 28);
        return;
    }
    if (!strcasecmp(s->name, "GetClientRect")) {
        u32 out = stack_arg(c, 1);
        int w = 1024, h = 768;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) mad2_native_game_window_size(&w, &h);
#endif
        if (out) {
            wr32(out, 0); wr32(out + 4, 0);
            wr32(out + 8, (u32)w); wr32(out + 12, (u32)h);
        }
        c->eax = out != 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "ScreenToClient")) {
        u32 point = stack_arg(c, 1);
        int x = 0, y = 0;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*getpos)(void *, int *, int *) = dlsym(mad2_native_sdl, "SDL_GetWindowPosition");
            if (getpos) getpos(MAD2_SDLWIN, &x, &y);
        }
#endif
        if (point) {
            wr32(point, rd32(point) - (u32)x);
            wr32(point + 4, rd32(point + 4) - (u32)y);
        }
        c->eax = point != 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "ClientToScreen")) {
        u32 point = stack_arg(c, 1);
        int x = 0, y = 0;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*getpos)(void *, int *, int *) = dlsym(mad2_native_sdl, "SDL_GetWindowPosition");
            if (getpos) getpos(MAD2_SDLWIN, &x, &y);
        }
#endif
        if (point) {
            wr32(point, rd32(point) + (u32)x);
            wr32(point + 4, rd32(point + 4) + (u32)y);
        }
        c->eax = point != 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "ClipCursor")) {
        c->eax = 1;
#ifdef MAD2_NATIVE32
        if (mad2_native_window) {
            bool (*grab)(void *, bool) = dlsym(mad2_native_sdl, "SDL_SetWindowMouseGrab");
            if (grab) c->eax = grab(MAD2_SDLWIN, stack_arg(c, 0) != 0);
        }
#endif
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetMenu")) {
        /* The SDL window has no Win32 menu attached. GetMenu(HWND). */
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetSystemMetrics")) {
        u32 n = stack_arg(c, 0);
        /* Desktop metrics drive the guest's backbuffer size. Report the
         * configured window size for screen and virtual-screen queries so a
         * multi-monitor desktop cannot make it allocate a huge surface. */
        int mw, mh;
        mad2_native_window_size(&mw, &mh);
        c->eax = (n == 0 || n == 76 || n == 78) ? (u32)mw :
                 (n == 1 || n == 77 || n == 79) ? (u32)mh : 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "AdjustWindowRect") || !strcasecmp(s->name, "AdjustWindowRectEx")) {
        /* (lpRect, style, menu, exStyle): widen by the classic 3D frame */
        u32 r = stack_arg(c, 0);
        if (r) {
            wr32(r, (s32)rd32(r) - 8);
            wr32(r + 4, (s32)rd32(r + 4) - 30);
            wr32(r + 8, (s32)rd32(r + 8) + 8);
            wr32(r + 12, (s32)rd32(r + 12) + 30);
        }
        c->eax = 1;
        pop_args(c, !strcasecmp(s->name, "AdjustWindowRectEx") ? 16 : 12);
        return;
    }
    if (!strcasecmp(s->name, "FindResourceW") || !strcasecmp(s->name, "FindResourceA")) {
        u32 hmod = stack_arg(c, 0), name = stack_arg(c, 1), type = stack_arg(c, 2);
        Module *m = module_for(hmod);
        u32 data = 0, size = 0;
        if (m && pe_find_resource(m, name, type, &data, &size)) {
            u32 ptr = guest_alloc(size);
            memcpy(xrc_mem + ptr, file_images[m - modules] + data, size);
            u32 h = guest_alloc(8);
            wr32(h, ptr);
            wr32(h + 4, size);
            c->eax = h;
            fprintf(stderr, "mad2-runtime: FindResource %s -> %u bytes @ %08x\n", m->name, size, ptr);
        } else {
            fprintf(stderr, "mad2-runtime: FindResource in %s (name=%08x type=%08x) NOT FOUND\n",
                    m ? m->name : "?", name, type);
            c->eax = 0;
        }
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "SizeofResource")) {
        u32 h = stack_arg(c, 1);
        c->eax = h ? rd32(h + 4) : 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "LoadResource")) {
        c->eax = stack_arg(c, 1);   /* our HRSRC already carries the data */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "LockResource")) {
        u32 h = stack_arg(c, 0);
        c->eax = h ? rd32(h) : 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetModuleHandleExW")) {
        /* (flags, name, phmodule). Flags bit 2 = FROM_ADDRESS: the caller
         * passes an address and wants the owning module. Otherwise name is
         * a (wide) module path. AWL init looks itself up this way. */
        u32 flags = stack_arg(c, 0), nm = stack_arg(c, 1), ph = stack_arg(c, 2);
        u32 h = 0x00400000u;
        if ((flags & 4u) && nm) {
            Module *m = module_for(nm);
            if (m) h = m->base;
        } else if (nm) {
            char nb[128]; int k = 0;
            for (; k < 120 && rd16(nm + 2*k); k++) nb[k] = (char)rd16(nm + 2*k);
            nb[k] = 0;
            char *base = strrchr(nb, '\\'); if (!base) base = strrchr(nb, '/');
            Module *m = module_by_name(base ? base + 1 : nb);
            if (m) h = m->base;
        }
        if (ph) wr32(ph, h);
        c->eax = 1;
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "GetModuleHandleA") || !strcasecmp(s->name, "GetModuleHandleW")) {
        u32 want = stack_arg(c, 0);
        Module *m = want ? module_by_name(gstr(want)) : NULL;
        c->eax = m ? m->base : (want ? host_dll_handle(gstr(want)) : 0x00400000u);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetProcAddress")) {
        u32 h = stack_arg(c, 0), n = stack_arg(c, 1);
        Module *m = NULL;
        for (unsigned k = 0; k < nmodules; k++)
            if (modules[k].base == h) m = &modules[k];
        Export *e = m ? find_export(m, gstr(n), 0) : NULL;
        if (e) c->eax = e->addr;
        else if (host_dll_name(h)) {
            c->eax = add_stub(host_dll_name(h), gstr(n));
            if (MAD2_VERBOSE) fprintf(stderr, "mad2-runtime: GetProcAddress host %s!%s -> %08x\n", host_dll_name(h), gstr(n), c->eax);
        } else c->eax = 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetCommandLineA")) {
        c->eax = guest_str("Mad2.exe");
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetVersion")) {
        c->eax = 0x0a280105u;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetVersionExA") || !strcasecmp(s->name, "GetVersionExW")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            wr32(p + 4, 5);       /* major */
            wr32(p + 8, 1);       /* minor */
            wr32(p + 12, 2600);   /* build */
            wr32(p + 16, 2);      /* VER_PLATFORM_WIN32_NT */
        }
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetProcessHeap")) {
        c->eax = 0x00010000u;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "__getmainargs")) {
        u32 argc = stack_arg(c, 0), argv = stack_arg(c, 1), envp = stack_arg(c, 2);
        u32 av = 0xfd700000u, arg = guest_str("Mad2.exe");
        wr32(av, arg);
        wr32(av + 4, 0);
        if (argc) wr32(argc, 1);
        if (argv) wr32(argv, av);
        if (envp) wr32(envp, 0);
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_initterm_e") || !strcasecmp(s->name, "_initterm")) {
        u32 p = stack_arg(c, 0), end = stack_arg(c, 1);
        /* Observed with p=8 (garbage from the translated CRT walk): a bad
         * range climbs through guest memory invoking whatever nonzero
         * pointers it meets - a `ret 0xc` pseudo-entry then eats 12 bytes
         * of our frame ("bad return from 4200f69d"). Gate the range, and
         * restore esp around each invoke so any ret-N convention is safe. */
        if (p >= 0x10000u && end > p && end - p <= 0x10000u) {
            for (; p < end; p += 4) {
                u32 fn = rd32(p);
                if (fn) {
                    u32 saved_esp = c->esp;
                    invoke_guest(c, fn);
                    c->esp = saved_esp;
                }
            }
        }
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "__set_app_type") || !strcasecmp(s->name, "_set_app_type")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_configthreadlocale") || !strcasecmp(s->name, "__setusermatherr") ||
        !strcasecmp(s->name, "_adjust_fdiv")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_encode_pointer") || !strcasecmp(s->name, "_decode_pointer")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "__p__commode") || !strcasecmp(s->name, "__p__fmode")) {
        static u32 commode = 0xfd600000u, fmode = 0xfd600004u;
        c->eax = !strcasecmp(s->name, "__p__fmode") ? fmode : commode;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "__dllonexit") || !strcasecmp(s->name, "_onexit")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_lock") || !strcasecmp(s->name, "_unlock")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_crt_debugger_hook")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_controlfp_s")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_except_handler4_common") || !strcasecmp(s->name, "_invoke_watson")) {
        fprintf(stderr, "mad2-runtime: fatal CRT handler %s\n", s->name);
        exit(50);
    }
    if (!strcasecmp(s->name, "GetCurrentProcess")) {
        c->eax = 0xffffffffu;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetCurrentThreadId")) {
        /* Real per-thread identity: engines compare thread ids for lock
         * ownership and one-shot init; a constant 1 is a cross-thread lie. */
        c->eax = mad2_host_tid();
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetCurrentProcessId")) {
#ifdef MAD2_UWP
        c->eax = (u32)GetCurrentProcessId();
#else
        c->eax = (u32)getpid();
#endif
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "IsDebuggerPresent")) {
        c->eax = 0;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetKeyState") && !getenv("MAD2_NO_KEYSTATE")) {
        /* SHORT GetKeyState(int vk): the engine's keyboard layer polls this
         * (igWin32Window::getKeyState + Win32Utils' hotkey fcn both funnel
         * here). Without a handler every poll returns 0 and the engine's
         * whole keyboard - movement included - is dead. High bit = down. */
        u32 vk = stack_arg(c, 0);
        if (vk >= 1 && vk <= 6 && vk != 3) {   /* VK_LBUTTON, RBUTTON, MBUTTON, XBUTTON1/2 */
            unsigned b; mad2_mouse_sample(NULL, NULL, &b);
            static const unsigned char bit[7] = {0, 0, 1, 0, 2, 3, 4};   /* L=0 R=1 M=2 X1=3 X2=4 */
            c->eax = ((b >> bit[vk] & 1u) ? 0x8001u : 0u);
            pop_args(c, 4);
            return;
        }
        mad2_refresh_key_snapshot();
        c->eax = mad2_vk_down(vk) ? 0x8001u : 0u;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetAsyncKeyState") && !getenv("MAD2_NO_KEYSTATE")) {
        u32 vk = stack_arg(c, 0);
        if (vk >= 1 && vk <= 6 && vk != 3) {   /* VK_LBUTTON, RBUTTON, MBUTTON, XBUTTON1/2 */
            unsigned b; mad2_mouse_sample(NULL, NULL, &b);
            static const unsigned char bit[7] = {0, 0, 1, 0, 2, 3, 4};   /* L=0 R=1 M=2 X1=3 X2=4 */
            c->eax = ((b >> bit[vk] & 1u) ? 0x8001u : 0u);
            pop_args(c, 4);
            return;
        }
        mad2_refresh_key_snapshot();
        c->eax = mad2_vk_down(vk) ? 0x8001u : 0u;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetTickCount")) {
        /* Real elapsed time: engines drive fades, animation and timers from
         * this. A frozen or synthetic value stalls every time-based path. */
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        c->eax = (u32)((u64)ts.tv_sec * 1000ull + (u64)ts.tv_nsec / 1000000ull + (u64)(mad2_clock_ahead * 1e3));
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetSystemTimeAsFileTime")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            wr32(p, 0);
            wr32(p + 4, 0);
        }
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetDiskFreeSpaceA") || !strcasecmp(s->name, "GetDiskFreeSpaceW")) {
        /* (root, *spc, *bps, *freeClusters, *totalClusters): stdcall 5 */
        u32 spc = stack_arg(c, 1), bps = stack_arg(c, 2),
            fc = stack_arg(c, 3), tc = stack_arg(c, 4);
        if (spc) wr32(spc, 8);
        if (bps) wr32(bps, 512);
        if (fc) wr32(fc, 0x00ffffffu);   /* ~64 GiB free */
        if (tc) wr32(tc, 0x00ffffffu);
        c->eax = 1;
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "CreateFileA") || !strcasecmp(s->name, "CreateFileW")) {
        const int cf_wide = !strcasecmp(s->name, "CreateFileW");
        /* (path, access, share, sec, disp, flags, template): stdcall 7.
         * Open the real file host-side: try $MAD2_GAME_DIR (default the
         * retail game dir), then the raw path. Guest handle -> FILE* table. */
        u32 path = stack_arg(c, 0);
        u32 disp = stack_arg(c, 4);
        const char *mode = (disp == 2 /* CREATE_ALWAYS */ || disp == 1 /* CREATE_NEW */) ? "wb"
                 : (disp == 4 /* OPEN_ALWAYS */) ? "ab"
                 : (disp == 5 /* TRUNCATE_EXISTING */) ? "wb"
                 : ((stack_arg(c, 1) & 0x40000000u) && disp == 3) ? "r+b" : "rb";   /* OPEN_EXISTING + GENERIC_WRITE */
        char buf[512];
        u32 n = 0;
        if (cf_wide) { while (n < sizeof buf - 1 && rd16(path + 2 * n)) { buf[n] = (char)rd16(path + 2 * n); n++; } }
        else { while (n < sizeof buf - 1 && xrc_mem[path + n]) { buf[n] = xrc_mem[path + n]; n++; } }
        buf[n] = 0;
        for (u32 k = 0; k < n; k++) if (buf[k] == '\\') buf[k] = '/';
        if (n > 4 && (!strcasecmp(buf + n - 4, ".bld") || !strcasecmp(buf + n - 4, ".arc") || !strcasecmp(buf + n - 4, ".pak"))) mad2_test_vars(0, 1);
        /* Saves: the engine builds "<dir>/save_gameN" and "<dir>/banner.bin" from a directory string that is never filled
         * on this host (the original asks the shell for Documents), so the path arrives as stack garbage and every save/load
         * failed. Redirect those two names to the save directory (<game dir>/saves, as the SaveLoader mod does). */
        int save_redir = 0;
        { const char *bn = strrchr(buf, '/'); bn = bn ? bn + 1 : buf;
          if (!getenv("MAD2_NO_SAVE_REDIRECT") && (!strncmp(bn, "save_game", 9) || !strcmp(bn, "banner.bin"))) {
              save_redir = 1;
              char sd[1024], nb[512]; mad2_save_dir(sd, sizeof sd);
              snprintf(nb, sizeof nb, "%s/%s", sd, bn); memcpy(buf, nb, sizeof nb); n = (u32)strlen(buf);
              if (disp != 3) {   /* about to (re)write: keep one backup of whatever is there, once per run */
                  char bk[600]; snprintf(bk, sizeof bk, "%s.recomp_bak", buf);
                  struct stat sb; if (stat(buf, &sb) == 0 && sb.st_size > 0 && stat(bk, &sb) != 0) {
                      FILE *fi = fopen(buf, "rb"), *fo = fi ? fopen(bk, "wb") : NULL;
                      if (fi && fo) { char tmp[4096]; size_t k; while ((k = fread(tmp, 1, sizeof tmp, fi)) > 0) fwrite(tmp, 1, k, fo); }
                      if (fi) fclose(fi); if (fo) fclose(fo); } }
              { const char *sb_ = strrchr(buf, '/'); mad2_cv_note_save(sb_ ? sb_ + 1 : buf); mad2_cv_writing = disp != 3 && sb_ && !strncmp(sb_ + 1, "save_game", 9) ? mad2_cv_open_slot : -1; }
              static unsigned nl; if (nl++ < 20) fprintf(stderr, "mad2-save: -> %s (disp=%u)\n", buf, disp); } }
        mad2_cv_note_open(buf);   /* current-level tracking for the cheat-gated mods */
        mad2_lua_event_push("file_open", buf);   /* generic engine event for Lua mods */
        mad2_ml_arc(buf, sizeof buf);
        mad2_rd_apply(buf, sizeof buf);   /* patch-pack redirects (native_redirect.h), after the open was reported under its own name */
        /* Write saves to <name>.tmp and rename it over the real file on CloseHandle, so a cut-off write never
         * leaves an empty or half save in its place. Read 0-byte save files as missing. Adapted from setLore's
         * mad2patch v1.1 saves research (MIT, licenses/mad2patch.txt). */
        int save_atomic = 0;
        char save_final[512] = "";
        if (save_redir && !strcmp(mode, "wb")) {
            const char *bn2 = strrchr(buf, '/'); bn2 = bn2 ? bn2 + 1 : buf;
            size_t bl = strlen(buf);
            int can_atomic = 1;
            /* Keep the original open failure for a read-only or directory target instead of replacing it. */
#ifdef _WIN32
            DWORD fa = mad2_win_attrs_u8(buf);
            if (fa != INVALID_FILE_ATTRIBUTES && (fa & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) can_atomic = 0;
#else
            struct stat sb0;
            if (lstat(buf, &sb0) == 0 && (!S_ISREG(sb0.st_mode) || access(buf, W_OK) != 0)) can_atomic = 0;
#endif
            if (can_atomic && !strncmp(bn2, "save_game", 9) && bl + 5u <= sizeof buf) {
                snprintf(save_final, sizeof save_final, "%s", buf);
                memcpy(buf + bl, ".tmp", 5);
                n = (u32)(bl + 4u);
                save_atomic = 1;
            }
        }
        /* Windows absolute paths arrive as C:\... ; normalize to a relative
         * path under the game directory and resolve case-insensitively. */
        char rel[512];
        const char *src = buf;
#ifdef _WIN32
        /* "C:" is the guest's fake root; a host drive path (Z:/home/..., D:/Games/...) keeps its drive. */
        if (src[0] && src[1] == ':' && !strncasecmp(src + 2, "/TFB/", 5)) src += 2;   /* only the engine's fake install root */
#else
        if (src[0] && src[1] == ':') src += 2;
#endif
        const char *abs_path = src;          /* keep the leading '/' */
        while (*src == '/') src++;
        snprintf(rel, sizeof rel, "%s", src);
        /* collapse duplicate slashes */
        { char *w = rel; for (char *r = rel; *r; r++) { if (*r == '/' && w > rel && w[-1] == '/') continue; *w++ = *r; } *w = 0; }
        /* The engine prefixes its own install root (C:/TFB/bin) to shader and
         * data paths. That root does not exist on this host, and the game is
         * laid out with <game_dir> as that root, so strip the prefix. */
        if (!strncasecmp(rel, "TFB/bin/", 8)) memmove(rel, rel + 8, strlen(rel + 8) + 1);
        else if (!strncasecmp(rel, "TFB/", 4)) memmove(rel, rel + 4, strlen(rel + 4) + 1);
        const char *gd = getenv("MAD2_GAME_DIR");
        FILE *fp = NULL;
        char full[768];
        int open_err = 0;
        mad2_mg_open(buf);      /* forgets the last level's teleporters */
        if (mad2_ml_open(buf, full, sizeof full)) fp = mad2_try_fopen(NULL, full, mode, &open_err);      /* sees every level, to forget the last one's gates */
        if (!fp && mad2_mg_swap(buf, full, sizeof full)) { fp = mad2_try_fopen(NULL, full, mode, &open_err); if (fp) mad2_mg_open(full); }
        /* Optional writable overlay for config/data files (the retail install
         * is read-only): MAD2_OVERRIDE_DIR/<rel> wins when it exists. */
        const char *ov = getenv("MAD2_OVERRIDE_DIR");
        if (!fp && ov && *ov) {
            const char *rel2 = rel;
            size_t glen = gd ? strlen(gd) : 0;
            /* Absolute guest paths inside the game dir still honour the
             * overlay, so a read-only install can be reconfigured. */
#ifdef _WIN32
            if (glen && !strncasecmp(abs_path, gd, glen)) {
#else
            if (glen && !strncmp(abs_path, gd, glen)) {
#endif
                const char *t = abs_path + glen;
                while (*t == '/') t++;
                rel2 = t;
            }
            snprintf(full, sizeof full, "%s/%s", ov, rel2);
            fp = mad2_try_fopen(fp, full, mode, &open_err);
            mad2_mg_open(full);
        }
        /* "C:" maps to the host root here: a stripped absolute guest path IS
         * the host path. Relative paths resolve under the game directory. */
#ifdef _WIN32
        if (!fp && (abs_path[0] == '/' || abs_path[1] == ':')) fp = mad2_try_fopen(fp, abs_path, mode, &open_err);
#else
        if (!fp && abs_path[0] == '/') fp = mad2_try_fopen(fp, abs_path, mode, &open_err);
#endif
        if (!fp && gd && *gd) {
            snprintf(full, sizeof full, "%s/%s", gd, rel);
            fp = mad2_try_fopen(fp, full, mode, &open_err);
        }
        if (!fp) fp = mad2_try_fopen(fp, rel, mode, &open_err);
        if (!fp) {
            snprintf(full, sizeof full, "./%s", rel);
            fp = mad2_try_fopen(fp, full, mode, &open_err);
        }
        Mad2Pk *pk = NULL;
        size_t reln = strlen(rel);
        if (!fp && reln > 4 && (!strcasecmp(rel + reln - 4, ".bld") || !strcasecmp(rel + reln - 4, ".arc")) && !strcmp(mode, "rb")) {   /* last: a plain file, wherever it is, comes first */
            snprintf(full, sizeof full, "%s.pieces", abs_path);
#ifdef _WIN32
            if (abs_path[0] == '/' || abs_path[1] == ':') fp = mad2_try_fopen(fp, full, "rb", &open_err);
#else
            if (abs_path[0] == '/') fp = mad2_try_fopen(fp, full, "rb", &open_err);
#endif
            if (!fp && gd && *gd) { snprintf(full, sizeof full, "%s/%s.pieces", gd, rel); fp = mad2_try_fopen(fp, full, "rb", &open_err); }
            if (fp && !(pk = mad2_pk_open(fp, full))) { fclose(fp); fp = NULL; }
        }
        if (fp && save_redir && !strcmp(mode, "rb")) {
            const char *bn2 = strrchr(buf, '/'); bn2 = bn2 ? bn2 + 1 : buf;
            struct stat sb;
            if (!strncmp(bn2, "save_game", 9) && fstat(fileno(fp), &sb) == 0 && sb.st_size == 0) {
                fclose(fp); fp = NULL; open_err = 2;
                mad2_savefix_init();
                if (mad2_sv.trace) fprintf(stderr, "mad2-save: 0-byte %s treated as missing\n", bn2);
            }
        }
        static FILE *fh[64];
        static u32 nfh;
        if (!fp) { c->eax = 0xffffffffu;   /* INVALID_HANDLE_VALUE */
            g_tl_last_error = (u32)(open_err ? open_err : 2);
            fprintf(stderr, "mad2-runtime: CreateFileA(\"%s\") FAILED (guest %s)\n",
                    buf, stack_arg(c, 0) ? gstr(stack_arg(c, 0)) : "?");
            if (strstr(buf, "save_game")) { static int sg_; if (sg_++ < 2) { u32 pa = stack_arg(c, 0);
                fprintf(stderr, "mad2-sg: path@%08x ra=%08x bytes:", pa, rd32(c->esp));
                for (u32 k = 0; k < 96; k++) fprintf(stderr, " %02x", xrc_mem[pa + k]);
                fprintf(stderr, "\n"); } } }
        else {
            u32 idx = 0xffffffffu;
            for (u32 k = 0; k < MAD2_MAX_FH; k++) {   /* several threads open streams at once: claim the slot atomically */
                FILE *none = NULL;
                if (__atomic_compare_exchange_n(&g_fh[k], &none, fp, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) { idx = k; break; }
            }
            if (idx == 0xffffffffu) { fclose(fp); mad2_pk_close(pk); if (save_atomic) remove(buf); g_tl_last_error = 4; c->eax = 0xffffffffu; }
            else {
                g_tl_last_error = 0;
                g_pk[idx] = pk;   /* the game has no handle to it yet */
                if (save_atomic) {
                    snprintf(g_fh_atomic_tmp[idx], sizeof g_fh_atomic_tmp[idx], "%s", buf);
                    snprintf(g_fh_atomic_final[idx], sizeof g_fh_atomic_final[idx], "%s", save_final);
                } else g_fh_atomic_tmp[idx][0] = 0;
                snprintf(g_fh_name[idx], sizeof g_fh_name[idx], "%s", buf);
                (void)fh; (void)nfh;
                c->eax = 0x70020000u + idx * 4;
                fprintf(stderr, "mad2-runtime: CreateFileA(\"%s\") -> handle %08x (caller ra=%08x)\n",
                        buf, c->eax, rd32(c->esp));
                if (getenv("MAD2_OPEN_STACK")) {
                    static unsigned on, ndump;
                    unsigned every = (unsigned)atoi(getenv("MAD2_OPEN_STACK"));
                    if (every && ++on % every == 0 && ndump++ < 4) {
                        fprintf(stderr, "mad2-openstack tid=%lu n=%u:", (unsigned long)pthread_self(), on);
                        for (u32 q = 0; q < 160; q++) fprintf(stderr, " %08x", rd32(c->esp + 4 * q));
                        fprintf(stderr, "\n");
                    }
                }
                /* Boot progress: level archives stream for most of the load.
                 * Track them per handle so the user sees how far along we are. */
                if (strstr(buf, ".BLD") || strstr(buf, ".ARC") ||
                    strstr(buf, ".bld") || strstr(buf, ".arc")) {
                    mad2_cave_level(buf);
                    struct stat st;
                    fh_stream_flag[idx] = 1;
                    fh_stream_done[idx] = 0;
                    fh_stream_pct[idx] = 0;
                    fh_stream_size[idx] = pk ? pk->size : (!fstat(fileno(fp), &st) && st.st_size > 0)
                        ? (unsigned long long)st.st_size : 0;
                    const char *base = strrchr(buf, '/');
                    base = base ? base + 1 : buf; mad2_level_opened(base);
                    mad2_boot_stage("loading %s%s", base,
                            fh_stream_size[idx] ? "" : " (size unknown)");
                }
            }
        }
        pop_args(c, 28);
        return;
    }
    if (!strcasecmp(s->name, "CreateFileMappingA") || !strcasecmp(s->name, "CreateFileMappingW")) {
        /* (hFile, sec, protect, maxHi, maxLo, name): file-backed mapping handle. FMOD maps sound banks. */
        u32 h = stack_arg(c, 0), hi = stack_arg(c, 3), lo = stack_arg(c, 4);
        FILE *fp = mad2_fh(h); int idx = -1;
        for (int q = 0; q < MAD2_MAPN; q++) if (!mapfp[q] && !mapanon[q]) { idx = q; break; }
        if (h == 0xffffffffu && idx >= 0 && lo) {   /* anonymous (pagefile-backed) mapping, e.g. FMOD's shared-memory semaphore */
            u32 base = guest_alloc(lo + 16);
            if (base) { memset(xrc_mem + base, 0, lo + 16); mapanon[idx] = base; mapanon_seen[mapanon_seen_n++ % 512] = base; mapsz[idx] = lo; c->eax = 0x70070000u + (u32)idx * 4;
                fprintf(stderr, "mad2-runtime: CreateFileMapping(anon) size=%u -> %08x\n", lo, c->eax); }
            else c->eax = 0;
        } else if (fp && idx >= 0) {
            long cur = ftell(fp); fseek(fp, 0, SEEK_END); long end = ftell(fp); fseek(fp, cur, SEEK_SET);
            mapfp[idx] = fp; mapsz[idx] = (hi || lo) ? lo : (u32)end;
            c->eax = 0x70070000u + (u32)idx * 4;
            fprintf(stderr, "mad2-runtime: CreateFileMapping h=%08x size=%u -> %08x\n", h, mapsz[idx], c->eax);
        } else { c->eax = 0; static unsigned nx_; if (nx_++ < 20) fprintf(stderr, "mad2-runtime: CreateFileMapping FAILED (no free slot or bad handle) h=%08x idx=%d\n", h, idx); }
        pop_args(c, 24);
        return;
    }
    if (!strcasecmp(s->name, "MapViewOfFile") || !strcasecmp(s->name, "MapViewOfFileEx")) {
        /* (hMap, access, offHi, offLo, bytes[, base]) */
        extern FILE *mad2_map_fp(u32 idx); extern u32 mad2_map_sz(u32 idx);
        u32 hm = stack_arg(c, 0), off = stack_arg(c, 3), bytes = stack_arg(c, 4);
        u32 idx = (hm - 0x70070000u) / 4;
        FILE *fp = (hm >= 0x70070000u && idx < MAD2_MAPN) ? mad2_map_fp(idx) : NULL;
        c->eax = 0;
        if (hm >= 0x70070000u && idx < MAD2_MAPN && mapanon[idx]) c->eax = mapanon[idx];
        else if (fp) {
            u32 sz = mad2_map_sz(idx); u32 n = bytes ? bytes : (sz > off ? sz - off : 0);
            u32 p = n ? guest_alloc(n + 16) : 0;
            if (p) { long cur = ftell(fp); fseek(fp, off, SEEK_SET); size_t r = fread(xrc_mem + p, 1, n, fp); fseek(fp, cur, SEEK_SET); (void)r; c->eax = p; }
            fprintf(stderr, "mad2-runtime: MapViewOfFile map=%08x off=%u bytes=%u -> %08x\n", hm, off, n, c->eax);
        }
        pop_args(c, !strcasecmp(s->name, "MapViewOfFileEx") ? 24 : 20);
        return;
    }
    if (!strcasecmp(s->name, "UnmapViewOfFile")) {
        u32 p = stack_arg(c, 0); int anon_ = 0; for (int q = 0; q < MAD2_MAPN; q++) if (mapanon[q] == p) anon_ = 1; for (int q = 0; q < 512; q++) if (mapanon_seen[q] == p) anon_ = 1; if (p > 0x10000u && !anon_) guest_free(p);
        c->eax = 1; pop_args(c, 4); return;
    }
    if (!strcasecmp(s->name, "ReadFile")) {
        /* (hFile, buf, toRead, *read, overlapped): stdcall 5. With an
         * OVERLAPPED struct, seek to ovl->Offset first and record the
         * transferred count at ovl->InternalHigh so the engine's
         * GetOverlappedResult polling sees a completed operation. */
        u32 h = stack_arg(c, 0), buf = stack_arg(c, 1),
            want = stack_arg(c, 2), pread = stack_arg(c, 3),
            ovl = stack_arg(c, 4);
        FILE *fp = mad2_fh(h);
        Mad2Pk *pk = fp ? g_pk[(h - 0x70020000u) / 4] : NULL;
        u32 done = 0;
        int rerr = 0;
        long trace_offset = -1;
        int trace_io = getenv("MAD2_TRACE_IO") != NULL;
        if (fp && buf) {
            static unsigned bld_reads, bld_bytes;
            /* match by name: the .BLD handle slot shifts between runs */
            static u32 bld_handle;
            {
                u32 bidx = (h - 0x70020000u) / 4;
                if (bidx < MAD2_MAX_FH && g_fh_name[bidx][0]) {
                    if (!bld_handle && strstr(g_fh_name[bidx], ".BLD"))
                        bld_handle = h;
                }
            }
            if (h == bld_handle) {
                if (bld_reads++ < 3 || (bld_reads % 500) == 0)
                    fprintf(stderr, "mad2-dbg: BLD read #%u size=%u total=%u\n",
                            bld_reads, want, bld_bytes);
                bld_bytes += want;
            }
            /* Boot progress: report archive stream completion every 10%. */
            {
                u32 bidx2 = (h - 0x70020000u) / 4;
                if (bidx2 < MAD2_MAX_FH && fh_stream_flag[bidx2]) {
                    fh_stream_done[bidx2] += want;
                    unsigned long long tot = fh_stream_size[bidx2];
                    if (tot) {
                        unsigned pct = (unsigned)(fh_stream_done[bidx2] * 100 / tot);
                        if (pct >= fh_stream_pct[bidx2] + 10) {
                            fh_stream_pct[bidx2] = pct;
                            const char *base = strrchr(g_fh_name[bidx2], '\\');
                            base = base ? base + 1 : g_fh_name[bidx2];
                            const char *slash = strrchr(base, '/');
                            base = slash ? slash + 1 : base;
                            mad2_boot_stage("streaming %s: %u%% (%u MB)", base, pct,
                                    (unsigned)(fh_stream_done[bidx2] >> 20));
                        }
                    }
                }
            }
            if (ovl && pk) pk->pos = rd32(ovl + 8);
            else if (ovl) fseek(fp, (long)rd32(ovl + 8), SEEK_SET);  /* ovl->Offset */
            if (trace_io) trace_offset = pk ? (long)pk->pos : ftell(fp);
            /* 4 KB stack buffer only: the XCtx dispatch frames have little
             * headroom, and a 64 KB local smashed the host stack (early
             * garbage quit). memcpy per chunk is fine; the load pace is the
             * game's own block loop, not this copy. */
            u8 tmp[4096];
            /* File IO is host-side and the guest buffer is private until the
             * call returns: let other guest threads run while this thread
             * reads (the GIL otherwise serializes every chunk read and made
             * level loads ~8x slower). */
            mad2_gil_release();
            if (pk) done = mad2_pk_read(pk, &xrc_mem[buf], want);
            else {
                errno = 0;
                while (done < want) {
                    u32 chunk = want - done > sizeof tmp ? sizeof tmp : want - done;
                    size_t got = fread(tmp, 1, chunk, fp);
                    if (!got) break;
                    memcpy(&xrc_mem[buf + done], tmp, got);
                    done += got;
                    if (got < chunk) break;
                }
                if (ferror(fp)) rerr = (int)mad2_winerr(errno ? errno : EIO);
            }
            mad2_gil_acquire();
        }
        if (trace_io) {
            { struct timespec _ts; clock_gettime(CLOCK_MONOTONIC, &_ts);
              fprintf(stderr, "[DEBUG-waterhole-io] t=%ld.%03ld thread=%lu h=%08x offset=%ld want=%u done=%u ovl=%08x error=%d eof=%d\n",
                    _ts.tv_sec, _ts.tv_nsec / 1000000,
                    (unsigned long)pthread_self(), h, trace_offset, want, done, ovl,
                    fp ? ferror(fp) : -1, fp ? feof(fp) : -1); }
        }
        { static int rl_ = -1; static unsigned nrl_; if (rl_ < 0) rl_ = getenv("MAD2_AUDIO_TELEMETRY") != NULL;
          if (rl_ && (done == 0 || !fp) && want > 0 && nrl_++ < 400) {   /* short read / EOF / bad handle: what a stream or loader would see as a failure */
              u32 bi_ = (h - 0x70020000u) / 4;
              fprintf(stderr, "mad2-io: [%5.1fs] ReadFile %s h=%08x want=%u got=%u file='%s' ra=%08x\n", mad2_boot_elapsed(), fp ? "SHORT" : "BADHANDLE", h, want, done,
                      (fp && bi_ < MAD2_MAX_FH) ? g_fh_name[bi_] : "?", rd32(c->esp)); } }
        if (ovl) { wr32(ovl + 0, (u32)rerr); wr32(ovl + 4, done); }  /* Internal (error), InternalHigh (transferred) */
        if (pread) wr32(pread, done);
        if (rerr) { g_tl_last_error = (u32)rerr; c->eax = 0; pop_args(c, 20); return; }
        if (ovl && fp && getenv("MAD2_OVL_PENDING")) {
            /* Real Windows (and Wine, verified by relay trace) completes an
             * overlapped ReadFile on a FILE_FLAG_OVERLAPPED handle as pending:
             * FALSE + ERROR_IO_PENDING, then the app calls GetOverlappedResult
             * (bWait) or waits on ovl->hEvent. The data is already in place. */
            u32 hev = rd32(ovl + 16);
            if (hev) mad2_event_set(hev, 1);
            g_tl_last_error = 997;   /* ERROR_IO_PENDING */
            c->eax = 0;
            pop_args(c, 20);
            return;
        }
        c->eax = 1;
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "GetOverlappedResult")) {
        /* (hFile, lpOverlapped, *transferred, bWait): stdcall 4. Our operations complete at once:
         * ovl+0 is the Windows error code when one failed (set by ReadFile/WriteFile), else 0. */
        u32 ovl = stack_arg(c, 1), ptr = stack_arg(c, 2);
        u32 err = ovl ? rd32(ovl + 0) : 0, done = ovl ? rd32(ovl + 4) : 0;
        if (ptr) wr32(ptr, done);
        if (err) { g_tl_last_error = err; c->eax = 0; }
        else c->eax = 1;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "SetFilePointer")) {
        /* (hFile, low, high, method): stdcall 4 */
        u32 h = stack_arg(c, 0), low = stack_arg(c, 1), meth = stack_arg(c, 3);
        FILE *fp = mad2_fh(h);
        Mad2Pk *pk = fp ? g_pk[(h - 0x70020000u) / 4] : NULL;
        if (pk) c->eax = pk->pos = low + (meth == 0 ? 0 : meth == 1 ? pk->pos : pk->size);
        else if (fp) {
            long off = (long)low;
            int w = (meth == 0) ? SEEK_SET : (meth == 1) ? SEEK_CUR : SEEK_END;
            fseek(fp, off, w);
            c->eax = (u32)ftell(fp);
        } else c->eax = 0xffffffffu;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "GetFileSize") || !strcasecmp(s->name, "GetFileSizeEx")) {
        u32 h = stack_arg(c, 0);
        FILE *fp = mad2_fh(h);
        u32 sz = 0;
        Mad2Pk *pk = fp ? g_pk[(h - 0x70020000u) / 4] : NULL;
        if (fp) {
            long cur = ftell(fp);
            fseek(fp, 0, SEEK_END);
            long end = pk ? (long)pk->size : ftell(fp);
            fseek(fp, cur, SEEK_SET);
            sz = (u32)end;
            if (!strcasecmp(s->name, "GetFileSizeEx")) {
                u32 hi = stack_arg(c, 1);   /* PLARGE_INTEGER */
                if (hi) { wr32(hi, sz); wr32(hi + 4, 0); }
                c->eax = 1;
                pop_args(c, 8);
                return;
            }
        }
        c->eax = sz;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetDriveTypeA") || !strcasecmp(s->name, "GetDriveTypeW")) {
        c->eax = 3;  /* DRIVE_FIXED */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetLogicalDriveStringsA")) {
        /* (nBufferLength, lpBuffer): fill "C:\\",NUL then an empty terminator. */
        u32 n = stack_arg(c, 0), buf = stack_arg(c, 1);
        u32 need = 4 + 1;   /* "C:\\" + NUL + final NUL */
        if (buf && n >= need) {
            xrc_mem[buf+0]='C'; xrc_mem[buf+1]=':'; xrc_mem[buf+2]='\\';
            xrc_mem[buf+3]=0; xrc_mem[buf+4]=0;
            c->eax = 4;
        } else {
            c->eax = need;
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetCurrentDirectoryA")) {
        u32 n = stack_arg(c, 0), buf = stack_arg(c, 1);
        const char *gd = getenv("MAD2_GAME_DIR");
        if (!gd || !*gd) gd = ".";
        char win[512];
#ifdef _WIN32
        snprintf(win, sizeof win, "%s%s", gd[0] && gd[1] == ':' ? "" : "C:", gd);
#else
        snprintf(win, sizeof win, "C:%s", gd);
#endif
        for (char *p = win; *p; p++) if (*p == '/') *p = '\\';
        u32 len = (u32)strlen(win);
        if (buf && n > len) {
            for (u32 k = 0; k <= len; k++) xrc_mem[buf + k] = (u8)win[k];
            c->eax = len;
        } else {
            c->eax = len + 1;  /* required size */
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "QueryPerformanceFrequency")) {
        u32 p = stack_arg(c, 0);
        if (p) { wr32(p, 10000000u); wr32(p + 4, 0); }  /* 10 MHz */
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "QueryPerformanceCounter")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            /* Real monotonic time at 10 MHz, matching QueryPerformanceFrequency
             * above. A counter that advances per call makes the engine believe
             * almost no time passes between frames, which stalls time-driven
             * fades, animation and streaming logic. */
            /* Counted from process start (+1 s), not from host boot: fmod.dll's FMOD_OS_Time_GetNs (100865c0) computes
             * QPC * 1000000 / QPF in signed 64-bit, which overflows once QPC passes 9.2e12 = 10.7 days of host uptime
             * -> FMOD's clock goes negative/jumps and its update/stream timing breaks. */
            u64 qpc = mad2_qpc();
            wr32(p, (u32)qpc);
            wr32(p + 4, (u32)(qpc >> 32));
        }
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "Sleep")) {
        /* A no-op here makes the engine's frame limiter spin a whole core at
         * 100% while the GPU sits idle. Honour the request on the guest thread;
         * the guest is cooperative, so blocking it is what Windows would do. */
        u32 ms = stack_arg(c, 0);
        {
            static time_t gate_after = -1;
            if (gate_after < 0) {
                const char *g = getenv("MAD2_WAIT_GATE");
                gate_after = g ? (time_t)atol(g) : 0;
            }
            if (gate_after) {
                struct timespec _ts;
                clock_gettime(CLOCK_MONOTONIC, &_ts);
                if (_ts.tv_sec >= (time_t)start_monotonic + gate_after) {
                    static unsigned sn;
                    if (sn++ < 300)
                        fprintf(stderr, "mad2-sleep: t=%ld th=%lu ms=%u eip=%08x\n",
                                _ts.tv_sec, (unsigned long)pthread_self(), ms,
                                g_cur_guest_eip);
                }
            }
        }
        if (ms) {
            struct timespec ts;
            ts.tv_sec = (time_t)(ms / 1000u);
            ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
            mad2_gil_release();
            double wh = wh_in(); nanosleep(&ts, NULL); wh_out(WH_SLEEP, wh);
            mad2_gil_acquire();
        } else {
            mad2_gil_yield();
        }
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "UnhandledExceptionFilter") || !strcasecmp(s->name, "SetUnhandledExceptionFilter")) {
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "TerminateProcess") || !strcasecmp(s->name, "ExitProcess")) {
        fprintf(stderr, "mad2-runtime: ignoring ExitProcess/TerminateProcess (bring-up)\n");
        c->eax = 0;
        pop_args(c, !strcasecmp(s->name, "TerminateProcess") ? 8 : 4);
        return;
    }
    if (!strcasecmp(s->name, "_exit") || !strcasecmp(s->name, "exit")) {
        /* MAD2_ANY_LEVEL: the demo exe's startLevel whitelist (function
         * 00401b10: stricmp against ConvoyChase_Demo / title_Demo /
         * Waterhole_Demo / global, else push 0; call exit) quits on retail level
         * names. Skip exactly that call site: return into the code after it and
         * drop the pushed argument, which the original flow never pushes when a
         * name matches. */
        if (getenv("MAD2_ANY_LEVEL") && rd32(c->esp) == 0x00401b82u) {
            fprintf(stderr, "mad2-runtime: MAD2_ANY_LEVEL: skipped demo level-whitelist exit\n");
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 8;   /* return address + the pushed 0 */
            return;
        }
        exit((int)stack_arg(c, 0));
    }
    if (!strcasecmp(s->name, "_cexit")) {
        exit(0);
    }
    if (!strcasecmp(s->name, "_ismbblead")) {
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "_XcptFilter")) {
        c->eax = 1;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_amsg_exit")) {
        exit((int)stack_arg(c, 0));
    }
    if (!strcasecmp(s->name, "memcpy")) {
        u32 d = stack_arg(c, 0), src = stack_arg(c, 1), n = stack_arg(c, 2);
        memcpy(xrc_mem + d, xrc_mem + src, n);
        c->eax = d;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "_acmdln")) {
        c->eax = guest_str("Mad2.exe");
        pop_args(c, 0);
        return;
    }
    /* Interlocked*: real atomics. Guest threads run truly in parallel (the GIL is opt-in), and the old read-then-write
     * shims lost updates when two threads raced (fmod.dll's refcounts/flags, igCore, Havok). */
    if (!strcasecmp(s->name, "InterlockedCompareExchange")) {
        u32 dest = stack_arg(c, 0), exchange = stack_arg(c, 1), comparand = stack_arg(c, 2);
        u32 old = comparand;
        __atomic_compare_exchange_n((u32 *)(xrc_mem + dest), &old, exchange, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
        c->eax = old;
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "InterlockedIncrement")) {
        u32 dest = stack_arg(c, 0);
        c->eax = __atomic_add_fetch((u32 *)(xrc_mem + dest), 1u, __ATOMIC_SEQ_CST);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "InterlockedDecrement")) {
        u32 dest = stack_arg(c, 0);
        c->eax = __atomic_sub_fetch((u32 *)(xrc_mem + dest), 1u, __ATOMIC_SEQ_CST);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "InterlockedExchange")) {
        u32 dest = stack_arg(c, 0), value = stack_arg(c, 1);
        c->eax = __atomic_exchange_n((u32 *)(xrc_mem + dest), value, __ATOMIC_SEQ_CST);
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "InterlockedExchangeAdd")) {   /* TfbHavokLibrary; returns the initial value */
        u32 dest = stack_arg(c, 0), value = stack_arg(c, 1);
        c->eax = __atomic_fetch_add((u32 *)(xrc_mem + dest), value, __ATOMIC_SEQ_CST);
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "_initterm_e") || !strcasecmp(s->name, "_initterm")) {
        u32 p = stack_arg(c, 0), end = stack_arg(c, 1);
        /* Range-gate + per-invoke esp restore: garbage table entries with
         * ret-N conventions eat the handler's frame otherwise (the
         * "bad return from 4200f69d" class). See the twin handler above. */
        if (p >= 0x10000u && end > p && end - p <= 0x10000u) {
            for (; p < end; p += 4) {
                u32 fn = rd32(p);
                if (fn) {
                    u32 saved_esp = c->esp;
                    invoke_guest(c, fn);
                    c->esp = saved_esp;
                }
            }
        }
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "__set_app_type") || !strcasecmp(s->name, "_set_app_type")) {
        c->eax = 0;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "HeapCreate")) {
        c->eax = 0x00010000u;
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "HeapDestroy")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "HeapSize")) {
        u32 p = stack_arg(c, 2);
        c->eax = guest_block_size(p);   /* 0xffffffff when not our block */
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "HeapReAlloc")) {
        u32 flags = stack_arg(c, 1), p = stack_arg(c, 2), n = stack_arg(c, 3);
        c->eax = guest_realloc(p, n, flags);
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "HeapAlloc") || !strcasecmp(s->name, "malloc")) {
        int is_malloc = !strcasecmp(s->name, "malloc");
        u32 n = stack_arg(c, is_malloc ? 0 : 2);
        c->eax = guest_try_alloc(n);
        /* malloc is msvcr80 cdecl (caller cleans); KERNEL32 HeapAlloc is
         * stdcall with 3 args the callee must pop. A wrong choice here
         * drifts the guest stack 12 bytes per call until a ret pops garbage. */
        pop_args(c, is_malloc ? 0 : 12);
        return;
    }
    if (!strcasecmp(s->name, "HeapFree")) {
        u32 p = stack_arg(c, 2);
        c->eax = guest_free(p);
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "free")) {
        c->eax = 0;
        guest_free(stack_arg(c, 0));
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->dll, "WINMM.dll") || !strcasecmp(s->dll, "MSACM32.dll") ||
        !strcasecmp(s->name, "GetDesktopWindow") || !strcasecmp(s->name, "PropVariantClear")) {
        if (mad2_winmm_import(c, (Import *)s)) return;
    }
    if (!strcasecmp(s->dll, "fmod.dll") && !strcasecmp(s->name, "FMOD_Memory_Initialize")) {
        /* Audio is optional in this build. Report initialisation failure so
         * igAudioContext::open takes its own error path and never constructs
         * backend state. The six-argument import cleans its own stack. */
        c->eax = 1;                     /* nonzero FMOD_RESULT */
        pop_args(c, 24);
        return;
    }
    if (!strcasecmp(s->dll, "fmod.dll") &&
        !strcmp(s->name, "?createSound@System@FMOD@@QAG?AW4FMOD_RESULT@@PBDIPAUFMOD_CREATESOUNDEXINFO@@PAPAVSound@2@@Z")) {
        /* FMOD::System::createSound(name, mode, exinfo, &sound) __stdcall
         * (MSVC QAG mangling: this on the stack). Audio stays off: fail the
         * call like the backend init above and null the out sound pointer so
         * igAudio takes its error path instead of dereferencing a stub. */
        u32 out = stack_arg(c, 4);
        if (out) wr32(out, 0);
        c->eax = 1;                     /* nonzero FMOD_RESULT */
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "TlsAlloc")) {
        c->eax = tls_next < 64 ? tls_next++ : 0xffffffffu;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "TlsFree")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "TlsSetValue")) {
        u32 i = stack_arg(c, 0), v = stack_arg(c, 1);
        if (i < 64) {
            tls_values[i] = v;
            /* Write the TEB TlsSlot as well: real Win32 stores TLS in the
             * TEB, so translated code reading fs:[0xE10+4i] directly must see
             * values set through this import (and vice versa). */
            u32 fs = xrc_seg_fs;
            if (fs >= TEB_ADDR && fs < TEB_ADDR + 0x10000u)
                wr32(fs + 0xE10u + 4u * i, v);
        }
        if (getenv("MAD2_TRACE_TLS"))
            fprintf(stderr, "mad2-runtime: TlsSetValue tesp=%08x idx=%u val=%08x\n", c->esp, i, v);
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "TlsGetValue")) {
        /* Honest Windows semantics: return the stored value, NULL when unset.
         * The CRT's __getptd handles NULL by allocating its own _ptd; the old
         * fabricated-PTD hack broke that (zeroed CRT state -> silent
         * __CRT_INIT failures). Read through the TEB slot so direct fs:[0xE10]
         * readers and this import agree on one storage. */
        u32 i = stack_arg(c, 0);
        u32 fs = xrc_seg_fs;
        c->eax = (i < 64 && fs >= TEB_ADDR && fs < TEB_ADDR + 0x10000u)
            ? rd32(fs + 0xE10u + 4u * i)
            : (i < 64 ? tls_values[i] : 0);
        pop_args(c, 4);
        return;
    }
    if (!strncmp(s->name, "_Bink", 5) && strchr(s->name, '@')) {
        /* binkw32: the movies (native_bink.h). What it does not know fails soft. Arg bytes come from the @N suffix. */
        u32 nb = (u32)atoi(strrchr(s->name, '@') + 1);
        if (mad2_movie_call(s->name, c)) { pop_args(c, nb); return; }
        static unsigned nlog;
        if (nlog++ < 20) fprintf(stderr, "mad2-runtime: Bink stub %s (returns 0)\n", s->name);
        c->eax = 0;
        pop_args(c, nb);
        return;
    }
    if (!strcasecmp(s->name, "GetLastError")) {
        c->eax = g_tl_last_error;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "SetLastError")) {
        g_tl_last_error = stack_arg(c, 0);
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "InitializeCriticalSection") ||
        !strcasecmp(s->name, "InitializeCriticalSectionAndSpinCount") ||
        !strcasecmp(s->name, "InitializeCriticalSectionEx") ||
        !strcasecmp(s->name, "EnterCriticalSection") ||
        !strcasecmp(s->name, "LeaveCriticalSection") ||
        !strcasecmp(s->name, "DeleteCriticalSection") ||
        !strcasecmp(s->name, "TryEnterCriticalSection")) {
#ifdef MAD2_NATIVE32
        if (!strncasecmp(s->name, "InitializeCriticalSection", 25)) {
            /* RTL_CRITICAL_SECTION is 24 bytes on the guest ABI. A translated
             * CRT may immediately write DebugInfo->Spare[0]; no-op init only
             * appeared to work when the ELF64 arena made guest NULL writable.
             * Do not clear neighboring CRT globals or guess a larger size. */
            u32 cs = stack_arg(c, 0), dbg = guest_alloc(32);
            wr32(dbg + 4, cs);
            wr32(dbg + 8, dbg + 8);
            wr32(dbg + 12, dbg + 8);
            wr32(cs + 0, dbg);
            wr32(cs + 4, 0xffffffffu);
            wr32(cs + 8, 0);
            wr32(cs + 12, 0);
            wr32(cs + 16, 0);
            wr32(cs + 20, !strcasecmp(s->name, "InitializeCriticalSection") ? 0 : stack_arg(c, 1));
        }
#else
        /* Legacy ELF64 bring-up CS path. No blanket zeroing of CRT memory. */
#endif
        c->eax = 1;
        if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) {
            u32 cs_ = stack_arg(c, 0), ra_ = rd32(c->esp);
            if (!strcasecmp(s->name, "EnterCriticalSection")) mad2_cs_enter(cs_);
            else if (!strcasecmp(s->name, "LeaveCriticalSection")) mad2_cs_leave(cs_);
            else if (!strcasecmp(s->name, "TryEnterCriticalSection")) c->eax = (u32)mad2_cs_try(cs_);
            else if (!strcasecmp(s->name, "DeleteCriticalSection")) mad2_cs_delete(cs_);
            else {
                mad2_cs_init(cs_, ra_);
                { static unsigned n_; if (ra_ >= MAD2_FMOD_LO && ra_ < MAD2_FMOD_HI && n_++ < 3)
                    fprintf(stderr, "mad2-cs: real FMOD critical section %08x (ra %08x, %s)\n", cs_, ra_, s->name); }
            }
        }
        if (!strcasecmp(s->name, "InitializeCriticalSectionEx")) { pop_args(c, 12); return; }
        pop_args(c, !strcasecmp(s->name, "InitializeCriticalSectionAndSpinCount") ? 8 : 4);
        return;
    }
    if (!strcasecmp(s->name, "GetCurrentThread")) {
        c->eax = 1;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "DuplicateHandle")) {
        /* (hSrcProc, hSrc, hDstProc, lpDstHandle, access, inherit, opts):
         * stdcall 7 args. Store a distinct fake handle at lpDstHandle. */
        u32 lpDst = stack_arg(c, 3);
        u32 src = stack_arg(c, 1);
        static u32 next_fake = 0x70000100u;
        if (lpDst) wr32(lpDst, src ? src : next_fake++);
        c->eax = 1;
        pop_args(c, 28);
        return;
    }
    if (!strcasecmp(s->name, "RaiseException")) {
#ifdef _WIN32
        __atomic_fetch_add(&mad2_winprof_raise_calls, 1, __ATOMIC_RELAXED);
#endif
        u32 code = stack_arg(c, 0), flags = stack_arg(c, 1), na = stack_arg(c, 2);
        u32 pa = stack_arg(c, 3);
        fprintf(stderr, "mad2-runtime: RaiseException(code=%08x flags=%08x nargs=%u) args@%08x:",
                code, flags, na, pa);
        for (u32 k = 0; k < na && k < 6; k++)
            fprintf(stderr, " %08x", pa ? rd32(pa + 4 * k) : 0);
        fprintf(stderr, "\n");
        if (code == 0xc0000417u) {   /* CRT invalid parameter: dump guest stack candidates */
            { void *bt[80]; int n = backtrace(bt, 80);
              fprintf(stderr, "mad2-runtime: invalid-parameter host backtrace (%d):\n", n);
              backtrace_symbols_fd(bt, n, 2); }
            fprintf(stderr, "mad2-runtime: invalid-parameter guest stack:");
            for (u32 k = 0; k < 160; k++) {
                u32 v = rd32(c->esp + 4 * k);
                if (v >= 0x10000000u && v < 0x80000000u) fprintf(stderr, " %08x", v);
            }
            fprintf(stderr, "\n");
        }
        if (code == 0xe06d7363u && pa && na >= 3) {
            /* C++ throw args: {magic, pObject, pTypeInfo, pDtor, pThrowInfo}.
             * The MSVC type_info name is the decorated class name. */
            u32 obj = rd32(pa + 4), ti = rd32(pa + 8);
            char nm[160] = {0};
            if (ti) {
                u32 np = rd32(ti + 4);
                for (int k = 0; np && k < 150 && xrc_mem[np + k]; k++) nm[k] = (char)xrc_mem[np + k];
            }
            fprintf(stderr, "mad2-dbg: throw obj=%08x vt=%08x typeinfo=%08x name=%s\n",
                    obj, obj ? rd32(obj) : 0, ti, nm[0] ? nm : "?");
            if (obj) {
                fprintf(stderr, "mad2-dbg: _com_error dwords:");
                for (int k = 0; k < 12; k++) fprintf(stderr, " %08x", rd32(obj + 4 * k));
                fprintf(stderr, "\n");
            }
        }
        if (code == 0x406d1388u) {
            /* MSVC `SetThreadName`: a purely informational exception, raised
             * only so a debugger can label the thread. Nothing in game code
             * handles it, so continue at the return address. Letting it fall
             * through to the generic path walks a SEH chain that has no
             * handler for it and the process dies in this debug helper. */
            c->eip = rd32(c->esp);
            c->esp += 4 + 16;              /* return slot + 4 stdcall args */
            return;
        }
        if (code == 0xe06d7363u) {
            /* MSVC C++ throw: walk the FS:[0] SEH chain and honor the
             * frame handlers' disposition, kernel-style. */
            u32 rec = guest_alloc(0x60);
            wr32(rec + 0x00, code);
            wr32(rec + 0x04, 0);           /* flags: continuable first pass */
            wr32(rec + 0x08, 0);
            wr32(rec + 0x0c, c->eip);       /* exception address */
            wr32(rec + 0x10, na > 5 ? 5 : na);
            for (u32 k = 0; k < na && k < 5; k++)
                wr32(rec + 0x14 + 4 * k, stack_arg(c, 3 + k));
            u32 ctx = guest_alloc(0x2d0);   /* x86 CONTEXT */
            wr32(ctx + 0x00, 0x10007u);     /* ContextFlags: CONTROL|INTEGER|FULL */
            /* x86 CONTEXT offsets: Esp=0xC4, Ebp=0xB4, Eip=0xB8, Ebx=0xA0,
             * Esi=0xA4, Edi=0x9C, Eax=0xB0-> actually Eax=0xB0, Ecx=0xA8,
             * Edx=0xAC, Ebp=0xB4, Eip=0xB8, Esp=0xC4 */
            wr32(ctx + 0xB0, c->eax); wr32(ctx + 0xA8, c->ecx); wr32(ctx + 0xAC, c->edx);
            wr32(ctx + 0xA0, c->ebx); wr32(ctx + 0xA4, c->esi); wr32(ctx + 0x9C, c->edi);
            wr32(ctx + 0xB4, c->ebp); wr32(ctx + 0xB8, c->eip); wr32(ctx + 0xC4, c->esp);
            u32 chain = rd32(xrc_seg_fs);
            u32 scratch = c->esp - 0x800;
            u32 catch_frame = 0;
            int links = 0;
            while (chain && chain != 0xffffffffu && links < 24) {
                u32 handler = rd32(chain + 4);
                u32 disp = call_guest(handler, rec, chain, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: SEH frame %08x handler %08x -> %u\n",
                        chain, handler, disp);
                if (disp == 1) { catch_frame = chain; break; }   /* ExecuteHandler */
                if (disp == 2) break;                            /* ContinueExecution */
                chain = rd32(chain);
                links++;
            }
            if (catch_frame) {
                /* Second pass: unwind inner frames; the catching frame's
                 * handler runs the local unwinds and calls its EXCEPT
                 * funclet, whose tail-jump continues the establishment to
                 * its return — the sentinel longjmps back to us. */
                u32 inner = rd32(xrc_seg_fs);
                wr32(rec + 0x04, 6);   /* EXCEPTION_UNWINDING|EXIT_UNWIND */
                while (inner && inner != 0xffffffffu && inner != catch_frame) {
                    u32 h = rd32(inner + 4);
                    call_guest(h, rec, inner, ctx, 0, scratch);
                    inner = rd32(inner);
                }
                wr32(rec + 0x04, 6);
                u32 h = rd32(catch_frame + 4);
                u32 rv = call_guest(h, rec, catch_frame, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: except pass returned %08x\n", rv);
                /* The establishment has now completed inside our nested
                 * call. Resume in ITS caller: the MSVC registration record
                 * sits at ebp-0x10, so ebp = catch_frame + 0x10 and
                 * [ebp+4] is the caller's return address. */
                u32 est_ebp = catch_frame + 0x10;   /* [ebp]=saved, [ebp+4]=RA */
                u32 ret = rd32(est_ebp + 4);
                {
                    fprintf(stderr, "  frame dump at %08x:\n", catch_frame);
                    for (int k = -6; k <= 12; k++)
                        fprintf(stderr, "   [%08x] %08x\n", catch_frame + 4 * k,
                                rd32(catch_frame + 4 * k));
                }
                if (!(ret > 0x400000u && ret < 0xf0000000u)) {
                    /* FPO catcher (no ebp frame): the registration record
                     * sits at entry_esp - 12 (push -1, push handler, push
                     * chain), so the function's return address is at
                     * catch_frame + 0xC and its post-call esp is
                     * catch_frame + 0x10. (Observed: the retail AWL walk
                     * helper 420078a0, frame 6ffbedc4, RA 4200833d.) */
                    u32 fpo_ret = rd32(catch_frame + 0x0c);
                    if (fpo_ret > 0x400000u && fpo_ret < 0xf0000000u) {
                        ret = fpo_ret;
                        est_ebp = catch_frame + 0x0c;
                        c->esp = est_ebp + 4;
                    }
                }
                if (ret > 0x400000u && ret < 0xf0000000u) {
                    c->eax = rv;
                    if (c->esp != est_ebp + 4) c->ebp = est_ebp;
                    c->eip = ret;
                    if (c->esp != est_ebp + 4) c->esp = est_ebp + 8;
                    wr32(xrc_seg_fs, rd32(catch_frame));
                    fprintf(stderr, "mad2-runtime: SEH resume in caller eip=%08x esp=%08x eax=%08x\n",
                            c->eip, c->esp, c->eax);
                    pop_args(c, 16);
                    return;
                }
                fprintf(stderr, "mad2-runtime: bad establishment return %08x\n", ret);
            }
            fprintf(stderr, "mad2-runtime: unhandled C++ throw (no frame caught it)\n");
        }
        c->eax = 0;
        pop_args(c, 16);
        return;   /* no SEH: the engine flow continues past the raise */
    }
    if (!strcasecmp(s->name, "ResumeThread") || !strcasecmp(s->name, "SuspendThread")) {
        c->eax = 0;  /* previous suspend count: not suspended */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetExitCodeThread")) {
        u32 pc = stack_arg(c, 1);
        if (pc) wr32(pc, 0);
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "SHCreateDirectoryExW") || !strcasecmp(s->name, "SHCreateDirectoryExA")) {
        u32 pdir = stack_arg(c, 1);
        char d[1024];
        u32 n = 0;
        if (pdir) {
            while (n < sizeof d - 1) {
                u32 ch = !strcasecmp(s->name, "SHCreateDirectoryExW")
                             ? rd16(pdir + 2 * n) : xrc_mem[pdir + n];
                if (!ch) break;
                d[n++] = (char)ch;
            }
        }
        d[n] = 0;
        for (u32 k = 0; k < n; k++) if (d[k] == '\\') d[k] = '/';
        c->eax = (mkdir(d, 0755) == 0) ? 0 : 183u;   /* S_OK / already exists */
        fprintf(stderr, "mad2-runtime: SHCreateDirectory(%s) -> %u\n", d, c->eax);
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "SHGetSpecialFolderPathA") || !strcasecmp(s->name, "SHGetSpecialFolderPathW")) {
        /* (hwnd, pszPath, csidl, fCreate): stdcall 4. The original game saves under Documents; like the mod
         * (SaveDir=saves) we use <game dir>/saves, or MAD2_SAVE_DIR. Returns TRUE. */
        u32 p = stack_arg(c, 1);
        char dir[1024]; mad2_save_dir(dir, sizeof dir);
        fprintf(stderr, "mad2-runtime: %s(csidl=%x buf=%08x) -> %s\n", s->name, stack_arg(c, 2), p, dir);
        if (p) for (u32 k = 0; k <= strlen(dir); k++) {
            if (!strcasecmp(s->name, "SHGetSpecialFolderPathW")) wr16(p + 2 * k, (u16)(u8)dir[k]); else xrc_mem[p + k] = (u8)dir[k];
        }
        c->eax = 1;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "SHGetFolderPathW") || !strcasecmp(s->name, "SHGetFolderPathA")) {
        /* (hwnd, folder, token, flags, path): stdcall 5. Give the engine a
         * real writable directory for its saves/settings. */
        u32 p = stack_arg(c, 4);
        fprintf(stderr, "mad2-runtime: %s(folder=%x buf=%08x) ra=%08x\n", s->name, stack_arg(c, 1), p, rd32(c->esp));
        char dir[1024]; mad2_save_dir(dir, sizeof dir);
        if (p) {
            for (u32 k = 0; k <= strlen(dir); k++) {
                if (!strcasecmp(s->name, "SHGetFolderPathW"))
                    wr16(p + 2 * k, (u16)(u8)dir[k]);
                else
                    xrc_mem[p + k] = dir[k];
            }
        }
        c->eax = 0;   /* S_OK */
        pop_args(c, 20);
        return;
    }
    if (strcasestr(s->dll, "xinput") && s->name[0] == '#') {
        /* XInput1_3 ordinals (verified against its export table):
         * 1 DllMain, 2 GetState, 3 SetState, 4 GetCapabilities, 5 Enable,
         * 6 GetDSoundAudioDeviceGuids, 7 GetBatteryInformation,
         * 8 GetKeystroke, 100 GetStateEx. No pad here: report disconnected. */
        unsigned ord = (unsigned)atoi(s->name + 1);
#ifdef MAD2_NATIVE32
        if (ord == 2 && getenv("MAD2_NATIVE_XINPUT")) {
            c->eax = mad2_xi_get_state(stack_arg(c, 0), stack_arg(c, 1));
            pop_args(c, 8);
            return;
        }
#endif
#ifdef MAD2_NATIVE32
        if (ord == 3 && getenv("MAD2_NATIVE_XINPUT")) {          /* XInputSetState(index, {u16 left motor, u16 right motor}) */
            u32 v = stack_arg(c, 1);
            c->eax = mad2_xi_set_state(stack_arg(c, 0), v ? rd32(v) : 0);
            pop_args(c, 8);
            return;
        }
#endif
        unsigned nargc = ord == 1 ? 3 : ord == 5 ? 1 : ord == 2 || ord == 3 || ord == 100 ? 2 : 3;
        c->eax = ord == 5 ? 0 : 1167u;   /* XInputEnable no-op; else ERROR_DEVICE_NOT_CONNECTED */
        pop_args(c, nargc * 4);
        return;
    }
    if (!strcmp(s->name, "#2") && strcasestr(s->dll, "oleaut")) {  /* SysAllocString */
        u32 src = stack_arg(c, 0);
        u32 n = 0;
        while (src && rd16(src + 2 * n) && n < 4096) n++;
        u32 dst = guest_alloc(2 * (n + 1) + 4);
        for (u32 k = 0; k <= n; k++) wr16(dst + 2 * k, rd16(src + 2 * k));
        c->eax = dst;
        pop_args(c, 4);
        return;
    }
    if (!strcmp(s->name, "#3") && strcasestr(s->dll, "oleaut")) {  /* SysAllocStringLen-ish */
        u32 src = stack_arg(c, 0), len = stack_arg(c, 1);
        u32 dst = guest_alloc(2 * (len + 1) + 4);
        for (u32 k = 0; k < len; k++) wr16(dst + 2 * k, src ? rd16(src + 2 * k) : 0);
        wr16(dst + 2 * len, 0);
        c->eax = dst;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->dll, "OLEAUT32.dll") && s->name[0] == '#') {
        /* Ordinal imports (AWL: 2 SysAllocString, 6 SysFreeString,
         * 8 VariantInit, 9 VariantClear, 12 VariantChangeType,
         * 200 VariantChangeTypeEx). Return empty-but-valid results so the
         * config parser's variant conversions succeed. */
        int ord = atoi(s->name + 1);
        switch (ord) {
        case 2: {   /* SysAllocString(LPCOLESTR) */
            u32 p = stack_arg(c, 0);
            char buf[256] = {0};
            if (p > 0x10000) bstr_to_ansi(p, buf, sizeof buf);
            c->eax = guest_bstr(buf);
            pop_args(c, 4);
            return;
        }
        case 6:     /* SysFreeString */
            c->eax = 0;
            pop_args(c, 4);
            return;
        case 7: {   /* SysStringLen(BSTR) */
            u32 p = stack_arg(c, 0);
            c->eax = p > 0x10000 ? rd32(p - 4) : 0;
            pop_args(c, 4);
            return;
        }
        case 8:     /* VariantInit(p) */
        case 9: {   /* VariantClear(p) */
            u32 p = stack_arg(c, 0);
            if (p > 0x10000) memset(xrc_mem + p, 0, 16);
            c->eax = 0;
            pop_args(c, 4);
            return;
        }
        case 12: {  /* VariantChangeType(dest, src, flags, vt) */
            u32 dst = stack_arg(c, 0);
            if (dst > 0x10000) {
                memset(xrc_mem + dst, 0, 16);
                wr16(dst, 8);                       /* VT_BSTR */
                wr32(dst + 8, guest_bstr(""));
            }
            c->eax = 0;
            pop_args(c, 16);
            return;
        }
        case 200: { /* VariantChangeTypeEx(dest, src, lcid, flags, vt) */
            u32 dst = stack_arg(c, 0);
            if (dst > 0x10000) {
                memset(xrc_mem + dst, 0, 16);
                wr16(dst, 8);
                wr32(dst + 8, guest_bstr(""));
            }
            c->eax = 0;
            pop_args(c, 20);
            return;
        }
        default:
            c->eax = 0;
            pop_args(c, 4);
            return;
        }
    }
    if ((!strcmp(s->name, "#4") || !strcmp(s->name, "#6") || !strcmp(s->name, "#7")) &&
        strcasestr(s->dll, "oleaut")) {
        c->eax = 0;   /* SysFreeString / SysStringLen-ish */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "OleRun")) {
        c->eax = 0;   /* S_OK */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CoSetProxyBlanket")) {
        /* (pProxy, authn, authz, principal, authnLevel, impLevel, authInfo, caps):
         * 8 args; the fake DirectInput proxy needs no security setup. */
        c->eax = 0;
        pop_args(c, 32);
        return;
    }
    if (!strcasecmp(s->name, "CoInitializeEx")) {
        c->eax = 0;   /* S_OK */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "CoInitialize")) {
        /* CoInitialize(lpReserved): stdcall 1 — NOT the CoInitializeEx arity.
         * Over-popping here shifted the guest esp by 4 on every COM init
         * (fmod's CoInitialize at 0x1008694e) and cascaded into the audio
         * bring-up crash. */
        c->eax = 0;   /* S_OK */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CoUninitialize")) {
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "CoCreateInstance")) {
        /* (clsid, outer, ctx, iid, **ppv): stdcall 5. DirectSound8 gets a
         * fake COM object (audio stays silent, no failure throw); anything
         * else reports the class as unregistered. */
        u32 clsid = stack_arg(c, 0), ppv = stack_arg(c, 4);
        c->eax = 0x80040154u;   /* REGDB_E_CLASSNOTREG by default */
        if (ppv) wr32(ppv, 0);
        if (clsid && ppv && (rd32(clsid) == 0x88d96a05u || rd32(clsid) == 0xf5078f32u)) {
            /* MSXML DOMDocument-ish CLSIDs: hand a fake empty document so
             * the engine's XML config parse takes its "nothing there" path
             * instead of throwing on a missing class. */
            /* IXMLDOMDocument (kernel32-side dual interface), full 76-slot
             * vtable from mingw msxml.h so no call can run off the fake. */
            /* DWORD counts (VARIANTs by value are 4 dwords): load/loadXML
             * and the typed-value/transform methods take VARIANTs inline. */
            static const u8 argc_xmldoc[76] = {
                3,1,1,2,4,6,9,2,5,2,2,2,2,2,2,2,2,2,4,4,3,3,2,2,3,2,2,2,2,2,
                2,5,2,2,2,3,3,3,2,2,2,2,6,2,2,2,2,3,2,3,3,3,4,3,3,3,8,3,6,2,
                2,2,2,2,1,3,5,2,2,2,2,2,2,2,2,2};
            u32 vt = com_vtbl_new(76, argc_xmldoc);
            g_xmldoc_vt = vt;
            /* The DOM tree AWL walks decides whether the level's native
             * game logic builds its map/actors: with an empty doc AWL's
             * map comes up BLANK (scene renders, no character). Load the
             * real alchemy.xml and serve its parsed tree; fall back to
             * the empty-but-valid doc only if the file is missing. */
            u32 obj = guest_alloc(12);
            u32 node = guest_alloc(12);
            u32 list = guest_alloc(12);
            wr32(node, vt);
            wr32(node + 4, 2);
            wr32(node + 8, guest_str("root"));
            wr32(list, vt);
            wr32(list + 4, 3);
            wr32(list + 8, 0);
            g_xmllist = list;
            wr32(obj, vt);
            wr32(obj + 4, 1);
            wr32(obj + 8, node);
            wr32(ppv, obj);
            c->eax = 0;   /* S_OK */
            fprintf(stderr, "mad2-runtime: CoCreateInstance MSXML -> fake doc %08x\n", obj);
            pop_args(c, 20);
            return;
        }
        if (clsid && rd32(clsid) == 0x4590f811u) {
            /* CLSID_DirectInput8 {4590F811-1D3A-11D0-891F-00AA004B2E24}:
             * igDisplay creates a second DirectInput8 this way for gamepads. */
            u32 vt = com_vtbl_new(12, argc_dinput8);
            g_di8_vt = vt;
            u32 obj = guest_alloc(8);
            wr32(obj, vt);
            wr32(obj + 4, 1);
            if (ppv) wr32(ppv, obj);
            c->eax = 0;   /* S_OK */
            fprintf(stderr, "mad2-runtime: CoCreateInstance DirectInput8 -> %08x (vt %08x)\n", obj, vt);
            pop_args(c, 20);
            return;
        }
        if (clsid && rd32(clsid + 8) == 0x84b54fa4u && rd32(clsid + 12) == 0x35aab8a0u) {
            /* CLSID_DirectSound8 {3901CC3F-84B5-4FA4-BA35-AA8172B8A09B} */
            u32 vt = com_vtbl_new(12, argc_ds8); mad2_ds8_vt_note(vt);
            u32 obj = guest_alloc(8);
            wr32(obj, vt);
            wr32(obj + 4, 1);
            if (ppv) wr32(ppv, obj);
            c->eax = 0;   /* S_OK */
            fprintf(stderr, "mad2-runtime: CoCreateInstance DirectSound8 -> %08x (vt %08x)\n", obj, vt);
        }
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "CoTaskMemAlloc")) {
        u32 n = stack_arg(c, 0);
        c->eax = n ? guest_alloc(n) : guest_alloc(8);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CoTaskMemFree")) {
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "Direct3DCreate9")) {
#ifdef MAD2_NATIVE32
        c->eax = mad2_native_create9(stack_arg(c, 0));
        pop_args(c, 4);
        return;
#endif
        /* SDK version in, fake IDirect3D9 out. The engine will probe
         * caps and create a device; both are emulated until the 32-bit
         * DXVK pivot lands. */
        u32 vt = com_vtbl_new(17, argc_d3d9);
        u32 obj = guest_alloc(8);
        wr32(obj, vt);
        wr32(obj + 4, 1);
        g_d3d9_obj = obj;
        c->eax = obj;
        fprintf(stderr, "mad2-runtime: Direct3DCreate9 -> IDirect3D9 %08x (vt %08x)\n", obj, vt);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CoInitialize")) {
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CoUninitialize")) {
        c->eax = 0;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "CoCreateInstance")) {
        /* (rclsid, outer, ctx, riid, ppv): stdcall 5. igDisplay creates a
         * second DirectInput8 via CoCreateInstance for gamepad enumeration. */
        u32 rclsid = stack_arg(c, 0), ppv = stack_arg(c, 4);
        u32 cls0 = rclsid ? rd32(rclsid) : 0;
        if (cls0 == 0x4590f811u) {
            u32 vt = com_vtbl_new(12, argc_dinput8);
            g_di8_vt = vt;
            u32 obj = guest_alloc(8);
            wr32(obj, vt);
            wr32(obj + 4, 1);
            if (ppv) wr32(ppv, obj);
            c->eax = 0;
            fprintf(stderr, "mad2-runtime: CoCreateInstance DirectInput8 -> %08x (vt %08x)\n", obj, vt);
        } else {
            c->eax = 0x80040111u;   /* CLASS_E_CLASSNOTAVAILABLE */
            fprintf(stderr, "mad2-runtime: CoCreateInstance clsid=%08x -> unavailable\n", cls0);
        }
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "DirectInput8Create")) {
        if (getenv("MAD2_CREATE_KB")) mad2_create_keyboard_once();
        /* (hinst, ver, riid, **ppDI, outer): stdcall 5. A minimal COM:
         * an IDirectInput8 whose methods all succeed; CreateDevice hands
         * out an IDirectInputDevice8 in the same style. Input is inert
         * during bring-up (no real device data); the renderer is what
         * matters for the first screenshot. */
        u32 ppdi = stack_arg(c, 3);
        u32 vt = com_vtbl_new(12, argc_dinput8);
        g_di8_vt = vt;
        u32 obj = guest_alloc(8);
        wr32(obj, vt);                      /* lpvtbl */
        wr32(obj + 4, 1);                   /* refcount */
        if (ppdi) wr32(ppdi, obj);
        c->eax = 0;                         /* DI_OK */
        fprintf(stderr, "mad2-runtime: DirectInput8Create -> IDirectInput8 %08x (vt %08x)\n", obj, vt);
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "SetThreadIdealProcessor") || !strcasecmp(s->name, "SetThreadIdealProcessorEx")) {
        c->eax = 1;  /* "processor 1" */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "CreateThread")) {
        /* (sec, stackSize, startProc, param, flags, *tid): stdcall 6.
         * Spawn a real pthread with a fresh XCtx on a private guest stack. */
        u32 proc = stack_arg(c, 2), param = stack_arg(c, 3),
            ptid = stack_arg(c, 5);
        static volatile u32 thread_n;
        /* Atomic: two guest threads creating threads concurrently used to
         * share an idx (same guest stack AND a clobbered g_thr[] entry -
         * joins then returned WAIT_OBJECT_0 for the wrong thread). */
        u32 idx = __sync_add_and_fetch(&thread_n, 1);
        if (idx > MAD2_MAX_TH) {
            fprintf(stderr, "mad2-runtime: CreateThread slot EXHAUSTED "
                    "(idx=%u > %d); waits on this handle will report failure. "
                    "Raise MAD2_MAX_TH.\n", idx, MAD2_MAX_TH);
        }
        struct guest_thread_arg *a = calloc(1, sizeof *a);
        a->proc = proc;
        a->param = param;
        a->stack_base = STACK_TOP - 0x40000ull * idx - 0x1000;
        pthread_t t;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        /* Translated frames are fat and AWL's XML recursion is deep, but a
         * 32-bit process has only ~3 GB of address space shared with the
         * guest heap and DXVK: 16 MB per worker is the sweet spot. */
        pthread_attr_setstacksize(&attr, (size_t)16 * 1024 * 1024);
        int pr = pthread_create(&t, &attr, guest_thread_main, a);
        pthread_attr_destroy(&attr);
        if (pr != 0) {
            c->eax = 0;
        } else {
            u32 h = 0x70030000u + idx * 4;
            guest_thread_register(idx, t);
            if (ptid) wr32(ptid, idx + 100);
            c->eax = h;
            fprintf(stderr, "mad2-runtime: CreateThread(proc=%08x param=%08x) -> %08x\n",
                    proc, param, h);
        }
        pop_args(c, 24);
        return;
    }
    if (!strcasecmp(s->name, "DeleteFileA")) {  /* retail title: never delete host files */
        { u32 pa = stack_arg(c, 0); char nb[300]; u32 k = 0;
          while (k < sizeof nb - 1 && xrc_mem[pa + k]) { nb[k] = xrc_mem[pa + k]; k++; }
          nb[k] = 0;
          for (char *q = nb; *q; q++) if (*q == '\\') *q = '/';
          const char *bn = strrchr(nb, '/'); bn = bn ? bn + 1 : nb;
          if (!getenv("MAD2_NO_SAVE_REDIRECT") && !strncmp(bn, "save_game", 9)) {
              mad2_cv_note_delete(bn);
              mad2_lua_event_push("file_delete", nb);
              /* The title screen's "delete save": the engine's own path is garbage here (see CreateFileA), so act on the
               * save directory, and rename instead of unlinking so a mistaken delete is recoverable. */
              char sd[1024], from[1400], to[1500]; mad2_save_dir(sd, sizeof sd);
              snprintf(from, sizeof from, "%s/%s", sd, bn); snprintf(to, sizeof to, "%s.deleted_by_game", from);
              errno = 0;
              int ok = rename(from, to) == 0;
              int de = ok ? 0 : mad2_winerr(errno ? errno : ENOENT);
              fprintf(stderr, "mad2-save: DeleteFile %s -> %s (kept as .deleted_by_game)\n", bn, ok ? "ok" : "no such file");
              g_tl_last_error = (u32)de; c->eax = ok ? 1 : 0; pop_args(c, 4); return; }
          fprintf(stderr, "mad2-runtime: DeleteFileA(\"%s\") stubbed (not deleted)\n", nb); }
        g_tl_last_error = 2; /* ERROR_FILE_NOT_FOUND */
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "SetPriorityClass")) {  /* title screen path */
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetPriorityClass")) {
        c->eax = 0x20; /* NORMAL_PRIORITY_CLASS */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "SetThreadPriority") || !strcasecmp(s->name, "SetThreadAffinityMask")) {
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
#ifdef MAD2_NATIVE32
    if (!strcasecmp(s->name, "CreateSemaphoreA") || !strcasecmp(s->name, "CreateSemaphoreW")) {
        c->eax = mad2_semaphore_create(stack_arg(c, 1), stack_arg(c, 2));
        if (getenv("MAD2_TRACE_WAIT")) {
            char nb[80]; nb[0] = 0;
            u32 np = stack_arg(c, 3);
            if (np > 0x10000u && np < 0xf0000000u)
                for (int k = 0; k < 79 && rd8(np + k); k++) nb[k] = (char)rd8(np + k), nb[k + 1] = 0;
            fprintf(stderr, "mad2-sem: create tesp=%08x h=%08x init=%u max=%u name='%s'\n",
                    c->esp, c->eax, stack_arg(c, 1), stack_arg(c, 2), nb);
        }
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "CreateEventA") || !strcasecmp(s->name, "CreateEventW")) {
        c->eax = mad2_event_create(stack_arg(c, 1), stack_arg(c, 2));
        if (getenv("MAD2_TRACE_WAIT")) {
            char nb[80]; nb[0] = 0;
            u32 np = stack_arg(c, 3);
            if (np > 0x10000u && np < 0xf0000000u)
                for (int k = 0; k < 79 && rd8(np + k); k++) nb[k] = (char)rd8(np + k), nb[k + 1] = 0;
            fprintf(stderr, "mad2-sem: create-event tesp=%08x h=%08x manual=%u init=%u name='%s'\n",
                    c->esp, c->eax, stack_arg(c, 1), stack_arg(c, 2), nb);
        }
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "CreateMutexA") || !strcasecmp(s->name, "CreateMutexW")) {
        c->eax = mad2_mutex_create();
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "ReleaseMutex")) {
        u32 h = stack_arg(c, 0);
        c->eax = mad2_event_set(h, 1);
        if (mad2_sync_log_on())
            fprintf(stderr, "mad2-sync: ReleaseMutex h=%08x ok=%u\n", h, c->eax);
        pop_args(c, 4);
        return;
    }
#endif
    if (!strcasecmp(s->name, "CreateSemaphoreA") || !strcasecmp(s->name, "CreateSemaphoreW") ||
        !strcasecmp(s->name, "CreateEventA") || !strcasecmp(s->name, "CreateEventW") ||
        !strcasecmp(s->name, "CreateMutexA") || !strcasecmp(s->name, "CreateMutexW")) {
        c->eax = 0x00020000u + (tls_next++ & 0xfff);
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "WaitForSingleObject")) {
        u32 h = stack_arg(c, 0), ms = stack_arg(c, 1);
        if (getenv("MAD2_TRACE_WAIT"))
            fprintf(stderr, "mad2-wait: tesp=%08x h=%08x ms=%08x eip=%08x\n",
                    c->esp, h, ms, g_cur_guest_eip);
        int ti = guest_thread_of(h);
        if (ti) {
            /* a guest thread handle: block until it exits (bring-up: the
             * engine's loader/audio threads must complete their startup) */
            void *rv;
            if (getenv("MAD2_TRACE_WAIT"))
                fprintf(stderr, "mad2-wait: tesp=%08x joining guest thread idx=%d\n", c->esp, ti);
            if (!g_thr[ti]) {
                fprintf(stderr, "mad2-runtime: WaitForSingleObject on unregistered "
                        "thread handle %08x (idx=%d) -> WAIT_FAILED\n", h, ti);
                c->eax = 0xffffffffu;   /* WAIT_FAILED: never claim completion */
            } else {
                /* Joining BLOCKS: the guest GIL must drop here or the joined
                 * thread can never run to completion (the hang samples named
                 * this exact deadlock: main in pthread_join holding the GIL
                 * while every worker waits on the GIL). */
                mad2_gil_release();
                int jrc = pthread_join(g_thr[ti], &rv);
                mad2_gil_acquire();
                if (jrc != 0) {
                    /* The old code returned WAIT_OBJECT_0 unconditionally, so
                     * a failed join (bad slot, already joined) told the engine
                     * a still-running thread had finished - a silent handshake
                     * race. Report failure honestly. */
                    fprintf(stderr, "mad2-runtime: pthread_join(idx=%d h=%08x) FAILED rc=%d "
                            "-> WAIT_FAILED (thread may still be running)\n", ti, h, jrc);
                    c->eax = 0xffffffffu;
                } else {
                    c->eax = 0;  /* WAIT_OBJECT_0 */
                }
            }
        } else {
#ifdef MAD2_NATIVE32
            c->eax = mad2_sync_wait(h, ms);
            if (c->eax == 258u && getenv("MAD2_WAIT_RA")) {
                static u32 wh[8]; static unsigned wn[8], nwh;
                unsigned k = 0; for (; k < nwh; k++) if (wh[k] == h) break;
                if (k == nwh && nwh < 8) wh[nwh++] = h;
                if (k < 8 && wn[k]++ < 3) {
                    fprintf(stderr, "mad2-waitra: h=%08x ms=%u ra=%08x esp=%08x\n", h, ms, rd32(c->esp), c->esp);
                    if (wn[k] == 1) {
                        fprintf(stderr, "mad2-waitstack h=%08x:", h);
                        for (u32 q = 0; q < 96; q++) fprintf(stderr, " %08x", rd32(c->esp + 4 * q));
                        fprintf(stderr, "\n");
                    }
                }
            }
#else
            c->eax = 0;  /* already signaled / no real sync objects yet */
#endif
            if (getenv("MAD2_TRACE_WAIT_RET")) {
                static unsigned long long wait_logged;
                static time_t gate_after = -1;
                if (gate_after < 0) {
                    const char *g = getenv("MAD2_WAIT_GATE");
                    gate_after = g ? (time_t)atol(g) : 0;
                }
                struct timespec _ts; clock_gettime(CLOCK_MONOTONIC, &_ts);
                int gated = gate_after && _ts.tv_sec < (time_t)start_monotonic + gate_after;
                if ((wait_logged++ < 200 || (c->eax == 258u)) && !gated)
                    fprintf(stderr, "mad2-waitret: t=%ld.%03ld th=%lu h=%08x ms=%08x -> %u eip=%08x\n",
                            _ts.tv_sec, _ts.tv_nsec / 1000000,
                            (unsigned long)pthread_self(), h, ms, c->eax,
                            g_cur_guest_eip);
            }
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "ReleaseSemaphore")) {
        /* (hSemaphore, lReleaseCount, lpPreviousCount): stdcall 3 args */
#ifdef MAD2_NATIVE32
        u32 previous = 0;
        c->eax = mad2_semaphore_release(stack_arg(c, 0), stack_arg(c, 1), &previous);
        if (getenv("MAD2_TRACE_WAIT"))
            fprintf(stderr, "mad2-sem: release tesp=%08x h=%08x count=%u ok=%u\n",
                    c->esp, stack_arg(c, 0), stack_arg(c, 1), c->eax);
        if (c->eax && stack_arg(c, 2)) wr32(stack_arg(c, 2), previous);
#else
        c->eax = 1;
#endif
        pop_args(c, 12);
        return;
    }
#ifdef MAD2_NATIVE32
    if (!strcasecmp(s->name, "SetEvent") || !strcasecmp(s->name, "ResetEvent")) {
        c->eax = mad2_event_set(stack_arg(c, 0), !strcasecmp(s->name, "SetEvent"));
        if (getenv("MAD2_EVENT_RA")) {
            static unsigned evn;
            if (evn++ < 60)
                fprintf(stderr, "mad2-evra: %s h=%08x ra=%08x tid=%lu\n", s->name, stack_arg(c, 0), rd32(c->esp), (unsigned long)pthread_self());
        }
        if (getenv("MAD2_TRACE_WAIT")) {
            struct timespec _ts; clock_gettime(CLOCK_MONOTONIC, &_ts);
            fprintf(stderr, "mad2-sem: t=%ld.%03ld %s h=%08x ok=%u\n",
                    _ts.tv_sec, _ts.tv_nsec / 1000000, s->name, stack_arg(c, 0), c->eax);
        }
        if (0)
            fprintf(stderr, "mad2-sem: %s tesp=%08x h=%08x ok=%u\n",
                    s->name, c->esp, stack_arg(c, 0), c->eax);
        pop_args(c, 4);
        return;
    }
#endif
    if (!strcasecmp(s->name, "CloseHandle") && !getenv("MAD2_FH_NOCLOSE")) {
        /* Release the file slot. The table was 64 entries and CloseHandle was a
         * no-op, so bigger levels (which open the .arc once per resource) ran out,
         * CreateFile failed, and igFileContext::open dereferenced null. */
        u32 h = stack_arg(c, 0);
        if (h >= 0x70020000u && (h - 0x70020000u) / 4 < MAD2_MAX_FH && ((h - 0x70020000u) & 3u) == 0) {
            u32 idx = (h - 0x70020000u) / 4;
            if (g_fh[idx]) {
                FILE *cf = g_fh[idx];
                int atomic = g_fh_atomic_tmp[idx][0] != 0, ok = 1, aerr = 0;
                if (atomic) {
                    errno = 0; if (fflush(cf) != 0) { ok = 0; aerr = errno; }
                    if (ok) { int fd = fileno(cf); errno = 0; if (fd >= 0 && fsync(fd) != 0) { ok = 0; aerr = errno; } }
                    errno = 0; if (fclose(cf) != 0) { ok = 0; if (!aerr) aerr = errno; }
                    g_fh[idx] = NULL;
                    if (ok) {
#ifdef _WIN32
                        if (!mad2_win_move_replace_u8(g_fh_atomic_tmp[idx], g_fh_atomic_final[idx])) {
                            ok = 0; g_tl_last_error = (u32)GetLastError();
                        }
#else
                        errno = 0;
                        if (rename(g_fh_atomic_tmp[idx], g_fh_atomic_final[idx]) != 0) {
                            ok = 0; g_tl_last_error = mad2_winerr(errno ? errno : EIO);
                        }
#endif
                    } else g_tl_last_error = mad2_winerr(aerr ? aerr : EIO);
                    if (!ok) {
                        remove(g_fh_atomic_tmp[idx]);
                        fprintf(stderr, "mad2-save: atomic save %s FAILED (error %u); old file kept\n",
                                g_fh_atomic_final[idx], g_tl_last_error);
                    } else {
                        mad2_savefix_init();
                        if (mad2_sv.trace) fprintf(stderr, "mad2-save: atomic %s -> %s\n", g_fh_atomic_tmp[idx], g_fh_atomic_final[idx]);
                    }
                    g_fh_atomic_tmp[idx][0] = 0;
                } else fclose(cf);
                if (mad2_save_open == (int)idx + 1) mad2_save_open = 0;
                mad2_pk_close(g_pk[idx]); g_pk[idx] = NULL;
                g_fh_name[idx][0] = 0;
                fh_stream_flag[idx] = 0; fh_stream_done[idx] = 0; fh_stream_size[idx] = 0; fh_stream_pct[idx] = 0;
                __atomic_store_n(&g_fh[idx], NULL, __ATOMIC_RELEASE);   /* last: another thread may claim the slot now */
                c->eax = ok ? 1 : 0;
                pop_args(c, 4);
                return;
            }
        }
    }
    if (!strcasecmp(s->name, "SetEvent") || !strcasecmp(s->name, "ResetEvent") ||
        !strcasecmp(s->name, "CloseHandle")) {
        if (!strcasecmp(s->name, "CloseHandle") && getenv("MAD2_TRACE_FDS"))
            fprintf(stderr, "mad2-fds: CloseHandle h=%08x (no-op; host FILE* kept) ra=%08x\n",
                    stack_arg(c, 0), rd32(c->esp));
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetEnvironmentStringsW")) {
        /* MSVC's __crtGetEnvironmentStringsA returns NULL for an EMPTY
         * block (it sizes by walking strings; zero strings -> bail), which
         * real Windows never produces. Return one real variable. */
        static const char env[] = "PATH=C:\\";
        u32 p = guest_str("");
        u32 k = 0;
        for (const char *s = env; *s; s++, k += 2) {
            wr16(p + k, (u16)(u8)*s);
        }
        wr16(p + k, 0);       /* terminate "PATH=C:\" */
        wr16(p + k + 2, 0);   /* empty string = block terminator */
        c->eax = p;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetEnvironmentStringsA")) {
        c->eax = guest_str("");
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "FreeEnvironmentStringsA") || !strcasecmp(s->name, "FreeEnvironmentStringsW")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetCommandLineW")) {
        c->eax = guest_str("Mad2.exe");
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetModuleFileNameA") || !strcasecmp(s->name, "GetModuleFileNameW")) {
        u32 h = stack_arg(c, 0), buf = stack_arg(c, 1), n = stack_arg(c, 2);
        int wide = !strcasecmp(s->name, "GetModuleFileNameW");
        Module *m = h ? module_for(h) : NULL;
        const char *name = m ? m->name : host_dll_name(h);
        if (!name) name = "Mad2.exe";
        const char *dir = getenv("MAD2_GAME_DIR");
        if (!dir) dir = ".";
        char path[768];
        snprintf(path, sizeof path, "%s/%s", dir, name);
        /* Guest code splits Windows backslashes; the file boundary converts
         * them back to Linux paths. No drive letter or Wine dependency. */
        for (char *p = path; *p; ++p) if (*p == '/') *p = '\\';
        size_t len = strlen(path);
        c->eax = 0;
        if (buf && n) {
            u32 copy = len < n ? (u32)len : n - 1;
            for (u32 i = 0; i <= copy; ++i) {
                u32 ch = i < copy ? (u8)path[i] : 0;
                if (wide) wr16(buf + 2 * i, ch);
                else xrc_mem[buf + i] = (u8)ch;
            }
            c->eax = len < n ? (u32)len : n;
        }
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "WideCharToMultiByte")) {
        u32 w = stack_arg(c, 2), wl = stack_arg(c, 3), m = stack_arg(c, 4), ml = stack_arg(c, 5);
        int term = (wl == 0xffffffffu);  /* NUL-terminated input: Windows counts the terminator */
        u32 n = 0;
        if (w) {
            for (u32 i = 0; term || i < wl; i++) {
                u32 ch = xrc_mem[w + i * 2] | ((u32)xrc_mem[w + i * 2 + 1] << 8);
                if (!ch) break;
                if (m && (!ml || n < ml)) xrc_mem[m + n] = ch < 128 ? (u8)ch : '?';
                n++;
            }
            if (m && (!ml || n < ml)) xrc_mem[m + n] = 0;
            if (term) n++;  /* include the terminating NUL in the return */
        }
        c->eax = n;
        pop_args(c, 32);
        return;
    }
    if (!strcasecmp(s->name, "MultiByteToWideChar")) {
        u32 m = stack_arg(c, 2), ml = stack_arg(c, 3), w = stack_arg(c, 4), wl = stack_arg(c, 5);
        int term = (ml == 0xffffffffu);  /* NUL-terminated input: Windows counts the terminator */
        u32 n = 0;
        if (m) {
            for (u32 i = 0; term || i < ml; i++) {
                u8 ch = xrc_mem[m + i];
                if (!ch) break;
                if (w && (!wl || n < wl)) {
                    xrc_mem[w + n * 2] = ch;
                    xrc_mem[w + n * 2 + 1] = 0;
                }
                n++;
            }
            if (w && (!wl || n < wl)) {
                xrc_mem[w + n * 2] = 0;
                xrc_mem[w + n * 2 + 1] = 0;
            }
            if (term) n++;  /* include the terminating NUL in the return */
        }
        c->eax = n;
        pop_args(c, 24);
        return;
    }
    if (!strcasecmp(s->name, "GetStdHandle")) {
        u32 n = stack_arg(c, 0);
        c->eax = (n == 0xfffffff6u || n == 0xfffffff5u || n == 0xfffffff4u) ? n : 0xfffffff4u;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "WriteFile") && mad2_fh(stack_arg(c, 0))) {
        /* (hFile, buf, n, &written, overlapped): a real file handle from CreateFileA: write to the host file. */
        FILE *wf = mad2_fh(stack_arg(c, 0)); u32 b = stack_arg(c, 1), n = stack_arg(c, 2), done = stack_arg(c, 3), ovl = stack_arg(c, 4);
        size_t w = 0; int werr = 0;
        errno = 0;
        if (b && n) {
            w = fwrite(xrc_mem + b, 1, n, wf);
            if (w != n) werr = (int)mad2_winerr(errno ? errno : EIO);
            else if (fflush(wf) != 0) werr = (int)mad2_winerr(errno ? errno : EIO);
        }
        { u32 k = (stack_arg(c, 0) - 0x70020000u) / 4; if (k < MAD2_MAX_FH && strstr(g_fh_name[k], "save_game")) mad2_save_open = (int)k + 1; }      /* until it is closed: native_close.h */
        if (n && w == n && !werr) mad2_cv_note_write(xrc_mem + b, n);
        if (ovl) { wr32(ovl + 0, (u32)werr); wr32(ovl + 4, (u32)w); }
        if (done) wr32(done, (u32)w);
        if (werr) {
            g_tl_last_error = (u32)werr;
            c->eax = 0;
            { static unsigned nl; if (nl++ < 12) fprintf(stderr, "mad2-save: WriteFile h=%08x %u bytes FAILED error=%d\n", stack_arg(c, 0), n, werr); }
            pop_args(c, 20);
            return;
        }
        if (ovl && getenv("MAD2_OVL_PENDING")) {
            u32 hev = rd32(ovl + 16);
            if (hev) mad2_event_set(hev, 1);
            g_tl_last_error = 997;   /* ERROR_IO_PENDING */
            c->eax = 0;
            pop_args(c, 20);
            return;
        }
        c->eax = 1;
        { static unsigned nl; if (nl++ < 12) fprintf(stderr, "mad2-save: WriteFile h=%08x %u bytes -> %zu\n", stack_arg(c, 0), n, w); }
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "WriteFile") || !strcasecmp(s->name, "ReadFile")) {
        if (!strcasecmp(s->name, "WriteFile")) {
            u32 b = stack_arg(c, 1), n = stack_arg(c, 2);
            u32 done = stack_arg(c, 4);
            if (b && n <= 0x10000) {
                /* Real output for console/unknown handles: the MSVC CRT's
                 * io layer aborts (R600x-family, silent exit 255) when its
                 * own _write reports failure; writing the bytes to the host
                 * stderr and reporting the true count keeps it alive and
                 * makes any later CRT fatal message visible. */
                fwrite(xrc_mem + b, 1, n, stderr);
                fflush(stderr);
                if (done) wr32(done, n);
                c->eax = 1;
                pop_args(c, 20);
                return;
            }
        }
        u32 done = stack_arg(c, 4);
        if (done) wr32(done, 0);
        c->eax = 1;
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "GetFileType")) {
        c->eax = 2;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetACP")) {
        c->eax = 1252;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "SetHandleCount")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetStartupInfoA") || !strcasecmp(s->name, "GetStartupInfoW")) {
        u32 p = stack_arg(c, 0);
        if (p) memset(xrc_mem + p, 0, 68);
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "IsValidCodePage") || !strcasecmp(s->name, "IsValidLocale")) {
        c->eax = 1;
        pop_args(c, strcasecmp(s->name, "IsValidLocale") ? 4 : 8);
        return;
    }
    if (!strcasecmp(s->name, "GetCPInfo")) {
        u32 p = stack_arg(c, 1);
        if (p) {
            memset(xrc_mem + p, 0, 20);
            xrc_mem[p] = 1;       /* MaxCharSize */
            xrc_mem[p + 2] = '?'; /* DefaultChar */
        }
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetOEMCP")) {
        c->eax = 437;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetSystemDefaultLCID") || !strcasecmp(s->name, "GetUserDefaultLCID")) {
        c->eax = 0x0409;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetStringTypeW") || !strcasecmp(s->name, "GetStringTypeA")) {
        int a = !strcasecmp(s->name, "GetStringTypeA");
        u32 cch = stack_arg(c, a ? 2 : 2);
        u32 out = stack_arg(c, a ? 4 : 3);
        if (out) memset(xrc_mem + out, 0, cch * 2 + 2);
        c->eax = 1;
        pop_args(c, a ? 20 : 16);
        return;
    }
    if (!strcasecmp(s->name, "LCMapStringW") || !strcasecmp(s->name, "LCMapStringA")) {
        int a = !strcasecmp(s->name, "LCMapStringA");
        u32 src = stack_arg(c, a ? 2 : 2), cch = stack_arg(c, a ? 3 : 3);
        u32 dst = stack_arg(c, a ? 4 : 4), cchd = stack_arg(c, a ? 5 : 5);
        u32 n = cch < cchd ? cch : cchd;
        if (dst && src) memcpy(xrc_mem + dst, xrc_mem + src, a ? n : n * 2);
        c->eax = n;
        pop_args(c, a ? 24 : 24);
        return;
    }
    if (!strcasecmp(s->name, "GetLocaleInfoA") || !strcasecmp(s->name, "GetLocaleInfoW")) {
        u32 buf = stack_arg(c, 2), cch = stack_arg(c, 3);
        if (buf && cch) {
            xrc_mem[buf] = '1';
            if (cch > 1) xrc_mem[buf + 1] = 0;
        }
        c->eax = 1;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "_malloc_crt") || !strcasecmp(s->name, "malloc") ||
        !strcasecmp(s->name, "_calloc_crt") || !strcasecmp(s->name, "calloc")) {
        int is_malloc = !strcasecmp(s->name, "_malloc_crt");
        int is_calloc = !strcasecmp(s->name, "calloc");
        if (!is_malloc && !is_calloc) {
            u32 n = stack_arg(c, 0);
            c->eax = guest_try_alloc(n);
            pop_args(c, 4);
            return;
        }
        u32 n = is_malloc ? stack_arg(c, 0) : stack_arg(c, 0) * stack_arg(c, 1);
        c->eax = guest_try_alloc(n);
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "_free_crt") || !strcasecmp(s->name, "free") ||
        !strcasecmp(s->name, "_realloc_crt") || !strcasecmp(s->name, "realloc")) {
        if (!strcasecmp(s->name, "_realloc_crt") || !strcasecmp(s->name, "realloc")) {
            c->eax = guest_realloc(stack_arg(c, 0), stack_arg(c, 1), 0);
            pop_args(c, 8);
        } else {
            guest_free(stack_arg(c, 0));
            c->eax = 0;
            pop_args(c, 4);
        }
        return;
    }
    if (!strcasecmp(s->name, "DisableThreadLibraryCalls")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "LoadLibraryA") || !strcasecmp(s->name, "LoadLibraryW") ||
        !strcasecmp(s->name, "LoadLibraryExA") || !strcasecmp(s->name, "LoadLibraryExW")) {
        u32 p = stack_arg(c, 0);
        Module *m = p ? module_by_name(gstr(p)) : NULL;
        c->eax = m ? m->base : (p ? host_dll_handle(gstr(p)) : 0);
        if (!m && !c->eax) fprintf(stderr, "mad2-runtime: LoadLibrary failed for %s\n", p ? gstr(p) : "(null)");
        pop_args(c, (!strcasecmp(s->name, "LoadLibraryExA") || !strcasecmp(s->name, "LoadLibraryExW")) ? 12 : 4);
        return;
    }
    if (!strcasecmp(s->name, "FreeLibrary")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "EncodePointer") || !strcasecmp(s->name, "DecodePointer")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetProcessWindowStation") || !strcasecmp(s->name, "GetThreadDesktop")) {
        c->eax = 1;
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "GetUserObjectInformationA") || !strcasecmp(s->name, "GetUserObjectInformationW")) {
        u32 out = stack_arg(c, 2), lenp = stack_arg(c, 3);
        if (out) memset(xrc_mem + out, 0, stack_arg(c, 1));
        if (lenp) wr32(lenp, 0);
        c->eax = 1;
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "MessageBoxA")) {
        u32 text = stack_arg(c, 1), cap = stack_arg(c, 2);
        fprintf(stderr, "mad2-runtime: MessageBoxA: [%s] %s\n",
                cap ? gstr(cap) : "", text ? gstr(text) : "");
        c->eax = 1;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "MessageBoxW")) {
        fprintf(stderr, "mad2-runtime: MessageBoxW (wide)\n");
        c->eax = 1;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "GetSystemInfo")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            memset(xrc_mem + p, 0, 36);
            wr16(p + 0, 0);            /* PROCESSOR_ARCHITECTURE_INTEL */
            wr32(p + 4, 4096);          /* dwPageSize */
            wr32(p + 8, 0x10000u);      /* lpMinimumApplicationAddress */
            wr32(p + 12, 0x7ffeffffu);  /* lpMaximumApplicationAddress */
            {
                unsigned ncpu = getenv("MAD2_NCPU") ? (unsigned)atoi(getenv("MAD2_NCPU")) : 1u;
                if (ncpu < 1) ncpu = 1;
                if (ncpu > 32) ncpu = 32;
                wr32(p + 16, ncpu >= 32 ? 0xffffffffu : ((1u << ncpu) - 1u));  /* dwActiveProcessorMask */
                wr32(p + 20, ncpu);         /* dwNumberOfProcessors */
            }
            wr32(p + 24, 586u);         /* dwProcessorType: Pentium */
            wr32(p + 28, 0x10000u);     /* dwAllocationGranularity */
            wr16(p + 32, 6);            /* wProcessorLevel */
            wr16(p + 34, 0);            /* wProcessorRevision */
        }
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "IsBadStringPtrA") || !strcasecmp(s->name, "IsBadStringPtrW") ||
        !strcasecmp(s->name, "IsBadReadPtr") || !strcasecmp(s->name, "IsBadWritePtr")) {
        /* guest memory is one flat arena; every pointer the CRT passes is
         * either a mapped guest address or a runtime stub. Call it good. */
        c->eax = 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "IsBadCodePtr")) {
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "NtQuerySystemTime")) {
        u32 p = stack_arg(c, 0);
        if (p) {
            u64 t = (u64)time(NULL) * 10000000ull + 116444736000000000ull;
            wr32(p, (u32)t);
            wr32(p + 4, (u32)(t >> 32));
        }
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "PeekMessageA") || !strcasecmp(s->name, "PeekMessageW")) {
        /* Keep SDL's event queue drained so the X11 window stays healthy;
         * the guest sees "no message pending" and proceeds with its frame. */
        static unsigned peek_count;
        if ((++peek_count % 240) == 0)
            fprintf(stderr, "mad2-dbg: launcher state=%u frame=%u\n",
                    rd32(0x40a020u), peek_count);
#ifdef MAD2_NATIVE32
        if (mad2_native_window && mad2_sdl_pump) {
            /* ONE serialized SDL service per few ms, on the same lock as
             * Present's pump and title updates: pumping from arbitrary guest
             * threads raced the DXVK presenter on SDL's shared non-blocking
             * XCB socket and corrupted the request stream (XIO 11/14 = the
             * "X connection broken" deaths). */
            static unsigned long long svc_last;
            unsigned long long now = mad2_sync_now_ms();
            mad2_sdl_lock();
            if (now - svc_last >= 4) {
                svc_last = now;
                mad2_mouse_apply_capture(); double wh = wh_in();
                mad2_sdl_pump();
                bool (*poll)(void *) = dlsym(mad2_native_sdl, "SDL_PollEvent");
                unsigned char ev[128];
                if (poll) while (poll(ev)) mad2_close_event(ev);
                wh_out(WH_EVENTS, wh);
            }
            mad2_sdl_unlock();
            /* One shared keyboard snapshot drives menus, DirectInput and the
             * pad mapping; transitions are queued and drained at a safe
             * import boundary. (X keymap sampling: no SDL involved.) */
            mad2_pump_keys(c->esp - 0x4000u);
        }
        /* Window messages reach the engine's window proc only from inside igWin32Window's pump (2a009720), as on Windows. It sets the manager,
         * window and mouse objects the proc uses (2a03a498/49c/4a0) before the loop and clears them after it: delivered from any import on any
         * thread, a mouse move could find them cleared halfway (null write at 2a00bac7, a crash when the mouse moved while a level loaded). */
        if (rd32(c->esp) - 0x2a009720u < 0x110u && pthread_equal(pthread_self(), g_guest_main_tid)) {
            g_pump_seen = 1;
            if (g_keyq_head != g_keyq_tail) mad2_keyq_drain(c->esp - 0x4000u);
            if (g_bootq_head != g_bootq_tail) mad2_bootq_drain(c->esp - 0x4000u);
        }
#endif
        c->eax = 0;
        pop_args(c, 20);
        return;
    }
    if (!strcasecmp(s->name, "GetMessageA") || !strcasecmp(s->name, "GetMessageW")) {
        c->eax = 0;   /* 0 = WM_QUIT: the pump loop terminates cleanly */
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "TranslateMessage") || !strcasecmp(s->name, "DispatchMessageA") ||
        !strcasecmp(s->name, "DispatchMessageW")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "PostQuitMessage")) {
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "VerifyConsoleIoHandle")) {
        c->eax = 0;   /* no console attached to the native process */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "GetConsoleMode") || !strcasecmp(s->name, "SetConsoleMode")) {
        c->eax = 0;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "SetConsoleCtrlHandler")) {
        c->eax = 1;  /* "registered"; the runtime never sends console events */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "IsProcessorFeaturePresent")) {
        c->eax = 1;  /* the host is x86-64: SSE/SSE2/CX16 etc. all present */
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "LocaleNameToLCID")) {
        c->eax = 0x0409u;  /* en-US (matches GetUserDefaultLocaleName) */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "LCIDToLocaleName")) {
        u32 buf = stack_arg(c, 1), cch = stack_arg(c, 2);
        static const char loc[] = "en-US";
        u32 len = sizeof loc - 1;
        if (buf && cch > len) {
            for (u32 k = 0; k <= len; k++)
                wr16(buf + 2 * k, (u16)loc[k]);
            c->eax = len + 1;
        } else c->eax = 0;
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "GetLocaleInfoW") || !strcasecmp(s->name, "GetLocaleInfoA")) {
        /* not implemented: return failure; Wine's create_locinfo falls back
         * to "C"-locale defaults, which the log shows it accepts. */
        c->eax = 0;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "GetUserDefaultLocaleName") ||
        !strcasecmp(s->name, "GetSystemDefaultLocaleName")) {
        /* "en-US" as UTF-16, stdcall(wbuf, cch); returns the length. */
        u32 buf = stack_arg(c, 0), cch = stack_arg(c, 1);
        static const char loc[] = "en-US";
        u32 len = sizeof loc - 1;
        if (buf && cch > len) {
            for (u32 k = 0; k <= len; k++)
                wr16(buf + 2 * k, (u16)loc[k]);  /* includes the NUL */
            c->eax = len;
        } else {
            c->eax = 0;
        }
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetUserDefaultUILanguage") ||
        !strcasecmp(s->name, "GetSystemDefaultUILanguage") ||
        !strcasecmp(s->name, "GetUserDefaultLangID") ||
        !strcasecmp(s->name, "GetSystemDefaultLangID")) {
        c->eax = 0x0409u;  /* LANGID en-US */
        pop_args(c, 0);
        return;
    }
    if (!strcasecmp(s->name, "IsValidCodePage")) {
        u32 cp = stack_arg(c, 0);
        c->eax = (cp == 0 || cp == 1252 || cp == 20127 || cp == 437 || cp == 65001) ? 1 : 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "CorExitProcess")) {
        fprintf(stderr, "mad2-runtime: ignoring CorExitProcess (continuing)\n");
        c->eax = 0;
        pop_args(c, 4);
        return;
    }
    /* Wine debug-log plumbing (Wine's msvcr80 has WARN/TRACE paths compiled
     * in; __wine_dbg_header gates output, __wine_dbg_output prints it).
     * Shown with MAD2_VERBOSE=1. */
    if (!strcasecmp(s->name, "__wine_dbg_header")) {
        u32 channel = stack_arg(c, 1), func = stack_arg(c, 2);
        if (MAD2_VERBOSE) fprintf(stderr, "wine-dbg(%u,%s): ", stack_arg(c, 0),
                channel ? gstr(channel + 4) : "?");  /* name[] at +4 of __wine_debug_channel */
        if (func && MAD2_VERBOSE) fprintf(stderr, "%s ", gstr(func));
        c->eax = func;
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "__wine_dbg_output") || !strcasecmp(s->name, "__wine_dbg_printf")) {
        u32 s1 = stack_arg(c, 0);
        const char *t = s1 ? gstr(s1) : "";
        if (MAD2_VERBOSE) fprintf(stderr, "%s", t);
        c->eax = (u32)strlen(t);
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "__wine_dbg_vlog") || !strcasecmp(s->name, "__wine_dbg_strdup")) {
        c->eax = stack_arg(c, 0);
        pop_args(c, 0);   /* cdecl */
        return;
    }
    if (!strcasecmp(s->name, "FlsAlloc")) {
        c->eax = fls_next < 64 ? fls_next++ : 0xffffffffu;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "FlsFree")) {
        c->eax = 1;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "FlsSetValue")) {
        u32 i = stack_arg(c, 0), v = stack_arg(c, 1);
        if (i < 64) fls_values[i] = v;
        c->eax = 1;
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "FlsGetValue")) {
        /* Honest semantics: stored value or NULL. The CRT allocates its own
         * _ptd on NULL; do not fabricate one (see TlsGetValue). */
        u32 i = stack_arg(c, 0);
        c->eax = i < 64 ? fls_values[i] : 0;
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "DefWindowProcA") || !strcasecmp(s->name, "DefWindowProcW")) {
        c->eax = 0;   /* default processing for the lifecycle messages we send */
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "D3DXCheckTextureRequirements")) {
        /* (dev, *w, *h, *mips, usage, format, pool): report the caller's own
         * dimensions as acceptable instead of failing texture creation. The
         * device accepts the formats the engine uses (see CheckDeviceFormat
         * above), so this is a size/count query, not a capability decision. */
        u32 pw = stack_arg(c, 1), ph = stack_arg(c, 2), pm = stack_arg(c, 3);
        if (pw && !rd32(pw)) wr32(pw, 1024);
        if (ph && !rd32(ph)) wr32(ph, 1024);
        if (pm) wr32(pm, 1);
        c->eax = 0;   /* D3D_OK */
        pop_args(c, 28);
        return;
    }
    if (!strcasecmp(s->name, "D3DXCreateTexture")) {
        /* stdcall 8 args; the native bridge performs the real device call. */
        if (mad2_native_d3dx_create_texture(c)) { pop_args(c, 32); return; }
    }
    if (!strcasecmp(s->name, "D3DXLoadSurfaceFromMemory")) {
        fprintf(stderr, "mad2-native-d3d: LSFM enter surf=%08x\n", stack_arg(c, 0));
        /* stdcall 10 args; the native bridge locks the DXVK surface and copies
         * the source pixels. */
        if (mad2_native_load_surface(c)) { pop_args(c, 40); return; }
    }
    if (!strcasecmp(s->name, "D3DXGetShaderConstantTable")) {
        if (getenv("MAD2_TRACE_SHADER")) {
            static unsigned traced;
            unsigned n = __atomic_fetch_add(&traced, 1, __ATOMIC_RELAXED);
            u32 p = stack_arg(c, 0);
            if (n < 12 && p && (p & 0xfffu) <= 0xfe0u) {
                fprintf(stderr, "[DEBUG-waterhole-shader] return=%08x p=%08x words=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",
                        rd32(c->esp), p, rd32(p), rd32(p+4), rd32(p+8), rd32(p+12), rd32(p+16), rd32(p+20), rd32(p+24), rd32(p+28));
                fprintf(stderr, "[DEBUG-waterhole-shader-frame] return=%08x caller=%08x saved_ptr=%08x byte_count=%u pointer_match=%u\n",
                        rd32(c->esp), rd32(c->esp+0x38), rd32(c->esp+0x3c), rd32(c->esp+0x40), rd32(c->esp+0x3c)==p);
#ifdef MAD2_NATIVE32
                if (getenv("MAD2_DUMP_FULL_SHADER") && n < 2 && rd32(c->esp+0x3c)==p) {
                    u32 ra = rd32(c->esp), caller = rd32(c->esp+0x38), len = rd32(c->esp+0x40);
                    const char *path = ra==0x22061270u && caller==0x2801b41eu ? "reports/waterhole-runtime-vertex.bin" :
                                       ra==0x22061630u && caller==0x28018eeeu ? "reports/waterhole-runtime-pixel.bin" : NULL;
                    unsigned char copy[4096];
                    if (path && len && len <= sizeof copy) {
                        ngc_result copied = ngc_read((uintptr_t)xrc_mem, p, copy, len);
                        if (copied.status == NGC_OK) {
                            FILE *f = fopen(path, "wb");
                            if (f) { size_t k = fwrite(copy, 1, len, f); int closed=fclose(f);
                                fprintf(stderr, "[DEBUG-waterhole-shader-full] path=%s size=%zu close=%d\n", path, k, closed); }
                        } else fprintf(stderr, "[DEBUG-waterhole-shader-full] copy_status=%d bytes=%zu\n", copied.status, copied.transferred);
                    }
                }
#endif
                u32 words = (rd32(p + 4) >> 16) & 0x7fffu;
                u32 bytes = 8u + words * 4u;
                if (getenv("MAD2_DUMP_SHADER") && n < 2 && (rd32(p+4) & 0xffffu) == 0xfffeu &&
                    rd32(p+8) == 0x42415443u && bytes <= 4096u - (p & 0xfffu)) {
                    const char *path = rd32(p) == 0xfffe0300u ? "reports/waterhole-vertex-ctab.bin" :
                                       rd32(p) == 0xffff0300u ? "reports/waterhole-pixel-ctab.bin" : NULL;
                    FILE *out = path ? fopen(path, "wb") : NULL;
                    if (out) {
                        size_t wrote = fwrite(xrc_mem + p, 1, bytes, out);
                        int closed = fclose(out);
                        fprintf(stderr, "[DEBUG-waterhole-shader] dump=%s bytes=%zu close=%d\n", path, wrote, closed);
                    }
                }
            }
        }
        /* (pFunction, **ppConstantTable) stdcall 8. Returning no table sends
         * the caller down its own error path (igGfx checks the pointer and
         * stores an error igResult); it never dereferences a half-built COM
         * object. A real constant table would need the shader bytecode parsed
         * and the D3DXCONSTANTTABLE interface implemented. */
#ifdef MAD2_NATIVE32
        int d3dx_output_attempted = 0;
        if (getenv("MAD2_NATIVE_D3DX_CTAB")) {
            /* Static-shader path: the original helper's saved pointer and
             * logical byte count remain on this frame (verified for exactly
             * these two chains in native32-shader-length.log). Any other
             * chain, mismatch or malformed shader falls through to E_FAIL. */
            u32 p = stack_arg(c, 0);
            u32 ra = rd32(c->esp), caller = rd32(c->esp + 0x38);
            u32 saved = rd32(c->esp + 0x3c), len = rd32(c->esp + 0x40);
            int chain = (ra == 0x22061270u && caller == 0x2801b41eu) ||
                        (ra == 0x22061630u && caller == 0x28018eeeu);
            if (p && chain && saved == p && len && len <= 65536u) {
                unsigned char *bytes = (unsigned char *)malloc(len);
                u32 tg = 0;
                if (bytes) {
                    ngc_result rr = ngc_read((uintptr_t)xrc_mem, p, bytes, len);
                    if (rr.status == NGC_OK) tg = mad2_d3dx_table_create(bytes, len);
                    else fprintf(stderr, "mad2-d3dx: shader copy status=%d got=%zu\n",
                                 rr.status, rr.transferred);
                    free(bytes);
                }
                u32 pp2 = stack_arg(c, 1);
                if (tg && pp2) {
                    d3dx_output_attempted = 1;
                    ngc_result wr = ngc_write((uintptr_t)xrc_mem, pp2, &tg, sizeof tg);
                    if (wr.status == NGC_OK) {
                        c->eax = 0;
                        pop_args(c, 8);
                        return;
                    }
                    /* A short checked write may already have committed a prefix.
                     * Never retry or pretend publishing succeeded. */
                }
                if (tg) {           /* never publish without an output slot */
                    pthread_mutex_lock(&g_d3dxct_mu);
                    for (unsigned i = 0; i < MAD2_D3DX_REG; i++)
                        if (g_d3dxct_reg[i].live && g_d3dxct_reg[i].t.guest == tg) {
                            g_d3dxct_reg[i].live = 0;
                            d3dx_com_release(&g_d3dxct_reg[i].t);
                            break;
                        }
                    pthread_mutex_unlock(&g_d3dxct_mu);
                }
            }
        }
#endif
        u32 pp = stack_arg(c, 1);
#ifdef MAD2_NATIVE32
        if (pp && !d3dx_output_attempted) {
            const u32 zero = 0;
            (void)ngc_write((uintptr_t)xrc_mem, pp, &zero, sizeof zero);
        }
#else
        if (pp) wr32(pp, 0);
#endif
        c->eax = 0x80004005u;            /* E_FAIL */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "D3DXGetShaderInputSemantics")) {
#ifdef MAD2_NATIVE32
        if (!strcasecmp(s->dll,"d3dx9_35.dll") && getenv("MAD2_NATIVE_D3DX_SEMANTICS")) {
            c->eax=mad2_d3dx_input_semantics(c);pop_args(c,12);return;
        }
#endif
        /* (pFunction, pSemantics, *pCount) stdcall 12. Unsupported fallback
         * reports failure rather than inventing vertex declarations. */
        u32 pp = stack_arg(c, 1), pc = stack_arg(c, 2);
        if (pp) wr32(pp, 0);
        if (pc) wr32(pc, 0);
        c->eax = 0x80004005u;
        pop_args(c, 12);
        return;
    }
#ifdef MAD2_NATIVE32
    if (!strcasecmp(s->dll, "d3dx9_35.dll") && !strcmp(s->name, "D3DXCompileShader")) {
        const char *native_compiler=getenv("MAD2_NATIVE_D3DX_COMPILER");
        if(native_compiler && *native_compiler) {
            c->eax=mad2_d3dx_compile_native(c,native_compiler);
            if(getenv("MAD2_D3DX_COMPILER_TRACE"))
                fprintf(stderr,"mad2-d3dx: native compile HRESULT=%08x\n",c->eax);
            pop_args(c,40);return;
        }
        /* No native HLSL-to-D3D9 compiler is wired up. Honor the observed
         * caller's error path rather than claiming a compiled shader exists.
         * Output writes are best-effort checked copies and may be partial. */
        if (getenv("MAD2_D3DX_DUMP_SOURCE")) {
            static unsigned source_count;
            unsigned id = __sync_fetch_and_add(&source_count, 1);
            u32 src = stack_arg(c, 0), len = stack_arg(c, 1);
            char entry[65] = {0}, profile[65] = {0}, path[128];
            u32 ep = stack_arg(c, 4), pp = stack_arg(c, 5);
            for (unsigned k = 0; k < 64; ++k) {
                if (!ep || ep > UINT32_MAX - k || ngc_read((uintptr_t)xrc_mem, ep + k, entry + k, 1).status != NGC_OK || !entry[k]) break;
            }
            for (unsigned k = 0; k < 64; ++k) {
                if (!pp || pp > UINT32_MAX - k || ngc_read((uintptr_t)xrc_mem, pp + k, profile + k, 1).status != NGC_OK || !profile[k]) break;
            }
            int dumped = 0;
            if (id < 32 && src && len && len <= NGC_MAX_COPY) {
                u8 *copy = malloc(len);
                if (copy && ngc_read((uintptr_t)xrc_mem, src, copy, len).status == NGC_OK) {
                    snprintf(path, sizeof path, "reports/d3dx-source-%03u.hlsl", id);
                    FILE *outf = fopen(path, "wb");
                    if (outf) { dumped = fwrite(copy, 1, len, outf) == len; if (fclose(outf)) dumped = 0; }
                }
                free(copy);
            }
            fprintf(stderr, "mad2-d3dx: compile source=%u bytes=%u entry=%s profile=%s flags=%08x dumped=%d\n",
                    id, len, entry, profile, stack_arg(c, 6), dumped);
        }
        const u32 zero = 0;
        for (unsigned i = 7; i <= 9; ++i) {
            u32 out = stack_arg(c, i);
            if (out) (void)ngc_write((uintptr_t)xrc_mem, out, &zero, sizeof zero);
        }
        c->eax = 0x80004001u; /* E_NOTIMPL */
        pop_args(c, 40);
        return;
    }
#endif
    if (!strcasecmp(s->name, "D3DXGetVertexShaderProfile") ||
        !strcasecmp(s->name, "D3DXGetPixelShaderProfile")) {
        /* (device) -> profile name. The device caps reported by this runtime
         * advertise vs_2_0/ps_2_0 (0x0200 at D3DCAPS9 +0xb8/+0xbc), so report
         * the matching baseline profile. The engine compares profile strings
         * when choosing shader models; whether it tolerates NULL is untested. */
        c->eax = guest_str(!strcasecmp(s->name, "D3DXGetVertexShaderProfile")
                           ? "vs_2_0" : "ps_2_0");
        pop_args(c, 4);
        return;
    }
    if (!strcasecmp(s->name, "DirectSoundCreate8")) {
        /* (GUID*, IDirectSound8**, IUnknown*): stdcall 3. FMOD's output init
         * creates the playback device through this entry (not CoCreateInstance).
         * Same fake IDirectSound8 as the COM path: methods are served by the
         * COM fake table (audio stays silent but well-formed). */
        u32 out = stack_arg(c, 1);
        static int ds_calls; ds_calls++;
        if (getenv("MAD2_DS_FAIL") && ds_calls >= atoi(getenv("MAD2_DS_FAIL"))) {   /* DSERR_NODRIVER: let FMOD fall back to WINMM */
            if (out) wr32(out, 0);
            c->eax = 0x88780078u;
            pop_args(c, 12);
            return;
        }
        u32 vt = com_vtbl_new(12, argc_ds8); mad2_ds8_vt_note(vt);
        u32 obj = guest_alloc(8);
        wr32(obj, vt);
        wr32(obj + 4, 1);
        if (out) wr32(out, obj);
        c->eax = 0;   /* DS_OK */
        fprintf(stderr, "mad2-runtime: DirectSoundCreate8 -> %08x (vt %08x)\n", obj, vt);
        pop_args(c, 12);
        return;
    }
    if (!strcasecmp(s->name, "DirectSoundEnumerateA")) {
        /* (pCallback, pContext): stdcall 2. Enumerate the primary driver only
         * - fmod takes the first usable output device. The Win32 callback is
         * (lpGuid, desc, module, lpContext) stdcall 4, BOOL result. */
        u32 cb = stack_arg(c, 0), ctx = stack_arg(c, 1);
        fprintf(stderr, "mad2-runtime: DirectSoundEnumerateA cb=%08x ctx=%08x\n", cb, ctx);
        if (cb) {
            /* FMOD's registration callback (0x1008d300) rejects NULL lpGuid
             * (test edi; je ret 1), so enumerate with a real (zero) GUID
             * pointer - on Windows sound devices always have GUIDs. */
            u32 guid = guest_alloc(16);   /* guest_alloc zeroes */
            u32 desc = guest_str("Primary Sound Driver");
            call_guest(cb, guid, desc, 0, ctx, (STACK_TOP - 0x1000u));
        }
        c->eax = 0;   /* S_OK */
        pop_args(c, 8);
        return;
    }
    if (!strcasecmp(s->name, "GetFullPathNameA") || !strcasecmp(s->name, "GetFullPathNameW")) {
        /* (name, bufsz, buf, *filepart): stdcall 4. fmod resolves the
         * dsound.dll path it built from GetSystemDirectoryA; the name is
         * already absolute in this tree, so echo it back. Returns the copied
         * length excluding the null, or the required size when too small. */
        u32 name = stack_arg(c, 0), sz = stack_arg(c, 1), buf = stack_arg(c, 2), part = stack_arg(c, 3);
        int wide = !!strchr(s->name, 'W');
        if (!name) { c->eax = 0; pop_args(c, 16); return; }
        u32 len = 0;
        if (wide) { while (rd16(name + 2 * len)) len++; } else { while (xrc_mem[name + len]) len++; }
        u32 need = wide ? (len + 1) * 2 : len + 1;
        if (!buf || sz < need) { c->eax = need; pop_args(c, 16); return; }
        u32 last = 0;
        for (u32 i = 0; i <= len; i++) {
            u16 ch = wide ? rd16(name + 2 * i) : xrc_mem[name + i];
            if (wide) wr16(buf + 2 * i, ch); else xrc_mem[buf + i] = (u8)ch;
            if (ch == '\\' || ch == '/') last = i + 1;
        }
        if (part) wr32(part, buf + (wide ? 2 * last : last));
        c->eax = len;
        pop_args(c, 16);
        return;
    }
    if (!strcasecmp(s->name, "GetSystemDirectoryA") || !strcasecmp(s->name, "GetSystemDirectoryW")) {
        /* (buf, size): stdcall 2. fmod locates dsound.dll through this when
         * creating the output device; a fake Windows path is enough since
         * LoadLibrary is served by the runtime. Returns the copied length
         * excluding the null, or the required size (including null) when the
         * buffer is too small - the real Win32 contract. */
        u32 buf = stack_arg(c, 0), sz = stack_arg(c, 1);
        static const char sysd[] = "C:\\Windows\\System32";
        const u32 len = sizeof sysd - 1;
        int wide = !!strchr(s->name, 'W');
        u32 need = wide ? (len + 1) * 2 : len + 1;
        if (!buf || sz < need) { c->eax = need; pop_args(c, 8); return; }
        if (wide) {
            for (u32 i = 0; i <= len; i++) wr16(buf + 2 * i, (u16)(u8)sysd[i]);
            c->eax = len;
        } else {
            for (u32 i = 0; i <= len; i++) xrc_mem[buf + i] = (u8)sysd[i];
            c->eax = len;
        }
        pop_args(c, 8);
        return;
    }
    fprintf(stderr, "mad2-runtime: UNHANDLED import %s!%s esp=%08x ra=%08x\n",
            s->dll, s->name, c->esp, c->eip);
    exit(42);
}
#undef strcasecmp
#undef strncasecmp

/* MAD2_DISPATCH_HIST buckets live above; declared there so the alarm handler
 * can dump them. */
/* ---- fast dispatch ------------------------------------------------------------------------------
 * Every indirect guest call lands in xrc_dispatch (the inline cache is off for thread safety), which
 * runs a long chain of per-target intercepts and then a module scan + binary search (translation_of).
 * Profiling put ~55% of the game thread in that chain. A target that has once fallen through every
 * intercept to the plain translated call below is remembered here in a lock-free table (key and
 * function pointer packed into one atomically stored word) and later calls jump straight to it, after
 * repeating the dispatcher's per-call bookkeeping (scheduler tick, trace ring). Off when any
 * diagnostic hook is requested (those hooks sit on fall-through targets) or MAD2_NO_FASTDISPATCH=1. */
/* (MAD2_FMOD_MUTE is not in the list: its only target, FMOD setVolume, is never learned.) */
#define MAD2_FAST_BITS 14
static unsigned long long g_fast_tab[1u << MAD2_FAST_BITS];
static int g_fast_ok = -1, g_fast_anylvl;
static int mad2_fast_enabled(void) {
    if (g_fast_ok >= 0) return g_fast_ok;
    static const char *diag[] = { "MAD2_NO_FASTDISPATCH", "MAD2_ANGLE_TRACE", "MAD2_COM_THROW", "MAD2_FINDSUB",
        "MAD2_FMOD_BLOCKING", "MAD2_FMODCS", "MAD2_FMOD_DECTEST", "MAD2_FMOD_MIXRATE", "MAD2_FMOD_PEAKS",
        "MAD2_FMOD_RESAMPLER", "MAD2_FMOD_TRACE", "MAD2_FTD", "MAD2_HAVOK_WAIT", "MAD2_MEMSETTEST", "MAD2_SOUNDRT_UPDATE",
        "MAD2_TRACE_ACT", "MAD2_TRACE_CTRL", "MAD2_TRACE_E800", "MAD2_TRACE_MOUSEMOTION", "MAD2_TRACE_CALL", "MAD2_TRACE_POOL7", "MAD2_TRACE_SND", "MAD2_TRACE_UNIQ", "MAD2_WP",
        "MAD2_TRACE_IMPORTS", NULL };
    int ok = 1; for (int i = 0; diag[i]; i++) if (getenv(diag[i])) ok = 0;
    g_fast_anylvl = getenv("MAD2_ANY_LEVEL") != NULL;   /* its exit-skip hook is keyed on return address 0x401b82: see xrc_dispatch */
    return g_fast_ok = ok;
}
static inline XFn mad2_fast_lookup(u32 t) {
    unsigned long long e = __atomic_load_n(&g_fast_tab[(t * 2654435761u) >> (32 - MAD2_FAST_BITS)], __ATOMIC_RELAXED);
    return (u32)e == t && (u32)(e >> 32) ? XRC_FN_OF(e >> 32) : (XFn)0;
}
static int mad2_fast_never(u32 t) {
    if (mad2_eng_hooked(t) || t == MAD2_STEP_FN || mad2_oob_target(t) || t == mad2_lf.addwork) return 1;      /* whether their hooks are on or not: the menu and the cheats switch some while the game runs */
    switch (t) {   /* targets with unconditional host hooks or race guards: always take the full path */
    case 0x10055c70u: case 0x10001710u: case 0x10055d10u: case 0x10001770u:
    case 0x20071420u: case 0x20071bbdu: case 0x32002270u: case 0x2a001140u: case 0x20076970u:
    case 0x2a00ae40u: case 0x2a00b160u: case 0x2a00a720u: return 1;   /* mouse+pad patches live in xrc_dispatch */
    case 0x24022140u: return 1;   /* makeOrthographicProjection: the shadow box */
    case 0x10014530u: case 0x1005c1c0u: case 0x100621a0u: case 0x1001e370u: case 0x10020370u: case 0x1001e310u: case 0x1001f930u: case 0x1001b3b0u: return 1;   /* FMOD setVolume / playSound / update: MAD2_FMOD_PEAKS / MAD2_AUDIO_TELEMETRY hook them */
    }
    return mad2_is_host_handled(t);
}
static void mad2_fast_learn(u32 t, XFn f) {
    if (mad2_fast_never(t)) return;
    __atomic_store_n(&g_fast_tab[(t * 2654435761u) >> (32 - MAD2_FAST_BITS)], ((unsigned long long)XRC_FN_PACK(f) << 32) | t, __ATOMIC_RELAXED);
}

static void mad2_fast_forget(u32 t) {          /* it gets a hook now */
    unsigned long long *w = &g_fast_tab[(t * 2654435761u) >> (32 - MAD2_FAST_BITS)]; if ((u32)__atomic_load_n(w, __ATOMIC_RELAXED) == t) __atomic_store_n(w, 0ull, __ATOMIC_RELAXED);
}

static void XRC_CC mad2_fast_tls(XCtx *c) {   /* stdcall TlsGetValue(index): same result as its handler in imported() */
    u32 i = rd32(c->esp + 4), fs = xrc_seg_fs;
    c->eax = (i < 64 && fs >= TEB_ADDR && fs < TEB_ADDR + 0x10000u) ? rd32(fs + 0xE10u + 4u * i) : (i < 64 ? tls_values[i] : 0);
    c->eip = rd32(c->esp);
    c->esp += 8;
}
/* The imports a frame calls most (locks, clock): the same answers as their handlers in imported(), without its ~300 name
 * comparisons and environment lookups. Only while none of the trace variables those handlers know is set. */
#ifdef MAD2_NATIVE32
static unsigned g_fast_wait_stub;
static inline void mad2_fast_ret(XCtx *c, u32 bytes) { c->eip = rd32(c->esp); c->esp += 4 + bytes; }
static void XRC_CC mad2_fast_wait(XCtx *c) {
    u32 h = rd32(c->esp + 4);
    if (guest_thread_of(h)) { imported(c, g_fast_wait_stub); return; }
    g_cur_guest_eip = c->eip; c->eax = mad2_sync_wait(h, rd32(c->esp + 8)); mad2_fast_ret(c, 8);
}
static void XRC_CC mad2_fast_semrel(XCtx *c) {
    u32 previous = 0, out = rd32(c->esp + 12); g_cur_guest_eip = c->eip;
    c->eax = mad2_semaphore_release(rd32(c->esp + 4), rd32(c->esp + 8), &previous);
    if (c->eax && out) wr32(out, previous);
    mad2_fast_ret(c, 12);
}
static void XRC_CC mad2_fast_qpc(XCtx *c) {
    u32 p = rd32(c->esp + 4); if (p) { u64 t = mad2_qpc(); wr32(p, (u32)t); wr32(p + 4, (u32)(t >> 32)); }
    c->eax = 1; mad2_fast_ret(c, 4);
}
static void XRC_CC mad2_fast_tid(XCtx *c) { c->eax = mad2_host_tid(); mad2_fast_ret(c, 0); }
static void XRC_CC mad2_fast_csenter(XCtx *c) { c->eax = 1; if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) mad2_cs_enter(rd32(c->esp + 4)); mad2_fast_ret(c, 4); }
static void XRC_CC mad2_fast_csleave(XCtx *c) { c->eax = 1; if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) mad2_cs_leave(rd32(c->esp + 4)); mad2_fast_ret(c, 4); }
static void XRC_CC mad2_fast_cstry(XCtx *c) { c->eax = 1; if (mad2_cs_all() || mad2_cs_fmod() || mad2_cs_core()) c->eax = (u32)mad2_cs_try(rd32(c->esp + 4)); mad2_fast_ret(c, 4); }
#endif
static XFn g_stub_fast[MAX_STUBS]; static unsigned char g_stub_fastknown[MAX_STUBS];
static XFn mad2_fast_import(u32 target) {      /* the direct handler of an import, or 0 */
    unsigned i = (target - STUB_BASE) / STUB_STRIDE; if (g_stub_fastknown[i]) return g_stub_fast[i];
    const char *n = stubs[i].name; XFn f = 0;
    if (!strcasecmp(n, "TlsGetValue")) f = mad2_fast_tls;
#ifdef MAD2_NATIVE32
    else if (!g_pump_seen) return 0;           /* imported() still delivers the start-up keys: ask again later */
    else {
        static int plain = -1;
        if (plain < 0) { static const char *const v[] = { "MAD2_TRACE_WAIT", "MAD2_WAIT_RA", "MAD2_TRACE_WAIT_RET", "MAD2_TRACE_IMPORTS", "MAD2_IMPORT_HIST", 0 }; int ok = 1; for (int k = 0; v[k]; k++) if (getenv(v[k])) ok = 0; plain = ok; }
        static const struct { const char *n; XFn f; } t[] = { { "WaitForSingleObject", mad2_fast_wait }, { "ReleaseSemaphore", mad2_fast_semrel }, { "QueryPerformanceCounter", mad2_fast_qpc }, { "GetCurrentThreadId", mad2_fast_tid },
            { "EnterCriticalSection", mad2_fast_csenter }, { "LeaveCriticalSection", mad2_fast_csleave }, { "TryEnterCriticalSection", mad2_fast_cstry } };
        if (plain) for (unsigned k = 0; k < sizeof t / sizeof *t; k++) if (!strcasecmp(n, t[k].n)) f = t[k].f;
        if (f == mad2_fast_wait) g_fast_wait_stub = i;
    }
#endif
    g_stub_fast[i] = f; __atomic_store_n(&g_stub_fastknown[i], 1, __ATOMIC_RELEASE); return f;
}
/* Learned "jmp [slot]" import thunks (target -> bound destination) and CRT math helpers served by mad2_crt_math: both are
 * stateless forwards the full dispatcher resolved identically on every call. Direct-mapped, entries written once. */
#define MAD2_LF_BITS 11
static struct { u32 key, val; } g_lf_thunk[1u << MAD2_LF_BITS], g_lf_math[1u << MAD2_LF_BITS];
static inline unsigned mad2_lf_h(u32 t) { return (t * 2654435761u) >> (32 - MAD2_LF_BITS); }
static void mad2_lf_learn(int math, u32 t, u32 v) {
    unsigned h = mad2_lf_h(t);
    if (math) { g_lf_math[h].val = v; __atomic_store_n(&g_lf_math[h].key, t, __ATOMIC_RELEASE); }
    else { g_lf_thunk[h].val = v; __atomic_store_n(&g_lf_thunk[h].key, t, __ATOMIC_RELEASE); }
}
static void xrc_dispatch_slow(XCtx *c, u32 target);
/* Hot entry: the learned-target fast path without the ~760-byte frame of the full dispatcher (its diagnostic chains
 * made every indirect call pay the prologue). Anything not on the learned table, and the demo attract-playback patch
 * site, takes the full path unchanged. */
void xrc_dispatch(XCtx *c, u32 target) {
    if (__builtin_expect(target == mad2_lf.addwork, 0) && c->esp > 0x10000u && mad2_lf_hook(c)) return;   /* level archive fast read */
    if (__builtin_expect(mad2_oob.on, 0) && mad2_oob_hooked(target) && c->esp > 0x10000u && mad2_oob_dispatch(c, target)) return;   /* PS2 upwarp */
    if (__builtin_expect(g_ws_span != 0, 0) && c->esp > 0x10000u && mad2_ws_ra(rd32(c->esp))) mad2_ws_dispatch(c);   /* widescreen: side effects only */
    if (__builtin_expect(target == MAD2_STEP_FN, 0) && c->esp > 0x10000u && mad2_step_hook(c, target, xrc_dispatch)) return;
    if (__builtin_expect(mad2_eng_hooked(target), 0) && c->esp > 0x10000u && mad2_eng_hook(c, target, xrc_dispatch)) return;
    if (__builtin_expect(g_fast_ok == 1, 1) && c->esp > 0x10000u && rd32(c->esp) != 0x4a01e88du) {
        XFn ff_ = mad2_fast_lookup(target);
        if (ff_ && !(g_fast_anylvl && rd32(c->esp) == 0x00401b82u)) {
            if (mad2_gil_on()) mad2_gil_yield();
            g_trace_eip = c->eip;
            { u32 k_ = g_disp_n++ & (MAD2_RING_N-1); g_disp_ring[k_] = target; g_disp_ra[k_] = c->eip; }
            if ((++g_dhist_n & 511u) == 0) { g_dhist_t[(target >> 20) & 4095u]++; g_dhist_r[(c->eip >> 20) & 4095u]++; }
            ff_(c); return;
        }
    }
    if (__builtin_expect(g_fast_ok == 1, 1) && c->esp > 0x10000u) {
        unsigned h = mad2_lf_h(target);
        if (__atomic_load_n(&g_lf_math[h].key, __ATOMIC_ACQUIRE) == target) {
            u32 kd = g_lf_math[h].val;
            if (kd == 0 && mad2_crt_math(c, target)) return;
            if (kd == 2 && mad2_ftol2_pattern(c, target)) return;
            if (kd == 4) {   /* msvcr80 _memset(dst, val, n), cdecl (see its handler in the full dispatcher) */
                u32 d = rd32(c->esp + 4), v = rd32(c->esp + 8), n = rd32(c->esp + 12);
                if (n && n < GUEST_SIZE) memset(xrc_mem + d, (int)(u8)v, n);
                c->eip = rd32(c->esp); c->esp += 4; c->eax = d; return;
            }
            if (kd == 3) {   /* igMath __CIsqrt (see its handler in the full dispatcher) */
                double v = c->fa[0];
                c->st0 = v < 0.0 ? __builtin_nan("") : __builtin_sqrt(v);
                c->eip = rd32(c->esp); c->esp += 4; return;
            }
        }
        if (__atomic_load_n(&g_lf_thunk[h].key, __ATOMIC_ACQUIRE) == target) { xrc_dispatch(c, g_lf_thunk[h].val); return; }
    }
    /* Native D3D methods (host DXVK vtable entries) skip the full dispatcher's diagnostic chain and go straight to the bridge;
     * only targets that are entries of a registered D3D vtable qualify, so nothing else changes path. */
#ifdef MAD2_NATIVE32
    if (__builtin_expect(g_fast_ok == 1, 1) && mad2_native_nobjects && c->esp > 0x10000u && rd32(c->esp) != 0x4a01e88du &&
        mad2_native_is_target(target) && mad2_native_dispatch(c, target))
        return;
#endif
    /* TlsGetValue is ~2600 calls a frame: answer it here, identically to its handler in imported() (stdcall, 1 arg),
     * instead of walking the full dispatcher and the import chain. */
    if (__builtin_expect(g_fast_ok == 1, 1) && target >= STUB_BASE && target - STUB_BASE < STUB_STRIDE * nstubs) {
        XFn f = mad2_fast_import(target); if (f && c->esp > 0x10000u) { f(c); return; }
    }
    xrc_dispatch_slow(c, target);
}
static void xrc_dispatch_slow(XCtx *c, u32 target) {
    { static int hist_on = -1; if (hist_on < 0) hist_on = getenv("MAD2_SLOW_HIST") != NULL;
      if (hist_on) { static u32 tg[1u<<18]; static unsigned cnt[1u<<18], total; unsigned h = (target * 2654435761u) >> 14, pr = 0;
        while (tg[h] && tg[h] != target && pr++ < 4096) h = (h + 1) & ((1u<<18)-1);
        if (pr < 4096) { tg[h] = target; cnt[h]++; }
        if (++total % 400000 == 0) { fprintf(stderr, "mad2-slow-hist:"); for (int k = 0; k < 10; k++) { unsigned b = 0, bi = 0; for (unsigned q = 0; q < (1u<<18); q++) if (cnt[q] > b) { b = cnt[q]; bi = q; }
            if (!b) break; fprintf(stderr, " %08x=%u", tg[bi], b); cnt[bi] = 0; } fprintf(stderr, "\n"); memset(cnt, 0, sizeof cnt); } } }
    if (c->esp > 0x10000u && rd32(c->esp) == 0x4a01e836u && getenv("MAD2_TRACE_E800") && c->ecx > 0x10000u) {
        u32 x = rd32(c->ecx + 0x35a4u), pp = x > 0x10000u ? rd32(x + 0x98u) : 0;
        { u32 L = x > 0x10000u ? rd32(x + 0x8cu) : 0, n = L > 0x10000u ? rd32(L + 8u) : 0xffffffffu, arr = L > 0x10000u ? rd32(L + 0x14u) : 0;
          fprintf(stderr, "mad2-e800: modelist L=%08x count=%d arr=%08x", L, (int)n, arr);
          for (u32 i = 0; i < 6 && i < n && arr > 0x10000u; i++) fprintf(stderr, " [%ux%u]", rd32(arr + i * 16), rd32(arr + i * 16 + 4));
          fprintf(stderr, "\n"); }
        fprintf(stderr, "mad2-e800: chain obj=%08x X=%08x [X+98]=%08x byte=%02x\n", c->ecx, x, pp, pp > 0x10000u ? (unsigned)rd8(pp) : 0xffu);
    }
    if (c->esp > 0x10000u && (rd32(c->esp) == 0x4a01e810u || rd32(c->esp) == 0x4a01e826u || rd32(c->esp) == 0x4a01e836u) && getenv("MAD2_TRACE_E800")) {
        u32 sp0 = rd32(0x4a0a26c0u), o = c->ecx;
        fprintf(stderr, "mad2-e800: ra=%08x target=%08x ecx=%08x [4a0a26c0]=%08x vt=%08x [obj+4]=%08x [obj+8]=%08x\n", rd32(c->esp), target, o, sp0,
                o > 0x10000u ? rd32(o) : 0, o > 0x10000u ? rd32(o + 4) : 0, o > 0x10000u ? rd32(o + 8) : 0);
    }
    if (c->esp > 0x10000u && rd32(c->esp) == 0x4a01e88du && !getenv("MAD2_NO_FIX_DEMO_PLAYBACK")) {
        /* ScriptInfoLib (retail) attract-mode playback step 4a01e800: a checked std::vector subscript into the recorded-input
         * vector (begin 0x4a0a28bc, end 0x4a0a28c0, 12-byte entries) at index [0x4a0a2890] fails and calls the CRT's
         * invalid-parameter handler (this call, return address 4a01e88d), after which the code reads through a null
         * vector pointer and the process dies (idle on the title screen). The function is reached by direct calls, so it
         * cannot be hooked at entry; instead unwind its frame here as it would on the "playback off" path: reset the
         * index, restore the saved edi/esi, drop the 0x14-byte locals and return to its caller.
         * Frame at this call: [esp]=ret(4a01e88d) [esp+4]=saved edi [esp+8]=saved esi [+0xc..+0x20]=locals [+0x20]=ret. */
        u32 sp = c->esp;
        static unsigned nl; if (nl++ < 5) fprintf(stderr, "mad2-patch: attract-mode playback with empty/exhausted input list skipped (index=%u)\n", rd32(0x4a0a2890u));
        wr32(0x4a0a2890u, 0); wr32(0x4a0a277cu, 0);
        c->edi = rd32(sp + 4); c->esi = rd32(sp + 8);
        c->eip = rd32(sp + 4 + 4 + 4 + 0x14);
        c->esp = sp + 4 + 4 + 4 + 0x14 + 4;
        return;
    }
    if (mad2_fast_enabled()) { XFn ff_ = mad2_fast_lookup(target);
        if (ff_ && !(g_fast_anylvl && c->esp > 0x10000u && rd32(c->esp) == 0x00401b82u)) {
            if (mad2_gil_on()) mad2_gil_yield();
            g_trace_eip = c->eip;
            { u32 k_ = g_disp_n++ & (MAD2_RING_N-1); g_disp_ring[k_] = target; g_disp_ra[k_] = c->eip; }
            if ((++g_dhist_n & 511u) == 0) { g_dhist_t[(target >> 20) & 4095u]++; g_dhist_r[(c->eip >> 20) & 4095u]++; }
            ff_(c); return;
        } }
    if (target == 0x24022140u) mad2_shadow_box(c);      /* igMatrix44f::makeOrthographicProjection */
    if (target == 0x20076d50u && getenv("MAD2_TRACE_POOL7")) {
        static unsigned np_; static u32 lastvt_;
        u32 a0 = stack_arg(c, 0);
        if (a0 == 7u) { u32 p = call_guest(target, a0, 0, 0, 0, c->esp - 0x40000); u32 vt = p > 0x10000u ? rd32(p) : 0;
            if (vt != lastvt_ || np_++ < 3) { fprintf(stderr, "mad2-pool7: ra=%08x pool=%08x vt=%08x (was %08x)\n", rd32(c->esp), p, vt, lastvt_); lastvt_ = vt; } }
    }
    if (target == 0x624028c0u && getenv("MAD2_TRACE_SND")) {
        static unsigned ns_; u32 m = stack_arg(c, 0);
        if (ns_++ < 40 && m > 0x10000u) { fprintf(stderr, "mad2-snd: handleSoundCommand #%u this=%08x msg=%08x vt=%08x:", ns_, c->ecx, m, rd32(m));
            for (int q = 2; q < 14; q++) fprintf(stderr, " %08x", rd32(m + 4 * q)); fprintf(stderr, "\n"); }
    }
    {   /* MAD2_FMOD_DECTEST=file@off,len: decode that Ogg through FMOD alone (no mixer), dump PCM16 to /tmp/mad2_dectest.raw */
        static int dt_ = -1; if (dt_ < 0) dt_ = getenv("MAD2_FMOD_DECTEST") != NULL;
        static u32 dsys_; if (dt_ && target == 0x1005c1c0u) dsys_ = stack_arg(c, 0);
        static int dt_done_;
        if (dt_ && dsys_ && !dt_done_ && target == 0x10014530u) {
            dt_done_ = 1; char path[512]; unsigned long off = 0, len = 0; strncpy(path, getenv("MAD2_FMOD_DECTEST"), 511); path[511] = 0;
            char *at = strchr(path, '@'); if (at) { *at = 0; sscanf(at + 1, "%lx,%lx", &off, &len); }
            FILE *af = fopen(path, "rb"); FILE *of = fopen("/tmp/mad2_dectest.raw", "wb");
            if (af && of && len) {
                u32 dat = guest_alloc((u32)len), ex = guest_alloc(0x80), snd = guest_alloc(16), rb = guest_alloc(0x8000), rd = guest_alloc(16), e = c->esp - 0x40000;
                fseek(af, (long)off, SEEK_SET); size_t got = fread(xrc_mem + dat, 1, len, af);
                memset(xrc_mem + ex, 0, 0x80); wr32(ex, 0x6c); wr32(ex + 4, (u32)len);
                u32 dmode = getenv("MAD2_FMOD_DECMODE") ? (u32)strtoul(getenv("MAD2_FMOD_DECMODE"), NULL, 16) : 0x2848u;
                u32 cr = call_guest5(0x10060e90u, dsys_, dat, dmode, ex, snd, e); u32 sp = rd32(snd);
                fprintf(stderr, "mad2-dectest: read %zu createSound r=%u snd=%08x\n", got, cr, sp);
                for (int k = 0; sp && k < 40; k++) { wr32(rd, 0); u32 rr = call_guest(0x100537c0u, sp, rb, 0x8000, rd, e); u32 nb = rd32(rd);
                    if (rr || !nb) { fprintf(stderr, "mad2-dectest: readData r=%u n=%u at chunk %d\n", rr, nb, k); break; } fwrite(xrc_mem + rb, 1, nb, of); }
            }
            if (af) fclose(af); if (of) fclose(of);
        }
    }
    if ((target == 0x10055c70u || target == 0x10001710u) && getenv("MAD2_FMOD_MIXRATE")) {   /* experiment: override the engine's mixer rate */
        u32 nr = (u32)atoi(getenv("MAD2_FMOD_MIXRATE")); fprintf(stderr, "mad2-fmod: overriding mixer rate %d -> %u\n", (int)stack_arg(c, 1), nr);
        wr32(c->esp + 8, nr); }
    if (target == 0x10055d10u || target == 0x10001770u)
        fprintf(stderr, "mad2-fmod: setDSPBufferSize(this=%08x bufferlength=%d numbuffers=%d)\n", stack_arg(c, 0), (int)stack_arg(c, 1), (int)stack_arg(c, 2));
    {   /* MAD2_FMOD_MUTE=1: volume 0 for every sound (the test scripts); =substr[,substr]: only for sounds whose name contains a substring */
        static const char *mu_; static int mu_init_;
        if (!mu_init_) { mu_init_ = 1; mu_ = getenv("MAD2_FMOD_MUTE"); }
        if (mu_ && !strcmp(mu_, "1")) { if (target == 0x10014530u) wr32(c->esp + 8, 0); }      /* 1: everything */
        else if (mu_ && *mu_ && target == 0x10014530u) {
            u32 ch = stack_arg(c, 0), o = guest_alloc(128), e = c->esp - 0x40000;
            wr32(o + 16, 0); call_guest(0x100151f0u, ch, o + 16, 0, 0, e); u32 snd = rd32(o + 16);
            if (snd) { memset(xrc_mem + o + 64, 0, 40); call_guest(0x10053620u, snd, o + 64, 36, 0, e);
                char nm[40]; memcpy(nm, xrc_mem + o + 64, 36); nm[36] = 0;
                char list[256]; strncpy(list, mu_, 255); list[255] = 0;
                for (char *t = strtok(list, ","); t; t = strtok(NULL, ",")) if (strstr(nm, t)) { wr32(c->esp + 8, 0); break; } }
        }
    }
    if ((target == 0x10055c70u || target == 0x10001710u) && getenv("MAD2_FMOD_RESAMPLER")) {   /* 0 nointerp 1 linear 2 cubic 3 spline */
        u32 nr = (u32)atoi(getenv("MAD2_FMOD_RESAMPLER")); fprintf(stderr, "mad2-fmod: overriding resampler %d -> %u\n", (int)stack_arg(c, 5), nr);
        wr32(c->esp + 24, nr); }
    if (target == 0x10055c70u || target == 0x10001710u) g_fmod_mixrate = stack_arg(c, 1);
    if (target == 0x10055c70u || target == 0x10001710u)
        fprintf(stderr, "mad2-fmod: setSoftwareFormat(this=%08x rate=%d fmt=%d outch=%d maxin=%d resampler=%d)\n",
                stack_arg(c, 0), (int)stack_arg(c, 1), (int)stack_arg(c, 2), (int)stack_arg(c, 3), (int)stack_arg(c, 4), (int)stack_arg(c, 5));
    if ((target == 0x10060ed0u || target == 0x10060e90u) && getenv("MAD2_FMOD_SYNCOPEN")) {
        /* (opt-in; made the music retry-storm and hard-lock in testing) System::createSound/createStream with FMOD_NONBLOCKING (0x10000): FMOD opens the sound on its own thread and the game plays it
         * once getOpenState says READY. After a while (~6 min, many level loads) that async opener stops completing: later voice lines and
         * music were created but never played, while blocking in-memory .wav sounds kept working. Open synchronously instead.
         * MAD2_FMOD_SYNCOPEN=1 enables this. */
        u32 md = stack_arg(c, 2);
        if (md & 0x10000u) wr32(c->esp + 4 + 4 * 2, md & ~0x10000u);
    }
    {   /* MAD2_AUDIO_TELEMETRY / MAD2_FMOD_PEAKS: timestamped log of the FMOD calls that start, stop, pause or fade sound, on the
         * same clock as the mad2-boot lines, so "the music stopped" can be traced to the call that did it (and its caller). */
        static int evon_ = -1; if (evon_ < 0) evon_ = getenv("MAD2_AUDIO_HOOKS") != NULL || getenv("MAD2_FMOD_PEAKS") != NULL;
        static u32 cpend_[32], cpend_n_; static double cpend_t_[32];
        if (evon_ && cpend_n_ && target != 0x10060ed0u && target != 0x10060e90u) {   /* results of earlier creates: *ppSound was zeroed before the call, so 0 = failed */
            for (u32 q = 0; q < cpend_n_; q++) { u32 snd = rd32(cpend_[q]);
                fprintf(stderr, "mad2-audio: [%5.1fs] create-result (from %.1fs) -> %s sound=%08x\n", mad2_boot_elapsed(), cpend_t_[q], snd ? "OK" : "FAILED/NULL", snd); }
            cpend_n_ = 0; }
        if (evon_ && (target == 0x10060ed0u || target == 0x10060e90u) ) {   /* System::createStream / createSound(this, name|data, mode, exinfo, ppSound) */
            static unsigned nc_;
            if (nc_++ < 6000) {
                u32 nm = stack_arg(c, 1), md = stack_arg(c, 2), ex = stack_arg(c, 3);
                char nb[72] = "(memory)";
                if (!(md & 0x800u) && nm > 0x10000u) { memcpy(nb, xrc_mem + nm, 70); nb[70] = 0; for (int q = 0; nb[q]; q++) if ((unsigned char)nb[q] < 32 || (unsigned char)nb[q] > 126) nb[q] = '?'; }
                fprintf(stderr, "mad2-audio: [%5.1fs] %s name='%s' mode=%08x exinfo: length=%u fileoffset=%u ra=%08x\n", mad2_boot_elapsed(),
                        target == 0x10060ed0u ? "System::createStream" : "System::createSound", nb, md,
                        ex > 0x10000u ? rd32(ex + 4) : 0, ex > 0x10000u ? rd32(ex + 8) : 0, rd32(c->esp));
            }
        }
        if (evon_ && (target == 0x1005c1c0u || target == 0x1001e370u || target == 0x10020370u || target == 0x1001e310u ||
                      target == 0x1001f930u || target == 0x1001b3b0u)) {
            static unsigned ne_; static int busy_;
            if (!busy_ && ne_ < 400000) {   /* busy_: the name lookups below enter guest code; never log recursively */
                busy_ = 1; ne_++;
                const char *what = target == 0x1005c1c0u ? "System::playSound" : target == 0x1001e370u ? "ChannelGroup::setPaused" :
                    target == 0x10020370u ? "ChannelGroup::stop" : target == 0x1001e310u ? "ChannelGroup::setVolume" :
                    target == 0x1001f930u ? "Channel::stop" : "Channel::setPaused";
                char nm_[40] = ""; unsigned mode_ = 0;
                if (target == 0x1005c1c0u || (target == 0x1001b3b0u && stack_arg(c, 1) == 0u)) {   /* never look a name up on Channel::stop or a pause: the sound may already be released (dangling) and the lookup corrupted the guest stack */
                    u32 o = guest_alloc(128), e = c->esp - 0x40000, snd = 0;
                    if (target == 0x1005c1c0u) snd = stack_arg(c, 2);
                    else { wr32(o + 16, 0); call_guest(0x100151f0u, stack_arg(c, 0), o + 16, 0, 0, e); snd = rd32(o + 16); }   /* Channel::getCurrentSound */
                    if (snd > 0x10000u) { memset(xrc_mem + o + 64, 0, 40); call_guest(0x10053620u, snd, o + 64, 36, 0, e);
                        memcpy(nm_, xrc_mem + o + 64, 36); nm_[36] = 0;
                        wr32(o + 20, 0); call_guest(0x10053a20u, snd, o + 20, 0, 0, e); mode_ = rd32(o + 20); }
                    guest_free(o);
                }
                u32 a1 = stack_arg(c, 1); float fv_; memcpy(&fv_, &a1, 4);
                char as_[32]; if (target == 0x1001e310u) snprintf(as_, sizeof as_, "vol=%.2f", fv_); else snprintf(as_, sizeof as_, "arg=%d", (int)a1);
                fprintf(stderr, "mad2-audio: [%5.1fs] %s this=%08x %s ra=%08x%s%s%s\n", mad2_boot_elapsed(), what, stack_arg(c, 0), as_,
                        rd32(c->esp), nm_[0] ? " sound='" : "", nm_, nm_[0] ? "'" : "");
                (void)mode_;
                busy_ = 0;
            }
        }
    }
    {   /* MAD2_FMOD_PEAKS=1: every 5 s print, per playing stream sound, FMOD's own post-volume wave peak. */
        static int on_ = -1, tel_ = 0; if (on_ < 0) { tel_ = getenv("MAD2_AUDIO_HOOKS") != NULL && !getenv("MAD2_FMOD_PEAKS"); on_ = getenv("MAD2_FMOD_PEAKS") != NULL || tel_; }
        static u32 sys_; static struct { char nm[40]; float mx, vmax, e0, e1; unsigned n; } pk_[16]; static int npk_; static long lastms_, lastprint_;
        {   static int mon_ = -1; static u32 mv_[2]; if (mon_ < 0) mon_ = getenv("MAD2_FMOD_VOL") != NULL;      /* ... and of the engine's master volumes (SoundResolver +0x20 effects, +0x2c streams) */
            u32 rs_ = mon_ ? rd32(0x4c00f0d8u) : 0; if (rs_ > 0x10000u) for (int q = 0; q < 2; q++) { u32 v = rd32(rs_ + (q ? 0x2c : 0x20)); if (v != mv_[q]) { mv_[q] = v; float f; memcpy(&f, &v, 4);
                fprintf(stderr, "mad2-vol: [%5.2fs] MASTER %s=%.4f near target=%08x ra=%08x\n", mad2_boot_elapsed(), q ? "streams" : "effects", f, target, rd32(c->esp)); } } }
        if (target == 0x10014530u) {      /* MAD2_FMOD_VOL=1: every change of a channel's volume with its caller */
            static int von_ = -1; static struct { u32 ch, v; } lv_[64]; if (von_ < 0) von_ = getenv("MAD2_FMOD_VOL") != NULL;
            if (von_) { u32 ch = stack_arg(c, 0), v = stack_arg(c, 1); unsigned q = ch & 63; if (lv_[q].ch != ch || lv_[q].v != v) { lv_[q].ch = ch; lv_[q].v = v; float f; memcpy(&f, &v, 4);
                fprintf(stderr, "mad2-vol: [%5.2fs] ch=%08x volume=%.4f ra=%08x own=%.3f obj=%08x\n", mad2_boot_elapsed(), ch, f, rd32(c->esp + 12), c->esi > 0x10000u ? ({ float o_; memcpy(&o_, xrc_mem + c->esi + 0x3c, 4); (double)o_; }) : -1.0, c->esi); } } }
        if (on_ && target == 0x1005c1c0u) sys_ = stack_arg(c, 0);   /* playSound: this = the FMOD system (System::update is never dispatched by the game) */
        if (on_ && sys_ && target == 0x10014530u) {
            struct timespec np_; clock_gettime(CLOCK_MONOTONIC, &np_);
            long ms_ = np_.tv_sec * 1000L + np_.tv_nsec / 1000000L;
            if (ms_ - lastms_ >= (tel_ ? 250 : 40)) { lastms_ = ms_;
                u32 o = guest_alloc(256), e = c->esp - 0x40000, wb = guest_alloc(1024);
                int seenM_ = 0, nplay_ = 0; char mname_[40] = "";
                for (int i = 0; i < 64; i++) {
                    wr32(o, 0); if (call_guest(0x10056500u, sys_, (u32)i, o, 0, e)) continue; u32 ch = rd32(o); if (!ch) continue;
                    wr32(o + 4, 0xdead); if (call_guest(0x10015110u, ch, o + 4, 0, 0, e) || !xrc_mem[o + 4]) continue;
                    wr32(o + 16, 0); call_guest(0x100151f0u, ch, o + 16, 0, 0, e); u32 snd = rd32(o + 16); if (!snd) continue;
                    wr32(o + 20, 0); call_guest(0x10053a20u, snd, o + 20, 0, 0, e);
                    memset(xrc_mem + o + 64, 0, 40); call_guest(0x10053620u, snd, o + 64, 36, 0, e);
                    float mx = 0, se0 = 0, se1 = 0, pf_ = 0; call_guest(0x100152b0u, ch, wb, 256, 0, e); for (int q = 0; q < 256; q++) { float f0; memcpy(&f0, xrc_mem + wb + 4 * q, 4); float f = f0 < 0 ? -f0 : f0; if (f > mx) mx = f; se0 += f0 * f0; if (q) { float dq = f0 - pf_; se1 += dq * dq; } pf_ = f0; }
                    wr32(o + 12, 0); call_guest(0x10014560u, ch, o + 12, 0, 0, e); float vol; memcpy(&vol, xrc_mem + o + 12, 4);
                    char tag[40]; snprintf(tag, sizeof tag, "%c%.34s", (rd32(o + 20) & 0x80u) ? ((rd32(o + 20) & 0x2u) ? 'M' : 'V') : 'm', (char *)xrc_mem + o + 64);
                    nplay_++; if (tag[0] == 'M' && !seenM_) { seenM_ = 1; snprintf(mname_, sizeof mname_, "%.34s", tag + 1); }
                    int k = -1; for (int j = 0; j < npk_; j++) if (!strcmp(pk_[j].nm, tag)) k = j;
                    if (k < 0 && npk_ < 16) { k = npk_++; memcpy(pk_[k].nm, tag, 40); }
                    if (k >= 0) { pk_[k].e0 += se0; pk_[k].e1 += se1; if (mx > pk_[k].mx) pk_[k].mx = mx; if (vol > pk_[k].vmax) pk_[k].vmax = vol; pk_[k].n++; }
                }
                guest_free(o); guest_free(wb);
                { static int prevM_ = -1; static long t0e_; if (!t0e_) t0e_ = ms_;
                  if (seenM_ != prevM_) { fprintf(stderr, "mad2-audio: t=%.1fs music %s %s (%d channel(s) playing)\n", (ms_ - t0e_) / 1000.0,
                        seenM_ ? "PLAYING" : "NOT PLAYING", seenM_ ? mname_ : "", nplay_); prevM_ = seenM_; } }
                if (ms_ - lastprint_ > 5000) { lastprint_ = ms_; for (int j = 0; j < npk_; j++) { if (pk_[j].n) fprintf(stderr, "mad2-peaks: %-36s wavepeak=%.3f volmax=%.3f n=%u noisiness=%.3f\n", pk_[j].nm, pk_[j].mx, pk_[j].vmax, pk_[j].n, pk_[j].e0 > 0 ? pk_[j].e1 / pk_[j].e0 : 0.f); pk_[j].mx = 0; pk_[j].vmax = 0; pk_[j].n = 0; pk_[j].e0 = pk_[j].e1 = 0; } { static long t0_; if (!t0_) t0_ = ms_; fprintf(stderr, "mad2-peaks: ---- t=%lds\n", (ms_ - t0_) / 1000); } }
            }
        }
    }
    if (target == 0x4a0199e0u && getenv("MAD2_FTD")) {
        static struct timespec last_; static int have_; struct timespec now_; clock_gettime(CLOCK_MONOTONIC, &now_);
        float dt_ = have_ ? (float)((now_.tv_sec - last_.tv_sec) + (now_.tv_nsec - last_.tv_nsec) * 1e-9) : 0.0f;
        last_ = now_; have_ = 1; if (dt_ > 0.1f) dt_ = 0.1f;
        float fix_ = (float)atof(getenv("MAD2_FTD")); if (fix_ > 0.0f) dt_ = fix_;
        memcpy(&xrc_mem[0x4a0a2760u], &dt_, 4);
        static unsigned nd_; if (nd_++ % 500 == 0) fprintf(stderr, "mad2-ftd: set dt=%g\n", dt_);
    }
    if (target == 0x10060e90u && getenv("MAD2_FMOD_BLOCKING")) {
        u32 md_ = stack_arg(c, 2); wr32(c->esp + 4 + 4 * 2, md_ & ~0x10000u);
    }
    if (target == 0x10060e90u && getenv("MAD2_MEMSETTEST")) {
        static int done_; if (!done_) { done_ = 1;
            for (u32 off = 0; off < 32; off += 4) for (u32 len = 0xe0; len <= 0x1c0; len += 4) {
                u32 buf = guest_alloc(0x400);
                memset(xrc_mem + buf, 0xaa, 0x400);
                call_guest(0x1009cc40u, buf + off, 0, len, 0, c->esp - 0x40000);
                u32 bad = 0; for (u32 q = 0; q < len; q++) if (xrc_mem[buf + off + q]) { bad = q + 1; break; }
                if (bad || xrc_mem[buf + off + len] != 0xaa) fprintf(stderr, "mad2-memset: BAD off=%u len=%#x first-nonzero=%u tail=%02x\n", off, len, bad, xrc_mem[buf + off + len]);
            }
            fprintf(stderr, "mad2-memset: test done\n"); }
    }
    if (target == 0x10060e90u && getenv("MAD2_FMODCS")) {
        u32 nm = stack_arg(c, 1), md = stack_arg(c, 2), ex = stack_arg(c, 3);
        fprintf(stderr, "mad2-cs: createSound this=%08x mode=%08x name='%.80s' exinfo=%08x", c->ecx, md, (md & 0x800u) ? "(memory)" : (const char *)(xrc_mem + nm), ex);
        if (ex > 0x10000u) for (int q = 0; q < 8; q++) fprintf(stderr, " %08x", rd32(ex + 4 * q));
        if (md & 0x800u) { fprintf(stderr, " data@%08x:", nm); for (int q = 0; q < 8; q++) fprintf(stderr, " %08x", rd32(nm + 4 * q)); }
        fprintf(stderr, "\n");
    }
    if (target == 0x4a0213f0u && getenv("MAD2_FINDSUB")) {
        static unsigned nf_; if (nf_++ < 3 || nf_ % 2000 == 0) { u32 o = c->ecx;
            fprintf(stderr, "mad2-findsub: #%u op=%08x", nf_, o);
            for (int q = 5; q < 15; q++) fprintf(stderr, " %08x", rd32(o + 4 * q)); fprintf(stderr, "\n");
            u32 r = rd32(o + 0x28); if (r > 0x10000u) { fprintf(stderr, "mad2-findsub:   ref obj=%08x vt=%08x fields:", r, rd32(r));
                for (int q = 1; q < 12; q++) fprintf(stderr, " %08x", rd32(r + 4 * q)); fprintf(stderr, "\n"); } }
    }
    {   /* MAD2_TRACE_CALL=hexaddr: log the first 12 calls (+every 4000th) with ra, ecx and 3 stack args (hex and as float). */
        static u32 tc_; static int init_; static unsigned n_;
        if (!init_) { const char *e = getenv("MAD2_TRACE_CALL"); init_ = 1; tc_ = e ? (u32)strtoul(e, NULL, 16) : 0; }
        if (tc_ && target == tc_ && (n_++ < 12 || rd32(c->esp) < 0x410000u || (n_ % 150) == 0)) {
            u32 a0 = stack_arg(c, 0), a1 = stack_arg(c, 1), a2 = stack_arg(c, 2); float f0, f1; memcpy(&f0, &a0, 4); memcpy(&f1, &a1, 4);
            fprintf(stderr, "mad2-call: #%u %08x ra=%08x ecx=%08x a0=%08x(%g) a1=%08x(%g) a2=%08x\n", n_, target, rd32(c->esp), c->ecx, a0, f0, a1, f1, a2);
            if (target == 0x20056770u && rd32(c->esp) < 0x410000u) fprintf(stderr, "mad2-call:   isOfType obj=%08x vt=%08x meta_arg=%08x [bidirMeta]=%08x [poolMeta]=%08x\n", c->ecx, c->ecx > 0x10000u ? rd32(c->ecx) : 0, a0, rd32(0x20196424u), rd32(0x201963a8u));
            if (target == 0x20076d50u && rd32(c->esp) < 0x410000u) fprintf(stderr, "mad2-call:   igGetMemoryPool(%u) -> %08x\n", a0, call_guest(target, a0, 0, 0, 0, c->esp - 0x40000));
            if (0) {
                u32 e = rd32(c->ecx + 0x5c), d = rd32(c->ecx + 0x60), m = rd32(c->ecx + 0x28); float fe, fd; memcpy(&fe, &e, 4); memcpy(&fd, &d, 4);
                fprintf(stderr, "mad2-call:   seq mode=%u elapsed=%g duration=%g vt=%08x\n", m, fe, fd, rd32(c->ecx));
            }
        }
    }

    {   /* MAD2_TRACE_UNIQ=hexlo-hexhi: log each distinct dispatch target in range once, in order. */
        static u32 lo_, hi_, seen_[4096]; static unsigned ns_; static int init_;
        if (!init_) { const char *e = getenv("MAD2_TRACE_UNIQ"); init_ = 1;
            if (e) { char *d; lo_ = (u32)strtoul(e, &d, 16); hi_ = *d == '-' ? (u32)strtoul(d + 1, NULL, 16) : 0; } }
        if (hi_ && target >= lo_ && target < hi_) {
            unsigned q; for (q = 0; q < ns_; q++) if (seen_[q] == target) break;
            if (q == ns_ && ns_ < 4096) { seen_[ns_++] = target; fprintf(stderr, "mad2-uniq: #%u %08x ra=%08x\n", ns_, target, c->eip); }
        }
    }

    /* MAD2_FMOD_TRACE: probe the audio bring-up (see the fmod work report). */
    { static int tr = -1; if (tr < 0) tr = getenv("MAD2_FMOD_TRACE") ? 1 : 0;
      if (tr) {
        { static u32 prev_, pt_[8], pr_[8], pn_; u32 cur_ = rd32(0x804206acu);
          if (cur_ != prev_) { fprintf(stderr, "mad2-fmod: SLOT28 %08x->%08x at dispatch target=%08x ra=%08x; recent:", prev_, cur_, target, rd32(c->esp));
            for (int q=0;q<8;q++){ unsigned i=(pn_+q)&7; fprintf(stderr," %08x/%08x%s%s", pt_[i], pr_[i], (pt_[i]>=STUB_BASE&&pt_[i]<STUB_BASE+STUB_STRIDE*nstubs)?":":"", (pt_[i]>=STUB_BASE&&pt_[i]<STUB_BASE+STUB_STRIDE*nstubs)?stubs[(pt_[i]-STUB_BASE)/STUB_STRIDE].name:"");} fprintf(stderr,"\n"); prev_ = cur_; }
          pt_[pn_&7]=target; pr_[pn_&7]=rd32(c->esp); pn_++;
          if (getenv("MAD2_WP") && !g_wp_armed && g_wp_hits < 40) {
              if (!g_wp_lo) { g_wp_lo = (u32)strtoul(getenv("MAD2_WP"), 0, 16); g_wp_hi = g_wp_lo + 4; }
              if (rd32(g_wp_lo)) { g_wp_armed = 1; mprotect((void *)(uintptr_t)(g_wp_lo & ~0xfffu), 0x1000, PROT_READ); } } }
        { u32 ra2_ = rd32(c->esp);
          if (ra2_ >= 0x403400u && ra2_ < 0x403600u)
            fprintf(stderr, "mad2-loop: target=%08x ra=%08x esp=%08x\n", target, ra2_, c->esp); }
        if (target == 0x100863a0u || target == 0x100621a0u) {
            static unsigned nu; if (nu++ < 6)
            fprintf(stderr, "mad2-upd: target=%08x esp=%08x [esp]=%08x [esp+4]=%08x [esp+8]=%08x\n", target, c->esp, rd32(c->esp), rd32(c->esp+4), rd32(c->esp+8)); }
        if (target == 0x1008f3d0u) {
            fprintf(stderr, "mad2-fmod: DSOUND-INIT args:");
            for (int q = 0; q < 13; q++) fprintf(stderr, " %08x", stack_arg(c, q));
            fprintf(stderr, " [4dc]=%08x [4d8]=%08x\n", rd32(stack_arg(c,0) ? stack_arg(c,0)-0x18+0x4dc : 0), rd32(stack_arg(c,0) ? stack_arg(c,0)-0x18+0x4d8 : 0));
        }
        if (target == 0x100012a0u) {  /* FMOD_Memory_Initialize */
            u32 mgr = rd32(0x100db458u);
            u32 head = mgr ? rd32(mgr) : 0;
            fprintf(stderr, "mad2-fmod: Memory_Initialize args %08x %08x %08x %08x %08x %08x ra=%08x"
                            " mgr=%08x head=%08x next=%08x prev=%08x\n",
                    stack_arg(c, 0), stack_arg(c, 1), stack_arg(c, 2), stack_arg(c, 3),
                    stack_arg(c, 4), stack_arg(c, 5), rd32(c->esp),
                    mgr, head, head ? rd32(head) : 0, head ? rd32(head + 4) : 0);
        }
        if (target == 0x10047f30u)    /* the allocator-dispatch method */
            fprintf(stderr, "mad2-fmod: alloc-method ecx=%08x field138=%08x ra=%08x\n",
                    c->ecx, c->ecx ? rd32(c->ecx + 0x138) : 0u, rd32(c->esp));
        if (target == 0x20035910u || target == 0x200357c0u || target == 0x200209e0u) {
            fprintf(stderr, "mad2-fmod: meta-chain %08x ra=%08x kstatic=%08x kboot=%08x\n",
                    target, rd32(c->esp), rd32(0x201967c4u), rd32(0x20195f74u));
        }
        if (target == 0x20063ed0u || target == 0x2000b980u) { /* userRegister (+ its thunk) */
            fprintf(stderr, "mad2-fmod: userRegister CALLED via=%08x reglist=%08x kstatic=%08x\n",
                    target, rd32(0x2019df78u), rd32(0x201967c4u));
        }
        if (target == 0x2005f060u)    /* the meta type-registration API */
            fprintf(stderr, "mad2-fmod: meta-register cb=%08x ra=%08x\n",
                    stack_arg(c, 3), rd32(c->esp));
        if (target == 0x20075910u)    /* igMemoryContext::allocate-ish */
            fprintf(stderr, "mad2-fmod: igalloc ecx=%08x [ecx+18]=%08x size=%08x ra=%08x"
                            " adaptor=%08x kstatic=%08x kboot=%08x singleton=%08x\n",
                    c->ecx, c->ecx ? rd32(c->ecx + 0x18) : 0u,
                    stack_arg(c, 0), rd32(c->esp),
                    rd32(0x201949c4u), rd32(0x201967c4u), rd32(0x20195f74u),
                    rd32(0x3201f234u));
      } }
    /* Scheduler quantum (the translator emits no preempt checkpoints): every
     * guest call boundary is where a single-core scheduler would eventually
     * preempt. Yield here once the GIL has been held for a quantum so a
     * computation-heavy guest thread cannot starve the producers other threads
     * are waiting on. The check itself must be nearly free: dispatch runs at
     * ~15M/s during streaming and a per-call clock read ate a whole core.
     * (With MAD2_INLINE_CACHE the cached call sites bypass the dispatcher and
     * lose the tick - the cache must stay off.) Only tick with the GIL on:
     * with it off this must not add anything per call. */
    if (mad2_gil_on()) mad2_gil_yield();
    g_trace_eip = c->eip;
    { u32 k_ = g_disp_n++ & (MAD2_RING_N-1); g_disp_ring[k_] = target; g_disp_ra[k_] = c->eip; }
    if ((++g_dhist_n & 511u) == 0) {
        g_dhist_t[(target >> 20) & 4095u]++;
        g_dhist_r[(c->eip >> 20) & 4095u]++;
    }
    /* One-shot sampler for the mystery 0xdea00000 dispatch bucket (host
     * library addresses reached as guest call targets - the Waterhole
     * livelock's hottest target). Name the caller chain + slot values. */
    if ((target & 0xfff00000u) == 0xdea00000u) {
        static unsigned dea_hits;
        if (dea_hits++ < 24)
            fprintf(stderr, "mad2-dbg: DEAMAGIC target=%08x ra=%08x esp=%08x "
                    "eax=%08x stack=%08x %08x %08x %08x\n",
                    target, c->eip, c->esp, c->eax,
                    rd32(c->esp), rd32(c->esp + 4), rd32(c->esp + 8), rd32(c->esp + 12));
    }
    if (target == 0x22054230u || (target >= COM_VT_BASE && target < COM_VT_BASE + 0x400u))
        if (MAD2_VERBOSE) fprintf(stderr, "mad2-dbg: dispatch %08x esp=%08x ra=%08x\n", target, c->esp, c->eip);
    if (g_trace_dispatch && (target >> 24) == 0x42u)
        fprintf(stderr, "mad2-trace: %08x esp=%08x ra=%08x eax=%08x\n",
                target, c->esp, c->eip, c->eax);
    if (target == 0xfffffff0u) {
        /* a translated flow returned to the host sentinel */
        if (g_guest_depth) {
            struct mad2_guest_frame *fr = &g_guest_frames[g_guest_depth - 1];
            fr->return_eax = c->eax;
            longjmp(fr->jb, 1);
        }
        fprintf(stderr, "mad2-runtime: sentinel return with no host frame\n");
        exit(52);
    }
    if (target == 0u && c->eip == 0x2a0071ceu) {
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 36;
        return;
    }
    if (!target) {
        fprintf(stderr, "mad2-runtime: target 00000000 at eip=%08x esp=%08x\n", c->eip, c->esp);
        fprintf(stderr, "  ctx: eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
                c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
        fprintf(stderr, "  stack:");
        for (u32 k = 0; k < 8; k++) fprintf(stderr, " %08x", rd32(c->esp + 4 * k));
        fprintf(stderr, "\n  dinput flag [2a03a4a4] = %02x\n", rd8(0x2a03a4a4u));
        fprintf(stderr, "  IAT[405020]=%08x [40a020]=%08x\n", rd32(0x405020), rd32(0x40a020));
        fprintf(stderr, "  IAT[405228..405240]: %08x %08x %08x %08x %08x %08x %08x\n", rd32(0x405228), rd32(0x40522c), rd32(0x405230), rd32(0x405234), rd32(0x405238), rd32(0x40523c), rd32(0x405240));
        { extern void xrc_dump_ring(u32 target); xrc_dump_ring(c->eip); }
        exit(52);
    }
    if (target == 0x0042013bc0u || target == 0x42013bc0u) {
        static unsigned chits;
        if (chits++ < 8)
            fprintf(stderr, "mad2-dbg: 42013bc0 entry esi=%08x edx=%08x vt=%08x\n",
                    c->esi, c->edx, c->esi > 0x10000 ? rd32(c->esi) : 0);
    }
    if (target == 0x00401b10u) {
        static unsigned phits;
        if (phits++ < 10) {
            u32 a0 = rd32(c->esp + 4);
            char s0[80] = {0};
            if (a0 > 0x10000) for (int k = 0; k < 70 && xrc_mem[a0 + k]; k++) s0[k] = (char)xrc_mem[a0 + k];
            fprintf(stderr, "mad2-dbg: demo level-parser entered ecx=%08x arg0=%08x=\"%s\"\n",
                    c->ecx, a0, s0);
        }
    }
#ifdef MAD2_NATIVE32
    if (mad2_native_nobjects && mad2_native_dispatch(c, target)) return;
#endif
    if (target >= STUB_BASE && target < STUB_BASE + STUB_STRIDE * nstubs) {
        imported(c, (target - STUB_BASE) / STUB_STRIDE);
        return;
    }
    /* SecuROM's packed/obfuscated region is outside the recompiled game code.
     * Its cookie/profiler hooks are not useful in a native port; return through
     * the caller instead of letting the DRM blob execute. */
    if (target >= 0x00e2d000u && target < 0x00fd14c8u) {
        fprintf(stderr, "mad2-runtime: bypassing SecuROM hook at %08x\n", target);
        if (target == 0x00e8a254u || target == 0x00e8a7c0u) {
            XFn g = translation_of(0x004021d0u);
            if (g) {
                fprintf(stderr, "mad2-runtime: SecuROM thunk -> native game_main 004021d0\n");
                g(c);
                return;
            }
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = 1;
        return;
    }
    /* The x87 CRT conversion helpers are intentionally left as overrides by
     * XRC; for bring-up return through them instead of executing an untranslated
     * guest address. */
    if (target >= 0x00403d00u && target < 0x00403e00u) {
        fprintf(stderr, "mad2-runtime: x87/CRT helper bypass at %08x\n", target);
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = 0;
        return;
    }
    /* igCore CRT error reporter: our MSVCR80 shim has no real CRT globals yet,
     * so skip the R6030 report and let the caller continue. */
    if (target >= 0x2008d7e2u && target < 0x2008d99fu) {
        fprintf(stderr, "mad2-runtime: skipping igCore CRT error reporter %08x\n", target);
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = 1;
        return;
    }
    /* XRC override functions: msvcr80's SSE2 memset (movddup) is not
     * translatable; the CRT calls it constantly. Host implementation,
     * x86 cdecl: args at [esp+4..], callee pops only the return slot. */
    if (target == 0x60068520u) {  /* _memset(dst, val, n) */
        u32 d = rd32(c->esp + 4), v = rd32(c->esp + 8), n = rd32(c->esp + 12);
        /* MAD2 watch: the igAudioContext singleton 0x80420684 loses its
         * device pointer (+0x24) somewhere between the open and the first
         * update(); report any block write that covers it. */
        if (getenv("MAD2_FMOD_TRACE") && n &&
            d <= 0x804206A8u && d + n > 0x804206A8u)
            fprintf(stderr, "mad2-fmod: memset-watch dst=%08x val=%02x n=%08x ra=%08x\n",
                    d, (unsigned)(u8)v, n, rd32(c->esp));
        if (n && n < GUEST_SIZE) memset(xrc_mem + d, (int)(u8)v, n);
        if (g_fast_ok == 1) mad2_lf_learn(1, target, 4);
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = d;
        return;
    }
    if (target == 0x60013d10u) {  /* ___udivmoddi4(a.lo,a.hi,b.lo,b.hi,*rem), cdecl */
        u64 a = rd32(c->esp + 4) | ((u64)rd32(c->esp + 8) << 32);
        u64 b = rd32(c->esp + 12) | ((u64)rd32(c->esp + 16) << 32);
        u32 rp = rd32(c->esp + 20);
        u64 q = b ? a / b : 0;
        if (rp) wr32(rp, (u32)(b ? a % b : a)), wr32(rp + 4, (u32)((b ? a % b : a) >> 32));
        c->eip = rd32(c->esp);
        c->esp += 4;
        c->eax = (u32)q;
        c->edx = (u32)(q >> 32);
        return;
    }
    if (target == 0x20076970u) {
        /* igCore memory-context pool helper (reached from igGetMemoryPool at
         * 20076d50: mov ecx,[g_ctx]; call here). The g_ctx global at 0x2019f048
         * swaps transiently during memory-context frame push/pop; a worker
         * landing in the window dereferences ecx=NULL ([ecx]/[ecx+8]) - the
         * second flaky SIGSEGV site (fault_addr 0x0/0x8, two threads at once
         * during active texture loads). Wait out the transient window; only
         * report if the context stays NULL. */
        if (!c->ecx) {
            volatile u32 *gctx = (volatile u32 *)(xrc_mem + 0x2019f048u);
            for (int i = 0; i < 2000000 && !*gctx; i++) { /* spin out the swap */ }
            if (*gctx) {
                c->ecx = *gctx;
            } else {
                static unsigned long gctx_null;
                if ((++gctx_null & 255u) == 1u)
                    fprintf(stderr, "mad2-dbg: igGetMemoryPool g_ctx stayed NULL x%lu "
                            "(context frame race); returning NULL\n", gctx_null);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4;
                return;
            }
        }
        XFn gp_orig = translation_of(target);
        if (gp_orig) { gp_orig(c); return; }
    }
    if (target == 0x2a001140u) {
        /* igDisplay!dynamicCast: reads its argument's vtable unguarded.
         * igObjectList::get(int) can return NULL (the controller list churns
         * while input is polled from another thread) and getController casts
         * the result blindly - the flaky SIGSEGV at fault_addr=NULL. C++
         * semantics: a null dynamic_cast input yields null. */
        u32 obj = stack_arg(c, 0);
        if (!obj) {
            static unsigned long dc_null_caught;
            if ((++dc_null_caught & 255u) == 1u)
                fprintf(stderr, "mad2-dbg: igDisplay!dynamicCast(NULL) caught x%lu "
                        "(controller list churn during input poll)\n", dc_null_caught);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4;
            return;
        }
        XFn dc_orig = translation_of(target);
        if (dc_orig) { dc_orig(c); return; }
    }
    if (target == 0x220b2c20u) {
        /* igGfx .CRT$XCU x87 initializer: fld FLT_MAX-as-double; call into
         * .rdata (SecuROM-era bait that never ran on Windows either); store
         * the 32-bit result to [0x221d4464], a max-range guard float the
         * renderer later copies into a camera/frustum limit. Materialize
         * sqrt(FLT_MAX), the conventional guard value. */
        *(volatile float *)(xrc_mem + 0x221d4464) = 1.8446744073709552e19f;
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x42015840u) {
        /* Win::Aspyr::GetLanguage(wchar_t *buf, unsigned size): on Windows the "Language" value the installer wrote to the
         * registry. MAD2_LANGUAGE = nl fr de it es sv pl cs ru (anything else, or unset: English). The exe turns it into
         * IG_CORE_LANGUAGE, which names the level text (<LANGUAGE>.pak) and the stream folder. */
        const char *lang = getenv("MAD2_LANGUAGE");
        if (lang && strlen(lang) == 2 && stack_arg(c, 0) && stack_arg(c, 1) >= 3) {
            u32 buf = stack_arg(c, 0);
            for (u32 k = 0; k < 3; k++) wr16(buf + 2 * k, (u16)(unsigned char)lang[k]);
            fprintf(stderr, "mad2-runtime: game language %s\n", lang);
            c->eax = buf;
            c->eip = rd32(c->esp);
            c->esp += 4;   /* cdecl */
            return;
        }
    }
    if (target == 0x420150c0u && getenv("MAD2_AWL_REAL")) {
        /* Win::Aspyr::Init: run the real init and report the answer the
         * build's launcher actually branches on.
         * The DEMO launcher compares against its Error enum 0xC
         * (cmp $0xC,%eax): reporting the raw return (1) routes it into the
         * error path - a second CoCreateInstance/parse, then
         * _com_issue_errorex and a segfault. The RETAIL launcher
         * legitimately returns 1 and must see it as-is (forcing 0xC there
         * makes it exit(0) cleanly). Key the force to the demo build; the
         * MAD2_AWL_INIT_FORCEC env overrides either way (1=force, 0=raw). */
        u32 mode = stack_arg(c, 0);
        u32 rv = call_guest(target, mode, 0, 0, 0, c->esp - 0x40000);
        const char *fc = getenv("MAD2_AWL_INIT_FORCEC");
        int force = fc ? atoi(fc) : (getenv("MAD2_DEMO") ? 1 : 0);
        fprintf(stderr, "mad2-dbg: real AWL Init(mode=%u) raw-return=%u%s\n", mode, rv,
                force ? " (forced to 0xC for the demo launcher)" : " (reported as-is)");
        if (force) rv = 0xcu;
        c->eax = rv;
        c->eip = rd32(c->esp);
        c->esp += 4;   /* cdecl: the caller pops its own arg */
        return;
    }
    if (target == 0x42032590u && getenv("MAD2_AWL_REAL")) {
        /* __com_issue_errorex/_com_raise_error: on real Windows this helper
         * THROWS _com_error and never returns — the bytes after the call
         * site (pop ecx; ret 0xc) are UNREACHABLE garbage. Returning from a
         * suppression drives the flow into that misaligned epilogue: the
         * retail walk then returns to its own ARGUMENT and dies at eip=7
         * (SIGSEGV, observed Dec 9). MAD2_COM_THROW=1 performs the real
         * MSVCPP throw through the shared SEH walker so the walk's
         * __except frame catches it and the establishment resumes; the
         * old suppress-and-return stays the default (the demo tolerates
         * the continuation, the retail does not). */
        u32 hr = rd32(c->esp + 4);
        if (getenv("MAD2_COM_THROW")) {
            /* The retail walk's error path: run the REAL C++ throw via
             * the SEH walker (mad2_cxx_throw, a verbatim copy of the
             * RaiseException 0xE06D7363 block). If a frame catches it,
             * the establishment resumes and the walk continues past the
             * failed query; uncaught, fall back to the suppression. */
            if (mad2_cxx_throw(c)) return;
            fprintf(stderr, "mad2-dbg: _com_error throw uncaught (hr=%08x); suppressing\n", hr);
        }
        static unsigned sup;
        if (sup++ < 8) {
            fprintf(stderr, "mad2-dbg: suppressing _com_issue_errorex (hr=%08x ra=%08x)\n",
                    rd32(c->esp + 4), rd32(c->esp));
            fprintf(stderr, "mad2-dbg:   ring:");
            for (int k = 6; k >= 1; k--) {
                unsigned i = (g_disp_n - (unsigned)k) & (MAD2_RING_N-1);
                fprintf(stderr, " %08x<-%08x", g_disp_ring[i], g_disp_ra[i]);
            }
            fprintf(stderr, "\n");
        }
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 12;   /* stdcall: caller's ra + 2 pushed args (ret 8) */
        return;
    }
    if (target == 0x42015fe0u || target == 0x42016370u ||
        target == 0x42015e80u || target == 0x420162c0u) {
        /* GetConfigString/GetConfigNumber (A and W): answer from the
         * alchemy.xml shim instead of AWL's empty config map. cdecl. */
        int wide = (target == 0x42015e80u || target == 0x420162c0u);
        int is_str = (target == 0x42015fe0u || target == 0x42015e80u);
        u32 nm = stack_arg(c, 0);
        char key[128] = {0};
        if (nm > 0x10000) {
            if (wide) for (int k = 0; k < 120 && rd16(nm + 2*k); k++) key[k] = (char)rd16(nm + 2*k);
            else for (int k = 0; k < 120 && xrc_mem[nm + k]; k++) key[k] = (char)xrc_mem[nm + k];
        }
        const char *v = cfg_get(key);
        if (is_str) {
            u32 out = stack_arg(c, 1), n = stack_arg(c, 2), def = stack_arg(c, 3);
            const char *src = v;
            if (!src && def > 0x10000) src = wide ? NULL : gstr(def);
            if (out && src && n) {
                if (wide) {
                    int i = 0;
                    for (; src[i] && (u32)(i + 1) < n; i++) wr16(out + 2*i, (u8)src[i]);
                    wr16(out + 2*i, 0);
                } else {
                    u32 i = 0;
                    for (; src[i] && i + 1 < n; i++) xrc_mem[out + i] = (u8)src[i];
                    xrc_mem[out + i] = 0;
                }
                c->eax = out;
            } else {
                c->eax = def;
            }
            fprintf(stderr, "mad2-dbg: config str \"%s\" -> \"%s\"\n", key, src ? src : "");
        } else {
            double defv = 0.0;
            { u32 lo = rd32(c->esp + 8), hi = rd32(c->esp + 12);
              u64 bits = ((u64)hi << 32) | lo; memcpy(&defv, &bits, 8); }
            double val = v ? strtod(v, NULL) : defv;
            c->st0 = val;
            fprintf(stderr, "mad2-dbg: config num \"%s\" -> %g\n", key, val);
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x62c04a70u && getenv("MAD2_ANGLE_STUB")) {
        /* ActorRTLib FUN_62c04a70 (GetInputMotion's angle wrap). Plain
         * thiscall: prologue 51 56 8b f1 (push ecx; push esi; mov esi,ecx)
         * and rets are pop esi; pop ecx; ret - the callee's own register
         * saves, NO stack arg (the caller passes &local in ecx; esp += 4
         * only). Normalizes the float at *ecx into [-pi, pi]: the
         * +-2pi/+-pi QWORD constants at 62c06920..938; angles past +-2pi
         * wrap through the CRT fmod import (IAT 62c06108, x87 2-arg
         * convention), in-range ones get the +-2pi snap. XRC refused it:
         * "x87 ret depth @62c04adf" (fnstsw-conditioned multi-ret x87).
         * eax = the same pointer. */
        u32 self = c->ecx;
        if (self) {
            u32 b = rd32(self); float v; memcpy(&v, &b, 4);
            float w = v;
            if (w > 6.28318548f || w < -6.28318548f) w = fmodf(w, 6.28318548f);
            if (w > 3.14159274f) w -= 6.28318548f;
            else if (w < -3.14159274f) w += 6.28318548f;
            u32 o; memcpy(&o, &w, 4); wr32(self, o);
            if (getenv("MAD2_ANGLE_TRACE")) {
                static unsigned nlog;
                unsigned k = __atomic_fetch_add(&nlog, 1, __ATOMIC_RELAXED);
                if (k < 400 && (k < 60 || !(k % 7)))
                    fprintf(stderr, "mad2-angle: self=%08x in=%g out=%g ra=%08x\n", self, v, w, rd32(c->esp));
                else if (k == 400) fprintf(stderr, "mad2-angle: (log capped)\n");
            }
        }
        c->eax = self;
        c->eip = rd32(c->esp);
        c->esp += 4; /* return address only */
        return;
    }
    if (!getenv("MAD2_AWL_REAL") &&
        (target == 0x42009ca0u || target == 0x42014bf0u || target == 0x420084b0u ||
        target == 0x420150c0u ||
        (target >= 0x420150d0u && target <= 0x420166b0u))) {
        /* AWL audio bring-up stubs (see overrides.tsv). The init tail and
         * config APIs return 0 so the engine treats audio as absent and
         * never builds/uses the audio object. Win::Aspyr::Init returns 12
         * (0xC), its Error enum's success value, so the launcher proceeds.
         * (Running real AWL init currently dies in the fake MSXML DOM.) */
        c->eax = (target == 0x420150c0u) ? 0xcu : 0;
        fprintf(stderr, "mad2-runtime: AWL stub %08x <- ra %08x -> eax=%x\n",
                target, rd32(c->esp), c->eax);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x32002270u &&
        (getenv("MAD2_AUDIO_OFF") || getenv("MAD2_IGAUDIO_SERVICE_OFF"))) {
        /* igAudio's per-frame service calls its driver object (+0x24), which
         * AWL's skipped DllMain never built. With audio optional, treat the
         * device service as absent: thiscall, no stack args, void result.
         * MAD2_IGAUDIO_SERVICE_OFF skips ONLY this service while the SoundRT
         * lifecycle (begin/update/end) stays real — the combination observed
         * to keep cutscenes advancing (skipping SoundRT update locks them). */
        c->eax = 0;
        {   /* This fires several times per frame; log only the first few. */
            static unsigned stub_logged;
            if (stub_logged++ < 5)
                fprintf(stderr, "mad2-runtime: igAudio service stub %08x\n", target);
        }
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (com_method_of(target) >= 0) {
        /* COM methods are stdcall: pop_args must pop the argument bytes.
         * g_cdecl is a per-import flag left over from whatever MSVCR80 import
         * ran last; letting it leak into COM handlers leaves self + args on
         * the guest stack and shifts every later callback frame. */
        g_cdecl = 0;
        /* A guest COM method call through one of our fake vtables.
         * Everything succeeds; CreateDevice-style out-params get a
         * fresh same-style object where the signature has one. */
        int m = com_method_of(target);
        u32 self = stack_arg(c, 0);
        /* com_method_of returns the ring-global slot; the INTERFACE-local
         * index is (entry - first_table_entry)/4. rd32(self) is the vtable
         * ADDRESS; the first magic at rd32(vt) is local slot 0. */
        int ls = m;
        if (self && rd32(self) > 0x10000) {
            u32 vtab = rd32(self);
            u32 magic0 = rd32(vtab);
            if (target >= magic0 && (target - magic0) / 4 < 512)
                ls = (int)((target - magic0) / 4);
        }
        if (g_di8_vt && self && rd32(self) == g_di8_vt) {
            static unsigned di8_log;
            if (di8_log++ < 12)
                fprintf(stderr, "mad2-runtime: DI8 method ls=%d ra=%08x esp=%08x args=%08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                        ls, c->eip, c->esp, stack_arg(c,0), stack_arg(c,1), stack_arg(c,2),
                        stack_arg(c,3), stack_arg(c,4), stack_arg(c,5), stack_arg(c,6), stack_arg(c,7),
                        stack_arg(c,8), stack_arg(c,9), stack_arg(c,10), stack_arg(c,11));
        }
#ifdef MAD2_NATIVE32
        if (self && g_d3dxbuf_vt && rd32(self)==g_d3dxbuf_vt &&
            m >= (int)g_d3dxbuf_first && m < (int)g_d3dxbuf_first + 5) {
            mad2_d3dx_buffer_dispatch(c,self,(unsigned)(m-(int)g_d3dxbuf_first),com_argc[m]);
            return;
        }
        if (self && g_d3dxct_vt && rd32(self) == g_d3dxct_vt &&
            m >= (int)g_d3dxct_first && m < (int)g_d3dxct_first + 27) {
            mad2_d3dx_dispatch(c, self, (unsigned)(m - (int)g_d3dxct_first), com_argc[m]);
            return;
        }
#endif
        if (self && rd32(self) && g_xmldoc_vt && rd32(self) == g_xmldoc_vt && m >= 0) {
            if (g_xmldoc_calls++ < 400)
                fprintf(stderr, "mad2-dbg: xmldoc slot=%d kind=%u argc=%u a1=%08x a2=%08x ra=%08x\n",
                        m, rd32(self + 4), com_argc[m], stack_arg(c, 1),
                        stack_arg(c, 2), rd32(c->esp));
            u32 kind = rd32(self + 4);
            DomNode *dn = (kind == 2 || kind == 4) ? dom_node_from_obj(self) : NULL;
            if (kind == 3) {           /* node list */
                DomNode *head = DOM_PTR(rd32(self + 8));
                u32 cur = rd32(self + 12);
                u32 cnt = 0;
                for (DomNode *t = head; t; t = t->next_sib) cnt++;
                if (ls == 8) {         /* get_length */
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, cnt);
                    c->eax = 0;
                } else if (ls == 7) {  /* get_item(i) */
                    u32 o = stack_arg(c, 1), idx = stack_arg(c, 2);
                    DomNode *t = head;
                    while (t && idx--) t = t->next_sib;
                    if (o) wr32(o, t ? dom_obj_for(t) : 0);
                    c->eax = t ? 0 : 1;
                } else if (ls == 9) {  /* nextNode */
                    u32 o = stack_arg(c, 1);
                    DomNode *t = head;
                    for (u32 k = 0; t && k < cur; k++) t = t->next_sib;
                    if (t) { wr32(self + 12, cur + 1); if (o) wr32(o, dom_obj_for(t)); c->eax = 0; }
                    else { if (o) wr32(o, 0); c->eax = 1; }
                } else if (ls == 10) { /* reset */
                    wr32(self + 12, 0);
                    c->eax = 0;
                } else {
                    c->eax = 0;
                }
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 4 && dn) {     /* named attribute map */
                DomNode *head = dn->first_child;   /* attr entries */
                if (ls == 7) {         /* getNamedItem(BSTR) */
                    u32 o = stack_arg(c, 1), nb = stack_arg(c, 2);
                    char want[96];
                    bstr_to_ansi(nb, want, sizeof want);
                    DomNode *t = head;
                    while (t && strcasecmp((char *)xrc_mem + (u32)(uintptr_t)t->name, want)) t = t->next_sib;
                    if (o) wr32(o, t ? dom_obj_for(t) : 0);
                    c->eax = t ? 0 : 1;
                } else if (ls == 10) { /* get_item(i) */
                    u32 o = stack_arg(c, 1), idx = stack_arg(c, 2);
                    DomNode *t = head;
                    while (t && idx--) t = t->next_sib;
                    if (o) wr32(o, t ? dom_obj_for(t) : 0);
                    c->eax = t ? 0 : 1;
                } else if (ls == 11) { /* get_length */
                    u32 o = stack_arg(c, 1), k = 0;
                    for (DomNode *t = head; t; t = t->next_sib) k++;
                    if (o) wr32(o, k);
                    c->eax = 0;
                } else {
                    c->eax = 0;
                }
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 2 && dn) {     /* real element/attribute node */
                switch (ls) {
                case 7: {              /* get_nodeName */
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, guest_bstr((char *)xrc_mem + (u32)(uintptr_t)dn->name));
                    c->eax = 0;
                    break; }
                case 8: {              /* get_nodeValue */
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, dn->is_attr ? guest_bstr((char *)xrc_mem + (u32)(uintptr_t)dn->value) : 0);
                    c->eax = dn->is_attr ? 0 : 1;
                    break; }
                case 11: {             /* get_parentNode */
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, dn->parent ? dom_obj_for(dn->parent) : 0);
                    c->eax = dn->parent ? 0 : 1;
                    break; }
                case 12: {             /* get_childNodes */
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, dom_list_for(dn->is_attr ? NULL : dn->first_child));
                    c->eax = 0;
                    break; }
                case 13: {             /* get_firstChild */
                    u32 o = stack_arg(c, 1);
                    DomNode *t = dn->is_attr ? NULL : dn->first_child;
                    if (o) wr32(o, t ? dom_obj_for(t) : 0);
                    c->eax = t ? 0 : 1;
                    break; }
                case 14: {             /* get_lastChild */
                    u32 o = stack_arg(c, 1);
                    DomNode *t = dn->is_attr ? NULL : dn->first_child;
                    while (t && t->next_sib) t = t->next_sib;
                    if (o) wr32(o, t ? dom_obj_for(t) : 0);
                    c->eax = t ? 0 : 1;
                    break; }
                case 15: {             /* get_previousSibling */
                    u32 o = stack_arg(c, 1);
                    DomNode *t = NULL;
                    if (dn->parent)
                        for (DomNode *k = dn->parent->first_child; k && k != dn; k = k->next_sib) t = k;
                    if (o) wr32(o, t ? dom_obj_for(t) : 0);
                    c->eax = t ? 0 : 1;
                    break; }
                case 16: {             /* get_nextSibling */
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, dn->next_sib ? dom_obj_for(dn->next_sib) : 0);
                    c->eax = dn->next_sib ? 0 : 1;
                    break; }
                case 21: {             /* appendChild(node, out) */
                    u32 ch = stack_arg(c, 1), o = stack_arg(c, 2);
                    DomNode *cnode = ch ? dom_node_from_obj(ch) : NULL;
                    if (cnode) {
                        cnode->parent = dn;
                        cnode->next_sib = NULL;
                        if (!dn->first_child) dn->first_child = cnode;
                        else { DomNode *t = dn->first_child; while (t->next_sib) t = t->next_sib; t->next_sib = cnode; }
                    }
                    if (o) wr32(o, cnode ? ch : 0);
                    c->eax = cnode ? 0 : 1;
                    break; }
                case 9: {              /* put_nodeValue(VARIANT) */
                    u32 vt = stack_arg(c, 1) & 0xffffu;
                    if (vt == 8) {
                        char vb[128];
                        bstr_to_ansi(stack_arg(c, 4), vb, sizeof vb);
                        dn->value = dom_strdup(vb);
                    }
                    c->eax = 0;
                    break; }
                case 17: {             /* get_attributes -> named map obj */
                    u32 o = stack_arg(c, 1);
                    if (o) {
                        u32 aobj = guest_alloc(16);
                        wr32(aobj, g_xmldoc_vt);
                        wr32(aobj + 4, 4);
                        wr32(aobj + 8, DOM_ID(dn));
                        wr32(aobj + 12, 0);
                        wr32(o, aobj);
                    }
                    c->eax = 0;
                    break; }
                default:
                    c->eax = 0;
                    break;
                }
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 1 && ls == 2) {   /* get_documentElement(out) */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, g_dom_root ? dom_obj_for(g_dom_root) : 0);
                c->eax = g_dom_root ? 0 : 1;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 1 && ls == 3 && g_dom_root) {
                /* getElementsByTagName(name, out list): serve the root's
                 * children; the walk filters by name via node handlers. */
                u32 o = stack_arg(c, 2);
                if (o) wr32(o, dom_list_for(g_dom_root->first_child));
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (getenv("MAD2_DOM_EAGER") && !g_dom_root) {
                /* Retail/eager DOM: parse the override XML once, on the
                 * first document-level slot call, so the walk's child and
                 * list calls (which serve g_dom_root) have a real tree. */
                const char *ov = getenv("MAD2_OVERRIDE_DIR");
                const char *gd = getenv("MAD2_GAME_DIR");
                char pth[512];
                if (ov && *ov) snprintf(pth, sizeof pth, "%s/alchemy.xml", ov);
                else snprintf(pth, sizeof pth, "%s/alchemy.xml",
                              gd && *gd ? gd : ".");
                dom_load_file(pth);
                fprintf(stderr, "mad2-runtime: eager DOM parsed %s\n", pth);
            }
            /* --- remaining document-level behavior below --- */
            if (kind == 1 && ls == 63 && getenv("MAD2_DOM_EAGER")) {
                /* readyState(out): 4 = COMPLETE (retail/eager DOM policy).
                 * The demo boots on the EARLY-ABORT policy (defaults), the
                 * retail walk requires a completed document. */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, 4);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 1 && ls == 65 && getenv("MAD2_DOM_EAGER")) {
                /* load(...): synchronous success, eager policy. */
                c->eax = 0xffffffffu;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 1 && (ls == 13 || ls == 14)) {  /* doc first/lastChild = root */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, g_dom_root ? dom_obj_for(g_dom_root) : rd32(self + 8));
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (kind == 3) {           /* node list: length 0, no items */
                if (ls == 8) {
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, 0);
                    c->eax = 0;
                } else if (ls == 7 || ls == 9) {
                    u32 o = stack_arg(c, 1);
                    if (o) wr32(o, 0);
                    c->eax = 1;
                } else {
                    c->eax = 0;
                }
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 49 || ls == 50) {   /* createTextNode / createComment */
                u32 tb = stack_arg(c, 1), o = stack_arg(c, 2);
                char tx[256];
                bstr_to_ansi(tb, tx, sizeof tx);
                DomNode *nd = dom_new();
                nd->is_attr = 0;
                nd->name = dom_strdup(ls == 49 ? "#text" : "#comment");
                nd->value = dom_strdup(tx);
                if (o) wr32(o, dom_obj_for(nd));
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 56) {             /* createNode(VARIANT type, name, ns, out) */
                u32 nb = stack_arg(c, 5), o = stack_arg(c, 7);
                char nm[96];
                bstr_to_ansi(nb, nm, sizeof nm);
                DomNode *nd = dom_new();
                nd->name = dom_strdup(nm[0] ? nm : "node");
                if (o) wr32(o, dom_obj_for(nd));
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 47) {             /* createElement(BSTR name, out) */
                u32 nb = stack_arg(c, 1), o = stack_arg(c, 2);
                char nm[96];
                bstr_to_ansi(nb, nm, sizeof nm);
                DomNode *nd = dom_new();
                nd->name = dom_strdup(nm[0] ? nm : "node");
                if (o) wr32(o, dom_obj_for(nd));
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 45) {             /* get_documentElement */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, g_dom_root ? dom_obj_for(g_dom_root) : rd32(self + 8));
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 12 || ls == 55 || ls == 36) {   /* childNodes/elements/select -> list */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, g_dom_root ? dom_list_for(g_dom_root->first_child) : g_xmllist);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 12 || ls == 55 || ls == 36) {   /* childNodes / getElementsByTagName / selectNodes -> empty list */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, g_xmllist);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 59) {             /* get_readyState -> READYSTATE_COMPLETE */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, 4);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 60) {             /* get_parseError: none */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, 0);
                c->eax = 1;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 37) {             /* selectSingleNode(BSTR): match by name */
                u32 o = stack_arg(c, 1), qb = stack_arg(c, 2);
                char q[128];
                bstr_to_ansi(qb, q, sizeof q);
                const char *nm = q;
                while (*nm == '/' || *nm == '.') nm++;
                char *sl = strrchr(nm, '/');
                if (sl) nm = sl + 1;
                DomNode *hit = NULL;
                if (g_dom_root && *nm) {
                    for (DomNode *t = g_dom_root->first_child; t; t = t->next_sib)
                        if (!strcasecmp((char *)xrc_mem + (u32)(uintptr_t)t->name, nm)) { hit = t; break; }
                    if (!hit)   /* XPath-ish query: match any section named in it */
                        for (DomNode *t = g_dom_root->first_child; t && !hit; t = t->next_sib) {
                            const char *sn = (char *)xrc_mem + (u32)(uintptr_t)t->name;
                            const char *p = q;
                            while (*p) {
                                if (!strncasecmp(p, sn, strlen(sn))) { hit = t; break; }
                                p++;
                            }
                        }
                }
                if (!hit) {
                    /* synthetic section so callers that only hr-check keep a
                     * valid object instead of dereferencing NULL */
                    hit = dom_new();
                    hit->name = dom_strdup(*nm ? nm : "section");
                    if (g_dom_root) { hit->parent = g_dom_root; hit->next_sib = g_dom_root->first_child; g_dom_root->first_child = hit; }
                    static unsigned qh;
                    if (qh++ < 12)
                        fprintf(stderr, "mad2-dbg: selectSingleNode synth for \"%s\"\n", q);
                } else {
                    static unsigned qh2;
                    if (qh2++ < 12)
                        fprintf(stderr, "mad2-dbg: selectSingleNode \"%s\" -> %s\n", q,
                                (char *)xrc_mem + (u32)(uintptr_t)hit->name);
                }
                if (o) wr32(o, hit ? dom_obj_for(hit) : 0);
                c->eax = hit ? 0 : 1;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            if (ls == 7) {              /* get_nodeName -> BSTR (root/empty) */
                u32 o = stack_arg(c, 1);
                if (o) {
                    char nm[64];
                    u32 np = self > 0x10000 ? rd32(self + 8) : 0;
                    u32 i = 0;
                    while (np > 0x10000 && i < 60 && xrc_mem[np + i]) { nm[i] = (char)xrc_mem[np + i]; i++; }
                    nm[i] = 0;
                    wr32(o, guest_bstr(nm));
                }
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            /* DOM "no such node" getters report S_FALSE (1) with a NULL
             * out-pointer the way MSXML does, so walkers stop instead of
             * dereferencing a NULL they were told was a valid node:
             * nodeValue(8), parent(11), firstChild(13), lastChild(14),
             * prevSib(15), nextSib(16). */
            if (ls == 8 || ls == 11 || ls == 13 || ls == 14 ||
                ls == 15 || ls == 16) {
                u32 o = stack_arg(c, 1);
                if (o && o > 0x10000) wr32(o, 0);
                c->eax = 1;   /* S_FALSE */
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
            /* load(58): (self, VARIANT url, VARIANT_BOOL *ok) — VARIANT by
             * value; the BSTR lives at VARIANT+8, i.e. stack_arg 4. */
            if (ls == 58) {
                char path[256] = {0};
                u32 vt = stack_arg(c, 1) & 0xffffu;
                u32 bstr = 0;
                if (vt == 8) bstr = stack_arg(c, 4);        /* VT_BSTR */
                else if (stack_arg(c, 1) > 0x10000000u) bstr = stack_arg(c, 1);
                if (bstr) bstr_to_ansi(bstr, path, sizeof path);
                if (path[0]) dom_load_file(path);
                u32 ok = stack_arg(c, 5);
                if (ok) wr16(ok, 0xffff);
                c->eax = 0;
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * com_argc[m];
                return;
            }
        }
        if (ls == 0) {
            /* IUnknown::QueryInterface(self, riid, ppv): hand back self */
            u32 ppv = stack_arg(c, 2);
            if (ppv) wr32(ppv, self);
        } else {
            /* generic getter: zero any out-param so callers don't run off
             * with stale stack garbage */
            u32 n_args = com_argc[com_method_of(target)];
            for (u32 k = 1; k < n_args; k++) {
                u32 p = stack_arg(c, k);
                if (p > 0x7fff0000u && p < 0xf0000000u) wr32(p, 0);
            }
        }
        /* IDirectInput8::CreateDevice is slot 3 (0-based) in the vtable;
         * hand out an IDirectInputDevice8A in the same style. */
        if (g_di8_vt && self && rd32(self) == g_di8_vt && ls == 3) {
            /* CreateDevice(self, rguid, ppDevice, punkOuter): three args.
             * The gamepad path in igDisplay pushes an extended frame with the
             * out pointer at arg 8; the standard keyboard/mouse path uses
             * arg 2. Serve both shapes and pop the matching word count. */
            u32 ppdev = stack_arg(c, 2);
            u32 popbytes = 16;
            if (!ppdev && stack_arg(c, 8) > 0x60000000u) {
                ppdev = c->esp + 0x34u;   /* caller's out local at lea 0x1c(esp) */
                popbytes = 40;            /* return + ten stack args */
            }
            if (ppdev) {
                u32 vt2 = g_didev_vt;
                if (!vt2) vt2 = com_vtbl_new(DIDEV8_SLOTS, argc_didev8);
                u32 dev = guest_alloc(12);
                wr32(dev, vt2);
                wr32(dev + 4, 1);
                {   /* type from the instance GUID (GUID_SysMouse 6F1D2B60 / GUID_SysKeyboard 6F1D2B61); the enumerating
                     * callback may create both devices in one go, so the last enumerated type is not enough */
                    u32 rg = stack_arg(c, 1), g0 = (rg > 0x10000u && rg < 0xf0000000u) ? rd32(rg) : 0, ty = g_di_lasttype;
                    if (g0 == 0x6f1d2b60u) ty = 2; else if (g0 == 0x6f1d2b61u) ty = 3;
                    wr32(dev + 8, ty);          /* 2=mouse, 3=keyboard */
                }
                wr32(ppdev, dev);
                if (popbytes == 40) {
                    for (u32 off = 0x20; off <= 0x50; off += 4)
                        wr32(c->esp + off, dev);
                }
                g_didev_vt = vt2;
                fprintf(stderr, "mad2-runtime: DI8 CreateDevice -> device %08x (vt %08x) esp=%08x args=%08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                    dev, vt2, c->esp, stack_arg(c,0), stack_arg(c,1), stack_arg(c,2), stack_arg(c,3),
                    stack_arg(c,4), stack_arg(c,5), stack_arg(c,6), stack_arg(c,7),
                    stack_arg(c,8), stack_arg(c,9), stack_arg(c,10), stack_arg(c,11));
            }
            c->eax = 0;                 /* DI_OK */
            pop_args(c, popbytes);
            return;
        }
        {
            /* interface-aware COM dispatch: identify the callee's vtable
             * among the ones the runtime created, then decode by slot. */
            int dslot = -1;
            u32 vtself = self ? rd32(self) : 0;
            /* IDirectInputDevice8: slot 11 is GetDeviceState. Keyboard state is
             * a 256-byte DIK array; mouse/other devices just get zeros. */
            if (vtself && vtself == g_didev_vt) {
                int s = vt_slot_of(g_didev_vt, target, DIDEV8_SLOTS);
                {
                    static unsigned devlog;
                    if (devlog++ < 40)
                        fprintf(stderr, "mad2-runtime: DI8 device method slot=%d ra=%08x tgt=%08x vt=%08x e18=%08x args=%08x %08x %08x %08x %08x\n",
                                s, c->eip, target, g_didev_vt,
                                (g_didev_vt > 0x10000u) ? rd32(g_didev_vt + 0x48u) : 0,
                                stack_arg(c,0), stack_arg(c,1), stack_arg(c,2), stack_arg(c,3), stack_arg(c,4));
                }
                if (s == 9) {                   /* GetDeviceState(cb, lpData) */
                    u32 cb = stack_arg(c, 1), lp = stack_arg(c, 2);
                    static unsigned gs_calls;
                    if (gs_calls++ < 3)
                        fprintf(stderr, "mad2-runtime: DI8 GetDeviceState cb=%u lp=%08x\n", cb, lp);
                    if (lp && cb && lp + cb <= 0xf0000000u) {
                        unsigned char *out = (unsigned char *)(xrc_mem + lp);
                        memset(out, 0, cb);
                        if (cb == 256) { extern void mad2_m1_keys(u8 *); mad2_fill_dik(out, cb); mad2_m1_keys(out); }
                        else if (rd32(self + 8) == 2 && (cb == 16 || cb == 20)) { extern void mad2_m1_mouse(u8 *); mad2_fill_dimouse(out, cb); mad2_m1_mouse(out + 12); }
                    }
                    c->eax = 0;                 /* DI_OK */
                    pop_args(c, 12);            /* self + cb + lpData */
                    return;
                }
                if (s == 25) {                  /* Poll(self): keyboards and mice have nothing to poll */
                    c->eax = 0;                 /* DI_OK */
                    pop_args(c, 4);
                    return;
                }
                if (s == 10) {                  /* GetDeviceData(self, cbObjData, rgdod, *pdwInOut, flags): buffered mode, none queued */
                    u32 pn = stack_arg(c, 3);
                    if (pn > 0x10000u && pn < 0xf0000000u) wr32(pn, 0);
                    c->eax = 0;
                    pop_args(c, 20);
                    return;
                }
                if (s == 8) {                   /* Unacquire */
                    c->eax = 0;
                    pop_args(c, 4);
                    return;
                }
                if (s == 7) {                   /* Acquire */
                    c->eax = 0;
                    pop_args(c, 4);             /* self */
                    return;
                }
                if (s == 11 || s == 13) {       /* SetDataFormat / SetCooperativeLevel */
                    c->eax = 0;                 /* DI_OK */
                    pop_args(c, s == 11 ? 8 : 12);
                    return;
                }
                if (s == 3) {                   /* GetCapabilities(DIDEVCAPS*) */
                    u32 p = stack_arg(c, 1);
                    if (p) {
                        memset(xrc_mem + p, 0, 0x2c);
                        wr32(p, 0x2c);
                        wr32(p + 4, 0x00000005u);   /* DIDC_ATTACHED|DIDC_EMULATED */
                        if (rd32(self + 8) == 3) {
                            wr32(p + 8, 256);       /* keyboard buttons */
                            wr32(p + 0x0c, 0);      /* no POVs */
                            wr32(p + 0x10, 0);      /* no axes */
                        } else {
                            wr32(p + 8, 8);         /* mouse buttons */
                            wr32(p + 0x0c, 0);      /* no POVs */
                            wr32(p + 0x10, 3);      /* X,Y,W axes */
                        }
                    }
                    c->eax = 0;
                    pop_args(c, 8);             /* self + caps */
                    return;
                }
                if (s == 15) {                  /* GetDeviceInfo(DIDEVICEINSTANCEA*) */
                    u32 p = stack_arg(c, 1);
                    u32 dt = rd32(self + 8);
                    if (p) {
                        memset(xrc_mem + p, 0, 0x244);
                        wr32(p, 0x244);
                        wr32(p + 0x24, dt);
                        if (dt == 3) {
                            wr32(p + 0x04, 0x6f1d2b61u); wr32(p + 0x08, 0xd5a011cfu);
                            wr32(p + 0x0c, 0xbfc74445u); wr32(p + 0x10, 0x53540000u);
                            snprintf((char *)(xrc_mem + p + 0x28), 260, "Keyboard");
                            snprintf((char *)(xrc_mem + p + 0x12c), 260,
                                     "Standard 101/102-Key or Microsoft Natural PS/2 Keyboard");
                        } else {
                            wr32(p + 0x04, 0x6f1d2b60u); wr32(p + 0x08, 0xd5a011cfu);
                            wr32(p + 0x0c, 0xbfc74445u); wr32(p + 0x10, 0x53540000u);
                            snprintf((char *)(xrc_mem + p + 0x28), 260, "Mouse");
                            snprintf((char *)(xrc_mem + p + 0x12c), 260, "Microsoft PS/2 Mouse");
                        }
                    }
                    c->eax = 0;
                    pop_args(c, 8);
                    return;
                }
                if (s == 14) {                  /* GetObjectInfo: not supported */
                    c->eax = 0x80070057u;       /* DIERR_OBJECTNOTFOUND */
                    pop_args(c, 16);
                    return;
                }
                if (s == 4) {                   /* EnumObjects: no objects */
                    c->eax = 0x80070015u;       /* DIERR_NOTINITIALIZED */
                    pop_args(c, 16);
                    return;
                }
                if (s == 6) {                   /* SetProperty (buffer size, axis mode, ...): accept */
                    c->eax = 0;
                    pop_args(c, 12);
                    return;
                }
                if (s == 5) {                   /* GetProperty(rguidProp, DIPROPHEADER*) */
                    u32 prop = stack_arg(c, 1), ph = stack_arg(c, 2); char nm[64];
                    c->eax = 0x80070057u;       /* only the key name is supported */
                    if (prop == 0x14u /* DIPROP_KEYNAME */ && ph > 0x10000u && ph < 0xf0000000u && rd32(ph) >= 0x218u && rd32(self + 8) == 3) {
                        if (mad2_dik_name(rd32(ph + 8), nm, sizeof nm)) {     /* DIPROPSTRING: header, then WCHAR[260] */
                            unsigned k = 0;
                            do { xrc_mem[ph + 0x10 + 2 * k] = (u8)nm[k]; xrc_mem[ph + 0x11 + 2 * k] = 0; } while (nm[k++]);
                            c->eax = 0;
                        } else c->eax = 0x80070002u;   /* DIERR_OBJECTNOTFOUND */
                        static unsigned kn; if (kn++ < 40) fprintf(stderr, "mad2-input: key name dik=%02x -> %s\n", rd32(ph + 8), c->eax ? "(none)" : nm);
                    }
                    pop_args(c, 12);
                    return;
                }
            }
            if (vtself == g_dev_vt && g_dev_vt) {
                dslot = vt_slot_of(g_dev_vt, target, 120);
                switch (dslot) {
                case 6: {  /* GetDirect3D(self, **pp) */
                    u32 pp = stack_arg(c, 1);
                    if (pp) wr32(pp, g_d3d9_obj);
                    c->eax = 0;
                    break; }
                case 7: {  /* GetDeviceCaps(self, *caps) */
                    u32 pcaps = stack_arg(c, 1);
                    if (pcaps) {
                        memset(xrc_mem + pcaps, 0, 0x108);
                        wr32(pcaps + 0x00, 1);
                        wr32(pcaps + 0x0c, 0x00000200u);
                        wr32(pcaps + 0x14, 0x08000000u);
                        wr32(pcaps + 0x1c, 0x0200c11fu);
                        wr32(pcaps + 0x20, 0x7fffffffu);
                        wr32(pcaps + 0x24, 0x000ff0ffu);
                        wr32(pcaps + 0x28, 0x0000ffffu);
                        wr32(pcaps + 0x38, 0x00000f08u);
                        wr32(pcaps + 0x3c, 0x00018b5fu);
                        wr32(pcaps + 0x40, 0x000fffffu);
                        wr32(pcaps + 0x4c, 0x0000000fu);
                        wr32(pcaps + 0x54, 0x000007ffu);
                        wr32(pcaps + 0x58, 4096);
                        wr32(pcaps + 0x5c, 4096);
                        wr32(pcaps + 0x64, 4096);
                        wr32(pcaps + 0x6c, 16);
                        wr32(pcaps + 0x88, 0x000fffffu);
                        wr32(pcaps + 0x90, 0x0000010fu);
                        wr32(pcaps + 0xb8, 0x0200);
                        wr32(pcaps + 0xbc, 0x0200);
                    }
                    c->eax = 0;
                    break; }
                case 8: {  /* GetDisplayMode(self, chain, *mode) */
                    u32 pmode = stack_arg(c, 2);
                    if (pmode) {
                        memset(xrc_mem + pmode, 0, 0x10);
                        wr32(pmode + 0x00, 1024);
                        wr32(pmode + 0x04, 768);
                        wr32(pmode + 0x08, 60);
                        wr32(pmode + 0x0c, 21);
                    }
                    c->eax = 0;
                    break; }
                case 18: case 31: case 28: case 29: {
                    /* GetBackBuffer(**pp@4) / GetRenderTarget(**pp@1) /
                     * CreateRenderTarget|DepthStencilSurface(**pp@7) */
                    u32 pp = stack_arg(c, dslot == 18 ? 4 : (dslot == 31 ? 1 : 7));
                    if (pp) {
                        u32 obj = guest_alloc(8);
                        wr32(obj, g_surf_vt);
                        wr32(obj + 4, 1);
                        wr32(pp, obj);
                    }
                    c->eax = 0;
                    break; }
                case 23: { /* CreateTexture(... **ppTexture at arg 7) */
                    u32 pp = stack_arg(c, 7);
                    if (pp) {
                        u32 obj = guest_alloc(8);
                        wr32(obj, g_tex_vt);
                        wr32(obj + 4, 1);
                        wr32(pp, obj);
                    }
                    c->eax = 0;
                    break; }
                case 26: case 27: {
                    /* CreateVertexBuffer / CreateIndexBuffer (**pp at arg 6) */
                    u32 pp = stack_arg(c, 6);
                    if (pp) {
                        u32 obj = guest_alloc(8);
                        wr32(obj, g_buf_vt);
                        wr32(obj + 4, 1);
                        wr32(pp, obj);
                    }
                    c->eax = 0;
                    break; }
                case 32: { /* GetDepthStencilSurface(self, **pp) */
                    u32 pp = stack_arg(c, 1);
                    if (pp) {
                        u32 obj = guest_alloc(8);
                        wr32(obj, g_surf_vt);
                        wr32(obj + 4, 1);
                        wr32(pp, obj);
                    }
                    c->eax = 0;
                    break; }
                default:
                    c->eax = 0;  /* D3D_OK for the rest */
                    break;
                }
                u32 n_argc = com_argc[com_method_of(target)];
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * n_argc;
                return;
            }
            if (vtself == g_surf_vt && g_surf_vt) dslot = vt_slot_of(g_surf_vt, target, 14);
            else if (vtself == g_tex_vt && g_tex_vt) dslot = vt_slot_of(g_tex_vt, target, 22);
            else if (vtself == g_buf_vt && g_buf_vt) dslot = vt_slot_of(g_buf_vt, target, 13);
            if (dslot >= 0 && (vtself == g_surf_vt || vtself == g_tex_vt || vtself == g_buf_vt)) {
                /* surface/texture/buffer methods: succeed, out-params zeroed */
                c->eax = 0;
                u32 n_argc = com_argc[com_method_of(target)];
                c->eip = rd32(c->esp);
                c->esp += 4 + 4u * n_argc;
                return;
            }
            /* Only the real IDirect3D9 object gets the adapter-method decode;
             * ungated, IDirectSound8::Initialize (slot 8) hit the
             * GetAdapterDisplayMode branch and stamped 1024x768 over whatever
             * its arg pointed to (the igAudio context: the FMOD system handle). */
            if (vtself && g_d3d9_obj && vtself == rd32(g_d3d9_obj)) {
                for (unsigned k = 0; k < 17; k++) {
                    if (rd32(vtself + 4 * k) == target) { dslot = (int)k; break; }
                }
            }
            if (dslot == 4) {          /* GetAdapterCount */
                c->eax = 1;
            } else if (dslot == 5) {   /* GetAdapterIdentifier(self,ad,flags,*id) */
                u32 pid = stack_arg(c, 3);
                if (pid) {
                    memset(xrc_mem + pid, 0, 0x2a0);
                    memcpy(xrc_mem + pid + 0x24, "Hermes Virtual D3D Adapter", 26);
                    /* D3D_IDENTIFIER: DriverVersion quad at +0x28 */
                }
                c->eax = 0;            /* D3D_OK */
            } else if (dslot == 6) {   /* GetAdapterModeCount(self, ad, fmt) */
                fprintf(stderr, "mad2-d3d: GetAdapterModeCount ad=%u fmt=%u\n", stack_arg(c,1), stack_arg(c,2));
                c->eax = 8;   /* see mad2_modes below; the game's video-settings list indexes it */
            } else if (dslot == 7) {   /* EnumAdapterModes(self, ad, fmt, index, *mode) */
                static const unsigned mad2_modes[8][2] = {
                    {640,480},{800,600},{1024,768},{1280,720},
                    {1280,1024},{1366,768},{1600,900},{1920,1080}};
                u32 idx = stack_arg(c, 3), pmode = stack_arg(c, 4);
                fprintf(stderr, "mad2-d3d: EnumAdapterModes ad=%u fmt=%u idx=%u\n", stack_arg(c,1), stack_arg(c,2), idx);
                if (idx >= 8) { c->eax = 0x8876086c; /* D3DERR_INVALIDCALL */ }
                else {
                    if (pmode) {
                        memset(xrc_mem + pmode, 0, 0x10);   /* D3DDISPLAYMODE is 16 bytes */
                        wr32(pmode + 0x00, mad2_modes[idx][0]);   /* Width */
                        wr32(pmode + 0x04, mad2_modes[idx][1]);   /* Height */
                        wr32(pmode + 0x08, 60);     /* RefreshRate */
                        wr32(pmode + 0x0c, stack_arg(c, 2) ? stack_arg(c, 2) : 21); /* Format */
                    }
                    c->eax = 0;
                }
            } else if (dslot == 8) {   /* GetAdapterDisplayMode */
                u32 pmode = stack_arg(c, 2);
                if (pmode) {
                    memset(xrc_mem + pmode, 0, 0x10);   /* D3DDISPLAYMODE is 16 bytes */
                    wr32(pmode + 0x00, 1024);
                    wr32(pmode + 0x04, 768);
                    wr32(pmode + 0x08, 60);
                    wr32(pmode + 0x0c, 21);
                }
                c->eax = 0;
            } else if (dslot == 14) {  /* GetDeviceCaps(self, ad, devtype, *caps) */
                u32 pcaps = stack_arg(c, 3);
                if (pcaps) {
                    /* Real D3DCAPS9 field offsets */
                    memset(xrc_mem + pcaps, 0, 0x108);
                    wr32(pcaps + 0x00, 1);              /* DeviceType: HAL */
                    wr32(pcaps + 0x08, 0x00000200u);   /* Caps: ReadDriverData? off */
                    wr32(pcaps + 0x0c, 0x00000200u);   /* Caps2: CanRenderIntoWindow */
                    wr32(pcaps + 0x10, 0x00000040u);   /* Caps3: DeltaParameter? */
                    wr32(pcaps + 0x14, 0x08000000u);   /* PresentationIntervals: IMMEDIATE|ONE */
                    wr32(pcaps + 0x1c, 0x0200c11fu);   /* DevCaps: HWTL|HWRASTER|... */
                    wr32(pcaps + 0x20, 0x7fffffffu);   /* PrimitiveMiscCaps: generic */
                    wr32(pcaps + 0x24, 0x000ff0ffu);   /* RasterCaps */
                    wr32(pcaps + 0x28, 0x0000ffffu);   /* ZCmpCaps: all compares */
                    wr32(pcaps + 0x38, 0x00000f08u);   /* ShadeCaps: color|alpha */
                    wr32(pcaps + 0x3c, 0x00018b5fu);   /* TextureCaps: pow2-ish? MAD2 era */
                    wr32(pcaps + 0x40, 0x000fffffu);   /* TextureFilterCaps */
                    wr32(pcaps + 0x4c, 0x0000000fu);   /* TextureAddressCaps */
                    wr32(pcaps + 0x54, 0x000007ffu);   /* LineCaps */
                    wr32(pcaps + 0x58, 4096);          /* MaxTextureWidth */
                    wr32(pcaps + 0x5c, 4096);          /* MaxTextureHeight */
                    wr32(pcaps + 0x64, 4096);          /* MaxTextureRepeat */
                    wr32(pcaps + 0x6c, 16);            /* MaxAnisotropy */
                    /* guard the tail block: MaxStreams etc. zeroed */
                    /* D3D9 shader versions live later: VertexShaderVersion
                     * at +0xb8 (0x0200 = vs_2_0), Pixel +0xbc (ps_2_0) */
                    wr32(pcaps + 0xb8, 0x0200);
                    wr32(pcaps + 0xbc, 0x0200);
                    /* fixed-function era surface/texture stage caps */
                    wr32(pcaps + 0x88, 0x000fffffu);   /* TextureOpCaps-ish */
                    wr32(pcaps + 0x90, 0x0000010fu);   /* FVFCaps: 8 lights? */
                    wr32(pcaps + 0x94, 0x00000003u);   /* MaxActiveLights-ish */
                }
                c->eax = 0;            /* D3D_OK */
                fprintf(stderr, "mad2-runtime: D3D9 GetDeviceCaps filled\n");
            } else if (dslot == 15 || dslot == 16) {  /* CreateDevice(self,ad,dev,hwnd,flags,pp,
                                          *pparams,**ppdev) */
                u32 ppdev = stack_arg(c, 6);
                if (ppdev) {
                    u32 vtd = com_vtbl_new(120, argc_d3d9dev);
                    u32 dev = guest_alloc(8);
                    wr32(dev, vtd);
                    wr32(dev + 4, 1);
                    wr32(ppdev, dev);
                    g_dev_obj = dev;
                    g_dev_vt = vtd;
                    /* resource vtables, created once */
                    if (!g_surf_vt) {
                        g_surf_vt = com_vtbl_new(14, argc_d3d9surf);
                        g_tex_vt  = com_vtbl_new(22, argc_d3d9tex);
                        g_buf_vt  = com_vtbl_new(13, argc_d3d9buf);
                    }
                    fprintf(stderr, "mad2-runtime: D3D9 CreateDevice -> device %08x (vt %08x)\n", dev, vtd);
                }
                c->eax = 0;
            }
        }
        {
            /* IDirectSound8::CreateSoundBuffer(self, desc, **ppbuf, unk):
             * hand out a fake IDirectSoundBuffer8. Slot 3. */
            u32 vtself = self ? rd32(self) : 0;
            int is_ds = 0;
            for (unsigned k = 0; k < 12; k++)
                if (vtself && rd32(vtself + 4 * k) == target) is_ds = 1;
            if (is_ds && ls == 3) {
                u32 desc = stack_arg(c, 1), ppbuf = stack_arg(c, 2);
                if (ppbuf) {
                    u32 vtb = com_vtbl_new(24, argc_dsb8);
                    u32 buf = guest_alloc(0x40);
                    u32 dflags = desc ? rd32(desc + 4) : 0, bytes = desc ? rd32(desc + 8) : 0;
                    u32 wfx = desc ? rd32(desc + 0x10) : 0;
                    wr32(buf, vtb);
                    wr32(buf + 4, 1);
                    wr32(buf + 8, bytes);                 /* size */
                    wr32(buf + 0x1c, 0x38425344u);        /* 'DSB8' */
                    wr32(buf + 0x20, dflags);
                    wr32(buf + 0x24, wfx ? rd32(wfx + 8) : 176400u);   /* byte rate */
                    wr32(buf + 0x30, wfx ? (rd32(wfx) >> 16) & 0xffffu : 2u);        /* channels */
                    u32 brate = wfx ? rd32(wfx + 4) : 44100u;
                    if (!(dflags & 1u) && g_fmod_mixrate >= 8000u && g_fmod_mixrate <= 192000u && brate != g_fmod_mixrate) {
                        /* FMOD mixes at the software rate it was given but sizes the DS buffer for 44.1k;
                         * pace and play the ring at the rate the data was really mixed at. */
                        fprintf(stderr, "mad2-runtime: DSB rate %u -> FMOD mix rate %u\n", brate, g_fmod_mixrate);
                        brate = g_fmod_mixrate;
                        wr32(buf + 0x24, brate * (wfx ? ((rd32(wfx) >> 16) & 0xffffu) : 2u) * ((wfx ? ((rd32(wfx + 12) >> 16) & 0xffffu) : 16u) / 8u));
                    }
                    wr32(buf + 0x34, brate);                                          /* sample rate */
                    wr32(buf + 0x38, wfx ? (rd32(wfx + 12) >> 16) & 0xffffu : 16u);  /* bits */
                    if (bytes && bytes <= 0x1000000u && !(dflags & 1u))
                        wr32(buf + 0x18, guest_alloc(bytes));
                    wr32(ppbuf, buf);
                    fprintf(stderr, "mad2-runtime: DS8 CreateSoundBuffer -> %08x flags=%08x bytes=%u rate=%u\n",
                            buf, dflags, bytes, rd32(buf + 0x24));
                }
                c->eax = 0;
            }
        }
        {   /* IDirectSound8::GetCaps (slot 4) / GetSpeakerConfig (slot 8): report a plain
             * stereo 16-bit device. Left unanswered, FMOD's getDriverCaps never wrote its
             * control-panel speaker mode and the caller consumed an uninitialised stack slot. */
            u32 vtself2 = (self > 0x10000u && self < 0xf0000000u) ? rd32(self) : 0;
            int is_ds2 = vtself2 && mad2_is_ds8_vt(vtself2);
            if (is_ds2 && ls == 4) {
                u32 caps = stack_arg(c, 1);
                if (caps && rd32(caps) >= 96) {
                    u32 sz = rd32(caps); memset(xrc_mem + caps, 0, sz); wr32(caps, sz);
                    wr32(caps + 4, 0x00000a1au);     /* PRIMARYSTEREO|PRIMARY16BIT|CONTINUOUSRATE|SECONDARYSTEREO|SECONDARY16BIT */
                    wr32(caps + 8, 100); wr32(caps + 12, 200000);   /* min/max secondary sample rate */
                    wr32(caps + 16, 32); wr32(caps + 20, 32); wr32(caps + 24, 32);     /* max buffers */
                    wr32(caps + 0x1c, 32); wr32(caps + 0x2c, 32);
                    wr32(caps + 0x30, 0x7fffffffu); wr32(caps + 0x34, 0x7fffffffu);
                    wr32(caps + 0x38, 0x7fffffffu); wr32(caps + 0x3c, 0x7fffffffu);
                }
                c->eax = 0; c->eip = rd32(c->esp); c->esp += 4 + 4u * com_argc[m]; return;
            }
            if (is_ds2 && ls == 8) {
                u32 pcfg = stack_arg(c, 1);
                if (pcfg) wr32(pcfg, 4u);            /* DSSPEAKER_STEREO */
                c->eax = 0; c->eip = rd32(c->esp); c->esp += 4 + 4u * com_argc[m]; return;
            }
        }
        if (self > 0x10000 && rd32(self + 0x1c) == 0x38425344u && ls >= 0) {
            /* fake IDirectSoundBuffer8: real-time play cursor over a backing buffer.
             * obj: +8 size +c playing +10 start(ns) +14 start pos +18 backing
             *      +24 byterate +28 looping */
            u32 size = rd32(self + 8), rate = rd32(self + 0x24) ? rd32(self + 0x24) : 176400u;
            struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
            u64 now = (u64)ts.tv_sec * 1000000000ull + ts.tv_nsec;
            u32 hr = 0;
            u32 pos = rd32(self + 0x14);
            if (rd32(self + 0xc) && size) {
                u64 adv = ((now - ((u64)rd32(self + 0x10) | ((u64)rd32(self + 0x2c) << 32))) * rate) / 1000000000ull;
                pos = (u32)((rd32(self + 0x14) + adv) % size);
            }
            if (getenv("MAD2_DSB_LOG")) { static unsigned cnt_[24]; if (ls < 24 && (cnt_[ls]++ < 3 || cnt_[ls] % 2000 == 0))
                fprintf(stderr, "mad2-dsb: buf=%08x slot=%d n=%u size=%u playing=%u pos=%u\n", self, ls, cnt_[ls], size, rd32(self + 0xc), pos); }
            if (ls == 19) {   /* repair: FMOD's mixer leaves frame 0 of every 1024-frame output block as exact zero (root cause not found;
                               * see FMOD-STATUS.md). On loud material that is a click 47x/s = constant hiss. Replace such a frame
                               * with the average of its neighbours. MAD2_DSB_NOFIX=1 disables. */
                static int fix_ = -1; static unsigned long nfix_;
                if (fix_ < 0) fix_ = getenv("MAD2_DSB_NOFIX") == NULL;
                u32 back_ = rd32(self + 0x18);
                for (int sg = 0; fix_ && sg < 2; sg++) {
                    u32 p = stack_arg(c, 1 + 2 * sg), nb = stack_arg(c, 2 + 2 * sg);
                    if (!p || !back_ || nb < 8 || p < back_ || p + nb > back_ + size) continue;
                    int16_t *f0 = (int16_t *)(xrc_mem + p);
                    if (f0[0] != 0 || f0[1] != 0) continue;
                    const int16_t *pv = (p == back_) ? (const int16_t *)(xrc_mem + back_ + size - 4) : (const int16_t *)(xrc_mem + p - 4);
                    const int16_t *nx = f0 + 2;
                    if ((pv[0] == 0 && pv[1] == 0) || (nx[0] == 0 && nx[1] == 0)) continue;   /* real silence/edge: leave */
                    f0[0] = (int16_t)(((int)pv[0] + (int)nx[0]) / 2); f0[1] = (int16_t)(((int)pv[1] + (int)nx[1]) / 2);
                    if (!(nfix_++ % 20000)) fprintf(stderr, "mad2-runtime: repaired %lu zeroed block-start frames\n", nfix_);
                }
            }
            switch (ls) {
            case 0: { u32 ppv = stack_arg(c, 2); if (ppv) wr32(ppv, 0); hr = 0x80004002u; break; }   /* E_NOINTERFACE: no 3D listener/FX */
            case 1: wr32(self + 4, rd32(self + 4) + 1); hr = rd32(self + 4); break;
            case 2: hr = rd32(self + 4) ? (wr32(self + 4, rd32(self + 4) - 1), rd32(self + 4)) : 0; break;
            case 3: { u32 pc = stack_arg(c, 1); if (pc) { memset(xrc_mem + pc, 0, 16);
                        wr32(pc, 16); wr32(pc + 4, rd32(self + 0x20)); wr32(pc + 8, size); } break; }
            case 4: { u32 pp = stack_arg(c, 1), pw = stack_arg(c, 2);
                      u32 lead = size ? (rate / 20) % size : 0;   /* write cursor 50 ms ahead */
                      if (pp) wr32(pp, pos);
                      if (pw) wr32(pw, size ? (pos + lead) % size : 0); break; }
            case 5: { u32 w = stack_arg(c, 3); if (w) wr32(w, 0);
                      fprintf(stderr, "mad2-runtime: DSB GetFormat self=%08x p=%08x cb=%u (unfilled)\n", self, stack_arg(c, 1), stack_arg(c, 2)); break; }
            case 9: { u32 st = stack_arg(c, 1); if (st) wr32(st, rd32(self + 0xc) ? (1u | (rd32(self + 0x28) ? 4u : 0u)) : 0u); break; }
            case 11: { /* Lock(off, bytes, **p1, *b1, **p2, *b2, flags) */
                u32 off = stack_arg(c, 1), nb = stack_arg(c, 2);
                u32 pp1 = stack_arg(c, 3), pb1 = stack_arg(c, 4), pp2 = stack_arg(c, 5), pb2 = stack_arg(c, 6);
                u32 fl = stack_arg(c, 7), back = rd32(self + 0x18);
                g_sink_locks++; if (off < size) { g_sink_lockend = (off + nb) % size; g_sink_lockns = mad2_sink_now_ns(); }
                { static int rl_ = -1; static unsigned rc_; if (rl_ < 0) rl_ = getenv("MAD2_DSB_ZEROS") != NULL;
                  if (rl_ && rc_++ < 3) fprintf(stderr, "mad2-zero: Lock wrapper caller = %08x\n", rd32(c->esp + 0x28)); }
                { static int ll_ = -1; static unsigned lc_; if (ll_ < 0) ll_ = getenv("MAD2_DSB_LOCKLOG") != NULL;
                  if (ll_ && lc_++ < 400 && lc_ > 150) fprintf(stderr, "mad2-lock: #%u off=%u (frame %u) bytes=%u (%u frames) flags=%x pos=%u(frame %u)\n", lc_, off, off / 4, nb, nb / 4, fl, pos, pos / 4); }
                if (!back || !size) { hr = 0x88780032u; break; }          /* DSERR_INVALIDCALL-ish */
                if (fl & 2u) { off = 0; nb = size; }
                if (off >= size || nb > size) { hr = 0x80070057u; break; }
                if (off + nb <= size) {
                    if (pp1) wr32(pp1, back + off); if (pb1) wr32(pb1, nb);
                    if (pp2) wr32(pp2, 0); if (pb2) wr32(pb2, 0);
                } else {
                    u32 first = size - off;
                    if (pp1) wr32(pp1, back + off); if (pb1) wr32(pb1, first);
                    if (pp2) wr32(pp2, back); if (pb2) wr32(pb2, nb - first);
                }
                break; }
            case 12: { /* Play(res, prio, flags) */
                u32 fl = stack_arg(c, 3);
                wr32(self + 0x14, pos);
                wr32(self + 0x10, (u32)now); wr32(self + 0x2c, (u32)(now >> 32));
                wr32(self + 0xc, 1); wr32(self + 0x28, (fl & 1u) ? 1u : 0u);
                mad2_sink_play(self, (fl & 1u) != 0);
                break; }
            case 13: wr32(self + 0x14, size ? stack_arg(c, 1) % size : 0);
                     wr32(self + 0x10, (u32)now); wr32(self + 0x2c, (u32)(now >> 32)); break;
            case 14: { u32 w = stack_arg(c, 1);
                      if (w) fprintf(stderr, "mad2-runtime: DSB SetFormat self=%08x tag=%u ch=%u rate=%u bytes/s=%u bits=%u\n", self, rd32(w) & 0xffff, rd32(w) >> 16, rd32(w + 4), rd32(w + 8), rd32(w + 12) >> 16);
                      if (w) wr32(self + 0x24, rd32(w + 8) ? rd32(w + 8) : 176400u); break; }
            case 18: wr32(self + 0x14, pos); wr32(self + 0xc, 0); break;
            case 19: {   /* Unlock(p1,b1,p2,b2) -- MAD2_DSB_ZEROS=1: histogram of where all-zero frames sit inside each unlocked block */
                static int zon_ = -1; if (zon_ < 0) zon_ = getenv("MAD2_DSB_ZEROS") != NULL;
                if (zon_) { static unsigned ucall_; if (ucall_++ < 3) fprintf(stderr, "mad2-zero: Unlock#%u wrapper caller=%08x p1=%08x b1=%u p2=%08x b2=%u backing=%08x\n", ucall_, rd32(c->esp + 0x28), stack_arg(c, 1), stack_arg(c, 2), stack_arg(c, 3), stack_arg(c, 4), rd32(self + 0x18)); }
                if (zon_) { static unsigned nblk_, z0_, zl_, zmid_, zz1_, zlast1_; static unsigned long zpos_[1024 / 64 + 1];
                    for (int seg = 0; seg < 2; seg++) {
                        u32 p = stack_arg(c, 1 + 2 * seg), nb = stack_arg(c, 2 + 2 * seg);
                        if (!p || nb != 4096) continue;
                        const int16_t *fr = (const int16_t *)(xrc_mem + p); nblk_++;
                        int loud = 0; for (int i = 0; i < 1024; i++) if (abs(fr[2*i]) > 1500) { loud = 1; break; }
                        if (!loud) { nblk_--; continue; }
                        for (u32 i = 0; i < 1024; i++) if (fr[2*i] == 0 && fr[2*i+1] == 0) { zpos_[i / 64]++; if (i == 0) z0_++; else if (i == 1023) zl_++; else zmid_++; }
                        if (nblk_ % 200 == 0) { fprintf(stderr, "mad2-zero: loud blocks=%u  zero-frame at first=%u last=%u middle=%u ; per-64-frame bins:", nblk_, z0_, zl_, zmid_);
                            for (int b = 0; b < 16; b++) fprintf(stderr, " %lu", zpos_[b]); fprintf(stderr, "\n"); }
                    } }
                break; }
            default: break;
            }
            c->eax = hr;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return;
        }
        if (g_di8_vt && self && rd32(self) == g_di8_vt && ls == 4) {
            /* IDirectInput8::EnumDevices(self, devType, lpCallback, pvRef, flags):
             * present one matching device. The engine enumerates mouse (2) and
             * keyboard (3) separately; presenting a mouse for a keyboard query
             * made igDisplay's keyboard controller construct from the wrong
             * instance and crash. */
            u32 devtype = stack_arg(c, 1);
            u32 cb = stack_arg(c, 2), ref = stack_arg(c, 3);
            g_di_lasttype = devtype;
            /* igDisplay's mouse/keyboard enumeration callback is a thiscall
             * member that reads its context from ECX; DirectInput does not
             * guarantee that register, and our direct call crashed inside
             * createKeyboardControllers. Until the context ABI is proven, do
             * not invoke it: the engine still boots and polls XInput (slot 3)
             * for gameplay input, while WM_KEY messages drive the front end.
             * Set MAD2_DI_ENUM=1 to enable the historical callback path. */
            /* Safe subset: the existence probe (0x2a007450: sets the device-present flag, returns STOP) and findMouse
             * (0x2a006ff0: copies the instance GUID) are plain stdcall(lpddi, pvRef) functions, so call them even without
             * MAD2_DI_ENUM. Without the probe the window records "no mouse / no keyboard" and the engine drops native
             * keyboard+mouse handling. The controller-building callbacks stay off unless MAD2_DI_ENUM is set.
             * MAD2_DI_NOENUM=1 turns the safe subset off again. */
            int safe_cb = !getenv("MAD2_DI_NOENUM");   /* native keyboard/mouse enumeration (devtype 2/3) on by default */
            if (cb && (getenv("MAD2_DI_ENUM") || safe_cb) && devtype != 4u) {
                /* DIDEVICEINSTANCEA: dwSize(0x244), guidInstance(16),
                 * guidProduct(16), dwDevType, tszInstanceName[260],
                 * tszProductName[260], guidFFDriver(16), wUsagePage, wUsage. */
                u32 di = guest_alloc(0x244 + 0x20);
                memset(xrc_mem + di, 0, 0x244 + 0x20);
                wr32(di, 0x244);
                wr32(di + 0x24, devtype);
                if (devtype == 3) {              /* DIDEVTYPE_KEYBOARD */
                    /* GUID_DEVCLASS_KEYBOARD-ish product GUID + unique instance */
                    wr32(di + 0x04, 0x6f1d2b61u); wr32(di + 0x08, 0xd5a011cfu);
                    wr32(di + 0x0c, 0xbfc74445u); wr32(di + 0x10, 0x53540000u);
                    wr32(di + 0x14, 0x6f1d2b61u); wr32(di + 0x18, 0xd5a011cfu);
                    wr32(di + 0x1c, 0xbfc74445u); wr32(di + 0x20, 0x53540000u);
                    snprintf((char *)(xrc_mem + di + 0x28), 260, "Keyboard");
                    snprintf((char *)(xrc_mem + di + 0x12c), 260,
                             "Standard 101/102-Key or Microsoft Natural PS/2 Keyboard");
                } else if (devtype == 4) {       /* DIDEVTYPE_JOYSTICK */
                    wr32(di + 0x04, 0x6f1d2b70u); wr32(di + 0x08, 0xd5a011cfu);
                    wr32(di + 0x0c, 0xbfc74445u); wr32(di + 0x10, 0x53540000u);
                    wr32(di + 0x14, 0x6f1d2b70u); wr32(di + 0x18, 0xd5a011cfu);
                    wr32(di + 0x1c, 0xbfc74445u); wr32(di + 0x20, 0x53540000u);
                    snprintf((char *)(xrc_mem + di + 0x28), 260, "Gamepad");
                    snprintf((char *)(xrc_mem + di + 0x12c), 260,
                             "SDL Virtual Gamepad");
                } else {                          /* DIDEVTYPE_MOUSE */
                    wr32(di + 0x04, 0x6f1d2b60u); wr32(di + 0x08, 0xd5a011cfu);
                    wr32(di + 0x0c, 0xbfc74445u); wr32(di + 0x10, 0x53540000u);
                    wr32(di + 0x14, 0x6f1d2b60u); wr32(di + 0x18, 0xd5a011cfu);
                    wr32(di + 0x1c, 0xbfc74445u); wr32(di + 0x20, 0x53540000u);
                    snprintf((char *)(xrc_mem + di + 0x28), 260, "Mouse");
                    snprintf((char *)(xrc_mem + di + 0x12c), 260,
                             "Microsoft PS/2 Mouse");
                }
                mad2_di_ref = rd32(0x2a03a480u) + 4u;   /* callback expects the manager subobject whose +4 is the controller list */
                u32 rv = call_guest_ecx(cb, ref ? rd32(ref) : 0, di, ref, ref, 0, c->esp - 0x400);
                if (ref) {
                    u32 mgr = rd32(ref);
                    if (mgr > 0x10000 && mgr < 0xf0000000u) {
                        u32 lst = rd32(mgr + 8);
                        if (lst > 0x10000 && lst < 0xf0000000u) {
                            u32 arr = rd32(lst + 0x14);
                            fprintf(stderr, "mad2-runtime: DI8 post-cb mgr=%08x list=%08x vt=%08x cnt=%u cap=%u arr=%08x a0=%08x\n",
                                    mgr, lst, rd32(lst), rd32(lst + 8), rd32(lst + 0xc), arr,
                                    (arr > 0x10000 && arr < 0xf0000000u) ? rd32(arr) : 0);
                        }
                    }
                }
                fprintf(stderr, "mad2-runtime: DI8 EnumDevices type=%u cb=%08x -> %08x\n",
                        devtype, cb, rv);
            }
        }
        c->eax = 0;   /* DI_OK for everything */
        int m2 = com_method_of(target);
        c->eip = rd32(c->esp);
        c->esp += 4 + 4u * (m2 >= 0 && m2 < (int)COM_MAX_METHODS ? com_argc[m2] : 1u);
        if (getenv("MAD2_FMOD_TRACE"))
            fprintf(stderr, "mad2-com: ret target=%08x ls=%d m2=%d argc=%u -> eip=%08x esp=%08x\n", target, ls, m2, m2>=0?com_argc[m2]:0u, c->eip, c->esp);
        return;
    }
    if (target == 0x20071420u) {
        /* igGetCPUCaps(level): the translated SEH/case chain is fragile
         * (shared epilogues entered mid-body). The host CPU trivially has
         * every 2006-era capability: report level 2 (callers test
         * (eax-1) <= 1 for the fast path). cdecl: caller cleans the arg. */
        c->eax = 2;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x20071bbdu) {
        /* igCore __SEH_epilog4 (called INDIRECTLY, so the dispatch's RA
         * slot shifts the byte-coded pops). Perform the epilogue from the
         * frame pointer deterministically: restore edi/esi/ebx from the
         * prologue's pushes, return to [ebp+4], and skip the fs:0 unlink
         * (no real SEH chain runs in this runtime). */
        u32 ebp = c->ebp;
        c->edi = rd32(ebp - 0x0c);
        c->esi = rd32(ebp - 0x10);
        c->ebx = rd32(ebp - 0x14);
        c->eip = rd32(ebp + 4);
        c->esp = ebp + 8;
        c->ebp = rd32(ebp);
        return;
    }
    /* The old redirect of igCore's static-CRT getptd (0x20084c23/0x20084af5)
     * to msvcr80's _getptd is removed: msvcr80's CRT is not initialized when
     * igCore (first in load order) calls it, and the layouts/states are
     * per-module. Each module's own static CRT now runs with honest
     * TLS/FLS handlers and its own __mtinit state. */
    if (getenv("MAD2_ANY_LEVEL") && c->esp > 0x10000u && rd32(c->esp) == 0x00401b82u &&
        target >= 0x60000000u && target < 0x70000000u && rd32(c->esp + 4) == 0) {
        /* demo exe startLevel whitelist (00401b10): call exit(0) via msvcr80 on a
         * non-demo level name; skip it so retail level names run. */
        fprintf(stderr, "mad2-runtime: MAD2_ANY_LEVEL: skipped demo level-whitelist exit (target %08x)\n", target);
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;   /* return only; the caller's push 0 is a cdecl arg it pops itself */
        return;
    }
    if (target == 0x2a00b160u && c->ecx > 0x10000u && !getenv("MAD2_NO_PATCH_MOUSE_WITH_PAD")) {
        /* NON-VANILLA PATCH (mouse + pad together): igWin32UnifiedController::usingMouseAsAltStick(this).
         * The camera code (ViewportRTLib 63009a4e) reads the mouse-look axis pair 3 only when this is true, and
         * vanilla answers for the "current" controller, which a pad stick takes over. Say yes while the mouse/trackpad
         * moved in the last 250 ms; the getAxis(3) read is then answered by the kb/mouse controller (below). */
        struct timespec mts; clock_gettime(CLOCK_MONOTONIC, &mts);
        unsigned long long now = (unsigned long long)mts.tv_sec * 1000000000ull + mts.tv_nsec;
        if (g_mouse_move_ns && now - g_mouse_move_ns < 250000000ull) {
            static unsigned nl; if (nl++ < 5) fprintf(stderr, "mad2-patch: usingMouseAsAltStick -> 1 (mouse moved, current=%d)\n", (int)rd32(c->ecx + 0x360));
            c->eax = 1; c->eip = rd32(c->esp); c->esp += 4; return;
        }
    }
    if (target == 0x2e00f1d0u && getenv("MAD2_TRACE_MOUSEMOTION")) {
        fprintf(stderr, "mad2-mouse: mouseMotion this=%08x ra=%08x args=%08x %08x %08x %08x %08x cb@+54=%08x win=%08x\n", c->ecx, rd32(c->esp),
                stack_arg(c,0), stack_arg(c,1), stack_arg(c,2), stack_arg(c,3), stack_arg(c,4), rd32(rd32(0x2a03a49cu) + 0x54u), rd32(0x2a03a49cu));
    }
    if (target == 0x62c01ed0u && getenv("MAD2_TRACE_ACT")) {
        /* ActorRTInfoManager::activationMsgHandler(igMessage*): +8 new state, +0xc placement, state @placement+0xa0 */
        u32 m = rd32(c->esp + 4), info = m > 0x10000u ? rd32(m + 0xc) : 0;
        static unsigned nact;
        fprintf(stderr, "mad2-act: #%u info=%08x new=%d cur=%d\n", ++nact, info,
                (int)rd32(m + 8), info > 0x10000u ? (int)rd32(info + 0xa0) : -1);
    }
    if (target == 0x62801e40u && getenv("MAD2_HAVOK_WAIT")) {
        /* havokLinkCommonLib read callback. Havok polls the open work item
         * right after igFileContext::open; on Windows it is already complete
         * (status byte +0x23 == 2), here the file thread has not finished yet,
         * so the callback returns 0 and Havok closes + reopens forever. Give
         * the open a bounded time to complete first. */
        u32 a1 = rd32(c->esp + 4), item = a1 ? rd32(a1) : 0;
        if (item > 0x10000u && rd8(item + 0x20) == 1) {
            int ms = atoi(getenv("MAD2_HAVOK_WAIT")), k = 0;
            while (ms > 0 && rd8(item + 0x23) == 0 && k < ms * 2) { usleep(500); k++; }
            if (getenv("MAD2_HAVOK_WAIT_LOG")) {
                static unsigned nlog;
                if (nlog++ < 40) fprintf(stderr, "mad2-havokwait: waited %d x0.5ms status=%u\n", k, rd8(item + 0x23));
            }
        }
    }
    if (target == 0x2402fd40u || target == 0x2402fd5du) {
        /* igMath's MSVC CRT sqrt helpers (__CIsqrt and the control-word
         * wrapper). XRC cannot translate their dynamic x87 paths, and the
         * callers declare them x87_helper 1 1 in xrc.cfg, so the value
         * arrives in c->fa[0] and the result leaves in c->st0. */
        double v = c->fa[0];
        if (g_fast_ok == 1) mad2_lf_learn(1, target, 3);
        c->st0 = v < 0.0 ? __builtin_nan("") : __builtin_sqrt(v);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x2602f8d6u) {
        /* igSg's x87 _ftol2 slow path (fld st0 / fistp qword). XRC cannot
         * translate it (implicit st0 operand), callers pass the value in
         * c->fa[0] and take the 64-bit truncation in edx:eax. */
        double v = c->fa[0];
        long long r = (v >= 9223372036854775808.0 || v < -9223372036854775808.0 || v != v)
                          ? (long long)0x8000000000000000ull : (long long)v;
        c->eax = (u32)(unsigned long long)r;
        c->edx = (u32)((unsigned long long)r >> 32);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x6300bae0u) {
        /* ViewportRTLib's MSVC _ftol2 (fstp/stmxcsr/cvttsd2si). Truncate the
         * x87 value delivered in c->fa[0] and return it in eax. */
        double v = c->fa[0];
        c->eax = (v >= 2147483648.0 || v < -2147483648.0) ? 0x80000000u : (u32)(s32)v;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x600271a0u || target == 0x60027290u) {
        /* msvcr80's internal __initterm / __initterm_e(pfnbegin, pfnend):
         * walk the C initializer table and call each entry. Doing it here
         * avoids two extents that Ghidra ends mid-body, and it is exactly
         * what the functions do. Cdecl: the caller pops the arguments.
         * Range-gate + per-invoke esp restore: observed walks with garbage
         * bounds (p=8) invoke pseudo-entries whose ret-N eats the frame
         * ("bad return from 4200f69d" during real-AWL boot). */
        u32 p = rd32(c->esp + 4), end = rd32(c->esp + 8);
        if (p >= 0x10000u && end > p && end - p <= 0x10000u) {
            for (; p < end; p += 4) {
                u32 fn = rd32(p);
                if (fn) {
                    u32 saved_esp = c->esp;
                    invoke_guest(c, fn);
                    c->esp = saved_esp;
                }
            }
        }
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (target == 0x6002c090u || target == 0x60042f70u) {
        /* msvcr80's internal __lock / __unlock: `void __cdecl _lock(int)`.
         * They index a lock table its DllMain builds. Cdecl means the caller
         * pops the argument, so only the return address is consumed here;
         * popping the argument too drifts the caller's stack by 4. */
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
#ifdef MAD2_NATIVE32
    if (getenv("MAD2_AUDIO_OFF") &&
        (target == 0x62401d30u || (target == 0x624036b0u && !getenv("MAD2_SOUNDRT_UPDATE")) || target == 0x62402eb0u)) {
        /* SoundRT manager lifecycle (begin / update / end). With audio off the
         * engine must not build an FMOD backend, but igAudioContext::open only
         * reports failure: the manager would still be scheduled and later walk
         * listener paths that pass a null backend handle to FMOD. Gate the
         * manager lifecycle itself. All three are thiscall, plain `ret`, no
         * stack arguments. This is a staged audio-off path: it does not claim
         * to preserve sound commands, SoundInfo state or Bink audio. */
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
#endif
    if (target == 0x2a03ff00u) {   /* dummy controller method: return 0 */
        { static unsigned cbk; if (cbk++ < 20)
            fprintf(stderr, "mad2-dbg: dummy key cb a0=%08x a1=%08x this=%08x\n",
                    stack_arg(c,0), stack_arg(c,1), c->ecx); }
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 8;               /* return + the one pushed argument */
        return;
    }
    if (target == 0u && c->eip == 0x2a0071ceu) {
        /* The gamepad path's CoSetProxyBlanket IAT slot is still zero even
         * though the import is known; complete the stdcall inline. */
        c->eax = 0;
        c->eip = rd32(c->esp);
        c->esp += 36;                 /* return + 8 args */
        return;
    }
    if (target < 0x10000u) {
        fprintf(stderr, "mad2-runtime: low dispatch target=%08x eip=%08x esp=%08x\n  stack:",
                target, c->eip, c->esp);
        for (u32 k = 0; k < 10; k++) fprintf(stderr, " %08x", rd32(c->esp + 4 * k));
        fprintf(stderr, "\n  regs: eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
                c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
        if (c->edi > 0x10000 && c->edi < 0xf0000000u) {
            u32 lst = rd32(c->edi + 8);
            fprintf(stderr, "  IAT get=%08x append=%08x release=%08x\n",
                rd32(0x2a01c2c4), rd32(0x2a01c2a8), rd32(0x2a01c2d8));
        fprintf(stderr, "  manager[%08x]: +8(list)=%08x", c->edi, lst);
            if (lst > 0x10000 && lst < 0xf0000000u) {
                u32 arr = rd32(lst + 4), cnt = rd32(lst + 8);
                fprintf(stderr, " list[%08x] vt=%08x arr=%08x count=%u", lst, rd32(lst), arr, cnt);
                if (arr > 0x10000 && arr < 0xf0000000u) {
                    fprintf(stderr, " arr[0..3]=%08x %08x %08x %08x",
                            rd32(arr), rd32(arr+4), rd32(arr+8), rd32(arr+12));
                }
            }
            fprintf(stderr, "\n");
        }
        exit(53);
    }
    if (mad2_ftol2_pattern(c, target)) { if (g_fast_ok == 1) mad2_lf_learn(1, target, 2); return; }
    if (target == 0x5a22c856u) {
        /* x87 slow path of MSVC's _ftol2 (reached when the CRT's SSE2 flag is
         * clear): convert st0 to a 32-bit int. Fallback for direct/indirect
         * callers that bypass the fast-path dispatcher. */
        double v = c->fa[0];
        s64 r = (v >= 9223372036854775808.0 || v < -9223372036854775808.0) ? (s64)0x8000000000000000ull : (s64)v;
        c->eax = (u32)r; c->edx = (u32)((u64)r >> 32);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    if (mad2_crt_helpers(c, target)) return;
    if (mad2_crt_math(c, target)) { if (g_fast_ok == 1) mad2_lf_learn(1, target, 0); return; }
    if ((target == 0x2a00ae40u || target == 0x2a00b160u || target == 0x2a008280u) && getenv("MAD2_TRACE_CTRL")) {
        static struct { u32 t, ra, ix; unsigned n; } rs[64]; static int nrs;
        u32 ra = rd32(c->esp), ix = target == 0x2a00ae40u ? stack_arg(c, 0) : 99;
        int k = 0; for (; k < nrs; k++) if (rs[k].t == target && rs[k].ra == ra && rs[k].ix == ix) break;
        if (k == nrs && nrs < 64) { rs[nrs].t = target; rs[nrs].ra = ra; rs[nrs].ix = ix; nrs++; fprintf(stderr, "mad2-ctrl: NEW caller of %08x pair=%u from %08x\n", target, ix, ra); }
        if (k < 64) rs[k].n++;
    }
    if (target == 0x2a00ae40u && getenv("MAD2_TRACE_CTRL")) { static unsigned cnt[8], tot; u32 ix = stack_arg(c, 0); if (ix < 8) cnt[ix]++;
        if (++tot % 600 == 0) fprintf(stderr, "mad2-ctrl: getAxis calls pair0=%u pair1=%u pair2=%u pair3=%u cur=%d\n", cnt[0], cnt[1], cnt[2], cnt[3], (int)rd32(c->ecx + 0x360)); }
    if (target == 0x2a00ae40u && c->ecx > 0x10000u && !getenv("MAD2_NO_PATCH_MOUSE_WITH_PAD")) {
        /* NON-VANILLA PATCH (mouse + pad together), part 2: the unified controller switches "current" to the
         * keyboard/mouse controller as soon as the mouse moves, which silences the pad (its buttons and sticks are no
         * longer copied). While a pad has been in use in the last 1.5 s, and the mouse has no button down, keep the pad
         * current. Mouse look still arrives via axis pair 3 (below). Pads are the 0x2a01dd14 objects; raw state:
         * +0x1e8 buttons, +0x1ea/b triggers, +0x1ec..+0x1f2 int16 LX LY RX RY. */
        static u64 t_pad; static u32 pad_idx;
        struct timespec pts; clock_gettime(CLOCK_MONOTONIC, &pts);
        u64 pnow = (u64)pts.tv_sec * 1000000000ull + pts.tv_nsec;
        u32 th = c->ecx, mgr = rd32(th + 0x358);
        if (mgr > 0x10000u && rd8(th + 0x35d) && rd8(th + 0x35c)) {
            u32 lst = rd32(mgr + 8), cnt = lst > 0x10000u ? rd32(lst + 8) : 0, arr = lst > 0x10000u ? rd32(lst + 0x14) : 0;
            for (u32 i = 0; arr > 0x10000u && i < cnt && cnt < 64; i++) {
                u32 o = rd32(arr + 4 * i);
                if (o < 0x10000u || rd32(o) != 0x2a01dd14u) continue;
                int act = rd16(o + 0x1e8) != 0 || rd8(o + 0x1ea) > 40 || rd8(o + 0x1eb) > 40;
                for (int q = 0; q < 4 && !act; q++) { int v = (short)rd16(o + 0x1ec + 2 * q); if (v > 7000 || v < -7000) act = 1; }
                if (act) { t_pad = pnow; pad_idx = i; }
            }
            u32 cur = rd32(th + 0x360);
            if (t_pad && pnow - t_pad < 1500000000ull && cur != pad_idx && cur == 4 && pad_idx > 3 && !g_ms.btn) {
                static unsigned nl; if (nl++ < 8) fprintf(stderr, "mad2-patch: kept pad %u current (mouse tried to take over from %u)\n", pad_idx, cur);
                wr32(th + 0x360, pad_idx);
            }
        }
    }
    if (target == 0x2a00ae40u && c->ecx > 0x10000u && stack_arg(c, 0) == 3u) {
        /* NON-VANILLA PATCH (mouse + pad together): igWin32UnifiedController::getAxis(pair, &x, &y) asks only the
         * "current" controller. Pair 3 is the mouse-look (alt analog) axis; while the mouse (or a trackpad) has moved in the last
         * 250 ms, answer from the keyboard/mouse controller instead, so the left stick keeps coming from the pad.
         * The kb/mouse controller shares the same getAxis signature (this, pair, &x, &y), ret 0xc. */
        static int patch = -1;
        if (patch < 0) patch = getenv("MAD2_NO_PATCH_MOUSE_WITH_PAD") == NULL;
        struct timespec mts; clock_gettime(CLOCK_MONOTONIC, &mts);
        unsigned long long now = (unsigned long long)mts.tv_sec * 1000000000ull + mts.tv_nsec;
        if (patch && g_mouse_move_ns && now - g_mouse_move_ns < 250000000ull) {
            u32 th = c->ecx, mgr = rd32(th + 0x358);
            if (mgr > 0x10000u && rd8(th + 0x35d)) {
                u32 lst = rd32(mgr + 8), cnt = lst > 0x10000u ? rd32(lst + 8) : 0, arr = lst > 0x10000u ? rd32(lst + 0x14) : 0;
                for (u32 i = 0; arr > 0x10000u && i < cnt && cnt < 64; i++) {
                    u32 o = rd32(arr + 4 * i);
                    if (o > 0x10000u && rd32(o) == 0x2a01dbc4u) {
                        static unsigned nl; if (nl++ < 5) fprintf(stderr, "mad2-patch: look axis from mouse controller %08x (current=%d)\n", o, (int)rd32(th + 0x360));
                        c->ecx = o; target = 0x2a0081f0u; break;
                    }
                }
            }
        }
    }
    XFn f = translation_of(target);
    if (f) {
        if (target == 0x32002270u && getenv("MAD2_FMOD_TRACE")) {
            u32 before = c->esp;
            f(c);
            static unsigned nn; if (nn++ < 6)
                fprintf(stderr, "mad2-upd: 32002270 esp before=%08x after=%08x (expect +4) eip=%08x\n", before, c->esp, c->eip);
            return;
        }
        if (target == 0x100801d0u && getenv("MAD2_FMOD_TRACE")) {
            /* FMOD::System_Create(FMOD::System **system): log the out slot. */
            u32 outp = stack_arg(c, 0);
            fprintf(stderr, "mad2-fmod: System_Create in outp=%08x *out=%08x\n",
                    outp, outp ? rd32(outp) : 0u);
            f(c);
            fprintf(stderr, "mad2-fmod: System_Create out eax=%08x *out=%08x\n",
                    c->eax, outp ? rd32(outp) : 0u);
            return;
        }
        if (target == 0x20080b87u || target == 0x20080c1au ||
            target == 0x20087260u || target == 0x20084604u ||
            target == 0x2008bce2u || target == 0x20088211u ||
            target == 0x2008bf55u) {
            /* igCore CRT-init chain debug */
            fprintf(stderr, "mad2-runtime: [dbg] -> %08x (esp=%08x)\n",
                    target, c->esp);
            f(c);
            fprintf(stderr, "mad2-runtime: [dbg] %08x -> eax=%08x\n",
                    target, c->eax);
            return;
        }
        if (target == 0x2a00a720u) {   /* mouse look: original getEvents, then the mad2patch whole-count allocation */
            u32 self = c->ecx;
            f(c);
            mad2_mouse_after(self);
            return;
        }
        if (mad2_fast_enabled()) mad2_fast_learn(target, f);
        f(c); return;
    }
#ifdef MAD2_NATIVE32
    /* Some PE linker jump-table entries are missing from the function map.
     * Forward an exact rel32 tail jump only when all five bytes are readable
     * within the module and its destination is a known translated entry in
     * the same module. Do not speculate about arbitrary branch destinations. */
    {
        Module *owner = module_for(target);
        u8 jmp[5];
        if (owner && owner->size >= sizeof jmp &&
            target - owner->base <= owner->size - sizeof jmp &&
            (memcpy(jmp, xrc_mem + target, sizeof jmp), 1) &&   /* bounds-checked against the module just above: no syscall needed */
            jmp[0] == 0xe9) {
            u32 rel = (u32)jmp[1] | ((u32)jmp[2] << 8) | ((u32)jmp[3] << 16) | ((u32)jmp[4] << 24);
            u32 dest = target + 5u + rel;
            if (dest != target && module_for(dest) == owner && translation_of(dest)) {
                xrc_dispatch(c, dest);
                return;
            }
        }
    }
#endif
    /* Shared epilogue reached by tail jump (`mov edi,[ebp-4]; mov esp,ebp;
     * pop ebp; ret`). Ghidra maps it as the tail of the preceding function, so
     * a jump to it has no translation. Only this exact, verified form is
     * emulated: the generic "mov esp,ebp; pop ebp; ret" shape is NOT safe
     * because some functions keep ebp as a general register (frame-pointer
     * omission), and then esp must not be reset from it. */
    if (rd8(target) == 0x8b && rd8(target + 1) == 0x7d && rd8(target + 2) == 0xfc &&
        rd8(target + 3) == 0x8b && rd8(target + 4) == 0xe5 &&
        rd8(target + 5) == 0x5d && rd8(target + 6) == 0xc3) {
        c->edi = rd32(c->ebp - 4);
        c->esp = c->ebp;
        c->ebp = rd32(c->esp);
        c->esp += 4;
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    /* Small alignment/thunk stubs are often just a bare ret that Ghidra does
     * not model as a function. Emulate the return directly. */
    if (rd8(target) == 0xc3) {
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    /* A CRT tail-jump thunk (`ff 25 <abs32>` = jmp *slot): the MSVCR80 __CI*
     * family and other imports reach callers through these. XRC leaves them
     * as overrides (their x87 flow has no static entry depth), so forward to
     * the bound slot target with the guest stack as-is: a tail jump, the
     * target's ret returns straight to the thunk's caller. The x87 argument
     * arrives in c->fa[0..] and the result leaves in c->st0, matching the
     * callers' declared x87_slot effects. */
    if (rd8(target) == 0xff && rd8(target + 1) == 0x25) {
        u32 slot = rd32(target + 2);
        u32 t_ = rd32(slot);
        if (t_ && t_ != target) {
            static unsigned thunk_n;
            if (!(thunk_n++ % 2000))
                fprintf(stderr, "mad2-runtime: jmp-thunk %08x -> %08x (#%u)\n", target, t_, thunk_n);
            if (g_fast_ok == 1) mad2_lf_learn(0, target, t_);
            xrc_dispatch(c, t_);
            return;
        }
        fprintf(stderr, "mad2-runtime: jmp-thunk %08x slot %08x unbound (value %08x)\n",
                target, slot, t_);
        c->eip = rd32(c->esp);
        c->esp += 4;
        return;
    }
    {   /* fmod.dll functions XRC could not translate (x87 stack-depth merges /
         * args-on-the-x87-stack): XRC leaves ~90 of them as dispatch stubs. Rather
         * than die, behave as if the operation failed: FMOD_ERR_INTERNAL, popping the
         * stdcall/thiscall args from the function's own final `ret N`. The audio
         * stack degrades (that sound/DSP op fails) but SoundRT keeps running. */
        Module *fm = module_by_name("fmod.dll");
        if (fm && target >= fm->base && target < fm->base + fm->size && !getenv("MAD2_FMOD_STRICT")) {
            int n = -1;
            for (unsigned i = 0; i < sizeof mad2_fmod_untrans / sizeof mad2_fmod_untrans[0]; i++)
                if (mad2_fmod_untrans[i].a == target) { n = mad2_fmod_untrans[i].n; break; }
            if (n >= 0) {
                static unsigned nf; static u32 seen[64]; int known = 0;
                for (unsigned i = 0; i < nf && i < 64; i++) if (seen[i] == target) known = 1;
                if (!known && nf < 64) {
                    seen[nf++] = target;
                    fprintf(stderr, "mad2-runtime: fmod untranslated %08x -> FMOD_ERR_INTERNAL, ret %d (ra=%08x)\n",
                            target, n, rd32(c->esp));
                }
                c->eax = 33;
                c->eip = rd32(c->esp);
                c->esp += 4 + (u32)n;
                return;
            }
        }
    }
    fprintf(stderr, "mad2-runtime: no translation for %08x (eip %08x esp=%08x)\n", target, c->eip, c->esp);
    /* If the caller reached this target through a `call *imm32` slot, name
     * the slot and its current value: a bound slot holds a fe...... marker,
     * so a non-marker value here means something rewrote the slot. */
    {
        u32 ca = c->eip ? c->eip - 6u : 0;
        if (ca > 0x10000u && rd8(ca) == 0xff && rd8(ca + 1) == 0x15) {
            u32 slot = rd32(ca + 2);
            fprintf(stderr, "mad2-runtime: call-site %08x -> slot %08x = %08x\n",
                    ca, slot, rd32(slot));
        }
    }
    fprintf(stderr, "  ctx: eax=%08x ecx=%08x edx=%08x ebx=%08x esi=%08x edi=%08x ebp=%08x\n",
            c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
    if (target >= 0x80000000u && target < 0xf0000000u) {
        fprintf(stderr, "  recent guest heap allocations:\n");
        unsigned start = g_alloc_n > 24 ? g_alloc_n - 24 : 0;
        for (unsigned k = start; k < g_alloc_n; k++) {
            unsigned idx = k & (MAD2_ALLOC_RING - 1);
            fprintf(stderr, "    [%08x,%08x) eip=%08x%s\n",
                    g_alloc_ring[idx].addr, g_alloc_ring[idx].addr + g_alloc_ring[idx].size,
                    g_alloc_ring[idx].eip,
                    (target >= g_alloc_ring[idx].addr &&
                     target < g_alloc_ring[idx].addr + g_alloc_ring[idx].size) ? "  <-- target" : "");
        }
    }
    if (target >= 0x80000000u && target < 0xf0000000u && c->esi) {
        u32 o = rd32(c->esi + 8);
        fprintf(stderr, "  heap-target! [esi]=%08x [esi+8]=%08x", rd32(c->esi), o);
        if (o > 0x7fff0000u && o < 0xf0000000u)
            fprintf(stderr, " [[esi+8]]=%08x [[esi+8]+0x40]=%08x",
                    rd32(o), rd32(o + 0x40));
        fprintf(stderr, "\n");
    }
    {
        extern void xrc_dump_ring(u32 target);
        xrc_dump_ring(target);
    }
    exit(43);
}


static int g_ic_on = -1;     /* the call sites may remember their targets (MAD2_INLINE_CACHE=0: never) */
static inline void mad2_ic_set(XIc *ic, u32 target, XFn f) {   /* one aligned 8-byte SSE2 store (a single atomic access on x86); -m32 has no inline __atomic_store of 8 bytes */
#if __SIZEOF_POINTER__ == 8
    __atomic_store_n(&ic->w, (u64)XRC_FN_PACK(f) << 32 | target, __ATOMIC_RELAXED);
#else
    _mm_storel_epi64((__m128i *)&ic->w, _mm_set_epi32(0, 0, (int)(u32)(uintptr_t)f, (int)target));
#endif
}
static inline int mad2_ic_ok(u32 ra, u32 target) {             /* not the return addresses and targets the dispatcher looks at */
    return ra != 0x4a01e88du && target != MAD2_STEP_FN && !mad2_ws_ra(ra) && !mad2_oob_hooked(target) && !mad2_eng_hooked(target) && !(g_fast_anylvl && ra == 0x00401b82u);
}
/* starts like one of the two forms mad2_ftol2_pattern answers? (the learned table only knows targets that were dispatched, so it cannot tell) */
static int mad2_ftol2_is(u32 t) {
    static const u8 slow[] = { 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20, 0x83, 0xe4, 0xf0, 0xd9, 0xc0, 0xd9, 0x54, 0x24, 0x18 }; const u8 *p = xrc_mem + t;
    return !memcmp(p, slow, sizeof slow) || (p[0] == 0x83 && p[1] == 0x3d && p[7] == 0x74 && p[8] == 0x2d);
}
/* MAD2_CHECK_BIND=<build/gen>: is every direct call the launcher made between the engine's libraries (launcher/bind.go, bound.txt)
 * one the dispatcher would have made the same way? Called once from Present, when a level runs. */
void mad2_check_bind(void) {
    static int state; const char *dir = getenv("MAD2_CHECK_BIND"); if (state || !dir) return; state = 1;
    char p[1200]; unsigned n = 0, bad = 0, slotbad = 0; DIR *d = opendir(dir); if (!d) { fprintf(stderr, "mad2-bind: no %s\n", dir); return; }
    for (struct dirent *e; (e = readdir(d));) {
        snprintf(p, sizeof p, "%s/%s/bound.txt", dir, e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        for (u32 slot, t, ra; fscanf(f, "%x %x %x", &slot, &t, &ra) == 3; n++) {
            const char *why = slot && rd32(slot) != t ? "import slot" /* (0: a call through a register whose usual target is known) */ : t == MAD2_STEP_FN ? "step" : mad2_oob_hooked(t) ? "oob" : mad2_eng_hooked(t) ? "tick" : mad2_ws_ra(ra) ? "widescreen" : ra == 0x4a01e88du || ra == 0x00401b82u ? "return address" : mad2_fast_never(t) ? "host hook" : mad2_ftol2_is(t) ? "ftol2" : __atomic_load_n(&g_lf_math[mad2_lf_h(t)].key, __ATOMIC_ACQUIRE) == t ? "maths" : 0;
            if (!why) continue;
            if (slot && rd32(slot) != t) slotbad++;
            if (bad++ < 30) fprintf(stderr, "mad2-bind: BAD %s slot=%08x holds %08x target=%08x ra=%08x\n", why, slot, slot ? rd32(slot) : 0, t, ra);
        }
        fclose(f);
    }
    closedir(d); fprintf(stderr, "mad2-bind: %u direct calls checked, %u bad (%u by their import slot); widescreen window %08x+%x\n", n, bad, slotbad, g_ws_lo, g_ws_span);
}
static __attribute__((noinline)) void mad2_ic_other(XCtx *c, u32 target, XIc *ic) {
    if (g_ic_on < 0 && g_fast_ok >= 0) { const char *e = getenv("MAD2_INLINE_CACHE"); g_ic_on = (e ? atoi(e) != 0 : 1) && g_fast_ok == 1 && !mad2_gil_on(); }
    u32 ra = c->esp > 0x10000u ? rd32(c->esp) : 0;
    if (g_ic_on == 1 && ra) {
        XFn f = target >= STUB_BASE && target - STUB_BASE < STUB_STRIDE * nstubs ? mad2_fast_import(target) : 0;   /* an import: no translated function behind it */
#ifdef MAD2_NATIVE32
        if (!f) f = mad2_dq_handler(target);
#endif
        if (f) { mad2_ic_set(ic, target, f); f(c); return; }
    }
    xrc_dispatch(c, target);
    if (g_ic_on == 1 && mad2_ic_ok(ra, target)) { XFn f = mad2_fast_lookup(target); if (f) mad2_ic_set(ic, target, f); }
}
void xrc_dispatch_ic(XCtx *c, u32 target, XIc *ic) {
    /* Inline cache, thread-safe form: the site's (target, function) pair is one atomic 64-bit word, so a racing thread
     * can never pair one target with another's function. A site is filled only for targets xrc_dispatch's fast table
     * has already learned (translated, no host hook), when no GIL scheduling or diagnostic hook is active, and not
     * from the return-address sites the full dispatcher special-cases.
     * Sites whose objects are of several classes come here thousands of times a frame: this is their short way. */
    if (__builtin_expect(g_ic_on == 1, 1)) {
        XFn f = mad2_fast_lookup(target);      /* (never one with a hook: mad2_fast_never, mad2_fast_forget) */
        u32 ra = rd32(c->esp);                 /* the call has just put it there */
        if (__builtin_expect(f != 0, 1) && __builtin_expect(ra != 0x4a01e88du && !mad2_ws_ra(ra) && ra != 0x00401b82u, 1)) { mad2_ic_set(ic, target, f); f(c); return; }
    }
    mad2_ic_other(c, target, ic);
}

void xrc_imp_enter(u32 slot) { (void)slot; }
void xrc_preempt_n(XCtx *c) { c->pre_n = 0; mad2_gil_yield(); }
void xrc_spin_yield(void) { mad2_gil_yield(); }
void xrc_preempt(void) { mad2_gil_yield(); }
void xrc_dump_ring(u32 target) {
    fprintf(stderr, "mad2-runtime: last %u dispatch targets (oldest first):\n",
            g_disp_n < 64 ? g_disp_n : 64);
    unsigned stop = g_disp_n, start = stop > 64 ? stop - 64 : 0;    /* other threads keep adding: stop where we were */
    for (unsigned k = start; k < stop; k++) {
        u32 t = g_disp_ring[k & (MAD2_RING_N-1)];
        const char *tag = "";
        char buf[160];
        if (t >= STUB_BASE && t < STUB_BASE + STUB_STRIDE * nstubs) {
            Stub *s = &stubs[(t - STUB_BASE) / STUB_STRIDE];
            snprintf(buf, sizeof buf, "%s!%s", s->dll, s->name);
            tag = buf;
        } else if (t >= 0x60000000u && t < 0x60100000u) {
            snprintf(buf, sizeof buf, "msvcr80:%08x", t);
            tag = buf;
        } else {
            snprintf(buf, sizeof buf, "code:%08x", t);
            tag = buf;
        }
        fprintf(stderr, "  [%02u] %08x  %s ra=%08x%s\n", k - start, t, tag,
                g_disp_ra[k & (MAD2_RING_N-1)], t == target ? "  <-- death target" : "");
    }
}

#ifdef MAD2_KEEP_CHECK /* launcher/keep.go: a register that a function only saves and gives back was used or changed after all */
void mad2_keep_bad(XCtx *c, const char *fn, const char *what, u32 target, u32 is, u32 should) {
    static struct { const char *fn, *what; u32 target; } seen[400];
    static int n;
    (void)c;
    int k = 0;
    while (k < n && (seen[k].fn != fn || seen[k].what != what || seen[k].target != target)) k++;
    if (k < n || n >= 400) return;
    seen[n].fn = fn; seen[n].what = what; seen[n++].target = target;
    fprintf(stderr, "mad2-keep: %s: %s (%08x): %08x instead of %08x\n", fn, what, target, is, should);
}
#endif

void xrc_bad_return(XCtx *c, u32 target) {
    fprintf(stderr, "mad2-runtime: bad return from %08x (eip %08x) esp=%08x\n", target, c->eip, c->esp);
    fprintf(stderr, "  ctx: eax=%08x ecx=%08x edx=%08x ebx=%08x si=%08x di=%08x bp=%08x\n",
            c->eax, c->ecx, c->edx, c->ebx, c->esi, c->edi, c->ebp);
    fprintf(stderr, "  stack:");
    for (u32 k = 0; k < 10; k++) fprintf(stderr, " %08x", rd32(c->esp + 4 * k));
    fprintf(stderr, "\n");
    /* MAD2_BAD_RETURN_TOLERATE: tail-call chains (caller pushes N args, a
     * wrapper jmps into a ret-N worker) are balanced guest code that this
     * return-address model flags. In tolerate mode, log and CONTINUE with
     * the state the caller's check already staged - if the guest state is
     * genuinely corrupt, the next crash names it; if balanced, the run
     * proceeds (observed: 4200d6b0 pushes 12 bytes then calls 4200f5d0,
     * which jmps 4200f69d (ret 0xc): net balanced). */
    if (getenv("MAD2_BAD_RETURN_TOLERATE")) return;
    fprintf(stderr, "mad2-runtime: last %u dispatch targets (oldest first):\n",
            g_disp_n < 64 ? g_disp_n : 64);
    unsigned stop = g_disp_n, start = stop > 64 ? stop - 64 : 0;    /* other threads keep adding: stop where we were */
    for (unsigned k = start; k < stop; k++) {
        u32 t = g_disp_ring[k & (MAD2_RING_N-1)];
        const char *tag = "";
        char buf[160];
        if (t >= STUB_BASE && t < STUB_BASE + STUB_STRIDE * nstubs) {
            Stub *s = &stubs[(t - STUB_BASE) / STUB_STRIDE];
            snprintf(buf, sizeof buf, "%s!%s", s->dll, s->name);
            tag = buf;
        } else if (t >= 0x60000000u && t < 0x60100000u) {
            snprintf(buf, sizeof buf, "msvcr80:%08x", t);
            tag = buf;
        } else {
            snprintf(buf, sizeof buf, "code:%08x", t);
            tag = buf;
        }
        fprintf(stderr, "  [%02u] %08x  %s ra=%08x%s\n", k - start, t, tag,
                g_disp_ra[k & (MAD2_RING_N-1)], t == target ? "  <-- bad-return target" : "");
    }
    exit(44);
}
void xrc_stack_bad(XCtx *c, u32 target, u32 esp, u32 want) {
    fprintf(stderr, "mad2-runtime: stack mismatch after %08x: esp=%08x want=%08x\n", target, esp, want);
    (void)c;
    exit(45);
}
void xrc_ud(XCtx *c, u32 a) {
    fprintf(stderr, "mad2-runtime: undefined instruction at %08x (eip %08x)\n", a, c->eip);
    exit(46);
}
void xrc_int(XCtx *c, u32 n) { (void)c; fprintf(stderr, "mad2-runtime: int %02x\n", n); exit(47); }
void xrc_set_seg(XCtx *c, u32 seg, u32 sel) { (void)c; (void)seg; (void)sel; }
void xrc_flbad(u32 a) { (void)a; }

static void load_module(unsigned i) {
    Module *m = &modules[i];
    m->desc = &mad2_modules[i];
    snprintf(m->name, sizeof m->name, "%s", m->desc->name);
    m->base = m->desc->base;
    m->size = m->desc->size;
    m->entry = m->desc->entry;
    char path[512];
    const char *exe_image = !strcmp(m->desc->name, "Mad2.exe") ? getenv("MAD2_EXE_IMAGE") : NULL;
    if (exe_image && *exe_image) snprintf(path, sizeof path, "%s", exe_image);
#ifdef MAD2_UWP
    else if (getenv("MAD2_RECOMP_DIR")) snprintf(path, sizeof path, "%s/%s", getenv("MAD2_RECOMP_DIR"), m->desc->name);
#endif
    else snprintf(path, sizeof path, "%s/%s", getenv("MAD2_RETAIL") ? "input/recomp-retail" : "input/recomp", m->desc->name);
    FILE *f = fopen(path, "rb");
    if (!f && getenv("MAD2_RETAIL")) { snprintf(path, sizeof path, "input/recomp/%s", m->desc->name); f = fopen(path, "rb"); }
    if (!f) { fprintf(stderr, "mad2-runtime: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    file_images[i] = malloc((size_t)n);
    if (!file_images[i] || fread(file_images[i], 1, (size_t)n, f) != (size_t)n) die("cannot read module");
    fclose(f);
    file_sizes[i] = (size_t)n;
#ifdef MAD2_NATIVE32
    native32_map(m->base, m->size, m->name);
#endif
    copy_pe(m, i);
    read_exports(m, i);
    read_imports(m, i);
}

static void call_entry(Module *m) {
    if (!m->entry) return;
    if (!strcmp(m->name, "msvcr80.dll")) {
        /* Its CRT init now runs: the map covers the gcc cold paths and
         * __wine_call_gcc_ctors that previously died at 0x600149fc. Other
         * modules import its lock table, so skipping left _lock broken. */
        fprintf(stderr, "mad2-runtime: msvcr80 DllMain enabled (map fixed)\n");
        if (getenv("MAD2_MSVCR_INIT_OFF")) {
            /* Its __initterm_e walks the C initializer table, and XRC emits a
             * call to the return address past that call instead of continuing.
             * The game only imports msvcr80's allocator/string routines, which
             * need no C++ static construction, so skip the init walk. */
            fprintf(stderr, "mad2-runtime: skipping msvcr80 DllMain (MAD2_MSVCR_INIT_OFF)\n");
            return;
        }
    }
    if (!strcmp(m->name, "AWL.dll") && !getenv("MAD2_AWL_REAL")) {
        /* Audio bring-up: the AWL CRT's internal config/locale EH is a
         * deferred crater. Skip DllMain (CRT stays uninit) and stub the
         * whole engine-facing export band 0x420150c0..0x420166b0 so the
         * engine's audio/config calls short-circuit cleanly. */
        fprintf(stderr, "mad2-runtime: skipping AWL DllMain (audio deferred)\n");
        return;
    }
    if (!strcmp(m->name, "AWL.dll") && !getenv("MAD2_AWL_REAL")) {
        /* bring-up: the audio subsystem's Init tail (FUN_42009ca0, called
         * by the exported Init at 0x420150c0) walks deep into MSXML and
         * C++ EH; stub it to a bare ret. Init still returns its
         * setne(arg) result, so callers see success. Audio stays silent. */
        xrc_mem[0x42000000u + 0x9ca0] = 0xc3;
        /* the audio-config XML loader (FUN_42014bf0) throws via
         * _com_issue_errorex when its DOM methods fail; stub it too. */
        xrc_mem[0x42000000u + 0x14bf0] = 0xc3;
        fprintf(stderr, "mad2-runtime: AWL audio-init @42009ca0 + config-loader @42014bf0 stubbed\n");
    }
    if (!strcmp(m->name, "TfbHavokLibrary.dll") && !getenv("MAD2_HAVOK_REAL")) {
        fprintf(stderr, "mad2-runtime: skipping TfbHavokLibrary DllMain (CRT init needs more work)\n");
        return;
    }
    if (!strcmp(m->name, "AWL.dll"))
        fprintf(stderr, "mad2-dbg: AWL [42041610] before DllMain = %08x\n", rd32(0x42041610u));
    static XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = STACK_TOP - 0x400;
    c.fcw = mad2_fcw_init();
    c.mxcsr = 0x1f80;
    if (!strcmp(m->name, "Mad2.exe")) {
        u32 argv = c.esp + 0x40;
        u32 arg0 = guest_str("Mad2.exe");
        wr32(argv, arg0);
        wr32(argv + 4, 0);
        wr32(c.esp + 0x00, 0xfffffff0u);
        wr32(c.esp + 0x04, 1);
        wr32(c.esp + 0x08, argv);
        wr32(c.esp + 0x0c, 0);
    } else {
        wr32(c.esp + 0x00, 0xfffffff0u);
        wr32(c.esp + 0x04, m->base);  /* HINSTANCE */
        wr32(c.esp + 0x08, 1);        /* DLL_PROCESS_ATTACH */
        wr32(c.esp + 0x0c, 0);        /* reserved */
    }
    /* Call the PE AddressOfEntryPoint (the real _DllMainCRTStartup). The Ghidra
     * "crt_entry" (e.g. igCore 0x200832ef) is only the inner SEH body: the PE
     * entry stub (igCore 0x200833e5) does __security_init_cookie, then passes
     * reason in EDX/reserved in ECX/hinst via a stack push. Calling the body
     * directly left ECX/EDX zero, so every DLL took the DLL_THREAD_DETACH path
     * and __CRT_INIT never ran (crtheap stayed NULL -> R6030 later). */
    u32 entry_addr = m->entry;
    if (m->desc && m->desc->crt_entry && m->desc->crt_entry != m->entry)
        fprintf(stderr, "mad2-runtime: %s crt_entry %08x != PE entry %08x (using PE entry)\n",
                m->name, m->desc->crt_entry, m->entry);
    XFn f = translation_of(entry_addr);
    if (!f) {
        fprintf(stderr, "mad2-runtime: no translation of %s entry %08x\n", m->name, entry_addr);
        exit(48);
    }
    fprintf(stderr, "mad2-runtime: %s %s base=%08x entry=%08x\n",
            !strcmp(m->name, "Mad2.exe") ? "exe" : "DllMain", m->name, m->base, entry_addr);
    mad2_gil_acquire();
    f(&c);
    mad2_gil_release();
    fprintf(stderr, "mad2-runtime: %s %s returned eax=%u eip=%08x\n",
            !strcmp(m->name, "Mad2.exe") ? "exe" : "DllMain", m->name, c.eax, c.eip);
}

static u32 game_main_address(void) {
    /* Demo: 0x403990 is the CRT's main (__tmainCRTStartup calls it); it runs
     * AWL::Win::Aspyr::Init, then invokes the engine's game entry 0x402230.
     * Entering 0x402230 directly skipped the launcher's init chain. */
    return getenv("MAD2_DEMO") ? 0x00403990u : 0x004021d0u;
}

static void call_game_main(Module *m) {
    XCtx c;
    memset(&c, 0, sizeof c);
    c.esp = STACK_TOP - 0x1000;
    c.fcw = mad2_fcw_init();
    c.mxcsr = 0x1f80;
    u32 argv = guest_alloc(8);
    wr32(argv, guest_str(getenv("MAD2_DEMO") ? "Mad2Demo.exe" : "Mad2.exe"));
    wr32(argv + 4, 0);
    wr32(c.esp + 0x00, 0xfffffff0u);
    if (getenv("MAD2_DEMO")) {
        /* 0x403990 is WinMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow);
         * its 0x401b10 argument parser compares argv strings against known
         * demo levels (ConvoyChase_Demo/title_Demo/Waterhole_Demo/global)
         * and exits on an unrecognised or empty command line. */
        const char *lvl = getenv("MAD2_DEMO_LEVEL");
        if (!lvl || !*lvl) lvl = "ConvoyChase_Demo";
        wr32(c.esp + 0x04, 0x00400000u);        /* hInstance */
        wr32(c.esp + 0x08, 0);                  /* hPrevInstance */
        wr32(c.esp + 0x0c, guest_str(lvl));     /* lpCmdLine */
        wr32(c.esp + 0x10, 1);                  /* nCmdShow: SW_SHOWNORMAL */
    } else {
        wr32(c.esp + 0x04, 1);             /* argc */
        wr32(c.esp + 0x08, argv);          /* argv is char**, not char* */
        wr32(c.esp + 0x0c, 0);             /* envp */
        wr32(c.esp + 0x10, 0);
    }
    XFn f = translation_of(game_main_address());
    if (!f) {
        fprintf(stderr, "mad2-runtime: game_main %08x was not translated\n", game_main_address());
        exit(51);
    }
    fprintf(stderr, "mad2-runtime: entering %s game_main %08x (native CRT bootstrap)\n",
            getenv("MAD2_DEMO") ? "demo" : "retail", game_main_address());
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_debug_alarm;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);
    /* Crash class (flaky exit 139, 30-250s in): a silent SIGSEGV gave nothing
     * to work with. Dump the fault site, the guest call site, the dispatch
     * ring, and a host backtrace before dying. */
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_crash_signal;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    mad2_close_init();
    const char *game_alarm = getenv("MAD2_HANG_ALARM");
    /* Opt-in only. A default here looks exactly like the game quitting by
     * itself on a slower machine, where bootstrap legitimately takes longer. */
    unsigned hang_secs = (game_alarm && atoi(game_alarm) > 0) ? (unsigned)atoi(game_alarm) : 0;
    if (hang_secs) alarm(hang_secs);
    mad2_gil_acquire();
    f(&c);
    mad2_gil_release();
    alarm(0);
    fprintf(stderr, "mad2-runtime: game_main returned eax=%08x eip=%08x\n", c.eax, c.eip);
    mad2_sync_stats_dump("game_main return");
    /* The game quitting with an error after a load is a silent failure: dump
     * the dispatch ring so the last 64 guest calls before the return show the
     * failing sequence (same format as the fatal-path dump). */
    fprintf(stderr, "mad2-runtime: last 256 dispatch targets before return:\n");
    for (unsigned i = 0; i < 256; i++) {
        unsigned k = (g_disp_n + i) & (MAD2_RING_N-1);
        fprintf(stderr, " %08x<-%08x", g_disp_ring[k], g_disp_ra[k]);
        if (i % 8 == 7) fprintf(stderr, "\n");
    }
    (void)m;
}

static void visit_module(Module *m, unsigned char *state) {
    unsigned idx = (unsigned)(m - modules);
    if (!strcmp(m->name, "Mad2.exe")) return;
    if (state[idx] == 2) return;
    if (state[idx] == 1) return;
    state[idx] = 1;
    for (unsigned j = 0; j < m->nimports; j++) {
        Module *dep = module_by_name(m->imports[j].dll);
        if (dep && dep != m) visit_module(dep, state);
    }
    state[idx] = 2;
    call_entry(m);
}

static void setup_main_teb(void) {
    memset(xrc_mem + TEB_ADDR, 0, 0x1000);
    wr32(TEB_ADDR + 0x00, 0xffffffffu);
    wr32(TEB_ADDR + 0x04, STACK_TOP);
    wr32(TEB_ADDR + 0x08, STACK_TOP);
    wr32(TEB_ADDR + 0x18, TEB_ADDR);
    wr32(TEB_ADDR + 0x2c, GUEST_TLS_ARRAY);
#ifdef MAD2_NATIVE32
    /* The translated CRT walks FS:[18h]->PEB->ProcessHeap directly,
     * without calling GetProcessHeap. A real pointer chain is required. */
    u32 peb = guest_alloc(0x1000);
    wr32(peb + 0x18, 0x00010000u); /* same handle as GetProcessHeap */
    wr32(TEB_ADDR + 0x30, peb);
#endif
    xrc_tls_v.teb = TEB_ADDR;
    xrc_seg_fs = TEB_ADDR;
}

#if defined(MAD2_WIN32PC) && defined(MAD2_NATIVE32)
/* The first thing this program does: it claims the places of the engine's libraries and of the game's memory. Later its own memory, or a library of Windows, may lie there already ("code 2" at the start). native32_map
 * uses what is claimed (mmap in win_compat.h). */
__attribute__((constructor(101))) static void mad2_win_claim(void) {
    for (unsigned i = 0; i < MAD2_MODULE_COUNT; i++) if (mad2_modules[i].base >= 0x10000000u) {
        const char *n = mad2_modules[i].name; u32 z = mad2_modules[i].size; if (z < 0xc0000u && (!strcmp(n, "ScriptInfoLib.dll") || !strcmp(n, "ViewerCommonLib.dll") || !strcmp(n, "AWL.dll"))) z = 0xc0000u;          /* bigger in the full game */
        VirtualAlloc((void *)(uintptr_t)mad2_modules[i].base, (z + 0x1ffffu) & ~0xffffu, MEM_RESERVE, PAGE_READWRITE); }
    for (u32 mb = 1024; mb >= 384 && !VirtualAlloc((void *)0x80000000u, mb << 20, MEM_RESERVE, PAGE_READWRITE); mb -= 64) { }          /* as much as there is; guest_main_thread finds out how much */
}
#endif
#include "native_pc.h"
static void *guest_main_thread(void *arg) {
    (void)arg; g_guest_main_tid = pthread_self();
    mad2_lod_setup();
    mad2_fmod_init();
    const char *ha = getenv("MAD2_HANG_ALARM");
    if (ha && atoi(ha) > 0) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = on_debug_alarm;
        sa.sa_flags = SA_SIGINFO;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGALRM, &sa, NULL);
        alarm((unsigned)atoi(ha));
    }
#ifdef MAD2_NATIVE32
    /* Sparse guest heap. The engine's allocator grows from 0x80000000 and
     * touched past 0xA0000000 (512 MB was too small), but the full 1.5 GB
     * window left DXVK no room (VmSize hit 2.1 GB of the 3 GB 32-bit
     * address space before CreateDevice). 1 GB is the midpoint to test. */
#ifdef _WIN32   /* Windows counts all of it as used at once: with little memory left (or a small paging file) less must do */
#ifdef MAD2_HOST64
    for (u32 mb = 1024; mb >= 384 && !g_heap_limit; mb -= 128) if (VirtualAlloc(xrc_mem + 0x80000000u, (size_t)mb << 20, MEM_COMMIT, PAGE_READWRITE)) g_heap_limit = 0x80000000u + (mb << 20);
    if (!g_heap_limit) native32_map(0x80000000u, 0x18000000u, "guest heap");      /* says what is wrong and ends */
#else
    for (u32 mb = 1024; mb > 384; mb -= 128) { if (VirtualAlloc((void *)0x80000000u, mb << 20, MEM_COMMIT, PAGE_READWRITE) || VirtualAlloc((void *)0x80000000u, mb << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { g_heap_limit = 0x80000000u + (mb << 20); if (mb < 1024) fprintf(stderr, "mad2-runtime: only %u MB of memory for the game\n", mb); break; } }
    if (!g_heap_limit) { g_heap_limit = 0xc0000000u; native32_map(0x80000000u, 0x18000000u, "guest heap"); g_heap_limit = 0x98000000u; }
#endif
#else
    native32_map(0x80000000u, 0x40000000u, "guest heap");
#endif
    native32_map(STACK_TOP - 0x04000000u, 0x04000000u, "guest stacks");
    native32_map(GUEST_STR_START, GUEST_STR_LIMIT - GUEST_STR_START, "guest strings");
    native32_map(GUEST_TLS_ARRAY, 0x10000u, "TLS array");
    native32_map(TEB_ADDR, 0x10000u, "TEBs");
#ifdef MAD2_HOST64
    native32_map(MAD2_AREA64, MAD2_AREA64_SIZE, "D3D objects");
#endif
    fprintf(stderr, "mad2-runtime: native32 identity-pointer mappings, non-executable guest images\n");
    mad2_pc();
    mad2_boot_stage("initializing guest memory");
#else
    void *p = mmap((void *)(uintptr_t)GUEST_BASE, GUEST_SIZE + 0x1000,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE,
                   -1, 0);
    if (p == MAP_FAILED) { perror("mmap guest"); return 2; }
    if ((uintptr_t)p != GUEST_BASE) die("guest memory is not at the fixed base");
#endif

    setup_main_teb();

    nmodules = MAD2_MODULE_COUNT;
    mad2_init_module_desc();
    if (getenv("MAD2_RETAIL")) {
        /* Retail builds of the three modules whose code differs from the demo's
         * (bases are identical): size, entry and CRT entry. */
        static const struct { const char *n; u32 size, entry, crt; } rd[] = {
            {"ScriptInfoLib.dll",   0x000ae000u, 0x4a030b98u, 0x4a030a82u},
            {"ViewerCommonLib.dll", 0x000bb000u, 0x56033801u, 0x560336ebu},
            {"AWL.dll",             0x000ad000u, 0x4201b4e2u, 0x4201b3ecu},
        };
        for (unsigned k = 0; k < MAD2_MODULE_COUNT; k++)
            for (unsigned j = 0; j < 3; j++)
                if (!strcmp(mad2_modules[k].name, rd[j].n)) {
                    mad2_modules[k].size = rd[j].size;
                    mad2_modules[k].entry = rd[j].entry;
                    mad2_modules[k].crt_entry = rd[j].crt;
                }
        fprintf(stderr, "mad2-runtime: MAD2_RETAIL module descriptors applied\n");
    }
    fprintf(stderr, "mad2-runtime: loading %u modules\n", nmodules);
    mad2_boot_stage("loading %u engine modules", nmodules);
    for (unsigned i = 0; i < nmodules; i++) load_module(i);
    bind_imports();
    mad2_ws_init();
    mad2_step_init();
    mad2_oob_init();
    mad2_lf_init();
    mad2_sliders_init();
    mad2_screencopy_init();
    mad2_bones_init();
    mad2_names_init();
    mad2_savefix_init();
    mad2_eng_init();
    mad2_cv_init();
    mad2_lua_init();
    mad2_boot_stage("engine modules bound; running CRT + engine init");
    /* The host is SSE2-capable (the whole 32-bit build is compiled with SSE2).
     * The translated TfbHavokLibrary CRT detector did not run under this
     * runtime, leaving __sse2_available = 0, so _ftol2 took its untranslated
     * x87 slow path. Set the flag to use the translated fast path. */
    if (module_by_name("TfbHavokLibrary.dll")) wr32(0x5a3498b8u, 1);
    {   /* fmod.dll links its own CRT: set ITS __sse2_available too, found by the
         * _ftol2_sse prologue (cmp [flag],0 / je / push ebp / mov ebp,esp /
         * sub esp,8 / and esp,-8 / fstp qword [esp]); the flag address differs
         * between the demo and retail fmod.dll. */
        Module *fm = module_by_name("fmod.dll");
        static const unsigned char sig[] = {0x74,0x2d,0x55,0x8b,0xec,0x83,0xec,0x08,0x83,0xe4,0xf8,0xdd,0x1c,0x24};
        if (fm) for (u32 a = fm->base; a + 21 < fm->base + fm->size; a++) {
            const u8 *q = xrc_mem + a;
            if (q[0] == 0x83 && q[1] == 0x3d && q[6] == 0x00 && !memcmp(q + 7, sig, sizeof sig)) {
                u32 flag = rd32(a + 2);
                fprintf(stderr, "mad2-runtime: fmod _ftol2_sse at %08x, forcing sse2 flag %08x\n", a, flag);
                wr32(flag, 1);
                break;
            }
        }
    }

    unsigned char state[MAD2_MODULE_COUNT] = {0};
    for (unsigned i = 0; i < nmodules; i++) visit_module(&modules[i], state);
    mad2_boot_stage("engine init complete; entering game");
    /* Force igCore's core-class meta registration.  The engine's own
     * bootstrap registers the core classes (igMemoryContext et al) before
     * any subsystem builds its objects; our lazy trigger (getClassMetaSafe
     * on first meta access) starves, so the igMemoryContext meta-fields
     * (k_staticPool/k_bootstrapPool) are still NULL when the audio context
     * is constructed -> the pool pointer lands as a garbage flag (0x8) and
     * the first big FMOD allocation dies through it (fault 0x41610).
     * Calling arkRegister here is exactly what the lazy path would do. */
    {
        const char *af = getenv("MAD2_ARK_FORCE");
        if (!af || strcmp(af, "0") != 0) {
            mad2_boot_stage("forcing engine bootstrap (igRefAlchemy)");
            call_guest(0x200415a0u, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            /* igRefAlchemy chains initBootstrap+initCore but not igArkCore::init,
             * which flips isArkRegisterAllowed (the ark core +0x16 flag).  Without
             * it getClassMetaSafeInternal bails before registering any class meta
             * (k_staticPool/k_bootstrapPool stay NULL and the first big allocation
             * dies through the garbage pool pointer). */
            {
                u32 core = rd32(0x201972b0u);
                if (core) call_guest_ecx(0x200383a0u, core, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            }
            /* Now that the ark core exists and isArkRegisterAllowed is set, the
             * lazy class registrations can run.  Trigger igMemoryContext's (its
             * arkRegister builds the k_staticPool/k_bootstrapPool meta-fields);
             * in a real boot the engine reaches this via meta access in the level
             * pipeline, but our audio bring-up needs it earlier. */
            call_guest(0x20035910u, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            if (getenv("MAD2_FMOD_TRACE"))
                fprintf(stderr, "mad2-fmod: after igRefAlchemy arkcore=%08x arkflag=%02x kstatic=%08x kboot=%08x\n",
                        rd32(0x201972b0u), rd32(0x201972b0u) ? (unsigned)rd32(rd32(0x201972b0u) + 0x16u) & 0xffu : 0u,
                        rd32(0x201967c4u), rd32(0x20195f74u));
        }
    }
    /* __CRT_INIT (now reached via the real PE entry) runs __mtinit,
     * _MTInitLocks and the lock-index setup itself; the manual invokes that
     * used to paper over the skipped CRT init caused R6031-style double init
     * and are removed. */


    for (unsigned i = 0; i < nmodules; i++)
        if (!strcmp(modules[i].name, "Mad2.exe")) {
            mad2_boot_stage("starting game (entry %08x)", modules[i].entry);
            call_game_main(&modules[i]);
        }
    fprintf(stderr, "mad2-runtime: all entries returned\n");
    mad2_sync_stats_dump("all entries returned");
    return NULL;
}

/* Crash handler for the flaky SIGSEGV class: before dying, print the fault
 * address, the guest call site in flight, the last 64 dispatched guest calls,
 * and a host backtrace. A silent exit 139 was undiagnosable. */
static void on_crash_signal(int sig, siginfo_t *si, void *ctx) {
    if (sig == SIGSEGV && g_wp_armed && si && g_wp_lo &&
        (uintptr_t)si->si_addr >= (g_wp_lo & ~0xfffu) && (uintptr_t)si->si_addr < (g_wp_lo & ~0xfffu) + 0x1000) {
        mprotect((void *)(uintptr_t)(g_wp_lo & ~0xfffu), 0x1000, PROT_READ | PROT_WRITE);
        g_wp_armed = 0;
        if ((uintptr_t)si->si_addr >= g_wp_lo && (uintptr_t)si->si_addr < g_wp_hi && g_wp_hits++ < 40) {
            void *bt[8]; int d = backtrace(bt, 8);
            char b[160]; int n = snprintf(b, sizeof b, "mad2-fmod: WP store addr=%p guest_eip=%08x\n", si->si_addr, g_cur_guest_eip);
            (void)!write(2, b, (size_t)n);
            backtrace_symbols_fd(bt, d, 2);
        }
        return;
    }
    char buf[320];
    unsigned long host_pc = ctx ? MAD2_HOST_PC(ctx) : 0;
    int n = snprintf(buf, sizeof buf,
        "\nmad2-runtime: CRASH signal=%d fault_addr=%p guest_eip=%08x tid=%d host_pc=%08lx\n",
        sig, si ? si->si_addr : NULL, g_cur_guest_eip, (int)syscall(SYS_gettid), host_pc);
    if (n > 0) (void)!write(2, buf, (size_t)n);
#ifdef MAD2_HOST64
    if (si && (u8 *)si->si_addr >= xrc_mem && (u8 *)si->si_addr - xrc_mem < 0x100000000ll) {
        n = snprintf(buf, sizeof buf, "mad2-runtime: the fault is at guest address %08x\n", (u32)((u8 *)si->si_addr - xrc_mem)); (void)!write(2, buf, (size_t)n); }
#endif
    if (getenv("MAD2_DUMP")) {
        u32 a = (u32)strtoul(getenv("MAD2_DUMP"), NULL, 16), len = 0x300;
        for (u32 o = 0; o < len; o += 16) { char l[128]; snprintf(l, sizeof l, "DUMP %08x: %08x %08x %08x %08x\n", a + o, rd32(a + o), rd32(a + o + 4), rd32(a + o + 8), rd32(a + o + 12)); (void)!write(2, l, strlen(l)); }
    }
    if (getenv("MAD2_SCAN_PAT")) {
        u32 pat = (u32)strtoul(getenv("MAD2_SCAN_PAT"), NULL, 16), hits = 0;
        for (u32 a = getenv("MAD2_SCAN_LO") ? (u32)strtoul(getenv("MAD2_SCAN_LO"), NULL, 16) : 0x80000000u; a < (getenv("MAD2_SCAN_HI") ? (u32)strtoul(getenv("MAD2_SCAN_HI"), NULL, 16) : 0x90000000u) && hits < 40; a += 4)
            if (rd32(a) == pat) {
                char b2[96]; int m2 = snprintf(b2, sizeof b2, "mad2-scan: %08x holds %08x (prev %08x)\n", a, pat, rd32(a - 4));
                (void)!write(2, b2, (size_t)m2); hits++;
            }
    }
    {
        extern void xrc_dump_ring(u32 target);
        xrc_dump_ring(g_cur_guest_eip);
    }
    void *bt[60];
    int depth = backtrace(bt, 60);
    backtrace_symbols_fd(bt, depth, 2);
    fsync(2);
    signal(sig, SIG_DFL);
    raise(sig);
}

#ifdef MAD2_UWP
static volatile int g_uwp_guest_done;
static void *uwp_guest_tramp(void *arg) {
    void *r = guest_main_thread(arg);
    __atomic_store_n(&g_uwp_guest_done, 1, __ATOMIC_RELEASE);
    return r;
}
int mad2_game_main(void) {
    mad2_reserve_guest();
#else
int main(void) {
#endif
    /* XInitThreads() MUST be the first Xlib call in the process. SDL3's X11
     * backend uses Xlib (XSetTextProperty on title changes) from guest/worker
     * threads; without early XInitThreads the mixed use corrupts the request
     * stream and the connection dies mid-write (the "X connection broken" /
     * XIO EFAULT/EAGAIN mystery deaths). */
    mad2_x11_handle();
    mad2_sync_ra = &g_cur_guest_eip;
    g_trace_dispatch = getenv("MAD2_TRACE_DISPATCH") != NULL;
    {
        struct timespec _ts;
        clock_gettime(CLOCK_MONOTONIC, &_ts);
        start_monotonic = _ts.tv_sec;
    }
    /* One dedicated big-stack thread runs the whole guest flow. Raising
     * RLIMIT_STACK instead would make EVERY thread (DXVK, SDL) inherit an
     * enormous default stack and exhaust the 32-bit address space. */
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, (size_t)64 * 1024 * 1024);
    pthread_t t;
#ifdef MAD2_UWP
    if (pthread_create(&t, &attr, uwp_guest_tramp, NULL) != 0) die("cannot start guest thread");
    pthread_attr_destroy(&attr);
    {
        extern void mad2_uwp_pump_events(void);
        while (!__atomic_load_n(&g_uwp_guest_done, __ATOMIC_ACQUIRE)) { mad2_uwp_pump_events(); usleep(2000); }
    }
#else
    if (pthread_create(&t, &attr, guest_main_thread, NULL) != 0) die("cannot start guest thread");
    pthread_attr_destroy(&attr);
#endif
    pthread_join(t, NULL);
    return 0;
}

#ifdef MAD2_PGO_GEN
/* PGO instrumentation build: SIGUSR1 flushes the profile so the harness can stop the game with a kill. */
extern int __llvm_profile_write_file(void);
static void mad2_pgo_sig(int sig) { (void)sig; __llvm_profile_write_file(); }
__attribute__((constructor)) static void mad2_pgo_init(void) { signal(SIGUSR1, mad2_pgo_sig); }
#endif
#ifdef MAD2_PGO_GEN
extern int __cxa_atexit(void (*)(void *), void *, void *);
int atexit(void (*f)(void)) { return __cxa_atexit((void (*)(void *))f, 0, 0); }
#endif
