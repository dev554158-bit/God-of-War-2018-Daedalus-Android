// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "shader_recompiler/ir/ir_emitter.h"
#include "shader_recompiler/ir/program.h"
#include "shader_recompiler/tlou2_gpu.h"

namespace Shader::Tlou2 {
// Must run before resource discovery. A dead descriptor must not be fetched.
inline unsigned FoldFogReads(IR::Program& program) {
    if (!FogShader(program.info.pgm_hash) || !Enabled()) return 0;
    unsigned count = 0;
    for (auto* block : program.blocks) {
        for (auto& inst : block->Instructions()) {
            const auto op = inst.GetOpcode();
            if (op != IR::Opcode::LoadBufferU32 && op != IR::Opcode::LoadBufferF32 &&
                op != IR::Opcode::LoadBufferFormatF32) continue;
            IR::IREmitter ir{*block, IR::Block::InstructionList::s_iterator_to(inst)};
            const auto bits = ir.Imm32(FullDepth);
            if (op == IR::Opcode::LoadBufferU32) {
                inst.ReplaceUsesWith(bits);
            } else {
                const auto scalar = ir.BitCast<IR::F32>(bits);
                if (op == IR::Opcode::LoadBufferF32) {
                    inst.ReplaceUsesWith(scalar);
                } else {
                    const auto zero = ir.Imm32(0.f);
                    inst.ReplaceUsesWith(ir.CompositeConstruct(scalar, zero, zero, zero));
                }
            }
            ++count;
        }
    }
    return count;
}
} // namespace Shader::Tlou2
