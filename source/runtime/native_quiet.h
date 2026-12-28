/* Which of a picture's device calls do the hooks have to see? (mad2_dq_seen in native_d3d9.h)
 * Mirror Mode, the effects (native_gfx.h), the scenes of the first game (native_mad1play.h) and Water Caves in the Wii's colours (native_cave.h) follow the
 * shaders, constants and states the game sets, some 13,000 calls a picture. Without any of them nobody follows, and when one begins it reads from the device
 * what it would know by then. */
#ifndef MAD2_NATIVE_QUIET_H
#define MAD2_NATIVE_QUIET_H
static u32 mad2_dq_buf(void) { static u32 b; if (!b) b = guest_alloc(4096); return b; }
static void mad2_mirror_reload(u32 dev) {      /* the state mad2_mirror_hook keeps */
    const u32 b = mad2_dq_buf(), *w = (const u32 *)(xrc_mem + b); if (!b || !dev) return;
    memset(mad2_mir.vp_regs, 0, sizeof mad2_mir.vp_regs);
    if (!GFX4(dev, 95, 0, b, 256)) { memcpy(mad2_mir.vsc, w, sizeof mad2_mir.vsc); for (unsigned s = 0; s + 4 <= 256; s++) if (mad2_mirror_is_vp(&mad2_mir.vsc[s])) memset(mad2_mir.vp_regs + s, 1, 4); }
    wr32(b, 0); u32 vs = GFX2(dev, 93, b) ? 0 : w[0]; if (vs) GFX1(vs, 2);
    mad2_mir.cur_vs = vs; mad2_mir.cur_slot = mad2_mirror_vs_slot(vs); mad2_mir.cur_reg = vs ? mad2_mir.vs_reg[mad2_mirror_vs_find(vs)] : -2;
    if (!GFX3(dev, 45, 3, b)) { float m; memcpy(&m, w + 11, 4); mad2_mir.ff_persp = fabsf(m) > 1e-6f; mad2_mir.ff_valid = 1; }
    if (!GFX3(dev, 58, 22, b)) mad2_mir.last_cull = (int)w[0];
    mad2_mir.applied_valid = 0; mad2_mir.warm = 1;
}
static void mad2_cave_reload(u32 dev) {        /* the state mad2_cave_hook keeps */
    const u32 b = mad2_dq_buf(), *w = (const u32 *)(xrc_mem + b); u32 *const to[4] = { &mad2_cave.vs, &mad2_cave.ps, &mad2_cave.tex, &mad2_cave.lm }; if (!b || !dev) return;
    memset(mad2_cave.pd, 0, sizeof mad2_cave.pd); memset(mad2_cave.vd, 0, sizeof mad2_cave.vd); mad2_cave.dev = dev;
    if (!GFX4(dev, 95, 0, b, 256)) memcpy(mad2_cave.v, w, sizeof mad2_cave.v);
    if (!GFX4(dev, 110, 0, b, CAVE_REGS)) memcpy(mad2_cave.p, w, sizeof mad2_cave.p);
    for (int i = 0; i < 4; i++) { wr32(b, 0); u32 r = i == 0 ? GFX2(dev, 93, b) : i == 1 ? GFX2(dev, 108, b) : GFX3(dev, 64, i == 2 ? 0 : 6, b); *to[i] = r ? 0 : w[0]; if (*to[i]) GFX1(*to[i], 2); }
}
static void mad2_dq_watch(void) {              /* after each picture */
    const int cave = !mad2_cave.want ? 0 : mad2_cave.in ? 2 : 1, turn = mad2_mirror_active() || mad2_inside_out;
    static int vp = -1; if (vp < 0) vp = getenv("MAD2_TRACE_VP") || getenv("MAD2_NO_QUIET");      /* (to compare) */
    const int quiet = !vp && mad2_dq.plain && cave < 2 && !turn && !mad2_mir.active_now && !mad2_mir.verbose && !mad2_gfx.on && !mp.on && !mad2_sr_shown() && !mad2_no2d;
    if (mad2_mir.warm) mad2_mir.warm--;
    if (quiet != mad2_dq.quiet) { mad2_dq.quiet = quiet; if (!quiet) mad2_mirror_reload(mad2_dq.self); }
    if (cave != mad2_dq.cave) { if (cave == 2) mad2_cave_reload(mad2_dq.self); else if (mad2_dq.cave == 2 && mad2_cave.dev) cave_draw(); mad2_dq.cave = cave; }      /* (cave_draw outside the caves puts everything back) */
}
#endif
