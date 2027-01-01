/* alchemy.xml config shim for AWL GetConfig exports.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- config shim: alchemy.xml attributes for AWL GetConfig* exports ----
 * The engine asks AWL for config values ("ScreenWidth", "Tfb/@startLevel",
 * ...). With the fake MSXML DOM empty, AWL's own map is blank; parse the
 * XML straight into a small table so the real values reach the engine. */
#define CFG_MAX 128
static struct { char key[96]; char val[128]; } g_cfg[CFG_MAX];
static unsigned g_ncfg;
static int g_cfg_loaded;

static void cfg_load(void) {
    if (g_cfg_loaded) return;
    g_cfg_loaded = 1;
    const char *gd = getenv("MAD2_GAME_DIR");
    const char *ov = getenv("MAD2_OVERRIDE_DIR");
    char path[512];
    snprintf(path, sizeof path, "%s/alchemy.xml",
             ov && *ov ? ov : (gd && *gd ? gd : "."));
    FILE *f = fopen(path, "rb");
    if (!f && ov && *ov) {
        snprintf(path, sizeof path, "%s/alchemy.xml", gd && *gd ? gd : ".");
        f = fopen(path, "rb");
    }
    if (!f) return;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    char section[48] = "";
    char *p = buf;
    while (*p && g_ncfg < CFG_MAX) {
        if (*p != '<') { p++; continue; }
        p++;
        if (*p == '/' || *p == '?' || *p == '!') { while (*p && *p != '>') p++; if (*p) p++; continue; }
        char tag[48]; int tl = 0;
        while (*p && tl < 47 && (isalnum((unsigned char)*p) || *p == '_')) tag[tl++] = *p++;
        tag[tl] = 0;
        if (tl) snprintf(section, sizeof section, "%s", tag);
        /* attributes on this tag */
        while (*p && *p != '>') {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            char an[48]; int al = 0;
            while (*p && al < 47 && (isalnum((unsigned char)*p) || *p == '_')) an[al++] = *p++;
            an[al] = 0;
            while (*p == ' ') p++;
            if (*p != '=') { if (*p && *p != '>') p++; continue; }
            p++;
            while (*p == ' ') p++;
            char av[128]; int vl = 0;
            if (*p == '"') {
                p++;
                while (*p && *p != '"' && vl < 127) av[vl++] = *p++;
                if (*p == '"') p++;
            } else if (*p == '\'') {
                p++;
                while (*p && *p != '\'' && vl < 127) av[vl++] = *p++;
                if (*p == '\'') p++;
            }
            av[vl] = 0;
            if (al && section[0]) {
                snprintf(g_cfg[g_ncfg].key, sizeof g_cfg[g_ncfg].key, "%s/%s", section, an);
                snprintf(g_cfg[g_ncfg].val, sizeof g_cfg[g_ncfg].val, "%s", av);
                g_ncfg++;
                if (g_ncfg < CFG_MAX) {
                    snprintf(g_cfg[g_ncfg].key, sizeof g_cfg[g_ncfg].key, "%s", an);
                    snprintf(g_cfg[g_ncfg].val, sizeof g_cfg[g_ncfg].val, "%s", av);
                    g_ncfg++;
                }
            }
        }
        if (*p == '>') p++;
    }
    fprintf(stderr, "mad2-runtime: config shim loaded %u keys from %s\n", g_ncfg, path);
}
/* MAD2_QUALITY=0|1|2 (Low|Medium|High) from the recomp menu's settings or the environment: beats the copy in alchemy.xml
 * and works even when that file has no saved video settings (VideoSettingsSet=0). */
static const char *mad2_quality_env(void) {
    const char *e = getenv("MAD2_QUALITY");
    return e && (!strcmp(e, "0") || !strcmp(e, "1") || !strcmp(e, "2")) ? e : NULL;
}
static const char *cfg_get(const char *key) {
    cfg_load();
    if (!key) return NULL;
    { const char *q = mad2_quality_env();
      if (q) {
          if (!strcasecmp(key, "VideoQuality") || !strcasecmp(key, "Gfx/VideoQuality")) return q;
          if (!strcasecmp(key, "VideoSettingsSet") || !strcasecmp(key, "Gfx/VideoSettingsSet")) return "1";
      } }
    for (unsigned i = 0; i < g_ncfg; i++)
        if (!strcasecmp(g_cfg[i].key, key)) return g_cfg[i].val;
    return NULL;
}

static u32 guest_bstr(const char *s) {
    size_t n = strlen(s);
    u32 p = guest_alloc(4 + 2 * ((u32)n + 1));
    wr32(p, (u32)n);                       /* BSTR length prefix */
    for (u32 i = 0; i <= n; i++) wr16(p + 4 + 2 * i, (u8)s[i]);
    return p + 4;
}

