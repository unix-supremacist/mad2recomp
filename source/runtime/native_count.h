/* A program that counts (MAD2_PROFILE=count in launcher/hot.go, XRC_COUNT_CALLS in xrc.h): how often every translated function runs, and where the calls
 * through a register or a table go. MAD2_COUNT_FILE=<file> gets it at the end of a measurement (native_bench.h):
 *   pictures N  /  f ADDRESS N  /  c RETURN-ADDRESS FUNCTION N TARGET N [TARGET N ..]
 * tools/perf/profile.py makes source/profile from it. */
#ifndef NATIVE_COUNT_H
#define NATIVE_COUNT_H
static unsigned mad2_count_pictures;
int mad2_hot_native = 1; unsigned mad2_hot_checked, mad2_hot_wrong;      /* native_hot.h */
__attribute__((constructor)) static void mad2_hot_init(void) { const char *e = getenv("MAD2_HOT_NATIVE"); if (e) mad2_hot_native = *e == '0' ? 0 : *e == 'c' ? 2 : 1; }
void mad2_hot_differs(u32 fn, u32 is, u32 should) { if (mad2_hot_wrong++ < 20) fprintf(stderr, "mad2-hot: %08x: %08x instead of %08x\n", fn, is, should); }
#ifdef XRC_COUNT_CALLS
static XrcCount *cn_fns; static XrcSite *cn_sites; static volatile int cn_lock;
static void cn_take(void) { while (__sync_lock_test_and_set(&cn_lock, 1)) sched_yield(); }
void xrc_count_reg(XrcCount *k) { cn_take(); if (!k->reg) { k->reg = 1; k->next = cn_fns; cn_fns = k; } __sync_lock_release(&cn_lock); }
void xrc_count_site(XrcSite *k, u32 ra, u32 t, const char *fn) {
    if (!k->fn) { cn_take(); if (!k->fn) { k->ra = ra; k->fn = fn; k->next = cn_sites; cn_sites = k; } __sync_lock_release(&cn_lock); }
    k->n++; if (k->ra != ra) k->ra = 0;      /* a jump out of the function: it has many */
    for (int i = 0; i < 4; i++) { if (!k->t[i]) k->t[i] = t; if (k->t[i] == t) { k->k[i]++; return; } }
}
static void mad2_count_reset(void) {
    for (XrcCount *k = cn_fns; k; k = k->next) k->n = 0;
    for (XrcSite *k = cn_sites; k; k = k->next) { k->n = 0; memset(k->t, 0, sizeof k->t); memset(k->k, 0, sizeof k->k); }
    mad2_count_pictures = 0;
}
static void mad2_count_write(void) {
    const char *p = getenv("MAD2_COUNT_FILE"); FILE *f = p ? fopen(p, "w") : 0; if (!f) return;
    fprintf(f, "pictures %u\n", mad2_count_pictures);
    for (XrcCount *k = cn_fns; k; k = k->next) if (k->n) fprintf(f, "f %08x %llu\n", k->addr, k->n);
    for (XrcSite *k = cn_sites; k; k = k->next) if (k->n && k->ra) {
        fprintf(f, "c %08x %s %u", k->ra, k->fn, k->n); for (int i = 0; i < 4 && k->t[i]; i++) fprintf(f, " %08x %u", k->t[i], k->k[i]); fputc('\n', f);
    }
    fclose(f);
}
#else
static void mad2_count_reset(void) {}
static void mad2_count_write(void) {}
#endif
#endif
