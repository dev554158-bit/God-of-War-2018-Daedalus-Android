#include "gow209_inputs.h"
#include "sharp209.inc"
namespace Model {
using Buf=std::array<u32,4>;
struct Img {
    AmdGpu::Image words;
    explicit operator bool() const {return words[0]!=0;}
};
struct Resource {
    bool is_written{};
    struct {unsigned count{};} table;
    unsigned mip_fallback_mode{};
    SharpFetch<Img> fetch{};
    Img GetSharp(const auto& stage)const {
        Img out{};
        fetch.Fetch(stage.flat,&out);
        return out;
    }
};
struct Stage {std::span<const Resource> images;const u32* flat;};
std::array<Resource,16> resources{};
std::array<SharpFetch<Buf>,64> sources{};
std::array<std::array<u32,256>,8192> data{};
auto valid=[](const Img& v){return (v.words[1]&0xffff)!=0;};
auto hash=[](const Img& v,const Resource&){return ImageDescHash(v.words,Shader::ImageResource{});};
void setup(const char* file) {
    std::mt19937 g(123);
    for(auto& a:data)for(auto& v:a)v=g()|1;
    for(unsigned i=0;i<16;i++){
        auto& f=resources[i].fetch;
        f.load_mask=255;
        for(unsigned j=0;j<8;j++)f.offsets[j]=8*i+j;
    }
    for(unsigned i=0;i<64;i++){
        auto& f=sources[i];f.load_mask=15;
        for(unsigned j=0;j<4;j++)f.offsets[j]=4*i+j;
    }
    // Exercise all module profiles, including non-graphics and excluded layouts.
    unsigned stage,matched,loc,slots,images,total=0,eligible=0;
    std::ifstream in(file);
    while(in>>stage>>matched>>loc>>slots>>images){
        ++total;
        if(stage!=4 || !matched || images<3 || images>16)continue;
        ++eligible;
        Stage st{{resources.data(),images},data[total%8192].data()};
        alignas(8) u8 bytes[640];
        assert(Gow209::Prepare<Img>(bytes,st,valid,hash));
        for(unsigned j=0;j<images;++j){
            auto v=resources[j].GetSharp(st);
            auto h=hash(v,resources[j]);
            assert(!memcmp(bytes+j*32,&v,32));
            assert(!memcmp(bytes+32*images+8*j,&h,8));
        }
        auto& last=resources[images-1];
        last.is_written=true;assert(!Gow209::Prepare<Img>(bytes,st,valid,hash));last.is_written=false;
        last.table.count=1;assert(!Gow209::Prepare<Img>(bytes,st,valid,hash));last.table.count=0;
        last.mip_fallback_mode=1;assert(!Gow209::Prepare<Img>(bytes,st,valid,hash));last.mip_fallback_mode=0;
    }
    assert(total && eligible);
    printf("modules %u fragment size candidates %u\n",total,eligible);
}
template<bool split,class Pipe>
void send(Pipe& pipe,const Event& e) {
    auto& l=layouts[e.layout];
    const auto nb=l.vsbuffers;
    const auto ni=e.texture?l.textures:0;
    bool ahead=split && !pipe.Reached(pipe.Head());
    const unsigned vb=ahead && nb>=3?nb:0;
    const unsigned im=ahead && ni>=3?ni:0;
    const auto size=sizeof(Event)+16*vb+40*im;
    Buf buffers[64]{};
    for(unsigned i=0;i<nb;i++){
        sources[i].Fetch(data[e.serial%8192].data(),&buffers[i]);
    }
    asm volatile(""::"r"(buffers):"memory");
    auto* p=pipe.Begin(size);
    memcpy(p,&e,sizeof e);
    p+=sizeof e;
    if(vb){memcpy(p,buffers,vb*16);p+=vb*16;}
    if(im){
        Stage st{{resources.data(),im},data[e.texture%8192].data()};
        assert(Gow209::Prepare<Img>(p,st,valid,hash));
    }
    pipe.Commit(size);
}
template<bool fast> u64 receive(const Event& e,const Layout& l,const u8* p,bool ahead,u64* hashes){
    const auto nb=l.vsbuffers;
    const auto ni=e.texture?l.textures:0;
    u64 sig=0;
    for(unsigned i=0;i<nb;i++){
        if(i<32 && (e.ring>>i&1))continue;
        Buf b{};
        if(ahead && nb>=3)memcpy(&b,p+16*i,16);
        else sources[i].Fetch(data[e.serial%8192].data(),&b);
        for(auto word:b)sig+=word;
    }
    if(ahead && nb>=3)p+=nb*16;
    if(ni){
        Stage st{{resources.data(),ni},data[e.texture%8192].data()};
        if(ahead && ni>=3)memcpy(hashes,p+ni*32,ni*8);
        for(unsigned j=0;j<ni;j++){
            Img t;
            if(ahead && ni>=3)memcpy(&t,p+32*j,32);
            else {
                t=resources[j].GetSharp(st);
                assert(t && valid(t));hashes[j]=fast?hash(t,resources[j]):XXH3_64bits(&t,32);
            }
            if(e.miss)sig+=t.words[0]+(fast?hashes[j]:hash(t,resources[j]));
        }
    }
    return sig;
}
}
