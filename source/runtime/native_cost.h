/* What a picture costs, for last-run.log: a player's log has to say why the game is slow there.
 *
 * The line "fps=" every 5 seconds gets the average time of the game's own work (logic and drawing calls), of the wait for the frame cap, and of Present. A long Present without a cap means the graphics card is the slow part;
 * then (under 50 pictures a second) it is asked now and then, for 30 pictures, what the parts of a picture take there: timestamp queries around shadows, world, effects and displays. For the same pictures the game's thread is
 * followed (native_where.h): what it waits for, and the dearest calls of Direct3D. MAD2_COST=1: ask all the time, 0: never. */
#ifndef MAD2_NATIVE_COST_H
#define MAD2_NATIVE_COST_H
enum { CO_WORLD, CO_SHADOW, CO_EFFECTS, CO_FLAT, CO_KINDS, CO_MARKS = 24, CO_RING = 4, CO_PICTURES = 30 };
static struct {
    double out, in, capped, work, cap, show; unsigned n;                                                       /* processor: seconds */
    int state, open, cur, pics, asked; double last, ms[CO_KINDS];                                      /* graphics card; state: -1 cannot, 0 idle, 1 asking */
    u32 dev, q[CO_RING][CO_MARKS], dis[CO_RING], hz[CO_RING]; int kind[CO_RING][CO_MARKS], marks[CO_RING], busy[CO_RING];
} mad2_cost;
static double co_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static u32 co_call(u32 o, unsigned slot, unsigned n, u32 a, u32 b, u32 c) { u32 x[4] = { o, a, b, c }; return mad2_native_invoke(rd32(rd32(o) + slot * 4), x, n); }
static void co_forget(void) {                        /* also before a Reset */
    for (int i = 0; i < CO_RING; i++) { for (int k = 0; k < CO_MARKS; k++) if (mad2_cost.q[i][k]) { co_call(mad2_cost.q[i][k], 2, 1, 0, 0, 0); mad2_cost.q[i][k] = 0; }
        if (mad2_cost.dis[i]) co_call(mad2_cost.dis[i], 2, 1, 0, 0, 0); if (mad2_cost.hz[i]) co_call(mad2_cost.hz[i], 2, 1, 0, 0, 0); mad2_cost.dis[i] = mad2_cost.hz[i] = 0; mad2_cost.busy[i] = mad2_cost.marks[i] = 0; }
    mad2_cost.open = 0; if (mad2_cost.state > 0) mad2_cost.state = 0;
}
static u32 co_query(u32 *q, u32 type) { if (!*q && co_call(mad2_cost.dev, 118, 3, type, H2G(q), 0)) *q = 0; return *q; }
/* what follows belongs to `kind` */
static void co_mark(int kind) {
    int i = mad2_cost.cur, m = mad2_cost.marks[i]; if (!mad2_cost.open || m >= CO_MARKS - (kind >= 0)) return;
    if (!co_query(&mad2_cost.q[i][m], 10 /* TIMESTAMP */)) { mad2_cost.state = -1; mad2_cost.open = 0; return; }
    co_call(mad2_cost.q[i][m], 6, 2, 1 /* END */, 0, 0); mad2_cost.kind[i][m] = kind; mad2_cost.marks[i] = m + 1;
}
static int co_read(int i) {                          /* 1 = done, 0 = the card is not there yet */
    unsigned long long t[CO_MARKS], hz = 0; u32 bad = 0, rv; int m = mad2_cost.marks[i];
    if ((rv = co_call(mad2_cost.dis[i], 7, 4, H2G(&bad), 4, 1)) || (rv = co_call(mad2_cost.hz[i], 7, 4, H2G(&hz), 8, 1))) return rv != 1 ? (mad2_cost.state = -1, 1) : 0;
    for (int k = 0; k < m; k++) if ((rv = co_call(mad2_cost.q[i][k], 7, 4, H2G(&t[k]), 8, 1))) return rv != 1 ? (mad2_cost.state = -1, 1) : 0;
    if (!bad && hz) { for (int k = 0; k + 1 < m; k++) if (mad2_cost.kind[i][k] >= 0) mad2_cost.ms[mad2_cost.kind[i][k]] += (double)(t[k + 1] - t[k]) / (double)hz * 1e3; mad2_cost.pics++; }
    return 1;
}
static void co_say(void);
/* a new picture begins: after 30 of them the report about the game's thread (native_where.h) */
static void co_where(u32 dev) {
    if (!mad2_where.on) { if (!mad2_where.want) return; memset(&mad2_where, 0, sizeof mad2_where); mad2_where.who = pthread_self(); mad2_where.begin = wh_now(); mad2_where.on = 1; return; }
    if (++mad2_where.pics < 30) return;
    mad2_where.on = 0; double ms = 1e3 / mad2_where.pics, all = (wh_now() - mad2_where.begin) * ms, rest = all - mad2_where.d3d * ms; const double n = mad2_where.pics; const double *t = mad2_where.t; const unsigned *c = mad2_where.n;
    for (int k = 0; k < WH_KINDS; k++) rest -= t[k] * ms;
    fprintf(stderr, "mad2-cost: a picture takes the game's thread %.1f ms: Direct3D %.1f ms (%.0f calls), turns for other threads %.1f ms (%.1f), sleeping %.1f ms (%.1f), waiting for other threads %.1f ms (%.1f), window and input %.1f ms (%.1f), mods %.1f ms, the game itself %.1f ms\n",
        all, mad2_where.d3d * ms, mad2_where.nd3d / n, t[WH_YIELD] * ms, c[WH_YIELD] / n, t[WH_SLEEP] * ms, c[WH_SLEEP] / n, t[WH_WAIT] * ms, c[WH_WAIT] / n, t[WH_EVENTS] * ms, c[WH_EVENTS] / n, t[WH_MODS] * ms, rest);
    char s[700]; int o = 0; const u32 vt = dev ? rd32(dev) : 0;
    for (int r = 0; r < 7; r++) {
        int b = -1; for (int k = 0; k < WH_CALLS; k++) if (mad2_where.c[k].n && (b < 0 || mad2_where.c[k].t > mad2_where.c[b].t)) b = k;
        if (b < 0 || mad2_where.c[b].t * ms < .05) break;
        const char *nm = mad2_where.c[b].name, *in = mad2_where.c[b].iface; for (unsigned i = 0; !nm && vt && i < mad2_d3d_ifaces[1].n; i++) if (rd32(vt + 4 * i) == mad2_where.c[b].at) nm = mad2_d3d_ifaces[1].methods[i].name;
        o += snprintf(s + o, sizeof s - (size_t)o, "%s%s%s%s %.1f ms (%.1f calls, longest %.1f)", r ? ", " : "", in && nm && !strstr(in, "Device") ? in : "", in && nm && !strstr(in, "Device") ? "::" : "", nm ? nm : "unnamed", mad2_where.c[b].t * ms, mad2_where.c[b].n / n, mad2_where.c[b].most * 1e3);
        mad2_where.c[b].n = 0; if (o > (int)sizeof s - 120) break;
    }
    if (o) fprintf(stderr, "mad2-cost: Direct3D: %s\n", s);
}
/* step 0: Present is called; 1: after the frame cap; 2: Present is back, a new picture begins */
static void mad2_cost_step(int step, u32 dev) {
    double t = co_now(); int i = mad2_cost.cur;
    if (step == 0) { if (mad2_cost.out) mad2_cost.work += t - mad2_cost.out; mad2_cost.in = t; if (mad2_cost.open) { co_mark(-1); co_call(mad2_cost.dis[i], 6, 2, 1, 0, 0); co_call(mad2_cost.hz[i], 6, 2, 1, 0, 0); mad2_cost.open = 0; mad2_cost.busy[i] = 1; mad2_cost.cur = (i + 1) % CO_RING; } return; }
    if (step == 1) { mad2_cost.cap += t - mad2_cost.in; mad2_cost.capped = t; return; }
    if (mad2_cost.capped) mad2_cost.show += t - mad2_cost.capped; mad2_cost.out = t; mad2_cost.n++;
    co_where(dev);
#if UINTPTR_MAX > 0xffffffffu
    (void)dev; (void)co_say; (void)co_read; (void)co_forget;                                                    /* (the phone's stand-ins for Direct3D's objects have no queries) */
#else
    if (mad2_cost.state != 1) return;
    mad2_cost.dev = dev;
    for (int k = 0; k < CO_RING; k++) if (mad2_cost.busy[k] && co_read(k)) mad2_cost.busy[k] = 0;
    if (mad2_cost.state < 0) { fprintf(stderr, "mad2-cost: the graphics card does not tell its times\n"); return; }
    if (mad2_cost.pics >= CO_PICTURES) { co_say(); return; }
    i = mad2_cost.cur; if (mad2_cost.busy[i]) return;
    if (!co_query(&mad2_cost.dis[i], 11 /* TIMESTAMPDISJOINT */) || !co_query(&mad2_cost.hz[i], 12 /* TIMESTAMPFREQ */)) { mad2_cost.state = -1; return; }
    co_call(mad2_cost.dis[i], 6, 2, 2 /* BEGIN */, 0, 0); mad2_cost.marks[i] = 0; mad2_cost.open = 1; co_mark(CO_WORLD);
#endif
}
/* for the line "fps=": the averages since the last one; and whether the graphics card is to be asked */
static const char *mad2_cost_line(double fps) {
    static char s[200]; double n = mad2_cost.n ? mad2_cost.n / 1e3 : 1, cap = mad2_cost.cap / n; static int always = -1;
    if (always < 0) { const char *e = getenv("MAD2_COST"); always = e ? (*e == '0' ? 2 : 1) : 0; }
    int k = snprintf(s, sizeof s, ", the game %.1f ms, Present %.1f ms", mad2_cost.work / n, mad2_cost.show / n); if (cap > .05) snprintf(s + k, sizeof s - (size_t)k, ", waiting for the frame cap %.1f ms", cap);
    double t = co_now(); if (!mad2_where.on && always != 2 && (always == 1 || (fps < 50 && cap < 2 && mad2_cost.asked < 12 && t - mad2_cost.last > 15))) {
        mad2_cost.last = t; mad2_cost.asked++; mad2_where.want = 1; if (mad2_cost.state == 0) { mad2_cost.state = 1; mad2_cost.pics = 0; memset(mad2_cost.ms, 0, sizeof mad2_cost.ms); }
    }
    mad2_cost.work = mad2_cost.cap = mad2_cost.show = 0; mad2_cost.n = 0; return s;
}
#endif
