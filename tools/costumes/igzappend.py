"""Generic multi-job object-graph appender for PC level.bld (IGZ) files.

Generalises the cloner of tools/mort_waterhole/build_mort_waterhole.py:
- several jobs in one pass, each cloning the graph reachable from its roots out of a source Level (another
  level, or the target level itself) and appending it to the target's Section 1;
- a boundary callback per job decides, per reached object, whether to clone it, keep pointing at an existing
  target object, or point at an object cloned by another job;
- per-job remaps: chunk-2 external keys, the name string of chosen objects, and literal words in
  ValueRHSVariant objects;
- interior pointers (a pointer into the middle of an object, e.g. ValueRHSVariant's inline value) are kept
  relative to the cloned object;
- extra arrays (e.g. a new op array for an existing OpCodeList) and in-place word writes on existing objects.

usage (library):
    u = Level(path); app = Appender(u)
    j = app.add(Job(src, roots, boundary=fn, ...))
    app.plan()                      # traverse
    arr = app.new_array(lambda: [sec1_offsets...])   # resolved after layout
    app.post(lambda app: ...)        # in-place patches using app.off(job, src_addr) / app.array_off(arr)
    data = app.build()
"""
import bisect, collections, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'mango_uttp'))
from igz import Level, LIST_CLASSES  # noqa: E402


def align(n, a): return (n + a - 1) & ~(a - 1)


def encode_nibble(vals):
    out = bytearray(); cur = 0; have = False
    def emit(nib):
        nonlocal cur, have
        if not have:
            cur = nib & 0xf; have = True
        else:
            cur |= (nib & 0xf) << 4; out.append(cur); have = False
    prev = 0
    for v in vals:
        if v < prev + 4 or (v - prev - 4) % 4 != 0:
            raise ValueError(f'value 0x{v:X} not prev 0x{prev:X}+4+4k')
        delta = (v - prev - 4) // 4
        while True:
            nib = delta & 7; delta >>= 3
            if delta: nib |= 8
            emit(nib)
            if not delta: break
        prev = v
    if have: out.append(cur)
    return bytes(out)


def top_list(lv):
    cnt = lv.word(lv.sec1 + 0x0c); arr = lv.resolve(lv.word(lv.sec1 + 0x18))
    return [lv.resolve(lv.word(arr + i * 4)) for i in range(cnt)]


class Job:
    def __init__(self, src, roots, boundary=None, ext_remap=None, renames=None, lit_remap=None, top=True, label='', handle_data=None):
        self.handle_data = handle_data or {}   # src handle index -> replacement bytes (new size)
        self.src = src; self.roots = list(roots); self.boundary = boundary or (lambda a: None)
        self.ext_remap = ext_remap or {}; self.renames = renames or {}; self.lit_remap = lit_remap or {}
        self.top = top; self.label = label
        self.order = []; self.visited = set(); self.ptr_plan = {}; self.arrays = {}; self.blobs = {}
        self.handles = set(); self.obj_off = {}; self.arr_off = {}; self.blob_off = {}; self.handle_newidx = {}


class Appender:
    def __init__(self, u):
        self.u = u; self.jobs = []; self.extra_arrays = []; self.posts = []
        self.extra_rofs = []   # sec1 offsets of pointer slots in EXISTING objects that a post() fills (were null, not in ROFS)
        self.drop_rext = set()   # sec1 offsets of external slots (of new objects too) that a post() turns into pointers (with extra_rofs)
        self.ext_key_edit = {}   # ext-key table index -> replacement key (e.g. broken 0x7f087a3 placeholders bound to global assets)
        self.new_section_ok = False   # opt-in: no data-pool section has room for the new handles -> append a new one (flags 0xf)
        self.new_sec = None
        self.records_ok = False   # opt-in: copy lists of records as they are
        self.many = None   # opt-in ([]): the new handles go into as many new sections as they need
        self.blobs = []   # [bytes, offset]: raw data for section 1, see new_blob

    def new_blob(self, data): self.blobs.append([data, 0]); return self.blobs[-1]
    def add(self, job):
        self.jobs.append(job); return job

    # ---------------- traversal ----------------
    def _target(self, job, loc, t):
        """Plan for a pointer value t found at source location loc."""
        w = job.src
        if t in w.objects:
            b = job.boundary(t)
            if b is None:
                self._enqueue(job, t); return ('obj', job, t)
            return b
        # interior pointer into an object?
        i = bisect.bisect_right(w.obj_addrs, t) - 1
        if i >= 0:
            c = w.obj_addrs[i]
            if t < c + w.osize(c):
                b = job.boundary(c)
                if b is None:
                    self._enqueue(job, c); return ('interior', job, c, t - c)
                if b[0] == 'u':
                    return ('u', b[1] + (t - c))
                if b[0] == 'job':
                    return ('interior', b[1], b[2], t - c)
        return None

    def _enqueue(self, job, a):
        if a not in job.visited:
            job.visited.add(a); job.order.append(a); job.q.append(a)

    def plan(self):
        for job in self.jobs:
            w = job.src; job.q = collections.deque()
            for r in job.roots: self._enqueue(job, r)
            while job.q:
                a = job.q.popleft(); c = w.obj_class(a); sz = w.osize(a)
                li = w.list_info(a)
                if li is not None:
                    arr, cnt, es, raw = li
                    if cnt and (w.word(a + 0x10) & 0x7ffffff) != es * w.word(a + 0x0c):      # a list of records (igMaterialTreeNodeList: 32 bytes each, no pointers in them)
                        es = (w.word(a + 0x10) & 0x7ffffff) // w.word(a + 0x0c)
                        if not self.records_ok or any(arr <= l < arr + cnt * es for l in w.locs_sorted[bisect.bisect_left(w.locs_sorted, arr):][:1]):
                            raise ValueError(f'{w.describe(a)}: a list of records ({c}, elements bigger than 4 bytes), see LEVEL-MERGE-NOTES.md')
                    job.arrays[a] = (arr, cnt, es)
                i = bisect.bisect_left(w.locs_sorted, a)
                while i < len(w.locs_sorted) and w.locs_sorted[i] < a + sz:
                    loc = w.locs_sorted[i]; i += 1; off = loc - a
                    if c in LIST_CLASSES and off == 0x14: continue
                    if loc in w.fix[5]: continue
                    if loc in w.fix[6]:
                        raw = w.word(loc)
                        if raw == 0: job.ptr_plan[loc] = ('zero',); continue
                        t = w.resolve(raw)
                        p = self._target(job, loc, t)
                        if p is None:
                            ln = w.inline_blob_len(a, off, t)
                            if ln <= 0 or t + ln > len(w.d): raise ValueError(f'bad inline blob at {w.describe(a)}+0x{off:X}')
                            key = (t, ln); job.blobs.setdefault(key, []).append((a, off)); p = ('blob', job, key)
                        job.ptr_plan[loc] = p
                    elif loc in w.fix[0xc]:
                        job.handles.add(w.word(loc))
                if li is not None and li[2] == 4:
                    arr, cnt = li[0], li[1]
                    for j in range(cnt):
                        loc = arr + j * 4
                        if loc in w.fix[6]:
                            raw = w.word(loc)
                            if raw == 0: job.ptr_plan[loc] = ('zero',); continue
                            t = w.resolve(raw); p = self._target(job, loc, t)
                            if p is None: raise ValueError(f'array slot to non-object {w.describe(a)}[{j}]')
                            job.ptr_plan[loc] = p
                        elif loc in w.fix[0xc]:
                            job.handles.add(w.word(loc))
            print(f'[{job.label}] objects={len(job.order)} arrays={len(job.arrays)} blobs={len(job.blobs)} handles={len(job.handles)}')

    def new_array(self, elems_fn):
        """Reserve a new 4-byte pointer array; elems_fn(app) -> list of sec1 offsets (0 = null)."""
        self.extra_arrays.append({'fn': elems_fn}); return len(self.extra_arrays) - 1

    def post(self, fn): self.posts.append(fn)

    # ---------------- lookups valid after layout ----------------
    def off(self, job, src_addr): return job.obj_off[src_addr]
    def array_off(self, idx): return self.extra_arrays[idx]['off']
    def u_off(self, abs_addr): return abs_addr - self.u.sec1

    def _val(self, plan):
        k = plan[0]
        if k == 'zero': return 0
        if k == 'obj': return plan[1].obj_off[plan[2]]
        if k == 'interior': return plan[1].obj_off[plan[2]] + plan[3]
        if k == 'u': return plan[1] - self.u.sec1
        if k == 'job': return plan[1].obj_off[plan[2]]
        if k == 'blob': return plan[1].blob_off[plan[2]]
        raise ValueError(plan)

    # ---------------- build ----------------
    def build(self):
        u = self.u
        cur = align(u.sec1_size, 16)
        for job in self.jobs:
            w = job.src
            for a in job.order:
                job.obj_off[a] = cur; cur = align(cur + w.osize(a), 16)
            for a, (arr, cnt, es) in job.arrays.items():
                cur = align(cur, 8); job.arr_off[a] = cur; cur = align(cur + cnt * es, 8)
            for key in sorted(job.blobs):
                cur = align(cur, 8); job.blob_off[key] = cur; cur = align(cur + key[1], 8)
        # New memory-handle blobs (vertex/index buffers, images) go to the data-pool section (flags 0xf, like the
        # source files keep them) with the most room, so Section 1 (24-bit offsets) only grows by the object graphs.
        # TMHN ref = pool << 24 | offset, pool N = section N + 1. Fallback: Section 1 (pool 0).
        def hsize(job, hi): return len(job.handle_data[hi]) if hi in job.handle_data else job.src.handles[hi]['size']
        def hsw(job, hi):
            sw = job.src.handles[hi]['size_word']
            return (sw & ~0x07ffffff) | len(job.handle_data[hi]) if hi in job.handle_data else sw
        need = sum(align(hsize(job, hi), 16) for job in self.jobs if job.src is not u for hi in job.handles)
        cands = [(0x1000000 - ss, i) for i, (so, ss, sa, sf) in enumerate(u.sections) if i >= 2 and sf == 0xf]
        cands = [c for c in cands if c[0] > need + 0x100]
        if os.environ.get('IGZAPPEND_HANDLES_SEC1'): cands = []   # debug: keep handle data in section 1
        if self.many is not None: cands = []
        self.hsec = max(cands)[1] if cands else None
        if self.many is not None:
            hsize_ = 0x1000000
            for job in self.jobs:
                for hi in (sorted(job.handles) if job.src is not u else ()):
                    if hsize_ + hsize(job, hi) > 0xffff00: self.many.append(bytearray()); hsize_ = 0
                    hsize_ = align(hsize_, 16) + hsize(job, hi)
        elif self.hsec is None and need and self.new_section_ok:
            self.hsec = len(u.sections); self.new_sec = (0, 0, 4, 0xf)   # pool = index - 1 like every other section
        hcur = (0 if self.new_sec else align(u.sections[self.hsec][1], 16)) if self.hsec is not None else None
        new_handles = []; mk, mc = -1, 0x1000000
        for b in self.blobs: cur = align(cur, 16); b[1] = cur; cur = align(cur + len(b[0]), 16)
        for job in self.jobs:
            if job.src is u: continue
            for hi in sorted(job.handles):
                h = job.src.handles[hi]
                if h['base'] is None: raise ValueError(f'[{job.label}] handle {hi} unresolved')
                job.handle_newidx[hi] = len(u.handles) + len(new_handles)
                if self.many is not None:
                    if mc + hsize(job, hi) > 0xffff00: mk += 1; mc = 0
                    mc = align(mc, 16); new_handles.append((job, hi, hsw(job, hi), mc, hsize(job, hi), len(u.sections) + mk)); mc += hsize(job, hi)
                elif self.hsec is not None:
                    hcur = align(hcur, 16); new_handles.append((job, hi, hsw(job, hi), hcur, hsize(job, hi), self.hsec))
                    hcur = align(hcur + hsize(job, hi), 16)
                else:
                    cur = align(cur, 16); new_handles.append((job, hi, hsw(job, hi), cur, hsize(job, hi), 1))
                    cur = align(cur + hsize(job, hi), 16)
        for ea in self.extra_arrays:
            ea['elems'] = None; cur = align(cur, 16); ea['off'] = cur
        # extra arrays need their size before layout: evaluate after obj_off is known
        for ea in self.extra_arrays:
            ea['elems'] = ea['fn'](self)
        cur2 = self.extra_arrays[0]['off'] if self.extra_arrays else cur
        for ea in self.extra_arrays:
            cur2 = align(cur2, 16); ea['off'] = cur2; cur2 = align(cur2 + 4 * len(ea['elems']), 4)
        cur = max(cur, cur2)
        old_top = top_list(u); old_top_count = len(old_top)
        new_top = []
        for job in self.jobs:
            if not job.top: continue
            st = set(top_list(job.src)) if job.src is not u else set(old_top)
            for a in job.order:
                if a in st and job.src.obj_class(a) != 'ScriptInfo': new_top.append(job.obj_off[a])
        same_top = not new_top      # nothing new for it: the old list stays where it is (9 KB in the big levels, which are close to 16 MB)
        if not same_top: top_arr_off = align(cur, 16); cur = align(top_arr_off + (old_top_count + len(new_top)) * 4, 4)
        end = cur
        if end > 0x1000000: raise SystemExit(f'Section 1 too big: 0x{end:X}')
        # interning tables
        tstr_payload = u.chunks_by_type[1]['payload']; q = 0
        for _ in range(len(u.tstr)): q = tstr_payload.index(b'\0', q) + 1
        tstr_consumed = q; tstr_list = list(u.tstr); tstr_map = {s: i for i, s in enumerate(tstr_list)}; new_strings = []
        def intern_str(s):
            if s in tstr_map: return tstr_map[s]
            tstr_map[s] = len(tstr_list); tstr_list.append(s); new_strings.append(s); return tstr_map[s]
        ext_list = list(u.ext_keys)
        for i, k in self.ext_key_edit.items():
            if not (0 <= i < len(ext_list)): raise ValueError(f'ext key index {i} out of range')
            ext_list[i] = k
        ext_map = {}
        for i, k in enumerate(ext_list): ext_map.setdefault(k, i)
        new_ext = []
        def intern_ext(k):
            if k in ext_map: return ext_map[k]
            ext_map[k] = len(ext_list); ext_list.append(k); new_ext.append(k); return ext_map[k]
        cnames = list(u.class_names); csizes = list(u.class_sizes)
        c0 = u.chunks_by_type[0]; q = 0
        for _ in range(c0['count']): q = c0['payload'].index(b'\0', q) + 1
        c0_payload = bytearray(c0['payload'][:q]); csz_payload = bytearray(u.chunks_by_type[13]['payload']); new_classes = 0
        for job in self.jobs:
            for c in sorted({job.src.obj_class(a) for a in job.order}):
                if c not in cnames:
                    cnames.append(c); csizes.append(job.src.class_sizes[job.src.class_names.index(c)])
                    c0_payload += c.encode('latin1') + b'\0'; csz_payload += struct.pack('<I', csizes[-1]); new_classes += 1
        sec = bytearray(end); sec[:u.sec1_size] = u.d[u.sec1:u.sec1 + u.sec1_size]
        rvtb_n, rstr_n, rofs_n, rext_n, rmhn_n = [], [], [], [], []
        for job in self.jobs:
            w = job.src
            def ext_of(loc):
                raw = w.word(loc); key = w.ext_keys[raw & 0x7fffffff]; key = job.ext_remap.get(key, key)
                return (raw & 0x80000000) | intern_ext(key)   # keep the source's flag bit (type fields store it clear)
            def mh(loc):
                hi = w.word(loc)
                return hi if w is u else job.handle_newidx[hi]
            for a in job.order:
                c = w.obj_class(a); sz = w.osize(a); no = job.obj_off[a]
                buf = bytearray(w.d[a:a + sz]); struct.pack_into('<I', buf, 0, cnames.index(c))
                fix_offs = set()
                i = bisect.bisect_left(w.locs_sorted, a)
                while i < len(w.locs_sorted) and w.locs_sorted[i] < a + sz:
                    src = w.locs_sorted[i]; i += 1; off = src - a; fix_offs.add(off)
                    if c in LIST_CLASSES and off == 0x14: continue
                    if src in w.fix[5]: continue
                    if src in w.fix[4]:
                        s = w.str_at(src)
                        if off == 8 and a in job.renames: s = job.renames[a]
                        struct.pack_into('<I', buf, off, intern_str(s)); rstr_n.append(no + off)
                    elif src in w.fix[6] and job.ptr_plan[src][0] == 'ext':      # ('ext', key): a boundary turns the object into one of another file (key 0x07F087A3: nothing)
                        struct.pack_into('<I', buf, off, 0x80000000 | intern_ext(job.ptr_plan[src][1])); rext_n.append(no + off)
                    elif src in w.fix[6]:
                        struct.pack_into('<I', buf, off, self._val(job.ptr_plan[src])); rofs_n.append(no + off)
                    elif src in w.fix[7]:
                        struct.pack_into('<I', buf, off, ext_of(src)); rext_n.append(no + off)
                    elif src in w.fix[0xc]:
                        struct.pack_into('<I', buf, off, mh(src)); rmhn_n.append(no + off)
                if c in ('ValueRHSVariant', 'RHSValueStack') and job.lit_remap:   # literal: RHSValueStack +0x20
                    for off in range(4, sz - 3, 4):
                        if off in fix_offs: continue
                        v = struct.unpack_from('<i', buf, off)[0]
                        if v in job.lit_remap:
                            struct.pack_into('<i', buf, off, job.lit_remap[v]); job.lit_hits = getattr(job, 'lit_hits', 0) + 1
                if c in LIST_CLASSES:
                    if a in job.arrays:
                        struct.pack_into('<I', buf, 0x14, job.arr_off[a]); rofs_n.append(no + 0x14)
                    else:
                        struct.pack_into('<I', buf, 0x14, 0)
                        if (a + 0x14) in w.fix[6]: rofs_n.append(no + 0x14)
                sec[no:no + sz] = buf; rvtb_n.append(no)
            for a, (arr, cnt, es) in job.arrays.items():
                no = job.arr_off[a]
                if es not in (4,):
                    sec[no:no + cnt * es] = w.d[arr:arr + cnt * es]; continue
                for j in range(cnt):
                    src = arr + j * 4; sl = no + j * 4
                    if src in w.fix[6] and job.ptr_plan[src][0] == 'ext':
                        struct.pack_into('<I', sec, sl, 0x80000000 | intern_ext(job.ptr_plan[src][1])); rext_n.append(sl)
                    elif src in w.fix[6]:
                        struct.pack_into('<I', sec, sl, self._val(job.ptr_plan[src])); rofs_n.append(sl)
                    elif src in w.fix[4]:
                        struct.pack_into('<I', sec, sl, intern_str(w.str_at(src))); rstr_n.append(sl)
                    elif src in w.fix[7]:
                        struct.pack_into('<I', sec, sl, ext_of(src)); rext_n.append(sl)
                    elif src in w.fix[0xc]:
                        struct.pack_into('<I', sec, sl, mh(src)); rmhn_n.append(sl)
                    elif src in w.fix[5]:
                        pass
                    else:
                        struct.pack_into('<I', sec, sl, w.word(src))
            for (src, ln), no in job.blob_off.items():
                blob = bytearray(w.d[src:src + ln])
                # ValueRHSVariant literals live in the inline blob its +8 points at (just past the object)
                if job.lit_remap and any(w.obj_class(a) == 'ValueRHSVariant' for a, off in job.blobs[(src, ln)]):
                    for o in range(0, ln - 3, 4):
                        v = struct.unpack_from('<i', blob, o)[0]
                        if v in job.lit_remap: struct.pack_into('<i', blob, o, job.lit_remap[v]); job.lit_hits = getattr(job, 'lit_hits', 0) + 1
                sec[no:no + ln] = blob
        for b, off in self.blobs: sec[off:off + len(b)] = b
        hdata = None
        if self.hsec is not None:
            so, ss = (0, 0) if self.new_sec else (u.sections[self.hsec][0], u.sections[self.hsec][1])
            hdata = bytearray(u.d[so:so + ss]); hdata += b'\0' * (hcur - len(hdata))
            if len(hdata) > 0x1000000: raise SystemExit('handle section too big')
        for job, hi, sw, no, size, where in new_handles:
            h = job.src.handles[hi]
            blob = job.handle_data[hi] if hi in job.handle_data else job.src.d[h['base']:h['base'] + size]
            if where == 1: sec[no:no + size] = blob
            elif self.many is not None: m = self.many[where - len(u.sections)]; m += b'\0' * (no - len(m)); m += blob
            else: hdata[no:no + size] = blob
        for ea in self.extra_arrays:
            for j, v in enumerate(ea['elems']):
                struct.pack_into('<I', sec, ea['off'] + j * 4, v)
                if v: rofs_n.append(ea['off'] + j * 4)
        self.sec = sec
        for fn in self.posts: fn(self)
        # top-level list
        old_arr_raw = u.word(u.sec1 + 0x18); old_arr_abs = u.sec1 + old_arr_raw
        if same_top: top_arr_off = old_arr_raw
        for i in range(old_top_count): struct.pack_into('<I', sec, top_arr_off + i * 4, u.word(old_arr_abs + i * 4))
        for i, o in enumerate(new_top): struct.pack_into('<I', sec, top_arr_off + (old_top_count + i) * 4, o)
        n = old_top_count + len(new_top)
        struct.pack_into('<I', sec, 0x0c, n); struct.pack_into('<I', sec, 0x10, n)
        struct.pack_into('<I', sec, 0x14, (u.word(u.sec1 + 0x14) & 0xff000000) | (n * 4))
        struct.pack_into('<I', sec, 0x18, top_arr_off)
        raw = {}
        for ch in u.chunks:
            if ch['type'] in (4, 5, 6, 7, 0xc, 0xf): raw[ch['type']] = u.dec(ch['payload'], ch['count'])
        lo, hi_ = old_arr_raw, old_arr_raw + old_top_count * 4
        def reloc(lst):
            return [top_arr_off + (v - lo) if lo <= v < hi_ else v for v in lst]
        rofs = reloc(raw[6]) + rofs_n + [top_arr_off + (old_top_count + i) * 4 for i in range(len(new_top))]
        rofs += [o for o in self.extra_rofs if o not in set(rofs)]
        rext = [o for o in reloc(raw[7]) + rext_n if o not in self.drop_rext]; rstr = reloc(raw[4]) + rstr_n
        rvtb = list(raw[5]) + rvtb_n; rmhn = list(raw[0xc]) + rmhn_n
        for lst in (rofs, rext, rstr, rvtb, rmhn): lst.sort()
        for lst, nm in ((rofs, 'ROFS'), (rext, 'REXT'), (rstr, 'RSTR'), (rvtb, 'RVTB'), (rmhn, 'RMHN')):
            if len(set(lst)) != len(lst): raise ValueError(f'duplicate {nm} location')
        ntstr = bytearray(tstr_payload[:tstr_consumed])
        for s in new_strings: ntstr += s.encode('latin1') + b'\0'
        next_ = bytearray(u.chunks_by_type[2]['payload'])
        for i, k in self.ext_key_edit.items():
            if 4 * i + 4 > len(next_): raise ValueError(f'ext key index {i} outside chunk 2 payload')
            struct.pack_into('<I', next_, 4 * i, k)
        for k in new_ext: next_ += struct.pack('<I', k)
        ntmhn = bytearray(u.chunks_by_type[11]['payload'])
        for job, hi, sw, no, size, where in new_handles: ntmhn += struct.pack('<II', sw, ((where - 1) << 24) | no)
        payloads = {1: (bytes(ntstr), len(tstr_list)), 2: (bytes(next_), len(ext_list)), 4: (encode_nibble(rstr), len(rstr)),
                    5: (encode_nibble(rvtb), len(rvtb)), 6: (encode_nibble(rofs), len(rofs)), 7: (encode_nibble(rext), len(rext)),
                    11: (bytes(ntmhn), len(u.handles) + len(new_handles)), 12: (encode_nibble(rmhn), len(rmhn))}
        if new_classes:
            payloads[0] = (bytes(c0_payload), len(cnames)); payloads[13] = (bytes(csz_payload), len(csizes))
        print(f'append: sec1 0x{u.sec1_size:X} -> 0x{end:X}; strings +{len(new_strings)}; ext +{len(new_ext)}; handles +{len(new_handles)}'
              f' ({need} bytes -> section {self.hsec if self.hsec is not None else 1}); classes +{new_classes}; top +{len(new_top)}')
        more = {self.hsec: bytes(hdata)} if hdata is not None else {}
        for i, m in enumerate(self.many or ()): more[len(u.sections) + i] = bytes(m)
        return self._assemble(payloads, bytes(sec), more)

    def _assemble(self, payloads, sec1, more=None):
        u = self.u; d = u.d
        ctoff = struct.unpack_from('<I', d, u.sec0 + 0x14)[0]
        s0 = bytearray(d[u.sec0:u.sec0 + ctoff])
        for ch in u.chunks:
            hdr = bytearray(d[ch['off']:ch['off'] + 0x18])
            payload, count = payloads.get(ch['type'], (ch['payload'], ch['count']))
            stride = align(0x18 + len(payload), 4)
            struct.pack_into('<I', hdr, 0x0c, count); struct.pack_into('<I', hdr, 0x10, stride)
            s0 += hdr + payload + b'\0' * (stride - 0x18 - len(payload))
        sections = list(u.sections) + ([self.new_sec] if getattr(self, 'new_sec', None) else []) + [(0, 0, 4, 0xf)] * len(self.many or ())
        n = len(sections); secdata = [bytes(s0), sec1] + [d[so:so + ss] for so, ss, sa, sf in sections[2:]]
        for i, data in (more or {}).items(): secdata[i] = data
        cur = 0x10 + n * 16; offs = []
        if cur > u.sec0: raise SystemExit('section table does not fit before section 0')
        cur = u.sec0   # section 0 stays where it was (the table area up to it is header)
        for i, (so, ss, sa, sf) in enumerate(sections):
            cur = align(cur, max(sa, 4)); offs.append(cur); cur += len(secdata[i])
        sizes = [len(x) for x in secdata]
        for i in range(n - 1):
            gap = offs[i + 1] - offs[i]
            if gap > sizes[i]: sizes[i] = gap
        out = bytearray(cur); out[:0x10] = d[:0x10]
        for i, (so, ss, sa, sf) in enumerate(sections):
            struct.pack_into('<4I', out, 0x10 + i * 16, offs[i], sizes[i], sa, sf)
            out[offs[i]:offs[i] + len(secdata[i])] = secdata[i]
        return bytes(out)
