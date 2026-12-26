#!/usr/bin/env python3
"""Find and follow a moving thing in the memory of a program under Wine: wine_track.py PROGRAM.exe OUT.tsv T0 "S1 S2 S3 ..." MIN MAX "F0 F1 ..."
Seconds count from the start of this script. At S1 < S2 < ... all memory is read; floats that only grow or only shrink from one reading to the next, by MIN..MAX in all, are
the candidates (S-last-but-one and S-last: at rest, equal). Then from F0 to F1 (pairs) all candidates are written out about 100 times a second. Used for the shuffleboard of the first game."""
import os, re, sys, time
import numpy as np
exe, out = sys.argv[1:3]; t0 = time.time() - float(sys.argv[3]); S = [float(x) for x in sys.argv[4].split()]; lo, hi = map(float, sys.argv[5:7]); F = [float(x) for x in sys.argv[7].split()]
wait = lambda t: time.sleep(max(0, t0 + t - time.time()))
wait(S[0] - 1)
def cmd(p):
    try: return open(f'/proc/{p}/cmdline', 'rb').read(), int(open(f'/proc/{p}/statm').read().split()[1])
    except (OSError, IndexError): return b'', 0
pid = max((m, int(p)) for p in os.listdir('/proc') if p.isdigit() for c, m in [cmd(p)] if re.match(rb'[A-Za-z]:.*' + exe.encode(), c))[1]      # the largest: its starter has the same name in its command line
mem = os.open(f'/proc/{pid}/mem', os.O_RDONLY); R = []
for l in open(f'/proc/{pid}/maps'):
    a, b = (int(x, 16) for x in l.split()[0].split('-'))
    if 'rw' in l.split()[1] and b < 1 << 32 and b - a < 200 << 20 and '/dev/' not in l: R.append((a, b))
def snap():
    d = []
    for a, b in R:
        try: x = os.pread(mem, b - a, a)
        except OSError: x = b''
        d.append(np.frombuffer(x.ljust(b - a, b'\0'), '<f4'))
    return np.concatenate(d)
adr = np.concatenate([np.arange(a, b, 4, dtype=np.uint32) for a, b in R]); print('pid', pid, 'memory', adr.size * 4 >> 20, 'MB', flush=True); V = []; ok = None
np.seterr(all='ignore')
for s in S:
    wait(s); q = time.time(); x = snap(); V.append(x if ok is None else x[ok]); print('read at %.2f, %.2f s' % (q - t0, time.time() - q), flush=True)
    if len(V) == 2: ok = np.flatnonzero(np.isfinite(V[0]) & np.isfinite(V[1]) & (V[0] != V[1]) & (abs(V[0]) < 1e6) & (abs(V[1] - V[0]) < hi)); V = [v[ok] for v in V]
V = np.array(V); d = np.diff(V[:-1], axis=0); tot = abs(V[-2] - V[0]); k = (np.all(d > 0, 0) | np.all(d < 0, 0)) & (tot > lo) & (tot < hi) & (abs(V[-1] - V[-2]) < float(os.environ.get('REST', 1))); c = adr[ok[k]]
print(len(c), 'candidates'); print('\n'.join(f'{a:08x} ' + ' '.join('%.1f' % v for v in V[:, i]) for a, i in list(zip(c, np.flatnonzero(k)))[:30]), flush=True); c = c[:400]
with open(out, 'w') as f:
    f.write('t\t' + '\t'.join('%08x' % a for a in c) + '\n')
    for a, b in zip(F[::2], F[1::2]):
        wait(a)
        while time.time() - t0 < b:
            t = time.time() - t0; f.write('%.4f\t' % t + '\t'.join('%.3f' % np.frombuffer(os.pread(mem, 4, int(x)), '<f4')[0] for x in c) + '\n'); time.sleep(.008)
