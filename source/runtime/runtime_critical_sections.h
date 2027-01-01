/* Real Win32 critical-section emulation backed by host pthread mutexes.
 * Part of linux_runtime.c; included there in its original position. */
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

