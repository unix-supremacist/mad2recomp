/* The 64-bit build (Android arm64; x86-64 Linux for trying things out). The game stays a 32-bit program: its memory is a 4 GB block at xrc_mem,
 * wherever the system had room, and its addresses are offsets into it. In the 32-bit builds a guest address IS the host pointer and every macro
 * here is the plain cast it replaces.
 *   G2H(a)   guest address -> host pointer
 *   H2G(p)   host pointer -> something a guest argument can hold. Memory of the runtime itself (a local variable passed to a D3D call) has no guest
 *            address: it gets a token, 0xE0000000 | slot << 20, good for the next 255 such calls of this thread and for offsets below 1 MB. Only
 *            G2H understands tokens (the D3D bridge, native_d3d9_64.h, uses it for every pointer argument); rd32/wr32 do not. */
#ifndef MAD2_NATIVE_HOST64_H
#define MAD2_NATIVE_HOST64_H
#if __SIZEOF_POINTER__ == 8 && defined(MAD2_NATIVE32)
#define MAD2_HOST64 1
#define MAD2_AREA64 0xc0000000u        /* free guest addresses above the heap: D3D objects and the copies of locked buffers (native_d3d9_64.h) */
#define MAD2_AREA64_SIZE 0x20000000u
static __thread struct { const u8 *p[256]; u8 n; } g_h2g;
static u32 mad2_h2g(const void *p) {
    if (!p) return 0;
    if ((const u8 *)p >= xrc_mem && (const u8 *)p - xrc_mem < 0x100000000ll) return (u32)((const u8 *)p - xrc_mem);
    unsigned i = g_h2g.n++; g_h2g.p[i] = p; return 0xE0000000u | i << 20;
}
static inline void *mad2_g2h(u32 a) {
    if (__builtin_expect(a >> 28 == 0xE, 0)) return (void *)(g_h2g.p[a >> 20 & 255] + (a & 0xfffffu));
    return a ? xrc_mem + a : NULL;
}
#define H2G(p) mad2_h2g((const void *)(p))
#define G2H(a) mad2_g2h((u32)(a))
/* the whole block is reserved at once; native32_map makes the used parts of it accessible. First thing in the process, before other threads. */
#ifndef MAD2_UWP
__attribute__((constructor(101)))
#endif
static void mad2_reserve_guest(void) {
    void *p = mmap(NULL, (4ull << 30) + 0x10000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) {
#ifdef MAD2_UWP
        fprintf(stderr, "mad2-runtime: cannot reserve 4 GiB of guest address space (error %lu)\n", (unsigned long)GetLastError());
        fflush(stderr);
#else
        perror("mad2-runtime: 4 GB of address space");
#endif
        _exit(2);
    }
    xrc_mem = p;
}
#else
#define H2G(p) ((u32)(uintptr_t)(p))
#define G2H(a) ((void *)(uintptr_t)(a))
#endif
#endif
