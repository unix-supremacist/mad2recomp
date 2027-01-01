/* Guest file-handle/pool helpers and PE module loading/export/import binding.
 * Part of linux_runtime.c; included there in its original position. */
#include "native_pool.h"
static Mad2Pk *g_pk[MAD2_MAX_FH];   /* level and stream files of an install: g_fh is the list of pieces, the contents come from here */
/* Boot-progress streaming state per file handle (.BLD/.ARC archives). */
static unsigned char fh_stream_flag[MAD2_MAX_FH];
static unsigned long long fh_stream_done[MAD2_MAX_FH], fh_stream_size[MAD2_MAX_FH];
static unsigned fh_stream_pct[MAD2_MAX_FH];
#define MAD2_MAX_FIND 16
struct find_state { DIR *d; char ext[16]; int want_all; };
static struct find_state g_find[MAD2_MAX_FIND];
static int find_slot_of(u32 h) {
    u32 i = (h - 0x70080000u) / 4;
    return (h >= 0x70080000u && i < MAD2_MAX_FIND && g_find[i].d) ? (int)i : -1;
}
static FILE *mad2_fh(u32 h) {
    u32 idx = (h - 0x70020000u) / 4;
    return (h >= 0x70020000u && idx < MAD2_MAX_FH) ? g_fh[idx] : NULL;
}
static const char *gstr(u32 a) { return (const char *)(xrc_mem + a); }

static u32 guest_str(const char *s) {
    static u32 p = GUEST_STR_START;
    u32 r = p;
    size_t n = strlen(s) + 1;
    if (p + n >= GUEST_STR_LIMIT) die("guest string arena exhausted");
    memcpy(xrc_mem + p, s, n);
    p += (u32)n;
    return r;
}

#ifdef MAD2_NATIVE32
#ifdef _WIN32
static u32 g_heap_limit;
#endif
static void native32_map(u32 base, u32 size, const char *label) {
    size_t length = ((size_t)size + 0xfff) & ~(size_t)0xfff;
#ifdef MAD2_HOST64   /* a part of the block mad2_reserve_guest got */
    void *p = xrc_mem + base;
    if (mprotect(p, length, PROT_READ | PROT_WRITE)) {
#else
    void *p = mmap((void *)(uintptr_t)base, length, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED || (uintptr_t)p != base) {
#endif
        fprintf(stderr, "mad2-runtime: native32 mapping %s at %08x length %zx failed: ", label, base, length);
#ifdef _WIN32
        fprintf(stderr, "Windows error %lu\n", GetLastError()); mad2_win_who(base, length);
#else
        perror("mmap");
#endif
        exit(2);
    }
}
#endif

static void copy_pe(Module *m, unsigned idx) {
    unsigned char *b = file_images[idx];
    size_t n = file_sizes[idx];
    if (n < 0x100) die("PE file too small");
    if (b[0] != 'M' || b[1] != 'Z') die("not a PE image");
    u32 pe = *(u32 *)(b + 0x3c);
    if (memcmp(b + pe, "PE\0\0", 4)) die("bad PE signature");
    unsigned ns = *(u16 *)(b + pe + 6);
    unsigned osz = *(u16 *)(b + pe + 20);
    unsigned char *opt = b + pe + 24;
    u32 size = *(u32 *)(opt + 56);
    u32 hdr = *(u32 *)(opt + 60);
    if (size > m->size) die("PE SizeOfImage exceeds manifest size");
#ifdef MAD2_WIN32PC
    /* The guest exe lives inside the host image (.gx section, see win_compat.h): its first page is the host's own PE header
     * (read-only) and the section is a copy-on-write image mapping. Make the whole range plainly writable. */
    { DWORD old; VirtualProtect((void *)(uintptr_t)m->base, size > 0x13d3000u - 0x400000u && m->base == 0x400000u ? 0x13d3000u - 0x400000u : size, PAGE_READWRITE, &old); }
#endif
    memset(xrc_mem + m->base, 0, m->size);
    memcpy(xrc_mem + m->base, b, hdr < size ? hdr : size);
    unsigned char *st = b + pe + 24 + osz;
    for (unsigned i = 0; i < ns; i++, st += 40) {
        u32 vsz = *(u32 *)(st + 8), va = *(u32 *)(st + 12);
        u32 rsz = *(u32 *)(st + 16), ro = *(u32 *)(st + 20);
        if (va >= size || vsz > size - va) die("section outside image");
        size_t copy = rsz < vsz ? rsz : vsz;
        if (ro + copy > n) die("section outside file");
        memcpy(xrc_mem + m->base + va, b + ro, copy);
    }
}

static void read_exports(Module *m, unsigned idx) {
    unsigned char *b = file_images[idx];
    u32 pe = *(u32 *)(b + 0x3c);
    unsigned char *opt = b + pe + 24;
    u32 drva = *(u32 *)(opt + 96);
    if (!drva) return;
    u32 dsz = *(u32 *)(opt + 100);
    u32 o = m->base + drva;
    u32 n = rd32(o + 0x18);
    u32 funcs = rd32(o + 0x1c), names = rd32(o + 0x20), ords = rd32(o + 0x24);
    if (!n || !funcs || !names || !ords) return;
    u32 fo = m->base + funcs, no = m->base + names, oo = m->base + ords;
    m->exports = calloc(n, sizeof(Export));
    if (!m->exports) die("out of memory for exports");
    for (u32 i = 0; i < n; i++) {
        u32 nr = rd32(no + 4 * i);
        if (!nr) continue;
        const char *name = gstr(m->base + nr);
        u16 ord = *(u16 *)(xrc_mem + oo + 2 * i);
        u32 rva = rd32(fo + 4 * ord);
        Export *e = &m->exports[m->nexports++];
        snprintf(e->name, sizeof e->name, "%s", name);
        e->addr = m->base + rva;
        e->ordinal = ord;
        e->forwarded = (rva >= drva && rva < drva + dsz);
    }
    fprintf(stderr, "  %-28s exports=%u\n", m->name, m->nexports);
}

static const char *leaf_name(const char *name);

static void read_imports(Module *m, unsigned idx) {
    unsigned char *b = file_images[idx];
    u32 pe = *(u32 *)(b + 0x3c);
    unsigned char *opt = b + pe + 24;
    u32 irva = *(u32 *)(opt + 96 + 8);
    if (!irva) return;
    u32 d = m->base + irva;
    m->imports = calloc(MAX_IMPORTS_PER_MODULE, sizeof(Import));
    if (!m->imports) die("out of memory for imports");
    for (unsigned di = 0; di < 64; di++) {
        u32 oft = rd32(d + di * 20);
        u32 name_rva = rd32(d + di * 20 + 12);
        u32 ft = rd32(d + di * 20 + 16);
        if (!name_rva || !ft) break;
        const char *dll = gstr(m->base + name_rva);
        u32 thunks = m->base + (oft ? oft : ft);
        u32 slots = m->base + ft;
        for (unsigned j = 0; thunks && j < 4096; j++) {
            u32 th = rd32(thunks + 4 * j);
            if (!th) break;
            if (m->nimports >= MAX_IMPORTS_PER_MODULE) die("too many imports");
            Import *im = &m->imports[m->nimports++];
            snprintf(im->dll, sizeof im->dll, "%s", leaf_name(dll));
            if (th & 0x80000000u)
                snprintf(im->name, sizeof im->name, "#%u", th & 0xffffu);
            else
                snprintf(im->name, sizeof im->name, "%s", gstr(m->base + (th & 0x7fffffffu) + 2));
            im->slot = slots + 4 * j;
            im->target = 0;
        }
    }
    fprintf(stderr, "  %-28s imports=%u\n", m->name, m->nimports);
}

/* Windows callers pass full paths ("C:\\...\\CommonPlugins\\X.dll") in the
 * import table and to LoadLibrary; only the leaf name identifies a module. */
static const char *leaf_name(const char *name) {
    const char *leaf = name;
    for (const char *p = name; *p; p++)
        if (*p == '\\' || *p == '/') leaf = p + 1;
    return leaf;
}

static Module *module_by_name(const char *name) {
    if (!name) return NULL;
    const char *leaf = leaf_name(name);
    for (unsigned i = 0; i < nmodules; i++)
        if (!strcasecmp(modules[i].name, leaf)) return &modules[i];
    return NULL;
}

static Export *find_export(Module *m, const char *name, u32 ordinal) {
    for (unsigned i = 0; i < m->nexports; i++) {
        if (name && name[0] != '#' && !strcmp(m->exports[i].name, name)) return &m->exports[i];
        if (name && name[0] == '#' && m->exports[i].ordinal == ordinal) return &m->exports[i];
        if (!name && m->exports[i].ordinal == ordinal) return &m->exports[i];
    }
    return NULL;
}

static Module *module_for(u32 a) {
    for (unsigned i = 0; i < nmodules; i++)
        if (a >= modules[i].base && a < modules[i].base + modules[i].size) return &modules[i];
    return NULL;
}

static XFn translation_of(u32 a) {
    Module *m = module_for(a);
    if (!m) return 0;
    unsigned lo = 0, hi = m->desc->nfns;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (m->desc->fns[mid].addr == a) return m->desc->fns[mid].fn;
        if (m->desc->fns[mid].addr < a) lo = mid + 1; else hi = mid;
    }
    return 0;
}

static u32 add_stub(const char *dll, const char *name) {
    if (nstubs >= MAX_STUBS) die("too many import stubs");
    snprintf(stubs[nstubs].dll, sizeof stubs[nstubs].dll, "%s", dll);
    snprintf(stubs[nstubs].name, sizeof stubs[nstubs].name, "%s", name);
    u32 a = STUB_BASE + nstubs * STUB_STRIDE;
    nstubs++;
    return a;
}

static void bind_imports(void) {
    for (unsigned i = 0; i < nmodules; i++) {
        Module *m = &modules[i];
        for (unsigned j = 0; j < m->nimports; j++) {
            Import *im = &m->imports[j];
            Module *dep = module_by_name(im->dll);
            u32 target = 0;
            if (dep) {
                u32 ord = 0;
                if (im->name[0] == '#') ord = (u32)strtoul(im->name + 1, NULL, 10);
                Export *e = find_export(dep, im->name[0] == '#' ? NULL : im->name, ord);
                if (e && !e->forwarded) target = e->addr;
            }
            if (!target) target = add_stub(im->dll, im->name);
            im->target = target;
            wr32(im->slot, target);
        }
    }
    fprintf(stderr, "mad2-runtime: bound %u modules, %u unresolved stub imports\n",
            nmodules, nstubs);
    fprintf(stderr, "mad2-runtime: IAT[0x405120]=%08x IAT[0x405008]=%08x\n",
            rd32(0x405120), rd32(0x405008));
    /* CS-family slots of TfbHavokLibrary: post-bind snapshot for binding
     * diagnostics (expected: fe...... markers in table order). */
    if (module_by_name("TfbHavokLibrary.dll"))
        fprintf(stderr, "mad2-runtime: TFB IAT a39c=%08x a3a0=%08x a3a4=%08x a3a8=%08x\n",
                rd32(0x5a34a39cu), rd32(0x5a34a3a0u), rd32(0x5a34a3a4u), rd32(0x5a34a3a8u));
    /* The exe's launcher slots: RegisterHotkeyFcn (0x40504c, AlchemyUtils
     * ord 6, guest 0x3e001d60), InfoUtility::postMessage (0x405044, ord
     * 0xf), igRegistry::getAttributeValue (0x405240, igCore). If any are 0 or
     * fe-stubbed, the launcher's boot keys never fire and the state machine
     * stays at 0 (the post-load -1 quit). */
    fprintf(stderr, "mad2-runtime: EXE launcher IAT: hotkeyFcn=%08x postMessage=%08x getAttr=%08x SetClassLong=%08x\n",
            rd32(0x40504cu), rd32(0x405044u), rd32(0x405240u), rd32(0x405128u));
}

static void mad2_save_dir(char *out, size_t n) {
    /* MAD2_SAVE_DIR, else <MAD2_GAME_DIR>/saves (the same place the SaveLoader mod uses), else /tmp/mad2-saves. */
    const char *e = getenv("MAD2_SAVE_DIR"), *g = getenv("MAD2_GAME_DIR");
    if (e && *e) snprintf(out, n, "%s", e);
    else if (g && *g) snprintf(out, n, "%s/saves", g);
    else snprintf(out, n, "/tmp/mad2-saves");
    mkdir(out, 0755);
}
