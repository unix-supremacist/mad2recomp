#!/usr/bin/env python3
"""Restore the 5 cut Duty Free costumes inside one PC level.bld (see COSTUMES-NOTES.md).

usage: python3 -I restore_costumes.py LEVEL.bld DUTYFREE.bld OUT.bld [--only "Fruit Hat,..."] [--bottom BOTTOM_MODEL_SRC.bld]

For each costume whose character clothing script (`Includes/Clothing/scripts/Clothing_<Char>.ai`) is in the level:
1. clone the costume's ModelInfo graph (`DutyFree_MDLs/*.mdl`) from DutyFree.bld;
2. clone the shipped clothing actor (the template the shipped item's spawn block spawns, e.g. `Clothing_Alex_Foam_Hand`)
   as `Clothing_<...>` with its ModelInfo swapped for the clone;
3. deep-clone the shipped item's spawn block (IF DF var == 2 { SET checksum; OpSpawn(template) {... attach loop ...} })
   with: the DF var external key, the attach checksum literal, the item variable ("Foam Finger" -> "Fruit Hat") and
   the template swapped; then splice the clone into the script's op list in front of the shipped block (same
   layout as the PS3 script). Moto Moto's PC script has no block at all: it gets Alex's block (variables mapped by
   name) plus the per-frame "item follows target" SET line.
Checksums and block shape are the PS3 Waterhole scripts' (COSTUMES-NOTES.md)."""
import json, os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from igzappend import Level, Appender, Job  # noqa: E402

KEYS = {v: int(k) for k, v in json.load(open(os.path.join(HERE, '..', 'cheatwatch', 'key2name_all.json'))).items()}
CL = 'C:/TFB/Content/Levels/Includes/Clothing/scripts/'
MDL = 'C:/TFB/Content/Models/DutyFree_MDLs/'
# name: script, donor script (block source), shipped DF var (in donor block), new DF var, donor item var, new item var,
#       checksum, new actor name, model
COSTUMES = [
    dict(name='Fruit Hat', script='Clothing_Alex.ai', ship_df='DF_Alex_Foam_Finger', df='DF_Alex_Fruit_Hat',
         ship_var='Foam Finger', var='Fruit Hat', checksum=174287004, actor='Clothing_Alex_Fruit_Hat', model='Alex_Fruit_Hat.mdl'),
    dict(name='Swim Top', script='Clothing_Gloria.ai', ship_df='DF_Gloria_Snorkel', df='DF_Gloria_Swimwear',
         ship_var='Snorkel', var='Swim Top', checksum=-1387985195, actor='Clothing_Gloria_Swimsuit_top', model='Gloria_Swimwear.mdl'),
    # checksums as in the PS3 Clothing_Gloria.ai: top -1387985195 ('clothing - swimweartop', g_spine_03), bottom 593843567
    # ('clothing - swimwearbottom', g_pelvis). Swapped, the top sinks into her belly and the bottom pokes out of her chest.
    dict(name='Swim Bottom', script='Clothing_Gloria.ai', ship_df='DF_Gloria_Snorkel', df='DF_Gloria_Swimwear',
         ship_var='Snorkel', var='Swim Bottom', checksum=593843567, actor='Clothing_Gloria_Swimsuit_bottom',
         model='Gloria_Swimwear_Bottom.mdl', model_src='bottom'),
    dict(name='Visor Cap', script='Clothing_Marty.ai', ship_df='DF_Marty_Sunglasses', df='DF_Marty_Hat',
         ship_var='Sunglasses', var='Visor', checksum=-1103216885, actor='Clothing_Marty_Hat', model='Marty_Straw_Hat.mdl'),
    dict(name='Clockhead', script='Clothing_Melman.ai', ship_df='DF_Melman_Witchdoctor', df='DF_Melman_Clockhead',
         ship_var='Head gear', var='Head gear', checksum=1555253163, actor='Clothing_Melman_Clockhead', model='Melman_Clockhead.mdl'),
    # Moto's PC script has no block: borrow another character's single-item block (first donor script the level has)
    dict(name='Mustache', script='Clothing_MotoMoto.ai', df='DF_MotoMoto_Mustache', var='mustache', checksum=315507740,
         actor='Clothing_MotoMoto_Mustache', model='MotoMoto_Mustache.mdl',
         donors=[dict(donor='Clothing_Alex.ai', ship_df='DF_Alex_Foam_Finger', ship_var='Foam Finger',
                      var_map={'attach checksum - hat': 'attach checksum - value'}),
                 dict(donor='Clothing_Gloria.ai', ship_df='DF_Gloria_Snorkel', ship_var='Snorkel',
                      var_map={'attach checksum': 'attach checksum - value'})]),
]
BRANCH_OFF = 0x24   # _branchPC of every branching op class (measured on PC Waterhole's script-dump)
BRANCH_CLASSES = {'OpPreScript', 'OpStartUp', 'OpCheckValue', 'OpShutDown', 'OpFlowBuiltInBehavior', 'OpFindSubSet', 'OpFlow',
                  'OpUserBehavior', 'OpSlideValue', 'OpFlowBehavior', 'OpControl', 'OpStartSequence', 'OpSpawn', 'OpForEach',
                  'OpFlowLoop', 'OpFindVariable', 'OpCheckReference', 'OpLoopValue', 'OpCheckMembership', 'OpCheckFOV',
                  'OpTurnTo', 'OpMoveTo'}
VAR_CLASSES = {'OpCreateVariable', 'OpCreateVariableArray'}


def var_name(L, a):
    """OpCreateVariable's _varName (the RSTR inside the object that is not the +8 op description)."""
    for off in range(0xC, L.osize(a), 4):
        s = L.str_at(a + off)
        if s is not None: return s
    return None


class Script:
    def __init__(self, L, name):
        hits = L.find('ScriptInfo', CL + name)
        if not hits: raise KeyError(name)
        if len(hits) != 1: raise ValueError(f'{name}: {len(hits)} ScriptInfos')
        self.L = L; self.si = hits[0]; self.oplist = L.ptr(self.si + 0x20)
        arr, cnt, es, raw = L.list_info(self.oplist)
        self.ops = [L.resolve(L.word(arr + i * 4)) for i in range(cnt)]
        self.opset = set(self.ops)
        # declared variables: OpCreateVariable objects reachable from the ScriptInfo's own fields/lists (2 hops)
        self.vars = {}
        seen = set(); todo = [(self.si, 0)]
        while todo:
            a, d = todo.pop()
            if a in seen: continue
            seen.add(a)
            if L.obj_class(a) in VAR_CLASSES and a not in self.opset:
                n = var_name(L, a)
                if n: self.vars.setdefault(n, a)
                continue
            if d >= 2: continue
            for off in range(0, L.osize(a), 4):
                t = L.ptr(a + off)
                if t and t in L.objects: todo.append((t, d + 1))
            li = L.list_info(a)
            if li and li[2] == 4:
                for j in range(li[1]):
                    t = L.ptr(li[0] + j * 4)
                    if t and t in L.objects: todo.append((t, d + 1))

    def cls(self, pc): return self.L.obj_class(self.ops[pc])
    def br(self, pc): return self.L.word(self.ops[pc] + BRANCH_OFF)

    def spawn_blocks(self):
        """[(start_pc, end_pc, spawn_pc)] for IF (OpCheckValue) blocks holding an OpSpawn."""
        out = []
        for pc in range(len(self.ops)):
            if self.cls(pc) == 'OpSpawn' and pc >= 2 and self.cls(pc - 2) == 'OpCheckValue':
                out.append((pc - 2, self.br(pc - 2), pc))
        return out

    def template_of(self, spawn_pc):
        lst = self.L.ptr(self.ops[spawn_pc] + 0x30)
        arr, cnt, es, raw = self.L.list_info(lst)
        return self.L.resolve(self.L.word(arr))

    def frame_set_pc(self, var):
        """pc of the per-frame 'SET [var.ext.ext] = [target.ext.ext]' line for var."""
        v = self.vars[var]
        for pc, op in enumerate(self.ops):
            if self.L.obj_class(op) != 'OpSetValue': continue
            lhs = self.L.ptr(op + 0x24)
            if lhs and any(self.L.ptr(lhs + o) == v for o in range(0, self.L.osize(lhs), 4)):
                return pc
            li = self.L.list_info(lhs) if lhs else None
            if li and li[2] == 4 and any(self.L.ptr(li[0] + j * 4) == v for j in range(li[1])):
                return pc
        return None


def main():
    args = sys.argv[1:]
    only = None; bottom_src = None
    if '--only' in args:
        i = args.index('--only'); only = set(args[i + 1].split(',')); del args[i:i + 2]
    if '--bottom' in args:
        i = args.index('--bottom'); bottom_src = args[i + 1]; del args[i:i + 2]
    lv_path, df_path, out_path = args
    u = Level(lv_path); df = Level(df_path)
    bot = Level(bottom_src) if bottom_src else None
    app = Appender(u)
    # objects shared with the rest of the level (never cloned): named assets and engine graph data
    ASSETS = {'ActorInfo', 'ScriptInfo', 'ScriptSet', 'ValueInfo', 'ModelInfo', 'SoundInfo', 'SpriteInfo', 'StringInfo',
              'CameraInfo', 'TFBBodyInfo', 'ParticleInfo', 'AnimationInfo', 'PathInfo', 'LightInfo'}
    named_cls_identity = lambda a: u.obj_class(a) in ASSETS or u.obj_class(a).startswith('ig')
    splices = {}   # script si -> (Script, [(at, [(job, src_op_addr, src_start, src_end)], extend_pcs)])
    done = []; model_jobs = {}
    for c in COSTUMES:
        if only and c['name'] not in only: continue
        try:
            dst = Script(u, c['script'])
        except KeyError:
            continue
        if c.get('donors'):
            pick = None
            for dn in c['donors']:
                try:
                    Script(u, dn['donor']); pick = dn; break
                except KeyError:
                    pass
            if pick is None:
                print(f"skip {c['name']}: no donor script ({', '.join(d['donor'] for d in c['donors'])})"); continue
            c = {**c, **pick}
        donor = Script(u, c['donor']) if c.get('donor') else dst
        if c.get('model_src') == 'bottom':
            if bot is None:
                print(f"skip {c['name']}: no --bottom model source"); continue
            msrc = bot
        else:
            msrc = df
        mh = msrc.find('ModelInfo', MDL + c['model'])
        if not mh:
            print(f"skip {c['name']}: model {c['model']} not in source"); continue
        if dst.vars.get(c['var']) is None:
            raise SystemExit(f"{c['script']}: no variable {c['var']!r}; vars={sorted(dst.vars)}")
        blocks = donor.spawn_blocks()
        if not blocks: raise SystemExit(f"{c['name']}: no spawn block in {donor.L is u and 'donor'}")
        # the donor block whose DF external is ship_df
        ship_key = KEYS[c['ship_df']]; blk = None
        for (s, e, sp) in blocks:
            keys = set()
            for a in [donor.ops[s]]:
                for off in range(0, u.osize(a), 4):
                    t = u.ptr(a + off)
                    if t and t in u.objects:
                        for o2 in range(0, u.osize(t), 4):
                            if (t + o2) in u.fix[7]: keys.add(u.ext_keys[u.word(t + o2) & 0x7fffffff])
                        li = u.list_info(t)
                        if li and li[2] == 4:
                            for j in range(li[1]):
                                if (li[0] + j * 4) in u.fix[7]: keys.add(u.ext_keys[u.word(li[0] + j * 4) & 0x7fffffff])
            if ship_key in keys: blk = (s, e, sp)
        if blk is None: raise SystemExit(f"{c['name']}: no block reading {c['ship_df']} in {c.get('donor') or c['script']}")
        s, e, sp = blk
        ship_actor = donor.template_of(sp)
        # one model job per source level, so shared shader/technique graphs are cloned once
        if id(msrc) not in model_jobs:
            model_jobs[id(msrc)] = app.add(Job(msrc, [], label='models' + (' (bottom src)' if msrc is bot else '')))
        mjob = model_jobs[id(msrc)]
        if mh[0] not in mjob.roots: mjob.roots.append(mh[0])
        ship_model = u.ptr(ship_actor + 0x144)
        def actor_boundary(a, ship_model=ship_model, mjob=mjob, mh=mh[0], ship_actor=ship_actor):
            if a == ship_model: return ('job', mjob, mh)
            if a == ship_actor: return None
            if named_cls_identity(a): return ('u', a)
            return None
        ajob = app.add(Job(u, [ship_actor], boundary=actor_boundary, renames={ship_actor: c['actor']}, label=f"{c['name']} actor"))
        block_ops = donor.ops[s:e]; block_set = set(block_ops)
        vmap = {}
        for vn, va in donor.vars.items():
            tn = c.get('var_map', {}).get(vn, vn)
            if vn == c['ship_var']: tn = c['var']
            if tn in dst.vars: vmap[va] = dst.vars[tn]
        def block_boundary(a, block_set=block_set, donor=donor, vmap=vmap, ship_actor=ship_actor, ajob=ajob):
            if a in block_set: return None
            if a == ship_actor: return ('job', ajob, ship_actor)
            if a in vmap: return ('u', vmap[a])
            cl = u.obj_class(a)
            if cl in VAR_CLASSES or a in donor.opset: return ('u', a)
            if cl.startswith('Op') and a not in block_set: return ('u', a)
            if named_cls_identity(a): return ('u', a)
            return None
        bjob = app.add(Job(u, block_ops, boundary=block_boundary, top=False,
                           ext_remap={ship_key: KEYS[c['df']]}, lit_remap={},
                           label=f"{c['name']} block"))
        bjob.want_checksum = c['checksum']; bjob.block_src = (s, e)
        ins = [(s if donor is dst else 5, bjob, s, e, [] if donor is dst else [1])]
        if donor is not dst:
            fpc = donor.frame_set_pc(c['ship_var'])
            if fpc is None: raise SystemExit(f"{c['name']}: no per-frame line for {c['ship_var']}")
            if dst.frame_set_pc(c['var']) is None:
                fop = donor.ops[fpc]
                fjob = app.add(Job(u, [fop], boundary=lambda a, f=fop, bb=block_boundary: None if a == f else bb(a),
                                   top=False, label=f"{c['name']} frame"))
                ins.append((len(dst.ops) - 1, fjob, fpc, fpc + 1, []))
        splices.setdefault(dst.si, (dst, []))[1].extend(ins)
        done.append(c['name'])
    if not done:
        print('nothing to do'); open(out_path, 'wb').write(u.d); return
    app.plan()
    # checksum literal: the block's SET <checksum var> = <lit>; find the shipped literal in the block's ValueRHSVariants
    for job in app.jobs:
        if not hasattr(job, 'want_checksum'): continue
        s, e = job.block_src
        set_op = job.roots[1]
        if u.obj_class(set_op) != 'OpSetValue': raise SystemExit(f'{job.label}: op after IF is {u.obj_class(set_op)}')
        rhs = u.ptr(set_op + 0x28)
        if u.obj_class(rhs) != 'ValueRHSVariant': raise SystemExit(f'{job.label}: SET rhs is {u.obj_class(rhs)}')
        old = struct.unpack_from('<i', u.d, rhs + 0x3C)[0]
        job.lit_remap = {old: job.want_checksum}
        print(f'[{job.label}] checksum {old} -> {job.want_checksum}; ext {len(job.ext_remap)} remap')
    # op array splices
    for si, (sc, ins) in splices.items():
        ins.sort(key=lambda x: x[0])
        def new_pc(v, cls_pc=None, sc=sc, ins=ins):
            add = 0
            for at, job, s, e, ext in ins:
                n = e - s
                if v > at or (v == at and cls_pc in ext): add += n
            return v + add
        def elems(app, sc=sc, ins=ins):
            out = []; k = 0
            for pc, op in enumerate(sc.ops):
                for at, job, s, e, ext in ins:
                    if at == pc:
                        out += [job.obj_off[o] for o in job.roots]
                out.append(op - u.sec1)
            for at, job, s, e, ext in ins:
                if at == len(sc.ops): out += [job.obj_off[o] for o in job.roots]
            return out
        ai = app.new_array(elems)
        def patch(app, sc=sc, ins=ins, ai=ai, new_pc=new_pc):
            sec = app.sec; L = sc.L
            n_new = len(sc.ops) + sum(e - s for at, job, s, e, ext in ins)
            ol = sc.oplist - L.sec1
            struct.pack_into('<I', sec, ol + 0x14, app.array_off(ai))
            struct.pack_into('<I', sec, ol + 0x08, n_new); struct.pack_into('<I', sec, ol + 0x0C, n_new)
            struct.pack_into('<I', sec, ol + 0x10, (L.word(sc.oplist + 0x10) & 0xff000000) | (n_new * 4))
            for pc, op in enumerate(sc.ops):
                if L.obj_class(op) in BRANCH_CLASSES:
                    v = L.word(op + BRANCH_OFF)
                    if v != 0xFFFFFFFF:
                        struct.pack_into('<I', sec, op - L.sec1 + BRANCH_OFF, new_pc(v, pc))
            shift = 0
            for at, job, s, e, ext in ins:   # same order as elems(): clones of one insertion follow each other
                first = at + shift; shift += e - s
                for k, o in enumerate(job.roots):
                    if L.obj_class(o) in BRANCH_CLASSES:
                        v = L.word(o + BRANCH_OFF)
                        if v != 0xFFFFFFFF:
                            if not s <= v <= e: raise SystemExit(f'{job.label}: branch {v} leaves block {s}..{e}')
                            struct.pack_into('<I', sec, job.obj_off[o] + BRANCH_OFF, v - s + first)
        app.post(patch)
    data = app.build()
    for job in app.jobs:
        if hasattr(job, 'want_checksum') and getattr(job, 'lit_hits', 0) != 1:
            raise SystemExit(f'{job.label}: checksum literal replaced {getattr(job, "lit_hits", 0)} times (want 1)')
    open(out_path, 'wb').write(data)
    print('restored:', ', '.join(done), '->', out_path, len(data))


if __name__ == '__main__':
    main()
