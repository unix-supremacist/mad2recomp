#ifndef NATIVE_D3DX_SHADOW_H
#define NATIVE_D3DX_SHADOW_H

/* Linux-only, bounded, per-call staging adapter for native_d3dx_com.h.
 *
 * int d3dx_shadow_init(s, base, first, size, ctx, alloc, free_guest) initializes
 * one persistent, previously uninitialized/destroyed shadow with one region.
 * int d3dx_shadow_add_range(s, first, size) appends a region to an initialized
 * shadow between calls. Each returns 1 on success, 0 on rejection/allocation
 * failure; a failed add leaves all existing regions unchanged. All regions use
 * the same host base: guest byte p is at base+p, NEVER dereferenced here.
 * Regions are nonempty [first,first+size), exclude address zero, cannot wrap
 * 32-bit guest or uintptr_t host space, and must not overlap one another. They
 * may be adjacent, but a single map may not span their boundary. No merge,
 * resize, or removal is provided. There are at most D3DX_SHADOW_MAX_RANGES (4)
 * regions, with at most D3DX_SHADOW_MAX (8 MiB) summed guest bytes; staging
 * allocates one data byte and one flag byte per guest byte, at most 16 MiB
 * plus allocator/struct/bridge overhead, irrespective of address gaps.
 * Adding a range never reallocates existing staging buffers. Caller must cover
 * the guest table allocation, stack output/count arguments, and any separately
 * located strings; a map outside a single registered region fails. Choose
 * owned regions and an allocator with unique live allocations: addressability
 * is NOT ownership/provenance. The true shader extent and its host pointer
 * must already be trusted/readable as required by create().
 *
 * Use only d3dx_shadow_create(s,zeroed_table,shader,len,vt), and
 * d3dx_shadow_invoke(s,table,slot,args). Args are host-captured guest words
 * including self and must contain d3dx_com_argc[slot] words. The returned
 * {value,ok,copy,written} separates the bridge return from copy status: check
 * ok FIRST, then value. On ok=0 value is INVALIDCALL for invoke; create
 * returns OUTOFMEMORY if a created object could not commit. copy is the first
 * failed ngc_result; written includes all completed write chunks and any short
 * prefix of the failing chunk. No retry or rollback is attempted. On failed
 * create the table is not published and any allocation is released; guest bytes
 * already copied may remain. Publish the object/output only on ok && value==0.
 * QueryInterface can write its output even when value is NOTIMPL. Invalid
 * pointer/overflow checks performed wholly inside the bridge may result in a
 * bridge error (or NULL handle) with ok=1; ok is not argument validation.
 *
 * Each call stages lazily in stable per-region buffers, so mapped overlaps
 * alias, including partially overlapping count and descriptors. At finish, the union
 * of writable mapped ranges is copied in increasing address order, including
 * bytes whose values did not change. A bridge error in GetDesc/GetConstantDesc
 * discards staged writes; other methods keep the bridge's documented behavior.
 * Every write-map first requires readable guest memory. Write protection is
 * checked only by the commit; a successful map does not establish writability.
 * Failure to stage any range aborts all commits, but once commit starts later
 * failures can leave earlier ranges/prefixes changed. Positive short copies
 * are errors; copies larger than NGC_MAX_COPY are split without atomicity.
 *
 * Keep s at a stable address and alive until every associated table is finally
 * released, then call d3dx_shadow_destroy(s) once; do not destroy/reinitialize
 * during a call or while a table is live. Serialize all calls, range additions,
 * registry/allocator changes, and table lifetime; never call the underlying
 * bridge directly for these tables. Reentrant create/invoke/add is rejected,
 * not supported; busy is not atomic and does not make threads safe. Scratch
 * buffers and bridge state must be inaccessible as guest-controlled storage;
 * physical aliasing of any region and scratch is prohibited. The caller must establish this and
 * avoid direct guest access to host internals. In identity mode the kernel can
 * address runtime memory too; neither this layer nor ngc is a sandbox.
 *
 * This does NOT pin guest pages, give coherent snapshots, preserve concurrent
 * guest writes, validate allocation provenance, provide transactions, or make
 * writes atomic. Remap/mprotect/content changes can race between copies; even
 * success can refer to replacement pages and commits can overwrite concurrent
 * changes. A production integration needs appropriate ownership, synchronization
 * and higher-level failure policy. Kernel/seccomp failures have no fallback.
 * The begin/map/finish helpers below are implementation details, not a second
 * public calling convention. Never launch the guest merely to test this file.
 */
#include "native_d3dx_com.h"
#include "native_guest_copy.h"

#define D3DX_SHADOW_MAX ((size_t)8388608)
#define D3DX_SHADOW_MAX_RANGES 4
typedef struct {
    uint32_t first;
    size_t size;
    unsigned char *data, *flags;
} d3dx_shadow_range;
typedef struct {
    uintptr_t base;
    d3dx_shadow_range ranges[D3DX_SHADOW_MAX_RANGES];
    size_t range_count, total_size;
    void *alloc_ctx;
    uint32_t (*alloc)(void *, uint32_t);
    void (*free_guest)(void *, uint32_t);
    int busy;
    ngc_result failure;
    size_t written;
} d3dx_shadow;

typedef struct {
    /* ok means memory staging/commit succeeded, not that value is S_OK. */
    uint32_t value;
    int ok;
    ngc_result copy; /* first failed copy, or NGC_OK */
    size_t written; /* bytes committed, including a short-write prefix */
} d3dx_shadow_result;

static inline int d3dx_shadow_overlap(uintptr_t a, size_t an, uintptr_t b, size_t bn)
{ return a<=b ? b-a<an : a-b<bn; }

/* Add only between calls. Existing data allocations never move. */
static inline int d3dx_shadow_add_range(d3dx_shadow *s, uint32_t first, size_t size)
{
    size_t i, pos; uintptr_t guest; unsigned char *data, *flags;
    if (!s || !s->alloc || s->busy || !first || !size ||
        s->range_count>=D3DX_SHADOW_MAX_RANGES || size>D3DX_SHADOW_MAX-s->total_size ||
        (uint64_t)size>UINT64_C(0x100000000)-first ||
        s->base>UINTPTR_MAX-first || s->base+first>UINTPTR_MAX-(size-1)) return 0;
    guest=s->base+first;
    if (d3dx_shadow_overlap(guest,size,(uintptr_t)s,sizeof(*s))) return 0;
    for (i=0; i<s->range_count; ++i) {
        d3dx_shadow_range *r=&s->ranges[i];
        if (d3dx_shadow_overlap(first,size,r->first,r->size) ||
            d3dx_shadow_overlap(guest,size,(uintptr_t)r->data,r->size) ||
            d3dx_shadow_overlap(guest,size,(uintptr_t)r->flags,r->size)) return 0;
    }
    data=(unsigned char *)malloc(size); flags=(unsigned char *)calloc(size,1);
    if (!data || !flags) { free(data); free(flags); return 0; }
    if (d3dx_shadow_overlap(guest,size,(uintptr_t)data,size) ||
        d3dx_shadow_overlap(guest,size,(uintptr_t)flags,size)) goto fail;
    for (i=0; i<s->range_count; ++i) {
        d3dx_shadow_range *r=&s->ranges[i];
        if (d3dx_shadow_overlap(s->base+r->first,r->size,(uintptr_t)data,size) ||
            d3dx_shadow_overlap(s->base+r->first,r->size,(uintptr_t)flags,size)) goto fail;
    }
    pos=s->range_count;
    while (pos && s->ranges[pos-1].first>first) {
        s->ranges[pos]=s->ranges[pos-1]; --pos;
    }
    s->ranges[pos]=(d3dx_shadow_range){first,size,data,flags};
    ++s->range_count; s->total_size+=size; return 1;
fail:
    free(data); free(flags); return 0;
}
static inline int d3dx_shadow_init(d3dx_shadow *s, uintptr_t base, uint32_t first,
                                   size_t size, void *ctx,
                                   uint32_t (*alloc)(void *, uint32_t),
                                   void (*free_guest)(void *, uint32_t))
{
    if (!s || !alloc || !free_guest || !first || !size || size>D3DX_SHADOW_MAX ||
        (uint64_t)size>UINT64_C(0x100000000)-first ||
        base>UINTPTR_MAX-first || base+first>UINTPTR_MAX-(size-1) ||
        d3dx_shadow_overlap(base+first,size,(uintptr_t)s,sizeof(*s))) return 0;
    memset(s,0,sizeof(*s));
    s->base=base; s->alloc_ctx=ctx; s->alloc=alloc; s->free_guest=free_guest;
    if (!d3dx_shadow_add_range(s,first,size)) { memset(s,0,sizeof(*s)); return 0; }
    return 1;
}
static inline void d3dx_shadow_destroy(d3dx_shadow *s)
{ if (s) { for (size_t i=0;i<s->range_count;++i) {
    free(s->ranges[i].data); free(s->ranges[i].flags);
  } memset(s,0,sizeof(*s)); } }

static inline uint32_t d3dx_shadow_alloc_cb(void *ctx, uint32_t size)
{ d3dx_shadow *s=(d3dx_shadow *)ctx; return s->alloc(s->alloc_ctx,size); }
static inline void d3dx_shadow_free_cb(void *ctx, uint32_t p)
{ d3dx_shadow *s=(d3dx_shadow *)ctx; s->free_guest(s->alloc_ctx,p); }

static inline int d3dx_shadow_begin(d3dx_shadow *s)
{
    if (!s || !s->range_count || s->busy) return 0;
    for (size_t i=0;i<s->range_count;++i) memset(s->ranges[i].flags,0,s->ranges[i].size);
    s->busy=1; s->written=0;
    s->failure=(ngc_result){NGC_OK,0,0}; return 1;
}
static inline void *d3dx_shadow_map_cb(void *ctx, uint32_t addr, size_t len, int write)
{
    d3dx_shadow *s=(d3dx_shadow *)ctx; d3dx_shadow_range *r=NULL; size_t start, end, i;
    if (!s || !s->busy || s->failure.status!=NGC_OK) return NULL;
    if (addr && len && (write==0 || write==1)) for (i=0;i<s->range_count;++i) {
        d3dx_shadow_range *x=&s->ranges[i];
        if (addr>=x->first && (size_t)(addr-x->first)<x->size &&
            len<=x->size-(size_t)(addr-x->first)) { r=x; break; }
    }
    if (!r) {
        s->failure=(ngc_result){NGC_INVALID,0,0}; return NULL;
    }
    start=(size_t)(addr-r->first);
    end=start+len;
    for (i=start; i<end;) {
        size_t j, n; ngc_result copy;
        if (r->flags[i]&1) { ++i; continue; }
        for (j=i; j<end && !(r->flags[j]&1) && j-i<NGC_MAX_COPY; ++j) { }
        n=j-i; copy=ngc_read(s->base,r->first+(uint32_t)i,r->data+i,n);
        if (copy.status!=NGC_OK) { s->failure=copy; return NULL; }
        memset(r->flags+i,1,n); i=j;
    }
    if (write) for (i=start; i<end; ++i) r->flags[i]|=2;
    return r->data+start;
}
static inline d3dx_shadow_result d3dx_shadow_finish(d3dx_shadow *s, uint32_t value)
{
    d3dx_shadow_result out; size_t i, k;
    if (s->failure.status==NGC_OK) {
        for (k=0; k<s->range_count && s->failure.status==NGC_OK; ++k) {
            d3dx_shadow_range *range=&s->ranges[k];
            for (i=0; i<range->size;) {
                size_t j; ngc_result r;
                if (!(range->flags[i]&2)) { ++i; continue; }
                for (j=i; j<range->size && (range->flags[j]&2) && j-i<NGC_MAX_COPY; ++j) { }
                r=ngc_write(s->base,range->first+(uint32_t)i,range->data+i,j-i);
                s->written+=r.transferred;
                if (r.status!=NGC_OK) { s->failure=r; break; }
                i=j;
            }
        }
    }
    out=(d3dx_shadow_result){value,s->failure.status==NGC_OK,s->failure,s->written};
    s->busy=0; return out;
}
static inline d3dx_shadow_result d3dx_shadow_bad(void)
{ return (d3dx_shadow_result){D3DX_COM_INVALIDCALL,0,{NGC_INVALID,0,0},0}; }

static inline d3dx_shadow_result d3dx_shadow_create(d3dx_shadow *s, d3dx_com_table *t,
                                                   const void *shader, size_t len, uint32_t vt)
{
    d3dx_com_env env; uint32_t value; d3dx_shadow_result r;
    if (!d3dx_shadow_begin(s)) return d3dx_shadow_bad();
    env=(d3dx_com_env){s,d3dx_shadow_alloc_cb,d3dx_shadow_free_cb,d3dx_shadow_map_cb};
    value=d3dx_com_create(t,&env,shader,len,vt);
    r=d3dx_shadow_finish(s,value);
    if (!r.ok && value==D3DX_COM_OK) {
        /* Keep allocator callbacks from reentering during post-commit cleanup. */
        s->busy=1; d3dx_com_release(t); s->busy=0;
        r.value=D3DX_COM_OUTOFMEMORY;
    }
    return r;
}
static inline d3dx_shadow_result d3dx_shadow_invoke(d3dx_shadow *s, d3dx_com_table *t,
                                                   unsigned slot, const uint32_t *args)
{
    uint32_t value; d3dx_shadow_result r;
    if (!s || !t || t->env.ctx!=s || t->env.map!=d3dx_shadow_map_cb ||
        !d3dx_shadow_begin(s)) return d3dx_shadow_bad();
    /* The bridge rejects null/overflow before map_cb; QI otherwise reports
     * NOTIMPL even though it could not clear its required output. */
    if (slot==0 && args && (!args[2] || args[2]>UINT32_MAX-3u)) {
        s->failure=(ngc_result){NGC_INVALID,0,0};
        return d3dx_shadow_finish(s,D3DX_COM_INVALIDCALL);
    }
    value=d3dx_com_invoke(t,slot,args);
    /* These methods write nothing on a bridge error, even if a write-map was
     * obtained before an overflow/invalid argument rejected a later map. */
    if ((slot==5 || slot==6) && value!=D3DX_COM_OK)
        for (size_t i=0;i<s->range_count;++i) memset(s->ranges[i].flags,0,s->ranges[i].size);
    r=d3dx_shadow_finish(s,value);
    if (!r.ok) r.value=D3DX_COM_INVALIDCALL;
    return r;
}
#endif
