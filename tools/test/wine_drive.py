#!/usr/bin/env python3
"""wine_run.sh's other half: wine_drive.py SCOPE SECS PICTURE_PREFIX "SEC ..." "SEC[+LEN]:KEY ..." presses keys on the scope's own display and takes its pictures."""
import ctypes, os, subprocess, sys, time
unit, secs, out, at, keys = sys.argv[1], float(sys.argv[2]), *sys.argv[3:6]; t0 = time.time(); cg = None


def env():
    """DISPLAY and gamescope socket of the scope (never the user's own display)"""
    p = subprocess.run(['systemctl', '--user', 'show', unit + '.scope', '-p', 'ControlGroup', '--value'], capture_output=True, text=True).stdout.strip(); d = {}
    try: pids = open(f'/sys/fs/cgroup{p}/cgroup.procs').read().split() if p else []
    except OSError: pids = []
    for pid in pids:
        try: e = dict(x.split('=', 1) for x in open(f'/proc/{pid}/environ', errors='replace').read().split('\0') if '=' in x)
        except OSError: continue
        g = e.get('GAMESCOPE_WAYLAND_DISPLAY', '')
        if g.startswith('gamescope-'): d['g'] = g; d['x'] = e.get('DISPLAY')
    return d if d.get('x') and d['x'] != os.environ.get('DISPLAY') else None


todo = [(float(s), 'shot', s) for s in at.split()]
for k in keys.split():
    t, name = k.split(':'); a, _, n = t.partition('+'); todo += [(float(a), 'down', name), (float(a) + float(n or 0.15), 'up', name)]
where = dpy = None; X = T = None
for t, what, arg in sorted(todo):
    time.sleep(max(0, t0 + t - time.time())); where = where or env()
    if not where: print(f'{t}: no display yet', flush=True); continue
    if what == 'shot':
        subprocess.run(['timeout', '5', 'gamescopectl', 'screenshot', f'{out}-{arg}.png'], env={**os.environ, 'GAMESCOPE_WAYLAND_DISPLAY': where['g']}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); continue
    if not dpy:
        X, T = ctypes.CDLL('libX11.so.6'), ctypes.CDLL('libXtst.so.6'); X.XOpenDisplay.restype = ctypes.c_void_p; X.XStringToKeysym.restype = ctypes.c_ulong
        X.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]; X.XFlush.argtypes = [ctypes.c_void_p]; T.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]; dpy = X.XOpenDisplay(where['x'].encode())
        if not dpy: print('display does not open'); dpy = None; continue
    if arg.startswith('Button'): T.XTestFakeButtonEvent(ctypes.c_void_p(dpy), int(arg[6:]), what == 'down', 0); X.XFlush(dpy); continue
    T.XTestFakeKeyEvent(dpy, X.XKeysymToKeycode(dpy, X.XStringToKeysym(arg.encode())), what == 'down', 0); X.XFlush(dpy)
time.sleep(max(0, t0 + secs - time.time()))
