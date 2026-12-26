#!/usr/bin/env python3
"""Convoy Chase, free roam (start_point 20, "Free Roam" in the Restart list): drive around without the trucks. Nothing to win or lose, nothing is saved; a jeep that lies on its side
is put back on its wheels where it last drove. The chase is one script, Jeepchase_Control_Script.ai.
usage: build_convoy.py BASE_DIR OUT_DIR      (OUT_DIR/ConvoyChase.level.bld if build_hats.py has made one)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit

B, O = sys.argv[1:3]; out = f'{O}/ConvoyChase.level.bld'
e = Edit(out if os.path.exists(out) else f'{B}/ConvoyChase.level.bld'); u = e.u
if u.find('ValueInfo', 'Free Roam'): raise SystemExit('ConvoyChase: has its free roam already')
sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Jeepchase_Control_Script.ai')))
want = {34: 'CheckValue', 35: 'SetValue', 36: 'SetValue', 137: 'CheckValue', 138: 'SetReference', 139: 'Flow', 173: 'IncValue', 228: 'SetBehavior', 230: 'FlowBehavior', 231: 'UserBehavior', 241: 'CheckValue', 242: 'FindVariable',
        258: 'SetValue', 260: 'CheckValue', 261: 'Spawn', 268: 'Flow', 310: 'SetReference', 334: 'CheckValue', 335: 'CheckValue', 337: 'CheckValue', 339: 'CheckValue', 341: 'CheckValue', 312: 'SetValue', 313: 'SetValue', 704: 'SetBehavior', 706: 'UserBehavior', 748: 'SetBehavior'}
for pc, c in want.items(): assert u.obj_class(sc.ops[pc]) == 'Op' + c, (pc, u.obj_class(sc.ops[pc]), c)
tgt = lambda pc: u.ptr(sc.ops[pc] + 0x24); assert tgt(748) == tgt(303) == tgt(554) and tgt(704) == tgt(700) != tgt(254) and tgt(228) not in (tgt(748), tgt(704))      # to the chase, to the restart after losing, to the start of the trucks

win = e.one('ValueInfo', 'Jeepchase_Win'); free = e.clone(win, name='Free Roam', top=True)
is_ = lambda n, br: e.const(e.op(sc.ops[37], {win: free}, br=br), n)      # IF Free Roam == n
go = lambda pc: e.op(sc.ops[139], br=('pc', pc))
# start: free roam on, no "after the chase" round with the clock and the monkeys
ask = e.op(sc.ops[34], br=('rel', 4)); e.const(ask, 20); e.words.append(((ask.ref, 0x2c), 1))
e.insert(sc, 34, [ask, e.const(e.op(sc.ops[35], {win: free}), 1), e.op(sc.ops[36]), e.const(e.op(sc.ops[35]), 0)])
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
e.save(out); print('ConvoyChase: free roam')
