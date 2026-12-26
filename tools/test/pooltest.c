/* Reads level files of an install ("<Level>.bld.pieces") with the game's own code and compares them with the checksum in the list:
 *   clang -O2 -pthread -o pooltest tools/test/pooltest.c && ./pooltest INSTALL/Content/Streams/win/NAME.bld.pieces ... */
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned char u8; typedef unsigned int u32;
static FILE *fopen_ci(const char *path, const char *mode) { return fopen(path, mode); }
#include "../../source/runtime/native_pool.h"
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv) {
    u32 t[256]; for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0); t[i] = c; }
    int bad = 0; double all = 0, worst = 0; unsigned long long bytes = 0; static u8 b[32768]; const char *slow = "";
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb"); double c0 = now(); Mad2Pk *k = f ? mad2_pk_open(f, argv[i]) : NULL; if (!k) { bad++; continue; }
        u32 crc = 0xffffffffu, n, sum = 0; double s = now() - c0;
        for (;;) { c0 = now(); n = mad2_pk_read(k, b, sizeof b); s += now() - c0; if (!n) break; sum += n; for (u32 q = 0; q < n; q++) crc = crc >> 8 ^ t[(crc ^ b[q]) & 255]; }
        if (~crc != k->crc || sum != k->size) { printf("WRONG %s\n", argv[i]); bad++; }
        srand((unsigned)i);      /* jumps: 300 places, compared with a slow second reader */
        rewind(f); Mad2Pk *j = mad2_pk_open(f, argv[i]); static u8 a[70000], a2[70000]; if (!j) { bad++; continue; }
        for (int q = getenv("NOJUMPS") ? 300 : 0; q < 300; q++) { u32 at = (u32)(rand() * 1103515245u + (u32)rand()) % k->size, l = 1 + (u32)rand() % 70000u; k->pos = j->pos = at; u32 x = mad2_pk_read(k, a, l), y = 0, z; while (y < l && (z = mad2_pk_read(j, a2 + y, l - y < 999 ? l - y : 999))) y += z;
            if (x != y || x != (l < k->size - at ? l : k->size - at) || memcmp(a, a2, x)) { printf("WRONG after a jump %s %u\n", argv[i], at); bad++; break; } }
        mad2_pk_close(j);
        all += s; bytes += sum; if (s > worst) { worst = s; slow = argv[i]; } mad2_pk_close(k); fclose(f);
    }
    printf("%d files, %d wrong, %.0f MB in %.2f s (%.0f MB/s), longest %.2f s %s\n", argc - 1, bad, bytes / 1e6, all, bytes / 1e6 / all, worst, slow); return bad != 0;
}
