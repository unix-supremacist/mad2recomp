/* Host-side Win32 synchronization for native32; handles are not pointers.
 *
 * Diagnostics contract (the "diagnose any locks" requirement):
 *   - ALWAYS ON (rate-limited): WAIT_TIMEOUT returns, WAIT_FAILED (unknown
 *     handles), table-full failures, and any wait longer than 1 s.
 *   - MAD2_SYNC_LOG=1: full create/set/wait trace with durations.
 *   - Counters are dumped at game_main return and by the hang alarm via
 *     mad2_sync_stats_dump(). */
#ifndef MAD2_NATIVE_SYNC_H
#define MAD2_NATIVE_SYNC_H
#include <errno.h>
#define MAD2_SYNC_BASE 0x73010000u
#define MAD2_SYNC_MAX 524288u   /* was 2048: never freed, ~3 objects/s of play, so voice, music and effects all failed ~12 min in */
struct mad2_sync_object {
    unsigned active, manual, signaled, kind, limit;
    /* kind: 1 event, 2 semaphore, 3 mutex (auto-reset, initially owned-none,
     * ReleaseMutex re-signals) */
    u32 creator_ra;      /* guest call site that created it */
    unsigned releases;   /* lifetime set/release count (0 = never signaled) */
};
#ifdef _WIN32
static struct mad2_sync_object mad2_sync_objects[MAD2_SYNC_MAX];
#else       /* two tables of 14 and 24 MB: as plain variables they pushed the end of the program so far up that the C heap, which Linux starts at a random place behind it, now and then lay where fmod.dll (0x10000000) has to go */
static struct mad2_sync_object *mad2_sync_objects;
#endif
static unsigned mad2_sync_count;
static pthread_mutex_t mad2_sync_mu = PTHREAD_MUTEX_INITIALIZER;
/* One condvar per object: a signal wakes only that object's waiters, not every waiting thread (all-zero == the
 * glibc PTHREAD_COND_INITIALIZER). */
#ifdef _WIN32
static pthread_cond_t mad2_sync_cvs[MAD2_SYNC_MAX];
#else
#include <sys/mman.h>
static pthread_cond_t *mad2_sync_cvs;
__attribute__((constructor)) static void mad2_sync_tables(void) {
    size_t a = (sizeof *mad2_sync_objects * MAD2_SYNC_MAX + 4095) & ~(size_t)4095, b = sizeof *mad2_sync_cvs * MAD2_SYNC_MAX; void *p = mmap(sizeof(void *) == 4 ? (void *)0x12000000u : NULL, a + b, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) { perror("mad2-sync: no memory"); _exit(2); }
    mad2_sync_objects = p; mad2_sync_cvs = (pthread_cond_t *)((char *)p + a);
}
#endif
#define MAD2_SYNC_CV(o) (&mad2_sync_cvs[(o) - mad2_sync_objects])
/* Guest caller of the current import (set by the runtime to &g_cur_guest_eip
 * in main()); used to tag sync ops with their call site. */
static u32 *mad2_sync_ra;

/* ---- observability ------------------------------------------------- */
static struct {
    unsigned creates, waits, timeouts, failed, sets, releases;
    unsigned slow_waits, max_wait_ms;
} mad2_sync_stats;
static unsigned mad2_sync_timeouts_logged, mad2_sync_failed_logged;
static int mad2_sync_log_on(void) {
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("MAD2_SYNC_LOG");
        v = (e && *e && strcmp(e, "0")) ? 1 : 0;
    }
    return v;
}
/* Nudge watchdog: an infinite wait that never sees a single release is almost
 * always a stubbed subsystem's missing callback (observed: SoundRTLib
 * !registerToInsight and havokLinkCommonLib boot gates). After this many ms
 * (default 10000; MAD2_SYNC_NUDGE=0 disables) release the object ONCE, very
 * loudly, so boot progresses instead of deadlocking. Real signalers arrive in
 * milliseconds, so healthy waits never see it. */
static unsigned long long mad2_sync_nudge_ms(void) {
    static long long v = -1;
    if (v < 0) {
        const char *e = getenv("MAD2_SYNC_NUDGE");
        /* Diagnostic ONLY, default OFF: nudging a stuck gate releases its
         * consumer into a half-initialized subsystem and CRASHES it (30s and
         * 300s nudges both produced the SoundRTLib/havok consumer NULL
         * derefs). The stuck gates are otherwise benign. */
        v = e ? atoll(e) : 0;
    }
    return (unsigned long long)(v < 0 ? 0 : v);
}
static unsigned long long mad2_sync_now_ms(void);
/* ---- guest GIL -------------------------------------------------------
 * The engine was written for effectively single-core scheduling: its object
 * lifecycles (controller lists, memory-context globals, Havok registries)
 * have read-while-teardown races that Windows' quanta almost never expose but
 * true 4-core parallelism hits constantly (the flaky SIGSEGV family: NULL
 * vtables / NULL context globals). Translated guest code therefore serializes
 * on this lock, held from a guest entry (thread start, call_guest) until the
 * thread actually blocks (sync wait, sleep) - as close to the original's
 * effective concurrency as we can get. MAD2_GUEST_GIL=0 restores parallel
 * guest code (for A/B and perf work). */
static pthread_mutex_t g_gil_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_gil_cv = PTHREAD_COND_INITIALIZER;
static pthread_t g_gil_owner;
static int g_gil_held;
static unsigned long long g_gil_since;
static unsigned g_yield_calls;
static int mad2_gil_on(void) {
    static int v = -1;
    if (v < 0) {
        /* Opt-in: MAD2_GUEST_GIL=1. The GIL removes the lifecycle-race crash
         * family but serializes guest code (slower loads) and currently trips
         * the havok-link job worker's not-yet-loaded-resource NULL deref
         * (igCore!FUN_20010e60). Default keeps the proven pre-GIL baseline. */
        const char *e = getenv("MAD2_GUEST_GIL");
        v = (e && atoi(e) != 0) ? 1 : 0;
    }
    return v;
}
static void mad2_gil_acquire(void) {
    if (!mad2_gil_on()) return;
    pthread_t me = pthread_self();
    pthread_mutex_lock(&g_gil_mu);
    while (g_gil_held && !pthread_equal(g_gil_owner, me))
        pthread_cond_wait(&g_gil_cv, &g_gil_mu);
    g_gil_held = 1; g_gil_owner = me;
    g_gil_since = mad2_sync_now_ms();
    pthread_mutex_unlock(&g_gil_mu);
}
static void mad2_gil_release(void) {
    if (!mad2_gil_on()) return;
    pthread_mutex_lock(&g_gil_mu);
    if (g_gil_held && pthread_equal(g_gil_owner, pthread_self())) {
        g_gil_held = 0;
        pthread_cond_broadcast(&g_gil_cv);
    }
    pthread_mutex_unlock(&g_gil_mu);
}
/* Quantum-gated yield: single-core Windows preempted guest code on ~10ms
 * scheduler quanta, not at every call. Yielding more often than that reopens
 * the mid-teardown read races the GIL exists to close (observed: a poll-yield
 * per iteration let a producer mutate a registry under a consumer). Holding
 * longer than a quantum risks starving a spin, so yield at the quantum. */
static void mad2_gil_yield(void) {
    /* With the GIL off: a thread that asks again and again (a loop that waits for another thread) must give its turn away, or the others get neither
     * the lock of the table nor the processor (cutscene steps and gate signalers never ran). But the three single questions the game asks
     * for every picture must not: when the PC is busy, each turn costs until the others are done, on Windows whole clock ticks (1/64 s). So the first ones of a row
     * are free; a row ends when half a millisecond passes without a question. */
    if (!mad2_gil_on()) {
        static _Thread_local unsigned row; static _Thread_local double last; double now = wh_now();
        if (now - last > .0005) row = 0;
        last = now; if (++row < 8) return;
        __atomic_fetch_add(&g_yield_calls, 1, __ATOMIC_RELAXED); double wh = wh_in(); sched_yield(); wh_out(WH_YIELD, wh); last = wh_now(); return;
    }
    { static _Thread_local unsigned yield_n;
      if ((++yield_n & 0xffu) != 0) return; }
    pthread_mutex_lock(&g_gil_mu);
    int mine = g_gil_held && pthread_equal(g_gil_owner, pthread_self());
    unsigned long long held = mine ? (mad2_sync_now_ms() - g_gil_since) : 0;
    pthread_mutex_unlock(&g_gil_mu);
    if (mine && held >= 10) {
        mad2_gil_release();
        /* Guaranteed window: without it the releaser barges straight back in
         * ahead of the broadcast-woken waiters and starves them forever (the
         * producer thread never ran). 100us per 10ms quantum = ~1% cost. */
        struct timespec w = { 0, 100000L };
        nanosleep(&w, NULL);
        mad2_gil_acquire();
    }
}
static unsigned long long mad2_sync_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000ull + (unsigned)(ts.tv_nsec / 1000000);
}
static void mad2_sync_stats_dump(const char *why) {
    fprintf(stderr, "mad2-sync: stats (%s): creates=%u waits=%u timeouts=%u "
            "wait_failed=%u sets=%u releases=%u slow_waits(>1s)=%u max_wait=%ums\n",
            why, mad2_sync_stats.creates, mad2_sync_stats.waits,
            mad2_sync_stats.timeouts, mad2_sync_stats.failed, mad2_sync_stats.sets,
            mad2_sync_stats.releases, mad2_sync_stats.slow_waits,
            mad2_sync_stats.max_wait_ms);
    fflush(stderr);
}

static struct mad2_sync_object *mad2_sync_lookup(u32 h) {
    if (h < MAD2_SYNC_BASE || (h-MAD2_SYNC_BASE)%4) return NULL;
    unsigned i = (h-MAD2_SYNC_BASE)/4;
    return i < mad2_sync_count && mad2_sync_objects[i].active ? &mad2_sync_objects[i] : NULL;
}
static u32 mad2_sync_alloc(struct mad2_sync_object proto) {
    pthread_mutex_lock(&mad2_sync_mu);
    u32 h = 0;
    if (mad2_sync_count < MAD2_SYNC_MAX) {
        unsigned i = mad2_sync_count++;
        if (mad2_sync_count == MAD2_SYNC_MAX / 4 * 3) fprintf(stderr, "mad2-sync: table 75%% full (%u of %u)\n", mad2_sync_count, MAD2_SYNC_MAX);
        proto.creator_ra = mad2_sync_ra ? *mad2_sync_ra : 0;
        proto.releases = 0;
        mad2_sync_objects[i] = proto;
#ifdef _WIN32
        pthread_cond_init(&mad2_sync_cvs[i], NULL);   /* winpthreads' static initializer is not all-zero */
#endif
        h = MAD2_SYNC_BASE + 4*i;
    }
    pthread_mutex_unlock(&mad2_sync_mu);
    if (!h)
        fprintf(stderr, "mad2-sync: TABLE FULL (%u objects) - create failed; "
                "waits on the returned handle will report WAIT_FAILED. "
                "Raise MAD2_SYNC_MAX.\n", MAD2_SYNC_MAX);
    return h;
}
static u32 mad2_event_create(unsigned manual, unsigned initial) {
    u32 h = mad2_sync_alloc((struct mad2_sync_object){1, !!manual, !!initial, 1, 1});
    mad2_sync_stats.creates++;
    if (mad2_sync_log_on())
        fprintf(stderr, "mad2-sync: t=%llums CreateEvent h=%08x manual=%u init=%u ra=%08x\n",
                mad2_sync_now_ms(), h, !!manual, !!initial,
                mad2_sync_ra ? *mad2_sync_ra : 0);
    return h;
}
static u32 mad2_semaphore_create(u32 initial, u32 limit) {
    if (!limit || limit > 0x7fffffffu || initial > limit) return 0;
    u32 h = mad2_sync_alloc((struct mad2_sync_object){1, 0, initial, 2, limit});
    mad2_sync_stats.creates++;
    if (mad2_sync_log_on())
        fprintf(stderr, "mad2-sync: t=%llums CreateSemaphore h=%08x init=%u max=%u ra=%08x\n",
                mad2_sync_now_ms(), h, initial, limit,
                mad2_sync_ra ? *mad2_sync_ra : 0);
    return h;
}
/* Mutex: modeled as an auto-reset event that starts signaled (unowned).
 * Uncontended Enter = consume; ReleaseMutex = re-signal. This is correct for
 * the engine's non-abandoned usage; the old code returned fake handles
 * (0x0002xxxx) that no wait implementation recognized, so
 * WaitForSingleObject on a mutex returned WAIT_FAILED instantly. */
static u32 mad2_mutex_create(void) {
    u32 h = mad2_sync_alloc((struct mad2_sync_object){1, 0, 1, 3, 1});
    mad2_sync_stats.creates++;
    if (mad2_sync_log_on())
        fprintf(stderr, "mad2-sync: t=%llums CreateMutex h=%08x ra=%08x\n", mad2_sync_now_ms(), h,
                mad2_sync_ra ? *mad2_sync_ra : 0);
    return h;
}
static u32 mad2_sync_wait(u32 h, u32 ms) {
    unsigned long long t0 = mad2_sync_now_ms();
    u32 ra = mad2_sync_ra ? *mad2_sync_ra : 0;
    if (mad2_sync_log_on())
        fprintf(stderr, "mad2-sync: t=%llums WAIT-ENTER h=%08x ms=%08x ra=%08x\n",
                t0, h, ms, ra);
    struct timespec end;
    if (ms != 0xffffffffu) {
        clock_gettime(CLOCK_REALTIME, &end);
        end.tv_sec += ms / 1000;
        end.tv_nsec += (long)(ms % 1000) * 1000000L;
        if (end.tv_nsec >= 1000000000L) { end.tv_sec++; end.tv_nsec -= 1000000000L; }
    }
    /* A blocking wait gives up the guest GIL so the signaler's guest code can
     * run; a POLLED wait yields briefly - a guest busy-poll loop must not
     * starve the producer it is polling for (single-core Windows preempted
     * spins; the GIL needs the same courtesy). */
    int gil_dropped = 0;
    if (ms) { mad2_gil_release(); gil_dropped = 1; }
    else mad2_gil_yield();
    double wh = wh_in();
    pthread_mutex_lock(&mad2_sync_mu);
    struct mad2_sync_object *o = mad2_sync_lookup(h);
    unsigned long long nudge_ms = mad2_sync_nudge_ms();
    while (o && o->active && !o->signaled && ms) {
        int rc;
        if (ms == 0xffffffffu) {
            /* Sliced so the nudge watchdog can fire; each wake re-checks. */
            struct timespec slice;
            clock_gettime(CLOCK_REALTIME, &slice);
            slice.tv_sec += 2;
            rc = pthread_cond_timedwait(MAD2_SYNC_CV(o), &mad2_sync_mu, &slice);
            /* The shared condvar wakes constantly (other objects' traffic), so
             * the watchdog must run on EVERY wake, not just ETIMEDOUT. */
            if (nudge_ms && !o->releases &&
                (mad2_sync_now_ms() - t0) >= nudge_ms) {
                fprintf(stderr, "mad2-sync: NUDGE h=%08x after %llums waiting for the "
                        "FIRST signal (creator ra=%08x kind=%u) - releasing once to "
                        "unblock boot; this masks a missing producer (stubbed "
                        "subsystem callback), not a wait-layer bug\n",
                        h, mad2_sync_now_ms() - t0, o->creator_ra, o->kind);
                if (o->kind == 2) { if (o->signaled < o->limit) o->signaled++; }
                else o->signaled = 1;
                o->releases = 1;
                pthread_cond_broadcast(MAD2_SYNC_CV(o));
            }
            continue;
        }
        rc = pthread_cond_timedwait(MAD2_SYNC_CV(o), &mad2_sync_mu, &end);
        if (rc == ETIMEDOUT) break;
    }
    u32 result = !o ? 0xffffffffu : !o->signaled ? 258u : 0;
    if (o && !result && !o->manual) o->signaled--;
    pthread_mutex_unlock(&mad2_sync_mu); wh_out(WH_WAIT, wh);
    unsigned elapsed = (unsigned)(mad2_sync_now_ms() - t0);
    mad2_sync_stats.waits++;
    if (elapsed > mad2_sync_stats.max_wait_ms) mad2_sync_stats.max_wait_ms = elapsed;
    if (result == 258u) mad2_sync_stats.timeouts++;
    if (result == 0xffffffffu) mad2_sync_stats.failed++;
    if (elapsed > 1000u && result == 0) {
        mad2_sync_stats.slow_waits++;
        fprintf(stderr, "mad2-sync: SLOW wait h=%08x ms=%08x took %ums (ok)\n",
                h, ms, elapsed);
    }
    /* Always-on, rate-limited: the interesting failures must never be silent. */
    if (result == 258u && (mad2_sync_timeouts_logged < 40 || !(mad2_sync_timeouts_logged % 200))) {
        fprintf(stderr, "mad2-sync: WAIT_TIMEOUT h=%08x ms=%08x after %ums "
                "(wait #%u; more at MAD2_SYNC_LOG=1)\n", h, ms, elapsed,
                mad2_sync_stats.waits);
        mad2_sync_timeouts_logged++;
    } else if (result == 0xffffffffu && (mad2_sync_failed_logged < 40 || !(mad2_sync_failed_logged % 200))) {
        fprintf(stderr, "mad2-sync: WAIT_FAILED h=%08x ms=%08x unknown/dead handle "
                "(wait #%u)\n", h, ms, mad2_sync_stats.waits);
        mad2_sync_failed_logged++;
    }
    if (mad2_sync_log_on())
        fprintf(stderr, "mad2-sync: t=%llums wait h=%08x ms=%08x -> %u (%ums)\n",
                mad2_sync_now_ms(), h, ms, result, elapsed);
    if (gil_dropped) mad2_gil_acquire();
    return result;
}
static u32 mad2_event_set(u32 h, unsigned value) {
    pthread_mutex_lock(&mad2_sync_mu);
    struct mad2_sync_object *o = mad2_sync_lookup(h);
    if (o && (o->kind == 1 || o->kind == 3)) {
        o->signaled = !!value;
        if (value) { o->releases++; pthread_cond_broadcast(MAD2_SYNC_CV(o)); }
    }
    pthread_mutex_unlock(&mad2_sync_mu);
    u32 ok = o && (o->kind == 1 || o->kind == 3);
    if (ok) {
        mad2_sync_stats.sets += !!value;
        mad2_sync_stats.releases += !value;
        if (mad2_sync_log_on())
            fprintf(stderr, "mad2-sync: t=%llums %s h=%08x ra=%08x\n", mad2_sync_now_ms(),
                    value ? "Set" : "Reset", h, mad2_sync_ra ? *mad2_sync_ra : 0);
    }
    return ok;
}
static u32 mad2_semaphore_release(u32 h, u32 count, u32 *previous) {
    pthread_mutex_lock(&mad2_sync_mu);
    struct mad2_sync_object *o = mad2_sync_lookup(h);
    u32 ok = o && o->kind == 2 && count && count <= o->limit-o->signaled;
    if (ok) {
        *previous = o->signaled;
        o->signaled += count;
        o->releases += count;
        pthread_cond_broadcast(MAD2_SYNC_CV(o));
    }
    pthread_mutex_unlock(&mad2_sync_mu);
    if (ok) {
        mad2_sync_stats.releases += count;
        if (mad2_sync_log_on())
            fprintf(stderr, "mad2-sync: t=%llums ReleaseSemaphore h=%08x count=%u ra=%08x\n",
                    mad2_sync_now_ms(), h, count, mad2_sync_ra ? *mad2_sync_ra : 0);
    } else
        fprintf(stderr, "mad2-sync: ReleaseSemaphore FAILED h=%08x count=%u "
                "(unknown handle or over-limit)\n", h, count);
    return ok;
}
#endif
