/* samp.c: call stack sampler for the 32-bit game thread (perf cannot unwind it). Built and used by stacks.py.
   SAMP=file SAMP_AT=seconds SAMP_N=samples, LD_PRELOAD; only acts in a program whose path has /bins/ in it. 1000 samples a second of processor time; file = u32 count + count addresses each. */
#define _GNU_SOURCE
#include <execinfo.h>
#include <pthread.h>
#include <errno.h>
#include <dirent.h>
#include <stdio.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/syscall.h>
#ifndef sigev_notify_thread_id
#define sigev_notify_thread_id _sigev_un._tid
#endif
#define D 160
static unsigned *buf, pos, n, want; static double at; static const char *out; static struct timespec t0; static timer_t tm;
static void h(int s, siginfo_t *i, void *u) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); if (n >= want) return;
    int k = backtrace((void **)(buf + pos + 1), D); buf[pos] = k; pos += k + 1;
    if (++n == want) { int f = open(out, O_CREAT | O_TRUNC | O_WRONLY, 0644); char *p = (char *)buf; size_t l = pos * 4u; while (l) { ssize_t r = write(f, p, l); if (r <= 0) break; p += r; l -= r; } close(f);
        struct itimerspec z = {0}; timer_settime(tm, 0, &z, 0); }
}
static void *go(void *x) {      /* at the start time: the thread that used the most processor time */
    sigset_t m; sigfillset(&m); pthread_sigmask(SIG_BLOCK, &m, 0); usleep((unsigned)(at * 1e6));
    int best = 0; unsigned long long bt = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e_;
    while (d && (e_ = readdir(d))) { char p[64], b[1024]; if (e_->d_name[0] == '.') continue; snprintf(p, 64, "/proc/self/task/%s/stat", e_->d_name); FILE *f = fopen(p, "r"); if (!f) continue; size_t k = fread(b, 1, 1023, f); fclose(f); b[k] = 0;
        char *q = strrchr(b, ')'); unsigned long long u = 0, s = 0; if (q && sscanf(q + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &u, &s) == 2 && u + s > bt) bt = u + s, best = atoi(e_->d_name); }
    fprintf(stderr, "samp: dir %p errno %d, best %d time %llu pid %d\n", (void *)d, errno, best, bt, getpid());
    struct sigevent e = {0}; e.sigev_notify = SIGEV_THREAD_ID; e.sigev_signo = SIGRTMIN + 9; e.sigev_notify_thread_id = best;
    int r = timer_create((clockid_t)((~(unsigned)best << 3) | 6), &e, &tm); fprintf(stderr, "samp: thread %d, timer %d\n", best, r);
    struct itimerspec v = { { 0, 1000000 }, { 0, 1000000 } }; if (!r) timer_settime(tm, 0, &v, 0); return 0;
}
__attribute__((constructor)) static void init(void) {
    char me[512] = ""; readlink("/proc/self/exe", me, 511); out = getenv("SAMP"); if (!out || !strstr(me, "/bins/")) return;
    at = atof(getenv("SAMP_AT") ?: "13"); want = atoi(getenv("SAMP_N") ?: "4000"); buf = malloc(want * (D + 1) * 4u); void *w[4]; backtrace(w, 4); clock_gettime(CLOCK_MONOTONIC, &t0);
    struct sigaction a = {0}; a.sa_sigaction = h; a.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGRTMIN + 9, &a, 0);
    pthread_t th; pthread_create(&th, 0, go, 0);
}
