"""Offline ABI-v12 hypothesis ranking. No Vulkan calls or cache publication."""
import struct
from collections import Counter,defaultdict
from functools import lru_cache
from gow187 import restore,extract


def fragment_state(body, fixed):
    # v13 key after the six stage ids. Mirrors the copy in vk_pipeline_cache.
    if len(body)!=280 or len(fixed)!=1556:
        raise ValueError('fragment ABI')
    return body[:204]+fixed[136:200]+body[268:]


def fields(counts, tail):
    b,i,n=counts
    if not (0<=b<=40 and 0<=i<=64 and 0<=n<=16 and
            len(tail)==184+16*b+24*i+n and tail[:8]==struct.pack('<Q',128) and
            tail[136:160]==struct.pack('<QQQ',0,0,b) and
            tail[160+16*b:168+16*b]==struct.pack('<Q',i) and
            tail[168+16*b+24*i:184+16*b+24*i]==struct.pack('<QQ',0,n)):
        raise ValueError('unsupported descriptor ABI')
    return (tail[8:136],tail[160:160+16*b],tail[168+16*b:168+16*b+24*i],
            tail[184+16*b+24*i:])


def compose(counts,mask,buffers,images,samplers):
    b,i,n=counts
    return (struct.pack('<Q',128)+mask+struct.pack('<QQQ',0,0,b)+buffers+
            struct.pack('<Q',i)+images+struct.pack('<QQ',0,n)+samplers)


class Profiles:
    """Build from a fixed source set. The caller supplies only confirmed stages."""
    def __init__(self,index,stages,resources):
        self.index=index
        self.bodies=defaultdict(Counter)
        self.tails=defaultdict(Counter)
        self.components=defaultdict(Counter)
        self.signals=getattr(index,'signals',{})
        self.image_types=defaultdict(Counter)
        self.formats=Counter()
        self.links=defaultdict(Counter)
        self.vertex_slots=defaultdict(Counter)
        self.unbound_images=Counter()
        self.existing=defaultdict(set)
        for ident,(h,r) in stages.items():
            if h not in index.params:
                continue
            for tag in self.runtime_tags(h):
                self.bodies[tag][r[52:332]]+=1
        for ident,counts,tail in resources:
            if ident not in stages:
                continue
            h,r=stages[ident]
            if h not in index.params:
                continue
            counts=tuple(counts)
            try:
                mask,buf,images,sam=fields(counts,tail)
            except (ValueError,struct.error):
                continue
            kind,group=index.info[h][:2]
            if kind==69:
                for slot in range(max(0,counts[0]-2)):
                    self.formats[buf[16*slot:16*slot+16]]+=1
                    prev=buf[max(0,16*slot-16):16*slot]
                    for key in ((counts[0],slot,prev),(None,slot,prev),(counts[0],slot,None)):
                        self.links[key][buf[16*slot:16*slot+16]]+=1
                    self.vertex_slots[group,counts[0],slot][buf[16*slot:16*slot+16]]+=1
            elif kind==65:
                for j in range(counts[1]):
                    if mask[127-counts[0]-j]==48:
                        self.unbound_images[counts[1]-j,images[j*24:j*24+24]]+=1
            seq=self.signals.get(h,())
            if len(seq)==counts[1]:
                for j,op in enumerate(seq):
                    for tag in self.image_tags(h,op):
                        self.image_types[tag][images[j*24:j*24+24]]+=1
            self.existing[h,r[40:52]].add(r[52:332]+tail)
            for tag in self.tags(h):
                self.tails[tag,counts][tail]+=1
                for key,part in (((0,counts[:2]),mask),((1,counts[0]),buf),
                                 ((2,counts[1]),images),((3,counts[2]),sam)):
                    self.components[tag,key][part]+=1
                for off in range(counts[1]):
                    self.components[tag,(4,off)][images[off*24:off*24+24]]+=1
        self.options=lru_cache(maxsize=4096)(self._options)

    def tags(self,h):
        kind,group=self.index.info[h][:2]
        flag=self.index.classes[h][1]
        return ((h,), (kind,group,flag&0x1f50), (kind,group), (kind,None))

    def runtime_tags(self,h):
        kind,group=self.index.info[h][:2]
        if kind==65:
            export=self.index.params[h][3]
            yield kind,group,export,self.index.classes[h][1]&0x1000
            yield kind,group,export
        yield kind,group
        yield (kind,)

    def components_for(self,h,counts):
        b,i,n=counts
        if not (0<=b<=40 and 0<=i<=64 and 0<=n<=16):
            return
        def pick(key):
            for tag in self.tags(h):
                c=self.components.get((tag,key))
                if c:
                    return c.most_common(1)[0][0]
        buf=pick((1,b))
        mask=pick((0,(b,i)))
        sam=pick((3,n))
        if buf is None or sam is None:
            return
        if mask is None:
            reserved=min(b,1 if self.index.info[h][0]==65 else 2)
            mask=(b'1'*i+b'0'*reserved+b'1'*(b-reserved)).rjust(128,b'0')
        images=pick((2,i))
        if images is not None:
            yield compose(counts,mask,buf,images,sam)
        slots=[pick((4,off)) for off in range(i)]
        if None not in slots:
            yield compose(counts,mask,buf,b''.join(slots),sam)

    def image_tags(self,h,op):
        kind,group=self.index.info[h][:2]
        yield group,op
        yield kind,op
        yield kind,op[2:]

    def image_profiles(self,h,counts):
        b,i,n=counts
        sig=self.signals.get(h,())
        if not i or len(sig)!=i or any(x>y for x,y in zip(counts,(40,64,16))):
            return
        def best(key):
            for tag in self.tags(h):
                values=self.components.get((tag,key))
                if values:
                    return values.most_common(1)[0][0]
        buf=best((1,b))
        sam=best((3,n))
        if buf is None or sam is None:
            return
        mask=best((0,(b,i)))
        if mask is None:
            reserved=min(b,1)
            mask=(b'1'*i+b'0'*reserved+b'1'*(b-reserved)).rjust(128,b'0')
        per_slot=[]
        for op in sig:
            for tag in self.image_tags(h,op):
                dist=self.image_types.get(tag)
                if dist:
                    per_slot.append(dist.most_common(2))
                    break
            else:
                return
        values=[v[0][0] for v in per_slot]
        yield compose(counts,mask,buf,b''.join(values),sam)
        # Only vary one uncertain slot at a time.
        alternatives=sorted((-(v[1][1]/v[0][1]),slot,v[1][0])
                            for slot,v in enumerate(per_slot) if len(v)>1)
        for _,slot,other in alternatives[:6]:
            yield compose(counts,mask,buf,b''.join(values[:slot]+[other]+values[slot+1:]),sam)

    def joint_layouts(self,h,counts,base):
        # Some vertex formats or paired texture views vary together. Only
        # combine descriptors observed at the same slot, retaining the mask.
        kind,group=self.index.info[h][:2]
        b,i,_=counts
        histograms=[]
        if kind==69:
            for slot in range(max(0,b-2)):
                histograms.append(self.vertex_slots.get((group,b,slot)))
        elif kind==65:
            seq=self.signals.get(h,())
            if len(seq)!=i:
                return
            for op in seq:
                histograms.append(next((self.image_types[tag] for tag in self.image_tags(h,op)
                                        if tag in self.image_types),None))
        else:
            return
        size=16 if kind==69 else 24
        votes=Counter()
        for rank,tail in enumerate(base[:3],1):
            mask,buf,img,sam=fields(counts,tail)
            data=buf if kind==69 else img
            choices=[]
            for slot,hist in enumerate(histograms):
                bit=127-slot-(0 if kind==69 else b)
                if not hist or mask[bit]!=49:
                    continue
                off=slot*size
                for item,n in hist.most_common(3):
                    if item!=data[off:off+size]:
                        choices.append((n/sum(hist.values()),off,item))
            choices.sort(reverse=True)
            for x,(u,left,first) in enumerate(choices[:8]):
                for v,right,second in choices[x+1:8]:
                    if left==right:
                        continue
                    alt=bytearray(data)
                    alt[left:left+size]=first
                    alt[right:right+size]=second
                    parts=(bytes(alt),img) if kind==69 else (buf,bytes(alt))
                    votes[compose(counts,mask,*parts,sam)]+=u*v/rank
        for tail,_ in votes.most_common(16):
            yield tail

    def _options(self,h):
        f=self.index.params[h]
        counts=tuple(f[-3:])
        bodies={}
        tails={}
        for tag in self.runtime_tags(h):
            for body,_ in self.bodies.get(tag,Counter()).most_common(16):
                bodies[restore(f,body)]=None
        for tag in self.tags(h):
            for tail,_ in self.tails.get((tag,counts),Counter()).most_common(32):
                tails[tail]=None
        for tail in self.components_for(h,counts):
            tails[tail]=None
        ranked=list(self.image_profiles(h,counts))
        if ranked:
            first=list(tails)
            tails=dict.fromkeys(ranked[:1]+first[:2]+ranked[1:]+first[2:])
        # Keep the strongest measured layouts ahead of inferred alternatives.
        base=list(tails)
        if base:
            kind,group=self.index.info[h][:2]
            b,i,_=counts
            choices=Counter()
            for order,t in enumerate(base[:4],1):
                mask,buf,img,sam=fields(counts,t)
                if kind==69:
                    for slot in range(max(0,b-2)):
                        hist=self.vertex_slots.get((group,b,slot))
                        if not hist:
                            continue
                        off=slot*16
                        for item,n in hist.most_common(4):
                            if item==buf[off:off+16]:
                                continue
                            alt=compose(counts,mask,buf[:off]+item+buf[off+16:],img,sam)
                            choices[alt]+=n/(sum(hist.values())*order)
                elif kind==65:
                    for (rev,item),n in self.unbound_images.most_common(8):
                        if rev>i:
                            continue
                        off=(i-rev)*24
                        if item[:4]!=img[off:off+4]:
                            continue
                        bit=127-b-i+rev
                        alt=compose(counts,mask[:bit]+b'0'+mask[bit+1:],buf,
                                    img[:off]+item+img[off+24:],sam)
                        choices[alt]+=n/order
            tails=dict.fromkeys(base[:8]+[v for v,_ in choices.most_common(8)]+base[8:])
        if base:
            items=list(tails)
            tails=dict.fromkeys(items[:16]+list(self.joint_layouts(h,counts,base))+items[16:])
        return tuple(bodies),tuple(tails)

    def extrapolate(self,h,counts,tails):
        """Cross confirmed adjacent vertex formats and independent PS views."""
        b,i,n=counts
        kind=self.index.info[h][0]
        if not tails:
            return
        if kind==69:
            # Keep both reserved buffers and all non-vertex descriptors.
            # Reuse a confirmed format across streams of the same descriptor
            # class. Rank sparse edits before full layout reconstruction.
            for tail in tails[:3]:
                mask,buf,img,sam=fields(counts,tail)
                for item,_ in self.formats.most_common(24):
                    for pos in range(max(0,b-2)):
                        off=pos*16
                        original=buf[off:off+16]
                        if (mask[127-pos]!=49 or item==original or
                                item[1]&64!=original[1]&64):
                            continue
                        yield compose(counts,mask,buf[:off]+item+buf[off+16:],img,sam)
            beam=[(1.,b'')]
            for pos in range(max(0,b-2)):
                expanded=[]
                for score,prefix in beam:
                    prev=prefix[-16:]
                    local=self.links.get((b,pos,prev))
                    broader=self.links.get((None,pos,prev))
                    generic=self.links.get((b,pos,None))
                    weights=Counter()
                    for hist,w in ((local,5),(broader,2),(generic,1)):
                        if hist:
                            total=sum(hist.values())
                            for item,freq in hist.most_common(8):
                                weights[item]+=w*freq/total
                    total=sum(weights.values())
                    for item,m in weights.items():
                        expanded.append((score*m/total,prefix+item))
                beam=sorted(expanded,reverse=True)[:128]
            ends={}
            for tail in tails[:12]:
                mask,buf,img,sam=fields(counts,tail)
                ends[mask,buf[-32:],img,sam]=None
            for _,prefix in beam:
                for mask,end,img,sam in ends:
                    yield compose(counts,mask,prefix+end,img,sam)
        elif kind==65:
            for tail in tails[:4]:
                mask,buf,img,sam=fields(counts,tail)
                for slot in range(i):
                    bit=127-b-slot
                    off=slot*24
                    for value in (b'0',b'1'):
                        yield compose(counts,mask[:bit]+value+mask[bit+1:],buf,img,sam)
                    dist=self.components.get(((kind,None),(4,slot)))
                    if dist:
                        for item,_ in dist.most_common(8):
                            yield compose(counts,mask,buf,img[:off]+item+img[off+24:],sam)

    def variants(self,h,start,fixed=None,limit=1):
        if h not in self.index.params or len(start)!=12 or limit<=0:
            return
        bodies,tails=self.options(h)
        if fixed is not None:
            bodies=tuple(dict.fromkeys(fragment_state(r,fixed) for r in bodies))
        exclude=self.existing.get((h,start),())
        produced=0
        emitted=set()
        def ranked():
            # Preserve the original prefix for every requested budget.
            for body in bodies[:4]:
                for tail in tails:
                    if body+tail not in exclude:
                        yield body+tail
        old=ranked()
        for spec in old:
            yield start+spec
            produced+=1
            if produced>=limit:
                return
            if limit>32:
                emitted.add(spec)
            if produced>=32:
                break
        if limit>32 and bodies:
            for tail in self.extrapolate(h,tuple(self.index.params[h][-3:]),tails):
                spec=bodies[0]+tail
                if spec in exclude or spec in emitted:
                    continue
                yield start+spec
                produced+=1
                if produced>=limit:
                    return
                emitted.add(spec)
        for spec in old:
            if spec not in emitted:
                yield start+spec
                produced+=1
                if produced>=limit:
                    return


def reference_rows(folder,stages):
    """Read only metadata matching a stage in the frozen bundle. Never ingest new keys."""
    from pipelines174 import check_cancel
    if not folder or folder.is_symlink() or not folder.is_dir():
        return
    for ident,(_,row) in stages.items():
        check_cancel()
        if row[56] not in (0,1):
            continue
        path=folder/f'0x{ident:016x}.meta'
        try:
            if path.is_symlink() or not path.is_file() or path.stat().st_size>1<<20:
                continue
            with path.open('rb') as f:
                data=f.read((1<<20)+1)
            if len(data)>1<<20 or len(data)<10668:
                continue
            if struct.unpack_from('<QQ',data,8)!=(ident,struct.unpack_from('<I',row,32)[0]):
                continue
            spec,counts=extract(data)
            if spec[:292]!=row[40:332]:
                continue
            fields(counts,spec[292:])
            yield ident,counts,spec[292:]
        except (ValueError,struct.error,OSError):
            continue


def support(index,stages,resources):
    """Return a bounded confidence signal for ordering WAD sources only."""
    profiles=Profiles(index,stages,resources)

    @lru_cache(maxsize=32768)
    def count(h,start,fixed):
        return sum(1 for _ in profiles.variants(h,start,fixed,32))

    def score(h,j,p,v,state):
        if not h and not p and j in index.params:
            n=count(j,bytes(12),None)
            return n**-0.5 if n else 0
        if h not in index.params or j not in index.params:
            return 0
        start=index.binding(h)
        if p in stages:
            if stages[p][1][40:52]!=bytes(12) or stages[p][1][256:320]!=state[136:200]:
                return 0
            ps=1
        else:
            ps=count(h,bytes(12),state)
        if v in stages:
            vs=int(stages[v][1][40:52]==start)
        else:
            vs=count(j,start,None)
        if not ps or not vs:
            return 0
        return 1/(ps*vs)**0.5
    return score
