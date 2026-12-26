#!/usr/bin/env python3
"""Restore the cut Duty Free item "Julien Crown" (DF_Julien_Crown; see COSTUMES-NOTES.md, "Julien Crown").

usage:
  python3 -I restore_crown.py shop DUTYFREE.bld OUT.bld
      Apparel list: clone the `items += lemurLoot_item_MotoMoto_Mustache` op (placed after it, so the crown is last) for the
      unused StringInfo `lemurLoot_item_CardMatch_2` (its pak text is renamed by patch_crown_pak.py); clone the Rites Hat
      item display block for it (icon -> new SpriteInfo `Item_Icon_c_Julien_Crown` = the Fruit Hat icon with model
      Julien_Crown.mdl, added to set `Item_Icons`; cost -> the shipped `cost_c_Julien_Crown`; item var -> DF_Julien_Crown).
  python3 -I restore_crown.py level LEVEL.bld DUTYFREE.bld OUT.bld JULIEN_SCRIPT [JULIEN_SCRIPT...]
      Julien has no clothing script on any platform. Clone the level's `Clothing_MotoMoto` actor + its one-item
      `Clothing_MotoMoto.ai` script as `Clothing_Julien` / `Clothing_Julien.ai` (DF var -> DF_Julien_Crown, attach checksum ->
      'dutyfree - crown'), its item template `Clothing_MotoMoto_Mustache` as `Clothing_Julien_Crown` (model -> a clone of
      DutyFree's Julien_Crown.mdl), and splice a clone of Moto's `OpSpawn(Clothing_MotoMoto)` block into the start-up of each
      JULIEN_SCRIPT (full ScriptInfo name, e.g. "C:/TFB/Content/Levels/Wooing Gloria/Scripts/WG_Julian.ai").

Attach checksums are the engine's string hash (ps3keys.ihash) of the BoneAttachInfo name: ihash('clothing - hat') = 174287004 etc.,
checked for all 7 known nodes; ihash('dutyfree - crown') = -684330090 (node on g_head of the base Julian.mdl).
The DF_Julien_Crown external key is ihash('global.bld.1313GLOB_ASSET1313') = 0x7E51C3EE (its global top-level index; neighbours
1312 = DF_Gloria_Swimwear 0xD33386E5 and 1314 = DF_Marty_Hat 0x5EA4E9B7 match key2name_all.json)."""
import json, os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import restore_costumes as rc  # noqa: E402
from igzappend import Level, Appender, Job  # noqa: E402

KEYS = rc.KEYS
CROWN_KEY = 0x7E51C3EE
CROWN_CHECKSUM = -684330090
MUSTACHE_CHECKSUM = 315507740
ICON_SCALE = 500.0
THIS_PC = 0x28
DF_SCRIPT = 'C:/TFB/Content/Levels/DutyFree/scripts/DutyFree_master.ai'
CROWN_MDL = 'C:/TFB/Content/Models/DutyFree_MDLs/Julien_Crown.mdl'
ASSETS = {'ActorInfo', 'ScriptInfo', 'ScriptSet', 'ValueInfo', 'ModelInfo', 'SoundInfo', 'SpriteInfo', 'StringInfo',
          'CameraInfo', 'TFBBodyInfo', 'ParticleInfo', 'AnimationInfo', 'PathInfo', 'LightInfo'}


def script(L, full):
    """restore_costumes.Script for a ScriptInfo given by its full name."""
    old = rc.CL; rc.CL = ''
    try:
        return rc.Script(L, full)
    finally:
        rc.CL = old


def one(L, cls, name):
    h = L.find(cls, name)
    if len(h) != 1: raise SystemExit(f'{cls} {name!r}: {len(h)} objects')
    return h[0]


def reaches(L, a, target, depth=2):
    seen = set(); todo = [(a, 0)]
    while todo:
        x, d = todo.pop()
        if x == target: return True
        if x in seen or d > depth: continue
        seen.add(x)
        for off in range(0, L.osize(x), 4):
            t = L.ptr(x + off)
            if t and t in L.objects: todo.append((t, d + 1))
        li = L.list_info(x)
        if li and li[2] == 4:
            for j in range(li[1]):
                t = L.ptr(li[0] + j * 4)
                if t and t in L.objects: todo.append((t, d + 1))
    return False


def splice(app, u, sc, ins):
    """Insert cloned op ranges into script sc. ins: [(at, job, src_script, s, e)]; job.roots = src_script.ops[s:e].
    Branches inside a clone that point into its own range are rebased; ones leaving it are allowed only when the
    source is sc itself (they are mapped like sc's own branches)."""
    ins = sorted(ins, key=lambda x: x[0])
    def new_pc(v):
        return v + sum(e - s for at, job, src, s, e in ins if v > at)
    def own_pc(v):   # an existing op's own index: ops at or after an insertion point move
        return v + sum(e - s for at, job, src, s, e in ins if v >= at)
    def elems(app):
        out = []
        for pc, op in enumerate(sc.ops):
            for at, job, src, s, e in ins:
                if at == pc: out += [job.obj_off[o] for o in job.roots]
            out.append(op - u.sec1)
        for at, job, src, s, e in ins:
            if at == len(sc.ops): out += [job.obj_off[o] for o in job.roots]
        return out
    ai = app.new_array(elems)
    def patch(app):
        sec = app.sec; L = sc.L
        n_new = len(sc.ops) + sum(e - s for at, job, src, s, e in ins)
        ol = sc.oplist - L.sec1
        struct.pack_into('<I', sec, ol + 0x14, app.array_off(ai))
        struct.pack_into('<I', sec, ol + 0x08, n_new); struct.pack_into('<I', sec, ol + 0x0C, n_new)
        struct.pack_into('<I', sec, ol + 0x10, (L.word(sc.oplist + 0x10) & 0xff000000) | (n_new * 4))
        for pc, op in enumerate(sc.ops):
            if L.obj_class(op) in rc.BRANCH_CLASSES:
                v = L.word(op + rc.BRANCH_OFF)
                if v != 0xFFFFFFFF: struct.pack_into('<I', sec, op - L.sec1 + rc.BRANCH_OFF, new_pc(v))
            if L.obj_class(op) == 'OpUserBehavior':   # +0x28 = its own pc (thisPC); the only such field (checked on DutyFree)
                struct.pack_into('<I', sec, op - L.sec1 + THIS_PC, own_pc(pc))
        shift = 0
        for at, job, src, s, e in ins:
            first = at + shift; shift += e - s
            for k, o in enumerate(job.roots):
                if L.obj_class(o) == 'OpUserBehavior': struct.pack_into('<I', sec, job.obj_off[o] + THIS_PC, first + k)
                if L.obj_class(o) in rc.BRANCH_CLASSES:
                    v = L.word(o + rc.BRANCH_OFF)
                    if v == 0xFFFFFFFF: continue
                    if s <= v <= e: nv = v - s + first
                    elif src is sc: nv = new_pc(v)
                    else: raise SystemExit(f'{job.label}: branch {v} leaves block {s}..{e}')
                    struct.pack_into('<I', sec, job.obj_off[o] + rc.BRANCH_OFF, nv)
    app.post(patch)


def extend_set(app, u, set_obj, job, member, lst=None):
    """Append job's clone of member to ScriptSet set_obj's member list (first list object it points at, as Item_Icons),
    or to the list object lst."""
    for off in range(0, u.osize(set_obj), 4) if lst is None else ():
        t = u.ptr(set_obj + off)
        if t and t in u.objects and u.list_info(t): lst = t; break
    if lst is None: raise SystemExit(f'{u.describe(set_obj)}: no member list')
    arr, cnt, es, raw = u.list_info(lst)
    old = [u.word(arr + 4 * i) for i in range(cnt)]
    ai = app.new_array(lambda app: [u.resolve(w) - u.sec1 for w in old] + [job.obj_off[member]])
    def patch(app):
        sec = app.sec; o = lst - u.sec1; n = cnt + 1
        struct.pack_into('<I', sec, o + 0x14, app.array_off(ai))
        struct.pack_into('<I', sec, o + 0x08, n); struct.pack_into('<I', sec, o + 0x0C, n)
        struct.pack_into('<I', sec, o + 0x10, (u.word(lst + 0x10) & 0xff000000) | (n * 4))
    app.post(patch)


def shop(df_path, out_path):
    u = Level(df_path); app = Appender(u); sc = script(u, DF_SCRIPT)
    rites = one(u, 'StringInfo', 'lemurLoot_item_Alex_RitesHat')
    card2 = one(u, 'StringInfo', 'lemurLoot_item_CardMatch_2')
    must = one(u, 'StringInfo', 'lemurLoot_item_MotoMoto_Mustache')
    icon = one(u, 'SpriteInfo', 'Item_Icon_c_Alex_Fruit_Hat')
    cost_hat = one(u, 'ValueInfo', 'cost_c_Alex_Fruit_Hat'); cost_crown = one(u, 'ValueInfo', 'cost_c_Julien_Crown')
    mdl = one(u, 'ModelInfo', CROWN_MDL); icons = one(u, 'ScriptSet', 'Item_Icons')
    if any(reaches(u, op, card2) for op in sc.ops): raise SystemExit('lemurLoot_item_CardMatch_2 already used by the shop script')
    # every named non-op object is shared (e.g. PlacementReference "Item Icon": a private copy would show the crown
    # icon without hiding the previous item's)
    named = lambda a: u.obj_class(a) in ASSETS or u.obj_class(a).startswith('ig') or \
        (bool(u.name(a)) and not u.obj_class(a).startswith('Op'))
    # icon sprite
    def icon_b(a):
        if a == icon: return None
        if u.obj_class(a) == 'ModelInfo': return ('u', mdl)
        return ('u', a) if named(a) else None
    ij = app.add(Job(u, [icon], boundary=icon_b, renames={icon: 'Item_Icon_c_Julien_Crown'}, label='crown icon'))
    def icon_scale(app):   # +0x124..0x12C: icon scale (Fruit Hat 180, Mustache 250, Snorkel 300); the crown model is small
        for o in (0x124, 0x128, 0x12C): struct.pack_into('<f', app.sec, ij.obj_off[icon] + o, ICON_SCALE)
    app.post(icon_scale)
    extend_set(app, u, icons, ij, icon)
    # list add (after the Mustache add)
    adds = [pc for pc, op in enumerate(sc.ops) if u.obj_class(op) == 'OpChangeMembership' and reaches(u, op, must)]
    if len(adds) != 1: raise SystemExit(f'Mustache list add: {adds}')
    pa = adds[0]
    def op_b(a, keep):
        if a in keep: return None
        if a == rites or a == must: return ('u', card2)
        if a == icon: return ('job', ij, icon)
        if a == cost_hat: return ('u', cost_crown)
        cl = u.obj_class(a)
        if cl in rc.VAR_CLASSES or a in sc.opset or cl.startswith('Op'): return ('u', a)
        return ('u', a) if named(a) else None
    lj = app.add(Job(u, [sc.ops[pa]], boundary=lambda a: op_b(a, {sc.ops[pa]}), top=False, label='list add'))
    # display block of the Rites Hat
    disp = [pc for pc, op in enumerate(sc.ops) if u.obj_class(op) == 'OpCheckReference' and reaches(u, op, rites)]
    if len(disp) != 1: raise SystemExit(f'Rites Hat display block: {disp}')
    s = disp[0]; e = sc.br(s); blk = sc.ops[s:e]
    print(f'list add pc{pa}, display block pc{s}..{e}')
    dj = app.add(Job(u, blk, boundary=lambda a: op_b(a, set(blk)), top=False,
                     ext_remap={KEYS['DF_Alex_Fruit_Hat']: CROWN_KEY}, label='display block'))
    splice(app, u, sc, [(pa + 1, lj, sc, pa, pa + 1), (s, dj, sc, s, e)])
    app.plan(); data = app.build()
    open(out_path, 'wb').write(data); print('shop ->', out_path, len(data))


def level(lv_path, df_path, out_path, julien_scripts):
    u = Level(lv_path); df = Level(df_path); app = Appender(u)
    cloth = one(u, 'ActorInfo', 'Clothing_MotoMoto'); item = one(u, 'ActorInfo', 'Clothing_MotoMoto_Mustache')
    csc = script(u, rc.CL + 'Clothing_MotoMoto.ai')
    blocks = csc.spawn_blocks()
    if len(blocks) != 1: raise SystemExit(f'Clothing_MotoMoto.ai: {len(blocks)} spawn blocks (want the restored mustache only)')
    mh = one(df, 'ModelInfo', CROWN_MDL)
    mj = app.add(Job(df, [mh], label='crown model'))
    named = lambda a: u.obj_class(a) in ASSETS or u.obj_class(a).startswith('ig')
    item_model = u.ptr(item + 0x144)
    def item_b(a):
        if a == item: return None
        if a == item_model: return ('job', mj, mh)
        return ('u', a) if named(a) else None
    ij = app.add(Job(u, [item], boundary=item_b, renames={item: 'Clothing_Julien_Crown'}, label='crown actor'))
    def cloth_b(a):
        if a in (cloth, csc.si): return None
        if a == item: return ('job', ij, item)
        cl = u.obj_class(a)
        if cl in ASSETS or cl.startswith('ig'): return ('u', a)
        return None   # the script's ops, variables and stacks are cloned with it
    cj = app.add(Job(u, [cloth], boundary=cloth_b, renames={cloth: 'Clothing_Julien', csc.si: rc.CL + 'Clothing_Julien.ai'},
                     ext_remap={KEYS['DF_MotoMoto_Mustache']: CROWN_KEY}, lit_remap={MUSTACHE_CHECKSUM: CROWN_CHECKSUM},
                     label='Clothing_Julien'))
    # Moto's OpSpawn(Clothing_MotoMoto) block
    hits = []
    for si in u.find('ScriptInfo'):
        try:
            s2 = script(u, u.name(si))
        except Exception:
            continue
        for pc, op in enumerate(s2.ops):
            if u.obj_class(op) == 'OpSpawn' and s2.template_of(pc) == cloth: hits.append((s2, pc))
    if not hits: raise SystemExit('no OpSpawn(Clothing_MotoMoto)')
    msc, sp = hits[0]; se = msc.br(sp); blk = msc.ops[sp:se]
    print(f'spawn block {u.name(msc.si).split("/")[-1]} pc{sp}..{se}')
    # the crown node: on the base Julian.mdl only; per-level Julien models (Julian_WooingGloria.mdl, ...) share its body
    # Julian/Julian.ma (same skeleton) but list only '*root*', so they get a clone of the node
    nodes = [a for a in u.find('BoneAttachInfo') if u.name(a) == 'dutyfree - crown']
    if len(nodes) != 1: raise SystemExit(f"'dutyfree - crown' nodes: {len(nodes)}")
    node = nodes[0]; base = one(u, 'ModelInfo', 'C:/TFB/Content/Models/Julian.mdl'); nj = None
    for js in julien_scripts:
        jsc = script(u, js)
        if u.obj_class(jsc.ops[1]) != 'OpStartUp': raise SystemExit(f'{js}: pc1 is {u.obj_class(jsc.ops[1])}')
        actors = [a for a in u.find('ActorInfo') if any(u.ptr(a + o) == jsc.si for o in range(0, u.osize(a), 4))]
        if len(actors) != 1: raise SystemExit(f'{js}: run by {len(actors)} actors')
        m = u.ptr(actors[0] + 0x144); lst = u.ptr(m + 0x24)
        if u.ptr(m + 0x14) != u.ptr(base + 0x14): raise SystemExit(f'{u.name(m)}: body differs from Julian.mdl')
        arr, cnt, es, raw = u.list_info(lst)
        names = [u.name(u.resolve(u.word(arr + 4 * i))) for i in range(cnt)]
        print(f'{u.name(actors[0])}: model {u.name(m).split("/")[-1]} nodes {names}')
        if 'dutyfree - crown' not in names:
            if nj is None:
                nj = app.add(Job(u, [node], boundary=lambda a: None if a == node else ('u', a), top=False, label='crown node'))
            extend_set(app, u, None, nj, node, lst=lst)
        def sp_b(a, blk=set(blk)):
            if a in blk: return None
            if a == cloth: return ('job', cj, cloth)
            cl = u.obj_class(a)
            if cl in rc.VAR_CLASSES or a in msc.opset or cl.startswith('Op'): return ('u', a)
            return ('u', a) if named(a) else None
        sj = app.add(Job(u, blk, boundary=sp_b, top=False, label=f'spawn in {js.split("/")[-1]}'))
        splice(app, u, jsc, [(2, sj, msc, sp, se)])
    app.plan(); data = app.build()
    if getattr(cj, 'lit_hits', 0) != 1: raise SystemExit(f'checksum literal replaced {getattr(cj, "lit_hits", 0)} times')
    open(out_path, 'wb').write(data); print('level ->', out_path, len(data))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['shop'] and len(a) == 3: shop(a[1], a[2])
    elif a[:1] == ['level'] and len(a) >= 5: level(a[1], a[2], a[3], a[4:])
    else: raise SystemExit(__doc__)
