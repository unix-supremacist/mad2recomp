/* Motion vectors: where every point of the picture was in the last one. Used by TAA (native_gfx.h), meant for every other thing that adds up pictures (FSR 2 and later, DLSS, XeSS).
 *
 * Depth and the camera's matrix tell it for everything that stands still. For the rest each draw of the world is noted here (buffers, range, matrix, bones of a character) and compared with the notes of the
 * last picture; what moved by itself is drawn once more, into a picture of its own ("rt": G16R16F, old place minus new place in parts of the picture, white = stands still), before TAA runs.
 * Characters: every skinned shader of the game has its bones at c20, three registers each, 75 at most, and mixes four of them in the same way. Two sets do not fit into the registers, so the old
 * and the new ones are rows of a small float texture that the vertex shader reads.
 * Fur is many shells that write no depth: the outermost one of each is drawn, last, wherever nothing is in front of it.
 * Not covered: what a shader moves (grass, water), particles, what else does not write depth.
 * MAD2_MOTION=0: off (TAA as before). MAD2_MOTION_VIEW=1: shows them, dark = stands still; =2: the difference between this picture and the last one where the vectors say it was
 * (black = right; also with MAD2_MOTION=0). MAD2_MOTION_LOG=1: counts, and how many things see another camera than the one that was found. */
#ifndef NATIVE_MOTION_H
#define NATIVE_MOTION_H
enum { MO_DRAWS = 4096, MO_SKIN = 160, MO_MOVED = 512, MO_ROW = 256, MO_BONE0 = 20, MO_BONES = 225 };
struct mo_draw { u32 key, next; u32 id[8]; float m[16], at[4], fur; short bones, used, moved; };
struct mo_moved { u32 decl, vb, off, stride, ib, slot, a[7]; float m[16], was[16], fur, wasfur; short row, old, kind; };      /* old bones: a row of the last picture's store */
static struct {
    int init, on, view, lg, failed; u32 vb, off, stride, ib, decl, made; float c[256][4]; int top;      /* what the game has set; top: how many bone registers the last upload had */
    struct mo_list { int n, nskin; u32 head[1024]; struct mo_draw d[MO_DRAWS]; float bone[MO_SKIN][MO_BONES][4]; short regs[MO_SKIN]; } l[2]; int cur, have;
    int nm; struct mo_moved mv[MO_MOVED]; int cam, waswas, have_r; double r[16];
    u32 tex; int rows; u32 vs[3], ps, ps_view, ps_err; GfxRT rt; unsigned long pics, sum, sumskin, worlds, other, nocam, full, alone, still, resized;
} mo;
static int mo_wanted(void) { if (!mo.init) { const char *e = getenv("MAD2_MOTION"); mo.init = 1; mo.on = !(e && *e == '0'); { const char *v = getenv("MAD2_MOTION_VIEW"); mo.view = v ? atoi(v) : 0; } mo.lg = getenv("MAD2_MOTION_LOG") != 0; } return mo.on && !mo.failed && mad2_gfx.taa; }
int mad2_mo_sees(void) { return mo.on && mo.init && !mo.failed && mad2_gfx.taa && mad2_gfx.on; }
static void mo_unref(void) { for (int i = 0; i < mo.nm; i++) { GFX1(mo.mv[i].vb, 2); if (mo.mv[i].ib) GFX1(mo.mv[i].ib, 2); GFX1(mo.mv[i].decl, 2); } mo.nm = 0; }
static void mo_start(void) { mo_unref(); mo.l[mo.cur].n = mo.l[mo.cur].nskin = 0; memset(mo.l[mo.cur].head, 0, sizeof mo.l[0].head); mo.have_r = mo.cam = 0; }      /* a new picture */
static void mo_drop(void) { mo_unref(); gfx_release(&mo.tex); mo.rows = 0; gfx_free_rt(&mo.rt); mo.have = 0; mo_start(); }
static int gfx_invert(const double m[16], double inv[16]);
static void gfx_ps_const(unsigned reg, const float *v, unsigned n);
/* The camera: a thing's matrix without its place in the world. (Until 2026-12-28 TAA took the matrix of the first draw, which is the sky's: it goes along with the player, so TAA knew of turning but not of walking.) */
static void mo_camera(const float *mvp, const float *world) {
    double w[16], inv[16]; for (int i = 0; i < 16; i++) w[i] = world[i]; if (fabs(w[15] - 1) > 1e-3 || fabs(w[3]) + fabs(w[7]) + fabs(w[11]) > 1e-3 || !gfx_invert(w, inv)) return;
    for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) { double s = 0; for (int j = 0; j < 4; j++) s += inv[r * 4 + j] * mvp[j * 4 + k]; mad2_gfx.vpm[r * 4 + k] = s; } mo.cam = 1; }
/* (log) does this thing's place in the world, seen by the camera that was found, give the thing's matrix? */
static void mo_check(const float *mvp, const float *world) {
    double bad = 0; for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k += k == 1 ? 2 : 1) { double s = 0, size = 1; for (int j = 0; j < 4; j++) { double t = world[r * 4 + j] * mad2_gfx.vpm[j * 4 + k]; s += t; size += fabs(t); } s = fabs(s - mvp[r * 4 + k]) / size; if (s > bad) bad = s; }
    mo.worlds++; if (bad > 1e-3) mo.other++; }
static void mo_mul(const float *v, const float *m, float *o) { for (int k = 0; k < 4; k++) o[k] = v[0] * m[k] + v[1] * m[4 + k] + v[2] * m[8 + k] + v[3] * m[12 + k]; }
/* a call of the game that changes what is drawn next */
static void mo_set(unsigned slot, const u32 *a) {
    if (slot == 94) { if (a[2] <= 0x10000 || a[1] >= 256) return; u32 n = a[3]; if (a[1] + n > 256) n = 256 - a[1]; memcpy(mo.c[a[1]], G2H(a[2]), n * 16u); if (a[1] <= MO_BONE0 && a[1] + n > MO_BONE0 + 3) mo.top = (int)(a[1] + n) - MO_BONE0; }
    else if (slot == 100) { if (!a[1]) { mo.vb = a[2]; mo.off = a[3]; mo.stride = a[4]; } } else if (slot == 104) mo.ib = a[1]; else if (slot == 87) mo.decl = a[1];
}
/* a draw of the world: note it, and find out whether it moved */
static void mo_note(unsigned slot, const u32 *a) {
    if (slot != 81 && slot != 82) return; struct mo_list *l = &mo.l[mo.cur], *p = &mo.l[!mo.cur]; if (!mad2_gfx.have_vp) return;
    int reg = mad2_mir.cur_reg, skin = mad2_mir.cur_bones, world = mad2_mir.cur_world; if (reg < 0 || reg > 252) return;
    if (skin != 2 && mad2_dd_c57[14] == (1ull << 32)) return;      /* writes no depth */
    if (world >= 0 && world <= 252) { if (!mo.cam) mo_camera(mo.c[reg], mo.c[world]); else if (mo.lg) mo_check(mo.c[reg], mo.c[world]); }
    if (!mo_wanted() || !mo.vb || !mo.decl || (skin && reg != 0 && reg != 6)) return; if (l->n >= MO_DRAWS || (skin && l->nskin >= MO_SKIN)) { mo.full++; return; }
    struct mo_draw *d = &l->d[l->n]; u32 id[8] = { mo.vb, mo.off, slot == 82 ? mo.ib : 0, a[1], a[2], a[3], slot == 82 ? a[5] : 0, slot == 82 ? a[6] : 0 }; float fur = 0; if (skin == 2) { id[7] |= 0x80000000u; fur = mo.c[17][0] * mo.c[18][1]; } memcpy(d->id, id, sizeof id); d->fur = fur; d->moved = -1;
    u32 h = 0; for (int i = 0; i < 8; i++) h = (h ^ id[i]) * 2654435761u, h ^= h >> 15; d->key = h; d->used = 0; memcpy(d->m, mo.c[reg], 64);
    float o[4] = { 0, 0, 0, 1 }; if (skin) for (int i = 0; i < 3; i++) o[i] = mo.c[MO_BONE0 + i][3]; mo_mul(o, d->m, d->at);
    if (skin == 2) for (u32 i = l->head[h & 1023]; i; i = l->d[i - 1].next) { struct mo_draw *q = &l->d[i - 1]; if (q->key != h || memcmp(q->id, id, sizeof id) || memcmp(q->at, d->at, sizeof d->at)) continue;      /* another shell of the same fur */
        if (fur > q->fur) { q->fur = fur; if (q->moved >= 0) mo.mv[q->moved].fur = fur; } return; }
    int n = mo.top > MO_BONES || mo.top < 3 ? MO_BONES : mo.top; if (skin) { d->bones = (short)l->nskin; memcpy(l->bone[l->nskin], mo.c[MO_BONE0], (size_t)n * 16); l->regs[l->nskin++] = (short)n; } else d->bones = -1;
    d->next = l->head[h & 1023]; l->head[h & 1023] = (u32)++l->n;
    if (!mo.have || !mo.cam || !mo.waswas || !mad2_gfx.have_prev) return; if (mo.nm >= MO_MOVED) { mo.full++; return; }
    if (!mo.have_r) { double inv[16]; if (!gfx_invert(mad2_gfx.vpm, inv)) { mo.have_r = -1; return; } for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) { double s = 0; for (int j = 0; j < 4; j++) s += inv[r * 4 + j] * mad2_gfx.prev[j * 4 + k]; mo.r[r * 4 + k] = s; } mo.have_r = 1; }
    if (mo.have_r < 0) return;
    double e[4]; for (int k = 0; k < 4; k++) { e[k] = 0; for (int j = 0; j < 4; j++) e[k] += d->at[j] * mo.r[j * 4 + k]; }      /* where it was if it stands still */
    struct mo_draw *best = 0; double bd = 4; for (u32 i = p->head[h & 1023]; i; i = p->d[i - 1].next) { struct mo_draw *q = &p->d[i - 1]; if (q->key != h || q->used || (q->bones < 0) != (d->bones < 0) || memcmp(q->id, id, sizeof id)) continue;
        double x = q->at[0] - e[0], y = q->at[1] - e[1], w = q->at[3] - e[3], s = x * x + y * y + w * w; if (s < bd) { bd = s; best = q; } }      /* (of several that look alike the nearest; farther than 2 m in one picture = put somewhere else) */
    if (!best) { mo.alone += skin != 0; return; } best->used = 1; if (skin && p->regs[best->bones] != l->regs[d->bones]) { mo.resized++; return; }
    int moved = skin && (bd > 1e-6 || memcmp(p->bone[best->bones], l->bone[d->bones], (size_t)n * 16)); if (!skin) for (int i = 0; i < 4 && !moved; i++) {
        double x = 0, y = 0, w = 0; for (int j = 0; j < 4; j++) { double v = d->m[12 + j] + (i < 3 ? d->m[4 * i + j] : 0); x += v * mo.r[j * 4]; y += v * mo.r[j * 4 + 1]; w += v * mo.r[j * 4 + 3]; }
        double u = best->m[12] + (i < 3 ? best->m[4 * i] : 0), t = best->m[13] + (i < 3 ? best->m[4 * i + 1] : 0), z = best->m[15] + (i < 3 ? best->m[4 * i + 3] : 0); if (w < .05 || z < .05) continue;
        moved = fabs(x / w - u / z) * mad2_gfx.rw > .4 || fabs(y / w - t / z) * mad2_gfx.rh > .4; }
    if (!moved) { mo.still += skin != 0; return; } d->moved = (short)mo.nm; struct mo_moved *v = &mo.mv[mo.nm++]; memset(v, 0, sizeof *v); v->kind = (short)skin; v->fur = fur; v->wasfur = best->fur; v->decl = mo.decl; v->vb = mo.vb; v->off = mo.off; v->stride = mo.stride; v->ib = slot == 82 ? mo.ib : 0; v->slot = slot; memcpy(v->a, a, (slot == 82 ? 7 : 4) * 4);
    memcpy(v->m, d->m, 64); memcpy(v->was, best->m, 64); v->row = d->bones; v->old = best->bones; GFX1(v->vb, 1); if (v->ib) GFX1(v->ib, 1); GFX1(v->decl, 1);      /* ours until the end of the picture */
}
static int mo_programs(u32 d) {
    if (mo.made == d) return mo.ps != 0; mo.made = d; mo.vs[0] = mo.vs[1] = mo.vs[2] = mo.ps = mo.ps_view = mo.ps_err = 0;
    if (GFX3(d, 91, GP(mad2_gfx_vs_motion), GP(&mo.vs[0])) || GFX3(d, 91, GP(mad2_gfx_vs_motionskin), GP(&mo.vs[1])) || GFX3(d, 91, GP(mad2_gfx_vs_motionfur), GP(&mo.vs[2])) || GFX3(d, 106, GP(mad2_gfx_ps_motion), GP(&mo.ps))) { mo.ps = 0; return 0; }
    if (GFX3(d, 106, GP(mad2_gfx_ps_motionview), GP(&mo.ps_view))) mo.ps_view = 0; if (GFX3(d, 106, GP(mad2_gfx_ps_taaerr), GP(&mo.ps_err))) mo.ps_err = 0; return 1;
}
/* fills mo.rt; the effects' state is set (gfx_state) and has to be set again afterwards. 0 = there is nothing to use */
static int mo_draw(void) {
    u32 d = mad2_gfx.dev; int skins = 0; if (!mo_wanted() || !mo.have) return 0;
    for (int i = 0; i < mo.nm; i++) if (mo.mv[i].row >= 0) skins++;
    if (mo.rows < 2 * skins || !mo.rows) { gfx_release(&mo.tex); mo.rows = (2 * skins + 31) & ~31; if (!mo.rows) mo.rows = 32; }      /* no bigger than needed: the driver copies all of it for every picture (1.3 MB took 0.6 ms) */
    if (!mo_programs(d) || (!mo.rt.surf && gfx_make_rt_as(&mo.rt, mad2_gfx.rw, mad2_gfx.rh, 112 /* G16R16F */) && gfx_make_rt_as(&mo.rt, mad2_gfx.rw, mad2_gfx.rh, 113)) ||
        (!mo.tex && gfx_call(d, 23, 9, MO_ROW, (u32)mo.rows, 1, 0x200 /* DYNAMIC */, 116 /* A32B32G32R32F */, 0, GP(&mo.tex), 0))) { mo.failed = 1; fprintf(stderr, "mad2-gfx: no motion vectors with this graphics driver\n"); return 0; }
    if (skins) { struct { s32 pitch; u32 bits; } k = { 0, 0 }; if (gfx_call(mo.tex, 19, 5, 0, GP(&k), 0, 0x2000 /* DISCARD */, 0, 0, 0, 0) || !k.bits) return 0;
        for (int i = 0, r = 0; i < mo.nm; i++) { struct mo_moved *v = &mo.mv[i]; if (v->row < 0) continue; int n = mo.l[mo.cur].regs[v->row]; u8 *to = (u8 *)G2H(k.bits); memcpy(to + 2 * r * k.pitch, mo.l[mo.cur].bone[v->row], (size_t)n * 16); memcpy(to + (2 * r + 1) * k.pitch, mo.l[!mo.cur].bone[v->old], (size_t)n * 16); v->row = (short)r++; }
        GFX2(mo.tex, 20, 0); }
    GFX3(d, 65, 0, 0); GFX3(d, 65, 1, 0); GFX3(d, 65, 2, 0); GFX3(d, 65, 3, 0); GFX3(d, 37, 0, mo.rt.surf); gfx_call(d, 43, 7, 0, 0, 1, 0xffffffffu, 0x3f800000u, 0, 0, 0);
    if (mo.nm) {
        float size[4] = { 1.f / mad2_gfx.rw, 1.f / mad2_gfx.rh, 0, 0 }; gfx_ps_const(0, size, 1); GFX3(d, 65, 2, mad2_gfx.dstex); GFX2(d, 107, mo.ps);      /* no depth test: the program compares */
        for (u32 s = 1; s <= 3; s++) GFX4(d, 69, 257, s, 3); GFX4(d, 69, 257, 5, 1); GFX4(d, 69, 257, 6, 1); GFX4(d, 69, 257, 7, 0); GFX3(d, 65, 257, skins ? mo.tex : 0);
        for (int fur = 0; fur < 2; fur++) for (int i = 0; i < mo.nm; i++) { struct mo_moved *v = &mo.mv[i]; if ((v->kind == 2) != fur) continue; float c[10][4]; memcpy(c, v->m, 64); memcpy(c + 4, v->was, 64);
            int r = 0; for (int j = 1; j < 3; j++) if (fabsf(v->m[4 * j + 3]) > fabsf(v->m[4 * r + 3])) r = j; float A = v->m[4 * r + 3] ? v->m[4 * r + 2] / v->m[4 * r + 3] : 1, B = v->m[14] - A * v->m[15];      /* z / w = A + B / w */
            float k[4] = { A, B, (float)fur, 0 }; gfx_ps_const(2, k, 1); c[8][0] = mad2_gfx.jx; c[8][1] = mad2_gfx.jy; c[8][2] = v->fur; c[8][3] = v->wasfur; c[9][0] = (2 * v->row + .5f) / mo.rows; c[9][1] = (2 * v->row + 1.5f) / mo.rows; c[9][2] = 1.f / MO_ROW; c[9][3] = 0;
            GFX2(d, 87, v->decl); GFX2(d, 92, mo.vs[v->kind]); GFX4(d, 94, 0, GP(c), 10); gfx_call(d, 100, 5, 0, v->vb, v->off, v->stride, 0, 0, 0, 0);
            if (v->slot == 82) { GFX2(d, 104, v->ib); gfx_call(d, 82, 7, v->a[1], v->a[2], v->a[3], v->a[4], v->a[5], v->a[6], 0, 0); } else gfx_call(d, 81, 4, v->a[1], v->a[2], v->a[3], 0, 0, 0, 0, 0); }
        GFX3(d, 65, 257, 0); GFX3(d, 65, 2, 0);
    }
    mo.sum += (unsigned)mo.nm; mo.sumskin += (unsigned)skins;
    return 1;
}
static void mo_done(void) {
    if (!mo.cam) mo.nocam++; if (++mo.pics % 300 == 0 && mo.lg) { fprintf(stderr, "mad2-motion: %d draws, %.1f moved (%.1f with bones) a picture; pictures without a camera %lu, other camera %lu of %lu, no room %lu; characters' parts: new %lu, still %lu, other number of bones %lu\n", mo.l[mo.cur].n, mo.sum / 300., mo.sumskin / 300., mo.nocam, mo.other, mo.worlds, mo.full, mo.alone, mo.still, mo.resized); mo.sum = mo.sumskin = mo.nocam = mo.other = mo.worlds = mo.full = mo.alone = mo.still = mo.resized = 0; }
    mo.waswas = mo.cam; mo.cur ^= 1; mo.have = 1; mo_start(); for (int i = 0; i < mo.l[!mo.cur].n; i++) mo.l[!mo.cur].d[i].used = 0; }      /* the notes of this picture are the last one's now */
#endif
