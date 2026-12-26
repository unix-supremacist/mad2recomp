"""view_icons.py ICONS.bin OUT.png: every set of a button picture file (launcher/icons.go) as one picture."""
import struct,sys,io
from PIL import Image
def undxt(b,w,h):
    n=(w//4)*(h//4)*16
    hd=struct.pack('<4s7I44x',b'DDS ',124,0x81007,h,w,n,0,1)+struct.pack('<2I4s5I',32,4,b'DXT5',0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0)
    return Image.open(io.BytesIO(hd+b[:n])).convert('RGBA')
b=open(sys.argv[1],'rb').read(); ns,nr=struct.unpack_from('<2I',b,4); o=12; R=[]
for i in range(nr):
    h=struct.unpack_from('<6H',b,o); o+=12; s=h[4]*h[5]; R.append((h,[b[o+k*s:o+(k+1)*s] for k in range(ns)])); o+=s*ns
print(ns,nr,[r[0] for r in R[:3]])
S=Image.new('RGB',(728+8*104,ns*110),(90,60,120))
big=[i for i in range(nr) if R[i][0][:2]==(256,256)]
for s in range(ns):
    t=undxt(R[0][1][s],728,64); S.paste(t,(0,s*110+20),t)
    for j,i in enumerate(big):
        t=undxt(R[i][1][s],256,256).transpose(Image.FLIP_TOP_BOTTOM).resize((100,100)); S.paste(t,(728+j*104,s*110),t)
S.save(sys.argv[2])
