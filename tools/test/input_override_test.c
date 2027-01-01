/* Headless tests for the XInput override transforms used by Chaos Mode's
 * input effects.  Compiles the real native_xinput.h layer code with stubs for
 * the rest of the runtime; no SDL device or game process is needed.
 *
 * cc -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections \
 *    -I source/third_party/include tools/test/input_override_test.c \
 *    -o /tmp/opencode/input_override_test -lm -ldl -lpthread
 */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;

static int mad2_env_on(const char *n) { (void)n; return 0; }
static int mad2_kb_used, mad2_pad_family, mad2_xi_pad_count, mad2_m1_pads, mad2_pad_or;
#define ICON_XBOX 0
#define ICON_PS 1
#define ICON_NINTENDO 2
static int mad2_touch_pad(u16 *m, s16 *ax, int used) { (void)m; (void)ax; (void)used; return 0; }
static struct { int nudge; } g_touch;
static struct { int enabled; } g_menu;
static struct { u16 b; s16 ly, ry; } mad2_ui_pad[4];
static unsigned long start_monotonic;
static void mad2_refresh_key_snapshot(void) {}
static int mad2_key_snapshot_down(int k) { (void)k; return 0; }
static int mad2_mirror_in_play(void) { return 0; }
static int mad2_ach_on(void) { return 0; }
static int mad2_menu_is_open(void) { return 0; }
typedef struct { int status; } ngc_result;
#define NGC_OK 0
static void *xrc_mem;
static ngc_result ngc_write(uintptr_t a, u32 b, const void *c, size_t n) {
    (void)a; (void)b; (void)c; (void)n;
    ngc_result r = { 1 };
    return r;
}

#include "../../source/runtime/native_xinput.h"

static int failures;

static void check_int(long got, long want, const char *what) {
    if (got != want) {
        failures++;
        fprintf(stderr, "FAIL: %s (got %ld, want %ld)\n", what, got, want);
    }
}

static u16 ld16(const u8 *p) { return (u16)(p[0] | ((u16)p[1] << 8)); }
static s16 lds16(const u8 *p) { return (s16)ld16(p); }
static void st16(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void state(u8 *gp, u16 buttons, s16 lx, s16 ly, s16 rx, s16 ry) {
    memset(gp, 0, 12);
    st16(gp, buttons);
    st16(gp + 4, (u16)lx);
    st16(gp + 6, (u16)ly);
    st16(gp + 8, (u16)rx);
    st16(gp + 10, (u16)ry);
}

static void test_reversal(void) {
    Mad2XiOverrideLayer ov = {0};
    u8 gp[12];
    state(gp, 0x1000 | 0x0001, 10000, -12000, 20000, -30000);

    ov.invert_lx = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), -10000, "invert_lx");
    check_int(lds16(gp + 6), -12000, "invert_lx keeps ly");
    check_int(lds16(gp + 8), 20000, "invert_lx keeps rx");
    check_int(ld16(gp), 0x1001, "invert_lx keeps buttons");

    state(gp, 0x1001, 10000, -12000, 20000, -30000);
    memset(&ov, 0, sizeof ov);
    ov.invert_ly = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), 10000, "invert_ly keeps lx");
    check_int(lds16(gp + 6), 12000, "invert_ly");
    check_int(lds16(gp + 8), 20000, "invert_ly keeps rx");

    state(gp, 0x1001, 10000, -12000, 20000, -30000);
    memset(&ov, 0, sizeof ov);
    ov.invert_rx = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), 10000, "invert_rx keeps lx");
    check_int(lds16(gp + 8), -20000, "invert_rx");

    state(gp, 0x1001, 10000, -12000, 20000, -30000);
    memset(&ov, 0, sizeof ov);
    ov.invert_ry = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 6), -12000, "invert_ry keeps ly");
    check_int(lds16(gp + 10), 30000, "invert_ry");

    /* Two selected axes invert together. */
    state(gp, 0x1001, 10000, -12000, 20000, -30000);
    memset(&ov, 0, sizeof ov);
    ov.invert_lx = 1; ov.invert_ry = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), -10000, "invert pair lx");
    check_int(lds16(gp + 6), -12000, "invert pair ly untouched");
    check_int(lds16(gp + 8), 20000, "invert pair rx untouched");
    check_int(lds16(gp + 10), 30000, "invert pair ry");
}

static void test_stick_limit(void) {
    Mad2XiOverrideLayer ov = {0};
    u8 gp[12];
    state(gp, 0x0010, 20000, -12000, 20000, -12000);
    ov.enable_scale_l = 1; ov.scale_l = 0.25f;
    ov.enable_scale_r = 1; ov.scale_r = 0.25f;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), 5000, "scale_l lx");
    check_int(lds16(gp + 6), -3000, "scale_l ly");
    check_int(lds16(gp + 8), 5000, "scale_r rx");
    check_int(lds16(gp + 10), -3000, "scale_r ry");
    check_int(ld16(gp), 0x0010, "scale keeps buttons");

    state(gp, 0x0010, 20000, -12000, 20000, -12000);
    memset(&ov, 0, sizeof ov);
    ov.enable_scale_l = 1; ov.scale_l = 0.25f;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), 5000, "left-only scale_l lx");
    check_int(lds16(gp + 6), -3000, "left-only scale_l ly");
    check_int(lds16(gp + 8), 20000, "left-only leaves right x");
    check_int(lds16(gp + 10), -12000, "left-only leaves right y");

    state(gp, 0x0010, 20000, -12000, 20000, -12000);
    memset(&ov, 0, sizeof ov);
    ov.enable_scale_r = 1; ov.scale_r = 0.25f;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(lds16(gp + 4), 20000, "right-only leaves left x");
    check_int(lds16(gp + 6), -12000, "right-only leaves left y");
    check_int(lds16(gp + 8), 5000, "right-only scale_r rx");
    check_int(lds16(gp + 10), -3000, "right-only scale_r ry");
}

static void test_swaps(void) {
    Mad2XiOverrideLayer ov = {0};
    u8 gp[12];
    state(gp, 0x1000 | 0x4000 | 0x0001, 0, 0, 0, 0);
    ov.swap_ab = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(ld16(gp), 0x2000 | 0x4000 | 0x0001, "swap_ab A->B, B unchanged, others kept");

    state(gp, 0x2000 | 0x8000, 0, 0, 0, 0);
    memset(&ov, 0, sizeof ov);
    ov.swap_ab = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(ld16(gp), 0x1000 | 0x8000, "swap_ab B->A");

    state(gp, 0x4000 | 0x2000, 0, 0, 0, 0);
    memset(&ov, 0, sizeof ov);
    ov.swap_xy = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(ld16(gp), 0x8000 | 0x2000, "swap_xy X->Y, B kept");

    state(gp, 0x8000 | 0x0001, 0, 0, 0, 0);
    memset(&ov, 0, sizeof ov);
    ov.swap_xy = 1;
    mad2_xi_apply_layer_gp(&ov, 0, gp);
    check_int(ld16(gp), 0x4000 | 0x0001, "swap_xy Y->X, D-pad kept");
}

static void test_stick_direction_disable(void) {
    /* For every one of the eight source directions, only that stick's axis
     * is zeroed in the blocked direction and the opposite direction stays. */
    const struct { u16 bit; int off, other_off, positive; const char *name; } cases[] = {
        { MAD2_XI_BLOCK_LEFT_UP, 6, 4, 1, "left up" },
        { MAD2_XI_BLOCK_LEFT_DOWN, 6, 4, 0, "left down" },
        { MAD2_XI_BLOCK_LEFT_LEFT, 4, 6, 0, "left left" },
        { MAD2_XI_BLOCK_LEFT_RIGHT, 4, 6, 1, "left right" },
        { MAD2_XI_BLOCK_RIGHT_UP, 10, 8, 1, "right up" },
        { MAD2_XI_BLOCK_RIGHT_DOWN, 10, 8, 0, "right down" },
        { MAD2_XI_BLOCK_RIGHT_LEFT, 8, 10, 0, "right left" },
        { MAD2_XI_BLOCK_RIGHT_RIGHT, 8, 10, 1, "right right" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        Mad2XiOverrideLayer ov = {0};
        u8 gp[12];
        state(gp, 0x1234, 15000, 16000, 17000, 18000);
        s16 push = (s16)((cases[i].positive ? 1 : -1) * 20000);
        st16(gp + cases[i].off, (u16)push);
        ov.block_stick_directions = cases[i].bit;
        mad2_xi_apply_layer_gp(&ov, 0, gp);
        check_int(lds16(gp + cases[i].off), 0, cases[i].name);
        check_int(lds16(gp + cases[i].other_off) != 0, 1, "disable keeps other axis");
        check_int(ld16(gp), 0x1234, "disable keeps buttons");

        /* Opposite direction is left alone. */
        memset(&ov, 0, sizeof ov);
        state(gp, 0, 0, 0, 0, 0);
        push = (s16)((cases[i].positive ? -1 : 1) * 20000);
        st16(gp + cases[i].off, (u16)push);
        ov.block_stick_directions = cases[i].bit;
        mad2_xi_apply_layer_gp(&ov, 0, gp);
        check_int(lds16(gp + cases[i].off), push, "disable opposite direction kept");
    }
}

static void test_button_pulses(void) {
    const u16 buttons[] = { 0x0010, 0x1000, 0x2000, 0x8000, 0x4000 };
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; i++) {
        Mad2XiOverrideLayer ov = {0};
        u8 gp[12];
        state(gp, 0x0001, 0, 0, 0, 0);
        ov.force_hold_buttons = buttons[i];
        mad2_xi_apply_layer_gp(&ov, 0, gp);
        check_int(ld16(gp), 0x0001 | buttons[i], "periodic pulse ORs button");
    }
}

static void test_targeting_and_composition(void) {
    u8 raw[12], gp[12];
    state(raw, 0x1000 | 0x0001, 20000, -12000, 20000, -12000);

    Mad2XiOverrideLayer ov = {0};
    ov.swap_ab = 1;
    u32 all = mad2_xi_add_override(-1, &ov);
    if (!all) { failures++; fprintf(stderr, "FAIL: add broadcast layer\n"); return; }
    for (u32 i = 0; i < 4; i++) {
        memcpy(gp, raw, sizeof gp);
        mad2_xi_apply_overrides(i, gp);
        check_int(ld16(gp), 0x2000 | 0x0001, "broadcast reaches every slot");
    }
    mad2_xi_remove_override(all);
    memcpy(gp, raw, sizeof gp);
    mad2_xi_apply_overrides(0, gp);
    check_int(ld16(gp), 0x1000 | 0x0001, "remove broadcast restores raw");

    Mad2XiOverrideLayer target = {0};
    target.invert_lx = 1;
    u32 h = mad2_xi_add_override(2, &target);
    if (!h) { failures++; fprintf(stderr, "FAIL: add targeted layer\n"); return; }
    for (u32 i = 0; i < 4; i++) {
        memcpy(gp, raw, sizeof gp);
        mad2_xi_apply_overrides(i, gp);
        check_int(lds16(gp + 4), i == 2 ? -20000 : 20000, "targeted player index");
    }
    mad2_xi_remove_override(h);

    /* Two layers compose in insertion order: inversion, then scaling both sticks. */
    Mad2XiOverrideLayer a = {0}, b = {0};
    a.invert_lx = 1;
    b.enable_scale_l = 1; b.scale_l = 0.25f;
    b.enable_scale_r = 1; b.scale_r = 0.25f;
    u32 ha = mad2_xi_add_override(-1, &a);
    u32 hb = mad2_xi_add_override(-1, &b);
    memcpy(gp, raw, sizeof gp);
    mad2_xi_apply_overrides(0, gp);
    check_int(lds16(gp + 4), -5000, "compose invert then scale lx");
    check_int(lds16(gp + 6), -3000, "compose others ly");
    check_int(lds16(gp + 8), 5000, "compose r x");
    check_int(lds16(gp + 10), -3000, "compose r y");
    mad2_xi_remove_override(ha);
    mad2_xi_remove_override(hb);
    memcpy(gp, raw, sizeof gp);
    mad2_xi_apply_overrides(0, gp);
    check_int(lds16(gp + 4), 20000, "remove all layers restores raw");
    check_int(ld16(gp), 0x1001, "remove all layers restores buttons");
}

int main(void) {
    test_reversal();
    test_stick_limit();
    test_swaps();
    test_stick_direction_disable();
    test_button_pulses();
    test_targeting_and_composition();
    if (failures) {
        fprintf(stderr, "%d input override check(s) failed\n", failures);
        return 1;
    }
    puts("input override checks passed");
    return 0;
}
