/* FSR, XeSS, DLSS: the upscaler takes the place of TAA and FSR 1. It lives in our Direct3D 11 library (source/d3d9on11/upscale.h), and only in the 64-bit one for Windows; without it, or if it cannot,
 * the picture goes the usual way. MAD2_UPSCALER=fsr|xess|dlss|copy (copy: through Direct3D 12 and back, a test), MAD2_UPSCALER_DIR, MAD2_UPSCALER_VIEW=1 shows the motion vectors. */
#include "../d3d9on11/mad2_upscale.h"
static char up_name[48];      /* what draws now, for the menu; empty = nothing */
#if defined(_WIN32) && defined(MAD2_HOST64)
static int up_draw(const float *m, int history, u32 moved)
{
    static int asked, view; static Mad2UpscaleFn fn; static double last;
    if (!asked) { asked = 1; const char *e = getenv("MAD2_UPSCALER_VIEW"); view = e && *e == '1'; fn = mad2_native_dxvk ? (Mad2UpscaleFn)(void *)dlsym(mad2_native_dxvk, "mad2_upscale") : NULL; if (!fn) fprintf(stderr, "mad2-gfx: the upscaler needs the renderer Direct3D 11\n"); }
    if (!fn) { mad2_gfx.up = 0; return 0; }
    Mad2Upscale u; memset(&u, 0, sizeof u); u.size = sizeof u; u.kind = (unsigned)mad2_gfx.up; u.color = d9_host(mad2_gfx.color.tex); u.depth = d9_host(mad2_gfx.dstex); u.moved = moved ? d9_host(moved) : NULL; u.out = d9_host(mad2_gfx.full.surf);
    u.rw = (unsigned)mad2_gfx.rw; u.rh = (unsigned)mad2_gfx.rh; u.w = (unsigned)mad2_gfx.w; u.h = (unsigned)mad2_gfx.h; memcpy(u.reproject, m, sizeof u.reproject); u.jx = mad2_gfx.jx * mad2_gfx.rw / 2; u.jy = -mad2_gfx.jy * mad2_gfx.rh / 2; u.view = (unsigned)view;
    static int flip = -1; if (flip < 0) { const char *e = getenv("MAD2_UPSCALER_FLIP"); flip = e ? atoi(e) : 0; } if (flip & 1) u.jx = -u.jx; if (flip & 2) u.jy = -u.jy;      /* a test: the wrong offsets have to look worse */
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); double now = ts.tv_sec * 1e3 + ts.tv_nsec * 1e-6; u.ms = (float)(now - last); last = now; if (u.ms < .5f || u.ms > 200) u.ms = 16.7f;
    u.reset = !history; u.nearz = .1f; u.farz = 1000; u.fov = 1;
    if (mad2_gfx.have_vp) {      /* near, far and the angle from the camera's matrix (points are rows): z = A * depth + B */
        const double *v = mad2_gfx.vpm; double ww = v[3] * v[3] + v[7] * v[7] + v[11] * v[11], A = ww > 0 ? (v[2] * v[3] + v[6] * v[7] + v[10] * v[11]) / ww : 0, B = v[14] - A * v[15], y = sqrt((v[1] * v[1] + v[5] * v[5] + v[9] * v[9]) / (ww > 0 ? ww : 1));
        if (A > 0 && B < 0 && y > 0) { u.nearz = (float)(-B / A); u.farz = A > 1.000001 ? (float)(B / (1 - A)) : 1e6f; u.fov = (float)(2 * atan(1 / y)); }
        static int said; if (!said++) fprintf(stderr, "mad2-gfx: camera near %.3f far %.1f angle %.1f\n", u.nearz, u.farz, u.fov * 57.2958);
    }
    const char *n = fn(d9_host(mad2_gfx.dev), &u); snprintf(up_name, sizeof up_name, "%s", n ? n : ""); if (!n) mad2_gfx.up = 0; return n != NULL;
}
#else
static int up_draw(const float *m, int history, u32 moved) { (void)m; (void)history; (void)moved; fprintf(stderr, "mad2-gfx: the upscaler is only in the 64-bit Windows program\n"); mad2_gfx.up = 0; return 0; }
#endif
