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
#include "runtime_modules.h"
#include "runtime_crt.h"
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

#include "runtime_boot.h"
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
#include "runtime_keyboard.h"
#include "runtime_mouse.h"
#include "native_images.h"
#include "native_net.h"
#include "native_web.h"
#include "native_libretro.h"
#include "native_lua.h"
#define MAD2_TOUCH_DRAW
#include "native_touch.h"
#include "native_cursor_draw.h"
#include "runtime_bootq.h"
#endif

#include "runtime_guest_calls.h"
#include "runtime_critical_sections.h"
#include "runtime_com.h"
#include "runtime_heap.h"
#include "runtime_d3dx_bridge.h"
#include "runtime_threads.h"
#include "runtime_files.h"
#include "runtime_pe.h"
#include "runtime_config.h"
#include "runtime_dom.h"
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
#include "runtime_imports_files.h"
#include "runtime_imports_window.h"
#include "runtime_imports_system.h"
#include "runtime_imports_io.h"
#include "runtime_imports_runtime.h"
#include "runtime_imports_sync.h"
#include "runtime_imports_com.h"
#include "runtime_imports_threads.h"
#include "runtime_imports_crt.h"
#include "runtime_imports_d3dx.h"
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
    if (mad2_import_files(c, s)) return;
    if (mad2_import_window(c, s)) return;
    if (mad2_import_system(c, s)) return;
    if (mad2_import_io(c, s)) return;
    if (mad2_import_runtime(c, s)) return;
    if (mad2_import_sync(c, s)) return;
    if (mad2_import_com(c, s)) return;
    if (mad2_import_threads(c, s)) return;
    if (mad2_import_crt(c, s)) return;
    if (mad2_import_d3dx(c, s)) return;
    fprintf(stderr, "mad2-runtime: UNHANDLED import %s!%s esp=%08x ra=%08x\n",
            s->dll, s->name, c->esp, c->eip);
    exit(42);
}
#undef strcasecmp
#undef strncasecmp

/* MAD2_DISPATCH_HIST buckets live above; declared there so the alarm handler
 * can dump them. */
#include "runtime_fast.h"
#include "runtime_dispatch.h"

#include "runtime_icache.h"
#include "runtime_entry.h"
