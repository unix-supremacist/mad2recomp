/* Level files of an install made by the launcher: "<Level>.bld.pieces" instead of "<Level>.bld". The game sees the .bld (uncompressed layout); its
 * bytes come from the pool file next to it, in which a piece that several levels contain is stored once. Written by launcher/pool.go.
 *
 * pieces file (little endian): "MAD2PCS1", u32 crc32 and u32 size of the .bld, u32 rows, u32 pool length needed, char pool_name[32], then the rows:
 *   u32 offset of the piece's record in the pool (0: zeros), u16 unpacked length - 1, u16 packed length - 1
 * pool file: "MAD2POOL", 8 bytes 0, then records: 16 bytes hash, u32 packed length, u32 unpacked length, data (raw deflate; stored when both lengths are equal)
 * The engine reads a .bld once from front to back in 32 KiB steps: a few threads unpack the next pieces ahead of it (about 170 MB/s each).
 *
 * The same for streamed files: "<Level>.arc.pieces" and, for what does not get smaller (voices, movies), "<Level>.arc.data". Such a list has the magic
 * "MAD2PCS2" and behind pool_name: char data_name[64], u32 length of the data file, u32 0. A row whose offset has the top bit set is
 * in the data file at the other 31 bits, as it is (both lengths equal). The engine opens an .arc once for each thing it streams and reads
 * anywhere in it: these have no threads, one table for all handles, and unpack only the piece that is read. Written by launcher/iga/arc.go. */
#include <pthread.h>
#define PK_MAX 65536u
#define PK_AHEAD 64u
#define PK_THREADS 5
#define PK_DATA 0x80000000u
static FILE *fopen_ci(const char *path, const char *mode);
typedef struct { u32 off; unsigned short un, pn; } Mad2PkRow;
typedef struct { u32 i; int state; u8 out[PK_MAX], in[PK_MAX + 32]; } Mad2PkSlot;      /* state: 0 empty, 1 being unpacked, 2 there, 3 damaged */
typedef struct {
    FILE *pool; Mad2PkRow *row; u32 *at, n, size, pos, crc;
    pthread_mutex_t io, m; pthread_cond_t ready, room; pthread_t th[PK_THREADS]; int nth, quit;
    u32 want, next;      /* the piece the game is at; the next one to unpack. Piece i goes into slot i % PK_AHEAD, never PK_AHEAD or more in front of want */
    Mad2PkSlot *slot;
    struct Mad2PkArc *arc; FILE *data; u32 cur, dpos; u8 *out;      /* an .arc: its table, the data file, the piece that is unpacked in out (n: none) */
} Mad2Pk;
typedef struct Mad2PkArc { struct Mad2PkArc *next; char *path, *pool, *data; Mad2PkRow *row; u32 *at, n, size, crc; } Mad2PkArc;      /* never freed: the tables of all archives together are about 1 MB */

/* ---- inflate, raw deflate data, for speed: 8 bytes of input at a time, tables of 11 (letters) and 9 (distances) bits ---- */
typedef struct { unsigned short fast[2048], cnt[16], sym[288]; int bits; } Mad2PkH;      /* fast: symbol << 4 | length, 0 = longer code */
static int mad2_pk_huff(Mad2PkH *h, const u8 *len, int n, int bits) {
    unsigned short off[17]; u32 code = 0, next[17]; int left = 1;
    memset(h->cnt, 0, sizeof h->cnt); for (int i = 0; i < n; i++) h->cnt[len[i]]++;
    h->cnt[0] = 0; off[1] = 0;
    for (int l = 1; l < 16; l++) { left = left * 2 - h->cnt[l]; if (left < 0) return 0; off[l + 1] = (unsigned short)(off[l] + h->cnt[l]); code = (code + h->cnt[l - 1]) << 1; next[l] = code; }
    h->bits = bits; memset(h->fast, 0, sizeof(unsigned short) << bits);
    for (int i = 0; i < n; i++) if (len[i]) {
        int l = len[i]; h->sym[off[l]++] = (unsigned short)i; u32 c = next[l]++;
        if (l > bits) continue;
        u32 r = 0; for (int k = 0; k < l; k++) r |= (c >> k & 1u) << (l - 1 - k);
        for (; r < 1u << bits; r += 1u << l) h->fast[r] = (unsigned short)(i << 4 | l);
    }
    return 1;
}
typedef struct { const u8 *p, *end; unsigned long long b; int nb; } Mad2PkIn;      /* 8 bytes behind end can be read; what is taken from there is found out at the end */
static inline void mad2_pk_fill(Mad2PkIn *s) { unsigned long long v; if (s->p > s->end + 8) return; memcpy(&v, s->p, 8); s->b |= v << s->nb; s->p += (63 - s->nb) >> 3; s->nb |= 56; }
static inline u32 mad2_pk_get(Mad2PkIn *s, int n) { u32 v = (u32)(s->b & ((1ull << n) - 1)); s->b >>= n; s->nb -= n; return v; }
static inline int mad2_pk_sym(Mad2PkIn *s, const Mad2PkH *h) {
    u32 e = h->fast[s->b & ((1u << h->bits) - 1)]; if (e) { s->b >>= e & 15; s->nb -= (int)(e & 15); return (int)(e >> 4); }
    int code = 0, first = 0, at = 0;
    for (int l = 1; l < 16; l++) {
        code |= (int)(s->b >> (l - 1) & 1); int c = h->cnt[l];
        if (code - c < first) { s->b >>= l; s->nb -= l; return h->sym[at + code - first]; }
        at += c; first = (first + c) << 1; code <<= 1;
    }
    return -1;
}
/* 1 when the n bytes at in unpack to exactly want bytes. 16 bytes behind in + n must be readable */
static int mad2_pk_inflate(const u8 *in, u32 n, u8 *out, u32 want) {
    static const unsigned short lb[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 }, db[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const u8 le[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 }, de[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 }, ord[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    Mad2PkIn s = { in, in + n, 0, 0 }; u8 *o = out, *oe = out + want; Mad2PkH ll, dd; int last;
    do {
        mad2_pk_fill(&s); if (s.p - (s.nb >> 3) > s.end) return 0;
        last = (int)mad2_pk_get(&s, 1); u32 type = mad2_pk_get(&s, 2);
        if (type == 3) return 0;
        if (type == 0) {
            mad2_pk_get(&s, s.nb & 7); s.p -= s.nb >> 3; s.b = 0; s.nb = 0;
            if (s.p + 4 > s.end) return 0;
            u32 len = s.p[0] | (u32)s.p[1] << 8; s.p += 4;
            if (len > (u32)(s.end - s.p) || len > (u32)(oe - o)) return 0;
            memcpy(o, s.p, len); o += len; s.p += len; continue;
        }
        u8 len[320]; memset(len, 0, sizeof len);
        if (type == 1) { for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; mad2_pk_huff(&ll, len, 288, 11); memset(len, 5, 30); mad2_pk_huff(&dd, len, 30, 9); }
        else {
            int nl = (int)mad2_pk_get(&s, 5) + 257, nd = (int)mad2_pk_get(&s, 5) + 1, nc = (int)mad2_pk_get(&s, 4) + 4; if (nl > 286 || nd > 30) return 0;
            for (int i = 0; i < nc; i++) { mad2_pk_fill(&s); len[ord[i]] = (u8)mad2_pk_get(&s, 3); }
            if (!mad2_pk_huff(&ll, len, 19, 7)) return 0;
            memset(len, 0, sizeof len);
            for (int i = 0; i < nl + nd;) {
                mad2_pk_fill(&s); if (s.p - (s.nb >> 3) > s.end) return 0;
                int c = mad2_pk_sym(&s, &ll); if (c < 0) return 0;
                if (c < 16) { len[i++] = (u8)c; continue; }
                if (c == 16 && !i) return 0;
                u8 v = c == 16 ? len[i - 1] : 0; int r = c == 16 ? 3 + (int)mad2_pk_get(&s, 2) : c == 17 ? 3 + (int)mad2_pk_get(&s, 3) : 11 + (int)mad2_pk_get(&s, 7);
                if (i + r > nl + nd) return 0;
                while (r--) len[i++] = v;
            }
            if (!mad2_pk_huff(&dd, len + nl, nd, 9) || !mad2_pk_huff(&ll, len, nl, 11)) return 0;
        }
        for (;;) {      /* one fill (56 bits) is enough for a length and a distance: 15 + 5 + 15 + 13 */
            mad2_pk_fill(&s);
            int c = mad2_pk_sym(&s, &ll);
            if (c < 256) {
                if (c < 0 || o >= oe) return 0;
                *o++ = (u8)c;
                c = mad2_pk_sym(&s, &ll); if (c < 256) { if (c < 0 || o >= oe) return 0; *o++ = (u8)c; continue; }
                mad2_pk_fill(&s);
            }
            if (c == 256) break;
            c -= 257; if (c >= 29) return 0;
            u32 l = lb[c] + mad2_pk_get(&s, le[c]); int d = mad2_pk_sym(&s, &dd); if (d < 0 || d >= 30) return 0;
            u32 dist = db[d] + mad2_pk_get(&s, de[d]); if (dist > (u32)(o - out) || l > (u32)(oe - o)) return 0;
            const u8 *f = o - dist;
            if (dist >= 8 && (u32)(oe - o) >= l + 8) { u8 *t = o; o += l; do { memcpy(t, f, 8); t += 8; f += 8; } while (t < o); }
            else { while (l--) *o++ = *f++; }
        }
        if (s.p - (s.nb >> 3) > s.end) return 0;
    } while (!last);
    return o == oe;
}

static int mad2_pk_can(const Mad2Pk *k) { return k->next < k->n && k->next < k->want + PK_AHEAD && k->slot[k->next % PK_AHEAD].state != 1; }
/* unpack one piece ahead; wait: for something to do. 0: nothing to do, or the file is being closed */
static int mad2_pk_step(Mad2Pk *k, int wait) {
    pthread_mutex_lock(&k->io); pthread_mutex_lock(&k->m);      /* io is held until the piece is read: the pool is read in the order of the pieces */
    while (wait && !k->quit && !mad2_pk_can(k)) pthread_cond_wait(&k->room, &k->m);
    if (k->quit || !mad2_pk_can(k)) { pthread_mutex_unlock(&k->m); pthread_mutex_unlock(&k->io); return 0; }
    u32 i = k->next++; Mad2PkSlot *s = &k->slot[i % PK_AHEAD]; const Mad2PkRow *r = &k->row[i]; u32 un = r->un + 1u, pn = r->pn + 1u; int ok = 1; s->i = i; s->state = 1;
    pthread_mutex_unlock(&k->m);
    if (r->off) {
        u8 h[24]; u32 q[2];
        ok = !fseek(k->pool, (long)r->off, SEEK_SET) && fread(h, 1, 24, k->pool) == 24 && (memcpy(q, h + 16, 8), q[0] == pn && q[1] == un) && fread(pn == un ? s->out : s->in, 1, pn, k->pool) == pn;
    }
    pthread_mutex_unlock(&k->io);
    if (!r->off) memset(s->out, 0, un);
    else if (ok && pn != un) { memset(s->in + pn, 0, 32); ok = mad2_pk_inflate(s->in, pn, s->out, un); }
    pthread_mutex_lock(&k->m); s->state = ok ? 2 : 3; pthread_cond_broadcast(&k->ready); pthread_cond_broadcast(&k->room); pthread_mutex_unlock(&k->m);
    return 1;
}
static void *mad2_pk_run(void *a) { while (mad2_pk_step(a, 1)) {} return NULL; }
static void mad2_pk_close(Mad2Pk *k) {
    if (!k) return;
    pthread_mutex_lock(&k->m); k->quit = 1; pthread_cond_broadcast(&k->room); pthread_mutex_unlock(&k->m);
    for (int i = 0; i < k->nth; i++) pthread_join(k->th[i], NULL);
    pthread_mutex_destroy(&k->io); pthread_mutex_destroy(&k->m); pthread_cond_destroy(&k->ready); pthread_cond_destroy(&k->room);
    if (k->pool) fclose(k->pool);
    if (k->data) fclose(k->data);
    if (!k->arc) { free(k->row); free(k->at); }
    free(k->slot); free(k->out); free(k);
}
static Mad2PkArc *mad2_pk_arcs; static pthread_mutex_t mad2_pk_arcs_m = PTHREAD_MUTEX_INITIALIZER;
static Mad2Pk *mad2_pk_arc(const char *path) {      /* another handle of an .arc whose table is there */
    Mad2PkArc *a; Mad2Pk *k = NULL;
    pthread_mutex_lock(&mad2_pk_arcs_m); for (a = mad2_pk_arcs; a && strcmp(a->path, path); a = a->next) {} pthread_mutex_unlock(&mad2_pk_arcs_m);
    if (!a || !(k = calloc(1, sizeof *k))) return NULL;
    pthread_mutex_init(&k->io, NULL); pthread_mutex_init(&k->m, NULL); pthread_cond_init(&k->ready, NULL); pthread_cond_init(&k->room, NULL);
    k->arc = a; k->row = a->row; k->at = a->at; k->n = k->cur = a->n; k->size = a->size; k->crc = a->crc;
    return k;
}
/* the piece at i of an .arc into k->out */
static int mad2_pk_arc_piece(Mad2Pk *k, u32 i) {
    const Mad2PkRow *r = &k->row[i]; u32 un = r->un + 1u, pn = r->pn + 1u, q[2]; u8 h[24];
    if (k->cur == i) return 1;
    if (!k->out && !(k->out = malloc(2 * PK_MAX + 32))) return 0;
    if (!k->pool && !(k->pool = fopen_ci(k->arc->pool, "rb"))) return 0;
    k->cur = k->n; u8 *in = k->out + PK_MAX;
    if (fseek(k->pool, (long)r->off, SEEK_SET) || fread(h, 1, 24, k->pool) != 24 || (memcpy(q, h + 16, 8), q[0] != pn || q[1] != un) || fread(pn == un ? k->out : in, 1, pn, k->pool) != pn) return 0;
    if (pn != un) { memset(in + pn, 0, 32); if (!mad2_pk_inflate(in, pn, k->out, un)) return 0; }
    k->cur = i; return 1;
}
static u32 mad2_pk_arc_read(Mad2Pk *k, u8 *dst, u32 want) {
    u32 done = 0, i = k->want;
    while (done < want && k->pos < k->size) {
        if (k->pos < k->at[i] || k->pos >= k->at[i + 1]) {
            if (k->pos == k->at[i + 1]) i++;
            else { u32 lo = 0, hi = k->n; while (hi - lo > 1) { u32 m = lo + (hi - lo) / 2; if (k->at[m] <= k->pos) lo = m; else hi = m; } i = lo; }
        }
        const Mad2PkRow *r = &k->row[i]; u32 o = k->pos - k->at[i], m = k->at[i + 1] - k->pos, left = want - done; int ok = 1;
        if (!r->off) { if (m > left) m = left; memset(dst + done, 0, m); }
        else if (r->off & PK_DATA) {      /* with the rows behind it that go on in the data file */
            u32 at = (r->off & ~PK_DATA) + o;
            for (u32 j = i + 1; m < left && j < k->n && k->row[j].off == PK_DATA + at + m; j++) m += k->row[j].un + 1u;
            if (m > left) m = left;
            if (!k->data && (k->data = fopen_ci(k->arc->data, "rb"))) { setvbuf(k->data, NULL, _IONBF, 0); k->dpos = 0; }
            ok = k->data && (k->dpos == at || !fseek(k->data, (long)at, SEEK_SET)) && fread(dst + done, 1, m, k->data) == m; k->dpos = ok ? at + m : ~0u;
        }
        else { if (m > left) m = left; ok = mad2_pk_arc_piece(k, i); if (ok) memcpy(dst + done, k->out + o, m); }
        if (!ok) { static int nb; if (nb++ < 5) fprintf(stderr, "mad2-pool: %s: piece %u cannot be read (Install in the launcher repairs it)\n", k->arc->path, i); break; }
        done += m; k->pos += m; k->want = i;
    }
    return done;
}
/* f: a pieces file, path: its name (the pool is in the same folder). NULL when it is damaged or the pool does not fit it */
static Mad2Pk *mad2_pk_open(FILE *f, const char *path) {
    u8 h[128]; Mad2Pk *k = mad2_pk_arc(path); char pp[1100], dp[1100]; const char *why = "damaged"; u32 v[4], dn = 0; unsigned long long sum = 0; const char *s, *b; FILE *d; int arc;
    if (k) return k;
    if (fread(h, 1, 56, f) != 56 || memcmp(h, "MAD2PCS", 7) || (h[7] != '1' && h[7] != '2') || h[55]) goto bad;
    if ((arc = h[7] == '2')) { if (fread(h + 56, 1, 72, f) != 72 || h[119]) goto bad; memcpy(&dn, h + 120, 4); }
    memcpy(v, h + 8, 16);
    if (v[2] > 1u << 24 || !(k = calloc(1, sizeof *k))) goto bad;
    pthread_mutex_init(&k->io, NULL); pthread_mutex_init(&k->m, NULL); pthread_cond_init(&k->ready, NULL); pthread_cond_init(&k->room, NULL);
    k->crc = v[0]; k->size = v[1]; k->n = v[2];
    if (!(k->row = malloc((size_t)k->n * sizeof *k->row + 1)) || !(k->at = malloc(((size_t)k->n + 1) * 4)) || fread(k->row, sizeof *k->row, k->n, f) != k->n) goto bad;
    for (u32 i = 0; i < k->n; i++) { k->at[i] = (u32)sum; sum += k->row[i].un + 1u; }
    k->at[k->n] = (u32)sum; if (sum != k->size) goto bad;
    s = strrchr(path, '/'); b = strrchr(path, '\\'); if (b && (!s || b > s)) s = b;
    if (strpbrk((char *)h + 24, "/\\:") || (arc && strpbrk((char *)h + 56, "/\\:"))) goto bad;
    snprintf(pp, sizeof pp, "%.*s%s", s ? (int)(s - path + 1) : 0, path, (char *)h + 24);
    why = "its pool file is missing or too short";
    if (!(k->pool = fopen_ci(pp, "rb")) || fseek(k->pool, 0, SEEK_END) || (u32)ftell(k->pool) < v[3]) goto bad;
    for (u32 i = 0; i < k->n; i++) if (k->row[i].off & PK_DATA && (!arc || k->row[i].un != k->row[i].pn || (k->row[i].off & ~PK_DATA) + k->row[i].un >= dn)) { why = "damaged"; goto bad; }
    if (arc) {
        why = "its data file is missing or too short"; snprintf(dp, sizeof dp, "%.*s%s", s ? (int)(s - path + 1) : 0, path, (char *)h + 56);
        if (dn) { if (!(d = fopen_ci(dp, "rb"))) goto bad; int ok = !fseek(d, 0, SEEK_END) && (u32)ftell(d) >= dn; fclose(d); if (!ok) goto bad; }
        Mad2PkArc *a = calloc(1, sizeof *a); if (!a || !(a->path = strdup(path)) || !(a->pool = strdup(pp)) || !(a->data = strdup(dp))) goto bad;
        a->row = k->row; a->at = k->at; a->n = k->n; a->size = k->size; a->crc = k->crc; k->row = NULL; k->at = NULL; mad2_pk_close(k);
        pthread_mutex_lock(&mad2_pk_arcs_m); a->next = mad2_pk_arcs; mad2_pk_arcs = a; pthread_mutex_unlock(&mad2_pk_arcs_m);
        return mad2_pk_arc(path);
    }
    if (!(k->slot = calloc(PK_AHEAD, sizeof *k->slot))) goto bad;
    { const char *e = getenv("MAD2_POOL_THREADS"); int n = e ? atoi(e) : PK_THREADS; while (k->nth < n && k->nth < PK_THREADS && !pthread_create(&k->th[k->nth], NULL, mad2_pk_run, k)) k->nth++; }
    return k;
bad: fprintf(stderr, "mad2-pool: %s: %s (Install in the launcher repairs it)\n", path, why); mad2_pk_close(k); return NULL;
}
static u32 mad2_pk_read(Mad2Pk *k, u8 *dst, u32 want) {
    if (k->arc) return mad2_pk_arc_read(k, dst, want);
    u32 done = 0;
    while (done < want && k->pos < k->size) {
        u32 i = k->want; Mad2PkSlot *s; int st;
        if (k->pos < k->at[i] || k->pos >= k->at[i + 1]) {
            if (k->pos == k->at[i + 1]) i++;
            else { u32 lo = 0, hi = k->n; while (hi - lo > 1) { u32 m = lo + (hi - lo) / 2; if (k->at[m] <= k->pos) lo = m; else hi = m; } i = lo; }
        }
        s = &k->slot[i % PK_AHEAD];
        pthread_mutex_lock(&k->m);
        if (i != k->want) { k->want = i; pthread_cond_broadcast(&k->room); }
        for (;;) {
            if (s->i == i && s->state > 1) { if (k->next <= i) k->next = i + 1; break; }      /* (there from before a jump: nobody may unpack it again now) */
            if (!(s->i == i && s->state == 1) && k->next != i) { k->next = i; pthread_cond_broadcast(&k->room); }      /* a jump */
            if (k->nth) pthread_cond_wait(&k->ready, &k->m);
            else { pthread_mutex_unlock(&k->m); mad2_pk_step(k, 0); pthread_mutex_lock(&k->m); }
        }
        st = s->state; pthread_mutex_unlock(&k->m);
        if (st == 3) { static int nb; if (nb++ < 5) fprintf(stderr, "mad2-pool: piece %u at %u cannot be read (Install in the launcher repairs it)\n", i, k->row[i].off); break; }
        u32 o = k->pos - k->at[i], m = k->at[i + 1] - k->pos; if (m > want - done) m = want - done;
        memcpy(dst + done, s->out + o, m); done += m; k->pos += m;
    }
    return done;
}
