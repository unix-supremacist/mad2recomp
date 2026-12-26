"""function_map.csv of a module from its already translated C: address = the function, size = up to the end of its last own instruction"""
import re,sys,glob
import subprocess
sys.path.insert(0,'source/scripts'); import rebase_pe as r
src,dll,out=sys.argv[1:4]; b=open(dll,'rb').read(); base=r.u32(b,r.u32(b,0x3c)+24+28); S=r.parse(b)[5]
def by(v,n=16):
    for s in S:
        if s[1]<=v-base<s[1]+s[4]: o=s[3]+v-base-s[1]; return b[o:o+n]
F={}
LEN={}; MN={}
p=None
for l in subprocess.run(['objdump','-d','-M','intel',dll],capture_output=True,text=True).stdout.split('\n'):
    m=re.match(r'\s*([0-9a-f]+):\t([0-9a-f ]+?)\s*(\t|$)',l)
    if m: a=int(m[1],16); k=len(m[2].split()); p=a if m[3]=='\t' and l.count('\t')>=2 else p; LEN[p]=LEN.get(p,0)+k if p!=a else k; MN.setdefault(p,l.split('\t')[-1].split(' ')[0] if p==a else '')

for f in glob.glob(src+'/*.c'):
    t=open(f).read(); P=[(m.start(),int(m[1],16)) for m in re.finditer(r'/\* ---- ([0-9a-f]{8}) ---- \*/',t)]
    for (a,fn),e in zip(P,[p for p,_ in P[1:]]+[len(t)]): F[fn]=t[a:e]
A=sorted(F); rows=[]
for i,fn in enumerate(A):
    body=re.sub(r'/\* inlined [0-9a-f]{8} \*/.*?LX_[0-9a-f]+: ; \}\}','',F[fn],flags=re.S); nxt=A[i+1] if i+1<len(A) else 1<<32
    ins=[int(x,16) for x in re.findall(r'/\* ([0-9a-f]{8}) \w+',body)]; ins=[x for x in ins if fn<=x<nxt]; last=max(ins,default=fn); n=LEN.get(last,1); 
    while MN.get(last,'ret')[:3] not in('ret','jmp') and last+n<nxt and last+n in LEN and last+n-fn<64: last+=n; n=LEN[last]
    rows.append((fn,last+n-fn))
open(out,'w').write('address,name,size,thunk,size_source\n'+''.join(f'{a:08x},fn_{a:08x},{s},0,gen\n' for a,s in rows)); print(len(rows))
