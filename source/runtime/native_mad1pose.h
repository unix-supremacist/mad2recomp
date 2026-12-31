/* Poses for the first-game moves. The animations come from the player's own copy of the first game: the launcher turns them into <override>/moves1.bin, local
 * rotations for this game's skeletons (tools: launcher/mad1; format below). Without the file the moves work with poses this game has.
 * concatenateBones (source/patches/ModelInfoLib.pose.edit) hands over the player's bones while they are still relative to their parents: +0x14 = 4x4 row matrices,
 * translation in row 3. The face, ears and mane are not in the clips and stay with the game's own animation.
 * 'M1AN' u32 version, u32 clips; clip: char who[8], name[16]; u32 bones, mapped, frames; f32 fps, offset[3]; u8 bone[mapped], padded to 4; frames x (f32 root[3], mapped x f32 quat[4]) */
#ifndef MAD2_NATIVE_MAD1POSE_H
#define MAD2_NATIVE_MAD1POSE_H
#include "native_mad1rig.h"
struct m1clip { char who[9], name[17]; u32 bones, mapped, frames; float fps, off[3]; const u8 *bone; const float *data; };
static struct m1clip m1_clip[64]; static int m1_clips = -1;
u32 mad2_pose_for;                                         /* the combiner to pose, 0 = none */
static struct { const struct m1clip *c, *pc; float t, pt, w, in, off[3], poff[3]; int loop, ploop, on; } m1_pose;    /* pc: the clip before, faded out over m1_pose.in */
static int m1_read(const char *path, struct m1clip *out, int max) {      /* the clips point into the file's memory, which stays */
    int got = 0; FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); u8 *d = n > 12 && n < (64 << 20) ? malloc(n) : NULL;
    if (d && fread(d, 1, n, f) == (size_t)n && !memcmp(d, "M1AN\1\0\0\0", 8)) {
        u32 k; memcpy(&k, d + 8, 4); long o = 12;
        for (u32 i = 0; i < k && i < (u32)max && o + 52 <= n; i++) {
            struct m1clip c = {0}; memcpy(c.who, d + o, 8); memcpy(c.name, d + o + 8, 16); memcpy(&c.bones, d + o + 24, 12); memcpy(&c.fps, d + o + 36, 16); o += 52;
            if (c.mapped > 200 || c.bones > 200 || c.frames < 1 || c.frames > 5000 || !(c.fps > 0)) break;
            c.bone = d + o; o += (c.mapped + 3) & ~3u; c.data = (const float *)(d + o); o += (long)c.frames * (12 + 16 * c.mapped); if (o > n) break;
            int ok = 1; for (u32 j = 0; j < c.mapped; j++) ok &= c.bone[j] < c.bones; if (ok) out[got++] = c;
        }
    }
    fclose(f); if (!got) free(d); return got;
}
static void m1_load(void) {
    m1_clips = 0; const char *p = getenv("MAD2_M1CLIPS"), *ov = getenv("MAD2_OVERRIDE_DIR"); char b[4096];
    if (!p) { if (!ov) return; snprintf(b, sizeof b, "%s/moves1.bin", ov); p = b; }
    m1_clips = m1_read(p, m1_clip, 64); if (m1_clips) fprintf(stderr, "mad2-m1: %d animations of the first game\n", m1_clips);
}
static const struct m1clip *m1_find(const char *who, const char *name) {
    if (m1_clips < 0) m1_load();
    for (int i = 0; i < m1_clips; i++) if (!strcmp(m1_clip[i].who, who) && !strcmp(m1_clip[i].name, name)) return m1_clip + i;
    return NULL;
}
static float m1_len(const struct m1clip *c) { return (c->frames - 1) / c->fps; }
static void m1_q2m(const float *q, float *m) {             /* row vectors, m = 4x4 */
    float x = q[0], y = q[1], z = q[2], w = q[3];
    m[0] = 1 - 2 * (y * y + z * z); m[1] = 2 * (x * y + w * z); m[2] = 2 * (x * z - w * y); m[4] = 2 * (x * y - w * z); m[5] = 1 - 2 * (x * x + z * z); m[6] = 2 * (y * z + w * x);
    m[8] = 2 * (x * z + w * y); m[9] = 2 * (y * z - w * x); m[10] = 1 - 2 * (x * x + y * y);
}
static void m1_m2q(const float *m, float *q) {
    float a = m[0], b = m[5], c = m[10], t = a + b + c;
    if (t > a && t > b && t > c) { q[3] = 1 + t; q[0] = m[6] - m[9]; q[1] = m[8] - m[2]; q[2] = m[1] - m[4]; }
    else if (a > b && a > c) { q[0] = 1 + a - b - c; q[1] = m[1] + m[4]; q[2] = m[2] + m[8]; q[3] = m[6] - m[9]; }
    else if (b > c) { q[1] = 1 + b - a - c; q[2] = m[6] + m[9]; q[0] = m[1] + m[4]; q[3] = m[8] - m[2]; }
    else { q[2] = 1 + c - a - b; q[0] = m[2] + m[8]; q[1] = m[6] + m[9]; q[3] = m[1] - m[4]; }
    float l = 1 / sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); for (int i = 0; i < 4; i++) q[i] *= l;
}
static void m1_nlerp(float *a, const float *b, float u) {
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3], s = d < 0 ? -u : u, l = 0;
    for (int i = 0; i < 4; i++) { a[i] = a[i] * (1 - u) + b[i] * s; l += a[i] * a[i]; } l = 1 / sqrtf(l); for (int i = 0; i < 4; i++) a[i] *= l;
}
/* Alex's game skeleton has g_head (54) under g_root, not under the neck (53); his clips turn the head in root space, so its place has to be carried by the neck too. */
struct m1carry { const char *who; short bone, follow; float off[3]; };
static const struct m1carry m1_carry[] = { { "Alex", 54, 53, { 0, 0.1483921f, 0.0262157f } } };
static int m1_bparent(const struct m1rig *r, int b) { for (int i = 0; i < r->n; i++) if (r->j[i].bone == b) return r->j[i].parent; return -1; }
static void m1_bworld(const struct m1rig *r, const float *M, int b, float R[9], float t[3], int d) {
    const float *m = M + 16 * b; int p = d < 32 ? m1_bparent(r, b) : -1;
    if (p <= 0) { R[0] = m[0]; R[1] = m[1]; R[2] = m[2]; R[3] = m[4]; R[4] = m[5]; R[5] = m[6]; R[6] = m[8]; R[7] = m[9]; R[8] = m[10]; t[0] = m[12]; t[1] = m[13]; t[2] = m[14]; return; }
    float Rp[9], tp[3]; m1_bworld(r, M, p, Rp, tp, d + 1);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) R[3 * i + j] = m[4 * i] * Rp[j] + m[4 * i + 1] * Rp[3 + j] + m[4 * i + 2] * Rp[6 + j];
    for (int j = 0; j < 3; j++) t[j] = m[12] * Rp[j] + m[13] * Rp[3 + j] + m[14] * Rp[6 + j] + tp[j];
}
static void m1_follow(const char *who, int bones, float *M, float w) {
    const struct m1rig *r = NULL; for (int i = 0; i < 4; i++) if (!strcmp(who, m1_rig[i].who)) r = m1_rig + i; if (!r) return;
    for (unsigned k = 0; k < sizeof m1_carry / sizeof m1_carry[0]; k++) {
        const struct m1carry *q = m1_carry + k; if (strcmp(who, q->who) || bones <= q->bone || bones <= q->follow) continue;
        float Rn[9], tn[3]; m1_bworld(r, M, q->follow, Rn, tn, 0);
        float d[3]; for (int j = 0; j < 3; j++) d[j] = q->off[0] * Rn[j] + q->off[1] * Rn[3 + j] + q->off[2] * Rn[6 + j] + tn[j];
        int par = m1_bparent(r, q->bone); float Rp[9], tp[3]; m1_bworld(r, M, par > 0 ? par : 0, Rp, tp, 0);
        float v[3] = { d[0] - tp[0], d[1] - tp[1], d[2] - tp[2] }, l[3]; for (int j = 0; j < 3; j++) l[j] = v[0] * Rp[3 * j] + v[1] * Rp[3 * j + 1] + v[2] * Rp[3 * j + 2];
        float *m = M + 16 * q->bone; for (int j = 0; j < 3; j++) m[12 + j] += w * (l[j] - m[12 + j]);
    }
}
static void m1_apply(const struct m1clip *c, float t, int loop, float w, const float *off, float *M) {
    float len = m1_len(c); if (loop && len > 0) t = fmodf(t, len); if (t > len) t = len; if (t < 0) t = 0;
    float f = t * c->fps; u32 i = (u32)f; if (i > c->frames - 1) i = c->frames - 1; u32 j = i + 1 < c->frames ? i + 1 : i; f -= i;
    u32 st = 3 + 4 * c->mapped; const float *a = c->data + (size_t)i * st, *b = c->data + (size_t)j * st;
    for (int k = 0; k < 3; k++) M[16 + 12 + k] += w * (a[k] + (b[k] - a[k]) * f + off[k] - M[16 + 12 + k]);       /* bone 1 carries the body */
    for (u32 n = 0; n < c->mapped; n++) {
        float q[4], g[4], *m = M + 16 * c->bone[n]; memcpy(q, a + 3 + 4 * n, 16); m1_nlerp(q, b + 3 + 4 * n, f);
        if (w < 1) { m1_m2q(m, g); m1_nlerp(g, q, w); m1_q2m(g, m); } else m1_q2m(q, m);
    }
    m1_follow(c->who, c->bones, M, w);
}
int mad2_sb_pose(u32 comb, float *M, u32 bones);          /* native_mad1shuffle.h: the riders */
static int cw_pose(u32 comb);                              /* native_claws.h */
void mad2_pose_hook(u32 comb) {
    if (mad2_pose_for > 1 && cw_pose(comb)) return;
    if (mad2_pose_for == 1) { u32 sk_ = rd32(comb + 0xc), ar_ = rd32(comb + 0x14), bl_ = sk_ ? rd32(sk_ + 0xc) : 0; if (ar_ && bl_) mad2_sb_pose(comb, (float *)(xrc_mem + ar_), rd32(bl_ + 8)); return; }
    u32 sk = rd32(comb + 0xc), arr = rd32(comb + 0x14), bl = sk ? rd32(sk + 0xc) : 0; if (!arr || !bl || !m1_pose.c || m1_pose.w <= 0) return;
    if (rd32(bl + 8) != m1_pose.c->bones) return;            /* another rig (a costume): leave it alone */
    float *M = (float *)(xrc_mem + arr);
    if (m1_pose.pc && m1_pose.in < 1 && m1_pose.pc->bones == m1_pose.c->bones) { m1_apply(m1_pose.pc, m1_pose.pt, m1_pose.ploop, m1_pose.w, m1_pose.poff, M); m1_apply(m1_pose.c, m1_pose.t, m1_pose.loop, m1_pose.in * m1_pose.w, m1_pose.off, M); }
    else m1_apply(m1_pose.c, m1_pose.t, m1_pose.loop, m1_pose.w, m1_pose.off, M);
}
#endif
