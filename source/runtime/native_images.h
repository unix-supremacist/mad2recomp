/* native_images.h - PNG and GIF (static/animated) decoding for mod textures (gfx.load_image / gfx.load).
 * Self-contained; no third-party code. PNG supports 8-bit non-interlaced gray/RGB/palette/alpha (with tRNS);
 * GIF supports 87a/89a, global/local palettes, transparency, interlacing and disposal 0-3. */
#ifndef MAD2_NATIVE_IMAGES_H
#define MAD2_NATIVE_IMAGES_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAD2_IMG_MAX_SIDE 1024
#define MAD2_IMG_MAX_FRAMES 32
#define MAD2_IMG_MAX_TOTAL_PIXELS (16u * 1024u * 1024u)
#define MAD2_IMG_MAX_FILE (8u * 1024u * 1024u)

typedef struct { int w, h, delay_ms; unsigned char *rgba; } Mad2ImgFrame;
typedef struct { int n; Mad2ImgFrame frame[MAD2_IMG_MAX_FRAMES]; } Mad2ImgAnim;

static void mad2_img_anim_free(Mad2ImgAnim *a) {
    if (!a) return;
    for (int i = 0; i < a->n && i < MAD2_IMG_MAX_FRAMES; i++) { free(a->frame[i].rgba); a->frame[i].rgba = NULL; }
    a->n = 0;
}
static int mad2_img_rd_file(const char *path, unsigned char **out, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END)) { fclose(f); return 0; }
    long sz = ftell(f);
    if (sz <= 0 || (unsigned long)sz > MAD2_IMG_MAX_FILE || fseek(f, 0, SEEK_SET)) { fclose(f); return 0; }
    unsigned char *d = (unsigned char *)malloc((size_t)sz);
    if (!d) { fclose(f); return 0; }
    size_t got = fread(d, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) { free(d); return 0; }
    *out = d; *out_len = got;
    return 1;
}

/* ---- zlib/deflate ---- */
typedef struct { const unsigned char *p; size_t n, at; uint32_t bits; int nb, bad; } Mad2ImgBits;
static unsigned mad2_img_bits(Mad2ImgBits *s, int n) {
    while (s->nb < n) {
        if (s->at >= s->n) { s->bad = 1; return 0; }
        s->bits |= (uint32_t)s->p[s->at++] << s->nb;
        s->nb += 8;
    }
    unsigned v = (unsigned)(s->bits & ((1u << n) - 1u));
    s->bits >>= n; s->nb -= n;
    return v;
}
typedef struct { unsigned short cnt[16], sym[288]; } Mad2ImgHuff;
static void mad2_img_huff(Mad2ImgHuff *h, const unsigned char *len, int n) {
    unsigned short off[16];
    memset(h, 0, sizeof *h);
    for (int i = 0; i < n; i++) h->cnt[len[i]]++;
    h->cnt[0] = 0; off[1] = 0;
    for (int i = 1; i < 15; i++) off[i + 1] = (unsigned short)(off[i] + h->cnt[i]);
    for (int i = 0; i < n; i++) if (len[i]) h->sym[off[len[i]]++] = (unsigned short)i;
}
static int mad2_img_sym(Mad2ImgBits *s, const Mad2ImgHuff *h) {
    int code = 0, first = 0, at = 0;
    for (int l = 1; l < 16; l++) {
        code |= (int)mad2_img_bits(s, 1);
        if (s->bad) return -1;
        int c = h->cnt[l];
        if (code - c < first) return h->sym[at + code - first];
        at += c; first = (first + c) << 1; code <<= 1;
    }
    s->bad = 1;
    return -1;
}
static int mad2_img_inflate(const unsigned char *in, size_t n, unsigned char *out, size_t cap, size_t *out_len) {
    static const unsigned short lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const unsigned char lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const unsigned short dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const unsigned char dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    if (n < 6 || (in[0] & 0x0f) != 8 || (in[1] & 0x20) || (((unsigned)in[0] << 8 | in[1]) % 31)) return 0;
    Mad2ImgBits s = { in + 2, n - 2, 0, 0, 0, 0 };
    size_t o = 0; int last = 0;
    do {
        last = (int)mad2_img_bits(&s, 1);
        unsigned type = mad2_img_bits(&s, 2);
        if (s.bad || type == 3) return 0;
        if (type == 0) {
            s.bits = 0; s.nb = 0;
            if (s.at + 4 > s.n) return 0;
            unsigned len = (unsigned)s.p[s.at] | ((unsigned)s.p[s.at + 1] << 8);
            unsigned nlen = (unsigned)s.p[s.at + 2] | ((unsigned)s.p[s.at + 3] << 8);
            s.at += 4;
            if ((len ^ 0xffffu) != nlen || len > s.n - s.at || len > cap - o) return 0;
            memcpy(out + o, s.p + s.at, len); s.at += len; o += len;
            continue;
        }
        unsigned char lens[320]; memset(lens, 0, sizeof lens);
        Mad2ImgHuff ll, dd;
        if (type == 1) {
            for (int i = 0; i < 288; i++) lens[i] = (unsigned char)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
            mad2_img_huff(&ll, lens, 288);
            for (int i = 0; i < 30; i++) lens[i] = 5;
            mad2_img_huff(&dd, lens, 30);
        } else {
            static const unsigned char ord[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
            int nl = (int)mad2_img_bits(&s, 5) + 257;
            int nd = (int)mad2_img_bits(&s, 5) + 1;
            int nc = (int)mad2_img_bits(&s, 4) + 4;
            if (s.bad || nl > 286 || nd > 30) return 0;
            for (int i = 0; i < nc; i++) lens[ord[i]] = (unsigned char)mad2_img_bits(&s, 3);
            mad2_img_huff(&ll, lens, 19);
            memset(lens, 0, sizeof lens);
            for (int i = 0; i < nl + nd;) {
                int c = mad2_img_sym(&s, &ll);
                if (c < 0) return 0;
                if (c < 16) { lens[i++] = (unsigned char)c; continue; }
                if (c == 16 && !i) return 0;
                unsigned char v = c == 16 ? lens[i - 1] : 0;
                int r = c == 16 ? 3 + (int)mad2_img_bits(&s, 2) : c == 17 ? 3 + (int)mad2_img_bits(&s, 3) : 11 + (int)mad2_img_bits(&s, 7);
                if (s.bad || i + r > nl + nd) return 0;
                while (r--) lens[i++] = v;
            }
            mad2_img_huff(&ll, lens, nl);
            mad2_img_huff(&dd, lens + nl, nd);
        }
        for (;;) {
            int c = mad2_img_sym(&s, &ll);
            if (c < 0) return 0;
            if (c < 256) { if (o >= cap) return 0; out[o++] = (unsigned char)c; continue; }
            if (c == 256) break;
            c -= 257;
            if (c >= 29) return 0;
            size_t len = lbase[c] + mad2_img_bits(&s, lext[c]);
            int d = mad2_img_sym(&s, &dd);
            if (d < 0 || d >= 30) return 0;
            size_t dist = dbase[d] + mad2_img_bits(&s, dext[d]);
            if (s.bad || dist > o || len > cap - o) return 0;
            for (; len; len--, o++) out[o] = out[o - dist];
        }
    } while (!last);
    *out_len = o;
    return 1;
}

/* ---- PNG ---- */
static uint32_t mad2_img_be32(const unsigned char *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static int mad2_img_png(const unsigned char *d, size_t n, Mad2ImgAnim *out, char *err, size_t errn) {
    if (n < 33 || memcmp(d, "\x89PNG\r\n\x1a\n", 8) || memcmp(d + 12, "IHDR", 4)) { snprintf(err, errn, "not a PNG file"); return 0; }
    uint32_t w = mad2_img_be32(d + 16), h = mad2_img_be32(d + 20);
    int depth = d[24], ctype = d[25], comp = d[26], filt = d[27], inter = d[28];
    if (!w || !h || w > MAD2_IMG_MAX_SIDE || h > MAD2_IMG_MAX_SIDE) { snprintf(err, errn, "PNG dimensions unsupported"); return 0; }
    if (depth != 8 || comp || filt || inter) { snprintf(err, errn, "PNG must be 8-bit, non-interlaced"); return 0; }
    int ch = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
    if (!ch) { snprintf(err, errn, "PNG color type unsupported"); return 0; }
    unsigned char palette[256 * 3], palpha[256];
    memset(palette, 0, sizeof palette); memset(palpha, 255, sizeof palpha);
    int has_pal = 0, trns_gray = -1, trns_rgb = -1;
    unsigned char *idat = NULL; size_t idat_n = 0, idat_cap = 0;
    size_t at = 8;
    while (at + 12 <= n) {
        uint32_t len = mad2_img_be32(d + at);
        const unsigned char *type = d + at + 4;
        if ((size_t)len > n - at - 12) { snprintf(err, errn, "PNG chunk out of bounds"); goto fail; }
        const unsigned char *p = d + at + 8;
        if (!memcmp(type, "IHDR", 4)) {
            if (len != 13) { snprintf(err, errn, "bad PNG IHDR"); goto fail; }
        } else if (!memcmp(type, "PLTE", 4)) {
            if (len > sizeof palette || len % 3) { snprintf(err, errn, "bad PNG palette"); goto fail; }
            memcpy(palette, p, len); has_pal = 1;
        } else if (!memcmp(type, "tRNS", 4)) {
            if (ctype == 3) {
                if (len > 256) { snprintf(err, errn, "bad PNG tRNS"); goto fail; }
                memset(palpha, 255, sizeof palpha);
                memcpy(palpha, p, len);
            } else if (ctype == 0 && len >= 2) {
                trns_gray = (int)((p[0] << 8) | p[1]);
            } else if (ctype == 2 && len >= 6) {
                trns_rgb = (int)((p[0] << 16) | (p[1] << 8) | p[2]);
            }
        } else if (!memcmp(type, "IDAT", 4)) {
            if (len > MAD2_IMG_MAX_FILE || idat_n + len > MAD2_IMG_MAX_FILE) { snprintf(err, errn, "PNG too large"); goto fail; }
            if (idat_n + len > idat_cap) {
                size_t cap = idat_cap ? idat_cap : 4096;
                while (cap < idat_n + len) cap *= 2;
                unsigned char *q = (unsigned char *)realloc(idat, cap);
                if (!q) { snprintf(err, errn, "out of memory"); goto fail; }
                idat = q; idat_cap = cap;
            }
            memcpy(idat + idat_n, p, len); idat_n += len;
        } else if (!memcmp(type, "IEND", 4)) {
            at += 12 + len;
            break;
        }
        at += 12 + len;
    }
    if (!idat_n || (ctype == 3 && !has_pal)) { snprintf(err, errn, "PNG has no image data"); goto fail; }
    {
        size_t row = (size_t)w * (size_t)ch, raw_n = (row + 1) * (size_t)h;
        unsigned char *raw = (unsigned char *)malloc(raw_n);
        if (!raw) { snprintf(err, errn, "out of memory"); goto fail; }
        size_t got = 0;
        if (!mad2_img_inflate(idat, idat_n, raw, raw_n, &got) || got != raw_n) {
            free(raw); snprintf(err, errn, "PNG image data is damaged"); goto fail;
        }
        for (uint32_t y = 0; y < h; y++) {
            unsigned char *o = raw + (size_t)y * (row + 1);
            unsigned char ft = o[0]; o++;
            const unsigned char *up = y ? o - row - 1 : NULL;
            for (size_t x = 0; x < row; x++) {
                int a = x >= (size_t)ch ? o[(int)x - ch] : 0;
                int b = up ? up[x] : 0;
                int c = up && x >= (size_t)ch ? up[(int)x - ch] : 0;
                int v = 0;
                if (ft == 1) v = a;
                else if (ft == 2) v = b;
                else if (ft == 3) v = (a + b) >> 1;
                else if (ft == 4) { int pp = a + b - c, pa = abs(pp - a), pb = abs(pp - b), pc = abs(pp - c); v = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
                else if (ft != 0) { free(raw); snprintf(err, errn, "bad PNG filter"); goto fail; }
                o[x] = (unsigned char)(o[x] + v);
            }
        }
        unsigned char *rgba = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
        if (!rgba) { free(raw); snprintf(err, errn, "out of memory"); goto fail; }
        for (uint32_t y = 0; y < h; y++) {
            const unsigned char *s = raw + (size_t)y * (row + 1) + 1;
            unsigned char *o = rgba + (size_t)y * (size_t)w * 4u;
            for (uint32_t x = 0; x < w; x++) {
                unsigned char r, g, b, a = 255;
                if (ctype == 0) { r = g = b = s[x]; if (trns_gray >= 0 && s[x] == trns_gray) a = 0; }
                else if (ctype == 2) {
                    const unsigned char *p = s + (size_t)x * 3;
                    r = p[0]; g = p[1]; b = p[2];
                    if (trns_rgb >= 0 && ((r << 16 | g << 8 | b) == (unsigned)trns_rgb)) a = 0;
                } else if (ctype == 3) {
                    unsigned idx = s[x];
                    r = palette[idx * 3]; g = palette[idx * 3 + 1]; b = palette[idx * 3 + 2]; a = palpha[idx];
                } else if (ctype == 4) {
                    r = g = b = s[(size_t)x * 2]; a = s[(size_t)x * 2 + 1];
                } else {
                    const unsigned char *p = s + (size_t)x * 4;
                    r = p[0]; g = p[1]; b = p[2]; a = p[3];
                }
                o[x * 4] = r; o[x * 4 + 1] = g; o[x * 4 + 2] = b; o[x * 4 + 3] = a;
            }
        }
        free(raw);
        out->n = 1;
        out->frame[0].w = (int)w; out->frame[0].h = (int)h; out->frame[0].delay_ms = 0;
        out->frame[0].rgba = rgba;
        free(idat);
        return 1;
    }
fail:
    free(idat);
    return 0;
}

/* ---- GIF ---- */
typedef struct { const unsigned char *d; size_t n, at; } Mad2ImgGifReader;
static int mad2_img_subblocks(Mad2ImgGifReader *r, unsigned char **out, size_t *out_n) {
    size_t cap = 0, len = 0; unsigned char *buf = NULL;
    for (;;) {
        if (r->at >= r->n) { free(buf); return 0; }
        unsigned sz = r->d[r->at++];
        if (!sz) break;
        if (sz > r->n - r->at) { free(buf); return 0; }
        if (len + sz > cap) {
            size_t nc = cap ? cap : 256;
            while (nc < len + sz) nc *= 2;
            if (nc > MAD2_IMG_MAX_FILE) { free(buf); return 0; }
            unsigned char *q = (unsigned char *)realloc(buf, nc);
            if (!q) { free(buf); return 0; }
            buf = q; cap = nc;
        }
        memcpy(buf + len, r->d + r->at, sz);
        len += sz; r->at += sz;
    }
    if (out) *out = buf; else free(buf);
    if (out_n) *out_n = len;
    return 1;
}
static int mad2_img_gif_lzw(const unsigned char *data, size_t n, int min_bits, int w, int h, unsigned char *idx, char *err, size_t errn) {
    if (min_bits < 2 || min_bits > 11) { snprintf(err, errn, "bad GIF LZW code size"); return 0; }
    int clear = 1 << min_bits, end = clear + 1, next = end + 1, csz = min_bits + 1, old = -1, first = 0;
    unsigned short prefix[4096]; unsigned char suffix[4096];
    Mad2ImgBits bs = { data, n, 0, 0, 0, 0 };
    size_t out_n = (size_t)w * (size_t)h, at = 0;
    for (;;) {
        if (bs.bad) break;
        int code = (int)mad2_img_bits(&bs, csz);
        if (bs.bad) break;
        if (code == clear) { next = end + 1; csz = min_bits + 1; old = -1; continue; }
        if (code == end) break;
        if (old < 0) {
            if (code >= clear) { snprintf(err, errn, "bad GIF LZW stream"); return 0; }
            if (at >= out_n) { snprintf(err, errn, "GIF image has too many pixels"); return 0; }
            idx[at++] = (unsigned char)code; first = code; old = code;
            continue;
        }
        int in = code, sp = 0;
        unsigned char stack[4096];
        if (in == next) { stack[sp++] = (unsigned char)first; in = old; }
        else if (in > next) { snprintf(err, errn, "bad GIF LZW code"); return 0; }
        while (in >= clear + 2) {
            if (in >= next || sp >= 4095) { snprintf(err, errn, "bad GIF LZW chain"); return 0; }
            stack[sp++] = suffix[in];
            in = prefix[in];
        }
        if (in >= clear) { snprintf(err, errn, "bad GIF LZW base code"); return 0; }
        first = in;
        stack[sp++] = (unsigned char)in;
        while (sp > 0) {
            if (at >= out_n) { snprintf(err, errn, "GIF image has too many pixels"); return 0; }
            idx[at++] = stack[--sp];
        }
        if (next < 4096) {
            prefix[next] = (unsigned short)old; suffix[next] = (unsigned char)first; next++;
            if (next == (1 << csz) && csz < 12) csz++;
        }
        old = code;
    }
    if (at != out_n) { snprintf(err, errn, "GIF image has too few pixels"); return 0; }
    return 1;
}
static int mad2_img_gif(const unsigned char *d, size_t n, Mad2ImgAnim *out, char *err, size_t errn) {
    if (n < 13 || (memcmp(d, "GIF87a", 6) && memcmp(d, "GIF89a", 6))) { snprintf(err, errn, "not a GIF file"); return 0; }
    int sw = d[6] | d[7] << 8, sh = d[8] | d[9] << 8;
    if (!sw || !sh || sw > MAD2_IMG_MAX_SIDE || sh > MAD2_IMG_MAX_SIDE) { snprintf(err, errn, "GIF dimensions unsupported"); return 0; }
    int packed = d[10], bg = d[11];
    unsigned char gct[256 * 3]; int gct_n = 0;
    memset(gct, 0, sizeof gct);
    size_t at = 13;
    if (packed & 0x80) {
        gct_n = 2 << (packed & 7);
        if ((size_t)gct_n * 3 > n - at) { snprintf(err, errn, "GIF palette out of bounds"); return 0; }
        memcpy(gct, d + at, (size_t)gct_n * 3); at += (size_t)gct_n * 3;
    }
    size_t cw = (size_t)sw * (size_t)sh;
    unsigned char *canvas = (unsigned char *)calloc(cw, 4);
    unsigned char *prev = NULL;
    if (!canvas) { snprintf(err, errn, "out of memory"); return 0; }
    int gce_delay = 0, gce_disposal = 0, gce_trans = -1, have_gce = 0;
    size_t total_px = 0;
    Mad2ImgGifReader r = { d, n, at };
    while (r.at < r.n && out->n < MAD2_IMG_MAX_FRAMES + 1) {
        unsigned char b = r.d[r.at++];
        if (b == 0x3b) break;
        if (b == 0x21) {
            if (r.at >= r.n) { snprintf(err, errn, "truncated GIF extension"); goto fail; }
            unsigned label = r.d[r.at++];
            if (label == 0xf9) {
                if (r.at + 5 > r.n || r.d[r.at] != 4) { snprintf(err, errn, "bad GIF control extension"); goto fail; }
                int p = r.d[r.at + 1];
                gce_delay = (r.d[r.at + 2] | r.d[r.at + 3] << 8) * 10;
                gce_disposal = (p >> 2) & 7;
                gce_trans = (p & 1) ? r.d[r.at + 4] : -1;
                have_gce = 1;
                r.at += 5;
                unsigned char term = r.d[r.at++];
                if (term != 0) { snprintf(err, errn, "bad GIF control terminator"); goto fail; }
            } else {
                if (!mad2_img_subblocks(&r, NULL, NULL)) { snprintf(err, errn, "bad GIF extension"); goto fail; }
            }
            continue;
        }
        if (b == 0x2c) {
            if (r.at + 9 > r.n) { snprintf(err, errn, "truncated GIF image"); goto fail; }
            int left = r.d[r.at] | r.d[r.at + 1] << 8, top = r.d[r.at + 2] | r.d[r.at + 3] << 8;
            int iw = r.d[r.at + 4] | r.d[r.at + 5] << 8, ih = r.d[r.at + 6] | r.d[r.at + 7] << 8;
            int ipacked = r.d[r.at + 8];
            r.at += 9;
            if (!iw || !ih || left + iw > sw || top + ih > sh || !(left >= 0 && top >= 0)) { snprintf(err, errn, "GIF frame out of bounds"); goto fail; }
            unsigned char lct[256 * 3]; int lct_n = 0;
            if (ipacked & 0x80) {
                lct_n = 2 << (ipacked & 7);
                if ((size_t)lct_n * 3 > r.n - r.at) { snprintf(err, errn, "GIF local palette out of bounds"); goto fail; }
                memcpy(lct, r.d + r.at, (size_t)lct_n * 3); r.at += (size_t)lct_n * 3;
            }
            if (r.at >= r.n) { snprintf(err, errn, "truncated GIF image data"); goto fail; }
            int min_bits = r.d[r.at++];
            unsigned char *sub = NULL; size_t sub_n = 0;
            if (!mad2_img_subblocks(&r, &sub, &sub_n)) { snprintf(err, errn, "bad GIF image data"); goto fail; }
            size_t fpx = (size_t)iw * (size_t)ih;
            if (total_px > MAD2_IMG_MAX_TOTAL_PIXELS - fpx) { free(sub); snprintf(err, errn, "GIF has too many pixels"); goto fail; }
            unsigned char *idx = (unsigned char *)malloc(fpx), *ordered = (unsigned char *)malloc(fpx);
            if (!idx || !ordered) { free(idx); free(ordered); free(sub); snprintf(err, errn, "out of memory"); goto fail; }
            if (!mad2_img_gif_lzw(sub, sub_n, min_bits, iw, ih, idx, err, errn)) { free(idx); free(ordered); free(sub); goto fail; }
            free(sub);
            if (ipacked & 0x40) {
                static const int starts[4] = { 0, 4, 2, 1 }, steps[4] = { 8, 8, 4, 2 };
                size_t dst = 0;
                for (int p = 0; p < 4; p++)
                    for (int y = starts[p]; y < ih; y += steps[p]) {
                        memcpy(ordered + (size_t)y * (size_t)iw, idx + dst, (size_t)iw);
                        dst += (size_t)iw;
                    }
            } else memcpy(ordered, idx, fpx);
            free(idx);
            const unsigned char *pal = lct_n ? lct : gct;
            int pal_n = lct_n ? lct_n : gct_n;
            if (gce_disposal == 3) {
                if (!prev) prev = (unsigned char *)malloc(cw * 4);
                if (!prev) { free(ordered); snprintf(err, errn, "out of memory"); goto fail; }
                memcpy(prev, canvas, cw * 4);
            }
            for (int y = 0; y < ih; y++) {
                for (int x = 0; x < iw; x++) {
                    int v = ordered[(size_t)y * (size_t)iw + (size_t)x];
                    if (v == gce_trans) continue;
                    unsigned char *p = canvas + ((size_t)(top + y) * (size_t)sw + (size_t)(left + x)) * 4u;
                    if (v < pal_n) { p[0] = pal[v * 3]; p[1] = pal[v * 3 + 1]; p[2] = pal[v * 3 + 2]; p[3] = 255; }
                    else { p[0] = p[1] = p[2] = 0; p[3] = 255; }
                }
            }
            free(ordered);
            unsigned char *frame = (unsigned char *)malloc(cw * 4);
            if (!frame) { snprintf(err, errn, "out of memory"); goto fail; }
            memcpy(frame, canvas, cw * 4);
            total_px += fpx;
            if (out->n >= MAD2_IMG_MAX_FRAMES) { free(frame); snprintf(err, errn, "GIF has too many frames (max %d)", MAD2_IMG_MAX_FRAMES); goto fail; }
            out->frame[out->n].w = sw; out->frame[out->n].h = sh;
            out->frame[out->n].delay_ms = gce_delay > 0 ? gce_delay : 100;
            out->frame[out->n].rgba = frame; out->n++;
            if (gce_disposal == 2) {
                int have_bg = !(packed & 0x80) ? 0 : (bg < gct_n && gce_trans < 0);
                for (int y = 0; y < ih; y++)
                    for (int x = 0; x < iw; x++) {
                        unsigned char *p = canvas + ((size_t)(top + y) * (size_t)sw + (size_t)(left + x)) * 4u;
                        if (have_bg) { p[0] = gct[bg * 3]; p[1] = gct[bg * 3 + 1]; p[2] = gct[bg * 3 + 2]; p[3] = 255; }
                        else { p[0] = p[1] = p[2] = p[3] = 0; }
                    }
            } else if (gce_disposal == 3) {
                if (prev) memcpy(canvas, prev, cw * 4);
            }
            gce_delay = 0; gce_disposal = 0; gce_trans = -1; have_gce = 0;
            (void)have_gce;
            continue;
        }
        snprintf(err, errn, "bad GIF block");
        goto fail;
    }
    free(canvas); free(prev);
    if (!out->n) { snprintf(err, errn, "GIF has no frames"); return 0; }
    return 1;
fail:
    free(canvas); free(prev);
    mad2_img_anim_free(out);
    return 0;
}

/* Load PNG or GIF from path. Returns 1 on success; on failure fills err and leaves out empty. */
static int mad2_img_load(const char *path, Mad2ImgAnim *out, char *err, size_t errn) {
    memset(out, 0, sizeof *out);
    unsigned char *d = NULL; size_t n = 0;
    if (!mad2_img_rd_file(path, &d, &n)) { snprintf(err, errn, "cannot read file"); return 0; }
    int ok;
    if (n >= 8 && !memcmp(d, "\x89PNG\r\n\x1a\n", 8)) ok = mad2_img_png(d, n, out, err, errn);
    else if (n >= 6 && (!memcmp(d, "GIF87a", 6) || !memcmp(d, "GIF89a", 6))) ok = mad2_img_gif(d, n, out, err, errn);
    else { snprintf(err, errn, "unsupported image format (PNG or GIF only)"); ok = 0; }
    free(d);
    if (!ok) mad2_img_anim_free(out);
    return ok;
}
#endif
