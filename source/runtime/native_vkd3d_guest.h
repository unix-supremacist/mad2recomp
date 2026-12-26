#ifndef MAD2_NATIVE_VKD3D_GUEST_H
#define MAD2_NATIVE_VKD3D_GUEST_H
/* Input staging for a future D3DXCompileShader dispatcher. All guest bytes
 * are copied via process_vm_readv; no guest pointer is borrowed. This does not
 * pin mappings or create an atomic snapshot. Guest include is preserved as an
 * opaque address and is NOT invoked; the compiler backend rejects actual
 * includes. A caller must enforce output and object lifetime separately. */
#include "native_guest_copy.h"
#include "native_vkd3d_compiler.h"
#define NVG_MAX_NAME 256u
#define NVG_MAX_MACRO_VALUE 4096u
/* Fields match D3DXCompileShader's first seven arguments. */
typedef struct { uint32_t source,length,defines,include,entry,profile,flags; } nvg_request;
typedef struct {
    unsigned char *source; size_t length;
    char *entry,*profile;
    nvc_macro macros[NVC_MAX_MACROS]; unsigned macro_count;
    uint32_t include,flags;
} nvg_input;
enum {NVG_OK=0,NVG_INVALID,NVG_BAD_GUEST,NVG_NO_MEMORY};
static inline void nvg_input_free(nvg_input *in) {
    if(!in)return;
    free(in->source);free(in->entry);free(in->profile);
    for(unsigned i=0;i<in->macro_count;i++){free((void *)in->macros[i].name);free((void *)in->macros[i].value);}
    memset(in,0,sizeof(*in));
}
/* Reads through the terminating NUL without touching any following page. */
static inline int nvg_string(uintptr_t base,uint32_t addr,unsigned cap,char **out) {
    if(!addr || !out || !cap)return NVG_INVALID;
    char *p=malloc((size_t)cap+1);if(!p)return NVG_NO_MEMORY;
    for(unsigned i=0;i<=cap;i++) {
        if((uint64_t)addr+i>UINT32_MAX || ngc_read(base,addr+i,p+i,1).status!=NGC_OK){free(p);return NVG_BAD_GUEST;}
        if(!p[i]){*out=p;return NVG_OK;}
    }
    free(p);return NVG_INVALID;
}
/* q/out must be separate; out must be zero-initialized or released first.
 * On failure out remains unchanged, and all temporary copies are released. */
static inline int nvg_gather(uintptr_t base,const nvg_request *q,nvg_input *out) {
    nvg_input t={0};int status=NVG_INVALID;
    if(!q || !out || out->source || out->entry || out->profile || out->macro_count ||
       !q->source || !q->length || q->length>NVC_MAX_SOURCE || !q->entry || !q->profile)
        return NVG_INVALID;
    t.source=malloc(q->length);if(!t.source)return NVG_NO_MEMORY;
    if(ngc_read(base,q->source,t.source,q->length).status!=NGC_OK){status=NVG_BAD_GUEST;goto fail;}
    t.length=q->length;t.flags=q->flags;t.include=q->include;
    status=nvg_string(base,q->entry,NVG_MAX_NAME,&t.entry);if(status)goto fail;
    status=nvg_string(base,q->profile,NVG_MAX_NAME,&t.profile);if(status)goto fail;
    if(!*t.entry || !*t.profile){status=NVG_INVALID;goto fail;}
    if(q->defines)for(unsigned i=0;i<=NVC_MAX_MACROS;i++) {
        uint64_t addr=(uint64_t)q->defines+(uint64_t)i*8;unsigned char pair[8];uint32_t name,value;
        if(addr+8>UINT64_C(0x100000000) || ngc_read(base,(uint32_t)addr,pair,8).status!=NGC_OK){status=NVG_BAD_GUEST;goto fail;}
        name=(uint32_t)pair[0]|((uint32_t)pair[1]<<8)|((uint32_t)pair[2]<<16)|((uint32_t)pair[3]<<24);
        value=(uint32_t)pair[4]|((uint32_t)pair[5]<<8)|((uint32_t)pair[6]<<16)|((uint32_t)pair[7]<<24);
        if(!name) { *out=t;return NVG_OK; }
        if(i==NVC_MAX_MACROS){status=NVG_INVALID;goto fail;}
        char *s=NULL;status=nvg_string(base,name,NVG_MAX_NAME,&s);if(status)goto fail;
        t.macros[i].name=s;t.macro_count=i+1;
        if(!*s){status=NVG_INVALID;goto fail;}
        if(value){s=NULL;status=nvg_string(base,value,NVG_MAX_MACRO_VALUE,&s);if(status)goto fail;t.macros[i].value=s;}
    }
    *out=t;return NVG_OK;
fail:
    nvg_input_free(&t);return status;
}
#endif
