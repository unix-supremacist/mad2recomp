#ifndef NATIVE_D3DX_BUFFER_SAFE_H
#define NATIVE_D3DX_BUFFER_SAFE_H
/* Checked-copy adapter around native_d3dx_buffer.h. The object must have a
 * stable address and be serialized by the caller, including final Release.
 * alloc/free must own unique guest ranges; this API does not pin mappings,
 * sandbox identity address space, prevent races or guarantee atomic writes.
 * Failed/short writes may have modified a prefix and are never retried.
 * create stages all bytes in host storage and publishes no object on failure.
 * QueryInterface reads IID before output, preserving overlap, and increments
 * the reference count only after a complete output write. */
#include "native_d3dx_buffer.h"
#include "native_guest_copy.h"
#include <stdlib.h>
#define D3DX_BUFFER_SAFE_MAX ((size_t)1048576)
typedef struct {
    uintptr_t base; void *ctx;
    uint32_t (*alloc)(void *,uint32_t);
    void (*free)(void *,uint32_t);
} d3dx_buffer_safe_env;
typedef struct {
    d3dx_buffer object;
    d3dx_buffer_safe_env env;
    uint32_t allocated, allocated_size;
    unsigned char *stage;
} d3dx_buffer_safe;
static uint32_t d3dx_buffer_safe_alloc(void *ctx,uint32_t size) {
    d3dx_buffer_safe *b=(d3dx_buffer_safe *)ctx;
    uint32_t p=b->env.alloc(b->env.ctx,size);if(!p)return 0;
    b->stage=(unsigned char *)malloc(size);
    if(!b->stage){b->env.free(b->env.ctx,p);return 0;}
    b->allocated=p;b->allocated_size=size;return p;
}
static void d3dx_buffer_safe_free_cb(void *ctx,uint32_t p) {
    d3dx_buffer_safe *b=(d3dx_buffer_safe *)ctx;
    free(b->stage);b->stage=NULL;b->env.free(b->env.ctx,p);
    b->allocated=0;b->allocated_size=0;
}
static void *d3dx_buffer_safe_map(void *ctx,uint32_t p,size_t n,int write) {
    d3dx_buffer_safe *b=(d3dx_buffer_safe *)ctx;
    if(!write || !b->stage || p!=b->allocated || n!=b->allocated_size)return NULL;
    return b->stage;
}
static inline uint32_t d3dx_buffer_safe_create(d3dx_buffer_safe *b,const d3dx_buffer_safe_env *env,
                                                const void *data,size_t n,uint32_t vt) {
    d3dx_buffer_env inner;uint32_t rc;size_t pos;
    if(!b || !env || !env->alloc || !env->free || b->object.refs || b->stage || b->allocated)
        return D3DX_BUFFER_INVALIDCALL;
    if(n>D3DX_BUFFER_SAFE_MAX)return D3DX_BUFFER_OUTOFMEMORY;
    b->env=*env;inner=(d3dx_buffer_env){b,d3dx_buffer_safe_alloc,d3dx_buffer_safe_free_cb,d3dx_buffer_safe_map};
    rc=d3dx_buffer_create(&b->object,&inner,data,n,vt);
    if(rc!=D3DX_BUFFER_OK)return rc;
    for(pos=0;pos<b->allocated_size;) {
        size_t remain=b->allocated_size-pos,chunk=remain>NGC_MAX_COPY ? NGC_MAX_COPY : remain;
        ngc_result wr=ngc_write(b->env.base,b->allocated+(uint32_t)pos,b->stage+pos,chunk);
        if(wr.status!=NGC_OK){d3dx_buffer_release(&b->object);return D3DX_BUFFER_POINTER;}
        pos+=chunk;
    }
    free(b->stage);b->stage=NULL;return D3DX_BUFFER_OK;
}
static inline uint32_t d3dx_buffer_safe_invoke(d3dx_buffer_safe *b,unsigned slot,const uint32_t *a) {
    if(!b || !b->object.refs || !a || a[0]!=b->object.guest || slot>=5)return D3DX_BUFFER_INVALIDCALL;
    if(slot==0) {
        static const unsigned char unk[16]={0,0,0,0,0,0,0,0,0xc0,0,0,0,0,0,0,0x46};
        static const unsigned char buf[16]={0x08,0xfb,0xa5,0x8b,0x95,0x51,0xe2,0x40,0xac,0x58,0x0d,0x98,0x9c,0x3a,0x01,0x02};
        unsigned char iid[16],out[4];uint32_t value=0,hr=D3DX_BUFFER_POINTER;
        if(!a[2])return D3DX_BUFFER_POINTER;
        if(a[1] && ngc_read(b->env.base,a[1],iid,sizeof iid).status==NGC_OK) {
            if(memcmp(iid,unk,16) && memcmp(iid,buf,16))hr=D3DX_BUFFER_NOINTERFACE;
            else if(b->object.refs==UINT32_MAX)hr=D3DX_BUFFER_OUTOFMEMORY;
            else {hr=D3DX_BUFFER_OK;value=b->object.guest;}
        }
        d3dx_buffer_put32(out,value);
        if(ngc_write(b->env.base,a[2],out,sizeof out).status!=NGC_OK)return D3DX_BUFFER_POINTER;
        if(hr==D3DX_BUFFER_OK)++b->object.refs;
        return hr;
    }
    return d3dx_buffer_invoke(&b->object,slot,a);
}
#endif
