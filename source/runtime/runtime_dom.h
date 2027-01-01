/* Minimal MSXML DOM exposed to the engine config loader.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- minimal real DOM over the config XML -------------------------------
 * AWL's config loader creates an MSXML document, loads alchemy.xml, then
 * walks root children and their attributes. The earlier "empty DOM" made
 * every walk null and crashed its map layer. This tiny DOM parses the file
 * at load() time and exposes exactly the node interfaces the loader uses:
 * documentElement, childNodes list (length/item/nextNode), nodeName,
 * get_attributes named map (getNamedItem/get_item/get_length), and
 * attribute node name/nodedValue. All objects live in guest memory. */
typedef struct DomNode {
    struct DomNode *next_sib;
    struct DomNode *first_child;
    struct DomNode *parent;
    char *name;          /* guest ptr to ANSI name */
    char *value;         /* guest ptr to ANSI value (attrs) */
    struct DomNode *attrs;
    u32 is_attr;
} DomNode;
static DomNode *g_dom_root;      /* parsed root element */
static int g_dom_loaded;
static u32 g_dom_doc, g_dom_bookkeeping;

#ifdef MAD2_HOST64      /* guest objects hold a node as its number */
static DomNode *g_dom_nodes[65536];
static u32 g_dom_nnodes = 1;
#define DOM_PTR(i) (g_dom_nodes[(i) & 65535u])
static u32 dom_id(DomNode *n) { if (n) for (u32 i = 1; i < g_dom_nnodes; i++) if (g_dom_nodes[i] == n) return i; return 0; }
#define DOM_ID(n) dom_id(n)
#else
#define DOM_PTR(i) ((DomNode *)(uintptr_t)(i))
#define DOM_ID(n) ((u32)(uintptr_t)(n))
#endif
static DomNode *dom_new(void) {
    DomNode *n = calloc(1, sizeof *n);
#ifdef MAD2_HOST64
    u32 at = __atomic_fetch_add(&g_dom_nnodes, 1, __ATOMIC_RELAXED);
    if (at < 65536u) g_dom_nodes[at] = n; else die("too many XML nodes");
#endif
    return n;
}
static char *dom_strdup(const char *s) {
    u32 p = guest_alloc((u32)strlen(s) + 1);
    strcpy((char *)(xrc_mem + p), s);
    return (char *)p;
}
/* append child */
static void dom_append(DomNode *parent, DomNode *child) {
    child->parent = parent;
    if (!parent->first_child) { parent->first_child = child; return; }
    DomNode *t = parent->first_child;
    while (t->next_sib) t = t->next_sib;
    t->next_sib = child;
}
/* parse: tolerant mini-XML for config files (elements + attributes only) */
static DomNode *dom_parse(const char *buf, size_t n) {
    DomNode *root = dom_new();
    root->name = dom_strdup("root");
    DomNode *cur = root;
    size_t i = 0;
    while (i < n) {
        if (buf[i] != '<') { i++; continue; }
        i++;
        if (i < n && (buf[i] == '/' || buf[i] == '?' || buf[i] == '!')) {
            while (i < n && buf[i] != '>') i++;
            if (i < n) i++;
            if (buf[i - 2] == '/' || (i >= 2 && buf[i - 2] == '/')) {}
            /* closing tag: return to parent */
            if (i >= 2 && buf[i - 3] == '<' && buf[i - 2] == '/'); 
            if (cur && buf[0] && i >= 2) {
                /* detect </name> */
            }
            if (i >= 3 && buf[i - 3 - 0] == '>' ) {}
            if (i >= 2 && 0) {}
            /* pop for closing tags */
            if (i >= 2) {
                size_t k = i - 2;
                while (k > 0 && (buf[k] == '>' || buf[k] == ' ')) k--;
                /* find '<' after "</" */
                size_t j = k;
                while (j > 0 && buf[j] != '<') j--;
                if (j + 1 < n && buf[j + 1] == '/') { if (cur->parent) cur = cur->parent; }
            }
            continue;
        }
        char tag[64]; int tl = 0;
        while (i < n && tl < 63 && (isalnum((unsigned char)buf[i]) || buf[i] == '_')) tag[tl++] = buf[i++];
        tag[tl] = 0;
        DomNode *el = dom_new();
        el->name = dom_strdup(tag);
        dom_append(cur, el);
        /* attributes */
        while (i < n && buf[i] != '>') {
            while (i < n && isspace((unsigned char)buf[i])) i++;
            char an[64]; int al = 0;
            while (i < n && al < 63 && (isalnum((unsigned char)buf[i]) || buf[i] == '_')) an[al++] = buf[i++];
            an[al] = 0;
            while (i < n && isspace((unsigned char)buf[i])) i++;
            if (i < n && buf[i] == '=') {
                i++;
                while (i < n && isspace((unsigned char)buf[i])) i++;
                char av[256]; int vl = 0;
                if (i < n && (buf[i] == '"' || buf[i] == '\'')) {
                    char q = buf[i++];
                    while (i < n && buf[i] != q && vl < 255) av[vl++] = buf[i++];
                    if (i < n) i++;
                }
                av[vl] = 0;
                DomNode *at = dom_new();
                at->is_attr = 1;
                at->name = dom_strdup(an);
                at->value = dom_strdup(av);
                dom_append(el, at);
            } else if (i < n && buf[i] != '>') i++;
        }
        if (i < n && buf[i] == '>') i++;
        if (i > 0 && buf[i - 2] == '/') continue;   /* self-closing */
        cur = el;
    }
    return root;
}
static void dom_load_file(const char *path) {
    if (g_dom_loaded) return;
    g_dom_loaded = 1;
    FILE *f = NULL;
    char p0[512];
    /* alchemy.xml lives in a read-only install; prefer the writable overlay. */
    const char *ov = getenv("MAD2_OVERRIDE_DIR");
    size_t plen = strlen(path);
    if (ov && *ov && plen >= 11 && !strcasecmp(path + plen - 11, "alchemy.xml")) {
        snprintf(p0, sizeof p0, "%s/alchemy.xml", ov);
        f = fopen(p0, "rb");
        if (f) path = p0;
    }
    if (!f) f = fopen(path, "rb");
    if (!f) {
        const char *gd = getenv("MAD2_GAME_DIR");
        char p2[512];
        snprintf(p2, sizeof p2, "%s/alchemy.xml", gd && *gd ? gd : ".");
        f = fopen(p2, "rb");
    }
    if (!f) return;
    char buf[16384];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    g_dom_root = dom_parse(buf, n);
    fprintf(stderr, "mad2-runtime: DOM parsed %s (%zu bytes)\n", path, n);
}

/* guest-side node object layout: [0]=vt [4]=kind(2=node,5=domnode)
 * [8]=DomNode* [12]=DFS index base. We keep a C-side map from guest object
 * to DomNode via a parallel table. */
#define DOM_OBJ_MAX 4096
static struct { u32 obj; DomNode *n; int kind; } g_dom_objs[DOM_OBJ_MAX];
static unsigned g_ndom_objs;
static u32 dom_obj_for(DomNode *n) {
    for (unsigned i = 0; i < g_ndom_objs; i++)
        if (g_dom_objs[i].n == n && g_dom_objs[i].kind == 0) return g_dom_objs[i].obj;
    u32 obj = guest_alloc(16);
    wr32(obj, g_xmldoc_vt);
    wr32(obj + 4, 2);
    wr32(obj + 8, DOM_ID(n));
    wr32(obj + 12, 0);
    g_dom_objs[g_ndom_objs].obj = obj;
    g_dom_objs[g_ndom_objs].n = n;
    g_dom_objs[g_ndom_objs].kind = 0;
    g_ndom_objs++;
    return obj;
}
static DomNode *dom_node_from_obj(u32 self) {
    for (unsigned i = 0; i < g_ndom_objs; i++)
        if (g_dom_objs[i].obj == self) return g_dom_objs[i].n;
    return NULL;
}
/* node list object: [8]=head DomNode* [12]=current index */
static u32 dom_list_for(DomNode *head) {
    u32 obj = guest_alloc(16);
    wr32(obj, g_xmldoc_vt);
    wr32(obj + 4, 3);
    wr32(obj + 8, DOM_ID(head));
    wr32(obj + 12, 0);
    return obj;
}

static char *bstr_to_ansi(u32 bstr, char *buf, size_t cap) {
    size_t i = 0;
    if (bstr > 0x10000)
        for (; i + 1 < cap && rd16(bstr + 2 * i); i++) buf[i] = (char)rd16(bstr + 2 * i);
    buf[i] = 0;
    return buf;
}

void mad2_trim_input_list(void) {
    static int done;
    if (done) return;
    done = 1;
    u32 mgr = rd32(0x2a03a480u);
    if (mgr > 0x10000u && mgr < 0xf0000000u) {
        u32 lst = rd32(mgr + 8u);
        if (lst > 0x10000u && lst < 0xf0000000u) {
            u32 cnt = rd32(lst + 8u);
            u32 arr = rd32(lst + 0x14u);
            if (arr > 0x10000u && arr < 0xf0000000u) {
                fprintf(stderr, "mad2-runtime: input list %08x count %u arr=%08x", lst, cnt, arr);
                for (u32 i = 0; i < cnt && i < 10; i++) {
                    u32 o = rd32(arr + 4u * i);
                    fprintf(stderr, " [%u]=%08x(vt=%08x)", i, o,
                            (o > 0x10000u && o < 0xf0000000u) ? rd32(o) : 0);
                }
                fprintf(stderr, "\n");
                /* The engine builds keyboard/mouse controllers after the
                 * preallocated slots; move the first real controller into
                 * slot 0 and keep a small valid prefix. */
                if (cnt > 4u && rd32(arr + 16u) > 0x10000u) {
                    wr32(arr, rd32(arr + 16u));
                    wr32(arr + 4u, rd32(arr + 16u));
                }
            }
            if (cnt > 2u) wr32(lst + 8u, 2u);
        }
    }
}

void mad2_inject_test(unsigned frame) {
    if (!getenv("MAD2_INJECT_KEYS")) return;
    if (frame != 60 && frame != 180 && frame != 300) return;
    unsigned vk = frame == 60 ? 0x1b : frame == 180 ? 0x0d : 0x57;
    unsigned sc = frame == 60 ? 0x01 : frame == 180 ? 0x1c : 0x11;
    u32 mgr = rd32(0x2a03a480u);
    if (mgr < 0x10000u || mgr > 0xf0000000u) return;
    u32 lst = rd32(mgr + 8u);
    if (lst < 0x10000u || lst > 0xf0000000u) return;
    u32 arr = rd32(lst + 0x14u), cnt = rd32(lst + 8u);
    for (u32 i = 0; i < cnt && i < 16; i++) {
        u32 o = rd32(arr + 4u * i);
        if (o > 0x10000u && o < 0xf0000000u && rd32(o) == 0x2a01dc6cu) {
            fprintf(stderr, "mad2-runtime: keyDown inject vk=%02x into %08x cb=%08x\n",
                    vk, o, rd32(o + 0x44u));
            call_guest_ecx(0x2a005eb0u, o, vk, sc, 0, 0, (STACK_TOP - 0x1000u));
        }
    }
}

void mad2_log_input_globals(void) {
    static int logged, wired;
    static unsigned calls;
    calls++;
    if (!logged) {
        logged = 1;
        fprintf(stderr, "mad2-runtime: input globals a498=%08x a49c=%08x a4a0=%08x a4a4=%02x\n",
                rd32(0x2a03a498u), rd32(0x2a03a49cu), rd32(0x2a03a4a0u), rd8(0x2a03a4a4u));
    }
    if (getenv("MAD2_INIT_DISPLAY") && !wired) {
        u32 disp = 0x805265b0u;
        if (disp > 0x10000u) {
            fprintf(stderr, "mad2-runtime: getEvents disp=%08x +4c(before)=%08x\n",
                    disp, rd32(disp + 0x4cu));
            wr32(disp + 0x4cu, 0);
            u32 wm0 = rd32(0x2a03a480u);
            call_guest_ecx(0x2a009720u, disp, wm0, 0, 0, 0, (STACK_TOP - 0x1000u));
            fprintf(stderr, "mad2-runtime: after getEvents +4c=%08x a498=%08x a49c=%08x\n",
                    rd32(disp + 0x4cu), rd32(0x2a03a498u), rd32(0x2a03a49cu));
            wired = 1;
        }
    }
    { u32 im = rd32(0x2a03a498u); static int ml;
      if (im > 0x10000u && !ml) { ml = 1;
        fprintf(stderr, "mad2-runtime: real manager %08x vt=%08x +44=%08x +60=%08x +64=%08x +68=%08x\n",
            im, rd32(im), rd32(im+0x44u), rd32(im+0x60u), rd32(im+0x64u), rd32(im+0x68u)); } }
    if (wired || calls < 520) return;
    u32 wm = rd32(0x2a03a480u);
    if (!(wm > 0x10000u && wm < 0xf0000000u)) return;
    if (getenv("MAD2_WIRE_INPUT")) {
        u32 wm = rd32(0x2a03a480u);
        if (wm > 0x10000u) {
            u32 lst = rd32(wm + 8u);
            if (lst > 0x10000u) {
                u32 arr = rd32(lst + 0x14u), cnt = rd32(lst + 8u);
                for (u32 i = 0; i < cnt && i < 8; i++) {
                    u32 o = rd32(arr + 4u * i);
                    if (o > 0x10000u && o < 0xf0000000u && rd32(o) == 0x2a01dd14u) {
                        u32 p = rd32(o + 8u);
                        if (p > 0x10000u) { wr32(p + 8u, 0); fprintf(stderr, "mad2-runtime: muted Xenon producer %08x\n", o); }
                    }
                }
                wr32(lst + 8u, 4u);
                fprintf(stderr, "mad2-runtime: trimmed controller list to 4 unified\n");
            }
        }
        if (getenv("MAD2_REACTIVATE")) {
            g_reactivate = 1;
            wired = 1;
            fprintf(stderr, "mad2-runtime: scheduled WM_ACTIVATE re-init\n");
            return;
        }
        static u32 mgr;
        if (!mgr) {
            mgr = call_guest(0x2a0050f0u, 0, 0, 0, 0, (STACK_TOP - 0x1000u));
            fprintf(stderr, "mad2-runtime: igDefaultInterfaceManager instantiate -> %08x vt=%08x\n",
                    mgr, mgr ? rd32(mgr) : 0);
            if (mgr) wr32(mgr + 0x44u, 0x2a03ff00u);
            g_input_mgr = mgr;
        }
        u32 target = mgr ? mgr : 0x805265b0u;
        fprintf(stderr, "mad2-runtime: input target %08x vt=%08x slot84=%08x\n",
                target, rd32(target), rd32(rd32(target) + 0x84u));
        wr32(0x2a03a498u, target);
        wr32(0x2a03a49cu, 0x805265b0u);
        wr32(0x805265b0u + 0x54u, 0);
        { u32 l2 = rd32(wm + 8u);
          if (l2 > 0x10000u) { u32 ar = rd32(l2 + 0x14u), c0 = rd32(ar);
            if (c0 > 0x10000u) { wr32(0x805265b0u + 0x4cu, c0);
              fprintf(stderr, "mad2-runtime: window +4c controller=%08x\n", c0); } } }
        *(volatile u8 *)(xrc_mem + 0x2a03a4a4u) = 1;
        wired = 1;
        fprintf(stderr, "mad2-runtime: wired a498=%08x a49c=%08x a4a4=1 target_vt=%08x slot84=%08x\n",
                rd32(0x2a03a498u), rd32(0x2a03a49cu), rd32(target), rd32(rd32(target) + 0x84u));
    }
}

void mad2_create_keyboard_once(void) {
    static int done;
    static u32 kb;
    if (done) return;
    if (!kb) {
        kb = guest_alloc(0x100);
        u32 owner = guest_alloc(0x20);
        memset(xrc_mem + kb, 0, 0x100);
        memset(xrc_mem + owner, 0, 0x20);
        call_guest_ecx(0x2a002370u, kb, owner, 0, 0, 0, (STACK_TOP - 0x1000u));
        fprintf(stderr, "mad2-runtime: igKeyboard ctor -> %08x vt=%08x\n", kb, rd32(kb));
    }
    if (!kb) return;
    u32 mgr = rd32(0x2a03a480u);
    if (mgr > 0x10000u && mgr < 0xf0000000u) {
        fprintf(stderr, "mad2-runtime: window mgr=%08x +18=%08x +1c=%08x\n",
                mgr, rd32(mgr + 0x18u), rd32(mgr + 0x1cu));
        if (!rd32(mgr + 0x18u)) {
            wr32(mgr + 0x18u, kb);
            fprintf(stderr, "mad2-runtime: assigned igKeyboard %08x to window %08x +18\n", kb, mgr);
        }
        u32 lst = rd32(mgr + 8u);
        if (lst > 0x10000u && lst < 0xf0000000u) {
            u32 arr = rd32(lst + 0x14u), cnt = rd32(lst + 8u);
            for (u32 i = 0; i < cnt && i < 16; i++) {
                u32 o = rd32(arr + 4u * i);
                if (o > 0x10000u && o < 0xf0000000u && (rd32(o) == 0x2a01dc6cu || rd32(o) == 0x2a01dd14u)) {
                    wr32(o + 0x18u, kb);
                    wr32(kb + 0x44u, 0x2a03ff00u);
                    fprintf(stderr, "mad2-runtime: assigned igKeyboard %08x to controller %08x\n", kb, o);
                }
            }
        }
    }
}

void mad2_scan_key_obj(void) {
    static int done;
    if (done) return;
    done = 1;
    unsigned hits = 0;
    for (u32 a = 0x80000000u; a < 0xc0000000u && hits < 8; a += 4) {
        if (rd32(a) == 0x2a01ca2cu) {
            fprintf(stderr, "mad2-runtime: igKeyboard object @ %08x cb44=%08x cb48=%08x\n",
                    a, rd32(a + 0x44), rd32(a + 0x48));
            hits++;
        }
    }
    for (u32 a = 0x2a030000u; a < 0x2a040000u && hits < 12; a += 4) {
        if (rd32(a) == 0x2a01ca2cu) {
            fprintf(stderr, "mad2-runtime: static igKeyboard object @ %08x cb44=%08x cb48=%08x\n",
                    a, rd32(a + 0x44), rd32(a + 0x48));
            hits++;
        }
    }
    fprintf(stderr, "mad2-runtime: keyboard object scan hits=%u\n", hits);
}

/* MSVC C++ throw, second entry: the retail AWL's _com_error raise helper
 * (target 0x42032590) needs the RaiseException walker WITHOUT going
 * through the import dispatch (a staged stub re-entry lands in the DK
 * caller's bad-return check). Verbatim copy of the RaiseException
 * 0xE06D7363 block, with the record's exception address from the caller
 * context. Returns 1 = the establishment resumed (c staged); 0 = no frame
 * caught it (the caller does its own continuation). */
static int mad2_cxx_throw(XCtx *c) {
    u32 code = 0xe06d7363u;
    u32 na = 0;
    u32 pa = 0;
    {
        if (code == 0xe06d7363u) {
            /* MSVC C++ throw: walk the FS:[0] SEH chain and honor the
             * frame handlers' disposition, kernel-style. */
            u32 rec = guest_alloc(0x60);
            wr32(rec + 0x00, code);
            wr32(rec + 0x04, 0);           /* flags: continuable first pass */
            wr32(rec + 0x08, 0);
            wr32(rec + 0x0c, c->eip);       /* exception address */
            wr32(rec + 0x10, na > 5 ? 5 : na);
            for (u32 k = 0; k < na && k < 5; k++)
                wr32(rec + 0x14 + 4 * k, stack_arg(c, 3 + k));
            u32 ctx = guest_alloc(0x2d0);   /* x86 CONTEXT */
            wr32(ctx + 0x00, 0x10007u);     /* ContextFlags: CONTROL|INTEGER|FULL */
            /* x86 CONTEXT offsets: Esp=0xC4, Ebp=0xB4, Eip=0xB8, Ebx=0xA0,
             * Esi=0xA4, Edi=0x9C, Eax=0xB0-> actually Eax=0xB0, Ecx=0xA8,
             * Edx=0xAC, Ebp=0xB4, Eip=0xB8, Esp=0xC4 */
            wr32(ctx + 0xB0, c->eax); wr32(ctx + 0xA8, c->ecx); wr32(ctx + 0xAC, c->edx);
            wr32(ctx + 0xA0, c->ebx); wr32(ctx + 0xA4, c->esi); wr32(ctx + 0x9C, c->edi);
            wr32(ctx + 0xB4, c->ebp); wr32(ctx + 0xB8, c->eip); wr32(ctx + 0xC4, c->esp);
            u32 chain = rd32(xrc_seg_fs);
            u32 scratch = c->esp - 0x800;
            u32 catch_frame = 0;
            int links = 0;
            while (chain && chain != 0xffffffffu && links < 24) {
                u32 handler = rd32(chain + 4);
                u32 disp = call_guest(handler, rec, chain, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: SEH frame %08x handler %08x -> %u\n",
                        chain, handler, disp);
                if (disp == 1) { catch_frame = chain; break; }   /* ExecuteHandler */
                if (disp == 2) break;                            /* ContinueExecution */
                chain = rd32(chain);
                links++;
            }
            if (catch_frame) {
                /* Second pass: unwind inner frames; the catching frame's
                 * handler runs the local unwinds and calls its EXCEPT
                 * funclet, whose tail-jump continues the establishment to
                 * its return — the sentinel longjmps back to us. */
                u32 inner = rd32(xrc_seg_fs);
                wr32(rec + 0x04, 6);   /* EXCEPTION_UNWINDING|EXIT_UNWIND */
                while (inner && inner != 0xffffffffu && inner != catch_frame) {
                    u32 h = rd32(inner + 4);
                    call_guest(h, rec, inner, ctx, 0, scratch);
                    inner = rd32(inner);
                }
                wr32(rec + 0x04, 6);
                u32 h = rd32(catch_frame + 4);
                u32 rv = call_guest(h, rec, catch_frame, ctx, 0, scratch);
                fprintf(stderr, "mad2-runtime: except pass returned %08x\n", rv);
                /* The establishment has now completed inside our nested
                 * call. Resume in ITS caller: the MSVC registration record
                 * sits at ebp-0x10, so ebp = catch_frame + 0x10 and
                 * [ebp+4] is the caller's return address. */
                u32 est_ebp = catch_frame + 0x10;   /* [ebp]=saved, [ebp+4]=RA */
                u32 ret = rd32(est_ebp + 4);
                {
                    fprintf(stderr, "  frame dump at %08x:\n", catch_frame);
                    for (int k = -6; k <= 12; k++)
                        fprintf(stderr, "   [%08x] %08x\n", catch_frame + 4 * k,
                                rd32(catch_frame + 4 * k));
                }
                if (!(ret > 0x400000u && ret < 0xf0000000u)) {
                    /* FPO catcher (no ebp frame): the registration record
                     * sits at entry_esp - 12 (push -1, push handler, push
                     * chain), so the function's return address is at
                     * catch_frame + 0xC and its post-call esp is
                     * catch_frame + 0x10. (Observed: the retail AWL walk
                     * helper 420078a0, frame 6ffbedc4, RA 4200833d.) */
                    u32 fpo_ret = rd32(catch_frame + 0x0c);
                    if (fpo_ret > 0x400000u && fpo_ret < 0xf0000000u) {
                        ret = fpo_ret;
                        est_ebp = catch_frame + 0x0c;
                        c->esp = est_ebp + 4;
                    }
                }
                if (ret > 0x400000u && ret < 0xf0000000u) {
                    c->eax = rv;
                    if (c->esp != est_ebp + 4) c->ebp = est_ebp;
                    c->eip = ret;
                    if (c->esp != est_ebp + 4) c->esp = est_ebp + 8;
                    wr32(xrc_seg_fs, rd32(catch_frame));
                    fprintf(stderr, "mad2-runtime: SEH resume in caller eip=%08x esp=%08x eax=%08x\n",
                            c->eip, c->esp, c->eax);
                    return 1;   /* DK context: esp already staged, no pop */
                }
                fprintf(stderr, "mad2-runtime: bad establishment return %08x\n", ret);
            }
            fprintf(stderr, "mad2-runtime: unhandled C++ throw (no frame caught it)\n");
        }
    }
    return 0;   /* uncaught: the caller stages its own continuation */
}

