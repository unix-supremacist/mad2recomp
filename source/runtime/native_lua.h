/* native_lua.h - embedded Lua 5.4 modloader for the native32 recomp runtime.
 *
 * Loads single-file Lua mods from <cwd>/mods (or MAD2_MODS_DIR), exposes a
 * small host API (guest memory, module bases, cheat variables, gamepad/key
 * input, 2D HUD drawing, BMP textures and Nuklear menu pages), and runs them
 * from the runtime's D3D9 EndScene hook.
 *
 * See MODS.md for the scripting API and the shipped mods in mods/.
 */
#ifndef MAD2_NATIVE_LUA_H
#define MAD2_NATIVE_LUA_H

#ifndef _WIN32
#ifndef LUA_USE_LINUX
#define LUA_USE_LINUX 1
#endif
#endif
#include <ctype.h>
#include "third_party/lua/lua.h"
#include "third_party/lua/lauxlib.h"
#include "third_party/lua/lualib.h"
#include "native_lua_font.h"
#ifndef _WIN32
#include <pthread.h>
#endif

#define MAD2_D3DPT_TRIANGLELIST 4u
#define MAD2_D3DPT_TRIANGLESTRIP 5u
#define MAD2_D3DFVF_XYZRHW_DIFFUSE 0x044u
#define MAD2_D3DFVF_XYZRHW_DIFFUSE_TEX1 0x144u
#define MAD2_D3DPOOL_MANAGED 1u
#define MAD2_D3DTOP_SELECTARG1 2u
#define MAD2_D3DTEXF_NONE 0u
#ifndef MAD2_D3DTEXF_POINT
#define MAD2_D3DTEXF_POINT 1u
#endif

#define MAD2_LUA_MAX_MODS 64
#define MAD2_LUA_MAX_PAGES 64
#define MAD2_LUA_MAX_TEXTURES 128
#define MAD2_LUA_MAX_ENABLED 128
#define MAD2_LUA_MAX_EVENT_SUBS 128
#define MAD2_LUA_MAX_INPUT_OVERRIDES 64
#define MAD2_LUA_EVENT_RING 1024
#define MAD2_LUA_EVENT_NAME 32
#define MAD2_LUA_EVENT_DATA 512
#define MAD2_LUA_SCAN_MAX_RESULTS 65536
#define MAD2_LUA_EMIT_MAX_DEPTH 8

typedef struct {
    char event[MAD2_LUA_EVENT_NAME];
    int fn_ref;
    int mod_index;   /* -1 = persistent (shared library / system subscription) */
    int persistent;
    unsigned long handle;
} Mad2LuaEventSub;

typedef struct {
    u32 handle;
    int mod_index;   /* -1 = persistent (shared library) */
    int persistent;
} Mad2LuaInputOverrideReg;

typedef struct {
    unsigned seq;
    char name[MAD2_LUA_EVENT_NAME];
    char data[MAD2_LUA_EVENT_DATA];
} Mad2LuaEventRec;

typedef struct {
    char id[64];
    char name[96];
    char file[256];
    int ref_init;
    int ref_frame;
    int ref_hud, ref_unload;
    int errors;
    int enabled;
    int loaded;
} Mad2LuaMod;

typedef struct {
    char title[64];
    int fn_ref;
    int mod_index;
} Mad2LuaPage;

typedef struct {
    int used;
    u32 tex;
    int w, h;
    unsigned char *pixels; /* top-down B,G,R,A rows (D3DFMT_A8R8G8B8 byte order) */
    int dirty;             /* pixels changed since the last texture upload */
    unsigned long frame_serial; /* last libretro frame serial copied into pixels */
    long long lr_id;       /* engine id whose frame is stored in a libretro frame texture */
    char path[512];
} Mad2LuaTex;

typedef struct {
    int loaded;
    lua_State *L;
    int pending_def_ref;
    int ui_table_ref;
    int hud_table_ref;
    char mods_dir[1024];
    char data_dir[1024];
    int nmods;
    Mad2LuaMod mods[MAD2_LUA_MAX_MODS];
    int nenabled;
    char enabled_ids[MAD2_LUA_MAX_ENABLED][64];
    int npages;
    Mad2LuaPage pages[MAD2_LUA_MAX_PAGES];
    int ntex;
    Mad2LuaTex tex[MAD2_LUA_MAX_TEXTURES];
    u32 font_tex;
    int font_tex_ready;
    u32 dev;
    int dev_w, dev_h;
    struct nk_context *ui_ctx;
    int in_hud_draw;
    int hud_mode; /* 0 none, 1 untextured, 2 textured */
    u32 hud_tex;
    /* Generic event bus + guest-call helpers (see MODS.md). */
    Mad2LuaEventSub esubs[MAD2_LUA_MAX_EVENT_SUBS];
    int nesubs;
    Mad2LuaInputOverrideReg iovs[MAD2_LUA_MAX_INPUT_OVERRIDES];
    int niovs;
    unsigned long next_sub_handle;
    int current_mod_index; /* owner for on()/add_override() during callbacks/pages; -1 when none */
    char file_owner[64];   /* mod id while its top-level file is being executed */
    int emit_depth;
    u32 call_esp;
} Mad2LuaState;
static Mad2LuaState g_lua;
static const char *mad2_lua_current_mod_id(void) {
    int mi = g_lua.current_mod_index;
    if (mi >= 0 && mi < g_lua.nmods && g_lua.mods[mi].id[0]) return g_lua.mods[mi].id;
    if (g_lua.file_owner[0]) return g_lua.file_owner;
    return NULL;
}

/* Engine event history/ring: written by runtime hooks (possibly game threads),
 * read/drained on the render thread by Lua callbacks. Kept outside g_lua so
 * events that happen before mad2_lua_init() are not lost. */
static pthread_mutex_t g_lua_ev_mu = PTHREAD_MUTEX_INITIALIZER;
static Mad2LuaEventRec g_lua_ev_ring[MAD2_LUA_EVENT_RING];
static unsigned g_lua_ev_head;
static unsigned g_lua_ev_count;
static unsigned long g_lua_ev_next_seq = 1;
static unsigned long g_lua_ev_delivered_seq;

static void mad2_lua_event_push(const char *name, const char *data) {
    if (!name || !*name) return;
    pthread_mutex_lock(&g_lua_ev_mu);
    Mad2LuaEventRec *e = &g_lua_ev_ring[g_lua_ev_head];
    memset(e, 0, sizeof *e);
    e->seq = (unsigned)g_lua_ev_next_seq++;
    snprintf(e->name, sizeof e->name, "%s", name);
    if (data) snprintf(e->data, sizeof e->data, "%s", data);
    g_lua_ev_head = (g_lua_ev_head + 1u) % MAD2_LUA_EVENT_RING;
    if (g_lua_ev_count < MAD2_LUA_EVENT_RING) g_lua_ev_count++;
    pthread_mutex_unlock(&g_lua_ev_mu);
}

static void mad2_lua_logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void mad2_lua_logf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "mad2-lua: ");
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fflush(stderr);
}
static int mad2_lua_dispatch_emit(lua_State *L, const char *event, int first_arg);
static void mad2_lua_deliver_events(lua_State *L);
static void mad2_lua_clear_overrides_for_mod(int mi);

/* ---- safe guest memory access ----------------------------------------- */
static int mad2_lua_mem_ok(u32 addr, u32 len) {
    if (!addr || !len || addr + len < addr) return 0;
    if (addr >= 0x80000000u && g_heap_top >= 0x80000000u && addr + len <= g_heap_top) return 1;
    for (unsigned i = 0; i < nmodules; i++) {
        u64 b = modules[i].base, sz = modules[i].size;
        if (addr >= b && (u64)addr + len <= b + sz) return 1;
    }
    return 0;
}

/* ---- small Lua helpers ------------------------------------------------- */
static int mad2_lua_get_u32(lua_State *L, int idx, u32 *out) {
    if (lua_isnoneornil(L, idx)) return 0;
    lua_Integer v = luaL_checkinteger(L, idx);
    *out = (u32)v;
    return 1;
}
static u32 mad2_lua_color(lua_State *L, int idx, u32 def) {
    if (lua_isnoneornil(L, idx)) return def;
    return (u32)luaL_checkinteger(L, idx);
}
static struct nk_color mad2_lua_nkcolor(u32 c) {
    unsigned a = (c >> 24) & 0xFFu;
    if (!a) a = 255;
    return nk_rgba((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, a);
}

/* ---- mem API ----------------------------------------------------------- */
static int lua_mem_read_u8(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 1)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, rd8(a)); return 1;
}
static int lua_mem_read_i8(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 1)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, (s8)rd8(a)); return 1;
}
static int lua_mem_read_u16(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 2)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, rd16(a)); return 1;
}
static int lua_mem_read_i16(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 2)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, (s16)rd16(a)); return 1;
}
static int lua_mem_read_u32(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 4)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, rd32(a)); return 1;
}
static int lua_mem_read_i32(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 4)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, (s32)rd32(a)); return 1;
}
static int lua_mem_read_float(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 4)) { lua_pushnil(L); return 1; }
    union { u32 u; float f; } v; v.u = rd32(a);
    lua_pushnumber(L, (lua_Number)v.f); return 1;
}
static int lua_mem_read_double(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    if (!mad2_lua_mem_ok(a, 8)) { lua_pushnil(L); return 1; }
    u64 u = (u64)rd32(a) | ((u64)rd32(a + 4) << 32);
    union { u64 u; double d; } v; v.u = u;
    lua_pushnumber(L, (lua_Number)v.d); return 1;
}
static int lua_mem_write_double(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    double d = (double)luaL_checknumber(L, 2);
    if (!mad2_lua_mem_ok(a, 8)) { lua_pushboolean(L, 0); return 1; }
    union { u64 u; double d; } v; v.d = d;
    wr32(a, (u32)v.u); wr32(a + 4, (u32)(v.u >> 32));
    lua_pushboolean(L, 1); return 1;
}
static int lua_mem_write_u8(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer v = luaL_checkinteger(L, 2);
    if (!mad2_lua_mem_ok(a, 1)) { lua_pushboolean(L, 0); return 1; }
    xrc_mem[a] = (u8)v; lua_pushboolean(L, 1); return 1;
}
static int lua_mem_write_u16(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer v = luaL_checkinteger(L, 2);
    if (!mad2_lua_mem_ok(a, 2)) { lua_pushboolean(L, 0); return 1; }
    wr16(a, (u32)v); lua_pushboolean(L, 1); return 1;
}
static int lua_mem_write_u32(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer v = luaL_checkinteger(L, 2);
    if (!mad2_lua_mem_ok(a, 4)) { lua_pushboolean(L, 0); return 1; }
    wr32(a, (u32)v); lua_pushboolean(L, 1); return 1;
}
static int lua_mem_write_i32(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer v = luaL_checkinteger(L, 2);
    if (!mad2_lua_mem_ok(a, 4)) { lua_pushboolean(L, 0); return 1; }
    wr32(a, (u32)v); lua_pushboolean(L, 1); return 1;
}
static int lua_mem_write_float(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    float f = (float)luaL_checknumber(L, 2);
    if (!mad2_lua_mem_ok(a, 4)) { lua_pushboolean(L, 0); return 1; }
    union { u32 u; float f; } v; v.f = f; wr32(a, v.u);
    lua_pushboolean(L, 1); return 1;
}
static int lua_mem_read_bytes(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer n = luaL_optinteger(L, 2, 1);
    if (n < 0 || n > (1 << 20) || !mad2_lua_mem_ok(a, (u32)n)) { lua_pushnil(L); return 1; }
    lua_pushlstring(L, (const char *)(xrc_mem + a), (size_t)n);
    return 1;
}
static int lua_mem_write_bytes(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    size_t n = 0;
    const char *s = luaL_checklstring(L, 2, &n);
    if (n > (1u << 20) || !mad2_lua_mem_ok(a, (u32)n)) { lua_pushboolean(L, 0); return 1; }
    memcpy(xrc_mem + a, s, n);
    lua_pushboolean(L, 1); return 1;
}
static int lua_mem_valid(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer n = luaL_optinteger(L, 2, 1);
    lua_pushboolean(L, n > 0 && mad2_lua_mem_ok(a, (u32)n));
    return 1;
}
static int lua_mem_read_string(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer max = luaL_optinteger(L, 2, 256);
    if (max < 0) max = 0;
    if (max > 4096) max = 4096;
    if (!mad2_lua_mem_ok(a, 1)) { lua_pushnil(L); return 1; }
    char buf[4097];
    size_t n = 0;
    while (n < (size_t)max && mad2_lua_mem_ok(a + (u32)n, 1)) {
        char c = (char)xrc_mem[a + (u32)n];
        if (!c) break;
        buf[n++] = c;
    }
    lua_pushlstring(L, buf, n);
    return 1;
}
static void mad2_lua_utf8_put(char *out, size_t *o, size_t cap, u32 cp) {
    if (cp < 0x80u) {
        if (*o + 1 <= cap) out[(*o)++] = (char)cp;
    } else if (cp < 0x800u) {
        if (*o + 2 <= cap) { out[(*o)++] = (char)(0xC0u | (cp >> 6)); out[(*o)++] = (char)(0x80u | (cp & 0x3Fu)); }
    } else if (cp < 0x10000u) {
        if (*o + 3 <= cap) {
            out[(*o)++] = (char)(0xE0u | (cp >> 12));
            out[(*o)++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
            out[(*o)++] = (char)(0x80u | (cp & 0x3Fu));
        }
    } else {
        if (*o + 4 <= cap) {
            out[(*o)++] = (char)(0xF0u | (cp >> 18));
            out[(*o)++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
            out[(*o)++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
            out[(*o)++] = (char)(0x80u | (cp & 0x3Fu));
        }
    }
}
static int lua_mem_read_wstring(lua_State *L) {
    u32 a = (u32)luaL_checkinteger(L, 1);
    lua_Integer max = luaL_optinteger(L, 2, 256);
    if (max < 0) max = 0;
    if (max > 1024) max = 1024;
    if (!mad2_lua_mem_ok(a, 2)) { lua_pushnil(L); return 1; }
    char buf[4097];
    size_t o = 0;
    for (lua_Integer i = 0; i < max; i++) {
        u32 p = a + (u32)i * 2u;
        if (i > 0 && !mad2_lua_mem_ok(p, 2)) break;
        u16 w = rd16(p);
        if (!w) break;
        u32 cp = w;
        if (w >= 0xD800u && w <= 0xDBFFu) {
            u16 w2 = 0;
            if (i + 1 < max && mad2_lua_mem_ok(p + 2, 2)) w2 = rd16(p + 2);
            if (w2 >= 0xDC00u && w2 <= 0xDFFFu) {
                cp = 0x10000u + (((u32)(w - 0xD800u) << 10) | (u32)(w2 - 0xDC00u));
                i++;
            } else cp = 0xFFFDu;
        } else if (w >= 0xDC00u && w <= 0xDFFFu) cp = 0xFFFDu;
        mad2_lua_utf8_put(buf, &o, sizeof buf, cp);
    }
    lua_pushlstring(L, buf, o);
    return 1;
}
static int lua_mem_follow(lua_State *L) {
    lua_Integer root = luaL_checkinteger(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    if (root < 0 || root > 0xFFFFFFFFll || !mad2_lua_mem_ok((u32)root, 4)) { lua_pushinteger(L, 0); return 1; }
    u32 a = rd32((u32)root);
    lua_Integer n = (lua_Integer)luaL_len(L, 2);
    for (lua_Integer i = 1; i <= n; i++) {
        if (a < 0x10000u) { lua_pushinteger(L, 0); return 1; }
        lua_rawgeti(L, 2, i);
        lua_Integer off = lua_tointeger(L, -1);
        lua_pop(L, 1);
        u32 addr = a + (u32)off;
        if (!mad2_lua_mem_ok(addr, 4)) { lua_pushinteger(L, 0); return 1; }
        a = rd32(addr);
    }
    lua_pushinteger(L, a);
    return 1;
}
static int lua_mem_alloc(lua_State *L) {
    lua_Integer n = luaL_checkinteger(L, 1);
    if (n <= 0 || n > (16 << 20)) { lua_pushnil(L); return 1; }
    u32 p = guest_try_alloc((u32)n);
    if (!p) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, p);
    return 1;
}
static int lua_mem_heap_bounds(lua_State *L) {
    lua_pushinteger(L, 0x80000000u);
    lua_pushinteger(L, g_heap_top);
    return 2;
}
/* Largest len <= stop-a such that [a, a+len) is readable; 0 = a unreadable. */
static u32 mad2_lua_valid_run(u32 a, u32 stop) {
    if (a >= stop || !mad2_lua_mem_ok(a, 1)) return 0;
    u64 lo = a, hi = stop;
    while (lo < hi) {
        u64 mid = (lo + hi + 1) / 2;
        if (mid - a <= 0xFFFFFFFFull && mad2_lua_mem_ok(a, (u32)(mid - a))) lo = mid;
        else hi = mid - 1;
    }
    return (u32)lo;
}
static int lua_mem_scan_u32(lua_State *L) {
    u32 value = (u32)luaL_checkinteger(L, 1);
    u32 start = (u32)luaL_optinteger(L, 2, 0x80000000u);
    u32 stop = (u32)luaL_optinteger(L, 3, (lua_Integer)g_heap_top);
    int step = (int)luaL_optinteger(L, 4, 4);
    if (step < 1) step = 1;
    if (step > 64) step = 64;
    lua_newtable(L);
    if (stop <= start) return 1;
    int n = 0;
    u32 a = start;
    while (a < stop && n < MAD2_LUA_SCAN_MAX_RESULTS) {
        u32 end = mad2_lua_valid_run(a, stop);
        if (end <= a) {
            u32 next = (a + 0x1000u) & ~0xFFFu;
            if (next <= a) break;
            a = next;
            continue;
        }
        u32 rem = (u32)((a - start) % (u32)step);
        u32 x = rem ? a + ((u32)step - rem) : a;
        for (; x + 4u <= end && x >= a && n < MAD2_LUA_SCAN_MAX_RESULTS; x += (u32)step) {
            u32 v;
            memcpy(&v, xrc_mem + x, 4);
            if (v == value) {
                lua_pushinteger(L, x);
                lua_rawseti(L, -2, ++n);
            }
            if (end - x < (u32)step) break;
        }
        a = end;
    }
    return 1;
}
static int lua_mem_scan_bytes_impl(lua_State *L, int first_only) {
    size_t nlen = 0;
    const char *needle = luaL_checklstring(L, 1, &nlen);
    u32 start = (u32)luaL_optinteger(L, 2, 0x80000000u);
    u32 stop = (u32)luaL_optinteger(L, 3, (lua_Integer)g_heap_top);
    int step = (int)luaL_optinteger(L, 4, 1);
    if (step < 1) step = 1;
    if (step > 64) step = 64;
    if (nlen == 0 || nlen > 4096 || stop <= start) {
        if (first_only) { lua_pushnil(L); return 1; }
        lua_newtable(L);
        return 1;
    }
    if (!first_only) lua_newtable(L);
    int n = 0;
    u32 a = start;
    while (a < stop && n < MAD2_LUA_SCAN_MAX_RESULTS) {
        u32 end = mad2_lua_valid_run(a, stop);
        if (end <= a) {
            u32 next = (a + 0x1000u) & ~0xFFFu;
            if (next <= a) break;
            a = next;
            continue;
        }
        u32 pos = a;
        while (pos < end && n < MAD2_LUA_SCAN_MAX_RESULTS) {
            u32 chunk_end = pos + 0x400000u;
            if (chunk_end > end || chunk_end < pos) chunk_end = end;
            const u8 *base = xrc_mem + pos;
            size_t hlen = (size_t)(chunk_end - pos);
            const u8 *p = base;
            while (hlen >= nlen) {
                const u8 *hit = (const u8 *)memmem(p, hlen, needle, nlen);
                if (!hit) break;
                u32 addr = (u32)(hit - xrc_mem);
                if ((u32)((addr - start) % (u32)step) == 0) {
                    if (first_only) { lua_pushinteger(L, addr); return 1; }
                    lua_pushinteger(L, addr);
                    lua_rawseti(L, -2, ++n);
                    if (n >= MAD2_LUA_SCAN_MAX_RESULTS) break;
                }
                p = hit + 1;
                hlen = (size_t)((xrc_mem + chunk_end) - p);
            }
            if (chunk_end >= end || chunk_end <= pos) break;
            u32 back = nlen > 1 ? (u32)(nlen - 1) : 0u;
            pos = chunk_end - back;
            if (pos < a) pos = a;
        }
        a = end;
    }
    if (first_only) lua_pushnil(L);
    return 1;
}
static int lua_mem_scan_bytes(lua_State *L) { return lua_mem_scan_bytes_impl(L, 0); }
static int lua_mem_find_bytes(lua_State *L) { return lua_mem_scan_bytes_impl(L, 1); }

/* ---- input API --------------------------------------------------------- */
static int lua_input_key_down(lua_State *L) {
    int vk = (int)luaL_checkinteger(L, 1);
    if (vk <= 0 || vk > 255) { lua_pushboolean(L, 0); return 1; }
    mad2_refresh_key_snapshot();
    int sc = mad2_sc_from_vk((unsigned)vk);
    lua_pushboolean(L, sc >= 0 && mad2_keysnap_ready && mad2_keysnap[sc] != 0);
    return 1;
}
static void mad2_lua_push_gamepad(lua_State *L, u32 scratch) {
    lua_newtable(L);
    lua_pushboolean(L, 1); lua_setfield(L, -2, "connected");
    lua_pushinteger(L, rd16(scratch + 4)); lua_setfield(L, -2, "buttons");
    lua_pushinteger(L, rd8(scratch + 6)); lua_setfield(L, -2, "left_trigger");
    lua_pushinteger(L, rd8(scratch + 7)); lua_setfield(L, -2, "right_trigger");
    lua_pushinteger(L, (s16)rd16(scratch + 8)); lua_setfield(L, -2, "thumb_lx");
    lua_pushinteger(L, (s16)rd16(scratch + 10)); lua_setfield(L, -2, "thumb_ly");
    lua_pushinteger(L, (s16)rd16(scratch + 12)); lua_setfield(L, -2, "thumb_rx");
    lua_pushinteger(L, (s16)rd16(scratch + 14)); lua_setfield(L, -2, "thumb_ry");
}
static int mad2_lua_input_gamepad_impl(lua_State *L, int apply_overrides) {
    int idx = (int)luaL_optinteger(L, 1, 0);
    if (idx < 0 || idx >= 4) { lua_pushnil(L); return 1; }
    static u32 scratch;
    if (!scratch) scratch = guest_alloc(16);
    if (!scratch) { lua_pushnil(L); return 1; }
    u32 rc = apply_overrides ? mad2_xi_get_state((u32)idx, scratch) : mad2_xi_get_state_raw((u32)idx, scratch);
    if (rc != 0) { lua_pushnil(L); return 1; }
    mad2_lua_push_gamepad(L, scratch);
    return 1;
}
static int lua_input_gamepad(lua_State *L) { return mad2_lua_input_gamepad_impl(L, 0); }
static int lua_input_overridden_gamepad(lua_State *L) { return mad2_lua_input_gamepad_impl(L, 1); }

static int mad2_lua_field_bool(lua_State *L, int idx, const char *key) {
    lua_getfield(L, idx, key);
    int v = lua_toboolean(L, -1);
    lua_pop(L, 1);
    return v;
}
static int mad2_lua_field_int_opt(lua_State *L, int idx, const char *key, lua_Integer *out) {
    lua_getfield(L, idx, key);
    int has = !lua_isnil(L, -1);
    if (has) *out = luaL_checkinteger(L, -1);
    lua_pop(L, 1);
    return has;
}
static int mad2_lua_field_num_opt(lua_State *L, int idx, const char *key, double *out) {
    lua_getfield(L, idx, key);
    int has = !lua_isnil(L, -1);
    if (has) *out = (double)luaL_checknumber(L, -1);
    lua_pop(L, 1);
    return has;
}
static int mad2_lua_clamp_int(lua_Integer v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return (int)v;
}
static void mad2_lua_parse_override(lua_State *L, int idx, Mad2XiOverrideLayer *cfg, int for_update,
                                    int *persistent_out) {
    memset(cfg, 0, sizeof *cfg);
    luaL_checktype(L, idx, LUA_TTABLE);
    idx = lua_absindex(L, idx);
    lua_getfield(L, idx, "player");
    if (lua_isnil(L, -1)) {
        cfg->player = for_update ? -2 : -1;
    } else if (lua_type(L, -1) == LUA_TSTRING && !strcmp(lua_tostring(L, -1), "all")) {
        cfg->player = -1;
    } else {
        lua_Integer p = luaL_checkinteger(L, -1);
        if (p < 0 || p > 3) {
            lua_pop(L, 1);
            luaL_error(L, "input override 'player' must be 0..3 or 'all'");
            return;
        }
        cfg->player = (int)p;
    }
    lua_pop(L, 1);
    if (persistent_out) *persistent_out = mad2_lua_field_bool(L, idx, "persistent");
    lua_Integer iv = 0;
    double dv = 0;
    if (mad2_lua_field_int_opt(L, idx, "force_hold_buttons", &iv)) cfg->force_hold_buttons = (u16)((u32)iv & 0xFFFFu);
    if (mad2_lua_field_int_opt(L, idx, "force_block_buttons", &iv)) cfg->force_block_buttons = (u16)((u32)iv & 0xFFFFu);
    if (mad2_lua_field_int_opt(L, idx, "invert_buttons", &iv)) cfg->invert_buttons = (u16)((u32)iv & 0xFFFFu);
    if (mad2_lua_field_int_opt(L, idx, "lag_ms", &iv)) cfg->lag_ms = mad2_lua_clamp_int(iv, 0, 2000);
    lua_getfield(L, idx, "map_buttons");          /* { [from] = to, ... }, both button masks of one bit */
    if (lua_istable(L, -1)) for (int i = 0; i < 16; i++) { lua_rawgeti(L, -1, (lua_Integer)1 << i); u32 to = (u32)lua_tointeger(L, -1) & 0xFFFFu; lua_pop(L, 1); for (int k = 0; k < 16; k++) if (to == 1u << k) cfg->map[i] = (u8)(k + 1); }
    lua_pop(L, 1);
    lua_getfield(L, idx, "remap");                /* { NAME = "NAME", ... }: input.controls, or "NONE" */
    if (lua_istable(L, -1)) for (int i = 0; i < MAD2_XI_CTL; i++) {
        lua_getfield(L, -1, mad2_xi_ctl[i]); const char *to = lua_tostring(L, -1);
        if (to) { if (!strcmp(to, "NONE")) cfg->remap[i] = 255; for (int k = 0; k < MAD2_XI_CTL; k++) if (!strcmp(to, mad2_xi_ctl[k])) cfg->remap[i] = (u8)(k + 1); if (cfg->remap[i]) cfg->has_remap = 1; } lua_pop(L, 1);
    }
    lua_pop(L, 1);
    cfg->snap = mad2_lua_field_bool(L, idx, "snap_sticks");
    lua_getfield(L, idx, "keyboard"); cfg->pads_only = lua_isboolean(L, -1) && !lua_toboolean(L, -1); lua_pop(L, 1);
    cfg->swap_ab = mad2_lua_field_bool(L, idx, "swap_ab");
    cfg->swap_xy = mad2_lua_field_bool(L, idx, "swap_xy");
    cfg->swap_sticks = mad2_lua_field_bool(L, idx, "swap_sticks");
    cfg->invert_lx = mad2_lua_field_bool(L, idx, "invert_lx");
    cfg->invert_ly = mad2_lua_field_bool(L, idx, "invert_ly");
    cfg->invert_rx = mad2_lua_field_bool(L, idx, "invert_rx");
    cfg->invert_ry = mad2_lua_field_bool(L, idx, "invert_ry");
    if (mad2_lua_field_num_opt(L, idx, "scale_l", &dv)) {
        if (dv < 0.0) dv = 0.0;
        if (dv > 1.0) dv = 1.0;
        cfg->enable_scale_l = 1;
        cfg->scale_l = (float)dv;
    }
    if (mad2_lua_field_num_opt(L, idx, "scale_r", &dv)) {
        if (dv < 0.0) dv = 0.0;
        if (dv > 1.0) dv = 1.0;
        cfg->enable_scale_r = 1;
        cfg->scale_r = (float)dv;
    }
    if (mad2_lua_field_int_opt(L, idx, "bias_lx", &iv)) cfg->bias_lx = mad2_lua_clamp_int(iv, -32768, 32767);
    if (mad2_lua_field_int_opt(L, idx, "bias_ly", &iv)) cfg->bias_ly = mad2_lua_clamp_int(iv, -32768, 32767);
    if (mad2_lua_field_int_opt(L, idx, "bias_rx", &iv)) cfg->bias_rx = mad2_lua_clamp_int(iv, -32768, 32767);
    if (mad2_lua_field_int_opt(L, idx, "bias_ry", &iv)) cfg->bias_ry = mad2_lua_clamp_int(iv, -32768, 32767);
    if (mad2_lua_field_int_opt(L, idx, "block_stick_directions", &iv)) cfg->block_stick_directions = (u16)((u32)iv & 0xFFu);
    if (mad2_lua_field_int_opt(L, idx, "force_lx", &iv)) { cfg->enable_force_lx = 1; cfg->force_lx = (s16)mad2_lua_clamp_int(iv, -32768, 32767); }
    if (mad2_lua_field_int_opt(L, idx, "force_ly", &iv)) { cfg->enable_force_ly = 1; cfg->force_ly = (s16)mad2_lua_clamp_int(iv, -32768, 32767); }
    if (mad2_lua_field_int_opt(L, idx, "force_rx", &iv)) { cfg->enable_force_rx = 1; cfg->force_rx = (s16)mad2_lua_clamp_int(iv, -32768, 32767); }
    if (mad2_lua_field_int_opt(L, idx, "force_ry", &iv)) { cfg->enable_force_ry = 1; cfg->force_ry = (s16)mad2_lua_clamp_int(iv, -32768, 32767); }
}
static int lua_input_add_override(lua_State *L) {
    Mad2XiOverrideLayer cfg;
    int persistent = 0;
    mad2_lua_parse_override(L, 1, &cfg, 0, &persistent);
    if (g_lua.niovs >= MAD2_LUA_MAX_INPUT_OVERRIDES) { lua_pushnil(L); return 1; }
    int owner = (persistent || g_lua.current_mod_index < 0) ? -1 : g_lua.current_mod_index;
    u32 h = mad2_xi_add_override(cfg.player, &cfg);
    if (!h) { lua_pushnil(L); return 1; }
    Mad2LuaInputOverrideReg *r = &g_lua.iovs[g_lua.niovs++];
    r->handle = h;
    r->mod_index = owner;
    r->persistent = persistent || owner < 0;
    lua_pushinteger(L, h);
    return 1;
}
static int lua_input_update_override(lua_State *L) {
    u32 h = (u32)luaL_checkinteger(L, 1);
    Mad2XiOverrideLayer cfg;
    int dummy = 0;
    mad2_lua_parse_override(L, 2, &cfg, 1, &dummy);
    lua_pushboolean(L, mad2_xi_update_override(h, &cfg));
    return 1;
}
static int lua_input_remove_override(lua_State *L) {
    u32 h = (u32)luaL_checkinteger(L, 1);
    int ok = mad2_xi_remove_override(h);
    int w = 0;
    for (int i = 0; i < g_lua.niovs; i++) {
        if (g_lua.iovs[i].handle == h) continue;
        if (w != i) g_lua.iovs[w] = g_lua.iovs[i];
        w++;
    }
    g_lua.niovs = w;
    lua_pushboolean(L, ok);
    return 1;
}

/* ---- cheat variable API ------------------------------------------------ */
static int mad2_lua_cv_index(const char *name) {
    for (int i = 0; i < CV_N; i++) if (!strcmp(name, mad2_cv[i].name)) return i;
    return -1;
}
static int mad2_lua_cv_valid(int i, u32 *val_out) {
    if (i < 0 || i >= CV_N) return 0;
    u32 o = mad2_cv[i].obj;
    if (!o || !mad2_lua_mem_ok(o + 8, 4) || rd32(o + 8) != mad2_cv[i].strp) return 0;
    if (!mad2_lua_mem_ok(o + 0x24, 4)) return 0;
    u32 v = rd32(o + 0x24);
    if (v > 2u) return 0;
    if (val_out) *val_out = v;
    return 1;
}
static int lua_cheatvars_names(lua_State *L) {
    lua_createtable(L, CV_MAP, 0);
    for (int i = 0; i < CV_MAP; i++) {      /* (the places of the map behind them are no cheats) */
        lua_pushstring(L, mad2_cv[i].name);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}
static int lua_cheatvars_get(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    int i = mad2_lua_cv_index(name);
    u32 v = 0;
    if (mad2_lua_cv_valid(i, &v)) lua_pushinteger(L, v);
    else lua_pushnil(L);
    return 1;
}
static int lua_cheatvars_found(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    lua_pushboolean(L, mad2_lua_cv_valid(mad2_lua_cv_index(name), NULL));
    return 1;
}
static int lua_cheatvars_set(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    lua_Integer val = luaL_checkinteger(L, 2);
    if (val < 0) val = 0;
    if (val > 2) val = 2;
    int n = mad2_cv_write_all(name, 2, (u32)val);
    lua_pushinteger(L, n);
    return 1;
}
static int lua_cheatvars_count(lua_State *L) { lua_pushinteger(L, CV_MAP); return 1; }

/* ---- misc modloader API ------------------------------------------------ */
static int lua_ml_log(lua_State *L) {
    int n = lua_gettop(L);
    fprintf(stderr, "mad2-lua: ");
    for (int i = 1; i <= n; i++) {
        if (i > 1) fputc(' ', stderr);
        size_t len = 0;
        const char *s = luaL_tolstring(L, i, &len);
        if (s) fwrite(s, 1, len, stderr);
        lua_pop(L, 1);
    }
    fputc('\n', stderr);
    fflush(stderr);
    return 0;
}
static int lua_ml_mods_dir(lua_State *L) { lua_pushstring(L, g_lua.mods_dir); return 1; }
static int lua_ml_data_path(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    char path[1500];
    snprintf(path, sizeof path, "%s/%s", g_lua.data_dir, name);
    lua_pushstring(L, path);
    return 1;
}
/* ---- modloader.read_pack(pack, file), modloader.pack_ids(pack): the game's own archives (.bld, .arc), as the game itself would open them. The last one used stays
 * open; read_pack() without arguments closes it. For the shuffler: texts and voices of the other languages. */
typedef struct { char name[64]; FILE *f; Mad2Pk *pk; u32 h[12]; u8 *tab; u32 ntab; char *nam; } Mad2LuaPack;
static Mad2LuaPack mad2_lpk;
static int mad2_lpk_at(u32 off, void *dst, u32 n) {
    Mad2LuaPack *p = &mad2_lpk;
    if (p->pk) { if (off > p->pk->size || n > p->pk->size - off) return 0; p->pk->pos = off; return mad2_pk_read(p->pk, dst, n) == n; }
    return !fseek(p->f, (long)off, SEEK_SET) && fread(dst, 1, n, p->f) == n;
}
static void mad2_lpk_close(void) {
    Mad2LuaPack *p = &mad2_lpk; if (p->pk) mad2_pk_close(p->pk);
    if (p->f) fclose(p->f);
    free(p->tab); free(p->nam); memset(p, 0, sizeof *p);
}
static int mad2_lpk_open(const char *name) {
    Mad2LuaPack *p = &mad2_lpk; const char *ov = getenv("MAD2_OVERRIDE_DIR"), *gd = getenv("MAD2_GAME_DIR"); char full[1200];
    if (p->f && !strcmp(p->name, name)) return 1;
    mad2_lpk_close();
    if (!*name || strlen(name) >= sizeof p->name || strpbrk(name, "/\\:")) return 0;
    if (ov && *ov) { snprintf(full, sizeof full, "%s/Content/Streams/win/%s", ov, name); p->f = fopen_ci(full, "rb"); }
    if (!p->f && gd && *gd) { snprintf(full, sizeof full, "%s/Content/Streams/win/%s", gd, name); p->f = fopen_ci(full, "rb"); }
    if (!p->f && gd && *gd) { snprintf(full, sizeof full, "%s/Content/Streams/win/%s.pieces", gd, name); p->f = fopen_ci(full, "rb"); if (p->f && !(p->pk = mad2_pk_open(p->f, full))) { mad2_lpk_close(); return 0; } }
    if (!p->f) return 0;
    const u32 *h = p->h;      /* 2 table size, 3 files, 6 + 7 names, 8..10 rows of the three chunk tables */
    if (!mad2_lpk_at(0, p->h, 48) || h[0] != 0x1a414749u || h[1] != 2 || !h[3] || h[3] > 65536 || h[8] > 1u << 20 || h[9] > 1u << 20 || h[10] > 1u << 20 || h[7] > 1u << 24) { mad2_lpk_close(); return 0; }
    p->ntab = h[3] * 16 + h[8] * 4 + h[9] * 2 + h[10];
    if (!(p->tab = malloc(p->ntab + 8)) || !mad2_lpk_at(48, p->tab, p->ntab)) { mad2_lpk_close(); return 0; }
    if (h[6] && h[7]) { p->nam = malloc(h[7] + 1); if (!p->nam || !mad2_lpk_at(h[6], p->nam, h[7])) { free(p->nam); p->nam = NULL; } else p->nam[h[7]] = 0; }
    snprintf(p->name, sizeof p->name, "%s", name); return 1;
}
static u8 *mad2_lpk_file(const char *file, u32 *size) {      /* malloc'ed */
    Mad2LuaPack *p = &mad2_lpk; u32 n = p->h[3], i, d[3], o; size_t fl = strlen(file); if (!p->nam || !fl) return NULL;
    for (i = 0; i < n; i++) {
        if (4 * i + 4 > p->h[7]) return NULL;
        memcpy(&o, p->nam + 4 * i, 4); if (o >= p->h[7]) continue;
        const char *q = p->nam + o; size_t l = strlen(q);
        if (l >= fl && !strcasecmp(q + l - fl, file) && (l == fl || q[l - fl - 1] == '/' || q[l - fl - 1] == '\\')) break;
    }
    if (i == n) return NULL;
    memcpy(d, p->tab + 4 * n + 12 * i, 12);      /* place, size, first row */
    if (!d[1] || d[1] > 1u << 26) return NULL;
    u8 *out = malloc(d[1]), *in = malloc(65536 + 64); int ok = out && in;
    if (ok && d[2] == 0xffffffffu) ok = mad2_lpk_at(d[0], out, d[1]);
    else if (ok) {
        u32 sec = (d[1] + 2047) / 2048, t = sec < 0x80 ? 2 : sec < 0x8000 ? 1 : 0, chunks = (d[1] + 32767) / 32768;
        const u8 *row = p->tab + 16 * n + (t > 0 ? 4 * p->h[8] : 0) + (t > 1 ? 2 * p->h[9] : 0);
        if (chunks > p->h[8 + t] || d[2] > p->h[8 + t] - chunks) ok = 0;
        for (u32 c = 0; ok && c < chunks; c++) {
            u32 r = d[2] + c, v, z, want = c + 1 < chunks ? 32768 : d[1] - 32768 * c; u16 w;
            if (t == 2) { v = row[r] & 0x7f; z = row[r] >> 7; } else if (t == 1) { memcpy(&w, row + 2 * r, 2); v = w & 0x7fff; z = w >> 15; } else { memcpy(&v, row + 4 * r, 4); z = v >> 31; v &= 0x7fffffff; }
            if (!z) { ok = mad2_lpk_at(d[0] + v * 2048, out + 32768 * c, want); continue; }
            u8 q[2]; ok = mad2_lpk_at(d[0] + v * 2048, q, 2); u32 pn = q[0] << 8 | q[1];
            ok = ok && pn > 6 && mad2_lpk_at(d[0] + v * 2048 + 2, in, pn);
            if (ok) { memset(in + pn, 0, 32); ok = mad2_pk_inflate(in + 2, pn - 2, out + 32768 * c, want); }
        }
    }
    free(in); if (!ok) { free(out); return NULL; }
    *size = d[1]; return out;
}
static int lua_ml_read_pack(lua_State *L) {
    u32 n = 0; u8 *b;
    if (lua_isnoneornil(L, 1)) { mad2_lpk_close(); return 0; }
    const char *pack = luaL_checkstring(L, 1), *file = luaL_checkstring(L, 2);
    if (!mad2_lpk_open(pack) || !(b = mad2_lpk_file(file, &n))) { lua_pushnil(L); return 1; }
    lua_pushlstring(L, (const char *)b, n); free(b); return 1;
}
static int lua_ml_pack_ids(lua_State *L) {
    if (!mad2_lpk_open(luaL_checkstring(L, 1))) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, (int)mad2_lpk.h[3]);
    for (u32 i = 0; i < mad2_lpk.h[3]; i++) { u32 v; memcpy(&v, mad2_lpk.tab + 4 * i, 4); lua_pushboolean(L, 1); lua_rawseti(L, -2, (lua_Integer)v); }
    return 1;
}
static int lua_ml_module_base(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    Module *m = module_by_name(name);
    if (!m) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, (lua_Integer)m->base);
    return 1;
}
static int lua_ml_modules(lua_State *L) {
    lua_createtable(L, (int)nmodules, 0);
    for (unsigned i = 0; i < nmodules; i++) {
        lua_newtable(L);
        lua_pushstring(L, modules[i].name); lua_setfield(L, -2, "name");
        lua_pushinteger(L, (lua_Integer)modules[i].base); lua_setfield(L, -2, "base");
        lua_pushinteger(L, (lua_Integer)modules[i].size); lua_setfield(L, -2, "size");
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    return 1;
}
static int lua_ml_time_ms(lua_State *L) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    lua_pushinteger(L, (lua_Integer)((long long)ts.tv_sec * 1000ll + ts.tv_nsec / 1000000ll));
    return 1;
}
static int lua_ml_save_dir(lua_State *L) {
    char sd[1024];
    mad2_save_dir(sd, sizeof sd);
    lua_pushstring(L, sd);
    return 1;
}
static u32 mad2_lua_crc32(const u8 *data, size_t len) {
    static u32 table[256];
    static int ready = 0;
    if (!ready) {
        for (u32 i = 0; i < 256; i++) {
            u32 c = i;
            for (int k = 0; k < 8; k++) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        ready = 1;
    }
    u32 crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}
static int lua_ml_crc32(lua_State *L) {
    size_t n = 0;
    const char *s = luaL_checklstring(L, 1, &n);
    lua_pushinteger(L, (lua_Integer)mad2_lua_crc32((const u8 *)s, n));
    return 1;
}
static int lua_ml_module_export(lua_State *L) {
    const char *mod = luaL_checkstring(L, 1);
    const char *name = luaL_checkstring(L, 2);
    Module *m = module_by_name(mod);
    if (!m) { lua_pushnil(L); return 1; }
    Export *e = find_export(m, name, 0);
    if (!e || e->forwarded) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, e->addr);
    return 1;
}
static u32 mad2_lua_get_call_esp(void) {
    if (!g_lua.call_esp) {
        u32 stack = guest_try_alloc(0x10000);
        if (stack) g_lua.call_esp = stack + 0xF000u;
    }
    return g_lua.call_esp;
}
static int lua_ml_call(lua_State *L) {
    u32 addr = (u32)luaL_checkinteger(L, 1);
    if (!module_for(addr) || !translation_of(addr)) { lua_pushnil(L); return 1; }
    u32 esp = mad2_lua_get_call_esp();
    if (!esp) { lua_pushnil(L); return 1; }
    u32 a0 = (u32)luaL_optinteger(L, 2, 0), a1 = (u32)luaL_optinteger(L, 3, 0);
    u32 a2 = (u32)luaL_optinteger(L, 4, 0), a3 = (u32)luaL_optinteger(L, 5, 0);
    lua_pushinteger(L, (lua_Integer)call_guest(addr, a0, a1, a2, a3, esp));
    return 1;
}
static int lua_ml_call_this(lua_State *L) {
    u32 ecx = (u32)luaL_checkinteger(L, 1);
    u32 addr = (u32)luaL_checkinteger(L, 2);
    if (!module_for(addr) || !translation_of(addr)) { lua_pushnil(L); return 1; }
    u32 esp = mad2_lua_get_call_esp();
    if (!esp) { lua_pushnil(L); return 1; }
    u32 a0 = (u32)luaL_optinteger(L, 3, 0), a1 = (u32)luaL_optinteger(L, 4, 0);
    u32 a2 = (u32)luaL_optinteger(L, 5, 0), a3 = (u32)luaL_optinteger(L, 6, 0);
    lua_pushinteger(L, (lua_Integer)call_guest_ecx(addr, ecx, a0, a1, a2, a3, esp));
    return 1;
}
/* characters: play as any object of the level (native_charswitch.h). The work is done between two ticks; a call here only asks for it. */
static int lua_ch_list(lua_State *L) {
    mad2_ch.used = 1; u32 now = mad2_ch.ready ? ch_player() : 0; lua_createtable(L, mad2_ch.n, 0);
    for (int i = 0; i < mad2_ch.n; i++) { struct ch_one *c = &mad2_ch.c[i]; static const char *const K[] = { "player", "had", "other" }; if (!t60_ok(c->a, 0x170)) continue;
        lua_createtable(L, 0, 9); lua_pushinteger(L, c->a); lua_setfield(L, -2, "actor"); lua_pushstring(L, c->name); lua_setfield(L, -2, "name"); lua_pushstring(L, c->script); lua_setfield(L, -2, "script"); lua_pushstring(L, K[c->kind]); lua_setfield(L, -2, "kind");
        lua_pushboolean(L, c->a == now); lua_setfield(L, -2, "playing"); lua_pushboolean(L, c->failed); lua_setfield(L, -2, "failed"); lua_pushinteger(L, ch_state(c->a)); lua_setfield(L, -2, "state");
        for (int k = 0; k < 3; k++) { char n[2] = { (char)('x' + k), 0 }; lua_pushnumber(L, GF(c->a + CH_WORLD + 0x30 + 4 * k)); lua_setfield(L, -2, n); }
        lua_rawseti(L, -2, lua_rawlen(L, -2) + 1); }
    return 1;
}
static int lua_ch_ask(int r) { mad2_ch.used = 1; if (mad2_ch.req) return 0; mad2_ch.req = r; return 1; }
static int lua_ch_switch(lua_State *L) {      /* an actor of the list, or a name */
    u32 a = 0; if (lua_isinteger(L, 1)) a = (u32)lua_tointeger(L, 1); else { const char *n = luaL_checkstring(L, 1); for (int i = 0; i < mad2_ch.n && !a; i++) if (!strcasecmp(mad2_ch.c[i].name, n)) a = mad2_ch.c[i].a; }
    if (!ch_known(a)) { mad2_ch.used = 1; lua_pushboolean(L, 0); return 1; } if (!mad2_ch.req) mad2_ch.req_a = a; lua_pushboolean(L, lua_ch_ask(CHR_ACTOR)); return 1;
}
static int lua_ch_next(lua_State *L) { lua_pushboolean(L, lua_ch_ask(luaL_optinteger(L, 1, 1) < 0 ? CHR_PREV : CHR_NEXT)); return 1; }
static int lua_ch_respawn(lua_State *L) { lua_pushboolean(L, lua_ch_ask(CHR_RESPAWN)); return 1; }
static int lua_ch_remove(lua_State *L) { lua_pushboolean(L, lua_ch_ask(CHR_REMOVE)); return 1; }
static int lua_ch_status(lua_State *L) { lua_pushstring(L, mad2_ch.msg); lua_pushboolean(L, ch_p.t != 0 || mad2_ch.req); return 2; }
static int lua_ch_options(lua_State *L) {      /* { all = , keep_place = , camera = , frames = } */
    luaL_checktype(L, 1, LUA_TTABLE); mad2_ch.used = 1; static const char *const N[] = { "all", "keep_place", "camera" }; int *v[] = { &mad2_ch.all, &mad2_ch.keep, &mad2_ch.camera };
    for (int i = 0; i < 3; i++) { if (lua_getfield(L, 1, N[i]) != LUA_TNIL) *v[i] = lua_toboolean(L, -1); lua_pop(L, 1); }
    if (lua_getfield(L, 1, "frames") == LUA_TNUMBER) { int f = (int)lua_tointeger(L, -1); mad2_ch.frames = f < 20 ? 20 : f > 1200 ? 1200 : f; } lua_pop(L, 1); return 0;
}
/* characters.players{ on =, players =, leash =, pads =, call = }: more players (native_twoplayers.h); gives the last message and how many play */
static int lua_ch_players(lua_State *L) {
    if (lua_istable(L, 1)) {
        lua_getfield(L, 1, "players"); if (lua_isnumber(L, -1)) { int n = (int)lua_tointeger(L, -1); mad2_tp.players = n < 2 ? 2 : n > 4 ? 4 : n; } lua_pop(L, 1);
        lua_getfield(L, 1, "leash"); if (lua_isnumber(L, -1)) mad2_tp.leash = (float)lua_tonumber(L, -1); lua_pop(L, 1); lua_getfield(L, 1, "pads"); if (lua_isnumber(L, -1)) mad2_tp_pads = (int)lua_tointeger(L, -1); lua_pop(L, 1);
        lua_getfield(L, 1, "call"); if (lua_toboolean(L, -1)) mad2_tp.call = 1; lua_pop(L, 1); lua_getfield(L, 1, "on"); if (!lua_isnil(L, -1)) mad2_tp.on = lua_toboolean(L, -1); lua_pop(L, 1);
    }
    int n = 1; for (int k = 0; k < TP_MAX; k++) n += mad2_tp.one[k].done; lua_pushstring(L, mad2_tp.msg); lua_pushinteger(L, n); return 2;
}
static const luaL_Reg mad2_lua_characters[] = { { "players", lua_ch_players }, { "list", lua_ch_list }, { "switch", lua_ch_switch }, { "next", lua_ch_next }, { "respawn", lua_ch_respawn }, { "remove", lua_ch_remove }, { "status", lua_ch_status }, { "options", lua_ch_options }, { NULL, NULL } };
static int lua_ml_on(lua_State *L) {
    const char *event = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    int persistent = lua_toboolean(L, 3) ? 1 : 0;
    if (!event[0] || strlen(event) >= MAD2_LUA_EVENT_NAME) { lua_pushnil(L); return 1; }
    if (g_lua.nesubs >= MAD2_LUA_MAX_EVENT_SUBS) {
        mad2_lua_logf("event subscription limit reached (%d)\n", MAD2_LUA_MAX_EVENT_SUBS);
        lua_pushnil(L); return 1;
    }
    int owner = (persistent || g_lua.current_mod_index < 0) ? -1 : g_lua.current_mod_index;
    lua_pushvalue(L, 2);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    Mad2LuaEventSub *s = &g_lua.esubs[g_lua.nesubs++];
    memset(s, 0, sizeof *s);
    snprintf(s->event, sizeof s->event, "%s", event);
    s->fn_ref = ref;
    s->mod_index = owner;
    s->persistent = persistent || owner < 0;
    s->handle = ++g_lua.next_sub_handle;
    lua_pushinteger(L, (lua_Integer)s->handle);
    return 1;
}
static int lua_ml_off(lua_State *L) {
    unsigned long handle = (unsigned long)luaL_checkinteger(L, 1);
    for (int i = 0; i < g_lua.nesubs; i++) {
        if (g_lua.esubs[i].handle == handle) {
            if (g_lua.L && g_lua.esubs[i].fn_ref != LUA_NOREF) luaL_unref(g_lua.L, LUA_REGISTRYINDEX, g_lua.esubs[i].fn_ref);
            for (int j = i; j + 1 < g_lua.nesubs; j++) g_lua.esubs[j] = g_lua.esubs[j + 1];
            g_lua.nesubs--;
            lua_pushboolean(L, 1);
            return 1;
        }
    }
    lua_pushboolean(L, 0);
    return 1;
}
static int lua_ml_events(lua_State *L) {
    const char *filter = lua_isnoneornil(L, 1) ? NULL : luaL_checkstring(L, 1);
    pthread_mutex_lock(&g_lua_ev_mu);
    unsigned count = g_lua_ev_count;
    Mad2LuaEventRec *copy = count ? (Mad2LuaEventRec *)malloc(count * sizeof *copy) : NULL;
    if (copy) {
        unsigned oldest = (g_lua_ev_head + MAD2_LUA_EVENT_RING - count) % MAD2_LUA_EVENT_RING;
        for (unsigned i = 0; i < count; i++) copy[i] = g_lua_ev_ring[(oldest + i) % MAD2_LUA_EVENT_RING];
    }
    pthread_mutex_unlock(&g_lua_ev_mu);
    lua_newtable(L);
    if (copy) {
        int n = 0;
        for (unsigned i = 0; i < count; i++) {
            if (filter && strcmp(copy[i].name, filter)) continue;
            lua_newtable(L);
            lua_pushinteger(L, (lua_Integer)copy[i].seq); lua_setfield(L, -2, "seq");
            lua_pushstring(L, copy[i].name); lua_setfield(L, -2, "name");
            lua_pushstring(L, copy[i].data); lua_setfield(L, -2, "data");
            lua_rawseti(L, -2, ++n);
        }
        free(copy);
    }
    return 1;
}
static int lua_ml_emit(lua_State *L) {
    const char *event = luaL_checkstring(L, 1);
    lua_pushinteger(L, (lua_Integer)mad2_lua_dispatch_emit(L, event, 2));
    return 1;
}

/* ---- HUD draw layer ---------------------------------------------------- */
typedef struct { float x, y, z, rhw; u32 color; } Mad2LuaColorVertex;
typedef struct { float x, y, z, rhw; u32 color; float u, v; } Mad2LuaTexVertex;

typedef struct {
    u32 rs[16];
    u32 tss0[7];
    u32 ss0[5];
    u32 fvf, vs, ps, vdecl, tex0;
    Mad2D3DViewport9 vp;
} Mad2LuaHudState;

static const u32 mad2_lua_rs_ids[16] = {
    MAD2_D3DRS_ZENABLE, MAD2_D3DRS_ZWRITEENABLE, MAD2_D3DRS_ALPHATESTENABLE,
    MAD2_D3DRS_SRCBLEND, MAD2_D3DRS_DESTBLEND, MAD2_D3DRS_CULLMODE,
    MAD2_D3DRS_ALPHABLENDENABLE, MAD2_D3DRS_FOGENABLE, MAD2_D3DRS_STENCILENABLE,
    MAD2_D3DRS_LIGHTING, MAD2_D3DRS_COLORWRITEENABLE, MAD2_D3DRS_BLENDOP,
    MAD2_D3DRS_SCISSORTESTENABLE, MAD2_D3DRS_SRGBWRITEENABLE,
    MAD2_D3DRS_SEPARATEALPHABLENDENABLE, MAD2_D3DRS_BLENDOPALPHA,
};
static const u32 mad2_lua_tss0_ids[7] = {
    MAD2_D3DTSS_COLOROP, MAD2_D3DTSS_COLORARG1, MAD2_D3DTSS_COLORARG2,
    MAD2_D3DTSS_ALPHAOP, MAD2_D3DTSS_ALPHAARG1, MAD2_D3DTSS_ALPHAARG2,
    MAD2_D3DTSS_TEXCOORDINDEX,
};
static const u32 mad2_lua_ss0_ids[5] = {
    MAD2_D3DSAMP_ADDRESSU, MAD2_D3DSAMP_ADDRESSV,
    MAD2_D3DSAMP_MAGFILTER, MAD2_D3DSAMP_MINFILTER, MAD2_D3DSAMP_MIPFILTER,
};

static void mad2_lua_hud_set_tss(u32 dev, u32 type, u32 val) { mad2_menu_set_tss(dev, 0, type, val); }
static void mad2_lua_hud_use_untextured(u32 dev) {
    if (g_lua.hud_mode == 1) return;
    { u32 a[3] = { dev, 0u, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetTexture, a, 3); }
    mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_COLOROP, MAD2_D3DTOP_SELECTARG1);
    mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_COLORARG1, MAD2_D3DTA_DIFFUSE);
    mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_COLORARG2, MAD2_D3DTA_DIFFUSE);
    mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_ALPHAOP, MAD2_D3DTOP_SELECTARG1);
    mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_ALPHAARG1, MAD2_D3DTA_DIFFUSE);
    mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_ALPHAARG2, MAD2_D3DTA_DIFFUSE);
    { u32 a[2] = { dev, MAD2_D3DFVF_XYZRHW_DIFFUSE }; mad2_menu_dx_invoke(dev, g_dxslot.SetFVF, a, 2); }
    g_lua.hud_mode = 1;
    g_lua.hud_tex = 0;
}
static void mad2_lua_hud_use_textured(u32 dev, u32 tex) {
    if (g_lua.hud_mode != 2) {
        mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_COLOROP, MAD2_D3DTOP_MODULATE);
        mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_COLORARG1, MAD2_D3DTA_TEXTURE);
        mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_COLORARG2, MAD2_D3DTA_DIFFUSE);
        mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_ALPHAOP, MAD2_D3DTOP_MODULATE);
        mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_ALPHAARG1, MAD2_D3DTA_TEXTURE);
        mad2_lua_hud_set_tss(dev, MAD2_D3DTSS_ALPHAARG2, MAD2_D3DTA_DIFFUSE);
        { u32 a[2] = { dev, MAD2_D3DFVF_XYZRHW_DIFFUSE_TEX1 }; mad2_menu_dx_invoke(dev, g_dxslot.SetFVF, a, 2); }
        g_lua.hud_mode = 2;
        g_lua.hud_tex = 0;
    }
    if (g_lua.hud_tex != tex) {
        u32 a[3] = { dev, 0u, tex };
        mad2_menu_dx_invoke(dev, g_dxslot.SetTexture, a, 3);
        g_lua.hud_tex = tex;
    }
}
static void mad2_lua_hud_draw_color(u32 dev, u32 prim_type, const Mad2LuaColorVertex *v, unsigned nverts, unsigned nprim) {
    u32 a[5] = { dev, prim_type, nprim, H2G(v), (u32)sizeof(Mad2LuaColorVertex) };
    mad2_menu_dx_invoke(dev, g_dxslot.DrawPrimitiveUP, a, 5);
}
static void mad2_lua_hud_draw_tex(u32 dev, u32 prim_type, const Mad2LuaTexVertex *v, unsigned nverts, unsigned nprim) {
    (void)nverts;
    u32 a[5] = { dev, prim_type, nprim, H2G(v), (u32)sizeof(Mad2LuaTexVertex) };
    mad2_menu_dx_invoke(dev, g_dxslot.DrawPrimitiveUP, a, 5);
}
static void mad2_lua_draw_rect_raw(u32 dev, float x, float y, float w, float h, u32 color) {
    mad2_lua_hud_use_untextured(dev);
    Mad2LuaColorVertex v[4] = {
        { x, y, 0, 1, color }, { x + w, y, 0, 1, color },
        { x, y + h, 0, 1, color }, { x + w, y + h, 0, 1, color },
    };
    mad2_lua_hud_draw_color(dev, MAD2_D3DPT_TRIANGLESTRIP, v, 4, 2);
}
static void mad2_lua_draw_tex_quad_raw(u32 dev, u32 tex, float x, float y, float w, float h, float u0, float v0,
                                       float u1, float v1, u32 tint) {
    mad2_lua_hud_use_textured(dev, tex);
    Mad2LuaTexVertex v[4] = {
        { x, y, 0, 1, tint, u0, v0 }, { x + w, y, 0, 1, tint, u1, v0 },
        { x, y + h, 0, 1, tint, u0, v1 }, { x + w, y + h, 0, 1, tint, u1, v1 },
    };
    mad2_lua_hud_draw_tex(dev, MAD2_D3DPT_TRIANGLESTRIP, v, 4, 2);
}

static int mad2_lua_ensure_tex(int idx);
static int mad2_lua_ensure_font_tex(void);

static int lua_hud_rect(lua_State *L) {
    if (!g_lua.in_hud_draw || !g_lua.dev) return 0;
    float x = (float)luaL_checknumber(L, 1), y = (float)luaL_checknumber(L, 2);
    float w = (float)luaL_checknumber(L, 3), h = (float)luaL_checknumber(L, 4);
    u32 c = mad2_lua_color(L, 5, 0xFFFFFFFFu);
    mad2_lua_draw_rect_raw(g_lua.dev, x, y, w, h, c);
    return 0;
}
static int lua_hud_outline(lua_State *L) {
    if (!g_lua.in_hud_draw || !g_lua.dev) return 0;
    float x = (float)luaL_checknumber(L, 1), y = (float)luaL_checknumber(L, 2);
    float w = (float)luaL_checknumber(L, 3), h = (float)luaL_checknumber(L, 4);
    u32 c = mad2_lua_color(L, 5, 0xFFFFFFFFu);
    mad2_lua_draw_rect_raw(g_lua.dev, x, y, w, 1, c);
    mad2_lua_draw_rect_raw(g_lua.dev, x, y + h - 1, w, 1, c);
    mad2_lua_draw_rect_raw(g_lua.dev, x, y, 1, h, c);
    mad2_lua_draw_rect_raw(g_lua.dev, x + w - 1, y, 1, h, c);
    return 0;
}
static int lua_hud_image(lua_State *L) {
    if (!g_lua.in_hud_draw || !g_lua.dev) return 0;
    int h = (int)luaL_checkinteger(L, 1);
    float x = (float)luaL_checknumber(L, 2), y = (float)luaL_checknumber(L, 3);
    float w = (float)luaL_checknumber(L, 4), hh = (float)luaL_checknumber(L, 5);
    u32 tint = mad2_lua_color(L, 6, 0xFFFFFFFFu);
    int idx = h - 1;
    if (idx < 0 || idx >= g_lua.ntex || !g_lua.tex[idx].used) return 0;
    if (!mad2_lua_ensure_tex(idx)) return 0;
    mad2_lua_draw_tex_quad_raw(g_lua.dev, g_lua.tex[idx].tex, x, y, w, hh, 0, 0, 1, 1, tint);
    return 0;
}
static int lua_hud_text_width(lua_State *L) {
    const char *s = luaL_checkstring(L, 1);
    float scale = (float)luaL_optnumber(L, 2, 2.0);
    lua_pushnumber(L, (lua_Number)((float)strlen(s) * 8.0f * scale));
    return 1;
}
static void mad2_lua_text_quad(Mad2LuaTexVertex *v, int *nv, float x, float y, float w, float h,
                               float u0, float v0, float u1, float v1, u32 color) {
    int n = *nv;
    v[n + 0] = (Mad2LuaTexVertex){ x, y, 0, 1, color, u0, v0 };
    v[n + 1] = (Mad2LuaTexVertex){ x + w, y, 0, 1, color, u1, v0 };
    v[n + 2] = (Mad2LuaTexVertex){ x, y + h, 0, 1, color, u0, v1 };
    v[n + 3] = (Mad2LuaTexVertex){ x + w, y, 0, 1, color, u1, v0 };
    v[n + 4] = (Mad2LuaTexVertex){ x + w, y + h, 0, 1, color, u1, v1 };
    v[n + 5] = (Mad2LuaTexVertex){ x, y + h, 0, 1, color, u0, v1 };
    *nv = n + 6;
}
static void mad2_lua_text_raw(u32 dev, float x, float y, const char *text, u32 color, float scale, int outline) {      /* mad2_lua_ensure_font_tex() before it */
    mad2_lua_hud_use_textured(dev, g_lua.font_tex);
    enum { CAP = 2048 };
    Mad2LuaTexVertex verts[CAP];
    int nv = 0;
    float gw = 8.0f * scale, gh = 12.0f * scale;
    float off = scale >= 2.0f ? 1.5f : 1.0f;
    float cx = x, cy = y;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        unsigned char c = *p;
        if (c == '\n') { cx = x; cy += gh; continue; }
        if (c < 32 || c > 126) { cx += gw; continue; }
        int idx = c - 32;
        float cellx = (float)((idx % 16) * 8), celly = (float)((idx / 16) * 12);
        float u0 = cellx / 128.0f, v0 = celly / 72.0f;
        float u1 = (cellx + 8.0f) / 128.0f, v1 = (celly + 12.0f) / 72.0f;
        if (outline) {
            static const float offs[4][2] = { {-1,0},{1,0},{0,-1},{0,1} };
            for (int k = 0; k < 4; k++) {
                if (nv + 6 > CAP) {
                    mad2_lua_hud_draw_tex(dev, MAD2_D3DPT_TRIANGLELIST, verts, (unsigned)nv, (unsigned)(nv / 3));
                    nv = 0;
                }
                mad2_lua_text_quad(verts, &nv, cx + offs[k][0] * off, cy + offs[k][1] * off, gw, gh, u0, v0, u1, v1, 0xFF000000u);
            }
        }
        if (nv + 6 > CAP) {
            mad2_lua_hud_draw_tex(dev, MAD2_D3DPT_TRIANGLELIST, verts, (unsigned)nv, (unsigned)(nv / 3));
            nv = 0;
        }
        mad2_lua_text_quad(verts, &nv, cx, cy, gw, gh, u0, v0, u1, v1, color);
        cx += gw;
    }
    if (nv) mad2_lua_hud_draw_tex(dev, MAD2_D3DPT_TRIANGLELIST, verts, (unsigned)nv, (unsigned)(nv / 3));
}
static int lua_hud_text(lua_State *L) {
    if (!g_lua.in_hud_draw || !g_lua.dev) return 0;
    float x = (float)luaL_checknumber(L, 1), y = (float)luaL_checknumber(L, 2);
    const char *text = luaL_checkstring(L, 3);
    u32 color = mad2_lua_color(L, 4, 0xFFFFFFFFu);
    float scale = (float)luaL_optnumber(L, 5, 2.0);
    if (scale < 0.25f) scale = 0.25f;
    int outline = lua_isnoneornil(L, 6) ? 1 : (lua_toboolean(L, 6) ? 1 : 0);
    if (!mad2_lua_ensure_font_tex()) return 0;
    mad2_lua_text_raw(g_lua.dev, x, y, text, color, scale, outline);
    return 0;
}

/* ---- textures ---------------------------------------------------------- */
static u32 mad2_lua_rd_u32le(const unsigned char *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}
static u16 mad2_lua_rd_u16le(const unsigned char *p) { return (u16)(p[0] | (p[1] << 8)); }

static int mad2_lua_load_bmp(const char *path, int *out_w, int *out_h, unsigned char **out_px) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 54 || sz > (16 << 20)) { fclose(f); return 0; }
    unsigned char *d = (unsigned char *)malloc((size_t)sz);
    if (!d) { fclose(f); return 0; }
    size_t got = fread(d, 1, (size_t)sz, f);
    fclose(f);
    if ((long)got != sz || d[0] != 'B' || d[1] != 'M') { free(d); return 0; }
    u32 data_off = mad2_lua_rd_u32le(d + 10);
    u32 dib_size = mad2_lua_rd_u32le(d + 14);
    int w = (int)mad2_lua_rd_u32le(d + 18);
    int h = (int)mad2_lua_rd_u32le(d + 22);
    u16 bpp = mad2_lua_rd_u16le(d + 28);
    u32 comp = mad2_lua_rd_u32le(d + 30);
    if (dib_size < 40 || w <= 0 || w > 2048 || h == 0 || h < -2048 || h > 2048 || comp != 0 || (bpp != 32 && bpp != 24)) {
        free(d); return 0;
    }
    int ah = h < 0 ? -h : h;
    int top_down = h < 0;
    size_t row_bytes = bpp == 32 ? (size_t)w * 4u : (((size_t)w * 3u + 3u) & ~(size_t)3u);
    if ((u64)data_off + (u64)row_bytes * (u64)ah > (u64)sz) { free(d); return 0; }
    unsigned char *px = (unsigned char *)malloc((size_t)w * (size_t)ah * 4u);
    if (!px) { free(d); return 0; }
    for (int y = 0; y < ah; y++) {
        const unsigned char *src = d + data_off + (size_t)(top_down ? y : (ah - 1 - y)) * row_bytes;
        unsigned char *dst = px + (size_t)y * (size_t)w * 4u;
        if (bpp == 32) memcpy(dst, src, (size_t)w * 4u);
        else {
            for (int x = 0; x < w; x++) {
                dst[x * 4 + 0] = src[x * 3 + 0];
                dst[x * 4 + 1] = src[x * 3 + 1];
                dst[x * 4 + 2] = src[x * 3 + 2];
                dst[x * 4 + 3] = 255;
            }
        }
    }
    free(d);
    *out_w = w; *out_h = ah; *out_px = px;
    return 1;
}

static int mad2_ms_load(const char *path); static int mad2_ms_play(int h, float vol, int duck); static double mad2_ms_duration(int h); static int mad2_ms_playing(int id); static int mad2_ms_stop(int id); static int mad2_ms_unload(int h);      /* native_modsound.h */
static int lua_snd_load(lua_State *L) {
    const char *p = luaL_checkstring(L, 1); char full[1400]; if (p[0] == '/' || (p[0] && p[1] == ':')) snprintf(full, sizeof full, "%s", p); else snprintf(full, sizeof full, "%s/%s", g_lua.mods_dir, p);
    int h = mad2_ms_load(full); if (h) lua_pushinteger(L, h); else lua_pushnil(L); return 1;
}
static int lua_snd_play(lua_State *L) {
    int id = mad2_ms_play((int)luaL_checkinteger(L, 1), (float)luaL_optnumber(L, 2, 1), lua_toboolean(L, 3));
    if (id) lua_pushinteger(L, id); else lua_pushnil(L); return 1;
}
static int lua_snd_duration(lua_State *L) { lua_pushnumber(L, mad2_ms_duration((int)luaL_checkinteger(L, 1))); return 1; }
static int lua_snd_playing(lua_State *L) { lua_pushboolean(L, mad2_ms_playing((int)luaL_checkinteger(L, 1))); return 1; }
static int lua_snd_stop(lua_State *L) { lua_pushboolean(L, mad2_ms_stop((int)luaL_checkinteger(L, 1))); return 1; }
static int lua_snd_release(lua_State *L) { lua_pushboolean(L, mad2_ms_unload((int)luaL_checkinteger(L, 1))); return 1; }
static const luaL_Reg mad2_lua_snd_funcs[] = { {"load", lua_snd_load}, {"play", lua_snd_play}, {"duration", lua_snd_duration}, {"playing", lua_snd_playing}, {"stop", lua_snd_stop}, {"release", lua_snd_release}, {NULL, NULL} };
static void mad2_lua_resolve_path(const char *p, char *full, size_t n) {
    if (p[0] == '/' || (p[0] && p[1] == ':')) snprintf(full, n, "%s", p);
    else snprintf(full, n, "%s/%s", g_lua.mods_dir, p);
}
static int mad2_lua_tex_find_key(const char *key) {
    for (int i = 0; i < g_lua.ntex; i++)
        if (g_lua.tex[i].used && !strcmp(g_lua.tex[i].path, key)) return i + 1;
    return 0;
}
static int mad2_lua_tex_register(const char *key, int w, int h, unsigned char *pixels) {
    int slot = -1;
    for (int i = 0; i < MAD2_LUA_MAX_TEXTURES; i++) if (!g_lua.tex[i].used && slot < 0) slot = i;
    if (slot < 0) { free(pixels); return 0; }
    Mad2LuaTex *t = &g_lua.tex[slot];
    memset(t, 0, sizeof *t);
    t->used = 1; t->w = w; t->h = h; t->pixels = pixels;
    snprintf(t->path, sizeof t->path, "%s", key);
    if (slot + 1 > g_lua.ntex) g_lua.ntex = slot + 1;
    return slot + 1;
}
static unsigned char *mad2_lua_rgba_to_bgra(const unsigned char *rgba, int w, int h) {
    size_t n = (size_t)w * (size_t)h;
    unsigned char *out = (unsigned char *)malloc(n * 4u);
    if (!out) return NULL;
    for (size_t i = 0; i < n; i++) {
        out[i * 4 + 0] = rgba[i * 4 + 2];
        out[i * 4 + 1] = rgba[i * 4 + 1];
        out[i * 4 + 2] = rgba[i * 4 + 0];
        out[i * 4 + 3] = rgba[i * 4 + 3];
    }
    return out;
}
static int lua_gfx_load(lua_State *L) {
    const char *p = luaL_checkstring(L, 1);
    char full[1400];
    mad2_lua_resolve_path(p, full, sizeof full);
    int w = 0, h = 0;
    unsigned char *px = NULL;
    int ok = mad2_lua_load_bmp(full, &w, &h, &px);
    if (!ok && p[0] != '/' && mad2_lua_load_bmp(p, &w, &h, &px)) { snprintf(full, sizeof full, "%s", p); ok = 1; }
    if (!ok) {
        Mad2ImgAnim anim; char err[128] = "";
        if (mad2_img_load(full, &anim, err, sizeof err)) { ok = 1; }
        else if (p[0] != '/' && mad2_img_load(p, &anim, err, sizeof err)) { ok = 1; snprintf(full, sizeof full, "%s", p); }
        if (ok) {
            w = anim.frame[0].w; h = anim.frame[0].h;
            px = mad2_lua_rgba_to_bgra(anim.frame[0].rgba, w, h);
            mad2_img_anim_free(&anim);
            if (!px) { lua_pushnil(L); return 1; }
        } else { lua_pushnil(L); return 1; }
    }
    int existing = mad2_lua_tex_find_key(full);
    if (existing) { free(px); lua_pushinteger(L, existing); return 1; }
    int hnd = mad2_lua_tex_register(full, w, h, px);
    if (!hnd) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, hnd);
    return 1;
}
/* gfx.load_image(path): PNG/GIF/BMP as { frames = {handle,...}, delays = {ms,...}, w =, h =, count = }; nil, err on failure */
static int lua_gfx_load_image(lua_State *L) {
    const char *p = luaL_checkstring(L, 1);
    char full[1400];
    mad2_lua_resolve_path(p, full, sizeof full);
    int w = 0, h = 0, nf = 0;
    unsigned char *bmp = NULL;
    Mad2ImgAnim anim;
    memset(&anim, 0, sizeof anim);
    char err[128] = "";
    int bmp_ok = mad2_lua_load_bmp(full, &w, &h, &bmp);
    if (!bmp_ok && p[0] != '/' && mad2_lua_load_bmp(p, &w, &h, &bmp)) { snprintf(full, sizeof full, "%s", p); bmp_ok = 1; }
    if (bmp_ok) nf = 1;
    else {
        int ok = mad2_img_load(full, &anim, err, sizeof err);
        if (!ok && p[0] != '/' && mad2_img_load(p, &anim, err, sizeof err)) { ok = 1; snprintf(full, sizeof full, "%s", p); }
        if (!ok) { free(bmp); lua_pushnil(L); lua_pushstring(L, err); return 2; }
        nf = anim.n; w = anim.frame[0].w; h = anim.frame[0].h;
    }
    char keys[MAD2_IMG_MAX_FRAMES][512];
    int handles[MAD2_IMG_MAX_FRAMES];
    int need = 0;
    for (int i = 0; i < nf; i++) {
        if (i == 0) snprintf(keys[i], sizeof keys[i], "%s", full);
        else snprintf(keys[i], sizeof keys[i], "%s#%d", full, i);
        handles[i] = mad2_lua_tex_find_key(keys[i]);
        if (!handles[i]) need++;
    }
    int free_slots = 0;
    for (int i = 0; i < MAD2_LUA_MAX_TEXTURES; i++) if (!g_lua.tex[i].used) free_slots++;
    if (need > free_slots) {
        free(bmp); mad2_img_anim_free(&anim);
        lua_pushnil(L); lua_pushstring(L, "too many textures loaded");
        return 2;
    }
    int created[MAD2_IMG_MAX_FRAMES]; memset(created, 0, sizeof created);
    int fail = 0;
    for (int i = 0; i < nf && !fail; i++) {
        if (handles[i]) continue;
        unsigned char *bgra = NULL;
        if (bmp_ok) {
            if (i == 0) { bgra = bmp; bmp = NULL; }
            else fail = 1;
        } else {
            bgra = mad2_lua_rgba_to_bgra(anim.frame[i].rgba, w, h);
            if (!bgra) fail = 1;
        }
        if (fail) break;
        handles[i] = mad2_lua_tex_register(keys[i], w, h, bgra);
        if (!handles[i]) fail = 1;
        else created[i] = 1;
    }
    if (fail) {
        for (int i = 0; i < nf; i++) if (created[i] && handles[i] > 0) {
            Mad2LuaTex *t = &g_lua.tex[handles[i] - 1];
            free(t->pixels); memset(t, 0, sizeof *t);
        }
        free(bmp); mad2_img_anim_free(&anim);
        lua_pushnil(L); lua_pushstring(L, "failed to create textures");
        return 2;
    }
    free(bmp);
    lua_newtable(L);
    lua_newtable(L);
    for (int i = 0; i < nf; i++) { lua_pushinteger(L, handles[i]); lua_rawseti(L, -2, i + 1); }
    lua_setfield(L, -2, "frames");
    lua_newtable(L);
    for (int i = 0; i < nf; i++) {
        int d = bmp_ok ? 0 : anim.frame[i].delay_ms;
        lua_pushinteger(L, d); lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "delays");
    lua_pushinteger(L, w); lua_setfield(L, -2, "w");
    lua_pushinteger(L, h); lua_setfield(L, -2, "h");
    lua_pushinteger(L, nf); lua_setfield(L, -2, "count");
    mad2_img_anim_free(&anim);
    return 1;
}
static int lua_gfx_size(lua_State *L) {
    int h = (int)luaL_checkinteger(L, 1);
    int idx = h - 1;
    if (idx < 0 || idx >= g_lua.ntex || !g_lua.tex[idx].used) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, g_lua.tex[idx].w);
    lua_pushinteger(L, g_lua.tex[idx].h);
    return 2;
}

static u32 mad2_lua_create_rgba_texture(int w, int h, const unsigned char *pixels) {
    if (!g_lua.dev || !g_dxslot.CreateTexture || g_dxslot.CreateTexture == ~0u) return 0;
    u32 tex = 0;
    u32 ca[9] = { g_lua.dev, (u32)w, (u32)h, 1u, 0u, MAD2_D3DFMT_A8R8G8B8, MAD2_D3DPOOL_MANAGED,
                  H2G(&tex), 0u };
    u32 hr = mad2_menu_dx_invoke(g_lua.dev, g_dxslot.CreateTexture, ca, 9);
    if ((s32)hr < 0 || !tex) { mad2_lua_logf("CreateTexture %dx%d failed hr=%08x\n", w, h, hr); return 0; }
    Mad2D3DLockedRect lr;
    memset(&lr, 0, sizeof lr);
    u32 la[5] = { tex, 0u, H2G(&lr), 0u, 0u };
    hr = mad2_menu_dx_invoke(tex, g_dxslot.TexLockRect, la, 5);
    if ((s32)hr < 0 || !lr.pBits) {
        mad2_lua_logf("LockRect %dx%d failed hr=%08x\n", w, h, hr);
        mad2_menu_dx_release(tex);
        return 0;
    }
    for (int y = 0; y < h; y++)
        memcpy((unsigned char *)G2H(lr.pBits) + (size_t)y * (size_t)lr.Pitch, pixels + (size_t)y * (size_t)w * 4u, (size_t)w * 4u);
    u32 ua[2] = { tex, 0u };
    mad2_menu_dx_invoke(tex, g_dxslot.TexUnlockRect, ua, 2);
    return tex;
}

static int mad2_lua_ensure_tex(int idx) {
    if (idx < 0 || idx >= g_lua.ntex || !g_lua.tex[idx].used) return 0;
    Mad2LuaTex *t = &g_lua.tex[idx];
    if (!t->tex) {
        u32 tex = mad2_lua_create_rgba_texture(t->w, t->h, t->pixels);
        if (!tex) return 0;
        t->tex = tex;
        t->dirty = 0;
        return 1;
    }
    if (t->dirty) {
        Mad2D3DLockedRect lr;
        memset(&lr, 0, sizeof lr);
        u32 la[5] = { t->tex, 0u, H2G(&lr), 0u, 0u };
        u32 hr = mad2_menu_dx_invoke(t->tex, g_dxslot.TexLockRect, la, 5);
        if ((s32)hr < 0 || !lr.pBits) return 0;
        for (int y = 0; y < t->h; y++)
            memcpy((unsigned char *)G2H(lr.pBits) + (size_t)y * (size_t)lr.Pitch,
                   t->pixels + (size_t)y * (size_t)t->w * 4u, (size_t)t->w * 4u);
        u32 ua[2] = { t->tex, 0u };
        mad2_menu_dx_invoke(t->tex, g_dxslot.TexUnlockRect, ua, 2);
        t->dirty = 0;
    }
    return 1;
}

/* ---- libretro host API (native_libretro.h) ------------------------------ */
static void mad2_lua_lr_resolve(const char *p, char *out, size_t n) {
    if (p && (p[0] == '/' || (p[0] && p[1] == ':'))) snprintf(out, n, "%s", p);
    else snprintf(out, n, "%s/%s", g_lua.mods_dir, p ? p : "");
}
static int lua_lr_available(lua_State *L) {
    char err[200] = "";
    int ok = mad2_lr_available(err, sizeof err);
    lua_pushboolean(L, ok);
    if (!ok) lua_pushstring(L, err); else lua_pushnil(L);
    return 2;
}
static int lua_lr_open(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "core");
    const char *core = lua_tostring(L, -1);
    if (!core || !*core) { lua_pop(L, 1); lua_pushnil(L); lua_pushstring(L, "libretro.open: core is required"); return 2; }
    char core_path[MAD2_LR_PATH_MAX];
    mad2_lua_lr_resolve(core, core_path, sizeof core_path);
    lua_pop(L, 1);
    char sys_path[MAD2_LR_PATH_MAX], save_path[MAD2_LR_PATH_MAX];
    lua_getfield(L, 1, "system_dir");
    const char *sys = lua_tostring(L, -1);
    if (sys && *sys) mad2_lua_lr_resolve(sys, sys_path, sizeof sys_path);
    else snprintf(sys_path, sizeof sys_path, "%s", g_lua.mods_dir);
    lua_pop(L, 1);
    lua_getfield(L, 1, "save_dir");
    const char *save = lua_tostring(L, -1);
    if (save && *save) mad2_lua_lr_resolve(save, save_path, sizeof save_path);
    else snprintf(save_path, sizeof save_path, "%s", sys_path);
    lua_pop(L, 1);
    lua_getfield(L, 1, "hardware_render");
    int hw = lua_toboolean(L, -1);
    lua_pop(L, 1);
    char *keys = NULL, *vals = NULL;
    const char **kp = NULL, **vp = NULL;
    int nvars = 0;
    lua_getfield(L, 1, "variables");
    if (lua_istable(L, -1)) {
        keys = (char *)calloc(MAD2_LR_MAX_VARS, MAD2_LR_KEY_MAX);
        vals = (char *)calloc(MAD2_LR_MAX_VARS, MAD2_LR_VAL_MAX);
        kp = (const char **)calloc(MAD2_LR_MAX_VARS, sizeof *kp);
        vp = (const char **)calloc(MAD2_LR_MAX_VARS, sizeof *vp);
        if (keys && vals && kp && vp) {
            lua_pushnil(L);
            while (lua_next(L, -2) != 0 && nvars < MAD2_LR_MAX_VARS) {
                if (lua_type(L, -2) == LUA_TSTRING) {
                    const char *k = lua_tostring(L, -2);
                    const char *v = lua_tostring(L, -1);
                    if (k && v) {
                        snprintf(keys + (size_t)nvars * MAD2_LR_KEY_MAX, MAD2_LR_KEY_MAX, "%s", k);
                        snprintf(vals + (size_t)nvars * MAD2_LR_VAL_MAX, MAD2_LR_VAL_MAX, "%s", v);
                        kp[nvars] = keys + (size_t)nvars * MAD2_LR_KEY_MAX;
                        vp[nvars] = vals + (size_t)nvars * MAD2_LR_VAL_MAX;
                        nvars++;
                    }
                }
                lua_pop(L, 1);
            }
        }
    }
    lua_pop(L, 1);
    if (nvars > 0 && (!keys || !vals || !kp || !vp)) {
        free(keys); free(vals); free(kp); free(vp);
        lua_pushnil(L); lua_pushstring(L, "libretro.open: out of memory"); return 2;
    }
    long long id = 0;
    char err[400] = "";
    const char *owner = mad2_lua_current_mod_id();
    int ok = mad2_lr_open(owner ? owner : "", core_path, sys_path, save_path, hw, kp, vp, nvars, &id, err, sizeof err);
    free(keys); free(vals); free(kp); free(vp);
    if (!ok) { lua_pushnil(L); lua_pushstring(L, err); return 2; }
    lua_pushinteger(L, id);
    return 1;
}
static int lua_lr_close(lua_State *L) {
    lua_pushboolean(L, mad2_lr_close((long long)luaL_checkinteger(L, 1)));
    return 1;
}
static int lua_lr_load_game(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    const char *p = luaL_checkstring(L, 2);
    char full[MAD2_LR_PATH_MAX];
    mad2_lua_lr_resolve(p, full, sizeof full);
    char err[400] = "";
    if (mad2_lr_load_game(id, full, err, sizeof err)) { lua_pushboolean(L, 1); return 1; }
    lua_pushboolean(L, 0); lua_pushstring(L, err); return 2;
}
static int lua_lr_unload_game(lua_State *L) {
    lua_pushboolean(L, mad2_lr_unload_game((long long)luaL_checkinteger(L, 1)));
    return 1;
}
static int lua_lr_reset(lua_State *L) {
    lua_pushboolean(L, mad2_lr_reset((long long)luaL_checkinteger(L, 1)));
    return 1;
}
static int lua_lr_run(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    unsigned buttons = 0;
    int lx = 0, ly = 0, rx = 0, ry = 0, pulse = 0;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_getfield(L, 2, "buttons"); buttons = (unsigned)luaL_optinteger(L, -1, 0); lua_pop(L, 1);
        lua_getfield(L, 2, "lx"); lx = (int)luaL_optinteger(L, -1, 0); lua_pop(L, 1);
        lua_getfield(L, 2, "ly"); ly = (int)luaL_optinteger(L, -1, 0); lua_pop(L, 1);
        lua_getfield(L, 2, "rx"); rx = (int)luaL_optinteger(L, -1, 0); lua_pop(L, 1);
        lua_getfield(L, 2, "ry"); ry = (int)luaL_optinteger(L, -1, 0); lua_pop(L, 1);
        lua_getfield(L, 2, "pulse_r"); pulse = lua_toboolean(L, -1); lua_pop(L, 1);
    }
    lua_pushboolean(L, mad2_lr_run(id, buttons, lx, ly, rx, ry, pulse));
    return 1;
}
static int lua_lr_info(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    Mad2LrInfo info;
    if (!mad2_lr_info(id, &info)) { lua_pushnil(L); lua_pushstring(L, "unknown libretro engine"); return 2; }
    lua_newtable(L);
    lua_pushboolean(L, info.loaded); lua_setfield(L, -2, "loaded");
    lua_pushboolean(L, info.core_loaded); lua_setfield(L, -2, "core_loaded");
    lua_pushboolean(L, info.game_loaded); lua_setfield(L, -2, "game_loaded");
    lua_pushinteger(L, info.width); lua_setfield(L, -2, "width");
    lua_pushinteger(L, info.height); lua_setfield(L, -2, "height");
    lua_pushinteger(L, info.base_width); lua_setfield(L, -2, "base_width");
    lua_pushinteger(L, info.base_height); lua_setfield(L, -2, "base_height");
    lua_pushinteger(L, info.max_width); lua_setfield(L, -2, "max_width");
    lua_pushinteger(L, info.max_height); lua_setfield(L, -2, "max_height");
    lua_pushnumber(L, info.fps); lua_setfield(L, -2, "fps");
    lua_pushnumber(L, info.sample_rate); lua_setfield(L, -2, "sample_rate");
    lua_pushinteger(L, info.pixel_format); lua_setfield(L, -2, "pixel_format");
    lua_pushboolean(L, info.hw_render); lua_setfield(L, -2, "hardware_render");
    lua_pushboolean(L, info.hw_negotiated); lua_setfield(L, -2, "hardware_negotiated");
    lua_pushinteger(L, (lua_Integer)info.frame_serial); lua_setfield(L, -2, "frame_serial");
    lua_pushstring(L, info.core_name); lua_setfield(L, -2, "core_name");
    lua_pushstring(L, info.core_version); lua_setfield(L, -2, "core_version");
    lua_pushstring(L, info.system_dir); lua_setfield(L, -2, "system_dir");
    lua_pushstring(L, info.save_dir); lua_setfield(L, -2, "save_dir");
    lua_pushstring(L, info.game_path); lua_setfield(L, -2, "game_path");
    return 1;
}
static int lua_lr_memory_size(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    unsigned kind = (unsigned)luaL_optinteger(L, 2, MAD2_LR_MEMORY_SYSTEM_RAM);
    lua_pushinteger(L, (lua_Integer)mad2_lr_memory_size(id, kind));
    return 1;
}
static int lua_lr_read_u8(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    unsigned long addr = (unsigned long)luaL_checkinteger(L, 2);
    unsigned kind = (unsigned)luaL_optinteger(L, 3, MAD2_LR_MEMORY_SYSTEM_RAM);
    unsigned char v = 0;
    if (!mad2_lr_read_mem(id, kind, addr, &v, 1)) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, v);
    return 1;
}
static int lua_lr_write_u8(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    unsigned long addr = (unsigned long)luaL_checkinteger(L, 2);
    unsigned char v = (unsigned char)luaL_checkinteger(L, 3);
    unsigned kind = (unsigned)luaL_optinteger(L, 4, MAD2_LR_MEMORY_SYSTEM_RAM);
    lua_pushboolean(L, mad2_lr_write_mem(id, kind, addr, &v, 1));
    return 1;
}
static int lua_lr_read(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    unsigned long addr = (unsigned long)luaL_checkinteger(L, 2);
    size_t len = (size_t)luaL_checkinteger(L, 3);
    unsigned kind = (unsigned)luaL_optinteger(L, 4, MAD2_LR_MEMORY_SYSTEM_RAM);
    if (len > (1u << 20)) return luaL_error(L, "libretro.read: too many bytes");
    char *buf = (char *)malloc(len ? len : 1);
    if (!buf) return luaL_error(L, "out of memory");
    if (!mad2_lr_read_mem(id, kind, addr, (unsigned char *)buf, len)) { free(buf); lua_pushnil(L); return 1; }
    lua_pushlstring(L, buf, len);
    free(buf);
    return 1;
}
static int lua_lr_write(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    unsigned long addr = (unsigned long)luaL_checkinteger(L, 2);
    size_t len = 0;
    const char *data = luaL_checklstring(L, 3, &len);
    unsigned kind = (unsigned)luaL_optinteger(L, 4, MAD2_LR_MEMORY_SYSTEM_RAM);
    lua_pushboolean(L, mad2_lr_write_mem(id, kind, addr, (const unsigned char *)data, len));
    return 1;
}
static int lua_lr_frame(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    const unsigned char *px = NULL; int w = 0, h = 0; unsigned long serial = 0;
    if (!mad2_lr_get_frame(id, &px, &w, &h, &serial) || !px) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, w); lua_pushinteger(L, h);
    lua_pushlstring(L, (const char *)px, (size_t)w * (size_t)h * 4u);
    return 3;
}
static int lua_lr_draw(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    if (!g_lua.in_hud_draw || !g_lua.dev) return 0;
    const unsigned char *px = NULL; int w = 0, h = 0; unsigned long serial = 0;
    if (!mad2_lr_get_frame(id, &px, &w, &h, &serial) || !px || w <= 0 || h <= 0) return 0;
    float x = (float)luaL_optnumber(L, 2, 0.0);
    float y = (float)luaL_optnumber(L, 3, 0.0);
    float dw = (float)luaL_optnumber(L, 4, g_lua.dev_w ? (double)g_lua.dev_w : (double)w);
    float dh = (float)luaL_optnumber(L, 5, g_lua.dev_h ? (double)g_lua.dev_h : (double)h);
    /* One reusable frame texture for every engine: only one challenge draws per frame and
     * reusing a single slot keeps engine open/close/reload cycles from filling the texture table. */
    const char *key = "@libretro/frame";
    int hnd = mad2_lua_tex_find_key(key);
    int idx = hnd - 1;
    size_t bytes = (size_t)w * (size_t)h * 4u;
    if (hnd <= 0) {
        unsigned char *copy = (unsigned char *)malloc(bytes);
        if (!copy) return 0;
        memcpy(copy, px, bytes);
        hnd = mad2_lua_tex_register(key, w, h, copy);
        if (!hnd) return 0;
        idx = hnd - 1;
        g_lua.tex[idx].frame_serial = serial;
        g_lua.tex[idx].lr_id = id;
        g_lua.tex[idx].dirty = 1;
    } else {
        Mad2LuaTex *t = &g_lua.tex[idx];
        if (t->w != w || t->h != h) {
            unsigned char *copy = (unsigned char *)malloc(bytes);
            if (!copy) return 0;
            memcpy(copy, px, bytes);
            free(t->pixels);
            t->pixels = copy; t->w = w; t->h = h;
            if (t->tex) { mad2_menu_dx_release(t->tex); t->tex = 0; }
            t->frame_serial = serial; t->lr_id = id; t->dirty = 1;
        } else if (t->lr_id != id || t->frame_serial != serial) {
            memcpy(t->pixels, px, bytes);
            t->frame_serial = serial; t->lr_id = id; t->dirty = 1;
        }
    }
    if (!mad2_lua_ensure_tex(idx)) return 0;
    Mad2LuaTex *t = &g_lua.tex[idx];
    mad2_menu_set_ss(g_lua.dev, 0, MAD2_D3DSAMP_MAGFILTER, MAD2_D3DTEXF_POINT);
    mad2_menu_set_ss(g_lua.dev, 0, MAD2_D3DSAMP_MINFILTER, MAD2_D3DTEXF_POINT);
    mad2_lua_draw_tex_quad_raw(g_lua.dev, t->tex, x, y, dw, dh, 0, 0, 1, 1, 0xFFFFFFFFu);
    mad2_menu_set_ss(g_lua.dev, 0, MAD2_D3DSAMP_MAGFILTER, MAD2_D3DTEXF_LINEAR);
    mad2_menu_set_ss(g_lua.dev, 0, MAD2_D3DSAMP_MINFILTER, MAD2_D3DTEXF_LINEAR);
    lua_pushboolean(L, 1);
    return 1;
}
static int lua_lr_platform(lua_State *L) { lua_pushstring(L, mad2_lr_platform_name()); return 1; }
static const luaL_Reg mad2_lua_lr_funcs[] = {
    {"available", lua_lr_available}, {"platform", lua_lr_platform}, {"open", lua_lr_open}, {"close", lua_lr_close},
    {"load_game", lua_lr_load_game}, {"unload_game", lua_lr_unload_game}, {"reset", lua_lr_reset},
    {"run", lua_lr_run}, {"info", lua_lr_info}, {"memory_size", lua_lr_memory_size},
    {"read_u8", lua_lr_read_u8}, {"write_u8", lua_lr_write_u8}, {"read", lua_lr_read}, {"write", lua_lr_write},
    {"frame", lua_lr_frame}, {"draw", lua_lr_draw}, {NULL, NULL}
};

static int mad2_lua_ensure_font_tex(void) {
    if (g_lua.font_tex && g_lua.font_tex_ready) return 1;
    const int W = 128, H = 72;
    unsigned char *px = (unsigned char *)calloc((size_t)W * (size_t)H * 4u, 1);
    if (!px) return 0;
    for (int c = 32; c <= 126; c++) {
        int idx = c - 32;
        int cellx = (idx % 16) * 8, celly = (idx / 16) * 12;
        for (int row = 0; row < 12; row++) {
            unsigned bits = mad2_lua_font8x12[idx][row];
            for (int col = 0; col < 8; col++) {
                if (bits & (1u << (7 - col))) {
                    unsigned char *p = px + (((size_t)(celly + row) * W) + (size_t)(cellx + col)) * 4u;
                    p[0] = p[1] = p[2] = p[3] = 255;
                }
            }
        }
    }
    u32 tex = mad2_lua_create_rgba_texture(W, H, px);
    free(px);
    if (!tex) return 0;
    g_lua.font_tex = tex;
    g_lua.font_tex_ready = 1;
    return 1;
}

static void ach_f_free(void);      /* native_achievements.h */
static void mad2_ach_unload_mod(const char *owner, unsigned keep_lo, unsigned keep_hi);      /* native_achievements.h */
static unsigned mad2_ach_stamp(void);      /* native_achievements.h */
static void mad2_lua_release_textures(void) {
    ach_f_free();
    for (int i = 0; i < g_lua.ntex; i++)
        if (g_lua.tex[i].used && g_lua.tex[i].tex) { mad2_menu_dx_release(g_lua.tex[i].tex); g_lua.tex[i].tex = 0; }
    if (g_lua.font_tex) { mad2_menu_dx_release(g_lua.font_tex); g_lua.font_tex = 0; }
    g_lua.font_tex_ready = 0;
}

static void mad2_lua_begin_hud(u32 dev, int w, int h, Mad2LuaHudState *st) {
    memset(st, 0, sizeof *st);
    for (int i = 0; i < 16; i++) mad2_menu_get_rs(dev, mad2_lua_rs_ids[i], &st->rs[i]);
    for (int i = 0; i < 7; i++) mad2_menu_get_tss(dev, 0, mad2_lua_tss0_ids[i], &st->tss0[i]);
    for (int i = 0; i < 5; i++) mad2_menu_get_ss(dev, 0, mad2_lua_ss0_ids[i], &st->ss0[i]);
    { u32 a[2] = { dev, H2G(&st->fvf) }; mad2_menu_dx_invoke(dev, g_dxslot.GetFVF, a, 2); }
    { u32 a[2] = { dev, H2G(&st->vs) }; mad2_menu_dx_invoke(dev, g_dxslot.GetVertexShader, a, 2); }
    { u32 a[2] = { dev, H2G(&st->ps) }; mad2_menu_dx_invoke(dev, g_dxslot.GetPixelShader, a, 2); }
    { u32 a[2] = { dev, H2G(&st->vdecl) }; mad2_menu_dx_invoke(dev, g_dxslot.GetVertexDeclaration, a, 2); }
    { u32 a[3] = { dev, 0u, H2G(&st->tex0) }; mad2_menu_dx_invoke(dev, g_dxslot.GetTexture, a, 3); }
    { u32 a[2] = { dev, H2G(&st->vp) }; mad2_menu_dx_invoke(dev, g_dxslot.GetViewport, a, 2); }

    static const u32 rs_set[][2] = {
        { MAD2_D3DRS_ZENABLE, 0 }, { MAD2_D3DRS_ZWRITEENABLE, 0 }, { MAD2_D3DRS_ALPHATESTENABLE, 0 },
        { MAD2_D3DRS_SRCBLEND, MAD2_D3DBLEND_SRCALPHA }, { MAD2_D3DRS_DESTBLEND, MAD2_D3DBLEND_INVSRCALPHA },
        { MAD2_D3DRS_CULLMODE, MAD2_D3DCULL_NONE }, { MAD2_D3DRS_ALPHABLENDENABLE, 1 },
        { MAD2_D3DRS_FOGENABLE, 0 }, { MAD2_D3DRS_STENCILENABLE, 0 }, { MAD2_D3DRS_LIGHTING, 0 },
        { MAD2_D3DRS_COLORWRITEENABLE, 0xF }, { MAD2_D3DRS_BLENDOP, MAD2_D3DBLENDOP_ADD },
        { MAD2_D3DRS_SCISSORTESTENABLE, 0 }, { MAD2_D3DRS_SRGBWRITEENABLE, 0 },
        { MAD2_D3DRS_SEPARATEALPHABLENDENABLE, 0 }, { MAD2_D3DRS_BLENDOPALPHA, MAD2_D3DBLENDOP_ADD },
    };
    for (unsigned i = 0; i < sizeof rs_set / sizeof rs_set[0]; i++) mad2_menu_set_rs(dev, rs_set[i][0], rs_set[i][1]);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_ADDRESSU, MAD2_D3DTADDRESS_CLAMP);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_ADDRESSV, MAD2_D3DTADDRESS_CLAMP);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_MAGFILTER, MAD2_D3DTEXF_LINEAR);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_MINFILTER, MAD2_D3DTEXF_LINEAR);
    mad2_menu_set_ss(dev, 0, MAD2_D3DSAMP_MIPFILTER, MAD2_D3DTEXF_NONE);
    { u32 a[2] = { dev, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexShader, a, 2); }
    { u32 a[2] = { dev, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetPixelShader, a, 2); }
    { u32 a[2] = { dev, 0u }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexDeclaration, a, 2); }
    Mad2D3DViewport9 vp;
    memset(&vp, 0, sizeof vp);
    vp.Width = (u32)w; vp.Height = (u32)h; vp.MinZ = 0.0f; vp.MaxZ = 1.0f;
    { u32 a[2] = { dev, H2G(&vp) }; mad2_menu_dx_invoke(dev, g_dxslot.SetViewport, a, 2); }
    g_lua.hud_mode = 0;
    g_lua.hud_tex = 0;
}
static void mad2_lua_end_hud(u32 dev, Mad2LuaHudState *st) {
    for (int i = 0; i < 16; i++) mad2_menu_set_rs(dev, mad2_lua_rs_ids[i], st->rs[i]);
    for (int i = 0; i < 7; i++) mad2_menu_set_tss(dev, 0, mad2_lua_tss0_ids[i], st->tss0[i]);
    for (int i = 0; i < 5; i++) mad2_menu_set_ss(dev, 0, mad2_lua_ss0_ids[i], st->ss0[i]);
    { u32 a[2] = { dev, st->vdecl }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexDeclaration, a, 2); }
    { u32 a[2] = { dev, st->vs }; mad2_menu_dx_invoke(dev, g_dxslot.SetVertexShader, a, 2); }
    { u32 a[2] = { dev, st->ps }; mad2_menu_dx_invoke(dev, g_dxslot.SetPixelShader, a, 2); }
    { u32 a[2] = { dev, st->fvf }; mad2_menu_dx_invoke(dev, g_dxslot.SetFVF, a, 2); }
    { u32 a[3] = { dev, 0u, st->tex0 }; mad2_menu_dx_invoke(dev, g_dxslot.SetTexture, a, 3); }
    { u32 a[2] = { dev, H2G(&st->vp) }; mad2_menu_dx_invoke(dev, g_dxslot.SetViewport, a, 2); }
    if (st->tex0) mad2_menu_dx_release(st->tex0);
    if (st->vs) mad2_menu_dx_release(st->vs);
    if (st->ps) mad2_menu_dx_release(st->ps);
    if (st->vdecl) mad2_menu_dx_release(st->vdecl);
    mad2_d3d_dedupe_reset();
    g_lua.hud_mode = 0;
    g_lua.hud_tex = 0;
}

/* ---- UI API (Nuklear page callbacks) ----------------------------------- */
static int lua_ui_row(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    float h = (float)luaL_checknumber(L, 1);
    int cols = (int)luaL_optinteger(L, 2, 1);
    if (cols < 1) cols = 1;
    nk_layout_row_dynamic(g_lua.ui_ctx, h, cols);
    return 0;
}
static int lua_ui_label(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    nk_label(g_lua.ui_ctx, luaL_checkstring(L, 1), NK_TEXT_LEFT);
    return 0;
}
static int lua_ui_label_colored(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    const char *t = luaL_checkstring(L, 1);
    struct nk_color c = mad2_lua_nkcolor(mad2_lua_color(L, 2, 0xFFFFFFFFu));
    nk_label_colored(g_lua.ui_ctx, t, NK_TEXT_LEFT, c);
    return 0;
}
static int lua_ui_label_wrap(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    const char *t = luaL_checkstring(L, 1);
    float h = (float)luaL_optnumber(L, 2, 32.0);
    struct nk_color c = mad2_lua_nkcolor(mad2_lua_color(L, 3, 0xFFA0A0A0u));
    nk_layout_row_dynamic(g_lua.ui_ctx, h, 1);
    nk_label_colored_wrap(g_lua.ui_ctx, t, c);
    return 0;
}
static int lua_ui_space(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    float h = (float)luaL_optnumber(L, 1, 6.0);
    nk_layout_row_dynamic(g_lua.ui_ctx, h, 1);
    nk_spacing(g_lua.ui_ctx, 1);
    return 0;
}
static int lua_ui_section(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    nk_layout_row_dynamic(g_lua.ui_ctx, 22, 1);
    nk_label_colored(g_lua.ui_ctx, luaL_checkstring(L, 1), NK_TEXT_LEFT, nk_rgb(255, 215, 90));
    return 0;
}
static int lua_ui_hint(lua_State *L) {
    if (!g_lua.ui_ctx) return 0;
    const char *t = luaL_checkstring(L, 1);
    float h = (float)luaL_optnumber(L, 2, 34.0);
    nk_layout_row_dynamic(g_lua.ui_ctx, h, 1);
    nk_label_colored_wrap(g_lua.ui_ctx, t, nk_rgb(160, 160, 160));
    return 0;
}
static int lua_ui_button(lua_State *L) {
    if (!g_lua.ui_ctx) { lua_pushboolean(L, 0); return 1; }
    lua_pushboolean(L, nk_button_label(g_lua.ui_ctx, luaL_checkstring(L, 1)) != 0);
    return 1;
}
static int lua_ui_button_row(lua_State *L) {
    if (!g_lua.ui_ctx) { lua_pushboolean(L, 0); return 1; }
    nk_layout_row_dynamic(g_lua.ui_ctx, 24, 1);
    lua_pushboolean(L, nk_button_label(g_lua.ui_ctx, luaL_checkstring(L, 1)) != 0);
    return 1;
}
static int lua_ui_checkbox_row(lua_State *L) {
    if (!g_lua.ui_ctx) { lua_pushboolean(L, lua_toboolean(L, 2)); return 1; }
    const char *label = luaL_checkstring(L, 1);
    int checked = lua_toboolean(L, 2) ? 1 : 0;
    nk_layout_row_dynamic(g_lua.ui_ctx, 24, 2);
    nk_label(g_lua.ui_ctx, label, NK_TEXT_LEFT);
    nk_bool v = (nk_bool)checked;
    nk_checkbox_label(g_lua.ui_ctx, checked ? "On" : "Off", &v);
    lua_pushboolean(L, v != 0);
    return 1;
}
static int lua_ui_prop_int_row(lua_State *L) {
    if (!g_lua.ui_ctx) { lua_pushinteger(L, luaL_optinteger(L, 2, 0)); return 1; }
    const char *label = luaL_checkstring(L, 1);
    int val = (int)luaL_checkinteger(L, 2);
    int mn = (int)luaL_checkinteger(L, 3), mx = (int)luaL_checkinteger(L, 4);
    int step = (int)luaL_optinteger(L, 5, 1);
    nk_layout_row_dynamic(g_lua.ui_ctx, 24, 2);
    nk_label(g_lua.ui_ctx, label, NK_TEXT_LEFT);
    nk_property_int(g_lua.ui_ctx, "#", mn, &val, mx, step, 1.0f);
    lua_pushinteger(L, val);
    return 1;
}
static int lua_ui_prop_float_row(lua_State *L) {
    if (!g_lua.ui_ctx) { lua_pushnumber(L, luaL_optnumber(L, 2, 0)); return 1; }
    const char *label = luaL_checkstring(L, 1);
    float val = (float)luaL_checknumber(L, 2);
    float mn = (float)luaL_checknumber(L, 3), mx = (float)luaL_checknumber(L, 4);
    float step = (float)luaL_optnumber(L, 5, 0.1);
    float inc = (float)luaL_optnumber(L, 6, 0.5);
    nk_layout_row_dynamic(g_lua.ui_ctx, 24, 2);
    nk_label(g_lua.ui_ctx, label, NK_TEXT_LEFT);
    nk_property_float(g_lua.ui_ctx, "#", mn, &val, mx, step, inc);
    lua_pushnumber(L, (lua_Number)val);
    return 1;
}
static int lua_ui_text_row(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    const char *val = luaL_optstring(L, 2, "");
    int max = (int)luaL_optinteger(L, 3, 128);
    if (max < 1) max = 1;
    if (max > 1024) max = 1024;
    if (!g_lua.ui_ctx) { lua_pushstring(L, val); return 1; }
    char buf[1025];
    snprintf(buf, sizeof buf, "%s", val);
    int len = (int)strlen(buf);
    if (len > max) { len = max; buf[len] = 0; }
    nk_layout_row_dynamic(g_lua.ui_ctx, 24, 2);
    nk_label(g_lua.ui_ctx, label, NK_TEXT_LEFT);
    nk_edit_string(g_lua.ui_ctx, NK_EDIT_FIELD, buf, &len, max, nk_filter_default);
    if (len < 0) len = 0;
    if (len > max) len = max;
    buf[len] = 0;
    lua_pushstring(L, buf);
    return 1;
}
static int lua_ui_slider_float_row(lua_State *L) {
    if (!g_lua.ui_ctx) { lua_pushnumber(L, luaL_optnumber(L, 2, 0)); return 1; }
    const char *label = luaL_checkstring(L, 1);
    float val = (float)luaL_checknumber(L, 2);
    float mn = (float)luaL_checknumber(L, 3), mx = (float)luaL_checknumber(L, 4);
    float step = (float)luaL_optnumber(L, 5, 0.01);
    nk_layout_row_dynamic(g_lua.ui_ctx, 24, 2);
    nk_label(g_lua.ui_ctx, label, NK_TEXT_LEFT);
    nk_slider_float(g_lua.ui_ctx, mn, &val, mx, step);
    lua_pushnumber(L, (lua_Number)val);
    return 1;
}

/* ---- mod registration / loading ---------------------------------------- */
static int lua_ml_register(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushvalue(L, 1);
    if (g_lua.pending_def_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, g_lua.pending_def_ref);
    g_lua.pending_def_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return 0;
}

static void mad2_lua_report(lua_State *L, const char *id, const char *what) {
    const char *msg = lua_tostring(L, -1);
    mad2_lua_logf("%s: %s: %s\n", id, what, msg ? msg : "?");
    lua_pop(L, 1);
}

typedef struct { unsigned long handle; int fn_ref; int mod_index; } Mad2LuaSubSnap;
static int mad2_lua_snap_subs(const char *event, Mad2LuaSubSnap *out, int max) {
    int n = 0;
    for (int i = 0; i < g_lua.nesubs && n < max; i++) {
        if (strcmp(g_lua.esubs[i].event, event)) continue;
        out[n].handle = g_lua.esubs[i].handle;
        out[n].fn_ref = g_lua.esubs[i].fn_ref;
        out[n].mod_index = g_lua.esubs[i].mod_index;
        n++;
    }
    return n;
}
static int mad2_lua_sub_alive(unsigned long handle) {
    for (int i = 0; i < g_lua.nesubs; i++)
        if (g_lua.esubs[i].handle == handle) return 1;
    return 0;
}
static int mad2_lua_sub_owner_active(int owner) {
    if (owner < 0) return 1;
    return owner < g_lua.nmods && g_lua.mods[owner].enabled && g_lua.mods[owner].loaded;
}
static void mad2_lua_event_error(lua_State *L, int owner, const char *event) {
    if (owner >= 0 && owner < g_lua.nmods) {
        Mad2LuaMod *m = &g_lua.mods[owner];
        char what[MAD2_LUA_EVENT_NAME + 16];
        snprintf(what, sizeof what, "event %s", event);
        mad2_lua_report(L, m->id, what);
        if (++m->errors >= 3) { m->enabled = 0; mad2_lua_clear_overrides_for_mod((int)(m - g_lua.mods)); mad2_fx_unregister_owner(m->id, 0, 0); mad2_lua_logf("%s disabled after repeated errors\n", m->id); }
    } else {
        const char *msg = lua_tostring(L, -1);
        mad2_lua_logf("event %s: %s\n", event, msg ? msg : "?");
        lua_pop(L, 1);
    }
}
static void mad2_lua_deliver_one_event(lua_State *L, const Mad2LuaEventRec *ev) {
    Mad2LuaSubSnap snap[MAD2_LUA_MAX_EVENT_SUBS];
    int n = mad2_lua_snap_subs(ev->name, snap, MAD2_LUA_MAX_EVENT_SUBS);
    for (int k = 0; k < n; k++) {
        if (!mad2_lua_sub_alive(snap[k].handle)) continue;
        int owner = snap[k].mod_index;
        if (!mad2_lua_sub_owner_active(owner)) continue;
        int top = lua_gettop(L);
        int prev = g_lua.current_mod_index;
        g_lua.current_mod_index = owner;
        lua_rawgeti(L, LUA_REGISTRYINDEX, snap[k].fn_ref);
        lua_pushstring(L, ev->data);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) mad2_lua_event_error(L, owner, ev->name);
        lua_settop(L, top);
        g_lua.current_mod_index = prev;
    }
}
static void mad2_lua_deliver_events(lua_State *L) {
    if (!L) return;
    Mad2LuaEventRec *copy = NULL;
    unsigned count = 0;
    unsigned long last_seq = 0;
    pthread_mutex_lock(&g_lua_ev_mu);
    unsigned total = g_lua_ev_count;
    unsigned oldest = (g_lua_ev_head + MAD2_LUA_EVENT_RING - total) % MAD2_LUA_EVENT_RING;
    unsigned first = total;
    if (total) {
        for (unsigned i = 0; i < total; i++) {
            if (g_lua_ev_ring[(oldest + i) % MAD2_LUA_EVENT_RING].seq > g_lua_ev_delivered_seq) { first = i; break; }
        }
        last_seq = g_lua_ev_ring[(oldest + total - 1) % MAD2_LUA_EVENT_RING].seq;
    }
    if (first < total) {
        count = total - first;
        copy = (Mad2LuaEventRec *)malloc(count * sizeof *copy);
        if (copy) {
            for (unsigned i = 0; i < count; i++)
                copy[i] = g_lua_ev_ring[(oldest + first + i) % MAD2_LUA_EVENT_RING];
        }
    }
    if (last_seq > g_lua_ev_delivered_seq) g_lua_ev_delivered_seq = last_seq;
    pthread_mutex_unlock(&g_lua_ev_mu);
    if (!copy) return;
    int prev = g_lua.current_mod_index;
    for (unsigned i = 0; i < count; i++) mad2_lua_deliver_one_event(L, &copy[i]);
    g_lua.current_mod_index = prev;
    free(copy);
}
static int mad2_lua_dispatch_emit(lua_State *L, const char *event, int first_arg) {
    if (g_lua.emit_depth >= MAD2_LUA_EMIT_MAX_DEPTH) {
        mad2_lua_logf("emit depth limit reached for event '%s'\n", event);
        return 0;
    }
    int top = lua_gettop(L);
    int nargs = top - (first_arg - 1);
    if (nargs < 0) nargs = 0;
    Mad2LuaSubSnap snap[MAD2_LUA_MAX_EVENT_SUBS];
    int n = mad2_lua_snap_subs(event, snap, MAD2_LUA_MAX_EVENT_SUBS);
    int called = 0;
    g_lua.emit_depth++;
    for (int k = 0; k < n; k++) {
        if (!mad2_lua_sub_alive(snap[k].handle)) continue;
        int owner = snap[k].mod_index;
        if (!mad2_lua_sub_owner_active(owner)) continue;
        int prev = g_lua.current_mod_index;
        g_lua.current_mod_index = owner;
        lua_rawgeti(L, LUA_REGISTRYINDEX, snap[k].fn_ref);
        for (int a = 0; a < nargs; a++) lua_pushvalue(L, first_arg + a);
        if (lua_pcall(L, nargs, 0, 0) != LUA_OK) mad2_lua_event_error(L, owner, event);
        called++;
        lua_settop(L, top);
        g_lua.current_mod_index = prev;
    }
    g_lua.emit_depth--;
    lua_settop(L, top);
    return called;
}

static void mad2_lua_add_page(lua_State *L, int tblidx, int modidx, const char *default_title) {
    if (g_lua.npages >= MAD2_LUA_MAX_PAGES) return;
    tblidx = lua_absindex(L, tblidx);
    if (lua_isfunction(L, tblidx)) {
        lua_pushvalue(L, tblidx);
        int ref = luaL_ref(L, LUA_REGISTRYINDEX);
        Mad2LuaPage *p = &g_lua.pages[g_lua.npages++];
        snprintf(p->title, sizeof p->title, "%s", default_title);
        p->fn_ref = ref; p->mod_index = modidx;
        return;
    }
    if (!lua_istable(L, tblidx)) return;
    lua_getfield(L, tblidx, "title");
    const char *title = lua_isstring(L, -1) ? lua_tostring(L, -1) : default_title;
    char tbuf[64];
    snprintf(tbuf, sizeof tbuf, "%s", title ? title : default_title);
    lua_pop(L, 1);
    lua_getfield(L, tblidx, "render");
    if (!lua_isfunction(L, -1)) { lua_pop(L, 1); return; }
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    Mad2LuaPage *p = &g_lua.pages[g_lua.npages++];
    snprintf(p->title, sizeof p->title, "%s", tbuf);
    p->fn_ref = ref; p->mod_index = modidx;
}

/* ---- enable/disable persistence (mods/data/enabled_mods.txt) -----------
 * Mods are off until switched on, here or in the launcher (which writes the same file, one id per line). A mod that is off is only listed: its script never runs.
 * MAD2_MODS_ENABLE=all or id,id,... overrides the file for one run (level mods with a companion mod, tests); nothing is saved then. */
static int mad2_lua_enabled_index(const char *id) {
    if (!id) return -1;
    for (int i = 0; i < g_lua.nenabled; i++)
        if (!strcmp(g_lua.enabled_ids[i], id)) return i;
    return -1;
}
static int mad2_lua_is_enabled_id(const char *id) {
    const char *e = getenv("MAD2_MODS_ENABLE");
    if (e && *e) { if (!strcmp(e, "all")) return 1; size_t n = strlen(id); for (const char *p = e; (p = strstr(p, id)); p += n) if ((p == e || p[-1] == ',') && (!p[n] || p[n] == ',')) return 1; return 0; }
    return mad2_lua_enabled_index(id) >= 0;
}
static void mad2_lua_set_enabled_id(const char *id, int on) {
    if (!id || !*id) return;
    int idx = mad2_lua_enabled_index(id);
    if (on) {
        if (idx >= 0) return;
        if (g_lua.nenabled >= MAD2_LUA_MAX_ENABLED) return;
        snprintf(g_lua.enabled_ids[g_lua.nenabled], sizeof g_lua.enabled_ids[0], "%s", id);
        g_lua.nenabled++;
    } else if (idx >= 0) {
        for (int i = idx; i + 1 < g_lua.nenabled; i++)
            memcpy(g_lua.enabled_ids[i], g_lua.enabled_ids[i + 1], sizeof g_lua.enabled_ids[0]);
        g_lua.nenabled--;
    }
}
static void mad2_lua_load_enabled(void) {
    char path[1500];
    snprintf(path, sizeof path, "%s/enabled_mods.txt", g_lua.data_dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ' || line[n - 1] == '\t')) line[--n] = 0;
        if (n && line[0] != '#') mad2_lua_set_enabled_id(line, 1);
    }
    fclose(f);
}
static void mad2_lua_save_enabled(void) {
    const char *e = getenv("MAD2_MODS_ENABLE"); if (e && *e) return;
    char path[1500], tmp[1600];
    snprintf(path, sizeof path, "%s/enabled_mods.txt", g_lua.data_dir);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) { mad2_lua_logf("cannot write %s\n", tmp); return; }
    for (int i = 0; i < g_lua.nenabled; i++) fprintf(f, "%s\n", g_lua.enabled_ids[i]);
    fclose(f);
    rename(tmp, path);
}

/* ---- mod loading / reloading ------------------------------------------- */
static void mad2_lua_clear_pages_for_mod(lua_State *L, int mi) {
    int w = 0;
    for (int i = 0; i < g_lua.npages; i++) {
        if (g_lua.pages[i].mod_index == mi) {
            if (g_lua.pages[i].fn_ref != LUA_NOREF && L) luaL_unref(L, LUA_REGISTRYINDEX, g_lua.pages[i].fn_ref);
            g_lua.pages[i].fn_ref = LUA_NOREF;
        } else {
            if (w != i) g_lua.pages[w] = g_lua.pages[i];
            w++;
        }
    }
    g_lua.npages = w;
}
static void mad2_lua_clear_subs_for_mod(lua_State *L, int mi) {
    if (mi < 0) return;
    int w = 0;
    for (int i = 0; i < g_lua.nesubs; i++) {
        Mad2LuaEventSub *s = &g_lua.esubs[i];
        if (!s->persistent && s->mod_index == mi) {
            if (s->fn_ref != LUA_NOREF && L) luaL_unref(L, LUA_REGISTRYINDEX, s->fn_ref);
        } else {
            if (w != i) g_lua.esubs[w] = *s;
            w++;
        }
    }
    g_lua.nesubs = w;
}
static void mad2_lua_clear_overrides_for_mod(int mi) {
    mad2_fx_clear(mi);
    if (mi >= 0 && mi < g_lua.nmods) { mad2_lr_close_owner(g_lua.mods[mi].id); mad2_net_close_owner(g_lua.mods[mi].id); mad2_web_close_owner(g_lua.mods[mi].id); }
    if (mi < 0) return;
    int w = 0;
    for (int i = 0; i < g_lua.niovs; i++) {
        Mad2LuaInputOverrideReg *r = &g_lua.iovs[i];
        if (!r->persistent && r->mod_index == mi) {
            mad2_xi_remove_override(r->handle);
        } else {
            if (w != i) g_lua.iovs[w] = *r;
            w++;
        }
    }
    g_lua.niovs = w;
}
static void mad2_lua_unload_slot(lua_State *L, int mi, unsigned keep_ach_lo, unsigned keep_ach_hi, unsigned keep_fx_lo, unsigned keep_fx_hi) {
    if (mi < 0 || mi >= g_lua.nmods) return;
    Mad2LuaMod *m = &g_lua.mods[mi];
    mad2_ach_unload_mod(m->id, keep_ach_lo, keep_ach_hi);
    mad2_fx_unregister_owner(m->id, keep_fx_lo, keep_fx_hi);
    if (L) {
        if (m->ref_unload != LUA_NOREF) {          /* its last word: what it changed in the game's memory goes back */
            int prev = g_lua.current_mod_index; g_lua.current_mod_index = mi; lua_rawgeti(L, LUA_REGISTRYINDEX, m->ref_unload);
            if (lua_pcall(L, 0, 0, 0) != LUA_OK) mad2_lua_report(L, m->id, "on_unload");
            g_lua.current_mod_index = prev; luaL_unref(L, LUA_REGISTRYINDEX, m->ref_unload);
        }
        if (m->ref_init != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, m->ref_init);
        if (m->ref_frame != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, m->ref_frame);
        if (m->ref_hud != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, m->ref_hud);
    }
    mad2_ach_unload_mod(m->id, keep_ach_lo, keep_ach_hi);
    mad2_fx_unregister_owner(m->id, keep_fx_lo, keep_fx_hi);
    m->ref_init = m->ref_frame = m->ref_hud = m->ref_unload = LUA_NOREF;
    mad2_lua_clear_pages_for_mod(L, mi);
    mad2_lua_clear_subs_for_mod(L, mi);
    mad2_lua_clear_overrides_for_mod(mi);
    m->loaded = 0;
    m->enabled = 0;
    m->errors = 0;
}
static void mad2_lua_run_init(lua_State *L, Mad2LuaMod *m) {
    if (!L || !m || m->ref_init == LUA_NOREF) return;
    int prev_mod = g_lua.current_mod_index;
    g_lua.current_mod_index = (int)(m - g_lua.mods);
    lua_rawgeti(L, LUA_REGISTRYINDEX, m->ref_init);
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        mad2_lua_report(L, m->id, "init");
        m->errors++;
    }
    g_lua.current_mod_index = prev_mod;
}

/* Install a valid mod definition table into slot mi (or append when mi < 0). */
static void mad2_lua_install_def(lua_State *L, int def_ref, int mi, const char *stem, int enable, int run_init, unsigned keep_ach_lo, unsigned keep_ach_hi, unsigned keep_fx_lo, unsigned keep_fx_hi) {
    if (mi < 0) {
        if (g_lua.nmods >= MAD2_LUA_MAX_MODS) { luaL_unref(L, LUA_REGISTRYINDEX, def_ref); return; }
        mi = g_lua.nmods;
        g_lua.nmods = mi + 1;
    } else if (mi >= g_lua.nmods) {
        luaL_unref(L, LUA_REGISTRYINDEX, def_ref);
        return;
    }
    Mad2LuaMod *m = &g_lua.mods[mi];
    if (m->loaded) mad2_lua_unload_slot(L, mi, keep_ach_lo, keep_ach_hi, keep_fx_lo, keep_fx_hi);
    memset(m, 0, sizeof *m);
    m->ref_init = m->ref_frame = m->ref_hud = m->ref_unload = LUA_NOREF;

    lua_rawgeti(L, LUA_REGISTRYINDEX, def_ref);
    int top = lua_gettop(L);
    lua_getfield(L, -1, "id");
    snprintf(m->id, sizeof m->id, "%s", lua_isstring(L, -1) ? lua_tostring(L, -1) : stem);
    lua_pop(L, 1);
    lua_getfield(L, -1, "name");
    snprintf(m->name, sizeof m->name, "%s", lua_isstring(L, -1) ? lua_tostring(L, -1) : m->id);
    lua_pop(L, 1);
    snprintf(m->file, sizeof m->file, "%s.lua", stem);

    lua_getfield(L, -1, "init");
    if (lua_isfunction(L, -1)) m->ref_init = luaL_ref(L, LUA_REGISTRYINDEX); else lua_pop(L, 1);
    lua_getfield(L, -1, "on_frame");
    if (lua_isfunction(L, -1)) m->ref_frame = luaL_ref(L, LUA_REGISTRYINDEX); else lua_pop(L, 1);
    lua_getfield(L, -1, "on_hud");
    if (lua_isfunction(L, -1)) m->ref_hud = luaL_ref(L, LUA_REGISTRYINDEX); else lua_pop(L, 1);
    lua_getfield(L, -1, "on_unload");
    if (lua_isfunction(L, -1)) m->ref_unload = luaL_ref(L, LUA_REGISTRYINDEX); else lua_pop(L, 1);

    lua_getfield(L, -1, "page");
    if (!lua_isnil(L, -1)) mad2_lua_add_page(L, -1, mi, m->name);
    lua_pop(L, 1);
    lua_getfield(L, -1, "pages");
    if (lua_istable(L, -1)) {
        lua_Integer n = (lua_Integer)luaL_len(L, -1);
        for (lua_Integer i = 1; i <= n; i++) {
            lua_rawgeti(L, -1, i);
            mad2_lua_add_page(L, -1, mi, m->name);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);

    lua_settop(L, top - 1);
    luaL_unref(L, LUA_REGISTRYINDEX, def_ref);
    m->loaded = 1;
    m->enabled = enable ? 1 : 0;
    if (run_init && m->enabled) mad2_lua_run_init(L, m);
}

static void mad2_lua_text_field(const char *text, const char *key, char *out, size_t n);

/* Load/execute a .lua file into a new registry ref; returns 1 on success. */
static int mad2_lua_exec_file(lua_State *L, const char *path, const char *stem, int *out_def_ref) {
    *out_def_ref = LUA_NOREF;
    FILE *f = fopen(path, "rb");
    if (!f) { mad2_lua_logf("cannot open %s\n", path); return 0; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > (4 << 20)) { fclose(f); mad2_lua_logf("%s: bad size\n", path); return 0; }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return 0; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = 0;
    char owner_id[64]; snprintf(owner_id, sizeof owner_id, "%s", stem);
    mad2_lua_text_field(buf, "id", owner_id, sizeof owner_id);
    int base = lua_gettop(L);
    int lr = luaL_loadbufferx(L, buf, got, path, "t");
    free(buf);
    if (lr != LUA_OK) { mad2_lua_report(L, stem, "load"); lua_settop(L, base); return 0; }
    g_lua.pending_def_ref = LUA_NOREF;
    char prev_owner[64]; snprintf(prev_owner, sizeof prev_owner, "%s", g_lua.file_owner);
    int prev_mod = g_lua.current_mod_index;
    snprintf(g_lua.file_owner, sizeof g_lua.file_owner, "%s", owner_id);
    g_lua.current_mod_index = -1;
    int rc = lua_pcall(L, 0, 1, 0);
    snprintf(g_lua.file_owner, sizeof g_lua.file_owner, "%s", prev_owner);
    g_lua.current_mod_index = prev_mod;
    if (rc != LUA_OK) { mad2_lua_report(L, stem, "run"); lua_settop(L, base); return 0; }
    int def_ref = g_lua.pending_def_ref;
    g_lua.pending_def_ref = LUA_NOREF;
    if (def_ref == LUA_NOREF) {
        if (lua_gettop(L) > base && lua_istable(L, -1)) {
            lua_pushvalue(L, -1);
            def_ref = luaL_ref(L, LUA_REGISTRYINDEX);
        } else {
            mad2_lua_logf("%s: script did not return a mod table or call modloader.register()\n", stem);
            lua_settop(L, base);
            return 0;
        }
    }
    lua_settop(L, base);
    *out_def_ref = def_ref;
    return 1;
}

/* id = "..." / name = "..." of a mod's table, read from its text without running it */
static void mad2_lua_text_field(const char *text, const char *key, char *out, size_t n) {
    size_t kl = strlen(key);
    for (const char *p = text; (p = strstr(p, key)); p += kl) {
        const char *q = p + kl;
        if (p > text && (isalnum((unsigned char)p[-1]) || p[-1] == '_' || p[-1] == '.')) continue;
        while (*q == ' ' || *q == '\t') q++;
        if (*q++ != '=') continue;
        while (*q == ' ' || *q == '\t') q++;
        if (*q != '"' && *q != '\'') continue;
        const char *e = strchr(q + 1, *q); if (!e || (size_t)(e - q) > n) continue;
        snprintf(out, n, "%.*s", (int)(e - q - 1), q + 1); return;
    }
}
static void mad2_lua_load_file(lua_State *L, const char *path, const char *stem) {
    if (g_lua.nmods >= MAD2_LUA_MAX_MODS) return;
    char id[64], name[96]; snprintf(id, sizeof id, "%s", stem);
    char *text = calloc(1, 65537); FILE *f = text ? fopen(path, "rb") : NULL;
    if (f) { size_t got = fread(text, 1, 65536, f); text[got] = 0; fclose(f); mad2_lua_text_field(text, "id", id, sizeof id); }
    snprintf(name, sizeof name, "%s", id); if (text) mad2_lua_text_field(text, "name", name, sizeof name);
    free(text);
    if (!mad2_lua_is_enabled_id(id)) {      /* only an entry in the list */
        Mad2LuaMod *m = &g_lua.mods[g_lua.nmods++]; memset(m, 0, sizeof *m); m->ref_init = m->ref_frame = m->ref_hud = m->ref_unload = LUA_NOREF;
        snprintf(m->id, sizeof m->id, "%s", id); snprintf(m->name, sizeof m->name, "%s", name); snprintf(m->file, sizeof m->file, "%s.lua", stem);
        return;
    }
    int def_ref = LUA_NOREF, mi = g_lua.nmods;
    unsigned ach_before = mad2_ach_stamp(); unsigned fx_before = mad2_fx_stamp(); long long net_before = mad2_net_stamp(); long long web_before = mad2_web_stamp(); long long lr_before = mad2_lr_stamp();
    if (!mad2_lua_exec_file(L, path, stem, &def_ref)) { mad2_ach_unload_mod(id, 0, ach_before); mad2_fx_rollback_stamp(fx_before, mad2_fx_stamp()); mad2_net_rollback_after(net_before); mad2_web_rollback_after(web_before); mad2_lr_rollback_after(lr_before); return; }
    mad2_lua_install_def(L, def_ref, -1, stem, 0, 0, 0, 0, 0, 0);
    Mad2LuaMod *m = &g_lua.mods[mi];
    m->enabled = 1;
    mad2_lua_run_init(L, m);
    mad2_lua_logf("loaded %s (%s) [%s]\n", m->id, m->name, m->file);
}

static void mad2_lua_stem_from_file(const char *file, char *stem, size_t n) {
    snprintf(stem, n, "%s", file ? file : "");
    size_t l = strlen(stem);
    if (l >= 4 && !strcasecmp(stem + l - 4, ".lua")) stem[l - 4] = 0;
}

/* Re-read the mod's .lua file from disk and replace its definition in slot mi.
 * Keeps the previous definition if loading/executing the new file fails. */
static int mad2_lua_reload_slot(int mi, int enable, int run_init) {
    if (!g_lua.L || mi < 0 || mi >= g_lua.nmods) return 0;
    Mad2LuaMod *m = &g_lua.mods[mi];
    char stem[128], path[1500];
    mad2_lua_stem_from_file(m->file, stem, sizeof stem);
    if (!stem[0]) snprintf(stem, sizeof stem, "%s", m->id);
    snprintf(path, sizeof path, "%s/%s.lua", g_lua.mods_dir, stem);
    int def_ref = LUA_NOREF;
    unsigned ach_before = mad2_ach_stamp(), fx_before = mad2_fx_stamp(); long long net_before = mad2_net_stamp(), web_before = mad2_web_stamp(), lr_before = mad2_lr_stamp();
    if (!mad2_lua_exec_file(g_lua.L, path, stem, &def_ref)) { mad2_fx_rollback_stamp(fx_before, mad2_fx_stamp()); mad2_net_rollback_after(net_before); mad2_web_rollback_after(web_before); mad2_lr_rollback_after(lr_before); return 0; }
    unsigned ach_after = mad2_ach_stamp(), fx_after = mad2_fx_stamp();
    mad2_lua_install_def(g_lua.L, def_ref, mi, stem, enable, run_init, ach_before, ach_after, fx_before, fx_after);
    return 1;
}

static int mad2_lua_mod_set_enabled(int mi, int enable) {
    if (mi < 0 || mi >= g_lua.nmods) return 0;
    Mad2LuaMod *m = &g_lua.mods[mi];
    if (enable) {
        if (m->enabled && m->loaded) return 1;
        char old_id[64];
        snprintf(old_id, sizeof old_id, "%s", m->id);
        if (!mad2_lua_reload_slot(mi, 1, 1)) return 0;
        mad2_lua_set_enabled_id(old_id, 0);
        mad2_lua_set_enabled_id(g_lua.mods[mi].id, 1);
        mad2_lua_save_enabled();
        mad2_lua_logf("%s enabled (live reloaded)\n", g_lua.mods[mi].id);
        return 1;
    } else {
        char id[64];
        snprintf(id, sizeof id, "%s", m->id);
        if (m->loaded && g_lua.L) mad2_lua_unload_slot(g_lua.L, mi, 0, 0, 0, 0);
        else { m->enabled = 0; mad2_lua_clear_pages_for_mod(g_lua.L, mi); }
        mad2_lua_set_enabled_id(id, 0);
        mad2_lua_save_enabled();
        mad2_lua_logf("%s disabled (live unloaded)\n", id);
        return 0;
    }
}
static int mad2_lua_mod_reload(int mi) {
    if (mi < 0 || mi >= g_lua.nmods) return 0;
    Mad2LuaMod *m = &g_lua.mods[mi];
    int en = (m->enabled && m->loaded) ? 1 : 0;
    if (!en) return 1;      /* off: read from disk when it is switched on */
    if (!mad2_lua_reload_slot(mi, en, en)) {
        mad2_lua_logf("%s reload failed (kept previous)\n", m->id);
        return 0;
    }
    mad2_lua_logf("%s reloaded (%s) [%s]\n", g_lua.mods[mi].id, en ? "enabled" : "disabled", g_lua.mods[mi].name);
    return 1;
}
static int mad2_lua_mods_reload_all(void) {
    int ok = 0, total = g_lua.nmods;
    for (int i = 0; i < total; i++) {
        Mad2LuaMod *m = &g_lua.mods[i];
        int en = (m->enabled && m->loaded) ? 1 : 0;
        if (!en || mad2_lua_reload_slot(i, en, en)) ok++;
        else mad2_lua_logf("%s reload failed (kept previous)\n", m->id);
    }
    mad2_lua_logf("reloaded %d/%d mod(s)\n", ok, total);
    return ok;
}
static int mad2_lua_mods_set_all(int enable) {
    int total = g_lua.nmods, changed = 0;
    for (int i = 0; i < total; i++) {
        Mad2LuaMod *m = &g_lua.mods[i];
        if (enable) {
            if (!(m->enabled && m->loaded)) { mad2_lua_mod_set_enabled(i, 1); changed++; }
        } else {
            if (m->enabled || m->loaded) { mad2_lua_mod_set_enabled(i, 0); changed++; }
        }
    }
    return changed;
}

/* ---- callbacks --------------------------------------------------------- */
static void mad2_lua_call_frame(lua_State *L, Mad2LuaMod *m, double dt) {
    if (!m->enabled || !m->loaded || m->ref_frame == LUA_NOREF) return;
    int prev = g_lua.current_mod_index;
    g_lua.current_mod_index = (int)(m - g_lua.mods);
    lua_rawgeti(L, LUA_REGISTRYINDEX, m->ref_frame);
    lua_pushnumber(L, (lua_Number)dt);
    if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
        mad2_lua_report(L, m->id, "on_frame");
        if (++m->errors >= 3) { m->enabled = 0; mad2_lua_clear_overrides_for_mod((int)(m - g_lua.mods)); mad2_fx_unregister_owner(m->id, 0, 0); mad2_lua_logf("%s disabled after repeated errors\n", m->id); }
    }
    g_lua.current_mod_index = prev;
}
static void mad2_lua_call_hud(lua_State *L, Mad2LuaMod *m) {
    if (!m->enabled || !m->loaded || m->ref_hud == LUA_NOREF) return;
    int prev = g_lua.current_mod_index;
    g_lua.current_mod_index = (int)(m - g_lua.mods);
    lua_rawgeti(L, LUA_REGISTRYINDEX, m->ref_hud);
    lua_rawgeti(L, LUA_REGISTRYINDEX, g_lua.hud_table_ref);
    lua_pushinteger(L, g_lua.dev_w);
    lua_pushinteger(L, g_lua.dev_h);
    if (lua_pcall(L, 3, 0, 0) != LUA_OK) {
        mad2_lua_report(L, m->id, "on_hud");
        if (++m->errors >= 3) { m->enabled = 0; mad2_lua_clear_overrides_for_mod((int)(m - g_lua.mods)); mad2_fx_unregister_owner(m->id, 0, 0); mad2_lua_logf("%s disabled after repeated errors\n", m->id); }
    }
    g_lua.current_mod_index = prev;
}

static void lua_on_frame(u32 dev, u32 w, u32 h, double dt);
static void mad2_lua_on_frame(u32 dev, u32 w, u32 h, double dt) {
    double wh = wh_in(), d3d = mad2_where.d3d; lua_on_frame(dev, w, h, dt);
    wh_out(WH_MODS, wh); mad2_where.t[WH_MODS] -= mad2_where.d3d - d3d;   /* (their drawing counts as Direct3D's) */
}
static void lua_on_frame(u32 dev, u32 w, u32 h, double dt) {
    if (!g_lua.loaded || !g_lua.L) return;
    lua_State *L = g_lua.L;
    if (dev) { g_lua.dev = dev; if (w && h) { g_lua.dev_w = (int)w; g_lua.dev_h = (int)h; } }
    mad2_lua_deliver_events(L);
    for (int i = 0; i < g_lua.nmods; i++) mad2_lua_call_frame(L, &g_lua.mods[i], dt);
    int any_hud = 0;
    for (int i = 0; i < g_lua.nmods; i++)
        if (g_lua.mods[i].enabled && g_lua.mods[i].loaded && g_lua.mods[i].ref_hud != LUA_NOREF) { any_hud = 1; break; }
    if (!any_hud || !g_lua.dev) return;
    int top = lua_gettop(L);
    Mad2LuaHudState st;
    mad2_lua_begin_hud(g_lua.dev, g_lua.dev_w ? g_lua.dev_w : (int)w, g_lua.dev_h ? g_lua.dev_h : (int)h, &st);
    g_lua.in_hud_draw = 1;
    for (int i = 0; i < g_lua.nmods; i++) mad2_lua_call_hud(L, &g_lua.mods[i]);
    g_lua.in_hud_draw = 0;
    mad2_lua_end_hud(g_lua.dev, &st);
    lua_settop(L, top);
}

static int mad2_lua_page_active(int i) {
    if (i < 0 || i >= g_lua.npages) return 0;
    int mi = g_lua.pages[i].mod_index;
    return mi >= 0 && mi < g_lua.nmods && g_lua.mods[mi].enabled && g_lua.mods[mi].loaded;
}
static int mad2_lua_page_count(void) { return g_lua.loaded ? g_lua.npages : 0; }
static const char *mad2_lua_page_title(int i) {
    if (i < 0 || i >= g_lua.npages) return "";
    return g_lua.pages[i].title;
}
static int mad2_lua_page_find(const char *title) {
    if (!title) return -1;
    for (int i = 0; i < g_lua.npages; i++)
        if (mad2_lua_page_active(i) && !strcmp(g_lua.pages[i].title, title)) return i;
    return -1;
}
static void mad2_lua_page_render(int i, struct nk_context *ctx) {
    if (!g_lua.loaded || !g_lua.L || !mad2_lua_page_active(i)) return;
    lua_State *L = g_lua.L;
    int top = lua_gettop(L);
    int prev = g_lua.current_mod_index;
    int mi = g_lua.pages[i].mod_index;
    g_lua.current_mod_index = (mi >= 0 && mi < g_lua.nmods) ? mi : -1;
    g_lua.ui_ctx = ctx;
    lua_rawgeti(L, LUA_REGISTRYINDEX, g_lua.pages[i].fn_ref);
    lua_rawgeti(L, LUA_REGISTRYINDEX, g_lua.ui_table_ref);
    if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
        mad2_lua_report(L, (mi >= 0 && mi < g_lua.nmods) ? g_lua.mods[mi].id : "page", "page");
    }
    g_lua.ui_ctx = NULL;
    g_lua.current_mod_index = prev;
    lua_settop(L, top);
}
static int mad2_lua_mod_count(void) { return g_lua.loaded ? g_lua.nmods : 0; }
static const char *mad2_lua_mod_id(int i) {
    if (i < 0 || i >= g_lua.nmods) return "";
    return g_lua.mods[i].id;
}
static const char *mad2_lua_mod_name(int i) {
    if (i < 0 || i >= g_lua.nmods) return "";
    return g_lua.mods[i].name;
}
static int mad2_lua_mod_enabled(int i) {
    if (i < 0 || i >= g_lua.nmods) return 0;
    return g_lua.mods[i].enabled && g_lua.mods[i].loaded ? 1 : 0;
}
static int mad2_lua_mod_errors(int i) {
    if (i < 0 || i >= g_lua.nmods) return 0;
    return g_lua.mods[i].errors;
}
static const char *mad2_lua_mods_dir(void) { return g_lua.mods_dir; }
static void mad2_lua_on_device(u32 dev, u32 w, u32 h) {
    if (g_lua.dev && g_lua.dev != dev) mad2_lua_release_textures();
    g_lua.dev = dev;
    if (w && h) { g_lua.dev_w = (int)w; g_lua.dev_h = (int)h; }
}
static void mad2_lua_on_reset_before(u32 dev) { (void)dev; mad2_lua_release_textures(); }
static void mad2_lua_on_reset_after(u32 dev, u32 w, u32 h) {
    g_lua.dev = dev;
    if (w && h) { g_lua.dev_w = (int)w; g_lua.dev_h = (int)h; }
}

static void mad2_lua_ach_open(lua_State *L);      /* native_achievements.h */
static int lua_hud_write(lua_State *L), lua_hud_write_size(lua_State *L);      /* native_achievements.h: smooth letters */
static void mad2_lua_doors_open(lua_State *L);      /* native_doors.h: vars, objects, modloader.save_slot, change_level */
static void mad2_lua_rh_open(lua_State *L);      /* native_romhack.h */
/* ---- init -------------------------------------------------------------- */
static const luaL_Reg mad2_lua_mem_funcs[] = {
    {"read_u8", lua_mem_read_u8}, {"read_u16", lua_mem_read_u16}, {"read_i16", lua_mem_read_i16},
    {"read_u32", lua_mem_read_u32}, {"read_i32", lua_mem_read_i32}, {"read_float", lua_mem_read_float},
    {"write_u8", lua_mem_write_u8}, {"write_u16", lua_mem_write_u16}, {"write_u32", lua_mem_write_u32},
    {"write_i32", lua_mem_write_i32}, {"write_float", lua_mem_write_float},
    {"read_bytes", lua_mem_read_bytes}, {"write_bytes", lua_mem_write_bytes}, {"valid", lua_mem_valid},
    {"read_i8", lua_mem_read_i8}, {"read_double", lua_mem_read_double}, {"write_double", lua_mem_write_double},
    {"read_string", lua_mem_read_string}, {"read_wstring", lua_mem_read_wstring},
    {"follow", lua_mem_follow}, {"alloc", lua_mem_alloc}, {"heap_bounds", lua_mem_heap_bounds},
    {"scan_u32", lua_mem_scan_u32}, {"scan_bytes", lua_mem_scan_bytes}, {"find_bytes", lua_mem_find_bytes},
    {NULL, NULL}
};
static const luaL_Reg mad2_lua_input_funcs[] = {
    {"key_down", lua_input_key_down}, {"gamepad", lua_input_gamepad},
    {"overridden_gamepad", lua_input_overridden_gamepad},
    {"add_override", lua_input_add_override}, {"update_override", lua_input_update_override},
    {"remove_override", lua_input_remove_override}, {NULL, NULL}
};
#include "native_cheatlend.h"
static const luaL_Reg mad2_lua_cv_funcs[] = {
    {"lend", lua_cheatvars_lend}, {"state", lua_cheatvars_state}, {"who", lua_cheatvars_who},
    {"names", lua_cheatvars_names}, {"get", lua_cheatvars_get}, {"found", lua_cheatvars_found},
    {"set", lua_cheatvars_set}, {"count", lua_cheatvars_count}, {NULL, NULL}
};
static int lua_net_connect(lua_State *L) {
    const char *host = luaL_checkstring(L, 1);
    int port = (int)luaL_checkinteger(L, 2);
    const char *owner = mad2_lua_current_mod_id();
    long long id = 0; char err[160] = "";
    if (!mad2_net_open(owner ? owner : "", host, port, &id, err, sizeof err)) {
        lua_pushnil(L); lua_pushstring(L, err); return 2;
    }
    lua_pushinteger(L, (lua_Integer)id);
    return 1;
}
static int lua_net_send(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    size_t len = 0; const char *data = luaL_checklstring(L, 2, &len);
    char err[160] = "";
    if (!mad2_net_send(id, data, len, err, sizeof err)) { lua_pushnil(L); lua_pushstring(L, err); return 2; }
    lua_pushboolean(L, 1);
    return 1;
}
static int lua_net_status(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    char st[16], err[160];
    mad2_net_status(id, st, sizeof st, err, sizeof err);
    lua_pushstring(L, st); lua_pushstring(L, err);
    return 2;
}
static int lua_net_poll(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    lua_newtable(L);
    char *lines[64]; int n = 0;
    for (;;) {
        int got = 0;
        if (!mad2_net_poll(id, lines, 64, &got)) break;
        for (int i = 0; i < got; i++) {
            if (lines[i]) { lua_pushstring(L, lines[i]); free(lines[i]); lua_rawseti(L, -2, ++n); }
        }
        if (got < 64 || n >= 1024) break;
    }
    char st[16], err[160];
    mad2_net_status(id, st, sizeof st, err, sizeof err);
    lua_pushstring(L, st);
    return 2;
}
static int lua_net_close(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    lua_pushboolean(L, mad2_net_close(id));
    return 1;
}
static int lua_net_active(lua_State *L) {
    lua_pushinteger(L, mad2_net_active());
    return 1;
}
static const luaL_Reg mad2_lua_net_funcs[] = {
    {"connect", lua_net_connect}, {"send", lua_net_send}, {"status", lua_net_status},
    {"poll", lua_net_poll}, {"close", lua_net_close}, {"active", lua_net_active}, {NULL, NULL}
};
/* ---- web (HTTP/WebSocket) API; see native_web.h and docs/MODS.md ---- */
static int lua_web_header(const char *name, size_t nl, const char *val, size_t vl) {
    if (!nl || nl > 128 || vl > 4096) return 0;
    for (size_t i = 0; i < nl; i++) {
        unsigned char c = (unsigned char)name[i];
        if (!(isalnum(c) || c == '-' || c == '_' || c == '.')) return 0;
    }
    for (size_t i = 0; i < vl; i++) {
        unsigned char c = (unsigned char)val[i];
        if (c == '\r' || c == '\n' || c == 0 || c == 127) return 0;
    }
    return 1;
}
static int lua_web_build_headers(lua_State *L, int idx, char *out, size_t cap, char *err, size_t errn) {
    out[0] = 0;
    if (lua_isnoneornil(L, idx)) return 1;
    if (!lua_istable(L, idx)) { snprintf(err, errn, "headers must be a table"); return 0; }
    size_t used = 0;
    idx = lua_absindex(L, idx);
    lua_pushnil(L);
    while (lua_next(L, idx)) {
        if (!lua_isstring(L, -2) || !lua_isstring(L, -1)) {
            lua_pop(L, 2); snprintf(err, errn, "header names and values must be strings"); return 0;
        }
        size_t nl = 0, vl = 0;
        const char *name = lua_tolstring(L, -2, &nl);
        const char *val = lua_tolstring(L, -1, &vl);
        if (!lua_web_header(name, nl, val, vl)) {
            lua_pop(L, 2); snprintf(err, errn, "invalid header name or value (CR/LF not allowed)"); return 0;
        }
        if (used + nl + vl + 5 > cap) {
            lua_pop(L, 2); snprintf(err, errn, "headers too large"); return 0;
        }
        memcpy(out + used, name, nl); used += nl; out[used++] = ':'; out[used++] = ' ';
        memcpy(out + used, val, vl); used += vl; out[used++] = '\r'; out[used++] = '\n'; out[used] = 0;
        lua_pop(L, 1);
    }
    return 1;
}
static int lua_http_request(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "url"); const char *url = luaL_checkstring(L, -1);
    lua_getfield(L, 1, "method"); const char *method = lua_isnil(L, -1) ? "GET" : luaL_checkstring(L, -1);
    char hbuf[MAD2_WEB_HTTP_MAX_HDRS + 1], herr[128] = "";
    lua_getfield(L, 1, "headers");
    int hok = lua_web_build_headers(L, lua_gettop(L), hbuf, sizeof hbuf, herr, sizeof herr);
    lua_pop(L, 1);
    if (!hok) { lua_pushnil(L); lua_pushstring(L, herr); return 2; }
    lua_getfield(L, 1, "body");
    size_t blen = 0; const char *body = NULL;
    if (!lua_isnil(L, -1)) body = luaL_checklstring(L, -1, &blen);
    const char *owner = mad2_lua_current_mod_id();
    long long id = 0; char err[200] = "";
    if (!mad2_web_http_open(owner ? owner : "", method, url, hbuf, body, blen, &id, err, sizeof err)) {
        lua_pushnil(L); lua_pushstring(L, err); return 2;
    }
    lua_pushinteger(L, (lua_Integer)id);
    return 1;
}
static int lua_http_poll(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    int done = 0, status = 0; char *body = NULL, *error = NULL;
    int found = mad2_web_http_poll(id, &done, &status, &body, &error);
    if (!found) { free(body); free(error); lua_pushnil(L); lua_pushstring(L, "missing"); return 2; }
    if (!done) { free(body); free(error); lua_pushnil(L); lua_pushstring(L, "pending"); return 2; }
    lua_newtable(L);
    lua_pushinteger(L, status); lua_setfield(L, -2, "status");
    lua_pushstring(L, body ? body : ""); lua_setfield(L, -2, "body");
    lua_pushstring(L, error ? error : ""); lua_setfield(L, -2, "error");
    free(body); free(error);
    return 1;
}
static int lua_http_close(lua_State *L) {
    lua_pushboolean(L, mad2_web_http_close((long long)luaL_checkinteger(L, 1)));
    return 1;
}
static int lua_http_active(lua_State *L) { lua_pushinteger(L, mad2_web_http_active()); return 1; }
static int lua_ws_open(lua_State *L) {
    const char *url = luaL_checkstring(L, 1);
    char hbuf[MAD2_WEB_HTTP_MAX_HDRS + 1], herr[128] = "";
    if (!lua_web_build_headers(L, 2, hbuf, sizeof hbuf, herr, sizeof herr)) {
        lua_pushnil(L); lua_pushstring(L, herr); return 2;
    }
    const char *owner = mad2_lua_current_mod_id();
    long long id = 0; char err[200] = "";
    if (!mad2_web_ws_open(owner ? owner : "", url, hbuf, &id, err, sizeof err)) {
        lua_pushnil(L); lua_pushstring(L, err); return 2;
    }
    lua_pushinteger(L, (lua_Integer)id);
    return 1;
}
static int lua_ws_send(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    size_t len = 0; const char *data = luaL_checklstring(L, 2, &len);
    char err[200] = "";
    if (!mad2_web_ws_send(id, data, len, err, sizeof err)) { lua_pushnil(L); lua_pushstring(L, err); return 2; }
    lua_pushboolean(L, 1);
    return 1;
}
static int lua_ws_poll(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    lua_newtable(L); int n = 0;
    for (int i = 0; i < 64; i++) {
        char *f = mad2_web_ws_take_frame(id);
        if (!f) break;
        lua_pushstring(L, f); lua_rawseti(L, -2, ++n);
        free(f);
    }
    char st[16], err[200];
    int exists = mad2_web_ws_status(id, st, sizeof st, err, sizeof err);
    if (!exists) snprintf(st, sizeof st, "missing");
    lua_pushstring(L, st);
    lua_pushstring(L, err);
    return 3;
}
static int lua_ws_status(lua_State *L) {
    long long id = (long long)luaL_checkinteger(L, 1);
    char st[16], err[200];
    int exists = mad2_web_ws_status(id, st, sizeof st, err, sizeof err);
    if (!exists) snprintf(st, sizeof st, "missing");
    lua_pushboolean(L, exists); lua_pushstring(L, st); lua_pushstring(L, err);
    return 3;
}
static int lua_ws_close(lua_State *L) {
    lua_pushboolean(L, mad2_web_ws_close((long long)luaL_checkinteger(L, 1)));
    return 1;
}
static int lua_ws_active(lua_State *L) { lua_pushinteger(L, mad2_web_ws_active()); return 1; }
static const luaL_Reg mad2_lua_http_funcs[] = {
    {"request", lua_http_request}, {"poll", lua_http_poll}, {"close", lua_http_close},
    {"active", lua_http_active}, {NULL, NULL}
};
static const luaL_Reg mad2_lua_ws_funcs[] = {
    {"open", lua_ws_open}, {"send", lua_ws_send}, {"poll", lua_ws_poll},
    {"status", lua_ws_status}, {"close", lua_ws_close}, {"active", lua_ws_active}, {NULL, NULL}
};
static const luaL_Reg mad2_lua_gfx_funcs[] = {
    {"load", lua_gfx_load}, {"load_image", lua_gfx_load_image}, {"size", lua_gfx_size}, {NULL, NULL}
};
/* fx.set{ {"name", up to 8 numbers}, ... }: the picture filters of this mod until the next call; fx.set{} = none (native_fx.h) */
static int lua_fx_set(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE); int mod = g_lua.current_mod_index; float keep = mad2_time_scale; mad2_fx_clear(mod); mad2_time_scale = keep;
    for (int i = 1, n = (int)lua_rawlen(L, 1); i <= n; i++) {
        float p[8] = {0}; lua_rawgeti(L, 1, i); if (!lua_istable(L, -1)) { lua_pop(L, 1); continue; }
        for (int k = 0; k < 8; k++) { lua_rawgeti(L, -1, k + 2); p[k] = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
        lua_rawgeti(L, -1, 1); const char *s = lua_tostring(L, -1);
        int r = s ? mad2_fx_add(mod, s, p) : -1; if (r) { mad2_fx_clear(mod); return luaL_error(L, r == -2 ? "fx.set: too many filters in the chain (at most 16)" : "fx.set: no filter \"%s\"", s ? s : "?"); } lua_pop(L, 2);
    }
    return 0;
}
static int lua_fx_define(lua_State *L) {
    const char *name = luaL_checkstring(L, 1); size_t len = 0; const char *src = luaL_checklstring(L, 2, &len);
    char err[512]; const char *owner = mad2_lua_current_mod_id();
    if (mad2_fx_define(owner, name, src, len, err, sizeof err)) return luaL_error(L, "fx.define: \"%s\": %s", name, err);
    return 0;
}
static int lua_fx_undefine(lua_State *L) {
    const char *name = luaL_checkstring(L, 1); char err[256]; int r = mad2_fx_undefine(mad2_lua_current_mod_id(), name, err, sizeof err);
    if (r < 0) return luaL_error(L, "fx.undefine: \"%s\": %s", name, err); lua_pushboolean(L, r > 0); return 1;
}
static int lua_fx_names(lua_State *L) {
    lua_newtable(L); int n = 0;
    for (int i = 0; i < FX_N; i++) { lua_pushstring(L, mad2_fx_all[i].name); lua_rawseti(L, -2, ++n); }
    lua_pushstring(L, "hold"); lua_rawseti(L, -2, ++n); lua_pushstring(L, "inside_out"); lua_rawseti(L, -2, ++n);
    for (int i = 0; i < FX_CUSTOM_MAX; i++) if (mad2_fx_custom[i].used) { lua_pushstring(L, mad2_fx_custom[i].name); lua_rawseti(L, -2, ++n); }
    return 1;
}
static const luaL_Reg mad2_lua_fx_funcs[] = { {"set", lua_fx_set}, {"names", lua_fx_names}, {"define", lua_fx_define}, {"undefine", lua_fx_undefine}, {NULL, NULL} };
/* every object of the level trades places with another one of its own script (native_objects.h); done before the next step of the game. Gives how many it were the last time */
static int lua_ml_shuffle_objects(lua_State *L) { mad2_ob.seed = (unsigned)luaL_optinteger(L, 1, rand()); mad2_ob.ask = 1; lua_pushinteger(L, mad2_ob.done); return 1; }
static int lua_ml_in_play(lua_State *L) { lua_pushboolean(L, mad2_in_play()); return 1; }
/* modloader.time_scale(x): the game's time runs x times as fast (0.2 to 4), 1 = as always */
static int lua_ml_time_scale(lua_State *L) { if (!lua_isnoneornil(L, 1)) { float x = (float)luaL_checknumber(L, 1); mad2_time_scale = x < .2f ? .2f : x > 4 ? 4 : x; mad2_fx.scale_mod = g_lua.current_mod_index; } lua_pushnumber(L, mad2_time_scale); return 1; }
/* modloader.files(folder[, recursive]): names in mods/data/folder (or an absolute folder); relative paths use /; the
 * folder is made when it is a relative one that is not there; recursive descends into subfolders (depth 8). */
static void mad2_lua_files_walk(lua_State *L, int tidx, const char *root, const char *rel, int depth, int recursive, int *n) {
    char dir[1500];
    if (rel && *rel) snprintf(dir, sizeof dir, "%s/%s", root, rel); else snprintf(dir, sizeof dir, "%s", root);
    DIR *d = opendir(dir); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && *n < 1000) {
        const char *name = e->d_name; if (name[0] == '.') continue;
        char child[1500];
        int clen = snprintf(child, sizeof child, "%s%s%s", rel && *rel ? rel : "", rel && *rel ? "/" : "", name);
        if (clen < 0 || clen >= (int)sizeof child) continue;
        if (recursive && depth < 8) {
            char full[3100]; struct stat st;
            if (snprintf(full, sizeof full, "%s/%s", root, child) < (int)sizeof full && stat(full, &st) == 0 && S_ISDIR(st.st_mode)) {
                mad2_lua_files_walk(L, tidx, root, child, depth + 1, recursive, n);
                continue;
            }
        }
        lua_pushstring(L, child);
        lua_rawseti(L, tidx, ++(*n));
    }
    closedir(d);
}
static int lua_ml_files(lua_State *L) {
    const char *name = luaL_checkstring(L, 1); char path[1500]; int recursive = lua_toboolean(L, 2);
    int abs = name[0] == '/' || (name[0] && name[1] == ':');
    if (abs) { if (strstr(name, "..") || strlen(name) > 1200) return luaL_error(L, "modloader.files: bad name"); snprintf(path, sizeof path, "%s", name); }
    else { if (strstr(name, "..") || strlen(name) > 200) return luaL_error(L, "modloader.files: bad name"); snprintf(path, sizeof path, "%s/%s", g_lua.data_dir, name); }
    lua_newtable(L); int n = 0; DIR *d = opendir(path);
    if (!d) { if (!abs) mkdir(path, 0755); return 1; }
    closedir(d);
    mad2_lua_files_walk(L, lua_gettop(L), path, "", 0, recursive, &n);
    return 1;
}
static const luaL_Reg mad2_lua_hud_funcs[] = {
    {"rect", lua_hud_rect}, {"outline", lua_hud_outline}, {"image", lua_hud_image},
    {"text", lua_hud_text}, {"text_width", lua_hud_text_width}, {"write", lua_hud_write}, {"write_size", lua_hud_write_size}, {NULL, NULL}
};
static const luaL_Reg mad2_lua_ui_funcs[] = {
    {"row", lua_ui_row}, {"label", lua_ui_label}, {"label_colored", lua_ui_label_colored},
    {"label_wrap", lua_ui_label_wrap}, {"space", lua_ui_space}, {"section", lua_ui_section},
    {"hint", lua_ui_hint}, {"button", lua_ui_button}, {"button_row", lua_ui_button_row},
    {"checkbox_row", lua_ui_checkbox_row}, {"prop_int_row", lua_ui_prop_int_row},
    {"prop_float_row", lua_ui_prop_float_row}, {"slider_float_row", lua_ui_slider_float_row},
    {"text_row", lua_ui_text_row},
    {NULL, NULL}
};
static const luaL_Reg mad2_lua_ml_funcs[] = {
    {"log", lua_ml_log}, {"register", lua_ml_register}, {"mods_dir", lua_ml_mods_dir},
    {"data_path", lua_ml_data_path}, {"read_pack", lua_ml_read_pack}, {"pack_ids", lua_ml_pack_ids}, {"module_base", lua_ml_module_base}, {"modules", lua_ml_modules},
    {"time_ms", lua_ml_time_ms}, {"save_dir", lua_ml_save_dir}, {"crc32", lua_ml_crc32},
    {"module_export", lua_ml_module_export}, {"call", lua_ml_call}, {"call_this", lua_ml_call_this},
    {"in_play", lua_ml_in_play}, {"time_scale", lua_ml_time_scale}, {"shuffle_objects", lua_ml_shuffle_objects}, {"files", lua_ml_files},
    {"on", lua_ml_on}, {"off", lua_ml_off}, {"events", lua_ml_events}, {"emit", lua_ml_emit},
    {NULL, NULL}
};

static int mad2_lua_name_cmp(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

static void mad2_lua_init(void) {
    if (g_lua.loaded) return;
    g_lua.loaded = 1;
    g_lua.pending_def_ref = LUA_NOREF;
    g_lua.ui_table_ref = g_lua.hud_table_ref = LUA_NOREF;
    g_lua.current_mod_index = -1;
    const char *md = getenv("MAD2_MODS_DIR");
    if (md && *md) snprintf(g_lua.mods_dir, sizeof g_lua.mods_dir, "%s", md);
    else {
#ifdef MAD2_UWP
        snprintf(g_lua.mods_dir, sizeof g_lua.mods_dir, "%s", "mods");
#else
        char cwd[900];
        if (getcwd(cwd, sizeof cwd)) snprintf(g_lua.mods_dir, sizeof g_lua.mods_dir, "%s/mods", cwd);
        else snprintf(g_lua.mods_dir, sizeof g_lua.mods_dir, "%s", "mods");
#endif
    }
    snprintf(g_lua.data_dir, sizeof g_lua.data_dir, "%s/data", g_lua.mods_dir);
    mkdir(g_lua.mods_dir, 0755);
    mkdir(g_lua.data_dir, 0755);
    g_lua.nmods = g_lua.npages = g_lua.nenabled = 0;
    mad2_lua_load_enabled();

    lua_State *L = luaL_newstate();
    if (!L) { mad2_lua_logf("luaL_newstate failed\n"); return; }
    g_lua.L = L;
    luaL_openlibs(L);

    /* Shared Lua libraries live in <mods>/lib/<name>.lua and are loaded with
     * require("<name>"). Only top-level mods/*.lua files are mods. */
    {
        lua_getglobal(L, "package");
        lua_getfield(L, -1, "path");
        const char *oldpath = lua_tostring(L, -1);
        char libpath[4096];
        snprintf(libpath, sizeof libpath, "%s/lib/?.lua;%s/lib/?/init.lua;%s",
                 g_lua.mods_dir, g_lua.mods_dir, oldpath ? oldpath : "");
        lua_pushstring(L, libpath);
        lua_setfield(L, -3, "path");
        lua_pop(L, 2);
    }

    /* modloader table + sub tables + convenience globals */
    luaL_newlib(L, mad2_lua_ml_funcs);
    lua_pushstring(L, "1.2"); lua_setfield(L, -2, "version");
    luaL_newlib(L, mad2_lua_mem_funcs); lua_setfield(L, -2, "mem");
    luaL_newlib(L, mad2_lua_input_funcs);
    {
        static const struct { const char *name; lua_Integer v; } btns[] = {
            {"DPAD_UP", 0x0001}, {"DPAD_DOWN", 0x0002}, {"DPAD_LEFT", 0x0004}, {"DPAD_RIGHT", 0x0008},
            {"START", 0x0010}, {"BACK", 0x0020}, {"LEFT_THUMB", 0x0040}, {"RIGHT_THUMB", 0x0080},
            {"LB", 0x0100}, {"RB", 0x0200}, {"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000},
        };
        static const struct { const char *name; lua_Integer v; } blks[] = {
            {"LEFT_UP", MAD2_XI_BLOCK_LEFT_UP}, {"LEFT_DOWN", MAD2_XI_BLOCK_LEFT_DOWN},
            {"LEFT_LEFT", MAD2_XI_BLOCK_LEFT_LEFT}, {"LEFT_RIGHT", MAD2_XI_BLOCK_LEFT_RIGHT},
            {"RIGHT_UP", MAD2_XI_BLOCK_RIGHT_UP}, {"RIGHT_DOWN", MAD2_XI_BLOCK_RIGHT_DOWN},
            {"RIGHT_LEFT", MAD2_XI_BLOCK_RIGHT_LEFT}, {"RIGHT_RIGHT", MAD2_XI_BLOCK_RIGHT_RIGHT},
        };
        lua_newtable(L);
        for (unsigned i = 0; i < sizeof btns / sizeof btns[0]; i++) {
            lua_pushinteger(L, btns[i].v); lua_setfield(L, -2, btns[i].name);
        }
        lua_setfield(L, -2, "buttons");
        lua_newtable(L);
        for (unsigned i = 0; i < sizeof blks / sizeof blks[0]; i++) {
            lua_pushinteger(L, blks[i].v); lua_setfield(L, -2, blks[i].name);
        }
        lua_setfield(L, -2, "blocks");
        lua_newtable(L); { int n = 0; for (int i = 0; i < MAD2_XI_CTL; i++) if (mad2_xi_ctl[i][0]) { lua_pushstring(L, mad2_xi_ctl[i]); lua_rawseti(L, -2, ++n); } } lua_setfield(L, -2, "controls");
    }
    lua_setfield(L, -2, "input");
    luaL_newlib(L, mad2_lua_cv_funcs); lua_setfield(L, -2, "cheatvars");
    luaL_newlib(L, mad2_lua_characters); lua_setfield(L, -2, "characters");
    luaL_newlib(L, mad2_lua_snd_funcs); lua_setfield(L, -2, "sound");
    luaL_newlib(L, mad2_lua_gfx_funcs); lua_setfield(L, -2, "gfx");
    luaL_newlib(L, mad2_lua_net_funcs); lua_setfield(L, -2, "net");
    luaL_newlib(L, mad2_lua_http_funcs); lua_setfield(L, -2, "http");
    luaL_newlib(L, mad2_lua_ws_funcs); lua_setfield(L, -2, "ws");
    luaL_newlib(L, mad2_lua_fx_funcs); lua_setfield(L, -2, "fx");
    luaL_newlib(L, mad2_lua_lr_funcs); lua_setfield(L, -2, "libretro");
    mad2_lua_ach_open(L); lua_setfield(L, -2, "achievements"); mad2_lua_doors_open(L);
    mad2_lua_rh_open(L); lua_setfield(L, -2, "romhack");
    lua_setglobal(L, "modloader");
    lua_getglobal(L, "modloader");
    static const char *subs[] = { "mem", "input", "cheatvars", "gfx", "net", "http", "ws", "fx", "libretro", "characters", "sound", "achievements", "vars", "objects", "romhack" };
    for (unsigned i = 0; i < sizeof subs / sizeof subs[0]; i++) {
        lua_getfield(L, -1, subs[i]);
        lua_setglobal(L, subs[i]);
    }
    lua_getfield(L, -1, "log");
    lua_setglobal(L, "log");
    lua_pop(L, 1);

    luaL_newlib(L, mad2_lua_ui_funcs);
    g_lua.ui_table_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    luaL_newlib(L, mad2_lua_hud_funcs);
    g_lua.hud_table_ref = luaL_ref(L, LUA_REGISTRYINDEX);

    /* scan mods/*.lua sorted */
    char names[MAD2_LUA_MAX_MODS][256];
    int nnames = 0;
    DIR *d = opendir(g_lua.mods_dir);
    if (!d) {
        mad2_lua_logf("no mods directory at %s (modloader idle)\n", g_lua.mods_dir);
        return;
    }
    struct dirent *de;
    while ((de = readdir(d)) != NULL && nnames < MAD2_LUA_MAX_MODS) {
        const char *n = de->d_name;
        size_t len = strlen(n);
        if (n[0] == '.' || len < 5 || strcasecmp(n + len - 4, ".lua")) continue;
        snprintf(names[nnames], sizeof names[nnames], "%s", n);
        nnames++;
    }
    closedir(d);
    qsort(names, (size_t)nnames, sizeof names[0], mad2_lua_name_cmp);
    for (int i = 0; i < nnames; i++) {
        char path[1400];
        char stem[256];
        snprintf(path, sizeof path, "%s/%s", g_lua.mods_dir, names[i]);
        snprintf(stem, sizeof stem, "%s", names[i]);
        size_t l = strlen(stem);
        if (l >= 4) stem[l - 4] = 0;
        mad2_lua_load_file(L, path, stem);
    }
    {
        int en = 0;
        for (int i = 0; i < g_lua.nmods; i++) if (g_lua.mods[i].enabled && g_lua.mods[i].loaded) en++;
        int pages = 0;
        for (int i = 0; i < g_lua.npages; i++) if (mad2_lua_page_active(i)) pages++;
        mad2_lua_logf("loaded %d mod(s) (%d enabled), %d page(s) from %s\n", g_lua.nmods, en, pages, g_lua.mods_dir);
    }
}

#endif
