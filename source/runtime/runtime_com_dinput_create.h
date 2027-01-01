/* IDirectInput8::CreateDevice handler producing a fake IDirectInputDevice8 object.
 * Included by runtime_dispatch.h; part of xrc_dispatch_slow. */
static int mad2_com_dinput_create(XCtx *c, u32 target, int m, u32 self, int ls) {
    /* IDirectInput8::CreateDevice is slot 3 (0-based) in the vtable;
     * hand out an IDirectInputDevice8A in the same style. */
    if (g_di8_vt && self && rd32(self) == g_di8_vt && ls == 3) {
        /* CreateDevice(self, rguid, ppDevice, punkOuter): three args.
         * The gamepad path in igDisplay pushes an extended frame with the
         * out pointer at arg 8; the standard keyboard/mouse path uses
         * arg 2. Serve both shapes and pop the matching word count. */
        u32 ppdev = stack_arg(c, 2);
        u32 popbytes = 16;
        if (!ppdev && stack_arg(c, 8) > 0x60000000u) {
            ppdev = c->esp + 0x34u;   /* caller's out local at lea 0x1c(esp) */
            popbytes = 40;            /* return + ten stack args */
        }
        if (ppdev) {
            u32 vt2 = g_didev_vt;
            if (!vt2) vt2 = com_vtbl_new(DIDEV8_SLOTS, argc_didev8);
            u32 dev = guest_alloc(12);
            wr32(dev, vt2);
            wr32(dev + 4, 1);
            {   /* type from the instance GUID (GUID_SysMouse 6F1D2B60 / GUID_SysKeyboard 6F1D2B61); the enumerating
                 * callback may create both devices in one go, so the last enumerated type is not enough */
                u32 rg = stack_arg(c, 1), g0 = (rg > 0x10000u && rg < 0xf0000000u) ? rd32(rg) : 0, ty = g_di_lasttype;
                if (g0 == 0x6f1d2b60u) ty = 2; else if (g0 == 0x6f1d2b61u) ty = 3;
                wr32(dev + 8, ty);          /* 2=mouse, 3=keyboard */
            }
            wr32(ppdev, dev);
            if (popbytes == 40) {
                for (u32 off = 0x20; off <= 0x50; off += 4)
                    wr32(c->esp + off, dev);
            }
            g_didev_vt = vt2;
            fprintf(stderr, "mad2-runtime: DI8 CreateDevice -> device %08x (vt %08x) esp=%08x args=%08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                dev, vt2, c->esp, stack_arg(c,0), stack_arg(c,1), stack_arg(c,2), stack_arg(c,3),
                stack_arg(c,4), stack_arg(c,5), stack_arg(c,6), stack_arg(c,7),
                stack_arg(c,8), stack_arg(c,9), stack_arg(c,10), stack_arg(c,11));
        }
        c->eax = 0;                 /* DI_OK */
        pop_args(c, popbytes);
        return 1;
    }
    return 0;
}
