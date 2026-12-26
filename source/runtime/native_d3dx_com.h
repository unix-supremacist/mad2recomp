#ifndef NATIVE_D3DX_COM_H
#define NATIVE_D3DX_COM_H

/* Guest-facing ID3DXConstantTable bridge; not a host-native COM vtable.
 *
 * Integration (runtime's COM dispatcher and guest arena remain caller-owned):
 * 1. Provide alloc/free/map. A map(write=1) range must be readable AND writable;
 *    map must reject unmapped/protected/overflowing ranges and keep returned
 *    pointers valid throughout the call. alloc returns a unique live guest
 *    range and free invalidates it. Guest addresses are uint32_t even on x64.
 * 2. Obtain the TRUE readable extent for the shader, not a guess or a value
 *    read from untrusted memory. create() consumes a host pointer to that
 *    extent, validates it with the CTAB parser, and owns independent host and
 *    guest copies of the CTAB. If no extent is available, return failure.
 * 3. Allocate one 27-slot fake guest vtable with d3dx_com_argc, first ensuring
 *    com_vt_next <= COM_MAX_METHODS-27 (com_vtbl_new currently wraps slots).
 *    Keep a zero-initialized d3dx_com_table per live guest object in a registry
 *    keyed by table.guest; publish that address through the D3DX output parameter
 *    only on create success. Clear the guest output on failure.
 * 4. Route all calls on that vtable to invoke(table,slot,args), where args
 *    are the guest stack words INCLUDING self. Put the return in guest EAX,
 *    and perform normal stdcall cleanup using 4*d3dx_com_argc[slot] bytes.
 *    On Release returning zero remove/free the registry entry; invoke already
 *    releases the host CTAB copy and guest allocation. The shared vtable must
 *    outlive every table. Serialize registry, create, invoke and final release.
 *
 * Supports reflected top-level non-struct constants and names, table/buffer
 * descriptors and indexed enumeration. QueryInterface and setters fail with
 * E_NOTIMPL; array-element lookup returns NULL. Nested struct lookup, array
 * elements, multi-description samplers, full D3DX compatibility and setters
 * are not implemented. GetConstantDesc writes at most one description and
 * honors an input count of zero. A handle, name, creator or default pointer is
 * valid only through final Release. CTAB parser restrictions apply; it checks
 * the CTAB, not the rest of the shader. No Wine or device calls occur here. */
#include "native_d3dx_ctab.h"
#include <stdlib.h>

#define D3DX_COM_OK 0u
#define D3DX_COM_INVALIDCALL 0x8876086cu
#define D3DX_COM_OUTOFMEMORY 0x8007000eu
#define D3DX_COM_NOTIMPL 0x80004001u
#define D3DX_COM_INVALIDDATA 0x88760b59u

typedef struct {
    void *ctx;
    uint32_t (*alloc)(void *ctx, uint32_t size);
    void (*free)(void *ctx, uint32_t address);
    /* Return a contiguous pointer to the WHOLE range, or NULL. write is 0/1. */
    void *(*map)(void *ctx, uint32_t address, size_t size, int write);
} d3dx_com_env;

typedef struct {
    d3dx_com_env env;
    d3dx_ctab ctab;                  /* borrowed from host_copy */
    unsigned char *host_copy;
    uint32_t guest, size, data_guest, refs;
} d3dx_com_table;

/* t must be zero-initialized and not live. vt is a 27-slot fake guest vtable.
 * Returns a HRESULT. On failure t stays zero, with any allocations released.
 * The supplied shader need remain valid only until this function returns. */
static inline uint32_t d3dx_com_create(d3dx_com_table *t, const d3dx_com_env *env,
                                       const void *shader, size_t len, uint32_t vt)
{
    d3dx_ctab in; unsigned char *copy, *g; uint32_t size, base; size_t h;
    if (!t || !env || !env->alloc || !env->free || !env->map || !vt || t->refs)
        return D3DX_COM_INVALIDCALL;
    if (!d3dx_ctab_parse(&in, shader, len)) return D3DX_COM_INVALIDDATA;
    for (uint32_t i=0; i<in.constant_count; ++i) {
        d3dx_ctab_constant c;
        if (!d3dx_ctab_get(&in,i,&c) ||
            (uint64_t)c.rows*c.columns*c.elements*4u > UINT32_MAX)
            return D3DX_COM_INVALIDDATA;
    }
    h = 4u + (size_t)in.constant_count * 4u;
    if (h > UINT32_MAX || in.size > UINT32_MAX - h) return D3DX_COM_OUTOFMEMORY;
    size = (uint32_t)(h + in.size);
    copy = (unsigned char *)malloc(in.size ? in.size : 1);
    if (!copy) return D3DX_COM_OUTOFMEMORY;
    memcpy(copy, in.data, in.size);
    base = env->alloc(env->ctx, size);
    if (!base || (uint64_t)base + size > UINT64_C(0x100000000) ||
        !(g = (unsigned char *)env->map(env->ctx, base, size, 1))) {
        if (base) env->free(env->ctx, base);
        free(copy); return D3DX_COM_OUTOFMEMORY;
    }
    memset(g, 0, h); g[0]=(unsigned char)vt; g[1]=(unsigned char)(vt>>8);
    g[2]=(unsigned char)(vt>>16); g[3]=(unsigned char)(vt>>24);
    memcpy(g+h, copy, in.size);
    memset(t, 0, sizeof(*t)); t->env = *env; t->host_copy = copy; t->ctab = in;
    t->ctab.creator = (const char *)copy + (in.creator - (const char *)in.data);
    t->ctab.target = in.target ? (const char *)copy + (in.target - (const char *)in.data) : NULL;
    t->ctab.data = copy; t->guest=base; t->size=size;
    t->data_guest=base+(uint32_t)h; t->refs=1;
    return D3DX_COM_OK;
}

/* Release() is finalized by the dispatch adapter; callers must serialize all
 * table operations including final release, and keep t alive until then. */
static inline uint32_t d3dx_com_release(d3dx_com_table *t)
{
    uint32_t refs;
    if (!t || !t->refs) return 0;
    refs=--t->refs;
    if (!refs) {
        t->env.free(t->env.ctx,t->guest);
        free(t->host_copy);
        memset(t,0,sizeof(*t));
    }
    return refs;
}
/* The SDK vtable has 27 slots; stdcall counts include this. Wire exactly
 * these counts into com_vtbl_new() and always pop 4*argc bytes. */
static const uint8_t d3dx_com_argc[27] = {
    3,1,1,1,1,2,4,2,3,3,3,2,5,4,5,4,5,4,5,4,5,4,5,5,4,5,5
};
static inline void d3dx_com_put32(unsigned char *p, uint32_t v)
{ p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8); p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24); }
static inline void *d3dx_com_map(d3dx_com_table *t, uint32_t p, size_t n, int write)
{
    if (!p || (uint64_t)n > UINT64_C(0x100000000)-(uint64_t)p) return NULL;
    return t->env.map(t->env.ctx,p,n,write);
}
/* Comparison reads at most the candidate's length + 1 bytes; the mapping
 * callback must reject non-readable memory. No guest string is trusted. */
static inline int d3dx_com_name_is(d3dx_com_table *t, uint32_t p, const char *s)
{
    size_t i;
    for (i=0;;++i) {
        const unsigned char *b;
        if ((uint64_t)p+i>UINT32_MAX || !(b=d3dx_com_map(t,p+(uint32_t)i,1,0))) return 0;
        if (*b != (unsigned char)s[i]) return 0;
        if (!*b) return 1;
    }
}
static inline int d3dx_com_find(d3dx_com_table *t, uint32_t name)
{
    d3dx_ctab_constant c;
    for (uint32_t i=0; i<t->ctab.constant_count; ++i)
        if (d3dx_ctab_get(&t->ctab,i,&c) && d3dx_com_name_is(t,name,c.name)) return (int)i;
    return -1;
}
static inline int d3dx_com_index(d3dx_com_table *t, uint32_t h)
{
    uint32_t first=t->guest+4;
    if (h>=first && (h-first)%4 == 0 && (h-first)/4<t->ctab.constant_count)
        return (int)((h-first)/4);
    return d3dx_com_find(t,h); /* D3DXGetShaderConstantTable accepts string handles. */
}
/* Arguments include self at a[0]; caller must pass d3dx_com_argc[slot]
 * captured guest words. Returns the guest EAX, not a host pointer. */
static inline uint32_t d3dx_com_invoke(d3dx_com_table *t, unsigned slot, const uint32_t *a)
{
    unsigned char *p, *count; d3dx_ctab_constant c; int i; uint32_t val[12];
    if (!t || !t->refs || !a || a[0]!=t->guest || slot>=27) return D3DX_COM_INVALIDCALL;
    switch (slot) {
    case 0: /* QueryInterface is deliberately not implemented. */
        p=d3dx_com_map(t,a[2],4,1); if (p) d3dx_com_put32(p,0);
        return D3DX_COM_NOTIMPL;
    case 1:
        if (t->refs==UINT32_MAX) return UINT32_MAX;
        return ++t->refs;
    case 2: return d3dx_com_release(t);
    case 3: return t->data_guest;
    case 4: return (uint32_t)t->ctab.size;
    case 5:
        p=d3dx_com_map(t,a[1],12,1); if (!p) return D3DX_COM_INVALIDCALL;
        d3dx_com_put32(p,t->data_guest+(uint32_t)(t->ctab.creator-(const char *)t->ctab.data));
        d3dx_com_put32(p+4,t->ctab.version); d3dx_com_put32(p+8,t->ctab.constant_count);
        return D3DX_COM_OK;
    case 6:
        i=d3dx_com_index(t,a[1]);
        if (i<0 || !d3dx_ctab_get(&t->ctab,(uint32_t)i,&c)) return D3DX_COM_INVALIDCALL;
        count=a[3] ? d3dx_com_map(t,a[3],4,1) : NULL;
        if (a[3] && !count) return D3DX_COM_INVALIDCALL;
        /* pCount is capacity on input. Never write into a zero-size array. */
        if (a[2] && (!count || d3dx_ctab_u32(count))) {
            p=d3dx_com_map(t,a[2],48,1); if (!p) return D3DX_COM_INVALIDCALL;
            val[0]=t->data_guest+(uint32_t)(c.name-(const char *)t->ctab.data);
            val[1]=c.register_set; val[2]=c.register_index; val[3]=c.register_count;
            val[4]=c.class_id; val[5]=c.type; val[6]=c.rows; val[7]=c.columns;
            val[8]=c.elements; val[9]=0; val[10]=(uint32_t)c.rows*c.columns*c.elements*4u;
            val[11]=c.default_value ? t->data_guest+(uint32_t)(c.default_value-t->ctab.data) : 0;
            for (unsigned k=0;k<12;++k) d3dx_com_put32(p+4*k,val[k]);
        }
        if (count) d3dx_com_put32(count,a[2] && !d3dx_ctab_u32(count) ? 0u : 1u);
        return D3DX_COM_OK;
    case 7:
        i=d3dx_com_index(t,a[1]);
        return i>=0 && d3dx_ctab_get(&t->ctab,(uint32_t)i,&c) && c.register_set==3 ? c.register_index : UINT32_MAX;
    case 8:
        return !a[1] && a[2]<t->ctab.constant_count ? t->guest+4+4*a[2] : 0;
    case 9:
        if (a[1]) return 0; /* parser rejects struct constants */
        i=d3dx_com_find(t,a[2]); return i>=0 ? t->guest+4+4*(uint32_t)i : 0;
    case 10: return 0; /* array element handles are not implemented */
    default: return D3DX_COM_NOTIMPL; /* all setters */
    }
}
#endif
