#!/usr/bin/env python3
"""framelog.py FILE [skip_seconds]: hitches in a MAD2_FRAMELOG file: median frame, slow frames, and the gaps between them."""
import struct, sys, statistics as st
d = open(sys.argv[1], 'rb').read(); r = []
for t, w, p in struct.iter_unpack('<dff', d[:len(d) // 16 * 16]):
    if t: r.append((t, w, p))
skip = float(sys.argv[2]) * 1000 if len(sys.argv) > 2 else 0
r = [x for x in r if x[0] - r[0][0] >= skip]; f = [b[0] - a[0] for a, b in zip(r, r[1:])]; m = st.median(f); s = sorted(f)
print(f'{len(f)} frames, {1000 * len(f) / sum(f):.1f} fps; frame ms median {m:.2f}, p1 {s[len(s) // 100]:.2f}, p95 {s[len(s) * 95 // 100]:.2f}, p99 {s[len(s) * 99 // 100]:.2f}, max {s[-1]:.1f}; work median {st.median(x[1] for x in r):.2f}, present median {st.median(x[2] for x in r):.2f}')
big = [i for i, x in enumerate(f) if x > max(1.5 * m, m + 6)]; last = None
print(len(big), 'hitches')
for i in big[:60]:
    print(f'  {(r[i][0] - r[0][0]) / 1000:8.2f} s  {f[i]:6.1f} ms  (present {r[i][2]:.1f}, work {r[i + 1][1]:.1f})' + (f'  +{(r[i][0] - last) / 1000:.2f} s' if last else '')); last = r[i][0]
