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
struct ach { const char *id, *name, *text; int points, award; int (*test)(const char *arg, int *have, int *want); const char *arg; long long when; int have, want, mod, m1, active, fromline; char owner[64]; unsigned defseq; long long keep; };      /* mod: made by a mod; owner/active track the loaded mod; defseq orders reload re-registration; m1: of the first game's minigames, only listed with the player's copy of it. keep: a count or a set of bits that no saved game knows, kept in the file */
static struct ach ach_a[ACH_MAX]; static volatile int ach_n; static int ach_mad2;      /* the first ach_mad2 are the game's own */
static unsigned ach_defseq;
static pthread_mutex_t ach_mu = PTHREAD_MUTEX_INITIALIZER;
static struct { int off, notices, lg, dirty, ready; double saved; char file[1200]; char *others; } ach = { .notices = 1 };
static struct { int q[ACH_MAX]; volatile int in, out; double t; } ach_q;      /* waiting to be shown */

/* ---- the file: "id <tab> seconds since 1970 <tab> have <tab> want <tab> keep", 0 seconds = not yet; lines of mods that are not there today are kept as they are */
static int ach_find(const char *id) { for (int i = 0; i < ach_n; i++) if (!strcmp(ach_a[i].id, id)) return i; return -1; }
static void ach_path(void) {
    const char *e = getenv("MAD2_ACH_FILE"); if (e && *e) { snprintf(ach.file, sizeof ach.file, "%s", e); return; }
    char d[1100]; mad2_save_dir(d, sizeof d); snprintf(ach.file, sizeof ach.file, "%s/achievements.txt", d);
}
static void ach_take(struct ach *a, const char *line) { long long w = 0, k = 0; int h = 0, n = 0; if (sscanf(line, "%lld\t%d\t%d\t%lld", &w, &h, &n, &k) >= 1) { a->when = w; a->keep = k; if (a->mod) { a->have = h; if (n > 0) a->want = n; } a->fromline = 1; } }
static int ach_find_live(const char *id) { for (int i = 0; i < ach_n; i++) if (!strcmp(ach_a[i].id, id) && (!ach_a[i].mod || ach_a[i].active)) return i; return -1; }
static unsigned mad2_ach_stamp(void) { pthread_mutex_lock(&ach_mu); unsigned v = ach_defseq; pthread_mutex_unlock(&ach_mu); return v; }
/* Called when a mod is unloaded/disabled, or around a reload: only entries whose defseq lies in
 * (keep_lo, keep_hi], i.e. defined by the new file just executed, stay active. */
static void mad2_ach_unload_mod(const char *owner, unsigned keep_lo, unsigned keep_hi) {
    if (!owner || !*owner) return;
    pthread_mutex_lock(&ach_mu);
    for (int i = 0; i < ach_n; i++) {
        struct ach *a = &ach_a[i];
        if (!a->mod || strcmp(a->owner, owner)) continue;
        int keep = keep_hi > keep_lo && a->defseq > keep_lo && a->defseq <= keep_hi;
        if (!keep) a->active = 0;
    }
    pthread_mutex_unlock(&ach_mu);
}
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
    for (int i = 0; i < ach_n; i++) if (ach_a[i].when || ach_a[i].keep || (ach_a[i].mod && (ach_a[i].have || ach_a[i].fromline || ach_a[i].want > 0))) fprintf(f, "%s\t%lld\t%d\t%d\t%lld\n", ach_a[i].id, ach_a[i].when, ach_a[i].have, ach_a[i].want, ach_a[i].keep);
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
/* What only counts from now on (ach_t_count: a number, ach_t_bits: a set of things, each once). Reports of the game's thread */
static int ach_t_count(const char *arg, int *have, int *want), ach_t_bits(const char *arg, int *have, int *want);
static void ach_init(void);
static struct ach *ach_self;      /* the one whose test runs */
static void ach_show(struct ach *a) { int bits = a->test == ach_t_bits; if (!bits && a->test != ach_t_count) return; a->want = atoi(a->arg); a->have = bits ? __builtin_popcountll((unsigned long long)a->keep) : (int)a->keep; if (a->have > a->want) a->have = a->want; }
static void ach_keep(const char *id, long long keep, const char *why) {
    int i = ach_find(id); if (i < 0 || ach.off) return; struct ach *a = &ach_a[i]; if (a->when || a->keep == keep) return; a->keep = keep; ach_show(a);
    if (ach.lg) fprintf(stderr, "mad2-ach: %s: %d of %d (%s)\n", id, a->have, a->want, why); if (a->want > 0 && a->have >= a->want) ach_give(i, why); else ach.dirty = 1 + (a->test == ach_t_bits);
}
static void ach_add(const char *id, int n, const char *why) { int i = ach_find(id); if (i >= 0) ach_keep(id, ach_a[i].keep + n, why); }
static void ach_mark(const char *id, int bit, const char *why) { int i = ach_find(id); if (i >= 0) ach_keep(id, ach_a[i].keep | 1ll << bit, why); }
static int ach_hidden(const struct ach *a) {
    if (a->mod && !a->active) return 1;
    static int have[3] = { -1, -1, -1 }; if (have[0] < 0) { const char *e[3] = { getenv("MAD2_MAD1RAVE"), getenv("MAD2_MAD1SHUFFLE"), getenv("MAD2_MAD1GOLF") }; for (int i = 0; i < 3; i++) have[i] = e[i] && *e[i]; }
    if (!a->m1 || a->when) return 0; int k = !strcmp(a->id, "lemur_rave_songs") ? 0 : !strcmp(a->id, "shuffleboard_hard") ? 1 : 2; return !have[k];
}
/* A mod's: own namespace, duplicate rejected if the game or another mod owns it; reload
 * of the same mod updates metadata while keeping when/have/want/keep. Returns its number or -1. */
static int ach_define(const char *owner, const char *id, const char *name, const char *text, int points, int want, const char **why) {
    if (why) *why = "";
    if (!owner || !*owner) { if (why) *why = "must be called from a mod"; return -1; }
    if (!id || !*id || strlen(id) > 70 || strpbrk(id, "\t\r\n #")) { if (why) *why = "id must be 1..70 characters without spaces, tabs, newlines or #"; return -1; }
    size_t ol = strlen(owner);
    if (strncmp(id, owner, ol) || id[ol] != '.' || !id[ol + 1]) { if (why) *why = "id must begin with the mod id followed by a dot"; return -1; }
    pthread_mutex_lock(&ach_mu);
    int i = ach_find(id), fresh = 0;
    if (i >= 0) {
        if (!ach_a[i].mod) { if (why) *why = "id is one of the game's achievements"; pthread_mutex_unlock(&ach_mu); return -1; }
        if (strcmp(ach_a[i].owner, owner)) { if (why) *why = "id belongs to another mod"; pthread_mutex_unlock(&ach_mu); return -1; }
    } else {
        if (ach_n >= ACH_MAX) { if (why) *why = "achievement table is full"; pthread_mutex_unlock(&ach_mu); return -1; }
        i = ach_n; fresh = 1; struct ach *a = &ach_a[i]; memset(a, 0, sizeof *a);
        a->id = strdup(id); a->mod = 1; a->active = 1; snprintf(a->owner, sizeof a->owner, "%s", owner); a->name = strdup(""); a->text = strdup("");
        char *l = ach_line(id); if (l) ach_take(a, l + strlen(id) + 1);
    }
    struct ach *a = &ach_a[i];
    const char *nn = strdup(name ? name : ""), *tt = strdup(text ? text : "");
    if (nn) a->name = nn;
    if (tt) a->text = tt;
    a->points = points; if (want > 0) a->want = want;
    a->active = 1; a->defseq = ++ach_defseq;
    __sync_synchronize();
    if (fresh) ach_n++;
    pthread_mutex_unlock(&ach_mu);
    return i;
}
static void ach_progress(int i, int have) { if (i < 0 || !ach_a[i].mod || ach_a[i].when || ach_a[i].have == have) return; ach_a[i].have = have; ach.dirty = 1; if (ach_a[i].want > 0 && have >= ach_a[i].want) ach_give(i, "progress"); }

/* ---- the variables of the saved game: they are in global.bld, which stays loaded. All of them are looked up in one go, on a thread of its own */
static const char *const ach_gn[] = { "Progression_Stage", "Jeep_Complete", "Rites_Complete", "Morts_Complete", "Water_Caves_Complete", "WhooGloria_Complete", "Volcano_Complete", "Repair_Complete", "Fishing_Complete", "SlotMachineJackpot", "FixThePlane_State",
    "SavedStats_LongestFall", "SavedStats_CutscenesWatched", "SavedStats_CutscenesSkipped", "best_for_9", "MonkeyIDs", "Minigame Launch Mode", "Goal Failed", "Tournament Mode Active", "option_bonusHoles_disable", "DF_Minigames_Minigolf_Stop",
    "DF_Minigames_Minigolf_Hole_1", "DF_Minigames_Minigolf_Hole_2", "DF_Minigames_Minigolf_Hole_3",
    "VolcanoRave_BestDiff_Angel", "VolcanoRave_BestDiff_DanceLike", "VolcanoRave_BestDiff_Hulelam", "VolcanoRave_BestDiff_IkoIko", "VolcanoRave_BestDiff_Shango",
    "BestDifficulty_Diving", "BestDifficulty_Soccer", "BestDifficulty_HotDurian", "BestDifficulty_MusicalChairs", "BestDifficulty_JuicyJuicy", "BestDifficulty_Cardmatch", "BestDifficulty_VolcanoRave", "BestDifficulty_DrMelman", "BestDifficulty_AnimalChess",
    "CompletedGoals", "GoalLists", "Monkey_CubeConfigs", "Monkey_ClothingConfigs", "Coins Spent", "start_point", "Save Point Island Fever", "Save_Point_P2L", "Save_game_Index_BNW", "Save_game_Index_PS", "Save_game_Index_RoP", "Save_game_Index_WC", "Save_game_Index_Mort", "Wilds_Complete", "WG_Diving_Complete" };
static const char *const ach_lv[19] = { 0, "01_IslandFever", "02_PrepareForLaunch", "03_BraveNewWild", "04_Waterhole", "05_PenguinSafari", "06_PlaneRepair", "07_RitesOfPassage", "08_JeepChase", "09_WooingGloria", "10_VolcanoRave", "11_MortsAdventures",
    "12_DamBusters", "13_Minigolf", "14_WaterCaves", "15_DrMelman", "16_MartyRace", "17_PenguinGetaway", "18_PrepareForLaunchPlane" };
enum { ACH_GN = sizeof ach_gn / sizeof *ach_gn, ACH_G0 = ACH_GN + 36, ACH_G = ACH_G0 + 120 };      /* the last ones: what the shop sells (ach_words) */
static struct { char name[48]; u32 o, s; } ach_g[ACH_G]; static volatile int ach_gready, ach_gbusy;
static u32 ach_vt_value, ach_vt_set, ach_vt_check, ach_vt_assign, ach_vt_flow, ach_vt_script, ach_f_platform, ach_f_award, ach_vt_place;
static void *ach_gscan(void *x) {
    (void)x; u32 top = g_heap_top - 0x100u; int found = 0;
    for (u32 a = 0x80000000u; a < top && ach_vt_value; a += 4) {
        u32 v = rd32(a); if (v != ach_vt_value && v != ach_vt_set) continue; u32 s = rd32(a + 8); if (s < 0x80000000u || s >= top) continue; const char *n = (const char *)xrc_mem + s;
        if (!memchr(n, 0, 48)) continue;
        for (int i = 0; i < ACH_G; i++) if (!ach_g[i].o && *ach_g[i].name && !strcmp(n, ach_g[i].name)) { ach_g[i].s = s; __sync_synchronize(); ach_g[i].o = a; found++; }
    }
    if (ach.lg) { fprintf(stderr, "mad2-ach: %d of %d variables of the saved game found\n", found, ACH_G); for (int i = 0; i < ACH_G; i++) if (!ach_g[i].o && *ach_g[i].name) fprintf(stderr, "mad2-ach: no %s\n", ach_g[i].name); }
    ach_gready = 1; ach_gbusy = 0; return NULL;
}
static u32 ach_go(const char *name) {      /* the object; 0 = not there */
    for (int i = 0; i < ACH_G; i++) if (*ach_g[i].name && !strcmp(ach_g[i].name, name)) { u32 o = ach_g[i].o; if (!o) return 0; if (o < g_heap_top - 0x40u && rd32(o + 8) == ach_g[i].s) return o; ach_gready = 0; return 0; }
    return 0;
}
static int ach_num(u32 v) { float f; memcpy(&f, &v, 4); s32 i = (s32)v; if (i > -(1 << 20) && i < 1 << 20) return i; return f == f && fabsf(f) < 1e9f ? (int)floorf(f) : 0; }      /* a variable holds an int or a float */
static int ach_gv(const char *name) { u32 o = ach_go(name); return o ? ach_num(rd32(o + 0x24)) : 0; }

/* ---- the scripts of the level: the checks to open, and those the tests look into */
enum { AW_SOCCER, AW_HIPPO, AW_RACE, AW_RACER, AW_DIVE, AW_GOLF, AW_CLINIC, AW_MATCH, AW_MONKEY, AW_GLORIA, AW_ALEX, AW_DODGE, AW_RAVE, AW_DANCER, AW_DIVECTL, AW_BFLY, AW_CHAIRS, AW_HOT, AW_N };
static const char *const ach_ws[AW_N] = { "Soccer Master NEW GOALIES.ai", "HippoMaster.ai", "RaceController.ai", "EnemyRacer.ai", "Diving_BoardPlacement_QuickPlayMaster.ai", "golfBall_havok.ai", "DR_MEL_UI_controls.ai", "Match_Card_Game.ai", "MonkeyGallery_Monkey.ai", "Player_Gloria.ai", "Player_Alex.ai", "RoP_DodgeballMaster.ai", "Rave_TrackReader.ai", "Rave_Dancer.ai", "Diving_Controller.ai", "ButterflyCapture_Master.ai", "RoP_Chairs_Master.ai", "Hot Durian Game Master 2.ai" };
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
    if (p < 0x80000000u || !t60_ok(p, 0x28)) return 0; if (rd32(p) == ach_vt_value || rd32(p) == ach_vt_set || (ach_vt_place && rd32(p) == ach_vt_place)) return !strcmp(ch_name(p), name) ? p : 0; if (depth > 3) return 0;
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
static int ach_pietro(void) { u32 o = mad2_cv[CV_PIETRO].obj; int v = o ? (int)rd32(o + 0x24) : 0; return v > 0 && v < 3; }
static int ach_t_monkeys(const char *arg, int *have, int *want) {      /* 100 places, -1 = still free; each number once (before a game is loaded they are all 0). The 101st, Pietro, has a variable of its own: the saved game has no place for it (Duty Free puts number 100 into the list while the gallery is open: not counted there) */
    u32 o = ach_go("MonkeyIDs"), d; int n = o ? ach_list(ch_rd(o + 0x20), &d) : 0; unsigned char seen[128] = { 0 }; *want = atoi(arg); *have = 0;
    for (int i = 0; i < n; i++) { u32 v = rd32(d + 4 * i); int id = v ? (int)ch_rd(v + 0x24) : -1; if (id >= 0 && id < 100 && !seen[id]) { seen[id] = 1; ++*have; } }
    if (*have && ach_pietro()) ++*have;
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

static int ach_t_count(const char *arg, int *have, int *want) { *want = atoi(arg); *have = (int)ach_self->keep; return *have >= *want; }
static int ach_t_bits(const char *arg, int *have, int *want) { *want = atoi(arg); *have = __builtin_popcountll((unsigned long long)ach_self->keep); return *have >= *want; }
/* everything in one saved game, all four of them: one that has been started anew since does not count any more */
static int ach_t_saves(const char *arg, int *have, int *want) {
    (void)arg; int h, w, s = mad2_cv_open_slot; if (s >= 0 && s < 4) { int full = ach_t_monkeys("101", &h, &w) && ach_t_coins("1-18", &h, &w); long long k = full ? ach_self->keep | 1ll << s : ach_self->keep & ~(1ll << s); if (k != ach_self->keep) ach_self->keep = k, ach.dirty = 2; }
    *want = 4; *have = __builtin_popcountll((unsigned long long)ach_self->keep); return *have == 4; }
/* the game keeps the number of every goal that was reached, in a list as long as the list of the goals */
static int ach_t_goals(const char *arg, int *have, int *want) { (void)arg; u32 o = ach_go("CompletedGoals"), d; int n = o ? ach_list(ch_rd(o + 0x20), &d) : 0; *want = n; *have = 0; for (int i = 0; i < n; i++) { u32 v = rd32(d + 4 * i); if (v && ch_rd(v + 0x24)) ++*have; } return n > 40 && *have == n; }
/* the gallery: 8 numbers for the room of each monkey (0 = which room, 1 to 6 = what stands in it, 7 = the door while it is missing), 3 for its clothes (1 hat, 2 neck) */
static int ach_t_gallery(const char *arg, int *have, int *want) {
    (void)arg; *want = 101; *have = 0; u32 a = ach_go("Monkey_CubeConfigs"), b = ach_go("Monkey_ClothingConfigs"), m = ach_go("MonkeyIDs"), da, db, dm; unsigned char seen[101] = { 0 };
    if (!a || !b || !m || ach_list(ch_rd(a + 0x20), &da) < 808 || ach_list(ch_rd(b + 0x20), &db) < 303) return 0; int n = ach_list(ch_rd(m + 0x20), &dm);
    for (int i = 0; i <= n; i++) { u32 v = i < n ? rd32(dm + 4 * i) : 0; int id = i == n ? ach_pietro() ? 100 : -1 : v ? (int)ch_rd(v + 0x24) : -1, on = 0; if (id < 0 || id >= (i == n ? 101 : 100) || seen[id]) continue; seen[id] = 1;
        for (int k = 1; k < 7; k++) on |= ach_num(ch_rd(rd32(da + 4 * (id * 8 + k)) + 0x24)) > 0; for (int k = 1; k < 3; k++) on |= ach_num(ch_rd(rd32(db + 4 * (id * 3 + k)) + 0x24)) > 0; *have += on; }
    return *have >= 101; }
/* what Duty Free and the pause menu sell (tools/content/shop_catalog.py); 0 = not bought, 1 = off, 2 = on.
 * ACH_CHEATS = buyable cheats, ACH_GOODS = shop-buyable goods (generated into native_shoplist.h from the same catalogue the builders use). */
#include "native_shoplist.h"
static const char *ach_word(const char *p, char *w, size_t n) { while (*p == ' ') p++; size_t k = strcspn(p, " "); if (!k) return NULL; snprintf(w, n, "%.*s", (int)k, p); return p + k; }
static int ach_lent(const char *name) { for (int i = 0; i < cl_n; i++) if (cl[i].on && !strcmp(cl[i].name, name)) return 1; return 0; }
static int ach_t_bought(const char *arg, int *have, int *want) { char w[48]; *have = *want = 0; for (const char *p = arg; (p = ach_word(p, w, sizeof w)); ) { int v = ach_gv(w); ++*want; *have += v >= 1 && v <= 2 && !ach_lent(w); } return *have == *want; }
static int ach_t_cheat(const char *arg, int *have, int *want) { char w[48]; (void)have; (void)want; for (const char *p = arg; (p = ach_word(p, w, sizeof w)); ) if (ach_gv(w) == 2 && !ach_lent(w)) return 1; return 0; }
static void ach_words(const char *arg) { char w[48]; for (const char *p = arg; (p = ach_word(p, w, sizeof w)); ) { int i = ACH_G0, k; for (k = 0; k < i; k++) if (!strcmp(ach_g[k].name, w)) break; if (k < i) continue; while (i < ACH_G && *ach_g[i].name && strcmp(ach_g[i].name, w)) i++; if (i < ACH_G) snprintf(ach_g[i].name, sizeof ach_g[i].name, "%s", w); else fprintf(stderr, "mad2-ach: no room for %s\n", w); } }

/* ---- a level from its start to its end. It begins with the first moment of play, but only when it was opened without a checkpoint (asked for or saved); it ends with the award of the game's script or, where there is none,
 * with the level that is opened next (the pause menu's way out leads to the map). */
static struct { char lv[64]; int whole, begun, mirror, up, asked; double t0; } ach_run;
/* Where the scripts of the level will begin: a chosen checkpoint (start_point, which they set back to 0) goes before the saved one. The number of the beginning is not always 0: 1 is right behind the first scene in some, and a level
 * that has been finished has a number of its own, at its beginning again. */
static int ach_sp;      /* start_point in the step before: the scripts may have taken it already */
static int ach_fresh(const char *lv) {
    static const struct { const char *lv, *save; int lo, hi, again; } S[] = { { "IslandFever", "Save Point Island Fever", 0, 0, 0 }, { "Prepare2Launch", "Save_Point_P2L", 0, 0, 0 }, { "BraveNewWild", "Save_game_Index_BNW", 0, 0, 0 }, { "penguins", "Save_game_Index_PS", 0, 1, 0 },
        { "penguins2", "Save_game_Index_PS", 0, 7, 0 }, { "RitesOfPassage", "Save_game_Index_RoP", 0, 1, 0 }, { "Watercaves", "Save_game_Index_WC", 0, 0, 5 }, { "Morts_Adventure", "Save_game_Index_Mort", 0, 1, 0 } };
    if (!ach_gready || !ach_go("start_point")) return 0; int sp = ach_gv("start_point"); if (!sp) sp = ach_sp; int at = sp, k = -1;
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) if (!strcasecmp(S[i].lv, lv)) { k = (int)i; if (sp <= 0) at = ach_gv(S[i].save); }
    if (!strcasecmp(lv, "IslandFever") && sp == 1) at = 0; if (!strcasecmp(lv, "Prepare2Launch") && at >= 5 && at < 20) at = 0; if (!strcasecmp(lv, "BraveNewWild") && ach_gv("Wilds_Complete") > 0) at = 0; if (!strcasecmp(lv, "Wooing_Gloria")) at = sp > 1 || (!sp && ach_gv("WG_Diving_Complete") > 0);
    int ok = k < 0 ? !at : (at >= S[k].lo && at <= S[k].hi) || (S[k].again && at == S[k].again); if (ach.lg) fprintf(stderr, "mad2-ach: %s will start at %d (chosen %d)%s\n", lv, at, sp, ok ? ": its beginning" : ""); return ok; }
static const char *const ach_mlv[9] = { "IslandFever", "Prepare2Launch_Plane", "BraveNewWild", "penguins", "penguins2", "ConvoyChase", "RitesOfPassage", "Watercaves", "Wooing_Gloria" };
static void ach_mirrored(const char *lv) {
    int plane = !strcasecmp(lv, "Prepare2Launch_Plane"); if (!ach_run.begun || !ach_run.mirror || (plane ? !ach_run.up : !ach_run.whole)) return; for (int i = 0; i < 9; i++) if (!strcasecmp(ach_mlv[i], lv)) ach_mark("mirror_story", i, lv); }
static void ach_ended(const char *lv, double limit, const char *id) {
    if (!ach_run.begun || !ach_run.whole) return; double t = ach_clock - ach_run.t0; fprintf(stderr, "mad2-ach: %s from start to end in %.2f s\n", lv, t); if (t < limit) ach_give(ach_find(id), "in time"); }
static void ach_newlevel(const char *now) {      /* ach_clock is still the one of the level that is left */
    const char *old = ach_run.lv; int went = strcasecmp(old, now), up = 0;
    if (ach.lg && *old) fprintf(stderr, "mad2-ach: %s -> %s after %.1f s%s%s\n", old, now, ach_run.begun ? ach_clock - ach_run.t0 : 0, ach_run.whole ? ", from its start" : "", ach_run.mirror ? ", mirrored" : "");
    if (!strcasecmp(old, "BraveNewWild") && !strcasecmp(now, "Waterhole")) { ach_ended(old, 120, "africa_speedrun"); ach_mirrored(old); }
    if (!strcasecmp(old, "penguins") && !strcasecmp(now, "penguins2")) ach_mirrored(old);
    if (!strcasecmp(now, "Prepare2Launch_Plane")) up = ach_run.begun && ach_run.mirror && (went ? !strcasecmp(old, "Prepare2Launch") && ach_run.whole : ach_run.up);      /* one level in two files */
    snprintf(ach_run.lv, sizeof ach_run.lv, "%s", now); ach_run.whole = ach_fresh(now); ach_run.begun = 0; ach_run.mirror = 1; ach_run.up = up; ach_run.t0 = 0;
}
static void ach_award(int n) {
    static const struct { int n; const char *lv; } L[] = { { 1, "IslandFever" }, { 2, "Prepare2Launch_Plane" }, { 5, "penguins2" }, { 6, "ConvoyChase" }, { 7, "RitesOfPassage" }, { 9, "Watercaves" }, { 10, "Wooing_Gloria" }, { 8, "Morts_Adventure" } };
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) if (L[i].n == n && !strcasecmp(L[i].lv, ach_run.lv)) { if (n == 8) ach_ended(ach_run.lv, 120, "mort_speedrun"); else ach_mirrored(ach_run.lv); }
}
void mad2_ach_repulsed(int kind) {      /* native_objects.h / ach_watch: 0 coin, 1 monkey, 2 durian, 3 cub, 4 pepper, 5 carrot, 6 mango */
    static const char *const id[] = { "coin_repulsed", "monkey_repulsed", "durian_repulsed", "cub_repulsed", "pepper_repulsed", "carrot_repulsed", "mango_repulsed" };
    if (kind >= 0 && kind < (int)(sizeof id / sizeof *id)) ach_give(ach_find(id[kind]), "caught it anyway");
}
void mad2_ach_shuffle(int board) { ach_init(); ach_mark("shuffleboard_hard", board, "shuffleboard"); }      /* native_mad1shuffle.h: the computer has lost on Hard */
void mad2_ach_rave(int song) { ach_init(); ach_mark("lemur_rave_songs", song, "Lemur Rave"); }      /* native_mad1play.h: 0 to 4 the first game's songs, 5 to 9 this game's */
/* A script actor's variable that goes from zero/nothing to set, once: the actors are told apart by their address (a new one starts with what it has now). */
struct ach_edge { u32 a; int was; };
static int ach_edge_on(struct ach_edge *t, int n, u32 a, int on) {
    int i = 0; while (i < n && t[i].a && t[i].a != a) i++;
    if (i == n) for (i = 0; i < n && t[i].a; i++) {}
    if (i == n) return 0; if (t[i].a != a) { t[i].a = a; t[i].was = on; return 0; }
    int edge = on && !t[i].was; t[i].was = on; return edge;
}
/* What has to be seen in the very step */
static void ach_watch(int play) {
    static int level, mango, cured, caught, end, coins, gifts, monkeys, slot, bfly, juicy; static unsigned long warps; static double paid = -99, given = -99; static struct ach_edge dive[16], chair[16], hot[16]; int fresh = level != ach_level; level = ach_level;
    if (fresh) { mango = -1, cured = 0, caught = 0, end = 0, monkeys = -1, bfly = 0, juicy = 0; memset(dive, 0, sizeof dive); memset(chair, 0, sizeof chair); memset(hot, 0, sizeof hot); }
    if (play) { if (!ach_run.begun) { ach_run.begun = 1; ach_run.t0 = ach_clock; if (ach.lg) fprintf(stderr, "mad2-ach: %s begins%s\n", ach_run.lv, ach_run.whole ? " at its start" : " somewhere in it"); } if (!mad2_cv_on(CV_MIRROR) || ach_lent("Cheat_MirrorMode")) ach_run.mirror = 0; }
    if (mad2_oob.n_warps > warps) ach_give(ach_find("upwarp"), "upwarp"); warps = mad2_oob.n_warps;
    if (ach_actor(AW_ALEX, 0) && ach_lo(AW_ALEX, "Alex_MangoCount")) {
        int v = ach_l_(AW_ALEX, "Alex_MangoCount"), back = ach_actor(AW_DODGE, 0) && v == ach_v(AW_DODGE, "RememberedMangoCount") && v - mango != 5;      /* the dodgeball game takes them all away and gives them back */
        if (mango >= 0 && v > mango && !back && v - mango <= 100) { ach_add("mangos_500", v - mango, "mangoes"); if (mad2_cv_on(CV_FRUITREPULSER) && !ach_lent("Cheat_FruitRepulser")) mad2_ach_repulsed(6); } mango = v; int i = ach_find("mangos_300"); if (i >= 0 && v > ach_a[i].keep) ach_keep("mangos_300", v, "mangoes at once"); }
    if (ach_actor(AW_CLINIC, 0)) { int v = ach_l_(AW_CLINIC, "Achievement Counter"); if (v > cured && v < 1000) ach_add("patients_100", v - cured, "patients"); cured = v; }
    if (ach_actor(AW_BFLY, 0)) { int v = ach_v(AW_BFLY, "butterflies captured"); if (v > bfly && v - bfly < 100) ach_add("butterfly_catcher", v - bfly, "butterflies"); bfly = v; }
    if (ach_actor(AW_HIPPO, 0)) { int v = ach_v(AW_HIPPO, "Gloria Veg Total"); if (v > juicy && v - juicy < 200) ach_add("juicy_durians_100", v - juicy, "durians"); juicy = v; }
    for (int i = 0; i < ach_w[AW_DIVECTL].n && i < 16; i++) { u32 a = ach_actor(AW_DIVECTL, i); if (!a) continue; u32 v = ach_vo(a, "dive complete"); int on = v && rd32(v + 0x24) != 0; if (ach_edge_on(dive, 16, a, on)) ach_add("dives_30", 1, "a dive"); }
    for (int i = 0; i < ach_w[AW_CHAIRS].n && i < 16; i++) { u32 a = ach_actor(AW_CHAIRS, i); if (!a) continue; u32 v = ach_vo(a, "Round Type"); int on = v && ach_num(rd32(v + 0x24)) != 0; if (ach_edge_on(chair, 16, a, on)) ach_add("musical_chairs_30", 1, "a Musical Chairs round"); }
    if (mad2_m1_mode(0) != 2) for (int i = 0; i < ach_w[AW_HOT].n && i < 16; i++) { u32 a = ach_actor(AW_HOT, i); if (!a) continue; u32 v = ach_vo(a, "guy who just lost"); u32 r = v ? ch_rd(v + 0x24) : 0; int on = r != 0 && r != 0xcd4d63c0u; if (ach_edge_on(hot, 16, a, on)) ach_add("hot_durian_30", 1, "a Hot Durian round"); }
    if (ach_actor(AW_RAVE, 0)) {
        u32 m = ach_vo(ach_actor(AW_RAVE, 0), "got monkey"); int c = m && ch_rd(m + 0x24) != 0, e = ach_v(AW_RAVE, "end timer"), hard = ach_l_(AW_RAVE, "Difficulty"); if (c && !caught && hard == 2) ach_add("rave_monkeys", 1, "a monkey on hard"); caught = c;
        static int base; int all = ach_v(AW_RAVE, "total song beats"), hit = 0; u32 set = ach_lo(AW_RAVE, "Dancers"), d; if (set && ach_list(ch_rd(set + 0x20), &d) > 0) { u32 one = rd32(d), h = one ? ach_vo(one, "notes hit total") : 0; if (one && !h) h = ach_vo(ch_rd(one + 0x24), "notes hit total"); if (h) hit = ach_num(rd32(h + 0x24)); }      /* the first one is player 1 */
        if (!all) base = hit; hit -= base;
        if (e && !end) {      /* the song is over */
            u32 r = ach_lo(AW_RAVE, "Current Track"), t = 0; for (u32 q = 0x20; r && q <= 0x24 && strncmp(ch_name(t), "Track_", 6); q += 4) t = ch_rd(r + q);
            if (ach.lg) for (int i = 0; i < 2; i++) { u32 one = ach_actor(AW_DANCER, i), v = one ? ach_vo(one, "notes hit total") : 0, set = ach_lo(AW_RAVE, "Dancers"), l; int first = set && ach_list(ch_rd(set + 0x20), &l) > 0 && (rd32(l) == one || ch_rd(rd32(l) + 0x24) == one); if (v) fprintf(stderr, "mad2-ach: dancer <%s>: %d notes%s\n", ch_name(one), ach_num(rd32(v + 0x24)), first ? ", player 1" : ""); }
            if (ach.lg && r) fprintf(stderr, "mad2-ach: track %x: %x <%s> %x <%s> %x\n", r, rd32(r + 0x1c), ch_name(rd32(r + 0x20)), rd32(r + 0x20), ch_name(rd32(r + 0x24)), rd32(r + 0x24));
            if (ach.lg) fprintf(stderr, "mad2-ach: %s is over: %d of %d notes, difficulty %d, %d players\n", ch_name(t), hit, all, hard, ach_l_(AW_RAVE, "RAVE Players"));
            if (!strcmp(ch_name(t), "Track_Samba") && all > 0 && hit == all && hard >= 1 && ach_l_(AW_RAVE, "RAVE Players") == 1) ach_give(ach_find("samba_perfect"), "Samba"); }
        end = e; }
    {   /* the shop takes 99 coins, and the cheat is there */
        int s = ach_gv("Coins Spent"), g = ach_gv("Cheat_GiveCoins"); if (s - coins >= 99 && s - coins <= 100) paid = mad2_game_clock; if (g >= 1 && gifts < 1) given = mad2_game_clock; coins = s; gifts = g; if (fabs(paid - given) < 3 && paid > 0) { ach_give(ach_find("give_coins"), "bought"); paid = -99; } }
    if (ach_tick % 8 == 0 && play) { int n, w; ach_t_monkeys("101", &n, &w); if (monkeys >= 0 && slot == mad2_cv_open_slot && n == monkeys + 1 && mad2_cv_on(CV_MONKEYREPULSER) && !ach_lent("Cheat_MonkeyRepulser")) mad2_ach_repulsed(1); monkeys = n; slot = mad2_cv_open_slot; }
}

/* The first game's golf (MAD2_MAD1GOLF, native_mad1golf.h) and the 2+1 round: the result screen of the last of the nine holes. Also runs while the first game's levels are open. */
static void ach_golf_watch(void) {
    static int level, was;
    if (level != ach_level) { level = ach_level; was = 0; }
    if (!ach_actor(AW_GOLF, 0)) { was = 0; return; }
    int on = 0; for (int i = 0; i < ach_w[AW_GOLF].n; i++) { u32 v = ach_vo(ach_actor(AW_GOLF, i), "state_standings_hole"); if (v && ch_rd(v + 0x24)) on = 1; }
    int edge = on && !was; was = on; if (!edge) return;
    int m = mad2_m1_mode(0); if ((m != 1 && m != 5) || ach_l_(AW_GOLF, "Current_Hole") != 9) return;
    if (m == 1) ach_give(ach_find("first_game_golf"), "the first game's nine holes"); else ach_give(ach_find("golf_2plus1"), "the 2+1 round");
}
/* MAD2_ACH_VARS="Player_Gloria.ai:got pepper=1@1800;...": test, that variable of the script (or of the level, when the script has none of that name) once, at that step of the level */
static void ach_testvars(void) {
    static const char *e; static int known; if (!known) { known = 1; e = getenv("MAD2_ACH_VARS"); } if (!e) return;
    for (const char *p = e; p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : 0) {
        char f[64], n[64]; int v, at; if (sscanf(p, "%63[^:;]:%63[^=;]=%d@%d", f, n, &v, &at) != 4 || at != ach_tick) continue;
        if (!strcmp(f, "list")) { char *q = strchr(n, '/'), g[64]; if (!q) continue; snprintf(g, sizeof g, "%.*s", (int)(q - n), n); int first = atoi(q + 1), step = strchr(q + 1, '/') ? atoi(strchr(q + 1, '/') + 1) : 0; u32 o = ach_go(g), d; int c = o ? ach_list(ch_rd(o + 0x20), &d) : 0, k = 0; for (int i = first; i < c; i += step ? step : c) { u32 e2 = rd32(d + 4 * i); if (e2) wr32(e2 + 0x24, (u32)(v == -1 ? k : v)), k++; } fprintf(stderr, "mad2-ach: test, %d of %d entries of %s\n", k, c, g); continue; }      /* "list:Monkey_CubeConfigs/1/8=3@900": entry 1, 9, 17 ...; -1 = 0, 1, 2 ... */
        for (int w = 0; w < AW_N; w++) if (!strcasecmp(f, ach_ws[w])) { u32 o = ach_vo(ach_actor(w, 0), n); if (!o) o = ach_lo(w, strdup(n)); fprintf(stderr, "mad2-ach: test, %s of %s at %x = %d\n", n, f, o, v); if (o) wr32(o + 0x24, (u32)v); }
    }
}
/* ---- at work */
static void ach_setup(void) {
    static const struct ach own[] = {
#define A(id, name, text, points, award, test, arg) { id, name, text, points, award, test, arg, 0, 0, 0, 0, 0, 0 },
#define M(id, name, text, points, test, arg) { id, name, text, points, 0, test, arg, 0, 0, 0, 0, 1, 0 },
#include "native_achlist.h"
#undef A
#undef M
    };
    const char *e = getenv("MAD2_ACH"), *l = getenv("MAD2_ACH_LOG"); ach.off = e && *e == '0'; ach.lg = l ? atoi(l) : 0; memcpy(ach_a, own, sizeof own); ach_n = ach_mad2 = sizeof own / sizeof *own; ach_path(); ach_load(); for (int i = 0; i < ach_n; i++) ach_show(&ach_a[i]); ach.ready = 1;
}
static void ach_init(void) { static pthread_once_t once = PTHREAD_ONCE_INIT; pthread_once(&once, ach_setup); }
static int ach_foreign(void) {      /* the first game's levels are played inside this game's */
    if (mad2_ml.on) return 1; char l[96]; pthread_mutex_lock(&mad2_cv_lvl_mu); snprintf(l, sizeof l, "%s", mad2_cv_level); pthread_mutex_unlock(&mad2_cv_lvl_mu);
    int m = mad2_m1_mode(0); return m && m != 4 && m != 6 && (!strncasecmp(l, "golf", 4) || !strncasecmp(l, "Volcano", 7) || strcasestr(l, "HotDurian"));
}
void mad2_ach_set(u32 n) {      /* a script has set System.Game Achievement */
    ach_init(); if (ach.off || !n || ach_foreign()) return; if (ach.lg) fprintf(stderr, "mad2-ach: the game gives number %u\n", n);
    if (n == 51) ach_add("monkey_match_10", 1, "a Monkey Match round");      /* each finished Match_Card_Game result branch (build_match.py) */
    ach_award((int)n); for (int i = 0; i < ach_mad2; i++) if (ach_a[i].award == (int)n) { char w[32]; snprintf(w, sizeof w, "the game, %u", n); ach_give(i, w); }
}
static void mad2_ach_service(XCtx *c) {      /* before every handleEvents of the main loop, on the game's thread */
    static unsigned loads; static u32 mgr, seen; static double was; ach_init(); if (ach.off) return; ch_init();
    if (!ach_vt_script) {
        const char *S = "ScriptInfoLib.dll"; static const char *const g[8] = { "??_7ValueInfo@TFBScriptInfo@Gap@@6B@", "??_7ScriptSet@TFBScriptInfo@Gap@@6B@", "??_7OpCheckValue@TFBScriptInfo@Gap@@6B@", "??_7OpSetValue@TFBScriptInfo@Gap@@6B@", "??_7OpFlow@TFBScriptInfo@Gap@@6B@",
            "?getPlatformToVariant@System@TFBScriptInfo@Gap@@ABEPBVigMetaObject@Core@3@AAVScriptVariant@23@@Z", "?setAchievementFromVariant@System@TFBScriptInfo@Gap@@AAE_NABVScriptVariant@23@@Z", "??_7ScriptInfo@TFBScriptInfo@Gap@@6B@" };
        ach_vt_place = mad2_oob_export(S, "??_7PlacementReference@TFBScriptInfo@Gap@@6B@");
        u32 *to[8] = { &ach_vt_value, &ach_vt_set, &ach_vt_check, &ach_vt_assign, &ach_vt_flow, &ach_f_platform, &ach_f_award, &ach_vt_script }; for (int i = 0; i < 8; i++) if (!(*to[i] = mad2_oob_export(S, g[i]))) { fprintf(stderr, "mad2-ach: no %s\n", g[i]); ach.off = 1; return; }
        for (int i = 0; i < ACH_G0; i++) if (i < ACH_GN) snprintf(ach_g[i].name, sizeof ach_g[i].name, "%s", ach_gn[i]); else snprintf(ach_g[i].name, sizeof ach_g[i].name, "%s_%s", ach_lv[1 + (i - ACH_GN) / 2], (i - ACH_GN) & 1 ? "CoinValue" : "Coin_Collected");
        ach_words(ACH_CHEATS); ach_words(ACH_GOODS);
    }
    if (loads != (unsigned)mad2_cv_loads || mgr != mad2_place_mgr) {      /* another level */
        if (ach.lg && ach_l.scripts) fprintf(stderr, "mad2-ach: left a level with %d scripts, %d awards (%s ), %d checks opened\n", ach_l.scripts, ach_l.awards, ach_l.what, ach_l.opened);
        loads = (unsigned)mad2_cv_loads; mgr = mad2_place_mgr; { char l[96]; pthread_mutex_lock(&mad2_cv_lvl_mu); snprintf(l, sizeof l, "%s", mad2_cv_level); pthread_mutex_unlock(&mad2_cv_lvl_mu); if (ach_run.asked != (int)loads) { ach_run.asked = (int)loads; ach_newlevel(l); } } ach_level++; ach_tick = 0; ach_nseen = ach_nlvv = 0; memset(&ach_l, 0, sizeof ach_l); for (int i = 0; i < AW_N; i++) ach_w[i].n = 0; ach_clock = 0; was = mad2_game_clock; return;
    }
    if (!mad2_place_mgr || !mad2_ch.ready || seen == t60_ticks) return; seen = t60_ticks; ach_tick++;
    { double now = mad2_game_clock; if (now > was && now < was + 1 && !mad2_paused()) ach_clock += now - was; was = now; }
    if (ach_tick < 60 ? ach_tick % 4 == 1 : ach_tick % 60 == 0) { ch_sp = (c->esp - 0x800) & ~15u; int o = ach_l.scripts; for (int i = 0; i < AW_N; i++) ach_w[i].n = 0; ch_walk(ach_look); if (ach.lg && o != ach_l.scripts) fprintf(stderr, "mad2-ach: %s: %d scripts, %d awards (%s ), %d checks opened\n", mad2_cv_level, ach_l.scripts, ach_l.awards, ach_l.what, ach_l.opened); }
    if (ach.lg > 1 && ach_tick % 300 == 0) ach_say();
    if (ach.lg > 1 && ach_tick % 900 == 0) { for (int i = 0; i < ach_n; i++) if (ach_a[i].want > 1) fprintf(stderr, "mad2-ach:  %s %d/%d%s\n", ach_a[i].id, ach_a[i].have, ach_a[i].want, ach_a[i].when ? " unlocked" : "");
        u32 o = ach_go("GoalLists"), d; int n = o ? ach_list(ch_rd(o + 0x20), &d) : 0; fprintf(stderr, "mad2-ach:  GoalLists has %d entries:", n); for (int i = 0; i < n; i++) fprintf(stderr, " <%s>", ch_name(rd32(d + 4 * i))); fputc('\n', stderr); }
    ach_testvars();
    ach_golf_watch();
    if (!ach_gready && !ach_gbusy && ach_tick > 120) { static int tries; if (tries++ < 20) { ach_gbusy = 1; for (int i = 0; i < ACH_G; i++) ach_g[i].o = 0; pthread_t t; if (pthread_create(&t, NULL, ach_gscan, NULL)) ach_gbusy = 0; else pthread_detach(t); } }
    if (ach.dirty && mad2_game_clock != ach.saved && (ach.dirty > 1 || ach_tick % 300 == 0)) { ach.saved = mad2_game_clock; pthread_mutex_lock(&ach_mu); ach_save(); pthread_mutex_unlock(&ach_mu); }
    { static int done; const char *g = getenv("MAD2_ACH_GIVE"); if (g && !done && mad2_game_clock > 20) { done = 1; char b[400]; snprintf(b, sizeof b, "%s", g); for (char *q = strtok(b, ","); q; q = strtok(NULL, ",")) ach_give(ach_find(q), "a test"); } }
    if (!ach_gready || ach_foreign()) return; int play = mad2_in_play() && ach_tick > 180 && strncasecmp(mad2_cv_level, "title", 5);      /* (the title looks into every saved game) */
    ach_sp = ach_gv("start_point"); ach_watch(mad2_in_play() && strncasecmp(mad2_cv_level, "title", 5));
    for (int i = 0; i < ach_mad2; i++) {
        struct ach *a = &ach_a[i]; if (!a->test || (a->when && !a->want)) continue;
        int own = a->test == ach_t_soccer || a->test == ach_t_juicy || a->test == ach_t_race || a->test == ach_t_diving || a->test == ach_t_clinic || a->test == ach_t_match || a->test == ach_t_golf || a->test == ach_t_banana || a->test == ach_t_pepper;      /* what lasts a moment is looked at in every step */
        if (own ? a->when != 0 : !play || (ach_tick + i) % 32) continue; ach_self = a; int h = 0, n = 0, ok = a->test(a->arg, &h, &n); if (n > 0) a->have = h > n ? n : h, a->want = n; if (ok && !a->when) ach_give(i, "looked up");
    }
}
/* ---- for mods: the table `achievements` (docs/MODS.md) */
static int lua_ach_define(lua_State *L) {      /* achievements.define{ id = "my_mod.first", name = "...", text = "...", points = 5, want = 10 } */
    luaL_checktype(L, 1, LUA_TTABLE); const char *s[3]; static const char *const k[3] = { "id", "name", "text" }; ach_init();
    for (int i = 0; i < 3; i++) { lua_getfield(L, 1, k[i]); s[i] = lua_tostring(L, -1); if (!s[i]) return luaL_error(L, "achievements.define: %s is missing", k[i]); }
    lua_getfield(L, 1, "points"); int p = (int)lua_tointeger(L, -1); lua_getfield(L, 1, "want"); int w = (int)lua_tointeger(L, -1);
    const char *why = ""; int i = ach_define(mad2_lua_current_mod_id(), s[0], s[1], s[2], p, w, &why);
    if (i < 0) return luaL_error(L, "achievements.define: \"%s\": %s", s[0], why); return 0;
}
static int ach_arg(lua_State *L) { ach_init(); const char *s = luaL_checkstring(L, 1); int i = ach_find_live(s); if (i < 0) return luaL_error(L, "achievements: no \"%s\"", s); return i; }
static int ach_own_arg(lua_State *L) {
    int i = ach_arg(L);
    if (!ach_a[i].mod) return luaL_error(L, "achievements: \"%s\" is the game's own", ach_a[i].id);
    const char *owner = mad2_lua_current_mod_id();
    if (!owner || strcmp(owner, ach_a[i].owner)) return luaL_error(L, "achievements: \"%s\" belongs to another mod", ach_a[i].id);
    return i;
}
static int lua_ach_unlock(lua_State *L) { lua_pushboolean(L, ach_give(ach_own_arg(L), "a mod")); return 1; }
static int lua_ach_progress(lua_State *L) { int i = ach_own_arg(L); if (!lua_isnoneornil(L, 2)) ach_progress(i, (int)luaL_checknumber(L, 2)); lua_pushinteger(L, ach_a[i].have); return 1; }
static int lua_ach_finished(lua_State *L) { int i = ach_find(luaL_checkstring(L, 1)); if (i >= 0 && !ach_a[i].mod && (ach_a[i].test == ach_t_least || ach_a[i].test == ach_t_hole) && ach_rando()) ach_give(i, "randomizer"); return 0; }
static int lua_ach_get(lua_State *L) {
    const struct ach *a = &ach_a[ach_arg(L)]; lua_newtable(L); lua_pushstring(L, a->id); lua_setfield(L, -2, "id"); lua_pushstring(L, a->name); lua_setfield(L, -2, "name"); lua_pushstring(L, a->text); lua_setfield(L, -2, "text"); lua_pushinteger(L, a->points); lua_setfield(L, -2, "points");
    lua_pushinteger(L, a->have); lua_setfield(L, -2, "have"); lua_pushinteger(L, a->want); lua_setfield(L, -2, "want"); if (a->when) { lua_pushinteger(L, (lua_Integer)a->when); lua_setfield(L, -2, "unlocked"); } return 1;
}
static int lua_ach_list(lua_State *L) { ach_init(); lua_newtable(L); int k = 0; for (int i = 0; i < ach_n; i++) if (!ach_a[i].mod || ach_a[i].active) { lua_pushstring(L, ach_a[i].id); lua_rawseti(L, -2, ++k); } return 1; }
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
/* The window: Tab or Select (native_menu.h). Its keys and buttons only come here */
static struct { int show; float y, vel, step; nk_uint ox; unsigned char key[512]; } ach_ui;
static int mad2_ach_on(void) { ach_init(); return !ach.off; }
static void ach_notices(int on) { pthread_mutex_lock(&ach_mu); ach.notices = on; ach_save(); pthread_mutex_unlock(&ach_mu); }
static void ach_tab(int d) { ach_ui.show = (ach_ui.show + d + 3) % 3; ach_ui.y = 0; }
static void mad2_ach_key(u32 sc, int down) {
    if (sc >= 512) return; int first = down && !ach_ui.key[sc]; ach_ui.key[sc] = (unsigned char)down; if (!down) return;
    if (sc == SDL_SCANCODE_PAGEUP) ach_ui.step -= .85f; else if (sc == SDL_SCANCODE_PAGEDOWN) ach_ui.step += .85f; else if (sc == SDL_SCANCODE_HOME) ach_ui.y = 0; else if (sc == SDL_SCANCODE_END) ach_ui.y = 1e6f;
    if (!first) return; if (sc == SDL_SCANCODE_LEFT || sc == SDL_SCANCODE_A || sc == SDL_SCANCODE_Q) ach_tab(-1); else if (sc == SDL_SCANCODE_RIGHT || sc == SDL_SCANCODE_D || sc == SDL_SCANCODE_E) ach_tab(1); else if (sc == SDL_SCANCODE_N) ach_notices(!ach.notices);
}
static void mad2_ach_pad(u16 held, u16 pressed, float stick) {      /* D-pad and either stick, LB / RB, Y */
    ach_ui.vel = stick ? -stick : held & 1 ? -1 : held & 2 ? 1 : 0; if (pressed & 0x104) ach_tab(-1); if (pressed & 0x208) ach_tab(1); if (pressed & 0x8000) ach_notices(!ach.notices);
}
static void mad2_ach_window(struct nk_context *ctx, int sw, int sh, float dt) {
    ach_init(); int have = 0, pts = 0, all = 0, mods = 0, first = 0, n = ach_n, total = 0, quit = 0; for (int i = 0; i < n; i++) if (!ach_hidden(&ach_a[i])) { total++; all += ach_a[i].points; if (ach_a[i].when) have++, pts += ach_a[i].points; }
    if (!g_menu.cup_tex && g_menu.scale > 0) { int k = (int)floorf(30 * g_menu.scale + .5f); unsigned char *px = malloc((size_t)k * k * 4); if (px) { ui_cup(px, k); if (!g_lua.dev) g_lua.dev = g_menu.dev; g_menu.cup_tex = mad2_lua_create_rgba_texture(k, k, px); free(px); } }
    float w = sw - 40 < 760 ? sw - 40 : 760, h = sh - 40 < 620 ? sh - 40 : 620; if (w < 320) w = 320; if (h < 240) h = 240; const struct nk_rect at = nk_rect((sw - w) / 2, (sh - h) / 2, w, h); static int of_w, of_h; const char *const T = "Achievements";
    if (of_w != sw || of_h != sh) { if (of_w && nk_window_find(ctx, T)) nk_window_set_bounds(ctx, T, at); of_w = sw; of_h = sh; }
    if (nk_begin(ctx, T, at, NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_TITLE | NK_WINDOW_NO_SCROLLBAR)) {
        char b[200]; nk_layout_row_dynamic(ctx, 22, 1); snprintf(b, sizeof b, "%d of %d unlocked, %d of %d points", have, total, pts, all); nk_label_colored(ctx, b, NK_TEXT_LEFT, nk_rgb(255, 215, 90));
        { nk_size v = (nk_size)have; nk_layout_row_dynamic(ctx, 12, 1); nk_progress(ctx, &v, (nk_size)(total ? total : 1), NK_FIXED); }
        nk_layout_row_dynamic(ctx, 24, 5); static const char *const what[3] = { "All", "Unlocked", "Still to get" }; for (int i = 0; i < 3; i++) if (nk_option_label(ctx, what[i], ach_ui.show == i) && ach_ui.show != i) ach_ui.show = i, ach_ui.y = 0;
        { nk_bool on = ach.notices; nk_checkbox_label(ctx, "Notices", &on); if (!on != !ach.notices) ach_notices(on); } if (nk_button_label(ctx, "Close")) quit = 1;
        float gh = nk_window_get_content_region(ctx).h - 22 - 12 - 24 - 20 - 5 * ctx->style.window.spacing.y - 2 * ctx->style.window.padding.y; if (gh < 60) gh = 60;
        float v = ach_ui.vel; if (ach_ui.key[SDL_SCANCODE_UP] || ach_ui.key[SDL_SCANCODE_W]) v = -1; if (ach_ui.key[SDL_SCANCODE_DOWN] || ach_ui.key[SDL_SCANCODE_S]) v = 1; ach_ui.y += v * 900 * (dt > .1f ? .1f : dt) + ach_ui.step * gh; ach_ui.step = 0; if (ach_ui.y < 0) ach_ui.y = 0;
        nk_layout_row_dynamic(ctx, gh, 1); nk_uint oy = (nk_uint)ach_ui.y, was = oy;
        if (nk_group_scrolled_offset_begin(ctx, &ach_ui.ox, &oy, "list", NK_WINDOW_BORDER)) {
            for (int i = 0; i < n; i++) {
                const struct ach *a = &ach_a[i]; if (ach_hidden(a) || (ach_ui.show == 1 && !a->when) || (ach_ui.show == 2 && a->when)) continue; const char *head = a->m1 && !first++ ? "The first game's minigames" : i >= ach_mad2 && !mods++ ? "From mods" : NULL;
                if (head) { nk_layout_row_dynamic(ctx, 22, 1); nk_label_colored(ctx, head, NK_TEXT_LEFT, nk_rgb(255, 215, 90)); } ach_row(ctx, a);
            }
            nk_group_scrolled_end(ctx); if (oy != was) ach_ui.y = (float)oy;      /* the mouse, or there is no more */
        }
        nk_layout_row_dynamic(ctx, 20, 1); if (mad2_kb_used) snprintf(b, sizeof b, "Up / Down: scroll     Left / Right: which ones     N: notices     %s or Esc: close", g_menu.ach_name); else snprintf(b, sizeof b, "Stick or D-pad: scroll     LB / RB: which ones     Y: notices     B or Select: close");
        nk_label_colored(ctx, b, NK_TEXT_CENTERED, nk_rgb(160, 160, 160));
    }
    nk_end(ctx); if (quit) g_menu.ach_close = 1; if (g_menu.ach_close) memset(ach_ui.key, 0, sizeof ach_ui.key);
}
#endif
