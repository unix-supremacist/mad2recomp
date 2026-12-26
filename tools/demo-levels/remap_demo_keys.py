#!/usr/bin/env python3
"""Remap a demo level's external handle table from demo-global top indices to
hybrid-global top indices (retail top entries unchanged + 10 demo-only roots
appended at the end).

External keys in a .bld's chunk 2 are handles:
  ihash('global.bld.<top-index>GLOB_ASSET<top-index>')
A demo level was compiled against the demo global's top-level indices, while
retail levels use the retail global's indices.  This remaps only the keys that
match demo-global top-level handles; asset/resource keys are left untouched.

usage: remap_demo_keys.py <demo_global_raw> <retail_global_raw> <in_raw> <out_raw>
"""
import sys,struct,difflib,os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/mango_uttp'))
from igz import Level

def ihash(s):
 d=s.encode('latin1'); n=len(d)
 if n<=0: return 0
 ecx=n; edx=n>>2; rem=n&3; p=0
 for _ in range(edx):
  b0,b1,b2,b3=d[p],d[p+1],d[p+2],d[p+3]; p+=4
  edi=b0<<8; ebx=(b1+ecx)&0xffffffff; ecx=(ebx+edi)&0xffffffff
  edi=b2<<8; ebx=b3; edi=(edi+ebx)&0xffffffff; ebx=ecx
  edi=(edi<<11)&0xffffffff; ebx=(ebx<<16)&0xffffffff; edi^=ebx; ecx^=edi
  edi=ecx>>11; ecx=(ecx+edi)&0xffffffff
 if rem==1:
  edx=d[p]; edx=edx-256 if edx>=128 else edx; ecx=(ecx+edx)&0xffffffff
  eax=(ecx<<10)&0xffffffff; ecx^=eax; edx=ecx>>1; ecx=(ecx+edx)&0xffffffff
 elif rem==2:
  edx=d[p]; eax=d[p+1]; eax=(eax+ecx)&0xffffffff; edx=(edx<<8)&0xffffffff; ecx=(eax+edx)&0xffffffff
  edx=(ecx<<11)&0xffffffff; ecx^=edx; eax=ecx>>17; ecx=(ecx+eax)&0xffffffff
 elif rem==3:
  edx=d[p]; esi=d[p+1]; eax=d[p+2]; eax=eax-256 if eax>=128 else eax; eax=(eax*4)&0xffffffff
  edx=(edx<<8)&0xffffffff; esi=(esi+ecx)&0xffffffff; ecx=(esi+edx)&0xffffffff
  eax^=ecx; eax=(eax<<16)&0xffffffff; ecx^=eax   # (was *4 twice until 2026-12-22: wrong keys for indices 0-9 and 100-999)
  edx=ecx>>11; ecx=(ecx+edx)&0xffffffff
 eax=(ecx<<3)&0xffffffff; ecx^=eax
 edx=ecx>>5; ecx=(ecx+edx)&0xffffffff
 eax=(ecx<<4)&0xffffffff; ecx^=eax
 edx=ecx>>17; ecx=(ecx+edx)&0xffffffff
 eax=(ecx<<25)&0xffffffff; ecx^=eax
 eax=ecx>>6; return (eax+ecx)&0xffffffff


def top_objs(L):
    n=L.word(L.sec1+0xc); arr=L.resolve(L.word(L.sec1+0x18)); out=[]
    for i in range(n):
        raw=L.word(arr+i*4)
        if raw>>24 in (0,1):
            o=L.resolve(raw)
            if o in L.objects: out.append(o)
    return n,out
if len(sys.argv)!=5:
    raise SystemExit('usage: remap_demo_keys.py <demo_global_raw> <retail_global_raw> <in_raw> <out_raw>')
# build mapping demo top index -> hybrid top index
D=Level(sys.argv[1]); R=Level(sys.argv[2])
dn,do=top_objs(D); rn,ro=top_objs(R)
# note top array may contain non-object slots; handle by full slot identities including nonobject tokens
def slot_ids(L):
    n=L.word(L.sec1+0xc); arr=L.resolve(L.word(L.sec1+0x18)); out=[]
    for i in range(n):
        raw=L.word(arr+i*4)
        if raw>>24 in (0,1):
            o=L.resolve(raw)
            if o in L.objects: out.append((L.obj_class(o),L.name(o),o))
            else: out.append(('BAD_PLACEHOLDER',None,None))
        else: out.append(('REXT_PLACEHOLDER',None,None))
    return out
ds=slot_ids(D); rs=slot_ids(R)
# match sequences with SequenceMatcher
sm=difflib.SequenceMatcher(None,[(x[0],x[1]) for x in ds],[(x[0],x[1]) for x in rs],autojunk=False)
map_d={}
extra_order=[]
for tag,i1,i2,j1,j2 in sm.get_opcodes():
    if tag=='equal':
        for k in range(i2-i1): map_d[i1+k]=j1+k
    elif tag=='delete':
        for k in range(i1,i2): map_d[i1+k]=None; extra_order.append(i1+k)
    elif tag=='insert':
        raise SystemExit('unexpected retail-only top entries in diff: %s'%(rs[j1:j2],))
    elif tag=='replace':
        # likely some deletions paired with? handle explicitly by excluding demo-only extras
        # print for debug
        print('replace',i1,i2,j1,j2,ds[i1:i2][:3],rs[j1:j2][:3])
        raise SystemExit('replace block unsupported')
# hybrid base top entries = retail top entries (rn indices), then appended demo-only roots in demo order
assert extra_order and len(extra_order)==10, extra_order
for k,i in enumerate(extra_order): map_d[i]=rn+k
# sanity: demo-only roots should be our 10 demo-only names
print('demo top',dn,'retail top',rn,'extra',len(extra_order),'hybrid top',rn+len(extra_order))
# build key map
old2new={}
for i,ni in map_d.items():
    oldk=ihash('global.bld.%dGLOB_ASSET%d'%(i,i))
    newk=ihash('global.bld.%dGLOB_ASSET%d'%(ni,ni))
    old2new[oldk]=newk
# patch input
inp=sys.argv[3]; out=sys.argv[4]
d=bytearray(open(inp,'rb').read())
sec0=struct.unpack_from('<I',d,0x10)[0]
cnt,rel=struct.unpack_from('<II',d,sec0+0x10)
pos=sec0+rel; base=None; count=None
for _ in range(cnt):
    ty,u1,u2,c,st,h=struct.unpack_from('<6I',d,pos)
    if ty==2: base=pos+0x18; count=c; break
    pos+=st
assert base is not None
keys=struct.unpack_from('<%dI'%count,d,base)
hits=0; changed=0; unmatched=[]
for i,k in enumerate(keys):
    if k in old2new:
        hits+=1; nk=old2new[k]
        if nk!=k:
            struct.pack_into('<I',d,base+i*4,nk); changed+=1
    else: unmatched.append((i,k))
open(out,'wb').write(d)
print(f'{os.path.basename(inp)}: {count} ext keys, {hits} global.bld handles matched, {changed} remapped, {len(unmatched)} other')
# also show remap changes of interest

