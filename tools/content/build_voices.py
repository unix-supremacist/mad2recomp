"""build_voices.py BASE_DIR OUT_DIR: recorded lines of the game that nothing ever played, at the moments they were made for. Always on; no text, no new sound.
  golf_* / Golf_minigame   Julien's "after 3 / 6 / 9 holes" comments (sound_set_after_N_holes) at the standings of a game with several players, before the ones about the places
  DrMelman                 Julien's Win_1..5 (WH_DrMelman_Cured1..5) when a patient is cured; not at the fourth, where Win_outro (the same recording as Win_1) or the question "cure more" comes
  Waterhole, RitesOfPassage, BraveNewWild, Prepare2Launch_Plane   Alex's six "Alex Balance Beam Lines" when he is about to tip off a balance beam (only the warning sound came); at most one in 12 s, never over another line
  And two corrections in the players' scripts: Alex's tilt on a beam (beams), Gloria's charge under water with the peppers cheat (peppers).
build_voices.py B O runs behind build_framerate.py (golf); build_voices.py B O beams runs last."""
import glob, os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, is_const
B, O = sys.argv[1:3]; BEAMS = ('Waterhole', 'RitesOfPassage', 'BraveNewWild', 'Prepare2Launch_Plane')


def script(e, end): return e.script(next(e.u.name(a) for a in e.u.find('ScriptInfo') if (e.u.name(a) or '').endswith('/' + end)))
def variables(e, sc): return {e.u.tstr[e.u.word(v + 0x2c)]: v for v in sc.vars.values()}
def one(l, what):
    if len(l) != 1: raise SystemExit(f'{what}: {l}')
    return l[0]


def golf(f):
    src = f'{O}/{f}' if os.path.exists(f'{O}/{f}') else f'{B}/{f}'; e = Edit(src); u = e.u; sc = script(e, 'golfBall_havok.ai'); V = variables(e, sc); cls = [u.obj_class(o)[2:] for o in sc.ops]
    if [o for o in e.pcs(sc, 'OpSetReference', e.one('ScriptSet', 'sound_set_after_3_holes'))]: return print(f, 'done already')
    state, snd = V['state_standings_hole'], V['temp_sound']; S = lambda n: e.one('ScriptSet', n)
    third = one(e.pcs(sc, 'OpSetReference', S('sound_set_alex_3rd'), snd), 'third'); play = next(pc for pc in range(third, len(cls)) if cls[pc] == 'StartSequence' and snd in e.reach(sc.ops[pc])); after = sc.br(play)      # play it, "Current Dialogue" = it
    second = one(e.pcs(sc, 'OpSetReference', S('sound_set_alex_2nd'), snd), 'second'); wait = second - 2; assert cls[wait] == 'CheckValue' and snd in e.reach(sc.ops[wait])                 # state 4: IF nothing is being said
    hole = [pc for pc in e.pcs(sc, 'OpCheckValue', e.one('ValueInfo', 'Current_Hole')) if pc < third and is_const(e, u.ptr(sc.ops[pc] + 0x30), 3) and cls[pc + 1] == 'SetValue' and cls[pc + 2] == 'Flow'][-1]
    inc = next(pc for pc in range(hole, third) if cls[pc] == 'IncValue'); assert state in e.reach(sc.ops[inc]) and third - hole < 60, (hole, inc, third)
    at = [hole + 1, hole + 4, hole + 7]; assert [is_const(e, u.ptr(sc.ops[a - 1] + 0x30), n) for a, n in zip(at, (3, 6, 9))] == [True] * 3 and all(cls[a] == 'SetValue' for a in at)
    three = third - 2; assert cls[three] == 'CheckValue' and sc.br(three) == after, (three, after, sc.br(three))             # state 3: IF three players
    for a, n in zip(at, (3, 6, 9)):
        e.insert(sc, a, [e.op(sc.ops[third], {S('sound_set_alex_3rd'): S(f'sound_set_after_{n}_holes')})] + e.ops(sc, play, after))
    e.insert(sc, three, [e.op(sc.ops[wait], br=('pc', after + 1))]); assert cls[after] == 'IncValue' and cls[after + 1] == 'Flow'
    e.save(f'{O}/{f}'); print(f, 'standings comments at', at, 'wait', three)


def clinic(f='DrMelman.level.bld'):
    e = Edit(f'{B}/{f}'); u = e.u; sc = script(e, 'DR_MEL_UI_controls.ai'); V = variables(e, sc); cls = [u.obj_class(o)[2:] for o in sc.ops]; S = lambda n: e.one('SoundInfo', n)
    said, toggle, level = V['Current_Julian_Dialogue'], V['Julian Dialogue Toggle'], e.one('ValueInfo', 'Game Level')
    lose = one(e.pcs(sc, 'OpStartSequence', S('Lose_1')), 'lose'); end = sc.br(lose); head = lose - 7; assert cls[head:lose] == ['CheckValue', 'SetValue', 'Control', 'StartSequence', 'Flow', 'Flow', 'CheckValue'], cls[head:lose]      # IF commentary { toggle = 1; Julien talks; ...
    play = [e.ops(sc, lose, end, repl={S('Lose_1'): S(f'Win_{n}')}) for n in (2, 3, 4, 5, 1, 2, 3, 4, 5)]
    for p in play: assert u.obj_class(p[2].ref.src)[2:] == 'IncValue'; del p[2]; p[0].br = ('rel', len(p))                      # (that was the counter of the lose lines)
    up = one([pc for pc in e.pcs(sc, 'OpIncValue', level)], 'level up'); eq = one([pc for pc in e.pcs(sc, 'OpCheckValue', level) if is_const(e, u.ptr(sc.ops[pc] + 0x30), 4) and cls[pc + 1] == 'SetValue' and pc < up][-1:], 'level check')
    body = []
    for k, p in zip((1, 2, 3, 5, 6, 7, 8, 9, 10), play): body += [e.const(e.op(sc.ops[eq], br=('rel', len(p) + 1)), k)] + p
    talk = e.ops(sc, head, lose - 1); assert u.word(sc.ops[eq] + 0x2c) == 1
    done = one([pc for pc in e.pcs(sc, 'OpSetValue', e.one('SpriteInfo', 'Patient Cured')) if pc > end and cls[pc - 1] == 'CheckValue' and cls[pc - 2] == 'UserBehavior'], 'next patient'); quiet = next(pc for pc in e.pcs(sc, 'OpCheckValue', said) if cls[pc + 1] == 'SetValue' and toggle in e.reach(sc.ops[pc + 1]))
    # IF commentary and not the fourth { Julien says the line }; the next patient (and his line) waits until he is done
    n = len(talk) + len(body); talk[0].br = ('rel', n + 1); four = e.const(e.op(sc.ops[eq], br=('rel', n + 1)), 4); e.words.append(((four.ref, 0x2c), 5))
    talk[0:1] = [talk[0], four]; talk[1].br = ('rel', n)
    e.insert(sc, up + 1, talk + body); e.insert(sc, done, [e.op(sc.ops[quiet], br=('pc', sc.br(done - 1)))])
    e.save(f'{O}/{f}'); print('clinic: cured', up + 1, 'waits', done, 'next', sc.br(done - 1))



def beams(l):
    f = f'{O}/{l}.level.bld'; e = Edit(f); u = e.u; sc = script(e, 'Player_Alex.ai'); V = variables(e, sc); cls = [u.obj_class(o)[2:] for o in sc.ops]; S = lambda n: e.one('ScriptSet', n)
    if e.pcs(sc, 'OpSetReference', S('Alex Balance Beam Lines')): return print(l, 'done already')
    danger = one(e.pcs(sc, 'OpStartSequence', e.one('SoundInfo', 'Alex_BalanceBeam_DangerZone')), 'danger')
    early = one([pc for pc in e.pcs(sc, 'OpCheckValue', V['idle comment next time']) if cls[pc + 1] == 'Flow'], 'clock'); pick = one([pc for pc in e.pcs(sc, 'OpSetReference', V['sound scratch'], S('Alex Idle Lines Available'))], 'pick')
    busy = early - 3; after = one(e.pcs(sc, 'OpSetValue', V['idle comment next time'])[-1:], 'next'); assert cls[busy] == 'CheckReference' and cls[pick:after + 1] == ['SetReference', 'ChangeMembership', 'StartSequence', 'SetReference', 'Flow', 'SetReference', 'SetValue'], cls[busy:after + 1]
    clock = e.value('Beam_Line_Time', 0, src=next(a for a in u.find('ValueInfo') if u.name(a)))
    say = e.ops(sc, pick + 2, pick + 5); say[0].br = ('rel', 3)
    body = [e.op(sc.ops[early], {V['idle comment next time']: clock}, br=('rel', 2)), None, e.op(sc.ops[pick], {S('Alex Idle Lines Available'): S('Alex Balance Beam Lines')}), *say,
            e.op(sc.ops[after - 1]), e.op(sc.ops[after], {V['idle comment next time']: clock}, lit={60: 12} if lit_of(e, sc.ops[after]) == [60] else {0x42700000: 0x41400000})]
    body[1] = e.op(sc.ops[early + 1], br=('rel', len(body) - 1))
    # his tilt while he walks grew by a fixed step in every frame: 3 times as fast at 200 fps as at 60. "step = step * framerate ratio" (the script's own: frame time / 0.017) behind it
    tilt = one([pc for pc in e.pcs(sc, 'OpSetValue', V['math scratch 3'], V['math scratch 2']) if u.word(rhs(u, sc.ops[pc]) + 0xc) == 2 and V['math scratch 4'] not in e.reach(sc.ops[pc])], 'product')
    lean = one([pc for pc in e.pcs(sc, 'OpSetValue', V['math scratch 3'], V['math scratch']) if tilt - 20 < pc < tilt and u.word(rhs(u, sc.ops[pc]) + 0xc) == 0], 'tilt'); assert cls[lean + 1] == 'Flow' and cls[lean - 1] == 'SetValue'
    e.insert(sc, lean + 1, [e.op(sc.ops[tilt], {V['math scratch 2']: V['framerate ratio']})])
    e.insert(sc, danger, [e.op(sc.ops[busy], br=('rel', len(body) + 1))] + body); e.save(f); print(l, 'beam lines at', danger, busy, early, pick, after)


def peppers(l):
    """Gloria under water with the peppers cheat: the charge took the direction of the last pepper she ate, if that one leads to another. A charge from the cheat (got pepper still 0) forgets that pepper first."""
    f = f'{O}/{l}.level.bld'; e = Edit(f); u = e.u; sc = script(e, 'Player_Gloria.ai'); V = variables(e, sc); cls = [u.obj_class(o)[2:] for o in sc.ops]; got, last = V['got pepper'], V['pepper charge pepper']
    at = one([pc for pc in e.pcs(sc, 'OpSetValue', got) if cls[pc - 1] == 'Flow' and cls[pc + 1] == 'FlowBuiltInBehavior' and is_const(e, u.ptr(sc.ops[pc] + 0x28), 1)], 'cheat charge')
    if e.pcs(sc, 'OpSetReference', last): return print(l, 'peppers done already')
    none = one([pc for pc in e.pcs(sc, 'OpSetReference', V['chained pepper activator']) if cls[pc - 1] != 'FindVariable'][:1], 'no pepper'); zero = one([pc for pc in e.pcs(sc, 'OpCheckValue', V['pepper charge time']) if u.word(sc.ops[pc] + 0x2c) == 1 and is_const(e, u.ptr(sc.ops[pc] + 0x30), 0)][:1], 'is 0')
    e.insert(sc, at, [e.op(sc.ops[zero], {V['pepper charge time']: got}, br=('rel', 2)), e.op(sc.ops[none], {V['chained pepper activator']: last})]); e.save(f); print(l, 'cheat charge at', at)


def rhs(u, op): return next(p for o in range(0x28, u.osize(op), 4) for p in [u.ptr(op + o)] if p in u.objects and u.obj_class(p) == 'ValueRHSVariant')
def lit_of(e, op): return [v for v in (e.u.word(x + 0x20) for x in e.reach(op) if e.u.obj_class(x) == 'RHSValueStack' and e.u.word(x + 8) == 0) if v]


if sys.argv[3:] == ['beams']:
    for l in BEAMS:
        if os.path.exists(f'{O}/{l}.level.bld'): beams(l)
    for l in ('Watercaves', 'Waterhole', 'IslandFever'):
        if not os.path.exists(f'{O}/{l}.level.bld') and os.path.exists(f'{B}/{l}.level.bld'): shutil.copy(f'{B}/{l}.level.bld', O)
        if os.path.exists(f'{O}/{l}.level.bld'): peppers(l)
    sys.exit()
if os.path.exists(f'{B}/DrMelman.level.bld'): clinic()
for p in sorted(glob.glob(f'{B}/golf_*.level.bld') + glob.glob(f'{B}/Golf_minigame.level.bld')): golf(os.path.basename(p))
