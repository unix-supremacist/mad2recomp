"""build_mango.py BASE_DIR OUT_DIR LEVEL...: bind the unresolved mango references of Alex levels that lack the
local mango assets (the full 4083-op Player_Alex.ai / 1132-op PlayerUIController.ai were compiled with the mango
objects as external key 0x07f087a3 = undefined).

The reusable throw/HUD/audio/model objects are appended to global.bld by build_mango_global.py; each level's
undefined ext-key table entries that correspond to those objects are rewritten to glob_key(global place).
The unresolved symbols are identified by walking each script in parallel with Waterhole's identical script
(no hardcoded per-level slot addresses), so every level binds exactly the slots the original compiler meant.
Other unresolved references (climbing cameras, health HUD, ...) stay undefined as they were.
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, ASSETS
from restore_costumes import VAR_CLASSES
B, O = sys.argv[1:3]
UND = 0x7f087a3
D = {('ActorInfo', 'Alex_Anims_MangoToss'): 'Alex_Anims_MangoToss',
     ('ActorInfo', 'Mango_Thrown'): 'Mango_Thrown',
     ('ActorInfo', 'Mango_Thrown_Peng'): 'Mango_Thrown_Peng',
     ('SpriteInfo', 'UI_MangoContainer'): 'UI_MangoContainer',
     ('SpriteInfo', 'UI_MangoCounter'): 'UI_MangoCounter',
     ('SpriteInfo', 'UI_MangoSprite'): 'UI_MangoSprite',
     ('SoundInfo', 'Alex_Mango_Windup'): 'Alex_Mango_Windup',
     ('ScriptSet', 'Player_Alex_MangoToss.lvl'): 'Player_Alex_MangoToss.lvl',
     ('ValueInfo', 'Alex_MangoCount'): 'Alex_MangoCount'}


def shared(u, a):
    c = u.obj_class(a)
    return c in ASSETS or c.startswith('ig') or c in VAR_CLASSES or c.startswith('Op') or bool(u.name(a))


def walk(w, wu, e, u, a1, a2, seen, out):
    """parallel walk of Waterhole private object a1 and target private object a2"""
    if (a1, a2) in seen: return
    seen.add((a1, a2))
    if wu.obj_class(a1) != u.obj_class(a2) or wu.osize(a1) != u.osize(a2):
        raise SystemExit(f'mango: script structure differs at {wu.describe(a1)} / {u.describe(a2)}')
    li1, li2 = wu.list_info(a1), u.list_info(a2)
    if (li1 is None) != (li2 is None):
        raise SystemExit(f'mango: list structure differs at {wu.describe(a1)} / {u.describe(a2)}')
    if li1 and li1[2] == 4:
        arr1, arr2, cnt = li1[0], li2[0], li1[1]
        if cnt != li2[1]: raise SystemExit('mango: list count differs')
        for j in range(cnt):
            l1, l2 = arr1 + 4 * j, arr2 + 4 * j
            f1, f2 = wu.word(l1), u.word(l2)
            if l2 in u.fix[7] and (f2 & 0x7fffffff) < len(u.ext_keys) and u.ext_keys[f2 & 0x7fffffff] == UND:
                t1 = wu.resolve(f1) if l1 in wu.fix[6] and f1 else None
                desc = (wu.obj_class(t1), wu.name(t1)) if t1 and t1 in wu.objects else None
                if desc: out.append((f2 & 0x7fffffff, desc))
            elif l1 in wu.fix[6] and l2 in u.fix[6]:
                t1 = wu.resolve(f1) if f1 else 0; t2 = u.resolve(f2) if f2 else 0
                if t1 and t2 and t1 in wu.objects and t2 in u.objects and not shared(wu, t1) and not shared(u, t2):
                    walk(w, wu, e, u, t1, t2, seen, out)
    for off in range(4, wu.osize(a1), 4):
        l1, l2 = a1 + off, a2 + off
        if l2 in u.fix[7] and (u.word(l2) & 0x7fffffff) < len(u.ext_keys) and u.ext_keys[u.word(l2) & 0x7fffffff] == UND:
            f1 = wu.word(l1)
            t1 = wu.resolve(f1) if l1 in wu.fix[6] and f1 else None
            desc = (wu.obj_class(t1), wu.name(t1)) if t1 and t1 in wu.objects else None
            if desc: out.append((u.word(l2) & 0x7fffffff, desc))
        elif l1 in wu.fix[6] and l2 in u.fix[6]:
            f1, f2 = wu.word(l1), u.word(l2)
            t1 = wu.resolve(f1) if f1 else 0; t2 = u.resolve(f2) if f2 else 0
            if t1 and t2 and t1 in wu.objects and t2 in u.objects and not shared(wu, t1) and not shared(u, t2):
                walk(w, wu, e, u, t1, t2, seen, out)


W = Edit(f'{B}/Waterhole.level.bld'); wu = W.u
IX = json.load(open(f'{O}/global_index.json'))['mango']


def one_script(e, suffix):
    h = [a for a in e.u.find('ScriptInfo') if (e.u.name(a) or '').endswith(suffix)]
    if len(h) != 1: raise SystemExit(f'{suffix}: {len(h)} ScriptInfos')
    return h[0]


for lv in sys.argv[3:]:
    src = f'{O}/{lv}.level.bld'; e = Edit(src if os.path.exists(src) else f'{B}/{lv}.level.bld'); u = e.u
    if u.find('ValueInfo', 'Alex_MangoCount'):
        print(lv, 'already has local mango assets'); continue
    found = {}; site_count = {}
    for suffix in ('/Player_Alex.ai', '/PlayerUIController.ai'):
        si1 = one_script(W, suffix); si2 = one_script(e, suffix)
        sc1, sc2 = W.script(wu.name(si1)), e.script(u.name(si2))
        if len(sc1.ops) != len(sc2.ops):
            raise SystemExit(f'{lv} {suffix}: {len(sc2.ops)} ops, Waterhole {len(sc1.ops)}')
        out = []; seen = set()
        for pc, (o1, o2) in enumerate(zip(sc1.ops, sc2.ops)):
            walk(W, wu, e, u, o1, o2, seen, out)
    # (every REXT site using a bound index must be one of the sites the parallel walk found in these two scripts)
        idxmap = {}
        for idx, desc in out:
            if idx in idxmap and idxmap[idx] != desc:
                raise SystemExit(f'{lv} {suffix}: ext index {idx} maps to {idxmap[idx]} and {desc}')
            idxmap.setdefault(idx, desc)
            site_count[idx] = site_count.get(idx, 0) + 1
        found[suffix] = idxmap
    bind = {}; descs = set()
    for suffix, idxmap in found.items():
        for idx, desc in idxmap.items():
            if desc in D:
                key = D[desc]
                if idx in bind and bind[idx] != key:
                    raise SystemExit(f'{lv}: ext index {idx} maps to {bind[idx]} and {key}')
                bind[idx] = key; descs.add(desc)
    if descs != set(D):
        raise SystemExit(f'{lv}: missing mango references {sorted(set(D) - descs)}')
    for idx, key in bind.items():
        assert u.ext_keys[idx] == UND, (lv, idx, hex(u.ext_keys[idx]))
        total_sites = sum(1 for loc in u.fix[7] if (u.word(loc) & 0x7fffffff) == idx)
        if total_sites != site_count[idx]:
            raise SystemExit(f'{lv}: ext index {idx} ({key}) has {total_sites} sites, bound {site_count[idx]} script sites')
        e.ext_key(idx, glob_key(IX[key]))
    e.save(f'{O}/{lv}.level.bld')
    print('mango bind:', lv, 'ext indices', len(bind), 'asset slots', sorted(k for _, k in descs))
