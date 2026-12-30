/* MAD2_FRAMELOG=file: one record per Present, straight into a mapped file (no write calls, so the log itself cannot cause a hitch).
 * Record: double time of the call (ms, CLOCK_MONOTONIC), float ms from the previous return to this call (the game's own work), float ms inside Present.
 * tools/test/framelog.py prints the hitches and what they have in common. */
#ifndef NATIVE_FRAMELOG_H
#define NATIVE_FRAMELOG_H
#ifdef _WIN32
static void mad2_framelog(int after) { (void)after; }
#else
#include <sys/mman.h>
#include <fcntl.h>
static void mad2_framelog(int after) {
    enum { MAXF = 1 << 19 };
    struct R { double t; float work, present; };
    static struct R *r; static int state; static unsigned n; static double t0, t1;
    if (state < 0) return;
    if (!state) {
        const char *e = getenv("MAD2_FRAMELOG"); state = -1; if (!e || !*e) return;
        int fd = open(e, O_RDWR | O_CREAT | O_TRUNC, 0644); if (fd < 0 || ftruncate(fd, MAXF * sizeof(struct R))) return;
        void *m = mmap(NULL, MAXF * sizeof(struct R), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd);
        if (m == MAP_FAILED) return;
        r = m; state = 1;
    }
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); double t = ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
    if (!after) { t0 = t; return; }
    if (n < MAXF) { r[n].t = t0; r[n].work = t1 ? (float)(t0 - t1) : 0; r[n].present = (float)(t - t0); n++; }
    t1 = t;
}
#endif

/* MAD2_FPS_LIMIT=hz (launcher: Frame cap). Waits for fixed points in time, not "one period since the last frame", so a frame that came late does not
 * push all later ones back: the average stays at the cap. Sleeps until 0.6 ms before the point, then spins. DXVK's own limiter lost 5-10 % here. */
static void mad2_fps_limit(void) {
    static double cap = -1, next, last_hz = -1;
    if (cap < 0) { const char *e = getenv("MAD2_FPS_LIMIT"); double hz = e ? atof(e) : 0; cap = hz >= 5 ? hz : 0; }
    double hz = mad2_pace_limit_hz(cap);              /* native_pace.h: clearing has no limit, loading 60/240 */
    if (hz <= 0) { last_hz = 0; return; }
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); double now = ts.tv_sec * 1e9 + ts.tv_nsec;
    double period = 1e9 / hz;
    if (last_hz != hz) { last_hz = hz; next = now; return; }      /* first frame of a phase / start: no wait */
    next += period;
    if (now > next + period || next > now + 2 * period) { next = now; return; }      /* loading, a slow scene: start over from here */
#ifdef _WIN32
    if (next - now > 2.1e6) Sleep((DWORD)((next - now - 1.6e6) / 1e6));       /* (Sleep is up to a millisecond late) */
#else
    if (next - now > 0.7e6) { double w = next - 0.6e6; struct timespec a = { (time_t)(w / 1e9), 0 }; a.tv_nsec = (long)(w - a.tv_sec * 1e9);
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &a, NULL); }
#endif
    do clock_gettime(CLOCK_MONOTONIC, &ts); while (ts.tv_sec * 1e9 + ts.tv_nsec < next);
}
#endif
