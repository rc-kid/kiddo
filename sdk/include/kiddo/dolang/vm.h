#pragma once

#include <kiddo/dolang/vm_instruction.h>

namespace kiddo::dolang {

    /** Function code. 
     
        Each function represents a sequence of instructions and the associated metadata required at runtime, which is currently only the number of registers and their types necessary for the garbage collector.
     */
    class Function {
    public:

        Instruction const * address() const { return instructions_.data(); }

        uint32_t numInstructions() const { return instructions_.size(); }

        uint32_t numRegisters() const { return numRegisters_; }

        Function(std::initializer_list<Instruction> instructions):
            instructions_{instructions} 
        {
            numRegisters_ = getLargestRegister();
        }

        Function(Function && other):
            instructions_{std::move(other.instructions_)},
            numRegisters_{other.numRegisters_} {
        }

    private:

        uint32_t getLargestRegister() const {
            int32_t largest = -1;
            for (Instruction const & ins : instructions_) {
                switch (Instruction::encoding(ins.opcode())) {
                    case Instruction::Encoding::OpcodeOnly:
                        break;
                    case Instruction::Encoding::Reg_U16:
                    case Instruction::Encoding::Reg_I16:
                        if (ins.target() > largest)
                            largest = ins.target();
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

        std::vector<Instruction> instructions_;
        uint32_t numRegisters_ = 0;
    }; 

    /** Whole program code.

        The program is simply a collection of functions and a constant pool, together with its type metadata for the garbage collector. 
     */
    class Program {
    public:

        Function const * function(uint32_t index) const {
            ASSERT(index < functions_.size());
            return & functions_[index];
        }

        uint32_t numFunctions() const { return functions_.size(); }

        Program(Function function) {
            functions_.push_back(std::move(function));
        }

    private:
        std::vector<Function> functions_;
    };

    /** doLang virtual machine.
     
        
        
        - I need for every function to also have a stack map that tells me what types the registers have for the GC. 
        - kinda also figure out how it works
     */
    class VM {
    public:

        static constexpr uint32_t NUM_REGISTERS = 1024;

        class RegisterFile {
        public:
            RegisterFile(uint32_t numSlots, RegisterFile * parent = nullptr) : 
                slots_(new uint32_t[numSlots]), 
                numSlots_(numSlots), 
                parent_(parent) {
            }

            ~RegisterFile() {
                delete[] slots_;
            }

            uint32_t * begin() const { return slots_; }
            uint32_t * end() const { return slots_ + numSlots_; }
            uint32_t size() const { return numSlots_; }

            RegisterFile * parent() { return parent_; }

        private:
            uint32_t * slots_;

            uint32_t numSlots_;
            RegisterFile * parent_ = 0;
        }; 



        VM() {}

        ~VM() {
            while (registers_ != nullptr) {
                RegisterFile * x = registers_;
                registers_ = x->parent();
                delete x;
            }
        }

        void run(Program const * program, uint32_t functionIndex = 0) {
            ASSERT(program_ == nullptr);
            program_ = program;
            // reset the register file
            resetRegisters();
            // start executing the first function, which has to return void and take no arguments itself
            function_ = program_->function(functionIndex);
            pc_ = function_->address();
            bp_ = registers_->begin();
            sp_ = bp_ + function_->numRegisters();
            ASSERT(function_->numRegisters() <= NUM_REGISTERS);

            loop();
        }

        template<typename T>
        T const & getRegister(uint32_t offset) { 
            RegisterFile * rf = registers_;
            while (true) {
                ASSERT(rf != nullptr);
                if (offset < rf->size())
                    return * reinterpret_cast<T *>(rf->begin() + offset);
                offset -= rf->size();
                rf = rf->parent();
            }
        }

    private:

        void resetRegisters() {
            if (registers_ == nullptr) {
                registers_ = new RegisterFile{NUM_REGISTERS};
            } else {
                while (registers_->parent() != nullptr) {
                    RegisterFile * x = registers_;
                    registers_ = x->parent();
                    delete x;
                }
            }
            ASSERT(registers_ != nullptr);
            ASSERT(registers_->parent() == nullptr);
        }

        /** Interpreter main loop 
         */
        void loop() {
            while (true) {
                Instruction ins = *(pc_++);
                switch (ins.opcode()) {
                    #define INS(NAME, ENCODING, ...) case Instruction::Opcode::NAME: { __VA_ARGS__ } break;
                    #include "vm_instruction.inc.h"
                    default:
                        UNREACHABLE; 
                }
            }
        loopExit:
            // TODO handle exit
            return;
        }

        Program const * program_ = nullptr;
        Function const * function_ = nullptr;

        /** The top register file.
         */
        RegisterFile * registers_ = nullptr;

        /** Returns current frame register at given offset converted to the specified type.
         */
        template<typename T>
        T & r(uint8_t offset) { return * reinterpret_cast<T *>(bp_ + offset); }

        /** Returns constant pool at given offset converted to the specified type.
         */
        template<typename T>
        T & cp(uint8_t offset) { return * reinterpret_cast<T *>(cp_ + offset); }


        /** Program counter,
         */
        Instruction const * pc_ = nullptr;

        /** Base pointer for the stack (beginning of current function's stack frame). 
         
            The stack frame contains the function's arguments first, which are already loaded by the caller and can be followed by arbitrary number of local variables and temporary values. 
         */
        uint32_t * bp_ = nullptr;

        /** End of the stack, where call arguments are stored by the callers.
         */
        uint32_t * sp_ = nullptr;

        /** Constant pool. 
         */
        uint32_t * cp_ = nullptr;

        /** Return register where the function should return its result.
         */
        uint32_t * rr_ = nullptr;


    }; // dolang::VM

} // namespace kiddo::dolang

