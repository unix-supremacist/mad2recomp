/* Saving that goes wrong, adapted from setLore's mad2patch v1.1 (MIT, licenses/mad2patch.txt).
 *
 * Two places in the original leave a save stuck for ever when a file cannot be read or written
 * (a folder Windows' controlled folder access blocks, a network share, a full disk, a vanished stick):
 *
 * 1. igWin32StorageDevice::update (igCore 0x72e30). When an overlapped save read/write that was
 *    submitted as pending completes with an error, GetOverlappedResult fails and update stores the
 *    failure result, but leaves the item's status (+0x23) at 1 ("under way"). It stays first in the
 *    drive's work list and nothing behind it is ever done. mad2_save_late_after runs right after the
 *    original update: if the item was under way and still is, and GetLastError is not
 *    ERROR_IO_INCOMPLETE (996), the status becomes the original's own error status
 *    (igWin32StorageDevice::getOSError, igCore 0x6fe90, called with the last error).
 * 2. System::tickSaveGame (ScriptInfoLib 0x4a01f260). The title's scripts wait for a save state that
 *    never comes after a failed save (New Game stays at "Saving...", a failed autosave fixes its
 *    request, a failed load shows no menu). mad2_save_tick_pre/post around the original: when the
 *    save mirror (_saveGameMirror, ScriptInfoLib 0x4a0a2784) rests for 1 s in an error state (5..19,
 *    not 18), the request (1 load, 2 save, 23 delete, remembered when it was first seen) is tried
 *    twice more; then the state becomes 0 (done after saving or deleting) or, after loading, 18
 *    (the game's own "Game data is corrupt ... Continue without saving / Deleting Save Game" question).
 *
 * source/patches/igCore.savelate.edit wraps igWin32StorageDevice::update and
 * source/patches/ScriptInfoLib.savestate.edit wraps System::tickSaveGame (both its short and long
 * entry) to call these helpers. Switches: MAD2_SAVE_FIX bit mask, default 3; bit 1 = the update
 * error status, bit 2 = the save state retries; 0 turns both off. MAD2_SAVE_TRACE=1 logs the fixes.
 * Test only: MAD2_SAVE_LATE=TYPE:CODE (e.g. 2:70 = a save write completing with ERROR_DISK_FULL)
 * makes update see that Windows error for a pending save item of that type (2 write, 3 read) before
 * calling the original, so the completion-error path can be forced without a failing disk. */
#ifndef MAD2_NATIVE_SAVEFIX_H
#define MAD2_NATIVE_SAVEFIX_H
#define MAD2_SAVE_STATE_ADDR 0x4a0a2784u
static struct {
    int init, late_on, state_on, trace;
    unsigned late_type;
    u32 late_code;
    int what, tries, mine, age;
    double err_since;
    unsigned long late_fixed, retries, finals;
} mad2_sv;

static double mad2_sv_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static void mad2_savefix_init(void) {
    if (mad2_sv.init) return;
    mad2_sv.init = 1;
    const char *f = getenv("MAD2_SAVE_FIX"), *t = getenv("MAD2_SAVE_TRACE");
    unsigned fix = f && *f ? (unsigned)strtoul(f, NULL, 0) : 3u;
    mad2_sv.late_on = (fix & 1u) != 0;
    mad2_sv.state_on = (fix & 2u) != 0;
    mad2_sv.trace = t && *t && *t != '0';
    const char *e = getenv("MAD2_SAVE_LATE");
    if (e && *e) {
        mad2_sv.late_type = (unsigned)strtoul(e, NULL, 10);
        const char *q = strchr(e, ':');
        if (q) mad2_sv.late_code = (u32)strtoul(q + 1, NULL, 16);
    }
    if (mad2_sv.trace)
        fprintf(stderr, "mad2-save: fix late=%d state=%d%s\n", mad2_sv.late_on, mad2_sv.state_on,
                mad2_sv.late_code ? " (test late)" : "");
}

static int mad2_sv_is_save(u32 item) {
    u32 f = rd32(item + 8u), p;
    if (f < 0x10000u) return 0;
    p = rd32(f + 8u);
    if (p < 0x10000u || p >= 0xf0000000u) return 0;
    u32 n = 0;
    while (n < 260u && rd8(p + n)) n++;
    if (n < 10u) return 0;
    return !strncasecmp((const char *)(xrc_mem + p + n - 10u), "save_game", 9);
}

void mad2_save_late_pre(XCtx *c, u32 dev, u32 item) {
    (void)c;
    mad2_savefix_init();
    if (!mad2_sv.late_code || !dev || !item) return;
    if (rd8(item + 0x23u) != 1u || (unsigned)rd8(item + 0x20u) != mad2_sv.late_type) return;
    if (!mad2_sv_is_save(item) || rd32(dev + 0x3cu) == 0x103u) return;
    wr32(dev + 0x3cu, mad2_sv.late_code);
    if (mad2_sv.trace)
        fprintf(stderr, "mad2-save: TEST late injection dev=%08x item=%08x type=%u code=%x\n",
                dev, item, mad2_sv.late_type, mad2_sv.late_code);
}

void mad2_save_late_after(XCtx *c, u32 dev, u32 item, u32 was) {
    mad2_savefix_init();
    if (!mad2_sv.late_on || !dev || !item) return;
    if (was != 1u || rd8(item + 0x23u) != 1u) return;
    u32 e = g_tl_last_error;
    if (!e || e == 996u) return;      /* ERROR_IO_INCOMPLETE: still under way */
    u32 st = call_guest_ecx(0x2006fe90u, dev, e, 0, 0, 0, ((u32)c->esp - 0x800u) & ~15u);
    xrc_mem[item + 0x23u] = (u8)st;
    mad2_sv.late_fixed++;
    if (mad2_sv.trace)
        fprintf(stderr, "mad2-save: late item=%08x type=%u err=%u -> status=%u fixed=%lu\n",
                item, (unsigned)rd8(item + 0x20u), e, st, mad2_sv.late_fixed);
}

void mad2_save_tick_pre(void) {
    mad2_savefix_init();
    if (!mad2_sv.state_on) return;
    int is = (int)rd32(MAD2_SAVE_STATE_ADDR);
    if (!mad2_sv.mine && (is == 1 || is == 2 || is == 23)) {
        mad2_sv.what = is;
        mad2_sv.tries = 0;
    }
    mad2_sv.mine = 0;
}

void mad2_save_tick_post(void) {
    if (!mad2_sv.state_on) return;
    int is = (int)rd32(MAD2_SAVE_STATE_ADDR);
    if (is < 5 || is > 19 || is == 18) {
        mad2_sv.age = 0;
        return;
    }
    double now = mad2_sv_now();
    if (!mad2_sv.age) {
        mad2_sv.age = 1;
        mad2_sv.err_since = now;
        return;
    }
    if (now - mad2_sv.err_since < 1.0) return;
    mad2_sv.age = 0;
    int retry = mad2_sv.tries < 2 && (mad2_sv.what != 1 || is > 10);
    if (retry) mad2_sv.tries++;
    mad2_sv.mine = retry;
    int nv = retry ? mad2_sv.what : (mad2_sv.what == 1 ? 18 : 0);
    wr32(MAD2_SAVE_STATE_ADDR, (u32)nv);
    if (retry) mad2_sv.retries++;
    else mad2_sv.finals++;
    if (mad2_sv.trace)
        fprintf(stderr, "mad2-save: state=%d what=%d tries=%d -> %d%s (retries=%lu finals=%lu)\n",
                is, mad2_sv.what, mad2_sv.tries, nv, retry ? " retry" : "",
                mad2_sv.retries, mad2_sv.finals);
}
#endif
