"""Port the PS3-only Gloria swimsuit bottom model to a PC-format level (source for restore_costumes.py --bottom).

usage: python3 -I port_ps3_bottom.py PC_DUTYFREE.bld PS3_LEVEL_LE.bld OUT.bld

PC_DUTYFREE.bld   PC DutyFree level.bld (holds Gloria_Swimwear.mdl, the swimsuit top; used as the template graph)
PS3_LEVEL_LE.bld  a PS3 clothing level (e.g. Waterhole) after  python3 -I tools/consoles/wii2le.py level.bld le.bld
OUT.bld           PC_DUTYFREE + a clone of the top model renamed to Gloria_Swimwear_Bottom.mdl, with the PS3 bottom's mesh,
                  bounds and textures. Only the new ModelInfo matters; restore_costumes.py clones it from here.

Why a template works (checked on the top, which exists on both platforms):
- Vertex format is identical (56-byte stride: float2 uv @0, float3 pos @8, normal @0x14, tangent @0x20, binormal @0x2c), so a
  PS3 vertex buffer is the PC one with every 32-bit word byte-swapped (uv/pos/normal match the PC top exactly; tangents differ
  slightly, an exporter difference). Indices: 16-bit, byte-swapped.
- Textures are linear DXT on both: PS3 data == PC data padded to a 128-byte multiple (Starfish NORM/SPEC identical after cutting).
  The top and bottom materials share one layout (diffuse DXT1, NORM DXT5, SPEC DXT1, normalflat, black), so only the three
  igImage2 names/dims/mips/data change.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igzappend import Level, Appender, Job

MDL = 'C:/TFB/Content/Models/DutyFree_MDLs/'
TEX = 'C:/TFB/Content/Models/dutyfree/textures/'
IMAGES = {'starfish.png': 'Crab_Swimwear_AH.png', 'Starfish_NORM.png': 'Crab_Swimwear_AH_NORM.png',
          'Starfish_SPEC.png': 'Crab_Swimwear_AH_SPEC.png'}


class BELevel(Level):
    """wii2le-converted console level: section 1 and TMHN are little-endian; class sizes and external keys are still BE,
    and string pointers are (k << 24 | offset) into header section k + 1."""
    def __init__(self, path):
        super().__init__(path)
        sw = lambda v: struct.unpack('>I', struct.pack('<I', v))[0]
        self.class_sizes = [sw(v) for v in self.class_sizes]
        self.ext_keys = [sw(v) for v in self.ext_keys]

    def bname(self, a):
        v = self.word(a + 8); k = v >> 24
        if not 1 <= k < len(self.sections) - 1: return None
        so, ss = self.sections[k + 1][0], self.sections[k + 1][1]
        if (v & 0xFFFFFF) >= ss: return None
        p = so + (v & 0xFFFFFF); e = self.d.find(b'\0', p, p + 256)
        return self.d[p:e].decode('latin1') if e > p else None

    def named(self, cls, name):
        return [a for a in self.find(cls) if self.bname(a) == name]

    def hdata(self, hi):
        h = self.handles[hi]; return self.d[h['base']:h['base'] + h['size']]

    def p(self, loc): return self.resolve(self.word(loc))


def dxt_size(w, h, mips, block):
    n = 0
    for _ in range(mips):
        n += max(1, w // 4) * max(1, h // 4) * block; w = max(1, w // 2); h = max(1, h // 2)
    return n


def main():
    df_path, p3_path, out_path = sys.argv[1:]
    u = Level(df_path); src = Level(df_path)   # separate source instance, so handles are cloned (and replaceable)
    p3 = BELevel(p3_path)

    # ---- PS3 bottom: geometry -> attr list -> igGeometryAttr -> vertex/index buffers
    g = p3.named('igGeometry', 'Gloria_Swimwear_BottomShape')
    if len(g) != 1: raise SystemExit(f'PS3 level: {len(g)} Gloria_Swimwear_BottomShape geometries')
    g = g[0]
    box = p3.d[p3.p(g + 0xC) + 8:p3.p(g + 0xC) + 0x20]
    al = p3.p(g + 0x20); arr, n, es = p3.list_info(al)[:3]   # igGeometry +0x20 -> igAttrList
    ga = [p3.resolve(p3.word(arr + i * 4)) for i in range(n)]
    ga = [a for a in ga if p3.obj_class(a) == 'igGeometryAttr']
    if len(ga) != 1: raise SystemExit('PS3 bottom: expected one igGeometryAttr')
    vb, ib = p3.p(ga[0] + 0x10), p3.p(ga[0] + 0x14)
    nv, ni = p3.word(vb + 8), p3.word(ib + 8)
    stride = 56
    vbe = p3.hdata(p3.word(vb + 0x14)); ibe = p3.hdata(p3.word(ib + 0x14))
    if len(vbe) != nv * stride or len(ibe) < ni * 2: raise SystemExit(f'PS3 bottom buffers: {len(vbe)}/{nv} {len(ibe)}/{ni}')
    vle = b''.join(vbe[i:i + 4][::-1] for i in range(0, len(vbe), 4))
    ile = b''.join(ibe[i:i + 2][::-1] for i in range(0, ni * 2, 2))
    if max(struct.unpack(f'<{ni}H', ile)) >= nv: raise SystemExit('PS3 bottom: index out of range')
    ps3img = {}
    for pc_name, p3_name in IMAGES.items():
        im = p3.named('igImage2', TEX + p3_name)
        if len(im) != 1: raise SystemExit(f'PS3: {len(im)} images {p3_name}')
        im = im[0]; dims = p3.word(im + 0xC); w, h = dims >> 16, dims & 0xffff
        f4 = p3.word(im + 0x10); mips = f4 & 0xffff   # BE u16 pair after the 32-bit swap: (mips, 1) -> low half
        ps3img[pc_name] = (dims, w, h, mips, p3.hdata(p3.word(im + 0x24)))

    # ---- PC template: the swimsuit top
    m = src.find('ModelInfo', MDL + 'Gloria_Swimwear.mdl')
    if len(m) != 1: raise SystemExit('PC DutyFree: no Gloria_Swimwear.mdl')
    app = Appender(u)
    job = Job(src, [m[0]], label='swim bottom', top=True)
    app.add(job); app.plan()
    renames = {m[0]: MDL + 'Gloria_Swimwear_Bottom.mdl'}
    patches = []   # (src_addr, offset, bytes)
    handle_data = {}
    for a in job.order:
        c = src.obj_class(a); nm = src.name(a)
        if c == 'igGeometry' and nm == 'Gloria_SwimwearShape':
            renames[a] = 'Gloria_Swimwear_BottomShape'
        elif c == 'TFBBodyInfo' and nm.endswith('Gloria_swimwear.ma'):
            renames[a] = nm[:-len('Gloria_swimwear.ma')] + 'Gloria_swimwear_bottom.ma'
        elif c == 'igTechniqueInstance' and nm == 'TFB_Starfish':
            renames[a] = 'TFB_Crab'
        elif c == 'igAABox':
            patches.append((a, 8, box))
        elif c == 'igVertexBuffer':
            if src.word(a + 8) * stride != src.handles[src.word(a + 0x14)]['size']: raise SystemExit('PC top: vertex stride != 56')
            patches.append((a, 8, struct.pack('<I', nv))); handle_data[src.word(a + 0x14)] = vle
        elif c == 'igIndexBuffer':
            patches.append((a, 8, struct.pack('<I', ni))); handle_data[src.word(a + 0x14)] = ile
        elif c == 'igImage2' and nm.split('/')[-1] in IMAGES:
            base = nm.split('/')[-1]; dims, w, h, mips, data = ps3img[base]
            block = 16 if base == 'Starfish_NORM.png' else 8   # NORM is DXT5, diffuse/SPEC DXT1 (on both platforms)
            tdims = src.word(a + 0xC)
            if src.handles[src.word(a + 0x24)]['size'] != dxt_size(tdims >> 16, tdims & 0xffff, src.word(a + 0x10) >> 16, block):
                raise SystemExit(f'{base}: PC template size is not DXT{1 if block == 8 else 5}')
            need = dxt_size(w, h, mips, block)
            if len(data) < need or len(data) - need >= 128: raise SystemExit(f'{base}: PS3 data {len(data)} vs DXT {need}')
            renames[a] = TEX + IMAGES[base]
            patches.append((a, 0xC, struct.pack('<I', dims)))
            patches.append((a, 0x10, struct.pack('<I', (mips << 16) | (src.word(a + 0x10) & 0xffff))))
            handle_data[src.word(a + 0x24)] = data[:need]
    if len(handle_data) != 5 or not any(src.obj_class(a) == 'igAABox' for a, _, _ in patches):
        raise SystemExit(f'template mismatch: {len(handle_data)} handles replaced')
    job.renames = renames; job.handle_data = handle_data

    def post(ap):
        for a, off, b in patches:
            no = ap.off(job, a) + off; ap.sec[no:no + len(b)] = b
    app.post(post)
    out = app.build()
    open(out_path, 'wb').write(out)
    print(f'ported: {nv} verts, {ni} indices, images {[IMAGES[k] for k in ps3img]} -> {out_path} {len(out)}')


if __name__ == '__main__':
    main()
