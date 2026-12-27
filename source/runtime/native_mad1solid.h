/* Solid figures of the first game's levels (kickable bridges ...): the launcher put their faces into the level's ground, once for every pose that counts, all at their real places, because the search tree of the ground
 * (Havok's MOPP) is made for these (launcher/solids.go). Here the set that fits what the figure shows stays, the others lie 1000 m further down. Lines of Waterhole.area:
 *     G  first  nine numbers      the three points from number `first` on as they stand in the level file (bits, hexadecimal): by them the list is found in memory
 *     S  first  count  clip  name      the points of figure `name` while its animation number `clip` runs; clip + 1000: once that has ended; clip -1: any other; count 0: nothing is there. Lines of one figure
 *                                         stand together and may name the same points
 * A figure that is not at its place in the level (a crate on the crane, a door that slid away) is not in the way at all: the faces cannot go with it.
 * MAD2_MP_TRACE=1 tells what is found and changed. */
#ifndef MAD2_NATIVE_MAD1SOLID_H
#define MAD2_NATIVE_MAD1SOLID_H
#define MP_SOLIDS 4096
#define MP_SOLID_DOWN 1000.f
static struct {
    int n, g, nv, ncopy; u32 key[9], at[4]; float *y; double seek;          /* y = the heights as they are in the file; at = the list, and copies of it */
    struct { int first, n, clip, shown; char name[48]; M1Obj *o; } s[MP_SOLIDS];          /* shown counts for the first set with these points */
} mp_so;
static void mp_solid_open(const char *area)
{
    free(mp_so.y); memset(&mp_so, 0, sizeof mp_so); FILE *f = fopen(area, "r"); char l[300]; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        u32 *k = mp_so.key; if (l[0] == 'G' && sscanf(l + 1, "%d %x %x %x %x %x %x %x %x %x", &mp_so.g, k, k + 1, k + 2, k + 3, k + 4, k + 5, k + 6, k + 7, k + 8) != 10) break;
        if (l[0] == 'S' && mp_so.n < MP_SOLIDS && sscanf(l + 1, "%d %d %d %47[^\r\n]", &mp_so.s[mp_so.n].first, &mp_so.s[mp_so.n].n, &mp_so.s[mp_so.n].clip, mp_so.s[mp_so.n].name) == 4) { int e = mp_so.s[mp_so.n].first + mp_so.s[mp_so.n].n - mp_so.g; mp_so.s[mp_so.n++].shown = 1; if (e > mp_so.nv) mp_so.nv = e; }
    }
    fclose(f); if (mp_so.nv < 3 || mp_so.nv > 65535) mp_so.n = 0;
}
/* the list in the game's memory: 12 bytes a point */
static int mp_solid_find(void)
{
    mp_so.ncopy = 0; for (u32 b = 0x80000000u; b + 16 < g_heap_top && (rd32(b) == GUEST_HEAP_MAGIC || rd32(b) == GUEST_HEAP_DEAD); ) {
        u32 n = rd32(b + 4), z = b + GUEST_HDR + (rd32(b + 8) ? rd32(b + 8) : (n + 15) & ~15u);
        if (rd32(b) == GUEST_HEAP_MAGIC && n >= (u32)mp_so.nv * 12) for (u32 q = b + GUEST_HDR, e = q + n - (u32)mp_so.nv * 12; q <= e; q += 4) if (rd32(q) == mp_so.key[0] && !memcmp(xrc_mem + q, mp_so.key, 36) && mp_so.ncopy < 4) mp_so.at[mp_so.ncopy++] = q;
        if (z <= b) break; b = z; }
    if (mp_so.ncopy && !mp_so.y && (mp_so.y = malloc(4 * mp_so.nv))) for (int i = 0; i < mp_so.nv; i++) memcpy(mp_so.y + i, xrc_mem + mp_so.at[0] + 12 * i + 4, 4);
    if (mp_trace()) fprintf(stderr, "mad1play: solid figures: %d sets, %d points, found %d times (%x)\n", mp_so.n, mp_so.nv, mp_so.ncopy, mp_so.at[0]); return mp_so.ncopy && mp_so.y;
}
static float mp_solid_y(int i, int shown) { volatile float y = mp_so.y[i] - (shown ? 0 : MP_SOLID_DOWN); return y; }
/* are the lists still ours? Asked before every change: with another level the memory is somebody else's */
static void mp_solid_check(void)
{
    for (int c = 0; c < mp_so.ncopy; c++) for (int k = 0; k < mp_so.n; k++) {
        int i = mp_so.s[k].first - mp_so.g; if (!mp_so.s[k].n) continue; float y = mp_solid_y(i, mp_so.s[k].shown); if (!memcmp(&y, xrc_mem + mp_so.at[c] + 12 * i + 4, 4)) continue;
        if (mp_trace()) fprintf(stderr, "mad1play: solid figures: the list at %x is gone\n", mp_so.at[c]); mp_so.at[c--] = mp_so.at[--mp_so.ncopy]; break; }
}
/* which set of the figure o there should be, of the sets from a to b */
static int mp_solid_pick(M1Obj *o, int a, int b)
{
    int k, any = -1, now = -1, end = -1, c = o->anim - 1; if (o->state > 2 || (o->state == 2 && (o->stale || mv_num(o->p[11]) <= 0)) || mv_num(o->p[44]) == 0) return -1;
    if (o->home && (mv_dist(o->pos, o->home->pos) > 6 || fabsf(mv_wrap(o->face - o->home->face)) > 3)) return -1;
    for (k = a; k < b; k++) { if (mp_so.s[k].clip < 0) any = k; else if (mp_so.s[k].clip == c) now = k; else if (mp_so.s[k].clip == c + 1000) end = k; }
    return end >= 0 && g_mv.now - o->animt >= mvh_anim_ms(o, o->anim) ? end : now >= 0 ? now : any;
}
/* once a frame, after the scripts */
static void mp_solids(double now)
{
    int a, b, k, j; if (!mp_so.n) return; if (!mp_so.ncopy) { if (now < mp_so.seek && now > mp_so.seek - 1) return; mp_so.seek = now + .5; for (k = 0; k < mp_so.n; k++) mp_so.s[k].shown = 1; if (!mp_solid_find()) return; }
    for (a = 0; a < mp_so.n; a = b) {
        for (b = a + 1; b < mp_so.n && !strcmp(mp_so.s[b].name, mp_so.s[a].name) && mp_so.s[b].clip >= 0; b++) ;
        M1Obj *o = mp_so.s[a].o; if (!o && !(o = mp_so.s[a].o = mv_get(M1_ACTOR, mp_so.s[a].name))) continue;
        int pick = mp_solid_pick(o, a, b), at = pick >= 0 && mp_so.s[pick].n ? mp_so.s[pick].first : -1;
        for (k = a; k < b; k++) {
            if (!mp_so.s[k].n) continue; for (j = a; j < k && !(mp_so.s[j].n && mp_so.s[j].first == mp_so.s[k].first); j++) ; if (j < k) continue;
            int want = mp_so.s[k].first == at; if (want == mp_so.s[k].shown) continue; mp_solid_check(); if (!mp_so.ncopy) return;
            for (int c = 0; c < mp_so.ncopy; c++) for (int i = mp_so.s[k].first - mp_so.g; i < mp_so.s[k].first - mp_so.g + mp_so.s[k].n; i++) { float y = mp_solid_y(i, want); memcpy(xrc_mem + mp_so.at[c] + 12 * i + 4, &y, 4); }
            for (j = k; j < b; j++) if (mp_so.s[j].n && mp_so.s[j].first == mp_so.s[k].first) mp_so.s[j].shown = want;
            if (mp_trace()) fprintf(stderr, "mad1play %8.3f [picture %u] solid %s, faces for animation %d: %s\n", g_mv.now * .001f, mad2_native_presents, mp_so.s[k].name, mp_so.s[k].clip, want ? "there" : "gone");
        }
    }
}
#endif
