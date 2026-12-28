/* Two players on one screen (a test, off by default: mods/two_players.lua). LOCAL: this file is not in the published repository.
 *
 * The second player is another playable character of the level. A character's script reads "controller 1" by name in dozens of places; the engine looks that name up in one function
 * (ScriptController::getController1ToVariant), and while the second one's own script runs it answers with controller 2 (source/patches/ScriptInfoLib.twoplayers.edit). What other scripts
 * assign to the character is put right once a tick. The camera stays with the first player; whoever falls too far behind is put next to the first one.
 * Input (native_xinput.h): with two controllers each player has one; with a single one the first player has the keyboard and the second the controller.
 * Test: MAD2_TWO=Marty (or 1: anybody), MAD2_PAD_SCRIPT2 = MAD2_PAD_SCRIPT for the second player, MAD2_TWO_LOG=1 */
#ifndef NATIVE_TWOPLAYERS_H
#define NATIVE_TWOPLAYERS_H
enum { TP_MAPPING = 0x4a0a2024 };      /* ScriptController::_logicalMapping: which of the machine's controllers is number 1, 2 ... */
static struct { volatile int on, call, again; char want[48]; float leash; int lg; u32 f1, f2, c1, c2, var, t, last1, vk, vu; int frames, good, moved, wait, gone, off1, tried; float origin[16]; u32 bad[16]; int nbad; unsigned loads; u32 mgr; int oldmap, mapped; char msg[120]; } mad2_tp = { .leash = 25 };
static void tp_say(const char *f, ...) { va_list v; va_start(v, f); vsnprintf(mad2_tp.msg, sizeof mad2_tp.msg, f, v); va_end(v); fprintf(stderr, "mad2-two: %s\n", mad2_tp.msg); }
static u32 dl_var(const char *name);      /* native_doors.h */
extern int mad2_tp_index, mad2_tp_keys, mad2_tp_pads;      /* native_xinput.h */
static u32 tp_controller(u32 f) { wr32(mad2_tp.var, 0); CH_CALL(f, 0, mad2_tp.var, 0); return rd32(mad2_tp.var); }
/* The PC version lets every logical controller follow the device used last ("use all controllers"). While two play, each one has a device of its own: number = its place in the manager's list, where the
 * four logical ones come first and the machine's follow (keyboard and mouse, then the XInput pads in their order). */
static int tp_device(u32 u, u32 vt, int nth) { u32 m = ch_rd(u + 0x358), l = m ? ch_rd(m + 8) : 0; int n = ch_count(l); for (int i = 4; i < n; i++) { u32 v = ch_rd(ch_get(l, i)); if ((vt == mad2_tp.vk ? v == vt : v != mad2_tp.vk && v != mad2_tp.vu) && nth-- == 0) return i; } return -1; }
static void tp_own(int on) {
    static int had, all[2], num[2], act[2]; u32 u[2] = { mad2_tp.c1, mad2_tp.c2 }; if (!u[0] || !u[1] || rd32(u[0]) != mad2_tp.vu || rd32(u[1]) != mad2_tp.vu) { static int s; if (on && !s++) fprintf(stderr, "mad2-two: the controllers are of another kind (%08x %08x, %08x)\n", u[0] ? rd32(u[0]) : 0, u[1] ? rd32(u[1]) : 0, mad2_tp.vu); return; }
    if (!on) { if (had) for (int k = 0; k < 2; k++) { xrc_mem[u[k] + 0x35c] = (u8)all[k]; wr32(u[k] + 0x364, (u32)num[k]); wr32(u[k] + 0x360, (u32)act[k]); } had = 0; return; }
    if (!had) for (int k = 0; k < 2; k++) { all[k] = xrc_mem[u[k] + 0x35c]; num[k] = (int)rd32(u[k] + 0x364); act[k] = (int)rd32(u[k] + 0x360); }
    int d[2] = { tp_device(u[0], 0, 0), tp_device(u[1], 0, 1) }, kb = tp_device(u[0], mad2_tp.vk, 0); if (d[0] < 0 || d[1] < 0) { static int s; if (!s++) tp_say("no second controller in the game's list"); return; }
    if (kb >= 0 && mad2_tp_keys && !mad2_env_on("MAD2_KEYBOARD_PAD")) d[0] = kb;      /* the first one plays with keyboard and mouse */
    if (!had) fprintf(stderr, "mad2-two: devices %d and %d, keyboard %d\n", d[0], d[1], kb); had = 1;
    for (int k = 0; k < 2; k++) { xrc_mem[u[k] + 0x35c] = 0; wr32(u[k] + 0x364, (u32)d[k]); wr32(u[k] + 0x360, (u32)d[k]); }
}
static void tp_beside(const float *m, float *o) {      /* 2 m to the side of the first one, facing the same way */
    memcpy(o, m, 64); float x = m[0], z = m[2], l = sqrtf(x * x + z * z); if (l < .01f) { x = 1; z = 0; l = 1; } o[12] += x / l * 2; o[14] += z / l * 2; o[13] += .3f; }
static void tp_put(u32 a, const float *p) { u32 f = rd32(rd32(a) + 0x74); if (!translation_of(f)) return; memcpy(xrc_mem + mad2_tp.var, p, 12); CH_CALL(f, a, mad2_tp.var, 0); }
static void tp_origin(void) { if (mad2_tp.moved && ch_isactor(mad2_tp.t)) memcpy(xrc_mem + mad2_tp.t + CH_ORIGIN, mad2_tp.origin, 64); mad2_tp.moved = 0; }
static void tp_forget(int wait) { mad2_tp.t = 0; mad2_tp.moved = 0; mad2_tp.good = mad2_tp.gone = mad2_tp.off1 = 0; mad2_tp.wait = wait; mad2_tp_who = 0; }
static u32 tp_iconvar(void) {      /* the variable "Character Icon": it refers to a picture, so dl_var does not know it. Looked for once in a level */
    static u32 o, str; static unsigned loads = ~0u; if (loads == (unsigned)mad2_cv_loads) return o && t60_ok(o, 0x28) && rd32(o + 8) == str ? o : 0; loads = (unsigned)mad2_cv_loads; o = 0;
    static const char name[] = "Character Icon"; u32 top = g_heap_top; if (top <= 0x80001000u) return 0;
    for (u32 a = 0x80000000u; a + sizeof name < top; a++) { u8 *p = memmem(xrc_mem + a, top - a, name, sizeof name), *r; if (!p) break; a = (u32)(p - xrc_mem);
        for (u32 q = 0x80000008u; q + 0x24 < top && (r = memmem(xrc_mem + q, top - q, &a, 4)); q++) { q = (u32)(r - xrc_mem); if (!(q & 3) && !strncmp(ch_name(ch_rd(q - 8 + 0x24)), "UI_Head", 7)) { str = a; return o = q - 8; } } }
    return 0;
}
static void tp_first(u32 p1) {      /* what every character's script notes down about itself when it starts stays the first player's: the head beside the health, and who the next level (and the saved game) begins with */
    static u32 icon, index, who; u32 v = tp_iconvar(), x = dl_var("Stored Player Index");
    if (!mad2_tp.t || who != p1) { icon = v ? rd32(v + 0x24) : 0; index = x ? rd32(x + 0x24) : 0; who = p1; return; }
    if (v && rd32(v + 0x24) != icon && icon && t60_ok(icon, 0x20)) ch_assign(v + 0x24, icon);
    if (x && rd32(x + 0x24) != index) { if (mad2_tp.lg) fprintf(stderr, "mad2-two: stored player %d stays %d\n", (int)rd32(x + 0x24), (int)index); wr32(x + 0x24, index); }
}
static void tp_begin(u32 p1) {
    const char *s1 = ch_name(rd32(p1 + CH_SCRIPT)); u32 t = 0;
    for (int pass = 0; pass < 2 && !t; pass++) for (int i = 0; i < mad2_ch.n && !t; i++) { struct ch_one *o = &mad2_ch.c[i];
        if (o->kind != CH_PLAYER || o->a == p1 || !ch_isactor(o->a) || !strcmp(ch_name(rd32(o->a + CH_SCRIPT)), s1) || ch_in(mad2_tp.bad, mad2_tp.nbad, o->a)) continue;
        if (pass || !strcasecmp(o->name, mad2_tp.want)) t = o->a; }
    if (!t) { tp_say("nobody else to play in this level"); mad2_tp.wait = 180; return; }
    if (ch_state(t) < 3) ch_remove(t);
    ch_assign(t + CH_CTRL, mad2_tp.c2); mad2_tp.t = t; mad2_tp.frames = 120; mad2_tp.good = 0; mad2_tp_who = t;
    memcpy(mad2_tp.origin, xrc_mem + t + CH_ORIGIN, 64); mad2_tp.moved = 1; float m[16]; tp_beside((float *)(xrc_mem + p1 + CH_WORLD), m); memcpy(xrc_mem + t + CH_ORIGIN, m, 64);
    ch_start(t); tp_say("%s joins %s", ch_name(t), ch_name(p1));
}
static void tp_end(void) { u32 t = mad2_tp.t; tp_origin(); if (t && ch_isactor(t)) { if (ch_state(t) < 3) ch_remove(t); ch_assign(t + CH_CTRL, 0); } tp_forget(30); }
static void mad2_tp_service(XCtx *c) {      /* before every handleEvents of the main loop, behind mad2_ch_service */
    { static double off = -1; if (off < 0) { const char *e = getenv("MAD2_TWO_OFF"); off = e ? atof(e) : 1e9; } if (mad2_game_clock > off) { off = 1e9; mad2_tp.on = 0; } }      /* test */
    static int env; if (!env) { env = 1; const char *e = getenv("MAD2_TWO"); mad2_tp.lg = getenv("MAD2_TWO_LOG") != 0; if (getenv("MAD2_TWO_PADS")) mad2_tp_pads = atoi(getenv("MAD2_TWO_PADS")); if (getenv("MAD2_TWO_LEASH")) mad2_tp.leash = (float)atof(getenv("MAD2_TWO_LEASH")); if (e && *e && *e != '0') { snprintf(mad2_tp.want, sizeof mad2_tp.want, "%s", e); mad2_tp.on = 1; } }
    { static double at = -1; static char who[48]; if (at < 0) { at = 1e9; const char *e = getenv("MAD2_TWO_TAKE"); if (e) sscanf(e, "%lf:%47s", &at, who); } if (mad2_game_clock > at) { at = 1e9; for (int i = 0; i < mad2_ch.n; i++) if (!strcasecmp(mad2_ch.c[i].name, who)) { mad2_ch.req_a = mad2_ch.c[i].a; mad2_ch.req = CHR_ACTOR; } } }      /* test: MAD2_TWO_TAKE=SEC:NAME, the first player becomes that one */
    if (!mad2_tp.on && !mad2_tp.t && !mad2_tp.mapped && !mad2_tp_index) return;
    mad2_ch.used = 1; if (!mad2_ch.ready || !mad2_place_mgr) return;
    ch_sp = (c->esp - 0x800) & ~15u;
    if (mad2_tp.loads != (unsigned)mad2_cv_loads || mad2_tp.mgr != mad2_place_mgr) { mad2_tp.loads = (unsigned)mad2_cv_loads; mad2_tp.mgr = mad2_place_mgr; tp_forget(90); mad2_tp.nbad = 0; mad2_tp.last1 = 0; mad2_tp.msg[0] = 0; mad2_tp_index = 0; if (mad2_tp.c1) tp_own(0); return; }      /* another level: nothing of the old one may be touched */
    static u32 seen; if (seen == t60_ticks) return; seen = t60_ticks;
    if (!mad2_tp.var) { const char *S = "ScriptInfoLib.dll"; mad2_tp.f1 = mad2_oob_export(S, "?getController1ToVariant@ScriptController@TFBScriptInfo@Gap@@ABEPBVigMetaObject@Core@3@AAVScriptVariant@23@@Z"); mad2_tp.f2 = mad2_oob_export(S, "?getController2ToVariant@ScriptController@TFBScriptInfo@Gap@@ABEPBVigMetaObject@Core@3@AAVScriptVariant@23@@Z");
        mad2_tp.vk = mad2_oob_export("igDisplay.dll", "??_7igWin32KeyboardMouseController@Display@Gap@@6B@"); mad2_tp.vu = mad2_oob_export("igDisplay.dll", "??_7igWin32UnifiedController@Display@Gap@@6B@");
        if (!mad2_tp.f1 || !mad2_tp.f2 || !(mad2_tp.var = guest_try_alloc(32))) { mad2_tp.on = 0; tp_say("not available with this version of the game"); return; } }
    if (!mad2_tp.on) { if (mad2_tp.t) { tp_end(); tp_say("the second player has left"); } tp_own(0); if (mad2_tp.mapped) { wr32(TP_MAPPING + 4, (u32)mad2_tp.oldmap); mad2_tp.mapped = 0; } mad2_tp_index = 0; return; }
    { s32 m = (s32)rd32(TP_MAPPING + 4); if (m < 0 || m > 3 || m == (s32)rd32(TP_MAPPING)) { if (!mad2_tp.mapped) { mad2_tp.oldmap = m; mad2_tp.mapped = 1; } wr32(TP_MAPPING + 4, rd32(TP_MAPPING) == 1 ? 0 : 1); } }
    mad2_tp.c1 = tp_controller(mad2_tp.f1); mad2_tp.c2 = tp_controller(mad2_tp.f2);
    static int told; if (!told) { told = 1; fprintf(stderr, "mad2-two: numbers %d %d %d %d, controllers %08x %08x\n", (int)rd32(TP_MAPPING), (int)rd32(TP_MAPPING + 4), (int)rd32(TP_MAPPING + 8), (int)rd32(TP_MAPPING + 12), mad2_tp.c1, mad2_tp.c2); }
    if (!mad2_tp.c2 || mad2_tp.c2 == mad2_tp.c1) { static int s; if (!s++) tp_say("the game has no second controller"); return; }
    { int split = mad2_tp.t && !mad2_tp.moved && mad2_in_play(); static int was; if (split != was && mad2_tp.lg) fprintf(stderr, "mad2-two: controls %s\n", split ? "apart" : "together"); was = split; mad2_tp_index = split; tp_own(split); }      /* menus, scenes and levels without a second one belong to whichever device is used */
    u32 t = mad2_tp.t, p1 = ch_player(); if (t && !ch_isactor(t)) { tp_forget(60); t = 0; }
    static int beat; if (mad2_tp.lg && ++beat % 60 == 0) { float *a = p1 ? ob_at(p1) : 0, *b = t ? ob_at(t) : 0; fprintf(stderr, "mad2-two: one %s %.2f %.2f %.2f c%d | two %s state %d %.2f %.2f %.2f c%d\n", p1 ? ch_name(p1) : "-", a ? a[0] : 0, a ? a[1] : 0, a ? a[2] : 0, p1 ? rd32(p1 + CH_CTRL) == mad2_tp.c1 ? 1 : rd32(p1 + CH_CTRL) == mad2_tp.c2 ? 2 : 0 : -1,
        t ? ch_name(t) : "-", t ? ch_state(t) : -1, b ? b[0] : 0, b ? b[1] : 0, b ? b[2] : 0, t ? rd32(t + CH_CTRL) == mad2_tp.c1 ? 1 : rd32(t + CH_CTRL) == mad2_tp.c2 ? 2 : 0 : -1); }
    if (p1) tp_first(p1);
    if (!t) { if (mad2_tp.wait > 0) mad2_tp.wait--; else if (p1 && !ch_p.t && ch_state(p1) == 0 && rd32(p1 + CH_BODY) && mad2_in_play()) tp_begin(p1); return; }
    int st = ch_state(t);
    if (mad2_tp.again) { mad2_tp.again = 0; if (mad2_tp.want[0] && strcasecmp(mad2_tp.want, ch_name(t))) { tp_end(); return; } }      /* another one is wanted */
    /* The totem takes the first one away while its menu is open: nothing to do then. Only when this very character was started anew (taken away and back, another body, another place, controller 1) it is the first player's from now on, and somebody else joins. */
    static u32 body; static float at[3]; static int taken; float *now = ob_at(t); int fresh = body && st < 2 && ((rd32(t + CH_BODY) && rd32(t + CH_BODY) != body) || fabsf(now[0] - at[0]) + fabsf(now[1] - at[1]) + fabsf(now[2] - at[2]) > 4 || rd32(t + CH_CTRL) == mad2_tp.c1);
    static int steady; if (mad2_tp.moved) { taken = steady = 0; body = 0; } else if ((fresh || st >= 2) && !taken) { taken = 1; if (mad2_tp.lg) fprintf(stderr, "mad2-two: %s started anew? first %s, state %d\n", ch_name(t), p1 ? ch_name(p1) : "-", st); }
    steady = p1 ? steady + 1 : 0;      /* in between somebody may be "the player" for a moment */
    if (!p1) { if (taken && st < 2 && ++mad2_tp.off1 >= 8) { taken = 0; body = 0; ch_assign(t + CH_CTRL, mad2_tp.c1); tp_say("%s is the first player now", ch_name(t)); tp_forget(90); return; } if (!taken) memcpy(at, now, 12); if (st < 2) return; }
    else if (steady > 30 && !mad2_tp.moved) { taken = 0; body = st < 2 ? rd32(t + CH_BODY) : 0; memcpy(at, now, 12); }
    else if (!taken) memcpy(at, now, 12);
    mad2_tp.off1 = 0;
    if (rd32(t + CH_CTRL) == mad2_tp.c1) ch_assign(t + CH_CTRL, mad2_tp.c2);
    if (mad2_tp.moved) {      /* starting: alive with a body for ten ticks */
        mad2_tp.good = st == 0 && rd32(t + CH_BODY) ? mad2_tp.good + 1 : 0; if (mad2_tp.good >= 10) { tp_origin(); tp_say("%s plays", ch_name(t)); return; }
        if (--mad2_tp.frames <= 0) { tp_say("%s did not come alive", ch_name(t)); ch_put(mad2_tp.bad, &mad2_tp.nbad, t); tp_end(); } return; }
    if (st >= 2) { if (++mad2_tp.gone > 30) { tp_say("%s was taken away", ch_name(t)); ch_assign(t + CH_CTRL, 0); tp_forget(60); } return; }
    mad2_tp.gone = 0;
    if (p1 && ch_state(p1) == 0 && mad2_in_play()) { float *a = ob_at(p1), *b = ob_at(t), x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; static int far; int want = mad2_tp.call; mad2_tp.call = 0;
        far = mad2_tp.leash > 0 && x * x + y * y + z * z > mad2_tp.leash * mad2_tp.leash ? far + 1 : 0;
        if (want || far > 45) { float m[16]; tp_beside((float *)(xrc_mem + p1 + CH_WORLD), m); tp_put(t, m + 12); far = 0; if (mad2_tp.lg) fprintf(stderr, "mad2-two: %s put next to %s\n", ch_name(t), ch_name(p1)); } }
}
#endif
