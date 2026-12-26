"""montage.py OUT.png WIDTH DIR...   put every dumped frame of the runs side by side (labels: run name)"""
import sys, glob, os
from PIL import Image, ImageDraw
out, w = sys.argv[1], int(sys.argv[2]); im = []
for d in sys.argv[3:]:
    for f in sorted(glob.glob(d + '/shots/*'), key=lambda f: [int(s) if s.isdigit() else s for s in __import__('re').split(r'(\d+)', f)]):
        try: a = Image.open(f).convert('RGB')
        except Exception: continue
        a = a.resize((w, a.height * w // a.width)); ImageDraw.Draw(a).text((4, a.height - 12), os.path.basename(d) + ' ' + os.path.basename(f), fill=(255, 255, 0)); im.append(a)
cols = max(1, 1600 // w); h = max(a.height for a in im); rows = -(-len(im) // cols)
s = Image.new('RGB', (cols * w, rows * h))
for i, a in enumerate(im): s.paste(a, (i % cols * w, i // cols * h))
s.save(out); print(out, s.size, len(im))
