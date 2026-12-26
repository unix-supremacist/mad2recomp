#!/usr/bin/env python3
"""ab.py ROUNDS BIN[,BIN..] LEVEL[,LEVEL..]: per frame on the game thread: instructions, cycles, misses; and frame time. Builds take turns.
Builds to compare: /dev/shm/mad2-ab/bins/NAME (copies of bin/mad2-retail). CFG=settings folder with override-retail, SIZE, RS (render scale), WAIT and DUR in seconds.
Nothing else may run meanwhile. Instructions repeat to 1 %, cycles to 2-5 %. Needs gamescope and perf."""
import subprocess, os, sys, time, struct, statistics as st, re, collections
P=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); C=os.environ.get('CFG', os.path.expanduser('~/.config/mad2recomp-launcher'))
EV='instructions:u,cycles:u,L1-icache-load-misses:u,iTLB-load-misses:u,branch-misses:u'
size=os.environ.get('SIZE','1920x1080'); W=float(os.environ.get('WAIT','15')); D=float(os.environ.get('DUR','4'))
def one(b,l,k):
    n=f'ab-{b}-{l}-{k}'; fl=f'/dev/shm/mad2-ab/{n}.fl'
    env=dict(os.environ,MAD2_BIN=f'/dev/shm/mad2-ab/bins/{b}',RUN='./run-retail.sh',MAD2_FRAMELOG=fl,MAD2_NOVSYNC='1',MAD2_RENDER_SCALE=os.environ.get('RS','2.00'),OV=f'{C}/override-retail',OUT='/dev/shm/mad2-ab',SIZE=size,QUALITY='2',SDL_AUDIODRIVER='dummy')
    env.pop('AT',None); x,y=size.split('x'); t0=time.time()
    g=subprocess.Popen(['gamescope','--backend','headless','-W',x,'-H',y,'-r','1000','--','bash','tools/test/run_game.sh',n,l,str(int(W+D+2))],cwd=P,env=env,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,text=True)
    time.sleep(W); pid=None
    for p in os.listdir('/proc'):
        if p.isdigit():
            try:
                if os.path.basename(os.readlink(f'/proc/{p}/exe'))==b and f'/{n}/'.encode() in open(f'/proc/{p}/environ','rb').read(): pid=p
            except OSError: pass
    if not pid: g.communicate(); return None
    T=lambda t:sum(map(int,open(f'/proc/{pid}/task/{t}/stat').read().rsplit(')',1)[1].split()[11:13]))
    a={t:T(t) for t in os.listdir(f'/proc/{pid}/task')}; time.sleep(.5); tid=max(a,key=lambda t:T(t)-a[t])
    s=time.monotonic(); r=subprocess.run(['perf','stat','-x,','-e',EV,'-t',tid,'--','sleep',str(D)],capture_output=True,text=True).stderr; e=time.monotonic(); out=g.communicate()[0]
    F=[x[0]/1e3 for x in struct.iter_unpack('<dff',open(fl,'rb').read()) if x[0]]; F=[t for t in F if s<=t<=e]; d=[1e3*(b-a) for a,b in zip(F,F[1:])]
    v=[float(l.split(',')[0]) if l[0].isdigit() else 0 for l in r.strip().split('\n') if l and ',' in l]
    return [v[0]/len(F)/1e6,v[1]/len(F)/1e6,v[2]/len(F)/1e3,v[3]/len(F)/1e3,v[4]/len(F)/1e3,st.median(d),sorted(d)[len(d)*99//100],max(d)],('crash 0' in out)
os.makedirs('/dev/shm/mad2-ab/bins',exist_ok=True); R=collections.defaultdict(list); bins=sys.argv[2].split(',')
for k in range(int(sys.argv[1])):
    for l in sys.argv[3].split(','):
        for b in bins:
            q=one(b,l,k)
            if not q: print('no process',b,l,flush=True); continue
            R[l,b].append(q[0]); 
            if not q[1]: print('CRASH?',b,l)
print('per frame: Minstr  Mcycles  icache-miss k  itlb-miss k  branch-miss k | ms median  p99  max   (median of the runs; spread of cycles, ms)')
for l in sys.argv[3].split(','):
    for b in bins:
        r=R[l,b]; 
        if not r: continue
        m=[st.median(x) for x in zip(*r)]; sp=lambda i:max(x[i] for x in r)-min(x[i] for x in r)
        print(f'{l:18}{b:8}{m[0]:8.2f}{m[1]:8.2f}{m[2]:8.1f}{m[3]:8.1f}{m[4]:8.1f} |{m[5]:7.2f}{m[6]:7.2f}{m[7]:7.1f}  ({sp(1):.2f}, {sp(5):.2f})',flush=True)
