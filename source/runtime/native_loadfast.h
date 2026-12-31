/* Fast reading of packed level archives: adapted from setLore's mad2patch (MIT, see licenses/mad2patch.txt).
 *
 * The original engine reads a packed level.bld one 32 KB block at a time and unpacks it one by one. For big blocking
 * reads of a plain .bld (an original game folder, or any level file not replaced by .bld.pieces), igArchive::addWork
 * (igCore 0x40d10) is intercepted here: a few threads read batches of up to 8 blocks in one go and unpack them into
 * the caller's buffer with mad2_pk_inflate (native_pool.h). Anything doubtful falls back to the engine's own code.
 * Installed games use .bld.pieces, whose pool reader in native_pool.h already unpacks ahead on several threads;
 * those files are left alone. */
#ifndef MAD2_NATIVE_LOADFAST_H
#define MAD2_NATIVE_LOADFAST_H
#include <pthread.h>
static FILE *fopen_ci(const char *path, const char *mode);

/* addWork of igCore is at 0x20040d10; the numeric address keeps its callers on the dispatcher (launcher/bind.go). */
enum { LF_PIECE = 0x8000, LF_PIECES = 8, LF_HANDS = 7, LF_RAW = LF_PIECE * (LF_PIECES + 1) };
#define LF_ADDWORK_ADDR 0x20040d10u
#define LF_ADDWORK_SYM "?addWork@igArchive@Core@Gap@@QAEXPAVigFileWorkItem@23@W4igBlockingType@23@@Z"
#define LF_FINDFILE_SYM "?findFile@igArchive@Core@Gap@@QBEPAVFile@123@I@Z"
#define LF_BLOCKPROPS_SYM "?getBlockProperties@igArchive@Core@Gap@@SAXPBV123@PBVFile@123@IAA_NAAI3@Z"

static struct { int init, on; u32 addwork, findfile, blockprops; } mad2_lf;

static void mad2_lf_init(void) {
    if (mad2_lf.init) return;
    mad2_lf.init = 1;
    const char *e = getenv("MAD2_FAST_LOAD");
    mad2_lf.on = !e || !*e || *e != '0';
    mad2_lf.addwork = mad2_oob_export("igCore.dll", LF_ADDWORK_SYM);
    if (!mad2_lf.addwork) mad2_lf.addwork = LF_ADDWORK_ADDR;
    mad2_lf.findfile = mad2_oob_export("igCore.dll", LF_FINDFILE_SYM);
    mad2_lf.blockprops = mad2_oob_export("igCore.dll", LF_BLOCKPROPS_SYM);
    if (!mad2_lf.addwork || !mad2_lf.findfile || !mad2_lf.blockprops) mad2_lf.on = 0;
    mad2_load_trace("fastload addWork=%08x findFile=%08x getBlockProperties=%08x %s",
                    mad2_lf.addwork, mad2_lf.findfile, mad2_lf.blockprops, mad2_lf.on ? "on" : "off");
}

static u32 mad2_lf_call_guest(u32 fn, u32 ecx, const u32 *args, int nargs, u32 parent_esp, u32 *out3) {
    XFn f = translation_of(fn);
    if (!f) return 0;
    u32 sp = (parent_esp - 0x1000u) & ~15u;
    XCtx t; memset(&t, 0, sizeof t);
    t.esp = sp; t.ecx = ecx; t.fcw = mad2_fcw_init(); t.mxcsr = 0x1f80;
    wr32(sp, 0xfffffff0u);
    for (int i = 0; i < nargs; i++) wr32(sp + 4u + 4u * (u32)i, args[i]);
    if (out3) { wr32(sp + 0x40u, 0); wr32(sp + 0x44u, 0); wr32(sp + 0x48u, 0); }
    int fi = guest_frame_push();
    struct mad2_guest_frame *fr = &g_guest_frames[fi];
    if (setjmp(fr->jb) == 0) f(&t);
    guest_frame_pop();
    if (out3) { out3[0] = rd32(sp + 0x40u); out3[1] = rd32(sp + 0x44u); out3[2] = rd32(sp + 0x48u); }
    return t.eax;
}

/* Resolve a guest path to a plain host file, like CreateFileA does for an installed copy. 0 when the file is not
 * there (a .bld.pieces install keeps its pool path). */
static int mad2_lf_resolve(const char *guest, char *host, size_t hn) {
    char buf[768], rel[512], full[1024];
    size_t n = strlen(guest);
    if (n >= sizeof buf) return 0;
    memcpy(buf, guest, n + 1);
    for (size_t i = 0; i < n; i++) if (buf[i] == '\\') buf[i] = '/';
    mad2_rd_apply(buf, sizeof buf);
    const char *src = buf;
#ifdef _WIN32
    if (src[0] && src[1] == ':' && !strncasecmp(src + 2, "/TFB/", 5)) src += 2;
#else
    if (src[0] && src[1] == ':') src += 2;
#endif
    const char *abs_path = src;
    while (*src == '/') src++;
    snprintf(rel, sizeof rel, "%s", src);
    { char *w = rel; for (char *r = rel; *r; r++) { if (*r == '/' && w > rel && w[-1] == '/') continue; *w++ = *r; } *w = 0; }
    if (!strncasecmp(rel, "TFB/bin/", 8)) memmove(rel, rel + 8, strlen(rel + 8) + 1);
    else if (!strncasecmp(rel, "TFB/", 4)) memmove(rel, rel + 4, strlen(rel + 4) + 1);
    const char *gd = getenv("MAD2_GAME_DIR"), *ov = getenv("MAD2_OVERRIDE_DIR");
    FILE *f = NULL;
#define LF_TRY(p) do { if (!f && (p) && *(p)) { f = fopen_ci((p), "rb"); if (f) { snprintf(host, hn, "%s", (p)); fclose(f); return 1; } } } while (0)
    if (ov && *ov) {
        const char *rel2 = rel; size_t glen = gd ? strlen(gd) : 0;
#ifdef _WIN32
        if (glen && !strncasecmp(abs_path, gd, glen)) {
#else
        if (glen && !strncmp(abs_path, gd, glen)) {
#endif
            const char *t = abs_path + glen; while (*t == '/') t++; rel2 = t;
        }
        snprintf(full, sizeof full, "%s/%s", ov, rel2); LF_TRY(full);
    }
#ifdef _WIN32
    if (abs_path[0] == '/' || abs_path[1] == ':') LF_TRY(abs_path);
#else
    if (abs_path[0] == '/') LF_TRY(abs_path);
#endif
    if (gd && *gd) { snprintf(full, sizeof full, "%s/%s", gd, rel); LF_TRY(full); }
    LF_TRY(rel);
    snprintf(full, sizeof full, "./%s", rel); LF_TRY(full);
#undef LF_TRY
    return 0;
}

struct lf_job {
    char path[1024];
    u32 file_base, whole, from, size, to;
    u32 first, last, nb;
    u8 *packed; u32 *where;
    volatile u32 next;
    volatile int bad, why;
};

static u32 mad2_lf_crc(const u8 *p, u32 n) {
    u32 c = 0xffffffffu;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; }
    return ~c;
}

static int mad2_lf_some(struct lf_job *j, FILE *f, u8 *raw, u8 *one, u32 at) {
    u32 n = 0, off[LF_PIECES], k = at - j->first;
    u8 packed[LF_PIECES];
    while (n < LF_PIECES && at + n <= j->last) {
        u32 q = k + n;
        if (n && (j->where[q] <= j->where[q - 1] || j->where[q] - j->where[k] > LF_PIECE * LF_PIECES)) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
        packed[n] = j->packed[q]; off[n] = j->where[q]; n++;
    }
    if (!n) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
    u32 want = off[n - 1] - off[0] + LF_PIECE;
    if (want > LF_RAW - 16) want = LF_RAW - 16;
    want = (want + 0x7ffu) & ~0x7ffu;
    if (want > LF_RAW) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
    if (fseek(f, (long)(j->file_base + off[0]), SEEK_SET)) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
    size_t got = fread(raw, 1, want, f);
    for (u32 i = 0; i < n; i++) {
        u32 start = (at + i) * LF_PIECE, full = j->whole - start < LF_PIECE ? j->whole - start : LF_PIECE;
        if (start >= j->whole || !full) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
        u32 a = start < j->from ? j->from - start : 0;
        u32 e = j->from + j->size - start < full ? j->from + j->size - start : full;
        if (a > e || e > full) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
        u32 pos = off[i] - off[0], len = full;
        u8 *in = raw + pos;
        if (packed[i]) {
            if (pos + 2 > got) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
            len = (u32)in[0] << 8 | in[1]; in += 2; pos += 2;
        }
        if (pos + len > got || (packed[i] && pos + len + 16 > LF_RAW)) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
        u8 *to = xrc_mem + j->to + (start + a - j->from);
        u8 *out = (a || e < full) ? one : to;
        if (packed[i]) {
            if (len < 6 || (in[0] & 15) != 8 || ((u32)in[0] * 256u + in[1]) % 31u || (in[1] & 32)) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
            if (!mad2_pk_inflate(in + 2, len - 2, out, full)) { __atomic_store_n(&j->why, __LINE__, __ATOMIC_RELAXED); return 0; }
        } else out = in;
        if (out != to) memcpy(to, out + a, e - a);
    }
    return 1;
}

struct lf_worker { struct lf_job *j; };

static void mad2_lf_run(struct lf_worker *w) {
    struct lf_job *j = w->j;
    FILE *f = fopen_ci(j->path, "rb");
    if (!f) { __atomic_store_n(&j->why, 1001, __ATOMIC_RELAXED); __atomic_store_n(&j->bad, 1, __ATOMIC_RELAXED); return; }
    setvbuf(f, NULL, _IONBF, 0);
    u8 *raw = malloc(LF_RAW), *one = malloc(LF_PIECE);
    if (!raw || !one) { free(raw); free(one); fclose(f); __atomic_store_n(&j->why, 1002, __ATOMIC_RELAXED); __atomic_store_n(&j->bad, 1, __ATOMIC_RELAXED); return; }
    for (;;) {
        if (__atomic_load_n(&j->bad, __ATOMIC_RELAXED)) break;
        u32 idx = __atomic_fetch_add(&j->next, 1, __ATOMIC_RELAXED);
        u32 at = j->first + idx * LF_PIECES;
        if (at > j->last) break;
        if (!mad2_lf_some(j, f, raw, one, at)) { __atomic_store_n(&j->bad, 1, __ATOMIC_RELAXED); break; }
    }
    free(raw); free(one); fclose(f);
}

static void *mad2_lf_thread(void *a) { mad2_lf_run((struct lf_worker *)a); return NULL; }

static int mad2_lf_big(XCtx *c, u32 archive, u32 item) {
    u32 fileptr = rd32(item + 8), fileid = fileptr && fileptr < 0xfe000000u ? rd32(fileptr + 0xc) : 0;
    u32 ap = rd32(archive + 0xc);
    u32 from = rd32(item + 0x10), size = rd32(item + 0x18), to = rd32(item + 0xc);
    if (!fileid || !ap || ap >= 0xfe000000u || !rd32(ap + 8) || rd32(ap + 8) >= 0xfe000000u || !to || to >= 0xfe000000u || rd32(item + 0x14) || !size || (u64)from + size > 0xffffffffu) return 0;
    u32 args[6], out[3];
    args[0] = fileid;
    u32 file = mad2_lf_call_guest(mad2_lf.findfile, archive, args, 1, c->esp, NULL);
    if (!file || file >= 0xfe000000u || rd32(file + 8) == 0xffffffffu) return 0;
    u32 whole = rd32(file + 4), file_base = rd32(file);
    if (!whole || (u64)from + size > whole) return 0;
    char host[1024];
    if (!mad2_lf_resolve(gstr(rd32(ap + 8)), host, sizeof host)) return 0;   /* .bld.pieces: the pool reader handles it */
    u32 first = from / LF_PIECE, last = (from + size - 1) / LF_PIECE, nb = last - first + 1;
    if (nb > (1u << 20)) return 0;
    { const char *bn = strrchr(host, '/'); bn = bn ? bn + 1 : host;
      mad2_load_trace("fastread begin %s from=%u size=%u %u blocks -> %08x", bn, from, size, nb, to); }
    u8 *packed = malloc(nb);
    u32 *where = malloc((size_t)nb * sizeof *where);
    if (!packed || !where) { free(packed); free(where); return 0; }
    for (u32 k = 0; k < nb; k++) {
        /* getBlockProperties(this, file, block, &packed, &where, &size): cdecl, 6 args */
        u32 sp_out = (c->esp - 0x1000u) & ~15u;
        if (sp_out < 0x10000u) { free(packed); free(where); return 0; }
        u32 call_args[6] = { archive, file, first + k, sp_out + 0x40u, sp_out + 0x44u, sp_out + 0x48u };
        (void)mad2_lf_call_guest(mad2_lf.blockprops, 0, call_args, 6, c->esp, out);
        packed[k] = (u8)(out[0] & 0xff);
        where[k] = out[1];
    }
    struct lf_job j;
    memset(&j, 0, sizeof j);
    snprintf(j.path, sizeof j.path, "%s", host);
    j.file_base = file_base; j.whole = whole; j.from = from; j.size = size; j.to = to;
    j.first = first; j.last = last; j.nb = nb; j.packed = packed; j.where = where;
    int ncpu = 1;
#ifdef _WIN32
    SYSTEM_INFO si; GetSystemInfo(&si); ncpu = (int)si.dwNumberOfProcessors;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN); if (n > 0) ncpu = (int)n;
#endif
    int nthreads = ncpu - 2; if (nthreads < 1) nthreads = ncpu > 1; if (nthreads > LF_HANDS) nthreads = LF_HANDS;
    pthread_t th[LF_HANDS]; struct lf_worker ws[LF_HANDS]; int nth = 0;
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < nthreads; i++) {
        ws[i].j = &j;
        if (pthread_create(&th[i], NULL, mad2_lf_thread, &ws[i]) != 0) break;
        nth++;
    }
    struct lf_worker mainw = { &j };
    mad2_lf_run(&mainw);
    for (int i = 0; i < nth; i++) pthread_join(th[i], NULL);
    int ok = !__atomic_load_n(&j.bad, __ATOMIC_RELAXED);
    free(packed); free(where);
    if (ok) {
        wr32(item + 0x1c, size);
        __sync_synchronize();
        *(volatile u8 *)(xrc_mem + item + 0x23) = 2;
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        u32 crc = mad2_pace.trace > 0 ? mad2_lf_crc(xrc_mem + to, size) : 0;
        mad2_load_trace("fastread %s from=%u size=%u crc=%08x %u blocks, %d threads, %.1f ms", strrchr(host, '/') ? strrchr(host, '/') + 1 : host, from, size, crc, nb, nth + 1, ms);
    } else mad2_load_trace("fastread fallback %s why=%d", strrchr(host, '/') ? strrchr(host, '/') + 1 : host, __atomic_load_n(&j.why, __ATOMIC_RELAXED));
    return ok;
}

static int mad2_lf_hook(XCtx *c) {
    if (!mad2_lf.on) return 0;
    if (!c || c->esp <= 0x10000u) return 0;
    u32 archive = c->ecx, item = rd32(c->esp + 4), wait = rd32(c->esp + 8);
    if (!archive || archive >= 0xfe000000u || !item || item >= 0xfe000000u) return 0;
    if (wait != 1 || rd8(item + 0x20) != 3) return 0;
    u32 size = rd32(item + 0x18);
    if (size <= 2u * LF_PIECE) return 0;
    if (getenv("MAD2_MAD1LEVEL") || getenv("MAD2_MAD1SHUFFLE") || getenv("MAD2_MAD1RAVE") || getenv("MAD2_MAD1GOLF")) return 0;
    int ok = mad2_lf_big(c, archive, item);
    if (!ok) return 0;
    c->eip = rd32(c->esp);
    c->esp += 4u + 8u;
    c->eax = 0;
    return 1;
}
int mad2_lf_guest_hook(XCtx *c) { return mad2_lf_hook(c); }
#endif
