/* For developers: exact and short measurements, and pictures to compare two builds with. Off without MAD2_BENCH.
 *   MAD2_BENCH="SKIP:HOLD:RUN SKIP:HOLD:RUN ..", counted from the moment the level has a player (an intro without one is hurried through as well, with A):
 *     SKIP  so many steps of the game (1/60 s each) as fast as they go, hardly anything drawn
 *     HOLD  so many seconds the same picture again and again: the game stands still, drawing alone is measured. Its 40th picture is saved (MAD2_D3D_DUMP_BB=1 and .._DIR)
 *     RUN   so many seconds with exactly one step of 1/60 s in every picture
 *   then the program ends. One line for each measurement: the median picture's processor cycles, instructions, cache misses, wrong branches (this thread, without the kernel) and time.
 * docs/PERFORMANCE-NOTES.md; tools/perf/bench.py runs it and compares. Included by linux_runtime.c after native_tick60.h. */
#ifndef NATIVE_BENCH_H
#define NATIVE_BENCH_H
#include "native_count.h"
#if defined(__linux__) && !defined(__ANDROID__)
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
enum { BN_CNT = 5, BN_MAX = 20000 };
static struct { int on, started, st, n; long skip[8]; double hold[8], run[8]; int fd[BN_CNT]; u64 was[BN_CNT]; double t0, last; unsigned k; } mad2_bn = { .on = -1 };
static struct bn_s { float v[BN_CNT + 1]; } *bn_s;
static void bn_open(void) {
    static const struct { u32 type; u64 cfg; } e[BN_CNT] = { { PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES }, { PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS },
        { PERF_TYPE_HW_CACHE, PERF_COUNT_HW_CACHE_L1I | PERF_COUNT_HW_CACHE_OP_READ << 8 | PERF_COUNT_HW_CACHE_RESULT_MISS << 16 },
        { PERF_TYPE_HW_CACHE, PERF_COUNT_HW_CACHE_L1D | PERF_COUNT_HW_CACHE_OP_READ << 8 | PERF_COUNT_HW_CACHE_RESULT_MISS << 16 }, { PERF_TYPE_HARDWARE, PERF_COUNT_HW_BRANCH_MISSES } };
    for (int i = 0; i < BN_CNT; i++) {
        struct perf_event_attr a = { .size = sizeof a, .type = e[i].type, .config = e[i].cfg, .exclude_kernel = 1, .exclude_hv = 1 };
        mad2_bn.fd[i] = (int)syscall(__NR_perf_event_open, &a, 0, -1, -1, 0);
        if (mad2_bn.fd[i] < 0) fprintf(stderr, "mad2-bench: no counter %d\n", i);
    }
}
static int bn_cmp(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static void bn_sample(void) {
    double t = mad2_t60_now(); u64 v[BN_CNT]; struct bn_s s;
    for (int i = 0; i < BN_CNT; i++) { v[i] = 0; if (mad2_bn.fd[i] >= 0 && read(mad2_bn.fd[i], &v[i], 8) != 8) v[i] = 0; s.v[i] = (float)(v[i] - mad2_bn.was[i]); mad2_bn.was[i] = v[i]; }
    s.v[BN_CNT] = (float)((t - mad2_bn.last) * 1e6); mad2_bn.last = t;
    if (mad2_bn.k++ && mad2_bn.k - 2 < BN_MAX) bn_s[mad2_bn.k - 2] = s;      /* the first one is from before */
}
static void bn_report(const char *what) {
    unsigned n = mad2_bn.k > 1 ? mad2_bn.k - 1 : 0; if (n > BN_MAX) n = BN_MAX; mad2_bn.k = 0; if (n < 3) { fprintf(stderr, "mad2-bench: %d %s: only %u pictures\n", mad2_bn.st, what, n); return; }
    float *x = malloc(n * sizeof *x), md[BN_CNT + 1], lo = 0;
    for (int i = 0; i <= BN_CNT; i++) { for (unsigned k = 0; k < n; k++) x[k] = bn_s[k].v[i]; qsort(x, n, sizeof *x, bn_cmp); md[i] = x[n / 2]; if (!i) lo = x[n / 10]; }
    fprintf(stderr, "mad2-bench: %d %s %u pictures; median: %.4f M cycles (tenth %.4f), %.4f M instructions, %.2f k icache, %.2f k dcache, %.2f k branches, %.1f us\n",
            mad2_bn.st, what, n, md[0] / 1e6, lo / 1e6, md[1] / 1e6, md[2] / 1e3, md[3] / 1e3, md[4] / 1e3, md[5]);
    free(x);
}
static int bn_ready(void) {
    if (mad2_bn.on >= 0) return mad2_bn.on;
    const char *e = getenv("MAD2_BENCH"); int n = 0, k;
    for (; e && n < 8 && sscanf(e, " %ld:%lf:%lf%n", &mad2_bn.skip[n], &mad2_bn.hold[n], &mad2_bn.run[n], &k) == 3; n++) e += k;
    mad2_bn.n = n; mad2_bn.on = n > 0;
    if (n) { bn_s = malloc(BN_MAX * sizeof *bn_s); mad2_eng.on = 1; mad2_eng.smooth = 0; }      /* t60_draw: without it the particles' meshes are gone in the second picture of a step, and the game crashes */
    return mad2_bn.on;
}
extern int __llvm_profile_write_file(void) __attribute__((weak));      /* a program made with -fprofile-generate (tools/perf/profile.py): its counters */
extern void __llvm_profile_reset_counters(void) __attribute__((weak));
/* which part we are in: 0 skip, 1 settle (2/3 s, not measured), 2 hold, 3 run */
static int bn_part;
static void bn_next(double t) {
    for (;;) {
        if (bn_part == 2) { bn_report("hold"); }
        if (bn_part == 3) { bn_report("run"); }
        if (++bn_part > 3) { bn_part = 0; mad2_bn.st++; }
        if (mad2_bn.st >= mad2_bn.n) { if (mad2_hot_native == 2) fprintf(stderr, "mad2-hot: %u calls of hand-written functions compared, %u differ\n", mad2_hot_checked, mad2_hot_wrong);
            fprintf(stderr, "mad2-bench: end\n"); fflush(0); if (__llvm_profile_write_file) __llvm_profile_write_file(); mad2_count_write(); _exit(0); }
        mad2_bn.t0 = t; mad2_bn.k = 0;
        if (bn_part == 2) { static int once; if (!once++) { mad2_count_reset(); if (__llvm_profile_reset_counters) __llvm_profile_reset_counters(); } }      /* (not the loading) */
        if (bn_part == 0 && mad2_bn.skip[mad2_bn.st] <= 0) continue;
        if (bn_part == 1 && mad2_bn.hold[mad2_bn.st] <= 0) continue;
        if (bn_part == 2 && mad2_bn.hold[mad2_bn.st] <= 0) continue;
        if (bn_part == 3 && mad2_bn.run[mad2_bn.st] <= 0) continue;
        if (bn_part == 2) fprintf(stderr, "mad2-bench: %d holding after %u steps\n", mad2_bn.st, t60_ticks);
        return;
    }
}
static unsigned bn_still;      /* pictures of the hold */
static unsigned bn_early;      /* steps hurried through before the player is there */
static int bn_scene(void) {      /* the level is loaded: its scene has things in it */
    u32 s = rd32(mad2_eng.scene), l = s && t60_ok(s, 0x50) ? rd32(s + 0x44) : 0; return l && t60_ok(l, 0x18) && rd32(l + 8) > 5;
}
static int bn_tick(XCtx *c, u32 target, void (*call)(XCtx *, u32)) {      /* 1: done */
    if (!bn_ready()) return 0;
    static double t00; if (t00 == 0) t00 = mad2_t60_now();
    if (!mad2_bn.started) {
        if (t60_speed()) { mad2_bn.started = 1; bn_open(); fprintf(stderr, "mad2-bench: the player is there after %u steps, %.1f s\n", bn_early, mad2_t60_now() - t00); bn_part = -1; bn_next(mad2_t60_now()); }
        else if (!bn_early && !bn_scene() && mad2_t60_now() - t00 < 5) return 0;      /* (some scenes begin with next to nothing in them) */
        else if (!bn_early++) fprintf(stderr, "mad2-bench: the level is there after %.1f s\n", mad2_t60_now() - t00);
        mad2_pad_or = !mad2_bn.started && (bn_early & 63) >= 32 && (bn_early & 63) < 40 ? 0x1000 : 0;
    }
    if (mad2_bn.started && bn_part == 0 && mad2_bn.skip[mad2_bn.st]-- <= 0) bn_next(mad2_t60_now());
    if (mad2_bn.started && (bn_part == 1 || bn_part == 2)) { bn_still++; c->eip = rd32(c->esp); c->esp += 4; return 1; }
    { static double last; double now = mad2_t60_now(); if (!mad2_bn.started || bn_part == 0) { double d = 1.0 / 60 - (now - last); if (last > 0 && d > 0) mad2_clock_ahead += d; } last = now; }      /* intros run by the clock */
    u32 core = c->ecx, el = call_guest_ecx(mad2_eng.timer, rd32(core + 0x30), 0, 0, 0, 0, (c->esp - 0x800) & ~15u);
    GF(core + 0x38) = (float)(el * 3.814697265625e-6 - 1.0 / 60); t60_ticks++; t60_run(c, target, call, 1);
    return 1;
}
static int bn_draw(XCtx *c) {      /* 1: this picture is left out */
    if (mad2_bn.on != 1 || (!mad2_bn.started && !bn_early)) return 0;
    if (!mad2_bn.started || bn_part == 0) { if ((mad2_bn.started ? mad2_bn.skip[mad2_bn.st] : (long)bn_early) & 31) { c->eip = rd32(c->esp); c->esp += 4; return 1; } return 0; }
    double t = mad2_t60_now(), d = t - mad2_bn.t0;
    if (bn_part != 1 && bn_part != 2) bn_still = 0;
    if (bn_part == 1 && bn_still == 40) mad2_bb_now = 1;      /* the same picture whatever the speed */
    if (bn_part == 1 && d > 0.67) bn_next(t);
    else if (bn_part == 2 && d > mad2_bn.hold[mad2_bn.st]) bn_next(t);
    else if (bn_part == 3 && d > mad2_bn.run[mad2_bn.st]) bn_next(t);
    if (bn_part >= 2) { bn_sample(); mad2_count_pictures++; }
    return 0;
}
#else
static int bn_tick(XCtx *c, u32 target, void (*call)(XCtx *, u32)) { (void)c; (void)target; (void)call; return 0; }
static int bn_draw(XCtx *c) { (void)c; return 0; }
#endif
#endif
