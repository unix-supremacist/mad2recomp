/* PS2-style "walk off an edge -> upwarp", ported from the mad2oobwarp mod (defaults only: Mode=1, WarpTarget=2, WarpHeight=150,
 * KeepMomentum, PlayerOnly). Everything is host-side, so it is independent of what XRC generates, and it runs on the game thread
 * inside the dispatch hooks (no host threads).
 *
 * The game's ground probe, igHavokFramework::CheckForGround (TfbHavokLibrary), searches ~155 units down, then 150 up. If both
 * find nothing it reports "no ground" (FLT_MAX). PS2 evidently treats the end of the upward search, y+150, as the ground, so a
 * GROUNDED actor that walks off an edge over a gap snaps 150 units straight up and then free-falls with its momentum. This does
 * the same: when the player's probe goes from grounded to "no ground", the Havok body is moved up by 150 once with the game's own
 * SetActorPosition (applied at the next igHavokFramework::Update, before the physics step) and its velocity is given back with
 * SetVelocity. Only a grounded player can trigger it, so falling never re-triggers it.
 *
 * Hook points, all reached through xrc_dispatch (imports / function-pointer calls, never direct calls) and all found by export
 * name or captured at registration time:
 *   CheckForGround            (only when called from ActorRTLib, like the mod's IAT patch)  - post-hook, replaces the call
 *   igHavokFramework::Update  - pre-hook: apply the queued teleport / restore velocity / track velocity
 *   setGroundContactFunc      - captures ActorRTLib's ground-contact callback
 *   that callback             - pre-hook: its first argument is the actor's igCorpus*, which gives the player's Havok handle
 *
 * The warp only fires while the "PS2 Out-Of-Bounds Warp" cheat is on (see mad2_oob_cheat_on); MAD2_OOBWARP=1 = always on.
 * MAD2_OOBWARP=0 disables it.  MAD2_OOB_TEST="x,y,z[,delay_s]" teleports the player there once (default 20 s) to exercise the
 * warp without finding a real ledge: a point with no collision (e.g. 5000,100,5000) makes the next probe "no ground". */
#ifndef MAD2_NATIVE_OOBWARP_H
#define MAD2_NATIVE_OOBWARP_H
#include <float.h>
#include <math.h>
#include <time.h>

static struct {
    int init, on;
    u32 t_cfg, t_upd, t_setpos, t_setvel, t_setgf, t_gcb;   /* guest addresses */
    Module *actor_rt, *actor_info;
    /* player identification */
    u32 player_actor, player_mtx, player_corpus;
    float pos_cache[3]; int pos_valid; unsigned long pos_tick;
    int was_grounded;
    /* velocity tracking + teleport */
    float vel[3], prev_pos[3], warp_vel[3], tp[3]; int have_prev;
    float acc_dt;
    int tp_pending, tp_is_warp, sky_tp_active;
    unsigned long tp_queued, last_warp; int ever_warped;
    int verify_left, verify_ok, attempts;
    /* test hook */
    int test_on, test_done; float test_pos[3]; float test_delay; unsigned long test_t0;
    /* counters */
    unsigned long n_calls /* ground checks of walking actors: goes up = a level runs, not: is being loaded */, n_player, n_none, n_warps;
} mad2_oob;

static unsigned long mad2_oob_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long)ts.tv_sec * 1000ul + (unsigned long)ts.tv_nsec / 1000000ul;
}
static float mad2_oob_f(u32 a) { union { u32 u; float f; } v; v.u = rd32(a); return v.f; }
static u32 mad2_oob_bits(float f) { union { u32 u; float f; } v; v.f = f; return v.u; }
static void mad2_oob_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void mad2_oob_log(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "mad2-oobwarp: "); vfprintf(stderr, fmt, ap); va_end(ap);
}

/* ---- cheat gate: the upwarp only fires while the "PS2 Out-Of-Bounds Warp" cheat (global.bld ValueInfo Cheat_Debug_Upwarp,
 * 0 locked / 1 off / 2 on) is switched on in Toggle Cheats; the variable is located by native_cheatvars.h's background thread, so
 * this is a plain read. MAD2_OOBWARP=1 bypasses the gate (always on), MAD2_OOBWARP=0 disables the whole mod. */
static struct { int always, last; } mad2_oob_gate;
static int mad2_oob_cheat_on(void) {
    if (mad2_oob_gate.always) return 1;
    int on = mad2_cv_on(CV_UPWARP);
    if (on != mad2_oob_gate.last) { mad2_oob_gate.last = on; mad2_oob_log("PS2 Out-Of-Bounds Warp cheat %s\n", on ? "ON" : "off"); }
    return on;
}

static void mad2_fast_forget(u32 t);
/* These targets must never enter the lock-free fast table (mad2_fast_never) or an inline cache, or the hook would be skipped. */
static inline int mad2_oob_target(u32 t) { return t && (t == mad2_oob.t_cfg || t == mad2_oob.t_upd || t == mad2_oob.t_setgf || t == mad2_oob.t_gcb); }
static int mad2_oob_hooked(u32 t) { return mad2_oob.on && mad2_oob_target(t); }

static u32 mad2_oob_export(const char *dll, const char *name) {
    Module *m = module_by_name(dll);
    if (!m) return 0;
    for (unsigned i = 0; i < m->nexports; i++)
        if (!m->exports[i].forwarded && !strcmp(m->exports[i].name, name)) return m->exports[i].addr;
    return 0;
}

static void mad2_oob_init(void) {
    if (mad2_oob.init) return;
    mad2_oob.init = 1;
    const char *e = getenv("MAD2_OOBWARP");
    int env_off = e && !strcmp(e, "0");
    /* Hooks are always installed; MAD2_OOBWARP=0 only starts disabled so the
     * Nuklear menu can enable it live. */
    mad2_oob_gate.always = e && *e && strcmp(e, "gated") != 0 && !env_off;   /* MAD2_OOBWARP=1 (or anything but 0/gated): always-on behaviour */
    static const char *H = "TfbHavokLibrary.dll";
    mad2_oob.t_cfg = mad2_oob_export(H, "?CheckForGround@igHavokFramework@@YAMPBXAAUigHkVec3@@1AAHPAPAX0M@Z");
    mad2_oob.t_upd = mad2_oob_export(H, "?Update@igHavokFramework@@YA_NM@Z");
    mad2_oob.t_setpos = mad2_oob_export(H, "?SetActorPosition@igHavokFramework@@YAXIUigHkVec3@@@Z");
    mad2_oob.t_setvel = mad2_oob_export(H, "?SetVelocity@igHavokFramework@@YAXIUigHkVec3@@@Z");
    mad2_oob.t_setgf = mad2_oob_export(H, "?setGroundContactFunc@igHavokFramework@@YAXP6AMPBXAAUigHkVec3@@AAPAM@Z@Z");
    mad2_oob.actor_rt = module_by_name("ActorRTLib.dll");
    mad2_oob.actor_info = module_by_name("ActorInfoLib.dll");
    if (!mad2_oob.t_cfg || !mad2_oob.t_upd || !mad2_oob.t_setpos || !mad2_oob.t_setvel || !mad2_oob.t_setgf ||
        !mad2_oob.actor_rt || !mad2_oob.actor_info) {
        mad2_oob_log("not enabled: CheckForGround=%08x Update=%08x SetActorPosition=%08x SetVelocity=%08x setGroundContactFunc=%08x "
                     "ActorRTLib=%p ActorInfoLib=%p\n", mad2_oob.t_cfg, mad2_oob.t_upd, mad2_oob.t_setpos, mad2_oob.t_setvel,
                     mad2_oob.t_setgf, (void *)mad2_oob.actor_rt, (void *)mad2_oob.actor_info);
        return;
    }
    const char *tst = getenv("MAD2_OOB_TEST");
    if (tst && *tst) {
        float d = 20.f;
        if (sscanf(tst, "%f,%f,%f,%f", &mad2_oob.test_pos[0], &mad2_oob.test_pos[1], &mad2_oob.test_pos[2], &d) >= 3) {
            mad2_oob.test_on = 1; mad2_oob.test_delay = d; mad2_oob.test_t0 = mad2_oob_ms();
        }
    }
    mad2_oob.on = env_off ? 0 : 1;
    mad2_oob_log("PS2 upwarp %s (+150, keep momentum, player only): CheckForGround=%08x Update=%08x SetActorPosition=%08x "
                 "SetVelocity=%08x setGroundContactFunc=%08x\n", mad2_oob_gate.always ? "always on" : "armed (cheat-gated)", mad2_oob.t_cfg, mad2_oob.t_upd, mad2_oob.t_setpos,
                 mad2_oob.t_setvel, mad2_oob.t_setgf);
}

/* Call a guest cdecl function from the host, on the current context (like mad2_native_method32 but with no `this`). */
static u32 mad2_oob_call(XCtx *c, u32 fn, const u32 *argv, unsigned argc) {
    u32 saved_esp = c->esp, saved_eip = c->eip;
    u32 sp = (c->esp - 0x200u) & ~0xfu;
    wr32(sp, 0xfffffff0u);
    for (unsigned i = 0; i < argc; i++) wr32(sp + 4 + 4 * i, argv[i]);
    c->esp = sp;
    c->eip = 0xfffffff0u;
    xrc_dispatch(c, fn);
    u32 rv = c->eax;
    c->esp = saved_esp;
    c->eip = saved_eip;
    return rv;
}

/* ---- player identification: ActorInfoLib+0x1A030 -> pointer chain -> player position object (floats at +0xD0) ------------ */
static int mad2_oob_plausible(u32 p) { return p > 0x10000u && p < 0xf0000000u; }
static u32 mad2_oob_player_pos_obj(void) {
    static const u32 offs[] = {0x1C, 0x20, 0x148, 0x8, 0x160, 0x54};
    u32 a = rd32(mad2_oob.actor_info->base + 0x1A030u);
    for (unsigned i = 0; i < 6; i++) {
        if (!mad2_oob_plausible(a)) return 0;
        a = rd32(a + offs[i]);
    }
    return mad2_oob_plausible(a) ? a : 0;
}
/* The player's CheckForGround call is the one whose matrix translation is (x,z)-closest to the player position object; once
 * identified it stays locked to that actor (a warp moves it far away for a frame). */
static int mad2_oob_is_player(u32 actor, const float *t) {
    unsigned long now = mad2_oob_ms();
    if (now - mad2_oob.pos_tick > 50) {
        u32 o = mad2_oob_player_pos_obj();
        mad2_oob.pos_valid = 0;
        if (o) { for (int i = 0; i < 3; i++) mad2_oob.pos_cache[i] = mad2_oob_f(o + 0xD0 + 4 * (u32)i); mad2_oob.pos_valid = 1; }
        mad2_oob.pos_tick = now;
    }
    if (!mad2_oob.pos_valid) return 0;
    float dx = t[0] - mad2_oob.pos_cache[0], dz = t[2] - mad2_oob.pos_cache[2], dy = t[1] - mad2_oob.pos_cache[1];
    /* (something that he carries checks the ground too, 1.06 to 1.21 above him; the characters themselves are within 0.46. So once there is a player, another one has to be nearer than that) */
    int close = dx * dx + dz * dz < 0.25f && fabsf(dy) < (mad2_oob.player_actor ? 0.8f : 3.0f);
    if (close && actor != mad2_oob.player_actor && !(mad2_oob.player_actor && dx * dx + dz * dz > 0.01f)) {
        mad2_oob_log("player actor identified: gameActor=%08x (mtx %.2f,%.2f,%.2f / pos %.2f,%.2f,%.2f)\n", actor, t[0], t[1], t[2],
                     mad2_oob.pos_cache[0], mad2_oob.pos_cache[1], mad2_oob.pos_cache[2]);
        mad2_oob.player_actor = actor;
    }
    return actor == mad2_oob.player_actor && actor != 0;
}

static void mad2_oob_teleport(float x, float y, float z, int warp) {
    mad2_oob.tp[0] = x; mad2_oob.tp[1] = y; mad2_oob.tp[2] = z;
    mad2_oob.tp_is_warp = warp;
    mad2_oob.tp_queued = mad2_oob_ms();
    mad2_oob.attempts = 0;
    memcpy(mad2_oob.warp_vel, mad2_oob.vel, sizeof mad2_oob.warp_vel);
    mad2_oob.tp_pending = warp ? 1 : 3;   /* a debug teleport is applied 3 times, a warp once (as in the mod) */
}

/* The call from ActorRTLib: run the real probe, then decide. Returns 1 (handled). */
static int mad2_oob_check_for_ground(XCtx *c, u32 target) {
    static unsigned loads; if (loads != mad2_cv_loads) {      /* another level, or the same one again: the old player is gone, and so is a warp that was under way */
        loads = mad2_cv_loads; mad2_oob.player_actor = mad2_oob.player_mtx = mad2_oob.player_corpus = 0; mad2_oob.pos_valid = mad2_oob.was_grounded = mad2_oob.have_prev = 0;
        mad2_oob.tp_pending = mad2_oob.sky_tp_active = 0; memset(mad2_oob.vel, 0, sizeof mad2_oob.vel); }
    u32 ra = rd32(c->esp);
    if (ra < mad2_oob.actor_rt->base || ra >= mad2_oob.actor_rt->base + mad2_oob.actor_rt->size) return 0;   /* only ActorRTLib's calls */
    XFn f = translation_of(target);
    if (!f) return 0;
    u32 mtx = stack_arg(c, 0), actor = stack_arg(c, 5);
    f(c);                                                       /* the original probe; the result is on the x87 stack (st0) */
    float r = (float)c->st0;
    mad2_oob.n_calls++;
    if (mtx < 0x10000u) return 1;
    float t[3] = { mad2_oob_f(mtx + 0x30), mad2_oob_f(mtx + 0x34), mad2_oob_f(mtx + 0x38) };
    int is_player = mad2_oob_is_player(actor, t);
    if (is_player) { mad2_oob.player_mtx = mtx; mad2_oob.n_player++; }
    int kind = (r == FLT_MAX) ? 2 : (r < -0.01f ? 1 : 0);        /* tiny negatives are skin contact */
    /* a script put the player somewhere else (a checkpoint after a restart), or he has just arrived in the level: no floor there yet is not "walked off an edge" */
    static float last_t[3]; static unsigned last_loads; static unsigned long since;
    if (is_player) {
        float jx = t[0] - last_t[0], jy = t[1] - last_t[1], jz = t[2] - last_t[2];
        if (last_loads != loads || (jx * jx + jy * jy + jz * jz > 12.f * 12.f && !mad2_oob.test_done /* MAD2_OOB_TEST wants the warp */)) { since = mad2_oob_ms(); last_loads = loads; mad2_oob.was_grounded = 0; }
        else if (mad2_oob_ms() - since < 500) mad2_oob.was_grounded = 0;
        memcpy(last_t, t, sizeof last_t);
    }
    int was_grounded = mad2_oob.was_grounded;
    if (is_player) mad2_oob.was_grounded = kind != 2 && r <= 6.0f;   /* the newer DLL: "grounded" = floor within 6 units (the source had 0.1524) */
    if (kind == 2) mad2_oob.n_none++;
    if (kind == 2 && is_player) {
        unsigned long now = mad2_oob_ms();
        int cooldown_ok = !mad2_oob.ever_warped || now - mad2_oob.last_warp > 1000;   /* newer DLL: 1 s cooldown */
        if (was_grounded && !mad2_oob.sky_tp_active && mad2_oob.player_corpus && cooldown_ok && mad2_oob_cheat_on()) {
            float target_y = t[1] + 150.0f;
            mad2_oob.n_warps++;
            mad2_oob_log("SKY WARP: actor=%08x from y=%.2f to y=%.2f (+%.1f) at x=%.2f z=%.2f, vel (%.2f %.2f %.2f)\n", actor, t[1],
                         target_y, 150.0f, t[0], t[2], mad2_oob.vel[0], mad2_oob.vel[1], mad2_oob.vel[2]);
            mad2_oob.last_warp = now;
            mad2_oob.ever_warped = 1;
            mad2_oob.was_grounded = 0;
            mad2_oob_teleport(t[0], target_y, t[2], 1);
            mad2_oob.sky_tp_active = 1;
        }
    }
    return 1;
}

/* igHavokFramework::Update(float dt), before the real one runs. */
static void mad2_oob_update(XCtx *c) {
    float dt = mad2_oob_f(c->esp + 4);
    if (mad2_oob.player_mtx) {
        u32 mt = mad2_oob.player_mtx + 0x30;
        float m[3] = { mad2_oob_f(mt), mad2_oob_f(mt + 4), mad2_oob_f(mt + 8) };
        /* Update may run several times per rendered frame but the ActorInfo matrix only changes once per frame, so accumulate dt
         * until the position moves (or 0.3 s pass standing still). */
        mad2_oob.acc_dt += dt;
        int moved = m[0] != mad2_oob.prev_pos[0] || m[1] != mad2_oob.prev_pos[1] || m[2] != mad2_oob.prev_pos[2];
        if (!mad2_oob.have_prev || mad2_oob.tp_pending != 0) {
            mad2_oob.acc_dt = 0.f;
            memcpy(mad2_oob.prev_pos, m, sizeof m);
        } else if (moved || mad2_oob.acc_dt > 0.3f) {
            float v[3] = { (m[0] - mad2_oob.prev_pos[0]) / mad2_oob.acc_dt, (m[1] - mad2_oob.prev_pos[1]) / mad2_oob.acc_dt,
                           (m[2] - mad2_oob.prev_pos[2]) / mad2_oob.acc_dt };
            if (fabsf(v[0]) < 200 && fabsf(v[1]) < 200 && fabsf(v[2]) < 200) memcpy(mad2_oob.vel, v, sizeof v);
            mad2_oob.acc_dt = 0.f;
            memcpy(mad2_oob.prev_pos, m, sizeof m);
        }
        mad2_oob.have_prev = 1;
    }
    /* test hook: teleport the player once to MAD2_OOB_TEST after the delay */
    if (mad2_oob.test_on && !mad2_oob.test_done && mad2_oob.player_corpus && mad2_oob.tp_pending == 0 &&
        mad2_oob_ms() - mad2_oob.test_t0 > (unsigned long)(mad2_oob.test_delay * 1000.f)) {
        mad2_oob.test_done = 1;
        mad2_oob_log("TEST: teleporting the player to %.1f %.1f %.1f\n", mad2_oob.test_pos[0], mad2_oob.test_pos[1], mad2_oob.test_pos[2]);
        mad2_oob_teleport(mad2_oob.test_pos[0], mad2_oob.test_pos[1], mad2_oob.test_pos[2], 0);
    }
    int restore_vel = 0; u32 handle = 0;
    if (mad2_oob.tp_pending > 0 && mad2_oob.player_corpus) {
        handle = rd32(mad2_oob.player_corpus + 0x54);
        if (handle) {
            u32 a[4] = { handle, mad2_oob_bits(mad2_oob.tp[0]), mad2_oob_bits(mad2_oob.tp[1]), mad2_oob_bits(mad2_oob.tp[2]) };
            mad2_oob_call(c, mad2_oob.t_setpos, a, 4);
            if (mad2_oob.player_mtx) {
                for (int i = 0; i < 3; i++) { mad2_ws_wf(mad2_oob.player_mtx + 0x30 + 4 * (u32)i, mad2_oob.tp[i]); mad2_oob.prev_pos[i] = mad2_oob.tp[i]; }
            }
            if (mad2_oob.tp_pending == (mad2_oob.tp_is_warp ? 1 : 3) && mad2_oob.attempts == 0)
                mad2_oob_log("teleport applied: handle=%u -> %.2f %.2f %.2f\n", handle, mad2_oob.tp[0], mad2_oob.tp[1], mad2_oob.tp[2]);
            restore_vel = mad2_oob.tp_is_warp;
            if (--mad2_oob.tp_pending == 0) mad2_oob.sky_tp_active = 0;
        } else if (mad2_oob_ms() - mad2_oob.tp_queued > 2000) {
            mad2_oob_log("teleport DROPPED: player Havok handle is 0 (igCorpus=%08x) for 2 s\n", mad2_oob.player_corpus);
            mad2_oob.tp_pending = 0; mad2_oob.sky_tp_active = 0;
        }
    } else if (mad2_oob.tp_pending > 0 && mad2_oob_ms() - mad2_oob.tp_queued > 2000) {
        mad2_oob_log("teleport DROPPED: queued 2 s ago but the player igCorpus is not identified\n");
        mad2_oob.tp_pending = 0; mad2_oob.sky_tp_active = 0;
    }
    if (restore_vel) {
        u32 a[4] = { handle, mad2_oob_bits(mad2_oob.warp_vel[0]), mad2_oob_bits(mad2_oob.warp_vel[1]), mad2_oob_bits(mad2_oob.warp_vel[2]) };
        mad2_oob_call(c, mad2_oob.t_setvel, a, 4);
        mad2_oob_log("velocity restored: (%.2f %.2f %.2f)\n", mad2_oob.warp_vel[0], mad2_oob.warp_vel[1], mad2_oob.warp_vel[2]);
    }
    static unsigned long last_stat;
    unsigned long now = mad2_oob_ms();
    if (!last_stat) last_stat = now;
    if (now - last_stat > (getenv("MAD2_OOB_DBG") ? 5000 : 30000)) {
        last_stat = now;
        if (!mad2_oob.player_actor) {
            static const u32 offs[] = {0x1C, 0x20, 0x148, 0x8, 0x160, 0x54};
            u32 a = rd32(mad2_oob.actor_info->base + 0x1A030u);
            mad2_oob_log("chain: [AIL+1A030]=%08x", a);
            for (unsigned i = 0; i < 6 && mad2_oob_plausible(a); i++) { a = rd32(a + offs[i]); fprintf(stderr, " -> +%x=%08x", offs[i], a); }
            fprintf(stderr, "\n");
        }
        mad2_oob_log("status: probes=%lu playerProbes=%lu noGround=%lu warps=%lu playerActor=%08x igCorpus=%08x\n", mad2_oob.n_calls,
                     mad2_oob.n_player, mad2_oob.n_none, mad2_oob.n_warps, mad2_oob.player_actor, mad2_oob.player_corpus);
    }
}

/* ActorRTLib's ground-contact callback: (corpus, normal, outPtr). corpus+0x4c = ActorInfo (matrix at +0x60), +0x54 = Havok handle. */
static void mad2_oob_ground_cb(XCtx *c) {
    u32 corpus = stack_arg(c, 0);
    if (corpus < 0x10000u || !mad2_oob.player_mtx) return;
    u32 ai = rd32(corpus + 0x4c);
    if (ai && ai + 0x60 == mad2_oob.player_mtx && mad2_oob.player_corpus != corpus) {
        mad2_oob.player_corpus = corpus;
        mad2_oob_log("player igCorpus=%08x ActorInfo=%08x havokHandle=%u\n", corpus, ai, rd32(corpus + 0x54));
    }
}

/* Called first thing in xrc_dispatch_slow. Returns 1 when it fully handled the call. */
static int mad2_oob_dispatch(XCtx *c, u32 target) {
    if (target == mad2_oob.t_cfg) return mad2_oob_check_for_ground(c, target);
    if (target == mad2_oob.t_upd) { mad2_oob_update(c); return 0; }
    if (target == mad2_oob.t_gcb) { mad2_oob_ground_cb(c); return 0; }
    if (target == mad2_oob.t_setgf) {
        u32 fn = stack_arg(c, 0);
        /* (0x62c01700u in this game: the launcher keeps calls of every address named in these files going through the runtime, launcher/bind.go) */
        if (fn > 0x10000u && fn != mad2_oob.t_gcb) { mad2_oob.t_gcb = fn; mad2_fast_forget(fn); mad2_oob_log("ground-contact callback registered: %08x\n", fn); }
    }
    return 0;
}
#endif
