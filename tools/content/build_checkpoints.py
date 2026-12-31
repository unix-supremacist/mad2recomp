"""build_checkpoints.py BASE_DIR RETAIL_DIR OUT_DIR [LEVEL...]: checkpoints of IslandFever ("Madagascar"), Prepare2Launch, Prepare2Launch_Plane and Welcome to Africa (BraveNewWild).

- The launch levels count in one saved number, Save_Point_P2L: 0-4 below, 5-10 at the plane. Below, the level's master takes a chosen checkpoint (start_point) over at the
  start; the plane's master never looked at it. It gets the same three ops, plus the step of Alex's climb (Alex_Platforming_Pt: 0 for checkpoint 5 and 6, done after).
- One more checkpoint each, "Free Roam" (start_point FREE, at the plane FREE + 1): no goal running, the barriers open, a character switcher at the start.
  It never gets into the save: the save point is put back to an ordinary one before anything can be saved.
  IslandFever: Marty's race against Mort can be started again and leads back to the free roam (the level loads again).
Reads OUT_DIR/LEVEL when an earlier step has written it."""
import glob as files, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import igs                               # noqa: E402
from frametime import again as set_again, per_frame, plain      # noqa: E402
import restore_costumes as rc            # noqa: E402
from pak import Pak                      # noqa: E402
from igs import Edit, Op, Ref, glob_key, is_const      # noqa: E402
from igzappend import Job, Level, top_list     # noqa: E402
LOWER, UPPER = '_P2L_Level_MasterLower.ai', '_P2L_Level_MasterUpper.ai'


def script(e, end):
    n = [e.u.name(a) for a in e.u.find('ScriptInfo') if (e.u.name(a) or '').endswith(end)]
    if len(n) != 1: raise SystemExit(f'{end}: {n}')
    return e.script(n[0])


def foreign(e, w, sc, pcs, br):
    """ops of another level, copied over; globals keep their names, nothing else named may be in them"""
    out = []
    for pc, b in zip(pcs, br):
        o = sc.ops[pc]
        def edge(a):
            if a != o and w.shared(a): raise SystemExit('foreign op uses ' + w.u.describe(a))
        out.append(Op(Ref(e.app.add(Job(w.u, [o], boundary=edge, top=False, label=f'lower {pc}')), o), b))
    return out


def expect(e, sc, want):
    for pc, c in want.items():
        if e.u.obj_class(sc.ops[pc]) != 'Op' + c: raise SystemExit(f'{pc}: {e.u.obj_class(sc.ops[pc])}, not {c}')


FREE = 20
KICK, FLY, SLING = 22, 23, 24      # one section (kicking on the island and below the plane, flying, slingshot), then back to the free roam
TOTEM = {'IslandFever': (-3.4, 13.9, -9.0), 'Prepare2Launch': (-13.0, -3.0, 8.0), 'Prepare2Launch_Plane': (-1386.0, 63.0, 8.0)}      # where the character switcher stands: near the start of the free roam

JULIEN = (-1381.0, 63.0, -2.5)      # at the plane: next to the slingshot


def place(e, actor, level):
    for i, v in enumerate(TOTEM[level]): e.words.append(((actor, 0x50 + 4 * i) if isinstance(actor, Ref) else actor + 0x50 + 4 * i, struct.unpack('<I', struct.pack('<f', v))[0]))


def figure(e, src, name, at, use=()):
    """an actor out of another level; whatever this level has under the same name is used from here: assets, and the actors in use ({its name: the name here})"""
    w = Level(src); u = e.u; have = {(u.obj_class(a), u.name(a)): a for a in reversed(u.objects) if u.name(a) and u.obj_class(a) in igs.ASSETS}; a = w.find('ActorInfo', name); use = dict(use)
    if len(a) != 1: raise SystemExit(f'{src}: {len(a)} {name}')
    def edge(x):
        n, c = w.name(x), w.obj_class(x); h = have.get((c, n)) if n and c in igs.ASSETS and x != a[0] else None
        if c == 'ActorInfo' and n in use and x != a[0]: h = e.one(c, use[n])
        return ('u', h) if h else None
    job = e.app.add(Job(w, a, boundary=edge, label=name, top=True)); r = Ref(job, a[0])
    for i, v in enumerate(at): e.words.append(((r, 0x50 + 4 * i), struct.unpack('<I', struct.pack('<f', v))[0]))
    return r


def switcher(e, src, level):
    """the totem that switches characters"""
    r = figure(e, src, 'Switcher', TOTEM[level]); e.words.append(((r, 0x5c), 0x3f800000)); return r


def leave(e, sc, pc, flag, *body, end):
    """in front of pc: if flag is on, body, and over for this frame"""
    e.insert(sc, pc, if_block(flag, [*body, *end]))


def texts(level, src_level, out_dir):
    """the texts of the new StringInfos, in every language: the same ones as in src_level"""
    names = lambda p: [u.name(a) for u in [Level(p)] for a in sorted(u.find('StringInfo')) if not (u.name(a) or '').startswith('^')]
    new = names(f'{out_dir}/{level}.level.bld'); sn = names(old(src_level))
    for p in files.glob(f'{B}/{level}.*.pak') or files.glob(f'{R}/{level}.*.pak'):
        lang = p.split('.')[-2]; k = Pak(p); q = Pak(next(x for x in (f'{O}/{src_level}.{lang}.pak', f'{B}/{src_level}.{lang}.pak', f'{R}/{src_level}.{lang}.pak') if os.path.exists(x)))
        if len(q.texts) != len(sn): raise SystemExit(f'{q}: {len(q.texts)} texts for {len(sn)} names')
        add = new[len(k.texts):]; k.texts += [q.texts[sn.index(n)] for n in add]; k.save(f'{out_dir}/{level}.{lang}.pak')
    print(f'{level}: texts {add}')
_g = None


def glob(name):
    """key of an object of global.level.bld"""
    global _g
    if _g is None:
        g = Level(f'{R}/global.level.bld'); _g = {}
        for i, a in enumerate(top_list(g)): _g.setdefault(g.name(a) if a in g.objects else None, []).append(glob_key(i))
    if len(_g[name]) != 1: raise SystemExit(f'{name}: {len(_g[name])} in global')
    return _g[name][0]


def block(e, sc, *parts):
    """copies of ops: a pc, (from, to) = a block, or a finished Op"""
    out = []
    d, sc = (sc.d, sc.sc) if isinstance(sc, Shift) else (0, sc)
    for p in parts: out += [p] if isinstance(p, Op) else e.ops(sc, *((p[0] + d, p[1] + d) if isinstance(p, tuple) else (p + d, p + d + 1)))
    for o in out:
        if e.u.obj_class(o.ref.src) == 'OpFlowBehavior': o.br = ('end',)          # over for this frame (in place it may just go on to the next behaviour, which ends it too)
    return out


def if_block(test, body, els=None):
    """test is an Op (branch taken when false)"""
    test.br = ('rel', len(body) + 1) if els is None else els; return [test] + body


class Shift:
    """a script seen from its original op numbers"""
    def __init__(self, sc, d): self.sc, self.d, self.ops, self.si = sc, d, sc.ops[d:], sc.si


def more(e, o):
    """an IF "== n" becomes "> n": the title's start point can be any number, and everything behind the last checkpoint is the free roam"""
    e.words.append(((o.ref, 0x2c), 4)); return o


def fl(e, o, v):
    """the only number of a copied op, as a float"""
    u = e.u; h = [x for x in e.reach(o.ref.src) if not e.shared(x) and u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0]
    if len(h) != 1: raise SystemExit(f'fl: {len(h)} numbers')
    e.words.append(((Ref(o.ref.job, h[0]), 0x20), struct.unpack('<I', struct.pack('<f', v))[0])); return o


def sign(e, names, at, size):
    """a thing to walk up to: the football of this level with another model at another place"""
    m = lambda n: next(a for a in e.u.find('ModelInfo') if (e.u.name(a) or '').endswith(f'/{n}.mdl'))
    r = e.clone(e.one('ActorInfo', 'Pre_Soccer_Ball'), {m('Ball_Soccer'): m(names[0])}, name=names[1], top=True)
    for i, v in enumerate(at): e.words.append(((r, 0x50 + 4 * i), struct.unpack('<I', struct.pack('<f', v))[0]))
    for i in range(3): e.words.append(((r, 0x114 + 4 * i), struct.unpack('<I', struct.pack('<f', size))[0]))          # percent
    return r


def island(src, out):
    e = Edit(src); e.app.new_section_ok = True; u = e.u; sc = script(e, '_Level_Master_Photog.ai')
    d = len(sc.ops) - 1135; sc = Shift(sc, d)          # numbers below: the original level; the merged Soccer adds ops at the front
    X = lambda pc, v: e.const(e.op(sc.ops[pc]), v)
    expect(e, sc, {5: 'SetValue', 44: 'CheckValue', 45: 'SetValue', 46: 'SetValue', 80: 'CheckValue', 97: 'CheckValue', 937: 'CheckValue', 1130: 'SetValue', 1132: 'SetReference'})
    flag = e.clone(e.one('ValueInfo', 'Level Complete'), name='Free Roam', top=True); done = {e.one('ValueInfo', 'Level Complete'): flag}
    is_free = lambda: e.op(sc.ops[65], done)
    e.insert(sc.sc, d + 46, if_block(X(44, FREE), [e.op(sc.ops[5], done), X(45, 4)]))      # (4: with 0 the intro plays by itself, below 4 the coins of the steps are hidden)
    go = lambda pc, old, new: e.op(sc.ops[pc], {e.one('ActorInfo', old): e.one('ActorInfo', new)})
    # Alex in the middle of the island, everything open, the way into Marty's race
    place(e, e.one('ActorInfo', 'Switcher'), 'IslandFever')
    body = block(e, sc, 5, 1130, X(49, 0), 90, 107, (144, 146), (149, 157), 137, 138, 157, 158, 125, 126, (259, 262), 1003, go(125, 'CS_Marty_Intro_Trigger', 'Switcher'), (139, 143))
    # the race is won, the kicking (3.1) or the flying (8.1) is over: load the level again, as free roam
    level = lambda: e.op(sc.ops[1132], ext={glob('filename_PrepareToLaunch'): glob('filename_IslandFever')})
    home = lambda *first: block(e, sc, *first, 938, 1131, X(46, FREE), level(), (941, 944))
    replay = e.clone(e.one('ValueInfo', 'Level Complete'), name='Free Roam Replay', top=True); re_ = {e.one('ValueInfo', 'Level Complete'): replay}
    e.insert(sc.sc, d + 937, if_block(e.op(sc.ops[937]), if_block(is_free(), home())))
    for pc in (960, 1101): e.insert(sc.sc, d + pc, if_block(e.op(sc.ops[pc]), if_block(e.op(sc.ops[65], re_), home())))
    for pc in (629, 834): e.insert(sc.sc, d + pc, if_block(e.op(sc.ops[pc]), if_block(e.op(sc.ops[65], re_), home(pc + 1, pc + 2, pc + 7))))          # (the flying says so with "cut-scene start")
    # a football and a balloon near the switcher: whoever walks up to them starts Marty's kicking or Melman's flying again. Both need the freshly loaded level
    # (started from a running one, the kicking looks into the void), so: start_point KICK or FLY = save point 3 or 8 and a note to come back here
    for sp, save in ((KICK, 3), (FLY, 8)): e.insert(sc.sc, d + 46, if_block(X(44, sp), [e.op(sc.ops[5], re_), X(45, save)]))
    far = e.clone(e.one('ValueInfo', 'Level Complete'), name='Replay Distance', top=True)
    zip_ = script(e, 'PhotoTrigger_Success_ZipVine.ai'); expect(e, zip_, {43: 'CheckValue'}); lv = lambda n: zip_.vars[n]
    signs = [(sign(e, *x), sp) for x, sp in (((('Ball_Soccer', 'Replay_Kicking'), (9.5, 15.4, -14.5), 250), KICK), ((('Balloon_IslandFever', 'Replay_Flying'), (18.0, 16.4, -9.0), 100), FLY))]
    look = []
    for n in ('Alex', 'Marty', 'Gloria', 'Melman'):
        who = e.one('ActorInfo', n)
        for sg, sp in signs:
            near = e.op(zip_.ops[43], {lv('player'): who, lv('too far away distance'): far, e.one('ActorInfo', 'Player_Location_05'): sg}); e.words.append(((near.ref, 0x2c), 0))
            on = test(e, sc.ops[266], 0, {e.one('ActorInfo', 'Gloria'): who})
            look += if_block(near, if_block(on, block(e, sc, X(46, sp), level())))
    e.insert(sc.sc, d + 398, if_block(is_free(), look))
    first = [e.const(e.op(sc.ops[5], {e.one('ValueInfo', 'Level Complete'): far}), 8)] + [e.op(sc.ops[125], {e.one('ActorInfo', 'CS_Marty_Intro_Trigger'): x}) for x, _ in signs]
    e.insert(sc.sc, d + 80, if_block(is_free(), first + body))
    # the soccer starter puts the two screens of the pitch up as soon as it runs. In the original it runs near the pitch in a minigame only; with Soccer merged in, it always runs, and one screen stood in the way there
    kick_off = script(e, '/ActivateSoccer.ai'); expect(e, kick_off, {1: 'StartUp', 2: 'Control', 3: 'SetValue', 5: 'Control', 6: 'SetValue', 8: 'ShutDown'})
    expect(e, sc, {14: 'CheckValue'}); only = e.const(e.op(sc.ops[14], ext={glob('start_point'): glob('Minigame Launch Mode')}), 1); only.br = ('pc', 8); e.insert(kick_off, 2, [only])
    # Marty's shots with a nearly full bar were pushed towards the goal in every frame (3 times as much at 200 fps). The lines are in the untouched level file, but players of the
    # original know no ball that bends: the push is 0 now. The numbers themselves belong to other lines too, so the lines get the 0 of "swerve = 0". Flame, spin and bonus stay.
    game = script(e, '/ShootOut_Master.ai'); v = {u.tstr[u.word(x + 0x2c)]: x for x in game.vars.values()}; at = e.pcs(game, 'OpSetValue', v['swerve strength']); zero = e.pcs(game, 'OpSetValue', v['swerve'])[0]
    if len(at) != 3 or not is_const(e, u.ptr(game.ops[zero] + 0x28), 0): raise SystemExit(f'swerve: {at} {zero}')
    for pc in at: e.poke(game.ops[pc] + 0x28, u.ptr(game.ops[zero] + 0x28))
    # Also every frame, now times the frame time (60 fps stays as it was): the braking of a slide tackle and the goalkeeper's acceleration
    for end, name in (('/Soccer_NPC.ai', 'tackle speed decrease rate'), ('/Goalie.ai', 'goalie acceleration')):
        game = script(e, end); v = {u.tstr[u.word(x + 0x2c)]: x for x in game.vars.values()}[name]; at = e.pcs(game, 'OpDisplace', v)
        if len(at) != 1: raise SystemExit(f'{name}: {at}')
        per_frame(e, game.ops[at[0]])
    e.save(out); print('IslandFever: free roam')


def test(e, src_op, v, repl=None, br=None):
    """a copy of an IF as "... == v"; br: where to go when it is not"""
    o = e.op(src_op, repl, br=br); e.const(o, v); e.words.append((((o.ref), 0x2c), 1)); return o


def gates(e):
    """suitcase kicking, round 3 (a bug of the original): a leaf gate opens 10 (or 7) feet from where it is, but closes to its starting place. When the timer opens one that is open already, it ends up twice as far.
    Now a gate that is more than a foot away from its starting place counts as open and stays."""
    u = e.u; d = script(e, 'Door_R3_Moving.ai'); expect(e, d, {85: 'UserBehavior', 109: 'SetBehavior', 110: 'FlowBehavior', 176: 'SlideValue', 271: 'CheckValue', 371: 'CheckValue'})
    away = e.op(d.ops[371], {u.ptr(d.ops[371] + 0x28): u.ptr(d.ops[176] + 0x28), u.ptr(d.ops[371] + 0x30): u.ptr(d.ops[271] + 0x30)}); e.words.append(((away.ref, 0x2c), 4))      # distance to the starting place > 1
    e.insert(d, 86, if_block(away, [e.op(d.ops[109]), e.op(d.ops[110], br=('end',))]))


def lower(src, out):
    e = Edit(src); e.app.new_section_ok = True; sc = script(e, LOWER)
    expect(e, sc, {5: 'CheckValue', 7: 'SetValue', 16: 'SetValue', 17: 'CheckValue', 63: 'Spawn', 73: 'SetReference', 82: 'FlowBehavior'})
    pos = next(a for a in e.u.find('ValueInfo', 'Elevator_Position') if a in e.reach(sc.ops[16])); flag = e.clone(pos, name='Free Roam', top=True)
    # noted, and on as checkpoint 3 (everything before it is done), but Marty just stands there: no suitcases to kick
    e.insert(sc, 5, if_block(test(e, sc.ops[5], FREE), [e.op(sc.ops[16], {pos: flag}), e.const(e.op(sc.ops[7]), 3)]))
    kick = e.one('ActorInfo', 'KickSuitCaseMaster'); show = e.op(sc.ops[75], {kick: switcher(e, old('IslandFever'), 'Prepare2Launch')})
    # Julien stands where the level once had him ask for the suitcase kicking ("Talk"): checkpoint 3 with a note, and back to the free roam when it is done
    again = e.clone(pos, name='Free Roam Replay', top=True); ask = e.op(sc.ops[75], {kick: e.one('ActorInfo', 'KickSuitCaseStarter')})
    e.insert(sc, 5, if_block(test(e, sc.ops[5], KICK), [e.op(sc.ops[16], {pos: again}), e.const(e.op(sc.ops[7]), 3)]))
    end = script(e, 'P2L_End_LOWER_Level.ai'); expect(e, end, {8: 'SetReference'}); level = lambda: e.op(end.ops[8], ext={glob('filename_PrepareToLaunch_Plane'): glob('filename_PrepareToLaunch')})
    to = lambda n: [e.const(e.op(sc.ops[7]), n), level()]; on = lambda f: test(e, sc.ops[17], 1, {pos: f}); stop = lambda s, *pcs: [e.op(s.ops[pc], br=('end',) if pc == pcs[-1] else None) for pc in pcs]
    goal = script(e, '_P2L_Goal_Complete.ai'); expect(e, goal, {31: 'SetValue', 32: 'ForEach', 75: 'Remove', 76: 'FlowBuiltInBehavior'})
    # the end of the replay, without a load: the level's master starts over at its checkpoint when a goal is done, and checkpoint 3 with the free roam's note is the free roam
    e.insert(goal, 32, if_block(on(again), [e.const(e.op(goal.ops[31]), 3), e.op(sc.ops[16], {pos: flag}), e.const(e.op(sc.ops[16], {pos: again}), 0)]))
    # on the way up to the plane the climb is still to come. (Only the end film ever set it back, so a climb done by free roam or a chosen checkpoint counted for the story that came later)
    expect(e, end, {6: 'SetValue'}); e.insert(end, 6, [e.const(e.op(end.ops[6], ext={glob('Save_Point_P2L'): glob('Alex_Platforming_Pt')}), 0)])
    talk = script(e, '/KickSuitCaseStart.ai'); expect(e, talk, {42: 'SetValue', 43: 'FlowBehavior'}); leave(e, talk, 42, on(flag), *to(KICK), end=stop(talk, 43))
    e.insert(sc, 37, if_block(test(e, sc.ops[17], 1, {pos: flag}), block(e, sc, 73, (63, 73), show, ask, (81, 83))))
    gates(e)
    e.save(out); print('Prepare2Launch: free roam'); texts('Prepare2Launch', 'IslandFever', O)


def plane(src, low, out):
    e = Edit(src); e.app.new_section_ok = True; sc = script(e, UPPER); w = Edit(low); ws = script(w, LOWER)
    expect(w, ws, {5: 'CheckValue', 6: 'SetValue', 7: 'SetValue'}); expect(e, sc, {17: 'CheckValue', 24: 'SetValue', 36: 'CheckValue', 84: 'Spawn', 345: 'SetValue'})
    save, ready = e.one('ValueInfo', 'Save_Point'), e.one('ValueInfo', 'Cutscene Ready'); flag = e.clone(ready, name='Free Roam', top=True)
    # if start_point > 10 (FREE + 1 from the pause menu): Free Roam = 1, start_point = 7
    # if start_point > 0: Save_Point_P2L = start_point, climb = 0 (4 behind it: if start_point > 6), start_point = 0
    free, to7, any_, take, late, clear = foreign(e, w, ws, (5, 7, 5, 6, 5, 7), (('rel', 3), None, ('rel', 6), None, ('rel', 2), None))
    w.const(free, 10); w.const(to7, 7); w.const(late, 6); e.words += w.words          # (> 10: the title's start point can be any number)
    climb = [e.op(sc.ops[345]), e.op(sc.ops[345])]; e.const(climb[1], 4)
    e.insert(sc, 17, [free, e.op(sc.ops[24], {ready: flag}), to7, any_, take, climb[0], late, climb[1], clear])
    show = e.op(sc.ops[106], {e.one('ActorInfo', 'RivetsStarter'): switcher(e, old('Prepare2Launch'), 'Prepare2Launch_Plane')})      # (Marty comes along: this level has none)
    ask = e.op(sc.ops[106], {e.one('ActorInfo', 'RivetsStarter'): figure(e, low, 'KickSuitCaseStarter', JULIEN, {'Attention Getter': 'Attention Getter', 'Player Switcher': 'Player Switcher', 'Marty': 'Alex', 'KickSuitCaseMaster': '_Slingshot_Master'})})
    start = e.ops(sc, 98, 104, {e.one('ActorInfo', 'Melman'): e.one('ActorInfo', 'Alex')})
    # free roam: Alex on the deck; the climb with its coins stays, nobody starts the rivets
    e.insert(sc, 36, if_block(test(e, sc.ops[17], 1, {save: flag}), start + block(e, sc, 107, e.op(sc.ops[107], {e.one('ActorInfo', 'Ambo_Melman'): e.one('ActorInfo', 'RivetsStarter')}), show, ask, (91, 94), (168, 170))))
    e.save(out); slingshot(out); print('Prepare2Launch_Plane: checkpoints 5-10, free roam'); texts('Prepare2Launch_Plane', 'IslandFever', O)


def slingshot(out):
    """second pass over the plane: Julien ("Talk") starts Mort's slingshot, checkpoint 8 with a note, and it leads back to the free roam"""
    e = Edit(out); e.app.new_section_ok = True; sc = script(e, UPPER); n = next(pc for pc, o in enumerate(sc.ops) if e.u.obj_class(o) == 'OpSetValue' and e.one('ValueInfo', 'Free Roam') in e.reach(o))
    flag = e.one('ValueInfo', 'Free Roam'); again = e.clone(flag, name='Free Roam Replay', top=True); expect(e, sc, {n - 1: 'CheckValue', n: 'SetValue', n + 1: 'SetValue'})          # > 10, Free Roam = 1, start_point = 7
    on = lambda f: test(e, next(o for o in sc.ops if e.u.obj_class(o) == 'OpCheckValue' and flag in e.reach(o)), 1, {flag: f})
    level = [o for o in sc.ops if e.u.obj_class(o) == 'OpSetReference' and glob('filename_BraveNewWild') in [e.u.ext_keys[i] for i in igs.ext_words(e, o)]]; to = lambda v: [e.const(e.op(sc.ops[n + 1]), v), e.op(level[0], ext={glob('filename_BraveNewWild'): glob('filename_PrepareToLaunch_Plane')})]
    e.insert(sc, n - 1, if_block(test(e, sc.ops[n - 1], SLING), [e.op(sc.ops[n], {flag: again}), e.const(e.op(sc.ops[n + 1]), 8)]))
    game = script(e, 'Slingshot_minigame.ai'); expect(e, game, {691: 'SetValue', 718: 'FlowBehavior'}); leave(e, game, 691, on(again), *to(FREE + 1), end=[e.op(game.ops[718], br=('end',))])
    expect(e, game, {680: 'SetValue', 681: 'Flow'}); wait = e.op(game.ops[680]); one = [x for x in e.reach(game.ops[680]) if e.u.obj_class(x) == 'RHSValueStack' and e.u.word(x + 0x20) == 1]
    if len(one) != 1: raise SystemExit(f'slingshot timer: {len(one)}')
    # aiming: "pos X scaler" = stick * 0.5, then pos X - it, in every frame: half a degree per frame, 4 times as fast at 240 fps. Times the frame time.
    v = {e.u.tstr[e.u.word(x + 0x2c)]: x for x in game.vars.values()}
    for axis in 'XY':
        step, pos = v[f'pos {axis} scaler'], v[f'pos {axis}']; put = [pc for pc in e.pcs(game, 'OpSetValue', step) if pos not in e.reach(game.ops[pc])]; use = e.pcs(game, 'OpSetValue', step, pos)
        if len(put) != 1 or len(use) != 1 or not put[0] < use[0]: raise SystemExit(f'slingshot aim {axis}: {put} {use}')
        e.insert(game, use[0], [set_again(e, game.ops[put[0]], plain(e, game.ops[use[0]], 0x10))])
    e.words.append(((Ref(wait.ref.job, one[0]), 0x20), 4)); e.insert(game, 681, if_block(on(again), [wait]))          # 4 seconds, not 1: the last target's coin has to arrive before the level goes
    talk = script(e, '/KickSuitCaseStart.ai'); expect(e, talk, {42: 'SetValue', 43: 'FlowBehavior'}); leave(e, talk, 42, on(flag), *to(SLING), end=[e.op(talk.ops[43], br=('end',))])
    e.save(out)


def brave(src, out):
    """Welcome to Africa (BraveNewWild): a chosen checkpoint (start_point from the pause Restart list) goes before the saved one and before the completed level's
    checkpoint 6. The original checks Wilds_Complete after start_point and copies 6 over Save Point, so Checkpoint Select did nothing in a saved game that had
    finished the level. The order is now: saved index, Wilds_Complete = 6, chosen start_point (still reset to 0). Continue and the normal story keep 1-6."""
    e = Edit(src); e.app.new_section_ok = True; u = e.u; sc = script(e, '/ACTIVATOR_BNW.ai')
    expect(e, sc, {4: 'CheckValue', 5: 'SetValue', 6: 'CheckValue', 7: 'SetValue', 8: 'SetValue', 9: 'CheckValue', 10: 'SetValue', 11: 'SetValue'})
    ext = lambda pc: [u.ext_keys[i] for i in igs.ext_words(e, sc.ops[pc])]
    if ext(4) != [glob('Save_game_Index_BNW')] or ext(6) != [glob('start_point')] or ext(9) != [glob('Wilds_Complete')]:
        raise SystemExit(f'BraveNewWild startup: unexpected globals {ext(4)} {ext(6)} {ext(9)}')
    blk = e.ops(sc, 9, 12); blk[0].br = ('rel', 3)      # IF Wilds_Complete > 0 { Save_game_Index_BNW = 6; Save Point = 6 }; then the start_point block
    flow = next(o for o in sc.ops if u.obj_class(o) == 'OpFlow')
    e.insert(sc, 6, blk); e.insert(sc, 9, [e.op(flow, br=('pc', 12))])      # (the old Wilds_Complete block is left behind the jump)
    e.save(out); print('BraveNewWild: chosen checkpoint before completed save point')


CROSS = {'Prepare2Launch': ((-9.0, -4.6, -1.5), 'MasterLower.ai', 'filename_PrepareToLaunch', 'filename_PrepareToLaunch_Plane', KICK, FREE + 1),
         'Prepare2Launch_Plane': ((-1386.0, 63.0, 2.0), 'MasterUpper.ai', 'filename_PrepareToLaunch_Plane', 'filename_PrepareToLaunch', SLING, FREE)}


def crossing(out, level):
    """last pass over a launch level: Skipper stands in the free roam too, "Talk" to him leads to the free roam of the other half. He is Julien's actor once more, with a script of
    his own (the same one, other level and start point, "Talk" within 8 feet instead of 20: he stands near the start) and another body. (Asking for the level from outside the scripts crashes: LEVEL-MERGE-NOTES.md.)"""
    at, master, here, there, was, start = CROSS[level]
    e = Edit(out); e.app.new_section_ok = True; w = Level(out); u = e.u; sc = script(e, master); a = e.one('ActorInfo', 'KickSuitCaseStarter')
    talk = [x for x in u.find('ScriptInfo') if (u.name(x) or '').endswith('/KickSuitCaseStart.ai')]; body = [x for x in u.find('ModelInfo') if (u.name(x) or '').endswith('/Skipper_P2L.mdl')]
    if len(talk) != 1 or len(body) != 1: raise SystemExit(f'{level}: {len(talk)} talk scripts, {len(body)} Skippers')
    def edge(x):
        c = w.obj_class(x)
        if x == a or x == talk[0] or c.startswith('Op'): return None
        if c == 'ModelInfo' and w.name(x).endswith('/Julian.mdl'): return ('u', body[0])
        return ('u', x) if c in igs.ASSETS or c in rc.VAR_CLASSES or (w.name(x) and not c.startswith('ig')) else None
    r = Ref(e.app.add(Job(w, [a], boundary=edge, ext_remap={glob(here): glob(there)}, lit_remap={was: start, 20: 8}, renames={a: 'Free Roam Skipper'}, top=True, label='Skipper')), a)
    for i, v in enumerate(at): e.words.append(((r, 0x50 + 4 * i), struct.unpack('<I', struct.pack('<f', v))[0]))
    pcs = [pc for pc, o in enumerate(sc.ops) if u.obj_class(o) == 'OpSetValue' and a in e.reach(o)]; free = [pc for pc in pcs if e.one('ActorInfo', 'Switcher') in e.reach(sc.ops[pc - 1])]
    if len(free) != 1: raise SystemExit(f'{level}: Julien comes at {pcs}, in the free roam at {free}')
    e.insert(sc, free[0], [e.op(sc.ops[free[0]], {a: r})]); e.save(out); print(f'{level}: Skipper leads to the other half')


B, R, O = sys.argv[1:4]
old = lambda l: next(p for p in (f'{O}/{l}.level.bld', f'{B}/{l}.level.bld', f'{R}/{l}.level.bld') if os.path.exists(p))
do = sys.argv[4:] or ['IslandFever', 'Prepare2Launch', 'Prepare2Launch_Plane', 'BraveNewWild']
if 'IslandFever' in do: island(old('IslandFever'), f'{O}/IslandFever.level.bld')
if 'Prepare2Launch' in do: lower(old('Prepare2Launch'), f'{O}/Prepare2Launch.level.bld')
if 'Prepare2Launch_Plane' in do: plane(old('Prepare2Launch_Plane'), f'{R}/Prepare2Launch.level.bld', f'{O}/Prepare2Launch_Plane.level.bld')
if 'BraveNewWild' in do: brave(old('BraveNewWild'), f'{O}/BraveNewWild.level.bld')
for l in CROSS:
    if l in do: crossing(f'{O}/{l}.level.bld', l)
