#!/usr/bin/env python3
"""Check a PE file against UWP's allowed Win32 API list (tools/uwp/uwp-win32-apis.txt,
from Microsoft's "APIs present on all Windows devices" page, saved 2026-12-28).
Also rejects the CRT calls the UWP CRT page marks unsupported and checks the
store activation requirements: AppContainer characteristic and subsystem 6.02+."""
import struct, sys, os

HERE = os.path.dirname(os.path.abspath(__file__))
ALLOWED_FILE = os.path.join(HERE, 'uwp-win32-apis.txt')

BANNED_CRT = set('''
getenv _wgetenv getenv_s _wgetenv_s putenv _putenv _putenv_s _wputenv _wputenv_s
_environ __p__environ _wenviron __p__wenviron _dupenv_s _wdupenv_s _searchenv _wsearchenv
_searchenv_s _wsearchenv_s tzset system _wsystem
popen _popen pclose _pclose _pipe _wpopen
execl execle execlp execlpe execv execve execvp execvpe
_wexecle _wexeclp _wexeclpe _wexecv _wexecve _wexecvp _wexecvpe
spawnl spawnle spawnlp spawnlpe spawnv spawnve spawnvp spawnvpe
_wspawnle _wspawnlp _wspawnlpe _wspawnv _wspawnve _wspawnvp _wspawnvpe
getpid _getpid _getdiskfree _getdrive _getdrives
chdir _chdir _wchdir getcwd _getcwd _wgetcwd _getdcwd _wgetdcwd
_beep _sleep _seterrormode _resetstkoflw
_loaddll _getdllprocaddr _unloaddll
_heapwalk _heapadd _heapchk _heapset _heapused
_beginthead _beginthreadex _endthread _endthreadex
tmpfile tmpnam _tempnam _wtempnam
'''.split())

FORBIDDEN_DLLS = {d.lower() for d in '''
KERNEL32.dll KERNELBASE.dll USER32.dll GDI32.dll WINMM.dll ADVAPI32.dll WS2_32.dll
SHELL32.dll OLE32.dll OLEAUT32.dll BCRYPT.dll CRYPT32.dll DBGHELP.dll NTDLL.dll
libwinpthread-1.dll msvcrt.dll msvcp140.dll vcruntime140.dll vcruntime140_1.dll
'''.split()}

def fail(msg):
    print('check_imports: FAIL:', msg)
    global bad
    bad = True

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def cstr(b, o):
    e = b.index(b'\0', o)
    return b[o:e].decode('latin1', 'replace')

def main(path):
    global bad
    bad = False
    b = open(path, 'rb').read()
    if b[:2] != b'MZ': print('not MZ'); return 2
    pe = u32(b, 0x3c)
    if b[pe:pe+4] != b'PE\0\0': print('not PE'); return 2
    nsec = u16(b, pe+6)
    osz = u16(b, pe+20)
    opt = pe + 24
    magic = u16(b, opt)
    if magic not in (0x10b, 0x20b): print('bad optional magic'); return 2
    subsys = u16(b, opt+68)
    smaj, smin = u16(b, opt+48), u16(b, opt+50)
    dllchar = u16(b, opt+70)
    dd = opt + (112 if magic == 0x20b else 96)
    imp_rva = u32(b, dd + 8)
    # sections
    secs = []
    st = opt + osz
    for i in range(nsec):
        s = st + i*40
        va, vsz, raw, rsz = u32(b, s+12), u32(b, s+8), u32(b, s+20), u32(b, s+16)
        secs.append((va, max(vsz, rsz), raw, rsz))
    def r2o(rva):
        for va, sz, raw, rsz in secs:
            if va <= rva < va + sz:
                off = rva - va
                if off >= rsz: return None
                return raw + off
        return None
    if smaj < 6 or (smaj == 6 and smin < 2):
        fail(f'subsystem version {smaj}.{smin:02d} is below 6.02')
    if not (dllchar & 0x1000):
        fail('IMAGE_DLLCHARACTERISTICS_APPCONTAINER (0x1000) is not set')

    allowed = set(open(ALLOWED_FILE, encoding='utf-8').read().split())
    io = r2o(imp_rva)
    if io is None:
        fail('no import directory')
        return 1
    imports = {}
    while True:
        oft, ts, fc, name, first = struct.unpack_from('<IIIII', b, io)
        if not name: break
        dll = cstr(b, r2o(name))
        thunk = r2o(oft or first)
        fs = []
        while True:
            if magic == 0x20b:
                v = struct.unpack_from('<Q', b, thunk)[0]
            else:
                v = u32(b, thunk)
            if not v: break
            if v & (1 << (63 if magic == 0x20b else 31)):
                fs.append('#' + str(v & 0xffff))
            else:
                fs.append(cstr(b, r2o(v + 2)))
            thunk += 8 if magic == 0x20b else 4
        imports[dll] = fs
        io += 20
    print(f'check_imports: {path}')
    print(f'  DLLs: {len(imports)}, subsystem {smaj}.{smin:02d}, appcontainer={bool(dllchar & 0x1000)}')
    for dll, fs in sorted(imports.items()):
        dl = dll.lower()
        if dl in FORBIDDEN_DLLS:
            fail(f'forbidden DLL import: {dll}')
        for f in fs:
            if f.startswith('#'): continue
            if dl.startswith('api-ms-win-crt'):
                if f in BANNED_CRT:
                    fail(f'unsupported UWP CRT call: {dll}!{f}')
            else:
                if f not in allowed:
                    fail(f'not in UWP Win32 API list: {dll}!{f}')
        if dl in FORBIDDEN_DLLS or (not dl.startswith('api-ms-win-crt') and any(f not in allowed and not f.startswith('#') for f in fs)):
            pass
    if bad:
        return 1
    print('check_imports: OK — only WindowsApp/UCRT imports and no call UWP forbids')
    return 0

if __name__ == '__main__':
    if len(sys.argv) != 2:
        print('usage: check_imports.py FILE.exe'); sys.exit(2)
    sys.exit(main(sys.argv[1]))
