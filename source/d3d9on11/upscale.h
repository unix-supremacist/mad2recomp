/* FSR and XeSS for the Direct3D 11 backend: both want Direct3D 12, so there is a second device on the same card and four pictures both can see. 64-bit Windows only.
 * The libraries are not part of this project: MAD2_UPSCALER_DIR (else the folder "upscalers") holds AMD's amd_fidelityfx_{loader,upscaler}_dx12.dll and Intel's libxess.dll. */
#pragma once
#include <cmath>
#include <vector>
#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "mad2_upscale.h"
#include "dlss_ngx.h"
#include "../third_party/include/ffx/api/include/dx12/ffx_api_dx12.h"
#include "../third_party/include/ffx/upscalers/include/ffx_upscale.h"
/* the part of Intel's interface that is used (XeSS 1.x to 3.x) */
struct XessSize { uint32_t x, y; }; struct XessVersion { uint16_t major, minor, patch, reserved; };
#pragma pack(push, 8)
struct XessInit { XessSize out; int32_t quality; uint32_t flags, create_nodes, visible_nodes; ID3D12Heap *buffers; uint64_t buffers_at; ID3D12Heap *textures; uint64_t textures_at; ID3D12PipelineLibrary *pipelines; };
struct XessExecute { ID3D12Resource *color, *velocity, *depth, *exposure, *mask, *output; float jx, jy, exposure_scale; uint32_t reset, w, h; XessSize color_at, velocity_at, depth_at, mask_at, reserved, output_at; ID3D12DescriptorHeap *heap; uint32_t heap_at; };
#pragma pack(pop)
struct Upscaler {
    ID3D11Device5 *d5 = nullptr; ID3D11DeviceContext4 *c4 = nullptr; ID3D12Device *d12 = nullptr; ID3D12CommandQueue *queue = nullptr; ID3D12GraphicsCommandList *list = nullptr; ID3D12CommandAllocator *alloc[3] = {}; UINT64 used[3] = {}, value = 0; int turn = 0; ID3D11Fence *f11 = nullptr; ID3D12Fence *f12 = nullptr; HANDLE event = nullptr; int state = 0;
    enum { COLOR, MOTION, DEPTH, RESULT, N }; ID3D11Texture2D *t11[N] = {}; ID3D12Resource *t12[N] = {}; ID3D11RenderTargetView *rtv[3] = {}; ID3D11ShaderResourceView *srv[N] = {}; UINT rw = 0, rh = 0, w = 0, h = 0, kind = 0; std::unique_ptr<Program> prepare; ID3D11Buffer *cbuf = nullptr; std::string name; bool failed[10] = {};
    HMODULE amd = nullptr; PfnFfxCreateContext fcreate = nullptr; PfnFfxDestroyContext fdestroy = nullptr; PfnFfxDispatch fdispatch = nullptr; PfnFfxQuery fquery = nullptr; ffxContext fsr = nullptr;
    HMODULE intel = nullptr; void *xess = nullptr; int32_t (*xcreate)(ID3D12Device *, void **) = nullptr, (*xinit)(void *, const XessInit *) = nullptr, (*xexecute)(void *, ID3D12GraphicsCommandList *, const XessExecute *) = nullptr, (*xdestroy)(void *) = nullptr, (*xversion)(XessVersion *) = nullptr, (*xvelocity)(void *, float, float) = nullptr;
    Ngx ngx; std::string reason;

    static bool ok(HRESULT r, const char *what) { if (SUCCEEDED(r)) return true; SAY("upscaler: %s: %08x", what, unsigned(r)); return false; }
#define TRY(x) if (!ok(x, #x)) return false
    bool start() {
        if (state) return state > 0; state = -1; HMODULE m = LoadLibraryA("d3d12.dll"); auto create = m ? reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(reinterpret_cast<void *>(GetProcAddress(m, "D3D12CreateDevice"))) : nullptr; if (!create) { SAY("upscaler: this Windows has no Direct3D 12"); return false; }
        TRY(dev->QueryInterface(__uuidof(ID3D11Device5), reinterpret_cast<void **>(&d5))); TRY(ctx->QueryInterface(__uuidof(ID3D11DeviceContext4), reinterpret_cast<void **>(&c4))); TRY(create(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void **>(&d12)));
        D3D12_COMMAND_QUEUE_DESC q = {}; TRY(d12->CreateCommandQueue(&q, __uuidof(ID3D12CommandQueue), reinterpret_cast<void **>(&queue))); for (auto &a : alloc) TRY(d12->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void **>(&a))); TRY(d12->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc[0], nullptr, __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void **>(&list))); list->Close();
        HANDLE s; TRY(d12->CreateFence(0, D3D12_FENCE_FLAG_SHARED, __uuidof(ID3D12Fence), reinterpret_cast<void **>(&f12))); TRY(d12->CreateSharedHandle(f12, nullptr, GENERIC_ALL, nullptr, &s)); HRESULT r = d5->OpenSharedFence(s, __uuidof(ID3D11Fence), reinterpret_cast<void **>(&f11)); CloseHandle(s); TRY(r); event = CreateEventA(nullptr, FALSE, FALSE, nullptr); Device::buffer(cbuf, 128, D3D11_BIND_CONSTANT_BUFFER); state = 1; return true;
    }
    void wait(UINT64 v) { if (f12->GetCompletedValue() < v) { f12->SetEventOnCompletion(v, event); WaitForSingleObject(event, 2000); } }
    void idle() { if (state > 0 && queue) { ctx->Flush(); queue->Signal(f12, ++value); wait(value); } }
    void dlss_done() {
        D3D11_QUERY_DESC q = { D3D11_QUERY_EVENT, 0 }; ID3D11Query *e = nullptr;
        if (dev && ctx && SUCCEEDED(dev->CreateQuery(&q, &e))) { ctx->End(e); ctx->Flush(); for (int i = 0; i < 2000 && ctx->GetData(e, nullptr, 0, 0) == S_FALSE; i++) Sleep(1); e->Release(); }
        else if (ctx) ctx->Flush();
    }
    void device_lost() {
        if (!state && !d12 && !d5) return;
        drop_all();
        drop(cbuf); drop(d5); drop(c4); drop(list);
        for (auto &a : alloc) drop(a);
        drop(queue); drop(f12); drop(f11); drop(d12);
        if (event) { CloseHandle(event); event = nullptr; }
        state = 0; value = 0; turn = 0; used[0] = used[1] = used[2] = 0;
        kind = 0; rw = rh = w = h = 0; name.clear();
        for (bool &f : failed) f = false;
    }
    void drop_all() {
        idle();
        if (ngx.handle && ngx.release_feature) { dlss_done(); ngx.release_feature(ngx.handle); ngx.handle = nullptr; }
        if (ngx.params) { if (ngx.params_owned && ngx.destroy_parameters) ngx.destroy_parameters(ngx.params); ngx.params = nullptr; ngx.params_owned = false; }
        if (ngx.started) { if (ngx.shutdown1) { uint32_t left = 0; ngx.shutdown1(dev, &left); } ngx.started = false; }
        if (fsr && fdestroy) fdestroy(&fsr, nullptr); fsr = nullptr; if (xess && xdestroy) xdestroy(xess); xess = nullptr;
        for (auto &x : rtv) drop(x); for (auto &x : srv) drop(x); for (auto &x : t12) drop(x); for (auto &x : t11) drop(x); rw = 0;
    }
    bool pictures(const Mad2Upscale &u) {
        drop_all(); static const DXGI_FORMAT F[N] = { DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R16G16_FLOAT, DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R8G8B8A8_UNORM };
        for (int i = 0; i < N; i++) { D3D11_TEXTURE2D_DESC d = { i == RESULT ? u.w : u.rw, i == RESULT ? u.h : u.rh, 1, 1, F[i], { 1, 0 }, D3D11_USAGE_DEFAULT, UINT(D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET | (i == RESULT ? D3D11_BIND_UNORDERED_ACCESS : 0)), 0, D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE }; TRY(dev->CreateTexture2D(&d, nullptr, &t11[i]));
            IDXGIResource1 *r; HANDLE s; TRY(t11[i]->QueryInterface(__uuidof(IDXGIResource1), reinterpret_cast<void **>(&r))); HRESULT e = r->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &s); r->Release(); TRY(e); e = d12->OpenSharedHandle(s, __uuidof(ID3D12Resource), reinterpret_cast<void **>(&t12[i])); CloseHandle(s); TRY(e); TRY(dev->CreateShaderResourceView(t11[i], nullptr, &srv[i])); if (i < RESULT) TRY(dev->CreateRenderTargetView(t11[i], nullptr, &rtv[i])); }
        rw = u.rw; rh = u.rh; w = u.w; h = u.h; kind = u.kind; return true;
    }
    static HMODULE load(const char *file) { const char *d = getenv("MAD2_UPSCALER_DIR"); char full[MAX_PATH]; const std::string s = std::string(d && *d ? d : "upscalers") + "\\" + file; if (!GetFullPathNameA(s.c_str(), MAX_PATH, full, nullptr)) return nullptr; HMODULE m = LoadLibraryExA(full, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH); if (!m) SAY("upscaler: %s cannot be loaded (%u)", full, unsigned(GetLastError())); return m; }
    template <class T> static void sym(HMODULE m, const char *n, T &f) { f = reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(m, n))); }
    static void message(uint32_t type, const wchar_t *t) { static int n; if (n++ < 20) SAY("FSR %s: %ls", type ? "warning" : "error", t); }
    bool start_fsr() {
        if (!amd) { if (!load("amd_fidelityfx_upscaler_dx12.dll") || !(amd = load("amd_fidelityfx_loader_dx12.dll"))) return false; sym(amd, "ffxCreateContext", fcreate); sym(amd, "ffxDestroyContext", fdestroy); sym(amd, "ffxDispatch", fdispatch); sym(amd, "ffxQuery", fquery); } if (!fcreate || !fdestroy || !fdispatch || !fquery) return false;
        ffxCreateBackendDX12Desc b = {}; b.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12; b.device = d12; ffxCreateContextDescUpscaleVersion ver = {}; ver.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION; ver.version = FFX_UPSCALER_VERSION; ver.header.pNext = &b.header;
        ffxCreateContextDescUpscale c = {}; c.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE; c.header.pNext = &ver.header; c.flags = FFX_UPSCALE_ENABLE_AUTO_EXPOSURE | FFX_UPSCALE_ENABLE_NON_LINEAR_COLORSPACE | (getenv("MAD2_D3D11_DEBUG") ? FFX_UPSCALE_ENABLE_DEBUG_CHECKING : 0); c.maxRenderSize = { rw, rh }; c.maxUpscaleSize = { w, h }; c.fpMessage = message;
        ffxReturnCode_t r = fcreate(&fsr, &c.header, nullptr); if (r) { SAY("upscaler: FSR did not start (%u)", r); fsr = nullptr; return false; }
        ffxQueryGetProviderVersion v = {}; v.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION; name = "FSR"; if (!fquery(&fsr, &v.header) && v.versionName) name = std::string("FSR ") + v.versionName; return true;
    }
    bool start_xess(const Mad2Upscale &u) {
        if (!intel) { if (!(intel = load("libxess.dll"))) return false; sym(intel, "xessD3D12CreateContext", xcreate); sym(intel, "xessD3D12Init", xinit); sym(intel, "xessD3D12Execute", xexecute); sym(intel, "xessDestroyContext", xdestroy); sym(intel, "xessGetVersion", xversion); sym(intel, "xessSetVelocityScale", xvelocity); } if (!xcreate || !xinit || !xexecute || !xdestroy || !xversion || !xvelocity) return false;
        int32_t r = xcreate(d12, &xess); if (r < 0) { SAY("upscaler: XeSS does not run on this card (%d)", int(r)); xess = nullptr; return false; } const float s = float(u.w) / float(u.rw); XessInit i = {}; i.out = { w, h }; i.quality = s > 2.6f ? 100 : s > 1.85f ? 101 : s > 1.6f ? 102 : s > 1.4f ? 103 : s > 1.15f ? 104 : 106; i.flags = 1 << 6 /* the colours are 0..1 */;
        r = xinit(xess, &i); if (r < 0) { SAY("upscaler: XeSS did not start (%d)", int(r)); return false; } xvelocity(xess, float(u.rw), float(u.rh)); XessVersion v = {}; xversion(&v); char n[40]; snprintf(n, sizeof n, "XeSS %d.%d.%d", v.major, v.minor, v.patch); name = n; return true;
    }
    const char *start_dlss(const Mad2Upscale &u) {
        const char *d = getenv("MAD2_UPSCALER_DIR"); char fullA[MAX_PATH] = {}; wchar_t fullW[MAX_PATH] = {};
        const std::string s = std::string(d && *d ? d : "upscalers") + "\\nvngx_dlss.dll";
        if (!GetFullPathNameA(s.c_str(), MAX_PATH, fullA, nullptr)) return "the upscalers folder path is not valid";
        if (!MultiByteToWideChar(CP_ACP, 0, fullA, -1, fullW, MAX_PATH)) return "the nvngx_dlss.dll path cannot be read";
        const DWORD attr = GetFileAttributesW(fullW);
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) return "nvngx_dlss.dll is not in the upscalers folder";
        std::wstring wfull(fullW); const size_t at = wfull.find_last_of(L"\\/"); if (at == std::wstring::npos) return "the nvngx_dlss.dll path has no folder";
        const std::wstring wdir = wfull.substr(0, at);
        NgxLuid luid = {}; if (adapter) { DXGI_ADAPTER_DESC1 ad = {}; adapter->GetDesc1(&ad); luid.low = ad.AdapterLuid.LowPart; luid.high = ad.AdapterLuid.HighPart; }
        if (const char *why = ngx_open(ngx, luid)) return why;
        if (!ngx.started) {
            wchar_t tmp[MAX_PATH] = {}; if (!GetTempPathW(MAX_PATH, tmp) || !tmp[0]) return "there is no temporary folder for NGX";
            const std::wstring data = std::wstring(tmp) + L"mad2recomp-ngx"; CreateDirectoryW(data.c_str(), nullptr);
            const wchar_t *paths[1] = { wdir.c_str() }; NgxFeatureCommonInfo info = {}; info.paths.path = paths; info.paths.length = 1;
            static const char pid[] = "6d616432-7265-636f-6d70-726f6a656374";
            const NgxResult r = ngx.init_project ? ngx.init_project(pid, NGX_ENGINE_CUSTOM, "1.0", data.c_str(), dev, NGX_VERSION_API, &info)
                                                 : ngx.init_project_with(pid, NGX_ENGINE_CUSTOM, "1.0", data.c_str(), dev, &info, NGX_VERSION_API);
            if (ngx_failed(r)) { char b[96]; snprintf(b, sizeof b, "NGX did not start (result 0x%08x)", unsigned(r)); reason = b; return reason.c_str(); }
            ngx.started = true;
        }
        if (!ngx.params) {
            NgxResult r = ngx.get_capability(&ngx.params);
            if (ngx_failed(r) || !ngx.params) {
                ngx.params = nullptr;
                if (ngx.get_parameters) { r = ngx.get_parameters(&ngx.params); if (!ngx_failed(r) && ngx.params) ngx.params_owned = false; }
            } else ngx.params_owned = true;
            if (ngx_failed(r) || !ngx.params) { char b[96]; snprintf(b, sizeof b, "NGX gave no parameters (result 0x%08x)", unsigned(r)); reason = b; return reason.c_str(); }
            int32_t available = 0, allowed = 0;
            r = ngx.params->get("SuperSampling.Available", &available);
            if (ngx_failed(r) || !available) return "this card or driver does not offer DLSS";
            r = ngx.params->get("SuperSampling.FeatureInitResult", &allowed);
            if (ngx_failed(r) || !allowed) return "DLSS is not allowed for this application";
        }
        const float ratio = float(w) / float(rw ? rw : 1);
        const int32_t quality = ratio > 2.5f ? NGX_QUALITY_ULTRA_PERF : ratio > 1.8f ? NGX_QUALITY_MAX_PERF : ratio > 1.6f ? NGX_QUALITY_BALANCED : ratio > 1.15f ? NGX_QUALITY_MAX_QUALITY : NGX_QUALITY_DLAA;
        ngx.params->set("Width", uint32_t(rw)); ngx.params->set("Height", uint32_t(rh));
        ngx.params->set("OutWidth", uint32_t(w)); ngx.params->set("OutHeight", uint32_t(h));
        ngx.params->set("PerfQualityValue", quality);
        ngx.params->set("DLSS.Feature.Create.Flags", int32_t(NGX_FLAG_LOW_RES_MV | NGX_FLAG_AUTO_EXPOSURE));
        ngx.params->set("DLSS.Enable.Output.Subrects", int32_t(0));
        static const char *const zeros[] = { "DLSS.Input.Color.Subrect.Base.X", "DLSS.Input.Color.Subrect.Base.Y", "DLSS.Input.Depth.Subrect.Base.X", "DLSS.Input.Depth.Subrect.Base.Y", "DLSS.Input.MV.Subrect.Base.X", "DLSS.Input.MV.Subrect.Base.Y", "DLSS.Input.Translucency.Subrect.Base.X", "DLSS.Input.Translucency.Subrect.Base.Y", "DLSS.Input.Bias.Current.Color.Subrect.Base.X", "DLSS.Input.Bias.Current.Color.Subrect.Base.Y", "DLSS.Output.Subrect.Base.X", "DLSS.Output.Subrect.Base.Y" };
        for (const char *n : zeros) ngx.params->set(n, uint32_t(0));
        ngx.params->set("DLSS.Indicator.Invert.X.Axis", int32_t(0)); ngx.params->set("DLSS.Indicator.Invert.Y.Axis", int32_t(0));
        ngx.params->set("TonemapperType", uint32_t(0));
        NgxResult r = ngx.create_feature(ctx, NGX_FEATURE_SUPERSAMPLING, ngx.params, &ngx.handle);
        if (ngx_failed(r) || !ngx.handle) { char b[96]; snprintf(b, sizeof b, "DLSS feature could not be created (result 0x%08x)", unsigned(r)); reason = b; ngx.handle = nullptr; return reason.c_str(); }
        name = "DLSS"; return nullptr;
    }
    bool dlss_picture(const Mad2Upscale &u) {
        if (!ngx.params || !ngx.handle) { reason = "DLSS has no feature"; return false; }
        NgxParameter *p = ngx.params;
        p->set("Color", static_cast<ID3D11Resource *>(t11[COLOR]));
        p->set("Output", static_cast<ID3D11Resource *>(t11[RESULT]));
        p->set("Depth", static_cast<ID3D11Resource *>(t11[DEPTH]));
        p->set("MotionVectors", static_cast<ID3D11Resource *>(t11[MOTION]));
        p->set("Jitter.Offset.X", float(u.jx)); p->set("Jitter.Offset.Y", float(u.jy));
        p->set("Reset", int32_t(u.reset ? 1 : 0));
        p->set("MV.Scale.X", float(rw)); p->set("MV.Scale.Y", float(rh));
        p->set("DLSS.Pre.Exposure", 1.0f); p->set("DLSS.Exposure.Scale", 1.0f);
        p->set("DLSS.Render.Subrect.Dimensions.Width", uint32_t(rw)); p->set("DLSS.Render.Subrect.Dimensions.Height", uint32_t(rh));
        p->set("FrameTimeDeltaInMsec", float(u.ms));
        p->set("Sharpness", 0.0f);
        const NgxResult r = ngx.evaluate(ctx, ngx.handle, p, nullptr);
        /* whatever it left bound for compute goes: a picture that is still written to cannot be read by the copy that follows */
        ID3D11UnorderedAccessView *nu[8] = {}; ID3D11ShaderResourceView *ns[16] = {}; ctx->CSSetUnorderedAccessViews(0, 8, nu, nullptr); ctx->CSSetShaderResources(0, 16, ns); ctx->CSSetShader(nullptr, nullptr, 0);
        if (ngx_failed(r)) { char b[96]; snprintf(b, sizeof b, "DLSS refused the picture (result 0x%08x)", unsigned(r)); reason = b; return false; }
        return true;
    }
    /* the game's picture, the way each point went, and the depth as the libraries want them */
    bool inputs(Device *d, const Mad2Upscale &u) {
        static const std::string V = "struct L { float4 p : SV_Position; float2 t : TEXCOORD0; };\nL main(uint n : SV_VertexID) { L o; o.t = float2(n & 1, n >> 1); o.p = float4(o.t * float2(2, -2) + float2(-1, 1), 0, 1); return o; }\n",
            P = "cbuffer B : register(b0) { float4x4 reproject; float4 k; };\nTexture2D color : register(t0); Texture2D depth : register(t1); Texture2D moved : register(t2);\nstruct L { float4 p : SV_Position; float2 t : TEXCOORD0; }; struct O { float4 c : SV_Target0; float2 m : SV_Target1; float z : SV_Target2; };\n"
                "O main(L i) { O o; int3 at = int3(int2(i.p.xy), 0); o.c = float4(color.Load(at).rgb, 1); float z = depth.Load(at).r; o.z = z; float4 h = mul(float4(i.t.x * 2 - 1, 1 - i.t.y * 2, z, 1), reproject); o.m = float2(h.x / h.w * 0.5 + 0.5, 0.5 - h.y / h.w * 0.5) - i.t;\n"
                "  if (k.x > 0) { float2 v = moved.Load(at).rg; if (v.x < 0.95) o.m = v; } if (k.z > 0) o.m = -o.m; if (k.y > 0) o.c = float4(saturate(o.m * 20 + 0.5), 0.5, 1); return o; }\n";
        static std::unique_ptr<Program> vs, ps; if (!vs) { vs.reset(new Program(nullptr)); ps.reset(new Program(nullptr)); } Variant *v = vs->get(Sm3Key(), &V, false), *p = ps->get(Sm3Key(), &P, true); if (!v || !p) return false; AnyTexture *c = any(static_cast<IDirect3DBaseTexture9 *>(u.color)), *z = any(static_cast<IDirect3DBaseTexture9 *>(u.depth)), *m = any(static_cast<IDirect3DBaseTexture9 *>(u.moved)); if (!c || !z) return false;
        float k[20]; static const bool back = getenv("MAD2_UPSCALER_BACKWARDS") != nullptr;      /* a test: wrong vectors have to look worse */ memcpy(k, u.reproject, 64); k[16] = m ? 1.f : 0.f; k[17] = u.view ? 1.f : 0.f; k[18] = back ? 1.f : 0.f; k[19] = 0; Device::fill(cbuf, k, sizeof k); ID3D11ShaderResourceView *none[16] = {}, *in[3] = { c->img->view(), z->img->view(), m ? m->img->view() : nullptr }; ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->PSSetShaderResources(0, 16, none); ctx->OMSetRenderTargets(3, rtv, nullptr);
        D3D11_VIEWPORT vp = { 0, 0, float(rw), float(rh), 0, 1 }; ctx->RSSetViewports(1, &vp); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); ctx->IASetInputLayout(nullptr); ctx->VSSetShader(v->vs, nullptr, 0); ctx->PSSetShader(p->ps, nullptr, 0); ctx->PSSetConstantBuffers(0, 1, &cbuf); ctx->PSSetShaderResources(0, 3, in); D3D11_RASTERIZER_DESC r = {}; r.FillMode = D3D11_FILL_SOLID; r.CullMode = D3D11_CULL_NONE; ctx->RSSetState(d->raster(r)); ctx->OMSetBlendState(nullptr, nullptr, 0xffffffff); D3D11_DEPTH_STENCIL_DESC ds = {}; ds.DepthFunc = D3D11_COMPARISON_ALWAYS; ds.FrontFace = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS }; ds.BackFace = ds.FrontFace; ctx->OMSetDepthStencilState(d->depth_state(ds), 0);
        ctx->Draw(4, 0); ctx->PSSetShaderResources(0, 16, none); ctx->OMSetRenderTargets(0, nullptr, nullptr); d->forget(); return true;
    }
    /* a test (MAD2_UPSCALER_CHECK=1 with the kind 9): is what came back from Direct3D 12 what went in? */
    static bool pixels(ID3D11Resource *from, UINT w, UINT h, std::vector<uint32_t> &out, DXGI_FORMAT &f) {
        ID3D11Texture2D *t = nullptr, *s = nullptr; if (FAILED(from->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&t)))) return false; D3D11_TEXTURE2D_DESC q; t->GetDesc(&q); t->Release(); f = q.Format; if (q.Width != w || q.Height != h || q.SampleDesc.Count != 1) return false;
        q.MipLevels = q.ArraySize = 1; q.Usage = D3D11_USAGE_STAGING; q.BindFlags = 0; q.MiscFlags = 0; q.CPUAccessFlags = D3D11_CPU_ACCESS_READ; if (FAILED(dev->CreateTexture2D(&q, nullptr, &s))) return false; ctx->CopySubresourceRegion(s, 0, 0, 0, 0, from, 0, nullptr);
        D3D11_MAPPED_SUBRESOURCE m; const bool good = SUCCEEDED(ctx->Map(s, 0, D3D11_MAP_READ, 0, &m)); if (good) { out.resize(size_t(w) * h); for (UINT y = 0; y < h; y++) memcpy(&out[size_t(y) * w], static_cast<const char *>(m.pData) + size_t(y) * m.RowPitch, size_t(w) * 4); ctx->Unmap(s, 0); } s->Release(); return good;
    }
    void check(ID3D11Resource *in, ID3D11Resource *out) {
        static unsigned n, bad, dark; std::vector<uint32_t> a, b; DXGI_FORMAT fa, fb; if (!pixels(in, w, h, a, fa) || !pixels(out, w, h, b, fb)) { if (!n++) SAY("upscaler check: cannot read the pictures"); return; }
        auto rgb = [](uint32_t v, DXGI_FORMAT f) { return f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_TYPELESS ? (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff) : v & 0xffffff; };
        size_t wrong = 0, lit = 0; for (size_t i = 0; i < a.size(); i++) { wrong += rgb(a[i], fa) != rgb(b[i], fb); lit += rgb(a[i], fa) != 0; } n++; bad += wrong != 0; dark += lit < a.size() / 4; if (n % 100 == 0 || (wrong && bad < 5)) SAY("upscaler check: %u pictures, %u with wrong pixels, %u mostly black; this one %u wrong of %u (formats %d, %d)", n, bad, dark, unsigned(wrong), unsigned(a.size()), int(fa), int(fb));
    }
    const char *run(Device *d, const Mad2Upscale &u) {
        if (u.kind > 9 || failed[u.kind]) return nullptr;
        auto no = [&](const char *what = nullptr) -> const char * { failed[u.kind] = true; world_bias = 0; if (what) SAY("upscaler: %s", what); else SAY("upscaler: not possible, the game takes its own way"); d->forget(); return nullptr; };
        if (!start()) return no(); if (rw != u.rw || rh != u.rh || w != u.w || h != u.h || kind != u.kind) {
            if (!pictures(u)) return no(); name = "copy";
            if (u.kind == 3) {
                const char *why = start_dlss(u); d->forget(); if (why) { reason = std::string("DLSS not possible: ") + why + "; the game takes its own way"; drop_all(); return no(reason.c_str()); }
            } else if (u.kind == 1 ? !start_fsr() : u.kind == 2 ? !start_xess(u) : false) { drop_all(); return no(); }
            SAY("upscaler: %s, %ux%u -> %ux%u", name.c_str(), rw, rh, w, h);
        }
        world_w = rw; world_h = rh; world_bias = kind == 9 ? 0.f : std::log2(float(rw) / float(w)); if (!inputs(d, u)) return no();
        auto *o = static_cast<Surface *>(static_cast<IDirect3DSurface9 *>(u.out)); ID3D11RenderTargetView *to = nullptr; Device::Pass pass = { { -1, 1, 1, -1 }, { 0, 0, 1, 1 }, {} };
        if (u.kind == 3) {
            if (!dlss_picture(u)) { reason = std::string("DLSS not possible: ") + reason + "; the game takes its own way"; drop_all(); return no(reason.c_str()); }
            to = o->img->target(o->s); if (!to) return no(); d->blit(to, nullptr, u.view ? srv[COLOR] : srv[RESULT], pass, u.view != 0, o->w(), o->h()); d->forget(); return name.c_str();
        }
        ctx->Flush(); c4->Signal(f11, ++value); c4->Flush(); queue->Wait(f12, value); turn = (turn + 1) % 3; wait(used[turn]); alloc[turn]->Reset(); list->Reset(alloc[turn], nullptr);
        const bool copy = u.kind == 9; D3D12_RESOURCE_BARRIER b[N] = {}; for (int i = 0; i < N; i++) { b[i].Transition.pResource = t12[i]; b[i].Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON; b[i].Transition.StateAfter = i == RESULT ? (copy ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_UNORDERED_ACCESS) : copy ? D3D12_RESOURCE_STATE_COPY_SOURCE : D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE; } list->ResourceBarrier(N, b); int code = 0;
        if (u.kind == 1) { ffxDispatchDescUpscale x = {}; x.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE; x.commandList = list; x.color = ffxApiGetResourceDX12(t12[COLOR]); x.depth = ffxApiGetResourceDX12(t12[DEPTH]); x.motionVectors = ffxApiGetResourceDX12(t12[MOTION]); x.output = ffxApiGetResourceDX12(t12[RESULT], FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
            x.jitterOffset = { u.jx, u.jy }; x.motionVectorScale = { float(rw), float(rh) }; x.renderSize = { rw, rh }; x.upscaleSize = { w, h }; x.frameTimeDelta = u.ms; x.preExposure = 1; x.reset = u.reset != 0; x.cameraNear = u.nearz; x.cameraFar = u.farz; x.cameraFovAngleVertical = u.fov; x.viewSpaceToMetersFactor = 1; x.flags = FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_SRGB; code = int(fdispatch(&fsr, &x.header)); }
        else if (u.kind == 2) { XessExecute x = {}; x.color = t12[COLOR]; x.velocity = t12[MOTION]; x.depth = t12[DEPTH]; x.output = t12[RESULT]; x.jx = u.jx; x.jy = u.jy; x.exposure_scale = 1; x.reset = u.reset; x.w = rw; x.h = rh; code = xexecute(xess, list, &x); if (code > 0) code = 0; }
        else { D3D12_TEXTURE_COPY_LOCATION to = {}, from = {}; to.pResource = t12[RESULT]; from.pResource = t12[COLOR]; D3D12_BOX box = { 0, 0, 0, std::min(rw, w), std::min(rh, h), 1 }; list->CopyTextureRegion(&to, 0, 0, 0, &from, &box); }
        for (auto &x : b) std::swap(x.Transition.StateBefore, x.Transition.StateAfter); list->ResourceBarrier(N, b); list->Close(); ID3D12CommandList *l = list; queue->ExecuteCommandLists(1, &l); queue->Signal(f12, ++value); used[turn] = value; c4->Wait(f11, value); if (code) { SAY("upscaler: %s refused the picture (%d)", name.c_str(), code); return no(); }
        to = o->img->target(o->s); if (!to) return no(); d->blit(to, nullptr, u.view ? srv[COLOR] : srv[RESULT], pass, u.view != 0, o->w(), o->h()); if (copy && getenv("MAD2_UPSCALER_CHECK")) { check(any(static_cast<IDirect3DBaseTexture9 *>(u.color))->img->res, o->img->res); d->forget(); } return name.c_str();
    }
#undef TRY
};
static Upscaler *upscaler;
EXPORT const char *mad2_upscale(void *device, const Mad2Upscale *u) { LOCK; if (!device || !u || u->size != sizeof *u) return nullptr; if (!upscaler) upscaler = new Upscaler; return upscaler->run(static_cast<Device *>(static_cast<IDirect3DDevice9 *>(device)), *u); }
