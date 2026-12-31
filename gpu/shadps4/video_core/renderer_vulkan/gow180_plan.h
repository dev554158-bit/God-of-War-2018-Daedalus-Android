// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <map>
#include <array>
#include <type_traits>
#include <cstdio>
#include <unordered_set>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <vector>

namespace Gow180 {
using Bytes = std::vector<std::uint8_t>;
using Id = std::uint64_t;
inline thread_local bool optional = false;
inline thread_local bool rejected = false;
inline Id Read(const Bytes& b, unsigned offset) {
    Id id;
    std::memcpy(&id,b.data()+offset,sizeof(id));
    return id;
}
// v12 LP64 fragment metadata. Compare the same active buffer and sampler
// fields as live specialization. Raw object bytes include padding and unused
// bitfields. Keep resource presence, image formats and array lengths exact.
template<class Spec>
bool Matches214(const Spec& spec,const Bytes& data,const Bytes& prior) {
    using Buffer=typename std::remove_cvref_t<decltype(spec.buffers)>::value_type;
    using Sampler=typename std::remove_cvref_t<decltype(spec.samplers)>::value_type;
    static_assert(sizeof(Buffer)==16 && sizeof(Sampler)==1);
    static_assert(std::is_trivially_copyable_v<Buffer> && std::is_trivially_copyable_v<Sampler>);
    constexpr std::size_t first=476; // first buffer after count and empty VS attributes
    const auto end=data.size()+24;
    if (prior.size()<end || end<first || spec.buffers.size()>(end-first)/16 ||
        spec.samplers.size()>end-first-16*spec.buffers.size() ||
        std::memcmp(data.data()+292,prior.data()+316,first-316)) return false;
    std::size_t pos=first;
    for (const auto& current:spec.buffers) {
        Buffer saved{};
        std::memcpy(&saved,prior.data()+pos,sizeof(saved));
        if (!(current==saved)) return false;
        pos+=sizeof(saved);
    }
    const auto samplerStart=end-spec.samplers.size();
    if (std::memcmp(data.data()+pos-24,prior.data()+pos,samplerStart-pos)) return false;
    pos=samplerStart;
    for (const auto& current:spec.samplers) {
        Sampler saved{};
        std::memcpy(&saved,prior.data()+pos++,sizeof(saved));
        if (!(current==saved)) return false;
    }
    return true;
}

// v13, LP64. Each fixed-capacity vector ends with its uint64_t size.
// Compare the used prefix only. Never modify the serialized driver input.
inline bool Same181(const Bytes& a,const Bytes& b) {
    if (a.size()!=1612 || b.size()!=1612 || Read(a,0)!=13 || Read(b,0)!=13) return false;
    auto equal=[&](unsigned at,unsigned n){return !std::memcmp(a.data()+at,b.data()+at,n);};
    auto vector=[&](unsigned start,unsigned end,unsigned stride){
        const auto n=Read(a,end);
        return n<=32 && n==Read(b,end) && equal(start,unsigned(n)*stride);
    };
    return equal(56,304) && vector(360,872,16) && vector(880,1264,12) &&
           vector(1272,1528,8) && equal(1536,4) && equal(1544,56);
}
// Compare active v12 stage interfaces only. Load from the same profile as
// the successful recipes. Never synthesize a shader module from a WAD ID.
struct Fragment202 {
    Id id{},seed{},donor{};
    std::uint32_t bytes{},user{},buffers{},images{},samplers{},words{};
    std::array<std::uint8_t,280> runtime{};
    std::vector<std::uint32_t> flat;
    bool read(std::istream& in) {
        Id ids[3]{};
        std::uint32_t d[6]{};
        if (!in.read(reinterpret_cast<char*>(ids),24) ||
            !in.read(reinterpret_cast<char*>(d),24) ||
            !in.read(reinterpret_cast<char*>(runtime.data()),280)) return false;
        id=ids[0]; seed=ids[1]; donor=ids[2];
        bytes=d[0]; user=d[1]; buffers=d[2]; images=d[3]; samplers=d[4]; words=d[5];
        if (!seed || !donor || id!=(seed^(0x9e3779b9ULL+(seed<<12)+(seed>>4))) ||
            bytes<12 || bytes>262144 || bytes%4 || user>32 || buffers>40 ||
            images>64 || samplers>16 || words<16 || words>65536) return false;
        Id stages{};
        std::uint32_t inputs{};
        std::memcpy(&stages,runtime.data(),8);
        std::memcpy(&inputs,runtime.data()+72,4);
        if (stages || inputs>32) return false;
        flat.resize(words);
        return bool(in.read(reinterpret_cast<char*>(flat.data()),words*4));
    }
};
// Within one offline invocation the profile, WAD and donor store are immutable.
// Fragment runtime varies only by template and the 64 bytes of color state.
// Never share a pipeline, a VS or a driver handle between different keys.
using Identity203=std::array<std::uint8_t,72>;
inline Identity203 Signature203(Id id,const Bytes& key) {
    Identity203 sig{};
    std::memcpy(sig.data(),&id,8);
    std::memcpy(sig.data()+8,key.data()+192,64);
    return sig;
}
struct Replay203 {
    Identity203 previous{};
    bool valid{},accepted{};
    std::uint16_t mask{};
    template<class Emit>
    bool prepare(Id id,Bytes& key,unsigned& reused,Emit emit) {
        const auto sig=Signature203(id,key);
        if (!valid || previous!=sig) {
            valid=false;
            accepted=emit();
            if (accepted) std::memcpy(&mask,key.data()+1600,2);
            previous=sig;
            valid=true;
        } else {
            ++reused;
            if (accepted) std::memcpy(key.data()+1600,&mask,2);
        }
        return accepted;
    }
};
template<class Pairs>
void Group203(Pairs& pairs) {
    // Preserve the original order of established work, first occurrence
    // of each new fragment, and candidate order inside each group.
    auto first=std::stable_partition(pairs.begin(),pairs.end(),
                                     [](const auto& p){return !p.fragment;});
    std::map<Identity203,std::size_t> ranks;
    std::vector<Pairs> groups;
    for (auto it=first;it!=pairs.end();++it) {
        auto [entry,fresh]=ranks.try_emplace(Signature203(it->fragment->id,*it->c),groups.size());
        if (fresh) groups.emplace_back();
        groups[entry->second].push_back(*it);
    }
    for (const auto& group:groups)
        first=std::copy(group.begin(),group.end(),first);
}
struct Interfaces {
    using Layout=std::array<std::uint8_t,292>;
    std::unordered_map<Id,Layout> layouts;
    std::unordered_set<Id> absent;
    template<class Load>
    const Layout* get(Id id, unsigned abi, Load& load) {
        if (auto it=layouts.find(id);it!=layouts.end()) return &it->second;
        if (absent.contains(id)) return nullptr;
        Bytes b;
        load(id,b);
        if (b.size()<316 || Read(b,0)!=(Id(abi)<<32 | 12) || Read(b,8)!=id ||
            Read(b,16)>65535) {
            absent.insert(id);
            return nullptr;
        }
        auto& value=layouts[id];
        std::memcpy(value.data(),b.data()+24,value.size());
        return &value;
    }
    template<class Load>
    bool accepts(const Fragment202& f,const Bytes& c,unsigned abi,Load& load) {
        const auto* v=get(Read(c,32),abi,load);
        const auto* p=get(Read(c,8),abi,load);
        const std::uint32_t binding[]={f.buffers+f.images+f.samplers,f.buffers,f.user};
        // Match PS input interpolation and all depth, sample and output
        // flags to an actual draw. Only code-specific registers may differ.
        return p && v && (*v)[16]==1 && (*p)[16]==0 &&
            !std::memcmp(binding,v->data(),12) &&
            !std::memcmp(f.runtime.data()+64,p->data()+76,140) &&
            !std::memcmp(f.runtime.data()+268,p->data()+280,12) &&
            !std::memcmp(c.data()+192,p->data()+216,64);
    }
    template<class Load>
    bool compatible(const Bytes& a,const Bytes& c,unsigned abi,Load& load) {
        if (!Read(a,8) || Read(a,8)==Read(c,8)) {
            // Retain A's state and vary only the vertex module when both
            // runtime interfaces and live vertex input arrays are identical.
            const auto *v=get(Read(a,32),abi,load), *w=get(Read(c,32),abi,load);
            if (!v || !w || (*v)[16]!=1 || *v!=*w) return false;
            auto same=[&](unsigned start,unsigned end,unsigned stride){
                const auto n=Read(a,end);
                return n<=32 && n==Read(c,end) &&
                    !std::memcmp(a.data()+start,c.data()+start,n*stride);
            };
            return same(360,872,16) && same(880,1264,12) && same(1272,1528,8);
        }
        const auto *p=get(Read(a,8),abi,load), *q=get(Read(c,8),abi,load);
        if (!p || !q || (*p)[16]!=0 || *p!=*q) return false;
        const auto *v=get(Read(a,32),abi,load), *w=get(Read(c,32),abi,load);
        return v && w && (*v)[16]==1 && (*w)[16]==1 &&
            !std::memcmp(v->data(),w->data(),12);
    }
};
struct Sources {
    std::unordered_map<Id,Bytes> rows;
    mutable std::unordered_map<Id,Fragment202> fragments;
    void Add(Id id, const Bytes& b) {
        if (b.size()!=1612 || Read(b,0)!=13 || Read(b,16) ||
            Read(b,24) || !Read(b,32) || Read(b,40) || Read(b,48)) return;
        rows.try_emplace(id,b);
    }
    // Only use successful local records. Neither guesses nor imported
    // driver binaries can become witnesses in the same pass.
    // Pointers remain valid until the local source map is cleared. Keep
    // only two references per accepted path, even on large saves.
    struct Pair {
        const Bytes *a, *c;
        bool fromVS=false;
        const Fragment202* fragment{};
        Bytes build() const {
            if (fragment) {
                Bytes data=*c;
                std::memcpy(data.data()+8,&fragment->id,8);
                // The active compiler fills the mask before Vulkan creation.
                std::memset(data.data()+1600,0,2);
                return data;
            }
            if (fromVS) {
                Bytes data=*c;
                std::memcpy(data.data()+8,a->data()+8,8);
                std::memcpy(data.data()+1600,a->data()+1600,2);
                return data;
            }
            Bytes data=*a;
            std::memcpy(data.data()+32,c->data()+32,8);
            std::memcpy(data.data()+1606,c->data()+1606,2);
            return data;
        }
    };
    template<class Hash, class Stop, class Match, class Prepare=std::nullptr_t>
    std::vector<Pair> Select(std::istream& input, Hash hash, Stop stop, Match match, Prepare prepare=nullptr) const {
        // Returned fragment pointers remain live until the next selection.
        fragments.clear();
        constexpr unsigned limit=183500;
        std::vector<Pair> out;
        std::unordered_set<Id> seen;
        std::array<Id,3> ids{};
        unsigned paths=0, checks=0;
        auto add=[&](const Bytes& a,const Bytes& c) {
            Pair pair{&a,&c};
            const Id key=hash(pair.build());
            if (!rows.contains(key) && seen.emplace(key).second) out.push_back(pair);
        };
        auto edge=[](const Bytes& a,const Bytes& b,const Bytes& c) {
            return Read(a,32)==Read(b,32) && Read(b,8)==Read(c,8) &&
                Same181(a,b) && Same181(a,c) && !std::memcmp(a.data()+1606,b.data()+1606,2) &&
                !std::memcmp(b.data()+1600,c.data()+1600,2);
        };
        std::vector<Id> order;
        for (const auto& row:rows) order.push_back(row.first);
        std::sort(order.begin(),order.end());
        std::unordered_map<Id,std::vector<const Bytes*>> byPS,byVS;
        for (Id id:order) {
            const auto& r=rows.at(id);
            byPS[Read(r,8)].push_back(&r);
            byVS[Read(r,32)].push_back(&r);
        }
        // WAD201 is a ranked list of stage IDs and exact graphics states.
        // Each candidate inherits full live vertex support and both UBO masks.
        std::array<char,8> magic{};
        const bool header=bool(input.read(magic.data(),8));
        const bool extended=header && !std::memcmp(magic.data(),"GOW202V1",8);
        const bool ranked=extended || (header && !std::memcmp(magic.data(),"GOW201V1",8));
        if (ranked) {
            std::uint32_t count{},n{};
            if (!input.read(reinterpret_cast<char*>(&count),4) ||
                !input.read(reinterpret_cast<char*>(&n),4) || !count || count>n || n>limit)
                return {};
            std::vector<std::array<std::uint8_t,304>> states(count);
            if (!input.read(reinterpret_cast<char*>(states.data()),count*304)) return {};
            unsigned projected=0;
            if (extended) {
                std::uint32_t total{};
                if (!input.read(reinterpret_cast<char*>(&total),4) || total>n) return {};
                for (unsigned i=0;i<total;++i) {
                    if (!(i%256) && stop()) return {};
                    Fragment202 f;
                    if (!f.read(input) || !fragments.emplace(f.id,std::move(f)).second) return {};
                }
            }
            unsigned missingPS{},missingVS{},noState{},badLayout{},duplicates{},depth{};
            for (unsigned i=0;i<n;++i) {
                if (!(i%256) && stop()) return {};
                Id ps{},vs{};
                std::uint32_t slot{};
                if (!input.read(reinterpret_cast<char*>(&ps),8) ||
                    !input.read(reinterpret_cast<char*>(&vs),8) ||
                    !input.read(reinterpret_cast<char*>(&slot),4) || slot>=count) return {};
                if (!ps) ++depth;
                if (!byPS.contains(ps)) {
                    bool resolved=false;
                    if constexpr (!std::is_same_v<Prepare,std::nullptr_t>) {
                        if (extended && fragments.contains(ps) && byVS.contains(vs)) {
                            const auto& f=fragments.at(ps);
                            for (auto c:byVS.at(vs)) {
                                if (!Read(*c,8) || std::memcmp(c->data()+56,states[slot].data(),304)
                                    || !prepare(f,*c)) continue;
                                Pair pair{nullptr,c,false,&f};
                                const Id key=hash(pair.build());
                                if (!rows.contains(key) && seen.emplace(key).second) {
                                    out.push_back(pair);
                                    ++projected;
                                } else ++duplicates;
                                resolved=true;
                                break;
                            }
                        }
                    }
                    missingPS+=!resolved;
                    continue;
                }
                if (!byVS.contains(vs)) { ++missingVS; continue; }
                bool state=false,found=false;
                for (auto c:byVS.at(vs)) {
                    if (!Read(*c,8) && ps) continue;
                    if (std::memcmp(c->data()+56,states[slot].data(),304)) continue;
                    state=true;
                    if (Read(*c,8)==ps) { ++duplicates; found=true; break; }
                    if (!ps) continue;
                    for (auto a:byPS.at(ps)) {
                        if (!match(*a,*c)) continue;
                        Pair pair{a,c,true};
                        const Id key=hash(pair.build());
                        if (!rows.contains(key) && seen.emplace(key).second) out.push_back(pair);
                        else ++duplicates;
                        found=true;
                        break;
                    }
                    if (found) break;
                }
                if (!found) {
                    for (auto a:byPS.at(ps)) {
                        if (std::memcmp(a->data()+56,states[slot].data(),304)) continue;
                        state=true;
                        for (auto c:byVS.at(vs)) {
                            if (Read(*c,8)!=ps || !match(*a,*c)) continue;
                            const auto before=out.size();
                            add(*a,*c);
                            if (before==out.size()) ++duplicates;
                            found=true;
                            break;
                        }
                        if (found) break;
                    }
                }
                if (!state) ++noState;
                else if (!found) ++badLayout;
            }
            if (extended) std::fprintf(stderr,"GOW180 PS202 templates=%zu eligible=%u\n",
                                        fragments.size(),projected);
            std::fprintf(stderr,"GOW180 WAD read=%u accepted=%zu depthRead=%u missingPS=%u missingVS=%u state=%u interface=%u duplicates=%u\n",
                         n,out.size(),depth,missingPS,missingVS,noState,badLayout,duplicates);
        } else {
            input.clear();
            input.seekg(0);
        }
        // Backfill from the historical witnesses without displacing WAD hits.
        while (out.size()<limit && input.read(reinterpret_cast<char*>(ids.data()),24)) {
            if (!(paths++%256) && stop()) return {};
            if (!rows.contains(ids[0]) || !rows.contains(ids[2])) continue;
            const auto& a=rows.at(ids[0]);
            const auto& c=rows.at(ids[2]);
            if (!Read(a,8) || !Read(c,8)) continue;
            if (ids[1]) {
                if (!rows.contains(ids[1]) || !edge(a,rows.at(ids[1]),c)) continue;
            } else if (Read(a,32)==Read(c,32) || !Same181(a,c)) continue;
            add(a,c);
        }
        // A legacy plan explicitly specifies all allowed paths. In particular
        // a missing or truncated legacy plan must never activate expansion.
        if (!ranked) return out;
        const auto prefix=out.size();
        // Complete missing PS/VS rectangles in the *active* profile.
        // Require three successful witnesses, never chain predictions.
        for (Id id:order) {
            if (out.size()>=limit || stop()) break;
            const auto& b=rows.at(id);
            for (auto a:byVS.at(Read(b,32))) {
                if (!Read(*a,8) || !Read(b,8) || Read(*a,8)==Read(b,8) || !Same181(*a,b)) continue;
                for (auto c:byPS.at(Read(b,8))) {
                    if (!(checks++%1024) && stop()) return {};
                    if (Read(*c,32)!=Read(b,32) && edge(*a,b,*c)) add(*a,*c);
                    if (out.size()>=limit) break;
                }
                if (out.size()>=limit) break;
            }
            if (out.size()>=limit) break;
        }
        std::fprintf(stderr,"GOW180 witnesses=%u prefix=%zu localChecks=%u extra=%zu planned=%zu\n",
                     paths,prefix,checks,out.size()-prefix,out.size());
        return out;
    }
    template<class Hash>
    std::vector<Bytes> Plan(std::istream& input, Hash hash) const {
        std::vector<Bytes> out;
        for (auto pair:Select(input,hash,[]{return false;},[](const auto&,const auto&){return false;})) out.push_back(pair.build());
        return out;
    }
};
} // namespace Gow180
