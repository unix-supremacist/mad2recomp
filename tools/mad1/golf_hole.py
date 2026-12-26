"""golf_hole.py LEVEL.level.bld GOLF.stream HOLE OUT.level.bld: a hole of the first game in a golf level of this one (prototype, developers).
Everything is written in place: collision, visible meshes, tee and flag. Units: 0.0258 m; both games: y up, no rotation."""
import sys,os,struct,collections; H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H,H+'/../sm64_level',H+'/../costumes']
import numpy as np, world, mopp, sm64_level as s; from sm64_level import _list_elements,_tech_geometries; from pathlib import Path
S=.0258
# islands (x0,x1,z0,z1) of the holes; the second one of a pair is reached by a teleporter and stands to the side
ISLES={1:[(3700,6600,21800,24900)],2:[(-25500,-22900,21700,24300)],3:[(3000,5900,-3600,-400),(34900,38900,-3100,-1150)],4:[(71100,76300,-10000,-4850)],5:[(79500,83700,45800,51400)],6:[(37200,38900,47000,50700)],7:[(-25800,-20500,-3500,100)],8:[(5000,6800,49800,52200),(-25000,-22900,49700,51800)],9:[(36400,40100,21100,24400)]}
TEES,CUPS=0xe0bf74,0xe0c944                             # tables of golf.stream, 24 bytes a hole (pr_minigame_reset_master_golf / golfball_as_player)
def spots(stream,h): d=open(stream,'rb').read(); return [np.array(struct.unpack_from('<3f',d,o+24*(h-1))) for o in (TEES,CUPS)]
def level(p):
    L,_=s.donor_actors(Path(p)); L.fix=dict(L.fix) if isinstance(L.fix,dict) else {i:x for i,x in enumerate(L.fix)}
    for k in (4,6): L.fix[k]=set(L.fix[k])
    return L
def island(W,B):
    V,T,M,_,_=W; V=np.array(V); ok=(V[:,0]>B[0])&(V[:,0]<B[1])&(V[:,2]>B[2])&(V[:,2]<B[3]); out=[]
    for (a,b,c,m),v0,base in T:
        t=(a+v0,b+v0,c+v0)
        if ok[t[0]] and ok[t[1]] and ok[t[2]]: out.append((*t,m+base))
    return V,np.array(out),M
def floor(V,T,x,z,y=1e9):
    """highest triangle below y at x,z: (height, triangle)"""
    P=V[T[:,:3]]; a,b,c=P[:,0],P[:,1],P[:,2]; d=(b[:,2]-c[:,2])*(a[:,0]-c[:,0])+(c[:,0]-b[:,0])*(a[:,2]-c[:,2]); d=np.where(np.abs(d)<1e-9,np.nan,d)
    u=((b[:,2]-c[:,2])*(x-c[:,0])+(c[:,0]-b[:,0])*(z-c[:,2]))/d; v=((c[:,2]-a[:,2])*(x-c[:,0])+(a[:,0]-c[:,0])*(z-c[:,2]))/d; w=1-u-v
    h=u*a[:,1]+v*b[:,1]+w*c[:,1]; ok=(u>=-1e-6)&(v>=-1e-6)&(w>=-1e-6)&(h<=y); i=np.where(ok,h,-1e9).argmax(); return (h[i],int(i)) if ok[i] else (None,-1)
def collision(d):
    l=s._find_havok_collision_layout(bytes(d)); ds,so,a=l['data_start'],l['shape_off'],l['arrays']; n=[struct.unpack_from('<I',d,ds+so+o)[0] for o in (0x48,0x54,0x60)]
    tr=np.array(struct.unpack_from('<3f',d,ds+l['rigid_off']+0xe0+48)); V=np.frombuffer(bytes(d[ds+a['vertices']:ds+a['vertices']+4*n[0]]),'<f4').reshape(-1,3)+tr
    return l,V.astype(float),np.frombuffer(bytes(d[ds+a['triangles']:ds+a['triangles']+2*n[1]]),'<u2').reshape(-1,4).astype(int),np.frombuffer(bytes(d[ds+a['materials']:ds+a['materials']+n[2]]),'u1'),tr
def matrices(d,L):
    """offsets of the tee's and the flag's place: two matrices 0x70 apart in every golf level"""
    end=L.sec1+L.sec1_size; f=np.frombuffer(bytes(d[L.sec1:L.sec1+(end-L.sec1)//4*4]),'<f4'); out=[]
    for i in np.nonzero(f==1.0)[0]:
        for k in (0x70//4,):
            j=i+k
            if j<len(f) and f[j]==1.0 and i>=15 and all(f[q-r]==0 for q in (i,j) for r in (4,8,12)) and np.abs(f[j-3:j]).max()<1000 and np.abs(f[i-3:i]).max()<1000 and np.abs(f[i-3:i]).max()>1 and np.abs(f[j-3:j]).max()>1:
                out.append((L.sec1+4*(i-3),f[i-3:i],f[j-3:j]))
    return out
FLAT=0x3def                                            # welding of an edge between two level triangles (the most common value in the stock levels)
def write_collision(d,V,T,M):
    """V world meters, T triangles, M material per triangle; the search tree is rebuilt (without it the game crashes: the ball's code asks the tree's shape for the material)"""
    l=s._find_havok_collision_layout(bytes(d)); ds,a,sh,q=l['data_start'],l['arrays'],l['data_start']+l['shape_off'],l['query_off']; v=(V-np.array(struct.unpack_from('<3f',d,ds+l['rigid_off']+0xe0+48))).astype('<f4')
    m=ds+next(t for x,y,z,t in l['global_entries'] if y==q+0x10); room=struct.unpack_from('<I',d,m+0x24)[0]
    for slack in (0,.1,.2,.3,.45):
        code,org,scale=mopp.build(v.astype(float),T,slack)
        if len(code)<=room: break
    assert mopp.check(code,org,scale,v.astype(float),T)[0]
    t=np.full((len(T),4),FLAT,'<u2'); t[:,:3]=T
    for data,at,cnt,n in ((v.tobytes(),ds+a['vertices'],sh+0x48,v.size),(t.tobytes(),ds+a['triangles'],sh+0x54,t.size),(bytes(M.astype('u1')),ds+a['materials'],sh+0x60,len(M)),(code,m+0x30,m+0x24,len(code))):
        room=struct.unpack_from('<I',d,cnt)[0]; assert n<=room,('no room',hex(cnt-ds),n,room); d[at:at+len(data)]=data; struct.pack_into('<I',d,cnt,n)
    struct.pack_into('<4f',d,m+0x10,*org,scale)
class Mesh:
    """one visible mesh of the level, rewritten in place (76-byte vertices: 3 texture coordinates, place, color, normal, binormal, tangent)"""
    def __init__(m,L,g):
        at=_list_elements(L,L.ptr(g+0x20),'igGeometryAttr')[0]; m.L,m.g,m.vb,m.ib=L,g,L.ptr(at+0x10),L.ptr(at+0x14); v,i=L.handles[L.word(m.vb+0x14)],L.handles[L.word(m.ib+0x14)]
        m.nv,m.ni=L.word(m.vb+8),L.word(m.ib+8); m.vo,m.io=v['base'],i['base']; m.box=L.ptr(g+0xc); m.stride=L.word(m.vb+0x2c)
        m.old=np.frombuffer(bytes(L.d[m.vo:m.vo+m.nv*m.stride]),np.dtype([('uv','<f4',(3,2)),('p','<f4',3),('c','u1',4),('n','<f4',3),('t','<f4',3),('b','<f4',3)])) if m.stride==76 else None
        m.cnt=[L.ptr(m.ib+0x10),m.ib+8]
    def count(m,d,n):
        for a in m.cnt: struct.pack_into('<I',d,a,n)
    def write(m,d,P,I,uv,uv1=None,col=None):
        assert len(P)<=m.nv and I.size<=m.ni,(hex(m.g),len(P),m.nv,I.size,m.ni); a=np.zeros(len(P),m.old.dtype); a['p']=P; a['uv'][:,0]=uv; a['uv'][:,1]=uv if uv1 is None else uv1
        up=m.old[np.argmax(m.old['n'][:,1]*(m.old['c'][:,:3].sum(1)+1))]; a['uv'][:,2]=up['uv'][2]; a['c']=up['c'] if col is None else col
        n=np.zeros((len(P),3)); f=np.cross(P[I[:,1]]-P[I[:,0]],P[I[:,2]]-P[I[:,0]])
        for k in range(3): np.add.at(n,I[:,k],f)
        n/=np.maximum(np.linalg.norm(n,axis=1),1e-9)[:,None]; t=np.cross(n,[0,0,1.]); t/=np.maximum(np.linalg.norm(t,axis=1),1e-9)[:,None]; a['n'],a['t'],a['b']=n,t,np.cross(n,t)
        d[m.vo:m.vo+a.nbytes]=a.tobytes(); q=I.astype('<u2'); d[m.io:m.io+q.nbytes]=q.tobytes(); m.count(d,I.size); lo,hi=P.min(0),P.max(0)
        if m.box: struct.pack_into('<3f',d,m.box+8,*lo); struct.pack_into('<3f',d,m.box+0x14,*hi)
def compact(V,T):
    u,i=np.unique(T[:,:3],return_inverse=True); return V[u],i.reshape(-1,3)
PIT=2.15                                               # depth of the cup (m) as in every stock level: with a shallow one the camera jumps into the sky near the cup (2.4 in the first game)
def shallow(P,cup,edge):
    """raise everything inside the cup (within 1.15 m of its middle) to PIT below the edge; its rounded lip becomes level like in the stock levels
    (a ball creeping over the lip counts as resting, then rolls in without a stroke: the round hangs, the next stroke crashes the game)"""
    q=np.hypot(P[:,0]-cup[0],P[:,2]-cup[2])<1.15; P=P.copy(); y=P[q,1]; P[q,1]=np.where(y>edge-.5,edge,np.maximum(y,edge-PIT)); return P
# trigger -> target (names of golf.stream); the last three: half size of the trigger box in units
PORTS=[('zoo_teleporter_B','zoo_tport_tgt_B'),('molehill_teleporter_A','molehill_tport_tgt_A'),('molehill_teleporter_B','molehill_tport_tgt_B'),('molehill_teleporter_C','molehill_tport_tgt_C'),('street_teleporter_00','street_tport_tgt_00'),
       ('street_teleporter_01','street_tport_tgt_01'),('baobab_teleporter','baboab_tport_tgt'),('ship_teleport_tube','ship_teleport_tube_target')]
LAKE=(4901,5363,-640,-438,23352,24057)                 # hole 1: the water around the tee is the trigger of zoo_teleporter_A
def main():
    src,stream,hole,out=sys.argv[1:5]; h=int(hole); L=level(src); d=bytearray(L.d); at,tee,_=max(matrices(d,L),key=lambda m:np.linalg.norm(m[1]-m[2])); W=world.load(stream); col=next(v for k,v in W.items() if k.endswith('_Col')); t0,c0=spots(stream,h)
    parts=[]; mv=[]
    for k,B in enumerate(ISLES[h]):
        V1,T1,_=island(col,B); u=np.unique(T1[:,:3])
        if k==0: f=floor(V1,T1,t0[0],t0[2],t0[1]+60)[0]; o=np.array([t0[0],t0[1] if f is None else f,t0[2]]); to=tee; right=(V1[u,0].max()-o[0])*S+tee[0]
        else: o=np.array([V1[u,0].min(),V1[u,1].min(),V1[u].mean(0)[2]]); to=np.array([right+25,tee[1],tee[2]-40])
        mv.append((B,lambda P,o=o,to=to:(np.asarray(P,float)-o)*S+to)); P,I=compact(V1,T1); parts.append((mv[-1][1](P),I,np.where(T1[:,3]==17,13,1)))
    place=lambda p:next(m(p) for B,m in mv if B[0]<p[0]<B[1] and B[2]<p[2]<B[3])
    if h==1: a,b,y,_,e,g=LAKE; q=place((a,0,e)); parts.append((np.array([place(x) for x in ((a,-446,e),(b,-446,e),(b,-446,g),(a,-446,g))]),np.array([[0,2,1],[0,3,2]]),np.ones(2,int)))
    n=0; V=[]; T=[]; M=[]
    for P,I,m in parts: V.append(P); T.append(I+n); M.append(m); n+=len(P)
    V,T,M=np.concatenate(V),np.concatenate(T),np.concatenate(M); cup=place(c0); edge=cup[1]+max(floor(V,T,cup[0]+1.6*np.cos(a),cup[2]+1.6*np.sin(a),cup[1]+4)[0] or -1e9 for a in np.arange(8)*np.pi/4)-cup[1]
    V=shallow(V,cup,edge); cup=np.array([cup[0],edge-PIT,cup[2]]); write_collision(d,V,T,M); struct.pack_into('<3f',d,at+0x70,*cup); tee2=tee
    if os.environ.get('TEE'):                              # test: tee at this place (m from the cup[, highest height])
        x,z,*y=map(float,os.environ['TEE'].split(',')); tee2=np.array([cup[0]+x,floor(V,T,cup[0]+x,cup[2]+z,y[0] if y else cup[1]+6)[0],cup[2]+z]); struct.pack_into('<3f',d,at,*tee2)
    print('hole',h,'tee',tee2.round(2),'cup',cup.round(2),'%.1f m'%np.linalg.norm(cup-tee2),len(V),'vertices',len(T),'triangles')
    # number and par in the display: the first game's hole h is hole h+1 of a round (hole 1 is in the level with the menu)
    st=open(stream,'rb').read(); par,=struct.unpack_from('<I',st,st.index(b'Par_Hole_%d\0'%h)-8); assert 2<=par<=6
    for q in L.find('ActorInfo'):
        if (L.name(q) or '').startswith('Hole_Info_'):
            assert 101<=L.word(q+0xe4)<=112; struct.pack_into('<I',d,q+0xe4,101+h)
            # its collision box (feet, around its place) is the playing area: outside = out of bounds
            c=L.ptr(q+0x120); pl=np.array(struct.unpack_from('<3f',d,q+0x50)); half=np.abs(V[np.unique(T[M==1])]-pl).max(0)+8; assert L.obj_class(c)=='CollisionInfo' and struct.unpack_from('<f',d,c+0x74)[0]==100
            struct.pack_into('<3f',d,c+0x70,half[0]*2/.3048,160,half[2]*2/.3048)
    for q in L.find('ValueInfo'):
        if L.name(q)=='Par_Hole_%02d'%(h+1): struct.pack_into('<I',d,q+0x24,par)
    # the table football of golf_foosaBall: actors and their way points go far down
    A=s.donor_actors(Path(src))[1]
    for a in A:
        if a['name'].startswith(('rod','goal','foosa','frag')) and a['name']!='rocket_trail_template_actor': y,=struct.unpack_from('<f',d,a['addr']+0x54); struct.pack_into('<f',d,a['addr']+0x54,y-300)
    for w in L.find('ActorWaypoint'):
        if w+0x50 not in (at,at+0x70): struct.pack_into('<f',d,w+0x54,struct.unpack_from('<f',L.d,w+0x54)[0]-300)
    # companion file for the runtime: "T box(min max) target direction"
    O=[(n,m) for _,n,m,_ in world.objects(stream) if m]; lines=[]
    def port(lo,hi,tgt): m=next(m for n,m in O if n==tgt); p=place(m[12:15]); lo,hi=place(lo),place(hi); lines.append('T '+' '.join('%.3f'%x for x in (*np.minimum(lo,hi),*np.maximum(lo,hi),*p,*m[8:11])))
    if h==1: a,b,y0,y1,e,g=LAKE; port((a,y0,e),(b,y1,g),'zoo_tport_tgt_A')
    for a,b in PORTS:
        for n,m in O:
            if n.startswith(a) and n!=b and any(B[0]<m[12]<B[1] and B[2]<m[14]<B[3] for B in ISLES[h]): p=np.array(m[12:15]); port(p-(38,40,38),p+(38,40,38),b)
    import golf_world,golf_visual; dn=golf_visual.Donor(L,d); print({k:len(v) for k,v in dn.slots.items()},len(dn.free),'bindings'); fix=lambda m:lambda P:shallow(m(P),cup,edge)
    for r in golf_visual.fill(dn,golf_world.visible(stream),golf_world.textures(stream),[(B,fix(m)) for B,m in mv]): print('  ',*r)
    import golf_parts; near=lambda p:next((m(p) for B,m in mv if B[0]<p[0]<B[1] and B[2]<p[2]<B[3]),mv[0][1](p)); lines+=golf_parts.fill(dn,stream,golf_world.textures(stream),h,O,near,tee)
    open(os.path.splitext(out)[0]+'.golf','w').write('\n'.join(lines)+'\n'); print(*lines,sep='\n')
    d=dn.finish(); print('added %.1f MB, left: %s'%(len(dn.add)/1e6,{k:len(v) for k,v in dn.slots.items()})); open(out,'wb').write(d)
if __name__=='__main__': main()
