/* The size of the picture. It starts as MAD2_WINDOW_SIZE. In a window it follows the window: the shape at once (the aspect of the world and the canvas of the displays come from the real window, the
 * finished picture is stretched over it meanwhile), and when the window has kept a size for a moment the engine makes its picture that big, by the way it has for that: igWin32Window::setSize asks for
 * the client area, resets the device and sets the viewport, and windowResize of the event dispatcher tells the renderers (water, screen effects, displays). The game's own video
 * options (System::changeVideoSettings) ask for a size with mad2_view_ask(): the window takes it and the picture follows; a desktop that refuses gets a picture of that size over the window as it is. In the full screen modes the picture keeps the size that was chosen and is stretched over the monitor.
 * MAD2_TEST_RESIZE="picture:WxH;..." changes the window's size for tests, MAD2_VIEW_FOLLOW=0 keeps the size of the picture. */
#ifndef NATIVE_VIEW_H
#define NATIVE_VIEW_H
static struct { int init, w, h, ww, wh, tw, th, follow, busy, aw, ah, own, hw, hh; double since, asked; unsigned made; } mad2_view;      /* w, h: the picture; ww, wh: the window; tw, th: a size that is waiting since `since`; aw, ah: asked for by the game's
 * video options at `asked` (own = 1: the list of sizes there is ours); hw, hh: the window did not take that size, the picture has it all the same while the window stays like this */
static double view_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void mad2_native_window_size(int *w, int *h) {      /* the picture's */
    if (!mad2_view.init) {
        int a = 0, b = 0, x = 1024, y = 768; const char *s = getenv("MAD2_WINDOW_SIZE"), *f = getenv("MAD2_VIEW_FOLLOW");
        if (s && sscanf(s, "%dx%d", &a, &b) == 2 && a >= 320 && b >= 240 && a <= 7680 && b <= 4320) { x = a; y = b; }
        mad2_view.w = x; mad2_view.h = y; mad2_view.follow = !(f && *f == '0'); __sync_synchronize(); mad2_view.init = 1;
    }
    *w = mad2_view.w; *h = mad2_view.h;
}
static float mad2_view_aspect(void) {
    int w = mad2_view.ww, h = mad2_view.wh; if (w < 64 || h < 64) mad2_native_window_size(&w, &h);
    return h > 0 ? (float)w / (float)h : 0.f;
}
#endif
