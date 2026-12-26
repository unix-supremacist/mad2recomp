#!/usr/bin/env python3
"""Build a hybrid global.bld: pristine retail global + the 10 demo-only top-level roots.

The 10 roots are appended after all retail top-level entries, so every existing
retail top-level index is preserved and retail levels keep resolving unchanged.
The demo-only ValueInfos are also registered in the global_win.lvl
ScriptGroupStack (as in the demo global).

usage: build_hybrid_global.py <demo_global_raw> <retail_global_raw> <out_raw>
"""
import sys,struct,bisect,os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/mango_uttp'))
from igz import Level
if len(sys.argv)!=4:
    raise SystemExit('usage: build_hybrid_global.py <demo_global_raw> <retail_global_raw> <out_raw>')
SRC,DST,OUT=sys.argv[1],sys.argv[2],sys.argv[3]
w=Level(SRC); u=Level(DST)
def align(n,a): return (n+a-1)&~(a-1)
def encode_nibble(vals):
    out=bytearray(); cur=0; have=False
    def emit(nib):
        nonlocal cur,have
        if not have: cur=nib&0xf; have=True
        else: cur|=(nib&0xf)<<4; out.append(cur); have=False
    prev=0
    for v in vals:
        if v<prev+4 or (v-prev-4)%4: raise ValueError(hex(v))
        delta=(v-prev-4)//4
        while True:
            nib=delta&7; delta>>=3
            if delta: nib|=8
            emit(nib)
            if not delta: break
        prev=v
    if have: out.append(cur)
    return bytes(out)
# source top objects not in retail by (class,name)
def top_objs(L):
    top=L.word(L.sec1+0x0c); arr=L.resolve(L.word(L.sec1+0x18)); out=[]
    for i in range(top):
        raw=L.word(arr+i*4)
        if raw>>24 not in (0,1): continue
        t=L.resolve(raw)
        if t in L.objects: out.append(t)
    return top,arr,out
stop,sarr,sobj=top_objs(w); utop,uarr,uobj=top_objs(u)
unames={(u.obj_class(a),u.name(a)) for a in uobj}
roots=[a for a in sobj if (w.obj_class(a),w.name(a)) not in unames]
print('roots',[(hex(a),w.obj_class(a),w.name(a)) for a in roots])
# traverse object graph (only objects, should be simple)
visited=set(); order=[]; q=[]
for a in roots:
    if a not in visited: visited.add(a); order.append(a); q.append(a)
ptr_plan={}
while q:
    a=q.pop(0); c=w.obj_class(a); sz=w.osize(a); assert c in u.class_names, c
    i=bisect.bisect_left(w.locs_sorted,a)
    while i<len(w.locs_sorted) and w.locs_sorted[i]<a+sz:
        loc=w.locs_sorted[i]; i+=1; off=loc-a
        if loc in w.fix[5]: continue
        if loc in w.fix[6]:
            raw=w.word(loc)
            if raw==0: ptr_plan[loc]=('zero',None); continue
            t=w.resolve(raw); assert t in w.objects, (w.describe(a),hex(off),hex(raw),hex(t or 0))
            # boundary by (class,name) if exists in u
            matches=u.find(w.obj_class(t), w.name(t)) if w.name(t) else []
            if matches:
                ptr_plan[loc]=('boundary',matches[0])
            else:
                if t not in visited: visited.add(t); order.append(t); q.append(t)
                ptr_plan[loc]=('obj',t)
        elif loc in w.fix[7]:
            idx=w.word(loc)&0x7fffffff; ptr_plan[loc]=('ext',w.ext_keys[idx])
        elif loc in w.fix[4]:
            ptr_plan[loc]=('str',w.str_at(loc))
        elif loc in w.fix[0xc]: raise ValueError('handle in simple clone')
        elif loc in w.fix[0xf]: raise ValueError('fix0f in simple clone')
print('order',[(hex(a),w.obj_class(a),w.name(a)) for a in order])
cur=align(u.sec1_size,16); obj_off={}
for a in order: obj_off[a]=cur; cur=align(cur+w.osize(a),16)
old_top_raw=u.word(u.sec1+0x18); old_top_abs=u.resolve(old_top_raw)
new_top_off=align(cur,16); new_top_count=utop+len(roots); new_end=align(new_top_off+new_top_count*4,4)
# locate retail global_win.lvl ScriptGroupStack holding Controller_Cam_X and extend with demo-only ValueInfos
cam=u.find('ValueInfo','Controller_Cam_X')[0]
target_stack=None
for ss in u.find('ScriptSet'):
    raw=u.word(ss+0x20)
    if raw>>24 not in (0,1): continue
    st=u.resolve(raw)
    if st in u.objects and u.obj_class(st)=='ScriptGroupStack':
        li=u.list_info(st)
        if li and li[1]==5:
            vals=[u.resolve(u.word(li[0]+i*4)) for i in range(5)]
            if cam in vals: target_stack=st; break
assert target_stack, 'retail global_win stack not found'
sli=u.list_info(target_stack); old_sarr=sli[0]; sn=sli[1]
print('retail global_win stack',hex(target_stack),'old array',hex(old_sarr),'n',sn)
stack_roots=[a for a in roots if w.obj_class(a)=='ValueInfo']
new_sarr_off=align(new_end,4); new_sarr_count=sn+len(stack_roots)
new_arr_end=new_sarr_off+new_sarr_count*4
new_sec1=bytearray(new_arr_end); new_sec1[:u.sec1_size]=u.d[u.sec1:u.sec1+u.sec1_size]
# copy old stack array values and append demo-only ValueInfo offsets
for i in range(sn): struct.pack_into('<I',new_sec1,new_sarr_off+i*4,u.word(old_sarr+i*4))
for j,a in enumerate(stack_roots): struct.pack_into('<I',new_sec1,new_sarr_off+(sn+j)*4,obj_off[a])
# update stack count and array pointer (relative to sec1)
struct.pack_into('<I',new_sec1,(target_stack-u.sec1)+8,new_sarr_count)
struct.pack_into('<I',new_sec1,(target_stack-u.sec1)+0x14,new_sarr_off)
# strings
tstr_payload=[c for c in u.chunks if c['type']==1][0]['payload']; orig_count=len(u.tstr)
q0=0
for _ in range(orig_count): q0=tstr_payload.index(b'\0',q0)+1
tstr_consumed=q0; tstr_list=list(u.tstr); tstr_map={s:i for i,s in enumerate(tstr_list)}; new_strings=[]
def intern_str(s):
    if s in tstr_map: return tstr_map[s]
    idx=len(tstr_list); tstr_list.append(s); tstr_map[s]=idx; new_strings.append(s); return idx
ext_list=list(u.ext_keys); ext_map={}
for i,k in enumerate(ext_list): ext_map.setdefault(k,i)
new_ext=[]
def intern_ext(k):
    if k in ext_map: return ext_map[k]
    idx=len(ext_list); ext_list.append(k); ext_map[k]=idx; new_ext.append(k); return idx
new_rvtb=[]; new_rstr=[]; new_rofs=[]; new_rext=[]
for a in order:
    c=w.obj_class(a); sz=w.osize(a); noff=obj_off[a]; buf=bytearray(w.d[a:a+sz]); struct.pack_into('<I',buf,0,u.class_names.index(c))
    i=bisect.bisect_left(w.locs_sorted,a)
    while i<len(w.locs_sorted) and w.locs_sorted[i]<a+sz:
        src=w.locs_sorted[i]; i+=1; off=src-a
        if src in w.fix[5]: continue
        if src in w.fix[4]: struct.pack_into('<I',buf,off,intern_str(w.str_at(src))); new_rstr.append(noff+off)
        elif src in w.fix[6]:
            kind,val=ptr_plan[src]
            v=0 if kind=='zero' else (obj_off[val] if kind=='obj' else val-u.sec1)
            struct.pack_into('<I',buf,off,v); new_rofs.append(noff+off)
        elif src in w.fix[7]:
            kind,val=ptr_plan[src]; struct.pack_into('<I',buf,off,0x80000000|intern_ext(val)); new_rext.append(noff+off)
    new_sec1[noff:noff+sz]=buf; new_rvtb.append(noff)
# top array
for i in range(utop): struct.pack_into('<I',new_sec1,new_top_off+i*4,u.word(old_top_abs+i*4))
for j,a in enumerate(roots): struct.pack_into('<I',new_sec1,new_top_off+(utop+j)*4,obj_off[a])
struct.pack_into('<I',new_sec1,0x0c,new_top_count); struct.pack_into('<I',new_sec1,0x10,new_top_count)
old_backing=u.word(u.sec1+0x14); struct.pack_into('<I',new_sec1,0x14,(old_backing&0xff000000)|(new_top_count*4)); struct.pack_into('<I',new_sec1,0x18,new_top_off)
# chunks
raw={ch['type']:u.dec(ch['payload'],ch['count']) for ch in u.chunks if ch['type'] in (4,5,6,7,0xc,0xf)}
rvtb=sorted(list(raw[5])+new_rvtb); rstr=sorted(list(raw[4])+new_rstr)
rofs=list(raw[6]); rext=list(raw[7]); ors=old_top_raw; ore=ors+utop*4
for arr in (rofs,rext,rstr):
    for i,v in enumerate(arr):
        if ors<=v<ore: arr[i]=new_top_off+(v-ors)
rofs+=new_rofs+[new_top_off+(utop+j)*4 for j in range(len(roots))]+[new_sarr_off+i*4 for i in range(new_sarr_count)]; rext+=new_rext
for arr in (rofs,rext,rstr): arr.sort()
new_tstr=bytearray(tstr_payload[:tstr_consumed])
for s in new_strings: new_tstr+=s.encode('latin1')+b'\0'
new_extp=bytearray([c for c in u.chunks if c['type']==2][0]['payload'])
for k in new_ext: new_extp+=struct.pack('<I',k)
payloads={1:(bytes(new_tstr),len(tstr_list)),2:(bytes(new_extp),len(ext_list)),4:(encode_nibble(rstr),len(rstr)),5:(encode_nibble(rvtb),len(rvtb)),6:(encode_nibble(rofs),len(rofs)),7:(encode_nibble(rext),len(rext))}
def rebuild_sec0(lv,payloads):
    d=lv.d; sec0=lv.sec0; ctoff=struct.unpack_from('<I',d,sec0+0x14)[0]; out=bytearray(d[sec0:sec0+ctoff])
    for ch in lv.chunks:
        ty=ch['type']; hdr=bytearray(d[ch['off']:ch['off']+0x18])
        if ty in payloads: payload,count=payloads[ty]
        else: payload,count=ch['payload'],ch['count']
        stride=align(0x18+len(payload),4); struct.pack_into('<I',hdr,0x0c,count); struct.pack_into('<I',hdr,0x10,stride)
        out+=hdr+payload
        pad=stride-0x18-len(payload)
        if pad>0: out+=b'\0'*pad
    return bytes(out)
def assemble(lv,ns0,ns1):
    d=lv.d; n=len(lv.sections); secdata=[ns0,ns1]+[d[so:so+ss] for so,ss,sa,sf in lv.sections[2:]]
    cur=0x10+n*16; offs=[]
    for i,(so,ss,sa,sf) in enumerate(lv.sections): cur=align(cur,max(sa,4)); offs.append(cur); cur+=len(secdata[i])
    sizes=[len(x) for x in secdata]
    for i in range(n-1):
        gap=offs[i+1]-offs[i]
        if gap>sizes[i]: sizes[i]=gap
    out=bytearray(cur); out[:0x10]=d[:0x10]
    for i,(so,ss,sa,sf) in enumerate(lv.sections): struct.pack_into('<4I',out,0x10+i*16,offs[i],sizes[i],sa,sf)
    for i in range(n): out[offs[i]:offs[i]+len(secdata[i])]=secdata[i]
    return bytes(out)
ns0=rebuild_sec0(u,payloads); out=assemble(u,ns0,bytes(new_sec1))
open(OUT,'wb').write(out); print('wrote',OUT,len(out),'top',new_top_count,'new sec1',len(new_sec1),'strings',len(new_strings),'ext',len(new_ext),'stack',hex(target_stack),'new_sarr_off',hex(new_sarr_off),'n',new_sarr_count)
