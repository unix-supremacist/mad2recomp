/* The D3D9 calls of a 64-bit build. The game knows a D3D object by a guest address, DXVK by a 64-bit pointer: every object DXVK hands out gets a small
 * guest object (one per host object, so the game can compare them) whose method table holds numbers that say interface and method. All calls,
 * the game's and the runtime's own, end in mad2_native_invoke, which turns the arguments into host ones by the method's signature below.
 * What Lock returns must be guest memory: a copy, written back on Unlock. */
#ifndef MAD2_NATIVE_D3D9_64_H
#define MAD2_NATIVE_D3D9_64_H
#define MAD2_HOSTCALL
static void *mad2_native_sdlwin; static u32 mad2_native_window;
#ifdef _WIN32      /* what Direct3D is given: the window's own handle, not SDL's */
static void *mad2_native_wnd;
#else
#define mad2_native_wnd mad2_native_sdlwin
#endif
static int mad2_native_upload_geometry(u32 fmt, u32 sw, u32 sh, u32 *row_bytes, u32 *rows, u32 *pixel_bpp);
static void guest_size_class(u32 n, u32 *cap, u32 *idx);

/* . number  p data  o object  O new object (kind: d3d9_abi_generated.h)  X new object, kind to be found out  w window  0 no pointer
 * P present parameters  C creation parameters  I adapter identifier  D device context  L lock  U unlock  Z Clear  F a float */
static const char *const d9_sig[MAD2_D3D_NIFACES][119] = {
    { "pX", "", "", "p", "", "..I", "..", "...p", ".p", ".....", "......", ".....p", ".....", "....", "..p", ".", "..w.PO" },
    { "pX", "", "", "", "", "", "O", "p", ".p", "C", "..o", "...", ".", "PO", ".O", "", "P", "ppwp", "...O", ".p", ".", "..p", ".p", "......O0", ".......O0", ".....O0",
      "....O0", "....O0", "......O0", "......O0", "opop", "oo", "oo", ".o", "opop.", "op.", "....O0", ".o", ".O", "o", "O", "", "", "Z", ".p", ".p", ".p", "p", "p", "p", "p",
      ".p", ".p", "..", ".p", ".p", ".p", "..", ".p", ".O", "", "O", "p", "p", ".X", ".o", "..p", "...", "..p", "...", "p", ".p", ".p", ".", "p", "p", "p", ".", "", "F", "",
      "...", "......", "..p.", "....p.p.", "...oo.", "pO", "o", "O", ".", "p", "pO", "o", "O", ".p.", ".p.", ".p.", ".p.", ".p.", ".p.", ".o..", ".Opp", "..", ".p", "o", "O",
      "pO", "o", "O", ".p.", ".p.", ".p.", ".p.", ".p.", ".p.", ".pp", ".pp", ".", ".O" },
#define D9_RES "pX", "", "", "O", "pp..", "ppp", "p", ".", "", "", ""
    { D9_RES, "pX", "p", "L", "U", "D", "." },
    { D9_RES, ".", "", "", ".", "", "", ".p", ".O", "L", "U", "p" },
    { D9_RES, "L", "U", "p" }, { D9_RES, "L", "U", "p" },
    { "pX", "", "", "ppwp.", "o", "..O", "p", "p", "O", "P" },
    { D9_RES, ".", "", "", ".", "", "", ".p", ".O", "L", "U", "p" },
    { D9_RES, ".", "", "", ".", "", "", ".p", "..O", "L", "U", ".p" },
    { "pX", "", "", "O", "pp..", "ppp", "p", "pX", "p", "L", "U" },
    { "pX", "", "", "O", "pp" }, { "pX", "", "", "O", "pp" }, { "pX", "", "", "O", "pp" }, { "pX", "", "", "O", "", "" }, { "pX", "", "", "O", "", "", ".", "p.." },
};
#define D9_VT      MAD2_AREA64                    /* method tables, 1 KB each */
#define D9_FN      (MAD2_AREA64 + 0x8000u)        /* "functions": kind << 10 | slot << 2 */
#define D9_OBJ     (MAD2_AREA64 + 0x100000u)      /* objects, 16 bytes each */
#define D9_NOBJ    131072u
#define D9_COPY    (MAD2_AREA64 + 0x1000000u)     /* copies of locked memory */
#define D9_COPY_END (MAD2_AREA64 + MAD2_AREA64_SIZE)
typedef struct { void *h; u32 kind, next, len, usage, copy; } D9Obj;       /* len, usage, copy: buffers; copy: kept while a dynamic one lives */
static D9Obj d9_obj[D9_NOBJ];
static u32 d9_n = 1, d9_hash[65536], d9_freed[D9_NOBJ], d9_fr, d9_fw;      /* freed: numbers to use again, oldest first */
static pthread_mutex_t d9_mu = PTHREAD_MUTEX_INITIALIZER;
static inline u32 d9_h(const void *h) { return (u32)(((u64)(uintptr_t)h >> 4) * 0x9E3779B97F4A7C15ull >> 48); }
static inline u32 d9_index(u32 g) { u32 i = (g - D9_OBJ) / 16u; return g >= D9_OBJ && i < D9_NOBJ ? i : 0; }
static inline void *d9_host(u32 g) { return d9_obj[d9_index(g)].h; }       /* [0].h stays NULL */
static u32 d9_guest(void *h, int kind) {          /* kind -1: what it was known as, else a texture */
    if (!h) return 0;
    pthread_mutex_lock(&d9_mu);
    static int init;
    if (!init) { init = 1; for (u32 k = 0; k < MAD2_D3D_NIFACES; k++) for (u32 s = 0; s < mad2_d3d_ifaces[k].n; s++) wr32(D9_VT + (k << 10) + 4 * s, D9_FN + (k << 10 | s << 2)); }
    u32 b = d9_h(h), i = d9_hash[b];
    while (i && d9_obj[i].h != h) i = d9_obj[i].next;
    if (!i) {
        if (d9_n < D9_NOBJ - 1 && d9_fw - d9_fr < 4096) i = d9_n++;
        else if (d9_fw != d9_fr) i = d9_freed[d9_fr++ % D9_NOBJ];
        else die("too many D3D objects");
        d9_obj[i] = (D9Obj){ .h = h, .kind = kind < 0 ? 3u : (u32)kind, .next = d9_hash[b] }; d9_hash[b] = i;
    } else if (kind >= 0 && d9_obj[i].kind != (u32)kind) { d9_obj[i].kind = (u32)kind; d9_obj[i].len = d9_obj[i].copy = 0; }      /* the address was used again */
    u32 g = D9_OBJ + 16u * i; wr32(g, D9_VT + (d9_obj[i].kind << 10));
    pthread_mutex_unlock(&d9_mu);
    return g;
}
/* ---- copies of locked memory ---- */
static u32 d9_copy_top = D9_COPY, d9_bin[256];
static u32 d9_copy_alloc(u32 n) {                 /* the 16 bytes before it: its class */
    u32 cap, idx, a; n = (n + 31u) & ~15u; guest_size_class(n, &cap, &idx);
    pthread_mutex_lock(&d9_mu);
    if ((a = d9_bin[idx])) d9_bin[idx] = rd32(a + 4);
    else if (D9_COPY_END - d9_copy_top > cap) { a = d9_copy_top; d9_copy_top += (cap + 15u) & ~15u; wr32(a, idx); }
    pthread_mutex_unlock(&d9_mu);
    if (!a) die("no room for the copy of a locked buffer");
    return a + 16;
}
static void d9_copy_free(u32 g) {
    if (!g) return;
    pthread_mutex_lock(&d9_mu); u32 a = g - 16, idx = rd32(a) & 255u; wr32(a + 4, d9_bin[idx]); d9_bin[idx] = a; pthread_mutex_unlock(&d9_mu);
}
typedef struct { u32 obj, sub, copy, own, row, rows, slices, pitch, slice, back; u8 *bits; } D9Lock;    /* own: copy goes back to the free list */
static D9Lock d9_locks[512];
static void d9_lock_copy(const D9Lock *l, int out) {      /* out: to DXVK */
    u8 *g = xrc_mem + l->copy;
    for (u32 z = 0; z < l->slices; z++) {
        u8 *a = l->bits + (size_t)z * l->slice, *b = g + (size_t)z * l->slice;
        if (l->row == l->pitch || l->rows == 1) { size_t n = (size_t)l->row * l->rows; if (out) memcpy(a, b, n); else memcpy(b, a, n); continue; }
        for (u32 y = 0; y < l->rows; y++, a += l->pitch, b += l->pitch) { if (out) memcpy(a, b, l->row); else memcpy(b, a, l->row); }
    }
}
static void d9_lock_add(const D9Lock *l) {
    pthread_mutex_lock(&d9_mu); unsigned i = 0; while (i < 512 && d9_locks[i].obj) i++;
    if (i == 512) die("too many locked D3D resources");
    d9_locks[i] = *l; pthread_mutex_unlock(&d9_mu);
}
static int d9_lock_take(u32 obj, u32 sub, D9Lock *l) {
    int hit = 0; pthread_mutex_lock(&d9_mu);
    for (unsigned i = 0; i < 512 && !hit; i++) if (d9_locks[i].obj == obj && d9_locks[i].sub == sub) { *l = d9_locks[i]; d9_locks[i].obj = 0; hit = 1; }
    pthread_mutex_unlock(&d9_mu); return hit;
}
/* ---- the call ---- */
typedef u64 (*D9F6)(u64, u64, u64, u64, u64, u64);
typedef u64 (*D9F10)(u64, u64, u64, u64, u64, u64, u64, u64, u64, u64);
#define D9_CALL(h, slot, ...) d9_raw((h), (slot), (u64[10]){ (u64)(uintptr_t)(h), __VA_ARGS__ })
static inline u32 d9_raw(void *h, unsigned slot, const u64 *v) { return (u32)((D9F10)(*(void ***)h)[slot])(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9]); }
#define D9_P(p) ((u64)(uintptr_t)(p))
static float d9_getfloat(u32 self, unsigned slot) { void *h = d9_host(self); return ((float (*)(void *))(*(void ***)h)[slot])(h); }
typedef struct { u32 a[7]; void *wnd; u32 b[6]; } D9PP;       /* D3DPRESENT_PARAMETERS */
static void d9_pp_in(D9PP *p, const u8 *g) { memset(p, 0, sizeof *p); if (!g) return; u32 w; memcpy(p->a, g, 28); memcpy(&w, g + 28, 4); p->wnd = w ? mad2_native_wnd : NULL; memcpy(p->b, g + 32, 24); }
static void d9_pp_out(const D9PP *p, u8 *g) { if (!g) return; u32 w = p->wnd ? mad2_native_window : 0; memcpy(g, p->a, 28); memcpy(g + 28, &w, 4); memcpy(g + 32, p->b, 24); }

static u32 d9_do_lock(u32 self, void *h, u32 kind, unsigned slot, const u32 *a) {
    D9Lock l = { .obj = self, .slices = 1, .rows = 1 }; u32 rv, flags, desc[8] = { 0 };
    if (kind == 4 || kind == 5) {                             /* Lock(offset, size, **data, flags) */
        D9Obj *o = &d9_obj[d9_index(self)]; void *bits = NULL; u32 off = a[1], size = a[2], *out = G2H(a[3]); flags = a[4];
        if (!o->len) { D9_CALL(h, 13, D9_P(desc)); o->usage = desc[2]; o->len = desc[4]; }
        if ((rv = D9_CALL(h, slot, off, size, D9_P(&bits), flags)) || !bits) { if (out) *out = 0; return rv; }
        if (off > o->len) off = o->len;
        if (!size || size > o->len - off) size = o->len - off;
        l.row = l.pitch = size; l.bits = bits; l.back = !(flags & 0x10);
        if (o->usage & 0x200) {                               /* dynamic: only the game writes it, so the copy always holds what the buffer holds */
            if (!o->copy) o->copy = d9_copy_alloc(o->len);
            l.copy = o->copy + off;
        } else { l.own = l.copy = d9_copy_alloc(size); if (!(flags & 0x2000)) d9_lock_copy(&l, 0); }
        *out = l.copy; d9_lock_add(&l); return rv;
    }
    int box = kind == 7 || kind == 9, i = kind == 2 || kind == 9 ? 1 : kind == 8 ? 3 : 2;      /* a[i]: the result, then rectangle or box, flags */
    u32 level = kind == 8 ? a[2] : a[1]; u32 *out = G2H(a[i]); const u32 *r = G2H(a[i + 1]); flags = a[i + 2];
    l.sub = i == 1 ? 0 : i == 3 ? a[1] << 8 | a[2] : a[1];
    struct { int pitch, slice; void *bits; } lb = { 0 }; struct { int pitch; void *bits; } lr = { 0 }; void *res = box ? (void *)&lb : (void *)&lr;
    rv = i == 1 ? D9_CALL(h, slot, D9_P(res), D9_P(r), flags) : i == 2 ? D9_CALL(h, slot, level, D9_P(res), D9_P(r), flags) : D9_CALL(h, slot, a[1], level, D9_P(res), D9_P(r), flags);
    l.bits = box ? lb.bits : lr.bits; l.pitch = (u32)(box ? lb.pitch : lr.pitch); l.slice = box ? (u32)lb.slice : 0;
    if (rv || !l.bits) { if (out) { out[0] = out[1] = 0; if (box) out[2] = 0; } return rv; }
    if (i == 1) D9_CALL(h, kind == 9 ? 8 : 12, D9_P(desc)); else D9_CALL(h, 17, level, D9_P(desc));
    u32 w = box ? desc[4] : desc[6], ht = box ? desc[5] : desc[7], bpp;
    if (box) l.slices = desc[6];
    if (r && !box) { w = r[2] - r[0]; ht = r[3] - r[1]; }
    if (r && box) { w = r[2] - r[0]; ht = r[3] - r[1]; l.slices = r[5] - r[4]; }
    if (!mad2_native_upload_geometry(desc[0], w, ht, &l.row, &l.rows, &bpp) || l.row > l.pitch) { l.row = l.pitch; l.rows = ht; }
    if (!l.slices) l.slices = 1;
    u32 n = box ? l.slice * l.slices : l.pitch * l.rows;
    l.own = l.copy = d9_copy_alloc(n); l.back = !(flags & 0x10);
    if (!(flags & 0x2000)) d9_lock_copy(&l, 0);
    out[0] = l.pitch; if (box) { out[1] = l.slice; out[2] = l.copy; } else out[1] = l.copy;
    d9_lock_add(&l); return rv;
}
static __attribute__((noinline)) u32 d9_special(u32 self, void *h, u32 kind, unsigned slot, const u32 *a, char what) {
    switch (what) {
    case 'L': return d9_do_lock(self, h, kind, slot, a);
    case 'U': {
        D9Lock l; u32 sub = kind == 8 ? a[1] << 8 | a[2] : kind == 3 || kind == 7 ? a[1] : 0;
        if (d9_lock_take(self, sub, &l)) { if (l.back) d9_lock_copy(&l, 1); if (l.own) d9_copy_free(l.own); }
        return kind == 8 ? D9_CALL(h, slot, a[1], a[2]) : D9_CALL(h, slot, sub);
    }
    case 'Z': { union { u32 u; float f; } z = { a[5] };       /* Clear(count, rects, flags, color, z, stencil) */
        return ((u32 (*)(void *, u32, const void *, u32, u32, float, u32))(*(void ***)h)[slot])(h, a[1], G2H(a[2]), a[3], a[4], z.f, a[6]); }
    case 'F': { union { u32 u; float f; } z = { a[1] }; return ((u32 (*)(void *, float))(*(void ***)h)[slot])(h, z.f); }
    case 'P': { D9PP p; u8 *g = G2H(a[1]); d9_pp_in(&p, g); void *o = NULL; u32 rv = D9_CALL(h, slot, D9_P(&p), D9_P(&o));      /* Reset, CreateAdditionalSwapChain, GetPresentParameters */
        d9_pp_out(&p, g); if (kind == 1 && slot == 13 && a[2]) *(u32 *)G2H(a[2]) = d9_guest(o, 6); return rv; }
    case 'C': { struct { u32 adapter, type; void *wnd; u32 flags; } p = { 0 }; u32 rv = D9_CALL(h, slot, D9_P(&p)), *g = G2H(a[1]);
        if (g) { g[0] = p.adapter; g[1] = p.type; g[2] = p.wnd ? mad2_native_window : 0; g[3] = p.flags; } return rv; }
    case 'I': { u64 t[160] = { 0 }; u32 rv = D9_CALL(h, slot, a[1], a[2], D9_P(t)); if (!rv && a[3]) memcpy(G2H(a[3]), t, 1100); return rv; }
    case 'D': { void *dc = NULL; u32 rv = D9_CALL(h, slot, D9_P(&dc)); if (a[1]) *(u32 *)G2H(a[1]) = 0; return rv; }
    }
    return 0x8876086cu;
}
/* Release. An object that is gone gives its number back, under the lock: DXVK may hand the same address to another thread's Create at once.
 * (Surfaces are not done here, they stay known: the back buffer's count drops to 0 while it lives on, and its address is compared.) */
static __attribute__((noinline)) u32 d9_release(u32 self, void *h) {
    u32 i = d9_index(self), copy = 0; pthread_mutex_lock(&d9_mu);
    u32 rv = (u32)((D9F6)(*(void ***)h)[2])(D9_P(h), 0, 0, 0, 0, 0);
    if (!rv && d9_obj[i].h == h) {
        u32 *q = &d9_hash[d9_h(h)]; while (*q && *q != i) q = &d9_obj[*q].next;
        if (*q) *q = d9_obj[i].next;
        copy = d9_obj[i].copy; d9_obj[i].h = NULL; d9_obj[i].copy = d9_obj[i].len = 0; d9_freed[d9_fw++ % D9_NOBJ] = i;
    }
    pthread_mutex_unlock(&d9_mu); d9_copy_free(copy); return rv;
}
static u32 mad2_native_invoke(u32 target, const u32 *a, unsigned n) {
    u32 kind = (target - D9_FN) >> 10, slot = (target >> 2) & 255u; void *h = d9_host(a[0]);
    if (target < D9_FN || kind >= MAD2_D3D_NIFACES || slot >= mad2_d3d_ifaces[kind].n || !h) { fprintf(stderr, "mad2-d3d64: call %08x on %08x\n", target, a[0]); return 0x8876086cu; }
    const char *s = d9_sig[kind][slot]; u64 v[10] = { D9_P(h) }; void *o = (void *)~(uintptr_t)0; u32 *out = NULL; D9PP pp; u8 *gpp = NULL; int okind = 0;
    for (unsigned i = 1; *s && i < 10; i++, s++) switch (*s) {
        case '.': v[i] = a[i]; break;
        case 'p': v[i] = D9_P(G2H(a[i])); break;
        case 'o': v[i] = D9_P(d9_host(a[i])); break;
        case 'O': case 'X': if ((out = G2H(a[i]))) v[i] = D9_P(&o); okind = *s == 'O' ? mad2_d3d_ifaces[kind].methods[slot].out_kind : slot == 0 ? (int)kind : -1; break;
        case 'w': v[i] = a[i] ? D9_P(mad2_native_wnd) : 0; break;
        case '0': break;
        case 'P': if (kind == 0) { gpp = G2H(a[i]); d9_pp_in(&pp, gpp); v[i] = D9_P(&pp); break; }      /* fall through */
        default: return d9_special(a[0], h, kind, slot, a, *s);
    }
    if (slot == 2 && kind != 0 && kind != 1 && kind != 2 && kind != 6 && kind != 9) return d9_release(a[0], h);
    void *fn = (*(void ***)h)[slot]; u32 rv;
    if (n <= 6) rv = (u32)((D9F6)fn)(v[0], v[1], v[2], v[3], v[4], v[5]);
    else rv = (u32)((D9F10)fn)(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9]);
    if (gpp) d9_pp_out(&pp, gpp);
    if (out && o != (void *)~(uintptr_t)0) {
        *out = (s32)rv < 0 ? 0 : d9_guest(o, okind);
        if (kind == 1 && (slot == 26 || slot == 27) && *out) { D9Obj *q = &d9_obj[d9_index(*out)]; d9_copy_free(q->copy); q->copy = 0; q->len = a[1]; q->usage = a[2]; }
    }
    return rv;
}
#endif
