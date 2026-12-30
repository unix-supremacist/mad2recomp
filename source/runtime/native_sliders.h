/* End sliders that point into a level's memory before igObjectDirectory::reset
 * gives that memory back. Adapted from setLore's mad2patch v1.1 (MIT,
 * licenses/mad2patch.txt): a script slider that lasts for ever (cameras and
 * the like) survives a level change and keeps writing into memory the next
 * level is loading; the original crashes in igCore 0x56772/0x56777 from
 * ScriptInfoLib 0x20c26. The reset function calls mad2_sliders_reset from
 * source/patches/igCore.sliders.edit. What the slider holds in that memory
 * (+0x30, +0x34, +0x38, +0x40) is forgotten, not released, because a script
 * may keep the slider (see +0x3c) and give it back later. Switches:
 * MAD2_SLIDER_FIX=0 (off), MAD2_SLIDER_TRACE=1 (log resets/removals),
 * MAD2_SLIDER_INJECT=1 (test only: point the last slider at a block being
 * given back so the clear and list removal paths run). */
#ifndef MAD2_NATIVE_SLIDERS_H
#define MAD2_NATIVE_SLIDERS_H
static struct {
    int init, on, trace, inject;
    u32 list, remove;
} mad2_sl;

static void mad2_sliders_init(void) {
    if (mad2_sl.init) return;
    mad2_sl.init = 1;
    const char *e = getenv("MAD2_SLIDER_FIX");
    mad2_sl.on = !e || !*e || *e != '0';
    const char *t = getenv("MAD2_SLIDER_TRACE");
    mad2_sl.trace = t ? atoi(t) : 0; if (t && *t && !mad2_sl.trace) mad2_sl.trace = 1;
    const char *inj = getenv("MAD2_SLIDER_INJECT");
    mad2_sl.inject = inj && *inj && *inj != '0';
    mad2_sl.list = mad2_oob_export("ScriptInfoLib.dll",
        "?_sliderList@Slider@OpSlideValue@TFBScriptInfo@Gap@@0V?$igSmartPointer@VSliderList@TFBScriptInfo@Gap@@@4@A");
    mad2_sl.remove = mad2_oob_export("igCore.dll", "?remove@igObjectList@Core@Gap@@QAEXH@Z");
    if (!mad2_sl.list || !mad2_sl.remove) mad2_sl.on = 0;
    if (mad2_sl.trace)
        fprintf(stderr, "mad2-sliders: %s list=%08x remove=%08x\n",
                mad2_sl.on ? "on" : "off", mad2_sl.list, mad2_sl.remove);
}

/* Is a inside one of the memory blocks igObjectDirectory::reset is about to
 * give back?  dir+0x10 is the block list: +8 count, +0x14 array of (size,
 * address); the top bit of size marks a block not owned by the file. */
static int mad2_slider_in_file(u32 dir, u32 a) {
    if (!a) return 0;
    u32 l = rd32(dir + 0x10);
    if (!l) return 0;
    int n = (s32)rd32(l + 8);
    u32 at = rd32(l + 0x14);
    if (n <= 0 || !at) return 0;
    for (int i = n; i-- > 0;) {
        u32 size = rd32(at + 8u * (u32)i);
        u32 addr = rd32(at + 8u * (u32)i + 4u);
        if ((s32)size >= 0 && a - addr < (size & 0x7ffffffu)) return 1;
    }
    return 0;
}

void mad2_sliders_reset(XCtx *c, u32 dir, XEA_T esp) {
    (void)c;
    mad2_sliders_init();
    if (!dir) return;
    u32 list = mad2_sl.list ? rd32(mad2_sl.list) : 0, blocks = rd32(dir + 0x10);
    if (!list || !blocks) return;
    int before = (s32)rd32(list + 8), cleared = 0, removed = 0;
    if (before <= 0) return;
    /* Test only: make one real slider hold the oldest block's address in
     * +0x30 and +0x40, then let the normal cleanup clear and remove it. */
    if (mad2_sl.inject) {
        int bn = (s32)rd32(blocks + 8); u32 ba = rd32(blocks + 0x14), addr = 0;
        for (int i = 0; i < bn && ba; i++) {
            u32 sz = rd32(ba + 8u * (u32)i);
            if ((s32)sz >= 0 && (sz & 0x7ffffffu) && rd32(ba + 8u * (u32)i + 4u)) { addr = rd32(ba + 8u * (u32)i + 4u); break; }
        }
        u32 arr = rd32(list + 0x14), sl = arr ? rd32(arr + 4u * (u32)(before - 1)) : 0;
        if (addr && sl) {
            wr32(sl + 0x30, addr); wr32(sl + 0x40, addr);
            if (mad2_sl.trace) fprintf(stderr, "mad2-sliders: test injected slider=%08x addr=%08x\n", sl, addr);
        }
    }
    if (!mad2_sl.on) {
        if (mad2_sl.trace) fprintf(stderr, "mad2-sliders: off dir=%08x sliders=%d left=%d\n", dir, before, (s32)rd32(list + 8));
        return;
    }
    if (mad2_sl.trace)
        fprintf(stderr, "mad2-sliders: reset dir=%08x sliders=%d\n", dir, before);
    u32 sp = ((u32)esp - 0x800u) & ~15u;
    for (int i = before - 1; i >= 0; i--) {
        int now = (s32)rd32(list + 8);
        if (i >= now) continue;
        u32 arr = rd32(list + 0x14);
        if (!arr) break;
        u32 s = rd32(arr + 4u * (u32)i);
        if (!s) continue;
        int gone = mad2_slider_in_file(dir, s);
        for (int k = 0x30; k <= 0x40; k += 4) {
            if (k == 0x3c) continue;
            u32 v = rd32(s + (u32)k);
            if (mad2_slider_in_file(dir, v)) { wr32(s + (u32)k, 0); gone = 1; cleared++; }
        }
        if (gone) {
            wr32(s + 0x60u, 0);
            call_guest_ecx(mad2_sl.remove, list, (u32)i, 0, 0, 0, sp);
            removed++;
        }
    }
    if (mad2_sl.trace && (cleared || removed))
        fprintf(stderr, "mad2-sliders: done dir=%08x sliders=%d cleared=%d removed=%d left=%d\n",
                dir, before, cleared, removed, (s32)rd32(list + 8));
}
#endif
