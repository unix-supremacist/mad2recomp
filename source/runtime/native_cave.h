/* Water Caves in the Wii's colours (MAD2_WII_CAVES=1; CAVES-NOTES.md).
 * Both versions have the same baked light textures, but the Wii's have a grey floor taken out of them (LM_sec1: 0.66*(pc-58), LM_sec2: 0.41*(pc-73)), are not
 * multiplied with the level's lamp, and fade to a deep blue far away instead of a close teal haze. The PC shaders can do all three with constants they
 * already have:  light = saturate(blendMode.z * (2*texture - 1) + 1), ambient/diffuse/fill, fogColor, fogParams = {far, factor, max, min}.
 * The game's own values are kept in a copy and the changed ones are only sent for the draws that need them. */
#define CAVE_REGS 224
enum { CAVE_FOG, CAVE_BLEND, CAVE_SHADOW, CAVE_DIFF, CAVE_AMB, CAVE_FILL, CAVE_SPEC, CAVE_N };
static struct {
    int init, want, in; u32 dev;
    struct { u32 h; signed short r[CAVE_N]; } sh[4096]; int nsh;      /* by shader object; r = register or -1 (vertex shaders: r[CAVE_FOG] = fogParams) */
    u32 pend, newt; int pend_vs; signed short pr[CAVE_N];
    u32 ps, vs, lm, tex;
    float p[CAVE_REGS][4], v[256][4];                     /* what the game set */
    unsigned char pd[CAVE_REGS], vd[256];                 /* changed by us on the device */
    struct { u32 t; int k; } lmk[64]; struct { u32 t; int f; } fl[64]; int lk;             /* textures seen in the light map slot: 0 other, 1 LM_sec1, 2 LM_sec2 */
    float k, tint[3], dif, fill, fog[3], fp[4];
} mad2_cave;

static void mad2_cave_level(const char *file) {           /* a level file is being opened */
    const char *b = strrchr(file, '/'); b = b ? b + 1 : file;
    size_t n = strlen(b); if (n < 4 || strcasecmp(b + n - 4, ".bld")) return;
    mad2_cave.in = !strcasecmp(b, "Watercaves.bld");
}
static void cave_names(u32 fn, int vs, signed short *r) { /* the constant table in the shader's first comments */
    static const char *const N[CAVE_N] = { "g_fogColor", "psp_blendMode", "psp_shadowParams", "psp_lightDiffuseColor", "psp_lightAmbientColor", "psp_lightFillColor", "psp_lightSpecularColor" };
    for (int i = 0; i < CAVE_N; i++) r[i] = -1;
    for (u32 q = fn + 4; (rd32(q) & 0xffffu) == 0xfffeu; ) {
        u32 len = 4 * ((rd32(q) >> 16) & 0x7fffu), t = q + 8;
        if (rd32(q + 4) == 0x42415443u) for (u32 i = 0, n = rd32(t + 12), o = rd32(t + 16); i < n && i < 128; i++) {
            u32 e = t + o + 20 * i; const char *nm = (const char *)xrc_mem + t + rd32(e); if ((rd32(e + 4) & 0xffffu) != 2) continue;
            if (vs) { if (!strcmp(nm, "g_fogParams")) r[CAVE_FOG] = (short)(rd32(e + 4) >> 16); }
            else for (int k = 0; k < CAVE_N; k++) if (!strcmp(nm, N[k])) r[k] = (short)(rd32(e + 4) >> 16);
        }
        q += 4 + len;
    }
}
static signed short *cave_find(u32 h, int add) {      /* (had 256 places until 2026-12-26: full after some levels, and the light was gone until the next start) */
    for (unsigned i = (h >> 4) & 4095u, n = 0; n < 4096; n++, i = (i + 1) & 4095u) {
        if (mad2_cave.sh[i].h == h) return mad2_cave.sh[i].r;
        if (mad2_cave.sh[i].h) continue;
        if (!add) return NULL;
        if (mad2_cave.nsh >= 3500) { memset(mad2_cave.sh, 0, sizeof mad2_cave.sh); mad2_cave.nsh = 0; i = (h >> 4) & 4095u; }
        if (++mad2_cave.nsh % 100 == 0 && getenv("MAD2_CAVE_LOG")) fprintf(stderr, "mad2-cave: %d shaders\n", mad2_cave.nsh);
        mad2_cave.sh[i].h = h; return mad2_cave.sh[i].r;
    }
    return NULL;
}
/* light = saturate(blendMode.z * x + 1) becomes saturate(blendMode.z * x + blendMode.w): .w is not used by the game; it gets 1 everywhere else */
static u32 cave_patch(u32 fn, int reg) {
    static u32 buf; u32 n = 4, m, hit = 0;
    if (reg < 0) return fn;
    while (rd32(fn + n) != 0x0000ffffu && n < 65500u) { u32 t = rd32(fn + n); n += (t & 0xffffu) == 0xfffeu ? 4 + 4 * ((t >> 16) & 0x7fffu) : 4 + 4 * ((t >> 24) & 15u); }
    n += 4; if (!buf) buf = guest_alloc(65536);
    memcpy(xrc_mem + buf, xrc_mem + fn, n);
    for (u32 q = 4; q + 4 < n; q += m) {
        u32 t = rd32(buf + q), src = 0xa0000000u | (u32)reg | 0xaau << 16; m = (t & 0xffffu) == 0xfffeu ? 4 + 4 * ((t >> 16) & 0x7fffu) : 4 + 4 * ((t >> 24) & 15u);
        if ((t & 0xffffu) == 4u && m == 20 && (rd32(buf + q + 4) & 0x00170000u) == 0x00170000u && rd32(buf + q + 8) == src) { wr32(buf + q + 16, 0xa0ff0000u | (u32)reg); hit++; }
    }
    return hit == 1 ? buf : fn;
}
static int cave_lightmap(u32 t) {                         /* which light texture? told apart by their average colour (the smallest mip) */
    if (!t) return 0;
    unsigned i = (t >> 4) & 63u; if (mad2_cave.lmk[i].t == t) return mad2_cave.lmk[i].k;
    static u32 d; if (!d) d = guest_alloc(64);
    int k = 0; u32 n = GFX1(t, 13);
    if (n >= 8 && !gfx_call(t, 17, 3, 0, d, 0, 0, 0, 0, 0, 0) && rd32(d + 24) == 512 && rd32(d + 28) == 512 && !gfx_call(t, 19, 5, n - 1, d + 32, 0, 0x10, 0, 0, 0, 0)) {
        u32 a = rd32(d + 36), f = rd32(d); if (f == 0x33545844u || f == 0x35545844u) a += 8;
        u32 c0 = rd32(a) & 0xffffu, g = (c0 >> 5 & 63) * 4; k = g < 156 ? 1 : 2; gfx_call(t, 20, 2, n - 1, 0, 0, 0, 0, 0, 0, 0);
        fprintf(stderr, "mad2-cave: light map %08x fmt %08x green %u -> %d\n", t, f, g, k);
    }
    mad2_cave.lmk[i].t = t; mad2_cave.lmk[i].k = k; return k;
}
static int cave_floor(u32 t) {                            /* the mud floor is the only 512x512 picture under a light map; rock and ceiling have 1024x1024 */
    static u32 d; if (!t) return 0;
    unsigned i = (t >> 4) & 63u; if (mad2_cave.fl[i].t == t) return mad2_cave.fl[i].f;
    if (!d) d = guest_alloc(32);
    mad2_cave.fl[i].t = t; return mad2_cave.fl[i].f = !gfx_call(t, 17, 3, 0, d, 0, 0, 0, 0, 0, 0) && rd32(d + 24) == 512 && rd32(d + 28) == 512;
}
static void cave_put(int vs, int reg, const float *w) {
    float (*s)[4] = vs ? mad2_cave.v : mad2_cave.p; unsigned char *d = vs ? mad2_cave.vd : mad2_cave.pd;
    float t[4]; memcpy(t, w ? w : s[reg], 16);
    gfx_call(mad2_cave.dev, vs ? 94 : 109, 4, (u32)reg, GP(t), 1, 0, 0, 0, 0, 0); d[reg] = w != NULL;
}
static void cave_draw(void) {
    signed short *r = mad2_cave.ps ? cave_find(mad2_cave.ps, 0) : NULL, *v = mad2_cave.vs ? cave_find(mad2_cave.vs, 0) : NULL; float w[4];
    unsigned char keep[CAVE_REGS] = {0}; int vk = -1;
    if (mad2_cave.in && mad2_cave.want && mad2_mirror_effective_persp()) {
        if (r && r[CAVE_FOG] >= 0) { memcpy(w, mad2_cave.p[r[CAVE_FOG]], 16); memcpy(w, mad2_cave.fog, 12); cave_put(0, r[CAVE_FOG], w); keep[r[CAVE_FOG]] = 1; }
        if (v && v[CAVE_FOG] >= 0) { cave_put(1, v[CAVE_FOG], mad2_cave.fp); vk = v[CAVE_FOG]; }
        if (r && r[CAVE_BLEND] >= 0 && r[CAVE_SHADOW] >= 0 && mad2_cave.p[r[CAVE_SHADOW]][0] == 1.0f && (mad2_cave.lk = cave_lightmap(mad2_cave.lm))) {
            float lo = mad2_cave.lk == 1 ? 58.f / 255 : 73.f / 255, g = mad2_cave.k * (mad2_cave.lk == 1 ? .66f : .41f) * (1 - lo) * (cave_floor(mad2_cave.tex) ? .46f : 1);   /* the Wii's texture: g/k * (pc - lo) / (1 - lo); walls lose half of it to the relief the Wii does not have */
            memcpy(w, mad2_cave.p[r[CAVE_BLEND]], 16); w[2] = .5f / (1 - lo); w[3] = 1 - w[2]; cave_put(0, r[CAVE_BLEND], w); keep[r[CAVE_BLEND]] = 1;
            if (r[CAVE_AMB] >= 0) { memcpy(w, mad2_cave.p[r[CAVE_AMB]], 16); for (int i = 0; i < 3; i++) w[i] = g * mad2_cave.tint[i]; cave_put(0, r[CAVE_AMB], w); keep[r[CAVE_AMB]] = 1; }
            if (r[CAVE_DIFF] >= 0) { memcpy(w, mad2_cave.p[r[CAVE_DIFF]], 16); for (int i = 0; i < 3; i++) w[i] *= mad2_cave.dif * g; cave_put(0, r[CAVE_DIFF], w); keep[r[CAVE_DIFF]] = 1; }
            if (r[CAVE_SPEC] >= 0) { memcpy(w, mad2_cave.p[r[CAVE_SPEC]], 16); for (int i = 0; i < 3; i++) w[i] *= .35f; cave_put(0, r[CAVE_SPEC], w); keep[r[CAVE_SPEC]] = 1; }
            if (r[CAVE_FILL] >= 0) { memcpy(w, mad2_cave.p[r[CAVE_FILL]], 16); for (int i = 0; i < 3; i++) w[i] *= mad2_cave.fill * g; cave_put(0, r[CAVE_FILL], w); keep[r[CAVE_FILL]] = 1; }
        }
    }
    for (int i = 0; i < CAVE_REGS; i++) if (mad2_cave.pd[i] && !keep[i]) cave_put(0, i, NULL);
    for (int i = 0; i < 256; i++) if (mad2_cave.vd[i] && i != vk) cave_put(1, i, NULL);
}
static void mad2_cave_made(u32 rv) {       /* right after a call that makes a texture or shader, while the caller's variable still holds it */
    if (mad2_cave.newt > 0x10000u && !rv) { u32 t = rd32(mad2_cave.newt); unsigned i = (t >> 4) & 63u; if (mad2_cave.lmk[i].t == t) mad2_cave.lmk[i].t = 0; if (mad2_cave.fl[i].t == t) mad2_cave.fl[i].t = 0; }
    if (mad2_cave.pend > 0x10000u && !rv) { u32 h = rd32(mad2_cave.pend); if (h) { signed short *r = cave_find(h, 1); if (r) memcpy(r, mad2_cave.pr, sizeof mad2_cave.pr); } }
    mad2_cave.newt = mad2_cave.pend = 0;
}
static void mad2_cave_hook(int kind, unsigned slot, u32 self, u32 *args) {
    if (kind != 1) return;
    if (!mad2_cave.init) {
        const char *e = getenv("MAD2_WII_CAVES"); mad2_cave.init = 1; mad2_cave.want = e && *e == '1';
        float d[13] = { 5, 1, 1, 1, .3f, .3f, .15f, .33f, .46f, 70, .0143f, 1, 0 };
        if ((e = getenv("MAD2_CAVE_TUNE"))) for (int i = 0; i < 13 && e && *e; i++) { d[i] = (float)atof(e); e = strchr(e, ','); if (e) e++; }
        mad2_cave.k = d[0]; memcpy(mad2_cave.tint, d + 1, 12); mad2_cave.dif = d[4]; mad2_cave.fill = d[5]; memcpy(mad2_cave.fog, d + 6, 12); memcpy(mad2_cave.fp, d + 9, 16);
    }
    if (!mad2_cave.want) return;
    switch (slot) {
    case 23: mad2_cave.newt = args[7]; break;             /* CreateTexture: an address may be another picture now */
    case 91: case 106: if (args[1] > 0x10000u) { cave_names(args[1], slot == 91, mad2_cave.pr); mad2_cave.pend = args[2]; if (slot == 106) args[1] = cave_patch(args[1], mad2_cave.pr[CAVE_BLEND]); } break;
    case 92: mad2_cave.vs = args[1]; break;
    case 107: mad2_cave.ps = args[1]; break;
    case 65: if (args[1] == 6) mad2_cave.lm = args[2]; else if (!args[1]) mad2_cave.tex = args[2]; break;
    case 94: for (u32 i = 0; i < args[3] && args[1] + i < 256; i++) { memcpy(mad2_cave.v[args[1] + i], (void *)G2H((args[2] + 16 * i)), 16); mad2_cave.vd[args[1] + i] = 0; } break;
    case 109: for (u32 i = 0; i < args[3] && args[1] + i < CAVE_REGS; i++) { memcpy(mad2_cave.p[args[1] + i], (void *)G2H((args[2] + 16 * i)), 16); mad2_cave.pd[args[1] + i] = 0; }
        if (args[1] <= 103 && args[1] + args[3] > 103) {  /* blendMode.w = 1 (see cave_patch) */
            static float t[CAVE_REGS][4]; if (args[3] > CAVE_REGS) break;
            memcpy(t, (void *)G2H(args[2]), 16 * args[3]); t[103 - args[1]][3] = mad2_cave.p[103][3] = 1; args[2] = GP(t);
        }
        break;
    case 81: case 82: case 83: case 84: mad2_cave.dev = self; cave_draw(); break;
    }
}
