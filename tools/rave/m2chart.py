"""m2chart.py VolcanoRave.level.bld OUTDIR: Mad2's five dance charts as beat map files (format: beatmap.py).

A chart (Rave_Track_NAME.ai) is one long script that runs once for every beat k: "IF index == k { [IF Difficulty ..] beat patterns[k] = L.R; end }".
It is not searched for patterns but followed, for every beat and each of the three difficulties, the way the game does it.
L.R = where the two hands go, as directions of a clock with 8 places: L 6 low, 7 side, 8 high; R 4 low, 3 side, 2 high. Less than 0 = no note
(-1 the end, others start a monkey part). Beat k is due when the music has (init time - k * song beat val) seconds left."""
import os, struct, sys
sys.path[:0] = [os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', d) for d in ('content', 'costumes')] + [os.path.dirname(os.path.abspath(__file__))]
from igs import Edit
import beatmap

S = 'C:/TFB/Content/Levels/VolcanoRave/scripts/Rave_Track_%s.ai'
SONGS = {'Shango': 'Shango', 'Angel': 'Angel', 'IkoIko': 'Iko Iko', 'DanceLikeAnAfrican': 'Dance Like An African', 'Hulelam': 'Hule Lam'}
fl = lambda w: struct.unpack('<f', struct.pack('<I', w))[0]
CMP = (lambda a, b: a <= b, lambda a, b: a == b, lambda a, b: a >= b, lambda a, b: a < b, lambda a, b: a > b, lambda a, b: a != b)


def num(w):         # a constant is written as a whole number or as a float; the numbers here are small, so the two cannot be mistaken
    return w if w < 1 << 20 else w - (1 << 32) if w >= 0xffff0000 else fl(w)


def chart(e, track):
    u = e.u; diff = e.one('ValueInfo', 'Difficulty'); sc = e.script(S % track); cls = [u.obj_class(o) for o in sc.ops]
    loop = cls.index('OpLoopValue'); end = sc.br(loop) - 1; count = 0

    def const(pc, k):
        p = u.ptr(sc.ops[pc] + k); r = [x for x in e.reach(p) | {p} if u.obj_class(x) == 'RHSValueStack']
        return num(u.word(r[0] + 0x20)) if r else None
    head = {}
    for pc in range(loop):
        if cls[pc] == 'OpSetValue':
            p = sc.ops[pc]; n = [u.name(x) for x in e.reach(u.ptr(p + 0x28)) | e.reach(p) if u.obj_class(x) == 'ValueInfo']; head.setdefault(n[0] if n else pc, const(pc, 0x28))
    vals = [v for v in head.values() if isinstance(v, float) and v > 60 and v not in (120.0, 121.0)]
    total, init = vals[0], vals[1]; beat = head['song beat val']; count = const(max(p for p in range(loop) if cls[p] == 'OpSetValue'), 0x28)
    ops = []            # per step: (kind, ...)
    for pc in range(loop + 1, end):
        if cls[pc] == 'OpCheckValue': ops.append(('if', diff in e.reach(u.ptr(sc.ops[pc] + 0x28)), u.word(sc.ops[pc] + 0x2c), const(pc, 0x30), sc.br(pc)))
        elif cls[pc] == 'OpSetValue': ops.append(('set', const(pc, 0x28)))
        elif cls[pc] == 'OpFlow': ops.append(('go', sc.br(pc)))
        else: ops.append(('-',))
    notes = {}
    for d in range(3):
        for k in range(1, int(count)):
            pc = loop + 1; v = None
            while pc < end:
                o = ops[pc - loop - 1]
                if o[0] == 'if':
                    # what is neither the beat nor the difficulty asks about monkeys: those answer "no monkey here"
                    a = d if o[1] else k if o[2] == 1 else 0
                    pc = pc + 1 if CMP[o[2]](a, o[3]) else o[4]; continue
                if o[0] == 'go': pc = o[1]; continue
                if o[0] == 'set': v = o[1]
                pc += 1
            if v is not None and v < 0 and v == -1: break
            if v is not None and '%.1f' % v in beatmap.HANDS: notes.setdefault(k, {})[d] = '%.1f' % v
    return total, init, beat, notes


LENGTH = {'Angel': 129.946}         # the recording is a second longer than its script says

if __name__ == '__main__':
    e = Edit(sys.argv[1]); os.makedirs(sys.argv[2], exist_ok=True)
    for t, title in SONGS.items():
        total, init, beat, notes = chart(e, t); total = LENGTH.get(t, total)
        m = beatmap.Map(title=title, sound='RaveMus_' + t, length=total, start=total - init, step=beat, kind='mad2')
        for k, by in notes.items():
            for d, h in by.items(): m.add(k, d, h)
        m.save(os.path.join(sys.argv[2], t + '.beat')); print(m.summary())
