"""cursor_probe.py OUT.png [SECS]: move the pointer of the display in $DISPLAY to the middle and save the pointer picture the X server shows.
Run inside a nested display (gamescope --backend headless), not on the desktop: it moves the pointer."""
import ctypes as C, sys, time
from PIL import Image
time.sleep(float(sys.argv[2]) if len(sys.argv) > 2 else 0)
x, f = C.CDLL('libX11.so.6'), C.CDLL('libXfixes.so.3')
class I(C.Structure): _fields_ = [('x', C.c_short), ('y', C.c_short), ('w', C.c_ushort), ('h', C.c_ushort), ('xhot', C.c_ushort), ('yhot', C.c_ushort), ('serial', C.c_ulong), ('px', C.POINTER(C.c_ulong)), ('atom', C.c_ulong), ('name', C.c_char_p)]
x.XOpenDisplay.restype = C.c_void_p; f.XFixesGetCursorImage.restype = C.POINTER(I); f.XFixesGetCursorImage.argtypes = [C.c_void_p]
x.XDefaultRootWindow.argtypes = [C.c_void_p]; x.XDefaultRootWindow.restype = C.c_ulong
x.XWarpPointer.argtypes = [C.c_void_p, C.c_ulong, C.c_ulong, C.c_int, C.c_int, C.c_uint, C.c_uint, C.c_int, C.c_int]; x.XSync.argtypes = [C.c_void_p, C.c_int]
d = x.XOpenDisplay(None)
for px in (300, 320): x.XWarpPointer(d, 0, x.XDefaultRootWindow(d), 0, 0, 0, 0, px, 200); x.XSync(d, 0); time.sleep(.5)
i = f.XFixesGetCursorImage(d).contents
im = Image.new('RGBA', (i.w, i.h)); im.putdata([((p >> 16) & 255, (p >> 8) & 255, p & 255, (p >> 24) & 255) for p in (i.px[k] for k in range(i.w * i.h))])
bg = Image.new('RGBA', im.size, (90, 120, 160, 255)); bg.alpha_composite(im); bg.resize((i.w * 8, i.h * 8), 0).save(sys.argv[1])
print('cursor', i.w, i.h, 'hot', i.xhot, i.yhot, 'opaque', sum(1 for a in im.getchannel('A').getdata() if a))
