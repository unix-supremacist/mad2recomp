/* The game's mouse pointer. The game never draws one: igDisplay registers its window class with LoadCursorA(exe, 1000) and shows or hides the
 * system pointer with ShowCursor. LoadCursorA is a stand-in here, so the picture is read from the program file (MAD2_EXE_IMAGE: RT_GROUP_CURSOR 1000
 * -> RT_CURSOR, a 32x32 256-colour DIB with a mask). It is drawn on top of the finished picture (native_cursor_draw.h, after the recomp's menu) and the
 * system pointer is hidden over the window: a picture given to SDL goes through XWayland and the compositor to the graphics card once, and on the
 * user's desktop it sometimes became one solid colour there, which nothing here can see or repair.
 * mad2_cursor_apply is called from the serialized SDL service point only (it talks to X).
 * MAD2_CURSOR=system gives the picture to SDL as before, MAD2_CURSOR=0 keeps the desktop's own arrow. */
#ifndef MAD2_NATIVE_CURSOR_H
#define MAD2_NATIVE_CURSOR_H

static struct { unsigned char *d; size_t n; u32 lfanew, rsrc; int ns; u32 sec; } mad2_cur_pe;
static u32 mad2_cur_r32(size_t o) { u32 v = 0; if (o + 4 <= mad2_cur_pe.n) memcpy(&v, mad2_cur_pe.d + o, 4); return v; }
static u32 mad2_cur_r16(size_t o) { return mad2_cur_r32(o) & 0xffffu; }
static u32 mad2_cur_off(u32 rva) {
    for (int i = 0; i < mad2_cur_pe.ns; i++) {
        u32 h = mad2_cur_pe.sec + 40u * (u32)i, va = mad2_cur_r32(h + 12), rs = mad2_cur_r32(h + 16);
        if (rva >= va && rva - va < rs) return rva - va + mad2_cur_r32(h + 20);
    }
    return 0;
}
/* resource type/id (first language) -> file offset, 0 = not there */
static u32 mad2_cur_res(u32 type, u32 id, u32 *size) {
    u32 b = mad2_cur_pe.rsrc, o = b, want[3] = { type, id, 0 };
    for (int lv = 0; lv < 3; lv++) {
        u32 nn = mad2_cur_r16(o + 12), ni = mad2_cur_r16(o + 14), hit = 0;
        for (u32 i = 0; i < nn + ni && i < 4096; i++) {
            u32 e = o + 16 + 8 * i, k = mad2_cur_r32(e), v = mad2_cur_r32(e + 4);
            if (lv < 2 && k != want[lv]) continue;
            if ((v >> 31) != (lv < 2)) continue;
            hit = b + (v & 0x7fffffffu); break;
        }
        if (!hit) return 0;
        o = hit;
    }
    *size = mad2_cur_r32(o + 4);
    return mad2_cur_off(mad2_cur_r32(o));
}
/* 32-bit ARGB picture of cursor group `group`; NULL when the file has none we can read */
static u32 *mad2_cur_load(const char *path, u32 group, int *w, int *h, int *hx, int *hy) {
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return NULL;
    u32 *px = NULL; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    if (n > 0x400 && n < 64 << 20 && (mad2_cur_pe.d = malloc((size_t)n)) && fread(mad2_cur_pe.d, 1, (size_t)n, f) == (size_t)n) {
        mad2_cur_pe.n = (size_t)n; u32 pe = mad2_cur_r32(0x3c), sz = 0;
        mad2_cur_pe.ns = (int)mad2_cur_r16(pe + 6); mad2_cur_pe.sec = pe + 24 + mad2_cur_r16(pe + 20);
        mad2_cur_pe.rsrc = mad2_cur_off(mad2_cur_r32(pe + 24 + 112));
        u32 g = mad2_cur_pe.rsrc ? mad2_cur_res(12, group, &sz) : 0;
        u32 c = g && sz >= 20 ? mad2_cur_res(1, mad2_cur_r16(g + 18), &sz) : 0;
        if (c && sz > 44) {
            *hx = (int)mad2_cur_r16(c); *hy = (int)mad2_cur_r16(c + 2);
            u32 dib = c + 4, W = mad2_cur_r32(dib + 4), H = mad2_cur_r32(dib + 8) / 2, bpp = mad2_cur_r16(dib + 14), used = mad2_cur_r32(dib + 32);
            u32 pal = dib + mad2_cur_r32(dib), np = bpp <= 8 ? (used ? used : 1u << bpp) : 0, bits = pal + 4 * np, st = (W * bpp + 31) / 32 * 4, ms = (W + 31) / 32 * 4;
            if (W && H && W <= 256 && H <= 256 && (bpp == 1 || bpp == 4 || bpp == 8 || bpp == 24 || bpp == 32) &&
                (size_t)bits + (size_t)H * (st + ms) <= mad2_cur_pe.n && (px = calloc((size_t)W * H, 4))) {
                for (u32 y = 0; y < H; y++) for (u32 x = 0; x < W; x++) {
                    u32 row = bits + (H - 1 - y) * st, mrow = bits + H * st + (H - 1 - y) * ms, rgb;
                    if (bpp <= 8) { u32 by = mad2_cur_r32(row + x * bpp / 8) & 0xff, ix = by >> (8 - bpp - (x * bpp) % 8) & ((1u << bpp) - 1); rgb = mad2_cur_r32(pal + 4 * ix); }
                    else rgb = mad2_cur_r32(row + x * bpp / 8);
                    u32 clear = (mad2_cur_r32(mrow + x / 8) & 0xff) >> (7 - x % 8) & 1;
                    px[y * W + x] = clear ? 0 : 0xff000000u | (rgb & 0xffffffu);
                }
                *w = (int)W; *h = (int)H;
            }
        }
    }
    free(mad2_cur_pe.d); memset(&mad2_cur_pe, 0, sizeof mad2_cur_pe); fclose(f);
    return px;
}
static u32 *mad2_cur_px; static int mad2_cur_w, mad2_cur_h, mad2_cur_hx, mad2_cur_hy;      /* set once, before mad2_cur_on */
static volatile int mad2_cur_on;               /* 1 = draw it now */
/* visible: what the game (or the open overlay) wants */
static void mad2_cursor_apply(int visible) {
    static int st = -1, shown = -1; static bool (*show)(void), (*hide)(void);
    if (!mad2_native_window || !mad2_native_sdl || st == 0) return;
    if (st < 0) {
        const char *e = getenv("MAD2_CURSOR"); st = 1;
        show = (bool (*)(void))dlsym(mad2_native_sdl, "SDL_ShowCursor"); hide = (bool (*)(void))dlsym(mad2_native_sdl, "SDL_HideCursor");
        void *(*surf)(int, int, u32, void *, int) = (void *(*)(int, int, u32, void *, int))dlsym(mad2_native_sdl, "SDL_CreateSurfaceFrom");
        void *(*mk)(void *, int, int) = (void *(*)(void *, int, int))dlsym(mad2_native_sdl, "SDL_CreateColorCursor");
        bool (*set)(void *) = (bool (*)(void *))dlsym(mad2_native_sdl, "SDL_SetCursor");
        int w, h, hx, hy; u32 *px = e && !strcmp(e, "0") ? NULL : mad2_cur_load(getenv("MAD2_EXE_IMAGE"), 1000, &w, &h, &hx, &hy);
        if (px && hide && !(e && !strcmp(e, "system"))) {
            mad2_cur_w = w; mad2_cur_h = h; mad2_cur_hx = hx; mad2_cur_hy = hy; mad2_cur_px = px; st = 2;
            fprintf(stderr, "mad2-input: game mouse pointer loaded from the program file, drawn in the picture\n");
        }
        if (st == 2) goto ready;
        void *s = px && surf && mk && set ? surf(w, h, 0x16362004u /* ARGB8888 */, px, w * 4) : NULL, *c = s ? mk(s, hx, hy) : NULL;
        int ok = c && set(c);   /* surface and pixels stay alive with the cursor */
        fprintf(stderr, "mad2-input: game mouse pointer %s\n", ok ? "loaded from the program file" : "not available, using the desktop's");
        if (!show || !hide) { st = 0; return; }
    }
ready:
    if (st == 2) { mad2_cur_on = visible; if (shown != 0) { shown = 0; hide(); } return; }
    if (visible != shown) { shown = visible; if (visible) show(); else hide(); }
}
#endif
