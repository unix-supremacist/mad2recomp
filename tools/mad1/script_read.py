"""script_read.py LEVEL [SCRIPT.ai [FROM TO]]: a script of the first game as indented text with all names (without SCRIPT: the level's scripts). FILE.stream instead of LEVEL works too.
Layout and property names: MAD1-PORT-NOTES.md "Script format and run rules"; the names come from the open project MaxStache/madagascar-game-asset-tools (Apache 2.0)."""
import os, re, struct, sys

GAME = os.environ.get('GAME1', os.path.expanduser('~/Downloads/Madagascar'))
ANIM = '- ambient slowest slow fast jump fall youch slide attack1 attack2 tumble'.split() + ['extra%d' % i for i in range(1, 33)] + 'turnL turnR land-slow land-run land-hard stop-fast stop-slow turn180 player9 player10 player11 player12 player13 player14 leanL1 leanL2 leanL3 leanR1 leanR2 leanR3 idle1A idle1B idle1C idle1-2 idle1-3 idle2A idle2B idle2C idle2-3 idle2-1 idle3A idle3B idle3C idle3-1 idle3-2'.split()
GAIT = ['-', 'its pace'] + ANIM[1:]          # move to / move from count one further: 1 = whatever fits the speed
PROPS = {k: v.split('|') for k, v in {
    'actor': 'health|[waypoints]|origin|destination|heading(old)|facing(old)|speed|altitude|[attach points]|range fade|activation range|deactivation range|[clones]|ground speed|ground turn|ground accel|ground decel|move type|air speed|air turn|air accel|air decel|jump delay|jump velocity|jump coast|up speed|up accel|down speed|down accel|anim rate|weight|bounce|box x|box y|box z|box w|box l|box h|cone angle|cone length|cone sweep|blip color|cone color|solid|wall|on radar|climber|cutscene ignore|ignore ground color|tilts|no shadow|ID|mesh collider|triangles collide|tint|[turrets]',
    'camera': 'from|from horiz|from vert|from heading|from heading rel|at|at horiz|at vert|at heading|at heading rel|fov|laziness|percent done|time left|follow at V|follow H|facing|follow from V|pitch control|roll',
    'sprite': 'content|location|scale|rotation|tint|justify|visible|[clones]|priority|extents',
    'sound': 'volume|pitch|elapsed|remaining', '2D': 'x|y', 'color': 'r|g|b|a',
    'controller': 'circle|triangle|X|square|select|start|L1|R1|L2|R2|left|right|up|down|a1 left|a1 right|a1 up|a1 down|a2 left|a2 right|a2 up|a2 down|a1 heading|a1 size|a2 heading|a2 size|connected',
    'particle': 'rate|rate spread|life|life spread|[clones]|activation range|deactivation range|velocity|velocity spread|gravity|drag|color|color spread|size|size spread|end velocity|end velocity spread|end gravity|end drag|end color|end color spread|end size|end size spread|spread x|spread y|spread z|angle x|angle y|radius|cutscene ignore',
    'MOTION BLUR': 'amount|offset x|offset y|scale x|scale y|scale|angle', 'rumble': 'low|high|duration|radius|attenuation|time left', 'MATH OPS': 'normalized angle',
    'MemCard': 'unplugged|free|status|auto-save|auto-load|slot|slot size|auto-format|auto-delete|language|slot percent|auto-create|slot time|changed',
    'FOG': 'vertex distance|vertex color|pixel distance|pixel cutoff|pixel on|dof blur|pixel color|bloom on|bloom add|bloom halo'}.items()}
REL = ('<=', '==', '>=', '<', '>', '!=')


class Script:
    def __init__(self, b):
        i = 14; self.t = []
        for _ in range(3):
            n = struct.unpack_from('<I', b, i)[0]; i += 4; r = []
            for _ in range(n): k = b[i]; r.append(b[i + 1:i + 1 + k].decode('latin1')); i += 5 + k
            self.t.append(r)
        n = struct.unpack_from('<I', b, i)[0]; i += 4; self.r = []
        for _ in range(n):
            op, fl, k = struct.unpack_from('<BIB', b, i); self.r.append((None if op == 255 else self.t[0][op].split('::')[0].rstrip(':'), fl, b[i + 6:i + 6 + k])); i += 6 + k
        self.size = i

    def valid(self, r): i = r >> 14; return i < len(self.t[1]) or 0 <= i - 0x3fc0d < len(self.t[2]) or i >= 0x3fffa

    def ref(self, r):
        if r == 0xffffffff: return 'nothing'
        i = r >> 14; m = r >> 8 & 63; sc = r >> 6 & 3; s = r & 63; ty = None
        if i >= 0x3fffa: n = ('found', 'message value', 'subset', 'EACH', 'controller', 'my')[i - 0x3fffa]; ty = 'actor' if i >= 0x3fffd else None
        else:
            e = self.t[1][i] if i < 0x3fc0d else self.t[2][i - 0x3fc0d]; q = e.split('::'); n, ty = q[0].strip() if len(q[0].strip()) else 'ALL', q[-1]; n = '[%s]' % n if len(q) > 2 and q[-2] == 'set' else ('$' if i >= 0x3fc0d else '') + n
            if ty not in ('value', 'actor'): n = ty + ':' + n
        if m: p = PROPS.get(ty, []); n += '.' + (p[m - 1] if m <= len(p) else '%x' % m)
        if sc: n = ('', 'first in ', 'last in ', 'random in ')[sc] + n
        if s:
            p = PROPS.get({'tint': 'color', 'color': 'color', 'location': '2D', 'scale': '2D', 'extents': '2D'}.get(n.split('.')[-1], ty if not m or sc else ''), []); n += ':' + (p[s - 1] if s <= len(p) else '%x' % s)
        return n

    def term(self, d, o, tail=True):
        t = d[o]; v = d[o + 1:o + 5]; o += 5
        if t == 2:
            s = self.ref(struct.unpack('<I', v)[0])
            if tail and len(d) >= o + 6 and d[o] < 4 and (d[o + 1] == 2 or d[o + 1] & 0xf0 in (0, 16, 32, 48, 128)):
                x, e = self.term(d, o + 1, False); s = s if x in ('0', '0.0') and d[o] < 2 else '(%s %s %s)' % (s, '+-*/'[d[o]], x); o = e
            return s, o
        s = str(struct.unpack('<i', v)[0]) if t < 16 else '%.6g' % struct.unpack('<f', v)[0] if t & 0xf0 in (16, 128) else '#%02x%02x%02x/%d' % tuple(v) if t & 0xf0 == 32 else '(%d, %d)' % struct.unpack('<2h', v)
        return ('random %s' % s if t & 1 and t < 32 else s), o

    def terms(self, d, o, n, rest):
        """n values behind each other, `rest` bytes behind them: the length says how many have an operator and a second term"""
        two = (len(d) - o - rest - 5 * n) // 6; out = []
        for k in range(n):
            left = n - k; t = two > 0 and d[o] == 2 and (two == left or len(d) >= o + 11 and d[o + 5] < 4 and (d[o + 6] == 2 or d[o + 6] & 0xf0 in (0, 16, 32, 48, 128)) and not (d[o + 5] == 2 and d[o + 6] != 2 and struct.unpack_from('<I', d, o + 6)[0] >> 14 >= 0x3fc0d))  # 2 + the number of a variable: the next value
            x, o = self.term(d, o, t); two -= bool(t); out.append(x)
        return out, o

    def text(self, k):
        op, fl, d = self.r[k]; R = lambda o: self.ref(struct.unpack_from('<I', d, o)[0]); T = lambda o, tail=True: self.term(d, o, tail)
        if op == 'comment': return '// ' + d[1:].split(b'\0')[0].decode('latin1')
        if op == 'set value': return '%s = %s' % (R(0), T(4)[0])
        if op == 'inc value': return R(0) + ' ++'
        if op == 'dec value': return R(0) + ' --'
        if op == 'check value': return 'when %s %s %s' % (R(0), REL[d[4]], T(5)[0])
        if op == 'check reference': return 'when %s is %s' % (R(0), R(4))
        if op == 'set reference': return '%s -> %s' % (R(0), R(4))
        if op == 'change membership': return '%s %s %s' % (R(0), ('include', 'exclude', 'intersect with', '= all of', 'add all of', 'exclude all of')[d[4]], R(5))
        if op == 'check membership': return 'when %s %s %s' % (R(0), ('includes', 'excludes', 'intersects', 'includes all of')[d[4]], R(5))
        if op == 'control': return 'control %s%s' % (R(0), ' (its script waits)' if len(d) > 4 and not d[4] else '')
        if op == 'spawn actor': a, e = T(8, len(d) > 14); return 'spawn %s at %s facing %s%s' % (R(0), R(4), a, ' (its script waits)' if len(d) > e and not d[e] else '')
        if op == 'find variable': return 'find %s of %s' % (R(0), R(4))
        if op == 'for each': return 'for each in %s %s' % (R(0), ('', 'backwards', 'at random')[d[4]])
        if op == 'loop value': return 'loop ' + T(0)[0]
        if op == 'find subset': return 'subset of %s %s %s' % (R(0), REL[d[4]], T(5)[0])
        if op == 'play animation': return 'play ' + ANIM[d[0]]
        if op == 'slide value': (a, b), e = self.terms(d, 4, 2, 8); return 'slide %s to %s over %s s ease %s' % (R(0), a, b, struct.unpack_from('<2i', d, e))
        if op == 'send message': return 'send %s to %s value %s' % (R(0), R(4), T(9)[0])
        if op == 'check message': return 'when message ' + R(0) + (' from %s %s %s' % (R(4), REL[d[8]], T(9)[0]) if len(d) > 4 else '')
        if op == 'displace': (a, b, c), e = self.terms(d, 5, 3, 0); return 'displace %s %s heading %s pitch %s by %s' % (R(0), ('relative', 'absolute', 'local')[d[4]], a, b, c)
        if op == 'move to': return 'move to %s %s with %s until within %s' % (R(0), ('', 'backwards', 'at random')[d[4]], GAIT[d[5]], T(6)[0])
        if op == 'teleport to': (a, b), e = self.terms(d, 5, 2, 0); return 'teleport to %s %s facing %s over %s s' % (R(0), ('', 'backwards', 'at random')[d[4]], a, b)
        if op == 'turn to': a, e = T(0, len(d) > 6); return 'turn to %s with %s' % (a, ANIM[d[-1]])
        if op == 'move from': return 'move from %s with %s until beyond %s' % (R(0), GAIT[d[4]], T(5)[0])
        if op == 'cut-scene': return 'cut-scene ' + ('start (may be skipped)', 'start', 'end', 'pause')[d[0]]
        if op == 'use camera': return 'use camera %s %s %g s, %s%s' % (R(0), ('pan', 'fade in', 'iris in')[d[4]], struct.unpack_from('<f', d, 5)[0], ('then stay', 'fade out', 'iris out')[d[9]], ' %g s' % struct.unpack_from('<f', d, 10)[0] if d[9] else '')
        if op == 'check fov':
            for e1 in (5, 11):                       # angle, width, target, comparison, range, mode: take the split that comes out even
                for e2 in (5, 11):
                    o = e1 + e2 + 4
                    if (e1 == 11 and d[0] != 2) or (e2 == 11 and d[e1] != 2) or len(d) - o - 2 not in (5, 11) or (len(d) - o - 2 == 11 and d[o + 1] != 2) or d[o] > 5 or d[-1] > 1 or not self.valid(struct.unpack_from('<I', d, e1 + e2)[0]): continue
                    return 'when %s within %s of %s, distance %s %s%s' % (R(e1 + e2), self.term(d, e1, e2 == 11)[0], self.term(d, 0, e1 == 11)[0], REL[d[o]], self.term(d, o + 1, len(d) - o - 2 == 11)[0], ' and seen' if d[-1] else '')
        if op == 'print': return 'print ' + repr(d[5:5 + d[4]].decode('latin1'))
        if op in ('if/else', 'print', None) or len(d) < 4: return (op or 'block') + (' ' + d.hex() if d else '')
        return '%s %s %s' % (op, R(0), d[4:].hex(' '))

    def show(self, lo=0, hi=1 << 30, out=print):
        end = []; names = ['PRESCRIPT', 'STARTUP', 'SHUTDOWN'] + [n.split('::')[0] for n in self.t[2] if n.split('::')[1:2] == ['behavior'] or n.endswith('::behavior')]; b = 0
        for k, (op, fl, d) in enumerate(self.r):
            while end and k >= end[-1][0]: end.pop()
            f = fl & 7; t = self.text(k) if op else '%s:' % (names[b] if b < len(names) else 'behaviour %d' % b)
            b += not op
            if lo <= k < hi: out('%5d %s%s%s%s' % (k, '    ' * len(end), 'OFF ' if fl & 64 else '', t, '' if f == 1 else '   => end' if not f else '   => leave %d' % (f - 1)))
            if fl >> 11: end.append((k + 1 + (fl >> 11),))


def stream(level): return open(level if os.path.exists(level) else f'{GAME}/Game/Levels/{level}.stream', 'rb').read()


def scripts(d):
    """(name, Script) of all scripts of a level"""
    o = 0
    while o + 12 <= len(d):
        t, s, v = struct.unpack_from('<III', d, o); b = d[o + 12:o + 12 + s]; o += 12 + s
        if t == 0x716 and b'TFB Script' in b[:1200]:
            i = b.index(b'TFB Script'); n = [x for x in re.findall(rb'[\x20-\x7e]{4,}', b[:i]) if x.lower().endswith(b'.ai') and b'\\' not in x]; yield (n[0].decode() if n else '?'), Script(b[i:])


if __name__ == '__main__':
    A = sys.argv[1:]
    for n, s in scripts(stream(A[0])):
        if len(A) < 2: print(len(s.r), n)
        elif n.lower() == A[1].lower(): s.show(*(int(x) for x in A[2:4]))
