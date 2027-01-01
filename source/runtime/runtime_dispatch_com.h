/* COM method dispatch for the slow dispatcher: fake vtables, XML DOM, DirectInput/D3D9/DirectSound. */
#include "runtime_com_dom.h"
#include "runtime_com_dinput_create.h"
#include "runtime_com_interface.h"
#include "runtime_com_dsound.h"
static int mad2_dispatch_com(XCtx *c, u32 target) {
    if (com_method_of(target) < 0) return 0;
    /* COM methods are stdcall: pop_args must pop the argument bytes.
     * g_cdecl is a per-import flag left over from whatever MSVCR80 import
     * ran last; letting it leak into COM handlers leaves self + args on
     * the guest stack and shifts every later callback frame. */
    g_cdecl = 0;
    /* A guest COM method call through one of our fake vtables.
     * Everything succeeds; CreateDevice-style out-params get a
     * fresh same-style object where the signature has one. */
    int m = com_method_of(target);
    u32 self = stack_arg(c, 0);
    /* com_method_of returns the ring-global slot; the INTERFACE-local
     * index is (entry - first_table_entry)/4. rd32(self) is the vtable
     * ADDRESS; the first magic at rd32(vt) is local slot 0. */
    int ls = m;
    if (self && rd32(self) > 0x10000) {
        u32 vtab = rd32(self);
        u32 magic0 = rd32(vtab);
        if (target >= magic0 && (target - magic0) / 4 < 512)
            ls = (int)((target - magic0) / 4);
    }
    if (g_di8_vt && self && rd32(self) == g_di8_vt) {
        static unsigned di8_log;
        if (di8_log++ < 12)
            fprintf(stderr, "mad2-runtime: DI8 method ls=%d ra=%08x esp=%08x args=%08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                    ls, c->eip, c->esp, stack_arg(c,0), stack_arg(c,1), stack_arg(c,2),
                    stack_arg(c,3), stack_arg(c,4), stack_arg(c,5), stack_arg(c,6), stack_arg(c,7),
                    stack_arg(c,8), stack_arg(c,9), stack_arg(c,10), stack_arg(c,11));
    }
#ifdef MAD2_NATIVE32
    if (self && g_d3dxbuf_vt && rd32(self)==g_d3dxbuf_vt &&
        m >= (int)g_d3dxbuf_first && m < (int)g_d3dxbuf_first + 5) {
        mad2_d3dx_buffer_dispatch(c,self,(unsigned)(m-(int)g_d3dxbuf_first),com_argc[m]);
        return 1;
    }
    if (self && g_d3dxct_vt && rd32(self) == g_d3dxct_vt &&
        m >= (int)g_d3dxct_first && m < (int)g_d3dxct_first + 27) {
        mad2_d3dx_dispatch(c, self, (unsigned)(m - (int)g_d3dxct_first), com_argc[m]);
        return 1;
    }
#endif
    if (mad2_com_dom(c, target, m, self, ls)) return 1;
    if (ls == 0) {
        /* IUnknown::QueryInterface(self, riid, ppv): hand back self */
        u32 ppv = stack_arg(c, 2);
        if (ppv) wr32(ppv, self);
    } else {
        /* generic getter: zero any out-param so callers don't run off
         * with stale stack garbage */
        u32 n_args = com_argc[com_method_of(target)];
        for (u32 k = 1; k < n_args; k++) {
            u32 p = stack_arg(c, k);
            if (p > 0x7fff0000u && p < 0xf0000000u) wr32(p, 0);
        }
    }
    if (mad2_com_dinput_create(c, target, m, self, ls)) return 1;
    if (mad2_com_interface(c, target, m, self, ls)) return 1;
    if (mad2_com_dsound(c, target, m, self, ls)) return 1;
    if (g_di8_vt && self && rd32(self) == g_di8_vt && ls == 4) {
        /* IDirectInput8::EnumDevices(self, devType, lpCallback, pvRef, flags):
         * present one matching device. The engine enumerates mouse (2) and
         * keyboard (3) separately; presenting a mouse for a keyboard query
         * made igDisplay's keyboard controller construct from the wrong
         * instance and crash. */
        u32 devtype = stack_arg(c, 1);
        u32 cb = stack_arg(c, 2), ref = stack_arg(c, 3);
        g_di_lasttype = devtype;
        /* igDisplay's mouse/keyboard enumeration callback is a thiscall
         * member that reads its context from ECX; DirectInput does not
         * guarantee that register, and our direct call crashed inside
         * createKeyboardControllers. Until the context ABI is proven, do
         * not invoke it: the engine still boots and polls XInput (slot 3)
         * for gameplay input, while WM_KEY messages drive the front end.
         * Set MAD2_DI_ENUM=1 to enable the historical callback path. */
        /* Safe subset: the existence probe (0x2a007450: sets the device-present flag, returns STOP) and findMouse
         * (0x2a006ff0: copies the instance GUID) are plain stdcall(lpddi, pvRef) functions, so call them even without
         * MAD2_DI_ENUM. Without the probe the window records "no mouse / no keyboard" and the engine drops native
         * keyboard+mouse handling. The controller-building callbacks stay off unless MAD2_DI_ENUM is set.
         * MAD2_DI_NOENUM=1 turns the safe subset off again. */
        int safe_cb = !getenv("MAD2_DI_NOENUM");   /* native keyboard/mouse enumeration (devtype 2/3) on by default */
        if (cb && (getenv("MAD2_DI_ENUM") || safe_cb) && devtype != 4u) {
            /* DIDEVICEINSTANCEA: dwSize(0x244), guidInstance(16),
             * guidProduct(16), dwDevType, tszInstanceName[260],
             * tszProductName[260], guidFFDriver(16), wUsagePage, wUsage. */
            u32 di = guest_alloc(0x244 + 0x20);
            memset(xrc_mem + di, 0, 0x244 + 0x20);
            wr32(di, 0x244);
            wr32(di + 0x24, devtype);
            if (devtype == 3) {              /* DIDEVTYPE_KEYBOARD */
                /* GUID_DEVCLASS_KEYBOARD-ish product GUID + unique instance */
                wr32(di + 0x04, 0x6f1d2b61u); wr32(di + 0x08, 0xd5a011cfu);
                wr32(di + 0x0c, 0xbfc74445u); wr32(di + 0x10, 0x53540000u);
                wr32(di + 0x14, 0x6f1d2b61u); wr32(di + 0x18, 0xd5a011cfu);
                wr32(di + 0x1c, 0xbfc74445u); wr32(di + 0x20, 0x53540000u);
                snprintf((char *)(xrc_mem + di + 0x28), 260, "Keyboard");
                snprintf((char *)(xrc_mem + di + 0x12c), 260,
                         "Standard 101/102-Key or Microsoft Natural PS/2 Keyboard");
            } else if (devtype == 4) {       /* DIDEVTYPE_JOYSTICK */
                wr32(di + 0x04, 0x6f1d2b70u); wr32(di + 0x08, 0xd5a011cfu);
                wr32(di + 0x0c, 0xbfc74445u); wr32(di + 0x10, 0x53540000u);
                wr32(di + 0x14, 0x6f1d2b70u); wr32(di + 0x18, 0xd5a011cfu);
                wr32(di + 0x1c, 0xbfc74445u); wr32(di + 0x20, 0x53540000u);
                snprintf((char *)(xrc_mem + di + 0x28), 260, "Gamepad");
                snprintf((char *)(xrc_mem + di + 0x12c), 260,
                         "SDL Virtual Gamepad");
            } else {                          /* DIDEVTYPE_MOUSE */
                wr32(di + 0x04, 0x6f1d2b60u); wr32(di + 0x08, 0xd5a011cfu);
                wr32(di + 0x0c, 0xbfc74445u); wr32(di + 0x10, 0x53540000u);
                wr32(di + 0x14, 0x6f1d2b60u); wr32(di + 0x18, 0xd5a011cfu);
                wr32(di + 0x1c, 0xbfc74445u); wr32(di + 0x20, 0x53540000u);
                snprintf((char *)(xrc_mem + di + 0x28), 260, "Mouse");
                snprintf((char *)(xrc_mem + di + 0x12c), 260,
                         "Microsoft PS/2 Mouse");
            }
            mad2_di_ref = rd32(0x2a03a480u) + 4u;   /* callback expects the manager subobject whose +4 is the controller list */
            u32 rv = call_guest_ecx(cb, ref ? rd32(ref) : 0, di, ref, ref, 0, c->esp - 0x400);
            if (ref) {
                u32 mgr = rd32(ref);
                if (mgr > 0x10000 && mgr < 0xf0000000u) {
                    u32 lst = rd32(mgr + 8);
                    if (lst > 0x10000 && lst < 0xf0000000u) {
                        u32 arr = rd32(lst + 0x14);
                        fprintf(stderr, "mad2-runtime: DI8 post-cb mgr=%08x list=%08x vt=%08x cnt=%u cap=%u arr=%08x a0=%08x\n",
                                mgr, lst, rd32(lst), rd32(lst + 8), rd32(lst + 0xc), arr,
                                (arr > 0x10000 && arr < 0xf0000000u) ? rd32(arr) : 0);
                    }
                }
            }
            fprintf(stderr, "mad2-runtime: DI8 EnumDevices type=%u cb=%08x -> %08x\n",
                    devtype, cb, rv);
        }
    }
    c->eax = 0;   /* DI_OK for everything */
    int m2 = com_method_of(target);
    c->eip = rd32(c->esp);
    c->esp += 4 + 4u * (m2 >= 0 && m2 < (int)COM_MAX_METHODS ? com_argc[m2] : 1u);
    if (getenv("MAD2_FMOD_TRACE"))
        fprintf(stderr, "mad2-com: ret target=%08x ls=%d m2=%d argc=%u -> eip=%08x esp=%08x\n", target, ls, m2, m2>=0?com_argc[m2]:0u, c->eip, c->esp);
    return 1;
    return 0;
}
