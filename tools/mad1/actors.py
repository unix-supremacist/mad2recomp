"""actors.py [GAME_DIR]: the settings block of the four player animals in the first game (MAD1-PORT-NOTES.md)."""
import struct,sys,os
G=sys.argv[1] if len(sys.argv)>1 else os.path.expanduser("~/Downloads/Madagascar/Game")
R={}
for l in 'street kingofny beach jungle lemurs golf banquet battle coming escape mutiny rescue'.split():
    d=open(f'{G}/Levels/{l}.stream','rb').read(); o=0
    while o+12<=len(d):
        t,s,v=struct.unpack_from('<III',d,o); b=d[o+12:o+12+s]; o+=12+s
        if t!=0x704: continue
        i=4; cls=''; nm=''; blk=None
        while i+8<=len(b):
            z,k=struct.unpack_from('<II',b,i)
            if z<8: break
            v=b[i+8:i+z]
            if k==0x80000000: cls=v.split(b'\0')[0]
            elif cls==b'CProtoActor' and k==0: nm=v.split(b'\0')[0].decode('latin1')
            elif cls==b'CProtoActor' and k==1: blk=v
            i+=z
        if nm and blk: R.setdefault(nm,{}).setdefault(blk,[]).append(l)
if __name__=='__main__':
    P=[n for n in R if n.lower().strip() in('alex actor','marty actor','gloria actor','melman actor')]
    print({n:[len(x) for x in R[n].values()] for n in P}, [n for n in R if 'marty' in n.lower()][:12])
    f=lambda b,k:(lambda u,x:'%g'%x if 1e-3<=abs(x)<1e6 else str(u) if u<1e6 else '%08x'%u)(*struct.unpack('<I',b[k:k+4]),*struct.unpack('<f',b[k:k+4]))
    sel=[(n,)+max(R[n].items(),key=lambda x:len(x[1])) for n in P]
    print('off  ',' '.join('%10s'%(n[:6]+':'+l[0][:3]) for n,b,l in sel))
    for k in range(0,min(len(b) for _,b,_ in sel),4):
        r=[f(b,k) for _,b,_ in sel]
        if set(r)!={'0'}: print('%3x  '%k,' '.join('%10s'%x for x in r))
