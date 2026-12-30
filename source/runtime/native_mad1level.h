/* Story levels of the first game (built by the launcher from the player's own copy, tools/mad1/level.py): one of them stands in for Waterhole.
 * MAD2_MAD1LEVEL = folder with Waterhole.bld and Waterhole.area (its neighbours are the other levels), one thing per line, meters:
 *     A  place  low  name       start of an area (the first one: of the level); below height `low` the player has fallen out of it: back to where they last stood
 *     P  place  area            a gate on the ground: walking into it leads to the start of that area
 *     D  place  side(x z)  height  half width  half length  way out  area      a doorway of the first game, in the middle of its threshold
 *     E  place  name            the end of the level: on to the level in the folder ../name (nothing happens while that one is not made)
 * MAD2_MAD1SHUFFLE = folder with the shuffleboard, files of the same names: opened instead of Minigame_HotDurian when it was chosen in the title's minigame menu (mad2_m1_mode() = 2).
 * MAD2_MAD1RAVE = the same for Lemur Rave (mode 3), played by native_mad1play.h.
 * It goes by the name of a minigame, not Waterhole's, so that the story's Waterhole (coins, checkpoints, the save) has nothing to do with it.
 * Test: MAD2_MAD1AREA=n goes to area n at the start, MAD2_MAD1TOUR=s goes on to the next area every s seconds, MAD2_TRACE_AREA=1 tells what happens,
 * MAD2_MAD1DOORS=s puts the player into the next doorway every s seconds, at last onto the end of the level. */
#ifndef MAD2_NATIVE_MAD1LEVEL_H
#define MAD2_NATIVE_MAD1LEVEL_H
static struct { int on, na, np, at; float a[16][3], low[16], p[16][3]; int to[16]; int nd, d_to[32], end; float d[32][11], e[3]; char next[40]; } mad2_ml;
static char mad2_ml_dir[1100], mad2_ml_story[1100];          /* the open level's folder; the story level's: as given, later the one an end led to */
/* A level's file is opened by a loading thread while the main thread still draws the last picture of the one before: whoever uses the first game's data holds this. The third restart in a row crashed in a figure whose file was gone. */
static pthread_mutex_t mp_mu; static pthread_once_t mp_mu1 = PTHREAD_ONCE_INIT;
static void mp_mumake(void) { pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(&mp_mu, &a); }
static void mp_lock(void) { pthread_once(&mp_mu1, mp_mumake); pthread_mutex_lock(&mp_mu); }
static void mp_unlock(void) { pthread_mutex_unlock(&mp_mu); }
#define MAD2_SB_LEVEL "Minigame_HotDurian"
#include "native_mad1shuffle.h"
#include "native_mad1play.h"
#include "native_mad1riders.h"
/* the path of a level that is about to be opened (mad2_mg_open's twin); 1 = open `full` instead */
/* Lines "H box corners triangles": a mesh of the level that is only drawn while the camera is in that box (meters). The areas of a first game's level stand side by side here, and the starry dome around Mysterious
 * Jungle's last scene would hang in the evening sky of the waterfall. A mesh is known by its numbers of corners and triangles; the launcher makes sure that no other one has the same. */
static struct { int n; float box[16][6]; u32 nv[16], np[16], left; } mp_hide;
static int mp_hidden(unsigned slot, const u32 *args)
{
    if (!mp_hide.n || slot != 82) return 0;
    for (int i = 0; i < mp_hide.n; i++) if (args[4] == mp_hide.nv[i] && args[6] == mp_hide.np[i]) {
        float e[3]; const float *b = mp_hide.box[i]; if (!ch_eye(e)) return 0;
        for (int k = 0; k < 3; k++) if (e[k] < b[k] || e[k] > b[3 + k]) { if (!mp_hide.left++) fprintf(stderr, "mad1level: a mesh of %u corners is seen from inside its box only\n", args[4]); return 1; }
        return 0;
    }
    return 0;
}
static int mp_mlopen(const char *path, char *full, size_t n);
static int mad2_ml_open(const char *path, char *full, size_t n) { mp_lock(); int r = mp_mlopen(path, full, n); mp_unlock(); return r; }
static int mp_mlopen(const char *path, char *full, size_t n) {
    const char *b = strrchr(path, '/'), *dir = mad2_ml_dir, *own = getenv(mad2_m1_mode(1) == 3 ? "MAD2_MAD1RAVE" : "MAD2_MAD1SHUFFLE"); float shift[16][10]; int has = 0; if (!*mad2_ml_story) snprintf(mad2_ml_story, sizeof mad2_ml_story, "%s", getenv("MAD2_MAD1LEVEL") ? getenv("MAD2_MAD1LEVEL") : ""); b = b ? b + 1 : path; size_t l = strlen(b);
    if (l < 5 || strcasecmp(b + l - 4, ".bld") || !strncasecmp(b, "global", 6)) return 0;
    mad2_ml.on = 0; mad2_sb_leave(); int sb = own && *own && !strcasecmp(b, MAD2_SB_LEVEL ".bld") && mad2_m1_mode(1) >= 2; if (!sb && strcasecmp(b, "waterhole.bld")) return 0;
    snprintf(mad2_ml_dir, sizeof mad2_ml_dir, "%s", sb ? own : mad2_ml_story); if (!*dir) return 0;
    snprintf(full, n, "%s/Waterhole.area", dir); FILE *f = fopen(full, "r"); if (!f) return 0;
    memset(&mp_hide, 0, sizeof mp_hide); memset(&mad2_ml, 0, sizeof mad2_ml); char s[300]; float v[12];
    while (fgets(s, sizeof s, f)) {
        int m = sscanf(s + 1, "%f %f %f %f %f %f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9, v + 10, v + 11);
        if (s[0] == 'D' && m == 12 && mad2_ml.nd < 32) { memcpy(mad2_ml.d[mad2_ml.nd], v, 44); mad2_ml.d_to[mad2_ml.nd++] = (int)v[11]; }
        if (s[0] == 'E' && m == 3 && sscanf(s + 1, "%*f %*f %*f %39[a-z0-9]", mad2_ml.next) == 1) { memcpy(mad2_ml.e, v, 12); mad2_ml.end = 1; }
        if (s[0] == 'N') sscanf(s + 1, " %39[a-z0-9]", mad2_ml.next);          /* the one after a level that is played by its own scripts */
        if (s[0] == 'A' && m >= 4 && mad2_ml.na < 16) { memcpy(mad2_ml.a[mad2_ml.na], v, 12); mad2_ml.low[mad2_ml.na++] = v[3]; }
        if (s[0] == 'V' && (m == 4 || m == 10) && has < 16) { for (int i = 4; i < 10; i++) shift[has][i] = m == 10 ? v[i] : i < 7 ? -1e9f : 1e9f; memcpy(shift[has++], v, 16); }
        if (s[0] == 'H' && m == 8 && mp_hide.n < 16) { memcpy(mp_hide.box[mp_hide.n], v, 24); mp_hide.nv[mp_hide.n] = (u32)v[6]; mp_hide.np[mp_hide.n++] = (u32)v[7]; }
        if (s[0] == 'P' && m == 4 && mad2_ml.np < 16) { memcpy(mad2_ml.p[mad2_ml.np], v, 12); mad2_ml.to[mad2_ml.np++] = (int)v[3]; }
    }
    fclose(f); snprintf(full, n, "%s/Waterhole.bld", dir); f = fopen(full, "rb"); if (!f) return 0;
    fclose(f); mad2_ml.on = 1;
    {   /* tell the launcher where we are: it makes the level after this one meanwhile */
        const char *e = strrchr(dir, '/'), *k = strrchr(dir, '\\'); if (!e || (k && k > e)) e = k;
        if (e && !sb && getenv("MAD2_MAD1LEVEL")) { char q[1200]; snprintf(q, sizeof q, "%.*s/now", (int)(e - dir), dir); FILE *w = fopen(q, "w"); if (w) { fputs(e + 1, w); fclose(w); } }
    }
    { char b[1200]; snprintf(b, sizeof b, "%s/Waterhole.area", dir); mad2_sb_open(b); mp_open(dir, shift[0], has); } fprintf(stderr, "mad1level: %s, %d areas, %d gates, %d doorways, next: %s\n", full, mad2_ml.na, mad2_ml.np, mad2_ml.nd, *mad2_ml.next ? mad2_ml.next : "-"); return 1;
}
/* the shuffleboard's pictures, sounds and actors are Waterhole's: its archive is opened with it */
static void mad2_ml_arc(char *path, size_t n) {
    int mode = mad2_m1_mode(1); const char *own = getenv(mode == 3 ? "MAD2_MAD1RAVE" : "MAD2_MAD1SHUFFLE"); char *b = strrchr(path, '/'); if (!own || !*own || !b || strcasecmp(b + 1, MAD2_SB_LEVEL ".arc") || mode < 2) return;
    snprintf(b + 1, n - (size_t)(b + 1 - path), "Waterhole.arc"); fprintf(stderr, "mad1level: %s\n", path);
}
/* ScriptInfoLib's ScriptObject::_levelLoadRequest: a script asks for a level by putting a StringInfo there */
#define MAD2_LOADREQ 0x4a0a2708u
static u32 mad2_loadreq_name;          /* a StringInfo of our own: a copy of the first one a script used, with the name of the level at +0x20 (UTF-16) */
static void mad2_loadreq_see(void) {      /* once a frame */
    u32 q = rd32(MAD2_LOADREQ); if (q < 0x10000u || mad2_loadreq_name) return;
    u32 n = guest_try_alloc(0x80); if (!n) return;
    memset(xrc_mem + n, 0, 0x80); memcpy(xrc_mem + n, xrc_mem + q, 0x34); wr32(n + 4, (rd32(n + 4) & 0xff800000u) | 0x100000u); wr32(n + 0x20, n + 0x40); mad2_loadreq_name = n;      /* +4 = references: never freed */
}
/* Restart loads what the script variable "loaded level" (+0x24) refers to, one of global.bld's "filename_..." strings (StringInfo: 0x34 bytes, one after the other; +8 name, +0x20 text in
 * UTF-16). The scripts set it with every change of level, but nobody does for the level the game was started in (MAD2_LEVEL, the launcher's list): it is empty, nothing gets loaded and the
 * game stands still for good. So look for the string whose text is the name of the file that was opened. The title is left alone, there it is empty in the original game too. */
static char mad2_level_file[40];           /* the last level file that was opened, without ".bld" (linux_runtime.c) */
static void mad2_level_opened(const char *base) {
    size_t n = strcspn(base, "."); if (!n || n >= sizeof mad2_level_file || strncasecmp(base + n, ".bld", 4) || !strncasecmp(base, "global.", 7)) return;
    memcpy(mad2_level_file, base, n); mad2_level_file[n] = 0;
    mad2_load_trace("bld %s", base);
    mad2_touch_level(base);
}
static u32 mad2_filename_of(const char *level) {      /* global.bld's "filename_..." string with that text */
    u32 s, first = mad2_cv_find("filename_Waterhole", -1, &s), top = g_heap_top - 0x100u; if (!first) return 0; u32 vt = rd32(first), a = first;
    while (a - 0x34u >= 0x80000000u && rd32(a - 0x34u) == vt) a -= 0x34u;
    for (; a < top && rd32(a) == vt; a += 0x34u) {
        u32 nm = rd32(a + 8), t = rd32(a + 0x20); if (nm < 0x80000000u || nm >= top || t < 0x80000000u || t >= top || memcmp(xrc_mem + nm, "filename_", 9)) continue;
        size_t i = 0; while (level[i] && !xrc_mem[t + 2 * i + 1] && (xrc_mem[t + 2 * i] | 32) == (level[i] | 32)) i++;
        if (!level[i] && !xrc_mem[t + 2 * i] && !xrc_mem[t + 2 * i + 1]) return a;
    }
    return 0;
}
static void mad2_loaded_level(void) {      /* once a level */
    if (!mad2_level_file[0] || !strncasecmp(mad2_level_file, "title", 5)) return;
    u32 s, o = mad2_cv_find("loaded level", -1, &s); if (!o || rd32(o + 0x24)) return;
    u32 hit = mad2_filename_of(mad2_level_file); if (!hit) { fprintf(stderr, "mad2-level: no name for Restart: %s\n", mad2_level_file); return; }
    wr32(hit + 4, rd32(hit + 4) + 1); wr32(o + 0x24, hit); fprintf(stderr, "mad2-level: Restart set to %s\n", mad2_level_file);      /* +4 = references */
}
/* Another level the way the scripts ask for one: the global variable "Change Level" (a ScriptReference) gets its file name; PauseController.ai sees it, shows the loading screen, cleans up and loads. */
static int mad2_change_level(const char *level) {
    u32 s, o = mad2_cv_find("Change Level", -1, &s), f = mad2_filename_of(level); if (!o || !f) { fprintf(stderr, "mad2-level: cannot ask for %s (%08x %08x)\n", level, o, f); return 0; }
    fprintf(stderr, "mad2-level: %s asked for (%08x: class %08x, was %08x)\n", level, o, rd32(o), rd32(o + 0x24)); wr32(f + 4, rd32(f + 4) + 1); wr32(o + 0x24, f); return 1;
}
static int mad2_load_level(const char *name) {
    if (!mad2_loadreq_name || rd32(MAD2_LOADREQ) || strlen(name) > 30) return 0;
    for (size_t i = 0; i <= strlen(name); i++) { xrc_mem[mad2_loadreq_name + 0x40 + 2 * i] = (u8)name[i]; xrc_mem[mad2_loadreq_name + 0x41 + 2 * i] = 0; }
    wr32(MAD2_LOADREQ, mad2_loadreq_name); return 1;
}
static int mad2_ml_next(void) {      /* 1 = the level after this one is on its way */
    const char *b = strrchr(mad2_ml_dir, '/'), *k = strrchr(mad2_ml_dir, '\\'); char d[1100], f[1200]; if (!b || (k && k > b)) b = k; if (!b) return 0;
    snprintf(d, sizeof d, "%.*s/%s", (int)(b - mad2_ml_dir), mad2_ml_dir, mad2_ml.next); snprintf(f, sizeof f, "%s/Waterhole.area", d); if (access(f, 0)) return 0;
    if (!(mp.run > 0 ? mad2_change_level("Waterhole") : mad2_load_level("waterhole"))) return 0;
    snprintf(mad2_ml_story, sizeof mad2_ml_story, "%s", d); fprintf(stderr, "mad1level: end of the level, next: %s\n", mad2_ml.next); return 1;
}
/* The first game's scripts end a level: won = the next one, if it is there; otherwise (the last life was lost, a guard caught the penguins) the same one from its beginning. The first game went back to its map each time. */
static int mad2_ml_over(int won) {
    if (!*mad2_ml_story || strcmp(mad2_ml_dir, mad2_ml_story)) return 0;          /* a minigame: back to the title */
    if (won) return *mad2_ml.next && mad2_ml_next();
    if (!mad2_change_level("Waterhole")) return 0;
    fprintf(stderr, "mad1level: lost, the same level again\n"); return 1;
}
static void mad2_loadreq_trace(void) {
    static int on = -1; static u32 was; if (on < 0) on = getenv("MAD2_TRACE_LOADREQ") != NULL; if (!on) return;
    u32 q = rd32(MAD2_LOADREQ); if (q == was) return; was = q; fprintf(stderr, "loadreq: %08x", q);
    if (q > 0x10000u) { for (int i = 0; i < 24; i++) fprintf(stderr, " %x", rd32(q + 4 * i)); for (int i = 1; i < 24; i++) { u32 t = rd32(q + 4 * i); if (t > 0x40000000u && t < 0xb0000000u) { fprintf(stderr, "\nloadreq   +%x ", 4 * i); for (int k = 0; k < 40; k++) { u8 c = xrc_mem[t + k]; fputc(c >= 32 && c < 127 ? c : '.', stderr); } } } }
    fputc('\n', stderr);
}
/* MAD2_LEVEL_SCRIPT="1200=islandfever;2400=title": test, loads that level at that presented frame (several levels in one session); every load also logs how much memory the process has */
static void mad2_level_script(void) {
    static const char *p; static int known; if (!known) { known = 1; p = getenv("MAD2_LEVEL_SCRIPT"); } if (!p || !*p || (int)mad2_native_presents < atoi(p)) return;
    const char *e = strchr(p, '='); if (!e) { p = NULL; return; } char nm[31]; size_t k = strcspn(++e, ";"); if (k > 30) k = 30; memcpy(nm, e, k); nm[k] = 0;
    mad2_change_level(nm); p = e + strcspn(e, ";"); if (*p) p++;
    char ln[200], vm[64] = ""; FILE *f = fopen("/proc/self/status", "r"); while (f && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "VmSize:", 7)) snprintf(vm, sizeof vm, "%.50s", ln + 7); if (f) fclose(f);
    vm[strcspn(vm, "\n")] = 0; fprintf(stderr, "levelscript: %s at %u, memory %s, heap top %08x\n", nm, (unsigned)mad2_native_presents, vm, g_heap_top);
}
static void mad2_mad1_level(void) {
    mad2_loadreq_trace(); mad2_loadreq_see(); mad2_level_script();              /* once per presented frame, on the game's thread */
    static double seen = 1e9; if (mad2_game_clock < seen) seen = 1e9; if (seen > 1e8 && mad2_game_clock > 2) { seen = mad2_game_clock; mad2_loaded_level(); }
    if (mad2_mad1_play()) return;
    mp_lock(); mad2_mad1_shuffle(); mp_unlock(); if (mad2_sb.on) return;          /* a game of its own */
    if (!mad2_ml.on || !mad2_ml.na) return;
    static const u32 ch[3] = { 0x1C, 0x20, 0x148 }; u32 top = g_heap_top - 0x400u, a = rd32(0x44000000u + 0x1A030u), who = 0;
    for (int i = 0; i < 3; i++) { if (a < 0x10000u || a >= top) return; if (i == 2) who = a; a = rd32(a + ch[i]); }
    if (a < 0x80000000u || a >= top) return;
    u32 b = rd32(a + 8), h = b >= 0x80000000u && b < top ? rd32(b + 0x160) : 0, ph = h >= 0x80000000u && h < top ? rd32(h + 0x54) : 0; if (ph < 0x10000u) return;
    float *P = (float *)(xrc_mem + ph + 0xd0), *V = (float *)(xrc_mem + h + 0x58), *A = (float *)(xrc_mem + b + 0x60), feet = A[13] - P[1], p[3] = { P[0], A[13], P[2] };
    static float safe[2][3], hold[3]; static double t_safe, t_gate, t_hold, last; static u32 was; static int first, away; double now = mad2_game_clock; const float *to = NULL; const char *why = ""; int area = mad2_ml.at;
    static int lg = -1; if (lg < 0) lg = getenv("MAD2_TRACE_AREA") != NULL;
    if (now < last - 1) { t_safe = t_gate = t_hold = 0; was = 0; first = away = 0; mad2_ml.at = 0; } last = now;          /* the clock starts again with every level */
    if (!was) { memcpy(safe[0], mad2_ml.a[0], 12); memcpy(safe[1], mad2_ml.a[0], 12); } was = who;
    if (!first && now > 3) { first = 1; const char *e = getenv("MAD2_MAD1AREA"); if (e && atoi(e) > 0 && atoi(e) < mad2_ml.na) { to = mad2_ml.a[area = atoi(e)]; why = "test"; } }
    static double tour = -1; static int nth; if (tour < 0) tour = getenv("MAD2_MAD1TOUR") ? atof(getenv("MAD2_MAD1TOUR")) : 0;
    if (tour > 0 && mad2_ml.na && (int)((now - 8) / tour) > nth) { nth++; to = mad2_ml.a[area = nth % mad2_ml.na]; why = "tour"; }
    if (now < t_hold) {                                                                                       /* a moment of standing still at the new place, until the ground there is awake */
        P[0] = hold[0]; P[1] = hold[1] + 0.05f - feet; P[2] = hold[2]; V[0] = V[2] = 0; V[1] = 0.05f; return;
    }
    static double doors = -1; static int nthd; if (doors < 0) doors = getenv("MAD2_MAD1DOORS") ? atof(getenv("MAD2_MAD1DOORS")) : 0;
    if (first == 1 && now < 4) nthd = 0;
    if (doors > 0 && (int)((now - 6) / doors) > nthd && nthd <= mad2_ml.nd) { int k = nthd++; to = k < mad2_ml.nd ? mad2_ml.d[k] : mad2_ml.end ? mad2_ml.e : NULL; why = k < mad2_ml.nd ? "test: into a doorway" : "test: to the end"; away = 1; }
    int in = -1;          /* the doorway the player stands in */
    for (int i = 0; i < mad2_ml.nd && in < 0; i++) {
        const float *d = mad2_ml.d[i]; float x = p[0] - d[0], z = p[2] - d[2], y = p[1] - d[1], a = x * d[3] + z * d[4], c = z * d[3] - x * d[4];
        if (y > -1 && y < d[5] && fabsf(a) < d[6] + .4f && fabsf(c) < d[7] + .4f) in = i;
    }
    if (in < 0) away = 1;          /* somebody who came out of a doorway stands in it or next to it: it works again after a step away from all of them */
    else if (!to && away && now > t_gate) { to = mad2_ml.d[in] + 8; area = mad2_ml.d_to[in]; why = "doorway"; away = 0; }
    if (mad2_ml.end && !to && now > t_gate) {
        float dx = p[0] - mad2_ml.e[0], dz = p[2] - mad2_ml.e[2], dy = p[1] - mad2_ml.e[1];
        if (dx * dx + dz * dz < 0.9f * 0.9f && dy > -1 && dy < 3) { t_gate = now + 2; if (mad2_ml_next()) { t_gate = now + 30; return; } if (lg) fprintf(stderr, "mad1level: the next level is not there yet\n"); }
    }
    for (int i = 0; i < mad2_ml.np && !to && now > t_gate; i++) {
        float dx = p[0] - mad2_ml.p[i][0], dz = p[2] - mad2_ml.p[i][2], dy = p[1] - mad2_ml.p[i][1];
        if (dx * dx + dz * dz < 0.9f * 0.9f && dy > -1 && dy < 3 && mad2_ml.to[i] >= 0 && mad2_ml.to[i] < mad2_ml.na) { to = mad2_ml.a[area = mad2_ml.to[i]]; why = "gate"; }
    }
    if (area >= mad2_ml.na || area < 0) area = 0;
    if (!to && p[1] < mad2_ml.low[area]) { to = safe[1]; why = "fell"; }
    if (to) {
        if (lg) fprintf(stderr, "mad1level: %s at %.1f: %.1f %.1f %.1f -> %.1f %.1f %.1f\n", why, now, p[0], p[1], p[2], to[0], to[1], to[2]);
        mad2_ml.at = area; memcpy(hold, to, 12); if (why[0] != 'f') { memcpy(safe[0], to, 12); memcpy(safe[1], to, 12); } t_hold = now + 0.25; t_gate = now + 1.5; t_safe = now; return;
    }
    if (now > t_safe + 0.7 && fabsf(V[1]) < 0.2f) {                                                           /* where the player last stood: the place before the last one, so not the edge itself */
        float lo[3] = { p[0], p[1] - 0.3f, p[2] }, up[3] = { p[0], p[1] + 0.3f, p[2] }, n[3];
        if (m1_ray(up, lo, n) < 1 && n[1] > 0.8f) { memcpy(safe[1], safe[0], 12); memcpy(safe[0], p, 12); t_safe = now; if (lg) fprintf(stderr, "mad1level: stands at %.1f %.1f %.1f\n", p[0], p[1], p[2]); }
    }
}
#endif
