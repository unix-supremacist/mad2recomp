/* The device: Direct3D 9's states, collected, and set in Direct3D 11 right before something is drawn. Part of d3d9on11.cpp. */
#pragma once
static const uint32_t CAPS[76] = {      /* what DXVK's Direct3D 9 answers: the game is to see the same card with either */
0x1, 0x0, 0x20000, 0x60020000, 0x3a0, 0x8000000f, 0x1, 0x1bbef0, 0x3fcff2, 0xf732191, 0xff, 0x3fff, 0x3fff, 0xff, 0x84208, 0x1ecc5, 0x7030700, 0x7030700, 0x7030700, 0x3f, 0x3f, 0x3f, 0x4000, 0x4000, 0x2000, 0x2000, 0x2000, 0x10, 0x501502f9, 0xc7000000, 0xc7000000, 0x47000000,
0x47000000, 0x0, 0x1ff, 0x100008, 0x3ffffff, 0x8, 0x8, 0x17b, 0x8, 0x6, 0x4, 0x0, 0x45ffff00, 0x555555, 0xffffff, 0x10, 0x1fc, 0xfffe0300, 0x100, 0xffff0300, 0x7f7fffff, 0x51, 0x0, 0x0, 0x0, 0x0, 0x1, 0x3ff, 0x4, 0x3000300, 0x1, 0x18,
0x20, 0x4, 0x1f, 0x18, 0x20, 0x4, 0x200, 0x3000300, 0xffffffff, 0xffffffff, 0x8000, 0x8000 };
struct Stream { VertexBuffer *vb = nullptr; ID3D11Buffer *buf = nullptr; UINT off = 0, stride = 0, freq = 1; };
struct State {      /* everything a state block can hold; what it points to is held by whoever owns it */
    DWORD rs[256] = {}, ss[20][16] = {}, tss[8][33] = {}; float vsc[256][4] = {}, psc[224][4] = {}; int vsi[16][4] = {}, psi[16][4] = {}; BOOL vsb[16] = {}, psb[16] = {}; IDirect3DBaseTexture9 *tex[20] = {}; VertexShader *vs = nullptr; PixelShader *ps = nullptr; Declaration *decl = nullptr; Stream st[16]; IndexBuffer *ib = nullptr; D3DVIEWPORT9 vp = {}; RECT sc = {}; D3DMATRIX tr[512] = {}; float clip[6][4] = {}; D3DMATERIAL9 mat = {};
    void hold(bool on) { auto h = [on](auto *p) { if (p) { if (on) p->keep(); else p->let(); } }; for (auto *t : tex) if (AnyTexture *a = any(t)) { if (on) a->keep_it(); else a->let_it(); } h(vs); h(ps); h(decl); for (auto &s : st) h(s.vb); h(ib); }
};
static UINT samplers_at(DWORD s) { return s < 16 ? s : s >= D3DVERTEXTEXTURESAMPLER0 && s <= D3DVERTEXTEXTURESAMPLER3 ? 16 + s - D3DVERTEXTEXTURESAMPLER0 : 99; }
template <class D, class O> struct Cache { std::vector<std::pair<D, O *>> v; template <class F> O *get(const D &d, F make) { for (size_t i = 0; i < v.size(); i++) if (!memcmp(&v[i].first, &d, sizeof d)) { if (i) std::swap(v[i], v[i / 2]); return v[i / 2].second; } O *o = make(); v.emplace_back(d, o); return o; } void clear() { for (auto &x : v) if (x.second) x.second->Release(); v.clear(); } ~Cache() { clear(); } };
struct ConstVS { float half[4]; int i[16][4]; int b[16]; float view[4], plane[6][4]; }; struct ConstPS { float alpha[4], tfactor[4]; int i[16][4]; int b[16]; };
struct SwapChain;
enum : unsigned { D_VSC = 1, D_PSC = 2, D_VSX = 4, D_PSX = 8, D_BLEND = 16, D_DEPTH = 32, D_RASTER = 64, D_VIEW = 128, D_TEX = 256 /* all SRVs (target changed or state block) */, D_INDEX = 1024, D_TARGET = 2048, D_SLOT = 4096 /* all samplers */, D_KEY = 8192 /* what decides which variant of the programs is taken */, D_ALL = 0xffff };

static float world_bias; static UINT world_w, world_h;      /* with an upscaler: textures of the small picture are taken as sharp as the large one needs them */
class Device final : public Object<IDirect3DDevice9> {
public:
    IDirect3D9 *d3d; D3DDEVICE_CREATION_PARAMETERS cp; D3DPRESENT_PARAMETERS pp = {}; State S; Surface *rt[4] = {}, *ds = nullptr, *back = nullptr, *auto_ds = nullptr; SwapChain *chain = nullptr; IDXGISwapChain *swap = nullptr; UINT swap_flags = 0; bool scene = false;
    struct TexSlot { AnyTexture *any = nullptr; ID3D11ShaderResourceView *srv = nullptr; DWORD lod = 0; uint8_t cmp = 0; } tex[20];
    struct SampSlot { DWORD last[16] = {}; ID3D11SamplerState *bound = nullptr; int cmp = 0; UINT minlod = 0; float add = 0; bool valid = false; } samp[20];
    ID3D11Buffer *cb[4] = {}, *up_v = nullptr, *up_i = nullptr, *fan = nullptr; UINT up_v_at = 0, up_i_at = 0; Cache<D3D11_BLEND_DESC, ID3D11BlendState> blends; Cache<D3D11_DEPTH_STENCIL_DESC, ID3D11DepthStencilState> depths; Cache<D3D11_RASTERIZER_DESC, ID3D11RasterizerState> rasters; Cache<D3D11_SAMPLER_DESC, ID3D11SamplerState> samplers;
    std::map<DWORD, Declaration *> fvfs; std::map<UINT, std::unique_ptr<Program>> ff_vs; std::map<std::string, std::unique_ptr<Program>> ff_ps; std::unique_ptr<Program> blit_vs, blit_ps[2], blit_depth; ID3D11Buffer *blit_cb = nullptr; D3DGAMMARAMP ramp;
    unsigned dirty = D_ALL; UINT vs_top = 0, ps_top = 0, vs_have = 0, ps_have = 0 /* constants the card has */, bound_streams = 0, frames = 0, now_topo = ~0u; Program *defs_in = nullptr, *now_vp = nullptr, *now_pp = nullptr; Variant *now_v = nullptr, *now_p = nullptr; ID3D11InputLayout *now_il = nullptr; struct Block *recording = nullptr; bool stale = true; uint32_t srv_dirty = 0, samp_dirty = 0, tex_bound = 0, stream_dirty = 0, tshadow_ps = 0, tfill_ps = 0, tshadow_vs = 0, tfill_vs = 0; ID3D11ShaderResourceView *bound_srv[20] = {}; std::unique_ptr<State> before;

    Device(IDirect3D9 *o, const D3DDEVICE_CREATION_PARAMETERS &c) : Object(this), d3d(o), cp(c) { d3d->AddRef(); g_devices.add(this); static const UINT SIZE[4] = { 4096, sizeof(ConstVS), 224 * 16, sizeof(ConstPS) }; for (int i = 0; i < 4; i++) buffer(cb[i], (SIZE[i] + 15) & ~15u, D3D11_BIND_CONSTANT_BUFFER); }
    void drop_gpu();
    void make_gpu();
    HRESULT reset_lost(D3DPRESENT_PARAMETERS *p);
    static void buffer(ID3D11Buffer *&b, UINT n, UINT bind, const void *init = nullptr) { D3D11_BUFFER_DESC d = { n, init ? D3D11_USAGE_IMMUTABLE : D3D11_USAGE_DYNAMIC, bind, init ? 0u : UINT(D3D11_CPU_ACCESS_WRITE), 0, 0 }; D3D11_SUBRESOURCE_DATA i = { init, 0, 0 }; if (FAILED(dev->CreateBuffer(&d, init ? &i : nullptr, &b))) SAY("buffer %u", n); }
    static bool fill(ID3D11Buffer *b, const void *p, size_t n) { D3D11_MAPPED_SUBRESOURCE m; if (!b || FAILED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false; memcpy(m.pData, p, n); ctx->Unmap(b, 0); return true; }
    ~Device() override;
    void set_tex_bits(UINT i, AnyTexture *a) {
        const bool ps = i < 16; const UINT b = ps ? i : i - 16; const uint32_t sb = 1u << b, f1 = 1u << b, f2 = 1u << (b + 16);
        uint32_t &sh = ps ? tshadow_ps : tshadow_vs, &fi = ps ? tfill_ps : tfill_vs;
        sh &= ~sb; fi &= ~(f1 | f2);
        if (a) { const Fmt *f = a->fmt; if (f->depth && f->d3d9 != FCC("INTZ")) sh |= sb; if (f->fill) fi |= f->fill == 2 ? f2 : f1; }
    }
    void refresh_tex() { for (auto &t : tex) t = TexSlot(); tshadow_ps = tfill_ps = tshadow_vs = tfill_vs = 0; tex_bound = 0; for (UINT i = 0; i < 20; i++) rebuild_tex(i, any(S.tex[i])); }
    void rebuild_tex(UINT i, AnyTexture *n) { TexSlot &t = tex[i]; t.any = n; if (n) tex_bound |= 1u << i; else tex_bound &= ~(1u << i); set_tex_bits(i, n); t.cmp = n && n->fmt->depth && n->fmt->d3d9 != FCC("INTZ"); t.lod = n ? n->lod : 0; t.srv = n ? (n->srv || n->samples != 1 ? n->srv : (n->srv = n->img->view())) : nullptr; }
    void defaults() {
        S.hold(false); S = State(); for (auto &x : S.rs) x = 0; DWORD *r = S.rs; auto f = [](float v) { DWORD d; memcpy(&d, &v, 4); return d; };
        r[D3DRS_ZENABLE] = ds ? 1 : 0; r[D3DRS_FILLMODE] = D3DFILL_SOLID; r[D3DRS_SHADEMODE] = D3DSHADE_GOURAUD; r[D3DRS_ZWRITEENABLE] = 1; r[D3DRS_LASTPIXEL] = 1; r[D3DRS_SRCBLEND] = D3DBLEND_ONE; r[D3DRS_DESTBLEND] = D3DBLEND_ZERO; r[D3DRS_CULLMODE] = D3DCULL_CCW; r[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL; r[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS; r[D3DRS_FOGEND] = f(1); r[D3DRS_FOGDENSITY] = f(1);
        r[D3DRS_STENCILFAIL] = r[D3DRS_STENCILZFAIL] = r[D3DRS_STENCILPASS] = 1; r[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS; r[D3DRS_STENCILMASK] = r[D3DRS_STENCILWRITEMASK] = 0xffffffff; r[D3DRS_TEXTUREFACTOR] = 0xffffffff; r[D3DRS_CLIPPING] = r[D3DRS_LIGHTING] = r[D3DRS_COLORVERTEX] = r[D3DRS_LOCALVIEWER] = 1; r[D3DRS_DIFFUSEMATERIALSOURCE] = 1; r[D3DRS_SPECULARMATERIALSOURCE] = 2; r[D3DRS_POINTSIZE] = f(1); r[D3DRS_POINTSIZE_MIN] = f(1); r[D3DRS_POINTSCALE_A] = f(1); r[D3DRS_POINTSIZE_MAX] = f(8192);
        r[D3DRS_MULTISAMPLEANTIALIAS] = 1; r[D3DRS_MULTISAMPLEMASK] = 0xffffffff; r[D3DRS_COLORWRITEENABLE] = r[D3DRS_COLORWRITEENABLE1] = r[D3DRS_COLORWRITEENABLE2] = r[D3DRS_COLORWRITEENABLE3] = 15; r[D3DRS_BLENDOP] = r[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD; r[D3DRS_CCW_STENCILFAIL] = r[D3DRS_CCW_STENCILZFAIL] = r[D3DRS_CCW_STENCILPASS] = 1; r[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS; r[D3DRS_BLENDFACTOR] = 0xffffffff; r[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE; r[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO;
        for (auto &s : S.ss) { s[D3DSAMP_ADDRESSU] = s[D3DSAMP_ADDRESSV] = s[D3DSAMP_ADDRESSW] = D3DTADDRESS_WRAP; s[D3DSAMP_MAGFILTER] = s[D3DSAMP_MINFILTER] = D3DTEXF_POINT; s[D3DSAMP_MAXANISOTROPY] = 1; } for (int i = 0; i < 8; i++) { DWORD *t = S.tss[i]; t[D3DTSS_COLOROP] = i ? D3DTOP_DISABLE : D3DTOP_MODULATE; t[D3DTSS_ALPHAOP] = i ? D3DTOP_DISABLE : D3DTOP_SELECTARG1; t[D3DTSS_COLORARG1] = t[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE; t[D3DTSS_COLORARG2] = t[D3DTSS_ALPHAARG2] = D3DTA_CURRENT; t[D3DTSS_TEXCOORDINDEX] = DWORD(i); }
        for (auto &m : S.tr) m._11 = m._22 = m._33 = m._44 = 1; if (back) { S.vp = { 0, 0, back->w(), back->h(), 0, 1 }; S.sc = { 0, 0, LONG(back->w()), LONG(back->h()) }; } vs_top = ps_top = 0; refresh_tex(); srv_dirty = samp_dirty = stream_dirty = 0; dirty = D_ALL;
    }
    HRESULT start(D3DPRESENT_PARAMETERS *p);
    HRESULT present(HWND);
    std::shared_ptr<Image> image(UINT w, UINT h, UINT d, UINT levels, UINT layers, int kind, DWORD usage, UINT fmt, D3DPOOL pool, UINT samples, HRESULT &hr) {
        const Fmt *f = format_of(fmt); if (!f) { SAY("format %x is not known", fmt); hr = D3DERR_NOTAVAILABLE; return nullptr; } auto i = std::make_shared<Image>(); i->f = f; i->w = w; i->h = h; i->d = d; i->levels = levels; i->layers = layers; i->kind = kind; i->usage = usage; i->pool = pool;
        if (samples > 1) { UINT q = 0; while (samples > 1 && (FAILED(dev->CheckMultisampleQualityLevels(f->depth ? f->depth : f->view, samples, &q)) || !q)) samples--; } i->samples = std::max(1u, samples); hr = i->make(); return SUCCEEDED(hr) ? i : nullptr;
    }
    HRESULT surface(UINT w, UINT h, UINT fmt, DWORD usage, D3DPOOL pool, UINT samples, IDirect3DSurface9 **o) { HRESULT hr; *o = nullptr; auto i = image(w, h, 1, 1, 1, 2, usage, fmt, pool, samples, hr); if (i) *o = new Surface(this, i, 0, nullptr, nullptr); return hr; }

    /* ---- drawing */
    struct Pass { float a[4], b[4], c[4]; };      /* where to (clip space), where from (0..1), colour or depth */
    void blit(ID3D11RenderTargetView *to, ID3D11DepthStencilView *zs, ID3D11ShaderResourceView *from, const Pass &p, bool linear, UINT tw, UINT th, DWORD flags = 0, DWORD stencil = 0) {
        static const std::string CB = "cbuffer B : register(b0) { float4 a; float4 b; float4 c; };\nstruct L { float4 p : SV_Position; float2 t : TEXCOORD0; };\n"; static const std::string V = CB + "L main(uint n : SV_VertexID) { L o; float2 k = float2(n & 1, n >> 1); o.p = float4(lerp(a.xy, a.zw, k), c.x, 1); o.t = lerp(b.xy, b.zw, k); return o; }\n",
            P = CB + "Texture2D t0 : register(t0); SamplerState s0 : register(s0);\nfloat4 main(L i) : SV_Target0 { return t0.Sample(s0, i.t); }\n", Q = CB + "float4 main(L i) : SV_Target0 { return c; }\n";
        if (!blit_vs) { blit_vs.reset(new Program(nullptr)); blit_ps[0].reset(new Program(nullptr)); blit_ps[1].reset(new Program(nullptr)); buffer(blit_cb, sizeof(Pass), D3D11_BIND_CONSTANT_BUFFER); } Variant *v = blit_vs->get(Sm3Key(), &V, false), *q = blit_ps[from ? 0 : 1]->get(Sm3Key(), from ? &P : &Q, true); if (!v || !q) return; fill(blit_cb, &p, sizeof p);
        ID3D11ShaderResourceView *none = nullptr; ctx->PSSetShaderResources(0, 1, &none); ctx->OMSetRenderTargets(to ? 1 : 0, &to, zs); D3D11_VIEWPORT vp = { 0, 0, float(tw), float(th), 0, 1 }; ctx->RSSetViewports(1, &vp); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(v->vs, nullptr, 0); ctx->PSSetShader(q->ps, nullptr, 0); ctx->VSSetConstantBuffers(0, 1, &blit_cb); ctx->PSSetConstantBuffers(0, 1, &blit_cb);
        D3D11_RASTERIZER_DESC r = {}; r.FillMode = D3D11_FILL_SOLID; r.CullMode = D3D11_CULL_NONE; r.MultisampleEnable = TRUE; ctx->RSSetState(raster(r)); D3D11_BLEND_DESC b = {}; b.RenderTarget[0].SrcBlend = b.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE; b.RenderTarget[0].DestBlend = b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO; b.RenderTarget[0].BlendOp = b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD; b.RenderTarget[0].RenderTargetWriteMask = 15; ctx->OMSetBlendState(blending(b), nullptr, 0xffffffff);
        D3D11_DEPTH_STENCIL_DESC z = {}; z.DepthEnable = (flags & D3DCLEAR_ZBUFFER) != 0; z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; z.DepthFunc = D3D11_COMPARISON_ALWAYS; z.StencilEnable = (flags & D3DCLEAR_STENCIL) != 0; z.StencilReadMask = z.StencilWriteMask = 255; z.FrontFace = { D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_REPLACE, D3D11_COMPARISON_ALWAYS }; z.BackFace = z.FrontFace; ctx->OMSetDepthStencilState(depth_state(z), stencil);
        if (from) { D3D11_SAMPLER_DESC s = {}; s.Filter = linear ? D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; s.ComparisonFunc = D3D11_COMPARISON_NEVER; s.MaxAnisotropy = 1; ID3D11SamplerState *x = sampler(s); ctx->PSSetSamplers(0, 1, &x); ctx->PSSetShaderResources(0, 1, &from); }
        ctx->Draw(4, 0); ctx->PSSetShaderResources(0, 1, &none); forget();
    }
    void forget() { dirty = D_ALL; stale = true; now_topo = ~0u; stream_dirty = 0x7fff; for (auto &s : samp) s.bound = nullptr; memset(bound_srv, 0xff, sizeof bound_srv); ID3D11Buffer *v[2] = { cb[0], cb[1] }, *p[2] = { cb[2], cb[3] }; ctx->VSSetConstantBuffers(0, 2, v); ctx->PSSetConstantBuffers(0, 2, p); }
    ID3D11RasterizerState *raster(const D3D11_RASTERIZER_DESC &d) { return rasters.get(d, [&] { ID3D11RasterizerState *o = nullptr; if (FAILED(dev->CreateRasterizerState(&d, &o))) SAY("raster state refused: fill %d cull %d bias %d", int(d.FillMode), int(d.CullMode), d.DepthBias); return o; }); } ID3D11BlendState *blending(const D3D11_BLEND_DESC &d) { return blends.get(d, [&] { ID3D11BlendState *o = nullptr; const auto &t = d.RenderTarget[0]; if (FAILED(dev->CreateBlendState(&d, &o))) SAY("blend state refused: %d %d %d, alpha %d %d %d", int(t.SrcBlend), int(t.DestBlend), int(t.BlendOp), int(t.SrcBlendAlpha), int(t.DestBlendAlpha), int(t.BlendOpAlpha)); return o; }); }
    ID3D11DepthStencilState *depth_state(const D3D11_DEPTH_STENCIL_DESC &d) { return depths.get(d, [&] { ID3D11DepthStencilState *o = nullptr; if (FAILED(dev->CreateDepthStencilState(&d, &o))) SAY("depth state refused: %d %d, stencil %d", int(d.DepthEnable), int(d.DepthFunc), int(d.StencilEnable)); return o; }); } ID3D11SamplerState *sampler(const D3D11_SAMPLER_DESC &d) { return samplers.get(d, [&] { ID3D11SamplerState *o = nullptr; if (FAILED(dev->CreateSamplerState(&d, &o))) SAY("sampler refused: filter %x, address %d %d %d", unsigned(d.Filter), int(d.AddressU), int(d.AddressV), int(d.AddressW)); return o; }); }
    static D3D11_FILTER filter(const DWORD *s, bool cmp) { const DWORD g = s[D3DSAMP_MAGFILTER], n = s[D3DSAMP_MINFILTER], m = s[D3DSAMP_MIPFILTER]; UINT f = n >= D3DTEXF_ANISOTROPIC || g >= D3DTEXF_ANISOTROPIC ? 0x55 : (n >= D3DTEXF_LINEAR ? 0x10u : 0u) | (g >= D3DTEXF_LINEAR ? 4u : 0u) | (m >= D3DTEXF_LINEAR ? 1u : 0u); return D3D11_FILTER(f | (cmp ? 0x80 : 0)); }
    Declaration *from_fvf(DWORD f) {
        auto i = fvfs.find(f); if (i != fvfs.end()) return i->second; std::vector<D3DVERTEXELEMENT9> e; WORD at = 0; auto add = [&](BYTE t, BYTE u, BYTE x, WORD n) { e.push_back({ 0, at, t, 0, u, x }); at = WORD(at + n); };
        switch (f & D3DFVF_POSITION_MASK) { case D3DFVF_XYZ: add(D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_POSITION, 0, 12); break; case D3DFVF_XYZRHW: add(D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITIONT, 0, 16); break; case D3DFVF_XYZW: add(D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITION, 0, 16); break; default: if (f) NOT_DONE("FVF %x", unsigned(f)); }
        if (f & D3DFVF_NORMAL) add(D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_NORMAL, 0, 12); if (f & D3DFVF_PSIZE) add(D3DDECLTYPE_FLOAT1, D3DDECLUSAGE_PSIZE, 0, 4); if (f & D3DFVF_DIFFUSE) add(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 0, 4); if (f & D3DFVF_SPECULAR) add(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 1, 4);
        for (UINT t = 0; t < (f & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT; t++) { static const BYTE T[4] = { D3DDECLTYPE_FLOAT2, D3DDECLTYPE_FLOAT3, D3DDECLTYPE_FLOAT4, D3DDECLTYPE_FLOAT1 }; static const WORD N[4] = { 8, 12, 16, 4 }; UINT k = f >> (16 + 2 * t) & 3; add(T[k], D3DDECLUSAGE_TEXCOORD, BYTE(t), N[k]); } e.push_back(D3DDECL_END());
        auto *d = new Declaration(this, e.data()); d->fvf = f; d->pub = 0; d->keep(); return fvfs[f] = d;
    }
    Program *fixed_vertex() {
        Declaration *d = S.decl; auto &p = ff_vs[d->serial]; if (p) return p.get(); p.reset(new Program(nullptr)); Sm3Info &n = p->info; n.ninputs = 0; std::string in, out; for (const auto &e : d->e) { if (n.ninputs == 16) break; char a[260]; int k = n.ninputs; n.in[n.ninputs++] = { e.Usage, e.UsageIndex, uint8_t(k) };
            snprintf(a, sizeof a, " float4 v%d : I%d_%d;", k, e.Usage, e.UsageIndex + 100); in += a; a[0] = 0; if (e.Usage == D3DDECLUSAGE_COLOR && e.UsageIndex < 2) snprintf(a, sizeof a, "  q.c%d = u.v%d;\n", e.UsageIndex, k); else if (e.Usage == D3DDECLUSAGE_TEXCOORD && e.UsageIndex < 8) snprintf(a, sizeof a, "  q.t%d = u.v%d;\n", e.UsageIndex, k);
            else if (e.Usage == D3DDECLUSAGE_POSITIONT) snprintf(a, sizeof a, "  float w = u.v%d.w == 0 ? 1.0 : 1.0 / u.v%d.w; q.pos = float4(((u.v%d.xy + 0.5 - view.xy) / view.zw * float2(2, -2) + float2(-1, 1)) * w, u.v%d.z * w, w);\n", k, k, k, k); else if (e.Usage == D3DDECLUSAGE_POSITION && !e.UsageIndex) snprintf(a, sizeof a, "  q.pos = c[0] * u.v%d.x + c[1] * u.v%d.y + c[2] * u.v%d.z + c[3]; q.pos.xy += half_pixel.xy * q.pos.w;\n", k, k, k); out += a; }
        p->scanned = true; const std::string t = SM3_LINK SM3_CB_VS "struct In {" + in + " };\nLink main(In u) {\n  Link q = (Link)0; q.c0 = float4(1, 1, 1, 1);\n" + out + "  return q;\n}\n"; p->get(Sm3Key(), &t, false); return p.get();
    }
    std::string ff_text; Program *fixed_pixel(const Sm3Key &k) {
        std::string o = "  float4 cur = i.c0; float4 tx = float4(1, 1, 1, 1);\n"; UINT used = 0; for (int s = 0; s < 8; s++) { const DWORD *t = S.tss[s]; if (t[D3DTSS_COLOROP] == D3DTOP_DISABLE) break; char b[300]; const bool has = S.tex[s] != nullptr; if (has) { used |= 1u << s; snprintf(b, sizeof b, "  tx = tx%d.Sample(ss%d, i.t%u.xy);\n", s, s, unsigned(t[D3DTSS_TEXCOORDINDEX] & 7)); o += b; }
            auto arg = [&](DWORD a) { std::string r = (a & 15) == D3DTA_TEXTURE ? (has ? "tx" : "float4(1, 1, 1, 1)") : (a & 15) == D3DTA_DIFFUSE ? "i.c0" : (a & 15) == D3DTA_CURRENT ? "cur" : (a & 15) == D3DTA_TFACTOR ? "tfactor" : (a & 15) == D3DTA_SPECULAR ? "i.c1" : "float4(1, 1, 1, 1)"; if (a & D3DTA_COMPLEMENT) r = "(1 - " + r + ")"; if (a & D3DTA_ALPHAREPLICATE) r = "(" + r + ").wwww"; return r; };
            auto op = [&](DWORD f, DWORD a, DWORD c) { std::string x = arg(a), y = arg(c); switch (f) { case D3DTOP_SELECTARG1: return x; case D3DTOP_SELECTARG2: return y; case D3DTOP_MODULATE: return x + " * " + y; case D3DTOP_MODULATE2X: return "saturate(" + x + " * " + y + " * 2)"; case D3DTOP_MODULATE4X: return "saturate(" + x + " * " + y + " * 4)"; case D3DTOP_ADD: return "saturate(" + x + " + " + y + ")"; case D3DTOP_SUBTRACT: return "saturate(" + x + " - " + y + ")"; case D3DTOP_BLENDTEXTUREALPHA: return "lerp(" + y + ", " + x + ", tx.a)"; case D3DTOP_BLENDDIFFUSEALPHA: return "lerp(" + y + ", " + x + ", i.c0.a)"; case D3DTOP_DISABLE: return std::string("cur"); } NOT_DONE("texture stage operation %u", unsigned(f)); return x + " * " + y; };
            o += "  cur = float4((" + op(t[D3DTSS_COLOROP], t[D3DTSS_COLORARG1], t[D3DTSS_COLORARG2]) + ").rgb, (" + op(t[D3DTSS_ALPHAOP], t[D3DTSS_ALPHAARG1], t[D3DTSS_ALPHAARG2]) + ").a);\n"; }
        static const char *const FAIL[9] = { "", "true", ">=", "!=", ">", "<=", "==", "<", "" }; if (k.alpha == 1) o += "  discard;\n"; else if (k.alpha > 1 && k.alpha < 8) o += std::string("  if (cur.a ") + FAIL[k.alpha] + " alpha_ref.x) discard;\n";
        std::string h = SM3_LINK SM3_CB_PS; for (int s = 0; s < 8; s++) if (used >> s & 1) { char b[160]; snprintf(b, sizeof b, "Texture2D tx%d : register(t%d); SamplerState ss%d : register(s%d);\n", s, s, s, s); h += b; } ff_text = h + "float4 main(Link i) : SV_Target0 {\n" + o + "  return cur;\n}\n"; auto &p = ff_ps[ff_text]; if (!p) { p.reset(new Program(nullptr)); p->scanned = true; p->info.pixel = true; p->info.samplers = used; } return p.get();
    }
    static DXGI_FORMAT vertex_format(BYTE t, UINT &ints) { ints = 0; switch (t) { case 0: return DXGI_FORMAT_R32_FLOAT; case 1: return DXGI_FORMAT_R32G32_FLOAT; case 2: return DXGI_FORMAT_R32G32B32_FLOAT; case 3: return DXGI_FORMAT_R32G32B32A32_FLOAT; case 4: return DXGI_FORMAT_B8G8R8A8_UNORM; case 5: ints = 1; return DXGI_FORMAT_R8G8B8A8_UINT; case 6: ints = 2; return DXGI_FORMAT_R16G16_SINT; case 7: ints = 2; return DXGI_FORMAT_R16G16B16A16_SINT;
        case 8: return DXGI_FORMAT_R8G8B8A8_UNORM; case 9: return DXGI_FORMAT_R16G16_SNORM; case 10: return DXGI_FORMAT_R16G16B16A16_SNORM; case 11: return DXGI_FORMAT_R16G16_UNORM; case 12: return DXGI_FORMAT_R16G16B16A16_UNORM; case 15: return DXGI_FORMAT_R16G16_FLOAT; case 16: return DXGI_FORMAT_R16G16B16A16_FLOAT; } NOT_DONE("vertex type %u", t); return DXGI_FORMAT_R32G32B32A32_FLOAT; }
    void set_targets() {
        ID3D11RenderTargetView *r[4] = {}; UINT n = 0; for (UINT i = 0; i < 4; i++) if (rt[i]) { r[i] = rt[i]->img->target(rt[i]->s); if (r[i]) n = i + 1; } ID3D11DepthStencilView *z = nullptr;
        if (ds) { bool read = false; if (!S.rs[D3DRS_ZWRITEENABLE] || !S.rs[D3DRS_ZENABLE]) for (auto &t : tex) if (t.any && t.any->image == ds->img.get()) read = true; if (n && rt[0] && (ds->img->samples != rt[0]->img->samples)) z = nullptr; else z = ds->img->depth_view(ds->s, read); }
        ID3D11ShaderResourceView *none[16] = {}; for (UINT i = 0; i < 20;) { if (!bound_srv[i]) { i++; continue; } UINT lo = i; while (i < 20 && bound_srv[i] && (i < 16) == (lo < 16)) i++; const UINT a = lo < 16 ? lo : lo - 16; if (lo < 16) ctx->PSSetShaderResources(a, i - lo, none); else ctx->VSSetShaderResources(a, i - lo, none); } memset(bound_srv, 0, sizeof bound_srv);
        ctx->OMSetRenderTargets(n, r, z); dirty |= D_TEX; if (world_bias != 0) dirty |= D_SLOT; dirty &= ~unsigned(D_TARGET);
    }
    /* which variant of the two programs, and how the vertices lie */
    bool programs(const bool own_vs) {
        const DWORD *rs = S.rs; Declaration *d = S.decl; Program *vp = own_vs ? &S.vs->p : fixed_vertex(); Program *pp9 = S.ps ? &S.ps->p : nullptr; if (own_vs) vp->look(); if (pp9) pp9->look();
        Sm3Key kv, kp; kp.shadow = tshadow_ps; kp.fill = tfill_ps; kv.shadow = tshadow_vs; kv.fill = tfill_vs; int from[16]; for (int i = 0; i < vp->info.ninputs; i++) { from[i] = -1; for (size_t e = 0; e < d->e.size(); e++) { const auto &x = d->e[e]; if ((x.Usage == vp->info.in[i].usage || (x.Usage == 9 && vp->info.in[i].usage == 0)) && x.UsageIndex == vp->info.in[i].index) { from[i] = int(e); UINT n; vertex_format(x.Type, n); kv.ints |= n << 2 * i; break; } } } if (!own_vs) kv.ints = 0; else kv.clip = (rs[D3DRS_CLIPPLANEENABLE] & 63) != 0;
        if (rs[D3DRS_ALPHATESTENABLE] && rs[D3DRS_ALPHAFUNC] != D3DCMP_ALWAYS) kp.alpha = rs[D3DRS_ALPHAFUNC];
        if (pp9) { kp.shadow &= pp9->info.samplers; kp.fill &= pp9->info.samplers | pp9->info.samplers << 16; } if (own_vs) { kv.shadow &= vp->info.samplers; kv.fill &= vp->info.samplers | vp->info.samplers << 16; }
        Variant *v = vp->get(kv); if (!v) return false; if (!pp9) { kp.shadow = kp.fill = 0; pp9 = fixed_pixel(kp); } Variant *p = pp9->get(kp, S.ps ? nullptr : &ff_text, true); if (!p) return false;
        if (stale) now_v = now_p = nullptr, now_il = nullptr, ctx->IASetInputLayout(nullptr), stale = false; if (now_v != v) ctx->VSSetShader((now_v = v)->vs, nullptr, 0); if (now_p != p) ctx->PSSetShader((now_p = p)->ps, nullptr, 0);
        ID3D11InputLayout *&il = v->layouts[d->serial]; if (!il) { D3D11_INPUT_ELEMENT_DESC e[16]; static char names[16][16]; int n = 0; for (; n < vp->info.ninputs; n++) { snprintf(names[n], 16, "I%d_", vp->info.in[n].usage); e[n] = { names[n], UINT(vp->info.in[n].index + 100), DXGI_FORMAT_R32G32B32A32_FLOAT, 15, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }; if (from[n] >= 0) { const auto &x = d->e[size_t(from[n])]; UINT k; e[n].Format = vertex_format(x.Type, k); e[n].InputSlot = x.Stream; e[n].AlignedByteOffset = x.Offset; } }
            HRESULT hr = n ? dev->CreateInputLayout(e, UINT(n), v->code.data(), v->code.size(), &il) : S_OK; if (FAILED(hr)) { SAY("input layout: %08x", unsigned(hr)); return false; } } if (now_il != il) ctx->IASetInputLayout(now_il = il); now_vp = vp; now_pp = pp9; return true;
    }
    bool prepare(D3DPRIMITIVETYPE type, INT base) {
        (void)base; if (!S.decl) return false; if (dirty & D_TARGET) set_targets(); const DWORD *rs = S.rs; const bool own_vs = S.vs && !S.decl->transformed; Declaration *d = S.decl; Program *vp = now_vp; if (dirty & D_KEY) { if (!programs(own_vs)) return false; vp = now_vp; }
        if (stream_dirty) { UINT n = bound_streams; for (uint32_t m = stream_dirty; m; m &= m - 1) { const UINT i = __builtin_ctz(m); if (S.st[i].vb && i + 1 > n) n = i + 1; } ID3D11Buffer *b[15] = {}; UINT st[15] = {}, of[15] = {}, top = 0; for (UINT i = 0; i < n; i++) { b[i] = S.st[i].buf; st[i] = S.st[i].stride; of[i] = S.st[i].off; if (S.st[i].vb) top = i + 1; if (S.st[i].freq != 1) NOT_DONE("instances"); } if (n) ctx->IASetVertexBuffers(0, n, b, st, of); bound_streams = top; stream_dirty = 0; }
        if ((dirty & D_INDEX) && S.ib) ctx->IASetIndexBuffer(S.ib->d.buf, S.ib->f == D3DFMT_INDEX32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
        const bool matrix = !own_vs && !d->transformed; Program *const over = vp->info.defs.empty() && !matrix ? nullptr : vp; if (over != defs_in) defs_in = over, dirty |= D_VSC; const UINT need = std::min(vs_top, UINT(vp->info.constants)); if (dirty & D_VSC || need > vs_have) { vs_have = need; if (matrix) { D3DMATRIX m = multiply(multiply(S.tr[D3DTS_WORLD], S.tr[D3DTS_VIEW]), S.tr[D3DTS_PROJECTION]); fill(cb[0], &m, sizeof m); } else if (over) { static float t[256][4]; memcpy(t, S.vsc, sizeof t); for (const auto &x : over->info.defs) memcpy(t[x.n], x.v, 16); fill(cb[0], t, sizeof t); } else if (need) fill(cb[0], S.vsc, need * 16); } if (const UINT pn = std::min(ps_top, UINT(now_pp->info.constants)); dirty & D_PSC || pn > ps_have) { ps_have = pn; if (pn) fill(cb[2], S.psc, pn * 16); }
        if (dirty & (D_VSX | D_VIEW)) { ConstVS c = {}; c.half[0] = 1.f / float(std::max<DWORD>(1, S.vp.Width)); c.half[1] = -1.f / float(std::max<DWORD>(1, S.vp.Height)); memcpy(c.i, S.vsi, sizeof c.i); memcpy(c.b, S.vsb, sizeof c.b); c.view[0] = float(S.vp.X); c.view[1] = float(S.vp.Y); c.view[2] = float(S.vp.Width); c.view[3] = float(S.vp.Height); for (int i = 0; i < 6; i++) if (rs[D3DRS_CLIPPLANEENABLE] >> i & 1) memcpy(c.plane[i], S.clip[i], 16); fill(cb[1], &c, sizeof c); }
        if (dirty & D_PSX) { ConstPS c = {}; c.alpha[0] = float(rs[D3DRS_ALPHAREF] & 255) / 255.f; const DWORD t = rs[D3DRS_TEXTUREFACTOR]; for (int i = 0; i < 4; i++) c.tfactor[i] = float(t >> (i == 3 ? 24 : 16 - 8 * i) & 255) / 255.f; memcpy(c.i, S.psi, sizeof c.i); memcpy(c.b, S.psb, sizeof c.b); fill(cb[3], &c, sizeof c); }
        if (dirty & D_VIEW) { D3D11_VIEWPORT x = { float(S.vp.X), float(S.vp.Y), float(S.vp.Width), float(S.vp.Height), std::clamp(S.vp.MinZ, 0.f, 1.f), std::clamp(S.vp.MaxZ, 0.f, 1.f) }; ctx->RSSetViewports(1, &x); D3D11_RECT r = S.sc; ctx->RSSetScissorRects(1, &r); }
        if (dirty & D_RASTER) { D3D11_RASTERIZER_DESC r = {}; r.FillMode = rs[D3DRS_FILLMODE] == D3DFILL_WIREFRAME ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID; r.CullMode = rs[D3DRS_CULLMODE] == D3DCULL_CW ? D3D11_CULL_FRONT : rs[D3DRS_CULLMODE] == D3DCULL_CCW ? D3D11_CULL_BACK : D3D11_CULL_NONE; float b; memcpy(&b, &rs[D3DRS_DEPTHBIAS], 4); r.DepthBias = INT(b * (ds && ds->img->f->depth == DXGI_FORMAT_D16_UNORM ? 65535.f : 16777215.f)); memcpy(&r.SlopeScaledDepthBias, &rs[D3DRS_SLOPESCALEDEPTHBIAS], 4); r.DepthClipEnable = TRUE; r.ScissorEnable = rs[D3DRS_SCISSORTESTENABLE] != 0; r.MultisampleEnable = rs[D3DRS_MULTISAMPLEANTIALIAS] != 0; ctx->RSSetState(raster(r)); }
        if (dirty & D_BLEND) { D3D11_BLEND_DESC b; memset(&b, 0, sizeof b); b.AlphaToCoverageEnable = rs[D3DRS_POINTSIZE] == FCC("A2M1") && rt[0] && rt[0]->img->samples > 1; b.IndependentBlendEnable = TRUE; auto al = [](DWORD x) { return D3D11_BLEND(x == 3 ? 5 : x == 4 ? 6 : x == 9 ? 7 : x == 10 ? 8 : x ? x : 1); }; DWORD sb = rs[D3DRS_SRCBLEND], db = rs[D3DRS_DESTBLEND]; if (sb == D3DBLEND_BOTHSRCALPHA) sb = 5, db = 6; else if (sb == D3DBLEND_BOTHINVSRCALPHA) sb = 6, db = 5; const bool sep = rs[D3DRS_SEPARATEALPHABLENDENABLE] != 0; static const int CW[4] = { D3DRS_COLORWRITEENABLE, D3DRS_COLORWRITEENABLE1, D3DRS_COLORWRITEENABLE2, D3DRS_COLORWRITEENABLE3 };
            for (int i = 0; i < 4; i++) { auto &t = b.RenderTarget[i]; t.BlendEnable = rs[D3DRS_ALPHABLENDENABLE] != 0; t.SrcBlend = D3D11_BLEND(sb ? sb : 1); t.DestBlend = D3D11_BLEND(db ? db : 1); t.BlendOp = D3D11_BLEND_OP(rs[D3DRS_BLENDOP] ? rs[D3DRS_BLENDOP] : 1); t.SrcBlendAlpha = al(sep ? rs[D3DRS_SRCBLENDALPHA] : sb); t.DestBlendAlpha = al(sep ? rs[D3DRS_DESTBLENDALPHA] : db); t.BlendOpAlpha = sep ? D3D11_BLEND_OP(rs[D3DRS_BLENDOPALPHA] ? rs[D3DRS_BLENDOPALPHA] : 1) : t.BlendOp; t.RenderTargetWriteMask = UINT8(rs[CW[i]] & 15); }
            for (int i = 4; i < 8; i++) b.RenderTarget[i] = b.RenderTarget[0];
            const DWORD f = rs[D3DRS_BLENDFACTOR]; const float bf[4] = { float(f >> 16 & 255) / 255.f, float(f >> 8 & 255) / 255.f, float(f & 255) / 255.f, float(f >> 24) / 255.f }; ctx->OMSetBlendState(blending(b), bf, rs[D3DRS_MULTISAMPLEMASK]); if (rs[D3DRS_SRGBWRITEENABLE]) NOT_DONE("writing sRGB"); }
        if (dirty & D_DEPTH) { D3D11_DEPTH_STENCIL_DESC z = {}; auto c = [](DWORD x) { return D3D11_COMPARISON_FUNC(x ? x : 8); }; auto o = [](DWORD x) { return D3D11_STENCIL_OP(x ? x : 1); }; z.DepthEnable = rs[D3DRS_ZENABLE] != 0; z.DepthWriteMask = rs[D3DRS_ZWRITEENABLE] ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO; z.DepthFunc = c(rs[D3DRS_ZFUNC]); z.StencilEnable = rs[D3DRS_STENCILENABLE] != 0; z.StencilReadMask = UINT8(rs[D3DRS_STENCILMASK]); z.StencilWriteMask = UINT8(rs[D3DRS_STENCILWRITEMASK]);
            z.FrontFace = { o(rs[D3DRS_STENCILFAIL]), o(rs[D3DRS_STENCILZFAIL]), o(rs[D3DRS_STENCILPASS]), c(rs[D3DRS_STENCILFUNC]) }; z.BackFace = z.FrontFace; if (rs[D3DRS_TWOSIDEDSTENCILMODE]) z.BackFace = { o(rs[D3DRS_CCW_STENCILFAIL]), o(rs[D3DRS_CCW_STENCILZFAIL]), o(rs[D3DRS_CCW_STENCILPASS]), c(rs[D3DRS_CCW_STENCILFUNC]) }; ctx->OMSetDepthStencilState(depth_state(z), rs[D3DRS_STENCILREF]); }
        if (dirty & D_TEX) srv_dirty = 0xfffff, dirty &= ~unsigned(D_TEX);
        if (lod_changed) { for (uint32_t m = tex_bound; m; m &= m - 1) { const UINT i = __builtin_ctz(m); if (tex[i].any->lod != tex[i].lod) { tex[i].lod = tex[i].any->lod; samp_dirty |= 1u << i; } } lod_changed = false; }
        if (dirty & D_SLOT) samp_dirty = 0xfffff, dirty &= ~unsigned(D_SLOT);
        if (srv_dirty) { uint32_t chg = 0; for (uint32_t m = srv_dirty; m; m &= m - 1) { const UINT i = __builtin_ctz(m); ID3D11ShaderResourceView *w = tex[i].srv; if (w != bound_srv[i]) { bound_srv[i] = w; chg |= 1u << i; } } for (UINT stage = 0; stage < 2; stage++) { uint32_t cm = stage ? (chg >> 16) : (chg & 0xffffu); while (cm) { const UINT lo = __builtin_ctz(cm); UINT len = 1; while (lo + len < 16 && (cm & (1u << (lo + len)))) len++; ID3D11ShaderResourceView **p = &bound_srv[(stage ? 16 : 0) + lo]; if (stage) ctx->VSSetShaderResources(lo, len, p); else ctx->PSSetShaderResources(lo, len, p); cm &= ~(((1u << len) - 1) << lo); } } srv_dirty = 0; }
        for (uint32_t m = samp_dirty & tex_bound; m; m &= m - 1) { const UINT i = __builtin_ctz(m); SampSlot &sc = samp[i]; const DWORD *s = S.ss[i]; const bool cmp = tex[i].cmp; const UINT minlod = std::max(s[D3DSAMP_MAXMIPLEVEL], tex[i].lod); const float add = world_bias != 0 && ds && rt[0] && rt[0]->w() == world_w && rt[0]->h() == world_h ? world_bias : 0.f;
            if (sc.bound && sc.valid && sc.cmp == cmp && sc.minlod == minlod && sc.add == add && !memcmp(sc.last, s, 16 * sizeof(DWORD))) continue;
            D3D11_SAMPLER_DESC q = {}; q.Filter = filter(s, cmp); auto ad = [](DWORD x) { return D3D11_TEXTURE_ADDRESS_MODE(x ? x : 1); }; q.AddressU = ad(s[D3DSAMP_ADDRESSU]); q.AddressV = ad(s[D3DSAMP_ADDRESSV]); q.AddressW = ad(s[D3DSAMP_ADDRESSW]); memcpy(&q.MipLODBias, &s[D3DSAMP_MIPMAPLODBIAS], 4); q.MipLODBias += add; q.MaxAnisotropy = std::clamp<UINT>(s[D3DSAMP_MAXANISOTROPY], 1, 16); q.ComparisonFunc = cmp ? D3D11_COMPARISON_LESS_EQUAL : D3D11_COMPARISON_NEVER; const DWORD bc = s[D3DSAMP_BORDERCOLOR]; for (int c = 0; c < 4; c++) q.BorderColor[c] = float(bc >> (c == 3 ? 24 : 16 - 8 * c) & 255) / 255.f; q.MinLOD = float(minlod); q.MaxLOD = s[D3DSAMP_MIPFILTER] == D3DTEXF_NONE ? q.MinLOD : D3D11_FLOAT32_MAX;
            ID3D11SamplerState *x = sampler(q); if (x != sc.bound) { sc.bound = x; if (i < 16) ctx->PSSetSamplers(i, 1, &x); else ctx->VSSetSamplers(i - 16, 1, &x); } memcpy(sc.last, s, 16 * sizeof(DWORD)); sc.cmp = cmp; sc.minlod = minlod; sc.add = add; sc.valid = true; if (s[D3DSAMP_SRGBTEXTURE]) NOT_DONE("reading sRGB"); }
        samp_dirty = 0; dirty = 0; const UINT topo = type == D3DPT_TRIANGLEFAN ? UINT(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) : UINT(D3D11_PRIMITIVE_TOPOLOGY(type)); if (topo != now_topo) ctx->IASetPrimitiveTopology(static_cast<D3D11_PRIMITIVE_TOPOLOGY>(now_topo = topo)); return true;
    }
    static UINT count(D3DPRIMITIVETYPE t, UINT n) { switch (t) { case D3DPT_POINTLIST: return n; case D3DPT_LINELIST: return 2 * n; case D3DPT_LINESTRIP: return n + 1; case D3DPT_TRIANGLELIST: return 3 * n; default: return n + 2; } }
    enum { FAN = 4096, UPV = 4 << 20, UPI = 1 << 20 };
    void fan_indices() { if (!fan) { std::vector<uint16_t> v; for (int i = 0; i < FAN; i++) { v.push_back(0); v.push_back(uint16_t(i + 1)); v.push_back(uint16_t(i + 2)); } buffer(fan, UINT(v.size() * 2), D3D11_BIND_INDEX_BUFFER, v.data()); } ctx->IASetIndexBuffer(fan, DXGI_FORMAT_R16_UINT, 0); dirty |= D_INDEX; }
    static void *ring(ID3D11Buffer *&b, UINT &at, UINT n, UINT step, UINT size, UINT bind) { if (!b) buffer(b, size, bind), at = size; if (step) at = (at + step - 1) / step * step; const bool wrap = at + n > size; if (wrap) at = 0; D3D11_MAPPED_SUBRESOURCE m; if (n > size || !b || FAILED(ctx->Map(b, 0, wrap ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) return nullptr; return static_cast<uint8_t *>(m.pData) + at; }

    /* ---- the interface */
    HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override {
        if (!g_device_lost) return D3D_OK;
#ifdef MAD2_UWP
        if (InterlockedCompareExchange(&g_uwp_suspended, 0, 0)) return D3DERR_DEVICELOST;
#endif
        return D3DERR_DEVICENOTRESET;
    } UINT STDMETHODCALLTYPE GetAvailableTextureMem() override { return 0xffe00000u; } HRESULT STDMETHODCALLTYPE EvictManagedResources() override { return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9 **o) override { *o = d3d; d3d->AddRef(); return D3D_OK; } HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9 *c) override { memcpy(c, CAPS, sizeof *c); return D3D_OK; } HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT, D3DDISPLAYMODE *m) override { return d3d->GetAdapterDisplayMode(0, m); }
    HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *p) override { *p = cp; return D3D_OK; } HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT, UINT, IDirect3DSurface9 *) override { return D3D_OK; } void STDMETHODCALLTYPE SetCursorPosition(int, int, DWORD) override {} WINBOOL STDMETHODCALLTYPE ShowCursor(WINBOOL) override { return FALSE; }
    HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS *, IDirect3DSwapChain9 **) override { NOT_DONE("a second window"); return D3DERR_NOTAVAILABLE; } HRESULT STDMETHODCALLTYPE GetSwapChain(UINT i, IDirect3DSwapChain9 **o) override; UINT STDMETHODCALLTYPE GetNumberOfSwapChains() override { return 1; }
    HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS *p) override { LOCK; if (!p) return D3DERR_INVALIDCALL; if (!g_device_lost) return start(p); return reset_lost(p); } HRESULT STDMETHODCALLTYPE Present(const RECT *, const RECT *, HWND w, const RGNDATA *) override { LOCK; return present(w); }
    HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT, UINT i, D3DBACKBUFFER_TYPE, IDirect3DSurface9 **o) override { LOCK; if (i || !back) return D3DERR_INVALIDCALL; *o = back; back->AddRef(); return D3D_OK; } HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT, D3DRASTER_STATUS *s) override { s->InVBlank = TRUE; s->ScanLine = 0; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetDialogBoxMode(WINBOOL) override { return D3D_OK; } void STDMETHODCALLTYPE SetGammaRamp(UINT, DWORD, const D3DGAMMARAMP *r) override { ramp = *r; NOT_DONE("the brightness curve of the screen"); } void STDMETHODCALLTYPE GetGammaRamp(UINT, D3DGAMMARAMP *r) override { *r = ramp; }
    HRESULT STDMETHODCALLTYPE CreateTexture(UINT w, UINT h, UINT l, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DTexture9 **o, HANDLE *) override { LOCK; HRESULT hr; *o = nullptr; auto i = image(w, h, 1, l, 1, 2, u, f, p, 1, hr); if (i) *o = new Texture2(this, i); return hr; }
    HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT w, UINT h, UINT d, UINT l, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DVolumeTexture9 **o, HANDLE *) override { LOCK; HRESULT hr; *o = nullptr; auto i = image(w, h, d, l, 1, 4, u, f, p, 1, hr); if (i) *o = new Texture3(this, i); return hr; }
    HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT e, UINT l, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DCubeTexture9 **o, HANDLE *) override { LOCK; HRESULT hr; *o = nullptr; auto i = image(e, e, 1, l, 6, 3, u, f, p, 1, hr); if (i) *o = new TextureCube(this, i); return hr; }
    HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT n, DWORD u, DWORD f, D3DPOOL p, IDirect3DVertexBuffer9 **o, HANDLE *) override { LOCK; auto *b = new VertexBuffer(this, n, u, f, p); *o = b; return b->d.buf ? D3D_OK : D3DERR_OUTOFVIDEOMEMORY; } HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT n, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DIndexBuffer9 **o, HANDLE *) override { LOCK; auto *b = new IndexBuffer(this, n, u, f, p); *o = b; return b->d.buf ? D3D_OK : D3DERR_OUTOFVIDEOMEMORY; }
    HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m, DWORD, WINBOOL, IDirect3DSurface9 **o, HANDLE *) override { LOCK; return surface(w, h, f, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, m, o); } HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m, DWORD, WINBOOL, IDirect3DSurface9 **o, HANDLE *) override { LOCK; return surface(w, h, f, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, m, o); }
    HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT w, UINT h, D3DFORMAT f, D3DPOOL p, IDirect3DSurface9 **o, HANDLE *) override { LOCK; const Fmt *x = format_of(f); return surface(w, h, f, p == D3DPOOL_DEFAULT && x && x->target ? D3DUSAGE_RENDERTARGET : 0, p, 1, o); }
    HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9 *a, const RECT *r, IDirect3DSurface9 *b, const POINT *p) override { LOCK; auto *s = static_cast<Surface *>(a), *d = static_cast<Surface *>(b); if (!s || !d || !s->img->sub[s->s].mem) return D3DERR_INVALIDCALL; copy(s, r, d, p); return D3D_OK; }
    void copy(Surface *s, const RECT *r, Surface *d, const POINT *p) {
        const UINT sl = s->s % s->img->levels, dl = d->s % d->img->levels; const Fmt *f = s->img->f; RECT q = { 0, 0, LONG(s->w()), LONG(s->h()) }; if (r) q = *r; const UINT x = p ? UINT(p->x) : 0, y = p ? UINT(p->y) : 0; const uint8_t *from = s->img->memory(s->s); uint8_t *to = d->img->memory(d->s); const UINT k = f->block ? 4 : 1; D3D11_BOX b = { x, y, 0, std::min(d->w(), x + UINT(q.right - q.left)), std::min(d->h(), y + UINT(q.bottom - q.top)), 1 }; if (f->bytes != d->img->f->bytes) { NOT_DONE("copying between formats"); return; }
        for (UINT i = 0; i < (b.bottom - b.top + k - 1) / k; i++) memcpy(to + size_t(d->img->pitch(dl)) * (y / k + i) + x / k * f->bytes, from + size_t(s->img->pitch(sl)) * (UINT(q.top) / k + i) + size_t(UINT(q.left) / k) * f->bytes, size_t((b.right - b.left + k - 1) / k) * f->bytes); if (d->img->gpu) d->img->upload(d->s, b);
    }
    HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9 *a, IDirect3DBaseTexture9 *b) override { LOCK; AnyTexture *s = any(a), *d = any(b); if (!s || !d) return D3DERR_INVALIDCALL; const UINT skip = s->img->levels > d->img->levels ? s->img->levels - d->img->levels : 0; for (UINT y = 0; y < std::min(s->img->layers, d->img->layers); y++) for (UINT l = 0; l < d->img->levels && l + skip < s->img->levels; l++) { const UINT si = y * s->img->levels + l + skip, di = y * d->img->levels + l; const size_t n = size_t(d->img->slice(l)) * d->img->ld(l); if (d->img->lw(l) != s->img->lw(l + skip)) return D3DERR_INVALIDCALL; memcpy(d->img->memory(di), s->img->memory(si), n); d->img->upload(di, d->img->full(l)); if (d->img->sub[di].locks < 2 && !(d->img->usage & D3DUSAGE_DYNAMIC) && d->img->pool != D3DPOOL_MANAGED) { free(d->img->sub[di].mem); d->img->sub[di].mem = nullptr; } } return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9 *a, IDirect3DSurface9 *b) override { LOCK; auto *s = static_cast<Surface *>(a), *d = static_cast<Surface *>(b); if (!s || !d || s->w() != d->w() || s->h() != d->h()) return D3DERR_INVALIDCALL; HRESULT hr = s->img->read_back(s->s); if (FAILED(hr)) return hr; memcpy(d->img->memory(d->s), s->img->memory(s->s), std::min(d->img->slice(d->s % d->img->levels), s->img->slice(s->s % s->img->levels))); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT, IDirect3DSurface9 *b) override { return back ? GetRenderTargetData(back, b) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9 *a, const RECT *ra, IDirect3DSurface9 *b, const RECT *rb, D3DTEXTUREFILTERTYPE f) override {
        LOCK; auto *s = static_cast<Surface *>(a), *d = static_cast<Surface *>(b); if (!s || !d) return D3DERR_INVALIDCALL; Image &x = *s->img, &y = *d->img; if (!x.res || !y.res) return D3DERR_INVALIDCALL; RECT q = { 0, 0, LONG(s->w()), LONG(s->h()) }, z = { 0, 0, LONG(d->w()), LONG(d->h()) }; const RECT fq = q, fz = z; if (ra) q = *ra; if (rb) z = *rb; const bool same = q.right - q.left == z.right - z.left && q.bottom - q.top == z.bottom - z.top, whole = !memcmp(&q, &fq, sizeof q) && !memcmp(&z, &fz, sizeof z); ctx->OMSetRenderTargets(0, nullptr, nullptr); dirty |= D_TARGET;
        if (x.depth()) { if (x.samples > 1 && y.samples == 1) NOT_DONE("resolving depth"); else ctx->CopySubresourceRegion(y.res, d->s, 0, 0, 0, x.res, s->s, nullptr); return D3D_OK; }
        if (same && x.samples == y.samples && x.f->tex == y.f->tex) { D3D11_BOX c = { UINT(q.left), UINT(q.top), 0, UINT(q.right), UINT(q.bottom), 1 }; if (whole) ctx->CopySubresourceRegion(y.res, d->s, 0, 0, 0, x.res, s->s, nullptr); else ctx->CopySubresourceRegion(y.res, d->s, UINT(z.left), UINT(z.top), 0, x.res, s->s, &c); return D3D_OK; }
        if (whole && same && x.samples > 1 && y.samples == 1 && x.f->tex == y.f->tex) { ctx->ResolveSubresource(y.res, d->s, x.res, s->s, x.f->view); return D3D_OK; }
        ID3D11ShaderResourceView *v = nullptr; ID3D11Texture2D *t = nullptr; if (x.samples == 1 && x.levels == 1 && x.kind == 2) { v = x.view(); if (v) v->AddRef(); } else { D3D11_TEXTURE2D_DESC c = { s->w(), s->h(), 1, 1, x.f->tex, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0 }; if (SUCCEEDED(dev->CreateTexture2D(&c, nullptr, &t))) { if (x.samples > 1) ctx->ResolveSubresource(t, 0, x.res, s->s, x.f->view); else ctx->CopySubresourceRegion(t, 0, 0, 0, 0, x.res, s->s, nullptr); dev->CreateShaderResourceView(t, nullptr, &v); } }
        ID3D11RenderTargetView *to = y.target(d->s); if (!v || !to) { drop(v); drop(t); NOT_DONE("StretchRect %x -> %x", x.f->d3d9, y.f->d3d9); return D3DERR_INVALIDCALL; } const float W = float(d->w()), H = float(d->h()), w = float(s->w()), h = float(s->h()); Pass p = { { float(z.left) / W * 2 - 1, 1 - float(z.top) / H * 2, float(z.right) / W * 2 - 1, 1 - float(z.bottom) / H * 2 }, { float(q.left) / w, float(q.top) / h, float(q.right) / w, float(q.bottom) / h }, { 0, 0, 0, 0 } }; blit(to, nullptr, v, p, f >= D3DTEXF_LINEAR, d->w(), d->h()); drop(v); drop(t); return D3D_OK;
    }
    static void unpack(D3DCOLOR c, float o[4]) { o[0] = float(c >> 16 & 255) / 255.f; o[1] = float(c >> 8 & 255) / 255.f; o[2] = float(c & 255) / 255.f; o[3] = float(c >> 24) / 255.f; }
    HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9 *a, const RECT *r, D3DCOLOR c) override { LOCK; auto *s = static_cast<Surface *>(a); ID3D11RenderTargetView *t = s->img->target(s->s); if (!t) return D3DERR_INVALIDCALL; float f[4]; unpack(c, f); if (r && ctx1) { D3D11_RECT q = *r; ctx1->ClearView(t, f, &q, 1); } else ctx->ClearRenderTargetView(t, f); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD i, IDirect3DSurface9 *a) override { LOCK; if (i > 3 || (!i && !a)) return D3DERR_INVALIDCALL; auto *s = static_cast<Surface *>(a); const UINT W = s ? s->w() : 0, H = s ? s->h() : 0; if (s && s->img->f->d3d9 == FCC("NULL")) s = nullptr; if (rt[i] != s) { bind(rt[i], s); dirty |= D_TARGET | D_BLEND; } if (!i) { S.vp = { 0, 0, W, H, 0, 1 }; S.sc = { 0, 0, LONG(W), LONG(H) }; dirty |= D_VIEW; } return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD i, IDirect3DSurface9 **o) override { LOCK; *o = nullptr; if (i > 3) return D3DERR_INVALIDCALL; if (!rt[i]) return D3DERR_NOTFOUND; *o = rt[i]; rt[i]->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9 *a) override { LOCK; auto *s = static_cast<Surface *>(a); if (ds != s) { bind(ds, s); dirty |= D_TARGET | D_RASTER; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9 **o) override { LOCK; *o = ds; if (!ds) return D3DERR_NOTFOUND; ds->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE BeginScene() override { if (scene) return D3DERR_INVALIDCALL; scene = true; return D3D_OK; } HRESULT STDMETHODCALLTYPE EndScene() override { if (!scene) return D3DERR_INVALIDCALL; scene = false; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE Clear(DWORD n, const D3DRECT *r, DWORD fl, D3DCOLOR c, float z, DWORD st) override {
        LOCK; if (!rt[0] && !ds) return D3D_OK; const UINT W = rt[0] ? rt[0]->w() : ds->w(), H = rt[0] ? rt[0]->h() : ds->h(); RECT v = { LONG(S.vp.X), LONG(S.vp.Y), LONG(std::min<DWORD>(W, S.vp.X + S.vp.Width)), LONG(std::min<DWORD>(H, S.vp.Y + S.vp.Height)) }; if (S.rs[D3DRS_SCISSORTESTENABLE]) { v.left = std::max(v.left, S.sc.left); v.top = std::max(v.top, S.sc.top); v.right = std::min(v.right, S.sc.right); v.bottom = std::min(v.bottom, S.sc.bottom); } float f[4]; unpack(c, f); ID3D11DepthStencilView *zv = ds ? ds->img->depth_view(ds->s, false) : nullptr; if (zv && ds->img->f->depth != DXGI_FORMAT_D24_UNORM_S8_UINT) fl &= ~DWORD(D3DCLEAR_STENCIL);
        if (!n && !v.left && !v.top && UINT(v.right) == W && UINT(v.bottom) == H) { if (fl & D3DCLEAR_TARGET) for (auto *t : rt) if (t) if (auto *x = t->img->target(t->s)) ctx->ClearRenderTargetView(x, f); if (zv && (fl & (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL))) ctx->ClearDepthStencilView(zv, ((fl & D3DCLEAR_ZBUFFER) ? D3D11_CLEAR_DEPTH : 0) | ((fl & D3DCLEAR_STENCIL) ? D3D11_CLEAR_STENCIL : 0), z, UINT8(st)); return D3D_OK; }
        for (DWORD i = 0; i < std::max<DWORD>(1, n); i++) { RECT q = v; if (n) { q.left = std::max<LONG>(q.left, r[i].x1); q.top = std::max<LONG>(q.top, r[i].y1); q.right = std::min<LONG>(q.right, r[i].x2); q.bottom = std::min<LONG>(q.bottom, r[i].y2); } if (q.right <= q.left || q.bottom <= q.top) continue; Pass p = { { float(q.left) / float(W) * 2 - 1, 1 - float(q.top) / float(H) * 2, float(q.right) / float(W) * 2 - 1, 1 - float(q.bottom) / float(H) * 2 }, {}, {} };
            if (fl & D3DCLEAR_TARGET) for (auto *t : rt) if (t) if (auto *x = t->img->target(t->s)) { if (ctx1) ctx1->ClearView(x, f, &q, 1); else { memcpy(p.c, f, sizeof f); blit(x, nullptr, nullptr, p, false, W, H); } } if (zv && (fl & (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL))) { p.c[0] = z; blit(nullptr, zv, nullptr, p, false, W, H, fl, st); } }
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE t, const D3DMATRIX *m) override { if (UINT(t) < 512) S.tr[t] = *m; dirty |= D_VSC; return D3D_OK; } HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE t, D3DMATRIX *m) override { if (UINT(t) < 512) *m = S.tr[t]; return D3D_OK; } HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE t, const D3DMATRIX *m) override { if (UINT(t) < 512) S.tr[t] = multiply(*m, S.tr[t]); dirty |= D_VSC; return D3D_OK; }
    static D3DMATRIX multiply(const D3DMATRIX &a, const D3DMATRIX &b) { D3DMATRIX o; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { o.m[i][j] = 0; for (int k = 0; k < 4; k++) o.m[i][j] += a.m[i][k] * b.m[k][j]; } return o; }
    HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9 *v) override { if (memcmp(&S.vp, v, sizeof *v)) { S.vp = *v; dirty |= D_VIEW; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9 *v) override { *v = S.vp; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9 *m) override { S.mat = *m; return D3D_OK; } HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9 *m) override { *m = S.mat; return D3D_OK; } HRESULT STDMETHODCALLTYPE SetLight(DWORD, const D3DLIGHT9 *) override { return D3D_OK; } HRESULT STDMETHODCALLTYPE GetLight(DWORD, D3DLIGHT9 *) override { return D3DERR_INVALIDCALL; } HRESULT STDMETHODCALLTYPE LightEnable(DWORD, WINBOOL) override { return D3D_OK; } HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD, WINBOOL *e) override { *e = FALSE; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD i, const float *p) override { if (i < 6) memcpy(S.clip[i], p, 16), dirty |= D_VSX; return D3D_OK; } HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD i, float *p) override { if (i < 6) memcpy(p, S.clip[i], 16); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE t, DWORD v) override {
        const UINT i = UINT(t); if (i > 255 || S.rs[i] == v) return D3D_OK; S.rs[i] = v;
        switch (i) { case D3DRS_ALPHAREF: case D3DRS_TEXTUREFACTOR: dirty |= D_PSX; break; case D3DRS_ZWRITEENABLE: case D3DRS_ZENABLE: dirty |= D_DEPTH; if (ds) for (auto &t : tex) if (t.any && t.any->image == ds->img.get()) dirty |= D_TARGET; break; case D3DRS_ZFUNC: case D3DRS_STENCILENABLE: case D3DRS_STENCILFAIL: case D3DRS_STENCILZFAIL: case D3DRS_STENCILPASS: case D3DRS_STENCILFUNC: case D3DRS_STENCILREF: case D3DRS_STENCILMASK: case D3DRS_STENCILWRITEMASK: case D3DRS_TWOSIDEDSTENCILMODE: case D3DRS_CCW_STENCILFAIL: case D3DRS_CCW_STENCILZFAIL: case D3DRS_CCW_STENCILPASS: case D3DRS_CCW_STENCILFUNC: dirty |= D_DEPTH; break;
        case D3DRS_FILLMODE: case D3DRS_CULLMODE: case D3DRS_DEPTHBIAS: case D3DRS_SLOPESCALEDEPTHBIAS: case D3DRS_SCISSORTESTENABLE: case D3DRS_MULTISAMPLEANTIALIAS: dirty |= D_RASTER; break; case D3DRS_ALPHABLENDENABLE: case D3DRS_SRCBLEND: case D3DRS_DESTBLEND: case D3DRS_BLENDOP: case D3DRS_SEPARATEALPHABLENDENABLE: case D3DRS_SRCBLENDALPHA: case D3DRS_DESTBLENDALPHA: case D3DRS_BLENDOPALPHA: case D3DRS_COLORWRITEENABLE: case D3DRS_COLORWRITEENABLE1: case D3DRS_COLORWRITEENABLE2: case D3DRS_COLORWRITEENABLE3: case D3DRS_BLENDFACTOR: case D3DRS_MULTISAMPLEMASK: case D3DRS_POINTSIZE: case D3DRS_SRGBWRITEENABLE: dirty |= D_BLEND; break;
        case D3DRS_FOGENABLE: if (v) NOT_DONE("fog"); break; case D3DRS_CLIPPLANEENABLE: dirty |= D_VSX | D_KEY; break; case D3DRS_ALPHATESTENABLE: case D3DRS_ALPHAFUNC: dirty |= D_KEY; break; } return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE t, DWORD *v) override { if (UINT(t) > 255) return D3DERR_INVALIDCALL; *v = S.rs[t]; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE t, IDirect3DStateBlock9 **o) override; HRESULT STDMETHODCALLTYPE BeginStateBlock() override { NOT_DONE("recording a state block"); return D3DERR_INVALIDCALL; } HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9 **o) override { *o = nullptr; return D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9 *) override { return D3D_OK; } HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9 *s) override { *s = {}; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetTexture(DWORD s, IDirect3DBaseTexture9 **o) override { LOCK; const UINT i = samplers_at(s); *o = nullptr; if (i > 19) return D3DERR_INVALIDCALL; *o = S.tex[i]; if (*o) (*o)->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD s, IDirect3DBaseTexture9 *t) override { const UINT i = samplers_at(s); if (i > 19) return D3DERR_INVALIDCALL; if (S.tex[i] == t) return D3D_OK; TexSlot &ts = tex[i]; AnyTexture *n = any(t), *o = ts.any; const bool had = o != nullptr, has = n != nullptr, was_bound = (tex_bound >> i) & 1u; const uint8_t oc = ts.cmp; const UINT ol = ts.lod; const uint32_t os = i < 16 ? tshadow_ps : tshadow_vs, of = i < 16 ? tfill_ps : tfill_vs; if (ds && ((n && n->image == ds->img.get()) || (o && o->image == ds->img.get()))) dirty |= D_TARGET; if (n) n->keep_it(); if (o) o->let_it(); S.tex[i] = t; rebuild_tex(i, n); srv_dirty |= 1u << i; if (!was_bound || !samp[i].valid || ts.cmp != oc || ts.lod != ol) samp_dirty |= 1u << i; const uint32_t ns = i < 16 ? tshadow_ps : tshadow_vs, nf = i < 16 ? tfill_ps : tfill_vs; if (ns != os || nf != of || (!S.ps && had != has)) dirty |= D_KEY; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD s, D3DTEXTURESTAGESTATETYPE t, DWORD *v) override { if (s > 7 || UINT(t) > 32) return D3DERR_INVALIDCALL; *v = S.tss[s][t]; return D3D_OK; } HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD s, D3DTEXTURESTAGESTATETYPE t, DWORD v) override { if (s > 7 || UINT(t) > 32) return D3DERR_INVALIDCALL; S.tss[s][t] = v; dirty |= D_KEY; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD s, D3DSAMPLERSTATETYPE t, DWORD *v) override { const UINT i = samplers_at(s); if (i > 19 || UINT(t) > 15) return D3DERR_INVALIDCALL; *v = S.ss[i][t]; return D3D_OK; } HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD s, D3DSAMPLERSTATETYPE t, DWORD v) override { const UINT i = samplers_at(s); if (i > 19 || UINT(t) > 15) return D3DERR_INVALIDCALL; if (S.ss[i][t] != v) { S.ss[i][t] = v; samp_dirty |= 1u << i; } return D3D_OK; }
    HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD *n) override { *n = 1; return D3D_OK; } HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT, const PALETTEENTRY *) override { return D3D_OK; } HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT, PALETTEENTRY *) override { return D3DERR_INVALIDCALL; } HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT) override { return D3D_OK; } HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT *n) override { *n = 0; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT *r) override { if (memcmp(&S.sc, r, sizeof *r)) { S.sc = *r; dirty |= D_VIEW; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetScissorRect(RECT *r) override { *r = S.sc; return D3D_OK; } HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(WINBOOL) override { return D3D_OK; } WINBOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing() override { return FALSE; } HRESULT STDMETHODCALLTYPE SetNPatchMode(float) override { return D3D_OK; } float STDMETHODCALLTYPE GetNPatchMode() override { return 0; }
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE t, UINT first, UINT n) override { LOCK; if (!n || !prepare(t, 0)) return D3D_OK; if (t == D3DPT_TRIANGLEFAN) { fan_indices(); ctx->DrawIndexed(3 * std::min<UINT>(n, FAN), 0, INT(first)); } else ctx->Draw(count(t, n), first); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE t, INT base, UINT, UINT, UINT first, UINT n) override {
        LOCK; if (!n || !S.ib || !prepare(t, base)) return D3D_OK; if (t != D3DPT_TRIANGLEFAN) { ctx->DrawIndexed(count(t, n), first, base); return D3D_OK; }
        const bool wide = S.ib->f == D3DFMT_INDEX32; const UINT k = wide ? 4 : 2; if ((first + n + 2) * k > S.ib->d.size) return D3DERR_INVALIDCALL; auto *o = static_cast<uint8_t *>(ring(up_i, up_i_at, 3 * n * k, 4, UPI, D3D11_BIND_INDEX_BUFFER)); if (!o) return D3D_OK; const uint8_t *i = S.ib->d.mem.data() + size_t(first) * k; for (UINT x = 0; x < n; x++) { memcpy(o + 3 * x * k, i, k); memcpy(o + (3 * x + 1) * k, i + (x + 1) * k, 2 * k); } ctx->Unmap(up_i, 0); ctx->IASetIndexBuffer(up_i, wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, up_i_at); ctx->DrawIndexed(3 * n, 0, base); up_i_at += 3 * n * k; dirty |= D_INDEX; return D3D_OK;
    }
    bool up_vertices(const void *p, UINT n, UINT stride) { void *o = ring(up_v, up_v_at, n * stride, 16, UPV, D3D11_BIND_VERTEX_BUFFER); if (!o) { NOT_DONE("that many vertices at once (%u)", n); return false; } memcpy(o, p, size_t(n) * stride); ctx->Unmap(up_v, 0); ctx->IASetVertexBuffers(0, 1, &up_v, &stride, &up_v_at); bound_streams = std::max(bound_streams, 1u); up_v_at += n * stride; bind(S.st[0].vb, static_cast<VertexBuffer *>(nullptr)); S.st[0].buf = nullptr; S.st[0].off = S.st[0].stride = 0; stream_dirty |= 1u; return true; }
    HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE t, UINT n, const void *p, UINT stride) override { LOCK; if (!n || !prepare(t, 0)) return D3D_OK; if (!up_vertices(p, count(t, n), stride)) return D3D_OK; if (t == D3DPT_TRIANGLEFAN) { fan_indices(); ctx->DrawIndexed(3 * std::min<UINT>(n, FAN), 0, 0); } else ctx->Draw(count(t, n), 0); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE t, UINT, UINT nv, UINT n, const void *ix, D3DFORMAT f, const void *p, UINT stride) override {
        LOCK; if (!n || !prepare(t, 0)) return D3D_OK; if (t == D3DPT_TRIANGLEFAN) { NOT_DONE("DrawIndexedPrimitiveUP with a fan"); return D3D_OK; } const UINT k = f == D3DFMT_INDEX32 ? 4 : 2, b = count(t, n) * k; UINT most = nv; for (UINT i = 0; i < count(t, n); i++) most = std::max(most, 1 + (k == 4 ? static_cast<const UINT *>(ix)[i] : static_cast<const uint16_t *>(ix)[i])); if (!up_vertices(p, most, stride)) return D3D_OK;
        void *o = ring(up_i, up_i_at, b, 4, UPI, D3D11_BIND_INDEX_BUFFER); if (!o) return D3D_OK; memcpy(o, ix, b); ctx->Unmap(up_i, 0); ctx->IASetIndexBuffer(up_i, k == 4 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, up_i_at); ctx->DrawIndexed(count(t, n), 0, 0); up_i_at += b; bind(S.ib, static_cast<IndexBuffer *>(nullptr)); dirty |= D_INDEX; return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer9 *, IDirect3DVertexDeclaration9 *, DWORD) override { NOT_DONE("ProcessVertices"); return D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9 *e, IDirect3DVertexDeclaration9 **o) override { LOCK; *o = new Declaration(this, e); return D3D_OK; } HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9 *d) override { LOCK; auto *v = static_cast<Declaration *>(d); if (S.decl != v) { bind(S.decl, v); dirty |= D_KEY; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9 **o) override { LOCK; *o = S.decl; if (S.decl) S.decl->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD f) override { LOCK; if (f) { Declaration *v = from_fvf(f); if (S.decl != v) { bind(S.decl, v); dirty |= D_KEY; } } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetFVF(DWORD *f) override { *f = S.decl ? S.decl->fvf : 0; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD *w, IDirect3DVertexShader9 **o) override { LOCK; if (!w || w[0] >> 16 != 0xfffe) return D3DERR_INVALIDCALL; *o = new VertexShader(this, w); return D3D_OK; } HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9 *s) override { LOCK; auto *v = static_cast<VertexShader *>(s); if (S.vs != v) { bind(S.vs, v); dirty |= D_KEY; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9 **o) override { LOCK; *o = S.vs; if (S.vs) S.vs->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD *w, IDirect3DPixelShader9 **o) override { LOCK; if (!w || w[0] >> 16 != 0xffff) return D3DERR_INVALIDCALL; *o = new PixelShader(this, w); return D3D_OK; } HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9 *s) override { LOCK; auto *v = static_cast<PixelShader *>(s); if (S.ps != v) { bind(S.ps, v); dirty |= D_KEY; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9 **o) override { LOCK; *o = S.ps; if (S.ps) S.ps->AddRef(); return D3D_OK; }
    template <class T, size_t N> static HRESULT put(T (&to)[N][4], UINT r, const void *p, UINT n) { if (r + n > N) return D3DERR_INVALIDCALL; memcpy(to[r], p, size_t(n) * 16); return D3D_OK; } template <class T, size_t N> static HRESULT take(const T (&from)[N][4], UINT r, void *p, UINT n) { if (r + n > N) return D3DERR_INVALIDCALL; memcpy(p, from[r], size_t(n) * 16); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT r, const float *p, UINT n) override { vs_top = std::max(vs_top, std::min(256u, r + n)); dirty |= D_VSC; return put(S.vsc, r, p, n); } HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT r, float *p, UINT n) override { return take(S.vsc, r, p, n); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT r, const int *p, UINT n) override { dirty |= D_VSX; return put(S.vsi, r, p, n); } HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT r, int *p, UINT n) override { return take(S.vsi, r, p, n); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT r, const WINBOOL *p, UINT n) override { if (r + n > 16) return D3DERR_INVALIDCALL; memcpy(S.vsb + r, p, n * 4); dirty |= D_VSX; return D3D_OK; } HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT r, WINBOOL *p, UINT n) override { if (r + n > 16) return D3DERR_INVALIDCALL; memcpy(p, S.vsb + r, n * 4); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT r, const float *p, UINT n) override { ps_top = std::max(ps_top, std::min(224u, r + n)); dirty |= D_PSC; return put(S.psc, r, p, n); } HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT r, float *p, UINT n) override { return take(S.psc, r, p, n); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT r, const int *p, UINT n) override { dirty |= D_PSX; return put(S.psi, r, p, n); } HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT r, int *p, UINT n) override { return take(S.psi, r, p, n); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT r, const WINBOOL *p, UINT n) override { if (r + n > 16) return D3DERR_INVALIDCALL; memcpy(S.psb + r, p, n * 4); dirty |= D_PSX; return D3D_OK; } HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT r, WINBOOL *p, UINT n) override { if (r + n > 16) return D3DERR_INVALIDCALL; memcpy(p, S.psb + r, n * 4); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetStreamSource(UINT i, IDirect3DVertexBuffer9 *b, UINT o, UINT st) override { if (i > 14) return D3DERR_INVALIDCALL; Stream &s = S.st[i]; auto *v = static_cast<VertexBuffer *>(b); if (s.vb == v && s.off == o && s.stride == st) return D3D_OK; bind(s.vb, v); s.buf = v ? v->d.buf : nullptr; s.off = o; s.stride = st; stream_dirty |= 1u << i; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetStreamSource(UINT i, IDirect3DVertexBuffer9 **o, UINT *of, UINT *st) override { LOCK; if (i > 14) return D3DERR_INVALIDCALL; *o = S.st[i].vb; if (*o) (*o)->AddRef(); if (of) *of = S.st[i].off; *st = S.st[i].stride; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT i, UINT f) override { if (i > 14) return D3DERR_INVALIDCALL; if (S.st[i].freq != f) { S.st[i].freq = f; stream_dirty |= 1u << i; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT i, UINT *f) override { *f = i < 15 ? S.st[i].freq : 1; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9 *b) override { auto *v = static_cast<IndexBuffer *>(b); if (S.ib != v) { bind(S.ib, v); dirty |= D_INDEX; } return D3D_OK; } HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9 **o) override { LOCK; *o = S.ib; if (S.ib) S.ib->AddRef(); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT, const float *, const D3DRECTPATCH_INFO *) override { return D3DERR_INVALIDCALL; } HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT, const float *, const D3DTRIPATCH_INFO *) override { return D3DERR_INVALIDCALL; } HRESULT STDMETHODCALLTYPE DeletePatch(UINT) override { return D3D_OK; }
    HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE t, IDirect3DQuery9 **o) override { LOCK; if (t != D3DQUERYTYPE_EVENT && t != D3DQUERYTYPE_OCCLUSION && t != D3DQUERYTYPE_TIMESTAMP && t != D3DQUERYTYPE_TIMESTAMPFREQ && t != D3DQUERYTYPE_TIMESTAMPDISJOINT) return D3DERR_NOTAVAILABLE; if (o) *o = new Query(this, t); return D3D_OK; }
};
void Device::drop_gpu() {
    drop(swap); swap_flags = 0;
    for (auto &b : cb) drop(b);
    drop(up_v); drop(up_i); drop(fan); drop(blit_cb); up_v_at = up_i_at = 0;
    blends.clear(); depths.clear(); rasters.clear(); samplers.clear();
    for (auto &s : samp) { s.bound = nullptr; s.valid = false; }
    memset(bound_srv, 0xff, sizeof bound_srv);
    now_vp = now_pp = nullptr; now_v = now_p = nullptr; now_il = nullptr; defs_in = nullptr;
    stale = true; dirty = D_ALL; bound_streams = 0; stream_dirty = 0; srv_dirty = samp_dirty = 0; tex_bound = 0; now_topo = ~0u;
}
void Device::make_gpu() {
    static const UINT SIZE[4] = { 4096, sizeof(ConstVS), 224 * 16, sizeof(ConstPS) };
    for (int i = 0; i < 4; i++) buffer(cb[i], (SIZE[i] + 15) & ~15u, D3D11_BIND_CONSTANT_BUFFER);
    if (blit_vs) buffer(blit_cb, sizeof(Pass), D3D11_BIND_CONSTANT_BUFFER);
    up_v_at = up_i_at = 0; now_topo = ~0u; bound_streams = 0; stream_dirty = 0;
    dirty = D_ALL; stale = true; defs_in = nullptr; now_vp = now_pp = nullptr; now_v = now_p = nullptr; now_il = nullptr;
    memset(bound_srv, 0xff, sizeof bound_srv);
    for (auto &s : samp) { s.bound = nullptr; s.valid = false; }
}
static void reset_wait_gpu() {
    if (!ctx || !dev) return;
    D3D11_QUERY_DESC qd = { D3D11_QUERY_EVENT, 0 }; ID3D11Query *ev = nullptr;
    if (SUCCEEDED(dev->CreateQuery(&qd, &ev)) && ev) {
        ctx->End(ev); ctx->Flush();
        for (int i = 0; i < 200000; i++) {
            HRESULT hr = ctx->GetData(ev, nullptr, 0, 0);
            if (hr != S_FALSE) break;
#ifdef _WIN32
            if (i > 2000) Sleep(0);
#else
            if (i > 2000) sched_yield();
#endif
        }
        ev->Release();
    } else ctx->Flush();
    ctx->ClearState(); ctx->Flush();
}
HRESULT Device::reset_lost(D3DPRESENT_PARAMETERS *p) {
    D3DPRESENT_PARAMETERS want = *p;
#ifdef MAD2_UWP
    if (InterlockedCompareExchange(&g_uwp_suspended, 0, 0)) return D3DERR_DEVICELOST;
#endif
    /* Release every object made from the old Direct3D 11 device, then build a new one. The wrappers stay: the
     * engine releases and restores its volatile resources around Reset, and managed textures are rebuilt from
     * the copies kept in memory. */
    reset_wait_gpu();
    device_reset_extra_teardown();
    for (Device *d : g_devices.v) d->drop_gpu();
    for (Image *i : g_images.v) i->release_gpu();
    for (AnyTexture *t : g_anytextures.v) t->srv = nullptr;
    for (Data *d : g_datas.v) drop(d->buf);
    for (Query *q : g_queries.v) { drop(q->q); q->begun = false; }
    for (Program *pr : g_programs.v) pr->release_gpu();
    release11();
    if (!start11()) return D3DERR_DEVICELOST;
    ++g_d3d_gen;
#ifdef MAD2_UWP
    if (!g_uwp_window) return D3DERR_DEVICELOST;
    g_uwp_ui_rc = -1;
    g_uwp_ui_req.store(1, std::memory_order_release);
    {
        const unsigned depth = big_lock.release_all();
        for (int waited = 0; g_uwp_ui_req.load(std::memory_order_acquire) != 2 && waited < 2000; waited++) Sleep(1);
        big_lock.acquire_all(depth);
    }
    if (g_uwp_ui_req.load(std::memory_order_acquire) != 2 || g_uwp_ui_rc != 0) {
        g_uwp_ui_req.store(0, std::memory_order_release);
        SAY("CoreWindow swap chain rebuild failed (%d)", g_uwp_ui_rc);
        return D3DERR_DEVICELOST;
    }
    g_uwp_ui_req.store(0, std::memory_order_release);
#endif
    for (Image *i : g_images.v) {
        if (!i->gpu) continue;
        HRESULT r = i->rebuild();
        if (FAILED(r)) SAY("device restore: texture: %08x", unsigned(r));
    }
    for (Data *d : g_datas.v) d->recreate();
    for (Query *q : g_queries.v) q->recreate();
    for (Device *d : g_devices.v) d->make_gpu();
    HRESULT hr = start(&want);
    if (FAILED(hr)) { SAY("device restore: picture: %08x", unsigned(hr)); return D3DERR_DEVICELOST; }
    g_device_lost = false; g_lost_reason = S_OK;
    SAY("device restored (%ux%u)", want.BackBufferWidth, want.BackBufferHeight);
    return D3D_OK;
}
#define DEVICE_OF(T) HRESULT T::GetDevice(IDirect3DDevice9 **d) { *d = owner; owner->AddRef(); return D3D_OK; }
DEVICE_OF(Surface) DEVICE_OF(Texture2) DEVICE_OF(TextureCube) DEVICE_OF(Texture3) DEVICE_OF(VertexBuffer) DEVICE_OF(IndexBuffer) DEVICE_OF(Declaration) DEVICE_OF(VertexShader) DEVICE_OF(PixelShader) DEVICE_OF(Query)

struct Block final : Object<IDirect3DStateBlock9> {      /* D3DSBT_ALL; the smaller kinds hold everything too */
    State s; Block(Device *d) : Object(d) { s = owner->S; s.hold(true); } ~Block() override { s.hold(false); } GET_DEVICE
    HRESULT STDMETHODCALLTYPE Capture() override { LOCK; State n = owner->S; n.hold(true); s.hold(false); s = n; return D3D_OK; } HRESULT STDMETHODCALLTYPE Apply() override { LOCK; State n = s; n.hold(true); owner->S.hold(false); owner->S = n; owner->vs_top = 256; owner->ps_top = 224; owner->refresh_tex(); owner->srv_dirty = owner->samp_dirty = 0xfffff; owner->stream_dirty = 0x7fff; owner->dirty = D_ALL; return D3D_OK; }
};
DEVICE_OF(Block)
HRESULT Device::CreateStateBlock(D3DSTATEBLOCKTYPE t, IDirect3DStateBlock9 **o) { LOCK; if (t != D3DSBT_ALL) NOT_DONE("a state block of kind %d (all states instead)", int(t)); *o = new Block(this); return D3D_OK; }
struct SwapChain final : Object<IDirect3DSwapChain9> {
    explicit SwapChain(Device *d) : Object(d) {} GET_DEVICE HRESULT STDMETHODCALLTYPE Present(const RECT *, const RECT *, HWND w, const RGNDATA *, DWORD) override { LOCK; return owner->present(w); } HRESULT STDMETHODCALLTYPE GetFrontBufferData(IDirect3DSurface9 *s) override { return owner->GetFrontBufferData(0, s); } HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT i, D3DBACKBUFFER_TYPE t, IDirect3DSurface9 **o) override { return owner->GetBackBuffer(0, i, t, o); }
    HRESULT STDMETHODCALLTYPE GetRasterStatus(D3DRASTER_STATUS *s) override { return owner->GetRasterStatus(0, s); } HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE *m) override { return owner->GetDisplayMode(0, m); } HRESULT STDMETHODCALLTYPE GetPresentParameters(D3DPRESENT_PARAMETERS *p) override { *p = owner->pp; return D3D_OK; }
};
DEVICE_OF(SwapChain)
HRESULT Device::GetSwapChain(UINT i, IDirect3DSwapChain9 **o) { LOCK; *o = nullptr; if (i) return D3DERR_INVALIDCALL; if (!chain) { chain = new SwapChain(this); chain->pub = 0; chain->keep(); } *o = chain; chain->AddRef(); return D3D_OK; }
Device::~Device() { g_devices.remove(this); S.hold(false); S = State(); for (auto &r : rt) bind(r, static_cast<Surface *>(nullptr)); bind(ds, static_cast<Surface *>(nullptr)); bind(back, static_cast<Surface *>(nullptr)); bind(auto_ds, static_cast<Surface *>(nullptr)); for (auto &f : fvfs) f.second->let(); if (chain) chain->let(); for (auto &b : cb) drop(b); drop(up_v); drop(up_i); drop(fan); drop(blit_cb); if (ctx) { ctx->ClearState(); ctx->Flush(); } drop(swap); d3d->Release(); }
HRESULT Device::start(D3DPRESENT_PARAMETERS *p) {
    HWND w = p->hDeviceWindow ? p->hDeviceWindow : cp.hFocusWindow;
#ifdef MAD2_UWP
    /* the swap chain was made on the UI thread for the CoreWindow; take the picture size from it */
    if (g_uwp_swap) {
        ID3D11Texture2D *bb = nullptr;
        if (SUCCEEDED(g_uwp_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&bb))) && bb) {
            D3D11_TEXTURE2D_DESC bd; bb->GetDesc(&bd); bb->Release();
            p->BackBufferWidth = bd.Width; p->BackBufferHeight = bd.Height;
        }
    }
#elif defined(_WIN32)
    if (!p->BackBufferWidth || !p->BackBufferHeight) { RECT r; GetClientRect(w, &r); p->BackBufferWidth = UINT(std::max<LONG>(1, r.right)); p->BackBufferHeight = UINT(std::max<LONG>(1, r.bottom)); }
#endif
    if (!p->BackBufferWidth) p->BackBufferWidth = 640; if (!p->BackBufferHeight) p->BackBufferHeight = 480; if (!p->BackBufferCount) p->BackBufferCount = 1; if (!p->BackBufferFormat) p->BackBufferFormat = D3DFMT_X8R8G8B8; pp = *p; ctx->ClearState(); bound_streams = 0; stream_dirty = 0; now_topo = ~0u; auto nil = static_cast<Surface *>(nullptr); for (auto &r : rt) bind(r, nil); bind(ds, nil); bind(back, nil); bind(auto_ds, nil); scene = false;
    IDirect3DSurface9 *b = nullptr; HRESULT hr = surface(p->BackBufferWidth, p->BackBufferHeight, p->BackBufferFormat, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, p->MultiSampleType, &b); if (FAILED(hr)) return hr; bind(back, static_cast<Surface *>(b)); b->Release(); bind(rt[0], back);
    if (p->EnableAutoDepthStencil) { hr = surface(p->BackBufferWidth, p->BackBufferHeight, p->AutoDepthStencilFormat, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, p->MultiSampleType, &b); if (FAILED(hr)) return hr; bind(auto_ds, static_cast<Surface *>(b)); b->Release(); bind(ds, auto_ds); }
#ifdef MAD2_UWP
    if (swap) { /* the CoreWindow swap chain keeps its size; the picture is stretched to it */ }
    else if (g_uwp_swap) { swap = g_uwp_swap; swap->AddRef(); swap_flags = 0; }
    else { SAY("no CoreWindow swap chain"); return D3DERR_NOTAVAILABLE; }
#else
    if (swap) { if (FAILED(hr = swap->ResizeBuffers(0, p->BackBufferWidth, p->BackBufferHeight, DXGI_FORMAT_UNKNOWN, swap_flags))) SAY("ResizeBuffers: %08x", unsigned(hr)); }
    else { DXGI_SWAP_CHAIN_DESC d = {}; d.BufferDesc = { p->BackBufferWidth, p->BackBufferHeight, { 0, 1 }, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED, DXGI_MODE_SCALING_UNSPECIFIED }; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 3; d.OutputWindow = w; d.Windowed = TRUE; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; IDXGIFactory5 *f5 = nullptr; BOOL tear = FALSE;
        if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), reinterpret_cast<void **>(&f5)))) { if (FAILED(f5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tear, sizeof tear))) tear = FALSE; f5->Release(); } d.Flags = tear ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0; hr = factory->CreateSwapChain(dev, &d, &swap); if (FAILED(hr)) { d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD; d.BufferCount = 1; d.Flags = 0; hr = factory->CreateSwapChain(dev, &d, &swap); } swap_flags = d.Flags;
        if (FAILED(hr)) { SAY("CreateSwapChain: %08x", unsigned(hr)); return D3DERR_NOTAVAILABLE; }
#ifdef _WIN32
        factory->MakeWindowAssociation(w, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
#endif
    }
#endif
    defaults(); forget(); SAY("picture %ux%u, format %x, %u samples", p->BackBufferWidth, p->BackBufferHeight, unsigned(p->BackBufferFormat), back->img->samples); return D3D_OK;
}
HRESULT Device::present(HWND) {
#ifdef MAD2_UWP
    if (InterlockedCompareExchange(&g_uwp_suspended, 0, 0)) return D3D_OK;
#endif
    if (g_device_lost) return D3DERR_DEVICELOST;
    if (test_device_loss_due()) { mark_device_lost(DXGI_ERROR_DEVICE_REMOVED); return D3DERR_DEVICELOST; }
    ID3D11Texture2D *t = nullptr; if (!swap || FAILED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&t)))) { if (swap && dev) { HRESULT r = dev->GetDeviceRemovedReason(); if (FAILED(r)) { mark_device_lost(r); return D3DERR_DEVICELOST; } } return D3D_OK; } ID3D11RenderTargetView *v = nullptr; D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); ID3D11ShaderResourceView *s = nullptr; ID3D11Texture2D *one = nullptr; Image &b = *back->img; ctx->OMSetRenderTargets(0, nullptr, nullptr); dirty |= D_TARGET;
    if (b.samples > 1) { D3D11_TEXTURE2D_DESC c = { b.w, b.h, 1, 1, b.f->tex, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0 }; if (SUCCEEDED(dev->CreateTexture2D(&c, nullptr, &one))) { ctx->ResolveSubresource(one, 0, b.res, 0, b.f->view); dev->CreateShaderResourceView(one, nullptr, &s); } } else { s = b.view(); if (s) s->AddRef(); }
    if (s && SUCCEEDED(dev->CreateRenderTargetView(t, nullptr, &v))) { Pass p = { { -1, 1, 1, -1 }, { 0, 0, 1, 1 }, {} }; blit(v, nullptr, s, p, true, d.Width, d.Height); ctx->OMSetRenderTargets(0, nullptr, nullptr); } drop(v); drop(s); drop(one); t->Release();
    const bool now = pp.PresentationInterval == D3DPRESENT_INTERVAL_IMMEDIATE; UINT n = now ? 0 : pp.PresentationInterval >= 2 && pp.PresentationInterval <= 8 ? (pp.PresentationInterval == 2 ? 2 : pp.PresentationInterval == 4 ? 3 : 4) : 1; HRESULT hr = swap->Present(n, now && (swap_flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) ? DXGI_PRESENT_ALLOW_TEARING : 0);
    if (FAILED(hr)) {
        HRESULT reason = dev ? dev->GetDeviceRemovedReason() : S_OK;
        if (FAILED(reason)) hr = reason;
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET || hr == DXGI_ERROR_DEVICE_HUNG || hr == (HRESULT)0x887a0020u) { mark_device_lost(hr); return D3DERR_DEVICELOST; }
        static int said; if (said++ < 5) SAY("Present: %08x%s", unsigned(hr), hr == DXGI_ERROR_DEVICE_REMOVED ? " (the graphics driver stopped)" : "");
    }
#ifdef MAD2_UWP
    { static int said_present; if (!said_present && hr == S_OK) { said_present = 1; SAY("first swap chain Present accepted"); } }
#endif
    if (++frames == 600) SAY("%u programs compiled in %.0f ms", compile_n, compile_ms); return D3D_OK;
}

class Direct3D final : public IDirect3D9 {
    ULONG n = 1; public: virtual ~Direct3D() {} HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **o) override { if (id == __uuidof(IUnknown) || id == __uuidof(IDirect3D9)) { AddRef(); *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; } ULONG STDMETHODCALLTYPE AddRef() override { return ++n; } ULONG STDMETHODCALLTYPE Release() override { ULONG r = --n; if (!r) delete this; return r; }
    HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void *) override { return D3D_OK; } UINT STDMETHODCALLTYPE GetAdapterCount() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT, DWORD, D3DADAPTER_IDENTIFIER9 *i) override { memset(i, 0, sizeof *i); DXGI_ADAPTER_DESC1 d = {}; if (adapter) adapter->GetDesc1(&d); for (int k = 0; k < 127; k++) { i->Description[k] = char(d.Description[k] < 128 ? d.Description[k] : '?'); if (!d.Description[k]) break; } strcpy(i->Driver, "d3d11"); strcpy(i->DeviceName, "\\\\.\\DISPLAY1"); i->VendorId = d.VendorId; i->DeviceId = d.DeviceId; i->SubSysId = d.SubSysId; i->Revision = d.Revision; LARGE_INTEGER v = {}; if (adapter) adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v); i->DriverVersion = v; i->WHQLLevel = 1; return D3D_OK; }
    template <class F> void modes(D3DFORMAT f, F each) { IDXGIOutput *o = nullptr; if (!adapter || adapter->EnumOutputs(0, &o) != S_OK) return; UINT c = 0; o->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, 0, &c, nullptr); std::vector<DXGI_MODE_DESC> l(c); if (c) o->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, 0, &c, l.data()); o->Release(); UINT w = 0, h = 0, r = 0; for (auto &m : l) { const UINT hz = m.RefreshRate.Denominator ? (m.RefreshRate.Numerator + m.RefreshRate.Denominator / 2) / m.RefreshRate.Denominator : 60; if (m.Width == w && m.Height == h && hz == r) continue; w = m.Width; h = m.Height; r = hz; each(D3DDISPLAYMODE{ w, h, hz, f }); } }
    UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT, D3DFORMAT f) override { if (f != D3DFMT_X8R8G8B8 && f != D3DFMT_R5G6B5) return 0; UINT c = 0; modes(f, [&](const D3DDISPLAYMODE &) { c++; }); return c; } HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT, D3DFORMAT f, UINT i, D3DDISPLAYMODE *m) override { UINT c = 0; bool ok = false; modes(f, [&](const D3DDISPLAYMODE &x) { if (c++ == i) *m = x, ok = true; }); return ok ? D3D_OK : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT, D3DDISPLAYMODE *m) override {
        *m = { 1920, 1080, 60, D3DFMT_X8R8G8B8 }; IDXGIOutput *o = nullptr; if (adapter && adapter->EnumOutputs(0, &o) == S_OK) { DXGI_OUTPUT_DESC d; if (SUCCEEDED(o->GetDesc(&d))) { m->Width = UINT(d.DesktopCoordinates.right - d.DesktopCoordinates.left); m->Height = UINT(d.DesktopCoordinates.bottom - d.DesktopCoordinates.top); } o->Release(); } modes(D3DFMT_X8R8G8B8, [&](const D3DDISPLAYMODE &x) { if (x.Width == m->Width && x.Height == m->Height && x.RefreshRate > m->RefreshRate) m->RefreshRate = x.RefreshRate; }); return D3D_OK; }
    HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT b, WINBOOL) override { return b == D3DFMT_UNKNOWN || b == D3DFMT_X8R8G8B8 || b == D3DFMT_A8R8G8B8 ? D3D_OK : D3DERR_NOTAVAILABLE; }
    HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT, D3DDEVTYPE, D3DFORMAT, DWORD u, D3DRESOURCETYPE t, D3DFORMAT f) override { const Fmt *x = format_of(f); if (t == D3DRTYPE_VERTEXBUFFER || t == D3DRTYPE_INDEXBUFFER) return f == D3DFMT_INDEX16 || f == D3DFMT_INDEX32 || f == D3DFMT_VERTEXDATA ? D3D_OK : D3DERR_NOTAVAILABLE; if (!x || (u & (D3DUSAGE_QUERY_SRGBREAD | D3DUSAGE_QUERY_SRGBWRITE)) || ((u & D3DUSAGE_RENDERTARGET) && !x->target) || ((u & D3DUSAGE_DEPTHSTENCIL) && !x->depth) || (x->depth && t != D3DRTYPE_SURFACE && t != D3DRTYPE_TEXTURE)) return D3DERR_NOTAVAILABLE; return (u & D3DUSAGE_AUTOGENMIPMAP) && !x->target ? D3DOK_NOAUTOGEN : D3D_OK; }
    HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT, D3DDEVTYPE, D3DFORMAT f, WINBOOL, D3DMULTISAMPLE_TYPE m, DWORD *q) override { const Fmt *x = format_of(f); if (q) *q = 1; if (m <= 1) return D3D_OK; UINT n = 0; if (!x || FAILED(dev->CheckMultisampleQualityLevels(x->depth ? x->depth : x->view, UINT(m), &n)) || !n) return D3DERR_NOTAVAILABLE; return D3D_OK; }
    HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT r, D3DFORMAT d) override { const Fmt *a = format_of(r), *b = format_of(d); return a && a->target && b && b->depth ? D3D_OK : D3DERR_NOTAVAILABLE; } HRESULT STDMETHODCALLTYPE CheckDeviceFormatConversion(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT) override { return D3D_OK; }
    HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT, D3DDEVTYPE, D3DCAPS9 *c) override { static_assert(sizeof(D3DCAPS9) == sizeof CAPS, "caps"); memcpy(c, CAPS, sizeof *c); return D3D_OK; } HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT) override { DXGI_OUTPUT_DESC d = {}; IDXGIOutput *o = nullptr; if (adapter && adapter->EnumOutputs(0, &o) == S_OK) { o->GetDesc(&d); o->Release(); } return d.Monitor; }
    HRESULT STDMETHODCALLTYPE CreateDevice(UINT a, D3DDEVTYPE t, HWND w, DWORD f, D3DPRESENT_PARAMETERS *p, IDirect3DDevice9 **o) override { LOCK; *o = nullptr; auto *d = new Device(this, { a, t, w, f }); HRESULT hr = d->start(p); if (FAILED(hr)) { d->Release(); return hr; } *o = d; return D3D_OK; }
};
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif
EXPORT IDirect3D9 *WINAPI Direct3DCreate9(UINT) { LOCK; return start11() ? new Direct3D : nullptr; }
#ifdef MAD2_UWP
/* Create the CoreWindow swap chain on the UI thread with whatever Direct3D 11 device is current. */
static int make_uwp_swap(void *coreWindow, int logFailed) {
    (void)logFailed;
    drop(g_uwp_swap); drop(adapter);
    IDXGIDevice *dxdev = nullptr;
    if (!dev || FAILED(dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxdev))) || !dxdev) { SAY("no IDXGIDevice"); return 3; }
    IDXGIAdapter *ad = nullptr;
    HRESULT hr = dxdev->GetAdapter(&ad);
    dxdev->Release();
    if (FAILED(hr) || !ad) { SAY("no adapter: %08x", unsigned(hr)); return 3; }
    ad->QueryInterface(__uuidof(IDXGIAdapter1), reinterpret_cast<void **>(&adapter));
    IDXGIFactory2 *f2 = nullptr;
    hr = ad->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void **>(&f2));
    ad->Release();
    if (FAILED(hr) || !f2) { SAY("no IDXGIFactory2: %08x", unsigned(hr)); return 3; }
    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Width = 0; sd.Height = 0; sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.Stereo = FALSE; sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2; sd.Scaling = DXGI_SCALING_STRETCH; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    hr = f2->CreateSwapChainForCoreWindow(dev, reinterpret_cast<IUnknown *>(coreWindow), &sd, nullptr, &g_uwp_swap);
    f2->Release();
    if (FAILED(hr) || !g_uwp_swap) { SAY("CreateSwapChainForCoreWindow: %08x", unsigned(hr)); g_uwp_swap = nullptr; return 4; }
    SAY("CoreWindow swap chain created");
    return 0;
}
/* Called by the UWP host on the UI thread before the game starts: create the
 * device and the CoreWindow swap chain there (CoreWindow belongs to the UI
 * thread), and keep the swap chain for Device::start on the game thread. */
EXPORT int __cdecl mad2_uwp_d3d_init(void *coreWindow, int logFailed) {
    LOCK;
    if (!start11()) return 1;
    if (!coreWindow) { SAY("no CoreWindow"); return 2; }
    g_uwp_window = coreWindow;
    if (g_uwp_swap) return 0;
    int rc = make_uwp_swap(coreWindow, 0);
    if (rc) return rc;
    if (logFailed) {
        ID3D11Texture2D *back = nullptr;
        HRESULT hr = g_uwp_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&back));
        ID3D11RenderTargetView *target = nullptr;
        if (SUCCEEDED(hr)) hr = dev->CreateRenderTargetView(back, nullptr, &target);
        if (SUCCEEDED(hr)) {
            const float red[] = {0.8f, 0.0f, 0.0f, 1.0f};
            ctx->ClearRenderTargetView(target, red);
            hr = g_uwp_swap->Present(1, 0);
        }
        drop(target);
        drop(back);
        if (FAILED(hr)) return 5;
    }
    return 0;
}
/* Called from the host's UI-thread message pump: a device Reset from the game thread asks for a new CoreWindow
 * swap chain here, because CoreWindow belongs to the UI thread. */
EXPORT void __cdecl mad2_uwp_d3d_pump(void) {
    if (g_uwp_ui_req.load(std::memory_order_acquire) != 1) return;
    LOCK;
    if (g_uwp_ui_req.load(std::memory_order_acquire) == 1) {
        int rc = 1;
        if (dev && g_uwp_window) rc = make_uwp_swap(g_uwp_window, 0);
        g_uwp_ui_rc = rc;
        g_uwp_ui_req.store(2, std::memory_order_release);
    }
}
EXPORT void __cdecl mad2_uwp_d3d_suspend(int suspended) {
    // Do not wait for the render thread here: Present can need the UI pump.
    InterlockedExchange(&g_uwp_suspended, suspended != 0);
}
static void device_reset_extra_teardown() {}
#elif defined(_WIN64)
#include "upscale.h"
static void device_reset_extra_teardown() { if (upscaler) upscaler->device_lost(); }
#else
static void device_reset_extra_teardown() {}
#endif
