#!/usr/bin/env python3
"""Exact comparison of builds, without a window on the screen (source/runtime/native_bench.h, docs/PERFORMANCE-NOTES.md).
bench.py [-l LEVEL[,LEVEL]] [-b "SKIP:HOLD:RUN .."] [-n ROUNDS] [-e VAR=VALUE] [-p] [-o DIR] NAME=PROGRAM [NAME=PROGRAM:VAR=VALUE ..]
  one after the other, ROUNDS times; the best round of each counts. -p: perf record of the main thread while the picture is held (DIR/NAME-LEVEL.data)
  -E EVENT: record this one instead of cycles (every 2003rd)   -c EVENTS: perf stat of it instead (printed)
  needs GAME= (the player's folder) and EXE= (the unpacked program); run nothing else meanwhile"""
import argparse,glob,os,re,signal,subprocess,sys,time
R=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ap=argparse.ArgumentParser(usage=__doc__); ap.add_argument('-l',default='Waterhole'); ap.add_argument('-b',default='2700:4:3'); ap.add_argument('-n',type=int,default=1)
ap.add_argument('-e',action='append',default=[]); ap.add_argument('-p',action='store_true'); ap.add_argument('-E',default='cycles:u'); ap.add_argument('-c',default='',metavar='EVENTS'); ap.add_argument('-o',default='/dev/shm/mad2-bench'); ap.add_argument('-s',default='1920x1080'); ap.add_argument('-t',type=float,default=100); ap.add_argument('prog',nargs='+')
A=ap.parse_args(); GAME=os.environ.get('GAME') or sys.exit('GAME= the folder of the game'); EXE=os.environ.get('EXE',''); W,H=A.s.split('x')
def end(p):      # the whole session: the game does not end by itself when its window is gone
    try: os.killpg(p.pid,signal.SIGKILL)
    except ProcessLookupError: pass
    p.wait()
now=None
def stopped(*_):
    if now: end(now)
    sys.exit('stopped')
signal.signal(signal.SIGTERM,stopped); signal.signal(signal.SIGINT,stopped)
def busiest(p):
    T=lambda t:sum(map(int,open(f'/proc/{p}/task/{t}/stat').read().rsplit(')',1)[1].split()[11:13]))
    a={t:T(t) for t in os.listdir(f'/proc/{p}/task')}; time.sleep(.3); return max(a,key=lambda t:T(t)-a[t])
def run(name,prog,env,level,rnd):
    d=f'{A.o}/{name}-{level}'; os.makedirs(d+'/ov',exist_ok=True); os.makedirs(d+'/saves',exist_ok=True)
    s=open(GAME+'/alchemy.xml').read()
    for k,v in (('startLevel',level),('menuAtStart','false'),('debug','false'),('presentationInterval','2147483648'),('geometryAttrListSize','25000')): s=re.sub(k+r' = "[^"]*"',f'{k} = "{v}"',s)
    open(d+'/ov/alchemy.xml','w').write(s.replace('<Gfx',f'<Gfx VideoQuality = "2" VideoSettingsSet = "1" ScreenWidth = "{W}" ScreenHeight = "{H}"',1))
    e={k:v for k,v in os.environ.items() if not k.startswith(('MAD2_','DXVK_'))}
    e.update(MAD2_GAME_DIR=GAME,MAD2_OVERRIDE_DIR=d+'/ov',MAD2_SAVE_DIR=d+'/saves',MAD2_MODS_DIR='/nonexist',MAD2_MODS_ENABLE='none',MAD2_NOVSYNC='1',MAD2_WINDOW_SIZE=A.s,MAD2_STEAM_SAFE='1',SDL_AUDIODRIVER='dummy',
        MAD2_BENCH=A.b,MAD2_BIN=prog,MAD2_D3D_DUMP_BB='1',MAD2_D3D_DUMP_BB_AT='4000000000',MAD2_D3D_DUMP_BB_DIR=d,vblank_mode='0',MESA_VK_WSI_PRESENT_MODE='immediate',DXVK_CONFIG='d3d9.presentInterval = 0; dxvk.tearFree = False',DXVK_LOG_LEVEL='none')
    if EXE: e['MAD2_EXE_IMAGE']=EXE
    e.update(x.split('=',1) for x in A.e+env)
    for f in glob.glob(d+'/bb-dump-*'): os.remove(f)
    log=open(f'{d}/log{rnd}','w+'); p=subprocess.Popen(['gamescope','--backend','headless','-W',W,'-H',H,'-w',W,'-h',H,'-r','1000','--','sh','./run-retail.sh'],cwd=R,env=e,stdout=log,stderr=log,stdin=subprocess.DEVNULL,start_new_session=True); global now; now=p
    t0=time.time(); perf=None; t=''
    while p.poll() is None and time.time()-t0<A.t:
        time.sleep(.15); t=open(f'{d}/log{rnd}',errors='replace').read()
        if (A.p or A.c) and not perf and ' holding' in t:
            g=[int(x) for x in subprocess.run(['pgrep','-s',str(p.pid)],capture_output=True,text=True).stdout.split()] or []
            g=[x for x in g if b'mad2' in open(f'/proc/{x}/cmdline','rb').read().split(b'\0')[0]] or [int(x) for x in subprocess.run(['pgrep','-f',prog],capture_output=True,text=True).stdout.split() if 'gamescope' not in open(f'/proc/{x}/cmdline').read()]
            if g and A.c: perf=subprocess.Popen(['perf','stat','-x,','-e',A.c,'-t',busiest(g[0]),'--','sleep','1.5'],stderr=open(f'{d}/stat{rnd}','w'))
            elif g: open(f'{A.o}/{name}-{level}.maps','w').write(open(f'/proc/{g[0]}/maps').read()); perf=subprocess.Popen(['perf','record','-q','-e',A.E,*(['-F','8000'] if A.E=='cycles:u' else ['-c','2003']),'-t',busiest(g[0]),'-o',f'{A.o}/{name}-{level}.data','--','sleep','2.5'],stderr=subprocess.DEVNULL)
            else: perf=1
        if 'mad2-bench: end' in t: break
    if p.poll() is None:
        try: p.wait(3)
        except subprocess.TimeoutExpired: pass
    end(p); now=None
    t=open(f'{d}/log{rnd}',errors='replace').read(); r={}
    for m in re.finditer(r'mad2-bench: (\d+) (\w+) (\d+) pictures; median: ([\d.]+) M cycles \(tenth ([\d.]+)\), ([\d.]+) M instructions, ([\d.]+) k icache, ([\d.]+) k dcache, ([\d.]+) k branches, ([\d.]+) us',t): r[f'{m[1]} {m[2]}']=[float(x) for x in m.groups()[2:]]
    if A.c and perf not in (None,1): perf.wait(); print('   ',name,level,'; '.join(f'{x[2]} {float(x[0])/1e6:.1f} M' for x in (l.split(',') for l in open(f'{d}/stat{rnd}')) if len(x)>2 and x[0][:1].isdigit()))
    if not r: print(f'{name} {level}: no result, see {d}/log{rnd}\n'+t[-600:])
    return r,time.time()-t0
P=[]
for x in A.prog:
    n,_,r=x.partition('='); prog,*env=re.split(r':(?=[A-Z0-9_]+=)',r); P.append((n,os.path.abspath(prog),env))
for level in A.l.split(','):
    best={}
    for k in range(A.n):
        for n,prog,env in (P if k%2==0 else P[::-1]):
            r,s=run(n,prog,env,level,k)
            for w,v in r.items():
                b=best.setdefault((w,n),v); best[w,n]=v if v[1]<b[1] else b
            print(f'  {level} round {k+1} {n}: '+'; '.join(f'{w} {v[1]:.3f} M cycles, {1e6/v[7]:.0f} fps' for w,v in r.items())+f' ({s:.0f} s)',flush=True)
    for w in sorted({w for w,_ in best}):
        base=None
        for n,_,_ in P:
            v=best.get((w,n))
            if v: base=base or v; print(f'{level:14} {w:7} {n:12} {v[1]:7.3f} M cycles {100*(v[1]/base[1]-1):+6.1f} %  {v[3]:7.3f} M instructions {100*(v[3]/base[3]-1):+6.1f} %  icache {v[4]:6.1f} k  dcache {v[5]:6.1f} k  branches {v[6]:5.1f} k  {v[7]:7.1f} us = {1e6/v[7]:.0f} fps')
