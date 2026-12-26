#!/usr/bin/env python3
"""Rebase PE32 DLLs into a shared guest address space.

XRC translates PE images at their preferred image base. Every Alchemy DLL
prefers 0x10000000, so a multi-module recomp has to relocate them first.
This applies the PE base-relocation table, updates OptionalHeader.ImageBase,
and leaves the import table for the runtime to bind.
"""
import argparse
import os
import struct
import sys


def u16(b, o): return struct.unpack_from("<H", b, o)[0]
def u32(b, o): return struct.unpack_from("<I", b, o)[0]
def p16(b, o, v): struct.pack_into("<H", b, o, v)
def p32(b, o, v): struct.pack_into("<I", b, o, v)


def parse(b):
    if b[:2] != b"MZ":
        raise ValueError("not MZ")
    pe = u32(b, 0x3c)
    if b[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not PE")
    ns = u16(b, pe + 6)
    osz = u16(b, pe + 20)
    opt = pe + 24
    magic = u16(b, opt)
    if magic != 0x10b:
        raise ValueError("not PE32")
    ib = u32(b, opt + 28)
    dd = opt + 96
    rel_rva, rel_sz = u32(b, dd + 40), u32(b, dd + 44)
    sec = opt + osz
    sections = []
    for i in range(ns):
        o = sec + 40 * i
        name = b[o:o + 8].rstrip(b"\0").decode("latin1")
        vs, va, rs, ro = u32(b, o + 8), u32(b, o + 12), u32(b, o + 16), u32(b, o + 20)
        sections.append((name, va, max(vs, rs), ro, rs))
    return pe, opt, ib, rel_rva, rel_sz, sections


def rva_to_off(rva, sections):
    for _, va, size, ro, rs in sections:
        if va <= rva < va + size:
            if rva - va >= rs:
                raise ValueError(f"RVA {rva:08x} has no file backing")
            return ro + (rva - va)
    raise ValueError(f"RVA {rva:08x} not in a section")


def rebase(src, dst, new_base):
    b = bytearray(open(src, "rb").read())
    pe, opt, old_base, rel_rva, rel_sz, sections = parse(b)
    if not rel_rva or not rel_sz:
        raise ValueError("no base relocation directory")
    delta = (new_base - old_base) & 0xffffffff
    if delta == 0:
        open(dst, "wb").write(b)
        return 0
    count = 0
    pos = rva_to_off(rel_rva, sections)
    end = pos + rel_sz
    while pos + 8 <= end:
        page = u32(b, pos)
        block = u32(b, pos + 4)
        if block < 8 or pos + block > end:
            break
        for q in range(pos + 8, pos + block, 2):
            ent = u16(b, q)
            typ, off = ent >> 12, ent & 0xfff
            if typ == 0:
                continue
            target = page + off
            to = rva_to_off(target, sections)
            if typ == 3:  # HIGHLOW
                p32(b, to, (u32(b, to) + delta) & 0xffffffff)
                count += 1
            elif typ == 10:  # DIR64 (unusual in PE32)
                v = struct.unpack_from("<Q", b, to)[0]
                struct.pack_into("<Q", b, to, (v + delta) & 0xffffffffffffffff)
                count += 1
            elif typ in (1, 2):  # HIGH / LOW: not sufficient for a 32-bit move
                continue
            else:
                raise ValueError(f"unsupported relocation type {typ} at {target:08x}")
        pos += block
    p32(b, opt + 28, new_base)
    # Clear the optional-header checksum; it is not used by XRC or this runtime.
    p32(b, opt + 64, 0)
    open(dst, "wb").write(b)
    return count


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("dst")
    ap.add_argument("base", type=lambda s: int(s, 0))
    a = ap.parse_args()
    try:
        n = rebase(a.src, a.dst, a.base)
    except Exception as e:
        print(f"rebase: {a.src}: {e}", file=sys.stderr)
        return 1
    print(f"rebase: {os.path.basename(a.src)} -> {a.dst} base={a.base:08x} relocs={n}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
