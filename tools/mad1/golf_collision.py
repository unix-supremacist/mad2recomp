"""golf_collision.py NAME...: collision of Mad2's golf levels (extracted to /dev/shm/golf/raw with launcher --raw --extract): sizes, triangle materials."""
import sys,struct,collections,os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sm64_level')); import sm64_level as s
def load(x):
    d=open(f'/dev/shm/golf/raw/golf_{x}.level.bld','rb').read(); l=s._find_havok_collision_layout(d); ds=l['data_start']; so=l['shape_off']; a=l['arrays']
    nv,nt,nm=[struct.unpack_from('<I',d,ds+so+o)[0] for o in (0x48,0x54,0x60)]; tr=struct.unpack_from('<16f',d,ds+l['rigid_off']+0xe0)
    V=[tuple(p[i]+tr[12+i] for i in range(3)) for p in struct.iter_unpack('<3f',d[ds+a['vertices']:ds+a['vertices']+nv*4])]
    return d,l,V,list(struct.iter_unpack('<4H',d[ds+a['triangles']:ds+a['triangles']+nt*2])),d[ds+a['materials']:ds+a['materials']+nm],tr
if __name__=='__main__':
    for x in sys.argv[1:]:
        d,l,V,T,M,tr=load(x); print('==',x,len(V),len(T),[round(q,2) for q in tr[:3]],'bounds',[(round(min(v[i] for v in V)),round(max(v[i] for v in V))) for i in range(3)])
        for m,n in collections.Counter(M).most_common():
            P=[V[t[k]] for t,mm in zip(T,M) if mm==m for k in range(3)]; print('  mat',m,n,[(round(min(p[i] for p in P),1),round(max(p[i] for p in P),1)) for i in range(3)])
