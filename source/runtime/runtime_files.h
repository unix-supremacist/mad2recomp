/* Case-insensitive directory enumeration used by guest file APIs.
 * Part of linux_runtime.c; included there in its original position. */
/* Directory enumeration needs the same component-wise case semantics as files. */
static DIR *opendir_ci(const char *path) {
    DIR *d = opendir(path);
    if (d) return d;
    char cur[1024], next[1024];
    const char *p = path;
    snprintf(cur, sizeof cur, "%s", *p == '/' ? "/" : ".");
    while (*p == '/') p++;
    while (*p) {
        const char *end = strchr(p, '/');
        size_t len = end ? (size_t)(end-p) : strlen(p);
        d = opendir(cur);
        if (!d) return NULL;
        struct dirent *e;
        int found = 0;
        while ((e = readdir(d))) {
            if (strlen(e->d_name) == len && !strncasecmp(e->d_name, p, len)) {
                int n = snprintf(next, sizeof next, "%s%s%s", cur,
                    !strcmp(cur, "/") ? "" : "/", e->d_name);
                found = n > 0 && (size_t)n < sizeof next;
                break;
            }
        }
        closedir(d);
        if (!found) return NULL;
        memcpy(cur, next, strlen(next)+1);
        p += len;
        while (*p == '/') p++;
    }
    return opendir(cur);
}

static void find_data_a(DIR *d, const struct dirent *e, u32 fd) {
    if (!fd) return;
    /* WIN32_FIND_DATAA: 44-byte prefix, 260-byte name, 14-byte alternate,
     * padded to 320. Never erase the caller's adjacent return slot. */
    memset(xrc_mem + fd, 0, 320);
    struct stat st;
#ifdef _WIN32
    char full[1100];
    { size_t dl = strlen(d->dd_name); if (dl && d->dd_name[dl - 1] == '*') dl--;
      snprintf(full, sizeof full, "%.*s%s", (int)dl, d->dd_name, e->d_name); }
    if (!stat(full, &st)) {
#else
    if (!fstatat(dirfd(d), e->d_name, &st, 0)) {
#endif
        wr32(fd, S_ISDIR(st.st_mode) ? 0x10u : 0x20u);
        unsigned long long size = (unsigned long long)st.st_size;
        wr32(fd + 28, (u32)(size >> 32));
        wr32(fd + 32, (u32)size);
    }
    for (u32 k = 0; e->d_name[k] && k < 259; k++)
        xrc_mem[fd + 44 + k] = e->d_name[k];
}

