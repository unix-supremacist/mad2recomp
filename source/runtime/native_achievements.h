/* Achievements: the list is native_achlist.h (one line each), mods add their own (table `achievements` in native_lua.h). docs/ACHIEVEMENTS.md.
 *
 * What unlocks one:
 *  - the game's scripts themselves. The console game's are all still in them: they set System.Game Achievement to a number, and the engine's setter for it reports here (source/patches/ScriptInfoLib.achievement.edit).
 *    About half of these places are only for the Xbox (IF Hardware Platform == 0); those checks are opened when a level is there, and only those that guard an award or a "best difficulty" (ach_gates): the platform
 *    itself is never changed, other checks choose buttons and screen sizes by it.
 *  - a test (ach_t_*), looked at while a level is played: a variable of the saved game, or of a script. The first kind also finds what a loaded game has reached long ago.
 * Unlocked ones are kept by their id in achievements.txt in the folder of the saves, one file for all profiles (MAD2_ACH_FILE: another file). Everything of the first game's levels is left alone here: those are not this game's.
 * MAD2_ACH=0 off; MAD2_ACH_LOG=1 says what is found, =2 more; MAD2_ACH_GIVE=id,id test: unlocks these after 20 s. */
#ifndef NATIVE_ACHIEVEMENTS_H
#define NATIVE_ACHIEVEMENTS_H
#include <time.h>
#define ACH_MAX 512
struct ach { const char *id, *name, *text; int points, award; int (*test)(const char *arg, int *have, int *want); const char *arg; long long when; int have, want, mod; };      /* mod: made by a mod; its have/want are the mod's */
static struct ach ach_a[ACH_MAX]; static volatile int ach_n; static int ach_mad2;      /* the first ach_mad2 are the game's own */
static pthread_mutex_t ach_mu = PTHREAD_MUTEX_INITIALIZER;
static struct { int off, notices, lg, dirty, ready; double saved; char file[1200]; char *others; } ach = { .notices = 1 };
static struct { int q[ACH_MAX]; volatile int in, out; double t; } ach_q;      /* waiting to be shown */

/* ---- the file: "id <tab> seconds since 1970 <tab> have <tab> want", 0 seconds = not yet; lines of mods that are not there today are kept as they are */
static int ach_find(const char *id) { for (int i = 0; i < ach_n; i++) if (!strcmp(ach_a[i].id, id)) return i; return -1; }
static void ach_path(void) {
    const char *e = getenv("MAD2_ACH_FILE"); if (e && *e) { snprintf(ach.file, sizeof ach.file, "%s", e); return; }
    char d[1100]; mad2_save_dir(d, sizeof d); snprintf(ach.file, sizeof ach.file, "%s/achievements.txt", d);
}
static void ach_take(struct ach *a, const char *line) { long long w = 0; int h = 0, n = 0; if (sscanf(line, "%lld\t%d\t%d", &w, &h, &n) >= 1) { a->when = w; if (a->mod) { a->have = h; if (n > 0) a->want = n; } } }
static char *ach_line(const char *id) {      /* the line of an id nobody has asked for yet */
    size_t n = strlen(id); for (char *p = ach.others; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : 0) if (!strncmp(p, id, n) && p[n] == '\t') return p; return 0;
}
static void ach_load(void) {
    FILE *f = fopen(ach.file, "rb"); if (!f) return; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); if (n < 0 || n > 1 << 20) { fclose(f); return; }
    ach.others = malloc(n + 1); size_t got = fread(ach.others, 1, n, f); ach.others[got] = 0; fclose(f); char *s = strstr(ach.others, "#notices\t0"); if (s) ach.notices = 0;
    for (int i = 0; i < ach_n; i++) { char *l = ach_line(ach_a[i].id); if (l) ach_take(&ach_a[i], l + strlen(ach_a[i].id) + 1); }
}
static void ach_save(void) {      /* with ach_mu held; written beside it and renamed, so that a crash leaves the old one */
    char t[1210]; snprintf(t, sizeof t, "%s.new", ach.file); FILE *f = fopen(t, "wb"); if (!f) { static int once; if (!once++) fprintf(stderr, "mad2-ach: cannot write %s\n", t); return; }
    fprintf(f, "# achievements: id, when (seconds since 1970), how far\n#notices\t%d\n", ach.notices);
    for (int i = 0; i < ach_n; i++) if (ach_a[i].when || (ach_a[i].mod && ach_a[i].have)) fprintf(f, "%s\t%lld\t%d\t%d\n", ach_a[i].id, ach_a[i].when, ach_a[i].have, ach_a[i].want);
    for (char *p = ach.others; p && *p; ) { char *e = strchr(p, '\n'); size_t n = e ? (size_t)(e - p) : strlen(p); char id[80]; size_t k = strcspn(p, "\t\n"); if (*p != '#' && k && k < n && k < sizeof id) { memcpy(id, p, k); id[k] = 0; if (ach_find(id) < 0) fprintf(f, "%.*s\n", (int)n, p); } p = e ? e + 1 : 0; }
    int bad = fflush(f) || ferror(f); if (fclose(f) || bad) { remove(t); return; }
#ifdef _WIN32
    remove(ach.file);
#endif
    rename(t, ach.file); ach.dirty = 0;
}
static int ach_give(int i, const char *why) {      /* 1 = it is new */
    if (i < 0 || i >= ach_n || ach.off) return 0;
    pthread_mutex_lock(&ach_mu); int fresh = !ach_a[i].when; if (fresh) { ach_a[i].when = (long long)time(NULL); if (ach_a[i].want > 0) ach_a[i].have = ach_a[i].want; ach_q.q[ach_q.in % ACH_MAX] = i; __sync_synchronize(); ach_q.in++; ach_save(); } pthread_mutex_unlock(&ach_mu);
    if (fresh) fprintf(stderr, "mad2-ach: unlocked \"%s\" (%s)\n", ach_a[i].name, why);
    return fresh;
}
/* A mod's: also again after the mod was loaded anew. Returns its number or -1 */
static int ach_define(const char *id, const char *name, const char *text, int points, int want) {
    if (!*id || strlen(id) > 70 || strpbrk(id, "\t\r\n #")) return -1;
    pthread_mutex_lock(&ach_mu); int i = ach_find(id);
    if (i >= 0 && !ach_a[i].mod) i = -1;
    else if (i < 0 && ach_n < ACH_MAX) { i = ach_n; struct ach *a = &ach_a[i]; memset(a, 0, sizeof *a); a->id = strdup(id); a->mod = 1; a->name = a->text = ""; char *l = ach_line(id); if (l) ach_take(a, l + strlen(id) + 1); }
    if (i >= 0) { struct ach *a = &ach_a[i]; a->name = strdup(name); a->text = strdup(text); a->points = points; if (want > 0) a->want = want; __sync_synchronize(); if (i == ach_n) ach_n++; }
    pthread_mutex_unlock(&ach_mu); return i;
}
static void ach_progress(int i, int have) { if (i < 0 || !ach_a[i].mod || ach_a[i].when || ach_a[i].have == have) return; ach_a[i].have = have; ach.dirty = 1; if (ach_a[i].want > 0 && have >= ach_a[i].want) ach_give(i, "progress"); }

/* ---- the variables of the saved game: they are in global.bld, which stays loaded. All of them are looked up in one go, on a thread of its own */
static const char *const ach_gn[] = { "Progression_Stage", "Jeep_Complete", "Rites_Complete", "Morts_Complete", "Water_Caves_Complete", "WhooGloria_Complete", "Volcano_Complete", "Repair_Complete", "Fishing_Complete", "SlotMachineJackpot", "FixThePlane_State",
    "SavedStats_LongestFall", "SavedStats_CutscenesWatched", "SavedStats_CutscenesSkipped", "best_for_9", "MonkeyIDs", "Minigame Launch Mode", "Goal Failed", "Tournament Mode Active", "option_bonusHoles_disable", "DF_Minigames_Minigolf_Stop",
    "DF_Minigames_Minigolf_Hole_1", "DF_Minigames_Minigolf_Hole_2", "DF_Minigames_Minigolf_Hole_3",
    "VolcanoRave_BestDiff_Angel", "VolcanoRave_BestDiff_DanceLike", "VolcanoRave_BestDiff_Hulelam", "VolcanoRave_BestDiff_IkoIko", "VolcanoRave_BestDiff_Shango",
    "BestDifficulty_Diving", "BestDifficulty_Soccer", "BestDifficulty_HotDurian", "BestDifficulty_MusicalChairs", "BestDifficulty_JuicyJuicy", "BestDifficulty_Cardmatch", "BestDifficulty_VolcanoRave", "BestDifficulty_DrMelman", "BestDifficulty_AnimalChess" };
static const char *const ach_lv[19] = { 0, "01_IslandFever", "02_PrepareForLaunch", "03_BraveNewWild", "04_Waterhole", "05_PenguinSafari", "06_PlaneRepair", "07_RitesOfPassage", "08_JeepChase", "09_WooingGloria", "10_VolcanoRave", "11_MortsAdventures",
    "12_DamBusters", "13_Minigolf", "14_WaterCaves", "15_DrMelman", "16_MartyRace", "17_PenguinGetaway", "18_PrepareForLaunchPlane" };
enum { ACH_GN = sizeof ach_gn / sizeof *ach_gn, ACH_G = ACH_GN + 36 };
static struct { char name[48]; u32 o, s; } ach_g[ACH_G]; static volatile int ach_gready, ach_gbusy;
static u32 ach_vt_value, ach_vt_set, ach_vt_check, ach_vt_assign, ach_vt_flow, ach_vt_script, ach_f_platform, ach_f_award;
static void *ach_gscan(void *x) {
    (void)x; u32 top = g_heap_top - 0x100u; int found = 0;
    for (u32 a = 0x80000000u; a < top && ach_vt_value; a += 4) {
        u32 v = rd32(a); if (v != ach_vt_value && v != ach_vt_set) continue; u32 s = rd32(a + 8); if (s < 0x80000000u || s >= top) continue; const char *n = (const char *)xrc_mem + s;
        if (!memchr(n, 0, 48)) continue;
        for (int i = 0; i < ACH_G; i++) if (!ach_g[i].o && !strcmp(n, ach_g[i].name)) { ach_g[i].s = s; __sync_synchronize(); ach_g[i].o = a; found++; }
    }
    if (ach.lg) { fprintf(stderr, "mad2-ach: %d of %d variables of the saved game found\n", found, ACH_G); for (int i = 0; i < ACH_G; i++) if (!ach_g[i].o) fprintf(stderr, "mad2-ach: no %s\n", ach_g[i].name); }
    ach_gready = 1; ach_gbusy = 0; return NULL;
}
static u32 ach_go(const char *name) {      /* the object; 0 = not there */
    for (int i = 0; i < ACH_G; i++) if (!strcmp(ach_g[i].name, name)) { u32 o = ach_g[i].o; if (!o) return 0; if (o < g_heap_top - 0x40u && rd32(o + 8) == ach_g[i].s) return o; ach_gready = 0; return 0; }
    return 0;
}
static int ach_num(u32 v) { float f; memcpy(&f, &v, 4); s32 i = (s32)v; if (i > -(1 << 20) && i < 1 << 20) return i; return f == f && fabsf(f) < 1e9f ? (int)floorf(f) : 0; }      /* a variable holds an int or a float */
static int ach_gv(const char *name) { u32 o = ach_go(name); return o ? ach_num(rd32(o + 0x24)) : 0; }

/* ---- the scripts of the level: the checks to open, and those the tests look into */
enum { AW_SOCCER, AW_HIPPO, AW_RACE, AW_RACER, AW_DIVE, AW_GOLF, AW_CLINIC, AW_MATCH, AW_MONKEY, AW_GLORIA, AW_N };
static const char *const ach_ws[AW_N] = { "Soccer Master NEW GOALIES.ai", "HippoMaster.ai", "RaceController.ai", "EnemyRacer.ai", "Diving_BoardPlacement_QuickPlayMaster.ai", "golfBall_havok.ai", "DR_MEL_UI_controls.ai", "Match_Card_Game.ai", "MonkeyGallery_Monkey.ai", "Player_Gloria.ai" };
#define AW_MAX 128
static struct { u32 a[AW_MAX]; int n; u32 script; } ach_w[AW_N];
static struct { u32 s, name; } ach_seen[2048]; static int ach_nseen; static struct { int scripts, awards, opened; char what[400]; } ach_l;
static int ach_list(u32 l, u32 *d) { int n = l && t60_ok(l, 0x18) ? (int)rd32(l + 8) : 0; if (n <= 0 || n > 20000) return 0; *d = rd32(l + 0x14); return t60_ok(*d, 4u * (u32)n) ? n : 0; }
static u32 ach_first(u32 stack) { u32 d; return ach_list(stack, &d) == 1 ? rd32(d) : 0; }      /* the thing itself, not a part of it */
static int ach_wanted(u32 o) {      /* a step that gives an award or notes the best difficulty: its number, -1 for the second */
    if (ch_rd(o) != ach_vt_assign) return 0; u32 e = ach_first(ch_rd(o + 0x24)); if (!e || !t60_ok(e, 0x1c)) return 0;
    if (rd32(e + 0x18) == ach_f_award) { u32 st = ch_rd(ch_rd(o + 0x28) + 8), v = ch_rd(st + 0x20); return v && v < 1000 ? (int)v : 1000; }
    return !strncmp(ch_name(e), "BestDifficulty_", 15) ? -1 : 0;
}
static void ach_gates(u32 script, const char *name) {
    u32 d; int n = ach_list(ch_rd(script + 0x20), &d), golf = !strcasecmp(name, "golfBall_havok.ai"); if (!n) return;
    for (int i = 0; i < n; i++) { int w = ach_wanted(rd32(d + 4 * i)); if (w) { ach_l.awards++; size_t k = strlen(ach_l.what); if (k < sizeof ach_l.what - 8) snprintf(ach_l.what + k, sizeof ach_l.what - k, w < 0 ? " best" : " %d", w); } }
    for (int i = 0; i + 1 < n; i++) {
        u32 o = rd32(d + 4 * i); if (ch_rd(o) != ach_vt_check || !t60_ok(o, 0x34)) continue; u32 rel = rd32(o + 0x2c), to = rd32(o + 0x24), e = ach_first(rd32(o + 0x28)); if ((rel != 1 && rel != 5) || !e || !t60_ok(e, 0x18) || rd32(e + 0x14) != ach_f_platform) continue;
        u32 r = rd32(o + 0x30), lit = ch_rd(r + 8); if (ch_rd(r + 0x10) >= 0x80000000u && ch_rd(r + 0xc) != 0xffffffffu) continue; if (!t60_ok(lit, 0x24) || rd32(lit + 8) || rd32(lit + 0x20)) continue;      /* compared with 0, the Xbox */
        int from = i + 1, end = (int)to; if (to > (u32)n) end = n;
        if (rel == 5) { u32 g = rd32(d + 4 * (i + 1)); if (ch_rd(g) != ach_vt_flow) continue; from = (int)to; end = (int)ch_rd(g + 0x24); if (end > n || end < from) end = n; }      /* IF platform != 0: GOTO past it */
        int hit = golf && rel == 1; for (int k = from; k >= 0 && k < end && !hit; k++) hit = ach_wanted(rd32(d + 4 * k)) != 0;      /* the golf ball also has to notice that it touched the ground */
        if (!hit) continue;
        wr32(o + 0x2c, rel == 1 ? 2 : 3); ach_l.opened++;      /* == 0 becomes >= 0, != 0 becomes < 0: the 0 itself belongs to other steps as well */
        if (ach.lg) fprintf(stderr, "mad2-ach: %s step %d: opened (steps %d to %d)\n", name, i, from, end);
        if (ach.lg > 1) for (int k = i > 3 ? i - 3 : 0; k < end; k++) { u32 q = rd32(d + 4 * k), v = ch_rd(q), t = ach_first(ch_rd(q + (v == ach_vt_check ? 0x28 : 0x24))); if (v == ach_vt_check || v == ach_vt_assign) fprintf(stderr, "mad2-ach:   %d %s <%s> %x\n", k, v == ach_vt_check ? "if" : "set", ch_name(t), ch_rd(t + 0x24)); }
    }
}
static void ach_look(u32 a) {
    u32 s = t60_ok(a, 0x110) ? rd32(a + CH_SCRIPT) : 0; if (!s || !t60_ok(s, 0x24) || rd32(s) != ach_vt_script) return; const char *n = ch_base(ch_name(s));
    for (int i = 0; i < AW_N; i++) if (!strcasecmp(n, ach_ws[i]) && ch_rd(a + CH_VARS)) { int k = 0; while (k < ach_w[i].n && ach_w[i].a[k] != a) k++; if (k == ach_w[i].n && k < AW_MAX) { ach_w[i].a[ach_w[i].n++] = a; ach_w[i].script = s; } }
    u32 nm = rd32(s + 8); for (int i = 0; i < ach_nseen; i++) if (ach_seen[i].s == s && ach_seen[i].name == nm) return;
    if (ach_nseen < 2048) { ach_seen[ach_nseen].s = s; ach_seen[ach_nseen++].name = nm; ach_l.scripts++; ach_gates(s, n); }
}
static void ach_say(void) { for (int w = 0; w < AW_N; w++) for (int i = 0; i < ach_w[w].n && i < 6; i++) { u32 a = ach_w[w].a[i], d; int n = ach_list(rd32(a + CH_VARS), &d); fprintf(stderr, "mad2-ach:  %s %d of %d: <%s> %x state %d, %d variables at %x\n", ach_ws[w], i, ach_w[w].n, ch_name(a), a, ch_state(a), n, n ? rd32(d) : 0); } }
static u32 ach_actor(int w, int k) { u32 a = k < ach_w[w].n ? ach_w[w].a[k] : 0; return a && t60_ok(a, 0x110) && rd32(a + CH_SCRIPT) == ach_w[w].script && ch_rd(ach_w[w].script) == ach_vt_script ? a : 0; }
static u32 ach_vo(u32 a, const char *name) { u32 d; int n = a ? ach_list(rd32(a + CH_VARS), &d) : 0; for (int i = 0; i < n; i++) { u32 v = rd32(d + 4 * i); if (v && !strcmp(ch_name(v), name)) return v; } return 0; }      /* a variable of the script itself */
static int ach_v(int w, const char *name) { u32 o = ach_vo(ach_actor(w, 0), name); return o ? ach_num(rd32(o + 0x24)) : 0; }
static u32 ach_in(u32 p, const char *name, int depth) {      /* the variable of the level that this operand of a step means */
    if (p < 0x80000000u || !t60_ok(p, 0x28)) return 0; if (rd32(p) == ach_vt_value || rd32(p) == ach_vt_set) return !strcmp(ch_name(p), name) ? p : 0; if (depth > 3) return 0;
    if (rd32(p + 8) >= 0x80000000u) { u32 r = ach_in(rd32(p + 8), name, depth + 1); return r ? r : ach_in(rd32(p + 0x10), name, depth + 1); }
    u32 d; int n = ach_list(p, &d); for (int i = 0; i < n && i < 8; i++) { u32 r = ach_in(rd32(d + 4 * i), name, depth + 1); if (r) return r; } return 0;
}
static struct { int w; const char *name; u32 o; } ach_lvv[40]; static int ach_nlvv;
static u32 ach_lo(int w, const char *name) {      /* a variable of the level, found through a step of that script which uses it; once a level */
    if (!ach_actor(w, 0)) return 0; for (int i = 0; i < ach_nlvv; i++) if (ach_lvv[i].w == w && !strcmp(ach_lvv[i].name, name)) return ach_lvv[i].o;
    u32 d, r = 0; int n = ach_list(ch_rd(ach_w[w].script + 0x20), &d); for (int i = 0; i < n && !r; i++) { u32 o = rd32(d + 4 * i); for (u32 q = 0x24; q <= 0x34 && !r; q += 4) r = ach_in(ch_rd(o + q), name, 0); }
    if (ach_nlvv < 40) { ach_lvv[ach_nlvv].w = w; ach_lvv[ach_nlvv].name = name; ach_lvv[ach_nlvv++].o = r; } if (ach.lg) fprintf(stderr, "mad2-ach: %s of %s: %x\n", name, ach_ws[w], r); return r;
}
static int ach_l_(int w, const char *name) { u32 o = ach_lo(w, name); return o ? ach_num(rd32(o + 0x24)) : 0; }

/* ---- the tests. 1 = reached; have/want when there is something to count. They run on the game's thread; ach_level is counted up with every level opened */
static int ach_tick, ach_level; static double ach_clock;      /* the clock of the level, without the pause menu */
/* A randomized game (mods/randomizer.lua) keeps save_gameN.randomizer beside the save: there "..._Complete" and the stage of the story say which places are done, not which levels were played. The mod itself says when one was:
 * achievements.finished(id). */
static int ach_rando(void) {
    static int is, slot = -2; static double t; double c = mad2_cv_now_ms() / 1000.; if (slot == mad2_cv_open_slot && c < t) return is; slot = mad2_cv_open_slot; t = c + 1; if (slot < 0) return is = 0;
    char d[1024], p[1100]; mad2_save_dir(d, sizeof d); snprintf(p, sizeof p, "%s/save_game%d.randomizer", d, slot); struct stat sb; return is = !stat(p, &sb); }
static int ach_t_least(const char *arg, int *have, int *want) { if ((strstr(arg, "_Complete=") || !strncmp(arg, "Progression_Stage", 17)) && ach_rando()) return 0; char n[48]; const char *e = strchr(arg, '='); snprintf(n, sizeof n, "%.*s", (int)(e - arg), arg); int w = atoi(e + 1), v = ach_gv(n); if (w > 5) *have = v, *want = w; return v >= w; }
static int ach_t_hole(const char *arg, int *have, int *want) { (void)arg; if (ach_rando()) return 0; *want = 4; *have = !!ach_gv("Volcano_Complete") + !!ach_gv("Water_Caves_Complete") + !!ach_gv("Morts_Complete") + !!ach_gv("Fishing_Complete"); return *have == 4; }
static int ach_t_nine(const char *arg, int *have, int *want) { (void)arg; (void)have; (void)want; u32 o = ach_go("best_for_9"); int v = o ? ach_num(rd32(o + 0x24)) : 27; return v > 8 && v < 27; }      /* 27 is what it begins with */
static int ach_t_scenes(const char *arg, int *have, int *want) { *want = atoi(arg); *have = ach_gv("SavedStats_CutscenesWatched") - ach_gv("SavedStats_CutscenesSkipped"); return *have >= *want; }
static int ach_t_arcade(const char *arg, int *have, int *want) { (void)arg; *want = 0; *have = 0; for (int i = 0; i < ACH_GN; i++) if (!strncmp(ach_gn[i], "BestDifficulty_", 15)) { ++*want; *have += ach_gv(ach_gn[i]) >= 3; } return *have == *want; }
static int ach_t_monkeys(const char *arg, int *have, int *want) {      /* 100 places, -1 = still free; each number once (before a game is loaded they are all 0) */
    u32 o = ach_go("MonkeyIDs"), d; int n = o ? ach_list(ch_rd(o + 0x20), &d) : 0; unsigned char seen[128] = { 0 }; *want = atoi(arg); *have = 0;
    for (int i = 0; i < n; i++) { u32 v = rd32(d + 4 * i); int id = v ? (int)ch_rd(v + 0x24) : -1; if (id >= 0 && id < 128 && !seen[id]) { seen[id] = 1; ++*have; } }
    return *have >= *want;
}
static int ach_t_coins(const char *arg, int *have, int *want) {      /* "2,18" or "1-18": by the numbers of ach_lv */
    *have = *want = 0; int whole = 1;
    for (const char *p = arg; *p; ) {
        char *e; int a = (int)strtol(p, &e, 10), b = a; if (*e == '-') b = (int)strtol(e + 1, &e, 10); p = *e ? e + 1 : e;
        for (; a <= b && a < 19; a++) { char n[48]; snprintf(n, sizeof n, "%s_CoinValue", ach_lv[a]); int w = ach_gv(n); snprintf(n, sizeof n, "%s_Coin_Collected", ach_lv[a]); int h = ach_gv(n); *want += w; *have += h; if (h < w || (!w && a != 13)) whole = 0; }
    }
    return whole && *want > 0;
}
static int ach_t_soccer(const char *arg, int *have, int *want) {
    (void)arg; (void)have; (void)want; const int w = AW_SOCCER; if (!ach_actor(w, 0) || ach_v(w, "target score") != 7 || ach_v(w, "team 1 score") != 7 || ach_v(w, "team 2 score")) return 0;
    return ach_l_(w, "Soccer Players") == 1 && ach_l_(w, "Soccer AI Difficulty") == 2 && ach_l_(w, "Player 1 Team ID") == 0 && ach_l_(w, "Enemy Team ID") > 0;
}
static int ach_t_juicy(const char *arg, int *have, int *want) {
    static int level, was, ok, lost; (void)arg; const int w = AW_HIPPO; *want = 3; *have = 0; if (!ach_actor(w, 0) || !ach_gv("Minigame Launch Mode")) return 0;
    int r = ach_l_(w, "Game Round"), l = ach_gv("Goal Failed") > 0; if (level != ach_level || r < was) { level = ach_level; ok = r == 0; lost = 0; } was = r;
    if (l && !lost) ok = r == 0;      /* a lost first round is a new start */
    lost = l; if (!l) for (int i = 0; i < ach_w[AW_GLORIA].n; i++) { u32 a = ach_actor(AW_GLORIA, i), v = ach_vo(a, "pepper charge state"); if (v && rd32(v + 0x24)) ok = 0; }
    if (!ok || ach_l_(w, "Hungry Hippos AI Difficulty") != 2) return 0; *have = r > 3 ? 3 : r; return r >= 3;
}
static int ach_t_race(const char *arg, int *have, int *want) {
    static int level, was; static double t0; (void)arg; (void)have; (void)want; if (!ach_actor(AW_RACE, 0) || !ach_actor(AW_RACER, 0)) return 0; if (level != ach_level) { level = ach_level; was = 0; t0 = -1; }
    u32 v = ach_vo(ach_actor(AW_RACER, 0), "RaceStart"); int on = v && rd32(v + 0x24); if (on && !was) { t0 = ach_clock; if (ach.lg) fprintf(stderr, "mad2-ach: the race has begun\n"); } was = on;
    if (t0 < 0 || ach_l_(AW_RACE, "RaceWinner") != 777) return 0; double t = ach_clock - t0; t0 = -1; fprintf(stderr, "mad2-ach: race won in %.2f s\n", t); return t < 93;
}
static int ach_t_diving(const char *arg, int *have, int *want) {
    static int level, last, sum; const int w = AW_DIVE; *want = atoi(arg); *have = 0; if (!ach_actor(w, 0) || !ach_gv("Minigame Launch Mode") || ach_gv("Tournament Mode Active") > 0) return 0;
    int k = ach_l_(w, "dive index"), n = ach_v(w, "number of dives"), total = 0; if (level != ach_level || k < last) { level = ach_level; sum = 0; } last = k;
    u32 r = ach_vo(ach_actor(w, 0), "total score value scratch"), o = r ? ch_rd(r + 0x24) : 0; if (o >= 0x80000000u && t60_ok(o, 0x28)) total = ach_num(rd32(o + 0x24)); if (ach.lg > 1 && ach_tick % 300 == 0) fprintf(stderr, "mad2-ach:  diving: dive %d of %d, total %x at %x (%d)\n", k, n, o ? rd32(o + 0x24) : 0, o, total); if (n == 4 && k >= 1 && k <= 4 && total > sum && total <= 1000) { sum = total; if (ach.lg) fprintf(stderr, "mad2-ach: diving, %d points after %d dives, %d players, difficulty %d\n", total, k, ach_v(w, "number of players"), ach_l_(w, "Diving Difficulty")); }
    if (ach_v(w, "number of players") != 1 || ach_l_(w, "Diving Difficulty") != 2) return 0; *have = sum; return k >= 4 && sum >= *want;
}
static int ach_t_clinic(const char *arg, int *have, int *want) { const int w = AW_CLINIC; *want = atoi(arg); *have = 0; if (!ach_actor(w, 0) || (*want > 7 && (!ach_gv("Minigame Launch Mode") || ach_l_(w, "Card Match AI Difficulty") != 2))) return 0; *have = ach_l_(w, "Achievement Counter"); if (*have > *want) *have = *want; return *want > 7 && *have >= *want; }
static int ach_t_match(const char *arg, int *have, int *want) {      /* on hard the first round is level 3 */
    static int level, was, ok; const int w = AW_MATCH; *want = atoi(arg); *have = 0; if (!ach_actor(w, 0) || !ach_gv("Minigame Launch Mode") || ach_gv("Tournament Mode Active") > 0) return 0;
    int g = ach_l_(w, "Game Level"), l = ach_gv("Goal Failed") > 0; if (level != ach_level || g < was) { level = ach_level; ok = 1; } was = g; if (l && g > 3) ok = 0; if (!ok || g < 3 || ach_l_(w, "Multi_Player_on") || ach_l_(w, "Card Match AI Difficulty") < 2) return 0;
    *have = g - 3 > *want ? *want : g - 3; return g - 3 >= *want;
}
static int ach_t_golf(const char *arg, int *have, int *want) {      /* the putts of every hole of one course, hole by hole (each may be a level of its own) */
    static int hole, sum[4], cheat, was; static const int par[12] = { 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4 }; const int w = AW_GOLF; (void)arg; (void)have; (void)want; if (!ach_actor(w, 0)) return 0;
    int k = ach_l_(w, "Current_Hole"), on = 0; if (ach_gv("DF_Minigames_Minigolf_Stop") == 2) cheat = 1; for (int i = 0; i < ach_w[w].n; i++) { u32 v = ach_vo(ach_actor(w, i), "state_standings_hole"); if (v && rd32(v + 0x24)) on = 1; }
    if (k == 1 && hole != 1) { hole = 0; memset(sum, 0, sizeof sum); cheat = ach_gv("DF_Minigames_Minigolf_Stop") == 2; }
    int edge = on && !was; was = on; if (!edge || k < 1 || k > 12) return 0; if (k == 1) { hole = 0; memset(sum, 0, sizeof sum); } if (k != hole + 1) { hole = 99; return 0; } hole = k;
    u32 o = ach_lo(w, "Golf_Putts_This_Hole"), d; int n = o ? ach_list(ch_rd(o + 0x20), &d) : 0, p = 0, best = 0; for (int i = 0; i < n && i < 4; i++) sum[i] += ach_num(ch_rd(rd32(d + 4 * i) + 0x24));
    for (int i = 0; i < k; i++) p += par[i]; for (int i = 0; i < 4; i++) if (sum[i] >= k && (!best || sum[i] < best)) best = sum[i];
    int all = 9; if (!ach_gv("option_bonusHoles_disable")) all += (ach_gv("DF_Minigames_Minigolf_Hole_1") >= 1) + (ach_gv("DF_Minigames_Minigolf_Hole_2") >= 1) + (ach_gv("DF_Minigames_Minigolf_Hole_3") == 2);
    if (ach.lg) fprintf(stderr, "mad2-ach: golf, hole %d of %d: best %d, par %d%s\n", k, all, best, p, cheat ? ", with the ball stop" : ""); return k == all && k >= 11 && best && best < p && !cheat;
}
static int ach_t_any(int w, const char *a, const char *b) { for (int i = 0; i < ach_w[w].n; i++) { u32 o = ach_actor(w, i), v = ach_vo(o, a); if (v && ach_num(rd32(v + 0x24)) > 0) return 1; if (b && (v = ach_vo(o, b)) && ach_num(rd32(v + 0x24)) > 0) return 1; } return 0; }
static int ach_t_banana(const char *arg, int *have, int *want) { (void)arg; (void)have; (void)want; return ach_t_any(AW_MONKEY, "eating banana", 0); }
static int ach_t_pepper(const char *arg, int *have, int *want) { (void)arg; (void)have; (void)want; return ach_t_any(AW_GLORIA, "got pepper", "pepper charge state"); }

/* MAD2_ACH_VARS="Player_Gloria.ai:got pepper=1@1800;...": test, that variable of the script (or of the level, when the script has none of that name) once, at that step of the level */
static void ach_testvars(void) {
    static const char *e; static int known; if (!known) { known = 1; e = getenv("MAD2_ACH_VARS"); } if (!e) return;
    for (const char *p = e; p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : 0) {
        char f[64], n[64]; int v, at; if (sscanf(p, "%63[^:;]:%63[^=;]=%d@%d", f, n, &v, &at) != 4 || at != ach_tick) continue;
        for (int w = 0; w < AW_N; w++) if (!strcasecmp(f, ach_ws[w])) { u32 o = ach_vo(ach_actor(w, 0), n); if (!o) o = ach_lo(w, strdup(n)); fprintf(stderr, "mad2-ach: test, %s of %s at %x = %d\n", n, f, o, v); if (o) wr32(o + 0x24, (u32)v); }
    }
}
/* ---- at work */
static void ach_setup(void) {
    static const struct ach own[] = {
#define A(id, name, text, points, award, test, arg) { id, name, text, points, award, test, arg, 0, 0, 0, 0 },
#include "native_achlist.h"
#undef A
    };
    const char *e = getenv("MAD2_ACH"), *l = getenv("MAD2_ACH_LOG"); ach.off = e && *e == '0'; ach.lg = l ? atoi(l) : 0; memcpy(ach_a, own, sizeof own); ach_n = ach_mad2 = sizeof own / sizeof *own; ach_path(); ach_load(); ach.ready = 1;
}
static void ach_init(void) { static pthread_once_t once = PTHREAD_ONCE_INIT; pthread_once(&once, ach_setup); }
static int ach_foreign(void) {      /* the first game's levels are played inside this game's */
    if (mad2_ml.on) return 1; char l[96]; pthread_mutex_lock(&mad2_cv_lvl_mu); snprintf(l, sizeof l, "%s", mad2_cv_level); pthread_mutex_unlock(&mad2_cv_lvl_mu);
    int m = mad2_m1_mode(0); return m && m != 4 && m != 6 && (!strncasecmp(l, "golf", 4) || !strncasecmp(l, "Volcano", 7) || strcasestr(l, "HotDurian"));
}
void mad2_ach_set(u32 n) {      /* a script has set System.Game Achievement */
    ach_init(); if (ach.off || !n || ach_foreign()) return; if (ach.lg) fprintf(stderr, "mad2-ach: the game gives number %u\n", n);
    for (int i = 0; i < ach_mad2; i++) if (ach_a[i].award == (int)n) { char w[32]; snprintf(w, sizeof w, "the game, %u", n); ach_give(i, w); }
}
static void mad2_ach_service(XCtx *c) {      /* before every handleEvents of the main loop, on the game's thread */
    static unsigned loads; static u32 mgr, seen; static double was; ach_init(); if (ach.off) return; ch_init();
    if (!ach_vt_script) {
        const char *S = "ScriptInfoLib.dll"; static const char *const g[8] = { "??_7ValueInfo@TFBScriptInfo@Gap@@6B@", "??_7ScriptSet@TFBScriptInfo@Gap@@6B@", "??_7OpCheckValue@TFBScriptInfo@Gap@@6B@", "??_7OpSetValue@TFBScriptInfo@Gap@@6B@", "??_7OpFlow@TFBScriptInfo@Gap@@6B@",
            "?getPlatformToVariant@System@TFBScriptInfo@Gap@@ABEPBVigMetaObject@Core@3@AAVScriptVariant@23@@Z", "?setAchievementFromVariant@System@TFBScriptInfo@Gap@@AAE_NABVScriptVariant@23@@Z", "??_7ScriptInfo@TFBScriptInfo@Gap@@6B@" };
        u32 *to[8] = { &ach_vt_value, &ach_vt_set, &ach_vt_check, &ach_vt_assign, &ach_vt_flow, &ach_f_platform, &ach_f_award, &ach_vt_script }; for (int i = 0; i < 8; i++) if (!(*to[i] = mad2_oob_export(S, g[i]))) { fprintf(stderr, "mad2-ach: no %s\n", g[i]); ach.off = 1; return; }
        for (int i = 0; i < ACH_G; i++) if (i < ACH_GN) snprintf(ach_g[i].name, sizeof ach_g[i].name, "%s", ach_gn[i]); else snprintf(ach_g[i].name, sizeof ach_g[i].name, "%s_%s", ach_lv[1 + (i - ACH_GN) / 2], (i - ACH_GN) & 1 ? "CoinValue" : "Coin_Collected");
    }
    if (loads != (unsigned)mad2_cv_loads || mgr != mad2_place_mgr) {      /* another level */
        if (ach.lg && ach_l.scripts) fprintf(stderr, "mad2-ach: left a level with %d scripts, %d awards (%s ), %d checks opened\n", ach_l.scripts, ach_l.awards, ach_l.what, ach_l.opened);
        loads = (unsigned)mad2_cv_loads; mgr = mad2_place_mgr; ach_level++; ach_tick = 0; ach_nseen = ach_nlvv = 0; memset(&ach_l, 0, sizeof ach_l); for (int i = 0; i < AW_N; i++) ach_w[i].n = 0; ach_clock = 0; was = mad2_game_clock; return;
    }
    if (!mad2_place_mgr || !mad2_ch.ready || seen == t60_ticks) return; seen = t60_ticks; ach_tick++;
    { double now = mad2_game_clock; if (now > was && now < was + 1 && !mad2_paused()) ach_clock += now - was; was = now; }
    if (ach_tick < 60 ? ach_tick % 4 == 1 : ach_tick % 60 == 0) { ch_sp = (c->esp - 0x800) & ~15u; int o = ach_l.scripts; for (int i = 0; i < AW_N; i++) ach_w[i].n = 0; ch_walk(ach_look); if (ach.lg && o != ach_l.scripts) fprintf(stderr, "mad2-ach: %s: %d scripts, %d awards (%s ), %d checks opened\n", mad2_cv_level, ach_l.scripts, ach_l.awards, ach_l.what, ach_l.opened); }
    if (ach.lg > 1 && ach_tick % 300 == 0) ach_say();
    ach_testvars();
    if (!ach_gready && !ach_gbusy && ach_tick > 120) { static int tries; if (tries++ < 20) { ach_gbusy = 1; for (int i = 0; i < ACH_G; i++) ach_g[i].o = 0; pthread_t t; if (pthread_create(&t, NULL, ach_gscan, NULL)) ach_gbusy = 0; else pthread_detach(t); } }
    if (ach.dirty && mad2_game_clock != ach.saved && ach_tick % 300 == 0) { ach.saved = mad2_game_clock; pthread_mutex_lock(&ach_mu); ach_save(); pthread_mutex_unlock(&ach_mu); }
    { static int done; const char *g = getenv("MAD2_ACH_GIVE"); if (g && !done && mad2_game_clock > 20) { done = 1; char b[400]; snprintf(b, sizeof b, "%s", g); for (char *q = strtok(b, ","); q; q = strtok(NULL, ",")) ach_give(ach_find(q), "a test"); } }
    if (!ach_gready || ach_foreign()) return; int play = mad2_in_play() && ach_tick > 180 && strncasecmp(mad2_cv_level, "title", 5);      /* (the title looks into every saved game) */
    for (int i = 0; i < ach_mad2; i++) {
        struct ach *a = &ach_a[i]; if (!a->test || (a->when && !a->want)) continue;
        int own = a->test == ach_t_soccer || a->test == ach_t_juicy || a->test == ach_t_race || a->test == ach_t_diving || a->test == ach_t_clinic || a->test == ach_t_match || a->test == ach_t_golf || a->test == ach_t_banana || a->test == ach_t_pepper;      /* what lasts a moment is looked at in every step */
        if (own ? a->when != 0 : !play || (ach_tick + i) % 32) continue; int h = 0, n = 0, ok = a->test(a->arg, &h, &n); if (n > 0) a->have = h > n ? n : h, a->want = n; if (ok && !a->when) ach_give(i, "looked up");
    }
}
/* ---- for mods: the table `achievements` (docs/MODS.md) */
static int lua_ach_define(lua_State *L) {      /* achievements.define{ id = "my_mod.first", name = "...", text = "...", points = 5, want = 10 } */
    luaL_checktype(L, 1, LUA_TTABLE); const char *s[3]; static const char *const k[3] = { "id", "name", "text" }; ach_init();
    for (int i = 0; i < 3; i++) { lua_getfield(L, 1, k[i]); s[i] = lua_tostring(L, -1); if (!s[i]) return luaL_error(L, "achievements.define: %s is missing", k[i]); }
    lua_getfield(L, 1, "points"); int p = (int)lua_tointeger(L, -1); lua_getfield(L, 1, "want"); int w = (int)lua_tointeger(L, -1);
    if (ach_define(s[0], s[1], s[2], p, w) < 0) return luaL_error(L, "achievements.define: \"%s\" cannot be used (taken by the game, or it has spaces or a #)", s[0]); return 0;
}
static int ach_arg(lua_State *L) { ach_init(); const char *s = luaL_checkstring(L, 1); int i = ach_find(s); if (i < 0) return luaL_error(L, "achievements: no \"%s\"", s); return i; }
static int ach_own_arg(lua_State *L) { int i = ach_arg(L); if (!ach_a[i].mod) return luaL_error(L, "achievements: \"%s\" is the game's own", ach_a[i].id); return i; }
static int lua_ach_unlock(lua_State *L) { lua_pushboolean(L, ach_give(ach_own_arg(L), "a mod")); return 1; }
static int lua_ach_progress(lua_State *L) { int i = ach_own_arg(L); if (!lua_isnoneornil(L, 2)) ach_progress(i, (int)luaL_checknumber(L, 2)); lua_pushinteger(L, ach_a[i].have); return 1; }
static int lua_ach_finished(lua_State *L) { int i = ach_find(luaL_checkstring(L, 1)); if (i >= 0 && !ach_a[i].mod && (ach_a[i].test == ach_t_least || ach_a[i].test == ach_t_hole) && ach_rando()) ach_give(i, "randomizer"); return 0; }
static int lua_ach_get(lua_State *L) {
    const struct ach *a = &ach_a[ach_arg(L)]; lua_newtable(L); lua_pushstring(L, a->id); lua_setfield(L, -2, "id"); lua_pushstring(L, a->name); lua_setfield(L, -2, "name"); lua_pushstring(L, a->text); lua_setfield(L, -2, "text"); lua_pushinteger(L, a->points); lua_setfield(L, -2, "points");
    lua_pushinteger(L, a->have); lua_setfield(L, -2, "have"); lua_pushinteger(L, a->want); lua_setfield(L, -2, "want"); if (a->when) { lua_pushinteger(L, (lua_Integer)a->when); lua_setfield(L, -2, "unlocked"); } return 1;
}
static int lua_ach_list(lua_State *L) { ach_init(); int n = ach_n; lua_newtable(L); for (int i = 0; i < n; i++) { lua_pushstring(L, ach_a[i].id); lua_rawseti(L, -2, i + 1); } return 1; }
static void mad2_lua_ach_open(lua_State *L) { static const luaL_Reg f[] = { {"define", lua_ach_define}, {"unlock", lua_ach_unlock}, {"finished", lua_ach_finished}, {"progress", lua_ach_progress}, {"get", lua_ach_get}, {"list", lua_ach_list}, {NULL, NULL} }; luaL_newlib(L, f); }
/* ---- on the screen: a notice, and the page in the menu */
static u32 ach_cup(const struct ach *a) { return a->points >= 30 ? 0xffffd24au : a->points >= 10 ? 0xffd8dee8u : 0xffd99a62u; }      /* gold, silver, bronze by its points */
/* The notice has its own letters, made for the height of the picture. */
static struct { struct nk_font_atlas atlas; struct nk_font *name, *text; u32 tex, cup, dev, h; int cup_n; } ach_f;
static void ach_f_free(void) { if (ach_f.tex) { mad2_menu_dx_release(ach_f.tex); nk_font_atlas_clear(&ach_f.atlas); } if (ach_f.cup) mad2_menu_dx_release(ach_f.cup); memset(&ach_f, 0, sizeof ach_f); }
static int ach_f_make(u32 dev, u32 h) {
    if (ach_f.tex && ach_f.dev == dev && ach_f.h == h) return 1; ach_f_free(); if (!g_lua.dev) g_lua.dev = dev;
    float k = h / 480.f; int w = 0, hh = 0; nk_font_atlas_init_default(&ach_f.atlas); nk_font_atlas_begin(&ach_f.atlas); ach_f.name = ui_font_add(&ach_f.atlas, 1, floorf(16 * k + .5f)); ach_f.text = ui_font_add(&ach_f.atlas, 0, floorf(11.5f * k + .5f));
    const void *im = nk_font_atlas_bake(&ach_f.atlas, &w, &hh, NK_FONT_ATLAS_RGBA32); u32 t = im ? mad2_lua_create_rgba_texture(w, hh, im) : 0; if (!t) { nk_font_atlas_clear(&ach_f.atlas); memset(&ach_f, 0, sizeof ach_f); return 0; }
    struct nk_draw_null_texture none; nk_font_atlas_end(&ach_f.atlas, nk_handle_ptr((void *)(uintptr_t)t), &none); ach_f.tex = t; ach_f.dev = dev; ach_f.h = h;
    int n = ach_f.cup_n = (int)floorf(40 * k + .5f); unsigned char *px = malloc((size_t)n * n * 4); if (px) { ui_cup(px, n); ach_f.cup = mad2_lua_create_rgba_texture(n, n, px); free(px); } return 1;
}
static const char *ach_rune(const char *s, nk_rune *r) { int n = nk_utf_decode(s, r, (int)strlen(s)); return s + (n > 0 ? n : 1); }
static float ach_width(const struct nk_font *f, const char *s) { float w = 0; for (nk_rune r; *s; ) { s = ach_rune(s, &r); w += nk_font_find_glyph(f, r)->xadvance; } return w; }
static void ach_draw_text(u32 dev, const struct nk_font *f, float x, float y, const char *s, u32 col) {
    Mad2LuaTexVertex v[6 * 200]; int n = 0; mad2_lua_hud_use_textured(dev, ach_f.tex);
    for (nk_rune r; *s && n + 6 <= 6 * 200; ) { s = ach_rune(s, &r); const struct nk_font_glyph *g = nk_font_find_glyph(f, r); if (g->w > 0) mad2_lua_text_quad(v, &n, floorf(x + g->x0 + .5f) - .5f, floorf(y + g->y0 + .5f) - .5f, floorf(g->x1 - g->x0 + .5f), floorf(g->y1 - g->y0 + .5f), g->u0, g->v0, g->u1, g->v1, col); x += g->xadvance; }
    if (n) mad2_lua_hud_draw_tex(dev, MAD2_D3DPT_TRIANGLELIST, v, (unsigned)n, (unsigned)(n / 3));
}
static void ach_fit(const struct nk_font *f, char *s, size_t size, float room) {      /* too long (a mod's): cut with ... */
    if (ach_width(f, s) <= room) return; size_t n = strlen(s); while (n > 0) { do n--; while (n > 0 && (s[n] & 0xc0) == 0x80); if (n + 4 > size) continue; strcpy(s + n, "..."); if (ach_width(f, s) <= room) return; s[n] = 0; }
}
/* hud.write(x, y, text[, color[, big]]) for mods, inside on_hud: the letters of the notices, sharp at every size of the picture. hud.write_size(text[, big]) = width, height */
static u32 ach_pic_h(void) { static u32 r[8]; return g_lua.dev && !gfx_call(g_lua.dev, 48, 2, GP(r), 0, 0, 0, 0, 0, 0, 0) && r[3] >= 64 ? r[3] : 0; }      /* GetViewport */
static int lua_hud_write_size(lua_State *L) {
    const char *s = luaL_checkstring(L, 1); u32 h = ach_pic_h(); if (!h || !ach_f_make(g_lua.dev, h)) { lua_pushnumber(L, 0); lua_pushnumber(L, 0); return 2; }
    const struct nk_font *f = lua_toboolean(L, 2) ? ach_f.name : ach_f.text; lua_pushnumber(L, ach_width(f, s)); lua_pushnumber(L, f->info.height); return 2; }
static int lua_hud_write(lua_State *L) {
    float x = (float)luaL_checknumber(L, 1), y = (float)luaL_checknumber(L, 2); const char *s = luaL_checkstring(L, 3); u32 col = mad2_lua_color(L, 4, 0xFFFFFFFFu), h; if (!g_lua.in_hud_draw || !(h = ach_pic_h()) || !ach_f_make(g_lua.dev, h)) return 0;
    ach_draw_text(g_lua.dev, lua_toboolean(L, 5) ? ach_f.name : ach_f.text, floorf(x + .5f), floorf(y + .5f), s, col); return 0; }
static void mad2_ach_hud(u32 dev, u32 w, u32 h, double dt) {
    ach_init(); if (ach_q.out == ach_q.in || w < 64 || h < 64) return; if (!ach.notices) { ach_q.out = ach_q.in; return; }
    int many = ach_q.in - ach_q.out, all = many > 3; static int sum; if (ach_q.t <= 0) { if (ach_q.t == 0) ach_q.t = -1.5; sum = all ? many : 0; } ach_q.t += dt > .1 ? .1 : dt; if (ach_q.t <= 0) { if (ach_q.t == 0) ach_q.t = .001; if (ach_q.t < 0) return; }      /* a moment later: a loaded game brings many at once */
    const struct ach *a = &ach_a[ach_q.q[ach_q.out % ACH_MAX]]; const double in = .35, stay = 5; double t = ach_q.t; if (t > in * 2 + stay) { ach_q.out += sum ? sum : 1; ach_q.t = 0; return; }
    if (!ach_f_make(dev, h)) return;
    float k = h / 480.f, f = (float)(t < in ? t / in : t > in + stay ? (in * 2 + stay - t) / in : 1); f = f * f * (3 - 2 * f); char n[200], d[300], top[64]; snprintf(n, sizeof n, "%s", a->name); snprintf(d, sizeof d, "%s", a->text); snprintf(top, sizeof top, "Achievement unlocked  \302\267  %d", a->points);
    if (sum) { snprintf(top, sizeof top, "Achievements"); snprintf(n, sizeof n, "%d unlocked", sum); snprintf(d, sizeof d, "Your saved game has already reached them."); }
    const float pad = floorf(10 * k), room = w - 100 * k, cup = (float)ach_f.cup_n, hs = ach_f.text->info.height, hn = ach_f.name->info.height; ach_fit(ach_f.name, n, sizeof n, room); ach_fit(ach_f.text, d, sizeof d, room);
    float ww = ach_width(ach_f.name, n), x2 = ach_width(ach_f.text, d), x3 = ach_width(ach_f.text, top); if (ww < x2) ww = x2; if (ww < x3) ww = x3; if (ww < 150 * k) ww = 150 * k; ww = floorf(ww + pad * 3 + cup + pad / 2);
    const float gap = floorf(2 * k), box = pad * 2 + hs * 2 + hn + gap * 2 - floorf(4 * k), bar = floorf(3 * k), x = floorf((w - ww) / 2), y = floorf(-box + (box + 10 * k) * f), tx = x + pad * 2 + cup; float ty = y + pad - floorf(2 * k); const u32 col = sum ? 0xffffd24au : ach_cup(a);
    Mad2LuaHudState st; mad2_lua_begin_hud(dev, (int)w, (int)h, &st);
    mad2_lua_draw_rect_raw(dev, x - .5f, y - .5f, ww, box, 0xe8141c28u); mad2_lua_draw_rect_raw(dev, x - .5f, y - .5f, bar, box, col);
    if (ach_f.cup) mad2_lua_draw_tex_quad_raw(dev, ach_f.cup, x + pad + floorf(bar / 2) - .5f, y + floorf((box - cup) / 2) - .5f, cup, cup, 0, 0, 1, 1, col);
    ach_draw_text(dev, ach_f.text, tx, ty, top, 0xffffd860u); ty += hs + gap; ach_draw_text(dev, ach_f.name, tx, ty, n, 0xffffffffu); ty += hn + gap; ach_draw_text(dev, ach_f.text, tx, ty, d, 0xffc8d0dcu);
    mad2_lua_end_hud(dev, &st);
}
/* one line of a text that is not wider than w; gives back where the next one starts */
static const char *ach_wrap(const struct nk_user_font *f, const char *s, float w, int *len) {
    const char *end = s, *p = s; for (;;) { while (*p && *p != ' ') p++; if (end != s && f->width(f->userdata, f->height, s, (int)(p - s)) > w) break; end = p; if (!*p) break; p++; }
    *len = (int)(end - s); while (*end == ' ') end++; return end;
}
static void ach_row(struct nk_context *ctx, const struct ach *a) {
    const struct nk_user_font *f = ctx->style.font, *fb = g_menu.bold ? &g_menu.bold->handle : f; struct nk_command_buffer *cv = nk_window_get_canvas(ctx); const float left = 50, right = 130;
    float wide = nk_window_get_content_region(ctx).w - 2 * ctx->style.window.group_padding.x, tw = wide - left - 12; int lines = 0, l; for (const char *s = a->text; *s && lines < 4; lines++) s = ach_wrap(f, s, tw, &l);
    const int bar = !a->when && a->want > 1; const float lh = f->height + 2, h = 8 + lh + 2 + lines * lh + (bar ? 9 : 0) + 7; struct nk_rect r; nk_layout_row_dynamic(ctx, h < 48 ? 48 : h, 1); if (!nk_widget(&r, ctx)) return; wide = r.w;
    u32 c = ach_cup(a); struct nk_color got = nk_rgb(c >> 16 & 255, c >> 8 & 255, c & 255), bg = a->when ? nk_rgb(54, 56, 62) : nk_rgb(42, 42, 42), none = nk_rgba(0, 0, 0, 0); char b[64] = "";
    nk_fill_rect(cv, r, 3, bg); if (a->when) nk_fill_rect(cv, nk_rect(r.x, r.y, 3, r.h), 0, got);
    if (g_menu.cup_tex) { struct nk_image im = nk_image_ptr((void *)(uintptr_t)g_menu.cup_tex); nk_draw_image(cv, nk_rect(r.x + 11, r.y + (r.h - 30) / 2, 30, 30), &im, a->when ? got : nk_rgb(84, 84, 84)); }
    float y = r.y + 8; nk_draw_text(cv, nk_rect(r.x + left, y, wide - left - right - 8, f->height), a->name, (int)strlen(a->name), fb, none, a->when ? nk_rgb(255, 255, 255) : nk_rgb(176, 176, 176));
    if (a->when) { time_t t = (time_t)a->when; struct tm *m = localtime(&t); if (m) strftime(b, sizeof b, "%Y-%m-%d", m); } else if (bar) snprintf(b, sizeof b, "%d / %d", a->have, a->want);
    char p[96]; snprintf(p, sizeof p, "%s%s%d", b, *b ? "   " : "", a->points); float pw = f->width(f->userdata, f->height, p, (int)strlen(p)); nk_draw_text(cv, nk_rect(r.x + wide - 10 - pw, y, pw + 2, f->height), p, (int)strlen(p), f, none, a->when ? got : nk_rgb(150, 150, 150));
    y += lh + 2; for (const char *s = a->text; *s && lines-- > 0; y += lh) { const char *e = ach_wrap(f, s, tw, &l); nk_draw_text(cv, nk_rect(r.x + left, y, tw + 4, f->height), s, l, f, none, a->when ? nk_rgb(205, 208, 214) : nk_rgb(140, 140, 140)); s = e; }
    if (bar) { float full = wide - left - 12, part = full * (a->have > a->want ? a->want : a->have) / a->want; nk_fill_rect(cv, nk_rect(r.x + left, y + 3, full, 4), 2, nk_rgb(28, 28, 28)); if (part > 0) nk_fill_rect(cv, nk_rect(r.x + left, y + 3, part, 4), 2, nk_rgb(150, 130, 70)); }
}
static void mad2_ach_page(struct nk_context *ctx) {
    ach_init(); static int show; int have = 0, pts = 0, all = 0, mods = 0, n = ach_n; for (int i = 0; i < n; i++) { all += ach_a[i].points; if (ach_a[i].when) have++, pts += ach_a[i].points; }
    if (!g_menu.cup_tex && g_menu.scale > 0) { int k = (int)floorf(30 * g_menu.scale + .5f); unsigned char *px = malloc((size_t)k * k * 4); if (px) { ui_cup(px, k); if (!g_lua.dev) g_lua.dev = g_menu.dev; g_menu.cup_tex = mad2_lua_create_rgba_texture(k, k, px); free(px); } }
    char b[400]; nk_layout_row_dynamic(ctx, 22, 1); snprintf(b, sizeof b, "%d of %d unlocked, %d of %d points", have, n, pts, all); nk_label_colored(ctx, b, NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    { nk_size v = (nk_size)have; nk_layout_row_dynamic(ctx, 12, 1); nk_progress(ctx, &v, (nk_size)(n ? n : 1), NK_FIXED); }
    nk_layout_row_dynamic(ctx, 24, 4); static const char *const what[3] = { "All", "Unlocked", "Still to get" }; for (int i = 0; i < 3; i++) if (nk_option_label(ctx, what[i], show == i)) show = i;
    { nk_bool on = ach.notices; nk_checkbox_label(ctx, "Notices", &on); if (!on != !ach.notices) { pthread_mutex_lock(&ach_mu); ach.notices = on; ach_save(); pthread_mutex_unlock(&ach_mu); } }
    if (ach.off) { nk_layout_row_dynamic(ctx, 18, 1); nk_label(ctx, "Switched off (MAD2_ACH=0).", NK_TEXT_LEFT); }
    for (int i = 0; i < n; i++) {
        const struct ach *a = &ach_a[i]; if ((show == 1 && !a->when) || (show == 2 && a->when)) continue; if (i >= ach_mad2 && !mods++) { nk_layout_row_dynamic(ctx, 22, 1); nk_label_colored(ctx, "From mods", NK_TEXT_LEFT, nk_rgb(255, 215, 90)); }
        ach_row(ctx, a);
    }
}
#endif
