"""Compile the real dispatch and compare body against a CPU model of one lane."""
from pathlib import Path
import re,subprocess,sys,tempfile
root=Path(sys.argv[1])/'gpu/shadps4/shader_recompiler/frontend'
ops=re.findall(r'    (V_CMPX?_\w+_[IU]64) = (\d+) .*OpcodeMap',(root/'opcodes.h').read_text())
s=(root/'translate/vector_alu.cpp').read_text()
dispatch=''.join(re.findall(r'    case Opcode::V_CMPX?_\w+_[IU]64:\n        return V_CMP_U64\(.*?;\n',s))
body=s[s.index('void Translator::V_CMP_U64('):]
body=body[:body.index('\n}')+2]
cpp=r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <bit>
namespace IR {using U64=uint64_t; using U1=bool;}
using U=uint64_t;
enum class Opcode { OPS };
enum class ConditionOp {F,LT,EQ,LE,GT,LG,GE,TRU};
struct GcnInst { U src[2]; int dst[2]; };
#define UNREACHABLE() std::abort()
struct Model {
 bool exec;
 bool GetExec(){return exec;}
 void SetExec(bool x){exec=x;}
 bool LogicalAnd(bool a,bool b){return a&&b;}
 bool Ballot(bool x){return x;}
 bool Imm1(bool x){return x;}
 bool IEqual(U a,U b){return a==b;}
 bool INotEqual(U a,U b){return a!=b;}
 U key(U a,bool sign){return sign?a^(U(1)<<63):a;}
 bool ILessThan(U a,U b,bool s){return key(a,s)<key(b,s);}
 bool IGreaterThan(U a,U b,bool s){return key(a,s)>key(b,s);}
 bool ILessThanEqual(U a,U b,bool s){return key(a,s)<=key(b,s);}
 bool IGreaterThanEqual(U a,U b,bool s){return key(a,s)>=key(b,s);}
};
struct Translator {
 Model ir; bool result;
 U GetSrc64(U a){return a;}
 void SetDst64(int,bool v){result=v;}
 void V_CMP_U64(ConditionOp,bool,bool,const GcnInst&);
 void run(Opcode op,const GcnInst& inst){switch(op){
 DISPATCH
 default: std::fprintf(stderr,"Missing opcode %d\n",int(op)); std::exit(2);
 }}
};
BODY
int main(){
 U vals[]={0,1,0xffffffff,0x100000000,0x7fffffffffffffff,0x8000000000000000,~U(0)};
 int count=0;
 for(int i=160;i<248;i++){
 if((i&15)>=8 || (i>=192 && i<224))continue;
 for(U a:vals)for(U b:vals)for(int active=0;active<2;active++){
 bool lt=i<192?std::bit_cast<int64_t>(a)<std::bit_cast<int64_t>(b):a<b;
 bool eq=a==b; bool table[]={false,lt,eq,lt||eq,!lt&&!eq,!eq,!lt,true};
 bool x=i&16, expected=table[i&7] && (!x||active);
 Translator t{};t.ir.exec=active;t.run(Opcode(i),{{a,b},{0,1}});
 if(t.result!=expected || t.ir.exec!=(x?expected:bool(active)))return 1;
 count++;
 }}
 std::printf("32 opcodes, %d lane checks OK\n",count);
}
'''.replace('OPS',','.join(k+'='+n for k,n in ops)).replace('DISPATCH',dispatch).replace('BODY',body)
with tempfile.TemporaryDirectory() as tmp:
    exe=tmp+'/shader'
    subprocess.run(['c++','-std=c++20','-O2','-x','c++','-','-o',exe],text=True,input=cpp,check=True)
    subprocess.run([exe],check=True)

# Exercise the real decision with two metadata outputs and a non-metadata buffer.
raster=(root.parent.parent/'video_core/renderer_vulkan/vk_rasterizer.cpp').read_text()
body=raster.split('bool Rasterizer::IsComputeMetaClear',1)[1].split('\n}',1)[0]
test=r"""
#include <cassert>
#include <vector>
#include "shader_recompiler/tlou2_gpu.h"
namespace Shader { enum class SwStage { Compute }; }
using VAddr=unsigned long;
struct Info;
struct Desc {
    VAddr base_address;
    bool is_written=true;
    bool IsSpecial() const {return false;}
    Desc GetSharp(const Info&) const {return *this;}
};
struct Info {std::vector<Desc> buffers; bool has_bitwise_xor=false;};
struct Pipeline {
    Info info;
    bool IsCompute() const {return true;}
    const Info& GetStage(Shader::SwStage) const {return info;}
};
struct {
    int hits=0;
    bool IsMeta(VAddr a){return a==1||a==2;}
    bool ClearMeta(VAddr a){if(!IsMeta(a)) return false; ++hits; return true;}
} texture_cache;
#define LOG_TRACE(...)
bool skip""" + body + r"""
}
int main(int argc,char**) {
    Pipeline p{{{{3},{1},{2}}}};
    bool active=argc>1;
    assert(skip(&p)==!active);
    assert(texture_cache.hits==(active?2:1));
    texture_cache.hits=0;
    p.info.buffers[2].is_written=false;
    assert(!skip(&p) && !texture_cache.hits);
    p.info.buffers[2].is_written=true;
    p.info.has_bitwise_xor=true;
    assert(!skip(&p) && !texture_cache.hits);
}
"""
import os
with tempfile.TemporaryDirectory() as folder:
    exe=Path(folder)/'metadata'
    subprocess.run(['c++','-std=c++20','-I'+str(root.parent.parent),'-x','c++','-','-o',exe],input=test,text=True,check=True)
    for mode in ('0','1'):
        subprocess.run([exe]+(['active'] if mode=='1' else []),env=dict(os.environ,DAEDALUS_TLOU2_GPU=mode),check=True)
