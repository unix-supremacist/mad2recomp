"""mopp.py: Havok 5.5 collision search trees (hkpMoppCode): walk() reads one, build() writes one.
Code object: +0x10 origin (lower corner - .05) and scale 254*65536/largest extent, +0x24 size, +0x30 code. Coordinates in the code: bytes, one step = largest extent/254.
10..12 split x/y/z (max of the left, min of the right, 1-byte jump); 20..22 the same with one limit; 23..25 with two 2-byte jumps; 26..28 only between two limits; 29..2b the same with 3 bytes;
13..1c split along a diagonal; 01..04 finer steps from a new origin; 05..07 jump; 09..0b add to / set the triangle number; 30..4f, 50..53 triangle."""
import numpy as np, collections


def walk(code, org, scale):
    """[(triangle, lower corner, upper corner)] and the opcodes used"""
    step0 = 65536 / scale; out = []; used = collections.Counter(); todo = [(0, 0, np.array(org, float), step0, np.full(3, -1e9), np.full(3, 1e9))]; u = lambda i, n: int.from_bytes(code[i:i + n], 'big')
    while todo:
        pc, key, o, st, lo, hi = todo.pop()
        while True:
            c = code[pc]; used[c] += 1
            if c == 0: break
            if 1 <= c <= 4: o = o + np.array([code[pc + 1], code[pc + 2], code[pc + 3]]) * st; st = st / (1 << c); pc += 4
            elif c == 5: pc += 2 + u(pc + 1, 1)
            elif c == 6: pc += 3 + u(pc + 1, 2)
            elif c == 7: pc += 4 + u(pc + 1, 3)
            elif c == 9: key += u(pc + 1, 1); pc += 2
            elif c == 10: key += u(pc + 1, 2); pc += 3
            elif c == 11: key = u(pc + 1, 4); pc += 5
            elif 0x10 <= c <= 0x1c:
                l2, h2 = lo.copy(), hi.copy()
                if c <= 0x12: k = c - 0x10; h2[k] = min(hi[k], o[k] + st * code[pc + 1]); l2[k] = max(lo[k], o[k] + st * code[pc + 2])
                todo.append((pc + 4 + code[pc + 3], key, o, st, l2, hi)); hi = h2; pc += 4
            elif 0x20 <= c <= 0x22:
                k = c - 0x20; l2, h2 = lo.copy(), hi.copy(); h2[k] = min(hi[k], o[k] + st * code[pc + 1]); l2[k] = max(lo[k], o[k] + st * code[pc + 1]); todo.append((pc + 3 + code[pc + 2], key, o, st, l2, hi)); hi = h2; pc += 3
            elif 0x23 <= c <= 0x25:
                k = c - 0x23; l2, h2 = lo.copy(), hi.copy(); h2[k] = min(hi[k], o[k] + st * code[pc + 1]); l2[k] = max(lo[k], o[k] + st * code[pc + 2]); todo.append((pc + 7 + u(pc + 5, 2), key, o, st, l2, hi)); hi = h2; pc += 7 + u(pc + 3, 2)
            elif 0x26 <= c <= 0x28: k = c - 0x26; lo, hi = lo.copy(), hi.copy(); lo[k] = max(lo[k], o[k] + st * code[pc + 1]); hi[k] = min(hi[k], o[k] + st * code[pc + 2]); pc += 3
            elif 0x29 <= c <= 0x2b: k = c - 0x29; lo, hi = lo.copy(), hi.copy(); lo[k] = max(lo[k], org[k] + step0 / 65536 * u(pc + 1, 3)); hi[k] = min(hi[k], org[k] + step0 / 65536 * u(pc + 4, 3)); pc += 7
            elif 0x30 <= c <= 0x4f: out.append((key + c - 0x30, lo, hi)); break
            elif 0x50 <= c <= 0x53: out.append((key + u(pc + 1, c - 0x4f), lo, hi)); break
            else: raise ValueError('opcode %02x at %x' % (c, pc))
    return out, used


def build(V, T, slack=0):
    """V in the shape's own coordinates; (code, origin, scale); slack: a box is only cut where that saves this part of its size (smaller code, a little more work for the game)"""
    P = V[T[:, :3]]; org = V.min(0) - .05; ext = (V.max(0) + .05 - org).max(); st0 = ext / 254; pl, ph = P.min(1), P.max(1); mid = P.mean(1)
    def node(I, o, st, bl, bh):
        """I: triangles; o, st: origin and step of the code here; bl, bh: box known so far (meters)"""
        a, b = pl[I].min(0), ph[I].max(0); size = (b - a).max() / st + 2; pre = b''; c = 0
        while c < 4 and size * 2 ** (c + 1) < 250: c += 1                                                 # small part of a big level: finer steps from a new origin
        if c and st > .1:
            q = np.floor((a - o - .01) / st).clip(0, 255); o = o + q * st; st = st / 2 ** c; pre = bytes((c, *q.astype(int)))
        fl = lambda x: np.floor((x - o - .01) / st).clip(0, 254).astype(int); ce = lambda x: np.ceil((x - o + .01) / st).clip(1, 255).astype(int); l, h = fl(a), ce(b)
        cut = pre + b''.join(bytes((0x26 + k, l[k], h[k])) for k in range(3) if a[k] > bl[k] + max(st, slack * (bh[k] - bl[k])) or b[k] < bh[k] - max(st, slack * (bh[k] - bl[k])))
        if len(I) == 1: return cut + (bytes((0x30 + I[0],)) if I[0] < 32 else bytes((0x51, I[0] >> 8, I[0] & 255)) if I[0] < 65536 else bytes((0x52, I[0] >> 16, I[0] >> 8 & 255, I[0] & 255)))
        k = int((mid[I].max(0) - mid[I].min(0)).argmax()); J = I[np.argsort(mid[I, k], kind='stable')]; x, y = J[:len(J) // 2], J[len(J) // 2:]; ha, lb = ph[x, k].max(), pl[y, k].min(); h2, l2 = b.copy(), a.copy(); h2[k] = ha; l2[k] = lb
        A, B = node(x, o, st, a, h2), node(y, o, st, l2, b); u, v = ce(np.full(3, ha))[k], fl(np.full(3, lb))[k]
        if len(A) < 256: return cut + bytes((0x10 + k, u, v, len(A))) + A + B
        if len(A) < 65536: return cut + bytes((0x23 + k, u, v, 0, 0)) + len(A).to_bytes(2, 'big') + A + B
        return cut + bytes((0x23 + k, u, v, 0, 0, 0, 4)) + b'\x07' + len(B).to_bytes(3, 'big') + B + A   # too far for two bytes: the left part (behind a long jump) comes last
    return node(np.arange(len(T)), org, st0, np.full(3, -1e9), np.full(3, 1e9)), org, 65536 / st0


def check(code, org, scale, V, T):
    """(every triangle exactly once, largest distance a triangle sticks out of its box, opcodes)"""
    r, used = walk(code, org, scale); P = V[T[:, :3]]; n = collections.Counter(k for k, _, _ in r); out = max(max((l - P[k].min(0)).max(), (P[k].max(0) - h).max()) for k, l, h in r if k < len(T)); return sorted(n) == list(range(len(T))) and max(n.values()) == 1, out, used
