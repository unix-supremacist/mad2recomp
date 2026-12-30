/* HLSL text -> program for Direct3D 11. Windows: Microsoft's own compiler (part of Windows since 8.1); otherwise, or without it, vkd3d-shader. Kept for this run by its text. */
#pragma once
#include <vkd3d_shader.h>
#include <chrono>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include <string>
#include <vector>
typedef std::vector<unsigned char> Blob; static std::string own_folder();
static double compile_ms; static unsigned compile_n;
static bool compile_vkd3d(const std::string &t, const char *profile, Blob &out, std::string &msg) {
    static PFN_vkd3d_shader_compile go; static PFN_vkd3d_shader_free_shader_code fc; static PFN_vkd3d_shader_free_messages fm;
    if (!go) {
#ifdef MAD2_UWP
        HMODULE h = LoadPackagedLibrary(L"libvkd3d-shader-1.dll", 0);
#define SYM(T, N) reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(h, N)))
#elif defined(_WIN32)
        HMODULE h = LoadLibraryA("libvkd3d-shader-1.dll"); if (!h) h = LoadLibraryA((own_folder() + "libvkd3d-shader-1.dll").c_str());
#define SYM(T, N) reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(h, N)))
#else
        void *h = dlopen((own_folder() + "libvkd3d-shader.so.1").c_str(), RTLD_NOW); if (!h) h = dlopen("libvkd3d-shader.so.1", RTLD_NOW); if (!h) h = dlopen("lib/libvkd3d-shader.so.1", RTLD_NOW); if (!h) h = dlopen("libvkd3d-shader.so", RTLD_NOW);
#define SYM(T, N) reinterpret_cast<T>(dlsym(h, N))
#endif
        if (!h) { msg = "no vkd3d-shader library";
#ifdef MAD2_UWP
            fprintf(stderr, "mad2-d3d11: LoadPackagedLibrary(libvkd3d-shader-1.dll) failed: %lu\n", (unsigned long)GetLastError());
#endif
            return false; } fc = SYM(PFN_vkd3d_shader_free_shader_code, "vkd3d_shader_free_shader_code"); fm = SYM(PFN_vkd3d_shader_free_messages, "vkd3d_shader_free_messages"); go = SYM(PFN_vkd3d_shader_compile, "vkd3d_shader_compile");
#ifdef MAD2_UWP
        if (!go || !fc || !fm) {
            go = nullptr;
            FreeLibrary(h);
            msg = "packaged vkd3d-shader is missing required exports";
            return false;
        }
        fprintf(stderr, "mad2-d3d11: libvkd3d-shader-1.dll loaded\n");
#else
        if (!go) return false;
#endif
    }
    vkd3d_shader_hlsl_source_info h = {}; h.type = VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO; h.entry_point = "main"; h.profile = profile; vkd3d_shader_compile_info c = {}; c.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO; c.next = &h; c.source.code = t.data(); c.source.size = t.size();
    c.source_type = VKD3D_SHADER_SOURCE_HLSL; c.target_type = VKD3D_SHADER_TARGET_DXBC_TPF; c.log_level = VKD3D_SHADER_LOG_ERROR; vkd3d_shader_code o = {}; char *m = nullptr; int r = go(&c, &o, &m); if (m) { msg = m; fm(m); } if (r < 0) return false; out.assign(static_cast<const unsigned char *>(o.code), static_cast<const unsigned char *>(o.code) + o.size); fc(&o); return true;
}
static void make_folder(const char *p) {
#ifdef _WIN32
    _mkdir(p);
#else
    mkdir(p, 0755);
#endif
}
/* what was compiled before, on the disk: MAD2_D3D11_CACHE is a folder, a file is the finished program under the hash of its text */
static std::string cache_file(const std::string &key) {
#ifdef MAD2_UWP
    (void)key; return "";      /* no getenv in the UWP library; programs are kept in memory */
#else
    static std::string dir; static bool asked; if (!asked) { asked = true; if (const char *d = getenv("MAD2_D3D11_CACHE")) if (*d) { dir = std::string(d) + "/"; for (size_t i = 1; i < dir.size(); i++) if (dir[i] == '/' || dir[i] == '\\') make_folder(dir.substr(0, i).c_str()); } } if (dir.empty()) return "";
    uint64_t a = 0xcbf29ce484222325u, b = 0x9e3779b97f4a7c15u; for (unsigned char c : key) { a = (a ^ c) * 0x100000001b3u; b = (b ^ c) * 0x9fb21c651e98df25u; b ^= b >> 29; } char n[40]; snprintf(n, sizeof n, "%08x%08x%08x%08x", unsigned(a >> 32), unsigned(a), unsigned(b >> 32), unsigned(b)); return dir + n;
#endif
}
static bool cache_read(const std::string &f, Blob &out) {
    FILE *g = f.empty() ? nullptr : fopen(f.c_str(), "rb"); if (!g) return false; out.clear(); unsigned char b[8192]; size_t n; while ((n = fread(b, 1, sizeof b, g)) > 0) out.insert(out.end(), b, b + n); fclose(g); uint32_t size = 0; if (out.size() >= 32) memcpy(&size, out.data() + 24, 4); return out.size() >= 32 && !memcmp(out.data(), "DXBC", 4) && size == out.size();
}
static void cache_write(const std::string &f, const Blob &d) {
    if (f.empty()) return; const std::string t = f + ".tmp"; FILE *g = fopen(t.c_str(), "wb"); if (!g) return; const bool ok = fwrite(d.data(), 1, d.size(), g) == d.size(); if (fclose(g) != 0 || !ok) { remove(t.c_str()); return; } remove(f.c_str()); if (rename(t.c_str(), f.c_str())) remove(t.c_str());
}
static bool compile_hlsl(const std::string &t, const char *profile, Blob &out, std::string &msg) {
    static std::unordered_map<std::string, Blob> seen; std::string key = profile + t; auto f = seen.find(key); if (f != seen.end()) { out = f->second; return true; }
#ifndef MAD2_UWP
    if (const char *d = getenv("MAD2_D3D11_DUMP")) { static int n; char p[700]; snprintf(p, sizeof p, "%s/%03d-%s.hlsl", d, n++, profile); if (FILE *g = fopen(p, "w")) { fputs(t.c_str(), g); fclose(g); } }
#endif
    const std::string file = cache_file(key); if (cache_read(file, out)) { seen[key] = out; return true; }
    const auto a = std::chrono::steady_clock::now(); bool ok = false;
#if defined(_WIN32) && !defined(MAD2_UWP)
    typedef HRESULT (WINAPI *Compile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **); static Compile go; static bool tried; if (!tried) { tried = true; char sys[MAX_PATH]; GetSystemDirectoryA(sys, MAX_PATH); HMODULE h = getenv("MAD2_D3D11_VKD3D") ? nullptr : LoadLibraryA((std::string(sys) + "\\d3dcompiler_47.dll").c_str()); if (h) go = reinterpret_cast<Compile>(reinterpret_cast<void *>(GetProcAddress(h, "D3DCompile"))); }
    if (go) { ID3DBlob *c = nullptr, *e = nullptr; if (SUCCEEDED(go(t.data(), t.size(), nullptr, nullptr, nullptr, "main", profile, 0x9000 /* level 3, old names allowed */ , 0, &c, &e)) && c) { out.assign(static_cast<unsigned char *>(c->GetBufferPointer()), static_cast<unsigned char *>(c->GetBufferPointer()) + c->GetBufferSize()); ok = true; } else if (e) msg.assign(static_cast<char *>(e->GetBufferPointer()), e->GetBufferSize()); if (c) c->Release(); if (e) e->Release(); }
#endif
    if (!ok) ok = compile_vkd3d(t, profile, out, msg); compile_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); compile_n++; if (ok) { seen[key] = out; cache_write(file, out);
#ifdef MAD2_UWP
        static int logged; if (!logged) { logged = 1; fprintf(stderr, "mad2-d3d11: first shader compiled (%s, %zu bytes)\n", profile, out.size()); }
#endif
    } return ok;
}
