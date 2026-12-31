/* Loading-screen pacing, from setLore's mad2patch (MIT, see licenses/mad2patch.txt).
 * The game asks for another level through SwitchLevelMessage::_instance (+8: the name, 0 when loaded). While the old
 * level is cleared away the engine needs about 12 pictures; mad2patch lets these run without the frame limiter, then
 * allows 60 pictures a second while waiting for the new level when the player's cap is 60 or less, otherwise 240.
 * The phase is updated once per handleEvents (t60_tick) and applied by mad2_fps_limit at Present. */
#ifndef MAD2_NATIVE_PACE_H
#define MAD2_NATIVE_PACE_H
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static u32 mad2_oob_export(const char *dll, const char *name);

static struct {
    int init, ok, seen, clearing, trace;
    u32 inst, was, level;
} mad2_pace;

static void mad2_load_trace(const char *fmt, ...) {
    if (mad2_pace.trace == 0) { const char *e = getenv("MAD2_LOAD_TRACE"); mad2_pace.trace = e && *e && *e != '0' ? 1 : -1; }
    if (mad2_pace.trace < 0) return;
    char msg[240]; va_list ap;
    va_start(ap, fmt); vsnprintf(msg, sizeof msg, fmt, ap); va_end(ap);
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    fprintf(stderr, "mad2-load-trace: %ld.%03ld %s\n", (long)ts.tv_sec, ts.tv_nsec / 1000000L, msg);
}

/* SwitchLevelMessage::_instance + 8 is the level name being loaded (valid pointer while a level is on its way, 0
 * when loaded). Resolved once; 0 when this build has no such export. */
static u32 mad2_pace_level(void) {
    if (!mad2_pace.init) {
        mad2_pace.init = 1;
        mad2_pace.inst = mad2_oob_export("AlchemyCommonLib.dll", "?_instance@SwitchLevelMessage@AlchemyCommonLib@Gap@@0PAV123@A");
        mad2_pace.ok = mad2_pace.inst != 0;
        if (mad2_pace.ok) mad2_load_trace("SwitchLevelMessage::_instance=%08x", mad2_pace.inst);
    }
    if (!mad2_pace.ok) return 0;
    u32 obj = rd32(mad2_pace.inst);
    if (obj < 0x10000u || obj >= 0xfe000000u) return 0;
    return rd32(obj + 8);
}

/* Once per handleEvents, before the engine's step: mad2patch's tick() sees a request one frame after the script
 * sets it, starts 12 clearing rounds and decrements one per round. */
static void mad2_pace_tick(void) {
    u32 l = mad2_pace_level();
    if (!mad2_pace.seen) { mad2_pace.seen = 1; mad2_pace.was = l; }
    if (l != mad2_pace.was) {
        mad2_pace.clearing = (l + 1u > 1u) ? 12 : 0;
        mad2_pace.was = l;
    }
    mad2_pace.level = l;
    if (mad2_pace.clearing) mad2_pace.clearing--;
}

/* Pictures a second allowed at Present. 0 = no software wait. The caller's cap is the launcher's MAD2_FPS_LIMIT
 * (0 when vsync is off and there is no cap). */
static double mad2_pace_limit_hz(double cap_hz) {
    static u32 trace_was; static int trace_seen, off = -1;
    if (off < 0) { const char *e = getenv("MAD2_LOAD_PACE"); off = e && *e == '0'; }
    if (!mad2_pace.seen) mad2_pace_tick();
    u32 l = mad2_pace_level();
    if (!trace_seen) { trace_seen = 1; trace_was = l; }
    if (l != trace_was) {      /* the same instant as mad2patch's .asked log: after the step, before the picture */
        if (l >= 0x10000u && l != 0xffffffffu) mad2_load_trace("asked level=%08x", l);
        else if (trace_was >= 0x10000u && trace_was != 0xffffffffu) mad2_load_trace("loaded");
        trace_was = l;
    }
    if (off) return cap_hz;
    if (!l) return cap_hz;
    { static int tr_phase = -1;
      int phase = mad2_pace.clearing ? 1 : 2;
      if (phase != tr_phase) {
          tr_phase = phase;
          mad2_load_trace("pace %s level=%08x cap=%.0f", phase == 1 ? "clearing" : "loading", l, cap_hz);
      } }
    if (mad2_pace.clearing) return 0;
    return cap_hz > 0 && cap_hz <= 60 ? 60 : 240;
}
#endif
