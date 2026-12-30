/* Car or golf ball outside the physics box, adapted from setLore's mad2patch v1.1
 * (MIT, licenses/mad2patch.txt).
 *
 * Every level's physics has a box about 256 m larger than the level. A rigid body
 * that leaves it is taken out of the physics world by the border callback
 * (TfbHavokLibrary 0x25250 -> 0x2b6c0/0x70090 clears the body's world pointer at
 * body+8), but its own step (0x2c8d0) goes on and asks the body for that world:
 * 0x6ebb0 reads address 8 and crashes (from 0x2cb1c). Adapt mad2patch v1.1:
 * before that step (0x2c8d0), when t > 0, this and its body (+0xc) exist, this+8
 * is present and the body's world (+8) is missing, return 0 as the step already
 * does for a missing body. Figures on foot are not affected.
 *
 * Switches: MAD2_BODY_FIX=0 turns the guard off; MAD2_BODY_TRACE=1 logs skipped
 * steps. */
#ifndef MAD2_NATIVE_BODYWORLD_H
#define MAD2_NATIVE_BODYWORLD_H
static struct {
    int init, on, trace;
    unsigned long skipped;
} mad2_bw;

static void mad2_bodyworld_init(void) {
    if (mad2_bw.init) return;
    mad2_bw.init = 1;
    const char *f = getenv("MAD2_BODY_FIX"), *t = getenv("MAD2_BODY_TRACE");
    mad2_bw.on = !(f && *f == '0');
    mad2_bw.trace = t && *t && *t != '0' ? (atoi(t) ? atoi(t) : 1) : 0;
    if (mad2_bw.trace)
        fprintf(stderr, "mad2-bodyworld: guard %s\n", mad2_bw.on ? "on" : "off");
}

static int mad2_bw_ptr(u32 p, u32 n) {
    if (!p || p + n < p) return 0;
    if (p >= STACK_TOP - 0x04000000u && p + n <= STACK_TOP) return 1;
    return t60_ok(p, n);
}

/* Called from the entry of TfbHavokLibrary 0x2c8d0
 * (source/patches/TfbHavokLibrary.bodyworld.edit) with its guest esp (return
 * address at +0, t at +4) and this at ecx. */
int mad2_bodyworld_skip(XEA_T esp, u32 self) {
    mad2_bodyworld_init();
    if (!mad2_bw.on) return 0;
    if (!mad2_bw_ptr(self, 0x10u)) return 0;
    u32 tb = rd32((u32)esp + 4u);
    float t;
    memcpy(&t, &tb, 4);
    if (!(t > 0)) return 0;
    u32 body = rd32(self + 0xcu);
    if (!body || !rd32(self + 8u) || !mad2_bw_ptr(body, 0xcu)) return 0;
    if (rd32(body + 8u)) return 0;
    mad2_bw.skipped++;
    if (mad2_bw.trace && (mad2_bw.skipped <= 4 || mad2_bw.skipped % 600u == 0))
        fprintf(stderr, "mad2-bodyworld: skipped step t=%.6g self=%08x body=%08x (skipped=%lu)\n",
                t, self, body, mad2_bw.skipped);
    return 1;
}
#endif
