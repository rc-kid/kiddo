#pragma once

#include <kiddo/dolang/vm_instruction.h>

namespace kiddo::dolang {

    class VM;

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

    /** Native function entry.
     
        Also defines a native function call wrappers. 
     */
    class NativeFunction {
    public:

        using Wrapper = void (*)(VM &, uint32_t, void *, uint32_t);

        template<typename RET, typename ... ARGS>
        NativeFunction(RET (*func)(ARGS...)):
            funcPtr_{reinterpret_cast<void *>(func)},
            wrapper_{& wrapper<RET, ARGS...>} {
        }

        void * funcPtr() const { return funcPtr_; }
        Wrapper wrapper() const { return wrapper_; }

        void call(VM & vm, uint32_t retIndex, void * func, uint32_t argIndex) const {
            wrapper_(vm, retIndex, func, argIndex);
        }

    private:

        void * funcPtr_ = nullptr;
        Wrapper wrapper_ = nullptr;

        /** Wrapper for calling native functions. 
         
            Templated by the return type and the argument types of the native function. Takes the running VM, the index of start of the arguments in the register file, the indes of the return register and the function pointer itself. 

            The wrapper reads the arguments from the register file, advancing the argIndex (note that based on the size of the arguments, the register file advances accordingly), then calls the native function with those argument values and then stores there return value in the return register, unless it is void).
         */
        template<typename RET, typename... ARGS>
        static void wrapper(VM & vm, uint32_t retIndex, void * func, uint32_t argIndex) {
            wrapperImpl(
                vm,
                retIndex,
                reinterpret_cast<RET (*)(ARGS...)>(func),
                argIndex,
                std::index_sequence_for<ARGS...>{}
            );
        }   

        /** Calculates the offset of the given argument in the register file based on types of all arguments. 
         
            Works by the base case with first argument being always index 0 and the subsequent arguments recursively by adding the sizes of previous arguments to the offset. The returned offset is offset in slots, not bytes (each slot is 4 bytes).
         */
        template<size_t I, typename... Ts>
        struct ArgOffset;

        /** Native call wrapper implementation. 
         */
        template<typename RET, typename... ARGS, size_t... I>
        static void wrapperImpl(VM & vm, uint32_t retIndex, RET (*func)(ARGS...), uint32_t argIndex, std::index_sequence<I...>);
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

        NativeFunction const & nativeFunction(uint32_t index) const {
            ASSERT(index < nativeFunctions_.size());
            return nativeFunctions_[index];
        }

        uint32_t numNativeFunctions() const { return nativeFunctions_.size(); }

        Program(Function function) {
            functions_.push_back(std::move(function));
        }

        Program & operator << (Function function) {
            functions_.push_back(std::move(function));
            return *this;
        }

        Program & operator << (NativeFunction nativeFunction) {
            nativeFunctions_.push_back(std::move(nativeFunction));
            return *this;
        }

    private:
        std::vector<Function> functions_;
        std::vector<NativeFunction> nativeFunctions_;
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

        /** Returns current frame register at given offset converted to the specified type.
         */
        template<typename T>
        T & r(uint8_t offset) { return * reinterpret_cast<T *>(bp_ + offset); }

        template<typename T>
        T const & r(uint8_t offset) const { return * reinterpret_cast<T const *>(bp_ + offset); }


        /** Returns constant pool at given offset converted to the specified type.
         */
        template<typename T>
        T const & cp(uint8_t offset) const { return * reinterpret_cast<T const *>(cp_ + offset); }


        /** Returns the size of given type in the VM slots (each slot is uint32_t, and therefore 4 bytes long).
          */
        template<typename T>
        static constexpr uint32_t sizeInSlots() {
            return (sizeof(T) + sizeof(uint32_t) - 1) / sizeof(uint32_t);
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


    template<typename T, typename... Ts>
    struct NativeFunction::ArgOffset<0, T, Ts...> {
        static constexpr uint32_t value = 0;
    };


    template<size_t I, typename T, typename... Ts>
    struct NativeFunction::ArgOffset<I, T, Ts...> {
        static constexpr uint32_t value =
            VM::sizeInSlots<T>() + ArgOffset<I - 1, Ts...>::value;
    };

    /** Native call wrapper implementation. 
     */
    template<typename RET, typename... ARGS, size_t... I>
    inline void NativeFunction::wrapperImpl(VM & vm, uint32_t retIndex, RET (*func)(ARGS...), uint32_t argIndex, std::index_sequence<I...>) {
        if constexpr (std::is_void_v<RET>) {
            func(
                vm.r<ARGS>(
                    argIndex + ArgOffset<I, ARGS...>::value
                )...
            );
        } else {
            RET ret = func(
                vm.r<ARGS>(
                    argIndex + ArgOffset<I, ARGS...>::value
                )...
            );
            vm.r<RET>(retIndex) = ret;
        }
    }

} // namespace kiddo::dolang

