/* Shader programs (Direct3D 9 bytecode) that Microsoft's Direct3D 9 takes too.
 *
 * On Windows this program runs on the system's own d3d9.dll, which checks a program when it is made and may refuse it. DXVK (Linux, Android, Proton) takes anything, so nothing of this shows there.
 * Two rules, both from learn.microsoft.com ("ps_3_0", "ps_3_0 registers"): a program is sure to fit only up to 512 slots, and one instruction reads at most ONE constant register ("read ports": the
 * same one several times is fine). vkd3d-shader, which makes our programs from their source, does not know the second rule. Up to rc7 that cost Windows players the whole 3D picture.
 *
 *   MAD2_SM3_STRICT=1        refuse what Microsoft's would refuse (to see on Linux what happens on Windows)
 *   MAD2_SM3_REFUSE=look,... refuse these of our own programs by name, whatever they are like
 *   MAD2_SM3_RAW=1           do not repair ours
 *   MAD2_DUMP_SHADERS=dir    every program as it goes to the driver; tools/gfx/check_sm3.py checks them, tools/gfx/shaderdis.py shows them */
#ifndef MAD2_NATIVE_SM3_H
#define MAD2_NATIVE_SM3_H
enum { SM3_WORDS = 8192 };
static int sm3_type(u32 t) { return (int)((t >> 28 & 7) | (t >> 8 & 0x18)); }                         /* 0 r, 1 v, 2 c, 10 s */
static int sm3_quiet(u32 op) { return op == 31 || op == 47 || op == 48 || op == 81; }                 /* dcl, defb, defi, def */
static int sm3_first_source(u32 op) { return (op >= 25 && op <= 30) || (op >= 38 && op <= 45) || op == 65 || op == 96 ? 1 : 2; }   /* flow control and texkill write nothing */
static int sm3_slots_of(u32 op) {
    switch (op) {
    case 31: case 47: case 48: case 81: case 0: return 0;
    case 18: case 24: case 29: case 33: case 39: case 65: case 90: case 91: case 92: case 95: return 2;          /* lrp m3x2 endloop crs endrep texkill dp2add dsx dsy texldl */
    case 21: case 23: case 27: case 32: case 36: case 38: case 40: case 41: case 45: case 93: case 96: return 3; /* m4x3 m3x3 loop pow nrm rep if ifc breakc texldd breakp */
    case 20: case 22: return 4; case 37: return 8; default: return 1;
    }
}
static int sm3_next(const u32 *w, int i) { return i + 1 + (int)((w[i] & 0xffffu) == 0xfffeu ? w[i] >> 16 & 0x7fffu : w[i] >> 24 & 15u); }
/* the different constant registers instruction i reads and that are not in `map` (NULL = no map) */
static int sm3_constants(const u32 *w, int i, const signed char *map, int out[4]) {
    int n = 0, len = (int)(w[i] >> 24 & 15u);
    for (int k = sm3_first_source(w[i] & 0xffffu); k <= len; k++) {
        u32 t = w[i + k]; int c = (int)(t & 0x7ffu), j;
        if (sm3_type(t) == 2 && c < 256 && !(map && map[c] >= 0)) { for (j = 0; j < n && out[j] != c; j++) ; if (j == n && n < 4) out[n++] = c; }
        if (t & 0x2000u) k++;                         /* the address register that belongs to it */
    }
    return n;
}
static int sm3_words(const u32 *w) { int i = 1; while (w[i] != 0xffffu && i < SM3_WORDS) i = sm3_next(w, i); return i + 1; }
/* why Microsoft's Direct3D 9 would not take the program; NULL = it would, as far as these two rules go */
static const char *sm3_refused(const u32 *w, int *slots) {
    static char why[96]; int n = 0, at = 0, two = 0, c[4], ps = w[0] >> 16 == 0xffffu, v = (int)(w[0] >> 8 & 255), most = v == 3 ? 512 : ps ? 96 : 256;
    for (int i = 1; w[i] != 0xffffu && i < SM3_WORDS; i = sm3_next(w, i)) {
        u32 op = w[i] & 0xffffu; if (op == 0xfffeu || sm3_quiet(op)) continue;
        n += sm3_slots_of(op); at++; if (!two && sm3_constants(w, i, NULL, c) > 1) two = at;
    }
    if (slots) *slots = n;
    if (n > most) { snprintf(why, sizeof why, "%d slots, %d are sure", n, most); return why; }
    if (two) { snprintf(why, sizeof why, "instruction %d reads two constants", two); return why; }
    return NULL;
}
/* The repair: the constants that stand beside another one are put into free temporary registers at the start. Returns `out` or, when nothing is to be done or no register is free, w. */
static const u32 *sm3_legal(const u32 *w, u32 *out) {
    signed char map[256]; int top = -1, first = 0, i, k, n, c[4], added = 0, words = sm3_words(w); memset(map, -1, sizeof map);
    for (i = 1; w[i] != 0xffffu && i < SM3_WORDS; i = sm3_next(w, i)) {
        u32 op = w[i] & 0xffffu; if (op == 0xfffeu || sm3_quiet(op)) continue;
        if (!first) first = i;
        for (k = 1; k <= (int)(w[i] >> 24 & 15u); k++) if (sm3_type(w[i + k]) == 0 && (int)(w[i + k] & 0x7ffu) > top) top = (int)(w[i + k] & 0x7ffu);
    }
    for (;;) {                                        /* the one that is in the way most often first, until every instruction is left with one */
        int hits[256] = {0}, best = -1;
        for (i = first; first && w[i] != 0xffffu; i = sm3_next(w, i)) if ((w[i] & 0xffffu) != 0xfffeu && !sm3_quiet(w[i] & 0xffffu) && (n = sm3_constants(w, i, map, c)) > 1)
            for (k = 0; k < n; k++) if (++hits[c[k]] && (best < 0 || hits[c[k]] > hits[best])) best = c[k];
        if (best < 0) break;
        if (++top > 31 || words + 3 * ++added > SM3_WORDS) return w;
        map[best] = (signed char)top;
    }
    if (!added) return w;
    memcpy(out, w, (size_t)first * 4); n = first;
    for (i = 0; i < 256; i++) if (map[i] >= 0) { out[n++] = 0x02000001u; out[n++] = 0x800f0000u | (u32)map[i]; out[n++] = 0xa0e40000u | (u32)i; }       /* mov r, c */
    for (i = first; ; i = sm3_next(w, i)) {
        int len = w[i] == 0xffffu ? 0 : sm3_next(w, i) - i - 1; memcpy(out + n, w + i, (size_t)(len + 1) * 4);
        if (w[i] == 0xffffu) break;
        if ((w[i] & 0xffffu) != 0xfffeu && !sm3_quiet(w[i] & 0xffffu) && sm3_constants(w, i, NULL, c) > 1)
            for (k = sm3_first_source(w[i] & 0xffffu); k <= len; k++) { u32 t = w[i + k]; if (sm3_type(t) == 2 && (t & 0x7ffu) < 256 && map[t & 0x7ffu] >= 0) out[n + k] = (t & 0x8fff0000u) | (u32)map[t & 0x7ffu]; }
        n += len + 1;
    }
    return out;
}
static void sm3_dump(const u32 *w, const char *name) {
    static const char *dir; static int known; static unsigned n; char path[600];
    if (!known) { known = 1; dir = getenv("MAD2_DUMP_SHADERS"); }
    if (!dir || !*dir) return;
    snprintf(path, sizeof path, "%s/%03u-%s-%s.bin", dir, n++, w[0] >> 16 == 0xffffu ? "ps" : "vs", name);
    FILE *f = fopen(path, "wb"); if (f) { fwrite(w, 4, (size_t)sm3_words(w), f); fclose(f); }
}
static int sm3_strict(void) { static int on = -1; if (on < 0) { const char *e = getenv("MAD2_SM3_STRICT"); on = e && *e == '1'; } return on; }
/* a program of the game, as it goes to the driver */
static void sm3_seen(const u32 *w) { const char *why; sm3_dump(w, "game"); if (sm3_strict() && (why = sm3_refused(w, NULL))) fprintf(stderr, "mad2-sm3: a program of the game would be refused: %s\n", why); }
/* one of ours: the shader object, or 0 when the driver refuses it (then only what needs it is left out) */
static u32 sm3_make(u32 dev, const u32 *code, const char *name) {
    static u32 buf[SM3_WORDS]; const char *e = getenv("MAD2_SM3_RAW"), *why, *q; const u32 *w = e && *e == '1' ? code : sm3_legal(code, buf);
    int slots; u32 o = 0, rv = 0x8876086cu, a[3] = { dev, H2G(w), H2G(&o) }; size_t l = strlen(name); why = sm3_refused(w, &slots); int no = sm3_strict() && why;
    for (e = getenv("MAD2_SM3_REFUSE"); e && (q = strstr(e, name)); e = q + 1) if ((q == e || q[-1] == ',') && (!q[l] || q[l] == ',')) { no = 1; break; }
    sm3_dump(w, name);
    if (!no) rv = mad2_native_invoke(rd32(rd32(dev) + (w[0] >> 16 == 0xffffu ? 106 : 91) * 4), a, 3);
    if (rv || !o) { fprintf(stderr, "mad2-gfx: the graphics driver does not take the program \"%s\" (%08x, %d slots%s%s)\n", name, rv, slots, why ? ", " : "", why ? why : ""); return 0; }
    return o;
}
#endif
