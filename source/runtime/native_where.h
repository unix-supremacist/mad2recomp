/* Where the time of the game's thread goes: for the lines "mad2-cost:" in last-run.log when the game is slow at a player's (native_cost.h switches it on for some pictures). Off it costs one comparison.
 * Counted: giving other threads a turn, sleeping, waiting for other threads, window and input events, mods, and every call of Direct3D by name. */
#ifndef MAD2_NATIVE_WHERE_H
#define MAD2_NATIVE_WHERE_H
#include <pthread.h>
#include <time.h>
enum { WH_YIELD, WH_SLEEP, WH_WAIT, WH_EVENTS, WH_MODS, WH_KINDS, WH_CALLS = 128 };
static struct {
    int on, want, pics; pthread_t who; double begin, t[WH_KINDS], d3d; unsigned n[WH_KINDS], nd3d;
    struct { u32 at; const char *iface, *name; double t, most; unsigned n; } c[WH_CALLS];
} mad2_where;
static double wh_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static double wh_in(void) { return mad2_where.on && pthread_equal(pthread_self(), mad2_where.who) ? wh_now() : 0; }
static void wh_out(int kind, double t) { if (t > 0) { mad2_where.t[kind] += wh_now() - t; mad2_where.n[kind]++; } }
static int wh_slot(u32 at) { u32 h = (at >> 4) * 2654435761u >> 25; for (int k = 0; k < WH_CALLS; k++, h = (h + 1) % WH_CALLS) if (mad2_where.c[h].at == at || !mad2_where.c[h].at) { mad2_where.c[h].at = at; return (int)h; } return 0; }
static void wh_name(u32 at, const char *iface, const char *name) { if (mad2_where.on) { int k = wh_slot(at); mad2_where.c[k].iface = iface; mad2_where.c[k].name = name; } }
static void wh_call(u32 at, double t) { if (t > 0) { t = wh_now() - t; int k = wh_slot(at); mad2_where.c[k].t += t; mad2_where.c[k].n++; if (t > mad2_where.c[k].most) mad2_where.c[k].most = t; mad2_where.d3d += t; mad2_where.nd3d++; } }
#endif
