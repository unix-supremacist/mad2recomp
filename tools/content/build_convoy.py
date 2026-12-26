#!/usr/bin/env python3
"""Convoy Chase, free roam: drive around without the trucks and without the rocks that close the other roads. Nothing to win or lose, nothing is saved; a jeep that lies on its side
is put back on its wheels where it last drove. The chase is one script, Jeepchase_Control_Script.ai.
How the level starts (start_point): 1 monkey hunt, 2 chase, 20 free roam ("Restart" list, the jeep in Waterhole); 3 and 4 hunt and chase out of the free roam, which lead back there.
0: as it was started the last time, if that was this level too (Restart; Convoy_Mode, build_global.py), else the story: the chase until it is won, then the free roam (the game: the hunt, and the
chase again once all monkeys are caught). In the free roam Y starts the hunt, or the chase when there are no monkeys left.
usage: build_convoy.py BASE_DIR OUT_DIR      (OUT_DIR/ConvoyChase.level.bld if build_hats.py has made one)
       build_convoy.py BASE_DIR OUT_DIR jeep      the jeep in Waterhole: "Free Roam" beside "Drive" """
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, ext_words, glob_key
from igzappend import Level, top_list

B, O = sys.argv[1:3]
g = Level(f'{O}/global.level.bld'); at_ = {g.name(a): i for i, a in enumerate(top_list(g)) if a in g.objects}; K = lambda n: glob_key(at_[n])
def script(e, end): return e.script(next(e.u.name(a) for a in e.u.find('ScriptInfo') if (e.u.name(a) or '').endswith('/' + end)))
def rel(e, o, r): e.words.append(((o.ref, 0x2c), r)); return o      # 0 <=, 1 ==, 2 >=, 3 <, 4 >, 5 !=

def text(e, add, value): o = e.op(add); e.poke((o.ref, 0x2c), value); return o      # LIST += value

def jeep():
    p = f'{O}/Waterhole.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/Waterhole.level.bld'); u = e.u; sc = script(e, 'Transition_Jeep.ai'); ops = sc.ops
    if any(K('Pause_Level_Free') in [u.ext_keys[w] for w in ext_words(e, o)] for o in ops): raise SystemExit('Waterhole: the jeep has its free roam already')
    drive, stay = e.one('StringInfo', 'Prompt_Drive'), e.one('StringInfo', 'Stay'); add = e.pc1(sc, 'OpChangeMembership', drive); sel = e.pc1(sc, 'OpCheckReference', drive); back = next(pc for pc in e.pcs(sc, 'OpCheckReference') if pc > sel + 7)
    go = next(pc for pc in range(sel, sel + 4) if u.obj_class(ops[pc]) == 'OpSetValue'); assert [u.obj_class(ops[pc])[2:] for pc in range(sel, sel + 4)] == ['CheckReference', 'Remove', 'SetValue', 'Flow'] and e.pc1(sc, 'OpChangeMembership', stay) == add + 1
    assert K('Menu_BACK_STRING') in [u.ext_keys[w] for w in ext_words(e, ops[back])]      # this one compares with a text of global: copied for "Free Roam"
    begin = next(pc for pc in e.pcs(sc, 'OpSetValue') if K('Jeep_Complete') in [u.ext_keys[w] for w in ext_words(e, ops[pc])])
    point = lambda n: e.const(e.op(ops[begin], ext={K('Jeep_Complete'): K('start_point')}), n)
    caught = next(pc for pc in e.pcs(sc, 'OpCheckValue') if K('Jeep_Save_State') in [u.ext_keys[w] for w in ext_words(e, ops[pc])])      # == 1
    # the list: Drive, Free Roam, Stay
    e.insert(sc, add + 1, [text(e, ops[add], e.clone(u.ptr(ops[back] + 0x30), ext={K('Menu_BACK_STRING'): K('Pause_Level_Free')}))])
    # Drive = as in the game: the hunt, or the chase again; free roam: start_point 20
    e.insert(sc, go, [point(1), e.op(ops[caught], br=('rel', 2)), point(2)])
    e.insert(sc, sel + 4, [e.op(ops[back], ext={K('Menu_BACK_STRING'): K('Pause_Level_Free')}, br=('rel', 5)), e.op(ops[sel + 1]), point(20), e.op(ops[go]), e.op(ops[sel + 3], br=('pc', sc.br(sel + 3)))])      # (behind the first comparison: the others use what it has read)
    e.save(p); print('Waterhole: the jeep drives into the free roam too')

if sys.argv[3:] == ['jeep']: jeep(); raise SystemExit
out = f'{O}/ConvoyChase.level.bld'
e = Edit(out if os.path.exists(out) else f'{B}/ConvoyChase.level.bld'); u = e.u
if u.find('ValueInfo', 'Free Roam'): raise SystemExit('ConvoyChase: has its free roam already')
sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Jeepchase_Control_Script.ai')))
want = {34: 'CheckValue', 35: 'SetValue', 36: 'SetValue', 137: 'CheckValue', 138: 'SetReference', 139: 'Flow', 173: 'IncValue', 228: 'SetBehavior', 230: 'FlowBehavior', 231: 'UserBehavior', 241: 'CheckValue', 242: 'FindVariable',
        258: 'SetValue', 260: 'CheckValue', 261: 'Spawn', 268: 'Flow', 310: 'SetReference', 334: 'CheckValue', 335: 'CheckValue', 337: 'CheckValue', 339: 'CheckValue', 341: 'CheckValue', 312: 'SetValue', 313: 'SetValue', 704: 'SetBehavior', 706: 'UserBehavior', 748: 'SetBehavior'}
for pc, c in want.items(): assert u.obj_class(sc.ops[pc]) == 'Op' + c, (pc, u.obj_class(sc.ops[pc]), c)
tgt = lambda pc: u.ptr(sc.ops[pc] + 0x24); assert tgt(748) == tgt(303) == tgt(554) and tgt(704) == tgt(700) != tgt(254) and tgt(228) not in (tgt(748), tgt(704))      # to the chase, to the restart after losing, to the start of the trucks

win = e.one('ValueInfo', 'Jeepchase_Win'); free = e.clone(win, name='Free Roam', top=True); how = e.clone(win, name='Convoy Start', top=True)
E = lambda pc: [u.ext_keys[w] for w in ext_words(e, sc.ops[pc])]
is_ = lambda n, br: e.const(e.op(sc.ops[37], {win: free}, br=br), n)      # IF Free Roam == n
go = lambda pc: e.op(sc.ops[139], br=('pc', pc))
# start: which of the ways above. `how` = start_point, or Convoy_Mode, or by the story; then Jeepchase_Win (1 = "after the chase": the clock and the monkeys) and Free Roam
SP, MODE, SAVED, DONE = K('start_point'), K('Convoy_Mode'), K('Jeep_Save_State'), K('Jeep_Complete'); clock = 0x946e72c8
assert E(2) == [clock] and E(13) == [DONE] and E(19) == [SAVED] and E(34) == [SP] and E(36) == [SP] and u.word(sc.ops[34] + 0x2c) == 4 and u.word(sc.ops[37] + 0x2c) == 1
game = next(v for v in sc.vars.values() if u.tstr[u.word(v + 0x2c)] == 'TempGameTimer')
H = lambda n, k, r=1: rel(e, e.const(e.op(sc.ops[37], {win: how}, br=('rel', k)), n), r)      # IF how (relation) n, else skip k - 1 lines
W = lambda n, br: e.const(e.op(sc.ops[37], br=br), n); S = lambda key, n, k, r=1: rel(e, e.const(e.op(sc.ops[34], ext={SP: key} if key != SP else None, br=('rel', k)), n), r)      # IF a saved number (relation) n
let = lambda v, n: e.const(e.op(sc.ops[35], {win: v} if v != win else None), n); read = lambda key: e.op(sc.ops[2], {game: how}, ext={clock: key}); point = lambda n: e.const(e.op(sc.ops[36]), n)
e.insert(sc, 34, [read(SP), point(0), H(0, 2), read(MODE),
                  H(0, 6), W(1, ('rel', 2)), let(how, 20), S(SAVED, 1, 3), S(DONE, 0, 2, 4), let(how, 20),      # won before: the free roam instead of the hunt, or of the chase once more
                  H(0, 2, 4), let(win, 1), H(2, 2), let(win, 0), H(4, 2), let(win, 0), H(20, 3), let(win, 0), let(free, 1),
                  e.op(sc.ops[13], {win: how}, ext={DONE: MODE})])
e.insert(sc, 137, [is_(1, ('rel', 2)), go(141)])                                                  # the controls are shown, no "pursue the trucks"
# once a second, while it stands straight and moves well: where to go back to
no = []
for pc, n in ((334, 30), (335, 15), (337, 0xfffffff1), (339, 15), (341, 0xfffffff1)): no += [e.const(e.op(sc.ops[pc], br=('rel', 2)), n), e.op(sc.ops[139])]      # speed <= 30, tilt and roll beyond 15 degrees
k = len(no) + 5
for i, o in enumerate(no):
    if i % 2: o.br = ('rel', k - 1 - i)
e.insert(sc, 173, [is_(1, ('rel', k - 1))] + no + [e.op(sc.ops[310]), e.op(sc.ops[312]), e.op(sc.ops[313])])
e.insert(sc, 242, [is_(1, ('rel', 4)), e.op(sc.ops[258]), e.op(sc.ops[704]), e.op(sc.ops[230])])      # on its side for a while: straight to the part that puts it back
e.insert(sc, 261, [is_(1, ('rel', 2)), go(sc.br(268))])                                          # no trucks
e.insert(sc, 748, [is_(1, ('rel', 3)), e.op(sc.ops[228]), e.op(sc.ops[230])])                      # and on driving
pl = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Player_Temp.ai'))); assert u.obj_class(pl.ops[621]) == 'OpUserBehavior' and u.obj_class(pl.ops[622]) == 'OpCheckValue' and u.obj_class(pl.ops[665]) == 'OpFlowBehavior'
e.insert(pl, 622, [is_(1, ('rel', 2)), e.op(sc.ops[139], br=('pc', 665))])                                # no "WRONG WAY!"
# the way to the hunt: Y while the jeep is on the road, and a line that says so
cam = script(e, 'CameraController.ai'); Y = next(pc for pc in e.pcs(cam, 'OpCheckValue') if 0xb289c7f3 in [u.ext_keys[w] for w in ext_words(e, cam.ops[pc])]); shown = next(pc for pc in e.pcs(cam, 'OpChangeMembership') if K('DEBUG_Exit') in [u.ext_keys[w] for w in ext_words(e, cam.ops[pc])])
rock = script(e, 'RockBarrier.ai'); assert [u.obj_class(rock.ops[pc])[2:] for pc in (2, 3, 4, 27, 28, 41, 42)] == ['CheckReference', 'Remove', 'FlowBehavior', 'UserBehavior', 'CheckValue', 'UserBehavior', 'CheckValue']
done = next(pc for pc in e.pcs(sc, 'OpSetReference') if K('filename_Waterhole') in E(pc)); assert K('Change Level') in E(done) and [u.obj_class(sc.ops[done + i]) for i in (1, 2)] == ['OpRemove', 'OpFlowBehavior']
load = lambda: e.op(sc.ops[done], ext={K('filename_Waterhole'): K('filename_JeepChase')})
prompt = next(pc for pc in e.pcs(sc, 'OpChangeMembership', e.one('StringInfo', 'Button_Controls'))) - 2; clear = next(pc for pc in e.pcs(sc, 'OpFindVariable') if pc > 160 and pc < 175 and u.obj_class(sc.ops[pc + 2]) == 'OpSetValue')
def add_line(n): o = e.op(sc.ops[prompt + 2], {sc.ops[prompt]: sc.ops[clear]}); e.poke((o.ref, 0x2c), e.clone(u.ptr(cam.ops[shown] + 0x2c), ext={K('DEBUG_Exit'): K(n)})); return o
e.insert(sc, clear + 2, [is_(1, ('rel', 5)), S(SAVED, 1, 2, 5), add_line('Pause_Level_Hunt'), S(SAVED, 1, 2), add_line('Pause_Level_Chase')])
tick = clear + 4; assert u.obj_class(sc.ops[tick]) == 'OpCheckValue' and clock in E(tick), tick          # once a second: ...; the line before runs in every frame
# (not while the debug camera flies: there Y puts the jeep back. It is the "Flyaround Cam Controller" of global that flies, "cam flyaround mode" says so)
look = next(pc for pc in e.pcs(sc, 'OpFindVariable', e.one('ActorInfo', 'Jeep_Skipper')) if u.obj_class(sc.ops[pc + 1]) == 'OpSetValue'); name = next(o for o in range(0x24, u.osize(sc.ops[look]), 4) if u.word(sc.ops[look] + o) < len(u.tstr) and u.tstr[u.word(sc.ops[look] + o)] in [u.tstr[u.word(v + 0x2c)] for v in script(e, 'Jeep_Skipper.ai').vars.values()])
flying = e.op(sc.ops[look], br=('rel', 5)); e.poke((flying.ref, 0x34), e.clone(u.ptr(cam.ops[shown - 1] + 0x34), ext={K('UI Controller'): K('Flyaround Cam Controller')})); e.words.append(((flying.ref, name), next(i for i, t in enumerate(u.tstr) if t == 'cam flyaround mode')))
test = next(pc for pc in e.pcs(sc, 'OpCheckValue') if u.obj_class(sc.ops[pc - 1]) == 'OpFindVariable' and sc.ops[pc - 1] in e.reach(sc.ops[pc]) and u.word(sc.ops[pc] + 0x2c) == 5)      # IF [found variable] != 0
still = rel(e, e.const(e.op(sc.ops[test], {sc.ops[test - 1]: flying.ref}, br=('rel', 3)), 0), 5); end = next(pc for pc in range(test, test + 6) if u.obj_class(sc.ops[pc]) == 'OpFlow')
# (its script runs first and has ended the camera when this one sees the same Y. So while it flies the once-a-second timer below is set a second ahead, and Y counts only when that is over)
timer = next(v for v in sc.vars.values() if u.tstr[u.word(v + 0x2c)] == 'TempGameTimer'); count = next(pc for pc in e.pcs(sc, 'OpIncValue') if u.tstr[u.word(next(v for v in sc.vars.values() if v in e.reach(sc.ops[pc])) + 0x2c)] == 'GameTimer'); game = next(v for v in sc.vars.values() if u.tstr[u.word(v + 0x2c)] == 'GameTimer')
assert u.obj_class(sc.ops[tick + 1]) == 'OpSetValue' and timer in e.reach(sc.ops[tick + 1]) and clock in E(tick + 1); right = lambda pc: next(o for o in range(0x28, u.osize(sc.ops[pc]), 4) if u.ptr(sc.ops[pc] + o) in u.objects and u.obj_class(u.ptr(sc.ops[pc] + o)) == 'ValueRHSVariant')
over = e.op(sc.ops[tick], br=('rel', 7)); own = e.clone(u.ptr(sc.ops[tick + 1] + right(tick + 1))); e.poke((own, 8), e.clone(u.ptr(u.ptr(sc.ops[tick] + right(tick)) + 8))); e.poke((over.ref, right(tick)), own)      # clock >= timer
e.insert(sc, tick, [is_(1, ('rel', 13)), flying, still, e.op(sc.ops[tick + 1]), e.op(sc.ops[count], {game: timer}), e.op(sc.ops[end], br=('rel', 1)), over, e.op(cam.ops[Y], br=('rel', 6)), S(SAVED, 1, 2, 5), point(3), S(SAVED, 1, 2), point(4), load()])
# a hunt or a chase out of the free roam leads back there, not to Waterhole
e.insert(sc, done, [H(3, 2), point(20), H(4, 2), point(20), S(SP, 20, 4), load(), e.op(sc.ops[done + 1]), e.op(sc.ops[done + 2], br=('end',))])
# the rocks: gone when they come up, and when the free roam begins
for pc in (42, 28, 2): e.insert(rock, pc, [is_(1, ('rel', 3)), e.op(rock.ops[3]), e.op(rock.ops[4], br=('end',))])
e.save(out); print('ConvoyChase: free roam')
