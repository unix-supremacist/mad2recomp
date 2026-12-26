/* Generated exact-arity host calls; the bridge separately cleans the guest stdcall frame.
 * Linux: DXVK Native exports cdecl. Windows: the real d3d9.dll COM methods are stdcall. */
#ifndef MAD2_NATIVE_D3D9_CALLS_H
#define MAD2_NATIVE_D3D9_CALLS_H
#ifdef _WIN32
#define MAD2_HOSTCALL __stdcall
#else
#define MAD2_HOSTCALL
#endif
static u32 mad2_native_invoke(u32 target, const u32 *a, unsigned n) {
    switch (n) {
    case 0: return ((u32 (MAD2_HOSTCALL *)(void))(uintptr_t)target)();
    case 1: return ((u32 (MAD2_HOSTCALL *)(u32))(uintptr_t)target)(a[0]);
    case 2: return ((u32 (MAD2_HOSTCALL *)(u32,u32))(uintptr_t)target)(a[0],a[1]);
    case 3: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2]);
    case 4: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3]);
    case 5: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4]);
    case 6: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5]);
    case 7: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6]);
    case 8: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7]);
    case 9: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8]);
    case 10: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9]);
    case 11: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10]);
    case 12: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11]);
    case 13: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12]);
    case 14: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12],a[13]);
    case 15: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12],a[13],a[14]);
    case 16: return ((u32 (MAD2_HOSTCALL *)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32))(uintptr_t)target)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12],a[13],a[14],a[15]);
    default: die("native D3D9 arity outside supported range"); return 0;
    }
}
#endif
