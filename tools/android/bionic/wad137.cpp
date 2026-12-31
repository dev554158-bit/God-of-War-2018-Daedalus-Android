// SPDX-License-Identifier: GPL-2.0-or-later
#include "shader_recompiler/frontend/decode.h"
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <string>
#include <cctype>
#include <unistd.h>
#include <sys/file.h>
#include <fcntl.h>
#include <sys/resource.h>
#include <stdexcept>
#include <type_traits>
using namespace Shader::Gcn;
namespace fs=std::filesystem;
using namespace std;
static_assert(is_trivially_copyable_v<GcnInst>);
static u32 word(const char* p) {u32 v; memcpy(&v,p,4);return v;}
static vector<GcnInst> dictionary;
static unordered_map<string,u32> indices;
static unordered_map<u64,bool> seen;
static vector<u32> rows;
static unordered_map<u64,unsigned> wanted;
static size_t reserved_words=0;
static u32 count137=0;
static bool hybrid188=false;
// The original mmap limit includes the complete dictionary and all program rows.
static constexpr size_t capacity188=((192ull<<20)-20-300000ull*sizeof(GcnInst))/4;
static void add(const char* p,size_t size,bool embedded) {
    if(size<40 || word(p)!=0xbeeb03ff) return;
    size_t off=(size_t(word(p+4))+1)*8;
    if(off+28>size || off>262144 || memcmp(p+off,"OrbShdr\7",8)) return;
    auto flags=word(p+off+8), bytes=flags>>8;
    // PS, VS and CS. Keep the bytecode and end-of-program checks for every stage.
    if(((flags&255)!=65 && (flags&255)!=69 && (flags&255)!=81) || bytes<12 || bytes%4 || bytes>off ||
       word(p+bytes-4)!=0xbf810000) return;
    u64 id; memcpy(&id,p+off+16,8);
    const size_t capacity=hybrid188 ? capacity188 : 12000000;
    if (!id || seen.contains(id) || count137>=183500 || rows.size()>=capacity) return;
    auto target=wanted.find(id);
    if(embedded && target==wanted.end())return;
    if(target!=wanted.end() && target->second!=(flags&255))return;
    // Reserve space for late regional shaders. The ordinary decoder can
    // consume code-only rows after the instruction dictionary fills up.
    if(target==wanted.end() && (rows.size()+bytes/2+4+reserved_words>capacity ||
       count137+wanted.size()>=183500))return;
    vector<u32> code(bytes/4+8);
    memcpy(code.data(),p,bytes);
    GcnCodeSlice slice(code.data(),code.data()+bytes/4);
    GcnDecodeContext ctx{};
    vector<u32> stream;
    bool raw=false;
    while(!slice.atEnd()) {
        auto start=slice.position();
        auto inst=ctx.decodeInstruction(slice);
        auto len=slice.position()-start;
        if(len<1 || len>4 || slice.position()>code.data()+bytes/4 ||
           inst.src_count>GcnMaxSrcCount || inst.dst_count>GcnMaxDstCount) return;
        string key(reinterpret_cast<const char*>(start),len*4);
        if(dictionary.size()>=300000) {
            if(hybrid188) {
                // Full dictionary: continue looking up repeated instructions.
                // The reader decodes only unknown tokens from the exact original.
                auto found=indices.find(key);
                stream.push_back(found==indices.end()?0xfffffffeu:found->second);
                continue;
            }
            if(target==wanted.end())return;
            raw=true;
            continue;
        }
        auto [it,fresh]=indices.try_emplace(key,u32(dictionary.size()));
        if(fresh) dictionary.push_back(inst);
        stream.push_back(it->second);
    }
    if(raw)stream.assign(1,0xffffffffu); // Catalog::Read rejects this and falls back to decoding.
    // Dictionary indices fit in 19 bits. Pack only streams that need
    // inline decoding, keeping the original fast path for exact rows.
    if(hybrid188 && stream.size()>=16 &&
       std::find(stream.begin(),stream.end(),0xfffffffeu)!=stream.end()) {
        vector<u32> packed(2+(stream.size()*3+3)/4);
        packed[0]=0xfffffffdu;
        packed[1]=u32(stream.size());
        auto* ptr=reinterpret_cast<unsigned char*>(packed.data()+2);
        for(size_t i=0;i<stream.size();++i) {
            const u32 id=stream[i]==0xfffffffeu?0xffffffu:stream[i];
            memcpy(ptr+i*3,&id,3);
        }
        stream.swap(packed);
    }
    if(rows.size()+4+bytes/4+stream.size()>capacity) {
        if(target==wanted.end() || rows.size()+5+bytes/4>capacity)return;
        stream.assign(1,0xffffffffu);
    }
    if(target!=wanted.end()){
        wanted.erase(target);
        reserved_words=min<size_t>(6000000,wanted.size()*4096);
    }
    seen.emplace(id,true);
    rows.insert(rows.end(),{u32(id),u32(id>>32),bytes/4,u32(stream.size())});
    rows.insert(rows.end(),code.begin(),code.end()-8);
    rows.insert(rows.end(),stream.begin(),stream.end());
    ++count137;
}
static string lower(fs::path p) {
    auto s=p.filename().string();
    for(auto& c:s)c=char(tolower((unsigned char)c));
    return s;
}
static fs::path child(fs::path root,const char* name) {
    for(auto& e:fs::directory_iterator(root)) if(lower(e.path())==name)return e.path();
    throw 1;
}
int main(int argc,char** argv) try {
    const bool starter=argc==4 && !strcmp(argv[3],"--starter");
    if(!starter && argc!=3) return 1;
    size_t starter_limit=64000;
    if(starter) {
        // Short first-run pass, no queue of whole-game reads during play.
        const int lockfd=open((string(argv[2])+".lock").c_str(),O_CREAT|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);
        if(lockfd<0 || flock(lockfd,LOCK_EX|LOCK_NB) || access(argv[2],F_OK)==0) return 0;
        setpriority(PRIO_PROCESS,0,12);
        ifstream mem("/proc/meminfo");
        string line;
        unsigned long long avail=0;
        while(getline(mem,line)) if(sscanf(line.c_str(),"MemAvailable: %llu kB",&avail)==1) break;
        if(avail<1536ull*1024) return 0;
        // Accommodate global compute alongside graphics only with headroom.
        // The launcher also restricts the automatic pass by device RAM.
        if(avail>=4096ull*1024) starter_limit=120000;
    }
    const auto dir=child(child(child(argv[1],"exec"),"wad"),"orbis_le");
    vector<fs::path> files;
    hybrid188=!starter && !getenv("GOW188_DISABLE") && getenv("GOW176_TARGETS");
    if(hybrid188) rows.reserve(capacity188);
    if(!starter) {
        if(const char* path=getenv("GOW176_TARGETS")) {
            ifstream input(path);
            u64 hash;unsigned kind;
            while(input>>hash>>kind) wanted.emplace(hash,kind);
            if(!input.eof() || wanted.size()>183500)return 2;
            reserved_words=min<size_t>(6000000,wanted.size()*4096);
        }
        for(auto& e:fs::recursive_directory_iterator(dir))
            if(!e.is_symlink() && e.is_regular_file() && lower(e.path()).ends_with(".wad"))
                files.push_back(e.path());
    } else {
        for(auto& e:fs::directory_iterator(dir))
            if(lower(e.path()).ends_with(".wad") && e.is_regular_file())files.push_back(e.path());
    }
    sort(files.begin(),files.end(),[](auto& a,auto& b){
        auto rank=[](auto& p){auto s=lower(p);return s=="r_perm.wad"?0:s=="r_system.wad"?1:2;};
        return pair(rank(a),a)<pair(rank(b),b);
    });
    const auto exe=fs::path(argv[1])/"eboot.bin";
    if(!starter && !wanted.empty() && getenv("GOW178_EMBEDDED") &&
       !fs::is_symlink(exe) && fs::is_regular_file(exe) && fs::file_size(exe)<=(128u<<20))
        files.push_back(exe);
    constexpr size_t step=8<<20,overlap=262144+28;
    vector<char> buf(step+overlap);
    unsigned scanned=0;
    const char* cancel=starter?nullptr:getenv("GOW111_CANCEL");
    for(auto& f:files) {
        const bool embedded=f==exe;
        if(embedded && wanted.empty())break;
        const auto before=count137;
        if(starter && lower(f)!="r_perm.wad" && lower(f)!="r_system.wad") continue;
        ifstream in(f,ios::binary);
        if(!in) continue;
        size_t keep=0;
        unsigned blocks=0;
        for(;;){
            if(starter && (blocks++>=8 || count137>=4096 || rows.size()>2000000 ||
                           dictionary.size()>starter_limit)) break;
            if(cancel && access(cancel,F_OK)==0)return 80;
            in.read(buf.data()+keep,buf.size()-keep);
            size_t got=keep+in.gcount(), end=got==buf.size()?step:got;
            auto p=buf.data();
            while(p<buf.data()+end){
                p=static_cast<char*>(memchr(p,255,buf.data()+end-p));
                if(!p) break;
                if(got-(p-buf.data())>=4 && word(p)==0xbeeb03ff)
                    try{add(p,got-(p-buf.data()),embedded);}catch(int){}catch(const out_of_range&){}
                if(starter && (count137>=4096 || rows.size()>2000000 || dictionary.size()>starter_limit)) break;
                ++p;
            }
            if(got<buf.size())break;
            keep=overlap;memmove(buf.data(),buf.data()+step,keep);
        }
        if(embedded) {
            fprintf(stderr,"GOW178 embedded stages=%u remaining=%zu\n",count137-before,wanted.size());
            continue;
        }
        if(++scanned%32==0) fprintf(stderr,"GOW137 WAD %u/%zu stages=%u\n",scanned,files.size(),count137);
    }
    if(!count137)return 2;
    // Never publish a catalog which the runtime would reject on size.
    if(20ull+dictionary.size()*sizeof(GcnInst)+rows.size()*4ull>192ull*1024*1024)return 2;
    string tmp=string(argv[2])+".tmp";
    ofstream out(tmp,ios::binary|ios::trunc);
    u32 header[]={0x137c0001,sizeof(GcnInst),count137,u32(dictionary.size()),u32(rows.size())};
    out.write((char*)header,sizeof(header));
    out.write((char*)dictionary.data(),dictionary.size()*sizeof(GcnInst));
    out.write((char*)rows.data(),rows.size()*4);
    out.close();
    if(!out || rename(tmp.c_str(),argv[2]))return 3;
    fprintf(stderr,"GOW137 prepared WAD=%u GCN=%u instructions=%zu\n",scanned,count137,dictionary.size());
    printf("%u\n",count137);
    return 0;
} catch(...) {return 4;}
