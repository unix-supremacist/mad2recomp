/* native_libretro.h - host-side libretro engine bridge for Lua mods (table `libretro`, docs/MODS.md).
 *
 * The runtime never bundles libretro cores, ROMs or BIOS/firmware images: mods and players supply their own files.
 * Each engine is one independently loaded core instance (for example FCEUmm for NES/FDS or mupen64plus_next for N64)
 * with its own loaded game, options, video/audio buffers and optional OpenGL hardware-render FBO. Cores and games are
 * unloaded when an engine is closed, or automatically when the owning mod is disabled/unloaded or fails to load.
 *
 * Platform matrix:
 *   Linux, Windows desktop, Android: user-supplied core shared libraries are loaded with dlopen/LoadLibrary.
 *   UWP/Xbox: the API is present but reported unavailable (clear error) because arbitrary user DLLs cannot be loaded.
 *   Software-rendered cores work on all supported platforms. Hardware-rendered cores (OpenGL via SDL3 hidden window)
 *     are supported where SDL3 can create an OpenGL context; failure is reported to the core and the load fails with a
 *     clear message instead of crashing (users can select the core's software renderer).
 *
 * Limits preserved from the modloader source: no save states, no rewinding and no per-core option UI. Options are a
 * fixed key/value table supplied when the engine is opened. Calls are synchronous on the render thread (retro_run is
 * never driven from a worker thread), matching the source's stability finding. Audio is best-effort through a separate
 * SDL3 stream and dropped when no device is available; it never blocks a frame. */
#ifndef MAD2_NATIVE_LIBRETRO_H
#define MAD2_NATIVE_LIBRETRO_H
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAD2_LR_MAX 8
#define MAD2_LR_MAX_VARS 64
#define MAD2_LR_KEY_MAX 128
#define MAD2_LR_VAL_MAX 256
#define MAD2_LR_PATH_MAX 1024
#define MAD2_LR_OWNER_MAX 64

/* libretro ABI constants (minimal clean-room subset of the public libretro API). */
#define MAD2_LR_API_VERSION 1u
#define MAD2_LR_ENV_SET_PIXEL_FORMAT 10u
#define MAD2_LR_ENV_GET_CAN_DUPE 3u
#define MAD2_LR_ENV_SET_INPUT_DESCRIPTORS 11u
#define MAD2_LR_ENV_SET_GEOMETRY 37u
#define MAD2_LR_ENV_SET_SYSTEM_AV_INFO 32u
#define MAD2_LR_ENV_SET_VARIABLES 16u
#define MAD2_LR_ENV_GET_VARIABLE 15u
#define MAD2_LR_ENV_GET_VARIABLE_UPDATE 17u
#define MAD2_LR_ENV_SET_HW_RENDER 14u
#define MAD2_LR_ENV_GET_LOG_INTERFACE 27u
#define MAD2_LR_ENV_GET_SYSTEM_DIRECTORY 9u
#define MAD2_LR_ENV_GET_SAVE_DIRECTORY 31u
#define MAD2_LR_ENV_GET_INPUT_DEVICE_CAPABILITIES 24u
#define MAD2_LR_ENV_SET_MESSAGE 6u
#define MAD2_LR_ENV_GET_LANGUAGE 39u
#define MAD2_LR_ENV_GET_FASTFORWARDING 49u
#define MAD2_LR_ENV_SET_SUPPORT_NO_GAME 18u
#define MAD2_LR_ENV_GET_OVERSCAN 2u

#define MAD2_LR_DEVICE_JOYPAD 1u
#define MAD2_LR_DEVICE_ANALOG 5u
#define MAD2_LR_JOYPAD_MASK 256u
#define MAD2_LR_JOYPAD_R 11u

#define MAD2_LR_MEMORY_SAVE_RAM 0u
#define MAD2_LR_MEMORY_RTC 1u
#define MAD2_LR_MEMORY_SYSTEM_RAM 2u

#define MAD2_LR_PIXEL_0RGB1555 0
#define MAD2_LR_PIXEL_XRGB8888 1
#define MAD2_LR_PIXEL_RGB565 2
#define MAD2_LR_PIXEL_MAX 3

#define MAD2_LR_HW_CONTEXT_NONE 0
#define MAD2_LR_HW_CONTEXT_OPENGL 1
#define MAD2_LR_HW_CONTEXT_OPENGLES2 2

#define MAD2_LR_HW_FRAME_BUFFER_VALID ((const void *)(intptr_t)-1)

typedef struct Mad2LrEngine Mad2LrEngine;
typedef bool (*Mad2LrEnvironmentCb)(unsigned cmd, void *data);
typedef void (*Mad2LrVideoRefreshCb)(const void *data, unsigned width, unsigned height, size_t pitch);
typedef void (*Mad2LrAudioSampleCb)(int16_t left, int16_t right);
typedef size_t (*Mad2LrAudioSampleBatchCb)(const int16_t *data, size_t frames);
typedef void (*Mad2LrInputPollCb)(void);
typedef int16_t (*Mad2LrInputStateCb)(unsigned port, unsigned device, unsigned index, unsigned id);
typedef void (*Mad2LrHwResetCb)(void);
typedef uintptr_t (*Mad2LrHwGetFramebufferCb)(void);
typedef void *(*Mad2LrHwGetProcAddressCb)(const char *sym);

typedef struct {
    const char *path;
    const void *data;
    size_t size;
    const char *meta;
} Mad2LrGameInfo;

typedef struct {
    const char *library_name;
    const char *library_version;
    const char *valid_extensions;
    bool need_fullpath;
    bool block_extract;
} Mad2LrSystemInfo;

typedef struct {
    unsigned base_width, base_height, max_width, max_height;
    float aspect_ratio;
} Mad2LrGeometry;

typedef struct {
    double fps;
    double sample_rate;
} Mad2LrTiming;

typedef struct {
    Mad2LrGeometry geometry;
    Mad2LrTiming timing;
} Mad2LrAvInfo;

typedef struct {
    const char *key;
    const char *value;
} Mad2LrVariable;

typedef struct {
    void (*log)(int level, const char *fmt, ...);
} Mad2LrLogCallback;

typedef struct {
    int context_type;
    Mad2LrHwResetCb context_reset;
    Mad2LrHwGetFramebufferCb get_current_framebuffer;
    Mad2LrHwGetProcAddressCb get_proc_address;
    bool depth;
    bool stencil;
    bool bottom_left_origin;
    unsigned version_major, version_minor;
    bool cache_context;
    Mad2LrHwResetCb context_destroy;
    bool debug_context;
} Mad2LrHwRender;

typedef struct {
    unsigned (*api_version)(void);
    void (*init)(void);
    void (*deinit)(void);
    void (*get_system_info)(Mad2LrSystemInfo *info);
    void (*get_system_av_info)(Mad2LrAvInfo *info);
    void (*set_environment)(Mad2LrEnvironmentCb cb);
    void (*set_video_refresh)(Mad2LrVideoRefreshCb cb);
    void (*set_audio_sample)(Mad2LrAudioSampleCb cb);
    void (*set_audio_sample_batch)(Mad2LrAudioSampleBatchCb cb);
    void (*set_input_poll)(Mad2LrInputPollCb cb);
    void (*set_input_state)(Mad2LrInputStateCb cb);
    void (*set_controller_port_device)(unsigned port, unsigned device);
    void (*reset)(void);
    void (*run)(void);
    bool (*load_game)(const Mad2LrGameInfo *info);
    void (*unload_game)(void);
    void *(*get_memory_data)(unsigned id);
    size_t (*get_memory_size)(unsigned id);
} Mad2LrApi;

typedef struct {
    int loaded, core_loaded, game_loaded;
    unsigned width, height;
    unsigned base_width, base_height, max_width, max_height;
    double fps, sample_rate;
    int pixel_format;
    int hw_render, hw_negotiated;
    unsigned long frame_serial;
    char core_name[96];
    char core_version[96];
    char system_dir[MAD2_LR_PATH_MAX];
    char save_dir[MAD2_LR_PATH_MAX];
    char game_path[MAD2_LR_PATH_MAX];
} Mad2LrInfo;

#ifndef MAD2_UWP
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <pthread.h>
#include <sys/stat.h>

/* ---- OpenGL (resolved through SDL3; only the small subset used for readback) ---- */
typedef unsigned int Mad2LrGLenum;
typedef unsigned int Mad2LrGLuint;
typedef int Mad2LrGLint;
typedef int Mad2LrGLsizei;
typedef unsigned char Mad2LrGLboolean;
typedef char Mad2LrGLchar;
#define MAD2_LR_GL_TEXTURE_2D 0x0DE1u
#define MAD2_LR_GL_TEXTURE_MIN_FILTER 0x2801u
#define MAD2_LR_GL_TEXTURE_MAG_FILTER 0x2800u
#define MAD2_LR_GL_LINEAR 0x2601u
#define MAD2_LR_GL_RGBA 0x1908u
#define MAD2_LR_GL_RGBA8 0x8058u
#define MAD2_LR_GL_UNSIGNED_BYTE 0x1401u
#define MAD2_LR_GL_FRAMEBUFFER 0x8D40u
#define MAD2_LR_GL_RENDERBUFFER 0x8D41u
#define MAD2_LR_GL_COLOR_ATTACHMENT0 0x8CE0u
#define MAD2_LR_GL_DEPTH_ATTACHMENT 0x8D00u
#define MAD2_LR_GL_DEPTH_COMPONENT24 0x81A6u
#define MAD2_LR_GL_FRAMEBUFFER_COMPLETE 0x8CD5u
#define MAD2_LR_GL_COLOR_BUFFER_BIT 0x00004000u
#define MAD2_LR_GL_DEPTH_BUFFER_BIT 0x00000100u

typedef struct {
    int tried, ok;
    void *window, *context;
    int (*make_current)(void *, void *);
    void *(*get_proc)(const char *);
    void (*gen_textures)(Mad2LrGLsizei, Mad2LrGLuint *);
    void (*delete_textures)(Mad2LrGLsizei, const Mad2LrGLuint *);
    void (*bind_texture)(Mad2LrGLenum, Mad2LrGLuint);
    void (*tex_image_2d)(Mad2LrGLenum, Mad2LrGLint, Mad2LrGLint, Mad2LrGLsizei, Mad2LrGLsizei, Mad2LrGLint,
                         Mad2LrGLenum, Mad2LrGLenum, const void *);
    void (*tex_parameter_i)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLint);
    void (*gen_framebuffers)(Mad2LrGLsizei, Mad2LrGLuint *);
    void (*delete_framebuffers)(Mad2LrGLsizei, const Mad2LrGLuint *);
    void (*bind_framebuffer)(Mad2LrGLenum, Mad2LrGLuint);
    void (*framebuffer_texture_2d)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLuint, Mad2LrGLint);
    void (*gen_renderbuffers)(Mad2LrGLsizei, Mad2LrGLuint *);
    void (*delete_renderbuffers)(Mad2LrGLsizei, const Mad2LrGLuint *);
    void (*bind_renderbuffer)(Mad2LrGLenum, Mad2LrGLuint);
    void (*renderbuffer_storage)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLsizei, Mad2LrGLsizei);
    void (*framebuffer_renderbuffer)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLuint);
    Mad2LrGLenum (*check_framebuffer_status)(Mad2LrGLenum);
    void (*read_pixels)(Mad2LrGLint, Mad2LrGLint, Mad2LrGLsizei, Mad2LrGLsizei, Mad2LrGLenum, Mad2LrGLenum, void *);
    const unsigned char *(*get_string)(Mad2LrGLenum);
    void (*finish)(void);
} Mad2LrGl;

static Mad2LrGl g_lr_gl;

static void *mad2_lr_gl_proc(const char *name) {
    void *p = g_lr_gl.get_proc ? g_lr_gl.get_proc(name) : NULL;
#ifndef _WIN32
    if (!p) p = dlsym(RTLD_DEFAULT, name);
#endif
    return p;
}
static int mad2_lr_gl_init(char *err, size_t errn) {
    if (g_lr_gl.ok) return 1;
    if (g_lr_gl.tried) { snprintf(err, errn, "OpenGL hardware renderer is unavailable"); return 0; }
#ifndef MAD2_UWP
    /* Mods can call libretro.open from init() before the runtime has loaded SDL3; do not remember
     * that early failure permanently, so opening a hardware-rendered core later still works. */
    if (!mad2_native_sdl) { snprintf(err, errn, "SDL3 is not available yet for an OpenGL hardware context"); return 0; }
    g_lr_gl.tried = 1;
    void *(*create_window)(const char *, int, int, unsigned long long) = NULL;
    void *(*gl_create_context)(void *) = NULL;
    void (*gl_destroy_context)(void *) = NULL;
    void (*destroy_window)(void *) = NULL;
    int (*gl_make_current)(void *, void *) = NULL;
    void *(*gl_get_proc)(const char *) = NULL;
    *(void **)&create_window = dlsym(mad2_native_sdl, "SDL_CreateWindow");
    *(void **)&gl_create_context = dlsym(mad2_native_sdl, "SDL_GL_CreateContext");
    *(void **)&gl_destroy_context = dlsym(mad2_native_sdl, "SDL_GL_DestroyContext");
    *(void **)&destroy_window = dlsym(mad2_native_sdl, "SDL_DestroyWindow");
    *(void **)&gl_make_current = dlsym(mad2_native_sdl, "SDL_GL_MakeCurrent");
    *(void **)&gl_get_proc = dlsym(mad2_native_sdl, "SDL_GL_GetProcAddress");
    if (!create_window || !gl_create_context || !gl_make_current || !gl_get_proc) {
        snprintf(err, errn, "SDL3 OpenGL entry points are missing"); return 0;
    }
    void *win = create_window("mad2-libretro-gl", 16, 16, 0x0000000000000002ull | 0x0000000000000008ull /* OPENGL|HIDDEN */);
    if (!win) { snprintf(err, errn, "could not create the hidden SDL OpenGL window"); return 0; }
    void *ctx = gl_create_context(win);
    if (!ctx) {
        if (destroy_window) destroy_window(win);
        snprintf(err, errn, "SDL_GL_CreateContext failed"); return 0;
    }
    if (!gl_make_current(win, ctx)) {
        if (gl_destroy_context) gl_destroy_context(ctx);
        if (destroy_window) destroy_window(win);
        snprintf(err, errn, "SDL_GL_MakeCurrent failed"); return 0;
    }
    g_lr_gl.window = win; g_lr_gl.context = ctx; g_lr_gl.make_current = gl_make_current; g_lr_gl.get_proc = gl_get_proc;
    g_lr_gl.gen_textures = (void (*)(Mad2LrGLsizei, Mad2LrGLuint *))mad2_lr_gl_proc("glGenTextures");
    g_lr_gl.delete_textures = (void (*)(Mad2LrGLsizei, const Mad2LrGLuint *))mad2_lr_gl_proc("glDeleteTextures");
    g_lr_gl.bind_texture = (void (*)(Mad2LrGLenum, Mad2LrGLuint))mad2_lr_gl_proc("glBindTexture");
    g_lr_gl.tex_image_2d = (void (*)(Mad2LrGLenum, Mad2LrGLint, Mad2LrGLint, Mad2LrGLsizei, Mad2LrGLsizei, Mad2LrGLint,
                                     Mad2LrGLenum, Mad2LrGLenum, const void *))mad2_lr_gl_proc("glTexImage2D");
    g_lr_gl.tex_parameter_i = (void (*)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLint))mad2_lr_gl_proc("glTexParameteri");
    g_lr_gl.gen_framebuffers = (void (*)(Mad2LrGLsizei, Mad2LrGLuint *))mad2_lr_gl_proc("glGenFramebuffers");
    g_lr_gl.delete_framebuffers = (void (*)(Mad2LrGLsizei, const Mad2LrGLuint *))mad2_lr_gl_proc("glDeleteFramebuffers");
    g_lr_gl.bind_framebuffer = (void (*)(Mad2LrGLenum, Mad2LrGLuint))mad2_lr_gl_proc("glBindFramebuffer");
    g_lr_gl.framebuffer_texture_2d = (void (*)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLuint,
                                               Mad2LrGLint))mad2_lr_gl_proc("glFramebufferTexture2D");
    g_lr_gl.gen_renderbuffers = (void (*)(Mad2LrGLsizei, Mad2LrGLuint *))mad2_lr_gl_proc("glGenRenderbuffers");
    g_lr_gl.delete_renderbuffers = (void (*)(Mad2LrGLsizei, const Mad2LrGLuint *))mad2_lr_gl_proc("glDeleteRenderbuffers");
    g_lr_gl.bind_renderbuffer = (void (*)(Mad2LrGLenum, Mad2LrGLuint))mad2_lr_gl_proc("glBindRenderbuffer");
    g_lr_gl.renderbuffer_storage = (void (*)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLsizei,
                                             Mad2LrGLsizei))mad2_lr_gl_proc("glRenderbufferStorage");
    g_lr_gl.framebuffer_renderbuffer = (void (*)(Mad2LrGLenum, Mad2LrGLenum, Mad2LrGLenum,
                                                 Mad2LrGLuint))mad2_lr_gl_proc("glFramebufferRenderbuffer");
    g_lr_gl.check_framebuffer_status = (Mad2LrGLenum (*)(Mad2LrGLenum))mad2_lr_gl_proc("glCheckFramebufferStatus");
    g_lr_gl.read_pixels = (void (*)(Mad2LrGLint, Mad2LrGLint, Mad2LrGLsizei, Mad2LrGLsizei, Mad2LrGLenum, Mad2LrGLenum,
                                    void *))mad2_lr_gl_proc("glReadPixels");
    g_lr_gl.get_string = (const unsigned char *(*)(Mad2LrGLenum))mad2_lr_gl_proc("glGetString");
    g_lr_gl.finish = (void (*)(void))mad2_lr_gl_proc("glFinish");
    if (!g_lr_gl.gen_textures || !g_lr_gl.delete_textures || !g_lr_gl.bind_texture || !g_lr_gl.tex_image_2d ||
        !g_lr_gl.tex_parameter_i || !g_lr_gl.gen_framebuffers || !g_lr_gl.delete_framebuffers ||
        !g_lr_gl.bind_framebuffer || !g_lr_gl.framebuffer_texture_2d || !g_lr_gl.gen_renderbuffers ||
        !g_lr_gl.delete_renderbuffers || !g_lr_gl.bind_renderbuffer || !g_lr_gl.renderbuffer_storage ||
        !g_lr_gl.framebuffer_renderbuffer || !g_lr_gl.check_framebuffer_status || !g_lr_gl.read_pixels) {
        if (gl_destroy_context) gl_destroy_context(ctx);
        if (destroy_window) destroy_window(win);
        g_lr_gl.window = NULL; g_lr_gl.context = NULL;
        snprintf(err, errn, "OpenGL framebuffer entry points are missing"); return 0;
    }
    g_lr_gl.ok = 1;
    return 1;
#else
    g_lr_gl.tried = 1;
    snprintf(err, errn, "OpenGL hardware renderer is not available in the UWP build");
    return 0;
#endif
}
static int mad2_lr_gl_current(void) {
    if (!g_lr_gl.ok) return 0;
    return g_lr_gl.make_current(g_lr_gl.window, g_lr_gl.context) ? 1 : 0;
}

struct Mad2LrEngine {
    int used;
    long long id;
    char owner[MAD2_LR_OWNER_MAX];
    void *module;
    Mad2LrApi api;
    Mad2LrSystemInfo sysinfo;
    Mad2LrAvInfo avinfo;
    int core_loaded, game_loaded;
    int pixel_format;
    char core_path[MAD2_LR_PATH_MAX];
    char system_dir[MAD2_LR_PATH_MAX];
    char save_dir[MAD2_LR_PATH_MAX];
    char game_path[MAD2_LR_PATH_MAX];
    char last_error[256];
    unsigned char *rom;
    size_t rom_size;
    char var_key[MAD2_LR_MAX_VARS][MAD2_LR_KEY_MAX];
    char var_val[MAD2_LR_MAX_VARS][MAD2_LR_VAL_MAX];
    int nvars;
    /* CPU frame buffer: top-down row-major B,G,R,A bytes (D3D9 A8R8G8B8 layout). */
    unsigned char *fb;
    unsigned fb_w, fb_h;
    unsigned long fb_serial;
    int has_frame;
    /* Hardware renderer (optional OpenGL FBO shared context). */
    int hw_allowed, hw_negotiated, hw_context_ready;
    Mad2LrHwResetCb hw_reset, hw_destroy;
    unsigned hw_fbo, hw_tex, hw_depth;
    unsigned hw_w, hw_h;
    unsigned char *readback;
    size_t readback_cap;
    /* Input state for the next retro_run. */
    unsigned buttons;
    int lx, ly, rx, ry;
    int pulse_r;
    /* Best-effort audio stream; never blocks. */
    void *audio_stream;
    double audio_rate;
    int audio_failed;
};

static Mad2LrEngine g_lr_eng[MAD2_LR_MAX];
static Mad2LrEngine *g_lr_callback_engine;
static long long g_lr_next_id = 1;
static pthread_mutex_t g_lr_mu = PTHREAD_MUTEX_INITIALIZER;

static void mad2_lr_logf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "mad2-libretro: ");
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fflush(stderr);
}
static uintptr_t mad2_lr_get_current_framebuffer(void);
static void *mad2_lr_get_proc_address(const char *sym);

static const char *mad2_lr_platform_name(void) {
#ifdef MAD2_UWP
    return "uwp";
#elif defined(_WIN32)
    return "windows";
#elif defined(__ANDROID__)
    return "android";
#else
    return "linux";
#endif
}

static int mad2_lr_available(char *err, size_t errn) {
    (void)err; (void)errn;
    return 1;
}

static Mad2LrEngine *mad2_lr_get(long long id) {
    for (int i = 0; i < MAD2_LR_MAX; i++) if (g_lr_eng[i].used && g_lr_eng[i].id == id) return &g_lr_eng[i];
    return NULL;
}

static void mad2_lr_fb_free(Mad2LrEngine *e) {
    free(e->fb); e->fb = NULL; e->fb_w = e->fb_h = 0; e->has_frame = 0;
    free(e->readback); e->readback = NULL; e->readback_cap = 0;
}

static void mad2_lr_audio_close(Mad2LrEngine *e) {
    if (e->audio_stream && mad2_native_sdl) {
        void (*destroy_stream)(void *) = NULL;
        *(void **)&destroy_stream = dlsym(mad2_native_sdl, "SDL_DestroyAudioStream");
        if (destroy_stream) destroy_stream(e->audio_stream);
    }
    e->audio_stream = NULL; e->audio_rate = 0; e->audio_failed = 0;
}

static void mad2_lr_hw_free(Mad2LrEngine *e) {
    if (e->hw_context_ready && e->hw_destroy) { mad2_lr_gl_current(); e->hw_destroy(); }
    e->hw_context_ready = 0;
    if (g_lr_gl.ok && mad2_lr_gl_current() && (e->hw_fbo || e->hw_tex || e->hw_depth)) {
        g_lr_gl.bind_framebuffer(MAD2_LR_GL_FRAMEBUFFER, 0);
        if (e->hw_fbo) g_lr_gl.delete_framebuffers(1, &e->hw_fbo);
        if (e->hw_tex) g_lr_gl.delete_textures(1, &e->hw_tex);
        if (e->hw_depth) g_lr_gl.delete_renderbuffers(1, &e->hw_depth);
    }
    e->hw_fbo = e->hw_tex = e->hw_depth = 0; e->hw_w = e->hw_h = 0;
    e->hw_negotiated = 0; e->hw_reset = e->hw_destroy = NULL;
}

static void mad2_lr_unload_locked(Mad2LrEngine *e) {
    if (!e || !e->core_loaded) return;
    g_lr_callback_engine = e;
    if (e->game_loaded) {
        if (e->hw_negotiated) mad2_lr_gl_current();
        if (e->hw_context_ready && e->hw_destroy) { mad2_lr_gl_current(); e->hw_destroy(); e->hw_context_ready = 0; }
        if (e->api.unload_game) e->api.unload_game();
        e->game_loaded = 0;
        mad2_lr_hw_free(e);
    }
    mad2_lr_audio_close(e);
    free(e->rom); e->rom = NULL; e->rom_size = 0;
    mad2_lr_fb_free(e);
    e->game_path[0] = 0;
    g_lr_callback_engine = NULL;
}

static void mad2_lr_close_locked(Mad2LrEngine *e) {
    if (!e || !e->used) return;
    mad2_lr_unload_locked(e);
    if (e->core_loaded) {
        g_lr_callback_engine = e;
        if (e->api.deinit) e->api.deinit();
        g_lr_callback_engine = NULL;
        e->core_loaded = 0;
    }
    if (e->module) {
        dlclose(e->module);
        e->module = NULL;
    }
    e->used = 0; e->id = 0; e->owner[0] = 0;
}

static void mad2_lr_close_all(void) {
    pthread_mutex_lock(&g_lr_mu);
    for (int i = 0; i < MAD2_LR_MAX; i++) if (g_lr_eng[i].used) mad2_lr_close_locked(&g_lr_eng[i]);
    pthread_mutex_unlock(&g_lr_mu);
}

static int mad2_lr_close_owner(const char *owner) {
    int n = 0;
    if (!owner) return 0;
    pthread_mutex_lock(&g_lr_mu);
    for (int i = 0; i < MAD2_LR_MAX; i++)
        if (g_lr_eng[i].used && !strcmp(g_lr_eng[i].owner, owner)) { mad2_lr_close_locked(&g_lr_eng[i]); n++; }
    pthread_mutex_unlock(&g_lr_mu);
    return n;
}

static long long mad2_lr_stamp(void) {
    pthread_mutex_lock(&g_lr_mu);
    long long s = g_lr_next_id - 1;
    pthread_mutex_unlock(&g_lr_mu);
    return s;
}

static void mad2_lr_rollback_after(long long stamp) {
    pthread_mutex_lock(&g_lr_mu);
    for (int i = 0; i < MAD2_LR_MAX; i++)
        if (g_lr_eng[i].used && g_lr_eng[i].id > stamp) mad2_lr_close_locked(&g_lr_eng[i]);
    pthread_mutex_unlock(&g_lr_mu);
}

/* ---- libretro callbacks (the public ABI is callback-global; g_lr_callback_engine names the active engine) ---- */
static void mad2_lr_core_log(int level, const char *fmt, ...) {
    (void)level;
    if (!fmt) return;
    char buf[768];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    size_t n = strlen(buf);
    while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
    Mad2LrEngine *e = g_lr_callback_engine;
    if (e) mad2_lr_logf("[%s] %s\n", e->owner[0] ? e->owner : "core", buf);
    else mad2_lr_logf("[core] %s\n", buf);
}

static bool mad2_lr_env(unsigned cmd, void *data) {
    Mad2LrEngine *e = g_lr_callback_engine;
    if (!e) return false;
    switch (cmd) {
    case MAD2_LR_ENV_SET_PIXEL_FORMAT: {
        if (!data) return false;
        int fmt = *(const int *)data;
        if (fmt < 0 || fmt >= MAD2_LR_PIXEL_MAX) return false;
        e->pixel_format = fmt;
        return true;
    }
    case MAD2_LR_ENV_GET_CAN_DUPE:
        if (data) *(bool *)data = true;
        return true;
    case MAD2_LR_ENV_GET_SYSTEM_DIRECTORY:
    case MAD2_LR_ENV_GET_SAVE_DIRECTORY:
        if (!data) return false;
        *(const char **)data = cmd == MAD2_LR_ENV_GET_SYSTEM_DIRECTORY ? e->system_dir : e->save_dir;
        return true;
    case MAD2_LR_ENV_SET_INPUT_DESCRIPTORS:
    case MAD2_LR_ENV_SET_GEOMETRY:
    case MAD2_LR_ENV_SET_SYSTEM_AV_INFO:
    case MAD2_LR_ENV_SET_VARIABLES:
    case MAD2_LR_ENV_SET_SUPPORT_NO_GAME:
        if (cmd == MAD2_LR_ENV_SET_GEOMETRY && data) e->avinfo.geometry = *(const Mad2LrGeometry *)data;
        if (cmd == MAD2_LR_ENV_SET_SYSTEM_AV_INFO && data) e->avinfo = *(const Mad2LrAvInfo *)data;
        return true;
    case MAD2_LR_ENV_GET_VARIABLE_UPDATE:
        if (data) *(bool *)data = false;
        return true;
    case MAD2_LR_ENV_GET_VARIABLE: {
        if (!data) return true;
        Mad2LrVariable *v = (Mad2LrVariable *)data;
        if (v->key) {
            for (int i = 0; i < e->nvars; i++)
                if (!strcmp(e->var_key[i], v->key)) { v->value = e->var_val[i]; return true; }
        }
        return false;
    }
    case MAD2_LR_ENV_SET_HW_RENDER: {
        if (!data) return false;
        Mad2LrHwRender *hw = (Mad2LrHwRender *)data;
        if (!e->hw_allowed) {
            snprintf(e->last_error, sizeof e->last_error, "core requested hardware rendering while hardware_render is off");
            return false;
        }
        if (hw->context_type != MAD2_LR_HW_CONTEXT_OPENGL && hw->context_type != MAD2_LR_HW_CONTEXT_NONE) {
            snprintf(e->last_error, sizeof e->last_error, "core requested unsupported hardware context type %d", hw->context_type);
            return false;
        }
        char gerr[160];
        if (!mad2_lr_gl_init(gerr, sizeof gerr)) {
            snprintf(e->last_error, sizeof e->last_error, "hardware render setup failed: %s", gerr);
            return false;
        }
        if (!mad2_lr_gl_current()) {
            snprintf(e->last_error, sizeof e->last_error, "cannot make the OpenGL context current");
            return false;
        }
        e->hw_reset = hw->context_reset;
        e->hw_destroy = hw->context_destroy;
        hw->get_current_framebuffer = mad2_lr_get_current_framebuffer;
        hw->get_proc_address = mad2_lr_get_proc_address;
        e->hw_negotiated = 1;
        return true;
    }
    case MAD2_LR_ENV_GET_LOG_INTERFACE:
        if (!data) return false;
        ((Mad2LrLogCallback *)data)->log = mad2_lr_core_log;
        return true;
    case MAD2_LR_ENV_GET_INPUT_DEVICE_CAPABILITIES:
        if (data) *(unsigned *)data = (1u << MAD2_LR_DEVICE_JOYPAD) | (1u << MAD2_LR_DEVICE_ANALOG);
        return true;
    case MAD2_LR_ENV_GET_OVERSCAN:
        if (data) *(bool *)data = false;
        return true;
    case MAD2_LR_ENV_GET_LANGUAGE:
        if (data) *(unsigned *)data = 0;
        return true;
    case MAD2_LR_ENV_GET_FASTFORWARDING:
        if (data) *(bool *)data = false;
        return true;
    case MAD2_LR_ENV_SET_MESSAGE:
        return true;
    default:
        return false;
    }
}

static void mad2_lr_ensure_fb(Mad2LrEngine *e, unsigned w, unsigned h) {
    if (!w || !h || w > 4096 || h > 4096) return;
    if (e->fb && e->fb_w == w && e->fb_h == h) return;
    unsigned char *nf = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
    if (!nf) return;
    memset(nf, 0, (size_t)w * (size_t)h * 4u);
    free(e->fb);
    e->fb = nf; e->fb_w = w; e->fb_h = h;
}

static void mad2_lr_video_refresh(const void *data, unsigned width, unsigned height, size_t pitch) {
    Mad2LrEngine *e = g_lr_callback_engine;
    if (!e || !width || !height) return;
    if (data == MAD2_LR_HW_FRAME_BUFFER_VALID) {
        if (!e->hw_negotiated || !g_lr_gl.ok || !e->hw_fbo) return;
        if (!mad2_lr_gl_current()) return;
        size_t need = (size_t)width * (size_t)height * 4u;
        if (e->readback_cap < need) {
            unsigned char *nb = (unsigned char *)realloc(e->readback, need);
            if (!nb) return;
            e->readback = nb; e->readback_cap = need;
        }
        if (e->hw_fbo) g_lr_gl.bind_framebuffer(MAD2_LR_GL_FRAMEBUFFER, e->hw_fbo);
        g_lr_gl.read_pixels(0, 0, (Mad2LrGLsizei)width, (Mad2LrGLsizei)height, MAD2_LR_GL_RGBA,
                            MAD2_LR_GL_UNSIGNED_BYTE, e->readback);
        mad2_lr_ensure_fb(e, width, height);
        if (!e->fb || e->fb_w != width || e->fb_h != height) return;
        for (unsigned y = 0; y < height; y++) {
            const unsigned char *src = e->readback + (size_t)(height - 1u - y) * (size_t)width * 4u;
            unsigned char *dst = e->fb + (size_t)y * (size_t)width * 4u;
            for (unsigned x = 0; x < width; x++) {
                dst[x * 4 + 0] = src[x * 4 + 2];
                dst[x * 4 + 1] = src[x * 4 + 1];
                dst[x * 4 + 2] = src[x * 4 + 0];
                dst[x * 4 + 3] = 255;
            }
        }
        e->has_frame = 1;
        e->fb_serial++;
        return;
    }
    if (!data) return; /* duplicate last frame */
    mad2_lr_ensure_fb(e, width, height);
    if (!e->fb || e->fb_w != width || e->fb_h != height) return;
    const unsigned char *base = (const unsigned char *)data;
    int bpp = e->pixel_format == MAD2_LR_PIXEL_XRGB8888 ? 4 : 2;
    for (unsigned y = 0; y < height; y++) {
        const unsigned char *row = base + (size_t)y * pitch;
        unsigned char *dst = e->fb + (size_t)y * (size_t)width * 4u;
        if (e->pixel_format == MAD2_LR_PIXEL_XRGB8888) {
            for (unsigned x = 0; x < width; x++) {
                dst[x * 4 + 0] = row[x * 4 + 0];
                dst[x * 4 + 1] = row[x * 4 + 1];
                dst[x * 4 + 2] = row[x * 4 + 2];
                dst[x * 4 + 3] = 255;
            }
        } else if (e->pixel_format == MAD2_LR_PIXEL_RGB565) {
            for (unsigned x = 0; x < width; x++) {
                unsigned v = (unsigned)row[x * 2] | ((unsigned)row[x * 2 + 1] << 8);
                unsigned r = (v >> 11) & 31u, g = (v >> 5) & 63u, b = v & 31u;
                dst[x * 4 + 0] = (unsigned char)((b << 3) | (b >> 2));
                dst[x * 4 + 1] = (unsigned char)((g << 2) | (g >> 4));
                dst[x * 4 + 2] = (unsigned char)((r << 3) | (r >> 2));
                dst[x * 4 + 3] = 255;
            }
        } else {
            for (unsigned x = 0; x < width; x++) {
                unsigned v = (unsigned)row[x * 2] | ((unsigned)row[x * 2 + 1] << 8);
                unsigned r = (v >> 10) & 31u, g = (v >> 5) & 31u, b = v & 31u;
                dst[x * 4 + 0] = (unsigned char)((b << 3) | (b >> 2));
                dst[x * 4 + 1] = (unsigned char)((g << 3) | (g >> 2));
                dst[x * 4 + 2] = (unsigned char)((r << 3) | (r >> 2));
                dst[x * 4 + 3] = 255;
            }
        }
    }
    (void)bpp;
    e->has_frame = 1;
    e->fb_serial++;
}

static void mad2_lr_audio_append(Mad2LrEngine *e, const int16_t *data, size_t frames) {
    if (!data || !frames || e->audio_failed) return;
    if (e->audio_stream) {
        if (!mad2_native_sdl) return;
        int (*queued)(void *) = NULL;
        bool (*put)(void *, const void *, int) = NULL;
        *(void **)&queued = dlsym(mad2_native_sdl, "SDL_GetAudioStreamQueued");
        *(void **)&put = dlsym(mad2_native_sdl, "SDL_PutAudioStreamData");
        if (!queued || !put) { e->audio_failed = 1; return; }
        int q = queued(e->audio_stream);
        int bytes = (int)(frames * 4u);
        if (q > 0 && q + bytes > 96 * 1024) return; /* keep latency bounded; drop late audio rather than block */
        put(e->audio_stream, data, bytes);
    }
}

static size_t mad2_lr_audio_batch(const int16_t *data, size_t frames) {
    Mad2LrEngine *e = g_lr_callback_engine;
    if (e) mad2_lr_audio_append(e, data, frames);
    return frames;
}

static void mad2_lr_audio_sample(int16_t left, int16_t right) {
    int16_t pair[2] = { left, right };
    Mad2LrEngine *e = g_lr_callback_engine;
    if (e) mad2_lr_audio_append(e, pair, 1);
}

static void mad2_lr_input_poll(void) {}

static int16_t mad2_lr_input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
    Mad2LrEngine *e = g_lr_callback_engine;
    if (!e || port != 0) return 0;
    if (device == MAD2_LR_DEVICE_JOYPAD) {
        if (id == MAD2_LR_JOYPAD_MASK) return (int16_t)e->buttons;
        if (id == MAD2_LR_JOYPAD_R && e->pulse_r) return 1;
        if (id < 16) return (int16_t)((e->buttons >> id) & 1u);
        return 0;
    }
    if (device == MAD2_LR_DEVICE_ANALOG) {
        if (index == 0) return (int16_t)(id == 0 ? e->lx : id == 1 ? e->ly : 0);
        if (index == 1) return (int16_t)(id == 0 ? e->rx : id == 1 ? e->ry : 0);
    }
    return 0;
}

static uintptr_t mad2_lr_get_current_framebuffer(void) {
    Mad2LrEngine *e = g_lr_callback_engine;
    return e ? (uintptr_t)e->hw_fbo : 0;
}

static void *mad2_lr_get_proc_address(const char *sym) {
    if (!sym) return NULL;
    return mad2_lr_gl_proc(sym);
}

static int mad2_lr_hw_make_fbo(Mad2LrEngine *e, unsigned w, unsigned h, char *err, size_t errn) {
    if (!g_lr_gl.ok || !mad2_lr_gl_current()) { snprintf(err, errn, "OpenGL context is not current"); return 0; }
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (w > 4096) w = 4096;
    if (h > 4096) h = 4096;
    if (e->hw_fbo && e->hw_w == w && e->hw_h == h) return 1;
    if (e->hw_fbo) {
        g_lr_gl.bind_framebuffer(MAD2_LR_GL_FRAMEBUFFER, 0);
        g_lr_gl.delete_framebuffers(1, &e->hw_fbo);
        g_lr_gl.delete_textures(1, &e->hw_tex);
        g_lr_gl.delete_renderbuffers(1, &e->hw_depth);
        e->hw_fbo = e->hw_tex = e->hw_depth = 0;
    }
    g_lr_gl.gen_textures(1, &e->hw_tex);
    g_lr_gl.bind_texture(MAD2_LR_GL_TEXTURE_2D, e->hw_tex);
    g_lr_gl.tex_image_2d(MAD2_LR_GL_TEXTURE_2D, 0, MAD2_LR_GL_RGBA8, (Mad2LrGLsizei)w, (Mad2LrGLsizei)h, 0,
                         MAD2_LR_GL_RGBA, MAD2_LR_GL_UNSIGNED_BYTE, NULL);
    g_lr_gl.tex_parameter_i(MAD2_LR_GL_TEXTURE_2D, MAD2_LR_GL_TEXTURE_MIN_FILTER, MAD2_LR_GL_LINEAR);
    g_lr_gl.tex_parameter_i(MAD2_LR_GL_TEXTURE_2D, MAD2_LR_GL_TEXTURE_MAG_FILTER, MAD2_LR_GL_LINEAR);
    g_lr_gl.gen_renderbuffers(1, &e->hw_depth);
    g_lr_gl.bind_renderbuffer(MAD2_LR_GL_RENDERBUFFER, e->hw_depth);
    g_lr_gl.renderbuffer_storage(MAD2_LR_GL_RENDERBUFFER, MAD2_LR_GL_DEPTH_COMPONENT24, (Mad2LrGLsizei)w,
                                 (Mad2LrGLsizei)h);
    g_lr_gl.gen_framebuffers(1, &e->hw_fbo);
    g_lr_gl.bind_framebuffer(MAD2_LR_GL_FRAMEBUFFER, e->hw_fbo);
    g_lr_gl.framebuffer_texture_2d(MAD2_LR_GL_FRAMEBUFFER, MAD2_LR_GL_COLOR_ATTACHMENT0, MAD2_LR_GL_TEXTURE_2D,
                                   e->hw_tex, 0);
    g_lr_gl.framebuffer_renderbuffer(MAD2_LR_GL_FRAMEBUFFER, MAD2_LR_GL_DEPTH_ATTACHMENT, MAD2_LR_GL_RENDERBUFFER,
                                     e->hw_depth);
    Mad2LrGLenum st = g_lr_gl.check_framebuffer_status(MAD2_LR_GL_FRAMEBUFFER);
    g_lr_gl.bind_texture(MAD2_LR_GL_TEXTURE_2D, 0);
    g_lr_gl.bind_framebuffer(MAD2_LR_GL_FRAMEBUFFER, 0);
    if (st != MAD2_LR_GL_FRAMEBUFFER_COMPLETE) {
        snprintf(err, errn, "OpenGL framebuffer incomplete (status 0x%x)", (unsigned)st);
        g_lr_gl.delete_framebuffers(1, &e->hw_fbo);
        g_lr_gl.delete_textures(1, &e->hw_tex);
        g_lr_gl.delete_renderbuffers(1, &e->hw_depth);
        e->hw_fbo = e->hw_tex = e->hw_depth = 0;
        return 0;
    }
    e->hw_w = w; e->hw_h = h;
    return 1;
}

static int mad2_lr_audio_open(Mad2LrEngine *e, double rate) {
    if (e->audio_stream) return 1;
    if (e->audio_failed || rate < 8000 || rate > 192000 || !mad2_native_sdl) return 0;
    if (getenv("MAD2_SND_OFF")) { e->audio_failed = 1; return 0; }
    void *(*open_stream)(unsigned, const void *, void *, void *) = NULL;
    bool (*resume)(void *) = NULL;
    *(void **)&open_stream = dlsym(mad2_native_sdl, "SDL_OpenAudioDeviceStream");
    *(void **)&resume = dlsym(mad2_native_sdl, "SDL_ResumeAudioStreamDevice");
    if (!open_stream || !resume) { e->audio_failed = 1; return 0; }
    /* SDL_AudioSpec: format, channels, freq */
    struct { unsigned format; int channels; int freq; } spec = { 0x8010u /* SDL_AUDIO_S16LE */, 2, (int)(rate + 0.5) };
    void *st = open_stream(0xFFFFFFFFu /* SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK */, &spec, NULL, NULL);
    if (!st) { e->audio_failed = 1; return 0; }
    resume(st);
    e->audio_stream = st;
    e->audio_rate = rate;
    return 1;
}

static int mad2_lr_open(const char *owner, const char *core, const char *system_dir, const char *save_dir,
                        int allow_hw, const char *const *var_keys, const char *const *var_vals, int nvars,
                        long long *out_id, char *err, size_t errn) {
    if (out_id) *out_id = 0;
    if (!core || !*core) { snprintf(err, errn, "core path is empty"); return 0; }
    if (nvars < 0) nvars = 0;
    if (nvars > MAD2_LR_MAX_VARS) { snprintf(err, errn, "too many core options (at most %d)", MAD2_LR_MAX_VARS); return 0; }
    void *module = NULL;
    pthread_mutex_lock(&g_lr_mu);
    int slot = -1;
    for (int i = 0; i < MAD2_LR_MAX; i++) if (!g_lr_eng[i].used) { slot = i; break; }
    if (slot < 0) {
        pthread_mutex_unlock(&g_lr_mu);
        snprintf(err, errn, "too many libretro engines open (at most %d)", MAD2_LR_MAX);
        return 0;
    }
    Mad2LrEngine *e = &g_lr_eng[slot];
    memset(e, 0, sizeof *e);
    module = dlopen(core, RTLD_NOW);
    if (!module) {
        const char *le = dlerror();
        snprintf(err, errn, "cannot load core \"%s\": %s", core, le ? le : "load failed");
        pthread_mutex_unlock(&g_lr_mu);
        return 0;
    }
    e->module = module;
    snprintf(e->core_path, sizeof e->core_path, "%s", core);
    snprintf(e->system_dir, sizeof e->system_dir, "%s", system_dir ? system_dir : ".");
    snprintf(e->save_dir, sizeof e->save_dir, "%s", save_dir && *save_dir ? save_dir : e->system_dir);
    snprintf(e->owner, sizeof e->owner, "%s", owner ? owner : "");
    e->hw_allowed = allow_hw ? 1 : 0;
    e->pixel_format = MAD2_LR_PIXEL_0RGB1555;
    for (int i = 0; i < nvars; i++) {
        if (!var_keys[i] || !var_keys[i][0]) continue;
        snprintf(e->var_key[e->nvars], sizeof e->var_key[0], "%s", var_keys[i]);
        snprintf(e->var_val[e->nvars], sizeof e->var_val[0], "%s", var_vals && var_vals[i] ? var_vals[i] : "");
        e->nvars++;
    }
#define LR_RESOLVE(field, name) do { \
        *(void **)&e->api.field = dlsym(module, name); \
        if (!e->api.field) { snprintf(err, errn, "core is missing export \"%s\"", name); goto fail; } \
    } while (0)
    LR_RESOLVE(api_version, "retro_api_version");
    LR_RESOLVE(init, "retro_init");
    LR_RESOLVE(deinit, "retro_deinit");
    LR_RESOLVE(get_system_info, "retro_get_system_info");
    LR_RESOLVE(get_system_av_info, "retro_get_system_av_info");
    LR_RESOLVE(set_environment, "retro_set_environment");
    LR_RESOLVE(set_video_refresh, "retro_set_video_refresh");
    LR_RESOLVE(set_audio_sample, "retro_set_audio_sample");
    LR_RESOLVE(set_audio_sample_batch, "retro_set_audio_sample_batch");
    LR_RESOLVE(set_input_poll, "retro_set_input_poll");
    LR_RESOLVE(set_input_state, "retro_set_input_state");
    LR_RESOLVE(set_controller_port_device, "retro_set_controller_port_device");
    LR_RESOLVE(reset, "retro_reset");
    LR_RESOLVE(run, "retro_run");
    LR_RESOLVE(load_game, "retro_load_game");
    LR_RESOLVE(unload_game, "retro_unload_game");
    LR_RESOLVE(get_memory_data, "retro_get_memory_data");
    LR_RESOLVE(get_memory_size, "retro_get_memory_size");
#undef LR_RESOLVE
    if (e->api.api_version() != MAD2_LR_API_VERSION) {
        snprintf(err, errn, "unsupported libretro API version %u", e->api.api_version());
        goto fail;
    }
    g_lr_callback_engine = e;
    e->api.set_environment(mad2_lr_env);
    e->api.set_video_refresh(mad2_lr_video_refresh);
    e->api.set_audio_sample(mad2_lr_audio_sample);
    e->api.set_audio_sample_batch(mad2_lr_audio_batch);
    e->api.set_input_poll(mad2_lr_input_poll);
    e->api.set_input_state(mad2_lr_input_state);
    e->api.init();
    e->core_loaded = 1;
    memset(&e->sysinfo, 0, sizeof e->sysinfo);
    e->api.get_system_info(&e->sysinfo);
    g_lr_callback_engine = NULL;
    e->used = 1;
    e->id = g_lr_next_id++;
    if (out_id) *out_id = e->id;
    pthread_mutex_unlock(&g_lr_mu);
    return 1;
fail:
    g_lr_callback_engine = NULL;
    if (e->core_loaded) {
        g_lr_callback_engine = e;
        if (e->api.deinit) e->api.deinit();
        g_lr_callback_engine = NULL;
        e->core_loaded = 0;
    }
    if (e->module) { dlclose(e->module); e->module = NULL; }
    memset(e, 0, sizeof *e);
    pthread_mutex_unlock(&g_lr_mu);
    return 0;
}

static int mad2_lr_load_game(long long id, const char *path, char *err, size_t errn) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    if (!e || !e->core_loaded) { snprintf(err, errn, "unknown libretro engine"); pthread_mutex_unlock(&g_lr_mu); return 0; }
    if (!path || !*path) { snprintf(err, errn, "game path is empty"); pthread_mutex_unlock(&g_lr_mu); return 0; }
    if (e->game_loaded) mad2_lr_unload_locked(e);
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, errn, "cannot open game file \"%s\"", path); pthread_mutex_unlock(&g_lr_mu); return 0; }
    e->last_error[0] = 0;
    e->hw_negotiated = 0; e->hw_reset = e->hw_destroy = NULL;
    snprintf(e->game_path, sizeof e->game_path, "%s", path);
    Mad2LrGameInfo info;
    memset(&info, 0, sizeof info);
    info.path = e->game_path;
    if (!e->sysinfo.need_fullpath) {
        if (fseek(f, 0, SEEK_END) != 0) { fclose(f); snprintf(err, errn, "cannot read game file \"%s\"", path); pthread_mutex_unlock(&g_lr_mu); return 0; }
        long sz = ftell(f);
        rewind(f);
        if (sz < 0 || sz > (512L << 20)) { fclose(f); snprintf(err, errn, "game file is too large"); pthread_mutex_unlock(&g_lr_mu); return 0; }
        e->rom_size = (size_t)sz;
        e->rom = (unsigned char *)malloc(e->rom_size ? e->rom_size : 1);
        if (!e->rom || (e->rom_size && fread(e->rom, 1, e->rom_size, f) != e->rom_size)) {
            fclose(f); free(e->rom); e->rom = NULL; e->rom_size = 0;
            snprintf(err, errn, "cannot read game file \"%s\"", path);
            pthread_mutex_unlock(&g_lr_mu); return 0;
        }
        info.data = e->rom; info.size = e->rom_size;
    }
    fclose(f);
    g_lr_callback_engine = e;
    if (!e->api.load_game(&info)) {
        e->game_loaded = 0;
        if (e->last_error[0]) snprintf(err, errn, "%s", e->last_error);
        else snprintf(err, errn, "core refused the game file (missing BIOS/firmware or unsupported format?)");
        g_lr_callback_engine = NULL;
        free(e->rom); e->rom = NULL; e->rom_size = 0;
        e->game_path[0] = 0;
        pthread_mutex_unlock(&g_lr_mu);
        return 0;
    }
    memset(&e->avinfo, 0, sizeof e->avinfo);
    e->api.get_system_av_info(&e->avinfo);
    e->fb_w = e->avinfo.geometry.base_width;
    e->fb_h = e->avinfo.geometry.base_height;
    e->game_loaded = 1;
    if (e->hw_negotiated) {
        unsigned w = e->avinfo.geometry.max_width ? e->avinfo.geometry.max_width : e->avinfo.geometry.base_width;
        unsigned h = e->avinfo.geometry.max_height ? e->avinfo.geometry.max_height : e->avinfo.geometry.base_height;
        if (w < 1) w = 640;
        if (h < 1) h = 480;
        char gerr[160];
        if (!mad2_lr_hw_make_fbo(e, w, h, gerr, sizeof gerr)) {
            snprintf(err, errn, "hardware render setup failed after load: %s", gerr);
            if (e->hw_destroy) e->hw_destroy();
            if (e->api.unload_game) e->api.unload_game();
            e->game_loaded = 0;
            g_lr_callback_engine = NULL;
            mad2_lr_hw_free(e);
            free(e->rom); e->rom = NULL; e->rom_size = 0;
            e->game_path[0] = 0;
            pthread_mutex_unlock(&g_lr_mu);
            return 0;
        }
        if (e->hw_reset) { mad2_lr_gl_current(); e->hw_reset(); e->hw_context_ready = 1; }
    }
    mad2_lr_audio_open(e, e->avinfo.timing.sample_rate);
    g_lr_callback_engine = NULL;
    pthread_mutex_unlock(&g_lr_mu);
    return 1;
}

static int mad2_lr_unload_game(long long id) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    int had = e && e->game_loaded;
    if (had) mad2_lr_unload_locked(e);
    pthread_mutex_unlock(&g_lr_mu);
    return had;
}

static int mad2_lr_close(long long id) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    if (!e) { pthread_mutex_unlock(&g_lr_mu); return 0; }
    mad2_lr_close_locked(e);
    pthread_mutex_unlock(&g_lr_mu);
    return 1;
}

static int mad2_lr_run(long long id, unsigned buttons, int lx, int ly, int rx, int ry, int pulse_r) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    if (!e || !e->game_loaded || !e->api.run) { pthread_mutex_unlock(&g_lr_mu); return 0; }
    e->buttons = buttons; e->lx = lx; e->ly = ly; e->rx = rx; e->ry = ry; e->pulse_r = pulse_r ? 1 : 0;
    if (e->hw_negotiated) mad2_lr_gl_current();
    g_lr_callback_engine = e;
    e->api.run();
    e->pulse_r = 0;
    g_lr_callback_engine = NULL;
    pthread_mutex_unlock(&g_lr_mu);
    return 1;
}

static int mad2_lr_reset(long long id) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    if (!e || !e->game_loaded) { pthread_mutex_unlock(&g_lr_mu); return 0; }
    g_lr_callback_engine = e;
    e->api.reset();
    g_lr_callback_engine = NULL;
    pthread_mutex_unlock(&g_lr_mu);
    return 1;
}

static int mad2_lr_get_frame(long long id, const unsigned char **pixels, int *w, int *h, unsigned long *serial) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    int ok = e && e->has_frame && e->fb && e->fb_w && e->fb_h;
    if (ok) {
        if (pixels) *pixels = e->fb;
        if (w) *w = (int)e->fb_w;
        if (h) *h = (int)e->fb_h;
        if (serial) *serial = e->fb_serial;
    }
    pthread_mutex_unlock(&g_lr_mu);
    return ok;
}

static long long mad2_lr_memory_size(long long id, unsigned kind) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    long long n = 0;
    if (e && e->game_loaded && e->api.get_memory_size) n = (long long)e->api.get_memory_size(kind);
    pthread_mutex_unlock(&g_lr_mu);
    return n;
}

static int mad2_lr_read_mem(long long id, unsigned kind, unsigned long addr, unsigned char *out, size_t len) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    int ok = 0;
    if (e && e->game_loaded && e->api.get_memory_data && e->api.get_memory_size && out) {
        size_t n = e->api.get_memory_size(kind);
        const unsigned char *d = (const unsigned char *)e->api.get_memory_data(kind);
        if (d && addr <= n && len <= n - addr) { memcpy(out, d + addr, len); ok = 1; }
    }
    pthread_mutex_unlock(&g_lr_mu);
    return ok;
}

static int mad2_lr_write_mem(long long id, unsigned kind, unsigned long addr, const unsigned char *in, size_t len) {
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    int ok = 0;
    if (e && e->game_loaded && e->api.get_memory_data && e->api.get_memory_size && in) {
        size_t n = e->api.get_memory_size(kind);
        unsigned char *d = (unsigned char *)e->api.get_memory_data(kind);
        if (d && addr <= n && len <= n - addr) { memcpy(d + addr, in, len); ok = 1; }
    }
    pthread_mutex_unlock(&g_lr_mu);
    return ok;
}

static int mad2_lr_info(long long id, Mad2LrInfo *out) {
    if (!out) return 0;
    memset(out, 0, sizeof *out);
    pthread_mutex_lock(&g_lr_mu);
    Mad2LrEngine *e = mad2_lr_get(id);
    int ok = e != NULL;
    if (ok) {
        out->loaded = e->used;
        out->core_loaded = e->core_loaded;
        out->game_loaded = e->game_loaded;
        out->width = e->fb_w; out->height = e->fb_h;
        out->base_width = e->avinfo.geometry.base_width;
        out->base_height = e->avinfo.geometry.base_height;
        out->max_width = e->avinfo.geometry.max_width;
        out->max_height = e->avinfo.geometry.max_height;
        out->fps = e->avinfo.timing.fps;
        out->sample_rate = e->avinfo.timing.sample_rate;
        out->pixel_format = e->pixel_format;
        out->hw_render = e->hw_allowed;
        out->hw_negotiated = e->hw_negotiated;
        out->frame_serial = e->fb_serial;
        snprintf(out->core_name, sizeof out->core_name, "%s", e->sysinfo.library_name ? e->sysinfo.library_name : "");
        snprintf(out->core_version, sizeof out->core_version, "%s", e->sysinfo.library_version ? e->sysinfo.library_version : "");
        snprintf(out->system_dir, sizeof out->system_dir, "%s", e->system_dir);
        snprintf(out->save_dir, sizeof out->save_dir, "%s", e->save_dir);
        snprintf(out->game_path, sizeof out->game_path, "%s", e->game_path);
    }
    pthread_mutex_unlock(&g_lr_mu);
    return ok;
}

#else /* MAD2_UWP: no user-supplied native core loading */
static const char *mad2_lr_platform_name(void) { return "uwp"; }
static int mad2_lr_available(char *err, size_t errn) {
    if (err && errn) snprintf(err, errn, "libretro cores are not supported in the UWP build");
    return 0;
}
static int mad2_lr_open(const char *owner, const char *core, const char *system_dir, const char *save_dir,
                        int allow_hw, const char *const *var_keys, const char *const *var_vals, int nvars,
                        long long *out_id, char *err, size_t errn) {
    (void)owner; (void)core; (void)system_dir; (void)save_dir; (void)allow_hw; (void)var_keys; (void)var_vals; (void)nvars;
    if (out_id) *out_id = 0;
    if (err && errn) snprintf(err, errn, "libretro cores are not supported in the UWP build");
    return 0;
}
static int mad2_lr_load_game(long long id, const char *path, char *err, size_t errn) {
    (void)id; (void)path; if (err && errn) snprintf(err, errn, "libretro engines are not supported in the UWP build"); return 0;
}
static int mad2_lr_unload_game(long long id) { (void)id; return 0; }
static int mad2_lr_close(long long id) { (void)id; return 0; }
static int mad2_lr_run(long long id, unsigned b, int lx, int ly, int rx, int ry, int pulse) {
    (void)id; (void)b; (void)lx; (void)ly; (void)rx; (void)ry; (void)pulse; return 0;
}
static int mad2_lr_reset(long long id) { (void)id; return 0; }
static int mad2_lr_get_frame(long long id, const unsigned char **p, int *w, int *h, unsigned long *s) {
    (void)id; (void)p; (void)w; (void)h; (void)s; return 0;
}
static long long mad2_lr_memory_size(long long id, unsigned kind) { (void)id; (void)kind; return 0; }
static int mad2_lr_read_mem(long long id, unsigned kind, unsigned long addr, unsigned char *out, size_t len) {
    (void)id; (void)kind; (void)addr; (void)out; (void)len; return 0;
}
static int mad2_lr_write_mem(long long id, unsigned kind, unsigned long addr, const unsigned char *in, size_t len) {
    (void)id; (void)kind; (void)addr; (void)in; (void)len; return 0;
}
static int mad2_lr_info(long long id, Mad2LrInfo *out) { (void)id; if (out) memset(out, 0, sizeof *out); return 0; }
static int mad2_lr_close_owner(const char *owner) { (void)owner; return 0; }
static long long mad2_lr_stamp(void) { return 0; }
static void mad2_lr_rollback_after(long long stamp) { (void)stamp; }
static void mad2_lr_close_all(void) {}
#endif /* MAD2_UWP */

#endif /* MAD2_NATIVE_LIBRETRO_H */
