import struct, bisect, collections, json, os
from functools import lru_cache

TSTR_TYPE=1
_HERE=os.path.dirname(os.path.abspath(__file__))
try:
    LIST_CLASSES=set(json.load(open(os.path.join(_HERE,'list_classes.json'))))
except Exception:
    LIST_CLASSES=set()
# Lists whose element size is 1 byte; all other list classes hold 4-byte elements/pointers.
BYTE_LISTS={'igUnsignedCharList','igCharList'}
def elem_size(cls):
    return 1 if cls in BYTE_LISTS else 4

class Level:
    def __init__(self, path):
        self.path=path
        self.d=open(path,'rb').read()
        d=self.d
        # sections
        secs=[]; off=0x10; prev=None
        while off+16<=len(d) and len(secs)<32:
            so,ss,sa,sf=struct.unpack_from('<4I',d,off)
            if secs and so!=prev: break
            if so==0 and ss==0: break
            secs.append((so,ss,sa,sf)); prev=so+ss; off+=16
        self.sections=secs
        self.sec0=secs[0][0]; self.sec1=secs[1][0]
        self.sec1_size=secs[1][1]
        # chunks
        cnt,rel=struct.unpack_from('<II',d,self.sec0+0x10)
        pos=self.sec0+rel
        self.chunks=[]
        for i in range(cnt):
            ty,u1,u2,c,st,h=struct.unpack_from('<6I',d,pos)
            self.chunks.append(dict(i=i,type=ty,count=c,stride=st,off=pos,hdr6=h,payload=d[pos+0x18:pos+st]))
            pos+=st
        # class names and sizes
        for ch in self.chunks:
            if ch['type']==0:
                p=ch['payload']; names=[]; q=0
                while q<len(p):
                    e=p.index(b'\0',q) if b'\0' in p[q:] else len(p)
                    if e>q: names.append(p[q:e].decode('latin1'))
                    q=e+1
                self.class_names=names
            if ch['type']==13:
                self.class_sizes=list(struct.unpack_from('<%dI'%ch['count'],ch['payload'],0))
        # tstr and ext keys
        for ch in self.chunks:
            if ch['type']==1:
                p=ch['payload']; arr=[]; q=0
                for _ in range(ch['count']):
                    e=p.index(b'\0',q); arr.append(p[q:e].decode('latin1')); q=e+1
                self.tstr=arr
            if ch['type']==2:
                self.ext_keys=list(struct.unpack_from('<%dI'%ch['count'],ch['payload'],0))
        # TMHN memory handle table: count records of {size_word, pool_ref}; pool N -> section N+1
        self.handles=[]
        for ch in self.chunks:
            if ch['type']==11:
                for i in range(ch['count']):
                    sz,ref=struct.unpack_from('<II',d,ch['off']+0x18+i*8)
                    size=sz&0x07ffffff; pool=ref>>24; off=ref&0xffffff; sec=pool+1
                    base=None
                    if sec<len(self.sections):
                        base=self.sections[sec][0]+off
                        if base+size>len(d): base=None
                    self.handles.append(dict(size_word=sz,size=size,ref=ref,pool=pool,off=off,sec=sec,base=base))
        # decode nibble chunks
        def dec(payload,count):
            pos=0; high=False
            def nib():
                nonlocal pos,high
                b=payload[pos]; v=(b>>4) if high else (b&0xF)
                if high: pos+=1
                high=not high
                return v
            out=[]; cum=0
            for _ in range(count):
                n=nib(); val=n&7; sh=3
                while n&8:
                    n=nib(); val|=(n&7)<<sh; sh+=3
                cum=(cum+4+val*4)&0xffffffff
                out.append(cum)
            return out
        self.dec=dec
        self.fix={t:set() for t in [4,5,6,7,0xc,0xf]}
        self.rvtb_vals={}
        for ch in self.chunks:
            ty=ch['type']
            if ty in (4,5,6,7,0xc,0xf):
                vals=dec(ch['payload'],ch['count'])
                for v in vals:
                    if ty==5: self.rvtb_vals.setdefault(v,0)
                    a=self.resolve(v)
                    if a is not None: self.fix[ty].add(a)
        self.rvtb_vals=sorted(self.rvtb_vals)
        # object list = addresses in RVTB (resolved)
        self.objects={}
        for v in self.rvtb_vals:
            a=self.resolve(v)
            if a is None: continue
            if a<self.sec1 or a+4>self.sec1+self.sec1_size: continue
            ci=struct.unpack_from('<I',d,a)[0]
            if ci<len(self.class_names):
                self.objects[a]=ci
        self.obj_addrs=sorted(self.objects)
        # sorted fixup locs for lookup
        self.rstr_locs=sorted(self.fix[4]); self.rofs_locs=sorted(self.fix[6]); self.rext_locs=sorted(self.fix[7]); self.rmhn_locs=sorted(self.fix[0xc])
        self.locs=set()
        for s in self.fix.values(): self.locs|=s
        self.locs_sorted=sorted(self.locs)
        self._names={}
        self._build_names()
    def resolve(self,v):
        seg=v>>24; off=v&0xffffff
        if seg==0: return self.sec1+off
        if seg<len(self.sections): return self.sections[seg][0]+off
        return None
    def seg(self,absaddr):
        if self.sec1<=absaddr<self.sec1+0x1000000: return absaddr-self.sec1
        # section relative
        for i,(so,ss,_,_) in enumerate(self.sections):
            if i>0 and so<=absaddr<so+ss: return (i<<24)|(absaddr-so)
        return None
    def word(self,a): return struct.unpack_from('<I',self.d,a)[0]
    def cname(self,ci): return self.class_names[ci] if 0<=ci<len(self.class_names) else f'?{ci}'
    def obj_class(self,a):
        ci=self.objects.get(a)
        return self.cname(ci) if ci is not None else ''
    def osize(self,a):
        ci=self.objects.get(a)
        return self.class_sizes[ci] if ci is not None else 0
    def ptr(self,a):
        if a not in self.fix[6]: return None
        raw=self.word(a)
        if raw==0: return 0
        return self.resolve(raw)
    def str_at(self,a):
        if a not in self.fix[4]: return None
        idx=self.word(a)
        if idx<len(self.tstr): return self.tstr[idx]
        return f'<TSTR {idx}>'
    def _build_names(self):
        for a,ci in self.objects.items():
            nm=None
            if a in self.fix[4]: pass
            # name is usually at +8 if RSTR and points to string
            nm=self.str_at(a+8)
            if nm is None:
                # check rstr within object
                lo=a; hi=a+self.class_sizes[ci]
                # binary search rstr locs
                i=bisect.bisect_left(self.rstr_locs,lo)
                while i<len(self.rstr_locs) and self.rstr_locs[i]<hi:
                    s=self.str_at(self.rstr_locs[i])
                    if s: nm=s; break
                    i+=1
            self._names[a]=nm or ''
    def name(self,a): return self._names.get(a,'')
    def find(self, cls, name=None, exact=True):
        out=[]
        for a,ci in self.objects.items():
            if self.cname(ci)!=cls: continue
            nm=self.name(a)
            if name is None or (nm==name if exact else name.lower() in nm.lower()): out.append(a)
        return out
    def lister_elems(self,a):
        cnt=self.word(a+8); raw=self.word(a+0x14)
        if raw==0: return []
        arr=self.resolve(raw)
        if arr is None: return []
        out=[]
        for i in range(cnt):
            w=self.word(arr+i*4)
            if a if False else False: pass
            out.append((w, self.resolve(w) if (w>>31)==0 and (arr+i*4) in self.fix[6] else None, (arr+i*4) in self.fix[7]))
        return out
    def describe(self,a):
        ci=self.objects.get(a)
        if ci is None: return f'<invalid 0x{a:X}>'
        nm=self.name(a)
        return f'{self.cname(ci)}@0x{a:X}'+(f'("{nm}")' if nm else '')
    def dump_obj_fields(self,a):
        ci=self.objects[a]; sz=self.class_sizes[ci]
        print(self.describe(a),'size',hex(sz))
        for loc in sorted(x for x in self.locs if a<=x<a+sz):
            w=self.word(loc)
            if loc in self.fix[4]: extra='RSTR='+repr(self.str_at(loc))
            elif loc in self.fix[7]:
                idx=w&0x7fffffff; extra=f'REXT key=0x{self.ext_keys[idx]:08X}' if idx<len(self.ext_keys) else 'REXT OOB'
            elif loc in self.fix[6]:
                t=self.resolve(w) if w else 0
                extra='-> '+(self.describe(t) if t and t in self.objects else hex(t or 0))
            elif loc in self.fix[5]: extra='RVTB'
            elif loc in self.fix[0xc]: extra='RMHN'
            else: extra=''
            print(f'  +0x{loc-a:03X}: 0x{w:08X} {extra}')

    def is_list_class(self, cls):
        return cls in LIST_CLASSES

    def list_info(self, a):
        """For a list-like object, return (array_abs, count, elem_size, raw_data_ptr) if it has a
        backing array in Section 1, else None."""
        c=self.obj_class(a)
        if not c or c not in LIST_CLASSES: return None
        loc=a+0x14
        if loc not in self.fix[6]: return None
        raw=self.word(loc)
        if raw==0: return None
        arr=self.resolve(raw)
        if arr is None: return None
        if arr in self.objects: return None
        if not (self.sec1 <= arr < self.sec1 + self.sec1_size): return None
        cnt=self.word(a+8)
        return (arr, cnt, elem_size(c), raw)

    def inline_blob_len(self, owner, field, target):
        """Length of an inline blob pointed to by a ROFS field or list-array slot.
        TFB/TFB-like blocks store packed (tag<<24 | len) in the word preceding the pointer;
        tags observed: 0x80, 0x90. Falls back to distance to the next RVTB object."""
        if field is not None and field >= 4:
            pv=self.word(owner+field-4)
            tag=pv>>24; ln=pv&0xffffff
            if tag in (0x80,0x90) and ln>0 and target+ln<=len(self.d):
                return ln
        i=bisect.bisect_right(self.obj_addrs,target)
        if i<len(self.obj_addrs):
            return self.obj_addrs[i]-target
        return max(0, self.sec1+self.sec1_size-target)

    @property
    def chunks_by_type(self):
        m={}
        for ch in self.chunks: m.setdefault(ch['type'],ch)
        return m
