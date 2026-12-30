# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the actual translator's partial EXEC write against a scalar IR interpreter."""
import subprocess, tempfile
from pathlib import Path
src = (Path(__file__).resolve().parents[2] /
       'gpu/shadps4/shader_recompiler/frontend/translate/translate.cpp').read_text()
case = src.split('void Translator::SetDst(')[1].split('case OperandField::ExecLo:')[1].split('default:')[0]
test = r"""
#include <cassert>
#include <cstdint>
#include <bit>
namespace IR {
using U32=uint32_t; using U1=bool; using F32=float;
enum class Type { F32, U32 };
struct Result {
    bool fp; U32 bits;
    IR::Type Type() const {return fp?IR::Type::F32:IR::Type::U32;}
    explicit operator float() const {return std::bit_cast<float>(bits);}
    explicit operator U32() const {return bits;}
};
}
enum class OperandField { ExecLo=126,ExecHi=127 };
struct Operand {OperandField field;};
struct Emitter {
    unsigned lane;
    bool active;
    template<class T> T BitCast(float f) {return std::bit_cast<T>(f);}
    unsigned LaneId(){return lane;}
    unsigned Imm32(unsigned u){return u;}
    unsigned BitwiseAnd(unsigned a,unsigned b){return a&b;}
    bool ILessThan(unsigned a,unsigned b,bool sign){assert(!sign);return a<b;}
    unsigned BitFieldExtract(unsigned x,unsigned off,unsigned n){assert(n==1&&off<32);return (x>>off)&1;}
    bool INotEqual(unsigned a,unsigned b){return a!=b;}
    bool Select(bool c,bool a,bool b){return c?a:b;}
    bool GetExec(){return active;}
    void SetExec(bool next){active=next;}
};
void write(Emitter& ir,Operand operand,IR::Result result){
    switch(operand.field){
    case OperandField::ExecLo:
""" + case + r"""
    }
}
int main(){
    for(unsigned lane=0;lane<64;++lane)
    for(unsigned mode=0;mode<8;++mode)
    for(unsigned i=0;i<36;++i) {
        unsigned word=i<32?(1u<<i):i==32?0:i==33?~0u:i==34?0xaaaaaaaa:0x55555555;
        Emitter ir{lane,bool(mode&1)};
        bool high=mode&2;
        uint64_t old=ir.active?~uint64_t{}:0;
        unsigned shift=high?32:0;
        uint64_t expected=(old&~(uint64_t{0xffffffff}<<shift))|(uint64_t{word}<<shift);
        write(ir,{high?OperandField::ExecHi:OperandField::ExecLo},{bool(mode&4),word});
        assert(ir.active==bool((expected>>lane)&1));
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp) / 'test'
    subprocess.run(['g++','-std=c++20','-Wall','-Werror','-fsanitize=undefined',
                    '-x','c++','-','-o',out],input=test,text=True,check=True)
    subprocess.run([out],check=True)
