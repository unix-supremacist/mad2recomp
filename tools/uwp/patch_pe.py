#!/usr/bin/env python3
"""Set the AppContainer characteristic (0x1000) and subsystem 6.02 in a PE32+ file in place."""
import struct, sys

def main(p):
    b = bytearray(open(p, 'rb').read())
    if b[:2] != b'MZ': raise SystemExit('not MZ')
    pe = struct.unpack_from('<I', b, 0x3c)[0]
    if b[pe:pe+4] != b'PE\0\0': raise SystemExit('not PE')
    opt = pe + 24
    if struct.unpack_from('<H', b, opt)[0] != 0x20b: raise SystemExit('not PE32+')
    struct.pack_into('<HH', b, opt + 48, 6, 2)
    dll = struct.unpack_from('<H', b, opt + 70)[0]
    struct.pack_into('<H', b, opt + 70, dll | 0x1000 | 0x100)      # AppContainer, NX
    open(p, 'wb').write(b)

if __name__ == '__main__':
    if len(sys.argv) != 2: raise SystemExit('usage: patch_pe.py FILE.exe')
    main(sys.argv[1])
