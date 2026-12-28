/* Shuffleboard: Big Louie, Crocky, Wilbur and King Foosa are in the first game only, so they are drawn as in its story levels (native_mad1play.h): its own models, animations and pictures, out of Waterhole.riders
 * (launcher/shuffle.go, a kit of models "player" and animations "player:move"). native_mad1shuffle.h says who stands where and does what. */
#ifndef MAD2_NATIVE_MAD1RIDERS_H
#define MAD2_NATIVE_MAD1RIDERS_H
#define SR_MOVES 9
static const char *const sr_move[SR_MOVES] = { "ready", "right", "left", "fire", "ride", "front", "settle", "drop", "win" };
static struct sr_fig { struct mp_look look; struct mp_vis v; M1Obj o; int loop, wasloop, want, on; float at[3], ground[4], yaw; } sr_fig[4];          /* want: put somewhere in this frame; on: is drawn */
static int mad2_sr_shown(void) { return sr_n > 0 && (sr_fig[0].on || sr_fig[1].on || sr_fig[2].on || sr_fig[3].on); }
static void mad2_sr_close(void) { if (sr_n > 0) { mp_drop(); mp_free(); memset(&mp, 0, sizeof mp); } sr_n = 0; memset(sr_fig, 0, sizeof sr_fig); }
/* 1 = they are there, -1 = not (a shuffleboard made by an older launcher) */
static int mad2_sr_open(void)
{
    u32 n; u8 *k = mp_read(mad2_ml_dir, "Waterhole.riders", &n); if (!k) return -1; mp_free(); memset(&mp, 0, sizeof mp); mp_file[0] = k; if (!mp_kit(k, n)) return -1; mp.kit = k;
    for (int i = 0; i < 4; i++) {
        struct sr_fig *f = sr_fig + i; const char *who = sb_who[4 + i]; char b[48]; memset(f, 0, sizeof *f); for (int j = 0; j < mp.nm; j++) if (!strcmp(mp.m[j].name, who)) f->look.m = mp.m + j;
        for (int m = 0; m < SR_MOVES; m++) { snprintf(b, sizeof b, "%s:%s", who, sr_move[m]); for (int j = 0; j < mp.na; j++) if (!strcmp(mp.a[j].name, b)) f->look.a[m] = mp.a + j; if (!f->look.a[m]) { fprintf(stderr, "mad1shuffle: no animation %s\n", b); return -1; } }
        if (!f->look.m) return -1; f->v.look = &f->look; f->v.looked = 1; f->v.anim = f->v.wasanim = -1; f->v.mix = 1; strcpy(f->o.name, who); f->o.kind = M1_ACTOR; f->o.body = 1; f->o.p[55].c[3] = 255; f->o.p[36] = f->o.p[37] = mv_flt(3);
    }
    fprintf(stderr, "mad1shuffle: four players of the first game, %d animations, %d pictures\n", mp.na, mp.nt); return 1;
}
static void mad2_sr_play(int i, const char *name, int loop, int again)
{
    struct sr_fig *f = sr_fig + i; int m = 0; if (sr_n < 1) return; while (m < SR_MOVES && strcmp(sr_move[m], name)) m++; if (m == SR_MOVES) return;
    if (f->v.anim == m && !again) { f->loop = loop; return; }
    f->v.wasanim = f->v.anim; f->v.wast = f->v.t; f->wasloop = f->loop; f->v.mix = f->v.anim < 0 ? 1 : 0; f->v.anim = m; f->v.t = 0; f->loop = loop;
}
/* ground: how high it is there, then the way it faces; that is 0 where there is none */
static void mad2_sr_put(int i, const float *p, const float *ground, float yaw) { struct sr_fig *f = sr_fig + i; memcpy(f->at, p, 12); memcpy(f->ground, ground, 16); f->yaw = yaw; f->want = 1; }
static float sr_time(const struct mp_anm *a, float t, int loop) { return a->len < .01f ? 0 : loop ? fmodf(t, a->len) : t > a->len ? a->len : t; }
/* once a frame, after everybody has been put somewhere: who was not is away */
static void mad2_sr_tick(float dt)
{
    if (sr_n < 1) return; for (int i = 0; i < 4; i++) {
        struct sr_fig *f = sr_fig + i; struct mp_vis *v = &f->v; f->on = f->want; f->want = 0; if (!f->on || v->anim < 0) continue;
        v->t = sr_time(f->look.a[v->anim], v->t + dt, f->loop); if (v->wasanim >= 0) v->wast = sr_time(f->look.a[v->wasanim], v->wast + dt, f->wasloop); if ((v->mix += dt / .12f) > 1) v->mix = 1;
    }
}
static void mad2_sr_world(u32 dev)
{
    static const float I[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; static const u8 white[4] = {128, 128, 128, 255}; const float m = .0258f; if (!mad2_sr_shown() || !mp.have_vp || !mp_begin(dev)) return;
    GFX2(dev, 87, 0); GFX2(dev, 89, 0x142); GFX3(dev, 44, 256, GP(I)); GFX3(dev, 44, 2, GP(I)); GFX3(dev, 44, 3, GP(mp.vp)); MP_RS(7, 1); MP_RS(14, 1); MP_RS(23, 4); mp_shades = 0;
    for (int i = 0; i < 4; i++) {
        struct sr_fig *f = sr_fig + i; struct mp_vis *v = &f->v; if (!f->on || v->anim < 0) continue; float c = cosf(f->yaw) * m, s = sinf(f->yaw) * m, W[12] = {c, 0, -s, 0, m, 0, s, 0, c, f->at[0], f->at[1], f->at[2]};
        float w = W[9] * mp.vp[3] + W[10] * mp.vp[7] + W[11] * mp.vp[11] + mp.vp[15]; if (w < -4) continue; mp_skin(v, W, white, 1, 1); for (int pass = 0; pass < 2; pass++) mp_parts(dev, v->look->m, pass);
        v->sk = f->ground[2] > 0 ? 1 : 2; memcpy(v->sp, f->at, 12); v->sg[0] = f->at[0]; v->sg[1] = f->ground[0]; v->sg[2] = f->at[2]; memcpy(v->sn, f->ground + 1, 12); mp_shade(dev, &f->o, v, v->look->m, W + 9, w);
    }
    GFX1(mp.blk, 5);
}
#endif
