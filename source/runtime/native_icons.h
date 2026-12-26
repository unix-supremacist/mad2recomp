/* Button pictures in other styles (a file the launcher makes from the player's copy and icons/kenney: launcher/icons.go).
 * The game's own Xbox pictures are recognised by their pixels when the game uploads a texture and the wanted set is put in instead, so it
 * works in every level, in the demo and with every content pack. With "auto" the set follows the controller, also while playing.
 *   MAD2_ICONS=auto|xbox|playstation|nintendo|modern|modern-xbox|modern-playstation|modern-nintendo
 *              |first|first-xbox|first-playstation|first-nintendo|first-pc   (default auto; "modern" and "first" = first game follow too)
 *   MAD2_ICONS_FILE=path   other file                                                                                              */
#ifndef MAD2_NATIVE_ICONS_H
#define MAD2_NATIVE_ICONS_H
enum { ICON_XBOX, ICON_PS, ICON_NINTENDO, ICON_MODERN, ICON_KEYS = 6, ICON_FIRST = 9 };        /* order of the sets in the file; modern ones follow in the same order, then three for the keyboard, then the first game's and its PC signs */
typedef struct { unsigned short w, h, x, y, rw, rh; const unsigned char *sets; unsigned size; } IconRec;
static struct { int init, nset, nrec, set, mode; IconRec rec[96]; struct { u32 surf; int rec; } held[256]; int nheld; } mad2_icons;
static pthread_mutex_t mad2_icons_mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int mad2_pad_family;                             /* ICON_XBOX / ICON_PS / ICON_NINTENDO, set by the controller thread */

static int icons_wanted(void) {
    int m = mad2_icons.mode, f = mad2_pad_family;
    {   static int t = -2; if (t == -2) { const char *e = getenv("MAD2_ICONS_FLIP"); t = e ? atoi(e) : -1; }   /* test: another controller from this frame on */
        if (t >= 0 && (int)mad2_native_presents >= t) f = ICON_PS; }
    int s = m == -1 ? f : m == -2 ? ICON_MODERN + f : m == -3 ? ICON_FIRST + f : m;
    s = s >= 0 && s < mad2_icons.nset ? s : f < mad2_icons.nset ? f : 0;
    if (mad2_icons.nset >= ICON_KEYS + 3 && mad2_kb_used && !mad2_env_on("MAD2_KEYBOARD_PAD") && mad2_icons.mode < 0) s |= (ICON_KEYS + (mad2_kb_set >= 0 && mad2_kb_set < 3 ? mad2_kb_set : 0)) << 8;   /* pictures in the world show keys */
    return s;
}
static void icons_load(void) {
    static const char *names[] = { "xbox", "playstation", "nintendo", "modern-xbox", "modern-playstation", "modern-nintendo", "", "", "", "first-xbox", "first-playstation", "first-nintendo", "first-pc" };
    mad2_icons.init = 1; mad2_icons.mode = -1;
    const char *e = getenv("MAD2_ICONS"), *p = getenv("MAD2_ICONS_FILE");
    if (e && !strcmp(e, "modern")) mad2_icons.mode = -2;
    if (e && !strcmp(e, "first")) mad2_icons.mode = -3;
    for (int i = 0; e && *e && i < 13; i++) if (!strcmp(e, names[i])) mad2_icons.mode = i;
    if (!p) p = "icons/icons.bin";
    FILE *f = fopen(p, "rb"); if (!f) { fprintf(stderr, "mad2-icons: no %s, the game's own pictures stay\n", p); return; }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    unsigned char *b = n > 12 && n < 64 << 20 ? malloc((size_t)n) : NULL;
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n || memcmp(b, "M2IC", 4)) { fprintf(stderr, "mad2-icons: %s is not an icon file\n", p); free(b); fclose(f); return; }
    fclose(f);
    unsigned ns, nr; memcpy(&ns, b + 4, 4); memcpy(&nr, b + 8, 4); long o = 12;
    if (!ns || ns > 16) return;
    for (unsigned i = 0; i < nr && i < 96 && o + 12 <= n; i++) {
        IconRec *r = &mad2_icons.rec[i]; memcpy(r, b + o, 12); o += 12;
        r->size = (unsigned)r->rw * r->rh; r->sets = b + o; o += (long)(r->size * ns);
        if (o > n || r->x + r->rw > r->w || r->y + r->rh > r->h || (r->rw | r->rh | r->x | r->y) & 3) { fprintf(stderr, "mad2-icons: %s is damaged\n", p); mad2_icons.nrec = 0; return; }
        mad2_icons.nrec = (int)i + 1;
    }
    mad2_icons.nset = (int)ns; mad2_icons.set = icons_wanted();
    fprintf(stderr, "mad2-icons: %u pictures in %u styles, using %d (%s)\n", nr, ns, mad2_icons.set, e ? e : "auto");
}
static void icons_put(const IconRec *r, int set, unsigned char *bits, int pitch) {
    unsigned row = r->rw / 4u * 16u; set = set >> 8 && r->h <= 256 ? set >> 8 : set & 255;      /* (the font keeps the controller's) */
    for (unsigned y = 0; y < r->rh / 4u; y++) memcpy(bits + (r->y / 4u + y) * (unsigned)pitch + r->x / 4u * 16u, r->sets + (size_t)set * r->size + y * row, row);
}
/* after the game's pixels are in a locked DXT5 surface, before it is unlocked */
static void mad2_icons_upload(u32 surf, u32 w, u32 h, u32 bits, int pitch) {
    if (!mad2_icons.init) icons_load();
    if (!mad2_icons.nrec || pitch <= 0 || w > 1024 || h > 2048) return;
    unsigned char *px = xrc_mem + bits;
    for (int i = 0; i < mad2_icons.nrec; i++) {
        const IconRec *r = &mad2_icons.rec[i]; unsigned row = r->rw / 4u * 16u, y = 0;
        if (r->w != w || r->h != h) continue;
        for (; y < r->rh / 4u; y++) if (memcmp(px + (r->y / 4u + y) * (unsigned)pitch + r->x / 4u * 16u, r->sets + y * row, row)) break;
        if (y < r->rh / 4u) continue;
        pthread_mutex_lock(&mad2_icons_mu);
        int k = 0;                                               /* drop textures only we still hold (their level is gone) */
        for (int j = 0; j < mad2_icons.nheld; j++) {
            u32 s = mad2_icons.held[j].surf; u32 a[1] = { s };
            mad2_native_invoke(rd32(rd32(s) + 4), a, 1);
            if (mad2_native_invoke(rd32(rd32(s) + 8), a, 1) <= 1) mad2_native_invoke(rd32(rd32(s) + 8), a, 1); else mad2_icons.held[k++] = mad2_icons.held[j];
        }
        mad2_icons.nheld = k;
        if (k < 256) { u32 a[1] = { surf }; mad2_native_invoke(rd32(rd32(surf) + 4), a, 1); mad2_icons.held[k].surf = surf; mad2_icons.held[k].rec = i; mad2_icons.nheld = k + 1; }
        if (mad2_icons.set) icons_put(r, mad2_icons.set, px, pitch);
        if (w >= 256) fprintf(stderr, "mad2-icons: picture %d (%ux%u) in style %d\n", i, w, h, mad2_icons.set);
        pthread_mutex_unlock(&mad2_icons_mu);
        return;
    }
}
/* One button (0 A, 1 B, 2 X, 3 Y) in the set in use, 128 x 128, BGRA, top line first: for what this port draws itself (native_mad1play.h). Returns the set, -1 = there is none; out = NULL: only ask */
static int mad2_icons_button(int k, unsigned char *out) {
    if (!mad2_icons.init) icons_load();
    int i = 30 + 7 * k; if (mad2_icons.nrec <= i || mad2_icons.rec[i].w != 128 || mad2_icons.rec[i].rw != 128 || mad2_icons.rec[i].rh != 128) return -1;
    int set = icons_wanted(); set = set >> 8 ? set >> 8 : set & 255; if (!out) return set;
    const unsigned char *b = mad2_icons.rec[i].sets + (size_t)set * mad2_icons.rec[i].size;
    for (int by = 0; by < 32; by++) for (int bx = 0; bx < 32; bx++, b += 16) {          /* DXT5 */
        int al[8] = { b[0], b[1] }, c[4][3]; unsigned long long ab = 0; unsigned c0 = b[8] | b[9] << 8, c1 = b[10] | b[11] << 8, cb = b[12] | b[13] << 8 | b[14] << 16 | (unsigned)b[15] << 24;
        for (int j = 5; j >= 0; j--) ab = ab << 8 | b[2 + j];
        for (int j = 2; j < 8; j++) al[j] = al[0] > al[1] ? ((8 - j) * al[0] + (j - 1) * al[1]) / 7 : j < 6 ? ((6 - j) * al[0] + (j - 1) * al[1]) / 5 : j == 6 ? 0 : 255;
        for (int j = 0; j < 2; j++) { unsigned v = j ? c1 : c0; c[j][0] = (int)(v & 31) * 255 / 31; c[j][1] = (int)(v >> 5 & 63) * 255 / 63; c[j][2] = (int)(v >> 11) * 255 / 31; }
        for (int j = 0; j < 3; j++) { c[2][j] = (2 * c[0][j] + c[1][j]) / 3; c[3][j] = (c[0][j] + 2 * c[1][j]) / 3; }
        for (int q = 0; q < 16; q++) { unsigned char *o = out + 4 * ((127 - (by * 4 + q / 4)) * 128 + bx * 4 + q % 4); int n = (int)(cb >> (2 * q) & 3); for (int j = 0; j < 3; j++) o[j] = (unsigned char)c[n][j]; o[3] = (unsigned char)al[ab >> (3 * q) & 7]; }
    }
    return set;
}
/* once per frame: another kind of controller is in use -> repaint */
static void mad2_icons_presented(void) {
    if (!mad2_icons.nrec) return;
    int s = icons_wanted(); if (s == mad2_icons.set) return;
    pthread_mutex_lock(&mad2_icons_mu);
    mad2_icons.set = s; int n = 0;
    for (int j = 0; j < mad2_icons.nheld; j++) {
        u32 o = mad2_icons.held[j].surf, lr[2] = { 0, 0 }, a[4] = { o, H2G(lr), 0, 0 };
        if ((s32)mad2_native_invoke(rd32(rd32(o) + 13 * 4), a, 4) < 0 || !lr[1]) continue;
        icons_put(&mad2_icons.rec[mad2_icons.held[j].rec], s, (unsigned char *)G2H(lr[1]), (int)lr[0]); n++;
        mad2_native_invoke(rd32(rd32(o) + 14 * 4), a, 1);
    }
    pthread_mutex_unlock(&mad2_icons_mu);
    fprintf(stderr, "mad2-icons: style %d now (%d pictures repainted)\n", s, n);
}
#endif
