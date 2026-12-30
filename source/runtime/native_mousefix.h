/* Mouse look at any picture rate, adapted from setLore's mad2patch v1.1
 * (MIT, licenses/mad2patch.txt).
 *
 * igDisplay igWin32KeyboardMouseController::getEvents (0x2a00a720) copies the DirectInput
 * mouse movement since the previous call into numbers 6 and 7 of the list at
 * controller+0x18c. ViewportRTLib::update (0x9a5b..0x9e30) turns the camera by
 * 0.0010472*pi per count of that step, and only when one of the two numbers is greater
 * than 5; smaller values are ignored and the camera follows the player instead.
 *
 * With the fixed logic rate (native_tick60.h) the steps do not come evenly: at 75 fps
 * one step gets the movement of two pictures and the next little or none. As in
 * mad2patch, each step gets the movement of its own step interval in whole counts and
 * the rest waits for the next step. In the normal one-step-per-picture way of running,
 * a high picture rate leaves slow movements under the 5-count dead zone. There the same
 * allocation runs at a virtual 60 Hz when the picture rate is above 60; movements larger
 * than the dead zone already pass every picture untouched, so fast camera motion at a
 * high rate stays smooth. At 60 fps and below the numbers pass through untouched.
 *
 * Switches: MAD2_MOUSE_FIX=0 turns both off; MAD2_MOUSE_TRACE=1 logs allocations.
 * Not tried with a real mouse on Windows, the phone or Xbox. */
#ifndef MAD2_NATIVE_MOUSEFIX_H
#define MAD2_NATIVE_MOUSEFIX_H

static struct {
    int init, on, trace, in_tick, fixed, highfps;
    float share;
    double virt_base;
    int virt_have;
    float rest[2];       /* fractional counts kept for the next step, whole counts only go out */
    float pend[2];       /* whole counts held for the next 60 Hz step in normal mode */
    unsigned long calls, fixed_steps, normal_pulses, normal_passes, normal_held;
    char last_mode;
    float last_in[2], last_out[2], last_share;
} mad2_mf;

static double mad2_mf_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void mad2_mf_init(void) {
    if (mad2_mf.init) return;
    mad2_mf.init = 1;
    const char *f = getenv("MAD2_MOUSE_FIX"), *t = getenv("MAD2_MOUSE_TRACE");
    mad2_mf.on = !(f && *f == '0');
    mad2_mf.trace = t && *t && *t != '0' ? (atoi(t) ? atoi(t) : 1) : 0;
    mad2_mf.share = 1;
    mad2_mf.last_mode = '-';
    if (mad2_mf.trace)
        fprintf(stderr, "mad2-mousefix: control %s\n", mad2_mf.on ? "on" : "off");
}

static int mad2_mf_ptr(u32 p, u32 n) {
    if (!p || p + n < p) return 0;
    if (p >= STACK_TOP - 0x04000000u && p + n <= STACK_TOP) return 1;
    return t60_ok(p, n);
}

static void mad2_mf_trace(char mode, const float in[2], const float out[2], float share) {
    if (!mad2_mf.trace) return;
    mad2_mf.last_mode = mode;
    mad2_mf.last_in[0] = in[0]; mad2_mf.last_in[1] = in[1];
    mad2_mf.last_out[0] = out[0]; mad2_mf.last_out[1] = out[1];
    mad2_mf.last_share = share;
}

static void mad2_mf_summary(void) {
    if (!mad2_mf.trace || (mad2_mf.calls & 15u) != 0) return;
    fprintf(stderr, "mad2-mousefix: calls=%lu mode=%c share=%.3f in=%.1f,%.1f out=%.1f,%.1f "
            "rest=%.2f,%.2f pend=%.1f,%.1f fixed=%lu pulse=%lu pass=%lu held=%lu\n",
            mad2_mf.calls, mad2_mf.last_mode ? mad2_mf.last_mode : '-', mad2_mf.last_share,
            mad2_mf.last_in[0], mad2_mf.last_in[1], mad2_mf.last_out[0], mad2_mf.last_out[1],
            mad2_mf.rest[0], mad2_mf.rest[1], mad2_mf.pend[0], mad2_mf.pend[1],
            mad2_mf.fixed_steps, mad2_mf.normal_pulses, mad2_mf.normal_passes, mad2_mf.normal_held);
}

static void mad2_mf_flush(float out[2]) {
    for (int i = 0; i < 2; i++) {
        int whole = (int)mad2_mf.rest[i];
        out[i] += mad2_mf.pend[i] + (float)whole;
        mad2_mf.rest[i] -= (float)whole;
        mad2_mf.pend[i] = 0;
    }
}

/* Called by native_tick60.h before and after an engine step. fixed=1: allocate one
 * step interval (share = elapsed / step) in whole counts; fixed=0, highfps=1: normal
 * one-step-per-picture mode with the virtual 60 Hz allocation; otherwise pass through. */
static void mad2_mouse_tick_begin(int fixed, double share, int highfps) {
    mad2_mf_init();
    mad2_mf.in_tick = 1;
    mad2_mf.fixed = fixed != 0;
    mad2_mf.highfps = highfps != 0;
    if (!(share >= 1.0)) share = 1.0;
    if (share > 16.0) share = 16.0;
    mad2_mf.share = (float)share;
    if (fixed) {
        for (int i = 0; i < 2; i++) { mad2_mf.rest[i] += mad2_mf.pend[i]; mad2_mf.pend[i] = 0; }
        mad2_mf.virt_have = 0;
    } else if (!highfps) {
        mad2_mf.virt_have = 0;
    }
}

static void mad2_mouse_tick_end(void) {
    mad2_mf.in_tick = 0;
}

/* Called after igDisplay igWin32KeyboardMouseController::getEvents (0x2a00a720) with
 * its this pointer. The original has just written the DirectInput deltas into numbers
 * 6 and 7 of the controller's igStruct list (+0x18c). */
static void mad2_mouse_after(u32 self) {
    mad2_mf_init();
    mad2_mf.calls++;
    mad2_mf_summary();
    if (!mad2_mf.on || !self || !mad2_mf_ptr(self, 0x190u)) return;
    u32 l = rd32(self + 0x18cu);
    if (!l || !mad2_mf_ptr(l, 0x18u) || (s32)rd32(l + 8u) < 8) return;
    u32 arr = rd32(l + 0x14u);
    if (!arr || !mad2_mf_ptr(arr, 0x20u)) return;
    float *v = (float *)(xrc_mem + arr) + 6;
    float in[2] = { v[0], v[1] }, out[2] = { in[0], in[1] };
    if (!isfinite(in[0]) || !isfinite(in[1])) return;

    if (mad2_mf.in_tick && mad2_mf.fixed) {
        float share = mad2_mf.share;
        if (!(share >= 1.0f)) share = 1.0f;
        for (int i = 0; i < 2; i++) {
            mad2_mf.rest[i] += in[i];
            float q = mad2_mf.rest[i] / share;
            if (q > 1e9f) q = 1e9f;
            if (!(q >= -1e9f)) q = q != q ? 0.0f : -1e9f;
            out[i] = (float)(int)q;
            mad2_mf.rest[i] -= out[i];
        }
        v[0] = out[0]; v[1] = out[1];
        mad2_mf.fixed_steps++;
        mad2_mf_trace('f', in, out, share);
        return;
    }

    if (!(mad2_mf.in_tick && mad2_mf.highfps)) {
        if (mad2_mf.pend[0] != 0 || mad2_mf.pend[1] != 0 ||
            (int)mad2_mf.rest[0] != 0 || (int)mad2_mf.rest[1] != 0) {
            mad2_mf_flush(out);
            v[0] = out[0]; v[1] = out[1];
            mad2_mf.normal_passes++;
            mad2_mf_trace('n', in, out, 1);
        } else {
            mad2_mf.last_mode = 'r';   /* 60 fps and below: untouched */
            mad2_mf.last_in[0] = in[0]; mad2_mf.last_in[1] = in[1];
            mad2_mf.last_out[0] = out[0]; mad2_mf.last_out[1] = out[1];
            mad2_mf.last_share = 1;
        }
        return;
    }

    /* Large movements already pass the 5-count dead zone every picture: leave them
     * smooth and flush any counts held for the next 60 Hz step. */
    if (fabsf(in[0]) > 5.0f || fabsf(in[1]) > 5.0f) {
        mad2_mf_flush(out);
        mad2_mf.virt_have = 0;
        v[0] = out[0]; v[1] = out[1];
        mad2_mf.normal_passes++;
        mad2_mf_trace('p', in, out, 1);
        return;
    }

    double t = mad2_mf_now(), step = 1.0 / 60.0;
    if (!mad2_mf.virt_have) { mad2_mf.virt_have = 1; mad2_mf.virt_base = t; }
    double delta = t - mad2_mf.virt_base;
    if (delta < step) {
        mad2_mf.pend[0] += in[0]; mad2_mf.pend[1] += in[1];
        out[0] = out[1] = 0;
        v[0] = out[0]; v[1] = out[1];
        mad2_mf.normal_held++;
        mad2_mf_trace('h', in, out, 1);
        return;
    }
    if (delta < 3.0 * step) {
        double share = delta / step;
        if (share < 1.0) share = 1.0;
        if (share > 16.0) share = 16.0;
        mad2_mf.virt_base += step;
        for (int i = 0; i < 2; i++) { mad2_mf.rest[i] += mad2_mf.pend[i] + in[i]; mad2_mf.pend[i] = 0; }
        for (int i = 0; i < 2; i++) {
            float q = mad2_mf.rest[i] / (float)share;
            if (q > 1e9f) q = 1e9f;
            if (!(q >= -1e9f)) q = q != q ? 0.0f : -1e9f;
            out[i] = (float)(int)q;
            mad2_mf.rest[i] -= out[i];
        }
        v[0] = out[0]; v[1] = out[1];
        mad2_mf.normal_pulses++;
        mad2_mf_trace('s', in, out, (float)share);
        return;
    }
    /* A long picture gap: give the step everything now, as the game does at low fps. */
    mad2_mf_flush(out);
    mad2_mf.virt_base = t;
    mad2_mf.virt_have = 1;
    v[0] = out[0]; v[1] = out[1];
    mad2_mf.normal_passes++;
    mad2_mf_trace('l', in, out, 1);
}
#endif
