/* The first game's script machine without the game: cc -m32 or 64, no graphics, no sound; writes what the scripts do.
 *   cc -g -O1 -o /dev/shm/x/mad1vm tools/test/mad1vm.c -lm && /dev/shm/x/mad1vm LEVEL SECONDS [SECOND:BUTTON ...] [auto=MS (Lemur Rave: hit every note so long after it appears)] [Variable=N ...] (MAD1_LEVELS=folder of the .stream files) */
#include <stdarg.h>
#include <strings.h>
#define M1_STEPS
#include "../../source/runtime/native_mad1vm.h"
static struct { float t0, len; } snd[8192]; static struct { float at; int p; } keys[256]; static int nkeys, quiet; static float now(void) { return g_mv.now * .001f; }
static void mvh_log(const char *s) { printf("%8.3f %s\n", now(), s); }
static void key(const char *a); static int autoplay;
static void mvh_spawned(M1Obj *o) { static const char *const b[] = {"SP_Note_X", "x", "SP_Note_Circle", "circle", "SP_Note_Triangle", "triangle", "SP_Note_Square", "square"}; int i; char t[64]; if (autoplay && o->proto) for (i = 0; i < 8; i += 2) if (!strcmp(b[i], o->name)) { snprintf(t, sizeof t, "%.3f:%s", now() + autoplay * .001f, b[i + 1]); key(t); } if (o->proto && !quiet) mv_log("+ %s %s#%d at %.0f %.0f %.0f%s%s", mv_kinds[o->kind], o->name, o->id, o->pos[0], o->pos[1], o->pos[2], g_mv.me ? " by " : "", g_mv.me ? g_mv.me->name : ""); }
static void mvh_removed(M1Obj *o) { if (o->proto && !quiet) mv_log("- %s %s#%d", mv_kinds[o->kind], o->name, o->id); }
static float sndlen(M1Obj *o) { const uint8_t *q; char *e = getenv("MAD1_SONG"); (void)q; if (strstr(o->name, "Rave_Music")) return e ? atof(e) : 120; return 1.5f; }
static void mvh_play_sound(M1Obj *o) { snd[o->id & 8191].t0 = now(); snd[o->id & 8191].len = sndlen(o); mv_log("sound %s (%s)", o->name, g_mv.me->name); }
static void mvh_stop_sound(M1Obj *o) { if (o) snd[o->id & 8191].len = 0; }
static float mvh_sound_time(M1Obj *o, int left) { float t = now() - snd[o->id & 8191].t0, l = snd[o->id & 8191].len; if (t > l) return 0; return left ? l - t : t; }
static uint32_t mvh_anim_ms(M1Obj *a, int k) { (void)a; (void)k; return 1000; }
static float mvh_button(int pad, int p) { int i; if (p == 27) return pad == 1; if (pad != 1) return 0; for (i = 0; i < nkeys; i++) if (keys[i].p == p && now() >= keys[i].at && now() < keys[i].at + .12f) return p > 14 ? 100 : 1; return 0; }
/* "T:>Name": from second T on the player walks straight to that actor (22 feet a second, no walls), "T:~Name" stops 6 feet before it, "T:=Name" puts them there */
static struct { float at; char n[48]; int jump; } way[64]; static int nway;
static void walk(int ms) { static int cur = -1; static M1Obj spot; M1Obj *p = g_mv.players->nit ? g_mv.players->it[0] : 0, *t; int i, k; float d[3], l; for (i = 0; i < nway; i++) if (now() >= way[i].at) { if (i > cur) { cur = i; mv_log("walk to %s", way[i].n); } } if (cur < 0 || !p || p->beh || !(t = sscanf(way[cur].n, "%f/%f/%f", spot.pos, spot.pos + 1, spot.pos + 2) == 3 ? &spot : mv_get(M1_ACTOR, way[cur].n))) return;          /* not during a kick */
    for (k = 0; k < 3; k++) d[k] = t->pos[k] - p->pos[k]; l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < (way[cur].jump == 2 ? 72 : 1)) return; p->face = atan2f(d[0], d[2]) * 57.29578f; l = way[cur].jump == 1 ? 1 : 22 * 12 * ms * .001f / l; if (l > 1) l = 1; for (k = 0; k < 3; k++) p->pos[k] += d[k] * l; }
/* solid figures stop the player: back to where he was before this tick (the messages of the touch are out by then) */
static void solid(M1Obj *p, const float *was)
{
    float now[3]; int i, in; if (!p || mv_dist(p->pos, was) > 60) return;
    for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *b = g_mv.actors->it[i]; if (b == p || b->kind != M1_ACTOR || b->state >= 2 || !mv_num(b->p[44]) || (mv_num(b->p[54]) && b->beh > 0) || !mv_meet(p, b)) continue;
        memcpy(now, p->pos, 12); memcpy(p->pos, was, 12); in = mv_meet(p, b); if (in) memcpy(p->pos, now, 12); /* inside already: let out */ }
}
static void key(const char *a) { char n[64]; int k; if (sscanf(a, "%f:%63[^\n]", &way[nway].at, n) == 2 && (*n == '>' || *n == '=' || *n == '~')) { way[nway].jump = *n == '=' ? 1 : *n == '~' ? 2 : 0; snprintf(way[nway++].n, 48, "%s", n + 1); return; } if (nkeys == 256) { memmove(keys, keys + 128, 128 * sizeof *keys); nkeys = 128; } if ( sscanf(a, "%f:%31s", &keys[nkeys].at, n) != 2) return; for (k = 1; mv_pad[k]; k++) if (!strcmp(mv_pad[k], n)) { keys[nkeys++].p = k; return; } printf("no button %s\n", n); }
static void mvh_size(M1Obj *o, float *wh) { (void)o; wh[0] = 100; wh[1] = 30; }
static M1Obj *cam_is; static float cam_t0, cam_t;
static void mvh_camera(M1Obj *c, int in, float t, int out, float u) { static M1Obj *was; (void)in; if (c && c->kind == M1_CAMERA) { cam_is = c; cam_t0 = now(); cam_t = (t > 0 ? t : 0) + (out && u > 0 ? u : 0); mv_global(M1_VAR, "camera")->ref = c; } if (c != was) mv_log("camera %s in %.2f s (%s)", c ? c->name : "-", t, g_mv.me->name); was = c; }
static float mvh_camera_value(M1Obj *c, int p) { float l; if (p == 17 || (c && c != cam_is)) return 0; l = cam_t - (now() - cam_t0); if (l < 0) l = 0; return p == 14 ? l : cam_t > 0 ? floorf(100 * (1 - l / cam_t)) : 0; }
static void mvh_player(M1Obj *a) { (void)a; }
static void mvh_changed(M1Obj *o, int p) { (void)o; (void)p; }
static int mvh_save_enabled(void) { return 0; }
static void mvh_save_write(void) { }
static int mvh_seen(M1Obj *a, M1Obj *b) { (void)a; (void)b; return 1; }
/* no world in here: the ground is as high as the nearest thing the level put somewhere (its markers stand on the ground), the target of a walk counts double; no walls */
static int mvh_own(M1Obj *o) { (void)o; return 0; }
static void mvh_hooks(M1Obj *o) { M1Obj *w = o->set[1]; int i; float h = o->face * .01745329f; for (i = 0; w && i < w->nit; i++) { M1Obj *p = w->it[i]; const uint8_t *q = p->hook; float x = mv_f32(q + 32), y = mv_f32(q + 36), z = mv_f32(q + 40); p->pos[0] = o->pos[0] + x * cosf(h) + z * sinf(h); p->pos[1] = o->pos[1] + y; p->pos[2] = o->pos[2] - x * sinf(h) + z * cosf(h); p->face = o->face; } }          /* no poses here: as if every joint were at the feet */
static int mvh_face(M1Obj *o) { (void)o; return 0; }
static float mvh_ground(M1Obj *o, float up)
{
    static float (*at)[3]; static int n; int i, l; const uint8_t *m; float g = o->pos[1], best = 1e30f, x, z, y, d; (void)up;
    if (!at) { at = malloc(g_mv.actors->nit * 12); for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *q = g_mv.actors->it[i]; m = q->kind == M1_ACTOR && q->data ? mv_set(q->data, q->ndata, "CSystemCommands", 1, 0, &l) : 0; if (m && l >= 64) { for (l = 0; l < 3; l++) at[n][l] = mv_f32(m + 48 + 4 * l); n++; } } }
    for (i = -1; i < n; i++) { const float *q = i < 0 ? o->dest : at[i]; if (i < 0 && !o->moving) continue; x = q[0] - o->pos[0]; z = q[2] - o->pos[2]; y = fabsf(q[1] - o->pos[1]); d = sqrtf(x * x + z * z) * (i < 0 ? .5f : 1) + (y > 200 ? y : 0); if (d < best) best = d, g = q[1]; }
    return g;
}
static float mvh_wall(M1Obj *o, const float *d, float *n) { (void)o; (void)d; (void)n; return 1; }
static uint8_t *rd(const char *l, int *n) { char p[512]; FILE *f; uint8_t *b; const char *d = getenv("MAD1_LEVELS"); snprintf(p, sizeof p, "%s/%s.stream", d ? d : "Madagascar/Game/Levels" /* the folder of the first game: MAD1_LEVELS */, l); f = fopen(p, "rb"); if (!f) { perror(p); exit(1); } fseek(f, 0, 2); *n = (int)ftell(f); rewind(f); b = malloc(*n); if (fread(b, 1, *n, f) != (size_t)*n) exit(1); fclose(f); return b; }
/* the file of a figure's model: its settings name a CTFBModel object, that one names the file */
static const uint8_t *g_level; static int g_levellen;
static const char *mname(M1Obj *o)
{
    int l, n, i, j, k; uint8_t g[16]; const uint8_t *q, *b, *m = o->data ? mv_set(o->data, o->ndata, "CProtoActor", 2, 0, &l) : 0; if (!m || l < 44 || !mv_guidtext(m + 4, g)) return "-";
    for (i = 0; i + 12 <= g_levellen; i += 12 + n) { n = (int)mv_u32(g_level + i + 4); b = g_level + i + 12; if (mv_u32(g_level + i) != 0x704 || n < 60 || strcmp((const char *)b + 12, "CTFBModel")) continue;
        for (j = 4; j + 8 <= n; j += (int)mv_u32(b + j)) { if (mv_u32(b + j) < 8) break; if (mv_u32(b + j + 4) != 0x40000000u || memcmp(b + j + 8, g, 16)) continue;
            for (k = 0; (q = mv_set(b, n, "CSystemCommands", 0, k, &l)); k++) for (int c = 0; c < g_mvnf; c++) if (l >= 16 && !memcmp(g_mvf[c].guid, q, 16) && !strcmp(g_mvf[c].type, "rwID_CLUMP")) return g_mvf[c].name;
            return "no file"; } }
    return "not found";
}
int main(int c, char **v)
{
    int n, i; float end = c > 2 ? atof(v[2]) : 10; uint8_t *b; if (c < 2) return 1; srand(1); g_mv.trace = getenv("MAD1_TRACE") ? atoi(getenv("MAD1_TRACE")) : 0; quiet = getenv("MAD1_QUIET") != 0; mv_watch = getenv("MAD1_WATCH");
    for (i = 3; i < c; i++) if (!strncmp(v[i], "auto=", 5)) autoplay = atoi(v[i] + 5); else if (!strchr(v[i], '=') || strstr(v[i], ":=")) key(v[i]);
    b = rd("global", &n); mv_load(b, n, 0); g_level = b = rd(v[1], &n); g_levellen = n; if (!mv_load(b, n, 1)) return puts("cannot read the level");
    for (i = 3; i < c; i++) { char *e = strchr(v[i], '='); if (e && !strstr(v[i], ":=")) { *e = 0; mv_setvar(v[i], mv_int(atoi(e + 1))); } }
    mvh_log("start"); while (now() < end) { int ms = i++ % 3 == 0 ? 16 : 17; { float before[3]; M1Obj *w = g_mv.players && g_mv.players->nit ? g_mv.players->it[0] : 0; if (w) memcpy(before, w->pos, 12); walk(ms); { static float was[3]; M1Obj *q; mv_wpos = g_mv.players->nit ? g_mv.players->it[0] : 0; if (mv_wpos) memcpy(mv_wp, mv_wpos->pos, 12); mv_tick(ms); if (w) solid(w, before); q = g_mv.players->nit ? g_mv.players->it[0] : 0; if (q) { if (mv_dist(was, q->pos) > 60) mv_log("player jumped from %.0f %.0f %.0f to %.0f %.0f %.0f", was[0], was[1], was[2], q->pos[0], q->pos[1], q->pos[2]); memcpy(was, q->pos, 12); } } } }
    { int a = 0, k; for (k = 0; k < g_mv.actors->nit; k++) a += g_mv.actors->it[k]->kind == M1_ACTOR && g_mv.actors->it[k]->state < 2; printf("%d scripts, %d actors running, %d of %d things, %d unknown ops, %d slides\n", g_mv.nscripts, a, g_mv.actors->nit, g_mv.nobj, g_mv.unknown, g_mv.nsl); }
    for (i = 0; i < g_mv.players->nit; i++) { M1Obj *o = g_mv.players->it[i]; printf("player %s at %.0f %.0f %.0f, behaviour %d, box %g %g %g\n", o->name, o->pos[0], o->pos[1], o->pos[2], o->beh, mv_num(o->p[36]), mv_num(o->p[37]), mv_num(o->p[38])); }
    if (getenv("MAD1_NEAR")) { float x, y, z, r; if (sscanf(getenv("MAD1_NEAR"), "%f,%f,%f,%f", &x, &y, &z, &r) == 4) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; float d; if (!o || o->kind != M1_ACTOR || o->proto) continue; d = sqrtf((o->pos[0] - x) * (o->pos[0] - x) + (o->pos[1] - y) * (o->pos[1] - y) + (o->pos[2] - z) * (o->pos[2] - z)); if (d < r) printf("near %s: %.0f units, at %.0f %.0f %.0f, state %d, script %s, box %g %g %g\n", o->name, d, o->pos[0], o->pos[1], o->pos[2], o->state, o->script ? o->script->name : "-", mv_num(o->p[36]), mv_num(o->p[37]), mv_num(o->p[38])); } }
    if (getenv("MAD1_BODIES")) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; int l; const uint8_t *m, *w; if (o->kind != M1_ACTOR || o->proto) continue; m = mv_set(o->data, o->ndata, "CProtoActor", 2, 0, &l); l = m && l > 44 && m[4] == '{'; { int n; w = mv_set(o->data, o->ndata, "CProtoActor", 1, 0, &n) + 0x40; }
        #define P(k) mv_num(o->p[k])
        #define I(k) (int)mv_u32(w + (k))
        printf("body %-28s model %d type %g ground %g turn %g accel %g decel %g air %g turn %g accel %g decel %g up %g %g down %g %g jump %g box %g %g %g at %g %g %g solid %g wall %g mesh %g weight %g bounce %g; slow over %.1f, fast over %.1f, rates %d-%d %d-%d %d-%d\n", o->name, l, P(18), P(14), P(15), P(16), P(17), P(19), P(20), P(21), P(22), P(26), P(27), P(28), P(29), P(24),
            P(36), P(37), P(38), P(33), P(34), P(35), P(44), P(45), P(53), P(31), P(32), mv_f32(w + 0x78), mv_f32(w + 0x7c), I(0x80), I(0x84), I(0x88), I(0x8c), I(0x90), I(0x94)); }
    if (getenv("MAD1_CAMERAS")) for (i = 0; i < 4096; i++) for (M1Obj *o = g_mv.hash[i]; o; o = o->next) { if (o->kind != M1_CAMERA) continue; printf("camera %-32s from %-20s", o->name, o->rp[0] ? o->rp[0]->name : "-"); for (int k = 2; k < 17; k++) printf(" %d:%g", k, mv_num(o->p[k])); puts(""); }
    if (getenv("MAD1_FIELDS")) for (i = 0; i < 4096; i++) for (M1Obj *o = g_mv.hash[i]; o; o = o->next) if (o->kind == M1_SPRITE && !strcmp(o->name, getenv("MAD1_FIELDS"))) for (int f = 1; f < 0x24; f++) { int l; const uint8_t *q = mv_set(o->data, o->ndata, "SpriteObject", f, 0, &l); if (!q || l <= 0) continue; printf("field %02x (%d):", f, l); if (l > 3 && q[0] > 31 && q[1] > 31 && q[2] > 31) printf(" %.40s", (const char *)q); else for (int k = 0; k + 4 <= l && k < 32; k += 4) printf(" %d/%g", (int)mv_u32(q + k), mv_f32(q + k)); puts(""); }
    if (getenv("MAD1_LOCALS")) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind != M1_ACTOR || !o->loc || !o->script) continue; for (int k = 0; k < o->script->nloc; k++) if (o->loc[k] && strstr(o->script->loc[k], getenv("MAD1_LOCALS"))) printf("local %s of %s: %s = %g\n", o->state < 2 ? "awake" : "asleep", o->name, o->script->loc[k], mv_num(o->loc[k]->val)); }
    if (getenv("MAD1_PROPS")) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind != M1_ACTOR || strcmp(o->name, getenv("MAD1_PROPS"))) continue; printf("props of %s:", o->name); for (int k = 14; k < 52; k++) printf(" %d:%g", k, mv_num(o->p[k])); puts(""); }
    if (getenv("MAD1_SPRITES")) for (i = 0; i < 4096; i++) for (M1Obj *o = g_mv.hash[i]; o; o = o->next) { if (o->kind != M1_SPRITE || !mv_num(o->p[7])) continue; int l; const uint8_t *q = mv_set(o->data, o->ndata, "SpriteObject", 0x15, 0, &l); printf("seen %-32s at %.0f %.0f kind %u content %g parent %s, flags %x\n", o->name, mv_num(o->p[2]) , o->p[2].xy[1], mv_u32(mv_set(o->data, o->ndata, "SpriteObject", 1, 0, &l)), mv_num(o->p[1]), q ? (const char *)q : "-", mv_u32(mv_set(o->data, o->ndata, "SpriteObject", 0x16, 0, &l))); }
    if (getenv("MAD1_SCRIPT")) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind == M1_ACTOR && o->script && !strncasecmp(o->script->name, getenv("MAD1_SCRIPT"), strlen(getenv("MAD1_SCRIPT")))) printf("uses it: %-28s at %.0f %.0f %.0f face %.0f, box %g %g %g at %g %g %g, jump coast %g, solid %g, state %d, model %d <%s>, colours %x/%d %x/%d tint %x/%x, wall %g fall %g/%g\n", o->name, o->pos[0], o->pos[1], o->pos[2], o->face, mv_num(o->p[36]), mv_num(o->p[37]), mv_num(o->p[38]), mv_num(o->p[33]), mv_num(o->p[34]), mv_num(o->p[35]), mv_num(o->p[25]), mv_num(o->p[44]), o->state, o->body, mname(o), o->p[42].i, o->p[42].t, o->p[43].i, o->p[43].t, o->p[55].i, o->p[55].t, mv_num(o->p[45]), mv_num(o->p[28]), mv_num(o->p[29])); }
    if (getenv("MAD1_MOVING")) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; float x, z; if (o->kind != M1_ACTOR || o->state >= 2 || !o->moving) continue; x = o->dest[0] - o->pos[0]; z = o->dest[2] - o->pos[2];
        printf("moving %-26s behaviour %d: to %.0f %.0f %.0f, %.1f ft to go flat, %.1f up, face %.0f (way %.0f), speed %.1f %.1f %.1f, air %d, body %d, type %g, top %g turn %g accel %g/%g, frozen %d\n", o->name, o->beh, o->dest[0], o->dest[1], o->dest[2], sqrtf(x * x + z * z) / 12, (o->dest[1] - o->pos[1]) / 12, o->face, atan2f(x, z) * 57.29578f, o->p[7].v[0] / 12, o->p[7].v[1] / 12, o->p[7].v[2] / 12, o->air, o->body, mv_num(o->p[18]), mv_num(o->p[14]), mv_num(o->p[15]), mv_num(o->p[16]), mv_num(o->p[17]), o->frozen); }
    if (getenv("MAD1_RANGES")) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind == M1_ACTOR && !o->proto) printf("range %g + %g %s script %s\n", mv_num(o->p[11]), mv_num(o->p[12]), o->name, o->script ? o->script->name : "-"); }
    if (getenv("MAD1_SOUNDS")) for (i = 0; i < 4096; i++) for (M1Obj *o = g_mv.hash[i]; o; o = o->next) if (o->kind == M1_SOUND && o->data) { int k, l; const uint8_t *q; printf("snd %s", o->name); for (k = 0; k < 24; k++) { q = mv_set(o->data, o->ndata, "CTFBSound", k, 0, &l); if (q && l == 4) printf(" %d=%d", k, (int)mv_u32(q)); } printf("\n"); }
    if (getenv("MAD1_SHOWN")) { M1Obj *w = mv_get(M1_SET, "active"); for (i = 0; w && i < w->nit; i++) { M1Obj *o = w->it[i]; if (o->kind == M1_SPRITE && mv_num(o->p[7])) printf("shown %s: at %g %g scale %g %g tint %d %d %d %d priority %g\n", o->name, o->p[2].xy[0], o->p[2].xy[1], o->p[3].xy[0], o->p[3].xy[1], o->p[5].c[0], o->p[5].c[1], o->p[5].c[2], o->p[5].c[3], mv_num(o->p[9])); } }
    if (getenv("MAD1_VARS")) { char *t = strtok(getenv("MAD1_VARS"), ";"); for (; t; t = strtok(0, ";")) { M1Obj *o = mv_get(M1_VAR, t); if (o) printf("%s = %g\n", t, mv_num(o->val)); if ((o = mv_get(M1_ACTOR, t))) printf("actor %s: state %d, behaviour %d, at %.0f %.0f %.0f, activation %g %g, stale %d, frozen %d, waits %d, teleport %u ms since %u, clock stopped %u\n", t, o->state, o->beh, o->pos[0], o->pos[1], o->pos[2], mv_num(o->p[11]), mv_num(o->p[12]), o->stale, o->frozen, o->wait, o->gms, o->gt0, o->stopped); if ((o = mv_get(M1_SPRITE, t))) printf("picture %s: visible %g, tint %d %d %d %d, at %g %g, scale %g %g, priority %g\n", t, mv_num(o->p[7]), o->p[5].c[0], o->p[5].c[1], o->p[5].c[2], o->p[5].c[3], o->p[2].xy[0], o->p[2].xy[1], o->p[3].xy[0], o->p[3].xy[1], mv_num(o->p[9])); } }
    return 0;
}
