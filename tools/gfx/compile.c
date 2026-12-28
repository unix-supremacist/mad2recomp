/* compile FILE LIB [fx]: every shader of post.hlsl, or every FX(name) of fx.hlsl, as C arrays on stdout */
#include <stdio.h>
#include "../../source/runtime/native_vkd3d_compiler.h"
int main(int n, char **a) {
    static char src[1 << 20]; FILE *f = fopen(a[1], "rb"); size_t len = f ? fread(src, 1, sizeof src, f) : 0; int bad = 0;
    static const char *const e[] = { "vs_main", "ps_copy", "ps_fxaa", "ps_taa", "ps_easu", "ps_rcas", "ps_bright", "ps_blur", "ps_look", "ps_day", "vs_motion", "vs_motionskin", "vs_motionfur", "ps_taaerr", "ps_motion", "ps_motionview" };
    if (n < 3 || !len) return 2;
    if (n > 3) {                                      /* fx.hlsl: also a table of the names */
        static char name[64][32]; int k = 0; char fn[40];
        puts("/* made by tools/gfx/build.sh from tools/gfx/fx.hlsl; do not edit */");
        for (char *q = src; k < 64 && (q = strstr(q, "\nFX(")); q += 4) if (sscanf(q + 4, "%31[a-z]", name[k]) == 1) k++;
        for (int i = 0; i < k; i++) {
            snprintf(fn, sizeof fn, "fx_%s", name[i]); nvc_result r = {0}; int rc = nvc_compile(a[2], src, len, fn, "ps_3_0", 0, NULL, 0, &r);
            if (rc) { fprintf(stderr, "%s: error %d\n%s\n", fn, rc, r.messages ? r.messages : ""); return 1; }
            fprintf(stderr, "%s: %zu bytes\n", fn, r.size); printf("static const unsigned mad2_fx_%s[] = {", name[i]);
            for (size_t j = 0; j < r.size / 4; j++) printf("%s0x%x,", j % 16 ? "" : "\n", ((unsigned *)r.code)[j]);
            puts("\n};"); nvc_result_free(&r);
        }
        puts("static const struct { const char *name; const unsigned *code; } mad2_fx_all[] = {"); for (int i = 0; i < k; i++) printf("    { \"%s\", mad2_fx_%s },\n", name[i], name[i]); puts("};");
        return 0;
    }
    puts("/* made by tools/gfx/build.sh from tools/gfx/post.hlsl; do not edit */");
    for (unsigned i = 0; i < sizeof e / sizeof *e; i++) {
        nvc_result r = {0}; int rc = nvc_compile(a[2], src, len, e[i], e[i][0] == 'v' ? "vs_3_0" : "ps_3_0", 0, NULL, 0, &r);
        if (rc) { fprintf(stderr, "%s: error %d\n%s\n", e[i], rc, r.messages ? r.messages : ""); bad = 1; continue; }
        fprintf(stderr, "%s: %zu bytes\n", e[i], r.size);
        printf("static const unsigned mad2_gfx_%s[] = {", e[i]);
        for (size_t k = 0; k < r.size / 4; k++) printf("%s0x%x,", k % 16 ? "" : "\n", ((unsigned *)r.code)[k]);
        puts("\n};");
        nvc_result_free(&r);
    }
    return bad;
}
