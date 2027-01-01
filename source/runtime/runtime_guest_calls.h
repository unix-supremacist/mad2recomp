/* Nested host->guest call frames, TLS values, host DLL handles and FLS slots.
 * Part of linux_runtime.c; included there in its original position. */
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

