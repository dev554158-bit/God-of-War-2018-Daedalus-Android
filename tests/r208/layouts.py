"""Usage: python layouts.py scan.txt cache.zip > layouts.txt
Recover scalar graphics layouts from actual GCN IDs, SPIR-V and pipeline keys.
"""
from pathlib import Path
import sys, struct, collections, zipfile
seen=collections.defaultdict(set)
wads=0
for line in open(sys.argv[1]):
    if line.startswith('W '):
        wads+=1
    else:
        _,h,kind,length,digest=line.split()
        seen[int(h)].add((int(kind),digest))
valid={h:next(iter(v))[0] for h,v in seen.items() if len(v)==1}
z=zipfile.ZipFile(sys.argv[2])
st={}
locations={}
if len(sys.argv)>3:inventory=open(sys.argv[3],"w")
counts=collections.Counter()
for k in z.namelist():
    if not k.endswith('.spv'):continue
    h,perm=Path(k).stem.split('_')
    h=int(h,16)
    mid=h^(int(perm)+0x9e3779b9+(h<<12)+(h>>4))
    inputs=set()
    w=memoryview(z.read(k)).cast('I')
    assert w[0]==0x07230203
    i=5
    bd,cl,tys,dt,sets={},{},{},{},{}
    while i<len(w):
        n=w[i]>>16
        op=w[i]&65535
        if not n or i+n>len(w):raise ValueError(k)
        if op==15:stage=w[i+1]
        if op==71 and w[i+2]==33:bd[w[i+1]]=w[i+3]
        if op==71 and w[i+2]==34:sets[w[i+1]]=w[i+3]
        if op==71 and w[i+2]==30:inputs.add(w[i+1])
        if op==59:cl[w[i+2]]=w[i+3];dt[w[i+2]]=w[i+1]
        if op in (25,26,27,28,30,32):tys[w[i+1]]=tuple(w[i:i+n])
        i+=n
    nloc=sum(cl.get(x)==1 for x in inputs)
    locations[mid]=nloc if stage==0 else 0
    matched={0:69,4:65,5:81}.get(stage)==valid.get(h) and h in valid
    counts['parsed']+=1
    if len(sys.argv)>3:
        print(stage,int(matched),nloc,len(set(bd.values())),len(set(v for a,v in bd.items()
              if cl.get(a)==0 and (tys[tys[dt[a]][3]][0]&65535)==25)),file=inventory)
    if not matched:continue
    counts['modules']+=1
    if stage not in (0,4):continue
    types={}
    for a,v in bd.items():
        ty=tys[tys[dt[a]][3]]
        op=ty[0]&65535
        t=7 if cl[a]==12 else 6 if cl[a]==2 else 0 if op==26 else 2 if op==25 and ty[7]==1 else 3 if op==25 else 99
        if sets.get(a)!=0 or (v in types and types[v]!=t) or op==28: t=99
        types[v]=t
    if mid in st:raise ValueError('ambiguous stage')
    st[mid]=(stage,types)
    counts['variables']+=len(bd)
    counts['bindings']+=len(types)
    if not any(t in (2,3) for t in types.values()):counts['no_images']+=1
layouts=collections.Counter()
for k in z.namelist():
    if '/g_' not in k:continue
    ids=[x for x in struct.unpack_from('<5Q',z.read(k),8) if x]
    counts['graphics']+=1
    if not ids or not all(x in st for x in ids):continue
    counts['matched']+=1
    types={i:(t,1<<s) for s,b in (st[x] for x in ids) for i,t in b.items()}
    if len(types)!=sum(len(st[x][1]) for x in ids) or sorted(types)!=list(range(len(types))):continue
    if any(t==99 for t,s in types.values()) or not 0<len(types)<=64:continue
    key=tuple(types[i] for i in range(len(types)))
    layouts[key]+=1
    if len(sys.argv)>3:print(sum(locations[x] for x in ids),end=" ")
    print(len(key),*(t+256*s for t,s in key))
print(wads,len(seen),len(valid),counts,'scalar keys',sum(layouts.values()),'unique layouts',len(layouts),file=sys.stderr)
