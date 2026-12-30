/* UWP runtime: a small pthread layer on the Win32 APIs UWP allows (critical
 * sections, condition variables, CreateThread, QueryPerformanceCounter).
 * The bundled winpthreads static library imports SetSystemTime,
 * GetSystemTimeAdjustment, GetModuleHandleA, SetThreadContext and other calls
 * UWP forbids, so the MAD2_UWP build uses this instead.  Only the functions
 * the runtime and Lua call are present. */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <pthread.h>
#include <pthread_time.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct PMutex { CRITICAL_SECTION cs; } PMutex;
typedef struct PCond { CONDITION_VARIABLE cv; } PCond;

static void init_cs_once(CRITICAL_SECTION *cs, LONG *state) {
    LONG v = InterlockedCompareExchange(state, 1, 0);
    if (v == 0) { InitializeCriticalSection(cs); InterlockedExchange(state, 2); }
    else while (InterlockedCompareExchange(state, 2, 2) != 2) Sleep(0);
}

static PMutex *mutex_get(pthread_mutex_t *m, int create) {
    intptr_t v = __atomic_load_n(m, __ATOMIC_ACQUIRE);
    if (v > 0x10000) return (PMutex *)(uintptr_t)v;
    if (!create) return NULL;
    PMutex *fresh = (PMutex *)calloc(1, sizeof *fresh);
    if (!fresh) return NULL;
    InitializeCriticalSection(&fresh->cs);
    intptr_t old = __atomic_load_n(m, __ATOMIC_ACQUIRE);
    while (old <= 0x10000) {
        intptr_t prev = (intptr_t)InterlockedCompareExchangePointer((PVOID volatile *)m, fresh, (PVOID)old);
        if (prev == old) return fresh;
        old = (intptr_t)prev;
        if (old > 0x10000) { DeleteCriticalSection(&fresh->cs); free(fresh); return (PMutex *)(uintptr_t)old; }
    }
    DeleteCriticalSection(&fresh->cs); free(fresh);
    return (PMutex *)(uintptr_t)old;
}
static PCond *cond_get(pthread_cond_t *c, int create) {
    intptr_t v = __atomic_load_n(c, __ATOMIC_ACQUIRE);
    if (v > 0x10000) return (PCond *)(uintptr_t)v;
    if (!create) return NULL;
    PCond *fresh = (PCond *)calloc(1, sizeof *fresh);
    if (!fresh) return NULL;
    InitializeConditionVariable(&fresh->cv);
    intptr_t old = __atomic_load_n(c, __ATOMIC_ACQUIRE);
    while (old <= 0x10000) {
        intptr_t prev = (intptr_t)InterlockedCompareExchangePointer((PVOID volatile *)c, fresh, (PVOID)old);
        if (prev == old) return fresh;
        old = (intptr_t)prev;
        if (old > 0x10000) { free(fresh); return (PCond *)(uintptr_t)old; }
    }
    free(fresh);
    return (PCond *)(uintptr_t)old;
}

int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a) {
    (void)a;
    __atomic_store_n(m, (intptr_t)0, __ATOMIC_RELEASE);
    return mutex_get(m, 1) ? 0 : ENOMEM;
}
int pthread_mutex_destroy(pthread_mutex_t *m) {
    PMutex *p = mutex_get(m, 0);
    if (p) { DeleteCriticalSection(&p->cs); free(p); }
    __atomic_store_n(m, (intptr_t)-1, __ATOMIC_RELEASE);
    return 0;
}
int pthread_mutex_lock(pthread_mutex_t *m) {
    PMutex *p = mutex_get(m, 1);
    if (!p) return ENOMEM;
    EnterCriticalSection(&p->cs);
    return 0;
}
int pthread_mutex_trylock(pthread_mutex_t *m) {
    PMutex *p = mutex_get(m, 1);
    if (!p) return ENOMEM;
    return TryEnterCriticalSection(&p->cs) ? 0 : EBUSY;
}
int pthread_mutex_unlock(pthread_mutex_t *m) {
    PMutex *p = mutex_get(m, 0);
    if (!p) return EPERM;
    LeaveCriticalSection(&p->cs);
    return 0;
}
int pthread_mutexattr_init(pthread_mutexattr_t *a) { if (a) *a = 0; return 0; }
int pthread_mutexattr_destroy(pthread_mutexattr_t *a) { (void)a; return 0; }
int pthread_mutexattr_settype(pthread_mutexattr_t *a, int type) { if (a) *a = (unsigned)type; return 0; }

int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a) {
    (void)a;
    __atomic_store_n(c, (intptr_t)0, __ATOMIC_RELEASE);
    return cond_get(c, 1) ? 0 : ENOMEM;
}
int pthread_cond_destroy(pthread_cond_t *c) {
    PCond *p = cond_get(c, 0);
    if (p) free(p);
    __atomic_store_n(c, (intptr_t)-1, __ATOMIC_RELEASE);
    return 0;
}
int pthread_cond_signal(pthread_cond_t *c) {
    PCond *p = cond_get(c, 1); if (p) WakeConditionVariable(&p->cv); return 0;
}
int pthread_cond_broadcast(pthread_cond_t *c) {
    PCond *p = cond_get(c, 1); if (p) WakeAllConditionVariable(&p->cv); return 0;
}
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) {
    PCond *p = cond_get(c, 1);
    PMutex *mp = mutex_get(m, 1);
    if (!p || !mp) return EINVAL;
    return SleepConditionVariableCS(&p->cv, &mp->cs, INFINITE) ? 0 : EINVAL;
}
int pthread_cond_timedwait64(pthread_cond_t *c, pthread_mutex_t *m, const struct _timespec64 *ts) {
    PCond *p = cond_get(c, 1);
    PMutex *mp = mutex_get(m, 1);
    if (!p || !mp || !ts) return EINVAL;
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    unsigned long long now100 = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    /* FILETIME epoch 1601; timespec epoch 1970 */
    unsigned long long want100 = (unsigned long long)(ts->tv_sec + 11644473600LL) * 10000000ULL + (unsigned long long)(ts->tv_nsec / 100);
    DWORD ms;
    if (want100 <= now100) ms = 0;
    else {
        unsigned long long d = (want100 - now100) / 10000ULL;
        ms = d > 0x7fffffffULL ? 0x7fffffff : (DWORD)d;
    }
    BOOL ok = SleepConditionVariableCS(&p->cv, &mp->cs, ms);
    if (ok) return 0;
    if (GetLastError() == ERROR_TIMEOUT) return ETIMEDOUT;
    return EINVAL;
}
int pthread_cond_timedwait32(pthread_cond_t *c, pthread_mutex_t *m, const struct _timespec32 *ts) {
    struct _timespec64 t64 = { ts ? (__time64_t)ts->tv_sec : 0, ts ? ts->tv_nsec : 0 };
    return pthread_cond_timedwait64(c, m, &t64);
}
int pthread_condattr_init(pthread_condattr_t *a) { if (a) *a = 0; return 0; }
int pthread_condattr_destroy(pthread_condattr_t *a) { (void)a; return 0; }

/* ---- threads ---------------------------------------------------------------- */
#define MAX_TH 256
static struct { DWORD tid; HANDLE h; void *(*fn)(void *); void *arg; void *ret; int used, done, detached; } g_th[MAX_TH];
static CRITICAL_SECTION g_th_cs;
static LONG g_th_cs_state;

static DWORD WINAPI th_tramp(LPVOID p) {
    int idx = (int)(intptr_t)p;
    void *ret = g_th[idx].fn(g_th[idx].arg);
    EnterCriticalSection(&g_th_cs);
    g_th[idx].ret = ret;
    g_th[idx].done = 1;
    HANDLE h = g_th[idx].h;
    if (g_th[idx].detached) { g_th[idx].used = 0; CloseHandle(h); }
    LeaveCriticalSection(&g_th_cs);
    return 0;
}
int pthread_create(pthread_t *th, const pthread_attr_t *attr, void *(*fn)(void *), void *arg) {
    if (!th || !fn) return EINVAL;
    init_cs_once(&g_th_cs, &g_th_cs_state);
    EnterCriticalSection(&g_th_cs);
    int idx = -1;
    for (int i = 0; i < MAX_TH; i++) if (!g_th[i].used) { idx = i; break; }
    if (idx < 0) { LeaveCriticalSection(&g_th_cs); return EAGAIN; }
    g_th[idx].used = 1; g_th[idx].done = 0; g_th[idx].detached = 0;
    g_th[idx].fn = fn; g_th[idx].arg = arg; g_th[idx].ret = NULL; g_th[idx].h = NULL;
    SIZE_T stack = (attr && attr->s_size) ? attr->s_size : 0;
    /* pthread's stack size is a limit, not a request to commit it all up front. */
    DWORD flags = stack ? STACK_SIZE_PARAM_IS_A_RESERVATION : 0;
    HANDLE h = CreateThread(NULL, stack, th_tramp, (LPVOID)(intptr_t)idx, flags, &g_th[idx].tid);
    if (!h) { g_th[idx].used = 0; LeaveCriticalSection(&g_th_cs); return EAGAIN; }
    g_th[idx].h = h;
    *th = (pthread_t)g_th[idx].tid;
    LeaveCriticalSection(&g_th_cs);
    return 0;
}
int pthread_join(pthread_t t, void **res) {
    init_cs_once(&g_th_cs, &g_th_cs_state);
    EnterCriticalSection(&g_th_cs);
    int idx = -1;
    for (int i = 0; i < MAX_TH; i++) if (g_th[i].used && g_th[i].tid == (DWORD)t) { idx = i; break; }
    HANDLE h = idx >= 0 ? g_th[idx].h : NULL;
    LeaveCriticalSection(&g_th_cs);
    if (!h) return ESRCH;
    WaitForSingleObject(h, INFINITE);
    EnterCriticalSection(&g_th_cs);
    if (res) *res = g_th[idx].ret;
    CloseHandle(g_th[idx].h);
    g_th[idx].used = 0;
    LeaveCriticalSection(&g_th_cs);
    return 0;
}
int pthread_detach(pthread_t t) {
    init_cs_once(&g_th_cs, &g_th_cs_state);
    EnterCriticalSection(&g_th_cs);
    int idx = -1;
    for (int i = 0; i < MAX_TH; i++) if (g_th[i].used && g_th[i].tid == (DWORD)t) { idx = i; break; }
    int done = idx >= 0 ? g_th[idx].done : 0;
    if (idx >= 0) {
        g_th[idx].detached = 1;
        if (done) { CloseHandle(g_th[idx].h); g_th[idx].used = 0; }
    }
    LeaveCriticalSection(&g_th_cs);
    return idx >= 0 ? 0 : ESRCH;
}
pthread_t pthread_self(void) { return (pthread_t)GetCurrentThreadId(); }
int pthread_equal(pthread_t a, pthread_t b) { return a == b; }
int pthread_once(pthread_once_t *o, void (*fn)(void)) {
    if (!o || !fn) return EINVAL;
    LONG v = InterlockedCompareExchange(o, 1, 0);
    if (v == 0) { fn(); InterlockedExchange(o, 2); return 0; }
    while (InterlockedCompareExchange(o, 2, 2) != 2) Sleep(0);
    return 0;
}
int pthread_attr_init(pthread_attr_t *a) { if (!a) return EINVAL; memset(a, 0, sizeof *a); return 0; }
int pthread_attr_destroy(pthread_attr_t *a) { (void)a; return 0; }
int pthread_attr_setstacksize(pthread_attr_t *a, size_t n) { if (!a) return EINVAL; a->s_size = n; return 0; }
int pthread_attr_setdetachstate(pthread_attr_t *a, int flag) { (void)a; (void)flag; return 0; }
int sched_yield(void) { Sleep(0); return 0; }
unsigned sleep(unsigned s) { if (s) Sleep(s * 1000u); return 0; }

/* ---- clock_gettime / nanosleep --------------------------------------------- */
int clock_gettime64(clockid_t clk, struct _timespec64 *tp) {
    if (!tp) return EINVAL;
    if (clk == CLOCK_REALTIME) {
        FILETIME ft; GetSystemTimeAsFileTime(&ft);
        unsigned long long t = (((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime);
        t -= 116444736000000000ULL;
        tp->tv_sec = (__time64_t)(t / 10000000ULL);
        tp->tv_nsec = (long)((t % 10000000ULL) * 100ULL);
        return 0;
    }
    static volatile LONG64 qf;
    static LONG qstate;
    if (InterlockedCompareExchange(&qstate, 1, 0) == 0) {
        LARGE_INTEGER f; QueryPerformanceFrequency(&f);
        InterlockedExchange64(&qf, f.QuadPart);
        InterlockedExchange(&qstate, 2);
    } else {
        while (InterlockedCompareExchange(&qstate, 2, 2) != 2) Sleep(0);
    }
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    long long f = qf;
    long long sec = c.QuadPart / f, rem = c.QuadPart % f;
    tp->tv_sec = (__time64_t)sec;
    tp->tv_nsec = (long)((rem * 1000000000LL) / f);
    return 0;
}
int clock_gettime32(clockid_t clk, struct _timespec32 *tp) {
    struct _timespec64 t; int r = clock_gettime64(clk, &t);
    if (tp) { tp->tv_sec = (__time32_t)t.tv_sec; tp->tv_nsec = t.tv_nsec; }
    return r;
}
int clock_getres64(clockid_t clk, struct _timespec64 *res) {
    (void)clk;
    if (res) { res->tv_sec = 0; res->tv_nsec = 100; }
    return 0;
}
int clock_getres32(clockid_t clk, struct _timespec32 *res) {
    struct _timespec64 t; int r = clock_getres64(clk, &t);
    if (res) { res->tv_sec = 0; res->tv_nsec = t.tv_nsec; }
    return r;
}
int clock_settime64(clockid_t clk, const struct _timespec64 *tp) { (void)clk; (void)tp; return EPERM; }
int nanosleep64(const struct _timespec64 *req, struct _timespec64 *rem) {
    if (!req) return EINVAL;
    long long ms = req->tv_sec * 1000LL + (req->tv_nsec + 999999) / 1000000;
    if (ms > 0) Sleep(ms > 0x7fffffffLL ? 0x7fffffff : (DWORD)ms);
    if (rem) { rem->tv_sec = 0; rem->tv_nsec = 0; }
    return 0;
}
int nanosleep32(const struct _timespec32 *req, struct _timespec32 *rem) {
    struct _timespec64 r64 = { req ? (__time64_t)req->tv_sec : 0, req ? req->tv_nsec : 0 }, o64;
    int r = nanosleep64(&r64, &o64);
    if (rem) { rem->tv_sec = 0; rem->tv_nsec = o64.tv_nsec; }
    return r;
}

/* Older mingw-w64 headers (Ubuntu 22.04 and 24.04) call the plain names; newer ones turn them into the ...64 ones above.
 * Given as assembler names, so that it does not matter what the headers make of them. */
int mad2_uwp_clock_gettime(clockid_t clk, struct _timespec64 *tp) __asm__("clock_gettime");
int mad2_uwp_clock_gettime(clockid_t clk, struct _timespec64 *tp) { return clock_gettime64(clk, tp); }
int mad2_uwp_nanosleep(const struct _timespec64 *req, struct _timespec64 *rem) __asm__("nanosleep");
int mad2_uwp_nanosleep(const struct _timespec64 *req, struct _timespec64 *rem) { return nanosleep64(req, rem); }
int mad2_uwp_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct _timespec64 *ts) __asm__("pthread_cond_timedwait");
int mad2_uwp_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct _timespec64 *ts) { return pthread_cond_timedwait64(c, m, ts); }
