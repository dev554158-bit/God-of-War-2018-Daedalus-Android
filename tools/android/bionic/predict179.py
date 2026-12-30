"""Offline-only evaluation of novel graphics keys. Never writes the runtime cache."""
from collections import Counter, defaultdict
import hashlib
from pathlib import Path
import struct
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[3]/'scripts'))
from pipelines174 import learned176


def records():
    _, stages, keys = learned176()
    result = {}
    for name, (_, row) in keys.items():
        if len(row) != 1624:
            continue  # no compute or auxiliary stages
        ps, tc, te, vs, gs, cs = struct.unpack_from('<6Q',row,20)
        if not ps or not vs or tc or te or gs or cs:
            continue
        # Preserve all fixed function state, vertex input, auxiliary state and UBO masks.
        result[name] = (ps,vs,row[68:])
    return stages,result


def predict(rows,stages,mode):
    by_ps,by_vs=defaultdict(set),defaultdict(set)
    for ps,vs,state in rows:
        def tag(k):
            seed,row=stages[k]
            if mode=='unrestricted':
                return None
            if mode=='runtime':
                return row[40:332]
            if mode=='same_vs' and k==ps or mode=='same_ps' and k==vs:
                return row[40:332]
            return (seed,row[40:332])
        group=(state,tag(ps),tag(vs))
        by_ps[group,ps].add(vs)
        by_vs[group,vs].add(ps)
    votes=Counter()
    for (group,ps),vertices in by_ps.items():
        for vs in vertices:
            for other in by_vs[group,vs]-{ps}:
                for new in by_ps[group,other]-vertices:
                    votes[ps,new,group[0]]+=1
    return votes


def serialize(candidate):
    # Names use the renderer's hash over the complete GraphicsPipelineKey.
    # Keep this a host experiment: do not enqueue predictions for rendering.
    from train175 import fingerprint
    ps,vs,state=candidate
    data=struct.pack('<II6Q',13,0,ps,0,0,vs,0,0)+state
    assert len(data)==1612
    name=f'g_0x{fingerprint(data[8:360]):016x}.key'
    return name,data


def evaluate():
    stages,rows=records()
    _,_,source=learned176()
    for name,row in rows.items():
        actual,data=serialize(row)
        if actual!=name or data!=source[name][1][12:]:
            raise ValueError('key ABI mismatch')
    folds={n:int(hashlib.sha256(n.encode()).hexdigest(),16)%5 for n in rows}
    print('standard two-stage graphics',len(rows))
    for same in ('both','same_vs','same_ps','runtime','unrestricted'):
        all_votes=predict(rows.values(),stages,same)
        totals=Counter()
        for fold in range(5):
            train={v for k,v in rows.items() if folds[k]!=fold}
            hidden=set(rows.values())-train
            votes=predict(train,stages,same)
            visible={k for ps,vs,_ in train for k in (ps,vs)}
            for candidate in votes:
                key,data=serialize(candidate)
                if candidate in hidden:
                    assert key in source and source[key][1][12:]==data
                elif key in source:
                    raise ValueError('collision')
            totals['eligible']+=sum(ps in visible and vs in visible for ps,vs,_ in hidden)
            for threshold in [1,4,8,16]:
                proposals={k for k,v in votes.items() if v>=threshold}
                totals[threshold,'proposed']+=len(proposals)
                totals[threshold,'recovered']+=len(proposals&hidden)
        print('mode',same,'eligible',totals['eligible'])
        for threshold in [1,4,8,16]:
            print('support',threshold,'proposals',totals[threshold,'proposed'],
                  'recovered',totals[threshold,'recovered'],
                  'unobserved_full_set',sum(v>=threshold for v in all_votes.values()))


if __name__=='__main__':
    evaluate()
