import struct,sys
for p in sys.argv[1:]:
    with open(p,'r+b') as f:
        h=struct.unpack('<12I',f.read(48)); N=h[3]; c=struct.unpack(f'<{N}I',f.read(4*N)); d=0xffffffff//N; s=max(abs(min(x//d,N-1)-i) for i,x in enumerate(c)); f.seek(20); f.write(struct.pack('<I',s)); print(p,N,'range',h[5],'->',s)
