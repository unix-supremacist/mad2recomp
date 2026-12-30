/* Falling out of a level and non-number audio vectors, adapted from setLore's mad2patch v1.1
 * (MIT, licenses/mad2patch.txt).
 *
 * A figure with nothing below reports its ground at -1.7e38 (ActorRTLib 0x2e89). While it falls the
 * camera keeps using its jump height, but a fall that nothing stops ends where the level's physics
 * ends: there the figure hangs in the air, ViewportRTManager::jumpTargetCorrection receives the
 * -1.7e38 look-at height, and the camera subtracts infinity from infinity (ViewportRTLib 0x21d3).
 * Its position is then not a number, in the next level too, and FMOD divides by zero when it computes
 * the direction of a sound (fmod 0x7d20).
 *
 * Two guards:
 * 1. mad2_fall_height runs at jumpTargetCorrection before the original. If its look-at height is below
 *    -1e30 and the camera's figure is not in the air (+0x68 & 0x200), it takes the figure's own height
 *    (+0x64) instead, as the game does for something that is no figure. Finite look-at heights are
 *    left alone.
 * 2. mad2_fall_fmod_ears / mad2_fall_fmod_channel wrap FMOD's System::set3DListenerAttributes and
 *    Channel::set3DAttributes. If any supplied position, velocity, forward or up vector contains a
 *    NaN or infinity, the call returns FMOD_OK (0) without passing the numbers on. Null vectors and
 *    every finite vector pass through to the original.
 *
 * Switches: MAD2_FALL_FIX bit mask, default 3 (bit 1 = camera height, bit 2 = FMOD 3D input guard);
 * 0 turns both off. MAD2_FALL_TRACE=1 logs replacements and blocked FMOD calls.
 * Test only: MAD2_FALL_INJECT=1 makes the camera see the end of a 2890 m fall whenever its figure is
 * grounded: look-at height -1.7e38, figure height -2890 m and the jump-camera branch active (m+0x150).
 * With MAD2_FALL_FIX=0 the camera matrix becomes NaN in that step; with bit 1 it stays finite. */
#ifndef MAD2_NATIVE_FALLFIX_H
#define MAD2_NATIVE_FALLFIX_H
static struct {
    int init, camera, guard, trace, inject;
    u32 defview, info, look, actor;
    unsigned long fixed, injected, blocked_ears, blocked_channel;
} mad2_ff;

static int mad2_ff_ptr(u32 p, u32 n) {
    if (!p || p + n < p) return 0;
    if (p >= STACK_TOP - 0x04000000u && p + n <= STACK_TOP) return 1;
    return t60_ok(p, n);
}

static int mad2_ff_number(u32 p, int n) {
    if (!p) return 1;                                               /* FMOD's own default vector */
    if (!mad2_ff_ptr(p, (u32)n * 4u)) return 1;                    /* not ours to reject */
    for (int i = 0; i < n; i++)
        if ((rd32(p + 4u * (u32)i) & 0x7f800000u) == 0x7f800000u) return 0;
    return 1;
}

static void mad2_fall_init(void) {
    if (mad2_ff.init) return;
    mad2_ff.init = 1;
    const char *f = getenv("MAD2_FALL_FIX"), *t = getenv("MAD2_FALL_TRACE");
    unsigned fix = f && *f ? (unsigned)strtoul(f, NULL, 0) : 3u;
    mad2_ff.trace = t && *t && *t != '0' ? (atoi(t) ? atoi(t) : 1) : 0;
    const char *i = getenv("MAD2_FALL_INJECT");
    mad2_ff.inject = i && *i && *i != '0';
    mad2_ff.camera = (fix & 1u) != 0;
    mad2_ff.guard = (fix & 2u) != 0;
    if (mad2_ff.camera || mad2_ff.inject) {
        mad2_ff.defview = mad2_oob_export("ViewportInfoLib.dll",
            "?getDefaultViewport@ViewportInfo@TFBViewportInfo@Gap@@SAPAV123@XZ");
        mad2_ff.info = mad2_oob_export("ViewportInfoLib.dll",
            "?getCameraInfo@ViewportInfo@TFBViewportInfo@Gap@@QBEPAVCameraInfo@23@XZ");
        mad2_ff.look = mad2_oob_export("ViewportInfoLib.dll",
            "?getLookAt@CameraInfo@TFBViewportInfo@Gap@@QBEPAVMatrixMeasurement@TFBScriptInfo@3@XZ");
        mad2_ff.actor = mad2_oob_export("ActorInfoLib.dll",
            "?getGameActor@ActorInfo@TFBActorInfo@Gap@@QBEPAVgameActor@23@XZ");
        if (!mad2_ff.defview || !mad2_ff.info || !mad2_ff.look || !mad2_ff.actor) {
            mad2_ff.camera = mad2_ff.inject = 0;
            if (mad2_ff.trace)
                fprintf(stderr, "mad2-fall: camera lookups unavailable (viewport=%08x info=%08x look=%08x actor=%08x)\n",
                        mad2_ff.defview, mad2_ff.info, mad2_ff.look, mad2_ff.actor);
        }
    }
    if (mad2_ff.trace)
        fprintf(stderr, "mad2-fall: camera guard %s, FMOD guard %s%s\n",
                mad2_ff.camera ? "on" : "off", mad2_ff.guard ? "on" : "off",
                mad2_ff.inject ? ", test injection" : "");
}

/* Called from ViewportRTManager::jumpTargetCorrection (ViewportRTLib 0x25d0) at its entry:
 * ecx = manager, stack at esp has return, fresh, at (+8), was (+c). at is what the camera looks at. */
void mad2_fall_height(XCtx *c, u32 m, XEA_T esp) {
    mad2_fall_init();
    if (!mad2_ff.camera && !mad2_ff.inject) return;
    if (!c || !m || !mad2_ff_ptr(m, 0x68)) return;
    u32 at = rd32(esp + 8u);
    if (!mad2_ff_ptr(at, 12)) return;
    float y;
    memcpy(&y, xrc_mem + at + 4u, 4);
    int bad = y < -1e30f;
    if (!bad && !mad2_ff.inject) return;
    if (!mad2_ff.defview || !mad2_ff.info || !mad2_ff.look || !mad2_ff.actor) return;
    u32 sp = ((u32)c->esp - 0x800u) & ~15u;
    u32 v = call_guest(mad2_ff.defview, 0, 0, 0, 0, sp);
    u32 o = v ? call_guest_ecx(mad2_ff.info, v, 0, 0, 0, 0, sp) : 0;
    if (o) o = call_guest_ecx(mad2_ff.look, o, 0, 0, 0, 0, sp);
    if (o) o = call_guest_ecx(mad2_ff.actor, o, 0, 0, 0, 0, sp);
    if (!o || !mad2_ff_ptr(o, 0x6c)) return;
    if (rd32(o + 0x68u) & 0x200u) return;   /* in the air: leave it */
    if (mad2_ff.inject) {
        float low = -2890.0f, t = 0.0166f;
        u32 lb, tb;
        memcpy(&lb, &low, 4); memcpy(&tb, &t, 4);
        wr32(m + 0x64u, lb);
        wr32(m + 0x150u, tb);
        if (!bad) {
            float f = -1.7e38f;
            u32 fb;
            memcpy(&fb, &f, 4);
            wr32(at + 4u, fb);
            y = f;
            bad = 1;
            mad2_ff.injected++;
            if (mad2_ff.trace && (mad2_ff.injected <= 4 || mad2_ff.injected % 600u == 0))
                fprintf(stderr, "mad2-fall: test injected look-at %.3g (injected=%lu)\n", y, mad2_ff.injected);
        }
    }
    if (!bad || !mad2_ff.camera) return;
    u32 hb = rd32(m + 0x64u);
    float h;
    memcpy(&h, &hb, 4);
    wr32(at + 4u, hb);
    mad2_ff.fixed++;
    if (mad2_ff.trace && (mad2_ff.fixed <= 4 || mad2_ff.fixed % 600u == 0))
        fprintf(stderr, "mad2-fall: camera look-at %.3g -> figure height %.3g (fixed=%lu)\n", y, h, mad2_ff.fixed);
}

int mad2_fall_fmod_ears(XCtx *c, XEA_T esp) {
    (void)c;
    mad2_fall_init();
    if (!mad2_ff.guard) return 0;
    u32 at = rd32(esp + 0xcu), speed = rd32(esp + 0x10u),
        ahead = rd32(esp + 0x14u), up = rd32(esp + 0x18u);
    if (mad2_ff_number(at, 3) && mad2_ff_number(speed, 3) &&
        mad2_ff_number(ahead, 3) && mad2_ff_number(up, 3)) return 0;
    mad2_ff.blocked_ears++;
    if (mad2_ff.trace && (mad2_ff.blocked_ears <= 4 || mad2_ff.blocked_ears % 600u == 0))
        fprintf(stderr, "mad2-fall: blocked FMOD listener at=%08x speed=%08x ahead=%08x up=%08x (blocked=%lu)\n",
                at, speed, ahead, up, mad2_ff.blocked_ears);
    return 1;
}

int mad2_fall_fmod_channel(XCtx *c, XEA_T esp) {
    (void)c;
    mad2_fall_init();
    if (!mad2_ff.guard) return 0;
    u32 at = rd32(esp + 8u), speed = rd32(esp + 0xcu);
    if (mad2_ff_number(at, 3) && mad2_ff_number(speed, 3)) return 0;
    mad2_ff.blocked_channel++;
    if (mad2_ff.trace && (mad2_ff.blocked_channel <= 4 || mad2_ff.blocked_channel % 600u == 0))
        fprintf(stderr, "mad2-fall: blocked FMOD channel at=%08x speed=%08x (blocked=%lu)\n",
                at, speed, mad2_ff.blocked_channel);
    return 1;
}
#endif
