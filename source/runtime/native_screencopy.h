/* Screen effect copy on the graphics card.
 *
 * While the screen effect (dxScreenFX, the blur) is on, the game calls
 * igDxVisualContext::copyD3DSurfaces (igGfx 0x55700) every picture: the
 * original allocates a surface in main memory, reads the picture back with
 * GetRenderTargetData (waiting for everything drawn), and sends it up again
 * with UpdateSurface. Both ends are render targets of the same size and
 * format, so the card can copy them by itself with StretchRect.
 *
 * Adapted from setLore's mad2patch v1.1 (MIT, licenses/mad2patch.txt);
 * source/patches/igGfx.screencopy.edit calls mad2_screencopy at the start of
 * the function. Only a whole-picture copy between two default-pool render
 * targets with the same size and format and no multisampling takes the fast
 * way; anything else, or a refusal by the card, runs the original code.
 * Switches: MAD2_SCREENCOPY_FIX=0 (off), MAD2_SCREENCOPY_TRACE=1 (log the
 * first copies, refused ones with a reason, and counts). */
#ifndef MAD2_NATIVE_SCREENCOPY_H
#define MAD2_NATIVE_SCREENCOPY_H
static struct {
    int init, on, trace;
    u32 desc;
    unsigned long fast, slow;
} mad2_sc;

static void mad2_screencopy_init(void) {
    if (mad2_sc.init) return;
    mad2_sc.init = 1;
    const char *e = getenv("MAD2_SCREENCOPY_FIX"), *t = getenv("MAD2_SCREENCOPY_TRACE");
    mad2_sc.on = !(e && *e == '0');
    mad2_sc.trace = t && *t && *t != '0';
}

/* The slow-path reasons, for MAD2_SCREENCOPY_TRACE=1: 1 null/missing pointers,
 * 2 same surface, 3 not the whole picture at 0,0, 4 no device, 5 GetDesc
 * failed, 6 format/usage/pool/multisampling differ, 7 sizes differ, 8 the
 * requested rectangle does not cover the source, 9 StretchRect refused. */
static void mad2_screencopy_slow(int why, u32 from, u32 to, u32 hr) {
    mad2_sc.slow++;
    if (!mad2_sc.trace) return;
    if (mad2_sc.slow <= 8 || !(mad2_sc.slow % 300))
        fprintf(stderr, "mad2-screencopy: slow reason=%d from=%08x to=%08x hr=%08x slow=%lu fast=%lu\n",
                why, from, to, hr, mad2_sc.slow, mad2_sc.fast);
}

int mad2_screencopy(XCtx *c, u32 ctx, XEA_T esp) {
    mad2_screencopy_init();
    if (!mad2_sc.on) return 0;
    if (!mad2_sc.desc) {
        mad2_sc.desc = guest_alloc(64);
        if (!mad2_sc.desc) return 0;
    }
    const u32 sp = (u32)esp;
    const u32 from = rd32(sp + 4), to = rd32(sp + 8);
    const u32 sx = rd32(sp + 0xc), sy = rd32(sp + 0x10);
    const u32 w = rd32(sp + 0x14), h = rd32(sp + 0x18);
    const u32 dx = rd32(sp + 0x1c), dy = rd32(sp + 0x20);
    int why = 0;
    if (ctx < 0x10000u || from < 0x10000u || to < 0x10000u) why = 1;
    else if (from == to) why = 2;
    else if (sx | sy | dx | dy) why = 3;
    u32 dev = 0;
    if (!why) {
        const u32 v = rd32(ctx + 0x35a4u);
        dev = v > 0x10000u ? rd32(v + 0xcu) : 0;
        if (dev < 0x10000u) why = 4;
    }
    const u32 da = mad2_sc.desc, db = mad2_sc.desc + 32;
    if (!why) {
        const u32 d[2] = { da, db };
        if ((s32)mad2_native_method32(c, from, 12 /* GetDesc */, &d[0], 1) < 0) why = 5;
        else if ((s32)mad2_native_method32(c, to, 12 /* GetDesc */, &d[1], 1) < 0) why = 5;
    }
    if (!why) {
        const u32 fa = rd32(da), fb = rd32(db);
        const u32 ua = rd32(da + 8), ub = rd32(db + 8);
        const u32 pa = rd32(da + 0xc), pb = rd32(db + 0xc);
        const u32 ma = rd32(da + 0x10), mb = rd32(db + 0x10);
        const u32 qa = rd32(da + 0x14), qb = rd32(db + 0x14);
        const u32 wa = rd32(da + 0x18), ha = rd32(da + 0x1c);
        const u32 wb = rd32(db + 0x18), hb = rd32(db + 0x1c);
        if (fa != fb || ua != 1 || ub != 1 || pa || pb || ma || mb || qa || qb) why = 6;
        else if (!wa || !ha || wa != wb || ha != hb) why = 7;
        else if ((s32)w < (s32)wa || (s32)h < (s32)ha) why = 8;
    }
    u32 hr = 0;
    if (!why) {
        const u32 sr[5] = { from, 0, to, 0, 0 };   /* StretchRect(from, NULL, to, NULL, D3DTEXF_NONE) */
        hr = mad2_native_method32(c, dev, 34, sr, 5);
        if ((s32)hr < 0) why = 9;
    }
    if (why) {
        mad2_screencopy_slow(why, from, to, hr);
        return 0;
    }
    mad2_native_method32(c, from, 2 /* Release */, NULL, 0);
    mad2_native_method32(c, to, 2 /* Release */, NULL, 0);
    mad2_sc.fast++;
    if (mad2_sc.trace && (mad2_sc.fast <= 4 || !(mad2_sc.fast % 300)))
        fprintf(stderr, "mad2-screencopy: StretchRect from=%08x to=%08x hr=%08x fast=%lu slow=%lu\n",
                from, to, hr, mad2_sc.fast, mad2_sc.slow);
    return 1;
}
#endif
