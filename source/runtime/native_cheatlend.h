/* Cheats for a while: switched on or off only while the level is really being played, for a mod (Chaos Mode: "Cheat Shuffle"). The player's own state is put back for menus, pauses, scenes and loading, and before the
 * game saves: SaveGameManager_PC.ai lets several steps go by between "Savegame Request" and the file. The profile's file of the recomp's cheats never sees them (mad2_cv_lent). So nothing is unlocked for good, also when
 * the game ends in the middle. Lua: cheatvars.lend{ Cheat_CoinMagnet = true, ... }, cheatvars.lend() gives all back, cheatvars.state(name). Works for the game's own cheats too (DF_..., Cheat_GiantMangoes ...). */
#ifndef NATIVE_CHEATLEND_H
#define NATIVE_CHEATLEND_H
#define CL_MAX 48
static struct { char name[64]; int cv; volatile u32 o, s; volatile int want; int on; u32 orig, now; } cl[CL_MAX];      /* want: -1 = the player's own */
static volatile int cl_n; static volatile int cl_busy; static pthread_mutex_t cl_mu = PTHREAD_MUTEX_INITIALIZER; static char cl_who[64];
static int cl_ok(int i) { u32 o = cl[i].cv >= 0 ? mad2_cv[cl[i].cv].obj : cl[i].o, s = cl[i].cv >= 0 ? mad2_cv[cl[i].cv].strp : cl[i].s; return o && t60_ok(o, 0x28) && rd32(o + 8) == s; }
static u32 cl_at(int i) { return (cl[i].cv >= 0 ? mad2_cv[cl[i].cv].obj : cl[i].o) + 0x24; }
static int cl_slot(const char *name) {
    for (int i = 0; i < cl_n; i++) if (!strcmp(cl[i].name, name)) return i;
    pthread_mutex_lock(&cl_mu); for (int i = 0; i < cl_n; i++) if (!strcmp(cl[i].name, name)) { pthread_mutex_unlock(&cl_mu); return i; }
    if (cl_n >= CL_MAX) { pthread_mutex_unlock(&cl_mu); return -1; }
    int i = cl_n; snprintf(cl[i].name, sizeof cl[i].name, "%s", name); cl[i].cv = -1; cl[i].want = -1; cl[i].on = 0; cl[i].o = 0;
    for (int k = 0; k < CV_MAP; k++) if (!strcmp(mad2_cv[k].name, name)) cl[i].cv = k;
    __sync_synchronize(); cl_n = i + 1; pthread_mutex_unlock(&cl_mu); return i;
}
static void *cl_search(void *x) {      /* the game's own variables: looked for beside the game */
    (void)x; for (int i = 0; i < cl_n; i++) if (cl[i].cv < 0 && !cl_ok(i)) { u32 s = 0, o = mad2_cv_find(cl[i].name, 2, &s); if (o) { cl[i].s = s; __sync_synchronize(); cl[i].o = o; } }
    cl_busy = 0; return NULL;
}
static void mad2_cl_service(void) {      /* before every handleEvents of the main loop */
    if (!cl_n) return;
    static unsigned tick; tick++; int ask = cl_slot("Savegame Request"), lost = 0; for (int i = 0; i < cl_n; i++) lost |= cl[i].cv < 0 && !cl_ok(i);
    if (lost && !cl_busy && tick % 120 == 1) { cl_busy = 1; pthread_t t; if (pthread_create(&t, NULL, cl_search, NULL)) cl_busy = 0; else pthread_detach(t); }
    if (tick % 30 == 0) { u32 p = ch_player(); snprintf(cl_who, sizeof cl_who, "%s", p && t60_ok(p, 0x170) ? ch_name(p) : ""); }
    int play = ask >= 0 && cl_ok(ask) && !rd32(cl_at(ask)) && mad2_in_play();
    for (int i = 0; i < cl_n; i++) {
        if (i == ask) continue;
        if (!cl_ok(i)) { cl[i].on = 0; if (cl[i].cv >= 0) mad2_cv_lent[cl[i].cv] = 0; continue; }
        u32 at = cl_at(i), v = rd32(at); int want = play ? cl[i].want : -1;
        if (cl[i].on && (want < 0 || cl[i].now != (want ? 2u : cl[i].orig ? 1u : 0u))) {
            if (v == cl[i].now) wr32(at, cl[i].orig);      /* (else somebody else has set it meanwhile) */
            __sync_synchronize(); cl[i].on = 0; if (cl[i].cv >= 0) mad2_cv_lent[cl[i].cv] = 0; v = rd32(at);
            if (getenv("MAD2_CL_LOG")) fprintf(stderr, "mad2-cheats: %s given back, %u again\n", cl[i].name, v);
        }
        if (cl[i].on || want < 0 || v > 2) continue;
        cl[i].orig = v; cl[i].now = want ? 2 : v ? 1 : 0; if (cl[i].cv >= 0) mad2_cv_lent[cl[i].cv] = 1; __sync_synchronize(); wr32(at, cl[i].now); cl[i].on = 1;
        if (getenv("MAD2_CL_LOG")) fprintf(stderr, "mad2-cheats: %s lent, %u instead of %u\n", cl[i].name, cl[i].now, v);
    }
}
static int lua_cheatvars_lend(lua_State *L) {
    int n = 0; if (lua_gettop(L) >= 1 && !lua_isnil(L, 1)) luaL_checktype(L, 1, LUA_TTABLE);
    for (int i = 0; i < cl_n; i++) cl[i].want = -1;
    if (lua_istable(L, 1)) for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) if (lua_type(L, -2) == LUA_TSTRING) { int i = cl_slot(lua_tostring(L, -2)); if (i >= 0) { cl[i].want = lua_toboolean(L, -1); n++; } }
    lua_pushinteger(L, n); return 1;
}
static int lua_cheatvars_state(lua_State *L) {      /* the player's own state: 0 locked, 1 off, 2 on; nil = not found (yet) */
    int i = cl_slot(luaL_checkstring(L, 1)); if (i < 0 || !cl_ok(i)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, cl[i].on ? cl[i].orig : rd32(cl_at(i))); return 1;
}
static int lua_cheatvars_who(lua_State *L) { lua_pushstring(L, cl_who); return 1; }      /* the name of the one who is played: "Alex" ... */
#endif
