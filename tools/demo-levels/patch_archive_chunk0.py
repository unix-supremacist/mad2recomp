#!/usr/bin/env python3
"""Patch a raw level.bld change into a packed .bld archive by rewriting only
the level.bld's first compressed chunk in place.

Needed for demo-level archives (notably ConvoyChase_Demo.bld) whose pak files
split across both compact chunk-property tables.  mad2repack replace/pack
recomputes those tables with a two-table heuristic and produces an archive the
game cannot load.  All demo-level key edits fall inside raw chunk 0, so we
recompress only that chunk (same aligned sector size) and preserve the rest of
the original archive byte-for-byte.

usage: patch_archive_chunk0.py <original_packed_bld> <original_raw_level> <patched_raw_level> <out_packed_bld>
"""
import sys,struct,zlib,os
if len(sys.argv)!=5:
    raise SystemExit('usage: patch_archive_chunk0.py <orig_packed_bld> <orig_raw_level> <patched_raw_level> <out_packed_bld>')
arch_path, orig_raw_path, patched_raw_path, out_path = sys.argv[1:5]
arch=open(arch_path,'rb').read(); orig=open(orig_raw_path,'rb').read(); patched=open(patched_raw_path,'rb').read()
assert len(orig)==len(patched)
assert patched[0x8000:]==orig[0x8000:], 'this patcher only supports edits inside raw chunk 0 (first 0x8000 bytes)'
magic,ver,fts,fc,hsd,mpi,nto,nts,r0,r1,r2,r3=struct.unpack_from('<12I',arch,0)
assert mpi==1
descbase=0x30+fc*4
crcs=struct.unpack_from('<%dI'%fc,arch,0x30)
desc=[struct.unpack_from('<3I',arch,descbase+i*12) for i in range(fc)]
nt=arch[nto:nto+nts]; noffs=struct.unpack_from('<%dI'%fc,nt,0)
names=[]
for o in noffs:
 e=nt.find(b'\0',o); names.append(nt[o:e].decode())
idx=names.index('level.bld')
off,size,mode=desc[idx]
assert size==len(orig), (hex(size),len(orig))
assert arch[off:off+2] != b''
cs=struct.unpack_from('>H',arch,off)[0]
dec=zlib.decompress(arch[off+2:off+2+cs])
assert dec==orig[:0x8000], 'chunk0 mismatch'
def align(x,a=0x800): return (x+a-1)//a*a
orig_sz=align(2+cs)
newc=zlib.compress(patched[:0x8000],9)
new_sz=align(2+len(newc))
assert new_sz==orig_sz, (hex(orig_sz),hex(new_sz),len(newc),cs)
out=bytearray(arch)
out[off:off+new_sz]=b'\0'*new_sz
struct.pack_into('>H',out,off,len(newc))
out[off+2:off+2+len(newc)]=newc
assert zlib.decompress(bytes(out[off+2:off+2+len(newc)]))==patched[:0x8000]
# verify rest of level chunks bytes untouched and raw content if unpacked
open(out_path,'wb').write(out)
print(f'{os.path.basename(out_path)}: patched level chunk0 at {hex(off)} cs {cs}->{len(newc)} sectors {orig_sz//0x800} unchanged, file size {len(out)}')
