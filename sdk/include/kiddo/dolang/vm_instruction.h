#pragma once

#include <kiddo/kiddo.h>

namespace kiddo::dolang::vm {

    class Instruction {
    public:

        /** Instruction opcodes.
         */
        enum class Opcode : uint8_t {
            #define INS(name, opcode, ...) name,
            #include "vm_instruction.inc.h"
        };

        /** Instruction Encoding Types

              (31)     24         16         8          0
            | -------- | -------- | -------- | -------- |
            |                                | opcode   | OpcodeOnly
            | int16_t             |          | opcode   | I16
            |          | reg(s1)  |          | opcode   | Reg
            | int16_t             | reg(t)   | opcode   | Reg_I16
            | uint16_t            | reg(t)   | opcode   | Reg_U16
            |          | reg(s1)  | reg(t)   | opcode   | Reg_Reg
            | reg(s2)  | reg(s1)  | int8_t   | opcode   | Reg_Reg_I8
            | reg(s2)  | reg(s1)  | reg(t)   | opcode   | Reg_Reg_Reg

         */
        enum class Encoding {
            OpcodeOnly,
            I16,
            Reg,
            Reg_U16,
            Reg_I16,
            Reg_Reg,
            Reg_Reg_I8,
            Reg_Reg_Reg
        }; 

        #define ARGS_IN_OpcodeOnly
        #define ARGS_IN_I16 int16_t imm 
        #define ARGS_IN_Reg uint8_t source
        #define ARGS_IN_Reg_U16 uint8_t target, uint16_t imm
        #define ARGS_IN_Reg_I16 uint8_t target, int16_t imm
        #define ARGS_IN_Reg_Reg uint8_t target, uint8_t source
        #define ARGS_IN_Reg_Reg_I8 int8_t imm, uint8_t source1, uint8_t source2
        #define ARGS_IN_Reg_Reg_Reg uint8_t target, uint8_t source1, uint8_t source2
        #define ARGS_OUT_OpcodeOnly opcode
        #define ARGS_OUT_I16 opcode, imm
        #define ARGS_OUT_Reg opcode, source
        #define ARGS_OUT_Reg_U16 opcode, target, imm
        #define ARGS_OUT_Reg_I16 opcode, target, imm
        #define ARGS_OUT_Reg_Reg opcode, target, source
        #define ARGS_OUT_Reg_Reg_I8 opcode, imm, source1, source2
        #define ARGS_OUT_Reg_Reg_Reg opcode, target, source1, source2

        #define INS(NAME, ENCODING, ...) \
            static constexpr Instruction NAME(ARGS_IN_ ## ENCODING) { \
                Opcode opcode = Opcode::NAME; \
                return Instruction(makeBits_ ## ENCODING(ARGS_OUT_ ## ENCODING)); \
            }
        #include "vm_instruction.inc.h"

        #undef ARGS_IN_OpcodeOnly
        #undef ARGS_IN_I16
        #undef ARGS_IN_Reg
        #undef ARGS_IN_Reg_U16
        #undef ARGS_IN_Reg_I16
        #undef ARGS_IN_Reg_Reg
        #undef ARGS_IN_Reg_Reg_I8
        #undef ARGS_IN_Reg_Reg_Reg
        #undef ARGS_OUT_OpcodeOnly
        #undef ARGS_OUT_I16
        #undef ARGS_OUT_Reg
        #undef ARGS_OUT_Reg_U16
        #undef ARGS_OUT_Reg_I16
        #undef ARGS_OUT_Reg_Reg
        #undef ARGS_OUT_Reg_Reg_I8
        #undef ARGS_OUT_Reg_Reg_Reg

        static constexpr Encoding encoding(Opcode opcode) {
            switch (opcode) {
                #define INS(NAME, ENCODING, ...) case Opcode::NAME: return Encoding::ENCODING;
                #include "vm_instruction.inc.h"
                default:
                    UNREACHABLE;
            }
            return Encoding::OpcodeOnly;
        }

        static char const * opcodeToStr(Opcode opcode) {
            switch (opcode) {
                #define INS(NAME, ENCODING, ...) case Opcode::NAME: return #NAME;
                #include "vm_instruction.inc.h"
                default:
                    UNREACHABLE;
            }
            return nullptr;
        }

        constexpr Opcode opcode() const { return static_cast<Opcode>(bits_ & 0xff); }

        constexpr uint8_t target() const {
            // TODO assert
            return static_cast<uint8_t>((bits_ >> 8) & 0xff);
        }

        constexpr uint8_t source1() const {
            // TODO assert
            return static_cast<uint8_t>((bits_ >> 16) & 0xff);
        }

        constexpr uint8_t source2() const {
            // TODO assert
            return static_cast<uint8_t>((bits_ >> 24) & 0xff);
        }

        constexpr int32_t imm_i8() const {
            // TODO assert
            return static_cast<int8_t>((bits_ >> 8) & 0xff);
        }

        constexpr int32_t imm_i16() const {
            // TODO assert
            return static_cast<int16_t>((bits_ >> 16) & 0xffff);
        }

        constexpr uint16_t imm_u16() const {
            // TODO assert
            return static_cast<uint16_t>((bits_ >> 16) & 0xffff);
        }

        Instruction() = default;

        constexpr bool operator == (Instruction const & other) const { return bits_ == other.bits_; }
        constexpr bool operator != (Instruction const & other) const { return bits_ != other.bits_; }

        friend void write(Writer & w, Instruction const & ins) {
            w << Instruction::opcodeToStr(ins.opcode());
            switch (encoding(ins.opcode())) {
                case Encoding::OpcodeOnly:
                    break;
                case Encoding::I16:
                    w << " " << ins.imm_i16();
                    break;
                case Encoding::Reg:
                    w << " " << static_cast<int>(ins.source1());
                    break;
                case Encoding::Reg_U16:
                    w << " " << static_cast<int>(ins.target()) << ", " << ins.imm_u16();
                    break;
                case Encoding::Reg_I16:
                    w << " " << static_cast<int>(ins.target()) << ", " << ins.imm_i16();
                    break;
                case Encoding::Reg_Reg:
                    w << " " << static_cast<int>(ins.target()) << ", " << static_cast<int>(ins.source1());
                    break;
                case Encoding::Reg_Reg_I8:
                    w << " " << static_cast<int>(ins.source2()) << ", " << static_cast<int>(ins.source1()) << ", " << ins.imm_i8();
                    break;
                case Encoding::Reg_Reg_Reg:
                    w << " " << static_cast<int>(ins.target()) << ", " << static_cast<int>(ins.source1()) << ", " << static_cast<int>(ins.source2());
                    break;
            }
        }

        void relocate(int32_t offset) {
            switch (encoding(opcode())) {
                case Encoding::I16:
                    ASSERT(offset >= std::numeric_limits<int16_t>::min() && offset <= std::numeric_limits<int16_t>::max());
                    bits_ = makeBits_I16(opcode(), offset);
                    break;
                case Encoding::Reg_I16:
                    ASSERT(offset >= std::numeric_limits<int16_t>::min() && offset <= std::numeric_limits<int16_t>::max());
                    bits_ = makeBits_Reg_I16(opcode(), target(), offset);
                    break;
                case Encoding::Reg_Reg_I8:
                    UNIMPLEMENTED;
                default:
                    UNIMPLEMENTED;
            }
        }

    private:

        constexpr Instruction(uint32_t bits): bits_{bits} {}


        static constexpr uint32_t makeBits_OpcodeOnly(Opcode opcode) {
            return static_cast<uint32_t>(opcode);
        }

        static constexpr uint32_t makeBits_I16(Opcode opcode, int16_t imm) {
            return (static_cast<uint32_t>(static_cast<uint16_t>(imm)) << 16) | static_cast<uint32_t>(opcode);
        }

        static constexpr uint32_t makeBits_Reg(Opcode opcode, uint8_t source) {
            return (static_cast<uint32_t>(source) << 16) | static_cast<uint32_t>(opcode);
        }

        static constexpr uint32_t makeBits_Reg_U16(Opcode opcode, uint8_t regTarget, uint16_t imm) {
            return (static_cast<uint32_t>(imm) << 16) | (static_cast<uint32_t>(regTarget) << 8) | static_cast<uint32_t>(opcode);
        }

        static constexpr uint32_t makeBits_Reg_I16(Opcode opcode, uint8_t regTarget, int16_t imm) {
            return (static_cast<uint32_t>(static_cast<uint16_t>(imm)) << 16) | (static_cast<uint32_t>(regTarget) << 8) | static_cast<uint32_t>(opcode);
        }

        static constexpr uint32_t makeBits_Reg_Reg(Opcode opcode, uint8_t regTarget, uint8_t regSource) {
            return (static_cast<uint32_t>(regSource) << 16) | (static_cast<uint32_t>(regTarget) << 8) | static_cast<uint32_t>(opcode);
        }
        
        static constexpr uint32_t makeBits_Reg_Reg_I8(Opcode opcode, int8_t imm, uint8_t regSource1, uint8_t regSource2) {
            return (static_cast<uint32_t>(regSource2) << 24) | (static_cast<uint32_t>(regSource1) << 16) | (static_cast<uint32_t>(static_cast<uint8_t>(imm)) << 8) | static_cast<uint32_t>(opcode);
        }

        static constexpr uint32_t makeBits_Reg_Reg_Reg(Opcode opcode, uint8_t regTarget, uint8_t regSource1, uint8_t regSource2) {
            return (static_cast<uint32_t>(regSource2) << 24) | (static_cast<uint32_t>(regSource1) << 16) | (static_cast<uint32_t>(regTarget) << 8) | static_cast<uint32_t>(opcode);
        }

        uint32_t bits_ = 0;
    }; // vm::Instruction
} // namespace kiddo::dolang::vm