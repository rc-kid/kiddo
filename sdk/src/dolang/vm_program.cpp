#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang {

    // TODO this does nottake into account if the largest slot is 64 bits long, which would require 2 slots instead.
    uint32_t Function::getLargestRegister() const {
        int32_t largest = -1;
        for (Instruction const & ins : instructions_) {
            switch (Instruction::encoding(ins.opcode())) {
                case Instruction::Encoding::OpcodeOnly:
                case Instruction::Encoding::I16:
                    break;
                case Instruction::Encoding::Reg:
                    if (ins.source1() > largest)
                        largest = ins.source1();
                    break;
                case Instruction::Encoding::Reg_U16:
                case Instruction::Encoding::Reg_I16:
                    if (ins.target() > largest)
                        largest = ins.target();
                    break;
                case Instruction::Encoding::Reg_Reg:
                    if (ins.target() > largest)
                        largest = ins.target();
                    if (ins.source1() > largest)
                        largest = ins.source1();
                    break;
                case Instruction::Encoding::Reg_Reg_I8:
                    if (ins.source1() > largest)
                        largest = ins.source1();
                    if (ins.source2() > largest)
                        largest = ins.source2();
                    break;
                case Instruction::Encoding::Reg_Reg_Reg:
                    if (ins.target() > largest) 
                        largest = ins.target();
                    if (ins.source1() > largest) 
                        largest = ins.source1();
                    if (ins.source2() > largest) 
                        largest = ins.source2();
                    break;
                default:
                    UNREACHABLE;
            }
        }
        return largest + 1;
    }


} //namespace kiddo::dolang