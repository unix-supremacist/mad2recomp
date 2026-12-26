# dis.py FILE SCRIPT PC0 PC1 : ops with names, branches, literals  (WORK = the work folder of tools/content/build_packs.sh)
import sys,os,struct; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'content'))
from igs import *; from igzappend import top_list
G=Level(os.path.join(os.environ['WORK'], 'retail/global.level.bld')); K={glob_key(i):(G.name(a) if a in G.objects else str(i)) for i,a in enumerate(top_list(G))}
def show(e,sc,a,b,out=print):
    u=e.u; N={v:u.tstr[u.word(v+0x2c)] for v in sc.vars.values()}
    for pc in range(a,min(b,len(sc.ops))):
        o=sc.ops[pc]; c=u.obj_class(o); L=[]; w=[]
        for x in sorted(e.reach(o)):
            k=u.obj_class(x)
            if x in N: L.append('$'+N[x])
            elif k in('RHSValueStack',) :
                v=u.word(x+0x20); f=struct.unpack('<f',struct.pack('<I',v))[0]; w.append(str(v if v<100000 else round(f,4) if 1e-4<abs(f)<1e6 else hex(v)))
            elif u.name(x) and k not in('OpCreateVariable',): L.append(k.replace('Info','')+':'+str(u.name(x)).split('/')[-1])
        x_=[K.get(u.ext_keys[i],'x%x'%i) for i in ext_words(e,o)]
        r={0:'<=',1:'==',2:'>=',3:'<',4:'>',5:'!='}.get(u.word(o+0x2c),'?') if c=='OpCheckValue' else ''
        out(pc,c[2:],('->%s'%sc.br(pc)) if sc.br(pc) not in(None,pc+1) and sc.br(pc)<100000 else '',r,' '.join(L[:8]),'|',' '.join(w[:4]),'|',' '.join(x_[:7]))
if __name__=='__main__':
    e=Edit(sys.argv[1]); u=e.u; sc=e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith(sys.argv[2]))); show(e,sc,int(sys.argv[3]),int(sys.argv[4]))
