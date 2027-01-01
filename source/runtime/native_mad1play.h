/* Plays levels and minigames of the first game with their own scripts (native_mad1vm.h) inside this game. Made by the launcher from the player's own copy (launcher/m1kit.go), next to
 * Waterhole.bld: Waterhole.stream = objects and scripts, Waterhole.kit = models, animations, pictures, fonts, texts, sounds; line "V x y z s" in Waterhole.area: place = units * s + (x y z).
 * The level itself (ground, scenery) is this game's; the first game's figures are drawn into its picture at the end of the world pass, its pictures over it.
 * Test: MAD2_MP_KEYS="SECOND:BUTTON ..." (seconds since the scripts began; names of mv_pad), MAD2_MP_AUTO=MS (Lemur Rave: hits every note so long after it appears), MAD2_MP_TRACE=1|2. */
#ifndef MAD2_NATIVE_MAD1PLAY_H
#define MAD2_NATIVE_MAD1PLAY_H
#include <errno.h>
#include <stdarg.h>
#include <strings.h>
#include "native_mad1vm.h"
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-value"
#include "third_party/stb/stb_vorbis.c"
#pragma GCC diagnostic pop
#undef L
#undef R
#undef C

/* ---- the kit ---- */
struct mp_tex { char name[48]; int w, h, clear; const u8 *px; u32 tex; int icon, set; };      /* icon: 0 not looked yet, -1 no button, else button + 1; set: icon set it shows */
struct mp_mat { char tex[32]; u8 col[4]; s32 first, count; };
struct mp_pt { float p[3], n[3], uv[2]; u8 c[4], j[4]; float w[4]; };
struct mp_mdl { char name[48]; int nj, nb, nm, np, nt; const u8 *j; const struct mp_mat *m; const struct mp_pt *p; const u16 *t; float lo[3], hi[3]; int seen, *vb, *vn; float reach; int drawn; void *own[2]; };
struct mp_anm { char name[48]; int nj; float len; const u32 *n; const float *k; };
struct mp_snd { char name[48]; int rate, ch, kind; const u8 *d; u32 n; s16 *pcm; u32 len; };
struct mp_fnt { char name[48]; float h; int n; const u16 *map; const float *g; char tex[32]; };
static struct {
    int on, run, nt, nm, na, ns, nf; u8 *kit, *stream; u32 nkit; struct mp_tex t[1200]; struct mp_mdl m[300]; struct mp_anm a[1200]; struct mp_snd s[1200]; struct mp_fnt f[8]; const char *txt[1200]; int ntxt;
    u32 serial; float org[3], scale, area[16][10]; int nar; M1Obj *own; float owned[3];          /* own: the script's player that is this game's own body right now */
    double last, acc; u32 cam[8]; int ncam; M1Obj *camera, *from; double seek; float eye[3], look[3], fov; u16 was; u32 blk, dev; float vp[16]; int have_vp, clears, clears_was, persp, leaving; char dir[1100];
} mp;
static int mp_trace(void) { static int t = -1; if (t < 0) t = getenv("MAD2_MP_TRACE") ? atoi(getenv("MAD2_MP_TRACE")) : 0; return t; }
static int mad2_load_level(const char *name), mad2_change_level(const char *level), mad2_ml_over(int won);
/* ---- the first game's save game (memory card) of a story level: the value variables of global.stream, "<MAD2_SAVE_DIR>/first-game.sav" ---- */
static int mp_story_save(void) { return mp.on && mp.nar > 1 && mad2_ml_story[0] && !strcmp(mp.dir, mad2_ml_story); }
static int mvh_save_enabled(void) { return mp_story_save(); }
static const char *mp_story_key(void)
{   /* "kingofnyplay" -> "kingofny": the level number the scripts read as Current Level */
    const char *b = strrchr(mad2_ml_story, '/'), *k = strrchr(mad2_ml_story, '\\'); static char key[40]; if (!b || (k && k > b)) b = k; b = b ? b + 1 : mad2_ml_story;
    snprintf(key, sizeof key, "%s", b); size_t n = strlen(key); if (n > 4 && !strcmp(key + n - 4, "play")) key[n - 4] = 0; return key;
}
static int mp_level_no(void)
{
    static const struct { const char *k; int n; } L[] = {{"kingofny", 0}, {"escape", 1}, {"street", 2}, {"mutiny", 3}, {"jungle", 4}, {"lemurs", 6}, {"banquet", 7}, {"coming", 8}, {"coming2", 8}, {"beach", 9}, {"rescue", 10}, {"battle", 11}, {"rave", 5}, {"shuffle", 12}};
    const char *k = mp_story_key(); for (size_t i = 0; i < sizeof L / sizeof *L; i++) if (!strcmp(k, L[i].k)) return L[i].n; return 0;
}
static u32 mp_save_crc(const u8 *p, size_t n) { u32 h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
static void mvh_save_write(void)
{   /* tmp + rename: a player losing power while saving keeps the save before it */
    if (!mp_story_save()) return;
    char d[1024], path[1200], tmp[1220]; mad2_save_dir(d, sizeof d); snprintf(path, sizeof path, "%s/first-game.sav", d); snprintf(tmp, sizeof tmp, "%s/first-game.sav.tmp", d);
    u8 b[16384]; size_t o = 8; memcpy(b, "MAD1SAV1", 8); int n = g_mv.ngvar; memcpy(b + o, &n, 4); o += 4;
    for (int i = 0; i < n; i++) { M1Obj *v = g_mv.gvar[i]; size_t l = strlen(v->name); if (l > 255 || o + l + 6 + 4 > sizeof b) break; b[o++] = (u8)l; memcpy(b + o, v->name, l); o += l;
        if (v->val.t == 0x10) { b[o++] = 1; float f = v->val.f; memcpy(b + o, &f, 4); } else { b[o++] = 0; int32_t x = v->val.t == 0x20 ? (int32_t)mv_num(v->val) : v->val.i; memcpy(b + o, &x, 4); } o += 4; }
    u32 crc = mp_save_crc(b, o); memcpy(b + o, &crc, 4); o += 4;
    FILE *f = fopen(tmp, "wb"); if (!f) { fprintf(stderr, "mad1save: cannot write %s: %s\n", tmp, strerror(errno)); return; }
    int bad = fwrite(b, 1, o, f) != o; if (!bad) bad = fflush(f) != 0; if (!bad) bad = fsync(fileno(f)) != 0; if (fclose(f) && !bad) bad = 1;
    if (bad || rename(tmp, path)) { fprintf(stderr, "mad1save: cannot write %s: %s\n", path, strerror(errno)); remove(tmp); return; }
    if (mp_trace()) fprintf(stderr, "mad1save: wrote %d values to %s\n", n, path);
}
static void mp_save_load(void)
{   /* after global.stream is loaded, before the level is: the restore scripts of the level read the globals */
    if (!mp_story_save()) return;
    char d[1024], path[1200]; mad2_save_dir(d, sizeof d); snprintf(path, sizeof path, "%s/first-game.sav", d);
    FILE *f = fopen(path, "rb"); if (!f) return; static u8 b[65536]; size_t z = fread(b, 1, sizeof b, f); int more = fgetc(f) != EOF; fclose(f);
    if (more || z < 16 || memcmp(b, "MAD1SAV1", 8) || mp_save_crc(b, z - 4) != mv_u32(b + z - 4)) { fprintf(stderr, "mad1save: ignoring malformed %s\n", path); return; }
    u32 n = mv_u32(b + 8), o = 12, got = 0; if (n > 256) { fprintf(stderr, "mad1save: ignoring malformed %s\n", path); return; }
    for (u32 i = 0; i < n; i++) {
        if (o + 1 > z - 4) { fprintf(stderr, "mad1save: ignoring malformed %s\n", path); return; } size_t l = b[o++]; if (l > 200 || o + l + 5 > z - 4) { fprintf(stderr, "mad1save: ignoring malformed %s\n", path); return; }
        char nm[201]; memcpy(nm, b + o, l); nm[l] = 0; o += l; u8 type = b[o++]; int32_t iv; float fv; if (type > 1) { fprintf(stderr, "mad1save: ignoring malformed %s\n", path); return; }
        memcpy(&iv, b + o, 4); memcpy(&fv, b + o, 4); o += 4; M1Obj *v = mv_get(M1_VAR, nm); if (!v || v->base != M1_VAR) continue;
        v->val = type ? mv_flt(fv) : mv_int(iv); got++;
    }
    if (o != z - 4) { fprintf(stderr, "mad1save: ignoring malformed %s\n", path); return; }
    if (mp_trace() || got) fprintf(stderr, "mad1save: %u values from %s\n", got, path);
}
/* The first game's own map kept the live globals in memory: losing the last life or a guard sets lives and checkpoint in them, then opens the map and the
 * level again; it does not reload the memory card. Here a level always starts from global.stream, so a lost restart keeps these values aside for it. */
static struct { int pending, n; char name[128][64]; M1Val val[128]; } mp_live;
static void mp_live_capture(void) { int i; mp_live.pending = 1; mp_live.n = g_mv.ngvar > 128 ? 128 : g_mv.ngvar; for (i = 0; i < mp_live.n; i++) { M1Obj *v = g_mv.gvar[i]; snprintf(mp_live.name[i], sizeof mp_live.name[i], "%s", v->name); mp_live.val[i] = v->val; } }
static void mp_live_apply(void) { int i, got = 0; M1Obj *lv = NULL, *cp = NULL; for (i = 0; i < mp_live.n; i++) { M1Obj *v = mv_get(M1_VAR, mp_live.name[i]); if (!v || v->base != M1_VAR) continue; v->val = mp_live.val[i]; got++; if (!strcmp(v->name, "ZoosterLives")) lv = v; else if (!strcmp(v->name, "Current_Checkpoint_Index")) cp = v; } if (mp_trace() || got) fprintf(stderr, "mad1save: %d live values of the lost level kept (lives %g, checkpoint %g)\n", got, lv ? mv_num(lv->val) : -1.f, cp ? mv_num(cp->val) : -1.f); }
/* a level's areas were put together by the launcher (storylevel.go), each has its own shift: mp.org = the one of the area this place is in or nearest to */
static int mp_at(const float *p)
{
    int i, k, b = 0; float best = 1e30f; if (mp.nar < 2) return 0; for (i = 0; i < mp.nar; i++) { const float *a = mp.area[i]; float d = 0; for (k = 0; k < 3; k++) { float e = p[k] < a[4 + k] ? a[4 + k] - p[k] : p[k] > a[7 + k] ? p[k] - a[7 + k] : 0; d += e * e; } if (d < best) { best = d; b = i; } }
    memcpy(mp.org, mp.area[b], 12); return b;
}
/* Marty with a controller, in play: this game's own Marty is he; else (cutscenes, his kick) the script moves its figure and the body is out of sight */
int mad2_mp_walk; s16 mad2_mp_walkto[2];
static void mp_tour(M1Obj *o)
{   /* test: MAD2_MP_TOUR="60:4:0" = from this second on the player is put on one checkpoint, card, teleporter or "...Trigger" after the other, 4 seconds each (only those counted in which the player is ours), the first 0 left out; only places 30 feet apart */
    static const char *w; static float from, step; static int k = -1, at, n; static double t, last; static float P[400][3]; static char N[400][40]; int i, j; if (!w) { w = getenv("MAD2_MP_TOUR"); if (!w) w = ""; if (sscanf(w, "%f:%f:%d", &from, &step, &at) != 3) w = ""; } if (!*w || !o || g_mv.now * .001f < from) return;
    if (k < 0) { for (i = 0; i < g_mv.actors->nit && n < 400; i++) { M1Obj *c = g_mv.actors->it[i]; if (c->proto || !(strcasestr(c->name, "check") || strcasestr(c->name, "powerst") || strcasestr(c->name, "teleport") || strcasestr(c->name, "trigger") || strcasestr(c->name, "zooven")) || strcasestr(c->name, "counter") || (!c->pos[0] && !c->pos[2])) continue; for (j = 0; j < n; j++) if (mv_dist(P[j], c->pos) < 360) break; if (j < n) continue; memcpy(P[n], c->pos, 12); snprintf(N[n++], 40, "%s", c->name); } k = at; fprintf(stderr, "tour: %d places\n", n); }
    if (k >= n) return; double d = g_mv.now * .001 - last; last = g_mv.now * .001; if (d > 0 && d < .2) t += d; if (k == at && !t) t = step; if (t >= step) { t = .0001; if (k > 0) fprintf(stderr, "tour: %d ended at %.0f %.0f %.0f\n", k - 1, o->pos[0], o->pos[1], o->pos[2]); memcpy(o->pos, P[k], 12); fprintf(stderr, "tour %.1f [picture %u]: %d %s at %.0f %.0f %.0f\n", last, mad2_native_presents, k, N[k], P[k][0], P[k][1], P[k][2]); k++; }
}
static void mp_walker(M1Obj *o)
{   mp_tour(o);   /* test: MAD2_MP_WALK="33:Powerstone_Marty_00;40:..." = from this second of the script on the stick points to that actor (~Name: stop 6 feet before it) */
    static const char *w; const char *p, *q; float t, dx, dz, l, stop = 8; char n[64] = ""; M1Obj *a = NULL; int i; if (!w) { w = getenv("MAD2_MP_WALK"); if (!w) w = ""; } mad2_mp_walk = 0; if (!*w || !o) return;
    for (p = w; p && *p; p = q ? q + 1 : NULL) { q = strchr(p, ';'); if (sscanf(p, "%f", &t) == 1 && g_mv.now * .001f >= t && (p = strchr(p, ':'))) snprintf(n, sizeof n, "%.*s", (int)(q ? q - p - 1 : (long)strlen(p) - 1), p + 1); }
    { char *h = strchr(n, '#'); M1Obj *c = h ? mv_get(M1_VAR, "Mini_Game_Completion_COUNTER") : NULL; if (h) { static int had = -1; int k = c ? (int)mv_num(c->val) : 0; snprintf(h, sizeof n - (size_t)(h - n), "%d", k); if (k != had && mp_trace() > 0) fprintf(stderr, "mad1play: %.1f the counter is at %d\n", g_mv.now * .001f, k); had = k; } }          /* "Check Point #" = the next one of Gloria's race */
    p = n; int put = *p == '='; if (put) p++; if (*p == '~') p++, stop = 72; for (i = 0; i < g_mv.actors->nit; i++) if (!g_mv.actors->it[i]->proto && !strcmp(g_mv.actors->it[i]->name, p)) a = g_mv.actors->it[i];
    static M1Obj *was; if (put && a && was != a) { was = a; memcpy(o->pos, a->pos, 12); mad2_mp_walk = 1; mad2_mp_walkto[0] = mad2_mp_walkto[1] = 0; return; }
    { static char at[64]; static u32 last; if (g_mv.now < last) *at = 0; last = g_mv.now; float v[3]; if (put && !a && strcmp(at, p) && sscanf(p, "%f/%f/%f", v, v + 1, v + 2) == 3) { snprintf(at, sizeof at, "%s", p); memcpy(o->pos, v, 12); mad2_mp_walk = 1; mad2_mp_walkto[0] = mad2_mp_walkto[1] = 0; return; } if (put && !a) return; }          /* =x/y/z: put there once */
    float tx = 0, tz = 0; if (a) tx = a->pos[0], tz = a->pos[2]; else if (sscanf(p, "%f/%f", &tx, &tz) != 2) return;          /* 4173/6624 = a place, first game's units */
    dx = tx - o->pos[0]; dz = tz - o->pos[2]; l = sqrtf(dx * dx + dz * dz); mad2_mp_walk = 1; mad2_mp_walkto[0] = mad2_mp_walkto[1] = 0; if (l < stop) return;
    float rx = mp.vp[0], rz = mp.vp[8], fx = mp.vp[3], fz = mp.vp[11], r = sqrtf(rx * rx + rz * rz), f = sqrtf(fx * fx + fz * fz); if (r > 0 && f > 0) { mad2_mp_walkto[0] = (s16)(30000 * (dx * rx + dz * rz) / l / r); mad2_mp_walkto[1] = (s16)(30000 * (dx * fx + dz * fz) / l / f); }
    {   /* no way forward for half a second: jump */
        static float at[3]; static double t; double c = mad2_game_clock; if (c < t || mv_dist(at, o->pos) > 12) { memcpy(at, o->pos, 12); t = c; } if (c > t + .5) { if (mp_trace() > 0 && mad2_mp_walk == 1) { float u[3], v[3], N[3]; mp_at(o->pos); fprintf(stderr, "mad1play stuck, free way ahead in m:"); for (i = 0; i < 9; i++) { u[0] = o->pos[0] * mp.scale + mp.org[0]; u[1] = o->pos[1] * mp.scale + mp.org[1] + .15f + i * .5f; u[2] = o->pos[2] * mp.scale + mp.org[2]; v[0] = u[0] + 4 * dx / l; v[1] = u[1]; v[2] = u[2] + 4 * dz / l; fprintf(stderr, " %.2f", 4 * m1_ray(u, v, N)); } fprintf(stderr, "\n");
        static int once; if (!once && g_mv.now > 47000) { once = 1; for (int hy = 0; hy < 5; hy++) { static const float H[5] = {.6f, 6, 15, 40, 90}; fprintf(stderr, "mad1play wall at height %.1f:", H[hy]); for (i = -14; i <= 14; i++) { u[0] = o->pos[0] * mp.scale + mp.org[0] - 1; u[1] = v[1] = o->pos[1] * mp.scale + mp.org[1] + H[hy]; u[2] = v[2] = o->pos[2] * mp.scale + mp.org[2] + i * 2; v[0] = u[0] + 5; N[0] = N[1] = N[2] = 0; float fr = m1_ray(u, v, N); fprintf(stderr, " %.2f/%.1f", u[0] + 5 * fr, N[0]); } fprintf(stderr, "\n"); } } }
        if (!getenv("MAD2_MP_NOJUMP")) mad2_mp_walk = 2; if (c > t + .8) t = c; }
    }
}
/* The player's character. The converter left one of Waterhole's totems awake deep below; its script Switcher.ai (230 steps in retail; the content packs put a few more in, all before step 97: mp_ss) waits in state 23 = step 24 and changes the character
 * in state 206. Its waiting steps are pointed at "remember who plays", "the new one is X" and "go to 206" (step 201) for the change, else at "wait". */
static const char *mp_char(void)
{   /* who plays now: "Alex" ... */
    u32 top = g_heap_top - 0x400u, a = rd32(0x44000000u + 0x1A030u), n; if (a < 0x10000u) return ""; a = rd32(a + 0x1C); if (a < 0x80000000u || a >= top) return ""; a = rd32(a + 0x20); if (a < 0x80000000u || a >= top) return "";
    n = rd32(a + 8); return n >= 0x80000000u && n < top ? (const char *)xrc_mem + n : "";
}
/* the player's body, but not the totem while it changes the character */
static int mp_body(u32 *who, u32 *b, u32 *h, u32 *ph) { const char *c = mp_char(); return mad2_sb_player(who, b, h, ph) && (mp.nar < 2 || !strcmp(c, "Alex") || !strcmp(c, "Gloria") || !strcmp(c, "Marty") || !strcmp(c, "Melman")); }
static int mp_ff, mp_scene;                                    /* a scene is being skipped (seconds of it so far) / one is on */
static u32 mp_sw, mp_ss; static int mp_swno;                                              /* its list of steps */
static void mp_switch(int k)
{   /* k = 0 Alex, 1 Gloria, 2 Marty, 3 Melman, -1 = wait */
    static const char N[] = "Player_Switcher/scripts/Switcher.ai"; static u32 op[260]; u32 top = g_heap_top, a, q; int i;
    if (!mp_sw && mp_swno) return;          /* looked for once a level: the search goes through all memory */
    if (!mp_sw) for (a = 0x80000000u; a + sizeof N < top; a++) {
        u8 *p = memmem(xrc_mem + a, top - a, N, sizeof N); if (!p) break; a = (u32)(p - xrc_mem); u32 s = a; while (s > a - 200 && memcmp(xrc_mem + s, ":/", 2)) s--; s--;          /* "C:/TFB/Content/..." */
        for (q = 0x80000000u; q + 4 <= top; q++) { u8 *r = memmem(xrc_mem + q, top - q, &s, 4); if (!r) break; q = (u32)(r - xrc_mem); if (q & 3) continue; u32 l = rd32(q + 0x18); if (mp_trace()) fprintf(stderr, "mad1play: totem? %x: %x %x %x %x %x %x %x\n", q - 8, rd32(q), rd32(q + 0x14), l, rd32(q + 0x1c), l >= 0x80000000u && l + 0x18 < top ? rd32(l + 8) : 0, l >= 0x80000000u && l + 0x18 < top ? rd32(l + 0xc) : 0, l >= 0x80000000u && l + 0x18 < top ? rd32(l + 0x14) : 0); if (l < 0x80000000u || l + 0x20 > top || (l & 3) || rd32(l + 8) < 230 || rd32(l + 8) > 256) continue;
            u32 n, d = rd32(l + 0x14); n = rd32(l + 8) - 230; if (d < 0x80000000u || d + 920 + 4 * n > top) continue; for (i = 0; i < 230 + (int)n; i++) op[i] = rd32(d + 4 * i);
            /* the four "the new one is X" must be where they are expected: the same kind of step, writing to the same variable, three apart, four different values */
            int good = 1; for (i = 0; i < 4; i++) { u32 c = op[189 + n + 3 * i], c0 = op[189 + n]; if (c < 0x80000000u || c >= top || rd32(c) != rd32(c0) || rd32(c + 0x24) != rd32(c0 + 0x24) || (i && rd32(c + 0x28) == rd32(op[186 + n + 3 * i] + 0x28))) good = 0; } if (!good) { fprintf(stderr, "mad1play: a totem script of %u steps that is not as expected\n", n + 230); continue; }
            mp_sw = d; mp_ss = n; if (mp_trace()) fprintf(stderr, "mad1play: the totem's script at %x\n", q - 8); break; }
        if (mp_sw) break; }
    if (!mp_sw) { mp_swno = 1; fprintf(stderr, "mad1play: no totem script\n"); return; }
    const u32 *o = op + mp_ss;
    if (mp_trace()) for (i = 0; i < 4 && k >= 0 && k < 4; i++) { u32 r = rd32(o[189 + 3 * i] + 0x28), n = r >= 0x80000000u && r < top ? rd32(r + 8) : 0; fprintf(stderr, "mad1play: choice %d: %x -> %.20s\n", i, r, n >= 0x80000000u && n < top ? (char *)xrc_mem + n : "?"); }
    if (getenv("MAD2_MP_NOSW")) return;
    if (k < 0) { wr32(mp_sw + 4 * 24, o[183]); return; }
    u32 step[6] = {o[97], o[98], o[99], o[189 + 3 * k], o[201], o[183]};          /* the totem takes the controller (that keeps it awake), "he plays now", away with him, the new one, state 206, end */
    wr32(mp_sw + 4 * (225 + mp_ss), o[229]); for (i = 0; i < 6; i++) wr32(mp_sw + 4 * (29 - i), step[5 - i]);          /* (225: no "Use" on the screen afterwards) */
}
static int mp_other;          /* the player is none of the four animals */
static M1Obj *mp_owner(void)
{
    if (mp_trace()) { static char was[24]; if (strncmp(was, mp_char(), 20)) { snprintf(was, sizeof was, "%s", mp_char()); fprintf(stderr, "mad1play %.3f of the game: player is <%s>\n", mad2_game_clock, was); } }
    { static int t = -1; static double st; if (t < 0) t = getenv("MAD2_MP_BECOME") ? atoi(getenv("MAD2_MP_BECOME")) : 0; if (t && mad2_game_clock > t && mp_sw) { if (!st) { st = mad2_game_clock; mp_switch(getenv("MAD2_MP_WHO") ? atoi(getenv("MAD2_MP_WHO")) : 0); fprintf(stderr, "mad1play: test, %s should become Alex\n", mp_char()); } else if (mad2_game_clock > st + .5) { mp_switch(-1); t = 0; } } }
    M1Obj *o = g_mv.players && g_mv.players->nit ? g_mv.players->it[0] : NULL; if (mp.nar < 2 || !o || !o->pad || o->frozen || o->gms ||  g_mv.mode[g_mv.level] != 2) return NULL;
    static const char *const C[4] = {"Alex", "Gloria", "Marty", "Melman"}; static int asked = -1; static double at; int k = 0; while (k < 4 && !(strstr(o->name, " Actor") && !strncmp(o->name, C[k], strlen(C[k])) && !strcmp(o->name + strlen(C[k]), " Actor"))) k++;
    mp_other = k == 4; if (k == 4) return o->body && mv_num(o->p[18]) == 0 && mv_num(o->p[14]) > 0 && mv_num(o->p[24]) > 0 ? o : NULL;          /* somebody else who walks and jumps (the penguins, the giant Mort): whoever is there carries them; what does neither (tank, crane, plane) is moved in mv_body */
    if (!mp_swno && strcmp(mp_char(), C[k])) { if (asked != k || mad2_game_clock > at + 5 || mad2_game_clock < at) { asked = k; at = mad2_game_clock; mp_switch(k); if (mp_trace()) fprintf(stderr, "mad1play %8.3f %s has to become %s\n", g_mv.now * .001f, mp_char(), C[k]); } else if (mad2_game_clock > at + .2) mp_switch(-1); return NULL; }
    if (asked >= 0) { asked = -1; mp_switch(-1); }
    return o;
}
static void mp_pl_off(void); static int mp_figure(void);
static int mp_ownview(void) { return !mp_other && (!mp.camera || !strcmp(mp.camera->name, "DEFAULT")); }          /* this game's camera follows the player; with any other one the picture is the script's, the player still walks (Tank_Game_Entrance) */
static void mvh_log(const char *s) { if (mp_trace()) fprintf(stderr, mp_trace() > 1 ? "mad1play %8.3f %s [picture %u]\n" : "mad1play %8.3f %s\n", g_mv.now * .001f, s, mad2_native_presents); }

/* Mad2's songs for Lemur Rave (launcher/rave.go): a second page of the five places in its song menu. Each place's script, title and recording ("Mad2_Music_01" for
 * "Rave_Music_01") are changed; the menu, the figures and the points stay the first game's. */
static struct { const u8 *file; const char *title; M1Script *own, *other; } mp_song[5]; static int mp_page;
static int mp_songs(void) { for (int i = 0; i < 5; i++) if (!mp_song[i].file || !mp_song[i].title) return 0; return 1; }
static void mp_songpage(int page)
{
    if (!mp_songs()) page = 0;
    for (int i = 0; i < 5; i++) {
        char n[32]; snprintf(n, sizeof n, "Song%02d_New_Master", i + 1); M1Obj *a = mv_get(M1_ACTOR, n); if (!a || !a->script) return;
        if (page && !mp_song[i].other && g_mv.nscripts < 512) { mp_song[i].own = a->script; mp_song[i].other = g_mv.scripts[g_mv.nscripts++] = mv_script(mp_song[i].file, "Mad2 song"); mv_bind(mp_song[i].other); }
        M1Script *w = page ? mp_song[i].other : mp_song[i].own; if (!w || w == a->script) continue;
        if (a->loc) { for (int k = 0; k < a->script->nloc; k++) mv_freevar(a->loc[k]); free(a->loc); a->loc = NULL; } a->script = w;      /* they rest while the menu is there, and begin anew (mv_activate) */
    }
    mp_page = page;
}
/* which song a picture of the menu stands for, 0 = none */
static int mp_songof(const char *n) { int a, b; if (sscanf(n, "RaveMenu2_%dSong%d", &a, &b) == 2 || sscanf(n, "Words: BestSong%d", &b) == 1) return b > 0 && b < 6 ? b : 0; return 0; }
static int mp_songmenu(void) { M1Obj *o = mp_songs() ? mv_get(M1_SPRITE, "RaveMenu2_1Song1") : NULL; return o && mv_num(o->p[7]) != 0; }
/* The triangles that tell whoever stands on them ("hit face trigger": water, slippery ground), sorted into columns of 256 units over their box. */
static struct { const float *t; int n, w, h; float x, z; int *at, *no; } mp_fc;
/* ground outside of all areas of the level (kit part GRND): the arcade game's plane flies 230 feet above two triangles. Height under x/z below `top`, -1e30 = none */
static struct { const float *t; int n; } mp_gr;
static float mp_farground(const float *p, float top)
{
    float best = -1e30f; int i, k; for (i = 0; i < mp_gr.n; i++) {
        const float *t = mp_gr.t + 9 * i; float e[3], s; for (k = 0; k < 3; k++) { const float *a = t + 3 * k, *b = t + 3 * ((k + 1) % 3); e[k] = (b[0] - a[0]) * (p[2] - a[2]) - (b[2] - a[2]) * (p[0] - a[0]); }
        if (!((e[0] >= 0 && e[1] >= 0 && e[2] >= 0) || (e[0] <= 0 && e[1] <= 0 && e[2] <= 0)) || !(s = e[0] + e[1] + e[2])) continue;
        s = (e[1] * t[1] + e[2] * t[4] + e[0] * t[7]) / s; if (s <= top && s > best) best = s; }
    return best;
}
static void mp_faces(const float *t, int n)
{
    int i, k, pass, c, r; float X = 1e9f, Z = 1e9f, Y = -1e9f, W = -1e9f; free(mp_fc.at); free(mp_fc.no); memset(&mp_fc, 0, sizeof mp_fc); if (n < 1) return;
    for (i = 0; i < 3 * n; i++) { float x = t[3 * i], z = t[3 * i + 2]; if (x < X) X = x; if (x > Y) Y = x; if (z < Z) Z = z; if (z > W) W = z; }
    mp_fc.t = t; mp_fc.n = n; mp_fc.x = X; mp_fc.z = Z; mp_fc.w = (int)((Y - X) / 256) + 1; mp_fc.h = (int)((W - Z) / 256) + 1; if ((float)mp_fc.w * mp_fc.h > 4e6f || !(mp_fc.at = calloc((size_t)mp_fc.w * mp_fc.h + 1, sizeof(int)))) { mp_fc.n = 0; return; }
    for (pass = 0; pass < 2; pass++) {          /* count, then put in */
        for (i = 0; i < n; i++, t += 9) { int a[4]; float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}; for (k = 0; k < 3; k++) for (c = 0; c < 2; c++) { float q = t[3 * k + 2 * c]; if (q < lo[c]) lo[c] = q; if (q > hi[c]) hi[c] = q; } a[0] = (int)((lo[0] - X) / 256); a[1] = (int)((hi[0] - X) / 256); a[2] = (int)((lo[1] - Z) / 256); a[3] = (int)((hi[1] - Z) / 256);
            for (r = a[2]; r <= a[3]; r++) for (c = a[0]; c <= a[1]; c++) { int *q = &mp_fc.at[r * mp_fc.w + c]; if (pass) mp_fc.no[--*q] = i; else ++*q; } }
        if (!pass) { for (i = 1; i <= mp_fc.w * mp_fc.h; i++) mp_fc.at[i] += mp_fc.at[i - 1]; mp_fc.no = malloc(sizeof(int) * (mp_fc.at[mp_fc.w * mp_fc.h] + 1)); if (!mp_fc.no) { mp_fc.n = 0; return; } }
        t = mp_fc.t;
    }
}
static int mvh_face(M1Obj *o)
{
    int c, r, i, k; if (!mp_fc.n || o->pos[0] < mp_fc.x || o->pos[2] < mp_fc.z) return 0; c = (int)((o->pos[0] - mp_fc.x) / 256); r = (int)((o->pos[2] - mp_fc.z) / 256); if (c >= mp_fc.w || r >= mp_fc.h) return 0;
    for (i = mp_fc.at[r * mp_fc.w + c]; i < mp_fc.at[r * mp_fc.w + c + 1]; i++) {
        const float *t = mp_fc.t + 9 * mp_fc.no[i]; float e[3], s; for (k = 0; k < 3; k++) { const float *a = t + 3 * k, *b = t + 3 * ((k + 1) % 3); e[k] = (b[0] - a[0]) * (o->pos[2] - a[2]) - (b[2] - a[2]) * (o->pos[0] - a[0]); }
        if (!((e[0] >= 0 && e[1] >= 0 && e[2] >= 0) || (e[0] <= 0 && e[1] <= 0 && e[2] <= 0)) || (s = e[0] + e[1] + e[2]) == 0) continue;
        if (fabsf((e[1] * t[1] + e[2] * t[4] + e[0] * t[7]) / s - o->pos[1]) < 9) return 1;
    }
    return 0;
}
static int mp_kit(u8 *d, u32 n)
{
    u32 o = 8; mp_faces(NULL, 0); mp_gr.n = 0; if (n < 8 || memcmp(d, "M1KT", 4) || mv_u32(d + 4) != 1) return 0;
    while (o + 56 <= n) {
        const u8 *b = d + o + 56; u32 z = mv_u32(d + o + 4), i; const char *nm = (const char *)d + o + 8; if (o + 56 + z > n) return 0;
        if (!memcmp(d + o, "TEX ", 4) && mp.nt < 1200) { struct mp_tex *t = &mp.t[mp.nt++]; memcpy(t->name, nm, 48); t->w = (int)mv_u32(b); t->h = (int)mv_u32(b + 4); t->clear = (int)mv_u32(b + 8); t->px = b + 12; if (12 + (u32)(t->w * t->h) * 4 > z) return 0; }
        if (!memcmp(d + o, "MDL ", 4) && mp.nm < 300) {
            struct mp_mdl *m = &mp.m[mp.nm++]; int k; memcpy(m->name, nm, 48); m->nj = (int)mv_u32(b); m->nm = (int)mv_u32(b + 4); m->np = (int)mv_u32(b + 8); m->nt = (int)mv_u32(b + 12); m->nb = (int)(mv_u32(b + 16) >> 8); if (m->nb <= 0 || m->nb > m->nj) m->nb = m->nj; m->j = b + 20;
            m->m = (const void *)(m->j + 100 * m->nj); m->p = (const void *)(m->m + m->nm); m->t = (const void *)(m->p + m->np); if ((const u8 *)(m->t + 3 * m->nt) > b + z || m->nj > 255) return 0;
            for (k = 0; k < 3; k++) m->lo[k] = 1e9f, m->hi[k] = -1e9f;
        }
        if (!memcmp(d + o, "ANM ", 4) && mp.na < 1200) { struct mp_anm *a = &mp.a[mp.na++]; memcpy(a->name, nm, 48); a->nj = (int)mv_u32(b); a->len = mv_f32(b + 4); a->n = (const void *)(b + 8); a->k = (const void *)(b + 8 + 4 * a->nj); }
        if (!memcmp(d + o, "SND ", 4) && mp.ns < 1200) { struct mp_snd *s = &mp.s[mp.ns++]; memcpy(s->name, nm, 48); s->rate = (int)mv_u32(b); s->ch = (int)mv_u32(b + 4); s->kind = (int)mv_u32(b + 8); s->d = b + 12; s->n = z - 12; s->pcm = NULL; s->len = s->kind ? s->n / 36 * 64 / s->ch : s->n / 2 / s->ch; if (s->kind == 2) { if (z < 16) return 0; s->len = mv_u32(b + 12); s->d += 4; s->n -= 4; } }
        if (!memcmp(d + o, "FACE", 4)) mp_faces((const float *)b, (int)(z / 36)); if (!memcmp(d + o, "GRND", 4)) { mp_gr.t = (const float *)b; mp_gr.n = (int)(z / 36); }
        i = !memcmp(nm, "Mad2_Song_0", 11) ? (u32)(nm[11] - '1') : 9; if (i < 5 && !memcmp(d + o, "SCR ", 4)) mp_song[i].file = b; if (i < 5 && z && !b[z - 1] && !memcmp(d + o, "TTL ", 4)) mp_song[i].title = (const char *)b;
        if (!memcmp(d + o, "FNT ", 4) && mp.nf < 8) { struct mp_fnt *f = &mp.f[mp.nf++]; memcpy(f->name, nm, 48); f->h = mv_f32(b); f->n = (int)mv_u32(b + 4); f->map = (const void *)(b + 8); f->g = (const void *)(b + 520); memcpy(f->tex, b + 520 + 20 * f->n, 32); }
        if (!memcmp(d + o, "TXT ", 4) && !mp.ntxt) for (i = 0; i < z && mp.ntxt < 1200; i += (u32)strlen((const char *)b + i) + 1) mp.txt[mp.ntxt++] = (const char *)b + i;
        o += 56 + z;
    }
    return 1;
}
#define MP_FIND(what, arr, n) static struct what *mp_##arr(const char *name) { size_t l = strcspn(name, "."); if (!l) return NULL; for (int i = 0; i < mp.n; i++) if (!strncasecmp(mp.arr[i].name, name, l) && (!mp.arr[i].name[l] || mp.arr[i].name[l] == '.')) return &mp.arr[i]; return NULL; }
MP_FIND(mp_tex, t, nt) MP_FIND(mp_snd, s, ns) MP_FIND(mp_fnt, f, nf)

/* what an actor or a picture shows: the CTFBModel object, its model file and animation list */
struct mp_look { struct mp_mdl *m; struct mp_anm *a[80]; float blend[80]; };
static struct mp_look *mp_look(const u8 *text)
{   /* text: "{GUID}  name" of the CTFBModel object */
    static struct { const u8 *b; int n; u8 g[16]; struct mp_look l; int known; } *k; static int nk; static u8 *of; u8 g[16]; int o, i, l; const u8 *q;
    if (of != mp.stream) { of = mp.stream; free(k); k = NULL; nk = 0; for (o = 0; o + 12 <= g_mv.nfile; o += 12 + (int)mv_u32(of + o + 4)) { const u8 *b = of + o + 12; int n = (int)mv_u32(of + o + 4); if (mv_u32(of + o) != 0x704 || n < 60 || strcmp((const char *)b + 12, "CTFBModel")) continue;
            for (i = 4; i + 8 <= n; i += (int)mv_u32(b + i)) { if (mv_u32(b + i) < 8) break; if (mv_u32(b + i + 4) == 0x40000000u) { k = realloc(k, sizeof *k * (nk + 1)); memset(&k[nk], 0, sizeof *k); k[nk].b = b; k[nk].n = n; memcpy(k[nk++].g, b + i + 8, 16); break; } } } }
    if (!mv_guidtext(text, g)) return NULL;
    for (i = 0; i < nk; i++) if (!memcmp(k[i].g, g, 16)) {
        if (!k[i].known) {
            k[i].known = 1; for (o = 0; (q = mv_set(k[i].b, k[i].n, "CSystemCommands", 0, o, &l)); o++) for (int j = 0; j < g_mvnf; j++) if (l >= 16 && !memcmp(g_mvf[j].guid, q, 16) && !strcmp(g_mvf[j].type, "rwID_CLUMP")) for (int c = 0; c < mp.nm && !k[i].l.m; c++) if (!strcasecmp(mp.m[c].name, g_mvf[j].name)) k[i].l.m = &mp.m[c];          /* the first one: a figure's footprint follows it */
            for (o = 0; (q = mv_set(k[i].b, k[i].n, "CTFBModel", 3, o, &l)); o++) { u32 id = mv_u32(q); M1File *f = l > 44 && id < 80 ? mv_file(q + 4) : NULL; if (f) { for (int c = 0; c < mp.na; c++) if (!strcasecmp(mp.a[c].name, f->name)) k[i].l.a[id] = &mp.a[c]; k[i].l.blend[id] = mv_u32(q + l - 4) / 30.f; } }
            if (!k[i].l.m) mvh_log("a model without a file");
        }
        return &k[i].l;
    }
    return NULL;
}
static struct mp_look *mp_look_of(M1Obj *o) { int l; const u8 *q = o->data ? o->kind == M1_ACTOR ? mv_set(o->data, o->ndata, "CProtoActor", 2, 0, &l) : mv_set(o->data, o->ndata, "SpriteObject", 15, 0, &l) : NULL; return q && l > 40 ? mp_look(q + 4) : NULL; }

/* ---- host of the scripts ---- */
static int mp_shown(uint32_t now) { static uint32_t at; static int on = -1; if (on < 0) on = getenv("MAD2_MP_DRAWN") ? (int)(atof(getenv("MAD2_MP_DRAWN")) * 1000) : 0; if (!on) return 0; if (now >= at + (uint32_t)on) at = now; return now == at; }          /* MAD2_MP_DRAWN=N: every N seconds a line for each figure drawn */
struct mp_vis { struct mp_look *look; int looked, anim, wasanim; float t, wast, mix, scale[3]; u32 stamp; float x, y, w, h, sx, sy, rot, al; u8 col[3]; int prio, vis; struct mp_vis *up; M1Obj *upo; int stat, known; float at[3], ground; int sk; float sp[3], sg[3], sn[3]; };
static struct mp_vis *mp_vis(M1Obj *o) { if (!o->host) { struct mp_vis *v = calloc(1, sizeof *v); o->host = v; v->anim = v->wasanim = -1; for (int i = 0; i < 3; i++) v->scale[i] = 1; int l; const u8 *m = o->kind == M1_ACTOR && o->data ? mv_set(o->data, o->ndata, "CSystemCommands", 1, 0, &l) : NULL; if (m && l >= 64) for (int i = 0; i < 3; i++) v->scale[i] = mv_len(mv_f32(m + 16 * i), mv_f32(m + 16 * i + 4), mv_f32(m + 16 * i + 8)); } struct mp_vis *v = o->host; if (!v->looked) { v->looked = 1; v->look = mp_look_of(o); } return v; }
static struct { double at; int p, pad; } mp_key[256]; static int mp_nkey;
static void mp_key1(const char *n, double at, int pad) { for (int k = 1; mv_pad[k]; k++) if (!strcmp(mv_pad[k], n)) { if (mp_nkey > 250) memmove(mp_key, mp_key + 128, 128 * sizeof *mp_key), mp_nkey -= 128; mp_key[mp_nkey].at = at; mp_key[mp_nkey].p = k; mp_key[mp_nkey].pad = pad; mp_nkey++; return; } }
static void mp_keys(const char *e, int pad) { char n[32]; double t; int c = 0; while (e && sscanf(e, "%lf:%31s%n", &t, n, &c) == 2) { e += c; mp_key1(n, t, pad); } }
static void mvh_spawned(M1Obj *o)
{
    static int au = -1, au2 = -1; static const char *const b[] = {"SP_Note_X", "x", "SP_Note_Circle", "circle", "SP_Note_Triangle", "triangle", "SP_Note_Square", "square"};
    if (au < 0) { au = getenv("MAD2_MP_AUTO") ? atoi(getenv("MAD2_MP_AUTO")) : 0; au2 = getenv("MAD2_MP_AUTO2") ? atoi(getenv("MAD2_MP_AUTO2")) : 0; }
    int p2 = o->owner && !strcmp(o->owner->name, "Note_Player2"), wait = p2 ? au2 : au;
    if (wait && o->proto) for (int i = 0; i < 8; i += 2) if (!strcmp(o->name, b[i])) mp_key1(b[i + 1], (g_mv.now + wait) * .001, p2 ? 2 : 1);
}
static void mp_unfriend(M1Obj *o); static void mp_psys_free(void *p);
static void mvh_removed(M1Obj *o) { mp_unfriend(o); if (o->kind == M1_PARTICLE) mp_psys_free(o->host); else free(o->host); o->host = NULL; }
/* ---- particles of the first game: CFXPartSpray systems, drawn as camera-facing quads ---- */
struct mp_ptc { float p[3], dir[3], vy, sp0, sp1, age, life, dragmul, sz0, sz1, g0, g1, d0, d1; uint8_t c0[4], c1[4]; };
struct mp_psys { M1Obj *o; struct mp_ptc *pt; int n, cap, maxp, activ; float emit; char tex[32]; struct mp_tex *tp; };
static void mp_psys_free(void *p) { struct mp_psys *s = p; if (s) { free(s->pt); free(s); } }
static struct mp_psys *mp_psys_of(M1Obj *o)
{
    struct mp_psys *s = o->host; if (s) return s;
    s = calloc(1, sizeof *s); o->host = s; s->o = o; int l; const uint8_t *q; uint32_t u; s->maxp = 50;
    if (o->data) {
        if ((q = mv_set(o->data, o->ndata, "CFXPartSpray", 13, 0, &l)) && l >= 4) { u = mv_u32(q); s->maxp = u > 200 ? 200 : (int)u; }
        if ((q = mv_set(o->data, o->ndata, "CFXPartSpray", 21, 0, &l)) && l > 0) { size_t z = strnlen((const char *)q, (size_t)l); if (z > 31) z = 31; memcpy(s->tex, q, z); s->tex[z] = 0; }
    }
    if (s->maxp < 1) s->maxp = 1; s->tp = s->tex[0] ? mp_t(s->tex) : NULL; return s;
}
static uint32_t mp_prng = 0x9e3779b9u;
static float mp_rnd(void) { uint32_t x = mp_prng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; mp_prng = x; return (x & 0xffffffu) / 16777216.f; }
static struct mp_snd *mp_sound(M1Obj *o) { int l; const u8 *q; struct mp_snd *s; if (!o || o->kind != M1_SOUND || !o->data) return NULL; q = mv_set(o->data, o->ndata, "CTFBSound", 1, 0, &l); s = q ? mp_s((const char *)q) : NULL; if (!s) s = mp_s(o->name); if (s && mp_page && !strncasecmp(o->name, "Rave_Music_0", 12)) { char b[32]; snprintf(b, sizeof b, "Mad2_Music_0%c", o->name[12]); struct mp_snd *m = mp_s(b); if (m) return m; } return s; }
static const s16 *mp_pcm(struct mp_snd *s)
{   /* unpacked when it is needed: 16 bit, one channel */
    static const s16 st[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static const s8 mv[8] = {-1, -1, -1, -1, 2, 4, 6, 8}; u32 i, k, o = 0; if (s->pcm || s->len < 2) return s->pcm; if (!(s->pcm = malloc(2 * s->len + 256))) return NULL;
    if (s->kind == 2) {          /* a song of Mad2, 11 MB unpacked: only one at a time */
        for (int j = 0; j < mp.ns; j++) if (mp.s[j].kind == 2 && &mp.s[j] != s && mp.s[j].pcm) { pthread_mutex_lock(&sb_mu); for (k = 0; k < 12; k++) if (sb_v[k].d == mp.s[j].pcm) sb_v[k].d = NULL; pthread_mutex_unlock(&sb_mu); free(mp.s[j].pcm); mp.s[j].pcm = NULL; }
        int e; stb_vorbis *v = stb_vorbis_open_memory(s->d, (int)s->n, &e, NULL); memset(s->pcm, 0, 2 * s->len + 256); if (!v) { mvh_log("a song cannot be read"); return s->pcm; }
        s16 two[4096]; int c = stb_vorbis_get_info(v).channels == 1 ? 1 : 2;
        while (o < s->len && (e = stb_vorbis_get_samples_short_interleaved(v, c, two, 4096)) > 0) for (int j = 0; j < e && o < s->len; j++) s->pcm[o++] = (s16)((two[c * j] + two[c * j + c - 1]) / 2);
        stb_vorbis_close(v); return s->pcm;
    }
    if (!s->kind) { for (i = 0; i < s->len; i++) { s16 a, b; memcpy(&a, s->d + 2 * s->ch * i, 2); memcpy(&b, s->d + 2 * s->ch * i + 2 * (s->ch - 1), 2); s->pcm[i] = (s16)((a + b) / 2); } return s->pcm; }
    for (i = 0; i + 36 * (u32)s->ch <= s->n && o + 64 <= s->len; i += 36 * (u32)s->ch) {          /* two channels: the left one */
        const u8 *b = s->d + i; s16 v0; int v, x; memcpy(&v0, b, 2); v = v0; x = b[2] > 88 ? 88 : b[2]; s->pcm[o++] = v0;
        for (k = 0; k < 63; k++) { int n = b[(4 + (k >> 3) * 4) * s->ch - (s->ch - 1) * 0 + (k >> 1 & 3)] >> (4 * (k & 1)) & 15, q = st[x], e = q >> 3; if (n & 1) e += q >> 2; if (n & 2) e += q >> 1; if (n & 4) e += q; v += n & 8 ? -e : e; v = v > 32767 ? 32767 : v < -32768 ? -32768 : v; x += mv[n & 7]; x = x < 0 ? 0 : x > 88 ? 88 : x; s->pcm[o++] = (s16)v; }
    }
    s->len = o; return s->pcm;
}
/* Lemur Rave: a finished song shows its score, which begins with this sound; one that is lost does not get there (for the achievement) */
static void mp_ravesong(const char *n) {
    static int song; if (!strncasecmp(n, "Rave_Music_0", 12)) { song = n[12] >= '1' && n[12] <= '5' ? n[12] - '0' + 5 * mp_page : 0; return; } if (!song || strcasecmp(n, "Score_Title_Clink")) return;
    M1Obj *d = mv_get(M1_VAR, "GameDifficulty"); int v = d ? (int)mv_num(d->val) : 0; /* 1 easy, 2 normal, 3 hard */ fprintf(stderr, "mad1play: song %d finished, difficulty %d\n", song, v); if (v >= 2) { extern void mad2_ach_rave(int); mad2_ach_rave(song - 1); } song = 0;
}
static void mvh_play_sound(M1Obj *o)
{
    if (o) mp_ravesong(o->name);
    struct mp_snd *s = mp_sound(o); const s16 *d = s ? mp_pcm(s) : NULL; int k, slot = -1; if (mp_trace()) mv_log("sound %s%s", o->name, d ? "" : " (not there)"); if (!d) return;
    int music = strcasestr(s->name, "music") != NULL; float vol = mv_num(o->p[1]) / 100; if (vol <= 0 || vol > 1) vol = 1;
    o->animt = g_mv.now; o->animdone = 1; if (mp_ff && !music) return;
    pthread_mutex_lock(&sb_mu); for (k = 0; k < 12; k++) { if (sb_v[k].d == d) { slot = k; break; } if (slot < 0 && !sb_v[k].d) slot = k; } if (slot < 0) slot = 11;
    sb_v[slot] = (struct sb_voice){ d, s->len, 0, s->rate, vol, vol, 0, 0, music }; g_sink_extra = 1; pthread_mutex_unlock(&sb_mu);
}
static void mvh_stop_sound(M1Obj *o) { if (o && (strstr(o->name, "ALL") && strlen(o->name) < 6)) { mad2_sb_silence(); sb_hush = 1; return; } struct mp_snd *s = mp_sound(o); if (!s || !s->pcm) return; pthread_mutex_lock(&sb_mu); for (int k = 0; k < 12; k++) if (sb_v[k].d == s->pcm) sb_v[k].want = 0, sb_v[k].fade = .05f; pthread_mutex_unlock(&sb_mu); o->animdone = 0; }
static float mvh_sound_time(M1Obj *o, int left)
{   /* where the sound really is; without a sound card by the clock */
    struct mp_snd *s = mp_sound(o); double p = -1; if (!s || !o->animdone) return 0; pthread_mutex_lock(&sb_mu); for (int k = 0; k < 12; k++) if (s->pcm && sb_v[k].d == s->pcm) p = sb_v[k].pos / s->rate; pthread_mutex_unlock(&sb_mu);
    double len = (double)s->len / s->rate, by = (g_mv.now - o->animt) * .001; if (by >= len) return 0; if (p < 0 || fabs(p - by) > 1 || getenv("MAD2_MP_CLOCK")) p = by; return p < 0 ? 0 : (float)(left ? len - p : p);
}
static uint32_t mvh_anim_ms(M1Obj *o, int id) { struct mp_look *l = mp_vis(o)->look; float r = mv_num(o->p[30]); return l && id > 0 && id <= 80 && l->a[id - 1] ? (uint32_t)(l->a[id - 1]->len * 1000 / (r > .01f ? r : 1)) : 0; }
static u16 mp_bits, mp_pbits[4]; static float mp_stick[4], mp_pstick[4][4];
static M1Val *mp_own(M1Obj *o, const char *n) { if (o && o->script && o->loc) for (int i = 0; i < o->script->nloc; i++) if (o->loc[i] && !strcasecmp(o->loc[i]->name, n)) return &o->loc[i]->val; return NULL; }
static M1Obj *mp_ownref(M1Obj *o, const char *n) { if (o && o->script && o->loc) for (int i = 0; i < o->script->nloc; i++) if (o->loc[i] && !strcasecmp(o->loc[i]->name, n)) return o->loc[i]->ref; return NULL; }
static float mp_ownnum(M1Obj *o, const char *n) { M1Val *v = mp_own(o, n); return v ? mv_num(*v) : 0; }
static int mp_bait;
static void mp_angler(void)
{   /* test, MAD2_MP_FISH=1: plays the penguins' fishing game (King of New York) by its own rules: turns to what is asked for, throws, pulls in on the right bite. The distance of a throw is learned from the ones before. */
    static int on = -1, st, n; static float V[64], R[64], want; static double t; static M1Obj *goal; static int tc, got, wave, over; M1Obj *c = mv_get(M1_ACTOR, "PenguinFishingController"), *l = mv_get(M1_ACTOR, "FishingLure"), *s = mv_get(M1_ACTOR, "PenguingFishingSegmentController"), *k = mv_get(M1_CAMERA, "DEFAULT_FishingCamera"); int i; if (on < 0) on = getenv("MAD2_MP_FISH") != NULL; mp_bait = 0;
    if (!on || !c || !l || !s || !k || s->state >= 2 || c->state >= 2) return; double now = g_mv.now * .001;
    { int a = (int)mp_ownnum(s, "TypeChecker"), b = (int)mp_ownnum(s, "ConsecutiveItemsGotten"), w = (int)mp_ownnum(s, "ItemWave") * 10 + (int)mp_ownnum(s, "NumberOfItemsToGetValue"); if (a != tc || b != got || w != wave) fprintf(stderr, "angler %.1f: asked for %d, caught in a row %d, items %d, behaviour %d\n", now, a, b, w, s->beh); tc = a; got = b; wave = w; }
    { static int from; M1Val *w = mp_own(s, "Wave_Control_Value"); if (!from && w) { from = atoi(getenv("MAD2_MP_FISH")); if (from > 1) *w = mv_flt(from); } }          /* =4: begins with the things to fetch */
    if (mp_scene) { st = 0; if (!mp_ff && t < now) mp_ff = 1; return; } if (mp.camera != k) { t = now + 1; return; }
    { static double tl; if (now > tl) { tl = now + 5; for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->state < 2 && mp_own(o, "MyFishType")) fprintf(stderr, "angler %.1f: %s kind %d%s state %d behaviour %d wait %d moving %d at %.0f %.0f %.0f to %.0f %.0f, speed %.1f, waypoints %d, colour %d, runs from %s %d\n", now, o->name, (int)mp_ownnum(o, "MyFishType") + 1, o->proto ? " clone" : "", o->state, o->beh, o->wait, o->moving, o->pos[0], o->pos[1], o->pos[2], o->dest[0], o->dest[2], mv_num(o->p[14]), o->set[0] ? o->set[0]->nit : -1, o->p[55].c[3], mp_ownref(o, "FishToRunFrom") ? mp_ownref(o, "FishToRunFrom")->name : "-", mp_ownref(o, "FishToRunFrom") ? (int)mv_dist(mp_ownref(o, "FishToRunFrom")->pos, o->pos) : 0); } } }
    static float g0[3], lead[2]; static double tg; if (!st && goal && tg && now > tg + .4) { lead[0] = (goal->pos[0] - g0[0]) / (float)(now - tg); lead[1] = (goal->pos[2] - g0[2]) / (float)(now - tg); if (goal->state >= 2 || mv_len(lead[0], 0, lead[1]) > 400) goal = NULL, tg = 0; }          /* somebody walks about with it: throws ahead of them */
    if (!st && now > t && !(goal && tg && now <= tg + .4)) {
        M1Obj *had = tg ? goal : NULL; float best = 1e9f; goal = NULL; int items = mp_ownnum(s, "WhatAmIDoing") == 2; for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->state >= 2 || o == c || o == l || o->p[55].c[3] < 90) continue; if (items ? !mp_own(o, "ThingToClingTo") || mp_ownnum(o, "Type") != tc : !mp_own(o, "MyFishType") || mp_ownnum(o, "MyFishType") != tc - 1) continue; float d = mv_dist(o->pos, c->pos); if (d < best) best = d, goal = o; }
        if (!goal) { t = now + 1; fprintf(stderr, "angler %.1f: nothing of kind %d\n", now, tc); return; }
        if (items && had != goal) { memcpy(g0, goal->pos, 12); tg = now; return; } if (!items) lead[0] = lead[1] = 0; tg = 0;
        float dx = goal->pos[0] + lead[0] * 1.9f - c->pos[0], dz = goal->pos[2] + lead[1] * 1.9f - c->pos[2], d = sqrtf(dx * dx + dz * dz) + (items ? 12 * over : 0), v = 8, lo = 0, hi = 0, vl = 0, vh = 0; for (i = 0; i < n; i++) { if (R[i] <= d && (lo == 0 || R[i] > lo)) lo = R[i], vl = V[i]; if (R[i] > d && (hi == 0 || R[i] < hi)) hi = R[i], vh = V[i]; }
        v = lo && hi ? vl + (vh - vl) * (d - lo) / (hi - lo) : lo ? vl + (vl < 0.6f ? 0 : -1) : hi ? vh + 1 : 8; if (v > 16) v = 16; if (v < 0) v = 0; want = v; k->p[3] = mv_flt(v); k->p[4] = mv_flt(mv_wrap(atan2f(dx, dz) * 57.29578f - 180)); st = 1; t = now; return;
    }
    if (st == 1) { if (now > t + .4) st = 2, t = now; return; }          /* the angler turns */
    if (st < 2) return; mp_bait = 1; if (now < t + 1) return;
    float d = sqrtf((l->pos[0] - c->pos[0]) * (l->pos[0] - c->pos[0]) + (l->pos[2] - c->pos[2]) * (l->pos[2] - c->pos[2])), near_ = 1e9f; M1Obj *who = NULL; int stop = 0, right = 0; static float was[3]; int rest = mv_dist(was, l->pos) < .5f; memcpy(was, l->pos, 12);
    if (st == 2 && (rest || now > t + 4)) { st = 3; if (n < 64) V[n] = want, R[n++] = d; fprintf(stderr, "angler %.1f: threw at %s, %.1f ft off, height %.1f gives %.0f units; it lies at %.0f %.0f %.0f, the hook at %.0f %.0f %.0f\n", now, goal->name, mv_dist(l->pos, goal->pos) / 12, want, d, goal->pos[0], goal->pos[1], goal->pos[2], l->pos[0], l->pos[1], l->pos[2]); }
    for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->state < 2 && mp_own(o, "MyFishType") && mv_dist(o->pos, l->pos) < near_) near_ = mv_dist(o->pos, l->pos), who = o; } right = who && mp_ownnum(who, "MyFishType") == tc - 1;
    if (mv_num(mv_global(M1_VAR, "LureHasAnItem")->val) == 1) stop = 1; if (mv_num(mv_global(M1_VAR, "FishEatingBait")->val) == 1 && right && near_ < 40) { static double b; if (b < t) b = now; if (now > b + .15) stop = 2; } if (now > t + (goal->state >= 2 || mp_ownnum(s, "WhatAmIDoing") == 2 ? 5 : 14)) stop = 3;
    if (stop) over = (over + 1) % 7;          /* things are held up high: thrown further and further over them */
    if (stop) { fprintf(stderr, "angler %.1f: pulls in, %s, nearest fish kind %d at %.1f ft\n", now, stop == 1 ? "something hangs on it" : stop == 2 ? "a bite" : "nobody came", who ? (int)mp_ownnum(who, "MyFishType") + 1 : 0, near_ / 12); st = 0; t = now + 2.5; mp_bait = 0; }
}
static void mp_savetest(void)
{   /* test, MAD2_MP_SAVE_AT=5: from that second of the script on, once: SaveGame_Master is asked to save as a checkpoint does */
    static const char *e; static int known, done; static double t;
    if (!known) { known = 1; e = getenv("MAD2_MP_SAVE_AT"); if (e) t = atof(e); }
    if (!e || done || g_mv.now * .001f < t) return;
    M1Obj *sg = mv_get(M1_ACTOR, "SaveGame_Master"); M1Val *v = mp_own(sg, "MEMCARD Auto Save Kickoff");
    if (!v) return;
    *v = mv_int(1); done = 1; fprintf(stderr, "mad1play: test, save requested at %.3f\n", g_mv.now * .001f);
}
static void mp_losttest(void)
{   /* test, MAD2_MP_LOST_AT=5: from that second on, once: the loss of the last life as the player scripts ask for it (back to the map, same level again) */
    static const char *e; static int known, done; static double t;
    if (!known) { known = 1; e = getenv("MAD2_MP_LOST_AT"); if (e) t = atof(e); }
    if (!e || done || mad2_game_clock < t) return;
    M1Obj *v; done = 1; v = mv_get(M1_VAR, "ZoosterLives"); if (v) v->val = mv_int(5);
    v = mv_get(M1_VAR, "Current_Checkpoint_Index"); if (v) v->val = mv_int(0);
    v = mv_get(M1_VAR, "Next Level Auto Load"); if (v) v->val = mv_int(14);
    fprintf(stderr, "mad1play: test, last life lost at %.3f\n", mad2_game_clock);
}
static void mp_wontest(void)
{   /* test, MAD2_MP_WON_AT=5: from that second on, once: the end of the level as its end script asks for it */
    static const char *e; static int known, done; static double t;
    if (!known) { known = 1; e = getenv("MAD2_MP_WON_AT"); if (e) t = atof(e); }
    if (!e || done || mad2_game_clock < t) return;
    M1Obj *v; done = 1; int cur = mp_level_no(), fu = cur + 1;
    v = mv_get(M1_VAR, "furthest_level_unlocked"); if (v) v->val = mv_flt((float)fu);
    v = mv_get(M1_VAR, "new_level_just_unlocked?"); if (v) v->val = mv_int(1);
    v = mv_get(M1_VAR, "Next Level Auto Load"); if (v) v->val = mv_int(14);
    fprintf(stderr, "mad1play: test, level won at %.3f\n", mad2_game_clock);
}
static void mp_later(void)
{   /* test, MAD2_MP_VARS="name=value@55": from that second of the script on, once */
    static u32 did, was; int i = 0; u32 now = g_mv.now; if (now < was) did = 0; was = now;
    for (const char *e = getenv("MAD2_MP_VARS"); e && *e && i < 32; i++) { char n[64]; float f, t; if (sscanf(e, "%63[^=]=%f@%f", n, &f, &t) == 3 && !(did >> i & 1) && now * .001f >= t) { M1Obj *o = mv_get(M1_VAR, n); did |= 1u << i; if (o) o->val = mv_flt(f); fprintf(stderr, "mad1play %.1f: %s = %g%s\n", now * .001f, n, f, o ? "" : " (no such variable)"); } e += strcspn(e, ";"); if (*e) e++; }
}
static int mp_roar;
static void mp_copper(M1Obj *me)
{   /* test, MAD2_MP_COPS=1: the street's cop game: steps behind a cop so that a dinosaur is on the far side, and roars. A name instead of 1 only uses targets with that name (and sets a cop 25 ft from it when farther away) */
    static int on = -1, had = -1, st; static double t; static M1Obj *fc, *fd; static const char *only; if (on < 0) { const char *e = getenv("MAD2_MP_COPS"); on = e && *e; only = e && !atoi(e) ? e : NULL; } mp_roar = 0; M1Obj *m = mv_get(M1_ACTOR, "cop_game_master"), *all = mv_get(M1_SET, "Cop_potential targets"), *c = NULL, *d = NULL; if (!on || !me || !m || !all || mp_scene) return;
    if (only && strstr(only, "Pretzel")) { M1Obj *cart = mv_get(M1_ACTOR, "cop_game_pretzel_cart00"); M1Val *r = cart ? mp_own(cart, "Roarable") : NULL; double now = g_mv.now * .001; if (!cart || !r || m->state >= 2 || (int)mp_ownnum(m, "cops_disabled") >= 1) return; if (now < t) return; if (st) { st = 0; t = now + 3; return; }
        float best = 1e9f; for (int i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->state >= 2 || strncmp(o->name, "cop_game_cop_", 13)) continue; float dd = mv_dist(o->pos, cart->pos); if (dd < best) best = dd, c = o; } if (!c) return; *r = mv_flt(2); c->pos[0] = cart->pos[0]; c->pos[1] = cart->pos[1] + 6; c->pos[2] = cart->pos[2]; c->p[7].v[0] = 120; memcpy(c->was, c->pos, 12); memcpy(c->bat, c->pos, 12); st = 1; t = now + .5; fprintf(stderr, "copper %.1f: cart and %s\n", now, c->name); return; }
    { static M1Obj *w, *g; static double tw, tl; double now = g_mv.now * .001; if (fc) { w = fc; g = fd; tw = now; fc = NULL; } if (w && now < tw + 2.5 && now > tl + .1) { tl = now; fprintf(stderr, "copper   %.2f: %s state %d behaviour %d id %d air %d at %.0f %.0f %.0f v %.0f %.0f %.0f, %.1f ft from %s; I am %.1f ft away, facing %.0f\n", now, w->name, w->state, w->beh, (int)mv_num(w->p[52]), w->air, w->pos[0], w->pos[1], w->pos[2], w->p[7].v[0], w->p[7].v[1], w->p[7].v[2], mv_dist(w->pos, g->pos) / 12, g->name, mv_dist(w->pos, me->pos) / 12, me->face); } }
    int n = (int)mp_ownnum(m, "cops_disabled"), i, k; double now = g_mv.now * .001; if (n != had) fprintf(stderr, "copper %.1f: %d cops out, behaviour %d, %d dinosaurs\n", now, n, m->beh, all->nit); had = n; if (now < t || m->state >= 2 || n >= 6 || (int)mv_num(mv_global(M1_VAR, "Cop_Zapping Alex")->val)) return;
    if (st) { mp_roar = 1; if (now > t + .15) st = 0, t = now + 5; return; }
    float best = 1e9f; for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->state >= 2 || strncmp(o->name, "cop_game_cop_", 13) || (int)mv_num(o->p[52]) != 98) continue; for (k = 0; k < all->nit; k++) if (all->it[k]->state < 2 && (!only || strstr(all->it[k]->name, only)) && mv_dist(o->pos, all->it[k]->pos) < best) best = mv_dist(o->pos, all->it[k]->pos), c = o, d = all->it[k]; }
    if (!c) { t = now + 1; return; } float x = c->pos[0] - d->pos[0], z = c->pos[2] - d->pos[2], l = sqrtf(x * x + z * z); if (l < 1) return;
    if (only && l > 360) { float s = 300 / l; c->pos[0] = d->pos[0] + x * s; c->pos[1] = d->pos[1] - 10; c->pos[2] = d->pos[2] + z * s; memcpy(c->was, c->pos, 12); memcpy(c->bat, c->pos, 12); x = c->pos[0] - d->pos[0]; z = c->pos[2] - d->pos[2]; l = sqrtf(x * x + z * z); }
    me->pos[0] = c->pos[0] + x / l * 96; me->pos[2] = c->pos[2] + z / l * 96; me->pos[1] = c->pos[1] + 6; me->face = atan2f(-x, -z) * 57.29578f; st = 1; fc = c; fd = d; t = now + .15; fprintf(stderr, "copper %.1f: %s, %.0f ft from %s\n", now, c->name, l / 12, d->name);
}
static int mp_ace; static float mp_acex, mp_acey;
static void mp_pilot(void)
{   /* test, MAD2_MP_ACE=1: flies the street's plane game: towards the nearest enemy, firing */
    static int on = -1; static double tl; static int sc, pl, en; M1Obj *me = mv_get(M1_ACTOR, "Biplane_Player"), *b = NULL; int i; float best = 1e9f; if (on < 0) on = getenv("MAD2_MP_ACE") != NULL; mp_ace = 0; if (!on || !me || me->state || mp_scene) return;
    int a = (int)mv_num(mv_global(M1_VAR, "BP_Score")->val), c = (int)mv_num(mv_global(M1_VAR, "BP_Your Planes")->val), d = (int)mv_num(mv_global(M1_VAR, "Enemy Planes")->val); double now = g_mv.now * .001; if (a != sc || c != pl || d != en) fprintf(stderr, "ace %.1f: score %d, own planes %d, enemies %d\n", now, a, c, d); sc = a; pl = c; en = d;
    for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->state < 2 && !strncmp(o->name, "Biplane_enemy", 13) && mv_num(o->p[31 - 0]) >= 0 && !mp_ownnum(o, "Death Switch") && mv_dist(o->pos, me->pos) < best) best = mv_dist(o->pos, me->pos), b = o; }
    if (!b) return; float t = best / 1800, x = b->pos[0] + b->p[7].v[0] * t - me->pos[0], z = b->pos[2] + b->p[7].v[2] * t - me->pos[2], h = mv_wrap(atan2f(x, z) * 57.29578f - me->face), y = b->pos[1] - me->pos[1];
    mp_ace = 1; mp_acex = fabsf(h) < 2 ? 0 : h > 0 ? 1 : -1; mp_acey = y > 60 ? -1 : y < -60 ? 1 : 0; if (now > tl) { tl = now + 3; fprintf(stderr, "ace %.1f: %s %.0f ft away, %.0f degrees aside, %.0f ft higher; %d enemies about\n", now, b->name, best / 12, h, y / 12, d); }
}
static int mp_two(void) { M1Obj *g = mv_get(M1_VAR, "GameTwoPlayer"); return g && (int)mv_num(g->val) != 0; }
static float mvh_button(int pad, int p)
{
    if (mp_roar && pad == 1 && p == 4) return 1;
    if (mp_ace && pad == 1) switch (p) { case 2: case 3: break; case 4: return 1; case 15: return mp_acex < 0 ? 100 : 0; case 16: return mp_acex > 0 ? 100 : 0; case 17: return mp_acey > 0 ? 100 : 0; case 18: return mp_acey < 0 ? 100 : 0; }
    if (p == 1 && pad == 1 && mp_bait) return 1;
    if (p == 27) {          /* connected: keyboard / first pad always, 2..4 with a real controller each or a test script */
        if (pad == 1) return 1;
        if (pad >= 2 && pad <= 4) { static const char *const PS[4] = {"MAD2_PAD_SCRIPT", "MAD2_PAD_SCRIPT2", "MAD2_PAD_SCRIPT3", "MAD2_PAD_SCRIPT4"}; if (getenv(PS[pad - 1])) return 1; return pad <= mad2_xi_pad_count ? 1 : 0; }
        return 0;
    }
    if (pad < 1 || pad > 4) return 0;
    for (int i = 0; i < mp_nkey; i++) if (mp_key[i].pad == pad && mp_key[i].p == p && g_mv.now * .001 >= mp_key[i].at && g_mv.now * .001 < mp_key[i].at + .12) return p > 14 ? 100 : 1;
    static const u16 bit[15] = {0, 0x2000, 0x8000, 0x1000, 0x4000, 0x20, 0 /* start: Mad2's own pause for player 1 */, 0x100, 0x200, 0, 0, 4, 8, 1, 2};
    if (p > 0 && p < 15) {
        u16 b = pad == 1 ? (mp_two() ? mp_pbits[0] : (mp_pbits[0] | mp_pbits[1] | mp_pbits[2] | mp_pbits[3])) : mp_pbits[pad - 1];
        if (p == 6) return pad > 1 && (b & 0x10) ? 1 : 0;
        return b & bit[p] ? 1 : 0;
    }
    float x, y, rx = 0, ry = 0;
    if (pad == 1 && !mp_two()) { x = mp_stick[0]; y = mp_stick[1]; rx = mp_stick[2]; ry = mp_stick[3]; }
    else if (pad == 1) { x = mp_pstick[0][0]; y = mp_pstick[0][1]; rx = mp_pstick[0][2]; }
    else { x = mp_pstick[pad - 1][0]; y = mp_pstick[pad - 1][1]; rx = mp_pstick[pad - 1][2]; }
    switch (p) { case 15: return x < 0 ? -x * 100 : 0; case 16: return x > 0 ? x * 100 : 0; case 17: return y > 0 ? y * 100 : 0; case 18: return y < 0 ? -y * 100 : 0; case 23: return atan2f(x, y) * 57.29578f; case 24: return sqrtf(x * x + y * y); case 25: return atan2f(rx, ry) * 57.29578f; case 26: return sqrtf(rx * rx + ry * ry); } return 0;
}
/* A change of the camera (rules: 0x41d4c0, 0x41e260, 0x420810 of the original): in = 0 glide, 1 fade in, 2 iris in, for so many seconds; then out = 0 stay, 1 fade out, 2 iris out. Every "use camera"
 * starts it anew. "time left" counts both parts; after a fade out it stays black until the next change. The scripts wait for this, e.g. a warp for its iris. */
static struct { double t0; float in, out, n; int ti, to, fresh; } mp_ch;
static float mp_chleft(void) { float l = mp_ch.in + mp_ch.out - (float)((g_mv.now - mp_ch.t0) * .001); return l > 0 ? l : 0; }
static float mp_ease(float x) { const float a = .15f, m = 1 / (2 - 2 * a); if (x <= 0) return 0; if (x >= 1) return 1; return x < a ? m * x * x / a : x < 1 - a ? m * (2 * x - a) : 1 - m * (1 - x) * (1 - x) / a; }
static float mp_black(int *type) { float e = mp_ch.n, l = mp_ch.in + mp_ch.out - e; *type = 0; if (e < mp_ch.in) { *type = mp_ch.ti; return mp_ch.ti ? 1 - mp_ease(e / mp_ch.in) : 0; } if (mp_ch.out > 0) { *type = mp_ch.to; return mp_ease(1 - (l > 0 ? l : 0) / mp_ch.out); } return 0; }
static float mp_head, mp_co[2][3], mp_hand; static M1Obj *mp_cown; static int mp_carry;          /* where the camera faces, kept from one camera to the next; how this game's camera stood to the player when the script took over */
static void mvh_camera(M1Obj *c, int in, float t, int out, float u) { mp_cown = NULL; mp_carry = 0; if (mp_trace() > 1 && c && c->kind == M1_CAMERA) for (int k = 0; k < 2; k++) if (c->rp[k]) fprintf(stderr, "mad1play: camera %s %s %s at %.0f %.0f %.0f face %.0f, far %.1f high %.1f turn %.0f with it %.0f\n", c->name, k ? "looks at" : "from", c->rp[k]->name, c->rp[k]->pos[0], c->rp[k]->pos[1], c->rp[k]->pos[2], c->rp[k]->face, mv_num(c->p[2 + 5 * k]), mv_num(c->p[3 + 5 * k]), mv_num(c->p[4 + 5 * k]), mv_num(c->p[5 + 5 * k])); if (!c || c->kind != M1_CAMERA) return; mp_ch.t0 = g_mv.now; mp_ch.in = t > 0 ? t : 0; mp_ch.ti = in; mp_ch.out = out && u > 0 ? u : 0; mp_ch.to = out; mp_ch.n = 0; mp_ch.fresh = 1; mp.camera = c; if (mp_trace() > 1) mv_log("camera %s, in %d %.2f, out %d %.2f", c->name, in, t, out, u); mv_global(M1_VAR, "camera")->ref = c; }
static float mp_turnto; static int mp_turned;          /* the scripts turned the camera there (camera:camera.facing = ...); */
static float mvh_camera_value(M1Obj *c, int p) { if (p == 17) return mv_wrap(mp_head); if (c && c != mp.camera) return 0; float l = mp_chleft(), t = mp_ch.in + mp_ch.out; return p == 14 ? l : t > 0 ? floorf(100 * (1 - l / t)) : 0; }
static void mvh_player(M1Obj *a) { (void)a; }
static void mvh_changed(M1Obj *o, int p)
{
    if (o->kind == M1_PARTICLE) { if (p == -1 && o->host) { struct mp_psys *s = o->host; s->n = 0; s->emit = 0; s->activ = 0; } return; }
    if (o->kind != M1_CAMERA || p != 17 || (mp.camera && o != mp.camera)) return;
    M1Obj *w = mp.own; float to = mv_num(o->p[17]), d;
    if (w && (int)mv_num(w->p[18]) == 1 && w->p[7].t == 0x50 && mv_len(w->p[7].v[0], 0, w->p[7].v[2]) > 180) {          /* on a slide the scripts take the heading from a helper that runs after the player to show where it goes; here that one gets lost on the banks, so it is the way the player really goes, 3 degrees a tick */
        d = mv_wrap(atan2f(w->p[7].v[0], w->p[7].v[2]) * 57.29578f - mp_turnto); to = mv_wrap(mp_turnto + (d > 3 ? 3 : d < -3 ? -3 : d)); o->p[17] = mv_flt(mv_head(to)); }
    mp_turnto = to; mp_turned = 3;
}
static int mvh_seen(M1Obj *a, M1Obj *b) { (void)a; (void)b; return 1; }

static struct mp_vis *mp_place(M1Obj *o, int depth); static void mvh_size(M1Obj *o, float *wh) { struct mp_vis *v = mp_place(o, 0); v->stat = -1; mp_place(o, 0); wh[0] = v->w; wh[1] = v->h; }
/* ---- the camera ---- */
static float mp_ground(M1Obj *a)
{   /* the ground below a figure, units; heights of cameras count from there (the skeleton of Lemur Rave stands on a set 184 feet up, its camera 178 feet "above" it) */
    struct mp_vis *v = mp_vis(a); if (!v->look || !v->look->m) return a->pos[1]; if (v->known && !memcmp(v->at, a->pos, 12)) return v->ground;
    float up[3], lo[3], n[3], f; mp_at(a->pos); for (int i = 0; i < 3; i++) up[i] = lo[i] = a->pos[i] * mp.scale + mp.org[i]; up[1] += .3f; lo[1] -= 80; f = m1_ray(up, lo, n); memcpy(v->at, a->pos, 12); v->known = 1; return v->ground = f < 1 ? (up[1] + (lo[1] - up[1]) * f - mp.org[1]) / mp.scale : a->pos[1];
}
/* what the bodies of the figures ask for (mv_body in native_mad1vm.h) */
static int mvh_own(M1Obj *o) { return o != mp.own ? 0 : mp_stick[0] || mp_stick[1] || mad2_mp_walk ? 2 : 1; }
static float mvh_ground(M1Obj *o, float up)
{
    float a[3], b[3], n[3], f; mp_at(o->pos); for (int i = 0; i < 3; i++) a[i] = b[i] = o->pos[i] * mp.scale + mp.org[i]; a[1] += up * mp.scale; b[1] -= 100; f = m1_ray(a, b, n); return f < 1 ? (a[1] + (b[1] - a[1]) * f - mp.org[1]) / mp.scale : mp_farground(o->pos, o->pos[1] + up);
}
/* In play the first game's figure is shown and its script does every special move, as in the original (what a character has not learned yet, it cannot do); this game's body, unseen, walks, jumps
 * and collides for it with the figure's own numbers. MAD2_MP_BODY=1: this game's character with its own moves instead. */
static struct { float keep[10], put[10], v[3], n[3], face, vy; int on, air, slope; double ground; u32 m; M1Obj *o; } mp_pl;
static int mp_figure(void) { static int f = -1; if (f < 0) f = !mad2_env_on("MAD2_MP_BODY"); return f; }
static void mp_pl_off(void)
{   /* the body gets its own numbers back, as far as nobody changed them meanwhile */
    if (mp_pl.on && mp_pl.m >= 0x80000000u && mp_pl.m < g_heap_top - 0x400u) { float *S = (float *)(xrc_mem + mp_pl.m + 0xc); for (int i = 0; i < 10; i++) if (S[i] == mp_pl.put[i]) S[i] = mp_pl.keep[i]; }
    mp_pl.on = 0; mad2_mp_own = 0;
}
static void mp_pl_in(M1Obj *o, u32 b, u32 h, const float *P, float feet)
{   /* before the scripts' turn: how the body moves, and what happened to it */
    float *V = (float *)(xrc_mem + h + 0x58), *A = (float *)(xrc_mem + b + 0x60), up[3] = {P[0], P[1] + feet + .3f, P[2]}, lo[3] = {P[0], P[1] + feet - .25f, P[2]}, j; int ground = m1_ray(up, lo, mp_pl.n) < 1 && V[1] < 1.5f, w = 0, i; double now = mad2_game_clock;
    if (!mp_figure()) return; while (w < 3 && strcmp(mad2_m1[w].name, mp_char())) w++;
    if (!mp_pl.on || mp_pl.o != o) { mp_pl_off(); u32 m = rd32(b + 0x148); if (m < 0x80000000u || m >= g_heap_top - 0x400u) return; mp_pl.on = 1; mp_pl.o = o; mp_pl.m = m; mp_pl.air = !ground; mp_pl.ground = now; mp_pl.vy = V[1]; memcpy(mp_pl.keep, xrc_mem + m + 0xc, 40); mp_pl.keep[8] = mad2_m1[w].m2[8]; mp_pl.keep[9] = mad2_m1[w].m2[9]; memcpy(mp_pl.put, mp_pl.keep, 40); }
    j = mad2_m1[w].m2[10] * .3048f; if (mp_pl.vy < .4f * j && V[1] > .8f * j && V[1] < 1.02f * j) { V[1] = mv_num(o->p[24]) * .3048f; mv_tell(o, "jump started", 0, 0, 0); mp_pl.ground = -9; ground = 0; } mp_pl.vy = V[1];
    if (ground) { mp_pl.ground = now; if (mp_pl.air) { mp_pl.air = 0; o->left = g_mv.now; mv_tell(o, "hit ground", 0, 0, 0); } }
    else if (!mp_pl.air && (V[1] > 1.5f || now > mp_pl.ground + .1)) { mp_pl.air = 1; o->left = g_mv.now; mv_tell(o, "left ground", 0, 0, 0); }
    mp_pl.slope = !mp_pl.air && (int)mv_num(o->p[18]) == 1 && mp_pl.n[1] > .2f && mp_pl.n[1] < .999f;          /* "move type" 1, the slides: there the speed follows the ground, up or down (the scripts ask for its pitch and push downwards) */
    o->air = mp_pl.air; mad2_mp_own = mp_pl.air ? 2 : 1; o->p[7].t = 0x50; for (i = 0; i < 3; i++) o->p[7].v[i] = mp_pl.v[i] = (i == 1 && mp_pl.slope ? -(mp_pl.n[0] * V[0] + mp_pl.n[2] * V[2]) / mp_pl.n[1] : i == 1 && !mp_pl.air ? 0 : V[i]) / mp.scale; o->face = mp_pl.face = atan2f(A[8], A[10]) * 57.29578f; o->p[6] = mv_flt(o->face);
}
static void mp_pl_out(M1Obj *o, u32 b, u32 h)
{   /* after it: what the scripts did to the figure happens to the body */
    static const u8 T[10] = {14, 16, 17, 15, 19, 21, 22, 20, 28, 29}; float *V = (float *)(xrc_mem + h + 0x58), *A = (float *)(xrc_mem + b + 0x60), *S = (float *)(xrc_mem + mp_pl.m + 0xc), *v = o->p[7].v; int i; if (!mp_pl.on || mp_pl.o != o) return;
    if (o->drive && o->p[7].t == 0x50) {          /* "move to" and "move from" work for the player too, e.g. in a warp */
        float x = o->dest[0] - o->pos[0], z = o->dest[2] - o->pos[2], l = sqrtf(x * x + z * z), sp = mv_num(o->p[14]) * 12; if (l > 6) { v[0] = x / l * sp; v[2] = z / l * sp; o->face = atan2f(x, z) * 57.29578f; } o->drive = 0; }
    if (mp_pl.slope && o->p[7].t == 0x50) { const float *n = mp_pl.n; float d = v[0] * n[0] + v[1] * n[1] + v[2] * n[2]; if (d < 0) for (i = 0; i < 3; i++) v[i] -= d * n[i]; }          /* what pushes into the ground goes along it */
    if (o->p[7].t == 0x50 && fabsf(v[0] - mp_pl.v[0]) + fabsf(v[1] - mp_pl.v[1]) + fabsf(v[2] - mp_pl.v[2]) > 1) { for (i = 0; i < 3; i++) V[i] = v[i] * mp.scale; mp_pl.vy = V[1]; if (mp_trace() > 1) fprintf(stderr, "mad1play %8.3f %s pushed by its script: %.1f %.1f %.1f ft/s\n", g_mv.now * .001f, o->name, v[0] / 12, v[1] / 12, v[2] / 12); }
    if (fabsf(mv_wrap(o->face - mp_pl.face)) > .5f) { float a = o->face * .01745329f, s = sinf(a), c = cosf(a); memcpy(xrc_mem + h + 0x50, &o->face, 4); A[0] = c; A[1] = 0; A[2] = -s; A[8] = s; A[9] = 0; A[10] = c; }
    for (i = 0; i < 10; i++) { float f = mv_num(o->p[T[i]]); if (i > 7 && fabsf(S[i] - mp_pl.keep[i]) > .01f && S[i] != mp_pl.put[i]) continue; S[i] = mp_pl.put[i] = f; }          /* the two of falling only when this game's script has them on: it takes the weight away on the ground */
}
static float mvh_wall(M1Obj *o, const float *d, float *n)
{   /* a ray from the middle of its box, half its width longer than the step */
    float a[3], b[3], l = sqrtf(d[0] * d[0] + d[2] * d[2]), w = mv_num(o->p[36]), h = mv_num(o->p[35]) * 12, f; if (l < .001f) return 1; f = mv_num(o->p[37]); if (f < w) w = f; w *= 6; if (w < 3) w = 3; if (w > 36) w = 36; float lo = mv_num(o->p[38]) * 6; if (lo > 14) lo = 14; if (lo < 4) lo = 4; if (h < lo) h = lo;          /* small ones at their own middle: the walls of the tank game are a foot high */
    mp_at(o->pos); for (int i = 0; i < 3; i++) { a[i] = (o->pos[i] + (i == 1 ? h : 0)) * mp.scale + mp.org[i]; b[i] = a[i] + (i == 1 ? 0 : d[i] / l * (l + w) * mp.scale); }
    f = m1_ray(a, b, n); if (f >= 1 || fabsf(n[1]) > .7071f) return 1; n[1] = 0; h = sqrtf(n[0] * n[0] + n[2] * n[2]); if (h < .01f) return 1; n[0] /= h; n[2] /= h; if (n[0] * d[0] + n[2] * d[2] >= 0) return 1; f = (f * (l + w) - w) / l; return f < 0 ? 0 : f > 1 ? 1 : f;
}
static void mp_campoint(M1Obj *c, int k, float *q)
{   /* so far behind the actor, so high, turned by so much (added to where the actor looks); without that a direction of the world, and the camera stands on that side (checked with the original: opening of King of New York, Lemur Rave) */
    M1Obj *a = c->rp[k]; if (!a) return; float h = mv_num(c->p[4 + 5 * k]) + (mv_num(c->p[5 + 5 * k]) ? a->face : 180), d = mv_num(c->p[2 + 5 * k]) * 12; h *= .01745329f; q[0] = a->pos[0] - sinf(h) * d; q[1] = mp_ground(a) + mv_num(c->p[3 + 5 * k]) * 12; q[2] = a->pos[2] - cosf(h) * d;
}
static void mp_findcams(void)
{
    mp.ncam = 0; for (u32 b = 0x80000000u; b + 16 < g_heap_top && (rd32(b) == GUEST_HEAP_MAGIC || rd32(b) == GUEST_HEAP_DEAD); ) { u32 n = rd32(b + 4), z = b + GUEST_HDR + (rd32(b + 8) ? rd32(b + 8) : (n + 15) & ~15u);
        if (rd32(b) == GUEST_HEAP_MAGIC && n >= 0x1000000u) for (u32 q = b + GUEST_HDR, e = q + n - 0x170; q < e; q += 4) if (rd32(q) == 0x6300d450u && mp.ncam < 8) mp.cam[mp.ncam++] = q;
        if (z <= b) break; b = z; }
}
static void mp_camera(float dt)
{
    static float fe[3], fl[3], ff; float e[3], l[3], k, f; M1Obj *c = mp.camera; int i, j; if (!c) return; memcpy(e, mp.eye, 12); memcpy(l, mp.look, 12); mp_campoint(c, 0, e); mp_campoint(c, 1, l); f = mv_num(c->p[11]); if (f < 5) f = 65;
    if (mv_num(c->p[12]) != 0 && c->rp[0]) {          /* a lazy one keeps the heading there was, is dragged along behind its actor, and the scripts turn it (0x41dde5, 0x41e870 of the original) */
        static float q[2]; static M1Obj *was; const float *t = c->rp[0]->pos; float d = mv_num(c->p[2]) * 12, h; if (mp_turned) mp_head = mp_turnto; else if (mp.from == c && was == c && mv_len(t[0] - q[0], 0, t[2] - q[1]) > 1) mp_head = atan2f(t[0] - q[0], t[2] - q[1]) * 57.29578f;
        was = c; h = mp_head * .01745329f; e[0] = q[0] = t[0] - sinf(h) * d; e[2] = q[1] = t[2] - cosf(h) * d;
    } else if (c->rp[0]) mp_head = mv_num(c->p[4]) + (mv_num(c->p[5]) ? c->rp[0]->face : 180);
    if (mp_turned) mp_carry = 0;
    if (mp_carry && mp_cown) { for (j = 0; j < 3; j++) e[j] = mp_cown->pos[j] + mp_co[0][j], l[j] = mp_cown->pos[j] + mp_co[1][j]; mp_head = atan2f(l[0] - e[0], l[2] - e[2]) * 57.29578f; }          /* a move of the player's the script does itself (Marty's kick): this game's camera goes along as it stood */
    mp_turned = 0;
    if (mp.from != c || mp_ch.fresh) { mp.from = c; mp_ch.fresh = 0; memcpy(fe, mp.eye, 12); memcpy(fl, mp.look, 12); ff = mp.fov; }
    k = mp_ch.ti == 0 && mp_ch.n < mp_ch.in ? mp_ease(mp_ch.n / mp_ch.in) : 1;
    if (!isfinite(e[0] + e[1] + e[2] + l[0] + l[1] + l[2] + f)) { if (mp_trace()) fprintf(stderr, "mad1play: camera %s without a place: %g %g %g -> %g %g %g, %g; %s at %g %g %g, %s at %g %g %g\n", c->name, e[0], e[1], e[2], l[0], l[1], l[2], f, c->rp[0] ? c->rp[0]->name : "-", c->rp[0] ? c->rp[0]->pos[0] : 0, c->rp[0] ? c->rp[0]->pos[1] : 0, c->rp[0] ? c->rp[0]->pos[2] : 0, c->rp[1] ? c->rp[1]->name : "-", c->rp[1] ? c->rp[1]->pos[0] : 0, c->rp[1] ? c->rp[1]->pos[1] : 0, c->rp[1] ? c->rp[1]->pos[2] : 0); return; }
    if (!isfinite(mp.eye[0] + mp.eye[1] + mp.eye[2] + mp.look[0] + mp.look[1] + mp.look[2] + mp.fov + fe[0] + fe[1] + fe[2] + fl[0] + fl[1] + fl[2] + ff)) { if (mp_trace()) fprintf(stderr, "mad1play: camera %s was nowhere: %g %g, %g %g, %g %g\n", c->name, mp.eye[0], mp.look[0], fe[0], fl[0], mp.fov, ff); memcpy(mp.eye, e, 12); memcpy(mp.look, l, 12); memcpy(fe, e, 12); memcpy(fl, l, 12); mp.fov = ff = f; }
    for (j = 0; j < 3; j++) { mp.eye[j] = fe[j] + (e[j] - fe[j]) * k; mp.look[j] = fl[j] + (l[j] - fl[j]) * k; } mp.fov = ff + (f - ff) * k; mad2_mp_fov = mp.fov;
    float E[3], L[3]; mp_at(mp.look); for (j = 0; j < 3; j++) E[j] = mp.eye[j] * mp.scale + mp.org[j], L[j] = mp.look[j] * mp.scale + mp.org[j];
    float z[3] = {E[0] - L[0], E[1] - L[1], E[2] - L[2]}, n = mv_len(z[0], z[1], z[2]), x[3], y[3]; if (n < .001f) z[2] = n = 1; for (j = 0; j < 3; j++) z[j] /= n; n = sqrtf(z[0] * z[0] + z[2] * z[2]); if (n < .001f) n = 1; x[0] = z[2] / n; x[1] = 0; x[2] = -z[0] / n; y[0] = z[1] * x[2]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = -z[1] * x[0];
    for (j = 0; j < 3; j++) mad2_mp_view[4 * j] = x[j], mad2_mp_view[4 * j + 1] = y[j], mad2_mp_view[4 * j + 2] = z[j], mad2_mp_view[4 * j + 3] = 0; mad2_mp_view[12] = -(E[0] * x[0] + E[1] * x[1] + E[2] * x[2]); mad2_mp_view[13] = -(E[0] * y[0] + E[1] * y[1] + E[2] * y[2]); mad2_mp_view[14] = -(E[0] * z[0] + E[1] * z[1] + E[2] * z[2]); mad2_mp_view[15] = 1;
    if (mp_trace() > 1) { static double t; if (mad2_game_clock > t + 2 || mad2_game_clock < t) { t = mad2_game_clock; fprintf(stderr, "mad1play: %d %.1f %.1f %.1f camera %s (%s, %s) at %.1f %.1f %.1f -> %.1f %.1f %.1f, %.0f, %d of the game\n", mp.ncam ? (int)(mp.cam[0] >> 4) : 0, mp.ncam ? ((float *)(xrc_mem + mp.cam[0]))[6] : 0, mp.ncam ? ((float *)(xrc_mem + mp.cam[0]))[7] : 0, mp.ncam ? ((float *)(xrc_mem + mp.cam[0]))[8] : 0, c->name, c->rp[0] ? c->rp[0]->name : "-", c->rp[1] ? c->rp[1]->name : "-", E[0], E[1], E[2], L[0], L[1], L[2], mp.fov, mp.ncam); } }
    for (i = 0; i < mp.ncam; i++) { float *q = (float *)(xrc_mem + mp.cam[i]); if (rd32(mp.cam[i]) != 0x6300d450u) continue; memcpy(q + 6, E, 12); for (j = 0; j < 4; j++) memcpy(q + 15 + 3 * j, L, 12); }
}

/* ---- drawing: the plain old pipeline, points moved here ---- */
static struct mp_tex mp_btn[4] = {{.name = "xsprite", .w = 128, .h = 128}, {.name = "CIRCLESPRITE", .w = 128, .h = 128}, {.name = "SQUARESPRITE", .w = 128, .h = 128}, {.name = "TRIANGLESPRITE", .w = 128, .h = 128}};      /* the letters & * @ ^ of its fonts are the buttons A B X Y */
struct mp_v { float p[3]; u32 c; float uv[2]; }; struct mp_v2 { float p[4]; u32 c; float uv[2]; };
#include "native_mad1rig.h"
#define MP_FIG 8
/* the figures kept by the launcher for the first game's story scenes (K lines 0..7; launcher/shuffle.go storyFriends): two per animal */
static const char *const mp_fig_who[MP_FIG] = {"Alex", "Marty", "Gloria", "Melman", "Alex", "Marty", "Gloria", "Melman"};
static struct { u32 comb; M1Obj *o; const struct m1rig *r; float w; } mp_our[1 + MP_FIG];          /* the player's body (0) and stand-ins for the others */
static void mp_drop(void) { memset(mp_our, 0, sizeof mp_our); gfx_release(&mp.blk); for (int i = 0; i < mp.nt; i++) gfx_release(&mp.t[i].tex); for (int i = 0; i < 4; i++) gfx_release(&mp_btn[i].tex); mp.dev = 0; }
static u32 mp_texture(u32 dev, struct mp_tex *t)
{
    if (!t) return 0;
    if (!t->icon) { static const char *const nm[4] = { "xsprite", "CIRCLESPRITE", "SQUARESPRITE", "TRIANGLESPRITE" }; t->icon = -1; for (int k = 0; k < 4; k++) if (!strcasecmp(t->name, nm[k])) t->icon = k + 1; }
    int set = t->icon > 0 ? mad2_icons_button(t->icon - 1, NULL) : -1;          /* the buttons: this game's pictures, whatever set, controller or keyboard is in use */
    if (set >= 0) {
        if (t->tex && t->set == set) return t->tex; static u8 px[128 * 128 * 4]; u32 r[2] = {0, 0}; if (t->tex) gfx_release(&t->tex); mad2_icons_button(t->icon - 1, px); t->set = set;
        if (gfx_call(dev, 23, 9, 128, 128, 1, 0, 21, 1, GP(&t->tex), 0) && gfx_call(dev, 23, 9, 128, 128, 1, 0x200, 21, 0, GP(&t->tex), 0)) { t->tex = 0; return 0; }
        if (GFX5(t->tex, 19, 0, GP(r), 0, 0)) return 0; for (int y = 0; y < 128; y++) memcpy((void *)G2H((r[1] + r[0] * (u32)y)), px + 512 * y, 512); GFX2(t->tex, 20, 0); return t->tex;
    }
    if (!t->tex) { u32 r[2] = {0, 0}; if (gfx_call(dev, 23, 9, t->w, t->h, 1, 0, 21, 1, GP(&t->tex), 0) && gfx_call(dev, 23, 9, t->w, t->h, 1, 0x200, 21, 0, GP(&t->tex), 0)) { t->tex = 0; return 0; }
        if (GFX5(t->tex, 19, 0, GP(r), 0, 0)) return 0; for (int y = 0; y < t->h; y++) memcpy((void *)G2H((r[1] + r[0] * (u32)y)), t->px + 4 * t->w * y, 4 * (size_t)t->w); GFX2(t->tex, 20, 0); } return t->tex;
}
#define MP_RS(a, b) GFX3(dev, 57, a, b)
static int mp_begin(u32 dev)
{
    static const u32 rs[][2] = {{27, 1}, {19, 5}, {20, 6}, {171, 1}, {22, 1}, {28, 0}, {52, 0}, {137, 0}, {168, 15}, {174, 0}, {194, 0}, {206, 0}, {25, 5}, {24, 8}, {15, 1}, {23, 4}, {8, 3}, {29, 0}, {152, 0}}, ts[][2] = {{1, 5}, {2, 2}, {3, 0}, {4, 4}, {5, 2}, {6, 0}, {11, 0}, {24, 0}}, ss[][2] = {{1, 1}, {2, 1}, {5, 2}, {6, 2}, {7, 0}, {11, 0}};
    if (mp.dev && mp.dev != dev) mp_drop();
    mp.dev = dev; if (!mp.blk && GFX3(dev, 59, 1, GP(&mp.blk))) { mp.blk = 0; return 0; } GFX1(mp.blk, 4); u32 i; for (i = 0; i < sizeof rs / 8; i++) MP_RS(rs[i][0], rs[i][1]); for (i = 0; i < sizeof ts / 8; i++) GFX4(dev, 67, 0, ts[i][0], ts[i][1]); GFX4(dev, 67, 1, 1, 1); GFX4(dev, 67, 1, 4, 1); for (i = 0; i < sizeof ss / 8; i++) GFX4(dev, 69, 0, ss[i][0], ss[i][1]);
    GFX2(dev, 92, 0); GFX2(dev, 107, 0); return 1;
}
static void mp_mul(float *o, const float *a, const float *b) { float r[12]; for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) r[3 * i + j] = a[3 * i] * b[j] + a[3 * i + 1] * b[3 + j] + a[3 * i + 2] * b[6 + j] + (i == 3 ? b[9 + j] : 0); memcpy(o, r, 48); }
/* an attach point on its joint: roll, pitch, heading, offset */
static void mp_hook(const u8 *q, float *L) { float z = mv_f32(q + 44) * .01745329f, x = mv_f32(q + 48) * .01745329f, y = mv_f32(q + 28) * .01745329f, Z[12] = {cosf(z), sinf(z), 0, -sinf(z), cosf(z), 0, 0, 0, 1, 0, 0, 0}, X[12] = {1, 0, 0, 0, cosf(x), sinf(x), 0, -sinf(x), cosf(x), 0, 0, 0}, Y[12] = {cosf(y), 0, -sinf(y), 0, 1, 0, sinf(y), 0, cosf(y), mv_f32(q + 32), mv_f32(q + 36), mv_f32(q + 40)}; mp_mul(L, Z, X); mp_mul(L, L, Y); }
static void mp_quat(const float *q, const float *p, float *m)
{   /* the first game's turns: the other way round than usual (launcher/mad1.go quatMat) */
    float x = q[0], y = q[1], z = q[2], w = q[3]; m[0] = 1 - 2 * (y * y + z * z); m[1] = 2 * (x * y + w * z); m[2] = 2 * (x * z - w * y); m[3] = 2 * (x * y - w * z); m[4] = 1 - 2 * (x * x + z * z); m[5] = 2 * (y * z + w * x); m[6] = 2 * (x * z + w * y); m[7] = 2 * (y * z - w * x); m[8] = 1 - 2 * (x * x + y * y); memcpy(m + 9, p, 12);
}
static void mp_pose(const struct mp_anm *a, float t, float *q, float *p)
{   /* every joint's turn and place at time t */
    const float *k = a->k; for (int j = 0; j < a->nj; j++) {
        u32 n = a->n[j], i = 0; while (i + 2 < n && k[8 * (i + 1)] <= t) i++; const float *A = k + 8 * i, *B = n > 1 ? A + 8 : A; float u = B[0] > A[0] ? (t - A[0]) / (B[0] - A[0]) : 0, d = 0, l = 0; u = u < 0 ? 0 : u > 1 ? 1 : u; int c;
        for (c = 0; c < 4; c++) d += A[1 + c] * B[1 + c]; for (c = 0; c < 4; c++) { q[4 * j + c] = A[1 + c] * (1 - u) + (d < 0 ? -u : u) * B[1 + c]; l += q[4 * j + c] * q[4 * j + c]; } l = l > 0 ? 1 / sqrtf(l) : 1; for (c = 0; c < 4; c++) q[4 * j + c] *= l; for (c = 0; c < 3; c++) p[3 * j + c] = A[5 + c] + (B[5 + c] - A[5 + c]) * u; k += 8 * n;
    }
}
/* the points of a model as it stands now; W = where it stands */
static struct mp_v mp_buf[65536];
static void mp_pack(struct mp_mdl *m)
{   /* the points in the order of the materials, those of two materials twice: drawing copies what a material uses, not all points for each; vb, vn = its first point and their number */
    int i, k, n = 0, tot = 0; m->vb = calloc((size_t)m->nm + 1, sizeof(int)); m->vn = calloc((size_t)m->nm + 1, sizeof(int)); 
    struct mp_pt *P = malloc(sizeof *P * ((size_t)3 * m->nt + 1)); u16 *T = malloc(6 * (size_t)m->nt + 2); int *at = malloc(sizeof(int) * ((size_t)m->np + 1)); memcpy(T, m->t, 6 * (size_t)m->nt);
    for (i = 0; i < m->nm; i++) { memset(at, 0xff, sizeof(int) * (size_t)m->np); m->vb[i] = n; for (k = 3 * m->m[i].first; k < 3 * (int)(m->m[i].first + m->m[i].count) && k < 3 * m->nt; k++) { int o = m->t[k]; if (o >= m->np) { tot = 1 << 20; break; } if (at[o] < 0) { at[o] = n; P[n] = m->p[o]; for (int c = 0; c < 4; c++) P[n].c[c] = (u8)(P[n].c[c] * m->m[i].col[c] / 255); n++; }          /* times the material's color */
            T[k] = (u16)(at[o] - m->vb[i]); } m->vn[i] = n - m->vb[i]; }
    free(at); if (tot + n > 65535) { free(P); free(T); for (i = 0; i < m->nm; i++) m->vb[i] = 0, m->vn[i] = m->np; return; }          /* as it was */
    m->p = P; m->t = T; m->np = n; m->own[0] = P; m->own[1] = T;
}
/* the joints of a figure as it stands now, in its own space (rows of 3: turn, place) */
static void mp_joints(struct mp_vis *v, float (*G)[12])
{
    static float q[1024], p[768], q2[1024], p2[768]; struct mp_mdl *m = v->look->m; struct mp_anm *a = v->anim >= 0 ? v->look->a[v->anim] : NULL, *b = v->mix < 1 && v->wasanim >= 0 ? v->look->a[v->wasanim] : NULL; int j, c;
    if (a && a->nj != m->nb) a = NULL; if (b && b->nj != m->nb) b = NULL; if (a) mp_pose(a, v->t, q, p);
    if (a && b) { mp_pose(b, v->wast, q2, p2); for (j = 0; j < m->nb; j++) { float d = 0, l = 0, u = v->mix; for (c = 0; c < 4; c++) d += q[4 * j + c] * q2[4 * j + c]; for (c = 0; c < 4; c++) { q[4 * j + c] = q2[4 * j + c] * (d < 0 ? u - 1 : 1 - u) + q[4 * j + c] * u; l += q[4 * j + c] * q[4 * j + c]; } l = l > 0 ? 1 / sqrtf(l) : 1; for (c = 0; c < 4; c++) q[4 * j + c] *= l; for (c = 0; c < 3; c++) p[3 * j + c] = p2[3 * j + c] + (p[3 * j + c] - p2[3 * j + c]) * u; } }
    for (j = 0; j < m->nj; j++) { const u8 *J = m->j + 100 * j; float L[12]; s32 up; memcpy(&up, J, 4); if (a && j < m->nb) { mp_quat(q + 4 * j, p + 3 * j, L); if (up >= 0) mp_mul(G[j], L, G[up]); else memcpy(G[j], L, 48); } else memcpy(G[j], J + 4, 48); }
}
/* ---- this game's characters move by the first game's animations: its skeleton as it stands now is carried over to the bones of ours (the way launcher/mad1.go does it for the clips of moves1.bin) ----
 * Walking, running, jumping and falling stay this game's own animations; what a script plays beyond them (kick, claws, slide, tumble, dances ...) goes over the body, faded in and out. MAD2_MP_FIGURE=1: the first game's figure is shown instead. */
static int mp_ours(void) { static int f = -1; if (f < 0) f = !mad2_env_on("MAD2_MP_FIGURE") && !mad2_env_on("MAD2_MP_BODY"); return f; }
static void mp_m3(float *o, const float *a, const float *b, int at) { for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o[3 * i + j] = (at ? a[i] : a[3 * i]) * b[j] + (at ? a[3 + i] : a[3 * i + 1]) * b[3 + j] + (at ? a[6 + i] : a[3 * i + 2]) * b[6 + j]; }          /* at: a turned back */
static void mp_turnab(const float *a, const float *b, float *m)
{   /* the shortest turn from a to b */
    float l = 1 / mv_len(a[0], a[1], a[2]), k = 1 / mv_len(b[0], b[1], b[2]), x = a[0] * l, y = a[1] * l, z = a[2] * l, X = b[0] * k, Y = b[1] * k, Z = b[2] * k, v[3] = {y * Z - z * Y, z * X - x * Z, x * Y - y * X}, c = x * X + y * Y + z * Z; memset(m, 0, 36); m[0] = m[4] = m[8] = 1; if (c < -.9999f) return; k = 1 / (1 + c);
    m[0] = v[0] * v[0] * k + c; m[1] = v[0] * v[1] * k + v[2]; m[2] = v[0] * v[2] * k - v[1]; m[3] = v[0] * v[1] * k - v[2]; m[4] = v[1] * v[1] * k + c; m[5] = v[1] * v[2] * k + v[0]; m[6] = v[0] * v[2] * k + v[1]; m[7] = v[1] * v[2] * k - v[0]; m[8] = v[2] * v[2] * k + c;
}
/* the first game's model in the pose that means "neutral": as it was built, Alex and Melman as they stand (0 = this model has other joints) */
static const float (*mp_neutral(struct mp_vis *v, const struct m1rig *r))[12]
{
    static struct { struct mp_mdl *m; int ok; float g[256][12]; } k[16]; static int nk; static u8 *of; struct mp_mdl *m = v->look->m; int i, j; if (of != mp.kit) { of = mp.kit; nk = 0; } for (i = 0; i < nk; i++) if (k[i].m == m) return k[i].ok ? (const float (*)[12])k[i].g : NULL;
    if (nk > 15) return NULL; i = nk++; k[i].m = m; k[i].ok = 1; struct mp_look l; memset(&l, 0, sizeof l); l.m = m; struct mp_vis x; memset(&x, 0, sizeof x); x.look = &l; x.anim = x.wasanim = -1; x.mix = 1;
    if (!strcmp(r->who, "Alex") || !strcmp(r->who, "Melman")) for (j = 0; j < mp.na; j++) if (!strcasecmp(mp.a[j].name, r->who[0] == 'A' ? "alex_idle.anm" : "melman_idle.anm")) { l.a[0] = &mp.a[j]; x.anim = 0; }
    if (m->nj > 256) k[i].ok = 0; for (j = 0; j < r->n; j++) if (r->j[j].from >= m->nj || r->j[j].to >= m->nj) k[i].ok = 0; if (!k[i].ok) return NULL; mp_joints(&x, k[i].g);
    static float at[256][3]; for (j = 0; j < m->nj; j++) memcpy(at[j], k[i].g[j] + 9, 12);
    for (j = 0; j < r->n; j++) if (r->j[j].to >= 0) { const float *a = at[r->j[j].to], *b = at[r->j[j].from]; float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]}, t[9], n[9]; if (mv_len(d[0], d[1], d[2]) < 1e-3f) continue; mp_turnab(d, r->j[j].dir, t); mp_m3(n, k[i].g[r->j[j].from], t, 0); memcpy(k[i].g[r->j[j].from], n, 36); }
    if (mp_trace()) fprintf(stderr, "mad1play: %s moves by the animations of %s\n", r->who, m->name); return (const float (*)[12])k[i].g;
}
static const struct m1rig *mp_rig(const char *who) { for (int i = 0; i < 4; i++) if (!strcmp(m1_rig[i].who, who)) return m1_rig + i; return NULL; }
static int mp_carry_over(int k, float *M, u32 bones)
{   /* the pose of figure k onto the bones, still relative to their parents (row vectors, 4 x 4) */
    static float G[256][12], now[256][9]; const struct m1rig *r = mp_our[k].r; struct mp_vis *v = mp_vis(mp_our[k].o); const float (*N)[12]; int i, c; if (mp_our[k].w <= 0 || (u32)r->bones != bones || bones > 256 || !v->look || !v->look->m || !(N = mp_neutral(v, r))) return 0;
    float w = mp_our[k].w; mp_joints(v, G); memset(now[0], 0, 36); now[0][0] = now[0][4] = now[0][8] = 1; for (c = 0; c < 3; c++) { float at = r->pos[c] + r->scale * (G[r->root][9 + c] - N[r->root][9 + c]); M[16 + 12 + c] += w * (at - M[16 + 12 + c]); }
    for (i = 0; i < r->n; i++) { const struct m1rj *j = r->j + i; float a[16], b[9], l[9], q[4], g[4], *m = M + 16 * j->bone; m1_q2m(j->rest, a); float n[9] = {a[0], a[1], a[2], a[4], a[5], a[6], a[8], a[9], a[10]}; mp_m3(b, N[j->from], G[j->from], 1); mp_m3(now[j->bone], n, b, 0);
        float t[9]; for (c = 0; c < 9; c++) t[c] = now[j->parent][c / 3 + 3 * (c % 3)]; mp_m3(l, now[j->bone], t, 0); for (c = 0; c < 9; c++) a[c / 3 * 4 + c % 3] = l[c]; m1_m2q(a, q); if (w < 1) { m1_m2q(m, g); m1_nlerp(g, q, w); m1_q2m(g, m); } else m1_q2m(q, m); }
    m1_follow(r->who, (int)bones, M, w);
    if (mp_trace() > 1) { static int seen[1 + MP_FIG]; if (!seen[k]) { seen[k] = 1; fprintf(stderr, "mad1play: figure %d posed as %s for %s, %u bones\n", k, r->who, mp_our[k].o->name, bones); } }
    return 1;
}
int mad2_mp_pose(u32 comb, float *M, u32 bones) { for (int k = 0; k < 1 + MP_FIG; k++) if (mp_our[k].comb == comb && comb && mp_our[k].o) return mp_carry_over(k, M, bones); return 0; }
static void mp_skin(struct mp_vis *v, const float *W, const u8 *col, float al, int lit)
{
    if (!v->look->m->vb) mp_pack(v->look->m);
    static float S[256][12], G[256][12]; struct mp_mdl *m = v->look->m; int j, k, c; mp_joints(v, G);
    for (j = 0; j < m->nj; j++) { float L[12]; memcpy(L, m->j + 100 * j + 52, 48); mp_mul(S[j], L, G[j]); mp_mul(S[j], S[j], W); }
    float R = 0, big = 0; for (j = 0; j < 3; j++) { float l = W[3 * j] * W[3 * j] + W[3 * j + 1] * W[3 * j + 1] + W[3 * j + 2] * W[3 * j + 2]; if (l > big) big = l; }
    typedef float f4 __attribute__((vector_size(16), aligned(4))); static float M4[256][16]; for (j = 0; j < m->nj; j++) for (k = 0; k < 4; k++) { M4[j][4 * k] = S[j][3 * k]; M4[j][4 * k + 1] = S[j][3 * k + 1]; M4[j][4 * k + 2] = S[j][3 * k + 2]; M4[j][4 * k + 3] = 0; }
    for (k = 0; k < m->np; k++) {          /* four numbers at a time: this is most of the work of a scene */
        const struct mp_pt *P = m->p + k; f4 r[4] = {{0}, {0}, {0}, {0}}; float x[4], n[4]; for (c = 0; c < 4; c++) { float w = P->w[c]; if (w <= 0) continue; const f4 *M = (const f4 *)M4[P->j[c] < m->nj ? P->j[c] : 0]; r[0] += w * M[0]; r[1] += w * M[1]; r[2] += w * M[2]; r[3] += w * M[3]; }
        f4 X = P->p[0] * r[0] + P->p[1] * r[1] + P->p[2] * r[2] + r[3], N = P->n[0] * r[0] + P->n[1] * r[1] + P->n[2] * r[2]; memcpy(x, &X, 16); memcpy(n, &N, 16);
        float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), li = !lit || l < 1e-9f ? 1 : .62f + .38f * ((n[0] * .4f + n[1] * .8f + n[2] * .45f) / l); if (li < .35f) li = .35f; u32 C = (u32)(P->c[3] * al) << 24; for (c = 0; c < 3; c++) { float f = P->c[c] * li * col[c] / 128.f; C |= (u32)(f > 255 ? 255 : f) << (16 - 8 * c); }
        { float a = x[0] - W[9], b_ = x[1] - W[10], d = x[2] - W[11]; d = a * a + b_ * b_ + d * d; if (d > R) R = d; }
        memcpy(mp_buf[k].p, x, 12); mp_buf[k].c = C; mp_buf[k].uv[0] = P->uv[0]; mp_buf[k].uv[1] = P->uv[1];
    }
    if (big > 0 && (R = sqrtf(R / big)) > m->reach) m->reach = R; m->drawn = 1;          /* how far it reaches as it is really drawn, for its own scale 1: the stored points say too little (ring, cart) */
}
static void mp_parts(u32 dev, struct mp_mdl *m, int pass)
{
    for (int i = 0; i < m->nm; i++) { struct mp_tex *t = mp_t(m->m[i].tex); int clear = (t && t->clear) || m->m[i].col[3] < 255; if (!m->m[i].count || clear != pass || !m->m[i].col[3]) continue;          /* opacity 0: walls and hulls nobody shall see */
        u32 x = mp_texture(dev, t); GFX3(dev, 65, 0, x); GFX4(dev, 67, 0, 1, x ? 4 : 3); GFX4(dev, 67, 0, 2, x ? 2 : 0); GFX4(dev, 67, 0, 4, x ? 4 : 3); GFX4(dev, 67, 0, 5, x ? 2 : 0);
        if (m->vn[i]) gfx_call(dev, 84, 9, 4, 0, (u32)m->vn[i], (u32)m->m[i].count, GP(m->t + 3 * m->m[i].first), 101, GP(mp_buf + m->vb[i]), sizeof(struct mp_v)); }
}
/* The shadow of a figure, flat on the ground below it (the original draws such ones). The stencil keeps a spot from being darkened twice; without one (the game's own 16-bit depth, when the launcher's picture options are off) it is a soft round spot. The points of the figure
 * just drawn are used up. */
static int mp_shades;
static void mp_shade(u32 dev, M1Obj *o, struct mp_vis *v, struct mp_mdl *m, const float *at, float far_)
{
    static const float L[3] = {.42f, -.86f, .28f}; static u32 sten, frame; float h, d, a; int i, n = 0; const float *g = v->sg, *q = v->sn;
    if ((o == mp.own && !sb_hide) || !o->body || mv_num(o->p[51]) || o->p[55].c[3] < 200 || far_ > 60) return;
    if (!mp_shades) { if (frame++ % 120 == 0) { u32 ds = 0, de[8] = {0}; sten = 0; if (!GFX2(dev, 40, GP(&ds)) && ds) { if (!GFX2(ds, 12, GP(de))) sten = de[0] == 75 || de[0] == 0x5a544e49u; GFX1(ds, 2); } if (mp_trace() > 1) fprintf(stderr, "mad1play: depth format %u, shadows %u\n", de[0], sten); } mp_shades = 1; if (sten) gfx_call(dev, 43, 7, 0, 0, 4, 0, 0x3f800000u, 0, 0, 0); }
    if (!v->sk || fabsf(v->sp[0] - at[0]) + fabsf(v->sp[1] - at[1]) + fabsf(v->sp[2] - at[2]) > .04f) { float up[3] = {at[0], at[1] + .6f, at[2]}, lo[3] = {at[0], at[1] - 8, at[2]}, N[3] = {0, 1, 0}, f = m1_ray(up, lo, N); memcpy(v->sp, at, 12); v->sk = f < 1 ? 1 : 2; memcpy(v->sg, at, 12); v->sg[1] = up[1] - 8.6f * f; if (N[1] < .5f) N[0] = N[2] = 0, N[1] = 1; memcpy(v->sn, N, 12); }
    if (v->sk != 1) return; h = at[1] - g[1]; if (h < 0) h = 0; a = .42f * (1 - h / 8); d = q[0] * L[0] + q[1] * L[1] + q[2] * L[2]; if (a < .03f || d > -.2f) return;
    if (!sten) { struct mp_v f[18]; float R = (mv_num(o->p[36]) + mv_num(o->p[37])) * .11f, X[3] = {q[1], -q[0], 0}, Z[3] = {0, -q[2], q[1]}; if (R < .2f) R = .2f; if (R > 3) R = 3; memset(f, 0, sizeof f); for (i = 0; i < 18; i++) for (int k = 0; k < 3; k++) f[i].p[k] = g[k] + q[k] * .03f + (i ? R * (X[k] * cosf(i * .392699f) + Z[k] * sinf(i * .392699f)) : 0); f[0].c = (u32)(a * 300) << 24;
        GFX3(dev, 65, 0, 0); GFX4(dev, 67, 0, 1, 3); GFX4(dev, 67, 0, 2, 0); GFX4(dev, 67, 0, 4, 3); GFX4(dev, 67, 0, 5, 0); MP_RS(14, 0); gfx_call(dev, 83, 5, 6, 16, GP(f), sizeof *f, 0, 0, 0, 0); MP_RS(14, 1); return; }
    for (i = 0; i < m->nm; i++) if (m->vb[i] + m->vn[i] > n) n = m->vb[i] + m->vn[i]; u32 c = (u32)(a * 255) << 24;
    for (i = 0; i < n; i++) { float *p = mp_buf[i].p, t = (q[0] * (g[0] - p[0]) + q[1] * (g[1] - p[1]) + q[2] * (g[2] - p[2])) / d; for (int k = 0; k < 3; k++) p[k] += L[k] * t + q[k] * .025f; mp_buf[i].c = c; }
    static const u32 on[][2] = {{14, 0}, {52, 1}, {53, 1}, {54, 1}, {55, 7}, {56, 3}, {57, 0}, {58, 255}, {59, 255}}; for (i = 0; i < 9; i++) MP_RS(on[i][0], on[i][1]);
    for (i = 0; i < m->nm; i++) { if (!m->m[i].count || !m->m[i].col[3] || !m->vn[i]) continue; struct mp_tex *t = mp_t(m->m[i].tex); u32 x = mp_texture(dev, t); GFX3(dev, 65, 0, x); GFX4(dev, 67, 0, 1, 3); GFX4(dev, 67, 0, 2, 0); GFX4(dev, 67, 0, 4, x ? 4 : 3); GFX4(dev, 67, 0, 5, x ? 2 : 0);
        gfx_call(dev, 84, 9, 4, 0, (u32)m->vn[i], (u32)m->m[i].count, GP(m->t + 3 * m->m[i].first), 101, GP(mp_buf + m->vb[i]), sizeof(struct mp_v)); }
    MP_RS(52, 0); MP_RS(14, 1);
}
static void mp_advance(M1Obj *o, struct mp_vis *v, float dt)
{
    int a = o->anim > 0 && o->anim <= 80 ? o->anim - 1 : -1; if (!v->look) return; if (a < 0 || !v->look->a[a]) a = v->look->a[0] ? 0 : -1;
    if (a != v->anim || (o->anim > 0 && v->stamp != o->animt)) { v->wasanim = v->anim; v->wast = v->t; v->mix = v->anim < 0 || a < 0 || v->look->blend[a] <= 0 ? 1 : 0; v->anim = a; v->t = 0; v->stamp = o->animt; }
    if (a < 0) return; float r = mv_num(o->p[30]); if (r < .01f) r = 1; if (o->kind == M1_ACTOR && o->body && o->arate > 0) r *= o->arate; v->t += dt * r; if (v->mix < 1) { v->mix += dt / v->look->blend[a]; if (v->mix > 1) v->mix = 1; } float len = v->look->a[a]->len; if (len > .01f && v->t > len) v->t = fmodf(v->t, len);
}
/* The patch of light in front of a guard ("on radar" 46, "cone length" 40 in feet, "cone color" 43): so far it sees. The original throws a picture as wide as long on the ground (0x4437f0); here a soft fan that lies on the
 * ground and ends at walls. */
#define MP_CS 9
#define MP_CR 6
/* A scene takes everybody out of the picture whom its script does not direct (0x42c054 with -1, 0x44ec30); a pause leaves them standing. */
static int mp_gone(const M1Obj *o) { return o->frozen > 0 && o->frozen <= 5 && g_mv.mode[o->frozen - 1] < 2; }
static void mp_cone(u32 dev, M1Obj *o)
{
    static struct { M1Obj *o; float at[3], f, len; struct mp_v v[MP_CS * MP_CR]; } l[24]; static u16 ix[(MP_CS - 1) * (MP_CR - 1) * 6]; static int turn; int i, j, k, n = 0; float len = mv_num(o->p[40]) * 12, a; u32 w = o->p[43].c[3] ? o->p[43].c[0] << 16 | o->p[43].c[1] << 8 | o->p[43].c[2] : 0xffffff;
    if (len <= 0 || (o->p[43].t == 0x20 && !o->p[43].c[3])) return; mp_at(o->pos); float at[3]; for (k = 0; k < 3; k++) at[k] = o->pos[k] * mp.scale + mp.org[k]; a = at[0] * mp.vp[3] + at[1] * mp.vp[7] + at[2] * mp.vp[11] + mp.vp[15]; if (a < -len * mp.scale || a > 90) return;
    for (i = 0; i < 24 && l[i].o != o; i++); if (i == 24) { i = turn = (turn + 1) % 24; l[i].o = o; l[i].len = 0; }
    if (!ix[1]) for (j = 0; j < MP_CR - 1; j++) for (k = 0; k < MP_CS - 1; k++) { u16 q = j * MP_CS + k, t[6] = {q, q + 1, q + MP_CS, q + 1, q + MP_CS + 1, q + MP_CS}; memcpy(ix + n, t, 12); n += 6; }
    if (l[i].len != len || fabsf(l[i].f - o->face) > .4f || mv_dist(l[i].at, at) > .02f) {
        l[i].len = len; l[i].f = o->face; memcpy(l[i].at, at, 12);
        for (k = 0; k < MP_CS; k++) {
            float e = (float)k / (MP_CS - 1) * 2 - 1, h = (o->face + e * 25) * .01745329f, x = sinf(h), z = cosf(h), g[3] = {at[0], at[1] + 1, at[2]}, t[3] = {at[0] + x * len * mp.scale, at[1] + 1, at[2] + z * len * mp.scale}, free_ = m1_ray(g, t, NULL); if (free_ > 1) free_ = 1;
            for (j = 0; j < MP_CR; j++) {
                float q = (.05f + .95f * j / (MP_CR - 1)), d = q * free_ * len * mp.scale, up[3] = {at[0] + x * d, at[1] + 1.2f, at[2] + z * d}, lo[3] = {up[0], at[1] - 3, up[2]}, y = m1_ray(up, lo, NULL), b = (1 - e * e * e * e) * (1 - q * free_ * q * free_) * .62f; struct mp_v *v = &l[i].v[j * MP_CS + k];
                v->p[0] = up[0]; v->p[1] = (y < 1 ? up[1] - 4.2f * y : at[1]) + .035f; v->p[2] = up[2]; v->c = (u32)(b * 255) << 24 | w; v->uv[0] = v->uv[1] = 0;
            }
        }
    }
    GFX3(dev, 65, 0, 0); GFX4(dev, 67, 0, 1, 3); GFX4(dev, 67, 0, 2, 0); GFX4(dev, 67, 0, 4, 3); GFX4(dev, 67, 0, 5, 0); MP_RS(14, 0); MP_RS(20, 2);
    gfx_call(dev, 84, 9, 4, 0, MP_CS * MP_CR, (MP_CS - 1) * (MP_CR - 1) * 2, GP(ix), 101, GP(l[i].v), sizeof(struct mp_v)); MP_RS(20, 6); MP_RS(14, 1);
}
/* the matrix of a figure in this game's world; one that hangs on another's joint has that one's */
static int mp_matrix(M1Obj *o, float *W, int depth)
{
    struct mp_vis *v = mp_vis(o); int k; if (o->att && depth < 6) {
        static float G[6][256][12]; M1Obj *u = o->att->hookof; struct mp_vis *w = mp_vis(u); const u8 *q = o->att->hook; int j = (int)mv_u32(q + 16);
        if (w->look && w->look->m && j >= 0 && j < w->look->m->nj && w->look->m->nj <= 256) { float L[12]; mp_joints(w, G[depth]); mp_hook(q, L); mp_mul(L, L, G[depth][j]); mp_matrix(u, W, depth + 1); mp_mul(W, L, W); return 1; } }
    float h = o->face * .01745329f, c = cosf(h), s = sinf(h), T[12], ti = o->tilt * .01745329f, ro = o->roll * .01745329f; { float I[12] = {c, 0, -s, 0, 1, 0, s, 0, c, 0, 0, 0}; memcpy(W, I, 48); }
    if (ti != 0) { float X[12] = {1, 0, 0, 0, cosf(ti), -sinf(ti), 0, sinf(ti), cosf(ti), 0, 0, 0}; memcpy(T, W, 48); mp_mul(W, X, T); } if (ro != 0) { float X[12] = {cosf(ro), sinf(ro), 0, -sinf(ro), cosf(ro), 0, 0, 0, 1, 0, 0, 0}; memcpy(T, W, 48); mp_mul(W, X, T); }
    mp_at(o->pos); for (k = 0; k < 9; k++) W[k] *= v->scale[k / 3] * mp.scale; for (k = 0; k < 3; k++) W[9 + k] = o->pos[k] * mp.scale + mp.org[k]; return 0;
}
static void mvh_hooks(M1Obj *o)
{
    static float G[256][12]; struct mp_vis *v = mp_vis(o); float W[12], L[12]; int i, k, n; M1Obj *w = o->set[1]; if (!v->look || !v->look->m || v->look->m->nj > 256) { for (i = 0; w && i < w->nit; i++) memcpy(w->it[i]->pos, o->pos, 12), w->it[i]->face = o->face; return; }
    mp_matrix(o, W, 0); mp_joints(v, G); n = v->look->m->nj; mp_at(o->pos);
    for (i = 0; i < w->nit; i++) { M1Obj *p = w->it[i]; int j = (int)mv_u32(p->hook + 16); mp_hook(p->hook, L); if (j >= 0 && j < n) mp_mul(L, L, G[j]); mp_mul(L, L, W); for (k = 0; k < 3; k++) p->pos[k] = (L[9 + k] - mp.org[k]) / mp.scale; p->face = mv_wrap(atan2f(L[6], L[8]) * 57.29578f); }
}
/* ---- particle systems: emit, move, fade; the emitters are the CFXPartSpray objects of the scripts ---- */
static void mp_pemit(M1Obj *o, struct mp_psys *s)
{
    if (s->n >= s->maxp) return;
    if (s->n >= s->cap) { int nc = s->cap ? s->cap * 2 : 24; if (nc > s->maxp) nc = s->maxp; struct mp_ptc *np = realloc(s->pt, (size_t)nc * sizeof *np); if (!np) return; s->pt = np; s->cap = nc; }
    struct mp_ptc *q = &s->pt[s->n++]; memset(q, 0, sizeof *q);
    M1Val *c0 = &o->p[12], *cs = &o->p[13], *c1 = &o->p[20], *es = &o->p[21], *z0 = &o->p[14], *zs = &o->p[15], *z1 = &o->p[22], *zes = &o->p[23];
    int k; for (k = 0; k < 4; k++) {
        int b = c0->t == 0x20 ? c0->c[k] : 255, sp = cs->t == 0x20 ? cs->c[k] : 0, v = b + (int)lroundf((mp_rnd() * 2 - 1) * sp); q->c0[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        b = c1->t == 0x20 ? c1->c[k] : 255; sp = es->t == 0x20 ? es->c[k] : 0; v = b + (int)lroundf((mp_rnd() * 2 - 1) * sp); q->c1[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
    float sz = mv_num(*z0) + (mp_rnd() * 2 - 1) * mv_num(*zs) * .5f; if (sz < 0) sz = 0; q->sz0 = sz;
    sz = mv_num(*z1) + (mp_rnd() * 2 - 1) * mv_num(*zes) * .5f; if (sz < 0) sz = 0; q->sz1 = sz;
    q->g0 = mv_num(o->p[10]); q->g1 = mv_num(o->p[18]); q->d0 = mv_num(o->p[11]); q->d1 = mv_num(o->p[19]);
    q->life = mv_num(o->p[3]) + (mp_rnd() * 2 - 1) * mv_num(o->p[4]) * .5f; if (q->life < .02f) q->life = .02f; if (q->life > 20) q->life = 20;
    q->sp0 = mv_num(o->p[8]) + (mp_rnd() * 2 - 1) * mv_num(o->p[9]) * .5f; if (q->sp0 < 0) q->sp0 = 0;
    q->sp1 = mv_num(o->p[16]) + (mp_rnd() * 2 - 1) * mv_num(o->p[17]) * .5f; if (q->sp1 < 0) q->sp1 = 0;
    {   /* the emitter's own axes: local Y is the way it emits, angle x turns around local Z and angle y around local X */
        float ax = (mp_rnd() * 2 - 1) * mv_num(o->p[27]) * .5f * .01745329f, ay = (mp_rnd() * 2 - 1) * mv_num(o->p[28]) * .5f * .01745329f;
        float ca = cosf(ax), sa = sinf(ax), cb = cosf(ay), sb = sinf(ay), lx = -sa, ly = ca * cb, lz = ca * sb;
        for (k = 0; k < 3; k++) q->dir[k] = mv_num(o->p[31 + k]) * lx + mv_num(o->p[34 + k]) * ly + mv_num(o->p[37 + k]) * lz;
        float dl = mv_len(q->dir[0], q->dir[1], q->dir[2]); if (dl > .001f) for (k = 0; k < 3; k++) q->dir[k] /= dl;
        { float jx = mv_num(o->p[24]) * (mp_rnd() * 2 - 1), jy = mv_num(o->p[25]) * (mp_rnd() * 2 - 1), jz = mv_num(o->p[26]) * (mp_rnd() * 2 - 1);
          for (k = 0; k < 3; k++) q->p[k] = o->pos[k] + mv_num(o->p[31 + k]) * jx + mv_num(o->p[34 + k]) * jy + mv_num(o->p[37 + k]) * jz; }
    }
    q->dragmul = 1; q->vy = 0; s->activ = 1;
}
static void mp_pupdate(float dt)
{
    if (!g_mv.actors || dt <= 0) return; int i, j; M1Obj *o;
    for (i = 0; i < g_mv.actors->nit; i++) {
        o = g_mv.actors->it[i]; if (o->kind != M1_PARTICLE || o->state != 1 || !o->data) continue;
        struct mp_psys *s = mp_psys_of(o); int active = 1;
        float act = mv_num(o->p[6]), deact = mv_num(o->p[7]);
        if (act > 0) { float best = 1e30f, lim = act + (s->activ ? deact : 0); if (lim < 0) lim = 0; for (j = 0; g_mv.players && j < g_mv.players->nit; j++) { float d = mv_dist(g_mv.players->it[j]->pos, o->pos); if (d < best) best = d; } active = best <= lim * 12.f; }
        else if (deact > 0) active = 0;
        s->activ = active;
        float rate = mv_num(o->p[1]), spread = mv_num(o->p[2]); if (rate < 0) rate = 0; if (spread < 0) spread = 0;
        if (active && rate > 0) {
            s->emit += (rate + spread * (mp_rnd() * .5f)) * 60.f * dt; if (s->emit > 32) s->emit = 32;
            while (s->emit >= 1.f && s->n < s->maxp) { s->emit -= 1.f; mp_pemit(o, s); }
        } else if (s->emit > 1) s->emit = 1;
        for (j = 0; j < s->n; ) {
            struct mp_ptc *q = &s->pt[j]; q->age += dt; if (q->age >= q->life) { s->pt[j] = s->pt[--s->n]; continue; }
            float t = q->age / q->life, g = q->g0 + (q->g1 - q->g0) * t, dr = q->d0 + (q->d1 - q->d0) * t; if (dr < 0) dr = 0;
            q->vy -= g * dt / mp.scale; q->dragmul *= expf(-dr * dt);
            float sp = (q->sp0 + (q->sp1 - q->sp0) * t) * q->dragmul, vy = q->vy * q->dragmul;
            for (int k = 0; k < 3; k++) q->p[k] += q->dir[k] * sp * dt; q->p[1] += vy * dt; j++;
        }
    }
}
static void mp_pdraw(u32 dev)
{
    if (!mp.have_vp || !g_mv.actors) return;
    static struct mp_v pv[4 * 200]; static u16 pi[6 * 200]; float f[3] = {mp.look[0] - mp.eye[0], mp.look[1] - mp.eye[1], mp.look[2] - mp.eye[2]}, fl = mv_len(f[0], f[1], f[2]);
    if (fl < 1e-5f) f[0] = 0, f[1] = 0, f[2] = 1, fl = 1; for (int k = 0; k < 3; k++) f[k] /= fl;
    float r[3] = {f[2], 0, -f[0]}, rl = mv_len(r[0], r[1], r[2]); if (rl < 1e-5f) r[0] = 1, r[1] = r[2] = 0, rl = 1; for (int k = 0; k < 3; k++) r[k] /= rl;
    float u[3] = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]}; float ul = mv_len(u[0], u[1], u[2]); if (ul > 1e-5f) for (int k = 0; k < 3; k++) u[k] /= ul;
    int i, j, n; M1Obj *o; MP_RS(14, 0);
    for (i = 0; i < g_mv.actors->nit; i++) {
        o = g_mv.actors->it[i]; if (o->kind != M1_PARTICLE || o->state != 1 || !o->data) continue; struct mp_psys *s = o->host; if (!s || !s->n || !s->activ) continue;
        if (!s->tp && s->tex[0]) { s->tp = mp_t(s->tex); }
        u32 x = s->tp ? mp_texture(dev, s->tp) : 0; mp_at(o->pos);
        for (j = 0, n = 0; j < s->n && n < 200; j++) {
            struct mp_ptc *q = &s->pt[j]; float t = q->age / q->life, sz = q->sz0 + (q->sz1 - q->sz0) * t; if (sz <= 0) continue;
            float hs = sz * mp.scale * .5f; if (hs < .001f) hs = .001f; if (hs > 20) hs = 20;
            int a = (int)lroundf(q->c0[3] + (q->c1[3] - q->c0[3]) * t); if (a <= 0) continue;
            int cr = (int)lroundf(q->c0[0] + (q->c1[0] - q->c0[0]) * t), cg = (int)lroundf(q->c0[1] + (q->c1[1] - q->c0[1]) * t), cb = (int)lroundf(q->c0[2] + (q->c1[2] - q->c0[2]) * t);
            u32 col = (u32)(a > 255 ? 255 : a) << 24 | (u32)(cr < 0 ? 0 : cr > 255 ? 255 : cr) << 16 | (u32)(cg < 0 ? 0 : cg > 255 ? 255 : cg) << 8 | (u32)(cb < 0 ? 0 : cb > 255 ? 255 : cb);
            float c[3] = {q->p[0] * mp.scale + mp.org[0], q->p[1] * mp.scale + mp.org[1], q->p[2] * mp.scale + mp.org[2]};
            float rx = r[0] * hs, ry = r[1] * hs, rz = r[2] * hs, ux = u[0] * hs, uy = u[1] * hs, uz = u[2] * hs; struct mp_v *v = pv + 4 * n;
            static const float O[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}; static const float U[4][2] = {{0, 1}, {1, 1}, {0, 0}, {1, 0}};
            for (int z = 0; z < 4; z++) { v[z].p[0] = c[0] + rx * O[z][0] + ux * O[z][1]; v[z].p[1] = c[1] + ry * O[z][0] + uy * O[z][1]; v[z].p[2] = c[2] + rz * O[z][0] + uz * O[z][1]; v[z].c = col; v[z].uv[0] = U[z][0]; v[z].uv[1] = U[z][1]; }
            n++;
        }
        if (!n) continue;
        for (j = 0; j < n; j++) { u16 b = (u16)(4 * j); pi[6 * j] = b; pi[6 * j + 1] = b + 1; pi[6 * j + 2] = b + 2; pi[6 * j + 3] = b + 1; pi[6 * j + 4] = b + 3; pi[6 * j + 5] = b + 2; }
        GFX3(dev, 65, 0, x); GFX4(dev, 67, 0, 1, x ? 4 : 3); GFX4(dev, 67, 0, 2, x ? 2 : 0); GFX4(dev, 67, 0, 4, x ? 4 : 3); GFX4(dev, 67, 0, 5, x ? 2 : 0);
        gfx_call(dev, 84, 9, 4, 0, (u32)(4 * n), (u32)(2 * n), GP(pi), 101, GP(pv), sizeof *pv);
    }
    MP_RS(14, 1);
}
static void mp_world(u32 dev)
{   /* the first game's figures, in this game's world picture and depth */
    static const float I[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; if (!mp.have_vp || !mp_begin(dev)) return; int i, k, pass; GFX2(dev, 87, 0); GFX2(dev, 89, 0x142); GFX3(dev, 44, 256, GP(I)); GFX3(dev, 44, 2, GP(I)); GFX3(dev, 44, 3, GP(mp.vp)); MP_RS(7, 1); MP_RS(14, 1); MP_RS(23, 4); mp_shades = 0;
    for (i = 0; i < g_mv.actors->nit; i++) {
        M1Obj *o = g_mv.actors->it[i]; if (o->kind != M1_ACTOR) continue; if (mp.nar < 2 && mp_trace() > 0 && o->state >= 2 && !o->proto && o->stale == 0 && mv_num(o->p[11]) <= 0 && mv_num(o->p[12]) > 0 && mp_vis(o)->look && mp_vis(o)->look->m && !o->host2) { o->host2 = 1; fprintf(stderr, "mad1play %.1f hidden now: %s (%s)\n", g_mv.now * .001f, o->name, mp_vis(o)->look->m->name); }
        if (mp_trace() > 0 && !o->proto && (!strcmp(o->name, "Marty Actor") || !strcmp(o->name, "Alex Actor") || (mp_vis(o)->look && mp_vis(o)->look->m && !strcmp(mp_vis(o)->look->m->name, "marty.dff")))) { static double t[512]; int z = i & 511; if (mad2_game_clock > t[z] + 3) { t[z] = mad2_game_clock; struct mp_vis *v = mp_vis(o); fprintf(stderr, "mad1play %.1f figure %s: state %d, stale %d, see %.0f %.0f, model %s, animation %d, at %.0f %.0f %.0f, colour %d\n", g_mv.now * .001f, o->name, o->state, o->stale, mv_num(o->p[11]), mv_num(o->p[12]), v->look ? v->look->m ? v->look->m->name : "without file" : "none", v->anim, o->pos[0], o->pos[1], o->pos[2], o->p[55].c[3]); } }
        if ((o->state >= 2 && (o->proto || !(o->stale == 0 && mv_num(o->p[11]) > 0))) || mp_gone(o)) continue; struct mp_vis *v = mp_vis(o); if (!v->look || !v->look->m) continue;
        float W[12]; mp_matrix(o, W, 0); if ((o == mp.own && !mp_figure()) || (mp_our[0].comb && o == mp_our[0].o)) continue; for (k = 1; k < 1 + MP_FIG && !(mp_our[k].comb && mp_our[k].o == o); k++); if (k < 1 + MP_FIG) continue;          /* this game's own figure is there instead */
        float w = W[9] * mp.vp[3] + W[10] * mp.vp[7] + W[11] * mp.vp[11] + mp.vp[15]; if (w < -8 || w > 400) continue;
        if (!v->look->m->vb) mp_pack(v->look->m); float R = 0; for (k = 0; k < 3; k++) { float q = sqrtf(W[3 * k] * W[3 * k] + W[3 * k + 1] * W[3 * k + 1] + W[3 * k + 2] * W[3 * k + 2]); if (q > R) R = q; } R = R * v->look->m->reach * 1.8f + .5f;          /* another pose may reach further than those drawn so far */
        for (k = 0; k < 4; k++) { float q[4]; for (int z = 0; z < 4; z++) q[z] = mp.vp[4 * z + 3] + (k & 1 ? -1.f : 1.f) * mp.vp[4 * z + (k >> 1)]; if (W[9] * q[0] + W[10] * q[1] + W[11] * q[2] + q[3] < -R * sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2])) break; } if (k < 4 && v->look->m->drawn) continue;          /* beside the picture */
        if (mp_trace() > 1 && mp_shown(g_mv.now)) fprintf(stderr, "mad1play  %.1f drawn %s (%s) at %.0f %.0f %.0f, %.0f in front, reach %.0f, animation %d %s at %.2f, joints %d of %d\n", g_mv.now / 1000., o->name, v->look->m->name, o->pos[0], o->pos[1], o->pos[2], w / mp.scale, R / mp.scale, v->anim, v->anim >= 0 ? v->look->a[v->anim]->name : "-", v->t, v->anim >= 0 ? v->look->a[v->anim]->nj : 0, v->look->m->nb);
        mp_skin(v, W, o->p[55].c, o->p[55].c[3] / 255.f, 1); for (pass = 0; pass < 2; pass++) mp_parts(dev, v->look->m, pass); mp_shade(dev, o, v, v->look->m, W + 9, w);
    }
    for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind == M1_ACTOR && o->state < 2 && mv_num(o->p[46]) && !mp_gone(o)) mp_cone(dev, o); }
    mp_pdraw(dev);
    GFX1(mp.blk, 5);
}
/* ---- pictures and letters: 640 x 480, hung on each other ---- */
static float mp_k, mp_dx, mp_W;
static const char *mp_words(M1Obj *o, const struct mp_fnt *f, char *b, size_t n)
{
    int l, ty = (int)mv_u32(mv_set(o->data, o->ndata, "SpriteObject", 1, 0, &l)); if (ty == 1) { snprintf(b, n, "%d", (int)mv_num(o->p[1])); return b; } int i = (int)mv_num(o->p[1]); if (i < 0 || i >= mp.ntxt) return "";
    const char *t = mp.txt[i]; if (!strncmp(t, "Not a", 5) && strstr(o->name, "pick_action")) t = "Pick Option"; if (mp_page && (l = mp_songof(o->name))) return mp_song[l - 1].title; const u8 *q = mv_set(o->data, o->ndata, "SpriteObject", 0x1a, 0, &l); float d = q && mv_u32(q) ? mv_f32(mv_set(o->data, o->ndata, "SpriteObject", 13, 0, &l)) : 0, w = 0; if (d <= 0) return t;
    size_t c = 0, sp = 0; for (; *t && c + 2 < n; t++) {          /* lines no longer than its box */
        b[c] = *t; if (*t == '\n') w = 0, sp = 0; else { int g = f->map[(u8)*t]; if (*t == ' ') sp = c; if (g < f->n) w += f->g[5 * g + 4] * f->h; if (w > d && sp) { b[sp] = '\n'; w = 0; for (size_t k = sp + 1; k <= c; k++) { g = f->map[(u8)b[k]]; if (g < f->n) w += f->g[5 * g + 4] * f->h; } sp = 0; } } c++;
    } b[c] = 0; return b;
}
static float mp_line(const struct mp_fnt *f, const char *s, float *h) { float w = 0, m = 0; *h = f->h; for (; *s; s++) { if (*s == '\n') { *h += f->h; w = 0; continue; } int g = f->map[(u8)*s]; if (g < f->n) w += f->g[5 * g + 4] * f->h; if (w > m) m = w; } return m; }
static void mp_anchor(const struct mp_vis *v, int k, float *x, float *y) { static const float X[9] = {0, -1, -.5f, 0, -1, -.5f, 0, -1, -.5f}, Y[9] = {0, 0, 0, -1, -1, -1, -.5f, -.5f, -.5f}; if (k < 0 || k > 8) k = 0; *x = X[k] * v->w; *y = Y[k] * v->h; }
static struct mp_vis *mp_place(M1Obj *o, int depth)
{
    struct mp_vis *v = mp_vis(o), *u; const u8 *q; int l, ty; if (v->stat == (int)g_mv.now) return v; v->stat = (int)g_mv.now; if (!o->data) return v;
    if (!v->upo && (q = mv_set(o->data, o->ndata, "SpriteObject", 0x15, 0, &l)) && *q) v->upo = mv_get(M1_SPRITE, (const char *)q); if (!v->upo) v->upo = o;
    ty = (int)mv_u32(mv_set(o->data, o->ndata, "SpriteObject", 1, 0, &l)); int fl = (q = mv_set(o->data, o->ndata, "SpriteObject", 0x16, 0, &l)) ? (int)mv_u32(q) : 0, an = (q = mv_set(o->data, o->ndata, "SpriteObject", 0x17, 0, &l)) ? (int)mv_u32(q) : 0;
    float x = o->p[2].xy[0], y = o->p[2].xy[1], sx = 1, sy = 1, ox = 0, oy = 0, ro = 0; v->al = 1; memcpy(v->col, o->p[5].c, 3); v->prio = (int)mv_num(o->p[9]); if (v->prio > 127) v->prio -= 254; v->vis = mv_num(o->p[7]) != 0;
    u = v->upo != o && depth < 6 ? mp_place(v->upo, depth + 1) : NULL;
    if (u) {
        if (fl & 32) v->prio += u->prio; if (fl & 4) memcpy(v->col, u->col, 3); if (v->vis && (fl & 8)) v->vis = u->vis;
        if (fl & 1) { float ax, ay, bx, by; ox = u->x; oy = u->y; mp_anchor(u, (int)mv_num(v->upo->p[6]), &ax, &ay); mp_anchor(u, an, &bx, &by); x = x * (fl & 2 ? u->sx : 1) + ax - bx; y = y * (fl & 2 ? u->sy : 1) + ay - by; }
        if (fl & 16) ro = u->rot; if (fl & 2) sx = u->sx, sy = u->sy; if (fl & 64) v->al = u->al;
    }
    float r = -ro * .01745329f, c = cosf(r), s = sinf(r); v->x = ox + x * c - y * s; v->y = oy + x * s + y * c; v->sx = sx * o->p[3].xy[0] / 100; v->sy = sy * o->p[3].xy[1] / 100; v->rot = ro + mv_num(o->p[4]); v->al *= o->p[5].c[3] / 255.f;
    float w = 32, h = 32; if (ty == 0) { struct mp_tex *t = (q = mv_set(o->data, o->ndata, "SpriteObject", 2, 0, &l)) ? mp_t((const char *)q) : NULL; if (t) w = t->w, h = t->h; if (mv_u32(mv_set(o->data, o->ndata, "SpriteObject", 12, 0, &l)) == 0 && mv_f32(mv_set(o->data, o->ndata, "SpriteObject", 13, 0, &l)) > 0) { w = mv_f32(mv_set(o->data, o->ndata, "SpriteObject", 13, 0, &l)); h = mv_f32(mv_set(o->data, o->ndata, "SpriteObject", 14, 0, &l)); } }          /* 12 = 0: a size of its own */
    else if (ty == 3) { if (v->look && v->look->m) { struct mp_mdl *m = v->look->m; if (!m->seen) { m->seen = 1; for (int i = 0; i < m->np; i++) for (int k = 0; k < 3; k++) { if (m->p[i].p[k] < m->lo[k]) m->lo[k] = m->p[i].p[k]; if (m->p[i].p[k] > m->hi[k]) m->hi[k] = m->p[i].p[k]; } } w = m->hi[0] - m->lo[0]; h = m->hi[1] - m->lo[1]; } }
    else if ((q = mv_set(o->data, o->ndata, "SpriteObject", 3, 0, &l))) { struct mp_fnt *f = mp_f((const char *)q); char b[1200]; if (f) w = mp_line(f, mp_words(o, f, b, sizeof b), &h); }
    v->w = fabsf(w * v->sx); v->h = fabsf(h * v->sy); if (ty == 3) v->w = 0, v->h = 0; return v;
}
static void mp_quad(u32 dev, const struct mp_vis *v, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, u32 col)
{
    float r = -v->rot * .01745329f, c = cosf(r), s = sinf(r), X[4] = {x0, x1, x0, x1}, Y[4] = {y0, y0, y1, y1}, U[4] = {u0, u1, u0, u1}, V[4] = {v0, v0, v1, v1}; struct mp_v2 q[4]; for (int i = 0; i < 4; i++) { q[i].p[0] = (v->x + X[i] * c - Y[i] * s) * mp_k + mp_dx - .5f; q[i].p[1] = (v->y + X[i] * s + Y[i] * c) * mp_k - .5f; q[i].p[2] = 0; q[i].p[3] = 1; q[i].c = col; q[i].uv[0] = U[i]; q[i].uv[1] = V[i]; } GFX5(dev, 83, 5, 2, GP(q), sizeof *q);
}
static int mp_byprio(const void *a, const void *b) { const M1Obj *x = *(M1Obj *const *)a, *y = *(M1Obj *const *)b; int d = ((struct mp_vis *)y->host)->prio - ((struct mp_vis *)x->host)->prio; return d ? d : x->id - y->id; }
/* a line with a button at the lower right: * = B, @ = X */
static void mp_hint(u32 dev, const char *say)
{
    struct mp_fnt *f = mp_f("tsa16"); struct mp_tex *t = f ? mp_t(f->tex) : NULL; if (t) {
        struct mp_vis pv = {0}; const char *c = say; float k = *say == '@' ? .8f : .55f, x = 0, g; for (; *c; c++) { int q = f->map[(u8)*c]; if (q < f->n) x += f->g[5 * q + 4] * f->h * k; } pv.x = 640 + mp_dx / mp_k * .92f - x - 14; pv.y = 480 - f->h * k - 12; x = 0;
        GFX2(dev, 87, 0); GFX2(dev, 89, 0x144); MP_RS(7, 0); MP_RS(14, 0); GFX4(dev, 67, 0, 1, 5); GFX4(dev, 67, 0, 2, 2); GFX4(dev, 67, 0, 4, 4); GFX4(dev, 67, 0, 5, 2);
        for (c = say; *c; c++, x += g) { int q = f->map[(u8)*c]; g = 0; if (q >= f->n) continue; const float *G = f->g + 5 * q; g = G[4] * f->h * k; int btn = *c == '*' ? 1 : *c == '@' ? 2 : 0, own = btn && mad2_icons_button(btn, NULL) >= 0; GFX3(dev, 65, 0, mp_texture(dev, own ? &mp_btn[btn] : t)); if (own) mp_quad(dev, &pv, x, (f->h * k - g) / 2, x + g, (f->h * k + g) / 2, 0, 0, 1, 1, 0xffffffffu); else mp_quad(dev, &pv, x, 0, x + g, f->h * k, G[0], G[1], G[2], G[3], 0xc0ffffffu); }
    }
}
static void mp_hudin(u32 dev, u32 w, u32 h);
static void mad2_mp_hud(u32 dev, u32 w, u32 h) { mp_lock(); mp_hudin(dev, w, h); mp_unlock(); }
static void mp_hudin(u32 dev, u32 w, u32 h)
{
    static M1Obj *l[2000]; int n = 0, i, z; mad2_no2d = mp.on && mp.run > 0 && mad2_ml.on && !mad2_paused();          /* this game's torches and counters mean nothing here */
    if (mp.on && mp.nar > 1 && mad2_ml.on && mp.run >= 0 && (!mp.run || g_mv.now < 100) && h >= 64 && mp_begin(dev)) {      /* nothing to see until the scripts have begun (the level's own start would show for a second); not for longer than 8 s */
        static double t0; static u32 lv; struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); double n0 = t.tv_sec + t.tv_nsec / 1e9; if (lv != mp.serial) { lv = mp.serial; t0 = n0; }
        if (n0 < t0 + 8) { struct mp_v2 q[4]; memset(q, 0, sizeof q); for (int k = 0; k < 4; k++) { q[k].p[0] = (k & 1 ? w : 0) - .5f; q[k].p[1] = (k & 2 ? h : 0) - .5f; q[k].p[3] = 1; q[k].c = 0xff000000u; }
            u32 vp[6] = {0, 0, w, h, 0, 0x3f800000u}; GFX2(dev, 47, GP(vp)); GFX2(dev, 87, 0); GFX2(dev, 89, 0x44); GFX3(dev, 65, 0, 0); MP_RS(7, 0); MP_RS(14, 0); GFX5(dev, 83, 5, 2, GP(q), sizeof *q); }
        GFX1(mp.blk, 5); return;
    }
    if (!mp.on || !mp.run || !mad2_ml.on || mad2_paused() || h < 64 || !mp_begin(dev)) return; M1Obj *set = mv_global(M1_SET, "active"); u32 vp[6] = {0, 0, w, h, 0, 0x3f800000u}; GFX2(dev, 47, GP(vp));
    mp_k = h / 480.f; mp_W = 640 * mp_k; mp_dx = (w - mp_W) / 2;
    for (i = 0; i < set->nit && n < 2000; i++) { M1Obj *o = set->it[i]; struct mp_vis *v; if (!o->data || !(v = mp_place(o, 0))->vis || v->al <= 0) continue; l[n++] = o; } qsort(l, n, sizeof *l, mp_byprio);
    { static int once; if (mp_trace() > 1 && g_mv.now > (getenv("MAD2_MP_LIST") ? atof(getenv("MAD2_MP_LIST")) * 1000 : 3000) && !once++) for (i = 0; i < n; i++) { struct mp_vis *v = l[i]->host; fprintf(stderr, "mad1play: %d %s at %.0f %.0f size %.0f %.0f scale %.2f %.2f prio %d al %.2f\n", (int)mv_u32(mv_set(l[i]->data, l[i]->ndata, "SpriteObject", 1, 0, &z)), l[i]->name, v->x, v->y, v->w, v->h, v->sx, v->sy, v->prio, v->al); } }
    for (i = 0; i < n; i++) {
        M1Obj *o = l[i]; struct mp_vis *v = o->host; const u8 *q;
        {   /* what the scripts park beside a 4:3 picture (the head at -90, the balloon counter at 700) goes beside this one; whatever hangs on it goes along */
            const struct mp_vis *t = v; for (int g = 0; t->up && g < 8; g++) t = t->up;
            float d = t->x < 0 ? -t->x : t->x > 640 ? 640 - t->x : 0, D = (w - mp_W) / 2, f = d / 48; if (D > 0) mp_dx = D - D * (f > 1 ? 1 : f < -1 ? -1 : f); } int ty = (int)mv_u32(mv_set(o->data, o->ndata, "SpriteObject", 1, 0, &z)); u32 col = (u32)(v->al * 255 + .5f) << 24 | (u32)v->col[0] << 16 | (u32)v->col[1] << 8 | v->col[2]; float ax, ay; mp_anchor(v, (int)mv_num(o->p[6]), &ax, &ay);
        if (ty == 3) {
            if (!v->look || !v->look->m) continue; GFX2(dev, 87, 0); GFX2(dev, 89, 0x142); static const float I[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; float P[16] = {2.f / w, 0, 0, 0, 0, -2.f / h, 0, 0, 0, 0, 1.f / 8000, 0, -1, 1, .5f, 1}; GFX3(dev, 44, 256, GP(I)); GFX3(dev, 44, 2, GP(I)); GFX3(dev, 44, 3, GP(P));
            float R[3] = {o->roll * .01745329f, o->tilt * .01745329f, o->face * .01745329f}, W[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, T[12];
            { float a = R[2], X[12] = {cosf(a), 0, -sinf(a), 0, 1, 0, sinf(a), 0, cosf(a), 0, 0, 0}; memcpy(W, X, 48); a = R[1]; float Y[12] = {1, 0, 0, 0, cosf(a), sinf(a), 0, -sinf(a), cosf(a), 0, 0, 0}; memcpy(T, W, 48); mp_mul(W, T, Y); a = R[0] + v->rot * .01745329f; float Z[12] = {cosf(a), sinf(a), 0, -sinf(a), cosf(a), 0, 0, 0, 1, 0, 0, 0}; memcpy(T, W, 48); mp_mul(W, T, Z); }
            for (int r = 0; r < 3; r++) { W[3 * r] *= v->sx * mp_k; W[3 * r + 1] *= -v->sy * mp_k; W[3 * r + 2] *= fabsf(v->sx) * mp_k; } W[9] = v->x * mp_k + mp_dx; W[10] = v->y * mp_k; W[11] = 0;
            mp_skin(v, W, v->col, v->al, v->look->a[0] != NULL); gfx_call(dev, 43, 7, 0, 0, 2, 0, 0x3f800000u, 0, 0, 0); MP_RS(7, 1); MP_RS(14, 1); MP_RS(23, 4); for (int p = 0; p < 2; p++) mp_parts(dev, v->look->m, p); MP_RS(7, 0); MP_RS(14, 0); continue;
        }
        GFX2(dev, 87, 0); GFX2(dev, 89, 0x144); MP_RS(7, 0); MP_RS(14, 0); GFX4(dev, 67, 0, 1, 5); GFX4(dev, 67, 0, 2, 2); GFX4(dev, 67, 0, 4, 4); GFX4(dev, 67, 0, 5, 2);
        if (ty == 0) { struct mp_tex *t = (q = mv_set(o->data, o->ndata, "SpriteObject", 2, 0, &z)) ? mp_t((const char *)q) : NULL; if (!t) continue; GFX3(dev, 65, 0, mp_texture(dev, t)); float u0 = v->sx < 0, v0 = v->sy < 0; { float x0 = ax, x1 = ax + v->w; if (v->rot == 0 && v->x + x0 <= 0 && v->x + x1 >= 640) x0 -= mp_dx / mp_k, x1 += mp_dx / mp_k;          /* what covers the whole old screen covers a wide one too */ mp_quad(dev, v, x0, ay, x1, ay + v->h, u0, v0, 1 - u0, 1 - v0, col); } }
        else if ((q = mv_set(o->data, o->ndata, "SpriteObject", 3, 0, &z))) {
            struct mp_fnt *f = mp_f((const char *)q); struct mp_tex *t = f ? mp_t(f->tex) : NULL; char b[1200]; if (!t) continue; GFX3(dev, 65, 0, mp_texture(dev, t)); const char *s = mp_words(o, f, b, sizeof b), *e; float y = ay, hh; int an = (int)mv_num(o->p[6]);
            for (; *s; s = *e ? e + 1 : e) { char line[300]; e = s + strcspn(s, "\n"); snprintf(line, sizeof line, "%.*s", (int)(e - s), s); float lw = mp_line(f, line, &hh) * v->sx, x = an % 3 == 0 ? 0 : an % 3 == 1 ? -lw : -lw / 2; if (an > 5) x = an == 6 ? 0 : an == 7 ? -lw : -lw / 2; for (const char *c = line; *c; c++) { int g = f->map[(u8)*c]; if (g >= f->n) continue; const float *G = f->g + 5 * g; float gw = G[4] * f->h * v->sx; static const char B4[] = "&*@^"; const char *bn = strchr(B4, *c); if (bn && strcasecmp(f->tex, "fbigtxt") && mad2_icons_button(0, NULL) >= 0) { float hs = f->h * v->sy, m = (fabsf(gw) < fabsf(hs) ? fabsf(gw) : fabsf(hs)) * .5f, cx = x + gw / 2, cy = y + hs / 2; GFX3(dev, 65, 0, mp_texture(dev, &mp_btn[bn - B4])); mp_quad(dev, v, cx - m, cy - m, cx + m, cy + m, 0, 0, 1, 1, col); GFX3(dev, 65, 0, mp_texture(dev, t)); x += gw; continue; } mp_quad(dev, v, x, y, x + gw, y + f->h * v->sy, G[0], G[1], G[2], G[3], col); x += gw; } y += f->h * v->sy; }
        }
    }
    mp_dx = (w - mp_W) / 2;
    if (mp_scene) {                /* the bars: the original shows 800 x 420 of its picture; as much as this screen's shape leaves of that */
        float bar = (h - w / 1.905f) / 2; GFX2(dev, 87, 0); GFX2(dev, 89, 0x44); GFX3(dev, 65, 0, 0);
        if (bar >= 1) for (int b = 0; b < 2; b++) { struct mp_v2 q[4]; memset(q, 0, sizeof q); for (int k = 0; k < 4; k++) { q[k].p[0] = (k & 1 ? w : 0) - .5f; q[k].p[1] = (b ? (k & 2 ? h : h - bar) : (k & 2 ? bar : 0)) - .5f; q[k].p[3] = 1; q[k].c = 0xff000000u; } GFX5(dev, 83, 5, 2, GP(q), sizeof *q); }
    }
    { int type; float b = mp_black(&type); static double since; static float was; if (b < 1 || was < 1 || g_mv.mode[g_mv.level] < 2 || g_mv.now < since) since = g_mv.now; was = b; if (g_mv.now > since + 6000) b = 0;          /* (black for 6 seconds in the middle of play: something went by here) */
      if (b > 0 && type) { GFX2(dev, 87, 0); GFX2(dev, 89, 0x44); GFX3(dev, 65, 0, 0); MP_RS(7, 0); MP_RS(14, 0); MP_RS(27, 1); MP_RS(19, 5); MP_RS(20, 6); GFX4(dev, 67, 0, 1, 2); GFX4(dev, 67, 0, 2, 0); GFX4(dev, 67, 0, 4, 2); GFX4(dev, 67, 0, 5, 0);
        struct mp_v2 q[130]; memset(q, 0, sizeof q); float R = sqrtf((float)w * w + (float)h * h) / 2 + 2; u32 col = type == 1 ? (u32)(b * 255 + .5f) << 24 : 0xff000000u;
        if (type == 1) { for (int k = 0; k < 4; k++) { q[k].p[0] = (k & 1 ? w : 0) - .5f; q[k].p[1] = (k & 2 ? h : 0) - .5f; q[k].p[3] = 1; q[k].c = col; } GFX5(dev, 83, 5, 2, GP(q), sizeof *q); }
        else { for (int k = 0; k < 130; k++) { float a = (k >> 1) * 6.2831853f / 64, r = k & 1 ? 2 * R : (1 - b) * R; q[k].p[0] = w * .5f + sinf(a) * r; q[k].p[1] = h * .5f - cosf(a) * r; q[k].p[3] = 1; q[k].c = col; } MP_RS(22, 1); GFX5(dev, 83, 5, 128, GP(q), sizeof *q); } } }
    if (mp_scene && !mp_ff) mp_hint(dev, "* Skip"); else if (mp_songmenu()) mp_hint(dev, mp_page ? "@ Madagascar Songs" : "@ Madagascar 2 Songs");
    GFX1(mp.blk, 5);
}
/* ---- every call of the game to the device comes by here ---- */
static void mad2_sr_world(u32 dev);          /* native_mad1riders.h */
static void mad2_mp_hook(int kind, unsigned slot, u32 self, u32 *args)
{
    if ((!mp.on && sr_n <= 0) || kind != 1) return; if (slot == 16) { mp_lock(); mp_drop(); mp_unlock(); return; } if (!mp.run && sr_n <= 0) return;
    if (slot == 94 && args[1] == 0 && args[3] >= 4 && args[2] > 0x10000) { float m[4][4]; memcpy(m, (const void *)G2H(args[2]), 64); if (mad2_mirror_is_vp(m)) { memcpy(mp.vp, m, 64); mp.have_vp = 1; } }
    if (slot >= 81 && slot <= 84 && mad2_mirror_effective_persp()) mp.persp++;
    if (slot == 43 && args[3] == 2 && mp.persp) { mp.persp = 0; if (++mp.clears == mp.clears_was) { mp_lock(); if (sr_n > 0) mad2_sr_world(self); else mp_world(self); mp_unlock(); } }
    if (slot == 17) { mp.clears_was = mp.clears; mp.clears = mp.persp = 0; mp.have_vp = 0; }
}
/* ---- a level begins, a picture goes by ---- */
static u8 *mp_read(const char *dir, const char *n, u32 *len) { char b[1300]; snprintf(b, sizeof b, "%s/%s", dir, n); FILE *f = fopen(b, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); u8 *d = l > 8 && l < (200 << 20) ? malloc((size_t)l) : NULL; if (d && fread(d, 1, (size_t)l, f) != (size_t)l) { free(d); d = NULL; } fclose(f); *len = (u32)l; return d; }
static u8 *mp_file[3];
static struct { float at[3], still[3]; double t, fall; int on; } mp_safe;          /* mp_lost() */
static void mp_free(void)
{   /* what the level before had: its files (42 MB for Lemur Rave), unpacked sounds, pictures of the graphics card, sorted points. Nothing of it runs any more: a new level is being opened */
    int i, k; pthread_mutex_lock(&sb_mu); for (i = 0; i < mp.ns; i++) if (mp.s[i].pcm) { for (k = 0; k < 12; k++) if (sb_v[k].d == mp.s[i].pcm) sb_v[k].d = NULL; free(mp.s[i].pcm); } pthread_mutex_unlock(&sb_mu);
    for (i = 0; i < mp.nt; i++) if (mp.t[i].tex) GFX1(mp.t[i].tex, 2);
    for (i = 0; i < 4096; i++) for (M1Obj *o = g_mv.hash[i]; o; o = o->next) if (o->kind == M1_PARTICLE && o->host) { mp_psys_free(o->host); o->host = NULL; }
    for (i = 0; i < mp.nm; i++) { free(mp.m[i].vb); free(mp.m[i].vn); free(mp.m[i].own[0]); free(mp.m[i].own[1]); }
    for (i = 0; i < 3; i++) { free(mp_file[i]); mp_file[i] = NULL; }
}
#include "native_mad1solid.h"
/* A script that makes its player's box flat (Marty crawls or slides: a third of the height) makes the body of this game flat as well: it is a capsule (hkpCapsuleShape: radius +0x10, ends +0x20 and +0x30) moved up by
 * its middle (hkpConvexTransformShape: radius +0x10, capsule +0x18, place +0x50), 1.65 m high, 0.56 m then. It gets up again where there is room above. Without this no vine or grate could be passed. */
static void mp_crouch(M1Obj *o)
{
    static u32 at; static float keep[3]; static int low; u32 who, b, h, ph, s, c; const float R = .27f, H = .01f; if (!o || !o->home || !mp_body(&who, &b, &h, &ph)) return;
    s = rd32(ph + 0x10); if (s < 0x80000000u || s >= g_heap_top || rd32(s) != 0x5a2fe344u || (c = rd32(s + 0x18)) < 0x80000000u || c >= g_heap_top || rd32(c) != 0x5a2fe6c4u) return;
    float *S = (float *)(xrc_mem + s), *C = (float *)(xrc_mem + c); if (at != s) { at = s; low = 0; } if (low && C[4] != R) low = 0;          /* a new body in the same place */
    int want = mv_num(o->p[38]) < .7f * mv_num(o->home->p[38]); if (want == low) return;
    if (want) { keep[0] = C[4]; keep[1] = C[9]; keep[2] = S[21]; } else { float a[3], e[3]; memcpy(a, xrc_mem + ph + 0xd0, 12); memcpy(e, a, 12); a[1] += .3f; e[1] += keep[2] + keep[1] + keep[0]; if (m1_ray(a, e, NULL) < 1) return; }
    float bottom = keep[2] - keep[1] - keep[0], r = want ? R : keep[0], l = want ? H : keep[1]; C[4] = S[4] = r; C[9] = l; C[13] = -l; C[11] = C[15] = r; S[21] = bottom + l + r; low = want;
    if (mp_trace()) fprintf(stderr, "mad1play %8.3f [picture %u] the body is %.2f m high\n", g_mv.now * .001f, mad2_native_presents, 2 * (l + r));
}
static void mp_open(const char *dir, const float *v, int n)
{   /* v = the lines "V" of the area file: shift, scale, box in the first game's units */
    mad2_m1_pads = 0; memset(mp_song, 0, sizeof mp_song); mp_free(); memset(&mp, 0, sizeof mp); mad2_mp_fov = 0; if (n < 1 || !(v[3] > 0)) return; memcpy(mp.area, v, n * sizeof mp.area[0]); mp.nar = n; memcpy(mp.org, v, 12); mp.scale = v[3]; mad2_sb_level = 1; snprintf(mp.dir, sizeof mp.dir, "%s", dir); mp.on = 1; { static u32 no; mp.serial = ++no; } { char b[1200]; snprintf(b, sizeof b, "%s/Waterhole.area", dir); mp_solid_open(b); }
}
static void mp_start(void)
{
    u8 *k, *g, *t; u32 n, m, ng; mp.run = -1; mp_file[0] = k = mp_read(mp.dir, "Waterhole.kit", &n); mp_file[1] = t = mp_read(mp.dir, "Waterhole.stream", &m); mp_file[2] = g = mp_read(mp.dir, "global.stream", &ng); if (!k || !t || !mp_kit(k, n)) { fprintf(stderr, "mad1play: no kit in %s\n", mp.dir); return; }
    memset(&mp_safe, 0, sizeof mp_safe); mp_sw = 0; mp_swno = 0; mp_ff = 0; mp_scene = 0; if (mp.nar > 1) mp_switch(-1);
    memset(&g_mv, 0, sizeof g_mv); g_mvnf = 0; g_mv.trace = mp_trace(); mp.stream = t; mp.kit = k; if (g) { mv_load(g, (int)ng, 0); if (mp_live.pending) mp_live_apply(); else mp_save_load(); } mp_live.pending = 0;
    if (mp_story_save()) {
        int cur = mp_level_no(); M1Obj *cl = mv_global(M1_VAR, "Current Level"), *fu = mv_global(M1_VAR, "furthest_level_unlocked");
        cl->base = M1_VAR; cl->val = mv_int(cur);
        fu->base = M1_VAR; if ((int)mv_num(fu->val) < cur) fu->val = mv_int(cur);          /* a level chosen directly in the launcher counts as reached */
        if (mp_trace()) fprintf(stderr, "mad1save: story level %s is Current Level %d\n", mp_story_key(), cur);
    }
    g_mv.nfile = (int)m; if (!mv_load(t, (int)m, 1)) return; { int page = mp_page; mp_page = 0; mp_songpage(page); }
    for (int i = 1; i < 4; i++) { char b[40]; snprintf(b, sizeof b, "player_has_rave_song_%d?", i); M1Obj *o = mv_get(M1_VAR, b); if (o) o->val = mv_int(1); }          /* the first game's shop sold these three songs; there is none here */
    { M1Obj *o = mv_get(M1_VAR, "player_has_rave_2_players?"); if (o) o->val = mv_int(1); }
    mp.run = 1; mad2_m1_pads = 1; mp.last = mad2_game_clock; mp.was = 0xffff; mp_nkey = 0; mp_keys(getenv("MAD2_MP_KEYS"), 1); mp_keys(getenv("MAD2_MP_KEYS2"), 2); for (const char *e = getenv("MAD2_MP_VARS"); e && *e; ) { char n[64]; float f; int c = 0; if (sscanf(e, "%63[^=]=%f%n", n, &f, &c) != 2) break; if (e[c] == '@') { e += c + strcspn(e + c, ";"); if (*e) e++; continue; } M1Obj *o = mv_get(M1_VAR, n); if (o) o->val = mv_flt(f); else fprintf(stderr, "mad1play: no variable <%s>\n", n); e += c; if (*e == ';') e++; }          /* test: "TG_Door_Open=1;..." */
    srand((unsigned)time(NULL)); mp_prng = 0x9e3779b9u ^ (mp.serial * 2654435761u) ^ (u32)time(NULL); fprintf(stderr, "mad1play: %d scripts, %d models, %d animations, %d pictures, %d sounds, %d texts\n", g_mv.nscripts, mp.nm, mp.na, mp.nt, mp.ns, mp.ntxt);
}
static void mp_dress(M1Obj *o, float dt, int mine)
{   /* the body of this game's own character stands for the figure o of the scripts: sb_hide = its skeleton. mine: the player moves it, and standing, three paces, jump and fall (0 to 5) stay its own; else every pose is the scripts' */
    struct mp_vis *v = mp_vis(o); const char *c = mp_char(); size_t l = strlen(c); if (!sb_hide || !mp_ours() || !v->look || !v->look->m || o->p[55].c[3] < 128 || (!mine && (strncmp(o->name, c, l) || strcmp(o->name + l, " Actor")))) return;
    if (!(mp_our[0].r = mp_rig(c)) || !mp_neutral(v, mp_our[0].r)) return; if (mp_our[0].o != o) mp_our[0].w = 0; mp_our[0].o = o; mp_our[0].comb = sb_hide; sb_hide = 0; mp_our[0].w += mine && v->anim < 6 ? -dt / .15f : dt / .1f; if (mp_our[0].w < 0) mp_our[0].w = 0; if (mp_our[0].w > 1) mp_our[0].w = 1;
}
/* The friends in scenes, and those who stand about while another one is played: this game has eight doubles of its own (two per animal, figures 0 to 7 of the area file; storyFriends in launcher/shuffle.go).
 * Whoever of them is in the picture gets a double of their kind, posed like the player's body (mp_carry_over). */
static void mp_unfriend(M1Obj *o) { for (int k = 1; k < 1 + MP_FIG; k++) if (mp_our[k].o == o) mp_our[k].o = NULL, mp_our[k].comb = 0; }
static float mp_near(M1Obj *o, const struct m1rig **r, struct mp_vis **v)
{   /* how far in front of the camera a friend of the first game is drawn (doubled when beside the picture), -1 = is none or not to be seen */
    static const struct { const char *model, *who; } K[] = {{"alex.dff", "Alex"}, {"alex_no_claws.dff", "Alex"}, {"alex_pounce_01.dff", "Alex"}, {"marty.dff", "Marty"}, {"gloria.dff", "Gloria"}, {"melman.dff", "Melman"}}; size_t i; float W[12], w;
    if (o->kind != M1_ACTOR || (o->state >= 2 && (o->proto || !(o->stale == 0 && mv_num(o->p[11]) > 0))) || mp_gone(o) || o == mp.own || (mp_our[0].comb && o == mp_our[0].o) || o->p[55].c[3] < 128) return -1; *v = mp_vis(o); if (!(*v)->look || !(*v)->look->m) return -1;
    for (i = 0; i < sizeof K / sizeof *K && strcasecmp((*v)->look->m->name, K[i].model); i++); if (i == sizeof K / sizeof *K || !(*r = mp_rig(K[i].who)) || !mp_neutral(*v, *r)) return -1;
    mp_matrix(o, W, 0); w = W[9] * mp.vp[3] + W[10] * mp.vp[7] + W[11] * mp.vp[11] + mp.vp[15]; if (w < -8) w = 400 - w; else { float x = W[9] * mp.vp[0] + W[10] * mp.vp[4] + W[11] * mp.vp[8] + mp.vp[12]; if (fabsf(x) > w * 1.3f + 3) w = w * 2 + 10; else if (w < 0) w = 0; } return w;
}
static void mp_friends(void)
{
    static const char *const D[4] = {"Alex", "Marty", "Gloria", "Melman"}; static u32 serial; static double next; double now = mad2_game_clock; int k, i; if (!mp_ours() || !mad2_sb.nk || !mp.have_vp) return;
    if (serial != mp.serial) { serial = mp.serial; next = 0; } for (i = k = 0; k < MP_FIG && k < mad2_sb.nk; k++) i += !mad2_sb.at[k]; if (i && mad2_sb.tries < 16 && now >= next) { next = now + 1; mad2_sb.tries++; mad2_sb_find(); }
    int slots[4] = {0}; for (k = 0; k < MP_FIG; k++) for (int s = 0; s < 4; s++) if (!strcmp(D[s], mp_fig_who[k])) slots[s]++;
    M1Obj *cand[4][MP_FIG]; const struct m1rig *crig[4][MP_FIG]; float cw[4][MP_FIG]; int cn[4] = {0};
    for (i = 0; i < g_mv.actors->nit; i++) {
        M1Obj *o = g_mv.actors->it[i]; const struct m1rig *r; struct mp_vis *v; float w = mp_near(o, &r, &v); if (w < 0) continue; int sp; for (sp = 0; sp < 4 && strcmp(D[sp], r->who); sp++); if (sp > 3 || !slots[sp]) continue;
        for (k = 0; k < MP_FIG; k++) if (!strcmp(mp_fig_who[k], r->who) && mp_our[k + 1].o == o && mp_our[k + 1].comb) { w *= .7f; break; }          /* no change to and fro between two as far away */
        int pos = 0; while (pos < cn[sp] && cw[sp][pos] <= w) pos++; if (pos >= slots[sp]) continue;
        if (cn[sp] < slots[sp]) cn[sp]++;
        for (int j = cn[sp] - 1; j > pos; j--) { cand[sp][j] = cand[sp][j - 1]; crig[sp][j] = crig[sp][j - 1]; cw[sp][j] = cw[sp][j - 1]; }
        cand[sp][pos] = o; crig[sp][pos] = r; cw[sp][pos] = w;
    }
    int rank[4] = {0};
    for (k = 0; k < MP_FIG; k++) {
        int sp; for (sp = 0; sp < 4 && strcmp(D[sp], mp_fig_who[k]); sp++); int candi = rank[sp]++;
        u32 q = k < mad2_sb.nk ? mad2_sb.at[k] : 0, h; mp_our[k + 1].comb = 0; mp_our[k + 1].o = NULL; if (!q) continue;
        if (rd32(mad2_sb.block[k]) != GUEST_HEAP_MAGIC || rd32(q + 0x9c) != 0x3f800000u) { mad2_sb.at[k] = 0; continue; }
        float M[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, mad2_sb.tag[k][0], mad2_sb.tag[k][1], mad2_sb.tag[k][2], 1}; h = rd32(q + 0x160); h = h >= 0x80000000u && h < g_heap_top - 0x400u ? rd32(h + 0x6c) : 0;
        M1Obj *o = candi < cn[sp] ? cand[sp][candi] : NULL; float b = o ? cw[sp][candi] : 0;
        if (o && h && b < 400) {
            float W[12]; mp_matrix(o, W, 0); for (i = 0; i < 9; i++) M[i / 3 * 4 + i % 3] = W[i] / mp.scale; memcpy(M + 12, W + 9, 12); mad2_pose_for = 1;
            if (mp_trace() && g_mv.now > 0) { static M1Obj *was[MP_FIG]; if (was[k] != o) fprintf(stderr, "mad1play %8.3f this game's %s for %s\n", g_mv.now * .001f, mp_fig_who[k], o->name); was[k] = o; }
            mp_our[k + 1].o = o; mp_our[k + 1].r = crig[sp][candi]; mp_our[k + 1].w = 1; mp_our[k + 1].comb = h;
        }
        memcpy(xrc_mem + q + 0x20, M, 64); memcpy(xrc_mem + q + 0x60, M, 64);
    }
}
int mad2_mp_opaque;          /* a camera of the first game's: figures close to it stay solid (source/patches/AlchemyCommonLib.near.edit) */
static int mp_play(void);
/* Whoever gets under the world would fall for ever, the first game has no floor there either: after two and a half seconds of falling with nothing below (100 m; at -270 m there is a floor), back to where they last stood for half a second */
static void mp_lost(M1Obj *o, const float *P, float vy, double now)
{
    float a[3] = {P[0], P[1] + .3f, P[2]}, b[3] = {P[0], P[1] - 1, P[2]}; if (now < mp_safe.t) mp_safe.t = mp_safe.fall = now;
    if (vy > -6) { mp_safe.fall = now; if (now < mp_safe.t + .25) return; mp_safe.t = now; if (fabsf(vy) < .5f && m1_ray(a, b, NULL) < 1) { if (mv_dist(mp_safe.still, o->pos) < 240) { memcpy(mp_safe.at, mp_safe.still, 12); mp_safe.on = 1; } memcpy(mp_safe.still, o->pos, 12); } return; }
    if (!mp_safe.on || now < mp_safe.fall + 2.5) return; mp_safe.fall = now; b[1] = P[1] - 100; if (m1_ray(a, b, NULL) < 1) return;
    fprintf(stderr, "mad1play %8.3f %s fell out of the world at %.0f %.0f %.0f, back to %.0f %.0f %.0f\n", g_mv.now * .001f, o->name, o->pos[0], o->pos[1], o->pos[2], mp_safe.at[0], mp_safe.at[1], mp_safe.at[2]); memcpy(o->pos, mp_safe.at, 12); o->pos[1] += 6;
}
static int mad2_mad1_play(void) { mp_lock(); int r = mp_play(); if (r && mp.run > 0 && !mad2_paused() && !mp.leaving) mp_friends(); mad2_mp_opaque = r && mp.run > 0 && !(mp.own && mp_ownview()); mp_unlock(); return r; }
static int mp_play(void)
{   /* 1 = this level is played by the first game's scripts */
    if (!mp.on || !mad2_ml.on) { if (mp.run > 0) { mad2_m1_pads = 0; mp_pl_off(); memset(mp_our, 0, sizeof mp_our); mad2_sb_silence(); mad2_sb_own = 0; mp.run = 0; mad2_mp_fov = 0; } return 0; }
    if (mp_trace() > 1) { static double t; if (mad2_game_clock > t + 2 || mad2_game_clock < t) { t = mad2_game_clock; fprintf(stderr, "mad1play: clock %.1f, ground checks %lu, run %d, paused %d\n", t, mad2_oob.n_calls, mp.run, mad2_paused()); for (int i = 0; g_mv.players && i < g_mv.players->nit; i++) { M1Obj *o = g_mv.players->it[i]; fprintf(stderr, "mad1play: player %d %s state %d pad %d frozen %d gms %u mode %d swno %d is <%s>\n", i, o->name, o->state, o->pad, o->frozen, o->gms, g_mv.mode[g_mv.level], mp_swno, mp_char()); } } }
    if (!mp.run) { u32 who, b, h, ph; static double t0; if (!mad2_sb_player(&who, &b, &h, &ph) || mad2_game_clock < t0) { t0 = mad2_game_clock; return 1; } if (mad2_game_clock < t0 + 1.5) return 1; t0 = 0; mp_start(); } if (mp.run < 0) return 1; mad2_sb_volumes(); double now = mad2_game_clock; float dt = (float)(now - mp.last); mp.last = now; if (dt < 0) dt = 0;
    if (mad2_paused()) { mad2_mp_own = 0; mad2_sb_own = 0; mp.was = 0xffff; sb_pause = 2; return 1; }
    if (dt <= 0) return 1; if (dt > .1f) dt = .1f; sb_hush = 1; sb_pause = 0; g_sink_extra = 1; mad2_sb_own = 1;
    if ((mp.ncam == 0 || rd32(mp.cam[0]) != 0x6300d450u) && now > mp.seek) { mp.seek = now + .5; mp_findcams(); if (mp_trace() > 1) fprintf(stderr, "mad1play: %d cameras, script camera %s\n", mp.ncam, mp.camera ? mp.camera->name : "-"); }
    u16 bt = mad2_m1_pad[0] | mad2_m1_pad[1] | mad2_m1_pad[2] | mad2_m1_pad[3], kbt = 0;
    memset(mp_pbits, 0, sizeof mp_pbits); memset(mp_pstick, 0, sizeof mp_pstick);
    for (int i = 0; i < 4; i++) { mp_pbits[i] = mad2_m1_pad[i]; for (int k = 0; k < 3; k++) { float a = mad2_sb_stick[i][k] / 32767.f; if (fabsf(a) > .2f) mp_pstick[i][k] = a; } }
    if (mad2_keysnap_ready && !mad2_menu_is_open() && !mad2_env_on("MAD2_KEYBOARD_PAD")) { static const u16 K[][2] = {{4, 4}, {80, 4}, {7, 8}, {79, 8}, {26, 1}, {82, 1}, {22, 2}, {81, 2}, {40, 0x1000}, {44, 0x1000}, {42, 0x2000}, {12, 0x8000}, {13, 0x4000}, {14, 0x1000}, {15, 0x2000}}; for (u32 i = 0; i < sizeof K / 4; i++) if (mad2_keysnap[K[i][0]]) kbt |= K[i][1]; }
    if (mp.was == 0xffff && (bt & 0xf000)) bt &= 0x0fff; else mp.was = 0; bt |= kbt; if (mp.was == 0xffff && (kbt & 0xf000)) kbt &= 0x0fff;
    mp_bits = bt; mp_pbits[0] |= kbt;
    memset(mp_stick, 0, sizeof mp_stick); for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) if (fabsf(mp_pstick[i][k]) > .2f) mp_stick[k] = mp_pstick[i][k];
    {   /* the body's place goes to the script before its turn; a step of more than 6 feet the script made itself is a teleport and moves the body */
        u32 who, b, h, ph; M1Obj *o = mp_owner(); if (o && mp_body(&who, &b, &h, &ph)) { float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *A = (float *)(xrc_mem + b + 0x60), q[3], feet = A[13] - P[1]; if (fabsf(feet) > 3) feet = 0; mp_at(o->pos);
            static double since; float was[3]; for (int i = 0; i < 3; i++) was[i] = ((i == 1 ? P[1] + feet : P[i]) - mp.org[i]) / mp.scale; if (mp_trace() && now < since + 1.5) fprintf(stderr, "mad1play hold %.3f: read %.0f %.0f %.0f, wanted %.0f %.0f %.0f, V %.1f %.1f %.1f, actor %.1f %.1f %.1f\n", now - since, was[0], was[1], was[2], mp.owned[0], mp.owned[1], mp.owned[2], V[0], V[1], V[2], A[12], A[13], A[14]); int lost = mp.own == o && (now < since + .25 || (now < since + 2 && mv_dist(was, mp.owned) > 48));          /* just taken over: the physics may still write the old place once more */
            if (mp.own != o || lost || mv_dist(o->pos, mp.owned) > 72) { if (!lost) { since = now; float g = mvh_ground(o, 48); if (g > o->pos[1]) { if (mp_trace()) fprintf(stderr, "mad1play %8.3f lifted out of the ground by %.1f\n", g_mv.now * .001f, g - o->pos[1]); o->pos[1] = g; } } for (int i = 0; i < 3; i++) P[i] = o->pos[i] * mp.scale + mp.org[i]; mad2_put_who = b; memcpy(mad2_put_at, P, 12); mad2_put_at[1] += .05f; mad2_put_on = 1; P[1] += .05f - feet; V[0] = V[2] = 0; V[1] = .05f; if (mp_trace() && !lost) fprintf(stderr, "mad1play %8.3f %s is ours at %.0f %.0f %.0f\n", g_mv.now * .001f, o->name, o->pos[0], o->pos[1], o->pos[2]); memcpy(q, o->pos, 12); }
            else { for (int i = 0; i < 3; i++) q[i] = ((i == 1 ? P[1] + feet : P[i]) - mp.org[i]) / mp.scale; float dx = q[0] - o->pos[0], dz = q[2] - o->pos[2]; if (!mp_figure() && dx * dx + dz * dz > .04f) o->face = atan2f(dx, dz) * 57.29578f; mp_pl_in(o, b, h, P, feet); }
            memcpy(o->pos, q, 12); memcpy(mp.owned, q, 12); mp.own = o; mp_lost(o, P, V[1], now); if (mp_trace()) { static double t; if (now > t + .5 || now < t) { t = now; fprintf(stderr, "mad1play %8.3f at %.0f %.0f %.0f facing %.0f camera %.0f%s\n", g_mv.now * .001f, q[0], q[1], q[2], o->face, mp_head, mp_turned ? " turned" : ""); } } mad2_sb_own = 0; mad2_mp_fov = 0; }
        else { mp_our[0].comb = 0; if (mp.own && mp_trace()) fprintf(stderr, "mad1play %8.3f the script has %s\n", g_mv.now * .001f, mp.own->name); mp.own = NULL; mp_pl_off(); }
        mp_walker(mp.own);
    }
    {   /* a scene is on: this game's own displays go; B / Backspace runs through the rest of it with the script's own steps, up to a second a picture (the first game's scenes cannot be skipped) */
        int scene = mp.nar > 1 && g_mv.mode[g_mv.level] < 2; static int b_was, skip_hold; int b = (bt & 0x2000) != 0;
        if (!b) skip_hold = 0;
        if (scene != mp_scene) mp_scene = scene;
        if (scene && b && !b_was && !mp_ff) { mp_ff = 1; skip_hold = 1; pthread_mutex_lock(&sb_mu); for (int i = 0; i < 12; i++) if (sb_v[i].d && !sb_v[i].music) sb_v[i].want = 0, sb_v[i].fade = .05f; pthread_mutex_unlock(&sb_mu); if (mp_trace()) fprintf(stderr, "mad1play %8.3f scene skipped\n", g_mv.now * .001f); }
        b_was = b; if (mp_ff && (!scene || mp_ff > 120)) mp_ff = 0;
        if (skip_hold) { mp_bits &= ~0x2000; for (int i = 0; i < 4; i++) mp_pbits[i] &= ~0x2000; }          /* the button that skips is not a talk/circle press, also while a script keeps going in the scene */
    }
    {   /* X turns the page of the song menu */
        static int was; int b = mvh_button(1, 4) != 0; if (b && !was && mp_songmenu()) { mp_songpage(!mp_page); if (mp_trace()) fprintf(stderr, "mad1play %8.3f songs of %s\n", g_mv.now * .001f, mp_page ? "Mad2" : "the first game"); } was = b;
    }
    if (mp_ff) { mp_ff++; u32 q = 0; while (q++ < 60 && g_mv.mode[g_mv.level] < 2) mv_tick(g_mv.now % 50 == 33 ? 17 : g_mv.now % 50 == 16 ? 17 : 16); mp.acc = 0; }
    mp.acc += dt; int n = 0; while (mp.acc >= .0165 && n++ < 6) { mp.acc -= .01667; mv_tick(g_mv.now % 50 == 33 ? 17 : g_mv.now % 50 == 16 ? 17 : 16); } if (n >= 6) mp.acc = 0;
    { float el = (float)((g_mv.now - mp_ch.t0) * .001); mp_ch.n += dt; if (mp_ch.n < el) mp_ch.n = el; if (mp_ch.n > el + .017f) mp_ch.n = el + .017f; }          /* the camera's change, smooth between two ticks */
    if (mp.own && mp_pl.on) { u32 who, b, h, ph; if (mp_body(&who, &b, &h, &ph)) mp_pl_out(mp.own, b, h); }
    for (int i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind == M1_ACTOR && o->state < 2) mp_advance(o, mp_vis(o), dt); } { M1Obj *a = mv_global(M1_SET, "active"); for (int i = 0; i < a->nit; i++) if (mv_num(a->it[i]->p[7])) mp_advance(a->it[i], mp_vis(a->it[i]), dt); }
    mp_pupdate(dt);
    {   /* the scripts ask for another level by its number (14 = the map): out of a minigame that is the way back to the title */
        int n = (int)mv_num(mv_global(M1_VAR, "Next Level Auto Load")->val);
        int won = mv_num(mv_global(M1_VAR, "new_level_just_unlocked?")->val) != 0;          /* every end of a level raises it, a lost last life and the guards do not */
        if (n > 0 && !mp.leaving) {
            if (mp_story_save() && won) {          /* keep the progress made in this level across the change */
                mv_global(M1_VAR, "new_level_just_unlocked?")->val = mv_int(0);
                mvh_save_write();
            }
            int over = mad2_ml_over(won);
            if (over || mad2_change_level("title")) {
                if (over && !won && mp_story_save()) mp_live_capture();          /* lost: the values the scripts just reset stay for the same level */
                mp.leaving = n; fprintf(stderr, "mad1play: the scripts ask for level %d, %s\n", n, won ? "won" : "lost"); mad2_sb_silence();
            }
        }
        if (mp.leaving) { mad2_sb_own = 0; return 1; }
    }
    mp_later(); mp_savetest(); mp_losttest(); mp_wontest(); mp_angler(); mp_pilot(); mp_copper(mp.own);
    mp_solids(now);
    mp_crouch(mp.own);
    if (mp.own) { sb_hide = 0; mad2_pose_for = 0; if (mp_figure()) { u32 who, b, h, ph; if (mp_body(&who, &b, &h, &ph)) sb_hide = h >= 0x80000000u ? rd32(h + 0x6c) : 0; mp_our[0].comb = 0; struct mp_vis *v = mp_vis(mp.own);
            (void)v; mp_dress(mp.own, dt, 1);
            if (sb_hide || mp_our[0].comb) mad2_pose_for = 1; } else mp_our[0].comb = 0; if (!mp_ownview()) { mp_camera(dt); return 1; }
        static M1Obj *had; static double t_had; if ((had != mp.own || mad2_game_clock > t_had + .25 || mad2_game_clock < t_had) && !mp_carry && mp.camera && mv_num(mp.camera->p[12]) != 0 && mp.camera->rp[0] == mp.own) mp_hand = 1.3f;          /* out of a scene: the script's camera leads for a moment and takes this game's along, which stood wherever the player was before */
        had = mp.own; t_had = mad2_game_clock; mp_carry = 0; if (mp_hand > 0) { mp_hand -= dt; mp_camera(dt); return 1; }
        if (mp_turned && mp.camera) {          /* this game's camera goes behind the player when the scripts say so: after a jump to another place, at a start */
            float h = mp_turnto * .01745329f, d = mv_num(mp.camera->p[2]) * 12, g = mp_ground(mp.own), E[3], L[3]; if (d < 60) d = 264; mp_at(mp.own->pos); float e[3] = {mp.own->pos[0] - sinf(h) * d, g + mv_num(mp.camera->p[3]) * 12, mp.own->pos[2] - cosf(h) * d}, l[3] = {mp.own->pos[0], g + mv_num(mp.camera->p[8]) * 12, mp.own->pos[2]}; mp_turned--;
            for (int i = 0; i < 3; i++) E[i] = e[i] * mp.scale + mp.org[i], L[i] = l[i] * mp.scale + mp.org[i]; for (int i = 0; i < mp.ncam; i++) if (rd32(mp.cam[i]) == 0x6300d450u) { float *q = (float *)(xrc_mem + mp.cam[i]); memcpy(q + 6, E, 12); for (int j = 0; j < 4; j++) memcpy(q + 15 + 3 * j, L, 12); }
        }
        mp.from = NULL; if (mp.ncam && rd32(mp.cam[0]) == 0x6300d450u) { const float *q = (const float *)(xrc_mem + mp.cam[0]); mp_at(mp.own->pos); for (int i = 0; i < 3; i++) mp.eye[i] = (q[6 + i] - mp.org[i]) / mp.scale, mp.look[i] = (q[15 + i] - mp.org[i]) / mp.scale; mp.fov = 65; mp_head = atan2f(mp.look[0] - mp.eye[0], mp.look[2] - mp.eye[2]) * 57.29578f; mp_cown = mp.own; for (int i = 0; i < 3; i++) mp_co[0][i] = mp.eye[i] - mp.own->pos[i], mp_co[1][i] = mp.look[i] - mp.own->pos[i]; }          /* the next one starts from here */
        return 1; }
    { u32 who, b, h, ph; if (mp_body(&who, &b, &h, &ph)) { float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *A = (float *)(xrc_mem + b + 0x60), feet = A[13] - P[1]; if (fabsf(feet) > 3) feet = 0; { static float keep; static double t_keep = -9; double c = mad2_game_clock; if (c < t_keep || c > t_keep + .5) keep = feet; t_keep = c; feet = keep; }          /* measured when it is taken, not while it is held: it sank into the ground a little with every frame and the physics dug it out again, 2 ms each time */
        P[0] = mad2_ml.a[0][0]; P[1] = mad2_ml.a[0][1] + .5f - feet; P[2] = mad2_ml.a[0][2];
        M1Obj *me = mp.nar > 1 && g_mv.players && g_mv.players->nit ? g_mv.players->it[0] : NULL;
        if (me) { mp_at(me->pos); for (int i = 0; i < 3; i++) P[i] = me->pos[i] * mp.scale + mp.org[i]; P[1] += .05f - feet; }          /* a story level: where the script's player stands, it takes over from there */
        else if (mp.camera && mp.fov > 0) {          /* the game's camera snaps back to the player when it is far away: the body, unseen, stays in front of it */
            mp_at(mp.look); float dx = mp.look[0] - mp.eye[0], dz = mp.look[2] - mp.eye[2], l = sqrtf(dx * dx + dz * dz); if (l < 1) l = 1; P[0] = mp.eye[0] * mp.scale + mp.org[0] + dx / l * 5; P[2] = mp.eye[2] * mp.scale + mp.org[2] + dz / l * 5; float y = mp.eye[1] * mp.scale + mp.org[1] - 2; P[1] = (y > mad2_ml.a[0][1] + .5f ? y : mad2_ml.a[0][1] + .5f) - feet; } V[0] = V[2] = 0; V[1] = .05f; sb_hide = h >= 0x80000000u ? rd32(h + 0x6c) : 0; mad2_pose_for = 1;
        if (me && sb_hide) { float a = me->face * .01745329f, s = sinf(a), c = cosf(a); mp_dress(me, dt, 0); if (mp_our[0].comb) { memcpy(xrc_mem + h + 0x50, &me->face, 4); A[0] = c; A[1] = 0; A[2] = -s; A[8] = s; A[9] = 0; A[10] = c; } } } }          /* a move the script does itself (Marty's kick), a scene */
    mp_carry = mp_cown && mp_cown->state < 2 && mp_ownview(); mp_camera(dt); return 1;
}
#endif
