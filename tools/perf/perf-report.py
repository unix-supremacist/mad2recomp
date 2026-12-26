#!/usr/bin/env python3
"""perf-report.py runs/a [runs/b ...] [--skip S] [--min-fps F]
Per run: fps (avg / 1% low / p99 frametime), CPU cores used and CPU-ms per frame (whole process tree), GPU busy.
Loading/menu phases are excluded by default: only the window after the first --skip seconds of *rendering* is used
(rendering = present rate above --min-fps). Prints a ratio table when two runs are given."""
import sys, os, csv, statistics as st
a = sys.argv[1:]; skip = 60.0; minfps = 15.0
if '--skip' in a: i = a.index('--skip'); skip = float(a[i+1]); del a[i:i+2]
if '--min-fps' in a: i = a.index('--min-fps'); minfps = float(a[i+1]); del a[i:i+2]
def load(d):
    rows = [x.split() for x in open(f'{d}/present.txt') if x.strip()]
    ts = [int(r[0])/1e9 for r in rows]; global DR; DR = [int(r[1]) if len(r) > 1 else 0 for r in rows]
    cpu = [(float(r['t']), int(r['cpu_usec'])/1e6, float(r['gpu_busy'] or 0)) for r in csv.DictReader(open(f'{d}/cpu.csv'))]
    return ts, cpu
res = {}
for d in a:
    ts, cpu = load(d)
    if len(ts) < 100: print(d, 'too few presents', len(ts)); continue
    # first second in which rate >= minfps sustained 3s => start of rendering
    sec = {}
    for t in ts: sec[int(t - ts[0])] = sec.get(int(t - ts[0]), 0) + 1
    start = next((s for s in sorted(sec) if all(sec.get(s+k, 0) >= minfps for k in range(3))), 0) + skip
    idx = [i for i, t in enumerate(ts) if t - ts[0] >= start]; w = [ts[i] for i in idx]; draws = st.mean(DR[i] for i in idx) if idx else 0
    if len(w) < 50: print(d, 'window too short; lower --skip'); continue
    ft = sorted((b - a_)*1000 for a_, b in zip(w, w[1:]))
    dur = w[-1] - w[0]; fps = (len(w)-1)/dur
    low1 = 1000/ft[int(len(ft)*0.99)]
    # cpu/gpu over the same wall window: map present-clock to cpu.csv clock via last row (both end ~ at kill)
    # cpu.csv t is seconds since launch; present ts are CLOCK_MONOTONIC. Align using the first row whose cpu advances with presents:
    # simplest robust: use the last (dur) seconds of cpu samples, since the window runs to the end of the run.
    tail = [c for c in cpu if c[0] >= cpu[-1][0] - dur]
    cores = (tail[-1][1] - tail[0][1]) / (tail[-1][0] - tail[0][0]) if len(tail) > 2 else float('nan')
    gpu = st.mean(c[2] for c in tail) if tail else float('nan')
    res[d] = dict(fps=fps, low1=low1, p50=ft[len(ft)//2], p99=ft[int(len(ft)*.99)], cores=cores, draws=draws, cpums=cores*1000/fps, gpu=gpu, n=len(w), dur=dur)
    r = res[d]
    print(f"{d}: {r['n']} frames/{r['dur']:.0f}s  fps={r['fps']:.1f}  1%low={r['low1']:.1f}  frametime p50={r['p50']:.2f}ms p99={r['p99']:.2f}ms  "
          f"CPU={r['cores']:.2f} cores ({r['cpums']:.1f} cpu-ms/frame)  GPU busy={r['gpu']:.0f}%  draws/frame={r['draws']:.0f}")
if len(res) == 2:
    (n1, x), (n2, y) = res.items()
    print(f"\n{n2} vs {n1}:  fps x{y['fps']/x['fps']:.2f}   CPU cores x{y['cores']/x['cores']:.2f}   cpu-ms/frame x{y['cpums']/x['cpums']:.2f}")
    print(f"goal check (native >= 1.5x fps AND CPU <= wine):  see ratios above — fps x1.50+ and CPU x1.00-")
