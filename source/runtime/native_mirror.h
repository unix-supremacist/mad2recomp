/* Mirror Mode (cheat Cheat_MirrorMode).
 *
 * Runtime-side port of mad2modloader's mad2mirrormod, wired to the recomp
 * Cheat_MirrorMode ValueInfo (native_cheatvars.h CV_MIRROR).  The standalone
 * mod's HUD-safe technique only hooked fixed-function SetTransform and missed
 * the game's shader-based 3D projection, so it shipped with a full-backbuffer
 * flip that also flipped the HUD.  Here clip-space X is mirrored where the
 * vertex shader's combined view-projection matrix lives:
 *
 *  - Detect the 4-register perspective VP block in uploaded vertex-shader
 *    constants (most world shaders put it at c0..c3; skinned shaders at
 *    c6..c9; projection-only shaders have a slightly different z-scale) and
 *    negate component 0 of each of its 4 registers.  That negates clip-space
 *    x while preserving w and depth.  Orthographic 2D HUD/canvas matrices do
 *    not match and stay unmirrored.
 *  - Fixed-function SetTransform(D3DTS_PROJECTION) perspective matrices get
 *    the same negation.
 *  - Cull mode is swapped only before 3D perspective draws (the mirror flips
 *    triangle winding); 2D HUD/overlay draws keep the game's requested cull
 *    mode, and the shadow-map pass is excluded.  Note: the nested
 *    SetRenderState call must be guarded against re-entering the hook (it
 *    would otherwise overwrite last_cull and alternate cull mode per draw).
 *  - HUD 3D models (the character head, torches, item icons) reuse the same
 *    shaders as world meshes but upload an orthographic placement matrix into
 *    the shader's transform slot (c0..c3 for static shaders, c6..c9 for
 *    skinned/UI ones).  Track which slot each vertex shader reads and only
 *    swap culling when that slot is actually a mirrored perspective VP, so
 *    UI models are neither mirrored nor rendered inside-out by a cull swap.
 *  - Input X axes are inverted in native_xinput.h using the same cheat var.
 *
 * Environment: MAD2_MIRROR=1 forces on, MAD2_MIRROR=0 forces off (testing);
 * otherwise the cheat variable Cheat_MirrorMode controls it live.
 * MAD2_MIRROR_VERBOSE=1 logs activation and mirrored-matrix counts. */
#ifndef MAD2_NATIVE_MIRROR_H
#define MAD2_NATIVE_MIRROR_H
#include <math.h>
#define MAD2_MIR_VS 4096

static struct {
    int init, force;
    int active_now;        /* 1 = mirrored, 2 = inside out (mad2_inside_out), 3 = both */
    int shadow_pass;       /* current RT0 is the 1024x1024 R32F shadow map */
    int ff_persp, ff_valid;
    int verbose;
    int nested;            /* inside a host-initiated nested D3D call */
    u32 dev, desc;
    int last_cull;         /* game-requested D3DRS_CULLMODE (default CCW=3) */
    int applied_cull, applied_valid;
    u32 cur_vs;
    unsigned char vp_regs[256]; /* registers currently holding a perspective VP matrix */
    /* Which transform slot each vertex shader reads: static shaders use c0..c3,
     * skinned/UI-model shaders use c6..c9. Learned from constant uploads. */
    u32 vs_key[MAD2_MIR_VS];
    unsigned char vs_sl[MAD2_MIR_VS];      /* learned */
    short vs_reg[MAD2_MIR_VS];             /* what the shader itself says (its constant table): register of the camera matrix; -1 = it has none, -2 = no table, use what was learned */
    short cur_reg;   /* 0 = c0..c3, 6 = c6..c9 */
    unsigned char vs_bones[MAD2_MIR_VS]; short vs_world[MAD2_MIR_VS]; int cur_bones /* 2 = fur */, cur_world;      /* it has the bones of a character (native_motion.h) */
    unsigned char cur_slot;
    float vsc[256][4];     /* shadow copy of the original vertex-shader constants */
    unsigned long n_mvp, n_ortho, n_sets;
    int warm;              /* a picture to watch before anything is changed: the calls before it were not looked at (mad2_dq_watch) */
} mad2_mir;

static int mad2_mirror_active(void) {
    if (!mad2_mir.init) {
        const char *e = getenv("MAD2_MIRROR");
        mad2_mir.init = 1;
        mad2_mir.force = (e && *e) ? (e[0] == '1' ? 1 : 0) : -1;
        mad2_mir.last_cull = 3; /* D3DCULL_CCW default */
        mad2_mir.verbose = getenv("MAD2_MIRROR_VERBOSE") != NULL;
    }
    if (mad2_mir.force == 1) return 1;
    if (mad2_mir.force == 0) return 0;
    return mad2_cv_on(CV_MIRROR);
}

static int mad2_inside_out;          /* a mod shows the far sides of everything instead of the near ones (filter "inside_out", native_fx.h) */
static int mad2_mirror_invert_cull(int mode) {
    if (mode == 2) return 3; /* D3DCULL_CW <-> D3DCULL_CCW */
    if (mode == 3) return 2;
    return mode;
}

static int mad2_mirror_slot_active(unsigned s) {
    return s + 3 < 256 && mad2_mir.vp_regs[s] && mad2_mir.vp_regs[s + 1] &&
           mad2_mir.vp_regs[s + 2] && mad2_mir.vp_regs[s + 3];
}
/* Where a shader's entry is (added when new). A small hash table: a session with many levels makes thousands of shaders. */
static int mad2_mirror_keep(void) { static int keep = -1; if (keep < 0) keep = getenv("MAD2_MIRROR_KEEP") != NULL; return keep; }      /* test: as before 2026-12-25 */
static unsigned mad2_mirror_vs_find(u32 vs) {
    static unsigned used; unsigned i = (vs >> 4) * 2654435761u >> 20;
    while (mad2_mir.vs_key[i] && mad2_mir.vs_key[i] != vs) i = (i + 1) & (MAD2_MIR_VS - 1);
    if (!mad2_mir.vs_key[i]) {
        if (mad2_mirror_keep() && used >= 256) return i;      /* the old table was full for good (this entry stays "static") */
        if (++used > MAD2_MIR_VS / 2) { memset(mad2_mir.vs_key, 0, sizeof mad2_mir.vs_key); used = 1; i = (vs >> 4) * 2654435761u >> 20; }
        mad2_mir.vs_key[i] = vs; mad2_mir.vs_sl[i] = 0; /* static layout default */ mad2_mir.vs_reg[i] = -2;
    }
    return i;
}
static unsigned char mad2_mirror_vs_slot(u32 vs) { return vs ? mad2_mir.vs_sl[mad2_mirror_vs_find(vs)] : 0; }
static void mad2_mirror_learn_slot(u32 vs, unsigned char slot) { if (vs) mad2_mir.vs_sl[mad2_mirror_vs_find(vs)] = slot; }
/* Which register a shader reads its camera matrix from is written in the shader: the constant table names it vsp_mvp, t_matMVP or gMatMVP. Until 2026-12-25 it
 * was only learned from the uploads and remembered by the shader's address, for good: a new shader at the address of a released one was judged by the old
 * one's layout, so after some levels in one session world meshes were drawn inside out or not at all in Mirror Mode. */
static short mad2_mirror_ctab(u32 fn) {
    for (u32 q = fn + 4; (rd32(q) & 0xffffu) == 0xfffeu; q += 4 + 4 * ((rd32(q) >> 16) & 0x7fffu)) {
        if (rd32(q + 4) != 0x42415443u /* CTAB */) continue;
        u32 t = q + 8, n = rd32(t + 12), o = rd32(t + 16);
        for (u32 i = 0; i < n && i < 128; i++) {
            u32 e = t + o + 20 * i; const char *nm = (const char *)xrc_mem + t + rd32(e); size_t l = strnlen(nm, 40);
            if ((rd32(e + 4) & 0xffffu) != 2u || !(rd32(e + 8) & 0xfffcu)) continue;      /* float registers, four or more */
            if (!strcmp(nm, "vsp_mvp") || (l >= 6 && !strcmp(nm + l - 6, "matMVP")) || !strcmp(nm, "gMatMVP")) return (short)(rd32(e + 4) >> 16);
        }
        return -1;
    }
    return -2;
}
static int mad2_mirror_names(u32 fn, const char *a, const char *b) {      /* the register the constant table gives to one of two names, -1 = none */
    for (u32 q = fn + 4; (rd32(q) & 0xffffu) == 0xfffeu; q += 4 + 4 * ((rd32(q) >> 16) & 0x7fffu)) {
        if (rd32(q + 4) != 0x42415443u) continue; u32 t = q + 8, n = rd32(t + 12), o = rd32(t + 16);
        for (u32 i = 0; i < n && i < 128; i++) { u32 e = t + o + 20 * i; const char *nm = (const char *)xrc_mem + t + rd32(e); if ((rd32(e + 4) & 0xffffu) == 2u && (!strcmp(nm, a) || !strcmp(nm, b))) return (int)(rd32(e + 4) >> 16); }
        return -1; }
    return -1;
}
static void mad2_mirror_new_vs(u32 vs, u32 fn) {
    static unsigned long n; if (!vs) return;
    unsigned i = mad2_mirror_vs_find(vs); short r = mad2_mirror_ctab(fn); n++; mad2_mir.vs_bones[i] = mad2_mirror_names(fn, "bones", "bones") != 20 ? 0 : mad2_mirror_names(fn, "furShellParams", "furShellParams") == 17 ? 2 : 1; mad2_mir.vs_world[i] = (short)mad2_mirror_names(fn, "vsp_world", "t_matWorld");
    if (mad2_mir.verbose) fprintf(stderr, "mad2-mirror: shader %lu %08x: matrix at c%d%s\n", n, vs, r, mad2_mir.vs_sl[i] && r != mad2_mir.vs_sl[i] ? ", address of an old one with another layout" : "");
    mad2_mir.vs_reg[i] = r; if (!mad2_mirror_keep()) mad2_mir.vs_sl[i] = 0; else if (getenv("MAD2_MIRROR_KEEP")[0] == '2') mad2_mir.vs_sl[i] = 6;      /* 2: test, every address was a figure's before */
}
static int mad2_mirror_effective_persp(void) {
    if (mad2_mir.cur_vs) {
        int learned = mad2_mirror_slot_active(mad2_mir.cur_slot), told = mad2_mir.cur_reg < -1 ? learned : mad2_mir.cur_reg >= 0 && mad2_mirror_slot_active((unsigned)mad2_mir.cur_reg);
        if (mad2_mir.verbose && learned != told) { static unsigned long n; if (n++ % 1000 == 0) fprintf(stderr, "mad2-mirror: frame %u, shader %08x: learned c%u %s, says itself c%d %s (%lu)\n", mad2_native_presents, mad2_mir.cur_vs, mad2_mir.cur_slot, learned ? "3D" : "2D", mad2_mir.cur_reg, told ? "3D" : "2D", n); }
        return mad2_mirror_keep() ? learned : told;
    }
    return mad2_mir.ff_valid ? mad2_mir.ff_persp : 0;
}

static void mad2_mirror_push_cull(XCtx *c) {
    if (!mad2_mir.dev) return;
    int want = mad2_mir.last_cull;
    /* Only 3D perspective passes have their winding flipped by the mirror.
     * 2D HUD/canvas quads keep the game's cull mode (swapping it globally
     * culled e.g. the "Catch The Convoy!" banner panel). */
    if ((mad2_mir.active_now == 1 || mad2_mir.active_now == 2) && !mad2_mir.shadow_pass && mad2_mirror_effective_persp())
        want = mad2_mirror_invert_cull(want);
    if (!mad2_mir.applied_valid || mad2_mir.applied_cull != want) {
        u32 a[2] = { 22u /* D3DRS_CULLMODE */, (u32)want };
        mad2_mir.nested++;
        mad2_native_method32(c, mad2_mir.dev, 57, a, 2);
        mad2_mir.nested--;
        mad2_mir.applied_cull = want;
        mad2_mir.applied_valid = 1;
    }
}

static void mad2_mirror_poll(XCtx *c) {
    int now = mad2_mir.warm ? 0 : (mad2_mirror_active() ? 1 : 0) | (mad2_inside_out ? 2 : 0);
    if (now != mad2_mir.active_now) {
        mad2_mir.active_now = now;
        if (mad2_mir.verbose) fprintf(stderr, "mad2-mirror: %s\n", now & 1 ? "ON" : now ? "inside out" : "OFF");
        mad2_mir.applied_valid = 0;
        mad2_mirror_push_cull(c);
    }
}

/* A 4-register row-vector perspective view-projection (or projection-only) matrix: column 3 is the distance along the view direction, column 2 (depth)
 * is k times that plus a constant, with k = far / (far - near). Only the proportion counts, not k itself: with a short far plane (scenes, caves) k is
 * clearly above 1, and a test for k = 1 took those frames for 2D: mirror and effects dropped out for a few frames. Orthographic 2D HUD matrices and
 * affine world/view matrices have nothing in column 3. */
static int mad2_mirror_is_vp_old(const float r[4][4]) {
    for (int i = 0; i < 3; i++) {
        float d = fabsf(r[i][2] - r[i][3]);
        float m = fabsf(r[i][2]) + fabsf(r[i][3]);
        if (d > 1e-3f * (1.0f + m)) return 0;
    }
    float d3 = fabsf(r[3][2] - r[3][3]);
    if (d3 < 1e-3f || d3 > 16.0f) return 0;
    float n = sqrtf(r[0][2]*r[0][2] + r[1][2]*r[1][2] + r[2][2]*r[2][2]);
    if (n < 0.05f) return 0;
    return 1;
}
static int mad2_mirror_is_vp(const float r[4][4]) {
    static int old = -1; if (old < 0) old = getenv("MAD2_VP_OLD") != NULL; if (old) return mad2_mirror_is_vp_old(r);      /* to compare */
    float ww = 0, zw = 0; for (int i = 0; i < 3; i++) { ww += r[i][3] * r[i][3]; zw += r[i][2] * r[i][3]; }
    if (!(ww > 0.0025f) || ww > 1e6f) return 0;
    float k = zw / ww, e = 0; if (!(k > 0.98f && k < 2.f)) return 0;
    for (int i = 0; i < 3; i++) { float d = r[i][2] - k * r[i][3]; e += d * d; }
    if (e > 1e-6f * ww) return 0;
    float d3 = k * r[3][3] - r[3][2];          /* near * k * (length of column 3) */
    return d3 > 1e-4f && d3 < 64.f * sqrtf(ww);
}

/* Called before every native D3D9 method invocation (fast lane and full path). */
static void mad2_mirror_hook(XCtx *c, int kind, unsigned slot, u32 self, u32 *args) {
    if (mad2_mir.nested) return;
    if (!mad2_mir.init) (void)mad2_mirror_active();
    if (kind == 1 && self) mad2_mir.dev = self;
    mad2_mirror_poll(c);
    if (kind != 1) return;
    if (slot == 16) { /* Reset */
        mad2_mir.shadow_pass = 0;
        mad2_mir.applied_valid = 0; mad2_mir.last_cull = 3;
        return;
    }
    if (slot == 37) { /* SetRenderTarget(0, surface) */
        if (args[1] == 0) {
            int shadow = 0;
            u32 surf = args[2];
            if (surf) {
                if (!mad2_mir.desc) mad2_mir.desc = guest_alloc(32);
                u32 da[1] = { mad2_mir.desc };
                mad2_mir.nested++;
                u32 gdrv = mad2_native_method32(c, surf, 12 /* GetDesc */, da, 1);
                mad2_mir.nested--;
                if (mad2_mir.desc && gdrv == 0)
                    shadow = rd32(mad2_mir.desc) == 114u /* D3DFMT_R32F */ &&
                             rd32(mad2_mir.desc + 24) == mad2_shadow_res() && rd32(mad2_mir.desc + 28) == mad2_shadow_res();
            }
            if (shadow != mad2_mir.shadow_pass) {
                mad2_mir.shadow_pass = shadow;
                mad2_mir.applied_valid = 0;
                if (mad2_mir.active_now) mad2_mirror_push_cull(c);
            }
        }
        return;
    }
    if (slot == 92) { /* SetVertexShader */
        mad2_mir.cur_vs = args[1];
        mad2_mir.cur_slot = mad2_mirror_vs_slot(args[1]); mad2_mir.cur_reg = args[1] ? mad2_mir.vs_reg[mad2_mirror_vs_find(args[1])] : -2; mad2_mir.cur_bones = args[1] ? mad2_mir.vs_bones[mad2_mirror_vs_find(args[1])] : 0; mad2_mir.cur_world = args[1] ? mad2_mir.vs_world[mad2_mirror_vs_find(args[1])] : -1;
        /* Do NOT clear vp_regs: some shaders rely on the VP matrix already in
         * c0..c3 from the previous shader and only upload extra constants. */
        return;
    }
    if (slot == 57) { /* SetRenderState */
        if (args[1] == 22u /* D3DRS_CULLMODE */) {
            mad2_mir.last_cull = (int)args[2];
            mad2_mir.applied_valid = 0;
        }
        return;
    }
    if (slot == 81 || slot == 82 || slot == 83 || slot == 84) { /* Draw* */
        if (mad2_mir.active_now && !mad2_mir.shadow_pass) mad2_mirror_push_cull(c);
        return;
    }
    if (slot == 44 && args[1] == 3u /* D3DTS_PROJECTION */ && args[2] > 0x10000) {
        float m[16];
        for (int i = 0; i < 16; i++) {
            union { u32 u; float f; } v; v.u = rd32(args[2] + 4u * (u32)i); m[i] = v.f;
        }
        /* D3DMATRIX._34 is element 11: nonzero in perspective projections,
         * zero in the 2D HUD's orthographic projection. */
        int persp = fabsf(m[11]) > 1e-6f;
        mad2_mir.ff_persp = persp;
        mad2_mir.ff_valid = 1;
        if (persp && mad2_mir.active_now & 1 && !mad2_mir.shadow_pass) {
            static float tmp[16];
            for (int i = 0; i < 16; i++) tmp[i] = m[i];
            tmp[0] = -tmp[0]; tmp[4] = -tmp[4]; tmp[8] = -tmp[8]; tmp[12] = -tmp[12];
            args[2] = H2G(tmp);
        }
        return;
    }
    if (slot == 94 && args[2] > 0x10000) { /* SetVertexShaderConstantF */
        unsigned reg = args[1], cnt = args[3];
        if (reg >= 256) return;
        if (reg + cnt > 256) cnt = 256u - reg;
        if (cnt == 0) return;
        mad2_mir.n_sets++;
        static float tmp[256 * 4]; const int turn = mad2_mir.active_now & 1 && !mad2_mir.shadow_pass;
        memcpy(mad2_mir.vsc[reg], (const void *)G2H(args[2]), cnt * 16u);
        if (turn) memcpy(tmp, mad2_mir.vsc[reg], cnt * 16u);
        /* Matrices are uploaded as 4-register blocks.  Reclassify blocks
         * fully covered by this call; blocks outside it keep their state for
         * the current device register file. */
        if (cnt >= 4) {
            if (reg == 0) { mad2_mirror_learn_slot(mad2_mir.cur_vs, 0); mad2_mir.cur_slot = 0; }
            else if (reg == 6) { mad2_mirror_learn_slot(mad2_mir.cur_vs, 6); mad2_mir.cur_slot = 6; }
            for (unsigned b = 0; b + 4 <= cnt; b += 4) {
                unsigned s = reg + b;
                unsigned char isvp = mad2_mirror_is_vp(&mad2_mir.vsc[s]) ? 1 : 0;
                {   /* MAD2_TRACE_VP=1: where the former test said something else */
                    static int tr = -1; if (tr < 0) tr = getenv("MAD2_TRACE_VP") != NULL;
                    if (tr && isvp != mad2_mirror_is_vp_old(&mad2_mir.vsc[s])) {
                        static unsigned long last, n; const float (*R)[4] = &mad2_mir.vsc[s]; n++;
                        if (mad2_native_presents != last) { last = mad2_native_presents; fprintf(stderr, "vp: frame %lu new %d reg %u rt%d | %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g (%lu)\n", last, isvp, s, mad2_mir.shadow_pass,
                            R[0][0], R[0][1], R[0][2], R[0][3], R[1][0], R[1][1], R[1][2], R[1][3], R[2][0], R[2][1], R[2][2], R[2][3], R[3][0], R[3][1], R[3][2], R[3][3], n); }
                    }
                }
                memset(mad2_mir.vp_regs + s, isvp, 4);
                if (isvp && turn)
                    for (unsigned q = 0; q < 4; q++)
                        tmp[(b + q) * 4 + 0] = -tmp[(b + q) * 4 + 0]; /* negate clip-space x */
            }
        }
        int mirrored = 0;
        if (turn) for (unsigned k = 0; k < cnt; k++) if (mad2_mir.vp_regs[reg + k]) { mirrored = 1; break; }
        if (mirrored) {
            args[2] = H2G(tmp);
            mad2_mir.n_mvp++;
            if (mad2_mir.verbose && (mad2_mir.n_mvp <= 3 || (mad2_mir.n_mvp % 5000) == 0))
                fprintf(stderr, "mad2-mirror: mirrored VSC reg=%u cnt=%u (total %lu)\n",
                        reg, cnt, mad2_mir.n_mvp);
        } else if (mad2_mir.active_now && mad2_mir.verbose) {
            mad2_mir.n_ortho++;
        }
    }
}
#endif
