import sys,glob
from PIL import Image
o,ds=sys.argv[1],sys.argv[2:]; R=[sorted(glob.glob(d+'/shots/*.ppm'),key=lambda f:int(f.split('-')[-1][:-4])) for d in ds]; n=max(map(len,R)); c=min(4,n)
rows=[r[i:i+c] for r in R for i in range(0,len(r),c)]; w=Image.new('RGB',(480*c,270*len(rows)))
for j,r in enumerate(rows):
    for i,f in enumerate(r): w.paste(Image.open(f).resize((480,270)),(480*i,270*j))
w.save(o)
