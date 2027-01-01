/* runtime import handlers: Registry, FindFirstFile/FindNextFile/FindClose and other file-system import handlers.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_files(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "GetStartupInfoA") || !strcasecmp(s->name, "GetStartupInfoW")) {
        u32 p = stack_arg(c, 0);
        if (p) memset(xrc_mem + p, 0, 68);
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "RegOpenKeyExA") || !strcasecmp(s->name, "RegOpenKeyExW")) {
        u32 pkey = stack_arg(c, 4);
        if (pkey) wr32(pkey, 0);
        c->eax = 2;  /* ERROR_FILE_NOT_FOUND */
        pop_args(c, 20);
        return 1;
    }
    if (!strcasecmp(s->name, "RegCreateKeyExA") || !strcasecmp(s->name, "RegCreateKeyExW")) {
        /* (hKey, name, res, class, opts, sam, sec, *phkResult, *ldisp):
         * stdcall NINE args. */
        u32 pkey = stack_arg(c, 7), pldisp = stack_arg(c, 8);
        if (pkey) wr32(pkey, 0x70070000u);
        if (pldisp) wr32(pldisp, 1);   /* REG_OPENED_EXISTING_KEY */
        c->eax = 0;  /* ERROR_SUCCESS: pretend the settings key exists */
        pop_args(c, 36);
        return 1;
    }
    if (!strcasecmp(s->name, "RegQueryValueExA") || !strcasecmp(s->name, "RegQueryValueExW")) {
        u32 ptype = stack_arg(c, 3), pdata = stack_arg(c, 4), psize = stack_arg(c, 5);
        u32 vn = stack_arg(c, 1);
        char nb[96] = {0};
        if (vn > 0x10000) {
            if (!strcasecmp(s->name, "RegQueryValueExW")) {
                for (int k = 0; k < 90 && rd16(vn + 2*k); k++) nb[k] = (char)rd16(vn + 2*k);
            } else {
                for (int k = 0; k < 90 && xrc_mem[vn + k]; k++) nb[k] = (char)xrc_mem[vn + k];
            }
        } else snprintf(nb, sizeof nb, "#%u", vn);
        fprintf(stderr, "mad2-dbg: RegQueryValue(\"%s\") data=%08x size=%08x\n", nb, pdata, psize);
        if (ptype) wr32(ptype, 0);
        if (psize) wr32(psize, 0);
        (void)pdata;
        c->eax = 2;  /* ERROR_FILE_NOT_FOUND */
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->name, "RegCloseKey") || !strcasecmp(s->name, "RegSetValueExA") ||
        !strcasecmp(s->name, "RegSetValueExW") || !strcasecmp(s->name, "RegDeleteKeyA") ||
        !strcasecmp(s->name, "RegDeleteKeyW")) {
        c->eax = 0;
        pop_args(c, !strcasecmp(s->name, "RegCloseKey") ? 4 :
                     (!strncasecmp(s->name, "RegDeleteKey", 12) ? 8 : 24));
        return 1;
    }
    if (!strcasecmp(s->name, "FindFirstFileA") || !strcasecmp(s->name, "FindFirstFileW")) {
        /* (pattern, *findData): stdcall 2. Scan the real directory,
         * matching a trailing "*.ext" style pattern. */
        u32 pat = stack_arg(c, 0), fd = stack_arg(c, 1);
        char buf[512];
        u32 n = 0;
        while (n < sizeof buf - 1 && xrc_mem[pat + n]) { buf[n] = xrc_mem[pat + n]; n++; }
        buf[n] = 0;
        for (u32 k = 0; k < n; k++) if (buf[k] == '\\') buf[k] = '/';
#ifdef _WIN32
        /* A real drive stays (the game may be on another one than the recomp: without it no plugin was found, crash in igAudio);
         * only the engine's own C:/TFB root goes, as in CreateFileA. */
        if (isalpha((unsigned char)buf[0]) && buf[1] == ':' && !strncasecmp(buf + 2, "/TFB/", 5)) {
#else
        if (isalpha((unsigned char)buf[0]) && buf[1] == ':') {
#endif
            memmove(buf, buf+2, strlen(buf+2)+1);
        }
        char dir[512];
        const char *base = strrchr(buf, '/');
        const char *leaf;
        if (base) {
            u32 dl = base - buf;
            memcpy(dir, buf, dl < sizeof dir - 1 ? dl : sizeof dir - 1);
            dir[dl < sizeof dir - 1 ? dl : sizeof dir - 1] = 0;
            leaf = base + 1;
        } else {
            snprintf(dir, sizeof dir, ".");
            leaf = buf;
        }
        /* try under the game dir too */
        char gfull[768];
        DIR *d = NULL;
        const char *used_dir = dir;
        if ((d = opendir_ci(dir)) == NULL) {
            const char *gd = getenv("MAD2_GAME_DIR");
            snprintf(gfull, sizeof gfull, "%s%s%s",
                     gd ? gd : ".",
                     dir[0] == '.' && !dir[1] ? "" : "/", dir);
            if ((d = opendir_ci(gfull))) used_dir = gfull;
        }
        if (!d) { c->eax = 0xffffffffu; pop_args(c, 8); return 1; }
        /* simple pattern: "*.<ext>" or "*" */
        const char *dot = strrchr(leaf, '.');
        char ext[16] = "";
        int want_all = (strcmp(leaf, "*") == 0) || (strcmp(leaf, "*.*") == 0);
        if (dot && dot != leaf) snprintf(ext, sizeof ext, "%s", dot);
        int slot = -1;
        for (int k = 0; k < MAD2_MAX_FIND; k++) if (!g_find[k].d) { slot = k; break; }
        if (slot < 0) { closedir(d); c->eax = 0xffffffffu; pop_args(c, 8); return 1; }
        g_find[slot].d = d;
        snprintf(g_find[slot].ext, sizeof g_find[slot].ext, "%s", ext);
        g_find[slot].want_all = want_all;
        /* find the first match */
        struct dirent *e;
        while ((e = readdir(d))) {
            const char *ed = strrchr(e->d_name, '.');
            if (want_all || (ed && ext[0] && strcasecmp(ed, ext) == 0)) break;
        }
        if (!e) { closedir(d); g_find[slot].d = NULL; c->eax = 0xffffffffu; pop_args(c, 8); return 1; }
        find_data_a(d, e, fd);
        c->eax = 0x70080000u + slot * 4;
        fprintf(stderr, "mad2-runtime: FindFirstFile(\"%s\" in %s) -> %s\n", leaf, used_dir, e->d_name);
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "FindNextFileA") || !strcasecmp(s->name, "FindNextFileW")) {
        u32 h = stack_arg(c, 0), fd = stack_arg(c, 1);
        int slot = find_slot_of(h);
        c->eax = 0;
        if (slot >= 0) {
            DIR *d = g_find[slot].d;
            struct dirent *e;
            while ((e = readdir(d))) {
                const char *ed = strrchr(e->d_name, '.');
                if (g_find[slot].want_all ||
                    (ed && g_find[slot].ext[0] && strcasecmp(ed, g_find[slot].ext) == 0)) break;
            }
            if (e) {
                find_data_a(d, e, fd);
                c->eax = 1;
            } else {
                closedir(d);
                g_find[slot].d = NULL;
            }
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "FindClose")) {
        u32 h = stack_arg(c, 0);
        int slot = find_slot_of(h);
        if (slot >= 0) { closedir(g_find[slot].d); g_find[slot].d = NULL; }
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    return 0;
}
