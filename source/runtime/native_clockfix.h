/* The game's 32-bit tick clock (igCore igTimer::getElapsedTicks, 1/262144 s a tick) wraps
 * after 16384 s (4 h 33 min). The game's own wrap correction in igInsight's handleEvents
 * (0x38005ef7, 0x38005f77) and drawFrame (0x380060c1) uses 16383 instead of 16384, so the
 * first step after the wrap is about one second long backwards (-0.98 s). Adapted from
 * setLore's mad2patch v1.1 (MIT, licenses/mad2patch.txt): the source edit
 * source/patches/igInsight.clock.edit changes that constant to 16384.0.
 *
 * Test only: MAD2_CLOCK_INJECT=1 sets the core's previous clock time (+0x38) to 16383.95 s
 * once before the 60th handleEvents call (the wrap backward branch) and logs the resulting
 * step delta (+0x3c) together with what 16383 and 16384 would give. */
#ifndef MAD2_NATIVE_CLOCKFIX_H
#define MAD2_NATIVE_CLOCKFIX_H
static struct {
    int init, inject, armed, done;
    unsigned calls;
    float prev;
    u32 core;
} mad2_clk;

static void mad2_clock_init(void) {
    if (mad2_clk.init) return;
    mad2_clk.init = 1;
    const char *i = getenv("MAD2_CLOCK_INJECT");
    mad2_clk.inject = i && *i && *i != '0';
}

static void mad2_clock_before(u32 core) {
    mad2_clock_init();
    if (!mad2_clk.inject || mad2_clk.done) return;
    if (!core || !t60_ok(core, 0x4cu)) return;
    if (++mad2_clk.calls < 60) return;
    mad2_clk.prev = 16383.95f;
    memcpy(xrc_mem + core + 0x38u, &mad2_clk.prev, 4);
    mad2_clk.core = core;
    mad2_clk.armed = 1;
}

static void mad2_clock_after(u32 core) {
    if (!mad2_clk.armed || core != mad2_clk.core || !t60_ok(core, 0x4cu)) return;
    float now, delta;
    memcpy(&now, xrc_mem + core + 0x38u, 4);
    memcpy(&delta, xrc_mem + core + 0x3cu, 4);
    if (now == mad2_clk.prev) return;   /* handleEvents was skipped this picture */
    mad2_clk.armed = 0;
    mad2_clk.done = 1;
    double bad = (double)now + 16383.0 - (double)mad2_clk.prev;
    double good = (double)now + 16384.0 - (double)mad2_clk.prev;
    fprintf(stderr, "mad2-clock: wrap test prev=%.9g current=%.9g delta=%.9g "
            "(16383 -> %.9g, 16384 -> %.9g, error=%.9g)\n",
            mad2_clk.prev, now, delta, bad, good, (double)delta - good);
}
#endif
