# watch_value.py RUN SECS NAME... : prints changes of ValueInfo values (int or float) of a running test
import sys,time,struct; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from peek import Mem
run,secs,names=sys.argv[1],float(sys.argv[2]),sys.argv[3:]; t0=time.time(); last={}; nxt=0; at={}
while time.time()-t0<secs:
    try:
        if time.time()>=nxt: m=Mem(run); at={n:[a for a in m.find(n) if m.w(a)==0x4a0341b8] for n in names}; nxt=time.time()+12
        for n in names:
            for a in at[n]:
                v=m.w(a+0x24); v=round(struct.unpack('<f',struct.pack('<I',v))[0],2) if m.w(a+0x20)==0x8006f878 else v
                if last.get((n,a))!=v and m.w(a)==0x4a0341b8: last[(n,a)]=v; print('%5.1f %s %x = %s'%(time.time()-t0,n,a,v),flush=True)
    except (OSError,struct.error) as x: print(x); break
    time.sleep(0.4)
