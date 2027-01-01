/* Opt-in native D3DX shader constant-table bridge.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- native D3DX constant-table bridge (opt-in) ----------------------
 * MAD2_NATIVE_D3DX_CTAB=1: D3DXGetShaderConstantTable builds a real
 * ID3DXConstantTable from the engine's shader bytes, for the two verified
 * static-shader caller chains only (ra/caller/saved-pointer/byte-count all
 * must match the frame evidence; anything else fails closed to the old
 * E_FAIL behavior). Guest maps are created once at startup with
 * MAP_FIXED_NOREPLACE and native32 implements no mprotect/munmap/
 * VirtualProtect/VirtualFree, so range validation against the known regions
 * is stable for the process lifetime. Ranges outside them are refused and
 * the bridge fails closed. This does not pin pages or make writes atomic: a
 * short copy may already have changed a word. All table operations are
 * serialized by g_d3dxct_mu. */
#ifdef MAD2_NATIVE32
#define MAD2_D3DX_REG 32u
static struct { u32 live; d3dx_com_table t; } g_d3dxct_reg[MAD2_D3DX_REG];
static pthread_mutex_t g_d3dxct_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 g_d3dxct_vt, g_d3dxct_first;

static void mad2_d3dx_map_reject(u32 addr, size_t n, int write) {
    static unsigned logged, nseen;
    static u32 seen[16];
    for (unsigned i = 0; i < nseen; i++) if (seen[i] == addr) return;
    if (nseen < 16) seen[nseen++] = addr;
    if (logged++ < 24)
        fprintf(stderr, "mad2-d3dx: map reject addr=%08x size=%zu write=%d\n", addr, n, write);
}

static void *mad2_d3dx_map(void *ctx, u32 addr, size_t n, int write) {
    (void)ctx;
    if (!addr) { mad2_d3dx_map_reject(addr, n, write); return NULL; }
    u64 lo = addr, hi = lo + n;
    if (n && hi > 0x100000000ull) { mad2_d3dx_map_reject(addr, n, write); return NULL; }
    if (!n) return xrc_mem + addr;
    if ((lo >= 0x80000000ull && hi <= 0xc0000000ull) ||
        (lo >= (u64)(STACK_TOP - 0x04000000u) && hi <= (u64)STACK_TOP) ||
        (lo >= GUEST_STR_START && hi <= GUEST_STR_LIMIT) ||
        (lo >= (u64)TEB_ADDR && hi <= (u64)TEB_ADDR + 0x10000ull) ||
        (lo >= GUEST_TLS_ARRAY && hi <= (u64)GUEST_TLS_ARRAY + 0x10000ull))
        return xrc_mem + addr;
    for (unsigned i = 0; i < nmodules; i++)
        if (lo >= modules[i].base && hi <= (u64)modules[i].base + modules[i].size)
            return xrc_mem + addr;
    mad2_d3dx_map_reject(addr, n, write);
    return NULL;
}
static u32 mad2_d3dx_alloc(void *ctx, u32 n) { (void)ctx; return guest_try_alloc(n); }
static void mad2_d3dx_free(void *ctx, u32 p) { (void)ctx; guest_free(p); }

#define MAD2_D3DX_BUFFER_REG 32u
static struct { u32 live; d3dx_buffer_safe b; } g_d3dxbuf_reg[MAD2_D3DX_BUFFER_REG];
static pthread_mutex_t g_d3dxbuf_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 g_d3dxbuf_vt, g_d3dxbuf_first;
/* The registered object's address must remain stable: the copy adapter's
 * callbacks point at the object. Registry, creation and dispatch share a lock. */
static u32 mad2_d3dx_buffer_create(const void *data, size_t len) {
    u32 guest=0;
    pthread_mutex_lock(&g_d3dxbuf_mu);
    if (!g_d3dxbuf_vt) {
        g_d3dxbuf_vt=com_vtbl_new(5,d3dx_buffer_argc);
        g_d3dxbuf_first=(rd32(g_d3dxbuf_vt)-COM_VT_BASE)/4;
    }
    for (unsigned i=0;i<MAD2_D3DX_BUFFER_REG;i++) if (!g_d3dxbuf_reg[i].live) {
        d3dx_buffer_safe_env env={(uintptr_t)xrc_mem,NULL,mad2_d3dx_alloc,mad2_d3dx_free};
        d3dx_buffer_safe *b=&g_d3dxbuf_reg[i].b;
        if (d3dx_buffer_safe_create(b,&env,data,len,g_d3dxbuf_vt)==D3DX_BUFFER_OK) {
            g_d3dxbuf_reg[i].live=1;guest=b->object.guest;
        }
        break;
    }
    pthread_mutex_unlock(&g_d3dxbuf_mu);
    return guest;
}
static void mad2_d3dx_buffer_dispatch(XCtx *c,u32 self,unsigned slot,unsigned argc) {
    u32 a[3]={0},r=D3DX_BUFFER_INVALIDCALL;
    if(argc<=3) {
        for(unsigned i=0;i<argc;i++)a[i]=stack_arg(c,i);
        pthread_mutex_lock(&g_d3dxbuf_mu);
        for(unsigned i=0;i<MAD2_D3DX_BUFFER_REG;i++)
            if(g_d3dxbuf_reg[i].live && g_d3dxbuf_reg[i].b.object.guest==self) {
                r=d3dx_buffer_safe_invoke(&g_d3dxbuf_reg[i].b,slot,a);
                if(slot==2 && !r)g_d3dxbuf_reg[i].live=0;
                break;
            }
        pthread_mutex_unlock(&g_d3dxbuf_mu);
    }
    c->eax=r;c->eip=rd32(c->esp);c->esp+=4+4u*argc;
}

static u32 mad2_d3dx_vtable(void) {
    if (!g_d3dxct_vt) {
        u32 vt = com_vtbl_new(27, d3dx_com_argc);
        g_d3dxct_first = (rd32(vt) - COM_VT_BASE) / 4;
        g_d3dxct_vt = vt;
        fprintf(stderr, "mad2-d3dx: table vtable %08x slots %u..%u\n",
                vt, g_d3dxct_first, g_d3dxct_first + 26);
    }
    return g_d3dxct_vt;
}

static u32 mad2_d3dx_table_create(const unsigned char *shader, u32 len) {
    d3dx_com_env env = { NULL, mad2_d3dx_alloc, mad2_d3dx_free, mad2_d3dx_map };
    d3dx_com_table t;
    memset(&t, 0, sizeof t);
    pthread_mutex_lock(&g_d3dxct_mu);
    u32 hr = d3dx_com_create(&t, &env, shader, len, mad2_d3dx_vtable());
    if (hr != D3DX_COM_OK) {
        pthread_mutex_unlock(&g_d3dxct_mu);
        fprintf(stderr, "mad2-d3dx: create HRESULT=%08x len=%u\n", hr, len);
        return 0;
    }
    for (unsigned i = 0; i < MAD2_D3DX_REG; i++) {
        if (!g_d3dxct_reg[i].live) {
            g_d3dxct_reg[i].live = 1;
            g_d3dxct_reg[i].t = t;
            pthread_mutex_unlock(&g_d3dxct_mu);
            fprintf(stderr, "mad2-d3dx: table %08x constants=%u\n", t.guest, t.ctab.constant_count);
            return t.guest;
        }
    }
    pthread_mutex_unlock(&g_d3dxct_mu);
    d3dx_com_release(&t);   /* never publish an unregistered table */
    fprintf(stderr, "mad2-d3dx: registry full\n");
    return 0;
}

static void mad2_d3dx_buffer_discard(u32 guest) {
    pthread_mutex_lock(&g_d3dxbuf_mu);
    for(unsigned i=0;i<MAD2_D3DX_BUFFER_REG;i++)
        if(g_d3dxbuf_reg[i].live && g_d3dxbuf_reg[i].b.object.guest==guest) {
            (void)d3dx_buffer_release(&g_d3dxbuf_reg[i].b.object);
            g_d3dxbuf_reg[i].live=0;break;
        }
    pthread_mutex_unlock(&g_d3dxbuf_mu);
}
static void mad2_d3dx_table_discard(u32 guest) {
    pthread_mutex_lock(&g_d3dxct_mu);
    for(unsigned i=0;i<MAD2_D3DX_REG;i++)
        if(g_d3dxct_reg[i].live && g_d3dxct_reg[i].t.guest==guest) {
            (void)d3dx_com_release(&g_d3dxct_reg[i].t);
            g_d3dxct_reg[i].live=0;break;
        }
    pthread_mutex_unlock(&g_d3dxct_mu);
}
/* Opt-in native compiler. All arguments are copied before any output write;
 * overlapping output slots are rejected. Checked guest writes are not atomic:
 * if publication fails after writing any part of an object pointer, retain
 * that object rather than creating a dangling guest pointer. */
static u32 mad2_d3dx_compile_native(XCtx *c,const char *library) {
    const u32 invalid=0x80070057u, pointer=0x80004003u, notimpl=0x80004001u;
    u32 out[3]={stack_arg(c,7),stack_arg(c,8),stack_arg(c,9)};
    u32 objects[3]={0,0,0},published[3]={0,0,0};
    nvg_request req={stack_arg(c,0),stack_arg(c,1),stack_arg(c,2),stack_arg(c,3),
                     stack_arg(c,4),stack_arg(c,5),stack_arg(c,6)};
    nvg_input input={0};nvc_result result={0};int gathered,compiled;u32 hr=invalid,zero=0;
    if(!out[0])return invalid;
    for(unsigned i=0;i<3;i++) if(out[i]) {
        if((u64)out[i]+4>0x100000000ull)return invalid;
        for(unsigned j=0;j<i;j++)if(out[j] && (u64)out[i]<(u64)out[j]+4 && (u64)out[j]<(u64)out[i]+4)
            return invalid;
    }
    gathered=nvg_gather((uintptr_t)xrc_mem,&req,&input);
    for(unsigned i=0;i<3;i++)if(out[i] && ngc_write((uintptr_t)xrc_mem,out[i],&zero,4).status!=NGC_OK){hr=pointer;goto done;}
    if(gathered!=NVG_OK){hr=gathered==NVG_NO_MEMORY ? 0x8007000eu : invalid;goto done;}
    compiled=nvc_compile(library,input.source,input.length,input.entry,input.profile,input.flags,
                         input.macros,input.macro_count,&result);
    if(compiled==NVC_NO_MEMORY){hr=0x8007000eu;goto done;}
    if(compiled==NVC_UNSUPPORTED || compiled==NVC_INCLUDE_UNSUPPORTED || compiled==NVC_NO_LIBRARY){hr=notimpl;goto done;}
    if(compiled==NVC_INVALID){hr=invalid;goto done;}
    if(out[1] && result.messages && *result.messages) {
        objects[1]=mad2_d3dx_buffer_create(result.messages,strlen(result.messages)+1);
        if(!objects[1]){hr=0x8007000eu;goto done;}
    }
    if(compiled==NVC_OK) {
        objects[0]=mad2_d3dx_buffer_create(result.code,result.size);
        if(!objects[0]){hr=0x8007000eu;goto done;}
        if(out[2]) {
            objects[2]=mad2_d3dx_table_create(result.code,(u32)result.size);
            if(!objects[2]){hr=D3DX_COM_INVALIDDATA;goto done;}
        }
        hr=0;
    } else hr=D3DX_COM_INVALIDDATA;
    /* Publish the primary shader last. A failed/partial write may already
     * expose a prefix; retain any object whose publication was attempted. */
    const unsigned order[3]={2,1,0};
    for(unsigned j=0;j<3;j++) {
        unsigned i=order[j];if(!out[i] || !objects[i])continue;
        published[i]=1;
        if(ngc_write((uintptr_t)xrc_mem,out[i],&objects[i],4).status!=NGC_OK){hr=pointer;goto done;}
    }
done:
    if(hr) {
        if(objects[0] && !published[0])mad2_d3dx_buffer_discard(objects[0]);
        if(objects[1] && !published[1])mad2_d3dx_buffer_discard(objects[1]);
        if(objects[2] && !published[2])mad2_d3dx_table_discard(objects[2]);
    }
    nvc_result_free(&result);nvg_input_free(&input);return hr;
}

/* D3DX takes a pointer with no byte length. Discover a bounded extent by
 * walking instruction/comment lengths to END using checked guest reads, then
 * make one full copy and parse that copy. No borrowed pointer or speculative
 * reads beyond END; concurrent guest mutation can still change the snapshot.
 * Output commits are checked but not atomic and may partially write. */
static u32 mad2_d3dx_input_semantics(XCtx *c) {
    const size_t max=65536;u32 shader=stack_arg(c,0),out=stack_arg(c,1),countp=stack_arg(c,2);
    struct native_d3dx_semantic semantics[32];size_t count=0,pos=4,len=0;u32 *words=NULL,hr=D3DX_COM_INVALIDDATA;
    if(!shader || !countp)return D3DX_COM_INVALIDCALL;
    while(pos+4<=max) {
        unsigned char raw[4];u32 token,op;size_t advance;
        if((u64)shader+pos+4>0x100000000ull || ngc_read((uintptr_t)xrc_mem,shader+(u32)pos,raw,4).status!=NGC_OK)goto done;
        token=d3dx_ctab_u32(raw);op=token&0xffffu;
        if(token==0x0000ffffu){len=pos+4;break;}
        if(op==0xffffu)goto done;
        if(op==0xfffeu){if(token&0x80000000u)goto done;advance=4u+4u*((token>>16)&0x7fffu);}
        else advance=4u+4u*((token>>24)&15u);
        if(advance>max-pos)goto done;
        pos+=advance;
    }
    if(!len || !(words=malloc(len))){hr=len?D3DX_COM_OUTOFMEMORY:D3DX_COM_INVALIDDATA;goto done;}
    if(ngc_read((uintptr_t)xrc_mem,shader,words,len).status!=NGC_OK)goto done;
    for(size_t i=0;i<len/4;i++) {unsigned char *p=(unsigned char *)words+4*i;words[i]=d3dx_ctab_u32(p);}
    enum native_d3dx_sem_status parsed=native_d3dx_input_semantics(words,len/4,semantics,32,&count);
    if(parsed!=NATIVE_D3DX_SEM_OK) {
        const char *dir=getenv("MAD2_D3DX_SEM_DUMP_DIR");
        if(dir && *dir) {
            static unsigned dumped;unsigned id=__sync_fetch_and_add(&dumped,1);
            if(id<32) {
                char path[1024];int n=snprintf(path,sizeof path,"%s/sem-%03u-%08x.bin",dir,id,shader);
                if(n>0 && (size_t)n<sizeof path) {
                    FILE *f=fopen(path,"wb");
                    if(f) {size_t written=fwrite(words,1,len,f);int closed=fclose(f);
                        fprintf(stderr,"mad2-d3dx: sem-dump %s bytes=%zu status=%d close=%d\n",path,written,(int)parsed,closed);}
                }
            }
        }
        goto done;
    }
    if(out && count) {
        unsigned char bytes[32*8];
        for(size_t i=0;i<count;i++){d3dx_com_put32(bytes+i*8,semantics[i].usage);d3dx_com_put32(bytes+i*8+4,semantics[i].usage_index);}
        if(ngc_write((uintptr_t)xrc_mem,out,bytes,count*8).status!=NGC_OK){hr=D3DX_COM_INVALIDCALL;goto done;}
    }
    { unsigned char bytes[4];d3dx_com_put32(bytes,(u32)count);
      if(ngc_write((uintptr_t)xrc_mem,countp,bytes,4).status!=NGC_OK){hr=D3DX_COM_INVALIDCALL;goto done;} }
    hr=0;
done:
    if(getenv("MAD2_D3DX_SEMANTICS_TRACE"))
        fprintf(stderr,"mad2-d3dx: semantics shader=%08x bytes=%zu count=%zu hr=%08x\n",shader,len,count,hr);
    free(words);return hr;
}

static void mad2_d3dx_dispatch(XCtx *c, u32 self, unsigned slot, unsigned argc) {
    u32 args[27];
    u32 r = D3DX_COM_INVALIDCALL;
    if (argc <= 27) {
        for (unsigned i = 0; i < argc; i++) args[i] = stack_arg(c, i);
        pthread_mutex_lock(&g_d3dxct_mu);
        for (unsigned i = 0; i < MAD2_D3DX_REG; i++) {
            if (g_d3dxct_reg[i].live && g_d3dxct_reg[i].t.guest == self) {
                r = d3dx_com_invoke(&g_d3dxct_reg[i].t, slot, args);
                if (slot == 2 && r == 0) g_d3dxct_reg[i].live = 0;
                break;
            }
        }
        pthread_mutex_unlock(&g_d3dxct_mu);
    }
    c->eax = r;
    c->eip = rd32(c->esp);
    c->esp += 4 + 4u * argc;
}
#endif /* MAD2_NATIVE32 */

