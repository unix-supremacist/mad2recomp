/* Cheat variables for the recomp-side mods: gating, persistence and the "minigame mode fix".
 *
 * The cheats added by patches/new-cheats are plain ValueInfo objects in global.bld (0 locked / 1 off / 2 on, value at +0x24, name
 * pointer at +8). Everything here is host-side and runs on ONE background thread so the game thread never scans memory:
 *   - finds each variable by name (scan of the guest heap for the name string, then for a pointer to it; the pool string is NOT
 *     NUL-preceded, so the object is identified by the pointer at +8, a vtable word and a 0..2 value at +0x24),
 *   - mad2_cv_on(i) is a plain read used by the mods to gate themselves (native_oobwarp.h),
 *   - persistence: the new variables are not part of the game's save block, so their state lives in <save dir>/save_gameN.cheats
 *     (one save_gameN.cheats sidecar per profile; the game's own save_gameN files are never touched). Loaded values are applied when a
 *     variable is first found; later changes by the player are written back within ~250 ms,
 *   - "Minigame Mode Fix" (port of mad2minigamemodefix): while the cheat is on, force the live "Minigame Launch Mode" variable to 0
 *     on every level except the real minigames that need it. The current level is the last .bld archive opened under
 *     Streams/win other than global (same signal as mad2levelredirectmod).
 *
 * MAD2_CHEATVARS=0 disables the thread (no gating, no persistence); the mods then follow their own env switches. */
#ifndef MAD2_NATIVE_CHEATVARS_H
#define MAD2_NATIVE_CHEATVARS_H
#include <pthread.h>
#include <strings.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>

static u32 g_heap_top;   /* tentative definition; the real one is further down linux_runtime.c */
static void mad2_save_dir(char *out, size_t n);
static volatile int mad2_save_open;      /* a save file is being written (its handle + 1) */

enum { CV_FIXPLANE, CV_VOLCANO, CV_CHECKPOINT, CV_UPWARP, CV_MINIGAMEFIX, CV_GOLF10, CV_GOLF11, CV_GOLF12, CV_MIRROR, CV_SWITCHER, CV_COINMAGNET, CV_SONG4, CV_PIETRO, CV_PALMORT, CV_GOLF72, CV_GOLFNOW, CV_MAD1GOLF, CV_MONKEYMAGNET, CV_GIVECOINS, CV_MARTYKICK, CV_SKIPMONKEYS, CV_MORTMANGOES, CV_FRUITMAGNET, CV_COINREPULSER, CV_MONKEYREPULSER, CV_FRUITREPULSER, CV_FREECAM, CV_ALEXCLAWS,
       CV_UNLIMITEDMANGOES, CV_INVINCIBLE_MORT, CV_INVINCIBLE_MELMAN, CV_MOVES, /* Alex, Marty, Gloria, Melman */ CV_HATS = CV_MOVES + 4, /* Skipper, Private, Kowalski, Rico */ CV_MAP = CV_HATS + 4, /* places of the map, no cheats (below) */ CV_TECHNO = CV_MAP + 14, CV_N = CV_TECHNO + 1 };
static struct Mad2CV {
    const char *name;
    volatile u32 obj, strp;
    int last, loaded;       /* last value seen / value restored from disk already */
} mad2_cv[CV_N] = {
    { "Cheat_Debug_FixThePlane" }, { "Cheat_Debug_VolcanoRave" }, { "Cheat_Debug_Checkpoint" }, { "Cheat_Debug_Upwarp" },
    { "Cheat_Debug_MinigameFix" }, { "Cheat_Golf_Hole10" }, { "Cheat_Golf_Hole11" }, { "Cheat_Golf_Hole12" },
    { "Cheat_MirrorMode" }, { "Cheat_Switcher" }, { "Cheat_CoinMagnet" },
    { "DF_Minigames_Volcano_Rave_Song_4" },      /* not a cheat: a shop purchase the game's own save block has no room for */
    { "Monkey_Pietro" },                         /* the 101st monkey (Samba in Volcano Rave): 1 = found */
    { "Cheat_PalMort" },                         /* block 3b1 */
    { "Cheat_Golf72Stop" },                      /* Ball Speed, block 3b1 */
    { "Cheat_GolfStopNow" },                     /* Ball Stop: all in the golf levels (tools/content/build_framerate.py) */
    { "Cheat_Mad1Golf" },                        /* the first game's minigolf is in the minigame menu: 1 and 2 (block 3b0) */
    { "Cheat_MonkeyMagnet" },                    /* all in MonkeyPickup.ai (tools/content/build_magnet.py) */
    { "Cheat_GiveCoins" },                       /* does nothing but cost 99 */
    { "Cheat_MartyKick" },      /* tools/content/build_kick.py */
    { "Cheat_SkipMonkeys" }, { "Cheat_MortMangoes" },      /* tools/content/build_magnet.py, build_mort.py */
    { "Cheat_FruitMagnet" },      /* tools/content/build_durian.py, build_pull.py */
    { "Cheat_CoinRepulser" }, { "Cheat_MonkeyRepulser" }, { "Cheat_FruitRepulser" },      /* native_objects.h */
    { "Cheat_FreeCam" }, { "Cheat_AlexClaws" },  /* native_claws.h */                         /* the debug camera: tools/content/build_freecam.py */
    { "Cheat_UnlimitedMangoes" },                /* tools/content/build_unlimited.py */
    { "DF_Invincible_Mort" }, { "DF_Invincible_Melman" },      /* new invulnerability cheats (tools/content/build_invincible.py) */
    { "Cheat_Mad1Moves_Alex" }, { "Cheat_Mad1Moves_Marty" }, { "Cheat_Mad1Moves_Gloria" }, { "Cheat_Mad1Moves_Melman" },      /* native_mad1moves.h */
    { "Cheat_Hat_Skipper" }, { "Cheat_Hat_Private" }, { "Cheat_Hat_Kowalski" }, { "Cheat_Hat_Rico" },                      /* tools/content/build_hats.py */
    { "Map_Open_1" }, { "Map_Open_2" }, { "Map_Open_3" }, { "Map_Open_4" }, { "Map_Open_5" }, { "Map_Open_6" }, { "Map_Open_7" }, { "Map_Open_8" }, { "Map_Open_9" }, { "Map_Open_10" }, { "Map_Open_11" },
    { "Map_Open_12" }, { "Map_Open_13" }, { "Map_Open_14" },      /* 1 = the level was entered (tools/content/build_map.py) */
    { "DF_Minigames_Animal_Chess_Technoblade" },      /* not a cheat: Animal Chess Technoblade unlock (tools/content/build_chess.py) */
};

/* "Effective" variables: what a feature reads = (owned in the shop) OR (its cheat is ON). The golf levels read Golf_Eff_HoleNN instead of
 * the shop flag DF_Minigames_Minigolf_Hole_N, so a cheat never touches (or "buys") the saved shop flag. Add a row here for any new
 * buyable cheat. on = value written while true. */
static struct Mad2Eff { const char *eff, *bought; int cheat; u32 on; volatile u32 eo, es, bo, bs; } mad2_eff[] = {
    { "Golf_Eff_Hole10", "DF_Minigames_Minigolf_Hole_1", CV_GOLF10, 1 },
    { "Golf_Eff_Hole11", "DF_Minigames_Minigolf_Hole_2", CV_GOLF11, 1 },
    { "Golf_Eff_Hole12", "DF_Minigames_Minigolf_Hole_3", CV_GOLF12, 2 },   /* the golf code tests ==2 for this one */
};
static int mad2_cv_saved[CV_N];
static volatile u8 mad2_cv_lent[CV_N];      /* native_cheatlend.h: this value is only borrowed, never to be saved */
static int mad2_cv_dflt[CV_N];    /* the variable's built-in value when first found (what a profile without a saved line gets) */   /* values read from cheats.sav (0 = none) */
static int mad2_cv_on_flag;       /* thread running */

static pthread_mutex_t mad2_cv_lvl_mu = PTHREAD_MUTEX_INITIALIZER;
static char mad2_cv_level[96];
static volatile unsigned mad2_cv_loads;      /* levels opened so far: also counts when the same one is loaded again (Restart) */

/* CreateFile hook: remember the last level archive (anything under Streams/win that is not global.bld). */
static void mad2_cv_note_open(const char *path) {
    const char *p = strcasestr(path, "streams/win/");
    if (!p) return;
    p += 12;
    size_t n = strlen(p);
    if (n < 5 || strcasecmp(p + n - 4, ".bld")) return;
    char b[96]; size_t k = n - 4; if (k >= sizeof b) k = sizeof b - 1;
    memcpy(b, p, k); b[k] = 0;
    if (strchr(b, '/') || !strcasecmp(b, "global")) return;
    pthread_mutex_lock(&mad2_cv_lvl_mu);
    snprintf(mad2_cv_level, sizeof mad2_cv_level, "%s", b); mad2_cv_loads++;
    pthread_mutex_unlock(&mad2_cv_lvl_mu);
}

/* True while cheat variable i reads "on" (2). Safe from any thread; never scans. */
static int mad2_cv_on(int i) {
    u32 o = mad2_cv[i].obj;
    return o && rd32(o + 8) == mad2_cv[i].strp && rd32(o + 0x24) == 2u;
}

/* unlocked: bought or by its code, switched on or not */
static int mad2_cv_have(int i) { u32 o = mad2_cv[i].obj; return o && rd32(o + 8) == mad2_cv[i].strp && rd32(o + 0x24) - 1u < 2u; }

/* Find the object named `nm`: every copy of the name string, then a 4-byte aligned pointer to it at obj+8. */
static u32 mad2_cv_find(const char *nm, int maxval, u32 *strp_out) {
    size_t nl = strlen(nm) + 1;
    u32 top = g_heap_top;
    if (top <= 0x80001000u) return 0;
    for (u32 a = 0x80000000u; a + nl < top;) {
        u8 *p = memmem(xrc_mem + a, top - a, nm, nl);
        if (!p) break;
        u32 s = (u32)(p - xrc_mem);
        for (u32 q = 0x80000000u; q + 4 <= top;) {
            u8 *r = memmem(xrc_mem + q, top - q, &s, 4);
            if (!r) break;
            u32 qa = (u32)(r - xrc_mem);
            if ((qa & 3) == 0 && qa >= 0x80000008u) {
                u32 o = qa - 8, vt = rd32(o);
                if (vt > 0x10000000u && vt < 0x80000000u && rd32(o + 0x24) <= (u32)maxval) { *strp_out = s; return o; }
            }
            q = qa + 1;
        }
        a = s + 1;
    }
    return 0;
}
/* What a minigame level is opened as: the script variable Mad1_Mode, set by the title's minigame menu (tools/content/build_title.py): 0 the game's own, 1 the golf holes of the first
 * game, 2 its shuffleboard, 3 its Lemur Rave, 4 this game's golf course and then the first game's (6 = on the way there, 5 = that part of it). look = search for it (a level is being opened), otherwise only what is known. MAD2_MAD1MODE=n: test. */
static int mad2_m1_mode(int look) {
    static volatile u32 o, s; static int force = -2; if (force == -2) { const char *e = getenv("MAD2_MAD1MODE"); force = e && *e ? atoi(e) : -1; }
    if (force >= 0) return force;
    if (o && rd32(o + 8) != s) o = 0;
    if (!o && look) { const char *g = getenv("MAD2_MAD1GOLF"), *h = getenv("MAD2_MAD1SHUFFLE"), *r = getenv("MAD2_MAD1RAVE"); u32 sp = 0, x = (g && *g) || (h && *h) || (r && *r) ? mad2_cv_find("Mad1_Mode", 7, &sp) : 0; if (x) { s = sp; o = x; } }
    return o ? (int)rd32(o + 0x24) : 0;
}
static int mad2_m1_golf(int look) { int m = mad2_m1_mode(look); return m == 1 || m == 5; }      /* the holes are the first game's */
static void mad2_m1_set(u32 v) { u32 sp = 0, x = mad2_cv_find("Mad1_Mode", 7, &sp); if (x) wr32(x + 0x24, v); }

/* 1 = the pause menu is up: the global script variable "pause state" (the physics clock of some levels runs on behind the menu). Looked up once, then only checked. */
static int mad2_paused(void) {
    static u32 o, s; static double next; if (o && o < g_heap_top - 0x40u && rd32(o + 8) == s && s < g_heap_top - 16u && !memcmp(xrc_mem + s, "pause state", 12)) return rd32(o + 0x24) != 0;
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); double now = t.tv_sec + t.tv_nsec / 1e9; if (now < next) return 0;
    next = now + 2; o = mad2_cv_find("pause state", 0xffff, &s); return o && rd32(o + 0x24) != 0;
}
/* Write `val` into every ValueInfo named `nm` (level copies come and go; stale ones are harmless). Returns how many were written. */
static u32 mad2_cv_write_first;
static int mad2_cv_write_all(const char *nm, int maxval, u32 val) {
    size_t nl = strlen(nm) + 1; int n = 0;
    u32 top = g_heap_top;
    if (top <= 0x80001000u) return 0;
    for (u32 a = 0x80000000u; a + nl < top;) {
        u8 *p = memmem(xrc_mem + a, top - a, nm, nl);
        if (!p) break;
        u32 s = (u32)(p - xrc_mem);
        for (u32 q = 0x80000000u; q + 4 <= top;) {
            u8 *r = memmem(xrc_mem + q, top - q, &s, 4);
            if (!r) break;
            u32 qa = (u32)(r - xrc_mem);
            if ((qa & 3) == 0 && qa >= 0x80000008u) {
                u32 o = qa - 8, vt = rd32(o);
                if (vt > 0x10000000u && vt < 0x80000000u && rd32(o + 0x24) <= (u32)maxval) { wr32(o + 0x24, val); if (!n) mad2_cv_write_first = o; n++; }
            }
            q = qa + 1;
        }
        a = s + 1;
    }
    return n;
}
/* Level-side twins of the global "Switcher_Open_Request" flag: an otherwise unused ValueInfo of each level that has a character switcher
 * (the patched Switcher script tests it, see CHARACTER-SWITCHER-NOTES.md). One name per patched level. */
static const struct { const char *level, *var; } mad2_sw_level_vars[] = {
    { "IslandFever", "dive hints on" }, { "RitesOfPassage", "Hot Durian AI Difficulty" }, { "BraveNewWild", "BeeFlower_ambient_off" },
    { "Waterhole", "Wrong_Fish_Cutscene" } /* Waterhole + Waterhole_Demo */, { "Prepare2Launch", "dive hints on" } /* and _Plane: Island Fever's switcher */ };

/* ---- per-profile persistence --------------------------------------------------------------------------------------------
 * Each game profile (save_gameN) gets a sidecar <saves>/save_gameN.cheats ("Cheat_Debug_X=1|2" lines; absent = locked), so a profile and
 * its cheats move together. The active profile is the last save_gameN the engine opened once no other save file was opened for ~1.5 s
 * (boot reads slots 0..3 as a sweep, then the chosen slot again). On every profile switch the variables are set from that profile's
 * file (missing file / missing line = 0 = locked) so one profile's cheats never leak into another. */
static volatile int mad2_cv_open_slot = -1;
static volatile unsigned mad2_cv_open_mask;   /* slots opened in the current burst */
static volatile unsigned long mad2_cv_open_ms;
static void mad2_rh_note_open(int slot), mad2_rh_note_write(int slot, int fresh), mad2_rh_note_delete(int slot);      /* native_romhack.h */
static unsigned long mad2_cv_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)t.tv_sec * 1000ul + t.tv_nsec / 1000000ul; }
/* called from the CreateFile / DeleteFile hooks with the base name ("save_game2") */
static void mad2_cv_note_save(const char *bn) {
    if (strncmp(bn, "save_game", 9) || bn[9] < '0' || bn[9] > '9' || bn[10]) return;
    mad2_cv_open_slot = bn[9] - '0'; mad2_cv_open_mask |= 1u << (bn[9] - '0'); mad2_cv_open_ms = mad2_cv_now_ms();
    mad2_rh_note_open(mad2_cv_open_slot);
}
static void mad2_cv_slot_path(int slot, char *out, size_t n) { char sd[1024]; mad2_save_dir(sd, sizeof sd); snprintf(out, n, "%s/save_game%d.cheats", sd, slot); }
/* A new game was begun in a slot (also over an old one, which the game writes over without deleting it): nothing of the old profile is kept. The fourth word of a save
 * is its completion in 1/100 percent; the title writes a new one with 0, every later save has at least 1 (SaveGameManager_PC.ai). Called from the WriteFile hook. */
static volatile int mad2_cv_fresh = -1;
static int mad2_cv_writing = -1;          /* the slot whose file was just opened to be written */
static void mad2_lua_event_push(const char *name, const char *data);      /* native_lua.h */
static void mad2_cv_note_write(const u8 *b, u32 n) {
    u32 pct; int slot = mad2_cv_writing; if (slot < 0 || n < 0x1000) return;
    mad2_cv_writing = -1; memcpy(&pct, b + 12, 4); if (!pct || pct == 0xffffffffu) mad2_cv_fresh = slot;
    { int fresh = !pct || pct == 0xffffffffu; mad2_rh_note_write(slot, fresh);
      char t[4] = { (char)('0' + slot), 0 }; mad2_lua_event_push(fresh ? "save_new" : "save_write", t); }
}
/* a profile deleted in-game takes its cheats with it (same recoverable rename as the save) */
static void mad2_cv_note_delete(const char *bn) {
    if (strncmp(bn, "save_game", 9) || bn[9] < '0' || bn[9] > '9' || bn[10]) return;
    char f[1100], t[1150]; mad2_cv_slot_path(bn[9] - '0', f, sizeof f); snprintf(t, sizeof t, "%s.deleted_by_game", f); rename(f, t);
    mad2_rh_note_delete(bn[9] - '0');
}
/* Retired variables from merged families (issue #1 / plan 3.4). Old sidecars keep loading: their value
 * migrates to the canonical cheat (on wins over merely unlocked), and only the canonical name is written back. */
static const struct { const char *old, *now; } mad2_cv_alias[] = {
    { "Cheat_CubMagnet", "Cheat_MonkeyMagnet" }, { "Cheat_CubRepulser", "Cheat_MonkeyRepulser" },
    { "Cheat_DurianMagnet", "Cheat_FruitMagnet" }, { "Cheat_DurianRepulser", "Cheat_FruitRepulser" },
};
static void mad2_cv_read_file(const char *pth) {
    FILE *f = fopen(pth, "r"); if (!f) return;
    char ln[160]; int moves = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *eq = strchr(ln, '='); if (!eq) continue; *eq = 0;
        int v = atoi(eq + 1);
        for (int i = 0; i < CV_N; i++) if (!strcmp(ln, mad2_cv[i].name) && (v == 1 || v == 2) && v > mad2_cv_saved[i]) mad2_cv_saved[i] = v;
        for (unsigned k = 0; k < sizeof mad2_cv_alias / sizeof *mad2_cv_alias; k++) if (!strcmp(ln, mad2_cv_alias[k].old) && (v == 1 || v == 2))
            for (int i = 0; i < CV_N; i++) if (!strcmp(mad2_cv_alias[k].now, mad2_cv[i].name) && v > mad2_cv_saved[i]) mad2_cv_saved[i] = v;
        if (!strcmp(ln, "Cheat_Mad1Moves") && (v == 1 || v == 2)) moves = v;      /* one cheat for all four until 2026-12-23 */
    }
    fclose(f);
    for (int i = 0; i < 4; i++) if (moves && !mad2_cv_saved[CV_MOVES + i]) mad2_cv_saved[CV_MOVES + i] = moves;
}
static void mad2_cv_write_slot(int slot) {
    char pth[1100], tmp[1120]; mad2_cv_slot_path(slot, pth, sizeof pth); snprintf(tmp, sizeof tmp, "%s.tmp", pth);
    FILE *f = fopen(tmp, "w"); if (!f) return;
    for (int i = 0; i < CV_N; i++) if (mad2_cv_saved[i]) fprintf(f, "%s=%d\n", mad2_cv[i].name, mad2_cv_saved[i]);
    fclose(f);
    rename(tmp, pth);
}
/* one-time: the first profile that becomes active inherits the old global cheats.sav */
static void mad2_cv_migrate_legacy(int slot) {
    char sd[1024], old[1100], dst[1100]; mad2_save_dir(sd, sizeof sd); snprintf(old, sizeof old, "%s/cheats.sav", sd);
    struct stat sb; mad2_cv_slot_path(slot, dst, sizeof dst);
    if (stat(old, &sb) || !stat(dst, &sb)) return;
    memset(mad2_cv_saved, 0, sizeof mad2_cv_saved); mad2_cv_read_file(old); mad2_cv_write_slot(slot);
    char mv[1150]; snprintf(mv, sizeof mv, "%s.migrated", old); rename(old, mv);
    fprintf(stderr, "mad2-cheatvars: migrated cheats.sav -> save_game%d.cheats\n", slot);
}

/* The map opens a place when the level before it is finished in the story's way. Who came by another way found places locked for good: a level that was entered once, outside the minigame menu,
 * is open from then on, and so are those before it on its way. Places as map_level_node.ai counts them: 1 Island Fever, 2 Prepare to Launch, 3 Brave New Wild, 4 Waterhole, 5 Rites of Passage,
 * 6 Penguin Caper and Getaway, 7 Convoy Chase, 8 Wooing Gloria, 9 Water Caves, 10 Mort's Adventure, 11 Fix the Plane, 12 Volcano Rave, 13 Dam Busters, 14 Duty Free. */
static unsigned mad2_map_places(const char *level) {      /* bit k: place k */
#define P(k) (1u << (k))
#define WILD (P(1) | P(2) | P(3) | P(4))
    static const struct { const char *level; unsigned open; } t[] = {
        { "IslandFever", P(1) }, { "Prepare2Launch", P(1) | P(2) }, { "Prepare2Launch_Plane", P(1) | P(2) }, { "BraveNewWild", P(1) | P(2) | P(3) }, { "Waterhole", WILD }, { "RitesOfPassage", WILD | P(5) },
        { "penguins", WILD | P(6) }, { "penguins2", WILD | P(6) }, { "ConvoyChase", WILD | P(6) | P(7) }, { "Watercaves", WILD | P(9) }, { "Wooing_Gloria", WILD | P(9) | P(8) }, { "Morts_Adventure", WILD | P(10) },
        { "FixThePlane", WILD | P(6) | P(7) | P(11) }, { "VolcanoRave", WILD | P(12) }, { "Dam_Busters", WILD | P(6) | P(7) | P(11) | P(13) }, { "DutyFree", P(14) } };
#undef WILD
#undef P
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (!strcasecmp(level, t[i].level)) return t[i].open;
    return 0;
}
static int mad2_cv_level_allows_minigame(const char *level) {
    static const char *wl[] = { "HotDurian", "MusicalChairs", "Soccer", "HungryHippo", "DivingLocation" };
    for (unsigned i = 0; i < sizeof wl / sizeof *wl; i++) if (strcasestr(level, wl[i])) return 1;
    return 0;
}

#include "native_coinmagnet.h"
#include "native_photos.h"

/* test hook: MAD2_TEST_VARS="Name=1;Other name=2" keeps game variables at a value ("Name=1!": set once; "Name=1@9000": once, 9 s after the start; "Name=?": only written to the log whenever it changes) (tests of shop items and minigame mode without a save) */
static void mad2_test_vars(unsigned long ms, int now) {      /* now: a level file is being opened (linux_runtime.c); the level reads its start point before the thread below looks again */
    static unsigned long tv_next;
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; if (!getenv("MAD2_TEST_VARS")) return; pthread_mutex_lock(&mx); if (now) tv_next = 0;
    static struct { char nm[64]; u32 v, o, s; int once; unsigned long at; } tv[32]; static int ntv = -1;
            if (ntv < 0) { ntv = 0; const char *e = getenv("MAD2_TEST_VARS");
                while (e && *e && ntv < 32) { const char *q = strchr(e, '='), *z = strchr(e, ';'); if (!q || (z && z < q)) break;
                    snprintf(tv[ntv].nm, sizeof tv[0].nm, "%.*s", (int)(q - e), e); { char *x; tv[ntv].v = (u32)strtoul(q + 1, &x, 0); tv[ntv].at = *x == '@' ? strtoul(x + 1, NULL, 0) : 0; tv[ntv++].once = q[1] == '?' ? 3 : *x == '!' || *x == '@'; } if (!z) break; e = z + 1; } }
            for (int i = 0; i < ntv; i++) {
                if (tv[i].o && rd32(tv[i].o + 8) != tv[i].s) tv[i].o = 0;
                if (!tv[i].o && ms >= tv_next) { u32 sp = 0; tv[i].o = mad2_cv_find(tv[i].nm, -1, &sp); tv[i].s = sp;
                    if (tv[i].o) fprintf(stderr, "mad2-testvars: %s at %08x, was %u, kept at %u\n", tv[i].nm, tv[i].o, rd32(tv[i].o + 0x24), tv[i].v); }
                if (tv[i].once == 3) { u32 n = tv[i].o ? rd32(tv[i].o + 0x24) : tv[i].v; if (n != tv[i].v) fprintf(stderr, "mad2-testvars: [%.1f s] %s = %d (was %d)\n", ms / 1000.0, tv[i].nm, (int)n, (int)tv[i].v), tv[i].v = n; continue; }
                if (tv[i].once == 2 || (tv[i].at && ms < tv[i].at)) continue;
                if (tv[i].o && rd32(tv[i].o + 0x24) != tv[i].v) wr32(tv[i].o + 0x24, tv[i].v);
                if (tv[i].o && tv[i].once) tv[i].once = 2;
            }
            if (ms >= tv_next) { int left = 0; for (int i = 0; i < ntv; i++) left |= !tv[i].o; tv_next = ms + (left ? 15 : 300); }      /* (a level reads its start point right after loading) */
    pthread_mutex_unlock(&mx);
}

static void *mad2_cv_thread(void *arg) {
    (void)arg;
    unsigned long ms = 0, next_scan = 0, scan_gap = 2000, next_mg_scan = 0, mg_gap = 2000;
    unsigned fails = 0;
    u32 mg_obj = 0, mg_strp = 0;
    char prev_level[96] = "";
    int active = -1; unsigned gen = 1; unsigned applied[CV_N] = {0};
    for (;; ms += 50) {
        usleep(50 * 1000);
        if (g_heap_top < 0x81000000u) continue;
        if (mad2_cv_fresh >= 0) {      /* a new game: without the cheats of the one that was there (kept as .replaced, once) */
            int os = mad2_cv_fresh; mad2_cv_fresh = -1; char pth[1100], old[1150]; mad2_cv_slot_path(os, pth, sizeof pth); snprintf(old, sizeof old, "%s.replaced", pth);
            { FILE *t = fopen(pth, "rb"); if (t) { fclose(t); remove(old); rename(pth, old); } }      /* (Windows does not rename over a file) */
           
            memset(mad2_cv_saved, 0, sizeof mad2_cv_saved); active = os; gen++; fprintf(stderr, "mad2-cheatvars: new game in save_game%d\n", os);
        }
        /* 0. which profile is active: last save opened, once the open burst has settled */
        { int os = mad2_cv_open_slot; unsigned mk = mad2_cv_open_mask;
          if (mk && mad2_cv_now_ms() - mad2_cv_open_ms > 1500) {
              mad2_cv_open_mask = 0;
              if (mk & (mk - 1)) fprintf(stderr, "mad2-cheatvars: save sweep (slots %x) ignored\n", mk);   /* boot reads every slot: not a choice */
              else if (os != active) {
                  mad2_cv_migrate_legacy(os);
                  char pth[1100]; mad2_cv_slot_path(os, pth, sizeof pth);
                  memset(mad2_cv_saved, 0, sizeof mad2_cv_saved); mad2_cv_read_file(pth);
                  active = os; gen++;
                  fprintf(stderr, "mad2-cheatvars: profile save_game%d active\n", os); } } }
        mad2_test_vars(ms, 0);
        /* 1. (re)locate cheat variables that are missing or moved */
        int missing = 0;
        for (int i = 0; i < CV_N; i++) { u32 o = mad2_cv[i].obj; if (!o || rd32(o + 8) != mad2_cv[i].strp) missing++; }
        if (missing && ms >= next_scan) {
            for (int i = 0; i < CV_N; i++) {
                u32 o = mad2_cv[i].obj;
                if (o && rd32(o + 8) == mad2_cv[i].strp) continue;
                u32 sp = 0; o = mad2_cv_find(mad2_cv[i].name, 2, &sp);
                if (!o) continue;
                mad2_cv[i].strp = sp; mad2_cv[i].obj = o; applied[i] = 0;
                fprintf(stderr, "mad2-cheatvars: %s found at %08x (value %u)\n", mad2_cv[i].name, o, rd32(o + 0x24));
                mad2_cv[i].last = (int)rd32(o + 0x24); mad2_cv_dflt[i] = mad2_cv[i].last;
            }
            fails = 0; for (int i = 0; i < CV_N; i++) { u32 o = mad2_cv[i].obj; if (!o || rd32(o + 8) != mad2_cv[i].strp) fails++; }
            /* back off while the pack is not installed (nothing to find): 2 s, 4 s ... 30 s */
            scan_gap = fails ? (scan_gap < 30000 ? scan_gap * 2 : 30000) : 2000;
            next_scan = ms + scan_gap;
        }
        /* 2. apply the active profile's state to each variable (once per profile switch / re-find): saved value, else locked (0) */
        if (active >= 0)
            for (int i = 0; i < CV_N; i++) {
                u32 o = mad2_cv[i].obj; if (!o || rd32(o + 8) != mad2_cv[i].strp || applied[i] == gen) continue;
                u32 want = (u32)(mad2_cv_saved[i] ? mad2_cv_saved[i] : mad2_cv_dflt[i]);
                if (rd32(o + 0x24) != want) { wr32(o + 0x24, want); fprintf(stderr, "mad2-cheatvars: %s = %u (save_game%d)\n", mad2_cv[i].name, want, active); }
                mad2_cv[i].last = (int)want; applied[i] = gen;
            }
        /* 3. persistence: write changes the player makes (unlock 0->1, off/on 1<->2) to the active profile's file */
        if (active >= 0 && ms % 250 == 0) {
            int dirty = 0;
            for (int i = 0; i < CV_N; i++) {
                u32 o = mad2_cv[i].obj; if (!o || rd32(o + 8) != mad2_cv[i].strp || applied[i] != gen) continue;
                if (mad2_cv_lent[i]) continue;
                int v = (int)rd32(o + 0x24); __sync_synchronize(); if (mad2_cv_lent[i] || (int)rd32(o + 0x24) != v) continue;      /* lent or given back at this moment */
                if (v != mad2_cv[i].last) {
                    mad2_cv[i].last = v;
                    if (v <= 2 && mad2_cv_saved[i] != v) { mad2_cv_saved[i] = v; dirty = 1;
                        fprintf(stderr, "mad2-cheatvars: %s -> %s (save_game%d)\n", mad2_cv[i].name, v == 2 ? "ON" : v == 1 ? "off" : "locked", active); }
                }
            }
            if (dirty) mad2_cv_write_slot(active);
        }
        /* 3a. what older versions kept in variables of the game's own save: one costume for the hats of all four penguins, and Golf Hole 12 by its code */
        if (active >= 0 && ms % 250 == 0) {
            static struct { const char *nm; int first, n, from; u32 o, s; } mv[2] = { { "DF_Penguin_Gear", CV_HATS, 4, 1 }, { "DF_Minigames_Minigolf_Hole_3", CV_GOLF12, 1, 2 } };
            static unsigned mv_gen; static unsigned long mv_at, mv_next;
            if (mv_gen != gen) { mv_gen = gen; mv_at = ms + 3000; }      /* the game has to load the save first */
            if (ms >= mv_at) for (int k = 0; k < 2; k++) {
                int have = 0; for (int i = 0; i < mv[k].n; i++) if (mad2_cv_saved[mv[k].first + i] || applied[mv[k].first + i] != gen) have = 1;
                if (have) continue;
                if (mv[k].o && rd32(mv[k].o + 8) != mv[k].s) mv[k].o = 0;
                if (!mv[k].o) { if (ms >= mv_next) { u32 sp = 0, o = mad2_cv_find(mv[k].nm, 2, &sp); mv[k].o = o; mv[k].s = sp; if (k) mv_next = ms + 5000; } if (!mv[k].o) continue; }
                u32 v = rd32(mv[k].o + 0x24); if (v < (u32)mv[k].from || v > 2) continue;
                for (int i = 0; i < mv[k].n; i++) wr32(mad2_cv[mv[k].first + i].obj + 0x24, v);      /* saved by block 3 like a change of the player's */
                fprintf(stderr, "mad2-cheatvars: %s = %u taken over\n", mv[k].nm, v);
            }
        }
        /* 3a1. the places of the map (mad2_map_places) */
        if (active >= 0 && ms % 250 == 0) {
            static unsigned seen; static u32 lm, ls; static unsigned long lm_next; unsigned now = mad2_cv_loads;
            if (seen != now) {
                char lv[96]; pthread_mutex_lock(&mad2_cv_lvl_mu); snprintf(lv, sizeof lv, "%s", mad2_cv_level); pthread_mutex_unlock(&mad2_cv_lvl_mu);
                unsigned open = mad2_map_places(lv); int ready = 1;
                if (lm && rd32(lm + 8) != ls) lm = 0;
                if (open && !lm && ms >= lm_next) { u32 sp = 0; lm = mad2_cv_find("Minigame Launch Mode", 0xffff, &sp); ls = sp; lm_next = ms + 2000; }
                if (open) { if (!lm) ready = 0; for (int k = 0; k < 14; k++) { u32 o = mad2_cv[CV_MAP + k].obj; if (!o || rd32(o + 8) != mad2_cv[CV_MAP + k].strp || applied[CV_MAP + k] != gen) ready = 0; } }
                if (ready) { seen = now; if (open && !rd32(lm + 0x24)) for (int k = 0; k < 14; k++) if (open >> (k + 1) & 1 && !rd32(mad2_cv[CV_MAP + k].obj + 0x24)) wr32(mad2_cv[CV_MAP + k].obj + 0x24, 1); }      /* (block 3 saves it) */
            }
        }
        /* 3b. effective variables (see mad2_eff): cheap, every 100 ms */
        if (ms % 100 == 0)
            for (unsigned k = 0; k < sizeof mad2_eff / sizeof *mad2_eff; k++) {
                struct Mad2Eff *e = &mad2_eff[k];
                if (e->eo && rd32(e->eo + 8) != e->es) e->eo = 0;
                if (e->bo && rd32(e->bo + 8) != e->bs) e->bo = 0;
                if ((!e->eo || !e->bo) && ms >= next_scan) {
                    u32 sp = 0, o;
                    if (!e->eo && (o = mad2_cv_find(e->eff, 2, &sp))) { e->es = sp; e->eo = o; fprintf(stderr, "mad2-cheatvars: %s found at %08x\n", e->eff, o); }
                    if (!e->bo && (o = mad2_cv_find(e->bought, 2, &sp))) { e->bs = sp; e->bo = o; }
                }
                if (!e->eo) continue;
                u32 bought = e->bo ? rd32(e->bo + 0x24) : 0; if (k == 2 && bought == 2) bought = 0;      /* 2 = by its code (the shop says 1): then the cheat decides, block 3a */
                int ch = mad2_cv_on(e->cheat);
                u32 want = (bought >= 1 || ch) ? e->on : 0;
                if (mad2_m1_golf(0)) want = 0;      /* the round with the holes of the first game: nine holes */
                if (rd32(e->eo + 0x24) != want) { wr32(e->eo + 0x24, want); fprintf(stderr, "mad2-cheatvars: %s = %u (shop %u, cheat %d)\n", e->eff, want, bought, ch); }
            }
        /* 3b0. the title's minigame menu shows what was made from the first game */
        if (ms % 200 == 0) {
            static struct { const char *nm, *env; u32 o, s; } mh[3] = { { "Mad1_Golf_Here", "MAD2_MAD1GOLF" }, { "Mad1_Shuffle_Here", "MAD2_MAD1SHUFFLE" }, { "Mad1_Rave_Here", "MAD2_MAD1RAVE" } }; static unsigned long mh_next;
            for (int k = 0; k < 3; k++) {
                const char *g = getenv(mh[k].env); u32 want = g && *g && (k || mad2_cv_have(CV_MAD1GOLF)); if (mh[k].o && rd32(mh[k].o + 8) != mh[k].s) mh[k].o = 0;
                if (!want && (k || !mh[k].o)) continue;
                if (!mh[k].o && ms >= mh_next) { u32 sp = 0, o = mad2_cv_find(mh[k].nm, 1, &sp); if (o) { mh[k].o = o; mh[k].s = sp; } if (k == 2) mh_next = ms + 1000; }
                if (mh[k].o && rd32(mh[k].o + 0x24) != want) { wr32(mh[k].o + 0x24, want); fprintf(stderr, "mad2-cheatvars: %s\n", mh[k].nm); }
            }
        }
        /* 3b1. Fast Mort (PAL PS2): what his script does with a frame time of 1/25 s, at any frame rate (PHYSICS-NOTES.md) */
        if (ms % 100 == 0) {
            static struct { const char *nm; float off, on; u32 o, s; } pm[4] = { { "Mort_Push", 1.f, 2.4f }, { "Mort_Brake", .1f, .1f / 2.4f }, { "Mort_Brake2", .2f, .2f / 2.4f }, { "Mort_Platform" } };
            static unsigned long pm_next; int on = mad2_cv_on(CV_PALMORT);
            for (int k = 0; k < 4; k++) {
                if (pm[k].o && rd32(pm[k].o + 8) != pm[k].s) pm[k].o = 0;
                if (!pm[k].o) { if (on && ms >= pm_next) { u32 sp = 0, o = mad2_cv_find(pm[k].nm, -1, &sp); if (o) { pm[k].o = o; pm[k].s = sp; } if (k == 3) pm_next = ms + 3000; } continue; }
                u32 w; float f = on ? pm[k].on : pm[k].off; memcpy(&w, &f, 4); if (k == 3) w = on ? 4 : 2;      /* 4 = the see-saw numbers of the PlayStation 2 */
                if (rd32(pm[k].o + 0x24) != w) { wr32(pm[k].o + 0x24, w); fprintf(stderr, "mad2-cheatvars: %s %s\n", pm[k].nm, on ? "PAL PS2" : "normal"); }
            }
        }
        /* Ball Speed: what the game's own Ball Stop does at 72 fps. It divides the ball's speed by 1.05 * (frame time * 60) every frame, 0.875 at 72 fps: the "stop" pushes the ball there.
         * The golf levels have the same lines three times, one for each cheat and button (tools/content/build_framerate.py); this one divides by Golf_Div72 * 1.05, set by native_timestep.h. */
        if (ms % 100 == 0) {
            static u32 gs; static unsigned long g_next; u32 go = mad2_golf72_obj, sp = 0; if (go && rd32(go + 8) != gs) mad2_golf72_obj = go = 0;
            if (!go && ms >= g_next && mad2_cv_on(CV_GOLF72)) { go = mad2_cv_find("Golf_Div72", -1, &sp); gs = sp; mad2_golf72_obj = go; g_next = ms + 3000; if (go) fprintf(stderr, "mad2-cheatvars: Ball Speed ready\n"); }
        }
        /* 3b2. a round with holes of the first game says nothing about the player's best scores: put them back */
        if (ms % 100 == 0) {
            static const char *const nm[4] = { "best_for_9", "best_for_10", "best_for_11", "best_for_12" }; static struct { u32 o, s, v; } bs[4]; static unsigned long bs_next, bs_back; static int bs_save = -2;
            const char *g = getenv("MAD2_MAD1GOLF");
            if (g && *g && active >= 0) {
                if (bs_save != active) { bs_save = active; for (int k = 0; k < 4; k++) bs[k].o = 0; bs_next = ms + 2000; }      /* another save: other scores */
                char lv[96]; pthread_mutex_lock(&mad2_cv_lvl_mu); memcpy(lv, mad2_cv_level, sizeof lv); pthread_mutex_unlock(&mad2_cv_lvl_mu); int in = !strncasecmp(lv, "golf", 4);
                for (int k = 0; k < 4; k++) {
                    if (bs[k].o && rd32(bs[k].o + 8) != bs[k].s) bs[k].o = 0;
                    if (!bs[k].o) { if (ms >= bs_next) { u32 sp = 0, o = mad2_cv_find(nm[k], -1, &sp); if (o) { bs[k].o = o; bs[k].s = sp; bs[k].v = rd32(o + 0x24); } if (k == 3) bs_next = ms + 5000; } continue; }
                    u32 v = rd32(bs[k].o + 0x24);
                    if (!in || !mad2_m1_golf(0)) bs[k].v = v;      /* the save sets them while the game loads; the game's own holes count */
                    else if (v != bs[k].v && !bs_back) bs_back = ms + 1500;
                }
                if (bs_back && ms >= bs_back) { bs_back = 0; for (int k = 0; k < 4; k++) if (bs[k].o && rd32(bs[k].o + 0x24) != bs[k].v) { fprintf(stderr, "mad2-cheatvars: %s %d put back to %d (first-game holes)\n", nm[k], (int)rd32(bs[k].o + 0x24), (int)bs[k].v); wr32(bs[k].o + 0x24, bs[k].v); } }
            }
        }
        /* 3c. character switcher request: global flag set by the pause item -> level flag read by the Switcher script */
        if (ms % 100 == 0) {
            static u32 sw_o, sw_s; static unsigned long sw_next;
            if (sw_o && rd32(sw_o + 8) != sw_s) sw_o = 0;
            if (!sw_o && ms >= sw_next) {
                u32 sp = 0, o; sw_next = ms + 3000;
                if ((o = mad2_cv_find("Switcher_Open_Request", 2, &sp))) { sw_s = sp; sw_o = o; fprintf(stderr, "mad2-switcher: request var at %08x\n", o); }
            }
            {   /* test hook: MAD2_SWITCHER_AUTO=<seconds>: raise the request every <seconds> without the pause menu */
                static unsigned long auto_next; const char *ea = getenv("MAD2_SWITCHER_AUTO");
                if (ea && sw_o) { unsigned long gap = (unsigned long)atol(ea) * 1000ul; if (!auto_next) auto_next = ms + gap;
                    if (ms >= auto_next) { auto_next = ms + gap; wr32(sw_o + 0x24, 1); fprintf(stderr, "mad2-switcher: AUTO request\n"); } }
            }
            static unsigned long sw_clr_at; static char sw_clr_lv[96];
            if (sw_clr_at && ms >= sw_clr_at) { sw_clr_at = 0;
                for (unsigned k = 0; k < sizeof mad2_sw_level_vars / sizeof *mad2_sw_level_vars; k++)
                    if (strcasestr(sw_clr_lv, mad2_sw_level_vars[k].level)) mad2_cv_write_all(mad2_sw_level_vars[k].var, 2, 0);
                fprintf(stderr, "mad2-switcher: request expired (no O press)\n"); }
            static u32 sw_chk_o; static unsigned long sw_chk_at; static int sw_chk_n;
            if (sw_chk_o && ms >= sw_chk_at) { fprintf(stderr, "mad2-switcher: level flag %08x reads %u after %d ms (0 = consumed by the Switcher script, 1 = script not running)\n", sw_chk_o, rd32(sw_chk_o + 0x24), 400 + 600 * sw_chk_n); sw_chk_at = ms + 600; if (++sw_chk_n >= 3) sw_chk_o = 0; }
            static unsigned long sw_at;   /* the pause menu is still tearing down when the flag is set: forward ~1 s later (MAD2_SWITCHER_DELAY_MS) */
            if (sw_o && rd32(sw_o + 0x24) == 1u && !sw_at) { const char *e = getenv("MAD2_SWITCHER_DELAY_MS"); sw_at = ms + (e ? (unsigned long)atol(e) : 1000ul); if (!sw_at) sw_at = 1; }
            if (sw_o && sw_at && ms >= sw_at) {
                sw_at = 0;
                /* cheat gate: the pause item only does something while the "Character Switch" cheat (variable Cheat_Switcher; an old
                   install without it: ungated) is switched on (value 2) */
                static u32 cs_o, cs_s;
                if (cs_o && rd32(cs_o + 8) != cs_s) cs_o = 0;
                if (!cs_o) { u32 sp = 0, o = mad2_cv_find("Cheat_Switcher", 2, &sp); if (o) { cs_o = o; cs_s = sp; } }
                if (cs_o && rd32(cs_o + 0x24) != 2u) { wr32(sw_o + 0x24, 0); fprintf(stderr, "mad2-switcher: request ignored (Character Switch cheat is off)\n"); }
                else {
                int n = 0; char lv[96];
                pthread_mutex_lock(&mad2_cv_lvl_mu); snprintf(lv, sizeof lv, "%s", mad2_cv_level); pthread_mutex_unlock(&mad2_cv_lvl_mu);
                for (unsigned k = 0; k < sizeof mad2_sw_level_vars / sizeof *mad2_sw_level_vars; k++)
                    if (strcasestr(lv, mad2_sw_level_vars[k].level)) n += mad2_cv_write_all(mad2_sw_level_vars[k].var, 2, 1);
                wr32(sw_o + 0x24, 0);
                fprintf(stderr, "mad2-switcher: request (level '%s') forwarded to %d level flag(s)\n", lv, n);
                sw_clr_at = ms + 15000ul; snprintf(sw_clr_lv, sizeof sw_clr_lv, "%s", lv);   /* the level flag is a "hold": the script clears it when the menu opens; else drop it after 15 s */
                sw_chk_o = n ? mad2_cv_write_first : 0; sw_chk_at = ms + 400; sw_chk_n = 0;
                }
            }
        }
        /* 3c1. photo album: kept pictures as files */
        if (ms % 100 == 0) mad2_ph_tick(ms);
        /* 3d. Coin Magnet (MAD2_COINMAGNET=1 forces it on, for tests) */
        if (ms % 100 == 0) {
            static int cm_force = -1; if (cm_force < 0) { const char *e = getenv("MAD2_COINMAGNET"); cm_force = e && !strcmp(e, "1"); }
            mad2_cm_tick(cm_force || mad2_cv_on(CV_COINMAGNET), mad2_cv_loads, ms);
        }
        /* 4. Minigame Mode Fix */
        if (mad2_cv_on(CV_MINIGAMEFIX)) {
            char lv[96]; pthread_mutex_lock(&mad2_cv_lvl_mu); snprintf(lv, sizeof lv, "%s", mad2_cv_level); pthread_mutex_unlock(&mad2_cv_lvl_mu);
            if (strcmp(lv, prev_level)) { snprintf(prev_level, sizeof prev_level, "%s", lv);
                fprintf(stderr, "mad2-minigamefix: level '%s' -> minigame mode %s\n", lv, mad2_cv_level_allows_minigame(lv) ? "ALLOWED (not forcing)" : "forced OFF"); }
            if (lv[0] && !mad2_cv_level_allows_minigame(lv)) {
                if (mg_obj && rd32(mg_obj + 8) != mg_strp) mg_obj = 0;
                if (!mg_obj && ms >= next_mg_scan) {
                    mg_obj = mad2_cv_find("Minigame Launch Mode", 1, &mg_strp);
                    next_mg_scan = ms + mg_gap; mg_gap = mg_obj ? 2000 : mg_gap < 30000 ? mg_gap * 2 : 30000;
                    if (mg_obj) fprintf(stderr, "mad2-minigamefix: 'Minigame Launch Mode' at %08x\n", mg_obj);
                }
                if (mg_obj && rd32(mg_obj + 0x24) != 0) wr32(mg_obj + 0x24, 0);
            } else mg_obj = 0;   /* whitelisted level: leave it alone and re-find it fresh afterwards */
        } else mg_obj = 0;
    }
    return NULL;
}

static void mad2_cv_init(void) {
    const char *e = getenv("MAD2_CHEATVARS");
    if (e && !strcmp(e, "0")) return;
    pthread_t t;
    if (pthread_create(&t, NULL, mad2_cv_thread, NULL) == 0) { pthread_detach(t); mad2_cv_on_flag = 1; }
}
#endif
