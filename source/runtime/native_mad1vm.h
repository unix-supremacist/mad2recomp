/* The script machine of the first game (Madagascar, 2005): runs the scripts of a level's .stream file as they are. Plain C, no game and no graphics in here: what happens to
 * models, sprites, sounds and the player is done by the host functions mvh_*. Formats and rules: MAD1-PORT-NOTES.md, "Script format and run rules".
 * Test without the game: tools/test/mad1vm.c. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { M1_ACTOR = 1, M1_SPRITE, M1_SOUND, M1_CAMERA, M1_PARTICLE, M1_LIGHT, M1_MESSAGE, M1_CONTROLLER, M1_MISC, M1_VAR, M1_SET, M1_BEHAVIOR };
typedef struct { uint8_t t; union { int32_t i; float f; float xy[2]; uint8_t c[4]; float v[3]; }; } M1Val;          /* t: 0 int, 0x10 float, 0x20 colour rgba, 0x30 x/y, 0x40 position, 0x50 speed; both in units (12 = 1 foot) */
typedef struct M1Obj M1Obj;
typedef struct { uint8_t op; uint8_t len; uint32_t flags; const uint8_t *d; } M1Rec;
typedef struct { char name[64]; M1Rec *r; int n; char **ext, **loc; int next, nloc; M1Obj **bind; int *behpc; uint8_t *opmap; } M1Script;
typedef struct { M1Obj *who; int msg; float value; float pos[3]; uint32_t at; } M1Msg;
struct M1Obj {
    int kind, base; char name[64]; M1Obj *proto, *next, *owner;          /* base: what a variable or a set holds */
    M1Val val; M1Obj *ref, *place; M1Val *arr; int narr;                          /* variable; place: where the figure was when it was put in ("last in $X"); on a place itself: itself */
    M1Obj **it; int nit, cap, ver;                                             /* set */
    M1Val p[64]; M1Obj *set[4], *rp[2];                                          /* properties by number; sets among them (waypoints, attach points, clones, turrets) */
    M1Script *script; M1Obj **loc; int state, started, beh, stale; M1Msg *in; int nin, incap;
    float pos[3], face, tilt, roll, dest[3]; int moving, drive;
    int anim, animdone; uint32_t animt; const uint8_t *data; int ndata; M1Obj *who[8]; int whon, many;          /* many: may overlap itself */
             /* a sound: who started it last (self and script owner) */
    M1Obj *rset, *rnode; int rdir, rver;          /* the group of markers being walked along, the next one, the way round */
    uint32_t stopped, lost;          /* the figure's own clock for its slides: stands still while it is frozen or waits (0x435ac0, 0x429c37) */
    int host2, pad;          /* a player: 1 = with a controller, 0 = "no controller" */
    int body, air; float coast, vwas, bat[3];          /* body: it has a model, so it falls, runs and bumps (mv_body); air: not on the ground; coast: seconds it still goes up; bat: where the body step left it */
    const uint8_t *mat; float was[3];          /* the level file's matrix (a box without a model stands like this); place at the last look for touches */
    int areq; float arate, tdiff; uint32_t left; const uint8_t *gait; M1Val *amap;          /* animation: what a script asked for in this tick (0 nothing, else number + 1), its pace, the turn under way in degrees, when it left the ground or landed, the figure's own table animation -> animation */
    struct M1Home { float pos[3], face, tilt, roll; M1Val p[64]; } *home;          /* a placed figure as the level file has it */
    M1Val gone[2];          /* "Global" and "Level Placement Removed", a mark of each figure: removed with it, it is not among [dead], so "reset everybody" leaves it alone (0x42f470, 0x437e93) */
    const uint8_t *hook; M1Obj *hookof, *att; uint32_t hooked;          /* an attach point: its 64 bytes in the model object and whose it is; att: the point this figure hangs on (0x426460); hooked: when its points were last placed */
    int cur;          /* a variable: the engine's name "behavior" = the behaviour the running script is in */
    int id, follows, wait, frozen; uint32_t frozenat; uint32_t gt0, gms; float gfrom[3], gto[3]; void *host;          /* g*: a teleport that takes time */          /* wait: somebody else directs this one, its own script leaves out its next turn */
             /* follows: a picture shown and hidden with its parent */
};
typedef struct { M1Obj *o; M1Val *v; int comp; int p; } M1Slot;           /* where a reference points: an object, or a value of one (comp >= 0: one part of it) */
struct M1Obj; static uint32_t mv_clock(const struct M1Obj *o);
typedef struct { M1Slot s; M1Val a, b; uint32_t t0, ms; int eout, ein; const M1Rec *by; M1Obj *self; } M1Slide;
typedef struct {
    M1Obj *all; int nobj; M1Obj *hash[4096]; uint32_t now, last; M1Script *scripts[512]; int nscripts; int mode[5], level;          /* game mode: 0 cutscene, 1 one that can be skipped, 2 play, 3 pause; a pause in a cutscene goes one level up */ uint8_t *file; int nfile;
    M1Obj *self, *ctl, *each, *found, *me; M1Obj *subset; M1Msg *msg; M1Script *sc; int pc; M1Slide sl[512]; int nsl; M1Obj *players, *actors; int unknown; int trace; M1Obj *garbage;
    M1Obj *gvar[128]; int ngvar;          /* the value variables of global.stream, in file order: what a memory card save holds */
} M1Vm;
static M1Vm g_mv;

/* ---- the host ---- */
static void mvh_spawned(M1Obj *o);                                        /* something appeared (actor, sprite, particle) */
static void mvh_removed(M1Obj *o);
static void mvh_play_sound(M1Obj *snd); static void mvh_stop_sound(M1Obj *snd); static float mvh_sound_time(M1Obj *snd, int left);
static uint32_t mvh_anim_ms(M1Obj *actor, int anim);                      /* length; 0 = the model has none */
static float mvh_button(int pad, int prop);                                /* pad 1 or 2; prop 1.. = M1_PAD; buttons 0/1, sticks 0..100, 27 = connected */
                                                                           static void mvh_size(M1Obj *sprite, float *wh); static void mvh_camera(M1Obj *cam, int in, float tin, int out, float tout); static float mvh_camera_value(M1Obj *cam, int prop);
static void mvh_player(M1Obj *actor); static void mvh_changed(M1Obj *o, int prop); static void mvh_log(const char *s); static int mvh_seen(M1Obj *a, M1Obj *b);
static int mvh_save_enabled(void);                                         /* the host has a memory card (a story level's save file) */
static void mvh_save_write(void);                                          /* write the value variables of global.stream to it */
static int mvh_own(M1Obj *o);                                             /* the game itself moves this figure (the player's body); 2 = and it is told to run */
static void mvh_hooks(M1Obj *o);                                           /* puts the attach points of a figure where its joints are now */
static int mvh_face(M1Obj *o);                                            /* it stands on ground that tells it so (water, slippery) */
static float mvh_ground(M1Obj *o, float up);                              /* height of the ground under the figure, looked for from `up` above its feet; under -1e29: none */
static float mvh_wall(M1Obj *o, const float *d, float *n);                /* how much of the way d (flat) is free for its middle, 0..1, and which way the wall there faces */

static const char *const mv_opn[] = {"comment", "set value", "check value", "inc value", "dec value", "set reference", "check reference", "change membership", "check membership", "create variable", "control", "spawn actor", "find variable",
    "for each", "loop value", "find subset", "play animation", "slide value", "send message", "check message", "displace", "move to", "move from", "turn to", "teleport to", "use camera", "reset", "remove", "set behavior", "if/else", "print",
    "play sound", "stop sound", "cut-scene", "run as player", "check fov", 0};
enum { O_COMMENT, O_SET, O_CHECK, O_INC, O_DEC, O_SETREF, O_CHECKREF, O_MEMBER, O_CHECKMEMBER, O_VAR, O_CONTROL, O_SPAWN, O_FIND, O_EACH, O_LOOP, O_SUBSET, O_ANIM, O_SLIDE, O_SEND, O_CHECKMSG, O_DISPLACE, O_MOVETO, O_MOVEFROM, O_TURN,
    O_TELEPORT, O_CAMERA, O_RESET, O_REMOVE, O_BEHAVIOR, O_IF, O_PRINT, O_PLAY, O_STOP, O_CUT, O_PLAYER, O_FOV, O_BLOCK = 255 };
static const char *const mv_pad[] = {"", "circle", "triangle", "x", "square", "select", "start", "l1", "r1", "l2", "r2", "left", "right", "up", "down", "aleft", "aright", "aup", "adown", 0};
static const char *const mv_kinds[] = {"", "actor", "sprite", "sound", "camera", "particle", "light", "message", "controller", "misc", "value", "set", "behavior"};

static void mv_log(const char *f, ...) { char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); mvh_log(b); }
static uint32_t mv_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static float mv_f32(const uint8_t *p) { float v; memcpy(&v, p, 4); return v; }
static int mv_kind(const char *t) { int k; for (k = 1; k <= M1_CONTROLLER; k++) if (!strcmp(t, mv_kinds[k])) return k; if (!strcmp(t, "behavior")) return M1_BEHAVIOR;
    return !strcmp(t, "value") || !strcmp(t, "2D") || !strcmp(t, "angle") || !strcmp(t, "position") || !strcmp(t, "color") ? M1_VAR : M1_MISC; }
static unsigned mv_hash(int kind, const char *n) { unsigned h = kind * 7919u; for (; *n; n++) h = h * 33 ^ (unsigned)(*n >= 'A' && *n <= 'Z' ? *n + 32 : *n); return h & 4095; }

/* ---- objects ---- */
static M1Obj *mv_new(int kind, const char *name)
{
    M1Obj *o = (M1Obj *)calloc(1, sizeof *o); o->kind = kind; snprintf(o->name, sizeof o->name, "%s", name); o->id = ++g_mv.nobj; o->beh = -1; return o;
}
static M1Obj *mv_get(int kind, const char *name) { M1Obj *o; for (o = g_mv.hash[mv_hash(kind, name)]; o; o = o->next) if (o->kind == kind && !strcasecmp(o->name, name)) return o; return 0; }
static M1Obj *mv_global(int kind, const char *name) { M1Obj *o = mv_get(kind, name); unsigned h; if (o) return o; o = mv_new(kind, name); h = mv_hash(kind, name); o->next = g_mv.hash[h]; g_mv.hash[h] = o; return o; }
static M1Obj *mv_newset(int base, const char *name) { M1Obj *s = mv_new(M1_SET, name); s->base = base; return s; }
static int mv_in(M1Obj *s, M1Obj *o) { int i; if (s) for (i = 0; i < s->nit; i++) if (s->it[i] == o) return i + 1; return 0; }
static void mv_put(M1Obj *s, M1Obj *o) { s->ver++; if (s->nit == s->cap) s->it = (M1Obj **)realloc(s->it, (s->cap = s->cap ? s->cap * 2 : 8) * sizeof *s->it); s->it[s->nit++] = o; }
static void mv_add(M1Obj *s, M1Obj *o) { if (s && o && !mv_in(s, o)) mv_put(s, o); }
static void mv_drop(M1Obj *s, M1Obj *o) { if (s) s->ver++; int k = mv_in(s, o); if (k) { memmove(s->it + k - 1, s->it + k, (s->nit - k) * sizeof *s->it); s->nit--; } }
/* a found group is kept in ascending order of what was compared, so "first in subset" = the nearest (0x43ca30) */
static void mv_addkey(M1Obj *s, M1Obj *o, float key, float **keys) { int i, n = s->nit; mv_add(s, o); if (s->nit == n) return; *keys = (float *)realloc(*keys, s->nit * sizeof **keys); for (i = s->nit - 1; i > 0 && (*keys)[i - 1] > key; i--) { s->it[i] = s->it[i - 1]; (*keys)[i] = (*keys)[i - 1]; } s->it[i] = o; (*keys)[i] = key; }
static M1Obj *mv_pick(M1Obj *s, int how) { return !s || !s->nit ? 0 : how == 1 ? s->it[0] : how == 2 ? s->it[s->nit - 1] : s->it[(unsigned)rand() % s->nit]; }
static const uint8_t *mv_set(const uint8_t *b, int n, const char *cls, uint32_t key, int nth, int *len); static int mv_guidtext(const uint8_t *t, uint8_t *g);
static uint8_t *mv_lvl; static int mv_nlvl;
/* The attach points of a figure: places on joints of its model ("CTFBModel" set 5, 64 bytes each: 1 kind (0 = these), 3 index, 4 joint, 7 heading, 8-10 offset, 11 roll, 12 pitch; 0x42e2a0). Matrix: roll, pitch, heading, offset, then the joint's, then the figure's (0x40a4c0). */
static void mv_hooks(M1Obj *o, M1Obj *set)
{
    int l, k, i; const uint8_t *q = o->data ? mv_set(o->data, o->ndata, "CProtoActor", 2, 0, &l) : 0; uint8_t g[16]; if (!q || l < 41 || !mv_guidtext(q + 4, g)) return;
    for (k = 0; k + 12 <= mv_nlvl; k += 12 + (int)mv_u32(mv_lvl + k + 4)) {
        const uint8_t *b = mv_lvl + k + 12, *m; int n = (int)mv_u32(mv_lvl + k + 4), mine = 0; if (mv_u32(mv_lvl + k) != 0x704 || n < 60 || strcmp((const char *)b + 12, "CTFBModel")) continue;
        for (i = 4; i + 8 <= n && (int)mv_u32(b + i) >= 8 && !mine; i += (int)mv_u32(b + i)) if (mv_u32(b + i + 4) == 0x40000000u && i + 24 <= n) { mine = memcmp(b + i + 8, g, 16) ? -1 : 1; }
        if (mine != 1) continue;
        for (i = 0; (m = mv_set(b, n, "CTFBModel", 5, i, &l)); i++) for (; l >= 64; l -= 64, m += 64) if (!mv_u32(m + 4)) { M1Obj *p = mv_new(M1_ACTOR, "attach point"); p->state = 2; p->stale = 1; p->hook = m; p->hookof = o; p->p[1].i = (int)mv_u32(m + 12); mv_add(set, p); }
        return;
    }
}
static M1Obj *mv_propset(M1Obj *o, int p)
{
    int k = -1, base = o->kind;
    if (o->kind == M1_ACTOR) { k = p == 2 ? 0 : p == 9 ? 1 : p == 13 ? 2 : p == 56 ? 3 : -1; if (k == 0 || k == 1) base = M1_ACTOR; }
    if (o->kind == M1_SPRITE && p == 8) k = 2;
    if (o->kind == M1_PARTICLE && p == 5) k = 2;
    if (k < 0) return 0;
    if (!o->set[k]) o->set[k] = mv_newset(base, ((const char *[]){"waypoints", "attach points", "clones", "turrets"})[k]), k == 1 ? mv_hooks(o, o->set[k]) : (void)0;
    if (k == 1 && o->set[k]->nit && o->hooked != g_mv.now + 1) { o->hooked = g_mv.now + 1; mvh_hooks(o); }
    return o->set[k];
}

/* ---- values ---- */
static M1Val mv_int(int i) { M1Val v; memset(&v, 0, sizeof v); v.i = i; return v; }
static M1Val mv_flt(float f) { M1Val v; memset(&v, 0, sizeof v); v.t = 0x10; v.f = f; return v; }
static float mv_len(float x, float y, float z) { return sqrtf(x * x + y * y + z * z); }
static float mv_wrap(float a) { a = fmodf(a, 360); return a > 180 ? a - 360 : a < -180 ? a + 360 : a; }
/* as a number a position is its distance from the running actor in feet, a speed is its length in feet a second */
static float mv_num(M1Val v)
{
    const float *q = g_mv.self ? g_mv.self->pos : v.v; switch (v.t) { case 0x10: return v.f; case 0x20: return (float)v.c[3]; case 0x30: return v.xy[0]; case 0x40: return mv_len(v.v[0] - q[0], v.v[1] - q[1], v.v[2] - q[2]) / 12; case 0x50: return mv_len(v.v[0], v.v[1], v.v[2]) / 12; } return (float)v.i;
}
static float mv_head(float a) { a = fmodf(a, 360); return a < 0 ? a + 360 : a; }          /* scripts read every heading as 0 ... 360 (0x42b8f0, 0x42abd0, 0x4404c0, camera 0x41e6d0) */
/* the parts of a position (k: 4 heading from me, 5 pitch from me, 6 horizontal, 7 vertical distance, 8 distance in the view) or of a speed */
static float mv_vec(const float *a, const float *from, int k)
{
    float x = a[0] - from[0], y = a[1] - from[1], z = a[2] - from[2], h = sqrtf(x * x + z * z); return k == 4 ? mv_head(atan2f(x, z) * 57.29578f) : k == 5 ? atan2f(y, h) * 57.29578f : k == 6 ? h / 12 : k == 7 ? y / 12 : mv_len(x, y, z) / 12;
}
static const float mv_zero[3];
static int g_mv_ang;                                                                    /* an angle is wanted: 1 heading, 2 pitch; a position then means the direction from me to it */
static int mv_cmp(float a, int rel, float b) { float d = a - b; switch (rel) { case 0: return d < .0001f; case 1: return d <= .0001f && d >= -.0001f; case 2: return d >= -.0001f; case 3: return d < -.0001f; case 4: return d > .0001f; case 5: return d > .0001f || d < -.0001f; } return 0; }
static M1Val mv_part(M1Val v, int c) { if (v.t == 0x20) return mv_int(v.c[c & 3]); if (v.t == 0x30) return mv_flt(v.xy[c & 1]); if (v.t == 0x40) return mv_flt(v.v[c > 2 ? 2 : c]); return v; }

/* the live value of a property (some are asked from the host) */
static M1Val mv_read(M1Slot *s)
{
    M1Val v; M1Obj *o = s->o;
    if (!s->v) {
        if (!o) return mv_int(0);
        if (o->kind == M1_SET) return mv_int(o->nit);
        if (o->kind == M1_ACTOR || o->kind == M1_PARTICLE) { v.t = 0x40; memcpy(v.v, o->pos, 12); return v; }
        return mv_int(1);
    }
    if (s->comp >= 100) {                                                                /* a part of a position or a speed */
        const float *q = s->p ? s->v->v : o->pos, *me = g_mv.self ? g_mv.self->pos : q; int k = s->comp - 100; if (s->p && s->v->t == 0x50) { k += 3; me = mv_zero; } else if (s->p) k += 3;
        return mv_flt(k == 1 ? mv_head(o->face) : k == 2 ? o->tilt : k == 3 ? o->roll : mv_vec(q, me, k));
    }
    if (o && s->p) {
        if (o->kind == M1_SOUND && s->p >= 3) {          /* 3 percent complete (100 = not playing), 4 seconds left; only for the figure that started it (0x418750, 0x418860) */
            float left = 0, gone; int i, mine = 0; for (i = 0; i < 8; i++) if (g_mv.self && o->who[i] == g_mv.self) mine = 1; if (mine) left = mvh_sound_time(o, 1);
            if (s->p == 4) return mv_flt(left); if (left <= 0) return mv_int(100); gone = mvh_sound_time(o, 0); return mv_int((int)(gone * 100 / (gone + left) + .5f)); }
        if (o->kind == M1_CONTROLLER) return mv_flt(mvh_button(atoi(o->name + strcspn(o->name, "0123456789")), s->p));
        if (o->kind == M1_SPRITE && s->p == 7 && o->follows) return mv_int(0);          /* as the first game (413c80): scripts that hide "everything visible" must not touch these */
        if (o->kind == M1_SPRITE && s->p == 10) { v.t = 0x30; mvh_size(o, v.xy); return s->comp >= 0 ? mv_part(v, s->comp) : v; }
        if (o->kind == M1_CAMERA && (s->p == 13 || s->p == 14 || s->p == 17)) return mv_flt(s->p == 17 ? mv_head(mvh_camera_value(o, 17)) : mvh_camera_value(o, s->p));
        if (o->kind == M1_ACTOR && (s->p == 5 || s->p == 6)) return mv_flt(mv_head(o->face));
        if (o->kind == M1_ACTOR && s->p == 8) { float g; if (!o->body || o->state >= 2 || !o->air) return mv_flt(0); g = mvh_ground(o, 18); if (g < -1e29f) return mv_flt(9999); g = o->pos[1] - g; return mv_flt((g < .25f ? .25f : g) / 12); }          /* how high over the ground, 0x42a1a0 */
    }
    return s->comp >= 0 ? mv_part(*s->v, s->comp) : *s->v;
}
static void mv_memcard_changed(M1Obj *o, int p);
static void mv_write(M1Slot *s, M1Val v)
{
    M1Obj *o = s->o;
    if (!s->v) { if (o && (o->kind == M1_ACTOR || o->kind == M1_PARTICLE) && v.t == 0x40) { memcpy(o->pos, v.v, 12); mvh_changed(o, 0); } return; }
    if (s->comp >= 100) {
        float f = mv_num(v); int k = s->comp - 100; if (!s->p) { if (k == 1) o->face = f; else if (k == 2) o->tilt = f; else if (k == 3) o->roll = f; mvh_changed(o, 0); }
        else if (s->v->t == 0x50) { float *q = s->v->v, h = sqrtf(q[0] * q[0] + q[2] * q[2]), a = h > 0 ? atan2f(q[0], q[2]) : o->face * .01745329f; if (k == 4) q[1] = f * 12; else if (k == 3 || k == 1) { if (k == 1) a = f * .01745329f; else h = f * 12; q[0] = sinf(a) * h; q[2] = cosf(a) * h; } mvh_changed(o, s->p); }
        return;
    }
    if (s->v->t == 0x50 && v.t < 0x40) {                                                  /* a speed set to a number keeps its direction */
        float *q = s->v->v, l = mv_len(q[0], q[1], q[2]), f = mv_num(v) * 12; int k; if (l > .001f) for (k = 0; k < 3; k++) q[k] *= f / l; else { q[0] = sinf(o->face * .01745329f) * f; q[1] = 0; q[2] = cosf(o->face * .01745329f) * f; } mvh_changed(o, s->p); return;
    }
    if (s->v->t >= 0x40 && v.t < 0x40 && s->p) return;
    if (s->v->t == 0x50 && v.t == 0x40) v.t = 0x50;
    if (s->comp >= 0) {
        if (s->v->t == 0x20) { float f = mv_num(v); s->v->c[s->comp & 3] = f < 0 ? 0 : f > 255 ? 255 : (uint8_t)f; } else if (s->v->t == 0x30) s->v->xy[s->comp & 1] = mv_num(v); else if (s->v->t == 0x40) s->v->v[s->comp > 2 ? 2 : s->comp] = mv_num(v); else *s->v = v;
    } else if (o && s->p && (s->v->t == 0x20 || s->v->t == 0x30) && s->v->t != v.t) { if (s->v->t == 0x30) s->v->xy[0] = s->v->xy[1] = mv_num(v); else if (v.t == 0) memcpy(s->v->c, &v.i, 4); }
    else if (o && s->p && s->v->t == 0x10 && v.t == 0) *s->v = mv_flt((float)v.i);
    else if (o && s->p && s->v->t == 0 && v.t == 0x10 && o->kind != M1_SPRITE) *s->v = mv_int((int)v.f);
    else *s->v = v;
    if (o && o->kind == M1_ACTOR && (s->p == 5 || s->p == 6)) o->face = mv_num(*s->v);
    if (o && s->p && o->kind == M1_MISC && !strcmp(o->name, "MemCard")) mv_memcard_changed(o, s->p);
    if (o && s->p) mvh_changed(o, s->p);
}

/* ---- the memory card of the first game: only a place where its save game comes from (native_mad1play.h): verify succeeds at once, a save writes the globals named above ---- */
static int mv_mc_on, mv_mc_verify, mv_mc_saving, mv_mc_needsave; static uint32_t mv_mc_verify_at, mv_mc_save_at;
static void mv_memcard_changed(M1Obj *o, int p)
{
    if (!mv_mc_on) return;
    if (p == 3) {                                  /* status: 1 = verifying, answered with 0 (ok) a moment later */
        if (mv_num(o->p[3]) == 1) { mv_mc_verify = 1; mv_mc_verify_at = g_mv.now + 100; } else mv_mc_verify = 0;
    } else if (p == 4) {                           /* auto-save: 1 = saving, answered with 0 after a moment */
        int v = (int)mv_num(o->p[4]);
        if (v == 1) { if (!mv_mc_saving) { mv_mc_saving = mv_mc_needsave = 1; mv_mc_save_at = g_mv.now + 250; } }
        else if (v == 0) { mv_mc_saving = mv_mc_needsave = 0; }
    }
}
static void mv_memcard_init(void)
{
    M1Obj *mc = mv_global(M1_MISC, "MemCard"); int i;
    mv_mc_verify = mv_mc_saving = mv_mc_needsave = 0; mv_mc_on = mvh_save_enabled();
    if (!mv_mc_on) return;
    memset(mc->p, 0, sizeof mc->p);
    for (i = 1; i <= 14; i++) mc->p[i] = mv_int(0);
    mc->p[2] = mv_int(1024); mc->p[7] = mv_int(1);          /* free space, slot size */
}
static void mv_memcard_tick(void)
{
    M1Obj *mc; if (!mv_mc_on) return; mc = mv_get(M1_MISC, "MemCard"); if (!mc) return;
    if (mv_mc_needsave) { mv_mc_needsave = 0; mvh_save_write(); if (g_mv.trace) mv_log("MemCard: auto-save written"); }
    if (mv_mc_verify && (int32_t)(g_mv.now - mv_mc_verify_at) >= 0) { mv_mc_verify = 0; if (mv_num(mc->p[3]) == 1) { mc->p[3] = mv_int(0); if (g_mv.trace) mv_log("MemCard: verify succeeded"); } }
    if (mv_mc_saving && (int32_t)(g_mv.now - mv_mc_save_at) >= 0) {
        mv_mc_saving = 0; if (mv_num(mc->p[4]) == 1) mc->p[4] = mv_int(0);
        { M1Obj *ie = mv_get(M1_VAR, "IO_Error"); if (ie) ie->val = mv_int(0); }
        if (g_mv.trace) mv_log("MemCard: auto-save finished");
    }
}

/* ---- references: property, element of a set, property of that ---- */
static int mv_gone_ok;
static M1Obj *mv_deref(M1Obj *o) { int n = 0; while (o && o->kind == M1_VAR && o->base != M1_VAR && n++ < 8) o = o->ref; return o && o->state == 3 && o->kind != M1_ACTOR && !mv_gone_ok ? 0 : o; }          /* something removed is nothing */
static int mv_value_prop(M1Slot *s, int p)
{   /* property p of the object s->o */
    M1Obj *o = mv_deref(s->o), *t; if (!o || p < 1 || p > 63) return 0;
    if (o->kind == M1_MISC || o->kind == M1_CONTROLLER) { s->o = o; s->v = &o->p[p]; s->p = p; s->comp = -1; return 1; }
    if (o->kind == M1_VAR) { s->comp = p - 1; s->v = &o->val; s->o = o; s->p = 0; return 1; }          /* a colour, an x/y pair, a position in a variable; numbers have no parts */
    if (o->kind == M1_CAMERA && (p == 1 || p == 6)) { s->o = o->rp[p == 6]; s->v = 0; s->comp = -1; s->p = 0; return s->o != 0; }
    t = mv_propset(o, p); if (t) { s->o = t; s->v = 0; s->comp = -1; s->p = 0; return 1; }
    s->o = o; s->v = &o->p[p]; s->p = p; s->comp = -1; return 1;
}
static M1Obj *mv_msgobj(void);
/* a variable for figures keeps the link and a copy of the place at that moment; a bare place gives only the copy (0x43bbe0) */
static M1Obj *mv_place(M1Obj *v, const float *pos) { if (!v->place) { v->place = mv_new(M1_ACTOR, "place"); v->place->place = v->place; if (!pos && v->ref) pos = v->ref->pos; } if (pos) memcpy(v->place->pos, pos, 12); return v->place; }
static void mv_link(M1Obj *v, M1Obj *to) { v->ref = to && to->place == to ? 0 : to; if (to && (to->kind == M1_ACTOR || to->kind == M1_PARTICLE)) mv_place(v, to->pos); }
static void mv_freevar(M1Obj *v) { if (v) free(v->place); free(v); }
static int mv_posprop(M1Slot *s, int sub) { M1Obj *o = s->o; if (!o || (o->kind != M1_ACTOR && o->kind != M1_PARTICLE && !(o->kind == M1_SPRITE && sub <= 3 /* a model used as a picture turns too */))) return mv_value_prop(s, sub); s->o = o; s->v = &o->p[0]; s->p = 0; s->comp = 100 + sub; return 1; }          /* an object by itself is a position */
static int mv_resolve(uint32_t r, M1Slot *s)
{
    int i = (int)(r >> 14), m = r >> 8 & 63, sc = r >> 6 & 3, sub = r & 63, member = 0; M1Obj *o; memset(s, 0, sizeof *s); s->comp = -1;
    if (r == 0xffffffffu) return 0;
    switch (i) {
        case 0x3fffa: o = g_mv.found; break; case 0x3fffb: if (m) { if (!g_mv.msg) return 0; o = g_mv.msg->who; } else o = mv_msgobj(); break;          /* with a property: that of the one who sent it ("message value.ID == a pepper") */
        case 0x3fffc: o = g_mv.subset; break; case 0x3fffd: o = g_mv.each; break; case 0x3fffe: o = g_mv.ctl; break; case 0x3ffff: o = g_mv.self; break;
        default: if (i < g_mv.sc->next) o = g_mv.sc->bind[i]; else if (i >= 0x3fc0d && i - 0x3fc0d < g_mv.sc->nloc && g_mv.me && g_mv.me->loc) o = g_mv.me->loc[i - 0x3fc0d]; else return 0;
    }
    if (o && o->cur == 2) {          /* the figure's table: which animation is really played for one that is asked for; by itself = the one that runs */
        static M1Val now; int p = m ? m : sub, k; M1Obj *me = mv_deref(g_mv.self); if (!me || me->kind != M1_ACTOR) return 0; s->o = o; if (!p || p > 64) { now = mv_int(me->anim > 0 ? me->anim - 1 : 0); s->v = &now; return 1; }
        if (!me->amap) { me->amap = (M1Val *)calloc(64, sizeof *me->amap); for (k = 0; k < 64; k++) me->amap[k] = mv_int(k); } s->v = &me->amap[p - 1]; return 1; }
    if (o && o->cur > 2) { static M1Val no; M1Obj *me = mv_deref(g_mv.self); no = mv_int(0); s->o = o; s->v = me && me->kind == M1_ACTOR ? &me->gone[o->cur - 3] : &no; return 1; }
    if (o && o->cur) { M1Obj *me = g_mv.me; int k; o = 0; if (me && me->loc) for (k = 0; k < me->script->nloc && !o; k++) if (me->loc[k] && me->loc[k]->kind == M1_BEHAVIOR && me->loc[k]->beh == me->beh) o = me->loc[k]; }
    if (!o) return 0;
    if (i == 0x3fffb && sub && !m) { static M1Obj *w; if (!g_mv.msg) return 0; if (!w) { w = mv_new(M1_ACTOR, "message place"); w->place = w; } memcpy(w->pos, g_mv.msg->pos, 12); s->o = w; return mv_posprop(s, sub); }
    if (o->kind == M1_VAR && o->base == M1_VAR) {
        if (o->val.t == 0x40 && (sub || m)) { static M1Obj *w; if (!w) { w = mv_new(M1_ACTOR, "place"); w->place = w; } memcpy(w->pos, o->val.v, 12); s->o = w; return mv_posprop(s, sub ? sub : m); }
        s->o = o; s->v = o->arr ? &o->arr[o->val.i < 0 || o->val.i >= o->narr ? 0 : o->val.i] : &o->val; if (sub) s->comp = sub - 1; else if (m) s->comp = m - 1; if (s->comp >= 0 && s->v->t < 0x20) s->comp = -1; return 1;
    }
    if (sc && !m && o->kind == M1_VAR && (o->base == M1_ACTOR || o->base == M1_PARTICLE)) { s->o = mv_place(o, 0); return sub ? mv_posprop(s, sub) : 1; }          /* 0x43c68c, 0x43bb60 */
    o = mv_deref(o); if (!o) return 0;
    s->o = o;
    if (m) { if (o->kind == M1_SET && !(o = mv_deref(mv_pick(o, 1)))) return 0; s->o = o; if (!mv_value_prop(s, m)) return 0; }
    if (sc && !s->v && s->o && s->o->kind == M1_SET) { o = mv_deref(mv_pick(s->o, sc)); if (!o) return 0; s->o = o; member = 1; }
    if (sub) {
        if (s->v) { s->comp = s->v->t >= 0x40 ? 100 + sub : s->v->t < 0x20 ? -1 : sub - 1; }
        else if (s->o->kind == M1_SET) { if (!(o = mv_deref(mv_pick(s->o, 1)))) return 0; s->o = o; return mv_value_prop(s, sub); }
        else if (sc && member) return mv_value_prop(s, sub);          /* members of a set: all their properties */
        else return mv_posprop(s, sub);
    }
    return 1;
}
static M1Obj *mv_obj(uint32_t r) { M1Slot s; if (r == 0x3fffbu << 14) return g_mv.msg ? g_mv.msg->who : 0; return mv_resolve(r, &s) && !s.v ? mv_deref(s.o) : 0; }

/* a right side; returns its length, *ok = 0 when something in it does not exist */
static M1Val mv_term(const uint8_t *d, int *ok)
{
    M1Slot s; M1Val v; int t = d[0]; memset(&v, 0, sizeof v);
    if (t == 2) { if (!mv_resolve(mv_u32(d + 1), &s)) { *ok = 0; return v; } v = mv_read(&s); if (g_mv_ang && v.t == 0x40) v = mv_flt(mv_vec(v.v, g_mv.self ? g_mv.self->pos : v.v, 3 + g_mv_ang)); return v; }
    if ((t & 0xf0) == 0x10 || (t & 0xf0) == 0x80) { v = mv_flt(mv_f32(d + 1)); if (t & 1) v.f *= (rand() & 32767) / 32768.f; return v; }
    if ((t & 0xf0) == 0x20) { v.t = 0x20; memcpy(v.c, d + 1, 4); return v; }
    if ((t & 0xf0) == 0x30) { int16_t p[2]; memcpy(p, d + 1, 4); v.t = 0x30; v.xy[0] = p[0]; v.xy[1] = p[1]; return v; }
    v = mv_int((int)mv_u32(d + 1)); if (t & 1) v.i = (int)floorf((rand() & 32767) / 32768.f * v.i + .5f); return v;
}
static float mv_arith(float a, int op, float b) { return op == 0 ? a + b : op == 1 ? a - b : op == 2 ? a * b : b != 0 ? a / b : 0; }
static M1Val mv_rhs(const uint8_t *d, int two, int *ok)
{
    M1Val a = mv_term(d, ok), b; int op, k; if (!two || d[0] != 2 || !*ok) return a;
    op = d[5]; b = mv_term(d + 6, ok); if (!*ok) return a;
    if (a.t == 0x40 && b.t == 0x40) { float x = a.v[0] - b.v[0], y = a.v[1] - b.v[1], z = a.v[2] - b.v[2]; return mv_flt(sqrtf(x * x + y * y + z * z) / 12); }
    if (a.t == 0x30) { for (k = 0; k < 2; k++) a.xy[k] = mv_arith(a.xy[k], op, b.t == 0x30 ? b.xy[k] : mv_num(b)); return a; }
    if (a.t == 0x20) { for (k = 0; k < 4; k++) { float f = mv_arith(a.c[k], op, b.t == 0x20 ? b.c[k] : mv_num(b)); a.c[k] = f < 0 ? 0 : f > 255 ? 255 : (uint8_t)f; } return a; }
    if (a.t == 0 && b.t == 0) { a.i = op == 0 ? a.i + b.i : op == 1 ? a.i - b.i : op == 2 ? a.i * b.i : b.i ? a.i / b.i : (*ok = 0); return a; }
    if (op == 3 && mv_num(b) == 0) { *ok = 0; return a; }
    return mv_flt(mv_arith(mv_num(a), op, mv_num(b)));
}
static float mv_angle(const uint8_t *d, int two, int which, int *ok) { M1Val v; g_mv_ang = which; v = mv_rhs(d, two, ok); g_mv_ang = 0; return mv_num(v); }
static int mv_two(const uint8_t *p) { int t = p[6]; return !(p[5] == 2 && t != 2 && mv_u32(p + 6) >> 14 >= 0x3fc0d) /* that is the next value: a variable of the script */ && p[0] == 2 && p[5] < 4 && (t == 2 || (t & 0xf0) == 0 || (t & 0xf0) == 0x10 || (t & 0xf0) == 0x20 || (t & 0xf0) == 0x30 || (t & 0xf0) == 0x80); }
/* n right sides behind each other, `rest` bytes behind them: the length of the record says how many of them have a second term */
static const uint8_t *mv_rhss(const uint8_t *p, const uint8_t *end, int n, int rest, int angles, M1Val *out, int *ok)          /* angles: how many of the first ones are angles */
{
    int extra = ((int)(end - p) - rest - 5 * n) / 6, k; for (k = 0; k < n; k++) { int two = extra > 0 && p[0] == 2 && (extra == n - k || mv_two(p)); g_mv_ang = k < angles ? k + 1 : 0; out[k] = mv_rhs(p, two, ok); g_mv_ang = 0; p += two ? 11 : 5; extra -= two; } return p;
}

/* ---- actors appear and go ---- */
static M1Obj *mv_local(M1Script *sc, int i)
{
    char b[128], *t, *u; M1Obj *o; snprintf(b, sizeof b, "%s", sc->loc[i]); t = strrchr(b, ':'); if (!t) return 0; *--t = 0; t += 2; u = strstr(b, "::");
    if (!strcmp(t, "behavior") && !(u && !strcmp(u + 2, "user"))) { o = mv_new(M1_BEHAVIOR, b); o->beh = -1; return o; }          /* "::user" = a variable that stands for one ("go back to where I was") */
    if (u && !strcmp(u + 2, "set")) { *u = 0; return mv_newset(mv_kind(t), b); }
    if (u) *u = 0; o = mv_new(M1_VAR, b); o->base = mv_kind(t); if (!strcmp(t, "2D")) o->val.t = 0x30; if (!strcmp(t, "color")) o->val.t = 0x20; if (!strcmp(t, "position")) o->val.t = 0x40; return o;
}
static void mv_activate(M1Obj *o)
{
    int i, b = 0; o->rset = o->rnode = 0; o->air = 1; o->coast = 0; o->left = g_mv.now; o->areq = 0; o->arate = 1; o->tdiff = 0; if (!o->proto || o->amap != o->proto->amap) free(o->amap); o->amap = 0; o->state = 1; o->started = 0; o->beh = 0; o->nin = 0; o->anim = 0; o->animdone = 0; o->moving = 0;
    o->p[3].t = o->p[4].t = 0x40; memcpy(o->p[3].v, o->pos, 12); memcpy(o->p[4].v, o->pos, 12); o->p[7].t = 0x50; memset(o->p[7].v, 0, 12);
    if (o->script) { if (!o->loc) o->loc = (M1Obj **)calloc(o->script->nloc + 1, sizeof *o->loc); for (i = 0; i < o->script->nloc; i++) { mv_freevar(o->loc[i]); o->loc[i] = mv_local(o->script, i); if (o->loc[i] && o->loc[i]->kind == M1_BEHAVIOR) { o->loc[i]->beh = b++; } if (o->loc[i]) o->loc[i]->owner = o; } }
    mv_add(mv_global(M1_SET, "NPCs"), o); mvh_spawned(o);
}
/* Whoever falls asleep, is removed or reset gets back what the level file gave them (0x42bca0): all properties but the two ranges and, unless removed, the place.
   A reset gives back the ranges too and puts them to sleep (0x42e700): their range wakes them again and the script begins anew. A clone goes away for good. */
static void mv_home(M1Obj *o, int how)          /* 0 asleep, 1 removed, 2 reset */
{
    o->att = 0;
    struct M1Home *h = o->home; M1Val a = o->p[11], b = o->p[12]; if (!h || o->proto) return;
    memcpy(o->p, h->p, sizeof o->p); if (how < 2) { o->p[11] = a; o->p[12] = b; }
    if (how != 1) { memcpy(o->pos, h->pos, 12); o->face = h->face; o->tilt = h->tilt; o->roll = h->roll; o->gms = 0; o->moving = 0; }
}
static void mv_reset(M1Obj *o)
{
    if (!o || (o->kind != M1_ACTOR && o->kind != M1_PARTICLE) || (o->proto && o->state >= 2)) return;
    if (o->proto) { o->state = 3; o->stale = 1; if (o->kind == M1_PARTICLE && o->host) mvh_removed(o); return; }
    if (o->kind == M1_PARTICLE) { mv_home(o, 2); o->state = 1; o->stale = 0; mv_add(g_mv.actors, o); mvh_changed(o, -1); return; }
    mv_home(o, 2); o->state = 2; o->stale = 0;
}
static void mv_remove(M1Obj *o)
{
    if (!o || o->state == 3) return;
    if (o->kind == M1_ACTOR) { if (o->state < 2) mv_home(o, 1); if (o->state < 2) o->state = o->proto ? 3 : 2; else if (o->proto) o->state = 3; o->stale = 1; return; }
    if (o->proto) mv_drop(mv_propset(o->proto, o->kind == M1_PARTICLE ? 5 : 8), o);
    if (o->kind == M1_SPRITE) { o->p[7] = mv_int(0); mv_drop(mv_global(M1_SET, "active"), o); }
    o->state = 3; mvh_removed(o);
}
static M1Obj *mv_spawn(M1Obj *p, const float *pos, float face)
{
    M1Obj *o = (M1Obj *)malloc(sizeof *o); while (p->proto) p = p->proto; *o = *p; o->id = ++g_mv.nobj; o->proto = p; o->next = 0; o->frozen = 0; o->place = 0; o->stopped = o->lost = 0; memset(o->set, 0, sizeof o->set); o->loc = 0; o->amap = 0; o->in = 0; o->nin = o->incap = 0; o->host = 0; o->owner = g_mv.self; o->wait = 0; o->gms = 0; memset(o->gone, 0, sizeof o->gone); o->att = 0; o->hooked = 0; if (pos) memcpy(o->pos, pos, 12); o->face = face; o->stale = 0;
    mv_add(mv_propset(p, p->kind == M1_ACTOR ? 13 : p->kind == M1_PARTICLE ? 5 : 8), o);
    if (p->kind == M1_ACTOR) { mv_add(g_mv.actors, o); mv_activate(o); } else { o->state = 1; if (o->kind == M1_SPRITE) { o->p[7] = mv_int(1); mv_add(mv_global(M1_SET, "active"), o); } mv_add(g_mv.actors, o); mvh_spawned(o); }
    return o;
}
static M1Obj *mv_msgobj(void) { static M1Obj *o; if (!o) o = mv_new(M1_VAR, "message value"); o->base = M1_VAR; if (g_mv.msg) { o->val = mv_flt(g_mv.msg->value); } return o; }
static void mv_send(M1Obj *to, M1Obj *msg, M1Obj *from, float value)
{
    M1Msg *m; if (!to || to->kind != M1_ACTOR || !msg) return;
    if (to->nin == to->incap) to->in = (M1Msg *)realloc(to->in, (to->incap = to->incap ? to->incap * 2 : 8) * sizeof *to->in);
    m = &to->in[to->nin++]; m->who = from; m->msg = msg->id; m->value = value; m->at = g_mv.now; memcpy(m->pos, from ? from->pos : to->pos, 12);
}

static void mv_curcam(M1Obj *c) { M1Obj *v = mv_global(M1_VAR, "camera"); v->base = M1_CAMERA; v->ref = c; }          /* camera:camera = the one in use */

/* a cutscene stops everybody but its director and those with "cutscene ignore" (a pause: these too); "control X" lets X go on, its end lets all go on (0x4383b0, 0x42bf80, 0x42cfc0, 0x436de0) */
static uint32_t mv_clock(const M1Obj *o) { return o ? (o->stopped ? o->stopped : g_mv.now) - o->lost : g_mv.now; }
static void mv_halt(M1Obj *o, int on) { if (on) { if (!o->stopped) o->stopped = g_mv.now; } else if (o->stopped) { o->lost += g_mv.now - o->stopped; o->stopped = 0; } }
static void mv_thaw(M1Obj *o) { int i; uint32_t d = g_mv.now - o->frozenat; if (o->frozen != g_mv.level + 1) return; o->frozen = 0; for (i = 0; i < o->nin; i++) o->in[i].at += d; o->animt += d; if (o->state == 0) mv_add(g_mv.players, o); }
static void mv_freeze(void)
{
    M1Obj *me = g_mv.me; int i, before = 1; for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o == me) { before = 0; continue; } if (o->kind != M1_ACTOR || o->state > 2 || o->frozen || (o->state == 2 && (o->proto || o->stale)) || (mv_num(o->p[48]) && g_mv.mode[g_mv.level] != 3)) continue;
        if (o->state < 2 && me && (o->state != me->state ? o->state < me->state : before)) o->wait = 1;          /* had its turn in this tick already */
        o->frozen = g_mv.level + 1; o->frozenat = g_mv.now; mv_halt(o, 1); if (o->state == 0) mv_drop(g_mv.players, o); }
}
static void mv_mode(void) { M1Obj *v = mv_global(M1_VAR, "Cut-scene Active"); v->base = M1_VAR; v->val = mv_int(g_mv.mode[g_mv.level] != 2); }
static int mv_cut(int c)
{   /* 0/1 start, 2 end, 3 pause; 1 = something changed */
    int old = g_mv.mode[g_mv.level], i; if (c == 2) { if (old == 2) return 0; g_mv.mode[g_mv.level] = 2; for (i = 0; i < g_mv.actors->nit; i++) if (g_mv.actors->it[i]->frozen) mv_thaw(g_mv.actors->it[i]); if (g_mv.level) g_mv.level--; mv_mode(); return 0; }
    if (old == 3 && c != 3) return 0; if (c == 3 && old != 2) { if (g_mv.level < 4) g_mv.level++; old = 2; }
    g_mv.mode[g_mv.level] = c; if (old == 2) mv_freeze(); mv_mode(); return old != c;
}

/* ---- running ---- */
/* [message senders]: who sent something to the one that is directed now (0x43bb70): Alex asks his claws whom they touched */
static void mv_senders(M1Obj *o) { M1Obj *w = mv_global(M1_SET, "message senders"); int i; w->nit = 0; if (o && o->kind == M1_ACTOR) for (i = 0; i < o->nin; i++) if (o->in[i].at < g_mv.now) mv_add(w, o->in[i].who); }
static int mv_exec(void); static void mv_activate(M1Obj *o);
static void mv_anim(M1Obj *o, int k) { if (o->anim == k && o->animdone != 2) return; o->anim = k; o->animt = g_mv.now; o->animdone = 0; mvh_changed(o, -1); }          /* starts one, unless it runs */
static int mv_skip(const M1Rec *r) { g_mv.pc += r->flags >> 11; return 1; }          /* a condition that is false */
static int g_mv_done;                                                                  /* the "ran to its end" bit of the block that was run last */
static int mv_block(const M1Rec *r)
{
    int end = g_mv.pc + (int)(r->flags >> 11), k;
    while (g_mv.pc < end) { k = mv_exec(); if (k != 1) { g_mv.pc = end; g_mv_done = 0; return k - 1; } }
    g_mv_done = 1; return r->flags & 7;
}
static float mv_dist(const float *a, const float *b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
static int mv_samevar(const char *a, const char *b) { size_t l = strcspn(a, ":"), m = strcspn(b, ":"); const char *x = strrchr(a, ':'), *y = strrchr(b, ':'); while (a[l] && strncmp(a + l, "::", 2)) l += 1 + strcspn(a + l + 1, ":"); while (b[m] && strncmp(b + m, "::", 2)) m += 1 + strcspn(b + m + 1, ":"); return l == m && !strncasecmp(a, b, l) && x && y && !strcmp(x, y) && !strstr(a, "set::") == !strstr(b, "set::"); }
static int mv_slot_same(M1Slot *a, M1Slot *b) { return a->v == b->v && a->comp == b->comp && a->o == b->o; }

#ifdef M1_STEPS
static const char *mv_watch; static int mv_exec1(void);
static M1Obj *mv_wpos; static float mv_wp[3];
static void mv_wcheck(const char *w, int pc) { if (mv_wpos) { if (mv_dist(mv_wp, mv_wpos->pos) > 60) mv_log("%s moved by %s, %s record %d", mv_wpos->name, w, g_mv.me ? g_mv.me->name : "-", pc); memcpy(mv_wp, mv_wpos->pos, 12); } }
static int mv_exec(void) { int pc = g_mv.pc, k, op; mv_wcheck("before", pc); if (!mv_watch || !g_mv.me || strcmp(g_mv.me->name, mv_watch)) return mv_exec1(); op = g_mv.sc->r[pc].op; k = mv_exec1(); mv_log("  %d %s -> %d%s", pc, op == 255 ? "block" : mv_opn[g_mv.sc->opmap[op]], k, g_mv_done ? " done" : ""); return k; }
static int mv_exec1(void)
#else
static int mv_exec(void)
#endif
{
    const M1Rec *r = &g_mv.sc->r[g_mv.pc++]; const uint8_t *d = r->d, *e = d + r->len; M1Slot s, s2; M1Val v[3]; M1Obj *o, *a, *b, *k0, *k1; int ok = 1, k, n, pc, res, i; float f, h;
    int op = r->op == 255 ? O_BLOCK : g_mv.sc->opmap[r->op];
    if (r->flags & 64) return 1;
    g_mv_done = 0;
    switch (op) {
        case O_COMMENT: case O_PRINT: case O_VAR: g_mv_done = 1; return 1;
        case O_SET: v[0] = mv_rhs(d + 4, r->len > 9, &ok); if (ok && mv_resolve(mv_u32(d), &s)) mv_write(&s, v[0]); return r->flags & 7;
        case O_INC: case O_DEC: if (mv_resolve(mv_u32(d), &s)) { v[0] = mv_read(&s); if (v[0].t == 0x10) v[0].f += op == O_INC ? 1 : -1; else v[0].i += op == O_INC ? 1 : -1; mv_write(&s, v[0]); } return r->flags & 7;
        case O_CHECK:
            if (!mv_resolve(mv_u32(d), &s)) return mv_skip(r);
            v[0] = mv_read(&s); v[1] = mv_rhs(d + 5, r->len > 10, &ok); if (!ok) return mv_skip(r);
            if (v[0].t == 0x20 && v[1].t == 0x20) { n = v[0].i == v[1].i; if (d[4] == 5) n = !n; } else n = mv_cmp(mv_num(v[0]), d[4], mv_num(v[1]));
#ifdef M1_STEPS
            if (mv_watch && g_mv.trace > 2 && !strcmp(g_mv.me->name, mv_watch)) mv_log("  %d: %g (kind %d) against %g: %s", g_mv.pc - 1, mv_num(v[0]), v[0].t, mv_num(v[1]), n ? "yes" : "no");
#endif
            return n ? mv_block(r) : mv_skip(r);
        case O_IF: {
            int end = g_mv.pc + (int)(r->flags >> 11); res = mv_exec();
            if ((unsigned)res > 1) { g_mv.pc = end; return res; }
            if (g_mv_done) { g_mv.pc = end; g_mv_done = 0; return 1; }
            while (g_mv.pc < end) { res = mv_exec(); if (res != 1) { g_mv.pc = end; g_mv_done = 0; return res - 1; } }
            g_mv_done = 1; return r->flags & 7; }
        case O_SETREF: {
            uint32_t l = mv_u32(d); n = mv_resolve(mv_u32(d + 4), &s2); i = (int)(l >> 14); o = 0;
            if (i == 0x3fffa) o = g_mv.found; else if (i >= 0x3fc0d && i - 0x3fc0d < g_mv.sc->nloc && g_mv.me->loc) o = g_mv.me->loc[i - 0x3fc0d]; else if (i < g_mv.sc->next) o = g_mv.sc->bind[i];
            if (!(l & 0x3fff) && o && o->kind == M1_VAR) {
                if (o->base == M1_VAR) { if (n) { M1Val x = mv_read(&s2); o->val = x; } } else if (n && s2.v && s2.v->t == 0x40) { o->ref = 0; mv_place(o, s2.v->v); } else mv_link(o, mv_u32(d + 4) == 0x3fffbu << 14 ? mv_obj(0x3fffbu << 14) : n && !s2.v ? mv_deref(s2.o) : 0);          /* "-> message value" = whoever sent it: the fish one ran into */
            } else if (n && (l >> 8 & 63) && !s2.v && (o = mv_obj(l & ~0x3fffu)) && o->kind == M1_CAMERA) { k = l >> 8 & 63; if (k == 1 || k == 6) o->rp[k == 6] = mv_deref(s2.o); }
            else if (n && mv_resolve(l, &s)) mv_write(&s, mv_read(&s2));
            return r->flags & 7; }
        case O_CHECKREF: a = mv_obj(mv_u32(d)); b = mv_obj(mv_u32(d + 4)); return a == b ? mv_block(r) : mv_skip(r);
        case O_MEMBER:
            a = 0; if (mv_resolve(mv_u32(d), &s) && !s.v && s.o && s.o->kind == M1_SET) a = s.o; b = mv_obj(mv_u32(d + 5)); if (!b && (d[4] == 1 || d[4] == 5)) { mv_gone_ok = 1; b = mv_obj(mv_u32(d + 5)); mv_gone_ok = 0; }          /* "remove X, exclude X": what is gone can still be taken out */
            if (!a) return r->flags & 7;
            if (!b) { if (d[4] == 3) a->nit = 0; return r->flags & 7; }
            if (b->kind != M1_SET) { if (d[4] == 0 || d[4] == 4) mv_add(a, b); else if (d[4] == 1 || d[4] == 5) mv_drop(a, b); else { n = d[4] == 3 || mv_in(a, b); a->nit = 0; if (n) mv_add(a, b); } }
            else if (d[4] == 0 || d[4] == 4) for (i = 0; i < b->nit; i++) mv_add(a, b->it[i]);
            else if (d[4] == 1 || d[4] == 5) { if (a == b) a->nit = 0; else for (i = 0; i < b->nit; i++) mv_drop(a, b->it[i]); }
            else if (d[4] == 2) { for (i = a->nit - 1; i >= 0; i--) if (!mv_in(b, a->it[i])) mv_drop(a, a->it[i]); }
            else if (a != b) { a->nit = 0; for (i = 0; i < b->nit; i++) mv_add(a, b->it[i]); }
            return r->flags & 7;
        case O_CHECKMEMBER:
            a = mv_obj(mv_u32(d)); b = mv_obj(mv_u32(d + 5)); if (!a || !b || a->kind != M1_SET) return mv_skip(r);
            if (b->kind != M1_SET) n = d[4] == 1 ? !mv_in(a, b) : !!mv_in(a, b);
            else { for (n = 0, i = 0; i < b->nit; i++) n += !!mv_in(a, b->it[i]); n = d[4] == 0 || d[4] == 3 ? n == b->nit : d[4] == 1 ? n == 0 : n > 0; }
            return n ? mv_block(r) : mv_skip(r);
        case O_CONTROL:
            o = mv_obj(mv_u32(d)); if (!o || (o->kind == M1_ACTOR && o->state >= 2 && o != g_mv.me && o->stale && o->data)) return mv_skip(r);          /* a waypoint has no life of its own, but it can be directed */
            if (o->kind == M1_ACTOR && o->frozen) mv_thaw(o);
            if (o->kind == M1_ACTOR && o->state == 2 && !o->stale && !o->proto && o != g_mv.me) mv_activate(o);          /* a sleeping one wakes up: 0x42d430 */
            if (r->len > 4 && !d[4] && o != g_mv.self && o->kind == M1_ACTOR) o->wait = 1;          /* 0x4319b0, 0x42d440 */
            goto in;
        case O_SPAWN: {
            float at[3]; M1Obj *w; uint32_t wr = mv_u32(d + 4); o = mv_obj(mv_u32(d)); if (!o) return mv_skip(r); if (o->kind == M1_SET && !(o = mv_deref(mv_pick(o, 3)))) return mv_skip(r); memset(&s2, 0, sizeof s2);
            if (wr == 0x3fffbu << 14) w = g_mv.msg ? g_mv.msg->who : 0; else w = mv_resolve(wr, &s2) ? s2.o : 0; if (w) w = mv_deref(w);
            if (w && s2.v && s2.v->t == 0x40) memcpy(at, s2.v->v, 12); else if (w && w->kind == M1_VAR && w->val.t == 0x40) memcpy(at, w->val.v, 12); else if (w && w->kind == M1_SET && w->nit) memcpy(at, mv_pick(w, 3)->pos, 12); else memcpy(at, w ? w->pos : o->pos, 12);
            f = mv_angle(d + 8, r->len > 14, 1, &ok); if (!ok) f = 0;
            o = mv_spawn(o, at, f); i = r->len > 14 ? 19 : 13; if (r->len > i && !d[i] && o->kind == M1_ACTOR) o->wait = 1; }
        in: k0 = g_mv.self; k1 = g_mv.ctl; g_mv.ctl = k0; g_mv.self = o; if (o != k0) mv_senders(o); res = mv_block(r); k = g_mv_done; g_mv.self = k0; g_mv.ctl = k1; if (o != k0) mv_senders(k0); g_mv_done = k; return res;
        case O_FIND: {
            M1Obj *was = g_mv.found, *var = 0; i = (int)(mv_u32(d) >> 14); a = mv_obj(mv_u32(d + 4)); const char *want = i < g_mv.sc->next ? g_mv.sc->ext[i] : i >= 0x3fc0d && i - 0x3fc0d < g_mv.sc->nloc ? g_mv.sc->loc[i - 0x3fc0d] : "?";
            if (a && a->kind == M1_ACTOR && a->state < 2 && a->script && a->loc) for (n = 0; n < a->script->nloc; n++) if (mv_samevar(a->script->loc[n], want)) { var = a->loc[n]; break; }
            if (!var) return mv_skip(r);
            g_mv.found = var; res = mv_block(r); k = g_mv_done; g_mv.found = was; g_mv_done = k; return res; }
        case O_EACH: {
            M1Obj **l, *was = g_mv.each; a = mv_resolve(mv_u32(d), &s) && !s.v ? s.o : 0; if (!a || a->kind != M1_SET || !a->nit) return mv_skip(r);
            n = a->nit; l = (M1Obj **)malloc(n * sizeof *l); memcpy(l, a->it, n * sizeof *l); if (d[4] == 2) for (i = n - 1; i > 0; i--) { k = rand() % (i + 1); o = l[i]; l[i] = l[k]; l[k] = o; }
            pc = g_mv.pc; res = 1; for (i = 0; i < n; i++) { g_mv.each = l[d[4] == 1 ? n - 1 - i : i]; if (g_mv.each->state == 3 && g_mv.each->stale) continue; g_mv.pc = pc; res = mv_block(r); if (res != 1 || !g_mv_done) break; }
            free(l); g_mv.pc = pc + (int)(r->flags >> 11); g_mv.each = was; return res; }
        case O_LOOP: v[0] = mv_rhs(d, r->len > 5, &ok); n = ok ? (int)mv_num(v[0]) : 0; if (n <= 0) return mv_skip(r); pc = g_mv.pc; res = 1; while (n-- > 0) { g_mv.pc = pc; res = mv_block(r); if (res != 1 || !g_mv_done) break; } g_mv.pc = pc + (int)(r->flags >> 11); return res;
        case O_SUBSET: {
            M1Obj *was = g_mv.subset, *sub; uint32_t l = mv_u32(d); a = mv_resolve(l & ~63u, &s) && !s.v ? s.o : 0; v[0] = mv_rhs(d + 5, r->len > 10, &ok); if (!a || a->kind != M1_SET || !ok) return mv_skip(r);
            sub = mv_newset(a->base, "subset"); float *keys = 0;
            for (i = 0; i < a->nit; i++) {
                M1Slot q; o = mv_deref(a->it[i]); if (!o || o == g_mv.self) continue; memset(&q, 0, sizeof q); q.o = o; q.comp = -1; if ((l & 63) && !mv_value_prop(&q, l & 63)) continue;
                v[1] = mv_read(&q); f = mv_num(v[1]);          /* without a property: the distance in feet */
                if (mv_cmp(f, d[4], mv_num(v[0]))) mv_addkey(sub, o, f, &keys);
            }
            free(keys);
            if (!sub->nit) { free(sub->it); free(sub); return mv_skip(r); }
            g_mv.subset = sub; res = mv_block(r); k = g_mv_done; g_mv.subset = was; g_mv_done = k; free(sub->it); free(sub); return res; }
        case O_ANIM:
            o = g_mv.self; if (!o || (o->kind != M1_ACTOR && o->kind != M1_SPRITE)) return mv_skip(r);          /* models used as pictures move too */
            k = d[0]; if (o->kind == M1_ACTOR) { if (!k) k = o->anim; else { if (o->amap && k <= 64) k = o->amap[k - 1].i + 1; if (!o->body || mvh_anim_ms(o, k)) o->areq = k; } }
            if (o->anim != k || o->animdone == 2) { if (!mvh_anim_ms(o, k)) return mv_block(r); mv_anim(o, k); return mv_skip(r); }
            if (g_mv.now - o->animt < mvh_anim_ms(o, k)) return mv_skip(r);
            o->animdone = 2; return mv_block(r);
        case O_SLIDE: {
            M1Slide *q, *w = 0; M1Val now; const uint8_t *z; if (!mv_resolve(mv_u32(d), &s)) return mv_skip(r); z = mv_rhss(d + 4, e, 2, 8, 0, v, &ok); if (!ok) return mv_skip(r); now = mv_read(&s); f = mv_num(v[1]); if (!s.v) return mv_skip(r);
            if (f <= 0) { mv_write(&s, v[0]); return mv_block(r); }
            if (now.t < 0x20) { if (mv_cmp(mv_num(now), 1, mv_num(v[0]))) n = 1; else n = 0; } else n = now.t == 0x30 ? mv_cmp(now.xy[0], 1, v[0].t == 0x30 ? v[0].xy[0] : mv_num(v[0])) && mv_cmp(now.xy[1], 1, v[0].t == 0x30 ? v[0].xy[1] : mv_num(v[0])) : now.i == v[0].i;
            for (i = 0; i < g_mv.nsl; i++) if (mv_slot_same(&g_mv.sl[i].s, &s)) { w = &g_mv.sl[i]; break; }
            if (n) { if (w && w->by == r) *w = g_mv.sl[--g_mv.nsl]; return mv_block(r); }
            if (w && w->by == r && w->self == g_mv.me && (memcmp(&w->b, &v[0], sizeof v[0]) == 0)) return mv_skip(r);
            q = w ? w : g_mv.nsl < 512 ? &g_mv.sl[g_mv.nsl++] : 0; if (!q) { mv_write(&s, v[0]); return mv_skip(r); }
            q->s = s; q->a = now; q->b = v[0]; q->t0 = mv_clock(g_mv.me); q->ms = (uint32_t)(f * 1000 + .5f); q->eout = (int)mv_u32(z); q->ein = (int)mv_u32(z + 4); q->by = r; q->self = g_mv.me; return mv_skip(r); }
        case O_SEND: a = mv_resolve(mv_u32(d), &s) ? s.o : 0; b = mv_obj(mv_u32(d + 4)); v[0] = mv_rhs(d + 9, r->len > 14, &ok); if (!a || !b || !ok) return r->flags & 7;
            if (b->kind == M1_SET) for (i = 0; i < b->nit; i++) mv_send(mv_deref(b->it[i]), a, g_mv.self, mv_num(v[0])); else mv_send(b, a, g_mv.self, mv_num(v[0])); return r->flags & 7;
        case O_CHECKMSG: {
            M1Msg *was = g_mv.msg, *hit = 0; a = mv_resolve(mv_u32(d), &s) ? s.o : 0; o = g_mv.self; b = 0; if (!a || !o || o->kind != M1_ACTOR) return mv_skip(r);
            if (r->len > 4) { b = mv_resolve(mv_u32(d + 4), &s2) && !s2.v ? mv_deref(s2.o) : 0; v[0] = mv_rhs(d + 9, r->len > 14, &ok); if (!ok) return mv_skip(r); }
            for (i = 0; i < o->nin && !hit; i++) { M1Msg *m = &o->in[i]; if (m->at >= g_mv.now || m->msg != a->id) continue; if (r->len > 4 && b && b != g_mv.all && !(b->kind == M1_SET ? mv_in(b, m->who) || !strcasecmp(b->name, "message senders") : b == m->who)) continue; if (r->len > 4 && !mv_cmp(mv_dist(m->pos, o->pos) / 12 - m->value, d[8], mv_num(v[0]))) continue; hit = m; }          /* how far away it happened, in feet, less what was sent with it (0x42f260, 0x42f770) */
            if (!hit) return mv_skip(r);
            g_mv.msg = hit; res = mv_block(r); k = g_mv_done; g_mv.msg = was; g_mv_done = k; return res; }
        case O_DISPLACE: {
            float x[3] = {0, 0, 0}, q; mv_rhss(d + 5, e, 3, 0, 2, v, &ok); if (!ok || !mv_resolve(mv_u32(d), &s)) return r->flags & 7; o = mv_deref(s.o); h = mv_num(v[0]) * .01745329f; q = mv_num(v[1]) * .01745329f; f = mv_num(v[2]) * 12;
            if (d[4] != 1) { if (s.v && s.v->t >= 0x40) memcpy(x, s.v->v, 12); else if (o && !s.v) memcpy(x, o->pos, 12); }
            x[0] += sinf(h) * f * cosf(q); x[2] += cosf(h) * f * cosf(q); x[1] += sinf(q) * f;
            v[0].t = 0x40; memcpy(v[0].v, x, 12); if (s.v && s.v->t < 0x40 && s.o && s.o->kind == M1_VAR) *s.v = v[0]; else mv_write(&s, v[0]); return r->flags & 7; }
        case O_MOVETO: case O_MOVEFROM: {
            const uint8_t *z = d + (op == O_MOVETO ? 6 : 5); o = g_mv.self; if (!o || o->kind != M1_ACTOR || !mv_resolve(mv_u32(d), &s)) return mv_skip(r); v[0] = mv_rhs(z, e - z > 5, &ok); b = mv_deref(s.o); if (!b) return mv_skip(r);
            f = mv_num(v[0]) * 12;
#define MV_THERE(x) (op == O_MOVETO ? mv_dist(o->pos, x) <= f : mv_dist(o->pos, x) >= f)
#define MV_NEXT(x) (i = mv_in(b, x) - 1, d[4] == 2 ? mv_pick(b, 3) : b->it[(i + (d[4] == 1 ? b->nit - 1 : 1)) % b->nit])
            if (b->kind == M1_SET) {          /* a route: 0x4373a0. It goes on with the next marker, from the start only when the group is another one or has changed */
                if (!b->nit) return mv_skip(r);
                if (o->rset != b || o->rver != b->ver || !o->rnode) { o->rset = b; o->rver = b->ver; o->rnode = mv_pick(b, d[4] == 1 ? 2 : d[4] == 2 ? 3 : 1); }
                else if (o->rdir != d[4]) o->rnode = MV_NEXT(o->rnode);
                o->rdir = d[4]; for (k = 0, n = b->nit; n > 0 && MV_THERE(o->rnode->pos); n--) { k = 1; o->rnode = MV_NEXT(o->rnode); }
                if (k) { o->moving = 0; return mv_block(r); }
                b = o->rnode; }
            else if (!(op == O_MOVEFROM && b == o && !s.v) && MV_THERE(s.v && s.v->t == 0x40 ? s.v->v : b->pos)) { o->moving = 0; return mv_block(r); }
            k = d[op == O_MOVETO ? 5 : 4] - 1;          /* 0 = what fits its speed, 1 = ambient ...: one less than in "play" (0x4375c6, 0x437847) */
            if (k > 0) { if (o->amap && k <= 64) k = o->amap[k - 1].i + 1; if (!o->body) mv_anim(o, k); else if (mvh_anim_ms(o, k)) { o->areq = k; mv_anim(o, k); } }          /* only while under way: 0x4375c0. At the end a figure keeps what the block below plays, else "arrive, then wave" would start over in every tick */
            memcpy(o->dest, s.v && s.v->t == 0x40 ? s.v->v : b->pos, 12); if (op == O_MOVEFROM) for (k = 0; k < 3; k++) o->dest[k] = 2 * o->pos[k] - o->dest[k];
            if (op == O_MOVEFROM && fabsf(o->dest[0] - o->pos[0]) < .001f && fabsf(o->dest[2] - o->pos[2]) < .001f) { o->dest[0] += 1200 * sinf(o->face * .01745329f); o->dest[2] += 1200 * cosf(o->face * .01745329f); }          /* away from its own place = straight on, without a look at the distance (0x4377f7, 0x424437): cars */
            o->moving = 1; return mv_skip(r); }
        case O_TURN: o = g_mv.self; f = mv_angle(d, r->len > 6, 1, &ok); if (!o || o->kind != M1_ACTOR || !ok) return mv_skip(r); h = mv_wrap(f - o->face); if (d[r->len - 1]) { k = d[r->len - 1]; if (o->amap && k <= 64) k = o->amap[k - 1].i + 1; if (mvh_anim_ms(o, k)) { o->areq = k; mv_anim(o, k); } } o->tdiff = h; if (fabsf(h) < 1) { o->face = f; return mv_block(r); }
            f = (mv_num(o->p[15]) > 0 ? mv_num(o->p[15]) : 360) * (g_mv.now - g_mv.last) * .001f; o->face = mv_wrap(o->face + (h > f ? f : h < -f ? -f : h)); return mv_skip(r);
        case O_TELEPORT: o = g_mv.self; if (!o) return r->flags & 7; { uint32_t tr = mv_u32(d); memset(&s, 0, sizeof s); if (tr == 0x3fffbu << 14) { b = g_mv.msg ? g_mv.msg->who : 0; if (!b) return r->flags & 7; } else { if (!mv_resolve(tr, &s)) return r->flags & 7; b = mv_deref(s.o); if (!b && !s.v) return r->flags & 7; } }
            if (b && b->kind == M1_SET) { b = d[4] == 2 ? mv_pick(b, 3) : d[4] == 1 ? mv_pick(b, 2) : mv_pick(b, 1); if (!b) return r->flags & 7; }
            if (g_mv.trace > 1 && strstr(o->name, " Actor")) mv_log("%s teleports to %s (%s, record %d)", o->name, b ? b->name : "a place", g_mv.me->name, g_mv.pc - 1);
            o->att = b && b->hook && o->body && b->hookof != o ? b : 0;          /* from now on it hangs on that joint (0x42b250), until it is put somewhere else */
            { float q[3], here[3]; memcpy(q, s.v && s.v->t == 0x40 ? s.v->v : b ? b->pos : o->pos, 12); memcpy(here, o->pos, 12); memcpy(o->pos, q, 12); mv_rhss(d + 5, e, 2, 0, 1, v, &ok); memcpy(o->pos, here, 12);          /* "facing X" is the direction from there, not from where it stood ("to my first waypoint, facing me"; the warps: "facing my receiver + 180" = away from it) */
              f = ok ? mv_num(v[1]) : 0; h = !ok ? o->face : mv_num(v[0]);
              if (f > 0) { o->gt0 = g_mv.now; o->gms = (uint32_t)(f * 1000); memcpy(o->gfrom, o->pos, 12); memcpy(o->gto, q, 12); } else { o->gms = 0; memcpy(o->pos, q, 12); } o->face = h; o->moving = o->drive = 0; mvh_changed(o, 0); } return r->flags & 7;
        case O_CAMERA: o = mv_deref(mv_obj(mv_u32(d))); if (o && o->kind == M1_CAMERA) mv_curcam(o); mvh_camera(o, d[4], mv_f32(d + 5), d[9], d[9] ? mv_f32(d + 10) : 0); return r->flags & 7;
        case O_RESET: mv_reset(mv_obj(mv_u32(d))); return r->flags & 7;
        case O_REMOVE: o = mv_obj(mv_u32(d)); if (!o) return r->flags & 7; if (o->kind == M1_SET) { M1Obj *t = mv_newset(0, "t"); for (i = 0; i < o->nit; i++) mv_add(t, o->it[i]); for (i = 0; i < t->nit; i++) mv_remove(mv_deref(t->it[i])); free(t->it); free(t); } else mv_remove(o); return r->flags & 7;
        case O_BEHAVIOR: i = (int)(mv_u32(d) >> 14) - 0x3fc0d; o = i >= 0 && i < g_mv.sc->nloc && g_mv.me->loc ? g_mv.me->loc[i] : 0; if (o && o->kind == M1_VAR) o = o->ref; if (o && o->kind == M1_BEHAVIOR) { if (g_mv.trace > 1) mv_log("%s#%d -> %s", g_mv.me->name, g_mv.me->id, o->name); g_mv.me->beh = o->beh; } return r->flags & 7;
        case O_PLAY: o = mv_resolve(mv_u32(d), &s) ? s.o : 0; if (o && o->kind == M1_SET) o = mv_pick(o, 3); o = mv_deref(o); if (o && !o->many && mvh_sound_time(o, 1) > 0) for (i = 0; i < 8; i++) if (g_mv.self && o->who[i] == g_mv.self) return r->flags & 7;          /* this figure's is still running: it goes on (0x418fb0) */
            if (o) { o->who[o->whon++ & 7] = g_mv.self; o->who[o->whon++ & 7] = g_mv.me; mvh_play_sound(o); } return r->flags & 7;
        case O_STOP: o = mv_resolve(mv_u32(d), &s) ? mv_deref(s.o) : 0; if (o && o->kind == M1_SET) { for (i = 0; i < o->nit; i++) mvh_stop_sound(mv_deref(o->it[i])); } else mvh_stop_sound(o); return r->flags & 7;
        case O_CUT: return mv_cut(d[0]) ? mv_block(r) : mv_skip(r);
        case O_PLAYER: if (g_mv.self && g_mv.self->kind == M1_ACTOR) { if (g_mv.self->state >= 2) mv_activate(g_mv.self); g_mv.self->state = 0; b = mv_resolve(mv_u32(d), &s) ? mv_deref(s.o) : 0; g_mv.self->pad = b && !strstr(b->name, "no controller"); mv_add(g_mv.players, g_mv.self);          /* at once, also when somebody else gives the command (0x42e530): after a switch at a totem nobody was the player */
            mvh_player(g_mv.self); } return r->flags & 7;
        case O_FOV: {
            int e1, e2, q = 0; o = g_mv.self; h = 0;
            for (e1 = 5; e1 <= 11 && !q; e1 += 6) for (e2 = 5; e2 <= 11 && !q; e2 += 6) { int w = e1 + e2 + 4, l = r->len - w - 2, x; if ((e1 == 11 && d[0] != 2) || (e2 == 11 && d[e1] != 2) || (l != 5 && l != 11) || (l == 11 && d[w + 1] != 2) || d[w] > 5 || d[r->len - 1] > 1) continue; x = (int)(mv_u32(d + e1 + e2) >> 14); if (!(x < g_mv.sc->next || (x >= 0x3fc0d && x - 0x3fc0d < g_mv.sc->nloc) || x >= 0x3fffa)) continue; q = 1;
                h = mv_angle(d, e1 == 11, 1, &ok); v[1] = mv_rhs(d + e1, e2 == 11, &ok); v[2] = mv_rhs(d + w + 1, l == 11, &ok); i = d[w]; { uint32_t cr = mv_u32(d + e1 + e2); b = cr == 0x3fffbu << 14 ? (g_mv.msg ? g_mv.msg->who : 0) : mv_resolve(cr, &s) ? mv_deref(s.o) : 0; } }
            if (!q || !ok || !b || !o) return mv_skip(r);
            { M1Obj *was = g_mv.subset, *sub = mv_newset(M1_ACTOR, "subset"), *one[1]; float *keys = 0; M1Obj **l = b->kind == M1_SET ? b->it : one; one[0] = b; n = b->kind == M1_SET ? b->nit : 1;
              for (k = 0; k < n; k++) { a = mv_deref(l[k]); if (!a || a == o) continue; f = mv_dist(a->pos, o->pos) / 12; if (!mv_cmp(f, i, mv_num(v[2]))) continue; if (mv_num(v[1]) < 360 && fabsf(mv_wrap(atan2f(a->pos[0] - o->pos[0], a->pos[2] - o->pos[2]) * 57.29578f - h)) > mv_num(v[1]) / 2) continue; if (d[r->len - 1] && !mvh_seen(o, a)) continue; mv_addkey(sub, a, f, &keys); }
              free(keys);
              if (!sub->nit) { free(sub->it); free(sub); return mv_skip(r); }
              g_mv.subset = sub; res = mv_block(r); k = g_mv_done; g_mv.subset = was; g_mv_done = k; free(sub->it); free(sub); return res; } }
        case O_BLOCK: return mv_block(r);
    }
    g_mv.unknown++; return mv_skip(r);
}

static void mv_forget(M1Obj *o) { int i, k; for (i = k = 0; i < o->nin; i++) if (o->in[i].at >= g_mv.now) o->in[k++] = o->in[i]; o->nin = k; }          /* a message can be read for one tick, also by somebody else who directs the figure */
static void mv_run(M1Obj *o)
{   /* one tick of an actor: PRESCRIPT with STARTUP and SHUTDOWN in it, then the behaviour */
    M1Script *sc = o->script; int k, end, blocks = 0, go = 1, n = o->nin; uint32_t now = g_mv.now; if (!sc) return;
    mv_senders(o);
    g_mv.me = g_mv.self = g_mv.ctl = o; g_mv.each = g_mv.found = 0; g_mv.subset = 0; g_mv.sc = sc; g_mv.pc = 1; end = 1 + (int)(sc->r[0].flags >> 11);
    while (g_mv.pc < end) {
        const M1Rec *r = &sc->r[g_mv.pc];
        if (r->op == 255 && blocks < 2) {
            blocks++; if (blocks == 1 ? o->started : o->state < 2) { g_mv.pc += 1 + (int)(r->flags >> 11); continue; }
            if (blocks == 1) o->started = 1;
            g_mv.pc++; k = mv_block(r); if (blocks == 2 && o->state >= 2) { go = 0; break; } if (k != 1) { go = 0; break; } continue;
        }
        if ((k = mv_exec()) != 1) { go = 0; break; }
    }
    if (go && o->beh >= 0 && o->state < 2 && sc->behpc[o->beh]) { g_mv.pc = sc->behpc[o->beh]; mv_exec(); }
    (void)n; (void)now;          /* what it was told is dropped when all have had their turn: the card the elephant throws tells the scene too that Marty has it */
}
/* Boxes that meet: both figures get "hit actor" with value 0, once a tick (0x42f660). Box x y z = middle from the place, w l h = size, feet, both in the figure's own directions. A figure with a model turns its
 * box with it; without one the box stands as it was placed in the level, whatever way a script lets the figure face (0x42b930 sets the heading only, 0x4477d0 takes the matrix of the level file): many doors and
 * triggers are turned towards something by their script. Boxes that moved are looked at all along the way (0x451480). */
typedef struct { M1Obj *o; float r, c[3], v[3], h[3], m[3][3]; } M1Box;
static int mv_box(M1Obj *o, M1Box *b)
{
    int i, k; float s, c, q[3]; b->o = o; b->h[0] = mv_num(o->p[36]) * 6; b->h[1] = mv_num(o->p[38]) * 6; b->h[2] = mv_num(o->p[37]) * 6; if (b->h[0] <= 0 || b->h[1] <= 0 || b->h[2] <= 0) return 0;
    if (o->mat && !o->body) for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) b->m[i][k] = mv_f32(o->mat + 16 * i + 4 * k);
    else { s = sinf(o->face * .01745329f); c = cosf(o->face * .01745329f); memset(b->m, 0, sizeof b->m); b->m[0][0] = b->m[2][2] = c; b->m[0][2] = -s; b->m[2][0] = s; b->m[1][1] = 1; }
    q[0] = mv_num(o->p[33]) * 12; q[1] = mv_num(o->p[35]) * 12; q[2] = mv_num(o->p[34]) * 12; b->r = mv_len(b->h[0], b->h[1], b->h[2]);
    for (k = 0; k < 3; k++) { b->c[k] = o->pos[k] + q[0] * b->m[0][k] + q[1] * b->m[1][k] + q[2] * b->m[2][k]; b->v[k] = o->pos[k] - o->was[k]; }
    s = mv_len(b->v[0], b->v[1], b->v[2]); if (s > 72) b->v[0] = b->v[1] = b->v[2] = 0; else b->r += s; return 1;          /* further than 6 ft in a tick: put somewhere else */
}
static int mv_apart(const M1Box *a, const M1Box *b, const float *d, const float *v, float x, float y, float z)          /* a direction that keeps the two apart all the time */
{
    float r = 0, p = d[0] * x + d[1] * y + d[2] * z, q = p + v[0] * x + v[1] * y + v[2] * z; int i;
    for (i = 0; i < 3; i++) r += a->h[i] * fabsf(a->m[i][0] * x + a->m[i][1] * y + a->m[i][2] * z) + b->h[i] * fabsf(b->m[i][0] * x + b->m[i][1] * y + b->m[i][2] * z);
    return (p > r && q > r) || (p < -r && q < -r);
}
static int mv_boxes(const M1Box *a, const M1Box *b)
{
    float d[3], v[3]; int i, k; for (i = 0; i < 3; i++) { v[i] = b->v[i] - a->v[i]; d[i] = b->c[i] - a->c[i] - v[i]; }
    for (i = 0; i < 3; i++) if (mv_apart(a, b, d, v, a->m[i][0], a->m[i][1], a->m[i][2]) || mv_apart(a, b, d, v, b->m[i][0], b->m[i][1], b->m[i][2])) return 0;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) { const float *p = a->m[i], *q = b->m[k]; float x = p[1] * q[2] - p[2] * q[1], y = p[2] * q[0] - p[0] * q[2], z = p[0] * q[1] - p[1] * q[0]; if (x * x + y * y + z * z > 1e-4f && mv_apart(a, b, d, v, x, y, z)) return 0; }
    return 1;
}
static int mv_meet(M1Obj *a, M1Obj *b) { M1Box x, y; if (!mv_box(a, &x) || !mv_box(b, &y)) return 0; memset(x.v, 0, 12); memset(y.v, 0, 12); return mv_boxes(&x, &y); }          /* where they are now */
/* Where they touch: boxes that were in one another before: the middle of the own box (0x448c40); else about where they meet. Scripts ask how far from their place that is: "hit actor > 0" is any touch, "<= 10" one near by. */
static void mv_into(const M1Box *b, float *p) { float d[3], q[3]; int i, k; for (k = 0; k < 3; k++) { d[k] = p[k] - b->c[k]; q[k] = b->c[k]; } for (i = 0; i < 3; i++) { float t = d[0] * b->m[i][0] + d[1] * b->m[i][1] + d[2] * b->m[i][2]; t = t > b->h[i] ? b->h[i] : t < -b->h[i] ? -b->h[i] : t; for (k = 0; k < 3; k++) q[k] += t * b->m[i][k]; } memcpy(p, q, 12); }
static void mv_sendat(M1Obj *to, M1Obj *msg, M1Obj *from, const float *at) { int n = to->nin; mv_send(to, msg, from, 0); if (to->nin > n) memcpy(to->in[n].pos, at, 12); }
static void mv_touched(const M1Box *a, const M1Box *b, M1Obj *msg)
{
    M1Box x = *a, y = *b; float p[3]; int k; for (k = 0; k < 3; k++) { x.c[k] -= x.v[k]; y.c[k] -= y.v[k]; x.v[k] = y.v[k] = 0; }
    int in = mv_boxes(&x, &y); if (!in) { memcpy(p, b->c, 12); mv_into(a, p); mv_into(b, p); }
    if (a->o->body) mv_sendat(b->o, msg, a->o, in ? y.c : p); if (b->o->body) mv_sendat(a->o, msg, b->o, in ? x.c : p);          /* one without a model only listens (0x448c14): nobody hears of it. The counter panel stood invisible in front of the fishing rod */
}
/* Every pair of figures whose boxes meet hears of it (0x448800), not only the player's: shells and tanks, the claw swipe (a figure of its own whose messages Alex's script reads) and foosas. */
static void mv_touch(void)
{
    static M1Box *l; static int room; int i, j, n = 0; M1Obj *msg = mv_global(M1_MESSAGE, "hit actor");
    if (room < g_mv.actors->nit) { room = g_mv.actors->nit + 256; l = realloc(l, room * sizeof *l); }
    for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *o = g_mv.actors->it[i]; if (o->kind == M1_ACTOR && !o->frozen && o->state < 2 && mv_box(o, &l[n])) n++; }
    for (i = 0; i < n; i++) for (j = i + 1; j < n; j++) {
        M1Obj *a = l[i].o, *b = l[j].o; if ((!a->body && !b->body) || (a->att && a->att->hookof == b) || (b->att && b->att->hookof == a)) continue; float x = l[i].c[0] - l[j].c[0], z = l[i].c[2] - l[j].c[2], r = l[i].r + l[j].r; if (x * x + z * z > r * r) continue;
        if (a->state && b->state && mv_num(a->p[44]) && mv_num(b->p[44]) && fabsf(a->p[7].v[0]) + fabsf(a->p[7].v[2]) + fabsf(b->p[7].v[0]) + fabsf(b->p[7].v[2]) < .1f) continue;          /* two solid ones that stand: there one of them would have stopped */
        if (!mv_boxes(&l[i], &l[j])) continue; mv_touched(&l[i], &l[j], msg);
        if (g_mv.trace) { static const char *who; if (!who && !(who = getenv("MAD2_MP_TOUCH"))) who = ""; if (*who && (strstr(a->name, who) || strstr(b->name, who))) mv_log("%s#%d touches %s#%d at %.0f %.0f %.0f", a->name, a->id, b->name, b->id, b->pos[0], b->pos[1], b->pos[2]); }
    }
    for (i = 0; i < g_mv.actors->nit; i++) memcpy(g_mv.actors->it[i]->was, g_mv.actors->it[i]->pos, 12);
}
/* The body of a figure: it turns, gets going, slows down, falls, lands and is stopped by walls. Simpler than the first game's (no pushing, no slopes, a figure is a point with a width), but with its numbers and its
 * order: 0x4243d0 (which way), 0x426920 (speeds), 0x425bc5 (contacts). All speeds are units a second, 12 units = 1 foot. */
static void mv_tell(M1Obj *o, const char *what, float x, float y, float z) { M1Obj *m = mv_get(M1_MESSAGE, what); if (g_mv.trace > 1) mv_log("%s: %s at %.0f %.0f %.0f%s", o->name, what, o->pos[0], o->pos[1], o->pos[2], m ? "" : " (nobody asks)"); if (m) { mv_send(o, m, 0, 0); if (o->nin) { float *q = o->in[o->nin - 1].pos; q[0] = o->pos[0] + x; q[1] = o->pos[1] + y; q[2] = o->pos[2] + z; } } }
/* Which animation a player shows when no script asks for one: by its speed, by turning, falling and landing (0x4235b0). The limits and paces are in its settings, 0x78 on. */
static int mv_auto(M1Obj *o, int a, int b, int c) { int k = mvh_anim_ms(o, a + 1) ? a : mvh_anim_ms(o, b + 1) ? b : c; if (o->amap) k = o->amap[k].i; if (!mvh_anim_ms(o, k + 1)) return 0; mv_anim(o, k + 1); return 1; }
static void mv_pick_anim(M1Obj *o)
{
    const float *v = o->p[7].v; int k = 0, cur = o->anim - 1, over = !o->anim || g_mv.now - o->animt >= mvh_anim_ms(o, o->anim), ask = o->areq; const uint8_t *w = o->gait; float sp = sqrtf(v[0] * v[0] + v[2] * v[2]) / 12, s, t[4], a = o->face * .01745329f;
    o->areq = 0; o->arate = 1; if (ask || !w) return; if (over && o->animdone != 2) { o->animdone = 0; if (o->anim) o->animt = g_mv.now; }
    if (o->state) { if (!o->anim) mv_auto(o, 0, 0, 0); return; }          /* only for a player (0x428f7b: flag 0x8000000, set by 0x424500): everybody else goes on with what was asked for last, a fallen bridge stays down */
    s = o->moving && v[0] * sinf(a) + v[2] * cosf(a) >= 0 ? sp : 0; t[0] = .05f; t[1] = mv_f32(w); t[2] = mv_f32(w + 4); t[3] = mv_num(o->p[14]);
    if (o->air && (g_mv.now - o->left > 1000 || cur == 4 || cur == 5 || (mv_num(o->p[28]) > 0 && o->pos[1] - mvh_ground(o, 18) > 24 && v[1] < -1))) { if (v[1] >= 0) mv_auto(o, 4, 4, 0); else if (cur != 4 || over) mv_auto(o, 5, 5, cur < 0 ? 0 : cur); return; }
    if (!o->air && o->left == g_mv.now && (cur == 4 || cur == 5) && mv_auto(o, s > t[2] ? 0x2e : 0x2d, 0x2d, 0)) return;
    if (cur == 0x32 && !over) return;
    if (s > t[2]) { if (cur == 0x2e && !over) return; mv_auto(o, 3, 2, 1); k = 3; }
    else if (s > t[1]) { if (cur == 3 && s > (t[1] + t[2]) / 2) return; mv_auto(o, 2, 1, 3); k = 2; }
    else if (s > t[0]) { if (cur == 2 && s > t[1] / 2) return; mv_auto(o, 1, 2, 3); k = 1; }
    if (k) { a = t[k] > t[k - 1] ? (s - t[k - 1]) / (t[k] - t[k - 1]) : 1; if (k == 3) a = t[3] > t[2] ? (s - t[2]) / (t[3] - t[2]) : 1; a = ((int)mv_u32(w + 8 * k) + (a > 1 ? 1 : a) * ((int)mv_u32(w + 4 + 8 * k) - (int)mv_u32(w + 8 * k))) * .01f; o->arate = a > 0 ? a : 0; return; }
    if (fabsf(o->tdiff) > 1) { if (cur == 1 && !over) return; mv_auto(o, o->tdiff > 0 ? 0x2b : 0x2c, 1, 0); return; }
    if ((cur == 0x2d || cur == 0x30 || cur == 0x31) && !over) return;
    if (cur == 1 && sp > .05f) return;
    if (cur == 3 && sp > t[3] * .75f && !o->moving && mv_auto(o, 0x30, 0x31, 0)) return;
    mv_auto(o, 0, 0, 0);
}
static void mv_body(M1Obj *o, float dt)
{
    float *v = o->p[7].v, d[3] = {0, 0, 0}, n[3] = {0, 1, 0}, w[3], f = 0, l, sp, top, turn, acc, dec, g; int k, type = (int)mv_num(o->p[18]), slide = 0;
    if (o->p[7].t != 0x50) return;
    int stick = o->pad && o->state == 0 && !o->moving && !mvh_own(o); float x = 0, y = 0, m = 0;          /* "run as player" with a controller; a "move to" of its script goes first */
    if (stick) { x = mvh_button(1, 16) - mvh_button(1, 15); y = mvh_button(1, 17) - mvh_button(1, 18); x = fabsf(x) < 40 ? 0 : (x - copysignf(40, x)) / 60; y = fabsf(y) < 40 ? 0 : (y - copysignf(40, y)) / 60; m = sqrtf(x * x + y * y); if (m <= .05f) m = 0; if (m > 1) m = 1; o->moving = m > 0; }
    mv_pick_anim(o); o->tdiff = 0;
    if (o->air || mv_dist(o->bat, o->pos) > .01f) o->air = 1; else if (v[1] > .1f) o->air = 1, o->left = g_mv.now; else v[1] = 0;          /* put somewhere by a script: it falls to the ground from there (0x424950) */
    k = o->air ? 19 : 14; top = mv_num(o->p[k]) * 12; turn = mv_num(o->p[k + 1]) * dt; acc = mv_num(o->p[k + 2]) * 12 * dt; dec = mv_num(o->p[k + 3]) * 12 * dt;
    sp = sqrtf(v[0] * v[0] + v[2] * v[2]); if (stick) {
        /* the stick moves it, seen from the camera (0x42914f, 0x4273a8): the less it is pushed the slower, sharp turns are slow too; standing it turns first, and turning round it stops */
        float h, a; h = mv_wrap(mvh_camera_value(0, 17) + atan2f(x, y) * 57.29578f); d[0] = sinf(h * .01745329f); d[2] = cosf(h * .01745329f); if (!o->moving) d[0] = d[2] = acc = 0;
        else {
            if (type != 4) { l = mv_wrap(h - o->face); o->tdiff = l; a = m * m; if (sp > 0 || a < .5f) a *= fabsf(l) / 45; turn *= a < .1f ? .1f : a > 1 ? 1 : a; top *= (180 - fabsf(l)) / 180; o->face = mv_wrap(o->face + (l > turn ? turn : l < -turn ? -turn : l)); }
            top *= m; a = o->face * .01745329f; x = sinf(a); y = cosf(a);
            if (acc > 0 && (type == 0 || type == 3) && x * d[0] + y * d[2] < (sp > 0 ? -.7071f : .9962f)) { acc = 0; if (type == 0) v[0] = v[2] = 0; }
            else if (acc > 0 && type != 4) { d[0] = x; d[2] = y; if (type == 0) { v[0] = x * sp; v[2] = y * sp; } }
        }
    }
    else {
    if (o->moving) { d[0] = o->dest[0] - o->pos[0]; d[2] = o->dest[2] - o->pos[2]; f = sqrtf(d[0] * d[0] + d[2] * d[2]); if (f > .001f) { d[0] /= f; d[2] /= f; } else o->moving = 0; }
    if (o->moving && type != 4) { l = mv_wrap(atan2f(d[0], d[2]) * 57.29578f - o->face); o->tdiff = l; o->face = mv_wrap(o->face + (l > turn ? turn : l < -turn ? -turn : l)); }
    if (o->moving && acc > 0) {
        float a = o->face * .01745329f, x = sinf(a), z = cosf(a); if (type == 0 || type == 3) if (x * d[0] + z * d[2] < .7071f) acc = 0;          /* it turns first, then it runs */
        if (type != 4) { d[0] = x; d[2] = z; } slide = 1;
    } else acc = 0;
    }
    sp = sqrtf(v[0] * v[0] + v[2] * v[2]); if (sp <= dec) v[0] = v[2] = 0; else { l = sp - dec; if (l > top + 1.2f) top = l; v[0] *= l / sp; v[2] *= l / sp; }          /* pushed faster than it can run: it only slows down */
    v[0] += d[0] * acc; v[2] += d[2] * acc; sp = sqrtf(v[0] * v[0] + v[2] * v[2]); if (sp > top) { l = sp > 0 ? top / sp : 0; v[0] *= l; v[2] *= l; sp = top; }
    if (o->air) { v[1] -= mv_num(o->p[29]) * 12 * dt; if (o->coast > 0) { l = v[1] + mv_num(o->p[27]) * 12 * dt; g = mv_num(o->p[26]) * 12; v[1] = l < g ? l : g; o->coast -= dt; } l = -mv_num(o->p[28]) * 12; if (v[1] < l) v[1] = l; }
    memcpy(w, o->pos, 12); for (k = 0; k < 3; k++) d[k] = v[k] * dt;
    if (slide && f > 0 && f <= sp * dt && !(o->air && type == 4)) { d[0] = o->dest[0] - o->pos[0]; d[2] = o->dest[2] - o->pos[2]; }          /* nobody runs past the mark */
    if (stick && sp > .1f && mv_num(o->p[44])) {          /* solid figures stop the one the stick moves; both hear of it, like when they touch. The others still walk through each other */
        M1Obj *hit = mv_global(M1_MESSAGE, "hit actor"); float at[3]; memcpy(at, o->pos, 12);
        for (k = 0; k < g_mv.actors->nit; k++) {
            M1Obj *b = g_mv.actors->it[k]; if (b == o || b->kind != M1_ACTOR || b->frozen || b->state >= 2 || !mv_num(b->p[44]) || mv_meet(o, b)) continue;          /* one that is in it already may leave */
            o->pos[0] = at[0] + d[0]; o->pos[2] = at[2] + d[2];
            if (mv_meet(o, b)) { o->pos[2] = at[2]; if (!mv_meet(o, b)) d[2] = 0; else { o->pos[0] = at[0]; o->pos[2] = at[2] + d[2]; if (mv_meet(o, b)) d[2] = 0; d[0] = 0; } { M1Box p, q; float w2[3]; if (mv_box(o, &p) && mv_box(b, &q)) { memcpy(w2, q.c, 12); mv_into(&p, w2); mv_into(&q, w2); mv_sendat(b, hit, o, w2); mv_sendat(o, hit, b, w2); } } }
            memcpy(o->pos, at, 12);
        }
    }
    if (mv_num(o->p[45]) && sp > .1f) {
        l = mvh_wall(o, d, n); if (l < 1) { d[0] *= l; d[2] *= l; g = v[0] * n[0] + v[2] * n[2]; if (g < 0) { float b = 2 * g; mv_tell(o, "hit wall", -n[0] * 12, 0, -n[2] * 12); mv_tell(o, "wall normal", n[0] * 120, 0, n[2] * 120); mv_tell(o, "bounce normal", v[0] - b * n[0], v[1], v[2] - b * n[2]);
            g *= 1 + mv_num(o->p[32]); v[0] -= g * n[0]; v[2] -= g * n[2]; } }
    }
    for (k = 0; k < 3; k++) o->pos[k] += d[k];
    { float far_ = sqrtf(d[0] * d[0] + d[2] * d[2]) + 6;          /* a fast one (Melman's spin: 16 units a tick) climbs as steeply as 45 degrees; looked for from too low the ground was missed and it went under it */
    if (!o->air) { if (d[0] || d[2]) { g = mvh_ground(o, far_ > 18 ? far_ : 18); if (g < -1e29f) g = o->pos[1]; if (g < o->pos[1] - 12) { o->air = 1; o->left = g_mv.now; v[1] = 0; mv_tell(o, "left ground", 0, 0, 0); } else o->pos[1] = g; } }
    else if (v[1] <= 0 && mv_num(o->p[28]) > 0) { g = mvh_ground(o, far_ - d[1]); if (g < -1e29f) { v[1] = 0; o->pos[1] -= d[1]; }          /* nothing at all below: it stays up */
        else if (o->pos[1] <= g + .3f) {
        o->pos[1] = g; mv_tell(o, "hit ground", 0, 0, 0); if (v[1] < -12) mv_tell(o, "bounce normal", v[0], -v[1], v[2]);
        v[1] *= -mv_num(o->p[32]); if (v[1] < 24) { v[1] = 0; o->air = 0; o->left = g_mv.now; } } }
    else if (v[1] > 0 && far_ > 6.1f && mv_num(o->p[28]) > 0) { g = mvh_ground(o, far_); if (g > o->pos[1] && g < w[1] + far_) o->pos[1] = g; } }
    memcpy(o->bat, o->pos, 12);
}
static float mv_near(M1Obj *o) { float b = 1e30f, f; int i; for (i = 0; i < g_mv.players->nit; i++) { f = mv_dist(g_mv.players->it[i]->pos, o->pos); if (f < b) b = f; } return b; }

static void mv_setvar(const char *name, M1Val v) { M1Obj *o = mv_global(M1_VAR, name); o->base = M1_VAR; o->val = v; }
/* the groups the game itself keeps: [NPCs] = everybody at work who is no player, [dead] = removed for good, [inactive] = too far away; sprite:[active] and [players] are kept where they change */
static void mv_groups(void)
{
    M1Obj *a = mv_global(M1_SET, "NPCs"), *d = mv_global(M1_SET, "dead"), *l = mv_global(M1_SET, "inactive"), *pa = mv_global(M1_SET, "particle active"), *o; a->nit = d->nit = l->nit = pa->nit = 0;
    for (int i = 0; i < g_mv.actors->nit; i++) { o = g_mv.actors->it[i]; if (o->kind == M1_PARTICLE && o->state == 1) mv_put(pa, o); if (o->kind != M1_ACTOR || o->frozen) continue; if (o->state == 1) mv_put(a, o); else if (o->state == 2 && !o->proto && !(o->stale && (mv_num(o->gone[0]) || mv_num(o->gone[1])))) mv_put(o->stale ? d : l, o); }
}
static void mv_tick(uint32_t ms)
{
    int i, k, n; M1Obj *o; mv_groups(); g_mv.last = g_mv.now; g_mv.now += ms; mv_setvar("Script Time", mv_flt(g_mv.now * .001f));
    for (i = 0; i < g_mv.nsl; i++) {          /* the running slides; ease out / in = percent of the way with soft start / end */
        M1Slide *q = &g_mv.sl[i]; float t = q->ms ? (float)(mv_clock(q->self) - q->t0) / q->ms : 1, u; M1Val v = q->b; int c;
        if (t >= 1) { mv_write(&q->s, v); *q = g_mv.sl[--g_mv.nsl]; i--; continue; }
        u = t; if (q->eout > 0 || q->ein > 0) { float a = q->eout / 100.f, b = q->ein / 100.f, s = 1 / (1 - a / 2 - b / 2); if (a + b > 1) { a /= a + b; b = 1 - a; s = 2; } u = t < a ? s * t * t / (2 * a) : t < 1 - b ? s * (t - a / 2) : 1 - (b > 0 ? s * (1 - t) * (1 - t) / (2 * b) : 0); }
        if (q->a.t == 0x20 && v.t == 0x20) for (c = 0; c < 4; c++) v.c[c] = (uint8_t)(q->a.c[c] + (v.c[c] - q->a.c[c]) * u);
        else if (q->a.t == 0x30) { for (c = 0; c < 2; c++) v.xy[c] = q->a.xy[c] + ((q->b.t == 0x30 ? q->b.xy[c] : mv_num(q->b)) - q->a.xy[c]) * u; v.t = 0x30; }
        else if (q->a.t == 0 && q->b.t == 0) v = mv_int((int)(q->a.i + (q->b.i - q->a.i) * u)); else v = mv_flt(mv_num(q->a) + (mv_num(q->b) - mv_num(q->a)) * u);
        mv_write(&q->s, v);
    }
    for (i = 0; i < g_mv.actors->nit; i++) { o = g_mv.actors->it[i]; if (o->frozen) continue;
        if (o->att) { M1Obj *u = o->att->hookof; if (u->state >= 2 || o->state >= 2) o->att = 0; else { mv_propset(u, 9); memcpy(o->pos, o->att->pos, 12); o->face = o->att->face; o->tilt = o->roll = 0; o->moving = 0; o->tdiff = 0; if (o->p[7].t == 0x50) memset(o->p[7].v, 0, 12); mv_pick_anim(o); continue; } }
        if (o->kind == M1_ACTOR && o->state < 2 && (k = mvh_own(o))) { if (!o->air && mvh_face(o)) mv_tell(o, "hit face trigger", 0, 0, 0); o->drive = o->moving; o->moving = k > 1; if (o->body && o->p[7].t == 0x50) mv_pick_anim(o); o->tdiff = 0; o->moving = 0; continue; } if (o->kind == M1_ACTOR && o->state < 2 && o->body) { mv_body(o, ms * .001f); o->moving = 0; if (!o->air && mvh_face(o)) mv_tell(o, "hit face trigger", 0, 0, 0); continue; } if (o->kind == M1_ACTOR && o->state < 2 && !o->moving && o->p[7].t == 0x50) for (k = 0; k < 3; k++) o->pos[k] += o->p[7].v[k] * ms * .001f; if (o->kind == M1_ACTOR && o->moving && o->state < 2) { float sp = mv_num(o->p[14]) * 12 * ms * .001f, l = mv_dist(o->pos, o->dest); if (l > .01f) { o->face = atan2f(o->dest[0] - o->pos[0], o->dest[2] - o->pos[2]) * 57.29578f; if (sp > l) sp = l; for (k = 0; k < 3; k++) o->pos[k] += (o->dest[k] - o->pos[k]) * sp / l; } o->moving = 0; } }
    mv_touch();
    n = g_mv.actors->nit;
    for (k = 0; k < 2; k++) for (i = 0; i < n; i++) {          /* players first */
        o = g_mv.actors->it[i]; if (o->kind != M1_ACTOR || o->frozen || o->state >= 2 || (o->state == 0) != !k) continue;
        if (o->gms) { float t = (float)(g_mv.now - o->gt0) / o->gms; int c; if (t >= 1) t = 1, o->gms = 0; for (c = 0; c < 3; c++) o->pos[c] = o->gfrom[c] + (o->gto[c] - o->gfrom[c]) * t; if (o->gms) { o->wait = 0; mv_halt(o, 1); continue; } }          /* 0x429a80: its script waits meanwhile */
        if (o->wait) { o->wait = 0; mv_halt(o, 1); continue; }
        mv_halt(o, 0);
        if (o->state == 1 && g_mv.mode[g_mv.level] == 2) { float a = mv_num(o->p[11]), b = mv_num(o->p[12]); if (a + b > 0 && a + b < 1e30f && g_mv.players->nit && mv_near(o) > (a + b) * 12) { mv_home(o, 0); o->state = o->proto ? 3 : 2; } }
        if (o->state == 0) { o->state = 1; mv_run(o); if (o->state) mv_drop(g_mv.players, o); if (o->state == 1) o->wait = 1; /* not twice in one tick: 0x437fa7 */ } else { mv_run(o); if (o->state == 0) mv_add(g_mv.players, o); }
    }
    if (g_mv.mode[g_mv.level] != 3) for (i = 0; i < n && i < g_mv.actors->nit; i++) { o = g_mv.actors->it[i]; if (o->nin && !o->frozen) mv_forget(o); }          /* a pause keeps messages: the card's hit tells the Camel scene after the card's cut-scene end thaws it, as in the original; the card's own script has already run during the pause */
    for (i = 0; i < g_mv.actors->nit; i++) {
        o = g_mv.actors->it[i]; if (o->kind != M1_ACTOR) { if (o->state == 3) { mv_drop(g_mv.actors, o); i--; } continue; } if (o->state < 2 || o->frozen) continue;
        if (o->started) { mv_run(o); if (o->state < 2) continue; o->started = 0; mv_drop(g_mv.players, o); if (o->proto) mv_drop(mv_propset(o->proto, 13), o); mvh_removed(o); o->stale |= o->proto ? 1 : 0; }
        mv_drop(g_mv.players, o);          /* also one whose script never had a turn (the cameraman of Save the Lemurs) */
        if (o->state == 3 || o->proto) { mv_drop(g_mv.actors, o); i--; continue; }
        if (!o->stale) { float a = mv_num(o->p[11]), b = mv_num(o->p[12]); if (a > 0 ? g_mv.mode[g_mv.level] == 2 && (a > 1e30f || (g_mv.players->nit && mv_near(o) < a * 12)) : b == 0) mv_activate(o); }
    }
    mv_memcard_tick();
}

/* ---- the level file ---- */
static void mv_bind(M1Script *sc)
{
    int i; for (i = 0; i < sc->next; i++) {
        char b[160], *t, *u; int k; M1Obj *o; snprintf(b, sizeof b, "%s", sc->ext[i]); t = strrchr(b, ':'); if (!t || t == b) continue; *--t = 0; t += 2; u = strstr(b, "::"); k = mv_kind(t);
        if (u && !strcmp(u + 2, "set")) {
            *u = 0; if (k == M1_PARTICLE && (!strcmp(b, "active") || !strcmp(b, "inactive") || !strcmp(b, "removed"))) { memmove(b + 9, b, strlen(b) + 1); memcpy(b, "particle ", 9); } o = mv_global(M1_SET, b); if (!o->base) o->base = k; }
        else if (u && (!strcmp(u + 2, "user"))) { *u = 0; o = mv_global(M1_VAR, b); if (!o->base) { o->base = k; if (!strcmp(t, "2D")) o->val.t = 0x30; } if (k == M1_BEHAVIOR && !strcasecmp(b, "behavior")) o->cur = 1; }
        else { if (u) *u = 0; if (!strcmp(b, "animation mapping")) { o = mv_global(M1_MISC, b); o->cur = 2; sc->bind[i] = o; continue; } o = mv_get(k, b); if (!o) { o = mv_global(k, b); if (k == M1_VAR) o->base = M1_VAR; else if (k == M1_ACTOR || k == M1_SPRITE || k == M1_SOUND || k == M1_CAMERA) { o->stale = 1; o->state = 2; if (g_mv.trace) mv_log("%s: there is no %s %s", sc->name, t, b); } } }
        sc->bind[i] = o;
    }
}
static M1Script *mv_script(const uint8_t *b, const char *name)
{
    M1Script *s = (M1Script *)calloc(1, sizeof *s); int t, i, n, k = 0, nb = 0; char **tab[3]; int cnt[3]; snprintf(s->name, sizeof s->name, "%s", name); b += 15;
    for (t = 0; t < 3; t++) { cnt[t] = (int)mv_u32(b); b += 4; tab[t] = (char **)calloc(cnt[t] + 1, sizeof(char *)); for (i = 0; i < cnt[t]; i++) { n = *b; tab[t][i] = (char *)malloc(n + 1); memcpy(tab[t][i], b + 1, n); tab[t][i][n] = 0; b += 5 + n; } }
    s->ext = tab[1]; s->next = cnt[1]; s->loc = tab[2]; s->nloc = cnt[2]; s->bind = (M1Obj **)calloc(s->next + 1, sizeof *s->bind); s->opmap = (uint8_t *)calloc(cnt[0] + 1, 1); s->behpc = (int *)calloc(s->nloc + 2, sizeof(int));
    for (i = 0; i < cnt[0]; i++) { size_t l = strcspn(tab[0][i], ":"); for (k = 0; mv_opn[k]; k++) if (strlen(mv_opn[k]) == l && !strncmp(mv_opn[k], tab[0][i], l)) break; s->opmap[i] = mv_opn[k] ? k : 254; if (!mv_opn[k]) mv_log("%s: unknown op %s", name, tab[0][i]); }
    s->n = (int)mv_u32(b); b += 4; s->r = (M1Rec *)calloc(s->n + 1, sizeof *s->r);
    for (i = 0; i < s->n; i++) { M1Rec *r = &s->r[i]; r->op = b[0]; r->flags = mv_u32(b + 1); r->len = b[5]; r->d = b + 6; b += 6 + r->len; if (r->op == 255 && ++nb > 3 && nb - 4 <= s->nloc) s->behpc[nb - 4] = i; }
    return s;
}

/* one .stream: chunks of {type, size, version}; 0x704 = an object with numbered settings, 0x716 = a file in it */
typedef struct { const uint8_t *d; int n; uint8_t guid[16]; char name[64], type[24]; } M1File;
static M1File *g_mvf; static int g_mvnf;
static int mv_guidtext(const uint8_t *t, uint8_t *g)
{   /* {C2181783-AB67-43CB-ACB0-E0F667AB0627} as it is stored: the first three numbers turned around */
    static const uint8_t at[16] = {7, 5, 3, 1, 12, 10, 17, 15, 20, 22, 25, 27, 29, 31, 33, 35}; int i; unsigned v; if (t[0] != '{') return 0;
    for (i = 0; i < 16; i++) { char b[3] = {(char)t[at[i]], (char)t[at[i] + 1], 0}; if (sscanf(b, "%2x", &v) != 1) return 0; g[i] = (uint8_t)v; } return 1;
}
static M1File *mv_file(const uint8_t *text) { uint8_t g[16]; int i; if (!mv_guidtext(text, g)) return 0; for (i = 0; i < g_mvnf; i++) if (!memcmp(g_mvf[i].guid, g, 16)) return &g_mvf[i]; return 0; }
/* setting number `key` of the class `cls` of an object (nth one) */
static const uint8_t *mv_set(const uint8_t *b, int n, const char *cls, uint32_t key, int nth, int *len)
{
    int i = 4, in = 0; while (i + 8 <= n) {
        uint32_t z = mv_u32(b + i), k = mv_u32(b + i + 4); if (z < 8 || i + (int)z > n) break;
        if (k == 0x80000000u) in = !strcmp((const char *)b + i + 8, cls); else if (in && k == key && nth-- == 0) { if (len) *len = (int)z - 8; return b + i + 8; }
        i += (int)z;
    } return 0;
}
/* CFXPartSpray settings: engine keys to the properties of a particle (the names of the script's particle table) */
static int mv_ps_u(const uint8_t *b, int n, uint32_t key, uint32_t *v) { int l; const uint8_t *q = mv_set(b, n, "CFXPartSpray", key, 0, &l); if (!q || l < 4) return 0; *v = mv_u32(q); return 1; }
static int mv_ps_f(const uint8_t *b, int n, uint32_t key, float *v) { int l; const uint8_t *q = mv_set(b, n, "CFXPartSpray", key, 0, &l); if (!q || l < 4) return 0; *v = mv_f32(q); return 1; }
static M1Val mv_ps_color(uint32_t u) { M1Val v; memset(&v, 0, sizeof v); v.t = 0x20; v.c[0] = (u >> 16) & 255; v.c[1] = (u >> 8) & 255; v.c[2] = u & 255; v.c[3] = (u >> 24) & 255; return v; }
static int mv_has_class(const uint8_t *b, int n, const char *cls) { int i = 4; while (i + 8 <= n) { uint32_t z = mv_u32(b + i), k = mv_u32(b + i + 4); if (z < 8 || i + (int)z > n) break; if (k == 0x80000000u && !strcmp((const char *)b + i + 8, cls)) return 1; i += (int)z; } return 0; }
static void mv_load_particle(M1Obj *x, const uint8_t *b, int n)
{
    uint32_t u; float f; int l, i; const uint8_t *q; x->data = b; x->ndata = n;
    memset(x->p, 0, sizeof x->p);
    x->p[1] = mv_int(0); x->p[2] = mv_int(0); x->p[3] = mv_flt(.5f); x->p[4] = mv_flt(0); x->p[8] = mv_flt(0); x->p[9] = mv_flt(0); x->p[10] = mv_flt(0); x->p[11] = mv_flt(0);
    x->p[12] = mv_ps_color(0xffffffffu); x->p[13] = mv_ps_color(0); x->p[14] = mv_flt(5); x->p[15] = mv_flt(0); x->p[16] = mv_flt(0); x->p[17] = mv_flt(0); x->p[18] = mv_flt(0); x->p[19] = mv_flt(0);
    x->p[20] = mv_ps_color(0xffffffffu); x->p[21] = mv_ps_color(0); x->p[22] = mv_flt(0); x->p[23] = mv_flt(0); x->p[24] = mv_flt(0); x->p[25] = mv_flt(0); x->p[26] = mv_flt(0); x->p[27] = mv_flt(0); x->p[28] = mv_flt(0); x->p[29] = mv_flt(9999); x->p[30] = mv_int(0);
    if (mv_ps_u(b, n, 14, &u)) x->p[1] = mv_int((int)u); if (mv_ps_u(b, n, 15, &u)) x->p[2] = mv_int((int)u);
    if (mv_ps_f(b, n, 16, &f)) x->p[3] = mv_flt(f); if (mv_ps_f(b, n, 17, &f)) x->p[4] = mv_flt(f);
    if (mv_ps_f(b, n, 104, &f)) x->p[6] = mv_flt(f); if (mv_ps_f(b, n, 107, &f)) x->p[7] = mv_flt(f);
    if (mv_ps_f(b, n, 23, &f)) x->p[8] = mv_flt(f); if (mv_ps_f(b, n, 24, &f)) x->p[9] = mv_flt(f); if (mv_ps_f(b, n, 25, &f)) x->p[10] = mv_flt(f); if (mv_ps_f(b, n, 26, &f)) x->p[11] = mv_flt(f);
    if (mv_ps_u(b, n, 27, &u)) { x->p[12] = mv_ps_color(u); x->p[20] = x->p[12]; }
    { uint32_t u2[4] = {0, 0, 0, 0}; for (i = 0; i < 4; i++) mv_ps_u(b, n, 28 + i, &u2[i]); x->p[13] = mv_ps_color(0); for (i = 0; i < 4; i++) x->p[13].c[i] = (uint8_t)(u2[i] > 255 ? 255 : u2[i]); }
    if (mv_ps_f(b, n, 32, &f)) x->p[14] = mv_flt(f); if (mv_ps_f(b, n, 33, &f)) x->p[15] = mv_flt(f);
    if (mv_ps_f(b, n, 37, &f)) x->p[16] = mv_flt(f); if (mv_ps_f(b, n, 38, &f)) x->p[17] = mv_flt(f);
    if (mv_ps_f(b, n, 40, &f)) x->p[18] = mv_flt(f); if (mv_ps_f(b, n, 42, &f)) x->p[19] = mv_flt(f);
    if (mv_ps_u(b, n, 44, &u)) x->p[20] = mv_ps_color(u);
    { uint32_t u2[4] = {0, 0, 0, 0}; for (i = 0; i < 4; i++) mv_ps_u(b, n, 45 + i, &u2[i]); x->p[21] = mv_ps_color(0); for (i = 0; i < 4; i++) x->p[21].c[i] = (uint8_t)(u2[i] > 255 ? 255 : u2[i]); }
    if (mv_ps_f(b, n, 50, &f)) x->p[22] = mv_flt(f); if (mv_ps_f(b, n, 51, &f)) x->p[23] = mv_flt(f);
    if ((q = mv_set(b, n, "CFXPartSpray", 18, 0, &l)) && l >= 12) { x->p[24] = mv_flt(mv_f32(q)); x->p[25] = mv_flt(mv_f32(q + 4)); x->p[26] = mv_flt(mv_f32(q + 8)); }
    if (mv_ps_f(b, n, 19, &f)) x->p[27] = mv_flt(f); if (mv_ps_f(b, n, 20, &f)) x->p[28] = mv_flt(f);
    if (mv_ps_f(b, n, 105, &f)) x->p[29] = mv_flt(f);
    if (mv_ps_u(b, n, 106, &u)) x->p[30] = mv_int(u ? 1 : 0);
    x->p[31] = mv_flt(1); x->p[32] = mv_flt(0); x->p[33] = mv_flt(0); x->p[34] = mv_flt(0); x->p[35] = mv_flt(1); x->p[36] = mv_flt(0); x->p[37] = mv_flt(0); x->p[38] = mv_flt(0); x->p[39] = mv_flt(1);
    if ((q = mv_set(b, n, "CSystemCommands", 1, 0, &l)) && l >= 64) { const float *m = (const float *)q; float sx, sy, sz;
        x->face = atan2f(mv_f32(q + 32), mv_f32(q + 40)) * 57.29578f; for (i = 0; i < 3; i++) x->pos[i] = mv_f32(q + 48 + 4 * i);
        sx = sqrtf(m[0] * m[0] + m[4] * m[4] + m[8] * m[8]); sy = sqrtf(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]); sz = sqrtf(m[2] * m[2] + m[6] * m[6] + m[10] * m[10]);
        if (sx > .01f && sy > .01f && sz > .01f) {
            for (i = 0; i < 3; i++) { x->p[31 + i] = mv_flt(m[4 * i] / sx); x->p[34 + i] = mv_flt(m[4 * i + 1] / sy); x->p[37 + i] = mv_flt(m[4 * i + 2] / sz); }
        }
    }
}
static int mv_load(uint8_t *d, int n, int level)
{   /* level = 0: global.stream, only its variables */
    int o, i, pass; const uint8_t *b, *q; int s, l; char nm[64]; if (level) { mv_lvl = d; mv_nlvl = n; }
    if (level) { g_mv.level = 0; for (int q = 0; q < 5; q++) g_mv.mode[q] = 2; g_mv.players = mv_global(M1_SET, "players"); g_mv.players->base = M1_ACTOR; g_mv.actors = mv_newset(M1_ACTOR, "actors"); }
    g_mvf = (M1File *)realloc(g_mvf, sizeof *g_mvf * 4096);
    for (pass = 0; pass < 3; pass++) for (o = 0; o + 12 <= n; o += 12 + s) {
        uint32_t t = mv_u32(d + o); s = (int)mv_u32(d + o + 4); if (s < 0 || o + 12 + s > n) return 0; b = d + o + 12;
        if (pass == 0 && t == 0x716 && g_mvnf < 4096) {
            M1File *f = &g_mvf[g_mvnf]; int h = (int)mv_u32(b), a = (int)mv_u32(b + 4); if (h + 8 > s || a > h) continue;
            snprintf(f->name, sizeof f->name, "%s", (const char *)b + 8); memcpy(f->guid, b + 8 + a, 16); snprintf(f->type, sizeof f->type, "%s", (const char *)b + 28 + a); f->n = (int)mv_u32(b + 4 + h); f->d = b + 8 + h; if (8 + h + f->n <= s) g_mvnf++;
        }
        if (t != 0x704) continue;
        if (pass == 0) {
            const char *hub = level ? "LevelHub" : "LevelHub";
            for (i = 0; (q = mv_set(b, s, hub, 1, i, &l)); i++) {
                int tag = (int)mv_u32(q + 4), k; M1Obj *v; snprintf(nm, sizeof nm, "%s", (const char *)q + 8);
                if (tag >= 0x80 && tag < 0x90) { k = tag & 15; v = mv_global(M1_SET, nm); v->base = k == 1 ? M1_BEHAVIOR : k == 2 ? M1_ACTOR : k == 4 ? M1_SOUND : k == 7 ? M1_SPRITE : k == 3 ? M1_CAMERA : M1_MISC; continue; }
                if (tag > 0 && tag < 16) { static const uint8_t base[16] = {0, M1_BEHAVIOR, M1_ACTOR, M1_CAMERA, M1_SOUND, M1_CAMERA, 0, M1_SPRITE}; v = mv_global(M1_VAR, nm); v->base = base[tag] ? base[tag] : M1_VAR; if (g_mv.trace) mv_log("variable %s kind %d", nm, tag); goto record; }
                v = mv_global(M1_VAR, nm); v->base = M1_VAR; v->val = (tag & 0xf0) == 0x10 ? mv_flt(mv_f32(q)) : mv_int((int)mv_u32(q));
                record: if (!level && v->kind == M1_VAR && v->base == M1_VAR) { for (k = 0; k < g_mv.ngvar; k++) if (g_mv.gvar[k] == v) break; if (k == g_mv.ngvar && g_mv.ngvar < 128) g_mv.gvar[g_mv.ngvar++] = v; }
            }
            for (i = 0; (q = mv_set(b, s, hub, 2, i, &l)); i++) mv_global(M1_MESSAGE, (const char *)q);
            continue;
        }
        if (!level) continue;
        #define NAME(c) ((q = mv_set(b, s, c, 0, 0, &l)) && snprintf(nm, sizeof nm, "%s", (const char *)q) > 0)
        #define F(c, k) ((q = mv_set(b, s, c, k, 0, &l)) && l >= 4 ? q : (const uint8_t *)"\0\0\0\0\0\0\0\0\0\0\0\0")
        if (pass == 1) {
            M1Obj *x;
            if (NAME("SpriteObject")) { x = mv_global(M1_SPRITE, nm); x->data = b; x->ndata = s; q = F("SpriteObject", 9); x->p[2].t = 0x30; x->p[2].xy[0] = mv_f32(q); x->p[2].xy[1] = mv_f32(q + 4); x->p[3].t = 0x30; q = F("SpriteObject", 10); x->p[3].xy[0] = mv_f32(q); x->p[3].xy[1] = mv_f32(q + 4); x->p[4] = mv_flt(mv_f32(F("SpriteObject", 8))); x->p[5].t = 0x20; memset(x->p[5].c, 128, 3); x->p[5].c[3] = 255; if ((q = mv_set(b, s, "SpriteObject", 0x18, 0, &l))) memcpy(x->p[5].c, q, 4); if ((q = mv_set(b, s, "SpriteObject", 0x12, 0, &l))) x->roll = mv_f32(q); if ((q = mv_set(b, s, "SpriteObject", 0x13, 0, &l))) x->tilt = mv_f32(q); if ((q = mv_set(b, s, "SpriteObject", 0x14, 0, &l))) x->face = mv_f32(q);
                x->p[6] = mv_int((int)mv_u32(F("SpriteObject", 7))); x->p[7] = mv_int(mv_u32(F("SpriteObject", 5)) != 0); x->follows = (mv_u32(F("SpriteObject", 0x16)) & 8) && (q = mv_set(b, s, "SpriteObject", 0x15, 0, &l)) && l > 1 && *q && *q != '<'; x->p[9] = mv_int((int)mv_u32(F("SpriteObject", 11))); q = mv_set(b, s, "SpriteObject", 0x19, 0, &l); x->p[1] = mv_int(q && l >= 4 ? (int)mv_u32(q) : mv_u32(F("SpriteObject", 1)) == 2 ? -1 : 0);          /* a text without a number says nothing, not the first of all texts */ mv_add(mv_global(M1_SET, "active"), x); mvh_spawned(x); }
            else if (NAME("CTFBSound")) { x = mv_global(M1_SOUND, nm); x->data = b; x->ndata = s; x->p[1] = mv_int((int)mv_u32(F("CTFBSound", 2))); x->p[2] = mv_int((int)mv_u32(F("CTFBSound", 3))); x->many = mv_u32(F("CTFBSound", 13)) && !mv_u32(F("CTFBSound", 7)); }
            else if (NAME("CameraData")) {
                x = mv_global(M1_CAMERA, nm); x->data = b; x->ndata = s; for (i = 0; i < 2; i++) { q = F("CameraData", 2 + 3 * i); if (l >= 12) { x->p[2 + 5 * i] = mv_flt(mv_f32(q)); x->p[3 + 5 * i] = mv_flt(mv_f32(q + 4)); x->p[4 + 5 * i] = mv_flt(mv_f32(q + 8)); } x->p[5 + 5 * i] = mv_int((int)mv_u32(F("CameraData", 3 + 3 * i))); }
                x->p[11] = mv_flt(mv_f32(F("CameraData", 7))); x->p[12] = mv_int((int)mv_u32(F("CameraData", 8))); }          /* laziness: 0, 1 or -1 */
            else if (mv_has_class(b, s, "CFXPartSpray")) {          /* a particle's name is under CTFBCommand; CFXPartSpray's own key 0 is its (often empty) Set Rate message */
                const uint8_t *pn = mv_set(b, s, "CTFBCommand", 0, 0, &l); if (!pn || !l || !*pn) pn = mv_set(b, s, "CFXPartSpray", 0, 0, &l);
                if (pn && l && *pn) { snprintf(nm, sizeof nm, "%s", (const char *)pn); x = mv_global(M1_PARTICLE, nm); mv_load_particle(x, b, s); x->state = 1; mv_add(g_mv.actors, x); }
            }
            else if (NAME("CProtoActor")) {
                static const struct { uint8_t p, at, f; } A[] = {{1, 0x0c, 0}, {14, 0, 1}, {16, 0x48, 1}, {17, 0x4c, 1}, {18, 0x10, 0}, {19, 0x50, 1}, {20, 0x74, 1}, {21, 0x54, 1}, {22, 0x58, 1}, {23, 8, 0}, {24, 0x2c, 1}, {25, 4, 0}, {26, 0x30, 1}, {27, 0x34, 1}, {28, 0x3c, 1}, {29, 0x38, 1}, {31, 0x44, 1}, {32, 0x40, 1}, {33, 0x68, 1}, {34, 0x6c, 1}, {35, 0x70, 1}, {36, 0x60, 1}, {37, 0x64, 1}, {38, 0x5c, 1}, {39, 0x1c, 1}, {40, 0x20, 1}, {41, 0x24, 1}, {52, 0x98, 0}};
                const uint8_t *m, *w; uint32_t fl; x = mv_global(M1_ACTOR, nm); x->data = b; x->ndata = s; x->state = 2; q = mv_set(b, s, "CProtoActor", 1, 0, &l); if (!q || l < 0x10c) continue; w = q + 0x40;
                for (i = 0; i < (int)(sizeof A / sizeof *A); i++) x->p[A[i].p] = A[i].f ? mv_flt(mv_f32(w + A[i].at)) : mv_int((int)mv_u32(w + A[i].at));
                x->p[14] = mv_flt(mv_f32(w + 0x14)); x->p[15] = mv_flt(mv_f32(w + 0x18)); x->p[11] = mv_flt(mv_f32(q + 8)); x->p[12] = mv_flt(mv_f32(q + 12)); x->p[10] = mv_int((int)mv_u32(q + 0x1c)); fl = mv_u32(q + 4);
                x->p[44] = mv_int(fl & 1); x->p[45] = mv_int(fl >> 2 & 1); x->p[46] = mv_int(fl >> 4 & 1); x->p[47] = mv_int(fl >> 1 & 1); x->p[48] = mv_int(fl >> 5 & 1); x->p[49] = mv_int(fl >> 6 & 1); x->p[50] = mv_int(fl >> 7 & 1); x->p[51] = mv_int(fl >> 3 & 1); x->p[53] = mv_int(fl >> 8 & 1); x->p[54] = mv_int(fl >> 9 & 1);
                x->gait = w + 0x78; x->p[30] = mv_flt(1); x->p[55].t = 0x20; memset(x->p[55].c, 128, 3); x->p[55].c[3] = 255;
                x->body = (m = mv_set(b, s, "CProtoActor", 2, 0, &l)) && l > 44 && m[4] == '{'; if ((m = mv_set(b, s, "CSystemCommands", 1, 0, &l)) && l >= 64) { x->face = atan2f(mv_f32(m + 32), mv_f32(m + 40)) * 57.29578f; for (i = 0; i < 3; i++) x->pos[i] = mv_f32(m + 48 + 4 * i); x->mat = m; }
                for (i = 0; (m = mv_set(b, s, "CProtoActor", 5, i, &l)) && l >= 16; i++) { M1Obj *p = mv_new(M1_ACTOR, "waypoint"); int k; p->state = 2; p->stale = 1; p->p[1] = mv_int((int)mv_u32(m)); for (k = 0; k < 3; k++) p->pos[k] = mv_f32(m + 4 + 4 * k); mv_add(mv_propset(x, 2), p); }
                mv_add(g_mv.actors, x);
            }
        }
        if (pass == 2 && NAME("CameraData")) { M1Obj *x = mv_get(M1_CAMERA, nm); for (i = 0; x && i < 2; i++) if ((q = mv_set(b, s, "CameraData", 1 + 3 * i, 0, &l))) x->rp[i] = mv_get(M1_ACTOR, (const char *)q); }
        if (pass == 2 && NAME("CProtoActor")) {
            M1Obj *x = mv_get(M1_ACTOR, nm); M1File *f; if (!x || x->data != b || !(q = mv_set(b, s, "CProtoActor", 3, 0, &l)) || l < 44 || !(f = mv_file(q + 4)) || f->n < 20 || memcmp(f->d, "\nTFB Script", 11)) continue;
            for (i = 0; i < g_mv.nscripts; i++) if (!strcmp(g_mv.scripts[i]->name, f->name)) break;
            if (i == g_mv.nscripts && i < 512) { g_mv.scripts[g_mv.nscripts++] = mv_script(f->d, f->name); }
            x->script = i < 512 ? g_mv.scripts[i] : 0;
        }
    }
    if (level) for (i = 0; i < g_mv.nscripts; i++) mv_bind(g_mv.scripts[i]);
    if (level) for (i = 0; i < g_mv.actors->nit; i++) { M1Obj *x = g_mv.actors->it[i]; if (x->home || x->proto || !x->data || (x->kind != M1_ACTOR && x->kind != M1_PARTICLE) || !(x->home = malloc(sizeof *x->home))) continue; memcpy(x->home->pos, x->pos, 12); x->home->face = x->face; x->home->tilt = x->tilt; x->home->roll = x->roll; memcpy(x->home->p, x->p, sizeof x->p); }
    #undef NAME
    #undef F
    if (level) mv_global(M1_VAR, "Global Placement Removed")->cur = 3, mv_global(M1_VAR, "Level Placement Removed")->cur = 4;
    if (level) {                                                                  /* no memory card: "go on without saving", or every save a script asks for (a lost life, a new part of a level) keeps it waiting forever */
        M1Obj *p = mv_global(M1_VAR, "prompted_to_insert_memcard?"); p->base = M1_VAR;
        p->val = mv_int(mvh_save_enabled() ? 0 : 1);
        mv_memcard_init();
    }
    return 1;
}
