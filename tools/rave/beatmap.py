"""Beat maps of both games in one text form, and the way from one to the other.

  # title, sound, kind (mad1 | mad2 = whose notes these are), length of the music, start = time of step 0, step = seconds from step to step
  title Iko Iko
  ...
  STEP  EASY MEDIUM HARD        one line per step that has a note; "-" = none on this difficulty

Notes of Mad2: "8.2" = left hand high, right hand high (6/7/8 low/side/high, 4/3/2 low/side/high). Notes of the first game: X O S T (cross, circle,
square, triangle). The time of a step is the moment the player has to hit.

  beatmap.py convert IN OUT        turns a map into one for the other game
  beatmap.py check IN              there and back again: the buttons must stay the same"""
import sys
HANDS = [l + '.' + r for l in '678' for r in '234']
# Four groups of hands for four buttons: both sideways, more up than down, more down than up, one up and one down. O/S are the side buttons.
UP = {'6': -1, '7': 0, '8': 1, '4': -1, '3': 0, '2': 1}


def button(h):
    l, r = UP[h[0]], UP[h[2]]
    return 'O' if l + r == 0 and l == 0 else 'S' if l + r == 0 else 'T' if l + r > 0 else 'X'


BACK = {'O': '7.3', 'S': '8.4', 'T': '8.2', 'X': '6.4'}


class Map:
    def __init__(s, title='', sound='', kind='mad2', length=0., start=0., step=0.): s.title, s.sound, s.kind, s.length, s.start, s.step, s.n = title, sound, kind, float(length), float(start), float(step), {}
    def add(s, k, d, v): s.n.setdefault(k, ['-'] * 3)[d] = v
    def time(s, k): return s.start + k * s.step

    def summary(s):
        c = [sum(v[d] != '-' for v in s.n.values()) for d in range(3)]
        return '%-24s %s  %.1f s, a step every %.4f s, first at %.2f s: %d / %d / %d notes, %.2f / %.2f / %.2f a second' % (
            s.title, s.kind, s.length, s.step, s.start, *c, *(x / s.length for x in c))

    def save(s, path):
        with open(path, 'w') as f:
            f.write('title %s\nsound %s\nkind %s\nlength %.4f\nstart %.4f\nstep %.6f\n' % (s.title, s.sound, s.kind, s.length, s.start, s.step))
            for k in sorted(s.n): f.write('%d %s\n' % (k, ' '.join(s.n[k])))

    @staticmethod
    def load(path):
        m = Map()
        for l in open(path):
            a = l.split(None, 1)
            if len(a) < 2 or a[0] == '#': continue
            if a[0].lstrip('-').isdigit(): m.n[int(a[0])] = a[1].split()
            else: setattr(m, a[0], a[1].strip() if a[0] in ('title', 'sound', 'kind') else float(a[1]))
        return m

    def convert(s):
        to = 'mad1' if s.kind == 'mad2' else 'mad2'; f = button if to == 'mad1' else BACK.get
        m = Map(s.title, s.sound, to, s.length, s.start, s.step); m.n = {k: [x if x == '-' else f(x) for x in v] for k, v in s.n.items()}
        return m


if __name__ == '__main__':
    if len(sys.argv) < 3: raise SystemExit(__doc__)
    m = Map.load(sys.argv[2]); print(m.summary())
    if sys.argv[1] == 'convert': c = m.convert(); c.save(sys.argv[3]); print(c.summary())
    else:
        a = m if m.kind == 'mad1' else m.convert(); b = a.convert().convert(); print('there and back:', 'the same' if a.n == b.n else 'DIFFERENT')
