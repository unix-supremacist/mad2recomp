/* Guest COM vtables and dispatch-method registration.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- guest COM emulation ------------------------------------------
 * Vtables live in the guest arena; entries are fake guest addresses
 * (COM_VT_BASE + n*4) that xrc_dispatch routes into the handlers below. */
#define COM_VT_BASE 0x70090000u
/* Must never wrap: wrapped slots alias other interfaces' argc entries and
 * corrupt every later COM call's stack cleanup. 0x70090000..0x700A0000 is
 * dispatch-magic space (no mapping behind it). */
#define COM_MAX_METHODS 16384
static u32 com_vt_next;
static pthread_mutex_t g_com_mu = PTHREAD_MUTEX_INITIALIZER;
static u32 guest_alloc(u32 n);
/* per-fake-method stdcall arg counts (self included) */
static u8 com_argc[COM_MAX_METHODS];
static u32 g_xmldoc_vt;                 /* fake MSXML DOMDocument vtable */
static u32 g_xmllist;                   /* the one always-empty node list */
static unsigned g_xmldoc_calls;
/* IDirectInput8A: QI,AddRef,Release,CreateDevice,EnumDevices,GetDevStatus,
 * RunControlPanel,Initialize,FindDevice,EnumBySemantics,ConfigureDevices */
static const u8 argc_dinput8[12] = {3,1,1,4,5,2,3,3,4,7,8,0};
/* IDirectInputDevice8A vtable (self included in every count):
 * 0 QI, 1 AddRef, 2 Release, 3 GetCapabilities, 4 EnumObjects,
 * 5 GetProperty, 6 SetProperty, 7 Acquire, 8 Unacquire,
 * 9 GetDeviceState, 10 GetDeviceData, 11 SetDataFormat,
 * 12 SetEventNotification, 13 SetCooperativeLevel, 14 GetObjectInfo,
 * 15 GetDeviceInfo, 16 RunControlPanel, 17 Initialize, 18 Poll. */
/* IDirectInputDevice8A, self included in every count (32 methods; Poll is slot 25). */
static const u8 argc_didev8[32] = {3,1,1,2,4,3,3,1,1,3,5,2,2,3,4,2,3,4,5,4,3,2,2,3,2,1,4,5,4,4,4,2};
#define DIDEV8_SLOTS 32
/* IDirectSound8: QI,AddRef,Release,CreateSoundBuffer,GetCaps,Duplicate,
 * SetCoopLevel,Compact,Initialize,GetCaps2 */
static const u8 argc_ds8[12] = {3,1,1,4,2,3,3,1,2,2,2,2};
static volatile u32 g_fmod_mixrate;   /* rate the engine gave System::setSoftwareFormat */
static u32 g_ds8_vts[16]; static unsigned g_ds8_nvt;
static void mad2_ds8_vt_note(u32 vt) { if (g_ds8_nvt < 16) g_ds8_vts[g_ds8_nvt++] = vt; }
static int mad2_is_ds8_vt(u32 vt) { for (unsigned i = 0; i < g_ds8_nvt; i++) if (g_ds8_vts[i] == vt) return 1; return 0; }
/* IDirectSoundBuffer8: QI,AddRef,Release,GetCaps,GetCurrentPosition,GetFormat,
 * GetStatus,GetVolume,GetPan,GetFrequency,GetPlayPosition?,Play,Stop,Lock,Unlock,
 * Restore,SetFormat,SetVolume,SetPan,SetFrequency,Stop2 */
/* real IDirectSoundBuffer8 order: QI,AddRef,Release,GetCaps,GetCurrentPosition,
 * GetFormat,GetVolume,GetPan,GetFrequency,GetStatus,Initialize,Lock,Play,
 * SetCurrentPosition,SetFormat,SetVolume,SetPan,SetFrequency,Stop,Unlock,
 * Restore,SetFX,AcquireResources,GetObjectInPath (self counted) */
static const u8 argc_dsb8[24] = {3,1,1,2,3,4,2,2,2,2,3,8,4,2,2,2,2,2,1,5,1,4,4,5};
#include "d3d9_abi_generated.h"
/* the live interface handles, set when CreateDevice hands them out */
static u32 g_d3d9_obj, g_dev_obj, g_dev_vt, g_surf_vt, g_tex_vt, g_buf_vt;
static u32 g_didev_vt;   /* IDirectInputDevice8 vtable, for GetDeviceState */
static u32 g_di8_vt;     /* IDirectInput8 vtable, for interface-local slot decode */
static u32 g_di_lasttype; /* dwDevType of the device currently being enumerated */
u32 mad2_di_ref;          /* pvRef for the current EnumDevices callback */
static int vt_slot_of(u32 vt, u32 target, unsigned n) {
    for (unsigned k = 0; k < n; k++)
        if (rd32(vt + 4 * k) == target) return (int)k;
    return -1;
}
static u32 com_vtbl_new(unsigned nmethods, const u8 *argcs) {
    u32 vt;
    /* Slots must never wrap: wrapped slots alias other interfaces' argc
     * entries and corrupt every later COM call's stack cleanup. Also
     * serialize reservation so concurrent interfaces cannot interleave
     * their slot ranges. */
    pthread_mutex_lock(&g_com_mu);
    if (nmethods > COM_MAX_METHODS - com_vt_next) {
        pthread_mutex_unlock(&g_com_mu);
        die("COM vtable slots exhausted");
    }
    vt = guest_alloc(4 * nmethods);
    for (unsigned k = 0; k < nmethods; k++) {
        u32 slot = com_vt_next++;
        wr32(vt + 4 * k, COM_VT_BASE + slot * 4);
        com_argc[slot] = argcs ? argcs[k] : 1;
    }
    pthread_mutex_unlock(&g_com_mu);
    return vt;
}
/* nested-guest-call sentinel frames are defined above invoke_guest. */
static int com_method_of(u32 t) {
    if (t < COM_VT_BASE || t >= COM_VT_BASE + COM_MAX_METHODS * 4) return -1;
    if ((t - COM_VT_BASE) & 3) return -1;
    return (int)((t - COM_VT_BASE) / 4);
}
/* Invoke a guest (translated) function with up to 4 args on a scratch
 * frame; returns its eax. The callee cleans its own args per convention. */
static u32 call_guest(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp) {
    if (com_method_of(fn) >= 0 || fn >= STUB_BASE) return 0;
    XFn f = translation_of(fn);
    if (!f) return 0;
    XCtx t;
    memset(&t, 0, sizeof t);
    t.esp = scratch_esp;
    t.fcw = mad2_fcw_init();
    t.mxcsr = 0x1f80;
    wr32(t.esp + 0x00, 0xfffffff0u);   /* sentinel return */
    wr32(t.esp + 0x04, a0);
    wr32(t.esp + 0x08, a1);
    wr32(t.esp + 0x0c, a2);
    wr32(t.esp + 0x10, a3);
    int fi = guest_frame_push();
    struct mad2_guest_frame *fr = &g_guest_frames[fi];
    mad2_gil_acquire();
    if (setjmp(fr->jb) == 0) {
        f(&t);
        mad2_gil_release();
        guest_frame_pop();
        return t.eax;
    }
    mad2_gil_release();
    guest_frame_pop();
    return fr->return_eax;
}

/* Variant that sets the guest ECX (a thiscall/member callback receives its
 * object in ECX; DirectInput's EnumDevices callback in igDisplay is compiled
 * that way and reads its context object from ECX). */
static u32 call_guest_ecx(u32 fn, u32 this_ecx, u32 a0, u32 a1, u32 a2, u32 a3, u32 scratch_esp) {
    if (com_method_of(fn) >= 0 || fn >= STUB_BASE) return 0;
    XFn f = translation_of(fn);
    if (!f) return 0;
    XCtx t;
    memset(&t, 0, sizeof t);
    t.esp = scratch_esp;
    t.ecx = this_ecx;
    t.fcw = mad2_fcw_init();
    t.mxcsr = 0x1f80;
    wr32(t.esp + 0x00, 0xfffffff0u);
    wr32(t.esp + 0x04, a0);
    wr32(t.esp + 0x08, a1);
    wr32(t.esp + 0x0c, a2);
    wr32(t.esp + 0x10, a3);
    int fi = guest_frame_push();
    struct mad2_guest_frame *fr = &g_guest_frames[fi];
    mad2_gil_acquire();
    if (setjmp(fr->jb) == 0) {
        f(&t);
        mad2_gil_release();
        guest_frame_pop();
        return t.eax;
    }
    mad2_gil_release();
    guest_frame_pop();
    return fr->return_eax;
}


