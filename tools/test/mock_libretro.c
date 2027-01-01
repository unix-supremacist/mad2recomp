/* Minimal synthetic libretro core for headless tests of source/runtime/native_libretro.h.
 * Not an emulator: it never reads a real ROM, generates colored frames and records frontend
 * callbacks/input/options in its log. Compiled 32-bit for bin/mad2-retail during tests. */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define API_VERSION 1u
#define ENV_GET_CAN_DUPE 3u
#define ENV_GET_VARIABLE 15u
#define ENV_SET_VARIABLES 16u
#define ENV_GET_LOG_INTERFACE 27u
#define ENV_GET_SYSTEM_DIRECTORY 9u
#define ENV_SET_PIXEL_FORMAT 10u
#define ENV_SET_HW_RENDER 14u
#define ENV_GET_SAVE_DIRECTORY 31u

#define PIXEL_0RGB1555 0
#define PIXEL_XRGB8888 1
#define PIXEL_RGB565 2

#define HW_CONTEXT_NONE 0
#define HW_CONTEXT_OPENGL 1

#define DEVICE_JOYPAD 1
#define DEVICE_ANALOG 5
#define JOYPAD_MASK 256

typedef bool (*env_cb)(unsigned cmd, void *data);
typedef void (*video_cb)(const void *data, unsigned width, unsigned height, size_t pitch);
typedef void (*audio_sample_cb)(int16_t left, int16_t right);
typedef size_t (*audio_batch_cb)(const int16_t *data, size_t frames);
typedef void (*input_poll_cb)(void);
typedef int16_t (*input_state_cb)(unsigned port, unsigned device, unsigned index, unsigned id);
typedef void (*log_printf_t)(int level, const char *fmt, ...);
typedef struct { log_printf_t log; } log_callback_t;
typedef struct { const char *key; const char *value; } variable_t;
typedef void (*hw_reset_cb)(void);
typedef uintptr_t (*hw_get_framebuffer_cb)(void);
typedef void *(*hw_get_proc_cb)(const char *sym);
typedef struct {
    int context_type;
    hw_reset_cb context_reset;
    hw_get_framebuffer_cb get_current_framebuffer;
    hw_get_proc_cb get_proc_address;
    bool depth;
    bool stencil;
    bool bottom_left_origin;
    unsigned version_major, version_minor;
    bool cache_context;
    void (*context_destroy)(void);
    bool debug_context;
} hw_render_t;
typedef struct { const char *path; const void *data; size_t size; const char *meta; } game_info_t;
typedef struct {
    const char *library_name, *library_version, *valid_extensions;
    bool need_fullpath, block_extract;
} system_info_t;
typedef struct { unsigned base_width, base_height, max_width, max_height; float aspect_ratio; } geometry_t;
typedef struct { double fps, sample_rate; } timing_t;
typedef struct { geometry_t geometry; timing_t timing; } av_info_t;

static env_cb g_env;
static video_cb g_video;
static audio_sample_cb g_audio_sample;
static audio_batch_cb g_audio_batch;
static input_poll_cb g_input_poll;
static input_state_cb g_input_state;
static log_printf_t g_log;
static int g_inited, g_loaded, g_pixel_format = PIXEL_RGB565;
static int g_is_n64, g_is_fds;
static unsigned g_width = 256, g_height = 240;
static unsigned g_frame;
static int g_hw_requested, g_hw_ok, g_hw_ctx_reset;
static hw_render_t g_hw;
static unsigned char g_ram[2048];
static unsigned char g_rtc[16];
static unsigned char g_fb[1024 * 1024 * 4];
static int g_last_input_mask = -1, g_last_r = -1;
static int g_last_n64_btn = -1, g_last_lx = 999999, g_last_ly = 999999, g_last_rx = 999999, g_last_ry = 999999;
static int g_last_w = -1, g_last_l = -1, g_last_a = -1, g_last_hard = -1;
static int g_last_evq = -1, g_last_areaq = -1, g_last_evbuf = -1, g_last_areabuf = -1;

static void lg(const char *fmt, ...) {
    if (!g_log) return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    g_log(2, "mock-lr: %s\n", buf);
}

static int env_int(const char *name, int def) {
    const char *v = getenv(name);
    if (!v || !*v) return def;
    return atoi(v);
}

static unsigned parse_color(int which) {
    const char *e = NULL;
    if (which == 0) {
        int sw = env_int("MOCK_LR_SWITCH_FRAME", 0);
        int switched = sw > 0 && (int)g_frame >= sw;
        e = getenv(switched ? "MOCK_LR_COLOR_TOP2" : "MOCK_LR_COLOR_TOP");
    } else {
        e = getenv("MOCK_LR_COLOR_BOTTOM");
    }
    unsigned v = 0x00D0D0FFu;
    if (e && *e) v = (unsigned)strtoul(e, NULL, 16);
    return v & 0xFFFFFFu;
}

static void gl_clear_rect(unsigned rgb, int x, int y, int w, int h) {
    if (!g_hw_ok || !g_hw.get_proc_address || !g_hw.get_current_framebuffer || w <= 0 || h <= 0) return;
    typedef void (*ClearColorFn)(float, float, float, float);
    typedef void (*ClearFn)(unsigned);
    typedef void (*BindFbFn)(unsigned, unsigned);
    typedef void (*ViewportFn)(int, int, int, int);
    typedef void (*EnableFn)(unsigned);
    typedef void (*ScissorFn)(int, int, int, int);
    ClearColorFn cc = (ClearColorFn)g_hw.get_proc_address("glClearColor");
    ClearFn cl = (ClearFn)g_hw.get_proc_address("glClear");
    BindFbFn bf = (BindFbFn)g_hw.get_proc_address("glBindFramebuffer");
    ViewportFn vp = (ViewportFn)g_hw.get_proc_address("glViewport");
    EnableFn en = (EnableFn)g_hw.get_proc_address("glEnable");
    EnableFn dis = (EnableFn)g_hw.get_proc_address("glDisable");
    ScissorFn sc = (ScissorFn)g_hw.get_proc_address("glScissor");
    if (!cc || !cl || !bf || !vp || !en || !dis || !sc) return;
    bf(0x8D40u, (unsigned)g_hw.get_current_framebuffer());
    vp(x, y, w, h);
    en(0x0C11u /* GL_SCISSOR_TEST */);
    sc(x, y, w, h);
    cc((float)((rgb >> 16) & 255) / 255.0f, (float)((rgb >> 8) & 255) / 255.0f, (float)(rgb & 255) / 255.0f, 1.0f);
    cl(0x00004000u);
    dis(0x0C11u);
}

static void hw_context_reset(void) {
    g_hw_ctx_reset = 1;
    lg("hw context_reset");
}

static void fill_software_frame(void) {
    size_t bpp = g_pixel_format == PIXEL_XRGB8888 ? 4 : 2;
    if ((size_t)g_width * (size_t)g_height * bpp > sizeof g_fb) return;
    unsigned top_rgb = parse_color(0), bottom_rgb = parse_color(1);
    int stripes = env_int("MOCK_LR_STRIPES", 0);
    for (unsigned y = 0; y < g_height; y++) {
        unsigned rgb = (stripes && y >= g_height / 2) ? bottom_rgb : top_rgb;
        unsigned r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
        for (unsigned x = 0; x < g_width; x++) {
            unsigned char *p = g_fb + ((size_t)y * g_width + x) * bpp;
            if (g_pixel_format == PIXEL_XRGB8888) {
                p[0] = (unsigned char)b; p[1] = (unsigned char)g; p[2] = (unsigned char)r; p[3] = 0xFF;
            } else if (g_pixel_format == PIXEL_RGB565) {
                unsigned v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
                p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)(v >> 8);
            } else {
                unsigned v = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
                p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)(v >> 8);
            }
        }
    }
}

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int path_has_ext(const char *path, const char *ext) {
    if (!path) return 0;
    size_t n = strlen(path), m = strlen(ext);
    if (n < m) return 0;
    const char *p = path + n - m;
    for (size_t i = 0; i < m; i++) {
        char a = p[i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

unsigned retro_api_version(void) { return API_VERSION; }

static void mock_get_log_interface(void) {
    if (g_log || !g_env) return;
    log_callback_t cb;
    memset(&cb, 0, sizeof cb);
    if (g_env(ENV_GET_LOG_INTERFACE, &cb)) g_log = cb.log;
}

void retro_init(void) {
    g_inited = 1;
    mock_get_log_interface();
    lg("init");
}

void retro_deinit(void) {
    lg("deinit");
    g_inited = 0;
    g_loaded = 0;
}

void retro_get_system_info(system_info_t *info) {
    memset(info, 0, sizeof *info);
    info->library_name = getenv("MOCK_LR_NAME") ? getenv("MOCK_LR_NAME") : "MockLibretro";
    info->library_version = "1.0";
    info->valid_extensions = "nes|fds|z64|bin";
    info->need_fullpath = env_int("MOCK_LR_NEED_FULLPATH", 0) != 0;
    info->block_extract = false;
}

void retro_get_system_av_info(av_info_t *info) {
    memset(info, 0, sizeof *info);
    info->geometry.base_width = g_width;
    info->geometry.base_height = g_height;
    info->geometry.max_width = g_width;
    info->geometry.max_height = g_height;
    info->geometry.aspect_ratio = (float)g_width / (float)g_height;
    info->timing.fps = 60.0;
    info->timing.sample_rate = env_int("MOCK_LR_SAMPLE_RATE", 44100);
}

void retro_set_environment(env_cb cb) {
    g_env = cb;
    if (g_env) {
        mock_get_log_interface();
        int fmt = env_int("MOCK_LR_PIXEL_FORMAT", PIXEL_RGB565);
        if (fmt < 0 || fmt > 2) fmt = PIXEL_RGB565;
        if (g_env(ENV_SET_PIXEL_FORMAT, &fmt)) g_pixel_format = fmt;
        const char *w = getenv("MOCK_LR_WIDTH"); if (w && atoi(w) > 0) g_width = (unsigned)atoi(w);
        const char *h = getenv("MOCK_LR_HEIGHT"); if (h && atoi(h) > 0) g_height = (unsigned)atoi(h);
        const char *sys = NULL, *sav = NULL;
        if (g_env(ENV_GET_SYSTEM_DIRECTORY, &sys)) lg("system_dir=%s", sys ? sys : "?</null>");
        if (g_env(ENV_GET_SAVE_DIRECTORY, &sav)) lg("save_dir=%s", sav ? sav : "?</null>");
        bool dupe = false;
        if (g_env(ENV_GET_CAN_DUPE, &dupe)) lg("can_dupe=%d", dupe ? 1 : 0);
    }
}
void retro_set_video_refresh(video_cb cb) { g_video = cb; }
void retro_set_audio_sample(audio_sample_cb cb) { g_audio_sample = cb; }
void retro_set_audio_sample_batch(audio_batch_cb cb) { g_audio_batch = cb; }
void retro_set_input_poll(input_poll_cb cb) { g_input_poll = cb; }
void retro_set_input_state(input_state_cb cb) { g_input_state = cb; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }

bool retro_load_game(const game_info_t *info) {
    const char *game_path = info && info->path ? info->path : "";
    g_is_fds = path_has_ext(game_path, ".fds");
    g_is_n64 = path_has_ext(game_path, ".z64") || path_has_ext(game_path, ".n64") || path_has_ext(game_path, ".v64");
    if (g_env) {
        int fmt = env_int("MOCK_LR_PIXEL_FORMAT", PIXEL_RGB565);
        if (fmt < 0 || fmt > 2) fmt = PIXEL_RGB565;
        if (g_env(ENV_SET_PIXEL_FORMAT, &fmt)) g_pixel_format = fmt;
    }
    if (env_int("MOCK_LR_FAIL_LOAD", 0)) {
        lg("load_game refused (MOCK_LR_FAIL_LOAD)");
        return false;
    }
    if (env_int("MOCK_LR_REQUIRE_BIOS", 0) && (g_is_fds || env_int("MOCK_LR_REQUIRE_BIOS_ALL", 0))) {
        const char *sys = NULL;
        if (!g_env || !g_env(ENV_GET_SYSTEM_DIRECTORY, &sys) || !sys) {
            lg("load_game refused: no system directory");
            return false;
        }
        char path[1024];
        snprintf(path, sizeof path, "%s/disksys.rom", sys);
        if (!file_exists(path)) {
            lg("load_game refused: missing %s", path);
            return false;
        }
        lg("found bios %s", path);
    }
    if (env_int("MOCK_LR_LOG_VARS", 0) && g_env) {
        static const char *const keys[] = {
            "mupen64plus-rdp-plugin", "mupen64plus-cpucore", "mupen64plus-rsp-plugin",
            "mupen64plus-astick-deadzone", "mupen64plus-astick-sensitivity",
            "mupen64plus-EnableTextureCache", "mupen64plus-EnableLODEmulation",
            "mupen64plus-EnableShadersStorage", "mupen64plus-txFilterIgnoreBG",
            "mupen64plus-MaxTxCacheSize",
        };
        for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++) {
            variable_t v;
            v.key = keys[i]; v.value = NULL;
            bool ok = g_env(ENV_GET_VARIABLE, &v);
            lg("var %s=%s", keys[i], ok && v.value ? v.value : "-");
        }
    }
    memset(g_ram, 0, sizeof g_ram);
    memset(g_rtc, 0, sizeof g_rtc);
    if (env_int("MOCK_LR_MUSIC_SIM", 0)) { g_ram[0x00f4] = 0x10; g_ram[0x00fb] = 0x10; }
    g_frame = 0;
    g_last_input_mask = -1; g_last_r = -1;
    g_last_n64_btn = -1; g_last_lx = 999999; g_last_ly = 999999; g_last_rx = 999999; g_last_ry = 999999;
    g_last_w = -1; g_last_l = -1; g_last_a = -1; g_last_hard = -1;
    g_last_evq = -1; g_last_areaq = -1; g_last_evbuf = -1; g_last_areabuf = -1;
    g_loaded = 1;
    g_hw_requested = env_int("MOCK_LR_HW", 0);
    g_hw_ok = 0;
    g_hw_ctx_reset = 0;
    if (g_hw_requested && g_env) {
        memset(&g_hw, 0, sizeof g_hw);
        g_hw.context_type = env_int("MOCK_LR_HW_TYPE", HW_CONTEXT_OPENGL);
        g_hw.context_reset = hw_context_reset;
        g_hw.depth = true;
        g_hw.stencil = false;
        g_hw.bottom_left_origin = false;
        g_hw.version_major = 2; g_hw.version_minor = 1;
        bool ok = g_env(ENV_SET_HW_RENDER, &g_hw);
        lg("hw_render requested type=%d accepted=%d", g_hw.context_type, ok ? 1 : 0);
        if (!ok && env_int("MOCK_LR_HW_REQUIRED", 0)) {
            g_loaded = 0;
            return false;
        }
        g_hw_ok = ok ? 1 : 0;
    }
    lg("load_game path=%s data=%s size=%zu", info && info->path ? info->path : "(null)",
       info && info->data ? "yes" : "no", info ? info->size : 0);
    return true;
}

void retro_unload_game(void) {
    lg("unload_game");
    g_loaded = 0;
    g_hw_ok = 0;
}

void retro_reset(void) {
    lg("reset");
    memset(g_ram, 0, sizeof g_ram);
    g_frame = 0;
}

void retro_run(void) {
    if (!g_loaded) return;
    if (g_input_poll) g_input_poll();
    const char *force_n64 = getenv("MOCK_LR_MODE_N64");
    int mode_n64 = g_is_n64 || (force_n64 && atoi(force_n64) != 0);
    if (g_input_state) {
        if (!mode_n64) {
            unsigned mask = (unsigned)(g_input_state(0, DEVICE_JOYPAD, 0, JOYPAD_MASK) & 0xFFFF);
            int r = g_input_state(0, DEVICE_JOYPAD, 0, 11) ? 1 : 0;
            if ((int)mask != g_last_input_mask) {
                lg("nes_mask=0x%04x A=%d B=%d SELECT=%d START=%d UP=%d DOWN=%d LEFT=%d RIGHT=%d",
                   mask, g_input_state(0, DEVICE_JOYPAD, 0, 8) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 0) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 2) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 3) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 4) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 5) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 6) ? 1 : 0,
                   g_input_state(0, DEVICE_JOYPAD, 0, 7) ? 1 : 0);
                g_last_input_mask = (int)mask;
            }
            if (r && !g_last_r) lg("fds_r_pulse_seen=1");
            g_last_r = r;
        } else {
            int btn = g_input_state(0, DEVICE_JOYPAD, 0, JOYPAD_MASK);
            int lx = g_input_state(0, DEVICE_ANALOG, 0, 0);
            int ly = g_input_state(0, DEVICE_ANALOG, 0, 1);
            int rx = g_input_state(0, DEVICE_ANALOG, 1, 0);
            int ry = g_input_state(0, DEVICE_ANALOG, 1, 1);
            if (btn != g_last_n64_btn || lx != g_last_lx || ly != g_last_ly || rx != g_last_rx || ry != g_last_ry) {
                lg("n64_btn=0x%04x lx=%d ly=%d rx=%d ry=%d", btn & 0xFFFF, lx, ly, rx, ry);
                g_last_n64_btn = btn; g_last_lx = lx; g_last_ly = ly; g_last_rx = rx; g_last_ry = ry;
            }
            /* Probe a named button state too (Xbox A -> Retro B id 0, X -> Retro Y id 1). */
            int rb = g_input_state(0, DEVICE_JOYPAD, 0, 0) ? 1 : 0;
            int ry2 = g_input_state(0, DEVICE_JOYPAD, 0, 1) ? 1 : 0;
            if (rb || ry2) {
                /* encoded in the mask log line via JOYPAD_MASK already */
            }
        }
    }
    if (env_int("MOCK_LR_LOG_RAM", 0)) {
        int w = g_ram[0x075f], l = g_ram[0x075c], a = g_ram[0x0760], hard = g_ram[0x07fb];
        if (w != g_last_w || l != g_last_l || a != g_last_a || hard != g_last_hard) {
            lg("nes_ram world=%d level=%d area=%d hard=%d", w, l, a, hard);
            g_last_w = w; g_last_l = l; g_last_a = a; g_last_hard = hard;
        }
        int evq = g_ram[0x00fc], areaq = g_ram[0x00fb], evbuf = g_ram[0x07b1], areabuf = g_ram[0x00f4];
        if (evq != g_last_evq || areaq != g_last_areaq || evbuf != g_last_evbuf || areabuf != g_last_areabuf) {
            lg("music evq=%d areaq=%d evbuf=%d areabuf=%d", evq, areaq, evbuf, areabuf);
            g_last_evq = evq; g_last_areaq = areaq; g_last_evbuf = evbuf; g_last_areabuf = areabuf;
        }
    }
    if (env_int("MOCK_LR_FDS_SIM", 0) && !mode_n64 && g_is_fds) {
        if (g_frame == 5) g_ram[0x07fc] = 2;
        if (g_frame == 8) g_ram[0x07fc] = 3;
        if (g_frame == 11) g_ram[0x07fc] = 1;
    }
    if (env_int("MOCK_LR_NES_SIM", 0) && !mode_n64 && !g_is_fds) {
        if (g_frame == 5) { g_ram[0x0770] = 1; g_ram[0x075f] = 0; g_ram[0x075c] = 0; }
        if (g_frame == 15) { g_ram[0x075f] = 0; g_ram[0x075c] = 1; }
    }
    g_frame++;
    if (env_int("MOCK_LR_AUDIO", 0)) {
        int16_t samples[8] = {0};
        if (g_audio_batch) g_audio_batch(samples, 4);
        if (g_audio_sample) g_audio_sample(0, 0);
    }
    if (g_hw_ok) {
        unsigned top_rgb = parse_color(0), bottom_rgb = parse_color(1);
        if (env_int("MOCK_LR_STRIPES", 0)) {
            /* OpenGL y=0 is the bottom; the frontend flips rows on readback, so put TOP in the GL top half. */
            gl_clear_rect(bottom_rgb, 0, 0, (int)g_width, (int)g_height);
            gl_clear_rect(top_rgb, 0, (int)g_height / 2, (int)g_width, (int)g_height - (int)g_height / 2);
        } else {
            gl_clear_rect(top_rgb, 0, 0, (int)g_width, (int)g_height);
        }
        if (g_video) g_video((const void *)(intptr_t)-1, g_width, g_height, 0);
    } else {
        fill_software_frame();
        size_t pitch = (size_t)g_width * (g_pixel_format == PIXEL_XRGB8888 ? 4 : 2);
        if (g_video) g_video(g_fb, g_width, g_height, pitch);
    }
}

void *retro_get_memory_data(unsigned id) {
    if (id == 0 || id == 2) return g_ram;
    if (id == 1) return g_rtc;
    return NULL;
}

size_t retro_get_memory_size(unsigned id) {
    if (id == 0 || id == 2) return sizeof g_ram;
    if (id == 1) return sizeof g_rtc;
    return 0;
}
