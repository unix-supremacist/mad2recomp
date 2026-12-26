"""script_vars.py FILE.ai [x]: named variables and constants of a script of the first game (MAD1-PORT-NOTES.md)."""
import struct,sys
b=open(sys.argv[1],'rb').read(); i=b.index(b'TFB Script')+10; u32=lambda o:struct.unpack_from('<I',b,o)[0]
i+=4; T=[]
for t in range(3):
    n=u32(i); i+=4; r=[]
    for _ in range(n): l=b[i]; r.append(b[i+1:i+1+l].decode('latin1')); i+=5+l
    T.append(r)
ops,ext,loc=T; sv=ops.index('set value::op-code')
nm=lambda r: (loc[((r&0xffffff)>>14)-13]+'.%x'%((r&0x3fff)>>8) if r>>24==0xff and 13<=(r&0xffffff)>>14<len(loc)+13 else 'my.%x'%((r&0x3fff)>>8) if r>>14==0x3ffff else ext[r>>14]+'.%x'%((r&0x3fff)>>8) if r>>14<len(ext) else hex(r))
# set value ops: op, mask 1, size, target ref, type, value
j=i; out=[]
while j<len(b)-12:
    if b[j]==sv and u32(j+1) in(1,) and 9<=b[j+5]<=40:
        z=b[j+5]; d=b[j+6:j+6+z]; tgt=struct.unpack_from('<I',d,0)[0]; ty=d[4]; v=struct.unpack_from('<I',d,5)[0]
        s=nm(tgt)
        if not s.startswith('0x'):
            out.append((j,s,ty,'%d'%v if ty==0 else '%g'%struct.unpack('<f',struct.pack('<I',v))[0] if ty==1 else nm(v),d[9:].hex())); j+=6+z; continue
    j+=1
for o in out: print('%05x'%o[0],*o[1:])
if len(sys.argv)>2:
    print([(k,x.split('::')[0]) for k,x in enumerate(loc)][8:100])
    # creates
    cr=ops.index('create variable::op-code'); c=[]
    for j in range(i,len(b)-10):
        if b[j]==cr and u32(j+1)==1 and b[j+5]==4 and b[j+9]==0xff: c.append((u32(j+6)&0xffffff)>>14)
    print('created',c)
