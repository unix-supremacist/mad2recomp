/* File redirects declared by the installed patch packs ("redirects" in patch.json; the launcher writes them to
 * <MAD2_OVERRIDE_DIR>/redirects.txt when it prepares the override). One per line, tab separated:
 *     FROM_REL  TO_REL  [VAR  VALUE]
 * FROM_REL / TO_REL are paths relative to the game dir (Content/Streams/win/Soccer.bld), matched case-insensitively as the tail
 * of the opened path (the game opens absolute paths); the matched tail is replaced by TO_REL.
 * Opening FROM opens TO instead; VAR, when given, is a global ValueInfo set to VALUE on that open (FROM == TO = only the write).
 * Used to fold a level into another one: Soccer.bld/.arc -> IslandFever.bld/.arc with "Minigame Launch Mode" = 1, and
 * IslandFever.bld itself with "Minigame Launch Mode" = 0 (the flag can be left at 1 by the game; see SOCCER-ISLANDFEVER-NOTES.md).
 * The open is still reported to the cheat thread and the Lua mods under the requested name (the caller swaps the path after that).
 * No override dir or no file = no redirects. MAD2_REDIRECTS=0 disables them. */
#ifndef MAD2_NATIVE_REDIRECT_H
#define MAD2_NATIVE_REDIRECT_H
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <ctype.h>

static struct Mad2Redirect { char from[160], to[160], var[64]; int value, has_var; u32 obj, strp; } mad2_rd[64];
static int mad2_rd_n;
static pthread_once_t mad2_rd_once = PTHREAD_ONCE_INIT;

static void mad2_rd_load(void) {
    const char *e = getenv("MAD2_REDIRECTS"), *ov = getenv("MAD2_OVERRIDE_DIR");
    if ((e && !strcmp(e, "0")) || !ov || !*ov) return;
    char pth[1024]; snprintf(pth, sizeof pth, "%s/redirects.txt", ov);
    FILE *f = fopen(pth, "r"); if (!f) return;
    char ln[512];
    while (mad2_rd_n < (int)(sizeof mad2_rd / sizeof *mad2_rd) && fgets(ln, sizeof ln, f)) {
        ln[strcspn(ln, "\r\n")] = 0;
        char *fld[4] = {0}; int k = 0;
        for (char *p = ln; k < 4 && p; k++) { fld[k] = p; p = strchr(p, '\t'); if (p) *p++ = 0; }
        if (k < 2 || !*fld[0] || !*fld[1]) continue;
        struct Mad2Redirect *r = &mad2_rd[mad2_rd_n++];
        snprintf(r->from, sizeof r->from, "%s", fld[0]); snprintf(r->to, sizeof r->to, "%s", fld[1]);
        if (k >= 4 && *fld[2]) { snprintf(r->var, sizeof r->var, "%s", fld[2]); r->value = atoi(fld[3]); r->has_var = 1; }
        fprintf(stderr, "mad2-redirect: %s -> %s%s%s%s\n", r->from, r->to, r->has_var ? " (" : "", r->has_var ? r->var : "",
                r->has_var ? ")" : "");
    }
    fclose(f);
}

/* Suffix match on a path component boundary, case-insensitive, repeated slashes ignored ("...mad2//Content/Streams/win/SOCCER.BLD"
 * matches "Content/Streams/win/Soccer.bld"). Returns the start of the matched tail in p, or NULL. */
static char *mad2_rd_tail(char *p, const char *suf) {
    char *pe = p + strlen(p); const char *se = suf + strlen(suf);
    while (se > suf) {
        if (pe == p) return NULL;
        if (se[-1] == '/') { if (pe[-1] != '/') return NULL; while (pe > p && pe[-1] == '/') pe--; while (se > suf && se[-1] == '/') se--; continue; }
        if (tolower((unsigned char)pe[-1]) != tolower((unsigned char)se[-1])) return NULL;
        pe--; se--;
    }
    return (pe == p || pe[-1] == '/' || pe[-1] == ':') ? pe : NULL;
}

/* path: the guest path the CreateFile hook is about to open ('/' separators; in/out, size n). Game thread, after the open
 * was reported under its requested name. */
static void mad2_rd_apply(char *path, size_t n) {
    pthread_once(&mad2_rd_once, mad2_rd_load);
    for (int i = 0; i < mad2_rd_n; i++) {
        struct Mad2Redirect *r = &mad2_rd[i];
        char *t = mad2_rd_tail(path, r->from);
        if (!t) continue;
        if (r->has_var) {
            /* a global variable stays put for the whole run: heap-scan once (during a level load), then reuse it while its
             * name pointer and a 0..1 value still match */
            struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
            int cached = r->obj && rd32(r->obj + 8) == r->strp && rd32(r->obj + 0x24) <= 1u;
            if (!cached) r->obj = mad2_cv_find(r->var, 1, &r->strp);
            if (r->obj) wr32(r->obj + 0x24, (u32)r->value);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            fprintf(stderr, "mad2-redirect: %s: '%s' = %d at %08x (%s, %ld ms)\n", t, r->var, r->value, r->obj,
                    !r->obj ? "NOT FOUND" : cached ? "cached" : "found",
                    (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000));
        }
        if (strcasecmp(r->from, r->to) && (size_t)(t - path) + strlen(r->to) < n) {
            fprintf(stderr, "mad2-redirect: %s -> %s\n", t, r->to);
            snprintf(t, n - (size_t)(t - path), "%s", r->to);
        }
        return;
    }
}
#endif
