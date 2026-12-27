/* The game's time step at every frame rate (PHYSICS-NOTES.md). MAD2_TIMESTEP=0: as shipped. MAD2_STEP_LOG=1: print the step now and then.
 * AlchemyCommonLib GameLogicScaleMessage::getTimeStepAndScale(core, &step, &scale) clamps the time of a frame (core+0x3c) to 1/120..1/20 s, so above
 * 120 fps everything runs too fast and below 20 fps in slow motion. (The limits are folded into the translated code: changing them in memory does nothing.)
 * It has three callers: the viewer's frame function (ViewerCommonLib 0x26f1d), the physics (havokLinkCommonLib 0x1321, which cuts a long step into pieces
 * of 1/120 s itself) and the scripts (PlacementRTLib 0x1d9c -> System::setFrameTimeDelta). All of them get 1/1000..1/10 s here.
 * Hooked in xrc_dispatch by target; the target never enters the inline cache. */
#ifndef NATIVE_TIMESTEP_H
#define NATIVE_TIMESTEP_H
#define MAD2_STEP_FN 0x3c001f10u
static int mad2_step_on = -1;
static double mad2_game_clock;                            /* seconds of physics so far; runs on behind the pause menu, see mad2_paused() */
static volatile u32 mad2_golf72_obj;                       /* the variable Golf_Div72 of the cheat Ball Speed (native_cheatvars.h) */
static void mad2_step_init(void) {                        /* only if the function is the known one: fld [ecx+0x3c] behind mov ecx,[esp+4] */
    const char *e = getenv("MAD2_TIMESTEP"); mad2_step_on = !(e && *e == '0') && rd32(MAD2_STEP_FN) == 0x04244c8bu && rd32(MAD2_STEP_FN + 4) == 0x8b3c41d9u;
    if (mad2_step_on) fprintf(stderr, "mad2-timestep: steps of 1..100 ms\n");
}
static float mad2_time_scale = 1;          /* a mod may let the time run slower or faster (native_fx.h, Lua modloader.time_scale) */
static int mad2_step_hook(XCtx *c, u32 target, void (*call)(XCtx *, u32)) {   /* 1: the call is done */
    static __thread int busy; if (busy || mad2_step_on <= 0) return 0;
    u32 from = rd32(c->esp), core = rd32(c->esp + 4), out = rd32(c->esp + 8); float t, dt; memcpy(&t, xrc_mem + core + 0x3c, 4);
    busy = 1; call(c, target); busy = 0;
    dt = !(t > 0.001f) ? 0.001f : t > 0.1f ? 0.1f : t; if (mad2_time_scale != 1) { dt *= mad2_time_scale; if (dt > 0.1f) dt = 0.1f; } memcpy(xrc_mem + out, &dt, 4);
    if (mad2_golf72_obj) { float s = dt * 60.f, k = powf(1.05f * 60.f / 72.f, 1.2f * s) / 1.05f; memcpy(xrc_mem + mad2_golf72_obj + 0x24, &k, 4); }
    if (from >> 20 == 0x628u) mad2_game_clock += dt;      /* havokLinkCommonLib */
    static int lg = -1, k; if (lg < 0) lg = getenv("MAD2_STEP_LOG") != NULL;
    if (lg && ++k % 200 == 0) fprintf(stderr, "mad2-timestep: frame %.5f step %.5f\n", t, dt);
    return 1;
}
#endif
