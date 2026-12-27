#!/usr/bin/env python3
"""Makes source/profile: what the game spends its pictures on (launcher/hot.go). For developers, after changes to the translated code or the runtime.
profile.py [-w DIR] [-j N] [-l LEVEL,LEVEL..] [-s STEP,STEP..]
  1 count   a program that counts (MAD2_PROFILE=count), built in DIR/count; every level runs once as it is and once with the launcher's effects
  2 lists   source/profile/hot.txt and calls.txt from its counts
  3 record  a program made with the lists that writes the compiler's own counts, built in DIR/record; the same runs; source/profile/mad2.profdata
            (llvm-profdata and clang's libclang_rt.profile-i386.a have to be there: PROFILE_LIB=)
  needs GAME= (the player's folder) and EXE= (the unpacked program), as bench.py; launcher/mad2launcher has to be up to date"""
import argparse,collections,glob,os,re,subprocess,sys,time
from concurrent.futures import ThreadPoolExecutor
R=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ap=argparse.ArgumentParser(usage=__doc__); ap.add_argument('-w',default='/dev/shm/mad2-profile'); ap.add_argument('-j',type=int,default=4); ap.add_argument('-s',default='count,lists,record')
ap.add_argument('-l',default='BraveNewWild,ConvoyChase,IslandFever,MartyRace,Prepare2Launch,VolcanoRave,Watercaves,Waterhole,Wooing_Gloria,FixThePlane,DrMelman'); A=ap.parse_args()
GAME=os.environ.get('GAME') or sys.exit('GAME= the folder of the game'); LV=A.l.split(',')
LOOK='MAD2_AA=msaa8 MAD2_RENDER_SCALE=2.00 MAD2_LOOK=1 MAD2_SHADOW_RES=4096 MAD2_WII_CAVES=1 MAD2_ICONS=modern'.split()      # what the launcher sets for a new player
def build(name,mode):
    t=f'{A.w}/{name}'; os.makedirs(t+'/launcher',exist_ok=True); os.makedirs(t+'/bin',exist_ok=True); os.makedirs(t+'/build',exist_ok=True)
    subprocess.run(['rsync','-a','--delete',R+'/source/',t+'/source/'],check=True); subprocess.run(['cp','-f',R+'/launcher/mad2launcher',t+'/launcher/'],check=True)
    if not os.path.exists(t+'/build/images'): subprocess.run(['cp','-a',R+'/build/images',t+'/build/'],check=True)
    for d,s in (('toolchain',os.environ.get('MAD2_TOOLCHAIN',R+'/toolchain')),('lib',R+'/lib')):
        if not os.path.lexists(f'{t}/{d}') and os.path.exists(s): os.symlink(os.path.realpath(s),f'{t}/{d}')
    t0=time.time(); p=subprocess.run(['nice','-n','5','./launcher/mad2launcher','--build','--game',GAME],cwd=t,env=dict(os.environ,MAD2_PROFILE=mode),capture_output=True,text=True)
    if p.returncode: sys.exit(f'{name}: the build failed\n'+(p.stdout+p.stderr)[-3000:])
    print(f'{name}: built in {time.time()-t0:.0f} s',flush=True); return t+'/bin/mad2-retail'
def play(name,prog,vars):
    """every level, as it is and with the effects; vars(run) -> what the program gets"""
    def one(a):
        lv,k=a; n=f'{name}{k}'; e=(LOOK if k else [])+vars(f'{lv}-{k}')
        p=subprocess.run([sys.executable,R+'/tools/perf/bench.py','-o',A.w+'/runs','-l',lv,'-b','600:2:4','-n','1','-t','90',f'{n}={prog}'+''.join(':'+x for x in e)],capture_output=True,text=True)
        print(f'  {lv} {k}:',(p.stdout.strip().split('\n') or [''])[-1][:170],flush=True)
    with ThreadPoolExecutor(A.j) as ex: list(ex.map(one,[(lv,k) for lv in LV for k in (0,1)]))
if 'count' in A.s.split(','):
    prog=build('count','count'); os.makedirs(A.w+'/counts',exist_ok=True)
    for f in glob.glob(A.w+'/counts/*.txt'): os.remove(f)
    play('count',prog,lambda r:[f'MAD2_COUNT_FILE={A.w}/counts/{r}.txt'])
if 'lists' in A.s.split(','):
    fs=glob.glob(A.w+'/counts/*.txt'); hot=collections.Counter(); site={}
    if not fs: sys.exit('no counts')
    start=sorted({int(x,16) for t in glob.glob(A.w+'/count/build/gen/*/xrc_table.c') for x in re.findall(r'xf_([0-9a-f]{8})',open(t).read())}); at={a:i for i,a in enumerate(start)}
    for f in fs:
        n=1; one=collections.Counter()
        for l in open(f):
            w=l.split()
            if w[0]=='pictures': n=max(1,int(w[1]))
            elif w[0]=='f': one[w[1]]+=int(w[2])/n
            elif w[0]=='c':      # only calls that return to where they stand: a jump out of a function has its caller's return address
                ra=int(w[1],16); fn=int(w[2][3:],16) if re.fullmatch(r'x[fds]_[0-9a-f]{8}',w[2]) else 0; i=at.get(fn)
                if i is None or not fn<ra<=(start[i+1] if i+1<len(start) else 1<<32): continue
                s=site.setdefault(w[1],collections.Counter())
                for t,k in zip(w[4::2],w[5::2]): s[t]+=int(k)/n/len(fs)
                s['all']+=int(w[3])/n/len(fs)
        for a,k in one.items(): hot[a]=max(hot[a],k)
    os.makedirs(R+'/source/profile',exist_ok=True); L=sorted(a for a,k in hot.items() if k>=.5)
    open(R+'/source/profile/hot.txt','w').write('# functions that run in every picture (tools/perf/profile.py)\n'+''.join(a+'\n' for a in L)); out=[]; whole=sure=0
    for ra,s in sorted(site.items()):
        n=s.pop('all'); whole+=n; ts=[t for t,k in s.most_common(3) if k>=.12*n and k>=1 and int(t,16) in at]      # (no imports, no graphics calls)
        if n<2 or not ts: continue
        sure+=sum(s[t] for t in ts); out.append(' '.join([ra,*ts])+'\n')
    open(R+'/source/profile/calls.txt','w').write('# calls through a register or a table: return address, usual targets (tools/perf/profile.py)\n'+''.join(out))
    print(f'{len(fs)} runs: {len(L)} functions, {len(out)} calls; {whole:.0f} calls through a register or a table a picture, {sure:.0f} go to these targets')
if 'record' in A.s.split(','):
    lib=os.environ.get('PROFILE_LIB') or (glob.glob('/usr/lib/clang/*/lib/linux/libclang_rt.profile-i386.a') or sys.exit('no libclang_rt.profile-i386.a: PROFILE_LIB='))[-1]
    if os.path.exists(R+'/source/profile/mad2.profdata'): os.remove(R+'/source/profile/mad2.profdata')
    prog=build('record','record:'+lib); d=A.w+'/raw'; os.makedirs(d,exist_ok=True)
    for f in glob.glob(d+'/*.profraw'): os.remove(f)
    play('record',prog,lambda r:[f'LLVM_PROFILE_FILE={d}/{r}.profraw'])
    subprocess.run(['llvm-profdata','merge','-sparse','-o',R+'/source/profile/mad2.profdata',*sorted(glob.glob(d+'/*.profraw'))],check=True)
    print('source/profile/mad2.profdata:',os.path.getsize(R+'/source/profile/mad2.profdata')//1024,'KB')
