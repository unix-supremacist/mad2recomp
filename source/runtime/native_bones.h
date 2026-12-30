/* Skip the inverted bone palette when the processor does not blend it.
 *
 * updateMatrixPalette (igGfx 0x5ced0) inverts and transposes every bone of a
 * figure again for each of its parts that is drawn. Its result is only read
 * by blending on the processor (blendVertexArray), switched by softwareBlending
 * in alchemy.xml (kept in igDxVisualContext +0x68) and false as shipped. The
 * original's own count at +0x70 is still raised on the skipped path.
 * Adapted from setLore's mad2patch v1.1 (MIT, licenses/mad2patch.txt);
 * source/patches/igGfx.bones.edit does the check and skip at the start of the
 * function. Switches: MAD2_BONES_FIX=0 (off), MAD2_BONES_TRACE=1 (log skipped
 * calls; first two and every 100000). */
#ifndef MAD2_NATIVE_BONES_H
#define MAD2_NATIVE_BONES_H
int mad2_bones_off, mad2_bones_trace;
static unsigned long mad2_bones_skipped;
void mad2_bones_note(u32 ctx) {
    mad2_bones_skipped++;
    if (mad2_bones_skipped <= 2 || !(mad2_bones_skipped % 100000))
        fprintf(stderr, "mad2-bones: skipped updateMatrixPalette ctx=%08x skipped=%lu\n", ctx, mad2_bones_skipped);
}
static void mad2_bones_init(void) {
    const char *e = getenv("MAD2_BONES_FIX"), *t = getenv("MAD2_BONES_TRACE");
    mad2_bones_off = e && *e == '0';
    mad2_bones_trace = t && *t && *t != '0';
    if (mad2_bones_trace)
        fprintf(stderr, "mad2-bones: fix %s\n", mad2_bones_off ? "off" : "on");
}
#endif
