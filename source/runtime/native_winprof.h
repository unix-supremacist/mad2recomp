/* Sampling profiler for the Windows program (hazel's low frame rate, notes/PLAN-HAZEL-FPS.md).
 *
 * Enabled by the launcher row "Slow-PC profile" (MAD2_WINPROF=1). The worker thread takes the thread that called
 * Present and, for up to six 10 s windows (5 s apart), stops it, reads EIP/RIP and a bounded stack slice,
 * then resumes it. Nothing is allocated, printed or symbolized while the target is stopped. After each window
 * it logs module shares, the top functions/addresses, likely callers for system DLL samples, CPU time and exceptions
 * seen by our VEH and by the guest RaiseException handler per second. Import call counts stay separate:
 * MAD2_IMPORT_HIST=1 changes the hot import dispatch and is not turned on by this switch. Desktop only:
 * not compiled for UWP. */
#ifndef MAD2_NATIVE_WINPROF_H
#define MAD2_NATIVE_WINPROF_H
#if defined(_WIN32) && !defined(MAD2_UWP)
#include <mmsystem.h>
#include <stdlib.h>
#include <string.h>

#define WP_MAX_SAMPLES 20000
#define WP_WINDOWS 6
#define WP_FIRST_DELAY_MS 5000
#define WP_WINDOW_MS 10000
#define WP_GAP_MS 5000
#define WP_TOP 40
#define WP_STACK_BYTES 2048

static volatile unsigned long mad2_wp_presents;
static volatile LONG mad2_wp_state;   /* 0 not started, 1 worker started, 2 failed */
static HANDLE mad2_wp_target;
static uintptr_t wp_stack_top;

static int mad2_winprof_enabled(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("MAD2_WINPROF"); v = e && *e && *e != '0'; }
    return v;
}

static double wp_now_ms(void) {
    LARGE_INTEGER c, f;
    if (!QueryPerformanceCounter(&c) || !QueryPerformanceFrequency(&f) || !f.QuadPart) return 0.0;
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

static unsigned long long wp_ft_ticks(const FILETIME *ft) {
    return ((unsigned long long)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
}

struct wp_sample { uintptr_t pc, caller; int stack_read; };
struct wp_text { uintptr_t begin, end; };

/* x86 optimized DLLs need not have frame pointers or unwind metadata. Walk the
 * saved stack in address order and accept the first .text word preceded by a
 * common CALL encoding in our own code. This is a candidate, not an unwind:
 * stale stack words can look like return addresses, and deep callers may be missed. */
static uintptr_t wp_stack_caller(const uintptr_t *stack, size_t words, struct wp_text text) {
    for (size_t i = 0; i < words; i++) {
        uintptr_t ra = stack[i];
        if (ra < text.begin + 6 || ra >= text.end) continue;
        const u8 *p = (const u8 *)ra;
        if (p[-5] == 0xe8 || (p[-6] == 0xff && p[-5] == 0x15) ||
            (p[-2] == 0xff && (p[-1] & 0xf8) == 0xd0))
            return ra;
    }
    return 0;
}

static int wp_cmp_sample(const void *a, const void *b) {
    const struct wp_sample *x = a, *y = b;
    if (x->pc != y->pc) return x->pc < y->pc ? -1 : 1;
    return x->caller < y->caller ? -1 : x->caller > y->caller ? 1 : 0;
}

struct wp_sym { u32 rva; char name[80]; };
static struct wp_sym *wp_syms;
static u32 wp_nsyms;
static u32 wp_text_rva, wp_text_size;
static int wp_cmp_sym(const void *a, const void *b) {
    const struct wp_sym *x = a, *y = b;
    return x->rva < y->rva ? -1 : x->rva > y->rva ? 1 : 0;
}

/* Read .text bounds even without a COFF symbol table. Use the executable file:
 * on x86 the guest PE headers overwrite the host headers in memory (copy_pe). */
static void wp_load_symbols(void) {
    char exe[1024];
    if (!GetModuleFileNameA(NULL, exe, sizeof exe)) return;
    FILE *f = fopen(exe, "rb");
    if (!f) return;
    u8 dos[64], peh[24];
    if (fread(dos, 1, 64, f) != 64) { fclose(f); return; }
    u32 pe = *(u32 *)(dos + 0x3c);
    if (pe < 64 || pe > 0x1000000u) { fclose(f); return; }
    if (fseek(f, (long)pe, SEEK_SET) || fread(peh, 1, 24, f) != 24 || memcmp(peh, "PE\0\0", 4)) { fclose(f); return; }
    unsigned nsec = *(u16 *)(peh + 6), opt = *(u16 *)(peh + 20);
    u32 symoff = *(u32 *)(peh + 12), nsyms = *(u32 *)(peh + 16);
    if (nsec == 0 || nsec > 128) { fclose(f); return; }
    long shoff = (long)pe + 24 + (long)opt;
    u8 sh[128 * 40];
    if (fseek(f, shoff, SEEK_SET) || fread(sh, 1, nsec * 40, f) != nsec * 40) { fclose(f); return; }
    int text = -1; u32 text_va = 0, text_vsize = 0;
    for (unsigned i = 0; i < nsec; i++) {
        u8 *s = sh + 40 * i;
        if (!memcmp(s, ".text", 6)) {
            text = (int)i;
            text_va = *(u32 *)(s + 12);
            u32 vsz = *(u32 *)(s + 8), rsz = *(u32 *)(s + 16);
            text_vsize = vsz > rsz ? vsz : rsz;
            wp_text_rva = text_va;
            wp_text_size = vsz ? vsz : rsz;
            break;
        }
    }
    if (text < 0 || !text_vsize || !symoff || !nsyms || nsyms > 4000000u) { fclose(f); return; }
    u8 *symtab = malloc((size_t)nsyms * 18);
    if (!symtab) { fclose(f); return; }
    if (fseek(f, (long)symoff, SEEK_SET) || fread(symtab, 18, nsyms, f) != nsyms) { free(symtab); fclose(f); return; }
    u32 strsize = 0;
    if (fseek(f, (long)symoff + (long)nsyms * 18, SEEK_SET) || fread(&strsize, 4, 1, f) != 1 || strsize < 4 || strsize > 16u * 1024u * 1024u) {
        free(symtab); fclose(f); return;
    }
    char *strtab = malloc(strsize);
    if (!strtab) { free(symtab); fclose(f); return; }
    if (fseek(f, (long)symoff + (long)nsyms * 18, SEEK_SET) || fread(strtab, 1, strsize, f) != strsize) {
        free(strtab); free(symtab); fclose(f); return;
    }
    wp_syms = malloc((size_t)nsyms * sizeof *wp_syms);
    if (!wp_syms) { free(strtab); free(symtab); fclose(f); return; }
    for (u32 i = 0; i < nsyms; i++) {
        u8 *s = symtab + (size_t)i * 18;
        short sec = (short)*(u16 *)(s + 12);
        u8 aux = s[17];
        if (sec == (short)(text + 1)) {
            u32 val = *(u32 *)(s + 8);
            if (val < text_vsize) {
                const char *nm = NULL;
                if (*(u32 *)s == 0) {
                    u32 off = *(u32 *)(s + 4);
                    if (off < strsize) nm = strtab + off;
                }
                if (!nm) nm = (const char *)s;
                if (nm && *nm) {
                    if (!strncmp(nm, ".text$", 6)) { const char *d = strrchr(nm, '$'); if (d) nm = d + 1; }
                    if (*nm == '_') nm++;
                    u32 rva = text_va + val;
                    struct wp_sym *e = &wp_syms[wp_nsyms++];
                    e->rva = rva;
                    size_t k = 0;
                    while (k + 1 < sizeof e->name && nm[k]) { e->name[k] = nm[k]; k++; }
                    e->name[k] = 0;
                }
            }
        }
        i += aux;
    }
    free(strtab); free(symtab); fclose(f);
    if (wp_nsyms) qsort(wp_syms, wp_nsyms, sizeof *wp_syms, wp_cmp_sym);
}

static int wp_find_sym(u32 rva, char *name, size_t n, u32 *base) {
    if (!wp_nsyms) return 0;
    u32 lo = 0, hi = wp_nsyms;
    while (lo < hi) { u32 mid = lo + (hi - lo) / 2; if (wp_syms[mid].rva <= rva) lo = mid + 1; else hi = mid; }
    if (!lo) return 0;
    const struct wp_sym *s = &wp_syms[lo - 1];
    if (rva - s->rva > 0x100000u) return 0;
    snprintf(name, n, "%s", s->name);
    *base = s->rva;
    return 1;
}

struct wp_mod { HMODULE h; char name[160]; unsigned count; int system; };
struct wp_top { int mod; int sym; uintptr_t key; unsigned count; u32 off; char name[160]; };
struct wp_call { uintptr_t pc, caller; HMODULE mod; unsigned count; };
static int wp_cmp_call(const void *a, const void *b) {
    const struct wp_call *x = a, *y = b;
    return x->count < y->count ? 1 : x->count > y->count ? -1 : 0;
}
static int wp_cmp_mod(const void *a, const void *b) {
    const struct wp_mod *x = a, *y = b;
    return x->count < y->count ? 1 : x->count > y->count ? -1 : 0;
}
static int wp_cmp_top(const void *a, const void *b) {
    const struct wp_top *x = a, *y = b;
    return x->count < y->count ? 1 : x->count > y->count ? -1 : 0;
}
static void wp_mod_name(HMODULE h, char *out, size_t n) {
    if (!h) { snprintf(out, n, "unknown"); return; }
    char path[1024] = "unknown";
    if (!GetModuleFileNameA(h, path, sizeof path)) snprintf(path, sizeof path, "unknown");
    const char *b = strrchr(path, '\\'); if (!b) b = strrchr(path, '/');
    snprintf(out, n, "%s", b ? b + 1 : path);
}

static int wp_system_module(HMODULE h) {
    char path[MAX_PATH], windows[MAX_PATH];
    UINT len = GetWindowsDirectoryA(windows, MAX_PATH);
    DWORD pn = h ? GetModuleFileNameA(h, path, MAX_PATH) : 0;
    if (!len || len >= MAX_PATH || pn <= len || pn >= MAX_PATH || strncasecmp(path, windows, len)) return 0;
    const char *dir = path + len;
    return !strncasecmp(dir, "\\system32\\", 10) || !strncasecmp(dir, "\\syswow64\\", 10);
}

/* Log export positions from the loaded ntdll so an offset can be checked on
 * the machine that produced it. Syscall layout is not stable across builds. */
static void wp_report_nt_exports(void) {
    static const char *const names[] = {
        "NtQueryInformationThread", "NtReadVirtualMemory", "NtWriteVirtualMemory",
        "NtQueryVirtualMemory", "NtProtectVirtualMemory", "NtFlushInstructionCache",
        "NtWaitForSingleObject", "NtReadFile", "NtWriteFile", "NtSetEvent", "NtClose"
    };
    HMODULE mod = GetModuleHandleA("ntdll.dll");
    if (!mod) return;
    /* Build a complete line so game-thread log messages cannot split the list. */
    char exports[512] = "";
    size_t used = 0;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
        FARPROC proc = GetProcAddress(mod, names[i]);
        if (!proc) continue;
        size_t room = sizeof exports - used;
        int written = snprintf(exports + used, room, " %s=+0x%x", names[i],
                               (u32)((uintptr_t)proc - (uintptr_t)mod));
        if (written < 0 || (size_t)written >= room) break;
        used += (size_t)written;
    }
    fprintf(stderr, "mad2-winprof: ntdll exports:%.*s\n", (int)used, exports);
}

static void wp_report_callers(struct wp_call *calls, unsigned ncalls, unsigned nsamples, unsigned matched,
                              unsigned unread, HMODULE mainmod) {
    fprintf(stderr, "mad2-winprof: system DLL stack candidates: %u of %u samples matched a program caller (%u stacks not read)\n",
            matched, nsamples, unread);
    qsort(calls, ncalls, sizeof *calls, wp_cmp_call);
    for (unsigned i = 0; i < ncalls && i < WP_TOP; i++) {
        const struct wp_call *c = &calls[i];
        char dll[160], caller[160], sym[80];
        wp_mod_name(c->mod, dll, sizeof dll);
        u32 pc = (u32)(c->pc - (uintptr_t)c->mod);
        if (!c->caller) {
            snprintf(caller, sizeof caller, "(no program caller found)");
        } else {
            u32 rva = (u32)(c->caller - (uintptr_t)mainmod), base;
            if (wp_find_sym(rva - 1, sym, sizeof sym, &base))
                snprintf(caller, sizeof caller, "mad2-retail.exe+0x%x (%s+0x%x)", rva, sym, rva - base);
            else
                snprintf(caller, sizeof caller, "mad2-retail.exe+0x%x", rva);
        }
        fprintf(stderr, "mad2-winprof:  %6u  %s+0x%x <- %s\n", c->count, dll, pc, caller);
    }
}

static void wp_report(struct wp_sample *samples, unsigned n, int win, double wall_ms, int have_times,
                      unsigned long long cpu0, unsigned long long cpu1, unsigned long long k0, unsigned long long k1,
                      unsigned v0, unsigned v1, unsigned f0, unsigned f1,
                      unsigned r0, unsigned r1, unsigned d0, unsigned d1,
                      unsigned miss, unsigned sfail, unsigned presents) {
    if (!wall_ms || wall_ms <= 0) wall_ms = 1;
    double sec = wall_ms / 1000.0;
    fprintf(stderr, "mad2-winprof: window %d, wall %.2f s, presents %u, samples %u (%.0f/s), context misses %u, suspend failures %u\n",
            win, sec, presents, n, n / sec, miss, sfail);
    if (have_times) {
        double cpu = (double)(cpu1 - cpu0) / 10000.0, kern = (double)(k1 - k0) / 10000.0;
        fprintf(stderr, "mad2-winprof: target CPU %.2f s of %.2f s wall (%.1f%%), kernel %.2f s, user %.2f s\n",
                cpu / 1000.0, sec, 100.0 * cpu / wall_ms, kern / 1000.0, (cpu - kern) / 1000.0);
    } else fprintf(stderr, "mad2-winprof: target CPU time unavailable (GetThreadTimes failed)\n");
    fprintf(stderr, "mad2-winprof: exceptions per second: VEH %.1f (faults %.1f), guest RaiseException %.1f, debug/thread-name %.1f\n",
            (double)(v1 - v0) / sec, (double)(f1 - f0) / sec, (double)(r1 - r0) / sec, (double)(d1 - d0) / sec);
    { const char *ih = getenv("MAD2_IMPORT_HIST");
      fprintf(stderr, "mad2-winprof: imports: %s\n", ih && *ih && *ih != '0'
              ? "MAD2_IMPORT_HIST=1 is on (hot import handlers off; see mad2-imports/frame lines)"
              : "not counted in this baseline (run separately with MAD2_IMPORT_HIST=1; it changes fast import handlers)"); }
    if (!n) return;
    qsort(samples, n, sizeof *samples, wp_cmp_sample);
    struct wp_mod *mods = calloc(256, sizeof *mods);
    struct wp_top *top = calloc(WP_TOP, sizeof *top);
    struct wp_call *calls = malloc(n * sizeof *calls);
    if (!mods || !top) { free(mods); free(top); free(calls); return; }
    unsigned nmods = 0, ncalls = 0, nsystem = 0, matched = 0, unread = 0;
    HMODULE mainmod = GetModuleHandleA(NULL);
    /* modules and top 40 */
    for (unsigned i = 0; i < n;) {
        uintptr_t pc = samples[i].pc;
        unsigned j = i + 1; while (j < n && samples[j].pc == pc) j++;
        unsigned cnt = j - i;
        HMODULE mh = NULL;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                (LPCSTR)pc, &mh)) mh = NULL;
        int mi = -1;
        for (unsigned k = 0; k < nmods; k++) if (mods[k].h == mh) { mi = (int)k; break; }
        if (mi < 0 && nmods < 256) {
            mi = (int)nmods++;
            mods[mi].h = mh;
            wp_mod_name(mh, mods[mi].name, sizeof mods[mi].name);
            mods[mi].system = mh != mainmod && wp_system_module(mh);
        }
        if (mi >= 0) mods[mi].count += cnt;
        if (calls && mi >= 0 && mods[mi].system) {
            nsystem += cnt;
            for (unsigned k = i; k < j;) {
                uintptr_t ra = samples[k].caller;
                unsigned next = k;
                do {
                    unread += !samples[next].stack_read;
                    next++;
                } while (next < j && samples[next].caller == ra);
                calls[ncalls++] = (struct wp_call){pc, ra, mh, next - k};
                if (ra) matched += next - k;
                k = next;
            }
        }
        i = j;
        char nm[160]; u32 off = 0; int is_sym = 0; uintptr_t key = pc;
        if (mh && mh == mainmod) {
            u32 rva = (u32)(pc - (uintptr_t)mh), base = 0;
            if (wp_find_sym(rva, nm, sizeof nm, &base)) { off = rva - base; is_sym = 1; key = (uintptr_t)base; }
        }
        if (!mh) snprintf(nm, sizeof nm, "unknown");
        else if (!is_sym) { wp_mod_name(mh, nm, sizeof nm); off = (u32)(pc - (uintptr_t)mh); }
        int slot = -1;
        for (int k = 0; k < WP_TOP; k++) {
            if (!top[k].count) break;
            if (top[k].mod == mi && top[k].key == key && top[k].sym == is_sym) { slot = k; break; }
        }
        if (slot >= 0) top[slot].count += cnt;
        else {
            /* insert if there is room or it beats the smallest (array is not sorted yet) */
            int worst = -1; unsigned wc = ~0u;
            for (int k = 0; k < WP_TOP; k++) {
                if (!top[k].count) { worst = k; wc = 0; break; }
                if (top[k].count < wc) { wc = top[k].count; worst = k; }
            }
            if (worst >= 0 && (wc == 0 || cnt > wc)) {
                top[worst].mod = mi; top[worst].sym = is_sym; top[worst].key = key;
                top[worst].count = cnt; top[worst].off = off;
                snprintf(top[worst].name, sizeof top[worst].name, "%s", nm);
            }
        }
    }
    if (nmods) {
        qsort(mods, nmods, sizeof *mods, wp_cmp_mod);
        fprintf(stderr, "mad2-winprof: modules:");
        for (unsigned k = 0; k < nmods; k++)
            fprintf(stderr, " %s %.1f%% (%u)%s", mods[k].name, 100.0 * mods[k].count / n, mods[k].count,
                    mods[k].h == mainmod ? " [program]" : "");
        fprintf(stderr, "\n");
    }
    qsort(top, WP_TOP, sizeof *top, wp_cmp_top);
    fprintf(stderr, "mad2-winprof: top %d functions/addresses:\n", WP_TOP);
    for (int k = 0; k < WP_TOP && top[k].count; k++)
        fprintf(stderr, "mad2-winprof:  %5.1f%% %6u  %s+0x%x\n", 100.0 * top[k].count / n, top[k].count, top[k].name, top[k].off);
    if (calls) wp_report_callers(calls, ncalls, nsystem, matched, unread, mainmod);
    fflush(stderr);
    free(mods); free(top); free(calls);
}

static DWORD WINAPI mad2_wp_worker(LPVOID arg) {
    (void)arg;
    HANDLE h = mad2_wp_target;
    if (!h) return 0;
    timeBeginPeriod(1);
    struct wp_sample *samples = malloc(WP_MAX_SAMPLES * sizeof *samples);
    wp_load_symbols();
    struct wp_text text = {0, 0};
    if (wp_text_size) {
        text.begin = (uintptr_t)GetModuleHandleA(NULL) + wp_text_rva;
        text.end = text.begin + wp_text_size;
    }
    HANDLE process = GetCurrentProcess();
    wp_report_nt_exports();
    Sleep(WP_FIRST_DELAY_MS);
    for (int win = 0; win < WP_WINDOWS && samples; win++) {
        if (win) Sleep(WP_GAP_MS);
        FILETIME ct, et, kt0, ut0, kt1, ut1;
        int have_times = GetThreadTimes(h, &ct, &et, &kt0, &ut0) != 0;
        unsigned long long k0 = have_times ? wp_ft_ticks(&kt0) : 0, u0 = have_times ? wp_ft_ticks(&ut0) : 0;
        unsigned v0 = __atomic_load_n(&mad2_winprof_veh_calls, __ATOMIC_RELAXED);
        unsigned f0 = __atomic_load_n(&mad2_winprof_veh_faults, __ATOMIC_RELAXED);
        unsigned d0 = __atomic_load_n(&mad2_winprof_veh_debug, __ATOMIC_RELAXED);
        unsigned r0 = __atomic_load_n(&mad2_winprof_raise_calls, __ATOMIC_RELAXED);
        unsigned long p0 = __atomic_load_n(&mad2_wp_presents, __ATOMIC_RELAXED);
        double t0 = wp_now_ms(), end = t0 + WP_WINDOW_MS;
        unsigned n = 0, miss = 0, sfail = 0;
        __attribute__((aligned(16))) CONTEXT ctx;
        for (;;) {
            double now = wp_now_ms();
            if (now >= end || n >= WP_MAX_SAMPLES) break;
            if (SuspendThread(h) == (DWORD)-1) { sfail++; Sleep(1); continue; }
            ctx.ContextFlags = CONTEXT_CONTROL;
            BOOL got = GetThreadContext(h, &ctx);
            uintptr_t pc = 0, stack[WP_STACK_BYTES / sizeof(uintptr_t)];
            SIZE_T copied = 0;
            if (got) {
#ifdef MAD2_WIN32PC
                pc = (uintptr_t)ctx.Eip;
                uintptr_t sp = (uintptr_t)ctx.Esp;
#else
                pc = (uintptr_t)ctx.Rip;
                uintptr_t sp = (uintptr_t)ctx.Rsp;
#endif
                if (text.begin && (pc < text.begin || pc >= text.end) &&
                    sp && sp < wp_stack_top && !(sp % sizeof(uintptr_t))) {
                    MEMORY_BASIC_INFORMATION mem;
                    /* A stopped prologue can have moved SP into a guard page
                     * without touching it yet. Do not read across a region boundary. */
                    if (VirtualQuery((const void *)sp, &mem, sizeof mem) &&
                        mem.State == MEM_COMMIT && !(mem.Protect & (PAGE_GUARD | PAGE_NOACCESS))) {
                        SIZE_T bytes = wp_stack_top - sp;
                        SIZE_T region = mem.RegionSize - (sp - (uintptr_t)mem.BaseAddress);
                        if (bytes > region) bytes = region;
                        if (bytes > sizeof stack) bytes = sizeof stack;
                        ReadProcessMemory(process, (const void *)sp, stack, bytes, &copied);
                    }
                }
            }
            ResumeThread(h);
            if (got) samples[n++] = (struct wp_sample){
                pc, wp_stack_caller(stack, copied / sizeof *stack, text), copied >= sizeof *stack
            };
            else miss++;
            Sleep(1);
        }
        double t1 = wp_now_ms();
        int have1 = have_times && GetThreadTimes(h, &ct, &et, &kt1, &ut1);
        unsigned long long k1 = have1 ? wp_ft_ticks(&kt1) : 0, u1 = have1 ? wp_ft_ticks(&ut1) : 0;
        unsigned v1 = __atomic_load_n(&mad2_winprof_veh_calls, __ATOMIC_RELAXED);
        unsigned f1 = __atomic_load_n(&mad2_winprof_veh_faults, __ATOMIC_RELAXED);
        unsigned d1 = __atomic_load_n(&mad2_winprof_veh_debug, __ATOMIC_RELAXED);
        unsigned r1 = __atomic_load_n(&mad2_winprof_raise_calls, __ATOMIC_RELAXED);
        unsigned long p1 = __atomic_load_n(&mad2_wp_presents, __ATOMIC_RELAXED);
        wp_report(samples, n, win + 1, t1 - t0, have1, k0 + u0, k1 + u1, k0, k1, v0, v1, f0, f1, r0, r1, d0, d1, miss, sfail, (unsigned)(p1 - p0));
    }
    free(samples);
    timeEndPeriod(1);
    CloseHandle(h);
    return 0;
}

static void mad2_winprof_present(void) {
    if (!mad2_winprof_enabled()) return;
    __atomic_add_fetch(&mad2_wp_presents, 1, __ATOMIC_RELAXED);
    if (__atomic_exchange_n(&mad2_wp_state, 1, __ATOMIC_ACQ_REL) != 0) return;
    HANDLE h = NULL;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        fprintf(stderr, "mad2-winprof: DuplicateHandle failed (%lu)\n", GetLastError());
        mad2_wp_state = 2;
        return;
    }
    mad2_wp_target = h;
    wp_stack_top = (uintptr_t)((NT_TIB *)NtCurrentTeb())->StackBase;
    HANDLE th = CreateThread(NULL, 0, mad2_wp_worker, NULL, 0, NULL);
    if (!th) {
        fprintf(stderr, "mad2-winprof: CreateThread failed (%lu)\n", GetLastError());
        CloseHandle(h); mad2_wp_target = NULL; mad2_wp_state = 2;
    } else CloseHandle(th);
}
#else
static void mad2_winprof_present(void) {}
#endif
#endif
