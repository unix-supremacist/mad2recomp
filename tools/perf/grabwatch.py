#!/usr/bin/env python3
"""Pointer-grab watchdog for the Wine perf runs.

Polls the X server (XWayland) once a second by *trying* to grab the pointer on the root window:
  - AlreadyGrabbed  -> another client (the Wine game) holds a pointer grab -> the user's mouse is captured.
  - Success         -> nobody holds one; we release ours immediately.
On a detected grab it writes a line to the log, runs the abort command (default: stop the perf scope) and exits 3.

usage: grabwatch.py LOGFILE [--abort 'shell command'] [--interval 1.0]
"""
import sys, time, subprocess
from Xlib import X, display

def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__); return 2
    log = args[0]
    abort = None
    interval = 1.0
    i = 1
    while i < len(args):
        if args[i] == "--abort": abort = args[i + 1]; i += 2
        elif args[i] == "--interval": interval = float(args[i + 1]); i += 2
        else: i += 1
    d = display.Display()
    root = d.screen().root
    n = 0
    with open(log, "a", buffering=1) as f:
        f.write(f"{time.strftime('%H:%M:%S')} watchdog start\n")
        while True:
            try:
                st = root.grab_pointer(False, 0, X.GrabModeAsync, X.GrabModeAsync, X.NONE, X.NONE, X.CurrentTime)
                if st == X.GrabSuccess:
                    d.ungrab_pointer(X.CurrentTime); d.flush()
                    n += 1
                else:
                    # 1 = AlreadyGrabbed, 2 = GrabInvalidTime, 3 = GrabNotViewable, 4 = GrabFrozen
                    f.write(f"{time.strftime('%H:%M:%S')} POINTER GRAB DETECTED (status {st}) after {n} clean polls\n")
                    if abort:
                        subprocess.call(abort, shell=True)
                    return 3
            except Exception as e:
                f.write(f"{time.strftime('%H:%M:%S')} probe error: {e!r}\n")
            time.sleep(interval)

if __name__ == "__main__":
    sys.exit(main())
