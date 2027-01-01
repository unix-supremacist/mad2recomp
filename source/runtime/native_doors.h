/* What the randomizer (mods/randomizer.lua) needs of the game.
 *
 * Doors: every script asks for another level by letting the variable "Change Level" refer to one of global.bld's "filename_..." strings; PauseController.ai sees that and does all the rest (loading picture, coins of the
 * level, "loaded level" for Restart, "Last Loaded Level" for Continue, autosave) from what the variable refers to THEN. So the request is changed right after the step that made it (ScriptInfoLib.doors.edit), and
 * everything after it is right by itself: no file is exchanged. Lua: modloader.on("level_request", fn(to, from, script, actor)), a level's name as the answer changes the request.
 * "level_start"(level): the placements of a new level are there, and no script of it has run yet (they are all asleep): the moment for variables the level reads at its start, and for objects.shuffle.
 * "save_new"(slot): the title is writing the empty save_gameN of a new game; "save_write"(slot): the game saves into it (both come with the next picture).
 * vars.get(name) / vars.set(name, number): the whole-number variables of the scripts (global.bld's and those the level has itself).
 * objects.remove(name): takes an object out, like the step Remove.
 * objects.shuffle(seed, { "Generic_Coin.ai", ... }): objects trade places (their places of origin: position and turn), each with those of the same script, or of the same list:
 * { { "Generic_Coin.ai", "MonkeyPickup.ai" } }. Who gets which place depends on the seed and the level file alone, not on what
 * was collected already: at "level_start" everything is still there. Names and numbers stay, and by those the game saves what was collected. */
#ifndef NATIVE_DOORS_H
#define NATIVE_DOORS_H
#define DL_MYSELF 0x4a0a2578u      /* ScriptInfoLib's Placement::_myself: a ScriptReference to whoever's script is running */
static void mad2_rh_note_level(const char *level);      /* native_romhack.h */
static int mad2_rh_is_extra_actor(u32 a);      /* native_romhack.h */
u32 mad2_door_var;      /* where the variable "Change Level" keeps what it refers to (ScriptInfoLib.doors.edit) */
static struct { u32 cl, cls, ll, lls; } dl;
static struct { char name[48]; u32 o, s; int looked; unsigned loads; } dl_v[64]; static int dl_vn;
static void dl_text(u32 info, char *o, size_t n) {      /* the text of a StringInfo (+0x20, UTF-16) */
    size_t i = 0; u32 t = info && t60_ok(info, 0x34) ? rd32(info + 0x20) : 0; if (t && t60_ok(t, 2)) for (; i + 1 < n && t60_ok(t + 2 * i, 2) && rd16(t + 2 * i); i++) o[i] = (char)rd16(t + 2 * i); o[i] = 0; }
static u32 dl_find(const char *name, u32 *strp) {      /* a ValueInfo; levels have figures and pictures of the same name */
    static u32 vt; if (!vt) { u32 q, o = mad2_cv_find("Minigame Launch Mode", 0xffff, &q); if (!o) return 0; vt = rd32(o); }
    size_t n = strlen(name) + 1; u32 top = g_heap_top; if (top <= 0x80001000u) return 0;
    for (u32 a = 0x80000000u; a + n < top; a++) {
        u8 *p = memmem(xrc_mem + a, top - a, name, n), *r; if (!p) break; a = (u32)(p - xrc_mem);
        for (u32 q = 0x80000008u; q + 0x24 < top && (r = memmem(xrc_mem + q, top - q, &a, 4)); q++) { q = (u32)(r - xrc_mem); if (!(q & 3) && rd32(q - 8) == vt) { *strp = a; return q - 8; } }
    }
    return 0;
}
static u32 dl_var(const char *name) {      /* found once, then only checked; what is not there is looked for again in the next level */
    int i = 0; while (i < dl_vn && strcmp(dl_v[i].name, name)) i++;
    if (i == dl_vn) { if (dl_vn >= 64 || strlen(name) >= sizeof dl_v[0].name) return 0; snprintf(dl_v[dl_vn++].name, sizeof dl_v[0].name, "%s", name); }
    if (dl_v[i].o && t60_ok(dl_v[i].o, 0x28) && rd32(dl_v[i].o + 8) == dl_v[i].s) return dl_v[i].o;
    if (dl_v[i].looked && dl_v[i].loads == (unsigned)mad2_cv_loads) return 0;
    dl_v[i].looked = 1; dl_v[i].loads = (unsigned)mad2_cv_loads; dl_v[i].o = dl_find(name, &dl_v[i].s); return dl_v[i].o;
}
static int lua_vars_get(lua_State *L) { u32 o = dl_var(luaL_checkstring(L, 1)); if (o) lua_pushinteger(L, (s32)rd32(o + 0x24)); else lua_pushnil(L); return 1; }
static int lua_vars_set(lua_State *L) { u32 o = dl_var(luaL_checkstring(L, 1)); s32 v = (s32)luaL_checkinteger(L, 2); if (o) wr32(o + 0x24, (u32)v); lua_pushboolean(L, o != 0); return 1; }

/* ask the mods: the last answer that is a text counts */
static int dl_ask(const char *event, const char *const *arg, int n, char *out, size_t on) {
    lua_State *L = g_lua.L; if (!L || g_lua.emit_depth >= MAD2_LUA_EMIT_MAX_DEPTH) return 0;
    Mad2LuaSubSnap snap[MAD2_LUA_MAX_EVENT_SUBS]; int subs = mad2_lua_snap_subs(event, snap, MAD2_LUA_MAX_EVENT_SUBS), got = 0; g_lua.emit_depth++;
    for (int k = 0; k < subs; k++) {
        if (!mad2_lua_sub_alive(snap[k].handle) || !mad2_lua_sub_owner_active(snap[k].mod_index)) continue;
        int top = lua_gettop(L), prev = g_lua.current_mod_index; g_lua.current_mod_index = snap[k].mod_index; lua_rawgeti(L, LUA_REGISTRYINDEX, snap[k].fn_ref); for (int i = 0; i < n; i++) lua_pushstring(L, arg[i]);
        if (lua_pcall(L, n, 1, 0) != LUA_OK) mad2_lua_event_error(L, snap[k].mod_index, event); else if (out && lua_type(L, -1) == LUA_TSTRING) { snprintf(out, on, "%s", lua_tostring(L, -1)); got = 1; }
        lua_settop(L, top); g_lua.current_mod_index = prev;
    }
    g_lua.emit_depth--; return got;
}
static int dl_again;      /* > 0: the level starts again as soon as the game has saved, no mod is asked (it is the level they chose) */
static void dl_again_step(void) {
    if (!dl_again || !dl.ll || !mad2_door_var) return; u32 sr = dl_var("Savegame Request"), l = rd32(dl.ll + 0x24); if (!l) { dl_again = 0; return; }
    if (sr && rd32(sr + 0x24) && ++dl_again < 240) return; dl_again = 0; wr32(l + 4, rd32(l + 4) + 1); wr32(mad2_door_var, l);
}
static void dl_request(u32 to, int by) {      /* "Change Level" refers to `to` now; by: a script did it, the one that runs */
    char t[64], f[64], scr[96] = "", act[96] = "", n[64] = ""; dl_text(to, t, sizeof t); dl_text(dl.ll ? rd32(dl.ll + 0x24) : 0, f, sizeof f);
    u32 r = by ? rd32(DL_MYSELF) : 0, who = r && t60_ok(r, 0x28) ? rd32(r + 0x24) : 0; if (who && t60_ok(who, 0x110)) { snprintf(act, sizeof act, "%s", ch_name(who)); snprintf(scr, sizeof scr, "%s", ch_base(ch_name(rd32(who + CH_SCRIPT)))); }
    if (by && !strcasecmp(scr, "VideoOptions_PC.ai") && !strcasecmp(t, "title") && f[0] && strncasecmp(f, "title", 5)) {      /* another quality: the original goes to the title for it. Here the level starts again. (The demo goes to its own title, which leads back into the level.) */
        u32 sr = dl_var("Savegame Request"); wr32(mad2_door_var, 0); wr32(to + 4, rd32(to + 4) - 1); if (sr) wr32(sr + 0x24, 1); dl_again = 1; fprintf(stderr, "mad2-doors: other video options, %s starts again\n", f); return;
    }
    const char *arg[4] = { t, f, scr, act }; int got = dl_ask("level_request", arg, 4, n, sizeof n);
    if (got && strcasecmp(n, t)) {
        u32 s = mad2_filename_of(n); if (!s) { fprintf(stderr, "mad2-doors: no level \"%s\"\n", n); got = 0; }
        else { wr32(s + 4, rd32(s + 4) + 1); wr32(mad2_door_var, s); wr32(to + 4, rd32(to + 4) - 1); }      /* +4: references */
    }
    fprintf(stderr, "mad2-doors: %s (%s) in %s asks for %s%s%s\n", act, scr, f, t, got && strcasecmp(n, t) ? " -> " : "", got && strcasecmp(n, t) ? n : "");
}

void mad2_door_set(u32 to) { dl_request(to, 1); }      /* ScriptInfoLib.doors.edit */

/* The recomp menu's Game quality setting: like the game's own VideoOptions_PC.ai, save and start the running level again so the
 * shaders are linked for the new quality. On the title (or before a level is loaded) nothing restarts; the next level uses it. */
static int mad2_door_restart_level(void) {
    if (!mad2_door_var || !dl.ll) return 0;
    u32 l = rd32(dl.ll + 0x24); if (!l) return 0;
    char n[64] = "", t[64] = ""; dl_text(l, n, sizeof n);
    if (!n[0] || !strncasecmp(n, "title", 5)) return 0;
    u32 cur = rd32(mad2_door_var);
    if (cur) { dl_text(cur, t, sizeof t); fprintf(stderr, "mad2-doors: level change to %s pending, quality waits\n", t[0] ? t : "?"); return 0; }
    u32 sr = dl_var("Savegame Request");
    if (sr) wr32(sr + 0x24, 1); dl_again = 1;
    fprintf(stderr, "mad2-doors: quality changed, %s starts again\n", n);
    return 1;
}

#define DL_MAXO 2048
static struct dl_ob { u32 a; char script[48], name[64]; float o[16]; int group, stands; u32 way; } *dl_ob; static u32 dl_wayat;      /* where an ActorInfo has its list of waypoints */ static int dl_on; static char dl_want[24][48]; static int dl_wg[24], dl_wn;
static void dl_gather(u32 a) {
    if (!ch_isactor(a) || mad2_rh_is_extra_actor(a) || dl_on >= DL_MAXO) return; const char *s = ch_base(ch_name(ch_rd(a + CH_SCRIPT))); int k = 0; while (k < dl_wn && strcasecmp(s, dl_want[k]) && dl_want[k][0] != '*') k++; if (k == dl_wn) return;
    for (int i = 0; i < dl_on; i++) if (dl_ob[i].a == a) return;
    struct dl_ob *o = &dl_ob[dl_on++]; o->a = a; o->group = dl_wg[k]; snprintf(o->script, sizeof o->script, "%s", s); snprintf(o->name, sizeof o->name, "%s", ch_name(a)); memcpy(o->o, xrc_mem + a + CH_ORIGIN, 64); o->stands = strcasecmp(s, "Generic_Coin.ai") != 0;
}
static void dl_ways(void) {      /* the waypoints belong to the place: a patrol stays one, whoever walks it */
    u32 vt = mad2_oob_export("ActorInfoLib.dll", "??_7ActorWaypointList@TFBActorInfo@Gap@@6B@"); for (int i = 0; vt && !dl_wayat && i < dl_on; i++) for (u32 k = 0x100; k < 0x1c0; k += 4) { u32 v = rd32(dl_ob[i].a + k); if (v && t60_ok(v, 4) && rd32(v) == vt) { dl_wayat = k; break; } }
    for (int i = 0; i < dl_on; i++) dl_ob[i].way = dl_wayat ? rd32(dl_ob[i].a + dl_wayat) : 0; }
static int dl_order(const void *x, const void *y) { const struct dl_ob *a = x, *b = y; int d = a->group - b->group; if (!d) d = strcasecmp(a->script, b->script); if (!d) d = strcmp(a->name, b->name); if (!d) d = memcmp(a->o + 12, b->o + 12, 12); return d ? d : a->a < b->a ? -1 : a->a > b->a; }
/* Which of them take part. Activation range 0: a script wakes it (a crocodile's coins, the monkeys of a part of the level that is not reached yet), and it has to be where that script expects it. The tilt of a monkey's place says
 * what it does: 1 degree it stands there, 2 it dives, 3 it walks to its waypoint. What lies far outside is not for the player. */
static int dl_moves(int i) {
    struct dl_ob *o = &dl_ob[i]; if (!(*(float *)(xrc_mem + o->a + 0x128) > 0) || (o->o[5] < .99966f && !strcasecmp(o->script, "MonkeyPickup.ai"))) return 0; float d = 1e9f;
    for (int k = 0; k < dl_on; k++) if (k != i && dl_ob[k].group == o->group) { float x = o->o[12] - dl_ob[k].o[12], y = o->o[13] - dl_ob[k].o[13], z = o->o[14] - dl_ob[k].o[14], e = x * x + y * y + z * z; if (e < d) d = e; } return d < 300 * 300.f; }
static int dl_deep(int i) { return !dl_ob[i].stands && (strstr(dl_ob[i].name, "water") || strstr(dl_ob[i].name, "Water")); }
static void dl_put(int i, int p, float *m) {      /* i's matrix at the place of p */
    struct dl_ob *o = &dl_ob[i], *q = &dl_ob[p]; if (o->stands == q->stands) { memcpy(m, q->o, 64); return; } memcpy(m, o->o, 64); memcpy(m + 12, q->o + 12, 12); if (!o->stands) { m[13] += .6f; return; }
    float a[3] = { m[12], m[13] + .3f, m[14] }, b[3] = { m[12], m[13] - 4, m[14] }, n[3], t = m1_ray(a, b, n); if (t < 1) m[13] = a[1] + (b[1] - a[1]) * t; }
static int lua_objects_shuffle(lua_State *L) {
    u32 x = (u32)luaL_checkinteger(L, 1) * 2654435761u + 1; luaL_checktype(L, 2, LUA_TTABLE); dl_wn = 0; int moved = 0, lg = getenv("MAD2_OBJECT_LOG") != NULL;
    for (int i = 1, n = (int)lua_rawlen(L, 2); i <= n; i++) {
        lua_rawgeti(L, 2, i); int sub = lua_istable(L, -1);
        for (int k = 1, m = sub ? (int)lua_rawlen(L, -1) : 1; k <= m && dl_wn < 24; k++) { if (sub) lua_rawgeti(L, -1, k); if (lua_isstring(L, -1)) { snprintf(dl_want[dl_wn], sizeof dl_want[0], "%s", lua_tostring(L, -1)); dl_wg[dl_wn++] = i; } if (sub) lua_pop(L, 1); }
        lua_pop(L, 1); }
    if (!dl_ob && !(dl_ob = malloc(DL_MAXO * sizeof *dl_ob))) return luaL_error(L, "no memory"); ch_init(); dl_on = 0; if (mad2_ch.ready && dl_wn) ch_walk(dl_gather);
    dl_ways(); qsort(dl_ob, dl_on, sizeof *dl_ob, dl_order); int all = 0;
    for (int i = 0, e; i < dl_on; i = e) {
        for (e = i + 1; e < dl_on && dl_ob[e].group == dl_ob[i].group; e++) { }
        static int who[DL_MAXO], to[DL_MAXO]; int n = 0;
        for (int k = i; k < e; k++) { int in = dl_moves(k); if (in) who[n++] = k;
            if (lg) fprintf(stderr, "mad2-objects: %s %s id %d state %d at %.1f %.1f %.1f range %.0f/%.0f tilt %.2f %s\n", dl_ob[k].script, dl_ob[k].name, (int)rd32(dl_ob[k].a + 0xe4), ch_state(dl_ob[k].a), dl_ob[k].o[12], dl_ob[k].o[13], dl_ob[k].o[14], *(float *)(xrc_mem + dl_ob[k].a + 0x128), *(float *)(xrc_mem + dl_ob[k].a + 0x12c), acosf(fminf(1, dl_ob[k].o[5])) * 57.29578f, in ? "" : "stays"); }
        for (int k = 0; k < n; k++) to[k] = who[k];
        #define DL_RND(m) (x = x * 1664525u + 1013904223u, (int)((x >> 8) % (unsigned)(m)))
        for (int k = n - 1; k > 0; k--) { int j = DL_RND(k + 1), t = to[k]; to[k] = to[j]; to[j] = t; }
        for (int k = 0; k < n; k++) if (dl_ob[who[k]].stands && dl_deep(to[k])) for (int g = 0; g < n; g++) if (!dl_ob[who[g]].stands && !dl_deep(to[g])) { int t = to[k]; to[k] = to[g]; to[g] = t; break; }      /* nobody who walks in the water */
        for (int k = 0; k < n; k++) if (to[k] != who[k]) { float m[16]; dl_put(who[k], to[k], m); memcpy(xrc_mem + dl_ob[who[k]].a + CH_ORIGIN, m, 64); memcpy(xrc_mem + dl_ob[who[k]].a + CH_WORLD, m, 64); if (dl_wayat) wr32(dl_ob[who[k]].a + dl_wayat, dl_ob[to[k]].way); moved++;
            if (lg) fprintf(stderr, "mad2-objects: now %s at %.2f,%.2f,%.2f (place of %s, %.2f)\n", dl_ob[who[k]].name, m[12], m[13], m[14], dl_ob[to[k]].name, m[13] - dl_ob[to[k]].o[13]); }
        all += n;
    }
    fprintf(stderr, "mad2-objects: %d of %d changed places, %d stay, waypoints at +%x\n", moved, all, dl_on - all, dl_wayat); lua_pushinteger(L, moved); return 1;
}
static char dl_rm[64]; static u32 dl_rma; static void dl_named(u32 a) { if (!dl_rma && ch_isactor(a) && !strcmp(ch_name(a), dl_rm)) dl_rma = a; }
static int lua_objects_remove(lua_State *L) { snprintf(dl_rm, sizeof dl_rm, "%s", luaL_checkstring(L, 1)); return 0; }      /* what the step Remove does, before the next step of the game */
static void mad2_door_service(XCtx *c) {      /* before every handleEvents of the main loop */
    dl_again_step();
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_OBJECT_LOG") != NULL;
    if (lg) for (int i = 0; i < dl_on; i++) if (dl_ob[i].a && t60_ok(dl_ob[i].a, 0x170) && ch_isactor(dl_ob[i].a)) {      /* a test: which of them are gone, and when */
        int st = ch_state(dl_ob[i].a), id = (int)rd32(dl_ob[i].a + 0xe4); if (st == 3 || id == 1000) { fprintf(stderr, "mad2-objects: gone %s %s state %d id %d\n", dl_ob[i].script, dl_ob[i].name, st, id); dl_ob[i].a = 0; } }
    if (!dl_rm[0]) return; dl_rma = 0; ch_init(); if (mad2_ch.ready) ch_walk(dl_named); if (dl_rma && ch_state(dl_rma) != 3) { ch_sp = (c->esp - 0x800) & ~15u; ch_remove(dl_rma); }
    fprintf(stderr, "mad2-doors: %s %s\n", dl_rm, dl_rma ? "removed" : "is not there"); dl_rm[0] = 0; }
static int lua_ml_save_slot(lua_State *L) { lua_pushinteger(L, mad2_cv_open_slot); return 1; }      /* the save_gameN that was opened last, -1 = none yet */
static int lua_ml_change_level(lua_State *L) {      /* like a script would, but no mod is asked; with true as the second argument "level_request" is sent as well */
    const char *n = luaL_checkstring(L, 1); int ok = mad2_change_level(n); u32 s = ok && lua_toboolean(L, 2) && mad2_door_var ? rd32(mad2_door_var) : 0; if (s) dl_request(s, 0); lua_pushboolean(L, ok); return 1; }
static const luaL_Reg mad2_lua_vars_funcs[] = { { "get", lua_vars_get }, { "set", lua_vars_set }, { NULL, NULL } };
static const luaL_Reg mad2_lua_objects_funcs[] = { { "shuffle", lua_objects_shuffle }, { "remove", lua_objects_remove }, { NULL, NULL } };

static void mad2_lua_doors_open(lua_State *L) { luaL_newlib(L, mad2_lua_vars_funcs); lua_setfield(L, -2, "vars"); luaL_newlib(L, mad2_lua_objects_funcs); lua_setfield(L, -2, "objects"); lua_pushcfunction(L, lua_ml_save_slot); lua_setfield(L, -2, "save_slot"); lua_pushcfunction(L, lua_ml_change_level); lua_setfield(L, -2, "change_level"); }

static int dl_asleep; static void dl_count(u32 a) { if (ch_isactor(a) && ch_state(a) == 2) dl_asleep++; }
static void mad2_door_place(XCtx *c, u32 mgr) {      /* the engine is about to go through the placements */
    /* A level's file is opened some forty passes before its placements are in the list. From the request on (or from the program's start) the sleeping ones are counted: the pass at which there are
     * more of them than at the one before, with a new file open, is the first one of the new level. */
    static int watch = 1, before = 0x7fffffff; static unsigned loads; (void)c; (void)mgr;
    if (mad2_door_var && t60_ok(mad2_door_var, 4) && rd32(mad2_door_var) && !watch) { watch = 1; before = 0x7fffffff; loads = (unsigned)mad2_cv_loads; }
    if (!watch) return; ch_init(); if (!mad2_ch.ready) return;
    ch_sp = (c->esp - 0x800) & ~15u;      /* ch_isactor may need a guest call for a non-actor object in the list */
    dl_asleep = 0; ch_walk(dl_count); int more = dl_asleep > before; before = dl_asleep; if (!more || !mad2_level_file[0] || loads == (unsigned)mad2_cv_loads) return;
    watch = 0; loads = (unsigned)mad2_cv_loads;
    if (!dl.cl || !t60_ok(dl.cl, 0x28) || rd32(dl.cl + 8) != dl.cls) dl.cl = mad2_cv_find("Change Level", -1, &dl.cls); if (!dl.ll || !t60_ok(dl.ll, 0x28) || rd32(dl.ll + 8) != dl.lls) dl.ll = mad2_cv_find("loaded level", -1, &dl.lls);
    mad2_door_var = dl.cl ? dl.cl + 0x24 : 0; char n[64] = ""; if (dl.ll) dl_text(rd32(dl.ll + 0x24), n, sizeof n); const char *arg[1] = { n[0] && strncasecmp(mad2_level_file, "title", 5) ? n : mad2_level_file };
    fprintf(stderr, "mad2-doors: %s begins (%d objects asleep)\n", arg[0], dl_asleep); mad2_load_trace("begins %s", arg[0]); mad2_rh_note_level(arg[0]); dl_ask("level_start", arg, 1, NULL, 0);
}
#endif
