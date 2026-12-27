/* The figures of scenes come from a streamed format of its own: whole poses, 30 a second (TfbHavokLibrary 0x5a22af50). The engine rounds the time down to a pose and copies that one, so scenes
 * moved in 30 steps a second at any frame rate; every other format of animation is blended. Here the rest of the time blends towards the next pose (source/patches/TfbHavokLibrary.scene.edit).
 * A pose that jumps (a figure placed anew at a cut) is not blended. The next chunk of the file is not there yet at the last pose of one: the movement goes on as it was.
 * MAD2_SCENE_BLEND=0: as shipped. */
#ifndef NATIVE_SCENEBLEND_H
#define NATIVE_SCENEBLEND_H
typedef struct { float t[4], r[4], s[4]; } SbTrack;     /* hkQsTransform: place, rotation (x y z w), scale */
static float sbl_far(const SbTrack *a, const SbTrack *b) { float x = a->t[0] - b->t[0], y = a->t[1] - b->t[1], z = a->t[2] - b->t[2]; return x * x + y * y + z * z; }
static float sbl_turn(const SbTrack *a, const SbTrack *b) { float d = fabsf(a->r[0] * b->r[0] + a->r[1] * b->r[1] + a->r[2] * b->r[2] + a->r[3] * b->r[3]); return d < 1 ? 1 - d * d : 0; }      /* sin² of half the angle */
/* does any bone jump from a to b? p before a, q after b (NULL: not there): a jump is far more than the steps around it */
static int sbl_jump(const SbTrack *p, const SbTrack *a, const SbTrack *b, const SbTrack *q, u32 n)
{
    u32 i;
    for (i = 0; i < n; i++) {
        float f = sbl_far(a + i, b + i), r = sbl_turn(a + i, b + i), m = 0, k = 0, x;
        if (f < .09f && r < .1f) continue;
        if (p) { m = sbl_far(p + i, a + i); k = sbl_turn(p + i, a + i); }
        if (q) { x = sbl_far(b + i, q + i); if (x > m) m = x; x = sbl_turn(b + i, q + i); if (x > k) k = x; }
        if ((f >= .09f && f > 16 * m) || (r >= .1f && r > 9 * k)) return 1;
    }
    return 0;
}
void mad2_scene_blend(u32 self, float t, u32 map, u32 n, u32 out)
{
    static int on = -1; const u8 *s = (const u8 *)(uintptr_t)self; const SbTrack *d, *a, *b; SbTrack *o = (SbTrack *)(uintptr_t)out;
    u32 i, tracks, size, total, first, have; int f; float len, dur, k; double at;
#define SBL(o_) (*(const u32 *)(s + (o_)))
    if (on < 0) { const char *v = getenv("MAD2_SCENE_BLEND"); on = !(v && *v == '0'); }
    if (!on || !SBL(0x4c) || !SBL(0x3c) || !(tracks = SBL(0x10)) || tracks > 1024) return;
    size = tracks * sizeof(SbTrack); total = SBL(0x30) / size; first = SBL(0x40) / size; dur = *(const float *)(s + 0xc);
    if (total < 2 || first >= total || !(dur > 0)) return;
    have = SBL(0x44) / size; if (have > total - first) have = total - first;
    len = dur / (float)(int)(total - 1); at = (double)t / len; if (!(at > 0) || at >= total - 1) return;
    f = (int)at - (int)first; if (f < 0 || f >= (int)have) return;       /* the original shows the first or last pose it has */
    k = (float)(at - (int)at); if (k < .002f) return;
    d = (const SbTrack *)(uintptr_t)SBL(0x3c); a = d + f * tracks;
    if (f + 1 < (int)have) { b = a + tracks; if (sbl_jump(f ? a - tracks : NULL, a, b, f + 2 < (int)have ? b + tracks : NULL, tracks)) return; }
    else { if (f < 2) return; b = a; a -= tracks; if (sbl_jump(a - tracks, a, b, NULL, tracks)) return; k += 1; }        /* on from the last two */
    for (i = 0; i < n; i++, o++) {
        int j = map ? ((const short *)(uintptr_t)map)[i] : (int)i, c; const SbTrack *x, *y; float w, v, q = 0;
        if (j < 0 || j >= (int)tracks) continue;
        x = a + j; y = b + j;
        w = x->r[0] * y->r[0] + x->r[1] * y->r[1] + x->r[2] * y->r[2] + x->r[3] * y->r[3] < 0 ? -k : k; v = 1 - k;
        for (c = 0; c < 3; c++) { o->t[c] = x->t[c] * v + y->t[c] * k; o->s[c] = x->s[c] * v + y->s[c] * k; }
        for (c = 0; c < 4; c++) { o->r[c] = x->r[c] * v + y->r[c] * w; q += o->r[c] * o->r[c]; }
        if (q > 1e-8f) { q = 1 / sqrtf(q); for (c = 0; c < 4; c++) o->r[c] *= q; }
    }
#undef SBL
}
#endif
