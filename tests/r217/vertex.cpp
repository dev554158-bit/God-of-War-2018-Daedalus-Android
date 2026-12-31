// Synthetic DrawRec vertex preparation only. No Vulkan driver or guest data.
#include "gow217_vertex.h"
#include <cassert>
#include <cstdio>
#include <ctime>
#include <random>
#include <span>
#include <vector>

struct Buffer {
    uint64_t base_address;
    uint32_t bytes;
    uint32_t stride:14, data_format:4, num_format:3;
    uint32_t GetSize() const { return bytes; }
    bool operator==(const Buffer&) const = default;
};
struct Input {
    enum Step { None, OverStepRate0, OverStepRate1, Plain };
    uint8_t semantic;
    Step step;
    Buffer buffer;
    Step GetStepRate() const { return step; }
    Buffer GetSharp(int) const { return buffer; }
};
struct Attribute {
    uint32_t type=1;
    const void* next=nullptr;
    uint32_t location,binding,format,offset;
    bool operator==(const Attribute&) const = default;
};
struct Binding {
    uint32_t type=2;
    const void* next=nullptr;
    uint32_t binding,stride,rate,divisor;
    bool operator==(const Binding&) const = default;
};
struct Range {
    uint64_t base_address,end_address;
    const void* buffer{};
    uint64_t offset{},available{};
    bool operator==(const Range&) const = default;
};
template<class T> struct List : std::vector<T> {
    List() { this->reserve(32); }
};
struct State {
    List<Attribute> attrs,previous;
    List<Binding> binds,last;
    List<Range> ranges,tmp;
    List<Buffer> buffers;
    Gow217::Layout<32> layout;
    Gow217::StreamMap<32> streams;
    bool send{};
    void add(unsigned i,const Buffer& b,bool instanced,uint32_t divisor) {
        attrs.push_back({1,nullptr,i,i,unsigned(b.data_format*8+b.num_format),0});
        binds.push_back({2,nullptr,i,b.stride,unsigned(instanced),divisor});
    }
    template<bool fast>
    __attribute__((noinline)) uint64_t draw(std::span<const Input> input,unsigned r0,unsigned r1,
                                           bool valid=true,bool emit=true) {
        buffers.clear();
        ranges.clear();
        if (input.empty()) {
            layout.invalidate();
            attrs.clear();
            binds.clear();
        } else if constexpr (fast) {
            layout.resolve(input,0,buffers,r0,r1,[&](const auto& keys) {
                attrs.clear();
                binds.clear();
                for(unsigned i=0;i<input.size();++i)
                    add(input[i].semantic,buffers[i],layout.instanced(keys[i]),layout.divisor(keys[i]));
            });
        } else {
            attrs.clear();
            binds.clear();
            for(auto& a:input) {
                const auto b=a.GetSharp(0);
                add(a.semantic,b,a.step!=Input::None,a.step==Input::OverStepRate0?r0:
                    a.step==Input::OverStepRate1?r1:1);
                buffers.emplace_back(b);
            }
        }
        if constexpr(fast) streams.merge(buffers,ranges);
        else {
            tmp.clear();
            for(auto& b:buffers) if(b.base_address && b.bytes)
                tmp.emplace_back(b.base_address,b.base_address+b.bytes);
            std::ranges::sort(tmp,{},&Range::base_address);
            for(auto& r:tmp) {
                if(ranges.empty() || ranges.back().end_address<r.base_address) ranges.push_back(r);
                else ranges.back().end_address=std::max(ranges.back().end_address,r.end_address);
            }
        }
        uint64_t h=0;
        unsigned cursor=0;
        for(auto& b:buffers) if(b.base_address && b.bytes) {
            auto it=fast?ranges.begin()+streams.index[cursor++]:
                std::ranges::find_if(ranges,[&](const Range& r) {
                    return b.base_address>=r.base_address && b.base_address<r.end_address;
                });
            assert(it!=ranges.end() && it->base_address<=b.base_address && it->end_address>=b.base_address+b.bytes);
            h=h*31+it->base_address+b.bytes;
        }
        if (emit) {
            send=!valid || ((!fast || !layout.emitted) && (last!=binds || previous!=attrs));
            if(send) { last=binds;previous=attrs; }
            layout.emitted=layout.count!=0;
        }
        return h+send;
    }
};

void verify() {
    State a,b;
    std::mt19937 g(217);
    std::array<Input,32> data{};
    unsigned n=32;
    for(unsigned k=0;k<100000;++k) {
        if(k%11==0) n=g()%33;
        for(auto& x:data) {
            x.buffer.base_address=k%3 ? g()%2048 : (g()%32)*4096ull;
            x.buffer.bytes=g()%192;
        }
        auto& x=data[g()%32];
        switch(g()%5) {
        case 0:x.semantic=g();break;
        case 1:x.step=Input::Step(g()%4);break;
        case 2:x.buffer.stride=g();break;
        case 3:x.buffer.data_format=g();break;
        case 4:x.buffer.num_format=g();break;
        }
        auto input=std::span(data).first(n);
        unsigned r0=k%9?1:g(),r1=k%7?0xffffffff:g();
        auto left=a.draw<false>(input,r0,r1,k%37,k%13);
        auto right=b.draw<true>(input,r0,r1,k%37,k%13);
        assert(left==right && a.buffers==b.buffers && a.ranges==b.ranges);
        assert(a.attrs==b.attrs && a.binds==b.binds && a.previous==b.previous && a.last==b.last);
    }
}

template<bool fast>
double measure(unsigned n,bool shuffled,uint64_t& sum) {
    State s;
    std::array<Input,32> data{};
    for(unsigned i=0;i<n;++i) {
        data[i].semantic=i;
        data[i].buffer.stride=16;
        data[i].buffer.bytes=320;
    }
    constexpr unsigned draws=100000;
    sum=0;
    auto start=std::clock();
    for(unsigned k=0;k<draws;++k) {
        // 18,097,884 of 18,743,296 layout commands saved in the 8 Elite log.
        // Attribute counts and addresses are synthetic. Change layout every 29 draws.
        data[0].buffer.data_format=(k/29)%16;
        for(unsigned i=0;i<n;++i)
            data[i].buffer.base_address=4096ull*(k+1)+512*(shuffled?(i*13+3)%n:i);
        sum+=s.draw<fast>(std::span(data).first(n),1,1);
    }
    return 1e9*(std::clock()-start)/CLOCKS_PER_SEC/draws;
}
int main(int argc,char**) {
    verify();
    puts("100000 vertex transitions OK");
    if(argc==1) return 0;
    for(unsigned n:{1,4,8,16}) for(bool shuffled:{false,true}) {
        uint64_t x,y;
        std::array<double,11> a,b;
        for(unsigned i=0;i<a.size();++i) {
            if(i%2) { a[i]=measure<false>(n,shuffled,x); b[i]=measure<true>(n,shuffled,y); }
            else { b[i]=measure<true>(n,shuffled,y); a[i]=measure<false>(n,shuffled,x); }
            assert(x==y);
        }
        std::ranges::sort(a);
        std::ranges::sort(b);
        std::printf("streams=%u shuffled=%d %.1f -> %.1f ns/draw (%.1f%% saved)\n",
                    n,shuffled,a[5],b[5],100*(1-b[5]/a[5]));
    }
}
