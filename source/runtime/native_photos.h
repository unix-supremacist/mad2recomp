/* Photo album: kept pictures as files. Included by native_cheatvars.h; the slow work runs on its thread.
 *
 * The game's picture sprites take the finished frame with GetRenderTargetData (TakePictureMaster.ai sets the capture property), scale it to a
 * 256x256 texture and keep that until the game ends. mad2_ph_frame() copies the frame at that call. When the script says that the picture was
 * kept (Photo_Kept, tools/content/build_global.py) the copy is written to <saves>/photos/photo-DATE-TIME.png in the height of the window.
 * A photo is 4:3, the shape it has in the album: of a wider picture only the middle is used, for the file and for the game's own picture.
 * At the next start the newest six go back into the album one by one, through the same call:
 *   Photo_Stored 0 -> 1 (here: a picture is ready) -> 2 (script: an empty place takes a "photo") -> the frame it reads is replaced by the file
 *   -> 3 (here: done) -> 0 (script: place hidden again); 4 (script) = no empty place, stop.
 * The save files of the game know nothing of it, and all of them share the album. MAD2_PHOTOS=0: off. */
#ifndef MAD2_NATIVE_PHOTOS_H
#define MAD2_NATIVE_PHOTOS_H
#include <dirent.h>

#define PH_SLOTS 6
#define PH_MAX 8192u          /* largest side of a picture that is read */
#define PH_KEEP 512u          /* the album's own pictures are 256x256: no more than this is held for them */
typedef struct { u32 w, h; u8 *rgb; } Mad2Pic;
static pthread_mutex_t mad2_ph_mu = PTHREAD_MUTEX_INITIALIZER;
static Mad2Pic mad2_ph_last, mad2_ph_put;      /* the last frame the game took; the picture that goes in place of the next one */
static volatile int mad2_ph_ready;             /* 1 = put this picture in place of the next frame that is taken, 2 = done */
static volatile u32 mad2_ph_stored;            /* the variable Photo_Stored */

/* ---- PNG: 8 bit RGB out (every row Paeth filtered); in: anything not interlaced with 8 bits */
static u32 mad2_ph_crc(u32 crc, const u8 *p, size_t n) {
    static u32 t[256];
    if (!t[1]) for (u32 i = 255; i > 0; i--) { u32 v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ (v >> 1) : v >> 1; t[i] = v; }
    crc = ~crc; while (n--) crc = t[(crc ^ *p++) & 255] ^ (crc >> 8); return ~crc;
}
static void mad2_ph_be(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static u32 mad2_ph_rbe(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static const unsigned short mad2_ph_lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const u8 mad2_ph_lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const unsigned short mad2_ph_dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const u8 mad2_ph_dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
typedef struct { u8 *p; size_t n; u32 bits; int nb; } Mad2Bits;
static void mad2_ph_put_bits(Mad2Bits *b, u32 v, int n) { b->bits |= v << b->nb; b->nb += n; while (b->nb >= 8) { b->p[b->n++] = (u8)b->bits; b->bits >>= 8; b->nb -= 8; } }
static void mad2_ph_put_code(Mad2Bits *b, u32 v, int n) { u32 r = 0; for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i); mad2_ph_put_bits(b, r, n); }
/* code lengths (at most 15) for n symbols from how often they occur, and the codes */
static void mad2_ph_codes(const u32 *freq, int n, u8 *len, unsigned short *code) {
    u32 w[2 * 288]; short up[2 * 288], heap[288]; int live = 0; memset(len, 0, (size_t)n);
    for (int i = 0; i < n; i++) { w[i] = freq[i]; if (freq[i]) heap[live++] = (short)i; }
    for (int i = 0; live < 2; i++) if (!freq[i]) { w[i] = 1; heap[live++] = (short)i; }      /* a tree has two leaves */
    int leaves = live, top = n; short leaf[288]; memcpy(leaf, heap, sizeof leaf);
    while (live > 1) {
        int pick[2]; for (int k = 0; k < 2; k++) { int m = 0; for (int i = 1; i < live; i++) if (w[heap[i]] < w[heap[m]]) m = i; pick[k] = heap[m]; heap[m] = heap[--live]; }
        w[top] = w[pick[0]] + w[pick[1]]; up[pick[0]] = up[pick[1]] = (short)top; heap[live++] = (short)top++;
    }
    int cnt[16] = {0}; for (int i = 0; i < leaves; i++) { int d = 0; for (int x = leaf[i]; x != top - 1; x = up[x]) d++; len[leaf[i]] = (u8)(d > 15 ? 15 : d); cnt[len[leaf[i]]]++; }
    int over = -(1 << 15); for (int l = 1; l < 16; l++) over += cnt[l] << (15 - l);
    while (over > 0) { int l = 14; while (!cnt[l]) l--; for (int i = 0; i < n; i++) if (len[i] == l) { len[i]++; cnt[l]--; cnt[l + 1]++; over -= 1 << (14 - l); break; } }
    for (int i = 0; over < 0 && i < n; i++) if (len[i] == 15) { len[i]--; over++; }      /* that was too much: every code has to be used */
    int next = 0; for (int l = 1; l < 16; l++) { next <<= 1; for (int i = 0; i < n; i++) if (len[i] == l) code[i] = (unsigned short)next++; }
}
/* zlib stream of n bytes; at the start of a block at least 160 KB of out must be left per block of 64K tokens (see the caller) */
static size_t mad2_ph_deflate(const u8 *in, size_t n, u8 *out, size_t cap) {
    enum { BLOCK = 65536 }; u32 *tab = calloc(1u << 15, 4), *tok = malloc(BLOCK * 4); size_t i = 0, end = 0;
    Mad2Bits b = { out, 0, 0, 0 }; u32 a1 = 1, a2 = 0; out[b.n++] = 0x78; out[b.n++] = 1;
    if (tab && tok) while (!end) {
        u32 fl[286] = {0}, fd[30] = {0}; int t = 0; fl[256] = 1;
        while (t < BLOCK && i < n) {
            size_t len = 0, dist = 0;
            if (i + 3 < n) {
                u32 k = (u32)in[i] | (u32)in[i + 1] << 8 | (u32)in[i + 2] << 16, h = k * 2654435761u >> 17, was = tab[h]; tab[h] = (u32)i + 1;
                if (was && i + 1 - was <= 32768) { size_t j = was - 1; while (len < 258 && i + len < n && in[j + len] == in[i + len]) len++; dist = i - j; }
            }
            if (len >= 4) {
                int c = 28, d = 29; while (mad2_ph_lbase[c] > len) c--;
                while (mad2_ph_dbase[d] > dist) d--;
                fl[257 + c]++; fd[d]++; tok[t++] = (u32)len << 16 | (u32)dist;
            } else { len = 1; fl[in[i]]++; tok[t++] = in[i]; }
            for (; len; len--, i++) { a1 += in[i]; if (a1 >= 65521) a1 -= 65521; a2 += a1; if (a2 >= 65521) a2 -= 65521; }
        }
        if (b.n + (size_t)t * 6 + 1024 > cap) break;      /* (a token has at most 48 bits) */
        u8 ll[286], dl[30]; unsigned short lc[286], dc[30]; mad2_ph_codes(fl, 286, ll, lc); mad2_ph_codes(fd, 30, dl, dc);
        mad2_ph_put_bits(&b, i >= n, 1); mad2_ph_put_bits(&b, 2, 2); mad2_ph_put_bits(&b, 29, 5); mad2_ph_put_bits(&b, 29, 5); mad2_ph_put_bits(&b, 15, 4);
        for (int k = 0; k < 19; k++) mad2_ph_put_bits(&b, k < 3 ? 0 : 4, 3);      /* 16 17 18 unused, a length 0..15 is simply its 4 bits */
        for (int k = 0; k < 286; k++) mad2_ph_put_code(&b, ll[k], 4);
        for (int k = 0; k < 30; k++) mad2_ph_put_code(&b, dl[k], 4);
        for (int k = 0; k < t; k++) {
            u32 len = tok[k] >> 16, dist = tok[k] & 0xffff; if (!len) { mad2_ph_put_code(&b, lc[dist], ll[dist]); continue; }
            int c = 28, d = 29; while (mad2_ph_lbase[c] > len) c--;
            while (mad2_ph_dbase[d] > dist) d--;
            mad2_ph_put_code(&b, lc[257 + c], ll[257 + c]); mad2_ph_put_bits(&b, len - mad2_ph_lbase[c], mad2_ph_lext[c]);
            mad2_ph_put_code(&b, dc[d], dl[d]); mad2_ph_put_bits(&b, dist - mad2_ph_dbase[d], mad2_ph_dext[d]);
        }
        mad2_ph_put_code(&b, lc[256], ll[256]); end = i >= n;
    }
    free(tab); free(tok); if (!end) return 0;
    mad2_ph_put_bits(&b, 0, 7); mad2_ph_be(out + b.n, a2 << 16 | a1); return b.n + 4;
}
static int mad2_ph_chunk(FILE *f, const char *type, const u8 *p, size_t n) {
    u8 h[8]; mad2_ph_be(h, (u32)n); memcpy(h + 4, type, 4); u32 crc = mad2_ph_crc(mad2_ph_crc(0, h + 4, 4), p, n);
    int ok = fwrite(h, 1, 8, f) == 8 && fwrite(p, 1, n, f) == n; mad2_ph_be(h, crc); return ok && fwrite(h, 1, 4, f) == 4;
}
static int mad2_ph_write(const char *path, const Mad2Pic *p) {
    size_t row = (size_t)p->w * 3, n = (row + 1) * p->h, cap = n + n / 8 + (1u << 19); u8 *raw = malloc(n), *z = malloc(cap); int ok = 0; char tmp[1300];
    size_t zn = 0;
    if (raw && z) {
        for (u32 y = 0; y < p->h; y++) {
            u8 *o = raw + y * (row + 1); const u8 *s = p->rgb + y * row, *up = y ? s - row : NULL; *o++ = 4;
            for (size_t x = 0; x < row; x++) {
                int a = x > 2 ? s[x - 3] : 0, b = up ? up[x] : 0, c = up && x > 2 ? up[x - 3] : 0, q = a + b - c, pa = abs(q - a), pb = abs(q - b), pc = abs(q - c);
                o[x] = (u8)(s[x] - (pa <= pb && pa <= pc ? a : pb <= pc ? b : c));
            }
        }
        zn = mad2_ph_deflate(raw, n, z, cap);
    }
    snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *f = zn ? fopen(tmp, "wb") : NULL;
    if (f) {
        u8 ih[13] = { 0,0,0,0, 0,0,0,0, 8, 2, 0, 0, 0 }; mad2_ph_be(ih, p->w); mad2_ph_be(ih + 4, p->h);
        ok = fwrite("\x89PNG\r\n\x1a\n", 1, 8, f) == 8 && mad2_ph_chunk(f, "IHDR", ih, 13) && mad2_ph_chunk(f, "IDAT", z, zn) && mad2_ph_chunk(f, "IEND", z, 0);
        ok = fclose(f) == 0 && ok; ok = ok && rename(tmp, path) == 0; if (!ok) remove(tmp);
    }
    free(raw); free(z); return ok;
}
/* inflate; returns the bytes written (never more than cap), 0 on damaged input */
typedef struct { const u8 *p; size_t n, at; u32 bits; int nb, bad; } Mad2In;
static u32 mad2_ph_get(Mad2In *s, int n) {
    while (s->nb < n) { if (s->at >= s->n) { s->bad = 1; return 0; } s->bits |= (u32)s->p[s->at++] << s->nb; s->nb += 8; }
    u32 v = s->bits & ((1u << n) - 1u); s->bits >>= n; s->nb -= n; return v;
}
typedef struct { unsigned short cnt[16], sym[288]; } Mad2Huff;
static void mad2_ph_huff(Mad2Huff *h, const u8 *len, int n) {
    unsigned short off[16]; memset(h, 0, sizeof *h); for (int i = 0; i < n; i++) h->cnt[len[i]]++;
    h->cnt[0] = 0; off[1] = 0; for (int i = 1; i < 15; i++) off[i + 1] = off[i] + h->cnt[i];
    for (int i = 0; i < n; i++) if (len[i]) h->sym[off[len[i]]++] = (unsigned short)i;
}
static int mad2_ph_sym(Mad2In *s, const Mad2Huff *h) {
    int code = 0, first = 0, at = 0;
    for (int l = 1; l < 16; l++) { code |= (int)mad2_ph_get(s, 1); if (s->bad) return -1; int c = h->cnt[l]; if (code - c < first) return h->sym[at + code - first]; at += c; first = (first + c) << 1; code <<= 1; }
    s->bad = 1; return -1;
}
static size_t mad2_ph_inflate(const u8 *in, size_t n, u8 *out, size_t cap) {
    if (n < 6 || (in[0] & 15) != 8 || (in[1] & 32)) return 0;
    Mad2In s = { in + 2, n - 2, 0, 0, 0, 0 }; size_t o = 0; int last; Mad2Huff ll, dd;
    do {
        last = (int)mad2_ph_get(&s, 1); u32 type = mad2_ph_get(&s, 2); if (s.bad || type == 3) return 0;
        if (type == 0) {
            s.bits = 0; s.nb = 0; if (s.at + 4 > s.n) return 0;
            u32 len = s.p[s.at] | (u32)s.p[s.at + 1] << 8; s.at += 4; if (len > s.n - s.at || len > cap - o) return 0;
            memcpy(out + o, s.p + s.at, len); s.at += len; o += len; continue;
        }
        u8 len[320]; memset(len, 0, sizeof len);
        if (type == 1) { for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; mad2_ph_huff(&ll, len, 288); for (int i = 0; i < 30; i++) len[i] = 5; mad2_ph_huff(&dd, len, 30); }
        else {
            static const u8 ord[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
            int nl = (int)mad2_ph_get(&s, 5) + 257, nd = (int)mad2_ph_get(&s, 5) + 1, nc = (int)mad2_ph_get(&s, 4) + 4; if (s.bad || nl > 286 || nd > 30) return 0;
            for (int i = 0; i < nc; i++) len[ord[i]] = (u8)mad2_ph_get(&s, 3);
            mad2_ph_huff(&ll, len, 19); memset(len, 0, sizeof len);
            for (int i = 0; i < nl + nd;) {
                int c = mad2_ph_sym(&s, &ll); if (c < 0) return 0;
                if (c < 16) { len[i++] = (u8)c; continue; }
                if (c == 16 && !i) return 0;
                u8 v = c == 16 ? len[i - 1] : 0; int r = c == 16 ? 3 + (int)mad2_ph_get(&s, 2) : c == 17 ? 3 + (int)mad2_ph_get(&s, 3) : 11 + (int)mad2_ph_get(&s, 7);
                if (s.bad || i + r > nl + nd) return 0;
                while (r--) len[i++] = v;
            }
            mad2_ph_huff(&dd, len + nl, nd); mad2_ph_huff(&ll, len, nl);
        }
        for (;;) {
            int c = mad2_ph_sym(&s, &ll); if (c < 0) return 0;
            if (c < 256) { if (o >= cap) return 0; out[o++] = (u8)c; continue; }
            if (c == 256) break;
            c -= 257; if (c >= 29) return 0;
            size_t l = mad2_ph_lbase[c] + mad2_ph_get(&s, mad2_ph_lext[c]); int d = mad2_ph_sym(&s, &dd); if (d < 0 || d >= 30) return 0;
            size_t dist = mad2_ph_dbase[d] + mad2_ph_get(&s, mad2_ph_dext[d]); if (s.bad || dist > o || l > cap - o) return 0;
            for (; l; l--, o++) out[o] = out[o - dist];
        }
    } while (!last);
    return o;
}
/* read a picture and shrink it (whole pixels are averaged) to at most PH_KEEP wide and high */
static int mad2_ph_read(const char *path, Mad2Pic *out) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    u8 h[33], *z = NULL, *raw = NULL; size_t zn = 0; int ok = 0; u32 w = 0, ht = 0, ch = 0;
    if (fread(h, 1, 33, f) == 33 && !memcmp(h, "\x89PNG\r\n\x1a\n", 8) && !memcmp(h + 12, "IHDR", 4)) {
        w = mad2_ph_rbe(h + 16); ht = mad2_ph_rbe(h + 20); ch = h[25] == 2 ? 3 : h[25] == 6 ? 4 : 0;
        if (h[24] != 8 || h[28] || !w || !ht || w > PH_MAX || ht > PH_MAX) ch = 0;
    }
    if (ch) for (;;) {
        u8 c[8]; if (fread(c, 1, 8, f) != 8) break;
        u32 n = mad2_ph_rbe(c); if (n > 300u << 20 || !memcmp(c + 4, "IEND", 4)) break;
        if (memcmp(c + 4, "IDAT", 4)) { if (fseek(f, (long)n + 4, SEEK_CUR)) break; continue; }
        if (zn + n > 300u << 20) break;
        u8 *q = realloc(z, zn + n + 1); if (!q) break;
        z = q; if (fread(z + zn, 1, n, f) != n) break;
        zn += n; fseek(f, 4, SEEK_CUR);
    }
    fclose(f);
    size_t row = (size_t)w * ch, cap = (row + 1) * ht;
    if (zn && (raw = malloc(cap)) && mad2_ph_inflate(z, zn, raw, cap) == cap) {
        for (u32 y = 0; y < ht; y++) {
            u8 *o = raw + y * (row + 1), t = *o++; const u8 *up = y ? o - row - 1 : NULL;
            for (size_t x = 0; x < row; x++) {
                int a = x >= ch ? o[x - ch] : 0, b = up ? up[x] : 0, c = up && x >= ch ? up[x - ch] : 0, v = 0;
                if (t == 1) v = a; else if (t == 2) v = b; else if (t == 3) v = (a + b) >> 1;
                else if (t == 4) { int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c); v = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
                o[x] = (u8)(o[x] + v);
            }
        }
        u32 m = 1; while (w / m > PH_KEEP || ht / m > PH_KEEP) m++;
        u32 nw = w / m ? w / m : 1, nh = ht / m ? ht / m : 1; u8 *rgb = malloc((size_t)nw * nh * 3);
        if (rgb) {
            for (u32 y = 0; y < nh; y++) for (u32 x = 0; x < nw; x++) for (u32 k = 0; k < 3; k++) {
                u32 sum = 0, cnt = 0;
                for (u32 j = 0; j < m && y * m + j < ht; j++) for (u32 i = 0; i < m && x * m + i < w; i++) { sum += raw[(y * m + j) * (row + 1) + 1 + (size_t)(x * m + i) * ch + k]; cnt++; }
                rgb[((size_t)y * nw + x) * 3 + k] = (u8)(sum / cnt);
            }
            out->w = nw; out->h = nh; out->rgb = rgb; ok = 1;
        }
    }
    free(z); free(raw); return ok;
}

/* ---- the game thread, after its GetRenderTargetData(target, surface): bits = the locked surface, 4 bytes (B G R x) a pixel */
static int mad2_ph_on(void) { static int v = -1; if (v < 0) { const char *e = getenv("MAD2_PHOTOS"); v = !(e && *e == '0'); } return v; }
static int mad2_ph_frame(u8 *bits, s32 pitch, u32 w, u32 h, int put) {      /* put 0: may only read; returns 1 = call again to write */
    if (!w || !h || w > PH_MAX || h > PH_MAX || (u32)abs(pitch) < w * 4) return 0;
    if (!put) {      /* the credits take every frame: no photos, and the work below would halve the frame rate */
        static struct timespec was; static int run; struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
        run = (t.tv_sec - was.tv_sec) * 1000 + (t.tv_nsec - was.tv_nsec) / 1000000 < 100 ? run + 1 : 0; was = t; if (run > 30) return 0;
    }
    static int crop; int more = 0; pthread_mutex_lock(&mad2_ph_mu);
    if (mad2_ph_ready == 1 && mad2_ph_stored && rd32(mad2_ph_stored + 0x24) == 2u && mad2_ph_put.rgb && !put) more = 1, crop = 0;
    else if (put) {
        const Mad2Pic *p = crop ? &mad2_ph_last : &mad2_ph_put; u32 pw = p->w * 3 > p->h * 4 ? p->h * 4 / 3 : p->w, px = (p->w - pw) / 2;
        if (p->rgb) for (u32 y = 0; y < h; y++) { const u8 *s = p->rgb + (size_t)(y * (u64)p->h / h) * p->w * 3; u8 *o = bits + (s32)y * pitch;
            for (u32 x = 0; x < w; x++, o += 4) { const u8 *q = s + (size_t)(px + x * (u64)pw / w) * 3; o[0] = q[2]; o[1] = q[1]; o[2] = q[0]; o[3] = 255; } }
        if (!crop) mad2_ph_ready = 2; crop = 0;
    } else {
        Mad2Pic *p = &mad2_ph_last; u32 fw = w, fx; if (w * 3 > h * 4 && mad2_ph_stored /* else it is no photo: the game copies frames while it starts, too */) { w = h * 4 / 3; crop = more = 1; } fx = (fw - w) / 2;
        if (p->w != w || p->h != h || !p->rgb) { free(p->rgb); p->rgb = malloc((size_t)w * h * 3); p->w = w; p->h = h; }
        if (p->rgb) for (u32 y = 0; y < h; y++) { const u8 *s = bits + (s32)y * pitch + 4 * fx; u8 *o = p->rgb + (size_t)y * w * 3;
            for (u32 x = 0; x < w; x++, s += 4, o += 3) { o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; } }
    }
    pthread_mutex_unlock(&mad2_ph_mu); return more;
}

/* ---- the thread of native_cheatvars.h, every 100 ms */
static u32 mad2_cv_find(const char *nm, int maxval, u32 *strp_out);
static void mad2_ph_dir(char *out, size_t n) { char sd[1024]; mad2_save_dir(sd, sizeof sd); snprintf(out, n, "%s/photos", sd); }
static int mad2_ph_list(char names[PH_SLOTS][64]) {      /* the newest six, oldest first (the names sort by date) */
    char d[1100]; mad2_ph_dir(d, sizeof d); DIR *dir = opendir(d); if (!dir) return 0;
    int n = 0; struct dirent *e;
    while ((e = readdir(dir))) {
        size_t l = strlen(e->d_name); if (l < 11 || l > 63 || strncmp(e->d_name, "photo-", 6) || strcmp(e->d_name + l - 4, ".png")) continue;
        if (n == PH_SLOTS) { if (strcmp(e->d_name, names[0]) <= 0) continue; memmove(names[0], names[1], (PH_SLOTS - 1) * 64); n--; }
        int k = n; while (k && strcmp(names[k - 1], e->d_name) > 0) { memcpy(names[k], names[k - 1], 64); k--; }
        memcpy(names[k], e->d_name, l + 1); n++;
    }
    closedir(dir); return n;
}
static void mad2_ph_tick(unsigned long ms) {
    static struct { const char *nm; u32 o, s; } v[2] = { { "Photo_Stored" }, { "Photo_Kept" } };
    static char names[PH_SLOTS][64]; static int n = -1, at; static unsigned long next, since; static u32 gap = 2000;
    if (!mad2_ph_on()) return;
    for (int k = 0; k < 2; k++) if (v[k].o && rd32(v[k].o + 8) != v[k].s) v[k].o = 0;
    if (!v[0].o || !v[1].o) {
        if (ms < next) return;
        for (int k = 0; k < 2; k++) if (!v[k].o) { u32 sp = 0, o = mad2_cv_find(v[k].nm, 8, &sp); v[k].s = sp; v[k].o = o; }
        gap = v[0].o && v[1].o ? 2000 : gap < 30000 ? gap * 2 : 30000; next = ms + gap; mad2_ph_stored = v[0].o;
        if (!v[0].o || !v[1].o) return;
    }
    if (rd32(v[1].o + 0x24) == 1u) {      /* kept: into a file (its own copy, so that the game never waits for the disk) */
        wr32(v[1].o + 0x24, 0); Mad2Pic p = { 0, 0, NULL };
        pthread_mutex_lock(&mad2_ph_mu); p = mad2_ph_last; mad2_ph_last.rgb = NULL; pthread_mutex_unlock(&mad2_ph_mu);
        if (p.rgb) {
            char d[1100], f[1200], day[32]; time_t t = time(NULL); struct tm *tm = localtime(&t); struct stat sb; mad2_ph_dir(d, sizeof d); mkdir(d, 0755);
            strftime(day, sizeof day, "%Y%m%d-%H%M%S", tm); snprintf(f, sizeof f, "%s/photo-%s.png", d, day);
            for (int k = 2; k < 10 && !stat(f, &sb); k++) snprintf(f, sizeof f, "%s/photo-%s-%d.png", d, day, k);
            int ok = mad2_ph_write(f, &p); free(p.rgb); fprintf(stderr, "mad2-photos: %s %s (%ux%u)\n", ok ? "saved" : "could NOT save", f, p.w, p.h);
        }
    }
    if (n < 0) { n = mad2_ph_list(names); at = 0; if (n) fprintf(stderr, "mad2-photos: %d picture(s) for the album\n", n); }
    if (at >= n) return;
    u32 st = rd32(v[0].o + 0x24);
    if (st == 4u) { at = n; wr32(v[0].o + 0x24, 0); }                                /* the album is full */
    else if (st == 0u && !mad2_ph_ready) {
        char d[1100], f[1200]; mad2_ph_dir(d, sizeof d); snprintf(f, sizeof f, "%s/%s", d, names[at]);
        Mad2Pic p = { 0, 0, NULL }; if (!mad2_ph_read(f, &p)) { fprintf(stderr, "mad2-photos: cannot read %s\n", f); at++; return; }
        pthread_mutex_lock(&mad2_ph_mu); free(mad2_ph_put.rgb); mad2_ph_put = p; mad2_ph_ready = 1; pthread_mutex_unlock(&mad2_ph_mu); wr32(v[0].o + 0x24, 1);
    } else if (st == 2u) {
        if (!since) since = ms;
        if (mad2_ph_ready == 2 || ms - since > 3000) {
            if (mad2_ph_ready != 2) fprintf(stderr, "mad2-photos: the album did not take %s\n", names[at]);
            pthread_mutex_lock(&mad2_ph_mu); free(mad2_ph_put.rgb); mad2_ph_put.rgb = NULL; mad2_ph_ready = 0; pthread_mutex_unlock(&mad2_ph_mu);
            since = 0; at++; wr32(v[0].o + 0x24, 3);
            if (at == n) fprintf(stderr, "mad2-photos: album filled\n");
        }
    }
}
#endif
