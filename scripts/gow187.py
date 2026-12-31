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

def image_access(words):
    reads=[]
    scan(words,reads=reads)
    return tuple(reads)


def scan(code, vertex=False, opaque=False, reads=None):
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
            slot=regs.get(a,a)
            if reads is not None and slot not in img and len(reads)<65:
                # Resolve the image register to its defining scalar load.
                load,off=regs.get(a,(-1,a))
                addr=code[load]&0x7fff if load>=0 else 0
                reads.append((addr,off,(w>>18)&127,(w>>12)&63))
            img.add(slot)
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

def describe(kind, b, code, group, reads=None):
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
        im, sa, bu, user = scan(code,opaque=group==0x170,reads=reads)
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



class MaterialStream:
    """Read aligned WAD records from the same sliding window as OrbShdr."""
    def __init__(self, index, bit):
        self.index = index
        self.bit = bit
        self.offset = 0
        self.refs = None

    def consume(self, data, end, base):
        if self.offset is None:
            return
        while self.offset < base + end:
            i = self.offset - base
            if i < 0 or i+96 > len(data):
                return
            kind, size = struct.unpack_from('<II', data, i)
            if i == 0 and not base and (kind != 21 or data[80:96] != b'YouLoveFromMaya\0'):
                self.offset = None
                return
            self.offset += 96 + ((size+15) & ~15)
            if kind == 0x140001:
                self.refs = []
            elif kind == 1 and self.refs is not None:
                if len(self.refs) >= 256:
                    self.refs = None
                else:
                    self.refs.append(data[i+8:i+24])
            elif self.refs is not None:
                if kind == 3 and self.refs:
                    self.index.record(tuple(self.refs), self.bit)
                self.refs = None


class Catalog:
    def __init__(self):
        self.signals={}
        self.profiling=False
        self.support=None
        self.loc={}
        self.info={}
        self.classes={}
        self.areas=defaultdict(int)
        self.sizes={}
        self.params={}
        self.roles={}
        self.definitions = {}
        self.materials = {}
        self.ref_count = 0

    def record(self, refs, bit):
        if refs not in self.materials:
            if self.ref_count + len(refs) > 524288:
                return
            self.ref_count += len(refs)
        self.materials[refs] = self.materials.get(refs, 0) | bit

    def define(self, guid, h):
        if guid == bytes(16):
            return
        if guid in self.definitions:
            if self.definitions[guid] != h:
                self.definitions[guid] = None
        elif len(self.definitions) < 183500:
            self.definitions[guid] = h

    def groups(self, area=None):
        # Resolve only after all files, since definitions may follow references.
        for refs, mask in self.materials.items():
            if area is not None and not mask & area:
                continue
            programs = [self.definitions.get(ref) for ref in refs]
            ps = tuple(h for h in programs if h in self.info and self.info[h][0] == 65)
            vs = tuple(h for h in programs if h in self.info and self.info[h][0] == 69)
            if ps and vs:
                yield ps, vs, mask, refs


    def add(self,h,kind,words,flags,group,name,post,bit):
        self.loc[h]=self.loc.get(h,0)|bit
        if h in self.info:return
        if len(self.loc)>183500:raise ValueError('WAD program limit')
        role=self.roles.setdefault(name.split(b'_vs_')[0],len(self.roles)) if kind==69 else 65535
        self.classes[h]=(role,flags)
        self.sizes[h]=(kind,len(words)*4)
        freq=Counter(w>>22 for w in words)
        self.info[h]=(kind,group,*(freq[x] for x in (770,771,778,779)),
                      sum(w>>26==60 for w in words),
                      *(len({w&511 for w in words if w>>22==op}) for op in (771,770)))
        if post[:8]==bytes(8):post=post[8:]
        reads=[] if self.profiling and kind==65 else None
        params=describe(kind,post,words,group,reads)
        if params:self.params[h]=params
        if self.profiling and params and kind==65:
            self.signals[h]=tuple(reads)

    def scan(self,path,number):
        from pipelines174 import check_cancel
        if number>=183500:raise ValueError('WAD file limit')
        bit=1<<number
        self.areas[path.name[:3].lower()]|=bit
        # Preserve both the material header before a block and the full
        # OrbShdr trailer after it, including across read boundaries.
        with path.open('rb') as stream:
            data=b''
            start=0
            base=0
            materials=MaterialStream(self,bit)
            while True:
                check_cancel()
                chunk=stream.read(4<<20)
                data+=chunk
                end=max(0,len(data)-262144-28-384) if chunk else len(data)
                materials.consume(data,end,base)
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
                    if (a>=152 and data[a-152:a-148]==b'\x01\x00\x0b\x00' and
                            data[a-72:a-56]==b'YouLoveFromMaya\0' and
                            struct.unpack_from('<I',data,a-148)[0]>=off+84):
                        self.define(data[a-144:a-128],h)
                    if h in self.loc:
                        self.loc[h]|=bit
                        continue
                    flags,group=struct.unpack_from('<IH',data,a-40)
                    self.add(h,kind,struct.unpack_from('<%dI'%(size//4),data,a),
                             flags,group,data[a-128:a-72].split(b'\0')[0],data[t+28:t+412],bit)
                if not chunk:break
                cut=max(0,end-152)
                start=end-cut
                base+=cut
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
        for h in sorted(self.loc.keys()-set(known),key=rank):
            if len(result)>=slots:break
            kind,size=self.sizes[h]
            if size>0:result[h]=kind
        return result


def predict(index,stages,keys,limit=183500,area=None):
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
    affinity={h:i for i,h in enumerate(index.regional(used,183500))}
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


def iter_material(index, stages, keys, limit, area=None, *, future=1, states=1, shared=False):
    """Rank source hypotheses only. No shader or pipeline cache records are written."""
    from pipelines174 import check_cancel, stage_id
    info, classes = index.info, index.classes
    known = set()
    perms = Counter()
    bound = defaultdict(Counter)
    transitions = defaultdict(Counter)
    layouts = defaultdict(Counter)
    families = Counter()
    modes = Counter()
    tags = defaultdict(Counter)
    pass_states = defaultdict(Counter)
    assigned = defaultdict(set)
    for i,(seed,row) in stages.items():
        known.add(seed)
        if row[56]==1:
            perms[seed]=max(perms[seed],struct.unpack_from('<I',row,32)[0]+1)
            bound[seed,row[40:52]][i]=0
    for _,r in keys.values():
        if len(r)!=1624:
            continue
        p,tc,te,v,g,c=struct.unpack_from('<6Q',r,20)
        if not p or not v or tc or te or g or c:
            continue
        h,j=stages[p][0],stages[v][0]
        if h not in info or j not in info:
            continue
        a,b=info[h][1],info[j][1]
        flag=classes[h][1]
        family=(a,b,classes[j][0])
        state=r[68:]
        tag=stages[v][1][40:52]
        assigned[p,v].add(state)
        transitions[a][b]+=1
        families[family]+=1
        modes[family,flag^classes[j][1]]+=1
        bound[j,tag][v]+=1
        layouts[j,tag,flag][v]+=1
        tags[h][tag]+=1
        for group in ((a,), (a,flag), (a,j), (a,j,flag)):
            pass_states[group][state]+=1
    frequent=Counter()
    total=Counter()
    for h,(kind,*_) in info.items():
        if shared and kind==65:
            mask=index.loc.get(h,0)
            while mask:
                bit=mask&-mask
                total[bit]+=1
                if h in known:frequent[bit]+=1
                mask-=bit
    nearby=set()
    edges={}
    for n,(ps,vs,mask,refs) in enumerate(index.groups(area)):
        if n%256==0:
            check_cancel()
        seen=any(h in known for h in ps)
        for h in set(ps):
            if seen:
                nearby.add(h)
            a=info[h][1]
            if a not in transitions or h not in index.params:
                continue
            for j in set(vs):
                b=info[j][1]
                if b in transitions[a] or b==a+6:
                    edges[h,j]=edges.get((h,j),0)|mask
                    if len(edges)>183500:
                        raise ValueError('material edge limit')
    # A material can use a shared shader from a different group. Restrict
    # fallback edges to pass, role and flag relations observed in confirmed keys.
    if shared:
        vertices=defaultdict(list)
        for seed,(kind,group,*_) in info.items():
            if kind==69:
                vertices[group].append(seed)
        for n,(h,(kind,a,*_)) in enumerate(info.items()):
            if n%256==0:
                check_cancel()
            if kind!=65 or h not in index.params or a not in transitions:
                continue
            mask=index.loc[h] if area is None else index.loc[h]&area
            if not mask:
                continue
            for b in transitions[a]:
                for j in vertices[b]:
                    match=index.loc[j]&mask
                    if not match or (h,j) in edges:
                        continue
                    if modes[((a,b,classes[j][0]),classes[h][1]^classes[j][1])]:
                        edges[h,j]=-match
                        if len(edges)>=183500:
                            break
                if len(edges)>=183500:
                    break
            if len(edges)>=183500:
                break
    density=Counter()
    def family(h,j):
        return info[h][1],info[j][1],classes[j][0]
    for h,j in edges:
        f=family(h,j)
        density[f]+=1
        density[f,classes[h][1]^classes[j][1]]+=1

    # One queue per source pair and state. Expand the Cartesian product of ranked
    # states and VS permutations only when that pair reaches the front.
    pools={}
    pending=[]
    for n,((h,j),mask) in enumerate(edges.items()):
        if n%128==0:
            check_cancel()
        f=family(h,j)
        a,b,_=f
        flag=classes[h][1]
        mode=(f,flag^classes[j][1])
        base=(families[f]+1)/(density[f]+8)
        freq=(modes[mode]+4*base)/(density[mode]+4)
        weight=(base*freq)**0.5 * abs(mask).bit_count()**0.55
        if mask<0:
            weight*=0.055
        if h in nearby and h not in known:
            weight*=2
        if h in known:
            weight*=0.16 if shared else 0.28
        if shared:
            # Density of confirmed fragments in each file estimates locality.
            x=abs(mask)
            best=0
            while x:
                bit=x&-x
                best=max(best,(frequent[bit]+1)/(total[bit]+16))
                x-=bit
            weight*=max(.01,best)**1.2
        tag=tags[h].most_common(1)[0][0] if tags.get(h) else index.binding(h)
        grouping=(a,j,flag,tag)
        if grouping not in pools:
            choices=bound.get((j,tag),{})
            local=layouts.get((j,tag,flag),{})
            denom=sum(choices.values())+sum(local.values())+1
            existing=sorted((((count+local.get(v,0)+0.4)/denom,v)
                             for v,count in choices.items()),reverse=True)
            votes=Counter()
            for group,w in (((a,),4),((a,flag),3),((a,j),3),((a,j,flag),5)):
                counts=pass_states.get(group)
                if counts:
                    count=sum(counts.values())
                    for state,m in counts.most_common(states):
                        votes[state]+=w*m/(count+3)
            prior=0.16 if choices else 0.65
            if shared and choices:
                # Established bindings with many repeated uses need fewer future slots.
                prior*=min(2.0,len(choices)**0.5)/(sum(choices.values())**0.25+0.01)
            pools[grouping]=(existing,votes.most_common(states),prior)
        existing,templates,prior=pools[grouping]
        # A single row per template, not per future permutation.
        ps=stages.get(stage_id(h,0)) if shared else None
        for rank,(state,q) in enumerate(templates):
            # RuntimeInfo carries the eight color buffers of a known PS.
            if ps and ps[1][256:320]!=state[136:200]:
                continue
            scale=q*weight
            breadth=0
            if shared and limit>262144:
                # Reserve a minimum exploration depth. Sparse states cover the
                # first slots, while common states get proportionally more.
                if rank==0:
                    breadth=min(48,max(20,5+perms[j]+int(perms[j]**0.5)))
                    if mask<0:
                        breadth=min(breadth,16 if h in known else 48)
                        if perms[j]<8:
                            breadth=6
                elif mask>0:
                    breadth=16 if rank<3 and 8<=perms[j]<32 else 6
                else:
                    breadth=1
            if existing:
                pending.append((-max(scale*existing[0][0],0.001 if shared and limit>262144 else 0),h,j,0,state,scale,grouping,breadth))
            if future and perms[j]<65536:
                pending.append((-max(scale*prior,0.001 if breadth and limit>262144 else 0),h,j,-1,state,scale,grouping,breadth))
    heapq.heapify(pending)
    count=0
    coverage=False
    while pending and count<limit:
        if shared and not coverage and count>=262144:
            coverage=True
            for i,(prio,h,j,step,state,scale,grouping,width) in enumerate(pending):
                if i%4096==0:
                    check_cancel()
                if step>=0 or -step<=width:
                    pending[i]=(prio-1./max(1,-step),h,j,step,state,scale,grouping,width)
            heapq.heapify(pending)
        if count%512==0:
            check_cancel()
        _,h,j,step,state,scale,grouping,breadth=pending[0]
        existing,_,prior=pools[grouping]
        if step<0:
            v=stage_id(j,perms[j]-step-1)
            score=None
            if -step<future and perms[j]-step<65536:
                score=prior/(1-step)
                if shared:
                    # A heavily reused vertex program can acquire many bindings.
                    # Prefer early slots for sparse programs without pruning later ones.
                    width=2+perms[j]
                    score*=width/(width-step)
            step-=1
        else:
            v=existing[step][1]
            step+=1
            score=existing[step][0] if step<len(existing) else None
        if score is None:
            heapq.heappop(pending)
        else:
            priority=scale*score
            if shared and limit>262144 and (step>=0 or -step<=breadth):
                priority=priority+1./max(1,-step) if coverage else max(priority,0.001)
            heapq.heapreplace(pending,(-priority,h,j,step,state,scale,grouping,breadth))
        p=stage_id(h,0)
        if state not in assigned.get((p,v),()):
            count+=1
            yield h,j,p,v,state


def material_predictions(index,stages,keys,limit=183500,area=None,*,future=1,states=1):
    return [(h,j,struct.pack('<II6Q',13,0,p,0,0,v,0,0)+state)
            for h,j,p,v,state in iter_material(index,stages,keys,limit,area,
                                              future=future,states=states)]


def vertex_only(index,stages,keys,area=None):
    """Stream passes with no fragment stage and a confirmed empty binding."""
    from pipelines174 import check_cancel,stage_id
    states=defaultdict(Counter)
    assigned=set()
    next_slot=Counter()
    for seed,row in stages.values():
        if row[56]==1:
            next_slot[seed]=max(next_slot[seed],struct.unpack_from('<I',row,32)[0]+1)
    for _,row in keys.values():
        if len(row)!=1624:
            continue
        p,tc,te,v,g,c=struct.unpack_from('<6Q',row,20)
        if p or tc or te or g or c or v not in stages:
            continue
        seed,r=stages[v]
        if seed in index.info and r[56]==1 and r[40:52]==bytes(12):
            states[index.info[seed][1]][row[68:]]+=1
            assigned.add((v,row[68:]))
    if not states:
        return
    groups={k:v.most_common(3) for k,v in states.items()}
    for offset in range(4):
        check_cancel()
        for j,(kind,group,*_) in index.info.items():
            if kind!=69 or group not in groups or j not in index.params:
                continue
            if area is not None and not (area & index.loc[j]):
                continue
            slot=next_slot[j]+offset
            if slot>=65536:
                continue
            v=stage_id(j,slot)
            for state,_ in groups[group]:
                if (v,state) not in assigned:
                    yield 0,j,0,v,state


def secondary(index,stages,keys,area=None):
    """Explore alternate bindings and shared programs outside the primary graph."""
    from pipelines174 import check_cancel,stage_id
    info=index.info
    flags=index.classes
    next_slot=Counter()
    bindings=defaultdict(lambda:defaultdict(list))
    for v,(j,r) in stages.items():
        if r[56]==1:
            next_slot[j]=max(next_slot[j],struct.unpack_from('<I',r,32)[0]+1)
            bindings[j][r[40:52]].append(v)
    passes=defaultdict(Counter)
    observed=defaultdict(set)
    modes=set()
    deltas=defaultdict(Counter)
    actual={}
    global_classes=set()
    assigned=set()
    for _,r in keys.values():
        if len(r)!=1624:
            continue
        p,tc,te,v,g,c=struct.unpack_from('<6Q',r,20)
        if not p or not v or tc or te or g or c:
            continue
        h,j=stages[p][0],stages[v][0]
        if h not in info or j not in info:
            continue
        x,y=info[h][1],info[j][1]
        assigned.add((p,v,r[68:]))
        passes[x][r[68:]]+=1
        observed[x].add(y)
        modes.add((x,y,flags[j][0],flags[h][1]^flags[j][1]))
        if not index.loc[h]&index.loc[j]:
            global_classes.add((x,y,flags[j][0]))
        if h in index.params:
            tag=stages[v][1][40:52]
            actual[h]=tag
            if tag!=index.binding(h):
                delta=tuple(i-j for i,j in zip(struct.unpack('<III',tag),
                                                struct.unpack('<III',index.binding(h))))
                deltas[x][delta]+=1
    direct=defaultdict(set)
    for n,(ps,vs,mask,refs) in enumerate(index.groups(area)):
        if n%256==0:
            check_cancel()
        for h in ps:
            direct[h].update(vs)
    verts=defaultdict(list)
    for j,(kind,y,*_) in info.items():
        if kind==69:
            verts[y].append(j)
    relations={(x,y,d) for x,y,_,d in modes}
    templates={x:c.most_common() for x,c in passes.items()}
    corrections={x:c.most_common(8) for x,c in deltas.items()}
    for i,(h,(kind,x,*_)) in enumerate(info.items()):
        if i%32==0:
            check_cancel()
        if kind!=65 or x not in passes or h not in index.params:
            continue
        mask=index.loc[h]
        if area is not None:
            mask &= area
        if not mask:
            continue
        p=stage_id(h,0)
        tag=actual.get(h) or index.binding(h)
        alt=[]
        if h not in actual:
            orig=struct.unpack('<III',tag)
            for shift,_ in corrections.get(x,()):
                b=tuple(u+v for u,v in zip(orig,shift))
                if min(b)>=0 and max(b)<=128:
                    alt.append(struct.pack('<III',*b))
        state=templates[x][0][0]
        if p in stages and stages[p][1][256:320]!=state[136:200]:
            continue
        for y in sorted(observed[x]):
            for j in verts[y]:
                diff=flags[h][1]^flags[j][1]
                exact=(x,y,flags[j][0],diff) in modes
                local=bool(index.loc[j]&mask)
                if j in direct.get(h,()) or (local and exact):
                    for candidate in alt:
                        for v in bindings[j].get(candidate,()):
                            yield h,j,p,v,state
                    continue
                # Shared libraries may define the VS in a different WAD.
                if area is not None and not index.loc[j]&area:
                    continue
                library=(x,y,flags[j][0]) in global_classes
                if not library and not (local and ((x,y,diff) in relations or
                                                (x+6==y and diff&0xffffe2af==0))):
                    continue
                for v in bindings[j].get(tag,()):
                    if (p,v,state) not in assigned:
                        yield h,j,p,v,state
                width=16 if library else 1
                for slot in range(next_slot[j],min(65536,next_slot[j]+width)):
                    yield h,j,p,stage_id(j,slot),state


def offline_stream(index, stages, keys, budget=183500, area=None):
    """Stream compact source tuples. No guessed recipe reaches Vulkan."""
    if budget<=0:
        return
    front=set()
    # Only the ranking prefix is frozen for comparability. The same output
    # continues below until the full offline budget or source exhaustion.
    for row in iter_material(index,stages,keys,min(5120,budget),area):
        front.add(row)
        yield row
    if len(front)>=budget:
        return
    sent=len(front)
    # Interleave a bounded minority of vertex-only passes after the fixed prefix.
    depth=vertex_only(index,stages,keys,area)
    fallback=secondary(index,stages,keys,area) if budget>262144 else None
    for row in iter_material(index,stages,keys,budget,area,future=64,states=8,shared=True):
        if fallback is not None and sent>=262144 and sent%4==0:
            other=next(fallback,None)
            if other is None:
                fallback=None
            else:
                yield other
                sent+=1
                if sent>=budget:
                    return
        if depth is not None and (sent-len(front))%64==0:
            extra=next(depth,None)
            if extra is None:
                depth=None
            else:
                yield extra
                sent+=1
                if sent>=budget:
                    return
        if row in front:
            continue
        yield row
        sent+=1
        if sent>=budget:
            return
    if depth is not None:
        for extra in depth:
            yield extra
            sent+=1
            if sent>=budget:
                return


def material_sources(index, stages, keys, known, area, budget=183500, plan=None):
    # Fold the offline proposal stream into source priorities. Keep the
    # strongest evidence per vertex/fragment and discount repeated variants.
    ranks={}
    mass=Counter()
    count=0
    for count,(h,j,p,v,state) in enumerate(offline_stream(index,stages,keys,budget,area),1):
        if plan is not None:plan.add(p,v,state,h)
        confidence=index.support(h,j,p,v,state) if index.support else 0
        for seed in (j,h):
            if seed and seed not in known:
                ranks.setdefault(seed,count)
                mass[seed]+=(1+confidence)/(1024+count)
    return sorted(ranks,key=lambda seed:(-(1/(512+ranks[seed])+mass[seed]*0.125),seed)),count


def reserve(index,stages,keys,slots=183500,region='',budget=183500,plan=None):
    # Share one proposal budget. Regional fallback consumes no extra keys.
    known={h:r[56] for h,r in stages.values()}
    slots=slots
    if slots<=0:return {}
    base=index.regional(known,slots)
    linked,attempts=material_sources(index,stages,keys,known,index.areas.get(region.lower()),budget,plan)
    # Include missing vertices as well as fragments. Keep the previous regional
    # fallback for incomplete files and effects outside MAT groups.
    if attempts:
        import sys
        print('GOW193 offline hypotheses',attempts,'source candidates',len(linked),file=sys.stderr)
    weight=Counter()
    for table,w in ((base,1.0),(linked,2.0)):
        for i,h in enumerate(table):weight[h]+=w/(500+i)
    result={}
    for h in sorted(weight,key=lambda h:(weight[h],h),reverse=True):
        kind,size=index.sizes[h]
        if h in known or size<=0:continue
        result[h]=kind
        if len(result)==slots:break
    return result


def scan_workers(stamps):
    import os
    if (os.getenv('GOW3_PRECOMPILE_ONLY')!='1' or not hasattr(os,'fork')
            or len(stamps)<8 or sum(x[1] for x in stamps)<128<<20):
        return 1
    try:
        available=len(os.sched_getaffinity(0))
    except (AttributeError,OSError):
        available=os.cpu_count() or 1
    # Follow the physical RAM profiles exported by run-bionic.sh.
    profile=os.getenv('GOW138_RAM_PROFILE','stock')
    memory_cap={'8':2,'12':4,'16':8}.get(profile,8)
    cap=min(memory_cap,max(1,available))
    try:
        return min(cap,max(1,int(os.getenv('GOW193_SCAN_WORKERS',str(cap)))))
    except ValueError:
        return 1


def merge_scan(index,part):
    """Merge contiguous ranges in input order, preserving first definitions."""
    info,loc,params,signals,sizes,classes,roles,areas,defs,materials=part
    names={v:k for k,v in roles.items()}
    for h,item in info.items():
        index.loc[h]=index.loc.get(h,0)|loc[h]
        if h in index.info:
            continue
        if len(index.loc)>183500:
            raise ValueError('WAD program limit')
        role,flag=classes[h]
        if item[0]==69:
            role=index.roles.setdefault(names[role],len(index.roles))
        index.classes[h]=(role,flag)
        index.info[h]=item
        index.sizes[h]=sizes[h]
        if h in params:
            index.params[h]=params[h]
        if h in signals:
            index.signals[h]=signals[h]
    for key,mask in areas.items():
        index.areas[key]|=mask
    for guid,h in defs.items():
        index.define(guid,h)
    for refs,mask in materials.items():
        index.record(refs,mask)


def scan_catalog(source,stamps,profiling=False):
    import os,sys,time,marshal
    from pipelines174 import check_cancel
    if len(stamps)>183500:
        raise ValueError("WAD file limit")
    count=scan_workers(stamps)
    started=time.monotonic()
    def read(lo,hi):
        index=Catalog()
        index.profiling=profiling
        for i in range(lo,hi):
            check_cancel()
            index.scan(source/stamps[i][0],i)
        return index
    if count==1:
        return read(0,len(stamps))
    # No process pool or named semaphore requirement in the Android runtime.
    # Only this single-threaded offline helper forks, before any Vulkan work.
    ranges=[]
    total=sum(r[1] for r in stamps)
    start=done=0
    for i,(_,size,_) in enumerate(stamps):
        done+=size
        if len(ranges)+1<count and done*count>=total*(len(ranges)+1):
            ranges.append((start,i+1))
            start=i+1
    if start<len(stamps):
        ranges.append((start,len(stamps)))
    children={}
    try:
        try:
            for lo,hi in ranges[1:]:
                check_cancel()
                rd,wr=os.pipe()
                try:
                    pid=os.fork()
                except BaseException:
                    os.close(rd)
                    os.close(wr)
                    raise
                if not pid:
                    status=1
                    try:
                        os.close(rd)
                        for fd in children.values():
                            os.close(fd)
                        idx=read(lo,hi)
                        # Marshal only this helper's own objects over an anonymous pipe.
                        with os.fdopen(wr,'wb') as out:
                            marshal.dump((idx.info,idx.loc,idx.params,idx.signals,idx.sizes,
                                          idx.classes,idx.roles,dict(idx.areas),idx.definitions,
                                          idx.materials),out)
                        status=0
                    finally:
                        os._exit(status)
                os.close(wr)
                children[pid]=rd
            index=read(*ranges[0])
            for pid,fd in list(children.items()):
                check_cancel()
                with os.fdopen(fd,'rb',closefd=False) as inp:
                    part=marshal.load(inp)
                _,status=os.waitpid(pid,0)
                os.close(children.pop(pid))
                if status:
                    raise OSError('offline worker failed')
                merge_scan(index,part)
                del part
            check_cancel()
            print('GOW193 scan workers',len(ranges),'seconds',round(time.monotonic()-started,3),
                  file=sys.stderr)
            return index
        finally:
            for pid,fd in children.items():
                os.close(fd)
                try:
                    os.kill(pid,9)
                except ProcessLookupError:
                    pass
                os.waitpid(pid,0)
    except (OSError,EOFError,ValueError,RuntimeError,MemoryError) as err:
        check_cancel()
        print('GOW193 serial fallback',type(err).__name__,file=sys.stderr)
        return read(0,len(stamps))


class Predictions201:
    """Intern the fixed part of a v13 graphics key. No shader bytes or pointers."""
    def __init__(self):
        self.states={}
        self.entries=bytearray()

        self.seeds={}

    def add(self,p,v,state,seed=0):
        if seed and p:self.seeds[p]=seed
        if len(state)!=1556 or not v or len(self.entries)>=183500*20:
            raise ValueError('v13 WAD prediction')
        fixed=state[:304]
        i=self.states.setdefault(fixed,len(self.states))
        self.entries.extend(struct.pack('<QQI',p,v,i))

    def fragments(self,index,stages):
        # Runtime inputs come from the OrbShdr trailer. Use only sanitized
        # descriptor words from the bundled model, never raw guest addresses.
        from pipelines174 import stage_id,check_cancel
        from gow190 import Profiles
        profiles=Profiles(index,stages,[])
        donors=defaultdict(list)
        for ident,(h,r) in stages.items():
            if h not in index.params or r[56]!=0 or r[40:52]!=bytes(12):continue
            donors[tuple(index.params[h][-4:])].append((h,r))
        for n,(ident,h) in enumerate(self.seeds.items()):
            if n%128==0:check_cancel()
            if ident in stages or ident!=stage_id(h,0) or h not in index.params:continue
            f=index.params[h]
            counts=tuple(f[-4:])
            if not donors.get(counts) or index.info[h][0]!=65:continue
            if counts[1]>40 or counts[2]>64 or counts[3]>16:continue
            group=index.info[h][1]
            reads=index.signals.get(h,())
            def rank(item):
                src,row=item
                sig=index.signals.get(src,())
                return (sig==reads,tuple(x[:2] for x in sig)==tuple(x[:2] for x in reads),
                        index.info[src][1]==group,index.params[src][3]==f[3],
                        index.classes[src][1]==index.classes[h][1],
                        -abs(index.sizes[src][1]-index.sizes[h][1]),-src)
            donor,r=max(donors[counts],key=rank)
            bodies=next((profiles.bodies[tag] for tag in profiles.runtime_tags(h)
                         if profiles.bodies.get(tag)),None)
            if not bodies:continue
            body=restore(f,bodies.most_common(1)[0][0])
            if len(body)!=280 or body[:8]!=bytes(8):continue
            flat=r[332:]
            if not 16<=len(flat)//4<=65536 or len(flat)%4:continue
            yield (struct.pack('<QQQ6I',ident,h,struct.unpack_from('<Q',r)[0],index.sizes[h][1],
                               *counts,len(flat)//4)+body+flat)

    def encode(self,index=None,stages=None):
        records=list(self.fragments(index,stages)) if index is not None else []
        extra=(struct.pack('<I',len(records))+b''.join(records)) if records else b''
        magic=b'GOW202V1' if records else b'GOW201V1'
        return (struct.pack('<8sII',magic,len(self.states),len(self.entries)//20)
                +b''.join(self.states)+extra+self.entries)


def prepare(source,stamps,folder,stages,keys,region='',reference=None):
    """Cache only selected source IDs. Never load Python from the game directory."""
    import json,hashlib,sys,time
    started=time.monotonic()
    from gow175_model import SHA256
    from gow_r73 import atomic
    from pipelines174 import check_cancel,plan_size202
    from gow190 import reference_rows,support
    budget=183500
    resources=list(reference_rows(reference,stages))
    ident=hashlib.sha256()
    for i,c,t in resources:
        ident.update(struct.pack('<Q3B',i,*c))
        ident.update(t)
    token=hashlib.sha256(json.dumps([202,2,budget,stamps,SHA256,region,ident.hexdigest()]).encode()).hexdigest()
    path=folder/'selected187'
    predicted=folder/'predictions201'
    known={h for h,r in stages.values()}
    check_cancel()
    if path.is_file() and path.stat().st_size<=183500*40:
        try:
            tag,rows,_,sha=json.loads(path.read_text())
            if (tag==token and len(rows)<=budget and predicted.is_file() and
                not predicted.is_symlink() and predicted.stat().st_size<=plan_size202(stages,budget) and
                hashlib.sha256(predicted.read_bytes()).hexdigest()==sha and all(
                type(h) is int and 0<h<2**64 and h not in known and type(k) is int
                and k in (65,69,81) for h,k in rows)):
                print('GOW194 selection cached=1 proposals_run=0 reserved=%d ms=%d' %
                      (len(rows),round(1000*(time.monotonic()-started))),file=sys.stderr)
                return dict(rows)
        except (TypeError,ValueError):
            pass
    index=scan_catalog(source,stamps,True)
    if resources:
        index.support=support(index,stages,resources)
    plan=Predictions201()
    extra=reserve(index,stages,keys,region=region,budget=budget,plan=plan)
    check_cancel()
    from pipelines174 import expand181,material_mask193
    paths=expand181(stages,keys)
    mask=material_mask193(index,stages,keys,paths)
    import os
    payload=plan.encode(index,stages)
    tmp=predicted.with_suffix('.tmp')
    with tmp.open('wb') as out:
        out.write(payload)
        out.flush()
        os.fsync(out.fileno())
    tmp.replace(predicted)
    atomic(path,json.dumps([token,list(extra.items()),mask,hashlib.sha256(payload).hexdigest()]))
    print('GOW194 selection cached=0 reserved=%d ms=%d' %
          (len(extra),round(1000*(time.monotonic()-started))),file=sys.stderr)
    return extra
