#!/usr/bin/env python3
"""stacks.py run BIN LEVEL..     sample the call stacks of the game thread (BIN: /dev/shm/mad2-ab/bins/NAME, a copy of bin/mad2-retail; several levels at once are fine)
stacks.py top BIN LEVEL..     functions by inclusive time, with the names the engine's DLLs export
stacks.py calls BIN ADDR LEVEL..   who calls ADDR (hexadecimal, or the name of a runtime function), and what it calls
N=lines, GAME=folder with the DLLs (default: the launcher's game folder), CFG=settings folder with override-retail. Needs gamescope, gcc -m32, llvm-undname."""
import struct, sys, subprocess, bisect, re, collections, os, json, glob
P=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); W='/dev/shm/mad2-ab'; C=os.environ.get('CFG', os.path.expanduser('~/.config/mad2recomp-launcher')); N=int(os.environ.get('N','40'))
def exports(f):
    d=open(f,'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; n,oh=struct.unpack_from('<H',d,pe+6)[0],struct.unpack_from('<H',d,pe+20)[0]; o=pe+24
    er=struct.unpack_from('<I',d,o+96)[0]; secs=[struct.unpack_from('<IIII',d,o+oh+40*i+8) for i in range(n)]
    def off(r):
        for vs,va,rs,rp in secs:
            if va<=r<va+max(vs,rs): return r-va+rp
    if not er: return
    nn,af,an,ao=struct.unpack_from('<IIII',d,off(er)+24)
    for i in range(nn):
        q=off(struct.unpack_from('<I',d,off(an)+4*i)[0]); k=struct.unpack_from('<H',d,off(ao)+2*i)[0]; yield struct.unpack_from('<I',d,off(af)+4*k)[0], d[q:d.index(b'\0',q)].decode('latin1')
def names():
    f=W+'/names.json'
    if not os.path.exists(f):
        g=os.environ.get('GAME') or json.load(open(C+'/config.json')).get('game_dir',''); M=json.load(open(P+'/source/metadata/dlls.json'))['modules']; n={}
        for m in M.values():
            p=os.path.join(g,m['file'])
            if os.path.exists(p):
                for a,s in exports(p): n.setdefault(m['base']+a,s)
        if not n: sys.exit(f'No DLLs of the game in {g!r}: set GAME to a folder that has them')
        o=subprocess.run(['llvm-undname'],input='\n'.join(n.values()),capture_output=True,text=True).stdout.split('\n\n'); dm={}
        for b in o:
            l=[x for x in b.strip().split('\n') if x]
            if len(l)>=2: dm[l[0]]=l[1]
        sh=lambda s: re.sub(r'\b(public|private|protected): |\b(virtual|static|__thiscall|__cdecl|class|struct|const|enum|__stdcall) ?|Gap::|Core::(?=ig)','',dm.get(s,s))
        json.dump({'n':{str(a):sh(s) for a,s in n.items()},'m':sorted((m['base'],k) for k,m in M.items())},open(f,'w'))
    d=json.load(open(f)); return {int(a):s for a,s in d['n'].items()}, d['m']
def run(b,ls):
    so=W+'/samp.so'; subprocess.check_call(['gcc','-m32','-shared','-fPIC','-O2','-w','-o',so,os.path.dirname(os.path.abspath(__file__))+'/samp.c']); ps=[]
    for l in ls:
        e=dict(os.environ,MAD2_BIN=f'{W}/bins/{b}',RUN='./run-retail.sh',MAD2_NOVSYNC='1',MAD2_RENDER_SCALE='2.00',OV=C+'/override-retail',OUT=W,SIZE='1920x1080',QUALITY='2',SDL_AUDIODRIVER='dummy',SAMP=f'{W}/{b}-{l}.smp',SAMP_AT='13',SAMP_N='2500',LD_PRELOAD=so)
        e.pop('AT',None); ps.append(subprocess.Popen(['timeout','50','gamescope','--backend','headless','-W','1920','-H','1080','-r','1000','--','bash','tools/test/run_game.sh',f'smp-{b}-{l}',l,'26'],cwd=P,env=e,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL))
    for p in ps: p.wait()
    for l in ls: f=f'{W}/{b}-{l}.smp'; print(l, os.path.getsize(f) if os.path.exists(f) else 'NO SAMPLES')
def main():
    a=sys.argv[1:]
    if len(a)<3: sys.exit(__doc__)
    if a[0]=='run': return run(a[1],a[2:])
    b=a[1]; NM,MO=names(); base=[m[0] for m in MO]; S=sorted((int(l.split()[0],16),l.split()[2]) for l in subprocess.run(['nm',f'{W}/bins/{b}'],capture_output=True,text=True).stdout.split('\n') if len(l.split())==3 and l.split()[1] in 'tT'); A=[s[0] for s in S]; K=sorted(NM)
    def fn(x):
        if x<A[0] or x>A[-1]+65536: return 'lib'
        s=S[bisect.bisect_right(A,x)-1][1]; m=re.match(r'x[dfc]_([0-9a-f]{8})',s); return int(m[1],16) if m else s
    def lab(x):
        if not isinstance(x,int): return 'HOST '+x
        i=bisect.bisect_right(base,x)-1; m=MO[i][1] if i>=0 else '?'; j=bisect.bisect_right(K,x)-1
        return '%08x %s %s'%(x,m[:14],NM.get(x) or ('(after %s)'%NM[K[j]][:40] if j>=0 else ''))
    def load(l):
        d=open(f'{W}/{b}-{l}.smp','rb').read(); u=struct.unpack('<%dI'%(len(d)//4),d); i=0; R=[]
        while i<len(u): k=u[i]; R.append([fn(u[i+1+j]-(j>1)) for j in range(k)][2:]); i+=k+1
        return R
    if a[0]=='calls':
        t=int(a[2],16) if re.match('^[0-9a-f]{8}$',a[2]) else a[2]
        for l in a[3:]:
            R=load(l); up,dn,n=collections.Counter(),collections.Counter(),0
            for s in R:
                g=[x for x in s if isinstance(x,int) or x in (t,'lib')]
                if t in g:
                    n+=1; i=len(g)-1-g[::-1].index(t); up[' < '.join(lab(x)[:58] for x in g[i+1:i+4])]+=1
                    for x in set(g[:i]): dn[x]+=1
            print(l,'%.1f%%'%(100*n/len(R)),*['   ^ %.1f %s'%(100*v/len(R),k) for k,v in up.most_common(5)],*['   v %.1f %s'%(100*v/len(R),lab(k)[:110]) for k,v in dn.most_common(N)],sep='\n')
    else:
        T=collections.defaultdict(lambda:[0]*len(a)); print(*a[2:])
        for i,l in enumerate(a[2:]):
            R=load(l)
            for s in R:
                for x in set(s): T[x][i]+=100/len(R)
        for k,v in sorted(T.items(),key=lambda x:-sum(x[1]))[:N]: print(*['%5.1f'%x for x in v[:len(a)-2]],lab(k)[:118])
main()
