/* Android: how the program starts, and what bionic does not have.
 * The app is SDL's own activity; it loads libmain.so (all the translated code and this runtime) and calls SDL_main. Everything a player would set in
 * the launcher comes from a text file, settings.txt, in the app's folder on the phone (Android/data/recomp.mad2/files): NAME=value lines, the same
 * names the launcher puts into the environment; my-settings.txt next to it is read after it and is never written by the launcher. The same folder has
 * the game (game/), the saves (saves/) and the log (mad2.log). */
#ifndef MAD2_NATIVE_ANDROID_H
#define MAD2_NATIVE_ANDROID_H
#ifdef MAD2_ANDROID_MAIN      /* second part: at the end of linux_runtime64.c */
#undef getenv
#include <jni.h>
#include <sys/stat.h>
#include <sched.h>
#include <android/log.h>
#include <dlfcn.h>
/* the screen in pixels, before SDL opens its window: the game's picture gets the same shape */
static void mad2_android_screen(void *(*env)(void), void *(*act)(void), int *w, int *h) {
    JNIEnv *e = env(); jobject a = act(); if (!e || !a) return;
    jclass c = (*e)->GetObjectClass(e, a);
    jobject wm = (*e)->CallObjectMethod(e, a, (*e)->GetMethodID(e, c, "getWindowManager", "()Landroid/view/WindowManager;"));
    jobject d = (*e)->CallObjectMethod(e, wm, (*e)->GetMethodID(e, (*e)->GetObjectClass(e, wm), "getDefaultDisplay", "()Landroid/view/Display;"));
    jclass mc = (*e)->FindClass(e, "android/util/DisplayMetrics"); jobject m = (*e)->NewObject(e, mc, (*e)->GetMethodID(e, mc, "<init>", "()V"));
    (*e)->CallVoidMethod(e, d, (*e)->GetMethodID(e, (*e)->GetObjectClass(e, d), "getRealMetrics", "(Landroid/util/DisplayMetrics;)V"), m);
    int x = (*e)->GetIntField(e, m, (*e)->GetFieldID(e, mc, "widthPixels", "I")), y = (*e)->GetIntField(e, m, (*e)->GetFieldID(e, mc, "heightPixels", "I"));
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionClear(e); return; }
    *w = x > y ? x : y; *h = x > y ? y : x;
}
/* DXVK 2.5.3 needs Vulkan 1.3; DXVK-Sarek v1.15 does with 1.1. Ask the loader for the highest device
 * API version before loading either. No Vulkan headers here: only the first fields of the two structs
 * and a 4 KB buffer for the properties. */
static unsigned mad2_android_vulkan_version(void) {
    void *v = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!v) return 0;
    void *(*gipa)(void *, const char *) = (void *(*)(void *, const char *))dlsym(v, "vkGetInstanceProcAddr");
    unsigned best = 0;
    if (gipa) {
        int (*create)(const void *, const void *, void **) = (int (*)(const void *, const void *, void **))gipa(NULL, "vkCreateInstance");
        if (!create) create = (int (*)(const void *, const void *, void **))dlsym(v, "vkCreateInstance");
        if (create) {
            struct { unsigned sType; const void *pNext; const char *name; unsigned ver; const char *engine; unsigned ever; unsigned api; } app = { 0, NULL, "mad2", 0, "mad2", 0, 0x00401000u };
            struct { unsigned sType; const void *pNext; unsigned flags; const void *app; unsigned layerCount; const void *layers; unsigned extCount; const void *exts; } ci = { 1, NULL, 0, &app, 0, NULL, 0, NULL };
            void *inst = NULL;
            if (create(&ci, NULL, &inst) == 0 && inst) {
                typedef int (*enum_fn)(void *, unsigned *, void **);
                enum_fn en = (enum_fn)gipa(inst, "vkEnumeratePhysicalDevices");
                void (*props)(void *, void *) = (void (*)(void *, void *))gipa(inst, "vkGetPhysicalDeviceProperties");
                void (*destroy)(void *, const void *) = (void (*)(void *, const void *))gipa(inst, "vkDestroyInstance");
                unsigned n = 0;
                if (en && props && en(inst, &n, NULL) == 0 && n) {
                    void *devs[16]; if (n > 16) n = 16;
                    if (en(inst, &n, devs) == 0) for (unsigned i = 0; i < n; i++) {
                        struct { unsigned api; unsigned char rest[4092]; } p;
                        memset(&p, 0, sizeof p); props(devs[i], &p);
                        if (p.api > best) best = p.api;
                    }
                }
                if (destroy) destroy(inst, NULL);
            }
        }
    }
    dlclose(v);
    return best;
}

__attribute__((visibility("default"))) int SDL_main(int argc, char **argv) {
    (void)argc; (void)argv; static char p[8][600];
    void *sdl = dlopen("libSDL3.so", RTLD_NOW);
    const char *(*ext)(void) = (const char *(*)(void))dlsym(sdl, "SDL_GetAndroidExternalStoragePath"), *(*in)(void) = (const char *(*)(void))dlsym(sdl, "SDL_GetAndroidInternalStoragePath");
    const char *dir = ext ? ext() : NULL, *own = in ? in() : NULL;
    if (!dir || chdir(dir)) { __android_log_print(ANDROID_LOG_ERROR, "mad2", "no folder: %s", dir ? dir : "?"); return 1; }
    if (freopen("mad2.log", "w", stderr)) setvbuf(stderr, NULL, _IOLBF, 4096);
    static const char *const fixed[][2] = { { "MAD2_DEMO", "1" }, { "MAD2_RETAIL", "1" }, { "MAD2_ANY_LEVEL", "1" }, { "MAD2_HAVOK_REAL", "1" }, { "MAD2_AWL_INIT_FORCEC", "1" },
        { "MAD2_BOOT_EVENT2", "0xB0" }, { "MAD2_BOOT_EVENT3", "0xB0" }, { "MAD2_BOOT_EVENT3_AT", "150" }, { "MAD2_BOOT_EVENT3_EVERY", "120" }, { "MAD2_ARK_FORCE", "0" },
        { "MAD2_NATIVE_XINPUT", "1" }, { "MAD2_NATIVE_D3DX_CTAB", "1" }, { "MAD2_NATIVE_D3DX_SEMANTICS", "1" }, { "MAD2_MOUSE_CAPTURE", "off" }, { "MAD2_WINDOW_MODE", "borderless" },
        { "MAD2_SDL_LIB", "libSDL3.so" }, { "MAD2_NATIVE_D3DX_COMPILER", "libvkd3d-shader.so" }, { "DXVK_WSI_DRIVER", "SDL3" }, { "DXVK_LOG_PATH", "none" },
        { "MAD2_GAME_DIR", "game" }, { "MAD2_EXE_IMAGE", "game/Mad2Demo.exe" }, { "MAD2_OVERRIDE_DIR", "override" }, { "MAD2_SAVE_DIR", "saves" }, { "MAD2_MODS_DIR", "mods" } };
    for (int k = 0; k < 2; k++) {
        FILE *f = fopen(k ? "my-settings.txt" : "settings.txt", "r");
        for (char l[1024]; f && fgets(l, sizeof l, f);) { l[strcspn(l, "\r\n")] = 0; char *v = strchr(l, '='); if (!v || *l == '#') continue; *v = 0; setenv(l, v + 1, 1); }
        if (f) fclose(f);
    }
    static char own_file[600]; snprintf(own_file, sizeof own_file, "%s/my-settings.txt", dir); setenv("MAD2_SETTINGS_FILE", own_file, 0);      /* the menu's page Settings writes it */
    if (getenv("MAD2_ONE_CORE")) {      /* a test for a phone with strange crashes: on one core the order of memory accesses cannot matter */
        cpu_set_t one; CPU_ZERO(&one); CPU_SET(sched_getcpu() < 0 ? 0 : sched_getcpu(), &one); fprintf(stderr, "mad2-android: one core: %d\n", sched_setaffinity(0, sizeof one, &one)); }
    for (unsigned i = 0; i < sizeof fixed / sizeof *fixed; i++) {      /* a name of ours that is a file or folder: with its full path */
        const char *v = fixed[i][1]; if (i >= sizeof fixed / sizeof *fixed - 5) { static int n; snprintf(p[n], sizeof p[n], "%s/%s", dir, v); v = p[n++]; } setenv(fixed[i][0], v, 0);
    }
    {   /* Which Direct3D 9: DXVK 2.5.3 needs Vulkan 1.3, DXVK-Sarek v1.15 works on 1.1. An explicit
         * MAD2_DXVK_LIB (settings or environment) wins; MAD2_DXVK_SAREK=1|0 forces one; DXVK_SAREK_ETC2=1
         * (launcher --phone, converted game data) requires Sarek; otherwise by the driver. */
        const char *e = getenv("MAD2_DXVK_LIB");
        if (!e || !*e) {
            const char *f = getenv("MAD2_DXVK_SAREK"), *etc2 = getenv("DXVK_SAREK_ETC2");
            unsigned vk = mad2_android_vulkan_version(); int sarek;
            if (f && *f) sarek = strcmp(f, "0") != 0;
            else if (etc2 && *etc2 && strcmp(etc2, "0") != 0) sarek = 1;      /* converted ETC2 game data needs Sarek */
            else sarek = !vk || vk < 0x00403000u;
            setenv("MAD2_DXVK_LIB", sarek ? "libdxvk_d3d9_sarek.so" : "libdxvk_d3d9.so", 1);
            fprintf(stderr, "mad2-android: Vulkan %u.%u -> %s%s\n", vk >> 22, (vk >> 12) & 1023u, sarek ? "DXVK-Sarek" : "DXVK", etc2 && *etc2 && strcmp(etc2, "0") != 0 ? " (ETC2 textures)" : "");
        }
    }
    setenv("MAD2_FPS_LIMIT", "60", 0);         /* many phones show 120 pictures a second; the game's physics are made for 60 */
    setenv("XDG_CACHE_HOME", own ? own : dir, 0); setenv("DXVK_STATE_CACHE_PATH", own ? own : dir, 0); setenv("HOME", own ? own : dir, 0);
    umask(0); mkdir(getenv("MAD2_SAVE_DIR"), 0777); mkdir(getenv("MAD2_MODS_DIR"), 0777); mkdir(getenv("MAD2_OVERRIDE_DIR"), 0777);      /* (adb reads the saves) */
    if (access(getenv("MAD2_EXE_IMAGE"), R_OK) || access("input/recomp-retail/igCore.dll", R_OK)) {
        bool (*box)(unsigned, const char *, const char *, void *) = (bool (*)(unsigned, const char *, const char *, void *))dlsym(sdl, "SDL_ShowSimpleMessageBox");
        fprintf(stderr, "mad2-android: no game files in %s\n", dir); if (box) box(0x10, "The game is not on this phone yet", "Connect the phone to your PC and press Send on the page Android phone of the launcher.", NULL); return 1; }
    int w = 1280, h = 720, lines = getenv("MAD2_ANDROID_LINES") ? atoi(getenv("MAD2_ANDROID_LINES")) : 720;      /* the picture's height; the phone scales it up */
    mad2_android_screen((void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv"), (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity"), &w, &h);
    if (h > 0) { char s[40]; snprintf(s, sizeof s, "%dx%d", (w * lines / h + 1) & ~1, lines); setenv("MAD2_WINDOW_SIZE", s, 0); }
    fprintf(stderr, "mad2-android: screen %dx%d, picture %s, folder %s\n", w, h, getenv("MAD2_WINDOW_SIZE"), dir);
    int rv = mad2_runtime_main(); fflush(NULL); return rv;
}
#else
#include <unwind.h>
#include <unistd.h>
#include <dlfcn.h>
struct mad2_bt { void **p; int n, max; };
static _Unwind_Reason_Code mad2_bt_step(struct _Unwind_Context *c, void *a) { struct mad2_bt *b = a; uintptr_t ip = _Unwind_GetIP(c); if (ip && b->n < b->max) b->p[b->n++] = (void *)ip; return b->n < b->max ? _URC_NO_REASON : _URC_END_OF_STACK; }
static int backtrace(void **p, int max) { struct mad2_bt b = { p, 0, max }; _Unwind_Backtrace(mad2_bt_step, &b); return b.n; }      /* (bionic has it from Android 13) */
static void backtrace_symbols_fd(void *const *p, int n, int fd) {
    for (int i = 0; i < n; i++) { Dl_info d = { 0 }; char l[300]; const char *f = dladdr(p[i], &d) && d.dli_fname ? strrchr(d.dli_fname, '/') : NULL;
        int k = snprintf(l, sizeof l, "%s(%s+0x%lx) [%p]\n", f ? f + 1 : "?", d.dli_sname ? d.dli_sname : "", (unsigned long)((char *)p[i] - (char *)d.dli_fbase), p[i]); (void)!write(fd, l, (size_t)(k < 299 ? k : 299)); }
}
#endif
#endif
