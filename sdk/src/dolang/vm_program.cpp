#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang {

    namespace {

        /** Returns the width (in slots) of the register operands of the given instruction.

            All register operands of an instruction have the same width. The exception is the call target (the return value), whose width is not known from the instruction alone and is counted as a single slot (see Function::computeNumRegisters()).
         */
        uint32_t registerOperandSlots(Instruction::Opcode opcode) {
            switch (opcode) {
                case Instruction::Opcode::RET64:
                case Instruction::Opcode::BREQ64:
                case Instruction::Opcode::BRNE64:
                case Instruction::Opcode::LOAD_CONST64:
                case Instruction::Opcode::LOAD_GLOBAL64:
                case Instruction::Opcode::STORE_GLOBAL64:
                case Instruction::Opcode::LOAD_EXT64:
                case Instruction::Opcode::STORE_EXT64:
                    return 2;
                default:
                    return 1;
            }
        }

    } // anonymous namespace

    uint32_t Function::computeNumRegisters() const {
        uint32_t result = 0;
        for (Instruction const & ins : instructions_) {
            Instruction::Opcode opcode = ins.opcode();
            uint32_t slots = registerOperandSlots(opcode);
            auto use = [&](uint32_t reg, uint32_t regSlots) {
                if (reg + regSlots > result)
                    result = reg + regSlots;
            };
            switch (Instruction::encoding(opcode)) {
                case Instruction::Encoding::OpcodeOnly:
                case Instruction::Encoding::I16:
                    break;
                case Instruction::Encoding::Reg:
                    use(ins.source1(), slots);
                    break;
                case Instruction::Encoding::Reg_U16:
                    use(ins.target(), slots);
                    // the immediate of the extended loads & stores is a register index too
                    switch (opcode) {
                        case Instruction::Opcode::LOAD_EXT32:
                        case Instruction::Opcode::LOAD_EXT64:
                        case Instruction::Opcode::STORE_EXT32:
                        case Instruction::Opcode::STORE_EXT64:
                            use(ins.imm_u16(), slots);
                            break;
                        default:
                            break;
                    }
                    break;
                case Instruction::Encoding::Reg_I16:
                    use(ins.target(), slots);
                    break;
                case Instruction::Encoding::Reg_Reg:
                    use(ins.target(), slots);
                    use(ins.source1(), slots);
                    break;
                case Instruction::Encoding::Reg_Reg_I8:
                    use(ins.source1(), slots);
                    use(ins.source2(), slots);
                    break;
                case Instruction::Encoding::Reg_Reg_Reg:
                    // NOTE the width of a call target (the return value) is not known here and is counted as a single slot. A wider return value is accounted for by the instructions that later use it, so this only undercounts when the return value is never used. Once the compiler generates the register metadata itself, this will go away.
                    use(ins.target(), slots);
                    use(ins.source1(), slots);
                    use(ins.source2(), slots);
                    break;
                default:
                    UNREACHABLE;
            }
        }
        return result;
    }


} //namespace kiddo::dolang