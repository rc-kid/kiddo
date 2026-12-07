#pragma once

#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang {

    /** View of a value of type T stored in the VM's uint32_t slots (registers, globals, constants).

        The slots are reinterpreted as other types (int32_t, uint64_t, floats, object pointers...), which would violate C++ strict aliasing rules and could be miscompiled. The may_alias attribute tells the compiler that accesses through this type may alias anything, so values are always reloaded. Packed + aligned(4) lowers the alignment requirement to that of a slot, because 64bit values in slots are only 4-byte aligned.
     */
    template<typename T>
    struct __attribute__((may_alias, packed, aligned(4))) Aliased {
        static_assert(std::is_trivially_copyable_v<T>, "VM slots can only hold trivially copyable values");

        T value;

        operator T() const { return value; }

        Aliased & operator = (T v) { value = v; return *this; }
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

            RegisterFile(RegisterFile const &) = delete;

            ~RegisterFile() {
                delete[] slots_;
            }

            uint32_t * begin() const { return slots_; }
            uint32_t * end() const { return slots_ + numSlots_; }
            uint32_t numSlots() const { return numSlots_; }


            /** Returns the number of available slots in the regfile from the given register ptr.
             */
            uint32_t availableSlotsFrom(uint32_t * regPtr) {
                return end() - regPtr;
            }

            RegisterFile * parent() { return parent_; }

        private:
            uint32_t * slots_;

            uint32_t numSlots_;
            RegisterFile * parent_ = 0;
        }; 

        VM() {}

        ~VM() {
            // globals and registers belong to us, rest belongs to the program
            while (registers_ != nullptr) {
                RegisterFile * x = registers_;
                registers_ = x->parent();
                delete x;
            }
            delete [] gp_;
        }

        void run(Program const * program, uint32_t functionIndex = 0) {
            ASSERT(program_ == nullptr);
            program_ = program;
            // reset the register file
            resetRegisters();
            bp_ = registers_->begin();
            // initialize the global pool
            ASSERT(gp_ == nullptr);
            gp_ = new uint32_t[program_->numGlobalSlots()];
            // and enter the main function with no arguments and no return value
            enterFunction(program_->function(functionIndex), 0, nullptr);

            loop();
        }

        // TODO move those inside, and make the outside interface do the long reads through absolute reg numbers? 

        /** Returns current frame register at given offset converted to the specified type.
         */
        template<typename T>
        Aliased<T> & r(uint32_t offset) { return * reinterpret_cast<Aliased<T> *>(bp_ + offset); }

        template<typename T>
        Aliased<T> const & r(uint32_t offset) const { return * reinterpret_cast<Aliased<T> const *>(bp_ + offset); }

        /** Returns the global pool at given offset converted to the specified type. 
         */
        template<typename T>
        Aliased<T> & gp(uint32_t offset) { return * reinterpret_cast<Aliased<T> *>(gp_ + offset); }

        template<typename T>
        Aliased<T> const & gp(uint32_t offset) const { return * reinterpret_cast<Aliased<T> const *>(gp_ + offset); }

        /** Returns constant pool at given offset converted to the specified type.
         */
        template<typename T>
        Aliased<T> const & cp(uint32_t offset) const { return * reinterpret_cast<Aliased<T> const *>(cp_ + offset); }

        /** Returns the size of given type in the VM slots (each slot is uint32_t, and therefore 4 bytes long).
          */
        template<typename T>
        static constexpr uint32_t sizeInSlots() {
            return (sizeof(T) + sizeof(uint32_t) - 1) / sizeof(uint32_t);
        }

    private:

        class FunctionContext {
        public:
            FunctionContext(VM & vm):
                function{vm.function_},
                registers{vm.registers_},
                pc{vm.pc_},
                bp{vm.bp_},
                rr{vm.rr_} {
            }
            Function const * function;
            RegisterFile * registers;
            Instruction const * pc;
            uint32_t * bp;
            uint32_t * rr;
        };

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

        void enterFunction(Function const * f, uint32_t argStart, uint32_t * returnValue) {
            if (function_ != nullptr)
                callStack_.emplace_back(FunctionContext{*this});
            function_ = f;
            pc_ = function_->address();
            bp_ = bp_ + argStart;
            rr_ = returnValue;
            // TODO this needs to change, we might have to create new registers file and copy the arguments over
            if (registers_->availableSlotsFrom(bp_ + argStart) < function_->numRegisters()) {
                UNIMPLEMENTED;
            }
        }

        void leaveFunction() {
            ASSERT(function_ != nullptr);
            ASSERT(!callStack_.empty());
            FunctionContext const & ctx = callStack_.back();
            function_ = ctx.function;
            registers_ = ctx.registers;
            pc_ = ctx.pc;
            bp_ = ctx.bp;
            rr_ = ctx.rr;
            // TODO also ensure that the same registers file is used
            callStack_.pop_back();
        }

        /** Interpreter main loop 
         */
        void loop() {
            while (true) {
                Instruction ins = *(pc_++);
                //LOG(LL_INFO, ins);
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

        /** Open function contexts. 
         
            NOTE currently this is just vector, but might be better to create own representation. 
         */
        std::vector<FunctionContext> callStack_;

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

        /** Globals pool.
         */
        uint32_t * gp_ = nullptr;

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

