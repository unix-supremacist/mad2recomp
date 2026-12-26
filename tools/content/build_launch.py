"""build_launch.py BASE_DIR RETAIL_DIR OUT_DIR: Prepare2Launch with the plane's half in it, so that the free roam covers ground and plane without a load (LEVEL-MERGE-NOTES.md,
"One file for both launch halves"). Runs behind build_checkpoints.py, which makes both levels' free roams and their Skippers; build_global.py has the other end of Launch_Half.

The story does not use any of it: the plane's things sleep until somebody is near, and nobody gets there without Skipper."""
import glob, json, os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, '..', 'fold')]
import igs, launch_world as lw, restore_costumes as rc
from igs import Edit, Op, Ref, glob_key
from igzappend import Job, Level, top_list
from pak import Pak

F = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
# what the free roam at the plane has: the climb with its coins and rings, things to look at, the totem, Skipper, Julien. Not: rivets, slingshot targets, peppers, crowds, scenes.
KEEP = re.compile(r'^(Coin(Bronze|Silver|Gold)_\(|coin_Piece|Platform\(|Zipvine|Balance_Beam|p2l_DragonFly|Plane_Collision|Collision_Hack|Block$|BandHook$|VinePull$|Slingshot_base$|Slingshot_elevator$|Slingshoot_shooter$|'
                  r'progression_barrier|[1-4]_\w*Platform|_Player_Reset_from_Fall$|Ring|Rings_Alex_Master$|RivetStartLocation$)')
MOVED = {'Switcher': 'Switcher Plane', 'Free Roam Skipper': 'Free Roam Skipper Plane', 'KickSuitCaseStarter': 'SlingshotStarter Plane'}      # both levels have one: the plane's comes under a name of its own
NOTHING = ('ext', 0x07F087A3)      # how a level writes a reference to an actor it does not have
FAR = 700.0      # feet; the halves are 1300 apart
START = {'Travel Ground': (-5.4, -5.3, -3.2)}      # where Skipper puts you: the free roam's start below; RivetStartLocation above


def merge(ground, plane, out):
    e = Edit(ground); u = e.u; w = Level(plane); ours, theirs = lw.names(u), lw.names(w); key = {a: k for k, a in theirs.items()}
    world = lw.add_world(e, w, lambda c: c[:, 0] < -1000)
    actors = {w.name(a): a for a in w.find('ActorInfo')}; take = {actors[n] for n in MOVED} | {a for n, a in actors.items() if KEEP.match(n) and ('ActorInfo', n, 0) not in ours}
    talk = [x for x in w.find('ScriptInfo') if (w.name(x) or '').endswith('/KickSuitCaseStart.ai')]      # [Julien's, Skipper's]; Julien's leads to the slingshot here and to the suitcases below
    if len(talk) != 2 or len([x for x in u.find('ScriptInfo') if (u.name(x) or '').endswith('/KickSuitCaseStart.ai')]) != 2: raise SystemExit('talk scripts')
    gone = set()
    def edge(x):
        if x in take or x == talk[0]: return None
        if x in world.visited: return ('job', world, x)
        c, k = w.obj_class(x), key.get(x)
        if k in ours and c in lw.REUSE: return ('u', ours[k])
        if c == 'ActorInfo': gone.add(w.name(x)); return NOTHING
        return None
    name = w.name(talk[0]); j = e.app.add(Job(w, sorted(take), boundary=edge, top=True, label='plane', renames={**{actors[n]: m for n, m in MOVED.items()}, talk[0]: name[:-3] + 'Plane.ai'}))
    for a in take:
        if w.word(a + 0x128) == 0 and w.word(a + 0x12c) == 0: e.words.append(((Ref(j, a), 0x128), F(FAR)))      # awake wherever the player is: only near the plane now
    mark = e.app.add(Job(w, [actors['RivetStartLocation']], boundary=edge_marker(w, ours, key, actors['RivetStartLocation']), top=True, label='marker', renames={actors['RivetStartLocation']: 'Travel Ground'}))
    for i, v in enumerate(START['Travel Ground']): e.words.append(((Ref(mark, actors['RivetStartLocation']), 0x50 + 4 * i), F(v)))
    music = w.find('SoundInfo', '_Level_Music_up'); e.app.add(Job(w, music, boundary=edge, top=True, label='music'))
    e.save(out); print(f'{len(take)} actors of the plane; left out behind them: {len(gone)}')


def edge_marker(w, ours, key, me):
    def edge(x):
        if x == me: return None
        k = key.get(x); return ('u', ours[k]) if k in ours and w.obj_class(x) in lw.REUSE else NOTHING if w.obj_class(x) == 'ActorInfo' else None
    return edge


class One:
    """a level in which only one script of a name exists (Script() wants that)"""
    def __init__(self, u, x): self.u, self.x = u, x
    def __getattr__(self, n): return getattr(self.u, n)
    def find(self, c, *n): return [self.x] if c == 'ScriptInfo' else self.u.find(c, *n)


def travel(path, plane, index):
    e = Edit(path); u = e.u; w = Edit(plane); wu = w.u; g = Level(f'{B}/global.level.bld'); names = {}
    for i, a in enumerate(top_list(g)): names.setdefault(g.name(a) if a in g.objects else None, glob_key(i))
    K = lambda n: glob_key(index[n]) if n in index else names[n]
    skipper = [x for x in u.find('ScriptInfo') if (u.name(x) or '').endswith('/KickSuitCaseStart.ai')][-1]; sc = rc.Script(One(u, skipper), u.name(skipper))
    # Julien up there takes "Talk" within 20 feet (6.1 m) and stands 6.7 m from Skipper (8 feet): on the near side of Skipper it was Julien who answered, with a load. 12 feet: the two areas do not touch.
    julien = next(x for x in u.find('ScriptInfo') if (u.name(x) or '').endswith('/KickSuitCaseStartPlane.ai')); jl = rc.Script(One(u, julien), u.name(julien))
    far = {y for pc in (21, 29) for y in e.reach(jl.ops[pc]) if u.obj_class(y) == 'RHSValueStack' and u.word(y + 0x20) == 20}; assert len(far) == 1, far
    e.poke(far.pop() + 0x20, 12)
    low = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('_P2L_Level_MasterLower.ai'))); up = w.script(next(wu.name(a) for a in wu.find('ScriptInfo') if (wu.name(a) or '').endswith('_P2L_Level_MasterUpper.ai')))
    want = {42: 'CheckValue', 43: 'SetValue', 44: 'SetReference', 45: 'FlowBehavior', 33: 'SetBehavior', 39: 'Remove', 6: 'Control', 21: 'CheckValue'}
    for pc, c in want.items(): assert u.obj_class(sc.ops[pc]) == 'Op' + c, (pc, u.obj_class(sc.ops[pc]))
    flag = e.one('ValueInfo', 'Free Roam'); there = e.clone(flag, name='Free Roam at the Plane', top=True)
    fpc = next(pc for pc in e.pcs(low, 'OpSetValue', flag)); start = next(pc for pc in range(fpc, len(low.ops)) if u.obj_class(low.ops[pc]) == 'OpSetValue' and flag not in e.reach(low.ops[pc]))      # Free Roam = 1; start_point = 3
    set_ = lambda var, v: e.const(e.op(low.ops[fpc], {flag: var}), v); test = lambda var, v, br: e.const(e.op(sc.ops[42], {flag: var}, br=br), v)
    half = lambda v: e.const(e.op(low.ops[start], ext={K('start_point'): K('Launch_Half')}), v)
    # from the plane's script: fade in; "distance of X to Y = 0"
    def foreign(s, pc, repl=None, only=False):
        o = s.ops[pc]; repl = repl or {}
        def edge(a):
            if a in repl: r = repl[a]; return ('job', r.job, r.src) if isinstance(r, Ref) else ('u', r)
            if a != o and w.shared(a): raise SystemExit(f'{pc}: uses {wu.describe(a)}')
        return Ref(e.app.add(Job(wu, [o], boundary=edge, top=False, label=f'plane {pc}')), o)
    put = next(pc for pc in range(250, 262) if wu.obj_class(up.ops[pc]) == 'OpSetValue' and wu.find('ActorInfo', 'Skipper_Endgame')[0] in w.reach(up.ops[pc])); body = next(x for x in w.reach(up.ops[put]) if wu.obj_class(x) == 'OpControl')
    coin = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Generic_Coin.ai'))); who = [pc for pc, o in enumerate(coin.ops) if u.obj_class(o) == 'OpControl' and len(igs.ext_words(e, o)) == 2]; assert len(who) == 1, who; who = who[0]
    near = next(x for x in w.reach(up.ops[put]) if wu.obj_class(x) == 'PositionStack')
    turn = next(pc for pc in range(put, put + 4) if wu.obj_class(up.ops[pc]) == 'OpSetValue' and any(wu.obj_class(x) == 'RHSValueStack' and wu.word(x + 0x20) == 70 for x in w.reach(up.ops[pc]))); number = next(x for x in w.reach(up.ops[turn]) if wu.obj_class(x) == 'RHSValueStack' and wu.word(x + 0x20) == 70)
    cam = next(pc for pc in range(len(up.ops)) if wu.obj_class(up.ops[pc]) == 'OpReset' and wu.find('CameraInfo', 'Third Person Lazy Camera')[0] in w.reach(up.ops[pc]))
    def move(actor, facing):
        c = e.op(coin.ops[who])                                                                                # Control <first player>: the op behind it runs for the player
        o = foreign(up, put, {wu.find('ActorInfo', 'Skipper_Endgame')[0]: actor, body: c.ref}); e.words += [((Ref(o.job, near), 8), 1), ((Ref(o.job, near), 0xc), 1), ((Ref(o.job, near), 0x10), 0x80000004)]      # the actor itself, not its first way point
        f = foreign(up, turn, {body: c.ref}); e.words.append(((Ref(f.job, number), 0x20), facing))
        c.br = ('rel', 4); return [c, Op(o, None), Op(f, None), e.op(sc.ops[13]), Op(foreign(up, cam, {wu.find('CameraInfo', 'Third Person Lazy Camera')[0]: e.one('CameraInfo', 'Third Person Lazy Camera')}), None)]
    def lines(s_e, s): return [pc for pc in range(len(s.ops)) if s_e.u.obj_class(s.ops[pc]) == 'OpSetValue' and not [x for x in s_e.reach(s.ops[pc]) if s_e.u.obj_class(x) == 'OpCreateVariable'] and igs.ext_words(s_e, s.ops[pc])]
    def lit(s_e, o): return next(x for x in s_e.reach(o) if s_e.u.obj_class(x) == 'RHSValueStack' and s_e.u.word(x + 8) == 0)
    def far(n, v=None):      # a line of the plane's viewport script (distance, fog), with its own number or another
        r = foreign(vp, n)
        if v is not None: e.words.append(((Ref(r.job, lit(w, vp.ops[n])), 0x20), v))
        return Op(r, None)
    def lights():      # the ground's script sets four lights, 7 lines each: facing, tilt, 0, diffuse, ambient, specular, strength. The plane keeps those of its file
        import math; F = lambda a: struct.unpack('<f', struct.pack('<I', wu.word(a)))[0]; out = []
        for k, n in enumerate(('_worldLight1', '_worldLight2', '_worldLight3', '_causticLight')):
            a = wu.find('DirectionalLightInfo', n)[0]; at = lines(e, vg)[7 * k:7 * k + 7]; full = wu.word(a + 0x2c); assert full == 0x3f800000, n
            face, tilt = round(math.degrees(math.atan2(-F(a + 0x38), F(a + 0x30)))), round(math.degrees(math.asin(F(a + 0x54))))
            old = u.word(lit(e, vg.ops[at[6]]) + 0x20)      # a whole number or a float, like the line has it
            out += [e.const(e.op(vg.ops[pc]), v & 0xffffffff) for pc, v in zip(at, (face, tilt, 0, wu.word(a + 0x20), wu.word(a + 0x24), wu.word(a + 0x28), 1 if old < 0x1000000 else full))]
        return out
    vg = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('viewportSettings_Prep2Launch_PC.ai'))); vp = w.script(next(wu.name(a) for a in wu.find('ScriptInfo') if (wu.name(a) or '').endswith('viewportSettings_P2Lplane_PC.ai')))
    m = e.pcs(low, 'OpSetReference', e.one('SoundInfo', '_Level_Music_down'))[0]; music = lambda up_: e.op(low.ops[m], {e.one('SoundInfo', '_Level_Music_down'): e.one('SoundInfo', '_Level_Music_up')} if up_ else None)
    fade = next(pc for pc in range(len(up.ops)) if wu.obj_class(up.ops[pc]) == 'OpSlideValue' and not [x for x in w.reach(up.ops[pc]) if wu.obj_class(x) == 'OpCreateVariable'])      # viewport . fade effect . level -> 0 in half a second
    full = max(pc for pc in range(5) if u.obj_class(low.ops[pc]) == 'OpSetValue'); count = e.one('ValueInfo', 'SaveInfo_CoinListPopulating')      # while it is 1 the coin counter follows without its "coin taken" animation (PlayerUIController.ai): the other half's number is no coin. It sets it back to 0
    # itself when the number changes, so only when the two numbers differ: otherwise the next coin would come without
    ui = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/PlayerUIController.ai'))); lc = K('Level_CoinCount')
    eq = next(o for o in ui.ops if u.obj_class(o) == 'OpCheckValue' and u.word(o + 0x2c) == 1 and lc in [u.ext_keys[i] for i in igs.ext_words(e, o)] and K('Level_CoincountMax') in [u.ext_keys[i] for i in igs.ext_words(e, o)])
    def quiet():      # (5: not equal)
        o = e.op(eq, ext={lc: K('02_PrepareForLaunch_Coin_Collected'), K('Level_CoincountMax'): K('18_PrepareForLaunchPlane_Coin_Collected')}, br=('rel', 2)); e.words.append(((o.ref, 0x2c), 5)); return [o, set_(count, 1)]
    blink = lambda: [e.op(low.ops[full]), Op(foreign(up, fade), ('rel', 2)), e.op(sc.ops[13])]      # black at once, then light again
    vl = lines(w, vp); assert len(vl) == 14 and len(lines(e, vg)) == 28 and u.word(lit(e, low.ops[18]) + 0x20) == 1400 and w.u.word(lit(w, vp.ops[vl[0]]) + 0x20) == 1450
    # back below: 1400 (_P2L_Level_MasterLower.ai), no fog (what a level has that sets none: start 1, range 100, strength 0, sky 0), its lights
    view = lambda plane_: [far(n) for n in vl] + lights() if plane_ else [far(n, v) for n, v in zip(vl[:8], (1400, 1, 100, 0xffff0000, 0, 0, 0xffff0000, 0))] + [e.op(vg.ops[pc]) for pc in lines(e, vg)]
    G, P = e.one('ActorInfo', 'Travel Ground'), e.one('ActorInfo', 'RivetStartLocation')
    def go(plane_):
        return quiet() + [half(2 if plane_ else 1), set_(there, int(plane_)), music(plane_)] + view(plane_) + (move(P, 270) if plane_ else move(G, 338)) + blink()
    # "Free Roam: Plane" in the Restart list, and coming back from the slingshot: start below (start_point 21 -> 20) and go up at once, in Skipper's first look at the player
    up_ = e.clone(flag, name='Free Roam Go Up', top=True); s20 = next(pc for pc in range(12) if u.obj_class(low.ops[pc]) == 'OpCheckValue' and u.word(lit(e, low.ops[pc]) + 0x20) == 20)
    e.insert(low, s20, [e.const(e.op(low.ops[s20], br=('rel', 3)), 21), set_(up_, 1), e.const(e.op(low.ops[start]), 20)])
    assert u.obj_class(sc.ops[20]) == 'OpUserBehavior'; first = go(True); e.insert(sc, 21, [test(up_, 1, ('rel', len(first) + 3)), e.op(coin.ops[who], br=('rel', len(first) + 2)), set_(up_, 0)] + first)      # (once the player is there)
    a, b = go(True), go(False); print('travel:', len(a), len(b), 'ops')
    done = [e.op(sc.ops[33]), e.op(sc.ops[45], br=('end',))]
    e.insert(sc, 43, [test(there, 0, ('rel', len(a) + 2))] + a + [e.op(sc.ops[13], br=('rel', len(b) + 1))] + b + done)
    # His prompt says where he leads: "Get to the Plane" (a goal's text) below, "Go Down" above: the plane's level still has that one from a cut question (Level_Load_Go / Level_Load_Stay)
    ask = next(pc for pc in e.pcs(sc, 'OpChangeMembership', e.one('StringInfo', 'Prompt_O_Talk'))); says = lambda n: e.op(sc.ops[ask], {e.one('StringInfo', 'Prompt_O_Talk'): e.string(n)})
    e.insert(sc, ask, [test(there, 1, ('rel', 3)), says('Skipper Go Down'), e.op(sc.ops[13], br=('pc', ask + 1)), says('Skipper Go Up'), e.op(sc.ops[13], br=('pc', ask + 1))])
    e.insert(sc, 39, [test(flag, 1, ('rel', 2)), e.op(sc.ops[13], br=('pc', 40))])      # Skipper's arrow stays
    fall = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Reset_Simple.ai'))); mel = next(pc for pc in range(len(fall.ops)) if u.obj_class(fall.ops[pc]) == 'OpCheckReference' and e.one('ActorInfo', 'Melman') in e.reach(fall.ops[pc]))
    e.insert(fall, mel, [e.op(sc.ops[13], br=('pc', fall.br(mel)))])      # Melman comes back on the deck like everybody else, not where the riveting game had him
    wake = next(pc for pc in e.pcs(low, 'OpSetValue', e.one('ActorInfo', 'Free Roam Skipper'))); e.insert(low, wake + 1, [e.op(low.ops[wake], {e.one('ActorInfo', 'Free Roam Skipper'): e.one('ActorInfo', n)}) for n in MOVED.values()])
    # What the player has taken at the plane is gone from the start, like in its own level (SaveInfoManager.ai does this for the level's own lists). The coins are not counted again:
    # the plane's total is part of the player's money and stays as it is
    info = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/SaveInfoManager.ai'))); first, last = 2, info.br(1); assert u.obj_class(info.ops[1]) == 'OpStartUp' and u.obj_class(info.ops[last]) == 'OpShutDown'
    lists = {K('CurrentLevel_' + k): K('18_PrepareForLaunchPlane_' + k) for k in ('Coins', 'Monkeys', 'GlobalRemoves')}
    e.insert(info, first, e.ops(info, first, last, ext={**lists, K('Level_CoinCount'): K('Launch_Half')}) + [half(0)])      # (Launch_Half takes the count nobody wants and goes back to 0)
    rings = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Rings_Alex_Master.ai'))); pc = max(pc for pc in range(len(rings.ops)) if u.obj_class(rings.ops[pc]) == 'OpCheckReference' and u.ext_keys.index(K('filename_PrepareToLaunch_Plane')) in igs.ext_words(e, rings.ops[pc]))
    e.insert(rings, pc, [e.op(rings.ops[pc], ext={K('filename_PrepareToLaunch_Plane'): K('filename_PrepareToLaunch')}, br=('rel', 2)), e.op(rings.ops[pc + 1])])      # "Alex's Rings" goal: the level is called Prepare2Launch now
    e.save(path); texts_of = lambda p: [v.name(a) for v in [Level(p)] for a in v.find('StringInfo') if not (v.name(a) or '').startswith('^')]; mine, theirs = texts_of(path), texts_of(plane)
    for p in sorted(glob.glob(path.replace('.level.bld', '.*.pak'))):      # (all languages)
        k = Pak(p); q = Pak(p.replace('Prepare2Launch.', 'Prepare2Launch_Plane.')); assert mine[len(k.texts):] == ['Skipper Go Down', 'Skipper Go Up'], (p, len(k.texts), mine[len(k.texts):])
        k.texts += ['} ' + q.texts[theirs.index('Level_Load_Go')], '} ' + k.texts[mine.index('Goals_PepperGame_ingame')]]; k.save(p)
    # the slingshot stays in the plane's own file; its way back is the free roam here
    back = w.script(next(wu.name(a) for a in wu.find('ScriptInfo') if (wu.name(a) or '').endswith('/Slingshot_minigame.ai'))); up_key, low_key = K('filename_PrepareToLaunch_Plane'), K('filename_PrepareToLaunch'); at = wu.ext_keys.index(up_key)
    pc = [pc for pc in range(len(back.ops)) if wu.obj_class(back.ops[pc]) == 'OpSetReference' and at in igs.ext_words(w, back.ops[pc])]; assert len(pc) == 1, pc
    w.insert(back, pc[0] + 1, [w.op(back.ops[pc[0]], ext={up_key: low_key})]); w.save(plane)


if __name__ == '__main__':
    B, R, O = sys.argv[1:4]; idx = json.load(open(f'{O}/global_index.json')); ground, plane = f'{O}/Prepare2Launch.level.bld', f'{O}/Prepare2Launch_Plane.level.bld'
    S = 'Content/Streams/win/Prepare2Launch_Plane.bld'      # the patch copies from the plane's original level too
    json.dump([{'archive': S, 'entry': 'level.bld', 'moved': lw.moved(f'{R}/Prepare2Launch.level.bld', f'{R}/Prepare2Launch_Plane.level.bld')}], open(ground + '.also.json', 'w'))
    merge(ground, plane, ground); travel(ground, plane, idx); print('Prepare2Launch: free roam covers the plane')
