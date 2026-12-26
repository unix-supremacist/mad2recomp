"""list_stream.py LEVEL.stream N: resources of a level of the first game, the N largest of every kind."""
import struct,sys,re,collections
d=open(sys.argv[1],'rb').read(); o=0; tot=collections.Counter(); rows=[]; ent=[]
while o+12<=len(d):
    t,s,v=struct.unpack_from('<III',d,o); b=d[o+12:o+12+s]
    if t==0x716:
        # length-prefixed strings in the head
        st=re.findall(rb'[\x20-\x7e]{4,}',b[:400]); rows.append((o,s,[x.decode() for x in st[:5]],b[:16].hex()))
    elif t==0x704: ent.append((o,b))
    o+=12+s
kind=collections.defaultdict(list)
for r in rows:
    k=next((x for x in r[2] if x.startswith('rwID') or x.startswith('rwa')),'?'); kind[k].append(r); tot[k]+=r[1]
for k,n in tot.most_common(): print(k,len(kind[k]),n)
print()
for k in kind:
    for r in sorted(kind[k],key=lambda r:-r[1])[:int(sys.argv[2])]: print(hex(r[0]),r[1],[x[-70:] for x in r[2]])
print(len(ent)); 
for o,b in ent[:3]: print(hex(o),len(b),b[:160].hex(' ',4),re.findall(rb'[\x20-\x7e]{4,}',b)[:12])
