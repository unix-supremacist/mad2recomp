/* Up to four players in one picture (off by default: mods/two_players.lua).
 *
 * Players 2 to 4 are doubles of the first player's character, made by the engine's own AddClone (what a script's Spawn does), so each runs the same Player_*.ai with variables of its own. Such a script
 * reads "controller 1" by name in dozens of places; the engine looks that name up in one function (ScriptController::getController1ToVariant), and while a double's script runs it answers with
 * controller 2, 3 or 4 (source/patches/ScriptInfoLib.twoplayers.edit). The camera stays with the first player; whoever falls too far behind is put next to them.
 * Input (native_xinput.h): with enough controllers each player has one, otherwise the first player has the keyboard and the others the controllers.
 * Test: MAD2_TWO=N (players), MAD2_PAD_SCRIPT2..4 = MAD2_PAD_SCRIPT for that player, MAD2_TWO_PADS, MAD2_TWO_LEASH, MAD2_TWO_OFF=SEC, MAD2_TWO_FIRST=SEC:NAME, MAD2_TWO_FIGURES=0, MAD2_TWO_PUT=SEC:PLAYER:x,y,z, MAD2_TWO_LOG=1 */
#ifndef NATIVE_TWOPLAYERS_H
#define NATIVE_TWOPLAYERS_H
enum { TP_MAPPING = 0x4a0a2024, TP_RECEIVER = 0x4a0a25c8, TP_MAX = 3 };      /* ScriptController::_logicalMapping: which of the machine's controllers is number 1, 2 ...; OpCode::_opCodeReceiver */
struct tp_one { u32 a, fig, ges, tpl; u8 rej, slot; int idle, good, frames, gone, away, done, nofig, geswait; };
static struct { volatile int on, call, players, figures; float leash; int lg; u32 f[4], c[4], var, facing, vk, vu, f_clone, base; struct tp_one one[TP_MAX]; int wait, lost, fails; unsigned loads; u32 mgr; int oldmap[4], mapped; char msg[120]; } mad2_tp = { .leash = 25, .players = 2, .figures = 1 };
static u32 dl_var(const char *name);      /* native_doors.h */
#include "native_figures.h"
extern int mad2_tp_index, mad2_tp_keys, mad2_tp_pads;      /* native_xinput.h */
static void tp_say(const char *f, ...) { va_list v; va_start(v, f); vsnprintf(mad2_tp.msg, sizeof mad2_tp.msg, f, v); va_end(v); fprintf(stderr, "mad2-two: %s\n", mad2_tp.msg); }
static u32 tp_controller(u32 f) { wr32(mad2_tp.var, 0); CH_CALL(f, 0, mad2_tp.var, 0); return rd32(mad2_tp.var); }
/* The PC version lets every logical controller follow the device used last ("use all controllers"). While several play, each one has a device of its own: number = its place in the manager's list, where the
 * four logical ones come first and the machine's follow (keyboard and mouse, then the XInput pads in their order). */
static int tp_device(u32 u, int keyboard, int nth) { u32 m = ch_rd(u + 0x358), l = m ? ch_rd(m + 8) : 0; int n = ch_count(l); for (int i = 4; i < n; i++) { u32 v = ch_rd(ch_get(l, i)); if ((keyboard ? v == mad2_tp.vk : v != mad2_tp.vk && v != mad2_tp.vu) && nth-- == 0) return i; } return -1; }
static void tp_own(int on) {
    static int had, all[4], num[4], act[4]; u32 *u = mad2_tp.c; for (int k = 0; k < 4; k++) if (!u[k] || rd32(u[k]) != mad2_tp.vu) return;
    if (!on) { if (had) for (int k = 0; k < 4; k++) { xrc_mem[u[k] + 0x35c] = (u8)all[k]; wr32(u[k] + 0x364, (u32)num[k]); wr32(u[k] + 0x360, (u32)act[k]); } had = 0; return; }
    int d[4], kb = tp_device(u[0], 1, 0); for (int k = 0; k < 4; k++) if ((d[k] = tp_device(u[0], 0, k)) < 0) { static int s; if (!s++) tp_say("no controller %d in the game's list", k + 1); return; }
    if (kb >= 0 && mad2_tp_keys && !mad2_env_on("MAD2_KEYBOARD_PAD")) d[0] = kb;      /* the first one plays with keyboard and mouse */
    if (!had) for (int k = 0; k < 4; k++) { all[k] = xrc_mem[u[k] + 0x35c]; num[k] = (int)rd32(u[k] + 0x364); act[k] = (int)rd32(u[k] + 0x360); } had = 1;
    for (int k = 0; k < 4; k++) { xrc_mem[u[k] + 0x35c] = 0; wr32(u[k] + 0x364, (u32)d[k]); wr32(u[k] + 0x360, (u32)d[k]); }
}
static void tp_beside(const float *m, int k, float *o) {      /* 2 m to the side of the first one, facing the same way: left, right, further left */
    static const float side[TP_MAX] = { 2, -2, 4 }; memcpy(o, m, 64); float x = m[0], z = m[2], l = sqrtf(x * x + z * z); if (l < .01f) { x = 1; z = 0; l = 1; } o[12] += x / l * side[k]; o[14] += z / l * side[k]; o[13] += .3f; }
static void tp_put(u32 a, const float *p) { u32 f = rd32(rd32(a) + 0x74); if (!translation_of(f)) return; memcpy(xrc_mem + mad2_tp.var, p, 12); CH_CALL(f, a, mad2_tp.var, 0); }
static u32 tp_facing(void) {      /* AddClone wants an angle as a script gives it: the plain number of some Spawn step of this level */
    u32 vt = mad2_oob_export("ScriptInfoLib.dll", "??_7OpSpawn@TFBScriptInfo@Gap@@6B@"), top = g_heap_top; u8 *r; if (!vt || top <= 0x80001000u) return 0;
    for (u32 q = 0x80000000u; q + 0x40 < top && (r = memmem(xrc_mem + q, top - q, &vt, 4)); q++) { q = (u32)(r - xrc_mem); if (q & 3) continue; u32 x = ch_rd(q + 0x38); if (x && t60_ok(x, 0x1c) && rd32(x + 0xc) == ~0u && !rd32(x + 0x10) && rd32(x + 0x14)) return x; }
    return 0;
}
/* is it still one of the level's actors? What was removed may be gone from memory */
static u32 tp_want; static int tp_seen; static void tp_look(u32 a) { if (a == tp_want) tp_seen = 1; }
static u32 tp_wants[3 * TP_MAX]; static int tp_found; static void tp_lookall(u32 a) { for (int i = 0; i < 3 * TP_MAX; i++) if (tp_wants[i] == a) tp_found |= 1 << i; }
static int tp_there(u32 a) { if (!a) return 0; tp_want = a; tp_seen = 0; ch_walk(tp_look); return tp_seen && ch_isactor(a); }
static u32 tp_iconvar(void) {      /* the variable "Character Icon": it refers to a picture, so dl_var does not know it. Looked for once in a level */
    static u32 o, str; static unsigned loads = ~0u; if (loads == (unsigned)mad2_cv_loads) return o && t60_ok(o, 0x28) && rd32(o + 8) == str ? o : 0; loads = (unsigned)mad2_cv_loads; o = 0;
    static const char name[] = "Character Icon"; u32 top = g_heap_top; if (top <= 0x80001000u) return 0;
    for (u32 a = 0x80000000u; a + sizeof name < top; a++) { u8 *p = memmem(xrc_mem + a, top - a, name, sizeof name), *r; if (!p) break; a = (u32)(p - xrc_mem);
        for (u32 q = 0x80000008u; q + 0x24 < top && (r = memmem(xrc_mem + q, top - q, &a, 4)); q++) { q = (u32)(r - xrc_mem); if (!(q & 3) && !strncmp(ch_name(ch_rd(q - 8 + 0x24)), "UI_Head", 7)) { str = a; return o = q - 8; } } }
    return 0;
}
static void tp_first(u32 p1) {      /* what a character's script notes down about itself when it starts and ends stays the first player's: the head beside the health, and who the next level (and the saved game) begins with */
    static u32 icon, index, who; u32 v = tp_iconvar(), x = dl_var("Stored Player Index"); static int after; int any = 0; for (int k = 0; k < TP_MAX; k++) any |= mad2_tp.one[k].a != 0; if (any) after = 60; else if (after) after--;
    if (!after || who != p1) { icon = v ? rd32(v + 0x24) : 0; index = x ? rd32(x + 0x24) : 0; who = p1; return; }
    if (v && rd32(v + 0x24) != icon && icon && t60_ok(icon, 0x20)) ch_assign(v + 0x24, icon);
    if (x && rd32(x + 0x24) != index) wr32(x + 0x24, index);
}
static void tp_drop(int k) { struct tp_one *o = &mad2_tp.one[k]; u32 a = o->a, f = o->fig, g = o->ges; memset(o, 0, sizeof *o); memset(&fg_one[k], 0, sizeof fg_one[k]); mad2_tp_who[k] = 0; if (tp_there(f) && ch_state(f) < 3) ch_remove(f); if (tp_there(g) && ch_state(g) < 3) ch_remove(g); if (tp_there(a)) { if (ch_state(a) < 3) ch_remove(a); ch_assign(a + CH_CTRL, 0); } }
static void tp_dropall(int wait) { for (int k = 0; k < TP_MAX; k++) if (mad2_tp.one[k].a) tp_drop(k); mad2_tp.wait = wait; mad2_tp.lost = 0; }
static void tp_forget(int wait) { memset(mad2_tp.one, 0, sizeof mad2_tp.one); memset(mad2_tp_who, 0, sizeof mad2_tp_who); mad2_tp.wait = wait; mad2_tp.lost = 0; mad2_tp.facing = 0; mad2_tp.fails = 0; fg_forget(); }
static u32 tp_clone(u32 what, u32 by, const float *at) {      /* by: whoever runs the step (nobody does between two ticks) */
    memcpy(xrc_mem + mad2_tp.var, at, 12); u32 was = rd32(TP_RECEIVER); wr32(TP_RECEIVER, by); u32 a = CH_CALL(mad2_tp.f_clone, what, mad2_tp.var, mad2_tp.facing); wr32(TP_RECEIVER, was); return a; }
/* The characters' own moves ask for "gestures" (from the Wii); with a pad they are copies of its buttons, made by one ControllerGestureEvaluator for each controller. In the story the game's ControllerManager starts
 * one for the first controller only: one more for each player, in the same way (its variable "controller" says whose). */
static u32 tp_geoff; static u32 tp_geslot(u32 a) { u32 l = ch_rd(a + CH_VARS); int n = ch_count(l); for (int i = 0; i < n; i++) { u32 v = ch_get(l, i); if (!v || strcmp(ch_name(v), "controller")) continue; for (u32 o = 0x10; o <= 0x30; o += 4) for (int j = 0; j < 4 && t60_ok(v + o, 4); j++) if (rd32(v + o) == mad2_tp.c[j]) { tp_geoff = o; return v + o; } if (tp_geoff && !rd32(v + tp_geoff)) return v + tp_geoff; /* a new one: empty */ } return 0; }
static u32 tp_ges1; static void tp_lookges(u32 a) { u32 q; if (tp_ges1 || !ch_isactor(a) || ch_state(a) > 1 || strncasecmp(ch_base(ch_name(rd32(a + CH_SCRIPT))), "ControllerGestureEvaluator", 26)) return; for (int k = 0; k < TP_MAX; k++) if (a == mad2_tp.one[k].ges) return; if ((q = tp_geslot(a)) && rd32(q) == mad2_tp.c[0]) tp_ges1 = a; }
static void tp_gesture(int k) {
    struct tp_one *o = &mad2_tp.one[k]; u32 q; if (o->ges) { if ((q = tp_geslot(o->ges)) && rd32(q) != mad2_tp.c[k + 1]) ch_assign(q, mad2_tp.c[k + 1]); return; }
    if (o->geswait > 0) { o->geswait--; return; } o->geswait = 60; tp_ges1 = 0; ch_walk(tp_lookges); if (!tp_ges1) { static int s; if (!s++) fprintf(stderr, "mad2-two: no gesture evaluator to copy\n"); return; }
    u32 g = tp_clone(tp_ges1, tp_ges1, ob_at(tp_ges1)); if (!ch_isactor(g)) return; if (!(q = tp_geslot(g))) { fprintf(stderr, "mad2-two: a gesture evaluator without a controller\n"); ch_remove(g); o->geswait = 1 << 30; return; }
    ch_assign(q, mad2_tp.c[k + 1]); wr32(g + 0x12c, 0); o->ges = g; if (mad2_tp.lg) fprintf(stderr, "mad2-two: gestures of player %d: %08x\n", k + 2, g); }
static void tp_figure(int k, u32 p1) {
    struct tp_one *o = &mad2_tp.one[k]; struct fg_one *g = &fg_one[k]; if (!mad2_tp.figures) { if (o->fig) { u32 f = o->fig; o->fig = 0; o->tpl = 0; memset(g, 0, sizeof *g); if (tp_there(f) && ch_state(f) < 3) ch_remove(f); } return; }
    if (!o->fig) { if (o->nofig) return; u32 used[3] = { 0, 0, 0 }; for (int j = 0; j < TP_MAX; j++) if (j != k && mad2_tp.one[j].fig) used[j] = mad2_tp.one[j].tpl;
        int again; u32 slot = 0; u32 t = fg_template(p1, k, &again, o->rej, &slot, used);
        if (!t) { o->nofig = 1; fprintf(stderr, "mad2-two: no other body for %s in this level; player %d keeps the first one's looks\n", ch_base(ch_name(rd32(p1 + CH_SCRIPT))), k + 2); return; }
        u32 f = tp_clone(t, o->a, ob_at(o->a)); if (!ch_isactor(f)) { fprintf(stderr, "mad2-two: body %s for player %d could not be cloned; trying the next\n", ch_base(ch_name(rd32(t + CH_MODEL))), k + 2); o->rej |= (u8)(1u << slot); return; }
        o->fig = f; o->tpl = t; o->slot = (u8)slot; if (again) { static const u8 tint[2][4] = { { 172, 112, 72, 128 }, { 92, 104, 132, 128 } }; static u32 set; if (!set) set = mad2_oob_export("ScriptInfoLib.dll", "?setTint@Placement@TFBScriptInfo@Gap@@QAEXABVigVec4uc@Math@3@@Z"); memcpy(xrc_mem + mad2_tp.var, tint[(again - 1) & 1], 4); if (translation_of(set)) CH_CALL(set, f, mad2_tp.var, 0); }      /* the same body another time (there is only one other giraffe): another colour, 128 = as it is */
        wr32(f + 0x12c, 0);      /* always awake: a double that falls asleep far from the first player is deleted */
        fprintf(stderr, "mad2-two: player %d looks like %s%s\n", k + 2, ch_base(ch_name(rd32(t + CH_MODEL))), again ? " (repeated tint)" : ""); }
    if (g->bad) { u32 f = o->fig; const char *m = o->tpl ? ch_base(ch_name(rd32(o->tpl + CH_MODEL))) : "?"; fprintf(stderr, "mad2-two: body %s for player %d rejected: rig does not fit; trying the next\n", m, k + 2);
        o->rej |= (u8)(1u << o->slot); o->fig = 0; o->tpl = 0; memset(g, 0, sizeof *g); if (tp_there(f) && ch_state(f) < 3) ch_remove(f); return; }
    memcpy(xrc_mem + o->fig + CH_ORIGIN, xrc_mem + o->a + CH_WORLD, 64); memcpy(xrc_mem + o->fig + CH_WORLD, xrc_mem + o->a + CH_WORLD, 64); u32 f = ch_state(o->fig) < 2 ? fg_comb(o->fig) : 0; if (f != g->figcomb) g->have = g->ok = 0; g->comb = fg_comb(o->a); g->figcomb = f; mad2_tp_pose = 1;
}
/* only walking characters get doubles (not the plane and the jeep), and none in the minigames of the arcade, which have players of their own */
static const char *tp_refuse(u32 p1) {
    static const char *const who[] = { "Player_Alex", "Player_Marty", "Player_Melman", "Player_Gloria", "Player_Private" }; const char *s = ch_base(ch_name(rd32(p1 + CH_SCRIPT))); int ok = 0; for (int i = 0; i < 5; i++) ok |= !strncasecmp(s, who[i], strlen(who[i]));
    if (!ok) return "one player here"; u32 v = dl_var("Minigame Launch Mode"); return v && rd32(v + 0x24) ? "this minigame has its own players" : 0; }
static void tp_add(int k, u32 p1) {
    if (!mad2_tp.facing && !(mad2_tp.facing = tp_facing())) { tp_say("no Spawn step in this level"); mad2_tp.wait = 600; return; }
    float m[16]; tp_beside((float *)(xrc_mem + p1 + CH_WORLD), k, m); u32 a = tp_clone(p1, p1, m + 12);
    if (!ch_isactor(a)) { tp_say("no double of %s", ch_name(p1)); mad2_tp.wait = 300; return; }
    memcpy(xrc_mem + a + CH_ORIGIN, m, 64); memcpy(xrc_mem + a + CH_WORLD, m, 64); ch_assign(a + CH_CTRL, mad2_tp.c[k + 1]); mad2_tp_who[k] = a; struct tp_one *o = &mad2_tp.one[k]; memset(o, 0, sizeof *o); o->a = a; o->frames = 180; mad2_tp.base = p1;
    if (mad2_tp.lg) { u32 l = ch_rd(p1 + CH_VARS), n = ch_rd(a + CH_VARS); fprintf(stderr, "mad2-two: double %d %08x of %08x: state %d, body %08x/%08x, variables %08x/%08x, first %08x/%08x\n", k + 2, a, p1, ch_state(a), rd32(a + CH_BODY), rd32(p1 + CH_BODY), n, l, ch_get(n, 0), ch_get(l, 0)); }
}
static void mad2_tp_service(XCtx *c) {      /* before every handleEvents of the main loop, behind mad2_ch_service */
    mad2_fg_cache_service();
    { static double off = -1; if (off < 0) { const char *e = getenv("MAD2_TWO_OFF"); off = e ? atof(e) : 1e9; } if (mad2_game_clock > off) { off = 1e9; mad2_tp.on = 0; } }      /* test */
    { static double at = -2; static const char *who; if (at == -2) { const char *e = getenv("MAD2_TWO_FIRST"); at = e ? atof(e) : -1; who = e && strchr(e, ':') ? strchr(e, ':') + 1 : 0; if (!who) at = -1; }      /* test: SEC:NAME, the first player becomes NAME */
      if (at >= 0 && mad2_game_clock > at && mad2_ch.ready && !mad2_ch.req) { mad2_ch.all = 0; for (int i = 0; i < mad2_ch.n; i++) if (!strcasecmp(mad2_ch.c[i].name, who)) { mad2_ch.req_a = mad2_ch.c[i].a; mad2_ch.req = CHR_ACTOR; at = -1; break; } if (at >= 0) at += 1; } }
    static int env; if (!env) { env = 1; const char *e = getenv("MAD2_TWO"); mad2_tp.lg = getenv("MAD2_TWO_LOG") != 0; if (getenv("MAD2_TWO_PADS")) mad2_tp_pads = atoi(getenv("MAD2_TWO_PADS")); if (getenv("MAD2_TWO_LEASH")) mad2_tp.leash = (float)atof(getenv("MAD2_TWO_LEASH")); if (getenv("MAD2_TWO_FIGURES")) mad2_tp.figures = atoi(getenv("MAD2_TWO_FIGURES")); if (e && atoi(e) > 1) { mad2_tp.players = atoi(e); mad2_tp.on = 1; } }
    int any = 0; for (int k = 0; k < TP_MAX; k++) any |= mad2_tp.one[k].a != 0;
    if (!mad2_tp.on && !any && !mad2_tp.mapped && !mad2_tp_index) return;
    mad2_ch.used = 1; if (!mad2_ch.ready || !mad2_place_mgr) return;
    ch_sp = (c->esp - 0x800) & ~15u;
    if (mad2_tp.loads != (unsigned)mad2_cv_loads || mad2_tp.mgr != mad2_place_mgr) { mad2_tp.loads = (unsigned)mad2_cv_loads; mad2_tp.mgr = mad2_place_mgr; tp_forget(90); mad2_tp.msg[0] = 0; mad2_tp_index = 0; if (mad2_tp.c[0]) tp_own(0); return; }      /* another level: nothing of the old one may be touched */
    static u32 seen; if (seen == t60_ticks) return; seen = t60_ticks;
    { static double at = -2; static int k; static float q[3]; if (at == -2) { const char *e = getenv("MAD2_TWO_PUT"); at = -1; if (e && sscanf(e, "%lf:%d:%f,%f,%f", &at, &k, q, q + 1, q + 2) != 5) at = -1; }      /* test: SEC:PLAYER:x,y,z from where they are */
      if (at >= 0 && mad2_game_clock > at && k >= 2 && k <= 4 && mad2_tp.one[k - 2].done && tp_there(mad2_tp.one[k - 2].a)) { float *w = ob_at(mad2_tp.one[k - 2].a), n[3] = { w[0] + q[0], w[1] + q[1], w[2] + q[2] }; at = -1; fprintf(stderr, "mad2-two: player %d put to %.1f %.1f %.1f\n", k, n[0], n[1], n[2]); tp_put(mad2_tp.one[k - 2].a, n); } }
    if (!mad2_tp.var) { const char *S = "ScriptInfoLib.dll"; int ok = 1; for (int k = 0; k < 4; k++) { char n[160]; snprintf(n, sizeof n, "?getController%dToVariant@ScriptController@TFBScriptInfo@Gap@@ABEPBVigMetaObject@Core@3@AAVScriptVariant@23@@Z", k + 1); ok &= (mad2_tp.f[k] = mad2_oob_export(S, n)) != 0; }
        mad2_tp.vk = mad2_oob_export("igDisplay.dll", "??_7igWin32KeyboardMouseController@Display@Gap@@6B@"); mad2_tp.vu = mad2_oob_export("igDisplay.dll", "??_7igWin32UnifiedController@Display@Gap@@6B@");
        mad2_tp.f_clone = mad2_oob_export(S, "?AddClone@AbstractPlacement@TFBScriptInfo@Gap@@QAEPAV123@ABVigVec3f@Math@3@PAVValueRHSVariant@23@@Z");
        if (!ok || !mad2_tp.f_clone || !(mad2_tp.var = guest_try_alloc(32))) { mad2_tp.on = 0; tp_say("not available with this version of the game"); return; } }
    u32 p1 = ch_player(); if (p1) tp_first(p1);
    if (!mad2_tp.on) { if (any) { tp_dropall(30); tp_say("the others have left"); return; } tp_own(0); if (mad2_tp.mapped) { for (int k = 1; k < 4; k++) wr32(TP_MAPPING + 4 * k, (u32)mad2_tp.oldmap[k]); mad2_tp.mapped = 0; } mad2_tp_index = 0; return; }
    for (int k = 1; k < 4; k++) if (rd32(TP_MAPPING + 4 * k) != (u32)k) { if (!mad2_tp.mapped) { for (int j = 1; j < 4; j++) mad2_tp.oldmap[j] = (int)rd32(TP_MAPPING + 4 * j); mad2_tp.mapped = 1; } wr32(TP_MAPPING + 4 * k, (u32)k); }
    for (int k = 0; k < 4; k++) mad2_tp.c[k] = tp_controller(mad2_tp.f[k]);
    for (int k = 1; k < 4; k++) if (!mad2_tp.c[k] || mad2_tp.c[k] == mad2_tp.c[0]) { static int s; if (!s++) tp_say("the game has no controller %d", k + 1); return; }
    { int split = any && mad2_in_play(); static int was; if (split != was && mad2_tp.lg) fprintf(stderr, "mad2-two: controls %s\n", split ? "apart" : "together"); was = split; mad2_tp_index = split; tp_own(split); }      /* menus, scenes and levels without a second one belong to whichever device is used */
    static int beat; if (mad2_tp.lg && ++beat % 60 == 0 && any) { char b[400]; int n = 0; for (int k = -1; k < TP_MAX; k++) { u32 a = k < 0 ? p1 : mad2_tp.one[k].a; if (!a) { n += snprintf(b + n, sizeof b - n, " | %d -", k + 2); continue; } float *q = ob_at(a); int cc = 0; for (int j = 0; j < 4; j++) if (rd32(a + CH_CTRL) == mad2_tp.c[j]) cc = j + 1; n += snprintf(b + n, sizeof b - n, " | %d %s s%d c%d %.2f %.2f %.2f", k + 2, k < 0 ? ch_name(a) : "", ch_state(a), cc, q[0], q[1], q[2]); } fprintf(stderr, "mad2-two: one%s\n", b); }
    if (any && (!p1 || p1 != mad2_tp.base)) { if (++mad2_tp.lost >= (p1 ? 1 : 3) && mad2_in_play()) { tp_dropall(60); return; } } else mad2_tp.lost = 0;      /* the totem takes the first one away and brings somebody else: new doubles then */
    if (mad2_tp.wait > 0) { mad2_tp.wait--; return; }
    if (p1) { static const char *said; static unsigned at; const char *no = tp_refuse(p1); if (no) { if (any) { tp_dropall(30); return; } if (said != no || at != mad2_tp.loads) { if (mad2_in_play()) { said = no; at = mad2_tp.loads; tp_say("%s", no); } } mad2_tp.wait = 30; return; } said = 0; }
    if (!p1 || ch_p.t || ch_state(p1) != 0 || !rd32(p1 + CH_BODY) || !mad2_in_play()) return;
    tp_found = 0; for (int k = 0; k < TP_MAX; k++) { tp_wants[k] = mad2_tp.one[k].a; tp_wants[TP_MAX + k] = mad2_tp.one[k].fig; tp_wants[2 * TP_MAX + k] = mad2_tp.one[k].ges; } if (any) ch_walk(tp_lookall);      /* the engine deletes doubles of its own accord: never touch one that is gone */
    int want = mad2_tp.call; mad2_tp.call = 0; if (mad2_tp.fails > 6) return;
    for (int k = 0; k < TP_MAX; k++) { struct tp_one *o = &mad2_tp.one[k];
        if (k + 2 > mad2_tp.players) { if (o->a) tp_drop(k); continue; }
        if (!o->a) { tp_add(k, p1); mad2_tp.wait = mad2_tp.wait > 20 ? mad2_tp.wait : 20; return; }
        if (o->ges && (!(tp_found >> (2 * TP_MAX + k) & 1) || !ch_isactor(o->ges))) o->ges = 0;
        if (o->fig && (!(tp_found >> (TP_MAX + k) & 1) || !ch_isactor(o->fig))) { o->fig = 0; o->tpl = 0; memset(&fg_one[k], 0, sizeof fg_one[k]); }
        if (!(tp_found >> k & 1) || !ch_isactor(o->a)) { memset(o, 0, sizeof *o); mad2_tp_who[k] = 0; tp_say("player %d is gone", k + 2); mad2_tp.wait = 60; mad2_tp.fails++; return; }
        int st = ch_state(o->a); if (rd32(o->a + CH_CTRL) == mad2_tp.c[0]) ch_assign(o->a + CH_CTRL, mad2_tp.c[k + 1]);
        /* Private's script begins with "inactive controller" and the level gives the first player's back; nobody does so for a double */
        if (o->done && rd32(p1 + CH_CTRL) == mad2_tp.c[0] && rd32(o->a + CH_CTRL) != mad2_tp.c[k + 1] && !strncasecmp(ch_base(ch_name(rd32(p1 + CH_SCRIPT))), "Player_Private", 14)) { if (++o->idle > 90) { ch_assign(o->a + CH_CTRL, mad2_tp.c[k + 1]); o->idle = 0; } } else o->idle = 0;
        if (!o->done) { o->good = st == 0 && rd32(o->a + CH_BODY) ? o->good + 1 : 0; if (o->good >= 10) { o->done = 1; tp_say("player %d plays", k + 2); } else if (--o->frames <= 0) { tp_say("player %d did not come alive (state %d)", k + 2, st); tp_drop(k); mad2_tp.wait = 120; mad2_tp.fails++; } continue; }
        if (st >= 2) { if (++o->gone > 30) { tp_say("player %d was taken away", k + 2); tp_drop(k); mad2_tp.wait = 60; } continue; } o->gone = 0; if (o->good < 700 && ++o->good == 700) mad2_tp.fails = 0; tp_gesture(k); tp_figure(k, p1);
        float *a = ob_at(p1), *b = ob_at(o->a), x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; o->away = mad2_tp.leash > 0 && x * x + y * y + z * z > mad2_tp.leash * mad2_tp.leash ? o->away + 1 : 0;
        if (want || o->away > 45) { float m[16]; tp_beside((float *)(xrc_mem + p1 + CH_WORLD), k, m); tp_put(o->a, m + 12); o->away = 0; }
    }
}
int mad2_tp_count(void) { return mad2_tp.players; }
#endif
