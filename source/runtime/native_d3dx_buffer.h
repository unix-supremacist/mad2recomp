#ifndef NATIVE_D3DX_BUFFER_H
#define NATIVE_D3DX_BUFFER_H

/* Isolated guest ID3DXBuffer, NOT a host-callable COM object or compiler.
 *
 * Contract for the integrating runtime:
 * - Zero-initialize a stable d3dx_buffer per object; serialize creation,
 *   dispatch, final release, registry operations, mappings and guest writes.
 *   create copies exactly n bytes from a trusted, readable host span; it does
 *   NOT compile, parse, validate or own the source. Reject zero-size input.
 *   The input must not overlap any memory returned by the guest allocator.
 * - alloc must return a unique owned live nonzero four-byte-aligned guest range
 *   of the requested size; free invalidates the entire range. map must reject
 *   null, overflowing, inaccessible or protected ranges, return a whole
 *   contiguous host range, and keep it accessible for the ENTIRE operation.
 *   Guest storage must not alias host bridge state or staging internals.
 *   write=1 requires readable+writable storage. No direct guest memory borrowing
 *   after /proc/self/maps checks: remap/mprotect races invalidate that approach.
 *   A staged mapping adapter must preserve aliases, detect partial/failed
 *   commits and coordinate rollback of refcounts/registry before reporting any
 *   guest-visible success. This header itself does not implement that adapter.
 *   Serialization must also cover all guest unmap/protection/access paths or
 *   a safe copy/commit mechanism with its own explicit failure handling.
 * - A shared 5-slot guest vtable must outlive all buffers. Reserve five unique
 *   dispatcher slots using d3dx_buffer_argc={3,1,1,1,1}; never wrap the slot
 *   allocator. Keep the host object in a registry keyed by guest. Publish guest
 *   only after create AND all guest writes/commits succeed; on publish failure
 *   release it. Clear compile output on failure only through checked writes.
 * - Route each guest slot to invoke with argc captured words INCLUDING self.
 *   Return the value in guest EAX and perform guest stdcall return-slot and
 *   4*argc argument cleanup. These are NOT Linux i386 native COM calls.
 *   Remove registry entry when Release returns zero; invoke has already freed
 *   the allocation and reset the object. Pointer/size are valid until release;
 *   guest bytecode is writable, so synchronize consumers with guest writers.
 * - QueryInterface supports IUnknown and ID3DXBuffer; invalid or unsupported
 *   IID clears valid output, invalid pointers return E_POINTER. Preserve
 *   overlapping riid/output by reading IID first. At UINT32_MAX references,
 *   AddRef returns 0 without incrementing (failure sentinel, not normal COM),
 *   and QueryInterface returns E_OUTOFMEMORY with a null output.
 *
 * Guest output publication, compiler success/failure, errors, native32 dispatch,
 * page pinning and integration/concurrency tests are intentionally not supplied.
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>

#define D3DX_BUFFER_OK 0u
#define D3DX_BUFFER_INVALIDCALL 0x8876086cu
#define D3DX_BUFFER_OUTOFMEMORY 0x8007000eu
#define D3DX_BUFFER_NOINTERFACE 0x80004002u
#define D3DX_BUFFER_POINTER 0x80004003u

typedef struct {
    void *ctx;
    uint32_t (*alloc)(void *, uint32_t);
    void (*free)(void *, uint32_t);
    void *(*map)(void *, uint32_t, size_t, int);
} d3dx_buffer_env;
typedef struct {
    d3dx_buffer_env env;
    uint32_t guest, data_guest, size, refs;
} d3dx_buffer;

static const uint8_t d3dx_buffer_argc[5]={3,1,1,1,1};
static inline void d3dx_buffer_put32(unsigned char *p, uint32_t v)
{
    p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8);
    p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24);
}
static inline void *d3dx_buffer_map(d3dx_buffer *b, uint32_t p, size_t n, int write)
{
    if (!p || (uint64_t)n>UINT64_C(0x100000000)-(uint64_t)p) return NULL;
    return b->env.map(b->env.ctx,p,n,write);
}
static inline uint32_t d3dx_buffer_create(d3dx_buffer *b, const d3dx_buffer_env *env,
                                          const void *data, size_t n, uint32_t vt)
{
    uint32_t base, total; unsigned char *p;
    if (!b || !env || !env->alloc || !env->free || !env->map || !vt || b->refs || !data || !n)
        return D3DX_BUFFER_INVALIDCALL;
    if ((uint64_t)n>UINT32_MAX-4u) return D3DX_BUFFER_OUTOFMEMORY;
    total=(uint32_t)n+4u;
    base=env->alloc(env->ctx,total);
    if (!base) return D3DX_BUFFER_OUTOFMEMORY;
    if ((base & 3u) || (uint64_t)base+total>UINT64_C(0x100000000) ||
        !(p=(unsigned char *)env->map(env->ctx,base,total,1))) {
        env->free(env->ctx,base); return D3DX_BUFFER_OUTOFMEMORY;
    }
    d3dx_buffer_put32(p,vt); memcpy(p+4,data,n);
    b->env=*env; b->guest=base; b->data_guest=base+4u; b->size=(uint32_t)n; b->refs=1;
    return D3DX_BUFFER_OK;
}
static inline uint32_t d3dx_buffer_release(d3dx_buffer *b)
{
    uint32_t n;
    if (!b || !b->refs) return 0;
    n=--b->refs;
    if (!n) { b->env.free(b->env.ctx,b->guest); memset(b,0,sizeof(*b)); }
    return n;
}
static inline uint32_t d3dx_buffer_invoke(d3dx_buffer *b, unsigned slot, const uint32_t *a)
{
    if (!b || !b->refs || !a || a[0]!=b->guest || slot>=5) return D3DX_BUFFER_INVALIDCALL;
    switch (slot) {
    case 0: {
        static const unsigned char iid_unknown[16]={0,0,0,0,0,0,0,0,0xc0,0,0,0,0,0,0,0x46};
        static const unsigned char iid_buffer[16]={0x08,0xfb,0xa5,0x8b,0x95,0x51,0xe2,0x40,0xac,0x58,0x0d,0x98,0x9c,0x3a,0x01,0x02};
        unsigned char iid[16], *out, *in;
        out=(unsigned char *)d3dx_buffer_map(b,a[2],4,1);
        if (!out) return D3DX_BUFFER_POINTER;
        in=(unsigned char *)d3dx_buffer_map(b,a[1],16,0);
        if (!in) { d3dx_buffer_put32(out,0); return D3DX_BUFFER_POINTER; }
        memcpy(iid,in,sizeof(iid));
        d3dx_buffer_put32(out,0);
        if (memcmp(iid,iid_unknown,16) && memcmp(iid,iid_buffer,16)) return D3DX_BUFFER_NOINTERFACE;
        if (b->refs==UINT32_MAX) return D3DX_BUFFER_OUTOFMEMORY;
        ++b->refs; d3dx_buffer_put32(out,b->guest); return D3DX_BUFFER_OK;
    }
    case 1: if (b->refs==UINT32_MAX) return 0; return ++b->refs;
    case 2: return d3dx_buffer_release(b);
    case 3: return b->data_guest;
    default: return b->size;
    }
}
#endif
