#!/usr/bin/env python3
"""Look into (or write to) the guest memory of a test run. Only for processes started by run_game.sh.
usage: peek.py RUN_NAME find NAME          objects whose name (word 2) is NAME, with their first words
       peek.py RUN_NAME words ADDR [N]     peek.py RUN_NAME text ADDR [N] (UTF-16)     peek.py RUN_NAME poke ADDR VALUE...
       peek.py RUN_NAME refs ADDR          words that hold ADDR"""
import os, re, struct, subprocess, sys
def pid_of(run):
    for p in filter(str.isdigit, os.listdir('/proc')):
        try:
            if b'bin/mad2-retail' in open(f'/proc/{p}/cmdline', 'rb').read() and f'/{run}/ov'.encode() in open(f'/proc/{p}/environ', 'rb').read(): return int(p)
        except OSError: pass
    sys.exit(f'no running game named {run}')
class Mem:
    def __init__(s, run):
        s.pid = pid_of(run); exe = [a for a in open(f'/proc/{s.pid}/cmdline').read().split('\0') if a.endswith('bin/mad2-retail')][0]; base = 0
        sy = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run(['nm', exe], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3}
        if open(exe, 'rb').read(18)[16] == 3:
            base = min(int(l.split('-')[0], 16) for l in open(f'/proc/{s.pid}/maps') if exe in l)
        s.f = open(f'/proc/{s.pid}/mem', 'r+b', buffering=0); s.g = 0
        s.g = s.raw(base + sy['xrc_mem'], 4); s.gt = base + sy['g_heap_top']; s.top = struct.unpack('<I', s.rawb(s.gt, 4))[0]
    def rawb(s, a, n): s.f.seek(a); return s.f.read(n)
    def raw(s, a, n): return int.from_bytes(s.rawb(a, n), 'little')
    def rd(s, a, n): return s.rawb(s.g + a, n)
    def w(s, a): return struct.unpack('<I', s.rd(a, 4))[0]
    def wr(s, a, v): s.f.seek(s.g + a); s.f.write(struct.pack('<I', v))
    def heap(s):
        if not hasattr(s, 'h'):
            b = bytearray()
            for a in range(0x80000000, s.top, 1 << 24): b += s.rd(a, min(1 << 24, s.top - a))
            s.h = bytes(b)
        return s.h
    def scan(s, b): return [0x80000000 + m.start() for m in re.finditer(re.escape(b), s.heap())]
    def refs(s, a): return [x for x in s.scan(struct.pack('<I', a)) if not x & 3]
    def find(s, name): return [r - 8 for a in s.scan(name.encode() + b'\0') for r in s.refs(a) if 0x10000000 < s.w(r - 8) < 0x80000000]
if __name__ == '__main__':
    m = Mem(sys.argv[1]); c = sys.argv[2]; x = sys.argv[3]
    show = lambda a, n=20: print(f'{a:08x}:', ' '.join(f'{v:08x}' for v in struct.unpack(f'<{n}I', m.rd(a, 4 * n))))
    if c == 'find': [show(o) for o in m.find(x)]
    elif c == 'words': show(int(x, 16), int(sys.argv[4]) if len(sys.argv) > 4 else 20)
    elif c == 'text': print(repr(m.rd(int(x, 16), 2 * (int(sys.argv[4]) if len(sys.argv) > 4 else 40)).decode('utf-16le', 'replace')))
    elif c == 'refs': print(' '.join(f'{r:08x}' for r in m.refs(int(x, 16))[:40]))
    elif c == 'poke': [m.wr(int(x, 16) + 4 * i, int(v, 0)) for i, v in enumerate(sys.argv[4:])]
