/* MSXML DOM COM method dispatcher used by the engine config loader.
 * Included by runtime_dispatch.h; part of xrc_dispatch_slow. */
static int mad2_com_dom(XCtx *c, u32 target, int m, u32 self, int ls) {
    if (self && rd32(self) && g_xmldoc_vt && rd32(self) == g_xmldoc_vt && m >= 0) {
        if (g_xmldoc_calls++ < 400)
            fprintf(stderr, "mad2-dbg: xmldoc slot=%d kind=%u argc=%u a1=%08x a2=%08x ra=%08x\n",
                    m, rd32(self + 4), com_argc[m], stack_arg(c, 1),
                    stack_arg(c, 2), rd32(c->esp));
        u32 kind = rd32(self + 4);
        DomNode *dn = (kind == 2 || kind == 4) ? dom_node_from_obj(self) : NULL;
        if (kind == 3) {           /* node list */
            DomNode *head = DOM_PTR(rd32(self + 8));
            u32 cur = rd32(self + 12);
            u32 cnt = 0;
            for (DomNode *t = head; t; t = t->next_sib) cnt++;
            if (ls == 8) {         /* get_length */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, cnt);
                c->eax = 0;
            } else if (ls == 7) {  /* get_item(i) */
                u32 o = stack_arg(c, 1), idx = stack_arg(c, 2);
                DomNode *t = head;
                while (t && idx--) t = t->next_sib;
                if (o) wr32(o, t ? dom_obj_for(t) : 0);
                c->eax = t ? 0 : 1;
            } else if (ls == 9) {  /* nextNode */
                u32 o = stack_arg(c, 1);
                DomNode *t = head;
                for (u32 k = 0; t && k < cur; k++) t = t->next_sib;
                if (t) { wr32(self + 12, cur + 1); if (o) wr32(o, dom_obj_for(t)); c->eax = 0; }
                else { if (o) wr32(o, 0); c->eax = 1; }
            } else if (ls == 10) { /* reset */
                wr32(self + 12, 0);
                c->eax = 0;
            } else {
                c->eax = 0;
            }
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 4 && dn) {     /* named attribute map */
            DomNode *head = dn->first_child;   /* attr entries */
            if (ls == 7) {         /* getNamedItem(BSTR) */
                u32 o = stack_arg(c, 1), nb = stack_arg(c, 2);
                char want[96];
                bstr_to_ansi(nb, want, sizeof want);
                DomNode *t = head;
                while (t && strcasecmp((char *)xrc_mem + (u32)(uintptr_t)t->name, want)) t = t->next_sib;
                if (o) wr32(o, t ? dom_obj_for(t) : 0);
                c->eax = t ? 0 : 1;
            } else if (ls == 10) { /* get_item(i) */
                u32 o = stack_arg(c, 1), idx = stack_arg(c, 2);
                DomNode *t = head;
                while (t && idx--) t = t->next_sib;
                if (o) wr32(o, t ? dom_obj_for(t) : 0);
                c->eax = t ? 0 : 1;
            } else if (ls == 11) { /* get_length */
                u32 o = stack_arg(c, 1), k = 0;
                for (DomNode *t = head; t; t = t->next_sib) k++;
                if (o) wr32(o, k);
                c->eax = 0;
            } else {
                c->eax = 0;
            }
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 2 && dn) {     /* real element/attribute node */
            switch (ls) {
            case 7: {              /* get_nodeName */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, guest_bstr((char *)xrc_mem + (u32)(uintptr_t)dn->name));
                c->eax = 0;
                break; }
            case 8: {              /* get_nodeValue */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, dn->is_attr ? guest_bstr((char *)xrc_mem + (u32)(uintptr_t)dn->value) : 0);
                c->eax = dn->is_attr ? 0 : 1;
                break; }
            case 11: {             /* get_parentNode */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, dn->parent ? dom_obj_for(dn->parent) : 0);
                c->eax = dn->parent ? 0 : 1;
                break; }
            case 12: {             /* get_childNodes */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, dom_list_for(dn->is_attr ? NULL : dn->first_child));
                c->eax = 0;
                break; }
            case 13: {             /* get_firstChild */
                u32 o = stack_arg(c, 1);
                DomNode *t = dn->is_attr ? NULL : dn->first_child;
                if (o) wr32(o, t ? dom_obj_for(t) : 0);
                c->eax = t ? 0 : 1;
                break; }
            case 14: {             /* get_lastChild */
                u32 o = stack_arg(c, 1);
                DomNode *t = dn->is_attr ? NULL : dn->first_child;
                while (t && t->next_sib) t = t->next_sib;
                if (o) wr32(o, t ? dom_obj_for(t) : 0);
                c->eax = t ? 0 : 1;
                break; }
            case 15: {             /* get_previousSibling */
                u32 o = stack_arg(c, 1);
                DomNode *t = NULL;
                if (dn->parent)
                    for (DomNode *k = dn->parent->first_child; k && k != dn; k = k->next_sib) t = k;
                if (o) wr32(o, t ? dom_obj_for(t) : 0);
                c->eax = t ? 0 : 1;
                break; }
            case 16: {             /* get_nextSibling */
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, dn->next_sib ? dom_obj_for(dn->next_sib) : 0);
                c->eax = dn->next_sib ? 0 : 1;
                break; }
            case 21: {             /* appendChild(node, out) */
                u32 ch = stack_arg(c, 1), o = stack_arg(c, 2);
                DomNode *cnode = ch ? dom_node_from_obj(ch) : NULL;
                if (cnode) {
                    cnode->parent = dn;
                    cnode->next_sib = NULL;
                    if (!dn->first_child) dn->first_child = cnode;
                    else { DomNode *t = dn->first_child; while (t->next_sib) t = t->next_sib; t->next_sib = cnode; }
                }
                if (o) wr32(o, cnode ? ch : 0);
                c->eax = cnode ? 0 : 1;
                break; }
            case 9: {              /* put_nodeValue(VARIANT) */
                u32 vt = stack_arg(c, 1) & 0xffffu;
                if (vt == 8) {
                    char vb[128];
                    bstr_to_ansi(stack_arg(c, 4), vb, sizeof vb);
                    dn->value = dom_strdup(vb);
                }
                c->eax = 0;
                break; }
            case 17: {             /* get_attributes -> named map obj */
                u32 o = stack_arg(c, 1);
                if (o) {
                    u32 aobj = guest_alloc(16);
                    wr32(aobj, g_xmldoc_vt);
                    wr32(aobj + 4, 4);
                    wr32(aobj + 8, DOM_ID(dn));
                    wr32(aobj + 12, 0);
                    wr32(o, aobj);
                }
                c->eax = 0;
                break; }
            default:
                c->eax = 0;
                break;
            }
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 1 && ls == 2) {   /* get_documentElement(out) */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, g_dom_root ? dom_obj_for(g_dom_root) : 0);
            c->eax = g_dom_root ? 0 : 1;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 1 && ls == 3 && g_dom_root) {
            /* getElementsByTagName(name, out list): serve the root's
             * children; the walk filters by name via node handlers. */
            u32 o = stack_arg(c, 2);
            if (o) wr32(o, dom_list_for(g_dom_root->first_child));
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (getenv("MAD2_DOM_EAGER") && !g_dom_root) {
            /* Retail/eager DOM: parse the override XML once, on the
             * first document-level slot call, so the walk's child and
             * list calls (which serve g_dom_root) have a real tree. */
            const char *ov = getenv("MAD2_OVERRIDE_DIR");
            const char *gd = getenv("MAD2_GAME_DIR");
            char pth[512];
            if (ov && *ov) snprintf(pth, sizeof pth, "%s/alchemy.xml", ov);
            else snprintf(pth, sizeof pth, "%s/alchemy.xml",
                          gd && *gd ? gd : ".");
            dom_load_file(pth);
            fprintf(stderr, "mad2-runtime: eager DOM parsed %s\n", pth);
        }
        /* --- remaining document-level behavior below --- */
        if (kind == 1 && ls == 63 && getenv("MAD2_DOM_EAGER")) {
            /* readyState(out): 4 = COMPLETE (retail/eager DOM policy).
             * The demo boots on the EARLY-ABORT policy (defaults), the
             * retail walk requires a completed document. */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, 4);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 1 && ls == 65 && getenv("MAD2_DOM_EAGER")) {
            /* load(...): synchronous success, eager policy. */
            c->eax = 0xffffffffu;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 1 && (ls == 13 || ls == 14)) {  /* doc first/lastChild = root */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, g_dom_root ? dom_obj_for(g_dom_root) : rd32(self + 8));
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (kind == 3) {           /* node list: length 0, no items */
            if (ls == 8) {
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, 0);
                c->eax = 0;
            } else if (ls == 7 || ls == 9) {
                u32 o = stack_arg(c, 1);
                if (o) wr32(o, 0);
                c->eax = 1;
            } else {
                c->eax = 0;
            }
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 49 || ls == 50) {   /* createTextNode / createComment */
            u32 tb = stack_arg(c, 1), o = stack_arg(c, 2);
            char tx[256];
            bstr_to_ansi(tb, tx, sizeof tx);
            DomNode *nd = dom_new();
            nd->is_attr = 0;
            nd->name = dom_strdup(ls == 49 ? "#text" : "#comment");
            nd->value = dom_strdup(tx);
            if (o) wr32(o, dom_obj_for(nd));
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 56) {             /* createNode(VARIANT type, name, ns, out) */
            u32 nb = stack_arg(c, 5), o = stack_arg(c, 7);
            char nm[96];
            bstr_to_ansi(nb, nm, sizeof nm);
            DomNode *nd = dom_new();
            nd->name = dom_strdup(nm[0] ? nm : "node");
            if (o) wr32(o, dom_obj_for(nd));
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 47) {             /* createElement(BSTR name, out) */
            u32 nb = stack_arg(c, 1), o = stack_arg(c, 2);
            char nm[96];
            bstr_to_ansi(nb, nm, sizeof nm);
            DomNode *nd = dom_new();
            nd->name = dom_strdup(nm[0] ? nm : "node");
            if (o) wr32(o, dom_obj_for(nd));
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 45) {             /* get_documentElement */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, g_dom_root ? dom_obj_for(g_dom_root) : rd32(self + 8));
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 12 || ls == 55 || ls == 36) {   /* childNodes/elements/select -> list */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, g_dom_root ? dom_list_for(g_dom_root->first_child) : g_xmllist);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 12 || ls == 55 || ls == 36) {   /* childNodes / getElementsByTagName / selectNodes -> empty list */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, g_xmllist);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 59) {             /* get_readyState -> READYSTATE_COMPLETE */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, 4);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 60) {             /* get_parseError: none */
            u32 o = stack_arg(c, 1);
            if (o) wr32(o, 0);
            c->eax = 1;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 37) {             /* selectSingleNode(BSTR): match by name */
            u32 o = stack_arg(c, 1), qb = stack_arg(c, 2);
            char q[128];
            bstr_to_ansi(qb, q, sizeof q);
            const char *nm = q;
            while (*nm == '/' || *nm == '.') nm++;
            char *sl = strrchr(nm, '/');
            if (sl) nm = sl + 1;
            DomNode *hit = NULL;
            if (g_dom_root && *nm) {
                for (DomNode *t = g_dom_root->first_child; t; t = t->next_sib)
                    if (!strcasecmp((char *)xrc_mem + (u32)(uintptr_t)t->name, nm)) { hit = t; break; }
                if (!hit)   /* XPath-ish query: match any section named in it */
                    for (DomNode *t = g_dom_root->first_child; t && !hit; t = t->next_sib) {
                        const char *sn = (char *)xrc_mem + (u32)(uintptr_t)t->name;
                        const char *p = q;
                        while (*p) {
                            if (!strncasecmp(p, sn, strlen(sn))) { hit = t; break; }
                            p++;
                        }
                    }
            }
            if (!hit) {
                /* synthetic section so callers that only hr-check keep a
                 * valid object instead of dereferencing NULL */
                hit = dom_new();
                hit->name = dom_strdup(*nm ? nm : "section");
                if (g_dom_root) { hit->parent = g_dom_root; hit->next_sib = g_dom_root->first_child; g_dom_root->first_child = hit; }
                static unsigned qh;
                if (qh++ < 12)
                    fprintf(stderr, "mad2-dbg: selectSingleNode synth for \"%s\"\n", q);
            } else {
                static unsigned qh2;
                if (qh2++ < 12)
                    fprintf(stderr, "mad2-dbg: selectSingleNode \"%s\" -> %s\n", q,
                            (char *)xrc_mem + (u32)(uintptr_t)hit->name);
            }
            if (o) wr32(o, hit ? dom_obj_for(hit) : 0);
            c->eax = hit ? 0 : 1;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        if (ls == 7) {              /* get_nodeName -> BSTR (root/empty) */
            u32 o = stack_arg(c, 1);
            if (o) {
                char nm[64];
                u32 np = self > 0x10000 ? rd32(self + 8) : 0;
                u32 i = 0;
                while (np > 0x10000 && i < 60 && xrc_mem[np + i]) { nm[i] = (char)xrc_mem[np + i]; i++; }
                nm[i] = 0;
                wr32(o, guest_bstr(nm));
            }
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        /* DOM "no such node" getters report S_FALSE (1) with a NULL
         * out-pointer the way MSXML does, so walkers stop instead of
         * dereferencing a NULL they were told was a valid node:
         * nodeValue(8), parent(11), firstChild(13), lastChild(14),
         * prevSib(15), nextSib(16). */
        if (ls == 8 || ls == 11 || ls == 13 || ls == 14 ||
            ls == 15 || ls == 16) {
            u32 o = stack_arg(c, 1);
            if (o && o > 0x10000) wr32(o, 0);
            c->eax = 1;   /* S_FALSE */
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
        /* load(58): (self, VARIANT url, VARIANT_BOOL *ok) — VARIANT by
         * value; the BSTR lives at VARIANT+8, i.e. stack_arg 4. */
        if (ls == 58) {
            char path[256] = {0};
            u32 vt = stack_arg(c, 1) & 0xffffu;
            u32 bstr = 0;
            if (vt == 8) bstr = stack_arg(c, 4);        /* VT_BSTR */
            else if (stack_arg(c, 1) > 0x10000000u) bstr = stack_arg(c, 1);
            if (bstr) bstr_to_ansi(bstr, path, sizeof path);
            if (path[0]) dom_load_file(path);
            u32 ok = stack_arg(c, 5);
            if (ok) wr16(ok, 0xffff);
            c->eax = 0;
            c->eip = rd32(c->esp);
            c->esp += 4 + 4u * com_argc[m];
            return 1;
        }
    }
    return 0;
}
