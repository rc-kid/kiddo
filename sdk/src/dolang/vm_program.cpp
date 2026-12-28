#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang2::vm {


    uint32_t Function::computeNumRegisters() const {
        uint32_t result = 0;
        for (Instruction const & ins : instructions_) {
            Instruction::Opcode opcode = ins.opcode();
            auto use = [&](uint32_t reg) {
                if (reg + 1 > result)
                    result = reg + 1;
            };
            switch (Instruction::encoding(opcode)) {
                case Instruction::Encoding::OpcodeOnly:
                case Instruction::Encoding::I16:
                    break;
                case Instruction::Encoding::Reg:
                    use(ins.source1());
                    break;
                case Instruction::Encoding::Reg_U16:
                    use(ins.target());
                    // the immediate of the extended loads & stores is a register index too
                    switch (opcode) {
                        case Instruction::Opcode::LOAD_EXT:
                        case Instruction::Opcode::STORE_EXT:
                            use(ins.imm_u16());
                            break;
                        default:
                            break;
                    }
                    break;
                case Instruction::Encoding::Reg_I16:
                    use(ins.target());
                    break;
                case Instruction::Encoding::Reg_Reg:
                    use(ins.target());
                    use(ins.source1());
                    break;
                case Instruction::Encoding::Reg_Reg_I8:
                    use(ins.source1());
                    use(ins.source2());
                    break;
                case Instruction::Encoding::Reg_Reg_Reg:
                    // NOTE the width of a call target (the return value) is not known here and is counted as a single slot. A wider return value is accounted for by the instructions that later use it, so this only undercounts when the return value is never used. Once the compiler generates the register metadata itself, this will go away.
                    use(ins.target());
                    use(ins.source1());
                    use(ins.source2());
                    break;
                default:
                    UNREACHABLE;
            }
        }
        return result;
    }


} // namespace kiddo::dolang2::vm