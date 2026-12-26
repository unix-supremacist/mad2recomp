#!/usr/bin/env python3
"""T=dir physics.py FPS...: numbers from the position traces of physics.sh. Speed: the fastest 1.5 s on the ground plane. Jump: the last rise of more than
0.8 (the scripted one: put it at the end of the keys): height above the ground before it and time in the air."""
import sys, os, math
def load(f):
    r = []
    for l in open(f'{os.environ["T"]}/{f}.txt'):
        q = l.split()
        if len(q) == 4: r.append(tuple(map(float, q)))
    return r
def speed(d, w=1.5):
    best = 0; j = 0
    for i, a in enumerate(d):
        while j < len(d) and d[j][0] - a[0] < w: j += 1
        if j == len(d): break
        b = d[j]; best = max(best, math.hypot(b[1] - a[1], b[3] - a[3]) / (b[0] - a[0]))
    return best
def jump(d):
    i = len(d) - 1; base = d[-1][2]
    while i > 0 and d[i][2] < base + .3: i -= 1                 # last sample in the air
    e = i; top = d[i][2]
    while i > 0 and d[i][2] >= base + .3: top = max(top, d[i][2]); i -= 1
    return (top - base, d[e][0] - d[i][0]) if i and top > base + .8 else (0, 0)
if __name__ == '__main__':
    for f in sys.argv[1:]:
        d = load(f)
        if len(d) < 30: print(f'{f:>4}: no trace'); continue
        n = sorted(b[0] - a[0] for a, b in zip(d, d[1:])); h, t = jump(d)
        print(f'{f:>4}: {1 / n[len(n) // 2]:6.1f} fps  speed {speed(d):6.2f}/s  end {d[-1][1]:7.2f} {d[-1][3]:7.2f}  jump {h:5.2f} high, {t:4.2f} s')
