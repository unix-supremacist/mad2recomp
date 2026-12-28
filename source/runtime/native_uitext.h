/* Lettering at the size it is seen: a part of DejaVu Sans, drawn into a texture for the height of the picture, one dot of it on one dot of the screen. Used by the menu (native_menu.h) and by the notices
 * (native_achievements.h). Behind nuklear.h, whose font maker it uses. */
#ifndef NATIVE_UITEXT_H
#define NATIVE_UITEXT_H
#include "native_uifont.h"
static const nk_rune ui_range_all[] = { 0x20, 0x7e, 0xa0, 0x17f, 0x400, 0x45f, 0x2013, 0x2026, 0 }, ui_range_latin[] = { 0x20, 0x7e, 0xa0, 0x17f, 0x2013, 0x2026, 0 };
static struct nk_font *ui_font_add(struct nk_font_atlas *a, int bold, float px) {
    struct nk_font_config c = nk_font_config(px); c.oversample_h = c.oversample_v = 1; c.pixel_snap = nk_true; c.range = bold ? ui_range_latin : ui_range_all; c.fallback_glyph = '?';
    return bold ? nk_font_atlas_add_from_memory(a, (void *)mad2_ttf_bold, sizeof mad2_ttf_bold, px, &c) : nk_font_atlas_add_from_memory(a, (void *)mad2_ttf_sans, sizeof mad2_ttf_sans, px, &c);
}
/* The cup of the achievements, n x n dots, white with an edge as smooth as the dots allow; the light on its left side is in it. */
static int ui_cup_in(float x, float y) {      /* 0..1 each way */
    float dx = x - .5f, ax = dx < 0 ? -dx : dx;
    if (y < .07f) return 0;
    if (y < .15f) return ax < .31f;                                                                    /* rim */
    if (y < .58f) { float t = (y - .15f) / .43f, w = .27f * sqrtf(1 - t * t * .93f); if (ax < w) return 1; }      /* bowl */
    { float ex = (ax - .285f) / .165f, ey = (y - .285f) / .15f, ix = (ax - .285f) / .10f, iy = (y - .285f) / .09f; if (ax > .2f && ex * ex + ey * ey < 1 && ix * ix + iy * iy > 1) return 1; }      /* handles */
    if (y >= .55f && y < .76f) return ax < .05f + (y > .70f ? (y - .70f) * .9f : 0);                    /* stem */
    if (y >= .76f && y < .83f) return ax < .155f;
    return y >= .83f && y < .93f && ax < .225f;                                                        /* foot */
}
static void ui_cup(unsigned char *px, int n) {
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        int in = 0; for (int s = 0; s < 64; s++) in += ui_cup_in((x + (s % 8 + .5f) / 8) / n, (y + (s / 8 + .5f) / 8) / n);
        float u = (x + .5f) / n, v = (y + .5f) / n, l = u < .5f ? 1 : 1 - (u - .5f) * .75f; if (v < .55f && u > .3f && u < .38f && v > .18f) l = 1.0f; else l *= .9f;
        unsigned char *p = px + (y * n + x) * 4; p[0] = p[1] = p[2] = (unsigned char)(255 * l); p[3] = (unsigned char)(in * 255 / 64);
    }
}
#endif
