# poke_value.py RUN "secs:NAME=VALUE" ... : writes a ValueInfo of a running test at that many seconds from now
import sys,time; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from peek import Mem
t0=time.time()
for a in sys.argv[2:]:
    s,r=a.split(':'); n,v=r.split('='); time.sleep(max(0,t0+float(s)-time.time())); m=Mem(sys.argv[1])
    k=[x for x in m.find(n) if m.w(x)==0x4a0341b8]
    for x in k: m.wr(x+0x24,int(v))
    print('%.1f'%(time.time()-t0),a,len(k),flush=True)
