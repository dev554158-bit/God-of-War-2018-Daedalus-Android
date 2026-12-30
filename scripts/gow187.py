"""GCN pass analysis for ranking only. No speculative cache writes."""
import struct
from functools import lru_cache
from collections import Counter,defaultdict
import heapq


def ops(code):
    i = 2
    while i < len(code):
        w = code[i]
        op = w >> 26
        n = 1
        if op in (52, 53, 54, 55, 56, 58, 60, 62):
            n = 2
        elif w >> 31 == 0:
            if w & 511 == 255 or w >> 25 in (32, 33):
                n = 2
        elif w >> 30 == 2:
            if w >> 23 != 383 and (w & 255 == 255 or (w >> 23 not in (381,) and w >> 8 & 255 == 255)) and (w >> 28 != 11 or w >> 23 in (381, 382)):
                n = 2
        if i + n > len(code):
            break
        yield (i, w)
        i += n

def scan(code, vertex=False, opaque=False):
    # Each scalar load creates a fresh descriptor identity. Count repeated
    # accesses to the same SGPR definition only once. This is a static
    # estimate, not a control flow analysis or a replacement for SharpFetch.
    regs = {}
    sam = set()
    img = set()
    buf = set()
    user = set()
    implicit = set()
    pcf = False
    for idx, w in ops(code):
        if w >> 27 == 24:
            op = w >> 22 & 31
            a = (w >> 9 & 63) * 2
            if a < 10 and op < 2 and (a not in regs):
                user.add(a)
            if 8 <= op <= 12:
                buf.add(regs.get(a, a))
            if op <= 4 or 8 <= op <= 12:
                for j in range(1 << (op & 7)):
                    regs[(w >> 15 & 127) + j] = (idx, j)
        elif w >> 26 == 60:
            x = code[idx + 1]
            pcf |= w >> 18 & 127 == 63
            a = (x >> 16 & 31) * 4
            img.add(regs.get(a, a))
            if w >> 18 & 127 >= 32:
                a = (x >> 21 & 31) * 4
                sam.add(regs.get(a, a))
        elif w >> 26 in (56, 58):
            a = (code[idx + 1] >> 16 & 31) * 4
            if vertex and a not in regs:
                implicit.add(a)
            else:
                buf.add(regs.get(a, a))
    # Calibrated classes for dynamically addressed vertex streams.
    extra = int(bool(implicit)) + int(len(implicit)>=11)
    if len(buf)>=2 and opaque:
        user.add(0)
    return (max(0, len(img) - pcf), len(sam), len(buf)+extra, 2 * len(user))

def describe(kind, b, code, group):
    a = kind
    if a not in (65, 69):
        return
    if len(b) < 196 or b[76] not in range(44, 150) or b[56] == 0:
        return
    v = struct.unpack_from('<I', b, 56)[0]
    u = b[88] >> 1 & 31
    q = b[87] & 3
    if a == 65:
        if b[124] > 32:
            return
        im, sa, bu, user = scan(code,opaque=group==0x170)
        return (v, u, q, b[92:96], b[100:112], b[132:132 + 2 * b[124]], user, int(u > 0) + bu, im, sa)
    im, sa, bu, user = scan(code,True)
    return (v, u, q, b'', b'', b'', user, 2 + bu, im, sa)

def restore(f, body):
    v, u, q, export, inp, params, *_ = f
    r = bytearray(body)
    struct.pack_into('<III', r, 24, u, q, v)
    if export:
        r[64:76] = inp
        r[76:204] = bytes(128)
        for n, (p,) in enumerate(struct.iter_unpack('<H', params)):
            r[76 + 4 * n:80 + 4 * n] = bytes((p & 31, bool(p & 1024), bool(p & 4096), p >> 8 & 3))
    return bytes(r)

def extract(data):
    # LP64 v12. Return StageSpecialization only, never descriptor addresses.
    if len(data)<10668 or struct.unpack_from('<II',data)!=(12,142):
        raise ValueError('meta ABI')
    end=data.find(b'SRTB')
    if end<0:end=len(data)
    n=struct.unpack_from('<I',data,end-8)[0]
    start=end-32-4*n-10336
    if start<500 or not 16<=n<=65536:raise ValueError('metadata extent')
    counts=tuple(struct.unpack_from('<Q',data,start+j)[0] for j in (2240,9416,10256))
    if (any(x>m for x,m in zip(counts,(40,64,16))) or
        start!=500+16*counts[0]+24*counts[1]+counts[2]):
        raise ValueError('resource layout')
    return data[24:start],counts



class Catalog:
    def __init__(self):
        self.loc={}
        self.info={}
        self.classes={}
        self.areas=defaultdict(int)
        self.sizes={}
        self.params={}
        self.roles={}

    def add(self,h,kind,words,flags,group,name,post,bit):
        self.loc[h]=self.loc.get(h,0)|bit
        if h in self.info:return
        if len(self.loc)>32768:raise ValueError('WAD program limit')
        role=self.roles.setdefault(name.split(b'_vs_')[0],len(self.roles)) if kind==69 else 65535
        self.classes[h]=(role,flags)
        self.sizes[h]=(kind,len(words)*4)
        freq=Counter(w>>22 for w in words)
        self.info[h]=(kind,group,*(freq[x] for x in (770,771,778,779)),
                      sum(w>>26==60 for w in words),
                      *(len({w&511 for w in words if w>>22==op}) for op in (771,770)))
        if post[:8]==bytes(8):post=post[8:]
        params=describe(kind,post,words,group)
        if params:self.params[h]=params

    def scan(self,path,number):
        from pipelines174 import check_cancel
        if number>=4096:raise ValueError('WAD file limit')
        bit=1<<number
        self.areas[path.name[:3].lower()]|=bit
        # Preserve both the material header before a block and the full
        # OrbShdr trailer after it, including across read boundaries.
        with path.open('rb') as stream:
            data=b''
            start=0
            while True:
                check_cancel()
                chunk=stream.read(4<<20)
                data+=chunk
                end=max(0,len(data)-262144-28-384) if chunk else len(data)
                pos=start
                while True:
                    pos=data.find(b'\xff\x03\xeb\xbe',pos)
                    if pos<0 or pos>=end:break
                    a=pos
                    pos+=4
                    if a<128 or a+8>len(data):continue
                    off=8*(1+struct.unpack_from('<I',data,a+4)[0])
                    t=a+off
                    if off>262144 or t+28>len(data) or data[t:t+8]!=b'OrbShdr\x07':continue
                    value=struct.unpack_from('<I',data,t+8)[0]
                    kind,size=value&255,value>>8
                    if kind not in (65,69,81) or not 12<=size<=off or size%4:continue
                    if data[a+size-4:a+size]!=b'\x00\x00\x81\xbf':continue
                    h=struct.unpack_from('<Q',data,t+16)[0]
                    if not h:continue
                    if h in self.loc:
                        self.loc[h]|=bit
                        continue
                    flags,group=struct.unpack_from('<IH',data,a-40)
                    self.add(h,kind,struct.unpack_from('<%dI'%(size//4),data,a),
                             flags,group,data[a-128:a-72].split(b'\0')[0],data[t+28:t+412],bit)
                if not chunk:break
                cut=max(0,end-128)
                start=end-cut
                data=data[cut:]

    def binding(self,h):
        user,buffers,images,samplers=self.params[h][-4:]
        return struct.pack('<3I',buffers+images+samplers,buffers,user)

    def regional(self,known,slots):
        def bits(mask):
            while mask:
                bit=mask&-mask
                yield bit
                mask-=bit
        weights=Counter()
        for h in known:weights.update(bits(self.loc.get(h,0)))
        def rank(h):return -sum(weights[i] for i in bits(self.loc[h])),h
        result={}
        budget=8<<20
        for h in sorted(self.loc.keys()-set(known),key=rank):
            if len(result)>=min(slots,4096-len(known)):break
            kind,size=self.sizes[h]
            if size<=budget:
                result[h]=kind
                budget-=size
        return result


def predict(index,stages,keys,limit=4096,area=None):
    from pipelines174 import stage_id,check_cancel
    loc,cl=index.loc,index.classes
    info=index.info
    used={h for h,r in stages.values()}
    samples=defaultdict(Counter)
    prior=Counter()
    variants=Counter()

    next_perm=Counter()
    for h,row in stages.values():
        if row[56]==1:
            next_perm[h]=max(next_perm[h],struct.unpack_from('<I',row,32)[0]+1)
    verts=defaultdict(list)
    layouts=defaultdict(Counter)
    templates=defaultdict(Counter)
    for h,(kind,a,*_) in info.items():
        if kind==69:verts[a].append(h)
    def descriptor(h):
        _,a,x,y,c,d,i,l,n=info[h]
        return ((a,x,y,c,i),(a,x,y,c),(a,x+y),(a,))
    def family(h,j):
        return (info[h][1],info[j][1],cl[j][0],cl[h][1]^cl[j][1])
    passes=defaultdict(set)
    for deps,r in keys.values():
        if len(r)!=1624:continue
        p,tc,te,v,g,c=struct.unpack_from('<6Q',r,20)
        if not p or not v or tc or te or g or c:continue
        h=stages[p][0]
        j,data=stages[v]
        if h not in info or j not in info:continue
        a=info[h][1]
        passes[a].add(info[j][1])
        prior[family(h,j)]+=1
        variants[family(h,j),cl[h][1]]+=1

        templates[a][r[68:]]+=1
        for tag in descriptor(h):samples[tag][data[40:52]]+=1
        layouts[j,data[40:52]][v]+=1
    def links():
        for idx,(h,(kind,a,*_)) in enumerate(info.items()):
            if not idx%256:check_cancel()
            if kind!=65 or h in used or not passes.get(a):continue
            if area is not None and not loc[h]&area:continue
            for group in sorted(passes[a]):
                for j in verts[group]:
                    match=loc[h]&loc[j]
                    if not match or (area is not None and not match&area):continue
                    f=family(h,j)
                    if prior[f]:yield h,j,f,match
    density=Counter()
    counts=Counter()
    for h,j,f,m in links():
        density[f]+=1
        counts[f,cl[h][1]]+=1
    @lru_cache(maxsize=256)
    def likely(h):
        dist=Counter()
        for tag,w in zip(descriptor(h),(8,4,2,1)):
            sample=samples[tag]
            n=sum(sample.values())
            for b,c in sample.most_common(5):dist[b]+=w*c/(n+2)
        return dist.most_common(4)
    affinity={h:i for i,h in enumerate(index.regional(used,4096))}
    def guesses():
        for h,j,f,m in links():
            weight=prior[f]/(density[f]+8)*(m.bit_count()/loc[h].bit_count())**2
            flag=cl[h][1]
            relative=(variants[f,flag]+weight*8)/(counts[f,flag]+8)
            weight=weight**0.4*relative**0.6
            weight*=1+2/(1+affinity.get(h,100000)/1000)
            state=templates[f[0]].most_common(1)[0][0]
            options=Counter()
            for tag,q in likely(h):
                pick=layouts.get((j,tag))
                if pick:
                    v=pick.most_common(1)[0][0]
                    options[v]+=q
            if h in index.params:
                tag=index.binding(h)
                pick=layouts.get((j,tag))
                if pick:
                    options[pick.most_common(1)[0][0]]+=24
                elif next_perm[j]<65536:
                    options[stage_id(j,next_perm[j])]+=6
            if next_perm[j]<65536:
                options[stage_id(j,next_perm[j])]=0.6
            for v,w in options.most_common(3):
                yield weight*w,h,j,v,state
    return [(h,j,struct.pack('<II6Q',13,0,stage_id(h,0),0,0,v,0,0)+state)
            for _,h,j,v,state in heapq.nlargest(limit,guesses())]


def reserve(index,stages,keys,slots=1024,region=''):
    # Fuse membership and pass evidence. Keep the original byte and slot limits.
    known={h:r[56] for h,r in stages.values()}
    slots=min(slots,4096-len(known))
    if slots<=0:return {}
    base=index.regional(known,4096)
    proposals=predict(index,stages,keys,4096,area=index.areas.get(region.lower()))
    rank=dict.fromkeys(h for h,j,b in proposals)
    weight=Counter()
    for table,w in ((base,1.0),(rank,1.0)):
        for i,h in enumerate(table):weight[h]+=w/(500+i)
    result={}
    remaining=8<<20
    for h in sorted(weight,key=lambda h:(weight[h],h),reverse=True):
        kind,size=index.sizes[h]
        if h in known or not 0<size<=remaining:continue
        result[h]=kind
        remaining-=size
        if len(result)==slots:break
    return result


def prepare(source,stamps,folder,stages,keys,region=''):
    """Cache only selected source IDs. Never load Python from the game directory."""
    import json,hashlib
    from gow175_model import SHA256
    from gow_r73 import atomic
    from pipelines174 import check_cancel
    token=hashlib.sha256(json.dumps([187,stamps,SHA256,region]).encode()).hexdigest()
    path=folder/'selected187'
    known={h for h,r in stages.values()}
    check_cancel()
    if path.is_file() and path.stat().st_size<=65536:
        try:
            tag,rows=json.loads(path.read_text())
            if tag==token and len(rows)<=min(1024,4096-len(known)) and all(
                type(h) is int and 0<h<2**64 and h not in known and type(k) is int
                and k in (65,69,81) for h,k in rows):
                return dict(rows)
        except (TypeError,ValueError):
            pass
    index=Catalog()
    for i,(name,size,mtime) in enumerate(stamps):
        index.scan(source/name,i)
    extra=reserve(index,stages,keys,region=region)
    check_cancel()
    atomic(path,json.dumps([token,list(extra.items())]))
    return extra
