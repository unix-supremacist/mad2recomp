/* Native32 XInputGetState bridge to actual SDL3 gamepads.
 * Enabled only by MAD2_NATIVE_XINPUT. A neutral SDL virtual pad may be
 * explicitly attached for bring-up using MAD2_VIRTUAL_GAMEPAD; it is not a
 * physical controller and supplies no autonomous button presses.
 * SDL calls are resolved dynamically from the same library used by DXVK.
 */
#ifdef _WIN32
#define MAD2_SDL_DEFAULT_LIB "SDL3.dll"
#else
#define MAD2_SDL_DEFAULT_LIB "tools/native32/usr/lib32/libSDL3.so.0"
#endif
#ifndef MAD2_NATIVE_XINPUT_H
#define MAD2_NATIVE_XINPUT_H
#include <SDL3/SDL.h>
#include <pthread.h>
#ifndef _WIN32
#include <dlfcn.h>
#endif

static pthread_mutex_t mad2_xi_lock = PTHREAD_MUTEX_INITIALIZER;
typedef struct {
    SDL_JoystickID id;
    SDL_Gamepad *pad;
    u32 packet;
    u8 previous[12];
    int have_previous;
    int player;                      /* 1..4 once this pad was used, in the order of first use */
} Mad2XInputSlot;
static Mad2XInputSlot mad2_xi_slot[4];
static int mad2_xi_ready;
static void *mad2_xi_sdl;
static __typeof__(&SDL_InitSubSystem) xi_init;
static __typeof__(&SDL_GetGamepads) xi_get_pads;
static __typeof__(&SDL_OpenGamepad) xi_open;
static __typeof__(&SDL_CloseGamepad) xi_close;
static __typeof__(&SDL_GamepadConnected) xi_connected;
static __typeof__(&SDL_GetGamepadButton) xi_button;
static __typeof__(&SDL_GetGamepadAxis) xi_axis;
static __typeof__(&SDL_UpdateGamepads) xi_update;
static __typeof__(&SDL_free) xi_free;
static __typeof__(&SDL_AttachVirtualJoystick) xi_attach_virtual;
static __typeof__(&SDL_IsJoystickVirtual) xi_is_virtual;
static __typeof__(&SDL_GetGamepadName) xi_name;
static __typeof__(&SDL_GetGamepadVendor) xi_vendor;
static __typeof__(&SDL_GetGamepadProduct) xi_product;
static __typeof__(&SDL_GetGamepadType) xi_type;
static __typeof__(&SDL_RumbleGamepad) xi_rumble;
static __typeof__(&SDL_GetJoysticks) xi_get_sticks;
static __typeof__(&SDL_IsGamepad) xi_is_gamepad;
static __typeof__(&SDL_OpenJoystick) xi_stick_open;
static __typeof__(&SDL_CloseJoystick) xi_stick_close;
static __typeof__(&SDL_GetNumJoystickAxes) xi_stick_axes;
static __typeof__(&SDL_GetNumJoystickButtons) xi_stick_buttons;
static __typeof__(&SDL_GetNumJoystickHats) xi_stick_hats;
static __typeof__(&SDL_GetJoystickNameForID) xi_stick_name;
static __typeof__(&SDL_SetGamepadMapping) xi_set_mapping;
static __typeof__(&SDL_AddGamepadMappingsFromFile) xi_mapping_file;
#define XI_LOAD(dst, name) do { *(void **)(&(dst))=dlsym(mad2_xi_sdl, "SDL_" #name); if (!(dst)) return 0; } while (0)
static int mad2_xi_init_locked(void) {
    if (mad2_xi_ready) return 1;
    const char *path=getenv("MAD2_SDL_LIB");
    if (!path) path=MAD2_SDL_DEFAULT_LIB;
    if (!mad2_xi_sdl) mad2_xi_sdl=dlopen(path,RTLD_NOW|RTLD_GLOBAL);
    if (!mad2_xi_sdl) return 0;
    XI_LOAD(xi_init,InitSubSystem); XI_LOAD(xi_get_pads,GetGamepads);
    XI_LOAD(xi_open,OpenGamepad); XI_LOAD(xi_close,CloseGamepad);
    XI_LOAD(xi_connected,GamepadConnected); XI_LOAD(xi_button,GetGamepadButton);
    XI_LOAD(xi_axis,GetGamepadAxis); XI_LOAD(xi_update,UpdateGamepads);
    XI_LOAD(xi_free,free);
    XI_LOAD(xi_is_virtual,IsJoystickVirtual); XI_LOAD(xi_name,GetGamepadName); XI_LOAD(xi_vendor,GetGamepadVendor); XI_LOAD(xi_product,GetGamepadProduct);
    XI_LOAD(xi_type,GetGamepadType); XI_LOAD(xi_rumble,RumbleGamepad); XI_LOAD(xi_get_sticks,GetJoysticks); XI_LOAD(xi_is_gamepad,IsGamepad);
    XI_LOAD(xi_stick_open,OpenJoystick); XI_LOAD(xi_stick_close,CloseJoystick); XI_LOAD(xi_stick_axes,GetNumJoystickAxes); XI_LOAD(xi_stick_buttons,GetNumJoystickButtons);
    XI_LOAD(xi_stick_hats,GetNumJoystickHats); XI_LOAD(xi_stick_name,GetJoystickNameForID); XI_LOAD(xi_set_mapping,SetGamepadMapping); XI_LOAD(xi_mapping_file,AddGamepadMappingsFromFile);
    {   /* Pads must keep working while the game window is unfocused (Steam overlay, alt-tab, focus quirks of
         * the X11 window): SDL otherwise drops joystick events for an unfocused app. */
        __typeof__(&SDL_SetHint) sh=(__typeof__(&SDL_SetHint))dlsym(mad2_xi_sdl,"SDL_SetHint");
        if (sh) { sh("SDL_AUTO_UPDATE_JOYSTICKS","0"); /* only the pad worker thread polls pads; the render thread's event pump must never wait on a wedged USB device */ sh(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1"); sh("SDL_JOYSTICK_HIDAPI_STEAM_HOME_LED","0"); }
    }
    if (!xi_init(SDL_INIT_GAMEPAD)) return 0;
    {   const char *db=getenv("MAD2_GAMEPAD_DB"); if (!db) db="gamecontrollerdb.txt";   /* the community mapping list, if the user puts one there */
        if (!access(db,R_OK)) fprintf(stderr,"mad2-xinput: %d mappings from %s\n",xi_mapping_file(db),db); }
    if (mad2_env_on("MAD2_VIRTUAL_GAMEPAD")) {
        XI_LOAD(xi_attach_virtual,AttachVirtualJoystick);
        SDL_VirtualJoystickDesc d={0}; SDL_INIT_INTERFACE(&d);
        d.type=SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes=6; d.nbuttons=15;
        d.button_mask=(1u<<15)-1; d.axis_mask=(1u<<6)-1;
        d.name="MAD2 diagnostic virtual controller";
        {   unsigned v=0,p=0;                                    /* MAD2_VIRTUAL_GAMEPAD_AS=054c:0ce6 pretends to be that controller, joystick:… one SDL does not know */
            const char *e=getenv("MAD2_VIRTUAL_GAMEPAD_AS"); if (!e) e="";
            if (!strncmp(e,"joystick:",9)) { d.type=SDL_JOYSTICK_TYPE_UNKNOWN; d.nhats=1; d.button_mask=0; d.axis_mask=0; e+=9; }
            if (sscanf(e,"%x:%x",&v,&p)==2) { d.vendor_id=(Uint16)v; d.product_id=(Uint16)p; } }
        SDL_JoystickID id=xi_attach_virtual(&d);
        if (!id) { fprintf(stderr,"mad2-xinput: virtual pad attach failed\n"); return 0; }
        fprintf(stderr,"mad2-xinput: attached diagnostic SDL virtual pad id=%u\n",(unsigned)id);
    }
    mad2_xi_ready=1;
    return 1;
}
#undef XI_LOAD
struct Mad2XiPad { u16 mask; s16 lt, rt, ax[4]; };
struct Mad2XiSnap { int ready, have_any, have_real, nreal, tp; struct Mad2XiPad pl[4]; unsigned joined; u16 mask; s16 lt, rt, ax[4]; float tpdx, tpdy; unsigned tpbtn; };
static struct Mad2XiSnap mad2_xi_snap;
static pthread_mutex_t mad2_xi_snap_mu = PTHREAD_MUTEX_INITIALIZER;
static void mad2_xi_trackpad_worker(void);
static volatile int mad2_xi_want_vpad;
static volatile u32 mad2_xi_motor[4];      /* XInputSetState: low word heavy motor, high word light motor */
static void mad2_xi_start_worker(void);
/* Touchpad of the physical pad (Steam Deck / Steam Controller / DualShock / DualSense) as pointer motion. Returns 1 when the
 * active pad has a touchpad; *dx,*dy are finger movement since the last call in window pixels, *btn bit0 is the pad click.
 * With two pads (Deck, Steam Controller) the right one is used. MAD2_PAD_MOUSE_SCALE = pixels for a full-width swipe. */
static int mad2_xi_trackpad(float *dx, float *dy, unsigned *btn) {
    mad2_xi_start_worker();
    pthread_mutex_lock(&mad2_xi_snap_mu);
    int has = mad2_xi_snap.tp; *dx = mad2_xi_snap.tpdx; *dy = mad2_xi_snap.tpdy; *btn = mad2_xi_snap.tpbtn;
    mad2_xi_snap.tpdx = mad2_xi_snap.tpdy = 0;
    pthread_mutex_unlock(&mad2_xi_snap_mu);
    return has;
}
/* worker side: the old trackpad body, run on the SDL thread (reads the pad, accumulates finger motion for the game thread) */
static void mad2_xi_trackpad_worker(void) {
    typedef int (*NumTp)(SDL_Gamepad *);
    typedef bool (*Finger)(SDL_Gamepad *, int, int, bool *, float *, float *, float *);
    static NumTp num_tp; static Finger finger; static int tried;
    static int last_down; static float lx, ly; static int logged;
    float dx = 0, dy = 0; unsigned btn = 0;
    if (!mad2_xi_ready || !mad2_xi_sdl) return;
    if (!tried) { tried = 1; num_tp = (NumTp)dlsym(mad2_xi_sdl, "SDL_GetNumGamepadTouchpads"); finger = (Finger)dlsym(mad2_xi_sdl, "SDL_GetGamepadTouchpadFinger"); }
    SDL_Gamepad *pad = NULL;
    for (unsigned k = 0; k < 4; k++) if (mad2_xi_slot[k].pad && !xi_is_virtual(mad2_xi_slot[k].id)) { pad = mad2_xi_slot[k].pad; break; }
    int n = (pad && num_tp && finger) ? num_tp(pad) : 0;
    if (pad && !logged) { logged = 1; fprintf(stderr, "mad2-xinput: pad has %d touchpad(s)%s\n", n, n > 0 ? " -> mapped to mouse movement" : ""); }
    if (n <= 0) { last_down = 0; pthread_mutex_lock(&mad2_xi_snap_mu); mad2_xi_snap.tp = 0; pthread_mutex_unlock(&mad2_xi_snap_mu); return; }
    static float scale; if (scale <= 0) { const char *e = getenv("MAD2_PAD_MOUSE_SCALE"); scale = e && atof(e) > 0 ? (float)atof(e) : 1400.0f; }
    bool down = false; float x = 0, y = 0, pr = 0;
    finger(pad, n >= 2 ? 1 : 0, 0, &down, &x, &y, &pr);
    if (down && last_down) { dx = (x - lx) * scale; dy = (y - ly) * scale; }
    last_down = down; lx = x; ly = y;
    if (xi_button(pad, SDL_GAMEPAD_BUTTON_TOUCHPAD)) btn |= 1u;
    pthread_mutex_lock(&mad2_xi_snap_mu);
    mad2_xi_snap.tp = 1; mad2_xi_snap.tpdx += dx; mad2_xi_snap.tpdy += dy; mad2_xi_snap.tpbtn = btn;
    pthread_mutex_unlock(&mad2_xi_snap_mu);
}
static int mad2_xi_vpad_done;
static void mad2_xi_attach_virtual_locked(void) {
    if (mad2_xi_vpad_done || !mad2_xi_sdl) return;
    typedef SDL_JoystickID (*Mad2AttachVirtual)(const SDL_VirtualJoystickDesc*);
    Mad2AttachVirtual fn=(Mad2AttachVirtual)dlsym(mad2_xi_sdl,"SDL_AttachVirtualJoystick");
    if (!fn) return;
    SDL_VirtualJoystickDesc d={0}; SDL_INIT_INTERFACE(&d);
    d.type=SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes=6; d.nbuttons=15;
    d.button_mask=(1u<<15)-1; d.axis_mask=(1u<<6)-1;
    d.name="MAD2 virtual controller";
    SDL_JoystickID id=fn(&d);
    if (id) {
        mad2_xi_vpad_done=1;
        fprintf(stderr,"mad2-xinput: attached delayed virtual pad id=%u\n",(unsigned)id);
    }
}
void mad2_xi_attach_virtual(void) { mad2_xi_want_vpad = 1; mad2_xi_start_worker(); }

static void mad2_xi_refresh_locked(void) {
    /* The engine polls every slot several times a frame; SDL's pad update + enumeration costs a poll(2) each time.
     * Pad state only needs ~2ms freshness (MAD2_SDL_PUMP_US=0 disables the throttle). */
    {   static long long last_ns; static long gap_ns = -1;
        if (gap_ns < 0) { const char *e = getenv("MAD2_SDL_PUMP_US"); gap_ns = (e ? atol(e) : 2000) * 1000L; }
        struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
        long long now = t.tv_sec * 1000000000LL + t.tv_nsec;
        if (last_ns && now - last_ns < gap_ns) return;
        last_ns = now; }
    xi_update();
    for (unsigned i=0;i<4;i++) {
        Mad2XInputSlot *s=&mad2_xi_slot[i];
        if (s->pad && !xi_connected(s->pad)) {
            fprintf(stderr,"mad2-xinput: pad removed (slot %u)\n",i);
            xi_close(s->pad); memset(s,0,sizeof(*s));
        }
    }
    int count=0; SDL_JoystickID *ids=xi_get_sticks(&count);
    for (int j=0;ids && j<count;j++) {   /* a controller SDL has no layout for: give it the usual one of plain USB pads */
        static SDL_JoystickID seen[32]; static int nseen; int k=0;
        if (xi_is_gamepad(ids[j])) continue;
        while (k<nseen && seen[k]!=ids[j]) k++;
        if (k<nseen || nseen==32) continue;
        seen[nseen++]=ids[j];
        SDL_Joystick *js=xi_stick_open(ids[j]); if (!js) continue;
        int na=xi_stick_axes(js), nb=xi_stick_buttons(js), nh=xi_stick_hats(js); xi_stick_close(js);
        if (na<2 || nb<8) continue;                              /* pedals, throttles, motion sensors */
        char m[400]; snprintf(m,sizeof m,"*,Generic pad,a:b2,b:b1,x:b3,y:b0,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,leftx:a0,lefty:a1,%s%s%s",
            nb>=10?"back:b8,start:b9,":"start:b7,", nb>=12?"leftstick:b10,rightstick:b11,":"", na>=4?"rightx:a2,righty:a3,":"");
        if (nh>0) strncat(m,"dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,",sizeof m-strlen(m)-1);
        fprintf(stderr,"mad2-xinput: '%s' has no known layout (%d axes, %d buttons): %s\n",xi_stick_name(ids[j])?xi_stick_name(ids[j]):"?",na,nb,xi_set_mapping(ids[j],m)?"using the standard one (gamecontrollerdb.txt can correct it)":"no luck");
    }
    xi_free(ids);
    ids=xi_get_pads(&count);
    for (int j=0;ids && j<count;j++) {
        unsigned i=0;
        for (;i<4;i++) if (mad2_xi_slot[i].id==ids[j]) break;
        if (i<4) continue;
        for (i=0;i<4;i++) if (!mad2_xi_slot[i].pad) break;
        if (i==4) break;
        SDL_Gamepad *pad=xi_open(ids[j]);
        if (pad) {
            mad2_xi_slot[i].id=ids[j]; mad2_xi_slot[i].pad=pad;
            fprintf(stderr,"mad2-xinput: pad attached slot %u: '%s' %04x:%04x%s\n",i,xi_name(pad)?xi_name(pad):"?",
                    (unsigned)xi_vendor(pad),(unsigned)xi_product(pad),xi_is_virtual(ids[j])?" (virtual)":"");
        }
    }
    xi_free(ids);
}
/* All SDL pad work (init, update, open, button reads) runs on this one thread. The game thread only copies a snapshot, so a USB device
 * that never answers (a Steam Controller puck/dongle with no controller attached blocks inside SDL's HIDAPI driver) can no longer freeze the game. */
static void *mad2_xi_worker(void *arg) {
    (void)arg;
    static const struct { SDL_GamepadButton b; u16 mask; } buttons[]={
      {SDL_GAMEPAD_BUTTON_DPAD_UP,0x0001},{SDL_GAMEPAD_BUTTON_DPAD_DOWN,0x0002},
      {SDL_GAMEPAD_BUTTON_DPAD_LEFT,0x0004},{SDL_GAMEPAD_BUTTON_DPAD_RIGHT,0x0008},
      {SDL_GAMEPAD_BUTTON_START,0x0010},{SDL_GAMEPAD_BUTTON_BACK,0x0020},
      {SDL_GAMEPAD_BUTTON_LEFT_STICK,0x0040},{SDL_GAMEPAD_BUTTON_RIGHT_STICK,0x0080},
      {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,0x0100},{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,0x0200},
      {SDL_GAMEPAD_BUTTON_SOUTH,0x1000},{SDL_GAMEPAD_BUTTON_EAST,0x2000},
      {SDL_GAMEPAD_BUTTON_WEST,0x4000},{SDL_GAMEPAD_BUTTON_NORTH,0x8000},
      {SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,0x1000},{SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,0x4000},
      {SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,0x2000},{SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2,0x8000}
    };
    for (;;) {
        if (!mad2_xi_ready) { if (!mad2_xi_init_locked()) { sleep(1); continue; } }
        if (mad2_xi_want_vpad) mad2_xi_attach_virtual_locked();
        mad2_xi_refresh_locked();
        struct Mad2XiSnap n; memset(&n, 0, sizeof n); n.ready = 1;
        /* Players in the order in which the pads were first used: it does not matter which of several devices is "first", and a second pad
         * becomes player 2 with its first button. */
        struct Mad2XiPad cur[4]; int first = -1, nplayer = 0; static int last = -1;
        memset(cur, 0, sizeof cur);
        for (int k = 0; k < 4; k++) if (mad2_xi_slot[k].pad && mad2_xi_slot[k].player > nplayer) nplayer = mad2_xi_slot[k].player;
        for (int k = 0; k < 4; k++) {
            Mad2XInputSlot *s = &mad2_xi_slot[k]; struct Mad2XiPad *q = &cur[k]; int used;
            if (!s->pad) continue;
            n.have_any = 1; if (!xi_is_virtual(s->id)) { n.have_real = 1; n.nreal++; }
            for (unsigned i = 0; i < sizeof buttons / sizeof buttons[0]; i++) if (xi_button(s->pad, buttons[i].b)) q->mask |= buttons[i].mask;
            q->lt = xi_axis(s->pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER); q->rt = xi_axis(s->pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
            q->ax[0] = xi_axis(s->pad, SDL_GAMEPAD_AXIS_LEFTX); q->ax[1] = xi_axis(s->pad, SDL_GAMEPAD_AXIS_LEFTY);
            q->ax[2] = xi_axis(s->pad, SDL_GAMEPAD_AXIS_RIGHTX); q->ax[3] = xi_axis(s->pad, SDL_GAMEPAD_AXIS_RIGHTY);
            used = q->mask != 0; for (int i = 0; i < 4; i++) if (abs(q->ax[i]) > 20000) used = 1;
            if (used) { last = k; mad2_kb_used = 0; if (!s->player && nplayer < 4) { int f = 1; for (int j = 0; j < 4; j++) if (mad2_xi_slot[j].pad && mad2_xi_slot[j].player == f) { f++; j = -1; }
                s->player = f; if (f > nplayer) nplayer = f; fprintf(stderr, "mad2-xinput: slot %d is player %d\n", k, f); } }
            if (s->player) { n.pl[s->player - 1] = *q; n.joined |= 1u << (s->player - 1); }
            if (first < 0 || (xi_is_virtual(mad2_xi_slot[first].id) && !xi_is_virtual(s->id))) first = k;
        }
        if (last >= 0 && !mad2_xi_slot[last].pad) last = -1;
        if (first >= 0 && !(n.joined & 1)) n.pl[0] = cur[first];
        {   static int was; int used = last >= 0 && cur[last].mask; struct Mad2XiPad *q = &n.pl[0]; if (mad2_touch_pad(&q->mask, q->ax, used)) { n.have_any = 1; if (first < 0 || !was) mad2_pad_family = ICON_XBOX; was = 1; } else was = 0; }
        n.mask = n.pl[0].mask; n.lt = n.pl[0].lt; n.rt = n.pl[0].rt; memcpy(n.ax, n.pl[0].ax, sizeof n.ax);
        {   int k = last >= 0 ? last : first;                    /* button pictures follow the pad in use */
            if (k >= 0) switch (xi_type(mad2_xi_slot[k].pad)) {
                case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: mad2_pad_family = ICON_PS; break;
                case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
                case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: mad2_pad_family = ICON_NINTENDO; break;
                default: mad2_pad_family = ICON_XBOX; } }
        for (int k = 0; k < 4; k++) if (mad2_xi_slot[k].pad) {   /* rumble: only told to SDL when it changes, renewed every second */
            static u32 sent[4]; static unsigned age[4]; int pl = mad2_xi_slot[k].player ? mad2_xi_slot[k].player - 1 : 0; u32 want = mad2_xi_motor[pl];
            if (want != sent[k] || (want && ++age[k] > 400)) { sent[k] = want; age[k] = 0; xi_rumble(mad2_xi_slot[k].pad, (u16)want, (u16)(want >> 16), want ? 1500 : 0); }
        }
        pthread_mutex_lock(&mad2_xi_snap_mu);
        n.tp = mad2_xi_snap.tp; n.tpdx = mad2_xi_snap.tpdx; n.tpdy = mad2_xi_snap.tpdy; n.tpbtn = mad2_xi_snap.tpbtn;
        mad2_xi_snap = n;
        pthread_mutex_unlock(&mad2_xi_snap_mu);
        mad2_xi_trackpad_worker();
        usleep(2000);
    }
    return NULL;
}
static pthread_once_t mad2_xi_once = PTHREAD_ONCE_INIT;
static void mad2_xi_once_fn(void) { pthread_t t; if (pthread_create(&t, NULL, mad2_xi_worker, NULL) == 0) pthread_detach(t); }
static void mad2_xi_start_worker(void) { pthread_once(&mad2_xi_once, mad2_xi_once_fn); }
static s16 mad2_xi_invert_y(s16 v) {
    return v == (s16)-32768 ? (s16)32767 : (s16)-v;
}
static void mad2_xi_put16(u8 *p,u16 v) { p[0]=(u8)v; p[1]=(u8)(v>>8); }
static void mad2_xi_put32(u8 *p,u32 v) { p[0]=(u8)v; p[1]=(u8)(v>>8); p[2]=(u8)(v>>16); p[3]=(u8)(v>>24); }
static u16 mad2_xi_ld16(const u8 *p) { return (u16)(p[0] | ((u16)p[1] << 8)); }
static s16 mad2_xi_lds16(const u8 *p) { return (s16)mad2_xi_ld16(p); }

/* ---- generic layered input overrides (exposed to Lua as input.*_override) ----
 * Modelled on mad2xinput's Mad2XInputOverride: every layer is applied in order
 * to the game-facing XInput state; the raw state is kept available separately
 * for input displays and hotkey detection. */
#ifndef MAD2_XI_MAX_OVERRIDE_LAYERS
#define MAD2_XI_MAX_OVERRIDE_LAYERS 64
#endif
#define MAD2_XI_BLOCK_LEFT_UP 0x0001
#define MAD2_XI_BLOCK_LEFT_DOWN 0x0002
#define MAD2_XI_BLOCK_LEFT_LEFT 0x0004
#define MAD2_XI_BLOCK_LEFT_RIGHT 0x0008
#define MAD2_XI_BLOCK_RIGHT_UP 0x0010
#define MAD2_XI_BLOCK_RIGHT_DOWN 0x0020
#define MAD2_XI_BLOCK_RIGHT_LEFT 0x0040
#define MAD2_XI_BLOCK_RIGHT_RIGHT 0x0080

typedef struct {
    u32 handle;
    int player;                 /* 0..3, -1 = all controllers, -2 = keep on update */
    u16 force_hold_buttons;
    u16 force_block_buttons;
    int swap_ab, swap_xy, swap_sticks;
    int invert_lx, invert_ly, invert_rx, invert_ry;
    int enable_scale_l, enable_scale_r;
    float scale_l, scale_r;
    int bias_lx, bias_ly, bias_rx, bias_ry;
    u16 block_stick_directions;
    int enable_force_lx, enable_force_ly, enable_force_rx, enable_force_ry;
    s16 force_lx, force_ly, force_rx, force_ry;
    u8 map[16];                 /* button bit i counts as bit map[i] - 1; 0 = as it is */
    u16 invert_buttons;         /* these are down while they are up */
    int lag_ms;                 /* everything comes so much later, 2000 at most */
    u8 remap[26], has_remap;    /* control i (mad2_xi_ctl) counts as remap[i] - 1; 0 = as it is, 255 = as nothing. Done before everything else */
    int snap;                   /* sticks: eight directions, all the way or not at all */
    int pads_only;              /* not for the keyboard and the mouse */
} Mad2XiOverrideLayer;
#define MAD2_XI_CTL 26
static const char *const mad2_xi_ctl[MAD2_XI_CTL] = { "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT", "START", "BACK", "L3", "R3", "LB", "RB", "", "", "A", "B", "X", "Y",
    "LEFT_UP", "LEFT_DOWN", "LEFT_LEFT", "LEFT_RIGHT", "RIGHT_UP", "RIGHT_DOWN", "RIGHT_LEFT", "RIGHT_RIGHT", "LT", "RT" };
static Mad2XiOverrideLayer mad2_xi_layers[MAD2_XI_MAX_OVERRIDE_LAYERS];
static int mad2_xi_layer_count;
static u32 mad2_xi_next_layer_handle = 1;
static pthread_mutex_t mad2_xi_layers_mu = PTHREAD_MUTEX_INITIALIZER;

static s16 mad2_xi_clamp16(int v) {
    if (v < -32768) return (s16)-32768;
    if (v > 32767) return (s16)32767;
    return (s16)v;
}
static s16 mad2_xi_inv16(s16 v) { return v == (s16)-32768 ? (s16)32767 : (s16)-v; }

static void mad2_xi_lag(u32 index, int lag, u8 *gp) {
    static struct { u32 t; u8 gp[12]; } h[5][2048]; static unsigned n[5];          /* the fifth: the keyboard */ struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); u32 now = (u32)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000); if (index > 4) index = 0;
    unsigned k = n[index]; if (!k || h[index][(k - 1) & 2047].t != now) { h[index][k & 2047].t = now; memcpy(h[index][k & 2047].gp, gp, 12); n[index] = ++k; }
    unsigned i = k - 1; while (i > 0 && k - i < 2048 && now - h[index][i & 2047].t < (u32)lag) i--;
    if (now - h[index][i & 2047].t >= (u32)lag) memcpy(gp, h[index][i & 2047].gp, 12); else memset(gp, 0, 12);
}
static void mad2_xi_remap(const u8 *m, u8 *gp) {
    float v[MAD2_XI_CTL], o[MAD2_XI_CTL] = { 0 }; const u16 b = mad2_xi_ld16(gp); u16 q = 0; int i;
    for (i = 0; i < 16; i++) v[i] = b >> i & 1;
    for (i = 0; i < 4; i++) { float x = mad2_xi_lds16(gp + (i & 1 ? 4 : 6) + (i & 2 ? 4 : 0)) / 32767.f; int k = 16 + (i & 2) * 2 + (i & 1) * 2; int up = !(i & 1); v[k + (up ? 0 : 1)] = x > 0 ? x : 0; v[k + (up ? 1 : 0)] = x < 0 ? -x : 0; }
    v[24] = gp[2] / 255.f; v[25] = gp[3] / 255.f;
    for (i = 0; i < MAD2_XI_CTL; i++) { int to = m[i] == 255 ? -1 : m[i] ? m[i] - 1 : i; if (to >= 0 && to < MAD2_XI_CTL && v[i] > o[to]) o[to] = v[i]; }
    for (i = 0; i < 16; i++) if (o[i] > .5f) q |= (u16)(1u << i);
    mad2_xi_put16(gp, q); gp[2] = (u8)(o[24] > 1 ? 255 : o[24] * 255); gp[3] = (u8)(o[25] > 1 ? 255 : o[25] * 255);
    for (i = 0; i < 2; i++) { const float *s = o + 16 + 4 * i; mad2_xi_put16(gp + 6 + 4 * i, (u16)mad2_xi_clamp16((int)((s[0] - s[1]) * 32767))); mad2_xi_put16(gp + 4 + 4 * i, (u16)mad2_xi_clamp16((int)((s[3] - s[2]) * 32767))); }
}
static void mad2_xi_eight(s16 *x, s16 *y) {
    float fx = *x, fy = *y; if (fx * fx + fy * fy < 9000.f * 9000.f) { *x = *y = 0; return; }
    float ax = fabsf(fx), ay = fabsf(fy); int X = ax > .4142f * ay, Y = ay > .4142f * ax; float l = X && Y ? 23170.f : 32767.f;
    *x = (s16)(X ? fx > 0 ? l : -l : 0); *y = (s16)(Y ? fy > 0 ? l : -l : 0);
}
static void mad2_xi_apply_layer_gp(const Mad2XiOverrideLayer *ov, u32 index, u8 *gp) {
    if (ov->has_remap) mad2_xi_remap(ov->remap, gp);
    if (ov->lag_ms > 0) mad2_xi_lag(index, ov->lag_ms > 2000 ? 2000 : ov->lag_ms, gp);
    u16 b = mad2_xi_ld16(gp);
    { u16 q = 0; for (int i = 0; i < 16; i++) if (b >> i & 1) q |= (u16)(1u << (ov->map[i] ? (ov->map[i] - 1) & 15 : i)); b = (u16)(q ^ ov->invert_buttons); }
    s16 lx = mad2_xi_lds16(gp + 4), ly = mad2_xi_lds16(gp + 6);
    s16 rx = mad2_xi_lds16(gp + 8), ry = mad2_xi_lds16(gp + 10);
    b = (u16)((b | ov->force_hold_buttons) & (u16)~ov->force_block_buttons);
    if (ov->swap_ab) {
        u16 a = (u16)(b & 0x1000u), bb = (u16)(b & 0x2000u);
        b = (u16)((b & (u16)~0x3000u) | (a ? 0x2000u : 0u) | (bb ? 0x1000u : 0u));
    }
    if (ov->swap_xy) {
        u16 x = (u16)(b & 0x4000u), y = (u16)(b & 0x8000u);
        b = (u16)((b & (u16)~0xC000u) | (x ? 0x8000u : 0u) | (y ? 0x4000u : 0u));
    }
    if (ov->swap_sticks) { s16 t = lx; lx = rx; rx = t; t = ly; ly = ry; ry = t; }
    if (ov->invert_lx) lx = mad2_xi_inv16(lx);
    if (ov->invert_ly) ly = mad2_xi_inv16(ly);
    if (ov->invert_rx) rx = mad2_xi_inv16(rx);
    if (ov->invert_ry) ry = mad2_xi_inv16(ry);
    if (ov->enable_scale_l) { lx = (s16)(lx * ov->scale_l); ly = (s16)(ly * ov->scale_l); }
    if (ov->enable_scale_r) { rx = (s16)(rx * ov->scale_r); ry = (s16)(ry * ov->scale_r); }
    if (ov->bias_lx || ov->bias_ly || ov->bias_rx || ov->bias_ry) {
        lx = mad2_xi_clamp16((int)lx + ov->bias_lx);
        ly = mad2_xi_clamp16((int)ly + ov->bias_ly);
        rx = mad2_xi_clamp16((int)rx + ov->bias_rx);
        ry = mad2_xi_clamp16((int)ry + ov->bias_ry);
    }
    if (ov->snap) { mad2_xi_eight(&lx, &ly); mad2_xi_eight(&rx, &ry); }
    u16 blk = ov->block_stick_directions;
    if (blk) {
        if ((blk & MAD2_XI_BLOCK_LEFT_UP) && ly > 0) ly = 0;
        if ((blk & MAD2_XI_BLOCK_LEFT_DOWN) && ly < 0) ly = 0;
        if ((blk & MAD2_XI_BLOCK_LEFT_LEFT) && lx < 0) lx = 0;
        if ((blk & MAD2_XI_BLOCK_LEFT_RIGHT) && lx > 0) lx = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_UP) && ry > 0) ry = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_DOWN) && ry < 0) ry = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_LEFT) && rx < 0) rx = 0;
        if ((blk & MAD2_XI_BLOCK_RIGHT_RIGHT) && rx > 0) rx = 0;
    }
    if (ov->enable_force_lx) lx = ov->force_lx;
    if (ov->enable_force_ly) ly = ov->force_ly;
    if (ov->enable_force_rx) rx = ov->force_rx;
    if (ov->enable_force_ry) ry = ov->force_ry;
    mad2_xi_put16(gp, b);
    mad2_xi_put16(gp + 4, (u16)lx);
    mad2_xi_put16(gp + 6, (u16)ly);
    mad2_xi_put16(gp + 8, (u16)rx);
    mad2_xi_put16(gp + 10, (u16)ry);
}
static void mad2_xi_apply_overrides(u32 index, u8 *gp) {
    pthread_mutex_lock(&mad2_xi_layers_mu);
    for (int i = 0; i < mad2_xi_layer_count; i++) {
        const Mad2XiOverrideLayer *ov = &mad2_xi_layers[i];
        if (ov->player >= 0 && ov->player != (int)index) continue;
        mad2_xi_apply_layer_gp(ov, index, gp);
    }
    pthread_mutex_unlock(&mad2_xi_layers_mu);
}
/* The same layers for the game's own keys and the mouse, while they are what is played with (called from DirectInput's GetDeviceState with what is held; player 1's layers). The keys are read as a controller
 * (movement = left stick, arrow keys = right stick and D-pad), changed like one, and pressed again. A stick pushed half the way is a key pressed half of the time. */
static u16 mad2_kb_mouse;                                  /* the mouse buttons, as pad buttons: they come in with the keys */
static int mad2_kb_layers(void) { int n = 0; if (!mad2_xi_layer_count || !mad2_kb_used) return 0; for (int i = 0; i < mad2_xi_layer_count; i++) n += mad2_xi_layers[i].player <= 0 && !mad2_xi_layers[i].pads_only; return n; }
static void mad2_kb_override(u8 *d, unsigned cb) {
    static const struct { u8 k; u16 b; } T[] = { { 0x39, 0x1000 }, { 0x21, 0x2000 }, { 0x10, 0x4000 }, { 0x12, 0x8000 }, { 0x01, 0x10 },      /* these five are pressed; the rest means the same */
        { 0x2e, 0x1000 }, { 0x31, 0x1000 }, { 0x52, 0x1000 }, { 0x4f, 0x1000 }, { 0x1c, 0x1000 }, { 0x23, 0x2000 }, { 0x9c, 0x2000 }, { 0x51, 0x2000 }, { 0x0e, 0x2000 },
        { 0x2a, 0x4000 }, { 0x16, 0x4000 }, { 0x36, 0x4000 }, { 0x47, 0x4000 }, { 0x4e, 0x4000 }, { 0x18, 0x8000 }, { 0x49, 0x8000 }, { 0xc8, 1 }, { 0xd0, 2 }, { 0xcb, 4 }, { 0xcd, 8 } };
    static const u8 mv[4][4] = { { 0x11, 0x17, 0x48, 0xc8 }, { 0x1f, 0x25, 0x4c, 0xd0 }, { 0x1e, 0x24, 0x4b, 0xcb }, { 0x20, 0x26, 0x4d, 0xcd } };      /* up, down, left, right: three sets, then the camera */
    u8 gp[12] = { 0 }; int h[8] = { 0 }; u16 b = mad2_kb_mouse; if (cb < 256 || !mad2_kb_layers()) return;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (d[T[i].k]) b |= T[i].b;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) if (d[mv[i][k]]) h[i + (k == 3 ? 4 : 0)] = 1;
    mad2_xi_put16(gp, b); for (int i = 0; i < 2; i++) { const int *s = h + 4 * i; mad2_xi_put16(gp + 6 + 4 * i, (u16)(s16)((s[0] - s[1]) * 32767)); mad2_xi_put16(gp + 4 + 4 * i, (u16)(s16)((s[3] - s[2]) * 32767)); }
    pthread_mutex_lock(&mad2_xi_layers_mu);
    for (int i = 0; i < mad2_xi_layer_count; i++) if (mad2_xi_layers[i].player <= 0 && !mad2_xi_layers[i].pads_only) mad2_xi_apply_layer_gp(&mad2_xi_layers[i], 4, gp);
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) d[T[i].k] = 0;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d[mv[i][k]] = 0;
    b = mad2_xi_ld16(gp); for (int i = 0; i < 5; i++) if (b & T[i].b) d[T[i].k] = 0x80;
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); const float now = (ts.tv_nsec / 1000000) % 125 / 125.f;
    for (int i = 0; i < 4; i++) { float x = mad2_xi_lds16(gp + (i & 1 ? 4 : 6) + (i & 2 ? 4 : 0)) / 32767.f, a = fabsf(x); if (a < .06f || (a < .94f && now >= a)) continue;
        d[mv[(i & 1 ? 2 : 0) + ((i & 1) == (x > 0))][i & 2 ? 3 : 0]] = 0x80; }
}
static void mad2_kb_override_mouse(int *dx, int *dy, u8 *btn, unsigned nb) {
    static const u16 M[4] = { 0x4000, 0x8000, 0x2000, 0x1000 }; static float cx, cy; u16 m = 0; for (unsigned i = 0; i < 4 && i < nb; i++) if (btn[i]) m |= M[i];
    if (!mad2_kb_layers()) { mad2_kb_mouse = 0; return; }
    mad2_kb_mouse = m; memset(btn, 0, nb);          /* they go through the keys */
    float x = (float)*dx, y = (float)*dy; pthread_mutex_lock(&mad2_xi_layers_mu);
    for (int i = 0; i < mad2_xi_layer_count; i++) { const Mad2XiOverrideLayer *o = &mad2_xi_layers[i]; const u16 k = o->block_stick_directions; if (o->player > 0 || o->pads_only) continue;
        if (o->invert_rx) x = -x; if (o->invert_ry) y = -y; if (o->enable_scale_r) { x *= o->scale_r; y *= o->scale_r; } x += o->bias_rx / 4000.f; y -= o->bias_ry / 4000.f;
        if ((k & MAD2_XI_BLOCK_RIGHT_LEFT && x < 0) || (k & MAD2_XI_BLOCK_RIGHT_RIGHT && x > 0) || o->enable_force_rx) x = 0; if ((k & MAD2_XI_BLOCK_RIGHT_UP && y < 0) || (k & MAD2_XI_BLOCK_RIGHT_DOWN && y > 0) || o->enable_force_ry) y = 0; }
    pthread_mutex_unlock(&mad2_xi_layers_mu); cx += x; cy += y; *dx = (int)cx; *dy = (int)cy; cx -= *dx; cy -= *dy;
}
static u32 mad2_xi_add_override(int player, const Mad2XiOverrideLayer *cfg) {
    if (!cfg || player < -1 || player > 3) return 0;
    pthread_mutex_lock(&mad2_xi_layers_mu);
    if (mad2_xi_layer_count >= MAD2_XI_MAX_OVERRIDE_LAYERS) {
        pthread_mutex_unlock(&mad2_xi_layers_mu);
        return 0;
    }
    u32 handle = mad2_xi_next_layer_handle++;
    if (!handle) handle = mad2_xi_next_layer_handle++;
    Mad2XiOverrideLayer *dst = &mad2_xi_layers[mad2_xi_layer_count++];
    *dst = *cfg;
    dst->handle = handle;
    dst->player = player;
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    return handle;
}
static int mad2_xi_find_layer_locked(u32 handle) {
    for (int i = 0; i < mad2_xi_layer_count; i++)
        if (mad2_xi_layers[i].handle == handle) return i;
    return -1;
}
static int mad2_xi_update_override(u32 handle, const Mad2XiOverrideLayer *cfg) {
    if (!cfg) return 0;
    pthread_mutex_lock(&mad2_xi_layers_mu);
    int i = mad2_xi_find_layer_locked(handle);
    if (i < 0) { pthread_mutex_unlock(&mad2_xi_layers_mu); return 0; }
    int player = cfg->player;
    if (player == -2) player = mad2_xi_layers[i].player;
    if (player < -1 || player > 3) player = mad2_xi_layers[i].player;
    Mad2XiOverrideLayer tmp = *cfg;
    tmp.handle = handle;
    tmp.player = player;
    mad2_xi_layers[i] = tmp;
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    return 1;
}
static int mad2_xi_remove_override(u32 handle) {
    pthread_mutex_lock(&mad2_xi_layers_mu);
    int i = mad2_xi_find_layer_locked(handle);
    if (i < 0) { pthread_mutex_unlock(&mad2_xi_layers_mu); return 0; }
    for (int j = i; j + 1 < mad2_xi_layer_count; j++) mad2_xi_layers[j] = mad2_xi_layers[j + 1];
    mad2_xi_layer_count--;
    pthread_mutex_unlock(&mad2_xi_layers_mu);
    return 1;
}

/* ERROR_DEVICE_NOT_CONNECTED=1167, ERROR_BAD_ARGUMENTS=160. */
int mad2_tp_index, mad2_tp_pads, mad2_tp_keys;      /* two players (native_twoplayers.h): 1 = every player has a device of their own; pads 0: by itself, 1: keyboard and controllers, 2: controllers only */
static u32 mad2_xi_get_state_ex(u32 index,u32 output,int apply_overrides) {
    {
        static unsigned polls;
        if (polls++ < 3 || !(polls % 300))
            fprintf(stderr,"mad2-xinput: GetState idx=%u polls=%u\n",index,polls);
    }
    if (index>=4) return 1167u;
    if (!output) return 160u;
    mad2_xi_start_worker();
    struct Mad2XiSnap sn; pthread_mutex_lock(&mad2_xi_snap_mu); sn = mad2_xi_snap; pthread_mutex_unlock(&mad2_xi_snap_mu);
    mad2_xi_pad_count = sn.nreal;
    if (index && (sn.joined >> index & 1)) { sn.mask = sn.pl[index].mask; sn.lt = sn.pl[index].lt; sn.rt = sn.pl[index].rt; memcpy(sn.ax, sn.pl[index].ax, sizeof sn.ax); }
    int two = mad2_tp_index && apply_overrides, second = (two || mad2_m1_pads) && apply_overrides ? (int)index : 0; extern int mad2_tp_count(void);
    if (two) { int kb = mad2_tp_pads == 1 || (!mad2_tp_pads && sn.nreal < mad2_tp_count()); mad2_tp_keys = kb;      /* the keyboard is the first player's, the controllers are the others' */
        const struct Mad2XiPad *q = index == 0 && kb ? 0 : &sn.pl[index - kb]; static const struct Mad2XiPad none; if (!q) q = &none; sn.mask = q->mask; sn.lt = q->lt; sn.rt = q->rt; memcpy(sn.ax, q->ax, sizeof sn.ax); }
    /* Before the placeholder pad is due (frame ~150) report "not connected" like before; after that the game always has a connected pad, even if the SDL
     * worker is stuck in a wedged USB device and never produced one (neutral state + keyboard mapping). */
    if (!sn.ready && !mad2_xi_want_vpad) return 1167u;
    Mad2XInputSlot *s=&mad2_xi_slot[index];
    /* The engine polls slots 0, 1 and 3. SDL exposes a physical pad in
     * registration order; with no pad, the keyboard/force mapping still needs
     * a connected virtual slot or the game shows "Controller disconnected".
     * Alias empty slots to the virtual slot and keep the synthetic state. */
    if (!sn.have_any && !mad2_xi_want_vpad && !mad2_env_on("MAD2_KEYBOARD_PAD") && !getenv("MAD2_PAD_FORCE")) return 1167u;
    u8 state[16]={0}; u16 mask=sn.mask;
    mad2_xi_put16(state+4,mask);
    state[6]=(u8)((sn.lt>0 ? (unsigned)sn.lt : 0u)*255u/32767u);
    state[7]=(u8)((sn.rt>0 ? (unsigned)sn.rt : 0u)*255u/32767u);
    mad2_xi_put16(state+8,(u16)sn.ax[0]);
    if (index == 0 && g_touch.nudge > 0) { g_touch.nudge--; mad2_xi_put16(state + 8, 32000); }      /* the game writes "Press Esc" until it has seen a controller move */
    mad2_xi_put16(state+10,(u16)mad2_xi_invert_y(sn.ax[1]));
    mad2_xi_put16(state+12,(u16)sn.ax[2]);
    mad2_xi_put16(state+14,(u16)mad2_xi_invert_y(sn.ax[3]));
    /* Keyboard -> pad, so the demo is testable without a controller. Active only
     * with MAD2_KEYBOARD_PAD; a real gamepad still works alongside it. */
    if (sn.have_real) {   /* physical pad only (before the keyboard mapping merges in) */
        static u16 lmask; static u8 llt, lrt; static s16 lax[4]; static unsigned nlog;
        u16 m_=(u16)(state[4]|(state[5]<<8));
        s16 ax_[4]={(s16)(state[8]|(state[9]<<8)),(s16)(state[10]|(state[11]<<8)),(s16)(state[12]|(state[13]<<8)),(s16)(state[14]|(state[15]<<8))};
        int big=0; for (int k=0;k<4;k++) if (abs(ax_[k]-lax[k])>6000) big=1;   /* ignore idle jitter */
        if ((m_!=lmask || (state[6]>>4)!=(llt>>4) || (state[7]>>4)!=(lrt>>4) || big) && nlog++<3000) {
            fprintf(stderr,"mad2-xinput: PHYSICAL pad buttons=%04x LT=%u RT=%u L=(%d,%d) R=(%d,%d)\n",(unsigned)m_,state[6],state[7],ax_[0],ax_[1],ax_[2],ax_[3]);
            lmask=m_; llt=state[6]; lrt=state[7]; memcpy(lax,ax_,sizeof lax);
        }
    }
    if (mad2_env_on("MAD2_KEYBOARD_PAD") && (!two || index == 0)) {
        /* Read the runtime's single authoritative snapshot (X11 when
         * MAD2_X11_KEYS is set, SDL otherwise) so the pad sees the same keys
         * as PeekMessage and DirectInput. */
        mad2_refresh_key_snapshot();
        u16 km = 0; s16 lx = 0, ly = 0;
        if (mad2_key_snapshot_down(SDL_SCANCODE_SPACE)) km |= 0x1000;   /* A */
        /* Esc pauses (Start) like a PC game; Backspace is Back. MAD2_ESC_BACK=1
         * restores the old Esc->Back mapping. */
        if (mad2_key_snapshot_down(SDL_SCANCODE_ESCAPE)) km |= getenv("MAD2_ESC_BACK") ? 0x0020 : 0x0010;
        if (mad2_key_snapshot_down(SDL_SCANCODE_BACKSPACE)) km |= 0x0020;  /* Back */
        /* B (cancel / menu back) and X/Y, which the game's menus use. */
        if (mad2_key_snapshot_down(SDL_SCANCODE_BACKSPACE)) km |= 0x2000;  /* B */
        if (mad2_key_snapshot_down(SDL_SCANCODE_B)) km |= 0x2000;          /* B */
        if (mad2_key_snapshot_down(SDL_SCANCODE_X)) km |= 0x4000;          /* X */
        if (mad2_key_snapshot_down(SDL_SCANCODE_C)) km |= 0x8000;          /* Y */
        if (mad2_key_snapshot_down(SDL_SCANCODE_RETURN)) km |= 0x0010;  /* Start */
        if (mad2_key_snapshot_down(SDL_SCANCODE_Q)) km |= 0x0100;       /* LB */
        if (mad2_key_snapshot_down(SDL_SCANCODE_E)) km |= 0x0200;       /* RB */
        if (mad2_key_snapshot_down(SDL_SCANCODE_UP))    { km |= 0x0001; ly =  32767; }
        if (mad2_key_snapshot_down(SDL_SCANCODE_DOWN))  { km |= 0x0002; ly = -32767; }
        if (mad2_key_snapshot_down(SDL_SCANCODE_LEFT))  { km |= 0x0004; lx = -32767; }
        if (mad2_key_snapshot_down(SDL_SCANCODE_RIGHT)) { km |= 0x0008; lx =  32767; }
        if (mad2_key_snapshot_down(SDL_SCANCODE_W)) ly =  32767;
        if (mad2_key_snapshot_down(SDL_SCANCODE_S)) ly = -32767;
        if (mad2_key_snapshot_down(SDL_SCANCODE_A)) lx = -32767;
        if (mad2_key_snapshot_down(SDL_SCANCODE_D)) lx =  32767;
        if (km) { mask |= km; mad2_xi_put16(state + 4, mask); }
        if (lx) mad2_xi_put16(state + 8, (u16)lx);
        if (ly) mad2_xi_put16(state + 10, (u16)ly);
    }
    /* Test driver: MAD2_PAD_SCRIPT="t_ms+dur_ms=0xMASK;..." presses pad buttons at wall-clock offsets (ms since process
     * start), e.g. "40000+150=0x0002;41000+150=0x1000" = Down then A. Lets the menus be driven without a human. */
    static const char *const PS[4] = { "MAD2_PAD_SCRIPT", "MAD2_PAD_SCRIPT2", "MAD2_PAD_SCRIPT3", "MAD2_PAD_SCRIPT4" }; const char *script = getenv(PS[second]);
    if (script) {
        static struct pev { unsigned long t, d; unsigned m; } evs[4][256]; static int nevs[4] = { -1, -1, -1, -1 }; struct pev *ev = evs[second]; int nev = nevs[second];
        if (nev < 0) {
            nev = 0;
            for (const char *p = script; *p && nev < 256;) {
                char *e; unsigned long t = strtoul(p, &e, 10); if (*e != '+') break;
                unsigned long d = strtoul(e + 1, &e, 10); if (*e != '=') break;
                unsigned m = (unsigned)strtoul(e + 1, &e, 0);
                ev[nev].t = t; ev[nev].d = d; ev[nev].m = m; nev++;
                p = e; while (*p == ';' || *p == ',' || *p == ' ') p++;
            }
        }
        nevs[second] = nev;
        struct timespec ts_; clock_gettime(CLOCK_MONOTONIC, &ts_);
        unsigned long el = (unsigned long)(ts_.tv_sec - start_monotonic) * 1000ul + (unsigned long)(ts_.tv_nsec / 1000000);
        for (int i = 0; i < nev; i++) if (el >= ev[i].t && el < ev[i].t + ev[i].d) {
            mad2_kb_used = 0; mask |= (u16)ev[i].m; mad2_xi_put16(state + 4, mask);
            /* stick bits: 0x10000 left, 0x20000 right, 0x40000 up, 0x80000 down; 0x400000 left trigger, 0x800000 right trigger */
            if (ev[i].m & 0xc00000) { u16 tr = (u16)((ev[i].m & 0x400000 ? 0xff : 0) | (ev[i].m & 0x800000 ? 0xff00 : 0)); mad2_xi_put16(state + 6, tr); }
            if (ev[i].m & 0x300000) {      /* 0x100000 / 0x200000: the left stick goes round, clockwise / the other way, MAD2_PAD_SPIN="rounds a second,reports a second" (2,125: a usual controller) */
                static double turn = 2, rate = 125; static int k; if (!k) { k = 1; const char *e = getenv("MAD2_PAD_SPIN"); if (e) sscanf(e, "%lf,%lf", &turn, &rate); }
                double w = floor((ts_.tv_sec - start_monotonic + ts_.tv_nsec * 1e-9) * rate) / rate * turn * 6.283185307; if (ev[i].m & 0x200000) w = -w;
                mad2_xi_put16(state + 8, (u16)(s16)(32000 * sin(w))); mad2_xi_put16(state + 10, (u16)(s16)(32000 * cos(w)));
            }
            if (ev[i].m & 0x10000) mad2_xi_put16(state + 8, (u16)-32767);
            if (ev[i].m & 0x20000) mad2_xi_put16(state + 8, (u16)32767);
            if (ev[i].m & 0x40000) mad2_xi_put16(state + 10, (u16)32767);
            if (ev[i].m & 0x80000) mad2_xi_put16(state + 10, (u16)-32767);
            if (ev[i].m & 0x3000000) mad2_xi_put16(state + 12, (u16)(ev[i].m & 0x1000000 ? -32767 : 32767));        /* the right stick: 0x1000000 left, 0x2000000 right, 0x4000000 up, 0x8000000 down */
            if (ev[i].m & 0xc000000) mad2_xi_put16(state + 14, (u16)(ev[i].m & 0x8000000 ? -32767 : 32767));
        }
    }
    if (mad2_pad_or && index == 0) { mad2_kb_used = 0; mask |= (u16)mad2_pad_or; mad2_xi_put16(state + 4, mask); }      /* native_bench.h */
    { extern int mad2_mg_hold; if (mad2_mg_hold && index == 0) { mask |= 0x2000; mad2_xi_put16(state + 4, mask); } }          /* test: B from the golf teleporter on (MAD2_GOLFHOLD) */
    { extern int mad2_mp_walk; extern s16 mad2_mp_walkto[2]; if (mad2_mp_walk && index == 0) { mad2_kb_used = 0; mad2_xi_put16(state + 8, (u16)mad2_mp_walkto[0]); mad2_xi_put16(state + 10, (u16)mad2_mp_walkto[1]); if (mad2_mp_walk == 2) { mask |= 0x1000; mad2_xi_put16(state + 4, mask); } } }          /* test walker (native_mad1play.h) */
    /* Diagnostic: force a pad direction from the environment, to prove whether
     * the game's movement path (XInput) actually drives the character. */
    if (getenv("MAD2_PAD_FORCE")) {
        const char *f = getenv("MAD2_PAD_FORCE");
        s16 flx = 0, fly = 0;
        if (strchr(f, 'w') || strchr(f, 'W')) fly =  32767;
        if (strchr(f, 's') || strchr(f, 'S')) fly = -32767;
        if (strchr(f, 'a') || strchr(f, 'A')) flx = -32767;
        if (strchr(f, 'd') || strchr(f, 'D')) flx =  32767;
        if (flx || fly) {
            mad2_xi_put16(state + 8, (u16)flx);
            mad2_xi_put16(state + 10, (u16)fly);
        }
        if (strchr(f, 'x') || strchr(f, 'X')) { mask |= 0x1000; }  /* A */
        if (strchr(f, 'p') || strchr(f, 'P')) { mask |= 0x0010; }  /* Start */
        mad2_xi_put16(state + 4, mask);
    }
    if (apply_overrides) mad2_xi_apply_overrides(index, state + 4);
    if (apply_overrides && mad2_mirror_in_play()) {
        /* Mirror Mode input half: invert left/right stick X on every controller (not in menus, which are not mirrored). */
        mad2_xi_put16(state + 8, (u16)mad2_xi_inv16(mad2_xi_lds16(state + 8)));
        mad2_xi_put16(state + 12, (u16)mad2_xi_inv16(mad2_xi_lds16(state + 12)));
    }
    if (apply_overrides) {      /* Select belongs to the achievements (native_menu.h): the game itself only has debugging on it. MAD2_ACH_PAD=0 leaves it alone */
        static int own = -1; if (own < 0) { const char *e = getenv("MAD2_ACH_PAD"); own = !(e && *e == '0'); } u16 bm; memcpy(&bm, state + 4, 2);
        mad2_ui_pad[index & 3].b = own ? bm : bm & ~0x20; mad2_ui_pad[index & 3].ly = mad2_xi_lds16(state + 10); mad2_ui_pad[index & 3].ry = mad2_xi_lds16(state + 14);
        if (own && mad2_ach_on() && g_menu.enabled == 1) mad2_xi_put16(state + 4, bm & (u16)~0x20);
    }
    if (mad2_menu_is_open()) memset(state + 4, 0, 12);   /* overlay owns input while open */
    {   /* First Game Moves: on a ledge A/B/X/Y belong to the move; a button stays hidden until it is let go (native_mad1moves.h) */
        extern u16 mad2_m1_pad[4], mad2_m1_hide[4]; extern int mad2_m1_hold; u16 bm; memcpy(&bm, state + 4, 2); mad2_m1_pad[index & 3] = bm;
        if (mad2_m1_hold) memset(state + 8, 0, 4);                      /* the left stick would drag the body along the wall */
        if (mad2_m1_hold) mad2_m1_hide[index & 3] = 0xf000; else mad2_m1_hide[index & 3] &= bm;
        {   /* a story level of the first game: its script does the special moves */
            extern int mad2_mp_own; static u16 was[4]; if (mad2_mp_own) mad2_m1_hide[index & 3] |= (bm & 0xe000) | (mad2_mp_own > 1 ? bm & ~was[index & 3] & 0x1000 : 0); was[index & 3] = bm;
        }
        if (mad2_m1_hide[index & 3]) mad2_xi_put16(state + 4, bm & (u16)~mad2_m1_hide[index & 3]);
    }
    {   /* the first game's shuffleboard: everything but Start belongs to it (native_mad1shuffle.h) */
        extern int mad2_sb_own; extern s16 mad2_sb_stick[4][3]; for (int i = 0; i < 3; i++) mad2_sb_stick[index & 3][i] = mad2_xi_lds16(state + 8 + 2 * i);
        if (mad2_sb_own) { u16 bm; memcpy(&bm, state + 4, 2); memset(state + 4, 0, 12); mad2_xi_put16(state + 4, bm & 0x10); }
    }
    {   static u32 pk[4]; static u8 pv[4][12]; static int hp[4];
        if (!hp[index] || memcmp(pv[index],state+4,12)) { pk[index]++; memcpy(pv[index],state+4,12); hp[index]=1; }
        mad2_xi_put32(state,pk[index]); }
    (void)s;
#ifdef _WIN32
    /* Directly, as the original XInputGetState does. ngc_write (WriteProcessMemory; VirtualQuery on UWP) asks Windows about the region first, which walks its pages: slow for the 1 GB guest heap, and this runs ~7 times a picture. */
    memcpy(xrc_mem+output,state,sizeof(state)); return 0u;
#else
    ngc_result copied=ngc_write((uintptr_t)xrc_mem,output,state,sizeof(state));
    return copied.status==NGC_OK ? 0u : 160u;
#endif
}
static u32 mad2_xi_set_state(u32 index, u32 motors) {
    static int said; if (motors && !said) { said = 1; fprintf(stderr, "mad2-xinput: rumble %08x for %u\n", motors, index); }
    if (index >= 4) return 1167u;
    mad2_xi_motor[index] = mad2_env_on("MAD2_NO_RUMBLE") ? 0 : motors; return 0;
}
static u32 mad2_xi_get_state(u32 index, u32 output) { return mad2_xi_get_state_ex(index, output, 1); }
static u32 mad2_xi_get_state_raw(u32 index, u32 output) { return mad2_xi_get_state_ex(index, output, 0); }
#endif
