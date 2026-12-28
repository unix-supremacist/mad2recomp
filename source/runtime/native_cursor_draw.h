/* The pointer of native_cursor.h, drawn on top of the finished picture; after native_lua.h, whose table of textures it uses. */
#ifndef MAD2_NATIVE_CURSOR_DRAW_H
#define MAD2_NATIVE_CURSOR_DRAW_H
/* the game's thread, right before Present and in a scene of its own, and gone in the same frame in which the game hides its own:
 * a photo is a copy of the frame two later */
static void mad2_cursor_draw(u32 dev) {
    if (mad2_touch_screen() && !g_touch.mouse) return;      /* a finger needs no pointer; a real mouse does */
    static int slot = -1; static void *(*focus)(void); u32 w = g_menu.dev_w, h = g_menu.dev_h;
    if (!mad2_cur_on || !mad2_cur_px || w < 64 || h < 64) return;
    int over = mad2_menu_is_open() && g_menu.get_mouse_state; if (!over && (g_mouse_hidden || !g_ms.have || g_ms.w <= 0 || g_ms.h <= 0)) return;
    if (!focus && !(focus = (void *(*)(void))dlsym(mad2_native_sdl, "SDL_GetMouseFocus"))) return;
    if (!focus() && g_ms.padx == 0 && g_ms.pady == 0) return;                                  /* the mouse is somewhere else */
    if (slot < 0 || slot >= g_lua.ntex || !g_lua.tex[slot].used || strcmp(g_lua.tex[slot].path, ":pointer")) {
        for (slot = 0; slot < MAD2_LUA_MAX_TEXTURES && g_lua.tex[slot].used; slot++) {}
        if (slot >= MAD2_LUA_MAX_TEXTURES) { slot = -1; return; }
        Mad2LuaTex *t = g_lua.tex + slot; int n = mad2_cur_w * mad2_cur_h; memset(t, 0, sizeof *t); if (!(t->pixels = malloc((size_t)n * 4))) { slot = -1; return; }
        memcpy(t->pixels, mad2_cur_px, (size_t)n * 4);      /* both B,G,R,A */
        t->used = 1; t->w = mad2_cur_w; t->h = mad2_cur_h; strcpy(t->path, ":pointer"); if (slot >= g_lua.ntex) g_lua.ntex = slot + 1;
    }
    if (!g_lua.dev) g_lua.dev = dev;
    if (!mad2_lua_ensure_tex(slot)) return;
    float x, y;
    if (over) { g_menu.get_mouse_state(&x, &y); mad2_menu_mouse(&x, &y); }      /* the game does not read the mouse then */
    else { x = (g_ms.rx + g_ms.padx) * (float)w / g_ms.w; y = (g_ms.ry + g_ms.pady) * (float)h / g_ms.h; }
    x = floorf(x) - mad2_cur_hx - .5f; y = floorf(y) - mad2_cur_hy - .5f;      /* Direct3D 9: a point is half a step off its place */
    if ((s32)mad2_menu_dx_invoke(dev, 41, (u32[]){ dev }, 1) < 0) return;                      /* BeginScene */
    Mad2LuaHudState st; mad2_lua_begin_hud(dev, (int)w, (int)h, &st);
    mad2_lua_draw_tex_quad_raw(dev, g_lua.tex[slot].tex, x, y, (float)mad2_cur_w, (float)mad2_cur_h, 0, 0, 1, 1, 0xffffffffu);
    mad2_lua_end_hud(dev, &st);
    mad2_menu_dx_invoke(dev, 42, (u32[]){ dev }, 1);
}
#endif
