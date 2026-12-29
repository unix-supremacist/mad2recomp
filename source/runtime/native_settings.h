/* native_settings.h - the page "Settings" of the recomp menu, for devices without the launcher (Android): what the launcher offers on a PC.
 * There when MAD2_SETTINGS_FILE names a file (on the phone my-settings.txt): NAME=value lines, the same names as everywhere. A choice is written at once; most of
 * them count from the next start, those marked `now` at once:
 *   1 = touch controls (size, solidity, shown, camera stick), 2 = live picture size (picture height, like resizing the window on a PC), 3 = game quality (Low/Medium/High). */
#ifndef MAD2_NATIVE_SETTINGS_H
#define MAD2_NATIVE_SETTINGS_H
static int mad2_door_restart_level(void);      /* native_doors.h, later in this file */
struct Mad2Setting { const char *label, *key, *values, *names; int def, now; };      /* values and names: with | between them; def: which one it is when nothing is set */
static const struct Mad2Setting mad2_settings[] = {
    { "Picture", NULL, NULL, NULL, 0, 0 },
    { "Game quality", "MAD2_QUALITY", "0|1|2", "Low|Medium|High", 1, 3 },
#ifdef __ANDROID__
    { "Lines of the picture", "MAD2_ANDROID_LINES", "480|600|720|900|1080|1440", "480|600|720|900|1080|1440", 2, 2 },
#endif
    { "Upscaling (FSR)", "MAD2_RENDER_SCALE", "1|0.77|0.67|0.59|0.50", "Off|Ultra Quality|Quality|Balanced|Performance", 0, 0 },
    { "Anti-aliasing", "MAD2_AA", "off|fxaa|taa|msaa2|msaa4", "Off|FXAA|TAA|MSAA 2x|MSAA 4x", 0, 0 },
    { "Shaders", "MAD2_LOOK", "0|1", "Off|On", 0, 0 },
    { "Shadows", "MAD2_SHADOW_RES", "1024|2048|4096", "Original|Fine (2x)|Very fine (4x)", 0, 0 },
    { "Shadow distance", "MAD2_SHADOW_DIST", "1|2|3|4", "Original|2x|3x|4x", 0, 0 },
    { "Draw distance", "MAD2_DRAW_DIST", "1|2|3|4", "Original|2x|3x|4x", 0, 0 },
    { "Detail distance", "MAD2_LOD_DIST", "1|2|3|4", "Original|2x|3x|4x", 0, 0 },
    { "Water Caves", "MAD2_WII_CAVES", "0|1", "PC light|Wii light", 0, 0 },
    { "Pictures a second, at most", "MAD2_FPS_LIMIT", "30|60|90|120|0", "30|60|90|120|No limit", 1, 0 },
    { "Touch controls", NULL, NULL, NULL, 0, 0 },
    { "Shown", "MAD2_TOUCH", "auto|1|0", "Without a controller|Always|Never", 0, 1 },
    { "Size", "MAD2_TOUCH_SIZE", "70|80|90|100|110|120|130", "70 %|80 %|90 %|100 %|110 %|120 %|130 %", 3, 1 },
    { "How solid", "MAD2_TOUCH_ALPHA", "15|30|45|60|80|100", "15 %|30 %|45 %|60 %|80 %|100 %", 2, 1 },
    { "Classic camera stick", "MAD2_TOUCH_CAMERA_STICK", "0|1", "Off|On", 0, 1 },
};
static int mad2_settings_on(void) { const char *f = (getenv)("MAD2_SETTINGS_FILE"); return f && *f; }
/* part i of a|b|c; its length in *n */
static const char *mad2_settings_part(const char *s, int i, int *n) { while (i-- > 0) { s = strchr(s, '|'); if (!s) return NULL; s++; } *n = (int)strcspn(s, "|"); return s; }
static int mad2_settings_now(const struct Mad2Setting *s) {
    const char *v = (getenv)(s->key) /* past the runtime's copy: it may just have been changed */, *p; int n;
    if ((!v || !*v) && !strcmp(s->key, "MAD2_QUALITY")) { int q = (int)rd32(0x4a0a2768u); if (q >= 0 && q <= 2) return q; }
    if (!v || !*v) return s->def;
    for (int i = 0; (p = mad2_settings_part(s->values, i, &n)); i++) { if ((int)strlen(v) == n && !strncmp(p, v, (size_t)n)) return i; char *e; float a = strtof(v, &e); if (!*e && a == strtof(p, &e) && (*e == '|' || !*e)) return i; }
    return s->def;
}
/* Live picture height: keep the screen's shape and ask the engine for that picture size (mad2_view_service in native_widescreen.h). */
static void mad2_settings_resolution(void) {
    const char *e = (getenv)("MAD2_ANDROID_LINES"); int lines = e && atoi(e) > 0 ? atoi(e) : 720;
    int ow, oh; mad2_native_window_size(&ow, &oh); if (ow < 64 || oh < 64) ow = 1280, oh = 720;
    int w = (ow * lines / oh + 1) & ~1; if (w < 320) w = 320;
    if (w == mad2_view.w && lines == mad2_view.h) return;
    mad2_view.aw = w; mad2_view.ah = lines; mad2_view.asked = 0; mad2_view.hw = mad2_view.hh = 0;
    fprintf(stderr, "mad2-settings: picture %dx%d -> %dx%d\n", mad2_view.w, mad2_view.h, w, lines);
}
/* Game quality: System::_videoQuality (0 low, 1 medium, 2 high); the running level restarts like its own video options, so shaders link anew. */
static int mad2_settings_quality(int q) {
    if (q < 0 || q > 2) return 0;
    wr32(0x4a0a2768u, (u32)q);
    fprintf(stderr, "mad2-settings: game quality %d\n", q);
    return mad2_door_restart_level();
}
/* the file again with this line exchanged; everything else in it stays as it is */
static int mad2_settings_write(const char *key, const char *value) {
    const char *file = getenv("MAD2_SETTINGS_FILE"); char tmp[700]; size_t k = strlen(key); snprintf(tmp, sizeof tmp, "%s.new", file);
    FILE *o = fopen(tmp, "w"), *f; if (!o) { fprintf(stderr, "mad2-settings: cannot write %s\n", tmp); return 0; }
    if ((f = fopen(file, "r"))) { for (char l[1024]; fgets(l, sizeof l, f);) { if (!strncmp(l, key, k) && l[k] == '=') continue; fputs(l, o); if (!strchr(l, '\n')) fputc('\n', o); } fclose(f); }
    fprintf(o, "%s=%s\n", key, value); int ok = !ferror(o); if (fclose(o)) ok = 0;
#ifdef _WIN32
    if (ok) remove(file);
#endif
    if (!ok || rename(tmp, file)) { remove(tmp); fprintf(stderr, "mad2-settings: cannot write %s\n", file); return 0; }
    return 1;
}
static void mad2_menu_render_settings(struct nk_context *ctx) {
    static int failed; static char note[96]; const float w[4] = { .43f, .09f, .39f, .09f };
    for (unsigned i = 0; i < sizeof mad2_settings / sizeof *mad2_settings; i++) {
        const struct Mad2Setting *s = &mad2_settings[i];
        if (!s->key) { nk_layout_row_dynamic(ctx, 26, 1); nk_label_colored(ctx, s->label, NK_TEXT_LEFT, nk_rgb(255, 215, 90)); continue; }
        int at = mad2_settings_now(s), count = 1, n = 0, to = at; for (const char *p = s->values; *p; p++) count += *p == '|';
        const char *name = mad2_settings_part(s->names, at, &n); char t[64]; snprintf(t, sizeof t, "%.*s", n, name ? name : "?");
        nk_layout_row(ctx, NK_DYNAMIC, 30, 4, w); nk_label(ctx, s->label, NK_TEXT_LEFT);
        if (nk_button_symbol(ctx, NK_SYMBOL_TRIANGLE_LEFT)) to = (at + count - 1) % count;
        nk_label(ctx, t, NK_TEXT_CENTERED);
        if (nk_button_symbol(ctx, NK_SYMBOL_TRIANGLE_RIGHT)) to = (at + 1) % count;
        if (to == at) continue;
        const char *v = mad2_settings_part(s->values, to, &n); snprintf(t, sizeof t, "%.*s", n, v); setenv(s->key, t, 1); failed = !mad2_settings_write(s->key, t);
        note[0] = 0;
        if (s->now == 1) mad2_touch_settings();
        else if (s->now == 2) mad2_settings_resolution();
        else if (s->now == 3) snprintf(note, sizeof note, "%s", mad2_settings_quality(atoi(t)) ? "Saved. The level starts again." : "Saved. Takes effect on the next level.");
        else snprintf(note, sizeof note, "Saved. Counts from the next start of the game.");
    }
    nk_layout_row_dynamic(ctx, 22, 1); nk_spacing(ctx, 1);
    if (failed) nk_label_colored(ctx, "Could not be saved.", NK_TEXT_LEFT, nk_rgb(255, 120, 90));
    else if (note[0]) nk_label_colored(ctx, note, NK_TEXT_LEFT, nk_rgb(140, 220, 150));
}
#endif
