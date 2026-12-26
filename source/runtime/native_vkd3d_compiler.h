#ifndef MAD2_NATIVE_VKD3D_COMPILER_H
#define MAD2_NATIVE_VKD3D_COMPILER_H
/* Native vkd3d HLSL backend. Host pointers only; this is not a guest ABI.
 * The caller owns the returned copies and must call nvc_result_free().
 * Zero flags are supported. Include requests are explicitly rejected, never
 * delegated to vkd3d's default host filesystem handler. Macro strings and
 * source must remain valid for the duration of the synchronous call.
 * The library path must be supplied by the embedding application. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <dlfcn.h>
#endif
/* The backend uses the workspace-local vkd3d development header. It is a
 * build-time declaration only; the compiler library is loaded at runtime. */
#include <vkd3d_shader.h>
#define NVC_MAX_SOURCE ((size_t)1048576)
#define NVC_MAX_OUTPUT ((size_t)1048576)
#define NVC_MAX_MACROS 128u
typedef struct { const char *name, *value; } nvc_macro;
typedef struct { unsigned char *code; size_t size; char *messages; } nvc_result;
enum { NVC_OK=0, NVC_INVALID, NVC_NO_LIBRARY, NVC_UNSUPPORTED,
       NVC_COMPILE_ERROR, NVC_INCLUDE_UNSUPPORTED, NVC_NO_MEMORY };
static inline void nvc_result_free(nvc_result *r) {
    if (!r) return; free(r->code);free(r->messages);memset(r,0,sizeof(*r));
}
static int nvc_deny_open(const char *filename, bool local, const char *parent,
                         void *ctx, struct vkd3d_shader_code *out) {
    (void)filename;(void)local;(void)parent;(void)out;
    *(int *)ctx=1;return VKD3D_ERROR_NOT_IMPLEMENTED;
}
static void nvc_deny_close(const struct vkd3d_shader_code *code,void *ctx) {
    (void)code;(void)ctx;
}
static inline int nvc_compile(const char *library,const void *source,size_t length,
                              const char *entry,const char *profile,uint32_t flags,
                              const nvc_macro *macros,unsigned count,nvc_result *result) {
    struct vkd3d_shader_macro vm[NVC_MAX_MACROS];
    struct vkd3d_shader_hlsl_source_info hlsl={0};
    struct vkd3d_shader_preprocess_info pp={0};
    struct vkd3d_shader_compile_info ci={0};
    struct vkd3d_shader_code compiled={0};
    char *messages=NULL;void *lib;int status=NVC_COMPILE_ERROR,denied=0,rc;
    if (!result) return NVC_INVALID;
    /* Results must be zero-initialized or released before reuse. */
    if (result->code || result->messages || result->size) return NVC_INVALID;
    if (!library || !*library || !source || !length || length>NVC_MAX_SOURCE ||
        !entry || !*entry || !profile || !*profile || count>NVC_MAX_MACROS ||
        (count && !macros)) return NVC_INVALID;
    if (flags) return NVC_UNSUPPORTED;
    for (unsigned i=0;i<count;i++) {
        if (!macros[i].name || !*macros[i].name) return NVC_INVALID;
        vm[i].name=macros[i].name;vm[i].value=macros[i].value;
    }
    lib=dlopen(library,RTLD_NOW|RTLD_LOCAL);if(!lib)return NVC_NO_LIBRARY;
    __typeof__(&vkd3d_shader_compile) compile=dlsym(lib,"vkd3d_shader_compile");
    __typeof__(&vkd3d_shader_free_shader_code) freecode=dlsym(lib,"vkd3d_shader_free_shader_code");
    __typeof__(&vkd3d_shader_free_messages) freemsg=dlsym(lib,"vkd3d_shader_free_messages");
    if(!compile || !freecode || !freemsg){dlclose(lib);return NVC_NO_LIBRARY;}
    hlsl.type=VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO;
    hlsl.entry_point=entry;hlsl.profile=profile;
    pp.type=VKD3D_SHADER_STRUCTURE_TYPE_PREPROCESS_INFO;pp.next=&hlsl;
    pp.macros=count ? vm : NULL;pp.macro_count=count;
    pp.pfn_open_include=nvc_deny_open;pp.pfn_close_include=nvc_deny_close;pp.include_context=&denied;
    ci.type=VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;ci.next=&pp;
    ci.source.code=source;ci.source.size=length;ci.source_type=VKD3D_SHADER_SOURCE_HLSL;
    ci.target_type=VKD3D_SHADER_TARGET_D3D_BYTECODE;ci.log_level=VKD3D_SHADER_LOG_WARNING;
    rc=compile(&ci,&compiled,&messages);
    if(messages) {
        size_t n=strnlen(messages,65536);result->messages=malloc(n+1);
        if(!result->messages){status=NVC_NO_MEMORY;goto done;}
        memcpy(result->messages,messages,n);result->messages[n]=0;
    }
    if(denied){status=NVC_INCLUDE_UNSUPPORTED;goto done;}
    if(rc<0 || !compiled.code || compiled.size<8 || compiled.size>NVC_MAX_OUTPUT || (compiled.size&3)) goto done;
    result->code=malloc(compiled.size);if(!result->code){status=NVC_NO_MEMORY;goto done;}
    memcpy(result->code,compiled.code,compiled.size);result->size=compiled.size;status=NVC_OK;
done:
    if(compiled.code)freecode(&compiled);if(messages)freemsg(messages);dlclose(lib);
    if(status==NVC_NO_MEMORY)nvc_result_free(result);
    return status;
}
#endif
