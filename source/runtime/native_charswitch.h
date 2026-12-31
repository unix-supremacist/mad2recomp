/* Play as any object of the level (mods/character_switcher.lua, table `characters` in native_lua.h). A port of mad2charswitch v2 of the mad2modloader mods.
 *
 * The game switches by script: the switcher's PlayerSwitcher.ai removes every playable actor (activity state 3), resets and controls the chosen one (2, then 1: the engine builds its body anew),
 * and does the same to the camera controller with "look target" = the new one. The lines are thin wrappers of ScriptInfoLib functions, called here directly, between two ticks
 * (native_tick60.h: mad2_eng_hook). Two things more: the new one starts where the old one stands (its place of origin is changed for the start and put back), and the controller
 * (ActorInfo +0x140) goes along, without it the engine lets go of the new one in the next tick.
 * Nothing is removed unless the target is an actor of this level with a model and a script; each switch is watched and undone if the target does not come alive. */
#ifndef NATIVE_CHARSWITCH_H
#define NATIVE_CHARSWITCH_H
enum { CH_ORIGIN = 0x20, CH_WORLD = 0x60, CH_STATE = 0xa0, CH_SCRIPT = 0x104, CH_VARS = 0x10c, CH_CTRL = 0x140, CH_MODEL = 0x144, CH_BODY = 0x160 };      /* state: 0/1 there, 2 reset, 3 removed, 4 initial */
enum { CH_PLAYER, CH_HAD, CH_OTHER };      /* has a Player_*.ai; had the controller; any other with a model and a script */
enum { CHR_NONE, CHR_NEXT, CHR_PREV, CHR_ACTOR, CHR_RESPAWN, CHR_REMOVE };
#define CH_MAX 1500
struct ch_one { u32 a; int kind, failed; char name[48], script[48]; };
static struct { struct ch_one c[CH_MAX]; int n; int all, keep, camera, frames; u32 cam, last, ctrl, slot, var; int have_good; float good[16]; char msg[160];
    volatile int req; u32 req_a; int used; unsigned loads, gen; u32 had[64]; int nhad; u32 failed[64]; int nfailed;
    u32 f_reset, f_remove, f_state, f_assign, resolver, vt_actor, meta, f_parent, f_getmeta; int metaslot, ready; } mad2_ch = { .all = 1, .keep = 1, .camera = 1, .frames = 90 };
static struct { u32 t, old; float oldw[16], origin[16]; int have_old, moved, frames, good, attempt; } ch_p;      /* attempt 0 by the player, 1 undone, 2 anybody, 3 respawn */
static struct { u32 a, old; float oldw[16]; int have_old, frames, gone; } ch_s;
static struct { u32 t; int frames, tries, watch, alive; } ch_c;
static u32 ch_sp;
#define CH_CALL(fn, self, a0, a1) call_guest_ecx(fn, self, a0, a1, 0, 0, ch_sp)
static void ch_say(const char *f, ...) { va_list v; va_start(v, f); vsnprintf(mad2_ch.msg, sizeof mad2_ch.msg, f, v); va_end(v); fprintf(stderr, "mad2-characters: %s\n", mad2_ch.msg); }
static u32 ch_rd(u32 a) { return t60_ok(a, 4) ? rd32(a) : 0; }
static const char *ch_name(u32 o) { u32 s = o ? ch_rd(o + 8) : 0; if (!s || !t60_ok(s, 1)) return ""; for (int i = 0; i < 200; i++) if (!t60_ok(s + i, 1)) return ""; else if (!xrc_mem[s + i]) return (const char *)(xrc_mem + s); return ""; }
static const char *ch_base(const char *p) { const char *a = strrchr(p, '/'), *b = strrchr(p, '\\'); if (b > a) a = b; return a ? a + 1 : p; }
static int ch_count(u32 l) { int n = l ? (int)ch_rd(l + 8) : 0; return n > 0 && n < 20000 ? n : 0; }
static u32 ch_get(u32 l, int i) { u32 d = ch_rd(l + 0x14); return d ? ch_rd(d + 4u * i) : 0; }
static int ch_state(u32 a) { return (int)rd32(a + CH_STATE); }
static int ch_isactor(u32 p) {      /* an ActorInfo or something made from it; remembered by its table of functions */
    static struct { u32 vt; int yes; } seen[256]; static int n;
    if (!p || !t60_ok(p, 0x170)) return 0;
    u32 vt = rd32(p); if (vt == mad2_ch.vt_actor) return 1;
    if (vt >= 0x80000000u || !t60_ok(vt, 4 * mad2_ch.metaslot + 4)) return 0;
    for (int i = 0; i < n; i++) if (seen[i].vt == vt) return seen[i].yes;
    if (!ch_sp) return 0;      /* no guest call stack yet: do not cache a failed lookup */
    int yes = 0; u32 want = rd32(mad2_ch.meta), get = rd32(vt + 4 * mad2_ch.metaslot), m = translation_of(get) ? CH_CALL(get, p, 0, 0) : 0;
    for (int i = 0; m && t60_ok(m, 0x44) && i < 24; i++) { if (m == want) { yes = 1; break; } m = CH_CALL(mad2_ch.f_parent, m, 0, 0); }
    if (n < 256) { seen[n].vt = vt; seen[n++].yes = yes; }
    return yes;
}
static int ch_in(const u32 *l, int n, u32 a) { for (int i = 0; i < n; i++) if (l[i] == a) return 1; return 0; }
static void ch_put(u32 *l, int *n, u32 a) { if (a && *n < 64 && !ch_in(l, *n, a)) l[(*n)++] = a; }
static void ch_drop(u32 *l, int *n, u32 a) { for (int i = 0; i < *n; i++) if (l[i] == a) { l[i] = l[--*n]; return; } }
static struct ch_one *ch_known(u32 a) { for (int i = 0; a && i < mad2_ch.n; i++) if (mad2_ch.c[i].a == a) return &mad2_ch.c[i]; return 0; }
u32 mad2_tp_who[3];      /* the other players (native_twoplayers.h): never "the player", and not in the list */
static int tp_is(u32 a) { return a && (a == mad2_tp_who[0] || a == mad2_tp_who[1] || a == mad2_tp_who[2]); }
static u32 ch_player(void) {      /* there and holding the controller: the list of players is a few ticks late, and some never join it */
    u32 r = ch_rd(mad2_ch.resolver), l = r ? ch_rd(r + 0x1c) : 0, p = ch_count(l) ? ch_get(l, 0) : 0; if (!ch_isactor(p) || tp_is(p)) p = 0;
    if (p && ch_state(p) < 2 && rd32(p + CH_CTRL)) return p;
    for (int i = 0; i < mad2_ch.n; i++) { struct ch_one *c = &mad2_ch.c[i]; if (c->kind != CH_OTHER && !tp_is(c->a) && ch_isactor(c->a) && ch_state(c->a) < 2 && rd32(c->a + CH_CTRL)) return c->a; }
    return p && ch_state(p) < 2 ? p : 0;
}
static int ch_cmp(const void *a, const void *b) { const struct ch_one *x = a, *y = b; int d = x->kind - y->kind; if (!d) d = strcasecmp(x->name, y->name); return d ? d : x->a < y->a ? -1 : x->a > y->a; }
static void ch_consider(u32 a) {
    static u32 seen[16384]; static unsigned gen[16384];
    u32 h = (a >> 4) * 2654435761u >> 18; for (int i = 0; i < 64; i++, h = (h + 1) & 16383) { if (gen[h] != mad2_ch.gen) { gen[h] = mad2_ch.gen; seen[h] = a; break; } if (seen[h] == a) return; }
    if (tp_is(a) || !ch_isactor(a)) return;
    const char *nm = ch_name(a), *sp = ch_base(ch_name(rd32(a + CH_SCRIPT)));
    if (!strcmp(nm, "Camera Controller")) { mad2_ch.cam = a; return; }
    if (!rd32(a + CH_MODEL) || !*sp || strstr(nm, "Switcher") || strstr(sp, "Switcher") || strstr(sp, "CameraController") || strstr(sp, "FlyaroundCam")) return;      /* helpers without a body hold the controller too, and must keep it */
    if (rd32(a + CH_CTRL)) ch_put(mad2_ch.had, &mad2_ch.nhad, a);
    int kind = !strncasecmp(sp, "Player_", 7) ? CH_PLAYER : ch_in(mad2_ch.had, mad2_ch.nhad, a) || a == mad2_ch.last ? CH_HAD : CH_OTHER;
    if ((kind == CH_OTHER && !mad2_ch.all) || mad2_ch.n >= CH_MAX) return;
    struct ch_one *c = &mad2_ch.c[mad2_ch.n++]; c->a = a; c->kind = kind; c->failed = ch_in(mad2_ch.failed, mad2_ch.nfailed, a); snprintf(c->name, sizeof c->name, "%s", *nm ? nm : "(unnamed)"); snprintf(c->script, sizeof c->script, "%s", sp);
}
static void ch_walk(void (*f)(u32)) {      /* all placements the engine manages (three passes, each a list by class of lists), and the lists of actors; one can come twice */
    u32 r = ch_rd(mad2_ch.resolver);
    if (r) for (u32 o = 0x1c; o <= 0x28; o += 4) { u32 l = ch_rd(r + o); int n = ch_count(l); for (int i = 0; i < n; i++) f(ch_get(l, i)); }
    if (mad2_place_mgr && t60_ok(mad2_place_mgr, 0x30)) for (int k = 0; k < 3; k++) {
        u32 out = ch_rd(mad2_place_mgr + 0x10 + 4 * k); int n = ch_count(out); if (n > 512) n = 512;
        for (int i = 0; i < n; i++) { u32 sub = ch_get(out, i); int m = ch_count(sub); for (int j = 0; j < m; j++) f(ch_get(sub, j)); }
    }
}
static void ch_scan(void) {
    mad2_ch.gen++; mad2_ch.n = 0; mad2_ch.cam = 0; ch_walk(ch_consider);
    qsort(mad2_ch.c, mad2_ch.n, sizeof *mad2_ch.c, ch_cmp);
    if (mad2_ch.last && !ch_known(mad2_ch.last)) mad2_ch.last = 0;
}
static void ch_assign(u32 at, u32 o) { call_guest(mad2_ch.f_assign, at, o, 0, 0, ch_sp); }      /* igSmartPointerAssign(slot in the game's memory, object) */
static void ch_remove(u32 a) { CH_CALL(mad2_ch.f_remove, a, 0, 0); }
static void ch_start(u32 a) { memset(xrc_mem + mad2_ch.var, 0, 32); CH_CALL(mad2_ch.f_reset, a, mad2_ch.var, 0); if (ch_state(a) == 2) CH_CALL(mad2_ch.f_state, a, 1, 0); }      /* what OpReset and OpControl do */
static void ch_look(u32 t) {
    u32 l = rd32(mad2_ch.cam + CH_VARS); int n = ch_count(l);
    for (int i = 0; i < n; i++) { u32 v = ch_get(l, i); if (v && !strcasecmp(ch_name(v), "look target")) { ch_assign(v + 0x24, t); return; } }
}
static void ch_camera(u32 t) {      /* started again where the new one stands: it sleeps when the player is too far away */
    if (!ch_isactor(mad2_ch.cam)) return;
    ch_look(t); memcpy(xrc_mem + mad2_ch.cam + CH_ORIGIN + 0x30, xrc_mem + t + CH_WORLD + 0x30, 12); ch_remove(mad2_ch.cam); ch_start(mad2_ch.cam); ch_look(t);
}
static void ch_camera_tick(void) {
    if (!ch_c.t) return;
    if (!ch_isactor(ch_c.t) || --ch_c.frames <= 0) { ch_c.t = 0; return; }
    if (!ch_c.watch) { if (ch_state(ch_c.t) != 0 || !rd32(ch_c.t + CH_BODY)) { ch_c.alive = 0; return; } if (++ch_c.alive < 3) return; ch_camera(ch_c.t); ch_c.watch = 10; return; }
    if (ch_isactor(mad2_ch.cam) && ch_state(mad2_ch.cam) >= 2 && ch_c.tries-- > 0) { ch_c.watch = 0; return; }
    if (!--ch_c.watch) ch_c.t = 0;
}
static int ch_switch(u32 t, const float *place, int same, int attempt, u32 back, const float *backw) {
    struct ch_one *me = ch_known(t); const char *why = !me || !ch_isactor(t) ? "it is not in this level any more" : !rd32(t + CH_MODEL) ? "it has no model" : !rd32(t + CH_SCRIPT) ? "it has no script" : t == mad2_ch.cam ? "it is the camera" : 0;
    if (why) { ch_say("%s: %s", me ? me->name : "?", why); if (me) { me->failed = 1; ch_put(mad2_ch.failed, &mad2_ch.nfailed, t); } return 0; }
    u32 old = ch_player(); if (t == old && !same) { ch_say("already playing %s", me->name); return 0; }
    u32 ctrl = old ? rd32(old + CH_CTRL) : 0;
    for (int i = 0; !ctrl && i < mad2_ch.n; i++) if (mad2_ch.c[i].kind != CH_OTHER && ch_isactor(mad2_ch.c[i].a)) ctrl = rd32(mad2_ch.c[i].a + CH_CTRL);
    if (!ctrl) ctrl = rd32(mad2_ch.slot);
    if (!ctrl) { ch_say("no player has been there yet"); return 0; }
    ch_assign(mad2_ch.slot, ctrl);      /* ours too, so that it stays */
    float w[16]; int have = 0; if (old) { memcpy(w, xrc_mem + old + CH_WORLD, 64); have = 1; } else if (mad2_ch.have_good) { memcpy(w, mad2_ch.good, 64); have = 1; }
    char on[48]; { struct ch_one *o = ch_known(old); snprintf(on, sizeof on, "%s", o ? o->name : "nobody"); }
    for (int i = 0; i < mad2_ch.n; i++) { struct ch_one *c = &mad2_ch.c[i]; if (c->kind != CH_OTHER && ch_isactor(c->a) && ch_state(c->a) < 3) ch_remove(c->a); }
    if (old && ch_state(old) < 3) ch_remove(old);
    if (ch_state(t) < 3) ch_remove(t);
    if (old && old != t && rd32(old + CH_CTRL) == ctrl) ch_assign(old + CH_CTRL, 0);      /* one holder only */
    for (int i = 0; i < mad2_ch.n; i++) { struct ch_one *c = &mad2_ch.c[i]; if (c->a != t && ch_isactor(c->a) && rd32(c->a + CH_CTRL) == ctrl) ch_assign(c->a + CH_CTRL, 0); }
    ch_assign(t + CH_CTRL, ctrl);
    memset(&ch_p, 0, sizeof ch_p); ch_p.t = t; ch_p.old = back ? back : old != t ? old : 0; ch_p.frames = mad2_ch.frames; ch_p.attempt = attempt;
    if (backw) { memcpy(ch_p.oldw, backw, 64); ch_p.have_old = 1; } else if (have) { memcpy(ch_p.oldw, w, 64); ch_p.have_old = 1; }
    const float *at = place ? place : mad2_ch.keep && have ? w : 0;
    if (at) { memcpy(ch_p.origin, xrc_mem + t + CH_ORIGIN, 64); memcpy(xrc_mem + t + CH_ORIGIN, at, 64); ch_p.moved = 1; }
    ch_start(t); ch_say("%s: %s -> %s", attempt == 1 ? "back" : attempt == 2 ? "somebody else" : attempt == 3 ? "respawn" : "switch", on, me->name);
    if (mad2_ch.camera) { memset(&ch_c, 0, sizeof ch_c); ch_c.t = t; ch_c.frames = 120; ch_c.tries = 6; }
    return 1;
}
static void ch_done(int ok) {
    if (ch_p.moved && ch_isactor(ch_p.t)) memcpy(xrc_mem + ch_p.t + CH_ORIGIN, ch_p.origin, 64);
    if (ok) {
        if (!ch_p.attempt || ch_p.attempt == 3) { ch_s.a = ch_p.t; ch_s.old = ch_p.old; memcpy(ch_s.oldw, ch_p.oldw, 64); ch_s.have_old = ch_p.have_old; ch_s.frames = 180; ch_s.gone = 0; }
        mad2_ch.last = ch_p.t; ch_drop(mad2_ch.failed, &mad2_ch.nfailed, ch_p.t); ch_put(mad2_ch.had, &mad2_ch.nhad, ch_p.t); struct ch_one *c = ch_known(ch_p.t); if (c) c->failed = 0;
    }
    ch_p.t = 0; ch_p.moved = 0;
}
static int ch_anybody(u32 not1, u32 not2, const float *w) {
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < mad2_ch.n; i++) { struct ch_one *c = &mad2_ch.c[i]; if (c->kind != CH_OTHER && c->a != not1 && c->a != not2 && (pass || !c->failed) && ch_switch(c->a, w, 1, 2, 0, 0)) return 1; }
    ch_say("nobody could be brought back: Respawn at the camera"); return 0;
}
static void ch_pending(void) {      /* alive: state 0, a body and the controller for ten ticks */
    u32 t = ch_p.t; if (!t) return; if (!ch_isactor(t)) { ch_p.t = 0; return; }
    int st = ch_state(t), gone = mad2_ch.frames - ch_p.frames;
    ch_p.good = st == 0 && rd32(t + CH_BODY) && rd32(t + CH_CTRL) ? ch_p.good + 1 : 0;
    if (ch_p.good >= 10) { struct ch_one *c = ch_known(t); ch_say("playing %s", c ? c->name : "?"); ch_done(1); return; }
    int out = st >= 2 && gone > 2; if (--ch_p.frames > 0 && !out) return;
    struct ch_one *c = ch_known(t); ch_say("%s did not come alive (%s)", c ? c->name : "?", out ? "removed" : "too long"); if (c) c->failed = 1; ch_put(mad2_ch.failed, &mad2_ch.nfailed, t);
    float w[16]; memcpy(w, ch_p.oldw, 64); int have = ch_p.have_old, at = ch_p.attempt; u32 old = ch_p.old; ch_done(0);
    if (ch_state(t) < 3) ch_remove(t);
    if ((!at || at == 3) && old != t && ch_known(old) && ch_switch(old, have ? w : 0, 1, 1, 0, 0)) return;
    if (at != 2) ch_anybody(t, old, have ? w : 0);
}
static void ch_settle(void) {      /* for a while a script of the level may still remove the new one */
    if (!ch_s.a || ch_p.t) return;
    if (!ch_isactor(ch_s.a) || --ch_s.frames <= 0) { ch_s.a = 0; return; }
    u32 a = ch_s.a, now = ch_player(); if ((ch_state(a) < 2 && rd32(a + CH_CTRL)) || (now && now != a)) { ch_s.gone = 0; if (now && now != a) ch_s.a = 0; return; }
    if (++ch_s.gone < 20) return;
    ch_s.a = 0; struct ch_one *c = ch_known(a); if (c) c->failed = 1; ch_put(mad2_ch.failed, &mad2_ch.nfailed, a); ch_say("the level removed %s again", c ? c->name : "?");
    if (!(ch_s.old && ch_s.old != a && ch_known(ch_s.old) && ch_switch(ch_s.old, ch_s.have_old ? ch_s.oldw : 0, 1, 1, 0, 0))) ch_anybody(a, 0, ch_s.have_old ? ch_s.oldw : 0);
}
static int ch_eye(float *o) {      /* the picture's camera, also the debug free camera */
    u32 v = call_guest(mad2_eng.viewport, 0, 0, 0, 0, ch_sp), vt = ch_rd(v), f = vt ? ch_rd(vt + 0x80) : 0; if (!f || !translation_of(f)) return 0;
    u32 m = CH_CALL(f, v, 0, 0); if (!m || !t60_ok(m, 64)) return 0; memcpy(o, xrc_mem + m + 0x30, 12); return 1;
}
static int dr_place(const float *eye, const float *want, float *o, float *ground);      /* native_camdrop.h */
static void ch_respawn(void) {
    float e[3], m[16]; if (!ch_eye(e)) { ch_say("no camera"); return; }
    u32 who = ch_player(); if (!who) who = mad2_ch.last; for (int i = 0; !who && i < mad2_ch.n; i++) if (mad2_ch.c[i].kind != CH_OTHER && !mad2_ch.c[i].failed) who = mad2_ch.c[i].a;
    if (!who) { ch_say("nobody to play in this level"); return; }
    if (ch_state(who) < 2) memcpy(m, xrc_mem + who + CH_WORLD, 64); else if (mad2_ch.have_good) memcpy(m, mad2_ch.good, 64); else memcpy(m, xrc_mem + who + CH_ORIGIN, 64);
    { float o[3], g; if (dr_place(e, e, o, &g) > 0) memcpy(e, o, 12); }      /* nothing under the camera: the nearest ground */
    memcpy(m + 12, e, 12); float b[16]; int hb = mad2_ch.have_good; if (hb) memcpy(b, mad2_ch.good, 64);
    ch_switch(who, m, 1, 3, who, hb ? b : 0);
}
static void ch_next(int dir) {
    u32 cur = ch_player(); if (!cur) cur = mad2_ch.last; int n = mad2_ch.n, at = -1; for (int i = 0; i < n; i++) if (mad2_ch.c[i].a == cur) at = i;
    for (int pass = 0; pass < 2; pass++) for (int s = 1; s <= n; s++) { int i = ((at < 0 ? (dir > 0 ? -1 : 0) : at) + dir * s + n * 4) % n; struct ch_one *c = &mad2_ch.c[i];
        if (c->a == cur || c->kind == CH_OTHER || (!pass && c->failed)) continue; ch_switch(c->a, 0, 0, 0, 0, 0); return; }
    ch_say("no other playable character in this level");
}
static void ch_init(void) {
    static int tried; if (tried) return; tried = 1; const char *S = "ScriptInfoLib.dll", *A = "ActorInfoLib.dll", *C = "igCore.dll";
    mad2_ch.f_reset = mad2_oob_export(S, "?Reset@AbstractPlacement@TFBScriptInfo@Gap@@AAEPBVigMetaObject@Core@3@PAVScriptVariant@23@@Z"); mad2_ch.f_remove = mad2_oob_export(S, "?Remove@AbstractPlacement@TFBScriptInfo@Gap@@QAEXXZ");
    mad2_ch.f_state = mad2_oob_export(S, "?setActivityState@AbstractPlacement@TFBScriptInfo@Gap@@QAEXW4State@123@@Z"); mad2_ch.f_assign = mad2_oob_export(C, "?igSmartPointerAssign@Gap@@YAXAAPAVigObject@Core@1@PAV231@@Z");
    mad2_ch.resolver = mad2_oob_export(A, "?_interface@ActorInfo@TFBActorInfo@Gap@@0V?$igSmartPointer@VActorInterfaceResolver@TFBActorInfo@Gap@@@3@A"); mad2_ch.vt_actor = mad2_oob_export(A, "??_7ActorInfo@TFBActorInfo@Gap@@6B@");
    mad2_ch.meta = mad2_oob_export(A, "?_Meta@ActorInfo@TFBActorInfo@Gap@@1PAVigMetaObject@Core@3@A"); mad2_ch.f_parent = mad2_oob_export(C, "?getParent@igMetaObject@Core@Gap@@QBEPAV123@XZ");
    u32 vt = mad2_oob_export(C, "??_7igObject@Core@Gap@@6B@"), g = mad2_oob_export(C, "?getMeta@igObject@Core@Gap@@UBEPAVigMetaObject@23@XZ"), mem = guest_try_alloc(64); mad2_ch.metaslot = -1;
    for (int i = 0; vt && g && i < 40; i++) if (rd32(vt + 4 * i) == g) { mad2_ch.metaslot = i; break; }
    mad2_ch.ready = mad2_ch.f_reset && mad2_ch.f_remove && mad2_ch.f_state && mad2_ch.f_assign && mad2_ch.resolver && mad2_ch.vt_actor && mad2_ch.meta && mad2_ch.f_parent && mad2_ch.metaslot >= 0 && mem && mad2_eng.place;
    if (mem) { memset(xrc_mem + mem, 0, 64); mad2_ch.slot = mem; mad2_ch.var = mem + 16; }
    if (!mad2_ch.ready) ch_say("not available with this version of the game");
}
static void mad2_ch_service(XCtx *c) {      /* before every handleEvents of the main loop */
    static int tick; if (!mad2_ch.used) return; ch_init(); if (!mad2_ch.ready) return;
    ch_sp = (c->esp - 0x800) & ~15u;
    static u32 mgr; static unsigned loads; if (loads != (unsigned)mad2_cv_loads || (mgr && mgr != mad2_place_mgr)) {      /* another level: nothing of the old one may be touched */
        loads = (unsigned)mad2_cv_loads; mgr = mad2_place_mgr = 0; mad2_ch.n = mad2_ch.nhad = mad2_ch.nfailed = mad2_ch.have_good = 0; mad2_ch.last = mad2_ch.cam = 0; ch_p.t = ch_s.a = ch_c.t = 0; mad2_ch.req = CHR_NONE; mad2_ch.msg[0] = 0; tick = 0; return; }
    if (!mad2_place_mgr) return;
    mgr = mad2_place_mgr; int up = 0; { static u32 seen; if (seen != t60_ticks) { seen = t60_ticks; up = 1; } }      /* count ticks, not pictures (native_tick60.h) */
    if (!up) return;
    if (++tick < 60) return;
    if (tick % 60 == 0 && !ch_p.t) ch_scan();
    ch_camera_tick(); ch_pending(); ch_settle();
    u32 p = ch_player(); if (p && !ch_p.t && ch_state(p) == 0 && rd32(p + CH_BODY)) { memcpy(mad2_ch.good, xrc_mem + p + CH_WORLD, 64); mad2_ch.have_good = 1; if (rd32(p + CH_MODEL)) mad2_ch.last = p; u32 k = rd32(p + CH_CTRL); if (k && k != rd32(mad2_ch.slot)) ch_assign(mad2_ch.slot, k); }
    if (ch_p.t || !mad2_ch.req) return;      /* one at a time */
    int r = mad2_ch.req; mad2_ch.req = CHR_NONE; ch_scan();
    if (r == CHR_NEXT || r == CHR_PREV) ch_next(r == CHR_NEXT ? 1 : -1); else if (r == CHR_ACTOR) ch_switch(mad2_ch.req_a, 0, 0, 0, 0, 0); else if (r == CHR_RESPAWN) ch_respawn();
    else if (r == CHR_REMOVE && ch_player()) ch_remove(ch_player());      /* test: the player is gone */
}
#endif
