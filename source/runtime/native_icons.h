/* Button pictures in other styles (a file the launcher makes from the player's copy and icons/kenney: launcher/icons.go).
 * The game's own Xbox pictures are recognised by their pixels when the game uploads a texture and the wanted set is put in instead, so it
 * works in every level, in the demo and with every content pack. With "auto" the set follows the controller, also while playing.
 * A file beginning with M2IC holds DXT5 blocks (the PC's own game textures); M2E2 holds 16-byte ETC2 RGBA8 blocks for the phone's
 * converted game data (same lock layout, so the same compare/replace code works).
 *   MAD2_ICONS=auto|xbox|playstation|nintendo|modern|modern-xbox|modern-playstation|modern-nintendo
 *              |first|first-xbox|first-playstation|first-nintendo|first-pc   (default auto; "modern" and "first" = first game follow too)
 *   MAD2_ICONS_FILE=path   other file                                                                                              */
#ifndef MAD2_NATIVE_ICONS_H
#define MAD2_NATIVE_ICONS_H
enum { ICON_XBOX, ICON_PS, ICON_NINTENDO, ICON_MODERN, ICON_KEYS = 6, ICON_FIRST = 9 };        /* order of the sets in the file; modern ones follow in the same order, then three for the keyboard, then the first game's and its PC signs */
typedef struct { unsigned short w, h, x, y, rw, rh; const unsigned char *sets; unsigned size; } IconRec;
static struct { int init, nset, nrec, set, mode, etc2; IconRec rec[96]; struct { u32 surf; int rec; } held[256]; int nheld; } mad2_icons;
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
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "mad2-icons: %s is not an icon file\n", p); free(b); fclose(f); return; }
    int e2 = !memcmp(b, "M2E2", 4);
    if (!e2 && memcmp(b, "M2IC", 4)) { fprintf(stderr, "mad2-icons: %s is not an icon file\n", p); free(b); fclose(f); return; }
    mad2_icons.etc2 = e2;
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
/* ETC2 RGBA8 (EAC alpha + ETC2 RGB8) decoder for M2E2 icon files: same role as the DXT5 decoder above for the first-game buttons. */
static int icons_c8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static int icons_s3(int v) { v &= 7; return v >= 4 ? v - 8 : v; }
static unsigned long long icons_be64(const unsigned char *p) {
    unsigned long long v = 0; for (int i = 0; i < 8; i++) v = v << 8 | p[i]; return v;
}
static void icons_etc2_block(const unsigned char *blk, unsigned char px[16][4]) {
    static const int mods[8][4] = { {2,8,-2,-8}, {5,17,-5,-17}, {9,29,-9,-29}, {13,42,-13,-42}, {18,60,-18,-60}, {24,80,-24,-80}, {33,106,-33,-106}, {47,183,-47,-183} };
    static const int dist[8] = { 3, 6, 11, 16, 23, 32, 41, 64 };
    static const int amod[16][8] = {
        {-3,-6,-9,-15,2,5,8,14}, {-3,-7,-10,-13,2,6,9,12}, {-2,-5,-8,-13,1,4,7,12}, {-2,-4,-6,-13,1,3,5,12},
        {-3,-6,-8,-12,2,5,7,11}, {-3,-7,-9,-11,2,6,8,10}, {-4,-7,-8,-11,3,6,7,10}, {-3,-5,-8,-11,2,4,7,10},
        {-2,-6,-8,-10,1,5,7,9}, {-2,-5,-8,-10,1,4,7,9}, {-2,-4,-8,-10,1,3,7,9}, {-2,-5,-7,-10,1,4,6,9},
        {-3,-4,-7,-10,2,3,6,9}, {-1,-2,-3,-10,0,1,2,9}, {-4,-6,-8,-9,3,5,7,8}, {-3,-5,-7,-9,2,4,6,8} };
    unsigned long long d = icons_be64(blk + 8);
    int pal[4][3], flip = (int)(d >> 32) & 1, cw1 = 0, cw2 = 0;
    int r1 = (int)(d >> 59) & 31, g1 = (int)(d >> 51) & 31, b1 = (int)(d >> 43) & 31;
    int rd = icons_s3((int)(d >> 56)), gd = icons_s3((int)(d >> 48)), bd = icons_s3((int)(d >> 40));
    int r2 = r1 + rd, g2 = g1 + gd, b2 = b1 + bd;
    int base[4][3] = {{0}}, isT = 0, isH = 0, isP = 0;
    if (!((d >> 33) & 1)) {
        /* individual */
        int ir1 = (int)(d >> 60) & 15, ir2 = (int)(d >> 56) & 15, ig1 = (int)(d >> 52) & 15, ig2 = (int)(d >> 48) & 15, ib1 = (int)(d >> 44) & 15, ib2 = (int)(d >> 40) & 15;
        cw1 = (int)(d >> 37) & 7; cw2 = (int)(d >> 34) & 7;
        base[0][0] = ir1 * 17; base[0][1] = ig1 * 17; base[0][2] = ib1 * 17;
        base[1][0] = ir2 * 17; base[1][1] = ig2 * 17; base[1][2] = ib2 * 17;
    } else if (r2 < 0 || r2 > 31) {
        /* T mode */
        int red1b = (int)(d >> 56) & 3, red1a = (int)(d >> 59) & 3, blue1 = (int)(d >> 48) & 15, green1 = (int)(d >> 52) & 15;
        int green2 = (int)(d >> 40) & 15, red2 = (int)(d >> 44) & 15, db = (int)(d >> 32) & 1, da = (int)(d >> 34) & 3, blue2 = (int)(d >> 36) & 15;
        int red1 = red1a << 2 | red1b, dd = dist[da << 1 | db];
        pal[0][0] = red1 * 17; pal[0][1] = green1 * 17; pal[0][2] = blue1 * 17;
        pal[2][0] = red2 * 17; pal[2][1] = green2 * 17; pal[2][2] = blue2 * 17;
        for (int c = 0; c < 3; c++) { pal[1][c] = icons_c8(pal[2][c] + dd); pal[3][c] = icons_c8(pal[2][c] - dd); }
        isT = 1;
    } else if (g2 < 0 || g2 > 31) {
        /* H mode */
        int green1a = (int)(d >> 56) & 7, red1 = (int)(d >> 59) & 15, blue1b = (int)(d >> 48) & 3, blue1a = (int)(d >> 51) & 1;
        int green1b = (int)(d >> 52) & 1, green2a = (int)(d >> 40) & 7, red2 = (int)(d >> 43) & 15, blue1c = (int)(d >> 47) & 1;
        int da = (int)(d >> 34) & 1, blue2 = (int)(d >> 35) & 15, green2b = (int)(d >> 39) & 1, db = (int)(d >> 32) & 1;
        int green1 = green1a << 1 | green1b, blue1 = blue1a << 3 | blue1b << 1 | blue1c, green2h = green2a << 1 | green2b;
        int v1 = red1 << 16 | green1 << 8 | blue1, v2 = red2 << 16 | green2h << 8 | blue2;
        int dd = dist[da << 2 | db << 1 | (v1 >= v2)];
        int c1[3] = { red1 * 17, green1 * 17, blue1 * 17 }, c2[3] = { red2 * 17, green2h * 17, blue2 * 17 };
        for (int c = 0; c < 3; c++) { pal[0][c] = icons_c8(c1[c] + dd); pal[1][c] = icons_c8(c1[c] - dd); pal[2][c] = icons_c8(c2[c] + dd); pal[3][c] = icons_c8(c2[c] - dd); }
        isH = 1;
    } else if (b2 < 0 || b2 > 31) {
        isP = 1;
    } else {
        cw1 = (int)(d >> 37) & 7; cw2 = (int)(d >> 34) & 7;
        base[0][0] = r1 << 3 | r1 >> 2; base[0][1] = g1 << 3 | g1 >> 2; base[0][2] = b1 << 3 | b1 >> 2;
        base[1][0] = r2 << 3 | r2 >> 2; base[1][1] = g2 << 3 | g2 >> 2; base[1][2] = b2 << 3 | b2 >> 2;
    }
    unsigned int idx = (unsigned int)d;
    int org[3] = {0}, hor[3], ver[3];
    if (isP) {
        int og1 = (int)(d >> 56) & 1, or_ = (int)(d >> 57) & 63, ob1 = (int)(d >> 48) & 1, og2 = (int)(d >> 49) & 63;
        int ob3 = (int)(d >> 40) & 3, ob2 = (int)(d >> 43) & 3, hr2 = (int)(d >> 32) & 1, hr1 = (int)(d >> 34) & 31, ob4 = (int)(d >> 39) & 1;
        int hb1 = (int)(d >> 24) & 1, hg = (int)(d >> 25) & 127, vr1 = (int)(d >> 16) & 7, hb2 = (int)(d >> 19) & 31;
        int vg1 = (int)(d >> 8) & 31, vr2 = (int)(d >> 13) & 7, vb = (int)d & 63, vg2 = (int)(d >> 6) & 3;
        int og = og1 << 6 | og2, ob = ob1 << 5 | ob2 << 3 | ob3 << 1 | ob4, hr = hr1 << 1 | hr2, hb = hb1 << 5 | hb2, vr = vr1 << 3 | vr2, vg = vg1 << 2 | vg2;
        int o6[3] = { or_, og, ob }, h6[3] = { hr, hg, hb }, v6[3] = { vr, vg, vb };
        for (int c = 0; c < 3; c++) {
            if (c == 1) { org[c] = o6[c] << 1 | o6[c] >> 6; hor[c] = h6[c] << 1 | h6[c] >> 6; ver[c] = v6[c] << 1 | v6[c] >> 6; }
            else { org[c] = o6[c] << 2 | o6[c] >> 4; hor[c] = h6[c] << 2 | h6[c] >> 4; ver[c] = v6[c] << 2 | v6[c] >> 4; }
        }
    }
    int abase = blk[0], amul = blk[1] >> 4, atab = blk[1] & 15;
    unsigned long long aidx = 0;
    for (int i = 2; i < 8; i++) aidx = aidx << 8 | blk[i];
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
        int i = x * 4 + y, c[3];
        if (isP) {
            for (int k = 0; k < 3; k++) c[k] = icons_c8((x * (hor[k] - org[k]) + y * (ver[k] - org[k]) + 4 * org[k] + 2) >> 2);
        } else {
            int s = ((idx >> (16 + i)) & 1) << 1 | ((idx >> i) & 1);
            if (isT || isH) {
                c[0] = pal[s][0]; c[1] = pal[s][1]; c[2] = pal[s][2];
            } else {
                int sb = flip ? (y >= 2) : (x >= 2), m = mods[sb ? cw2 : cw1][s], bs = sb ? 1 : 0;
                for (int k = 0; k < 3; k++) c[k] = icons_c8(base[bs][k] + m);
            }
        }
        int av = (int)((aidx >> (45 - 3 * i)) & 7);
        int a = icons_c8(abase + amod[atab][av] * amul);
        px[i][0] = c[0]; px[i][1] = c[1]; px[i][2] = c[2]; px[i][3] = a;
    }
}

/* One button (0 A, 1 B, 2 X, 3 Y) in the set in use, 128 x 128, BGRA, top line first: for what this port draws itself (native_mad1play.h). Returns the set, -1 = there is none; out = NULL: only ask */
static int mad2_icons_button(int k, unsigned char *out) {
    if (!mad2_icons.init) icons_load();
    int i = 30 + 7 * k; if (mad2_icons.nrec <= i || mad2_icons.rec[i].w != 128 || mad2_icons.rec[i].rw != 128 || mad2_icons.rec[i].rh != 128) return -1;
    int set = icons_wanted(); set = set >> 8 ? set >> 8 : set & 255; if (!out) return set;
    const unsigned char *b = mad2_icons.rec[i].sets + (size_t)set * mad2_icons.rec[i].size;
    for (int by = 0; by < 32; by++) for (int bx = 0; bx < 32; bx++, b += 16) {
        if (mad2_icons.etc2) {
            unsigned char px[16][4]; icons_etc2_block(b, px);
            for (int q = 0; q < 16; q++) {
                unsigned char *o = out + 4 * ((127 - (by * 4 + q / 4)) * 128 + bx * 4 + q % 4);
                const unsigned char *s = px[(q % 4) * 4 + q / 4];
                o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; o[3] = s[3];
            }
            continue;
        }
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
