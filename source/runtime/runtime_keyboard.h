/* SDL scancode -> DirectInput/virtual-key mapping, key snapshot and keyboard-to-pad helpers.
 * Part of linux_runtime.c; included there in its original position. */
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
