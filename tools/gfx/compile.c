/* compile FILE LIB : every shader of post.hlsl as C arrays on stdout */
#include <stdio.h>
#include "../../source/runtime/native_vkd3d_compiler.h"
int main(int n, char **a) {
    static char src[1 << 20]; FILE *f = fopen(a[1], "rb"); size_t len = f ? fread(src, 1, sizeof src, f) : 0; int bad = 0;
    static const char *const e[] = { "vs_main", "ps_copy", "ps_fxaa", "ps_taa", "ps_easu", "ps_rcas", "ps_bright", "ps_blur", "ps_look", "ps_day" };
    if (n < 3 || !len) return 2;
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
