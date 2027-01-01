/* Guest CreateThread emulation on host pthreads.
 * Part of linux_runtime.c; included there in its original position. */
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

