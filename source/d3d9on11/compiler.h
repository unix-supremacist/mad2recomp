/* HLSL text -> program for Direct3D 11. Windows: Microsoft's own compiler (part of Windows since 8.1); otherwise, or without it, vkd3d-shader. Kept for this run by its text. */
#pragma once
#include <vkd3d_shader.h>
#include <chrono>
#include <string>
#include <vector>
typedef std::vector<unsigned char> Blob; static std::string own_folder();
static double compile_ms; static unsigned compile_n;
static bool compile_vkd3d(const std::string &t, const char *profile, Blob &out, std::string &msg) {
    static PFN_vkd3d_shader_compile go; static PFN_vkd3d_shader_free_shader_code fc; static PFN_vkd3d_shader_free_messages fm;
    if (!go) {
#ifdef _WIN32
        HMODULE h = LoadLibraryA("libvkd3d-shader-1.dll"); if (!h) h = LoadLibraryA((own_folder() + "libvkd3d-shader-1.dll").c_str());
#define SYM(T, N) reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(h, N)))
#else
        void *h = dlopen((own_folder() + "libvkd3d-shader.so.1").c_str(), RTLD_NOW); if (!h) h = dlopen("libvkd3d-shader.so.1", RTLD_NOW); if (!h) h = dlopen("lib/libvkd3d-shader.so.1", RTLD_NOW); if (!h) h = dlopen("libvkd3d-shader.so", RTLD_NOW);
#define SYM(T, N) reinterpret_cast<T>(dlsym(h, N))
#endif
        if (!h) { msg = "no vkd3d-shader library"; return false; } fc = SYM(PFN_vkd3d_shader_free_shader_code, "vkd3d_shader_free_shader_code"); fm = SYM(PFN_vkd3d_shader_free_messages, "vkd3d_shader_free_messages"); go = SYM(PFN_vkd3d_shader_compile, "vkd3d_shader_compile"); if (!go) return false;
    }
    vkd3d_shader_hlsl_source_info h = {}; h.type = VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO; h.entry_point = "main"; h.profile = profile; vkd3d_shader_compile_info c = {}; c.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO; c.next = &h; c.source.code = t.data(); c.source.size = t.size();
    c.source_type = VKD3D_SHADER_SOURCE_HLSL; c.target_type = VKD3D_SHADER_TARGET_DXBC_TPF; c.log_level = VKD3D_SHADER_LOG_ERROR; vkd3d_shader_code o = {}; char *m = nullptr; int r = go(&c, &o, &m); if (m) { msg = m; fm(m); } if (r < 0) return false; out.assign(static_cast<const unsigned char *>(o.code), static_cast<const unsigned char *>(o.code) + o.size); fc(&o); return true;
}
static bool compile_hlsl(const std::string &t, const char *profile, Blob &out, std::string &msg) {
    static std::unordered_map<std::string, Blob> seen; std::string key = profile + t; auto f = seen.find(key); if (f != seen.end()) { out = f->second; return true; }
    if (const char *d = getenv("MAD2_D3D11_DUMP")) { static int n; char p[700]; snprintf(p, sizeof p, "%s/%03d-%s.hlsl", d, n++, profile); if (FILE *g = fopen(p, "w")) { fputs(t.c_str(), g); fclose(g); } }
    const auto a = std::chrono::steady_clock::now(); bool ok = false;
#ifdef _WIN32
    typedef HRESULT (WINAPI *Compile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **); static Compile go; static bool tried; if (!tried) { tried = true; char sys[MAX_PATH]; GetSystemDirectoryA(sys, MAX_PATH); HMODULE h = getenv("MAD2_D3D11_VKD3D") ? nullptr : LoadLibraryA((std::string(sys) + "\\d3dcompiler_47.dll").c_str()); if (h) go = reinterpret_cast<Compile>(reinterpret_cast<void *>(GetProcAddress(h, "D3DCompile"))); }
    if (go) { ID3DBlob *c = nullptr, *e = nullptr; if (SUCCEEDED(go(t.data(), t.size(), nullptr, nullptr, nullptr, "main", profile, 0x8800 /* level 3, old names allowed */ , 0, &c, &e)) && c) { out.assign(static_cast<unsigned char *>(c->GetBufferPointer()), static_cast<unsigned char *>(c->GetBufferPointer()) + c->GetBufferSize()); ok = true; } else if (e) msg.assign(static_cast<char *>(e->GetBufferPointer()), e->GetBufferSize()); if (c) c->Release(); if (e) e->Release(); }
#endif
    if (!ok) ok = compile_vkd3d(t, profile, out, msg); compile_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); compile_n++; if (ok) seen[key] = out; return ok;
}
