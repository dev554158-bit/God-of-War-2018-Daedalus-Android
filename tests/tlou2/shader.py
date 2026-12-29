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
