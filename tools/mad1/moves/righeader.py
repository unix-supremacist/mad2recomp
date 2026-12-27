#!/usr/bin/env python3
"""righeader.py: launcher/mad1rig.go -> source/runtime/native_mad1rig.h (the same tables for the game program, which moves this game's characters by the first game's animations while it runs)."""
import os, re
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
s = open(os.path.join(R, 'launcher/mad1rig.go')).read()
rigs, aims = s.split('var mad1Aims')
o = ['/* Written by tools/mad1/moves/righeader.py from launcher/mad1rig.go; do not edit. */', '#ifndef MAD2_NATIVE_MAD1RIG_H', '#define MAD2_NATIVE_MAD1RIG_H',
     '/* bone, its parent, joint of the first game; the bone\'s turn in the neutral pose; the joint its limb ends at (-1: as it is) and where the limb points in the neutral pose */',
     'struct m1rj { short bone, parent, from, to; float rest[4], dir[3]; };', 'struct m1rig { const char *who; int bones, root, n; float scale, pos[3]; const struct m1rj *j; };']
A = {}
for who, body in re.findall(r'\t"(\w+)": \{\n(.*?)\n\t\},', aims, re.S):
    A[who] = {int(b): (int(t), d) for b, t, d in re.findall(r'(\d+):\s*\{(\d+), vec3\{([^}]*)\}', body)}
T = []
for who, bones, root, scale, pos, body in re.findall(r'"(\w+)": \{bones: (\d+), root: (\d+), scale: ([\d.e-]+), pos: \[3\]float64\{([^}]*)\}, joints: \[\]mad1Joint\{(.*?)\n\t\}\}', rigs, re.S):
    j = re.findall(r'\{(\d+), (\d+), (\d+), \[4\]float64\{([^}]*)\}\}', body); a = A.get(who, {})
    o.append('static const struct m1rj m1_rj_%s[] = {' % who)
    o += ['\t{%s, %s, %s, %d, {%s}, {%s}},' % (b, p, f, *(a[int(b)][0:1] if int(b) in a else (-1,)), q, a[int(b)][1] if int(b) in a else '0, 0, 0') for b, p, f, q in j]
    o.append('};'); T.append('\t{"%s", %s, %s, %d, %s, {%s}, m1_rj_%s},' % (who, bones, root, len(j), scale, pos, who))
o += ['static const struct m1rig m1_rig[] = {'] + T + ['};', '#endif', '']
open(os.path.join(R, 'source/runtime/native_mad1rig.h'), 'w').write('\n'.join(o)); print(len(T), 'characters')
