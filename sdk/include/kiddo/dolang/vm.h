#pragma once

#include <cmath>

#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang::vm {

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
            RegisterFile & operator = (RegisterFile const &) = delete;

            ~RegisterFile() {
                delete[] slots_;
            }

            uint32_t * begin() const { return slots_; }
            uint32_t * end() const { return slots_ + numSlots_; }
            uint32_t numSlots() const { return numSlots_; }


            /** Returns the number of available slots in the regfile from the given register ptr.

                The pointer must be within the register file, or one past its end (in which case there are no available slots).
             */
            uint32_t availableSlotsFrom(uint32_t * regPtr) {
                ASSERT(regPtr >= begin() && regPtr <= end());
                return end() - regPtr;
            }

            RegisterFile * parent() { return parent_; }

            void setParent(RegisterFile * parent) { parent_ = parent; }

        private:
            uint32_t * slots_;

            uint32_t numSlots_;
            RegisterFile * parent_ = 0;
        }; 

        /** Creates a VM bound to the given program.

            The program must outlive the VM. The global pool is allocated (and zero initialized) here, so global values persist across multiple run() calls.
         */
        explicit VM(Program const & program):
            program_{& program},
            registers_{new RegisterFile{NUM_REGISTERS}},
            gp_{new uint32_t[program.numGlobalSlots()]()} {
            // TODO set cp_ once the program has a constant pool
        }

        /** Runs the static initializer of the program.

            This function should be called before running any other code to ensure that all global variables are properly initialized.
         */
        void runStaticInitializer() {
            Function const * f = program_->staticInitializer();
            if (f != nullptr)
                runFunction(f, registers_->begin(), nullptr);
        }

        VM(Program &&) = delete;
        VM(VM const &) = delete;
        VM & operator = (VM const &) = delete;

        ~VM() {
            ASSERT(callStack_.empty());
            // globals and registers belong to us, rest belongs to the program
            while (registers_ != nullptr) {
                RegisterFile * x = registers_;
                registers_ = x->parent();
                delete x;
            }
            if (cachedRegisters_ != nullptr)
                delete cachedRegisters_;
            delete [] gp_;
        }

        Program const & program() const { return *program_; }

        /** Runs the given program function with the given arguments and returns its result.

            This is the reverse of the native function call: the arguments are laid out in the register file using the dolang calling convention, the function is executed until it returns and its return value is returned to the caller.

            The call is reentrant, i.e. it can be used from a native function called by the VM. In that case the new frame starts right after the registers of the currently executing function and the complete state of the VM (function, register file, pc, bp and return register) is saved on the call stack and restored when the called function returns. If there is not enough space for the arguments after the current function's frame, the new frame starts in a fresh register file straight away and the arguments are written there.

            NOTE the RET and ARGS types must match the function signature, which is not checked as functions do not carry signature metadata yet.
         */
        template<typename RET = void, typename... ARGS>
        RET run(uint32_t functionIndex, ARGS... args) {
            Function const * f = program_->function(functionIndex);
            // when called from a native function the new frame starts right after the current function's frame
            uint32_t * base = (function_ == nullptr) ? registers_->begin() : bp_ + function_->numRegisters();
            // if the frame does not fit, start it in a new register file straight away so that the arguments do not have to be copied. We need to do this here because the runFunction() call below will icorrectly attribute the curent function to the new register file (since it assumes it is the single place where register files are pushed and popped) 
            bool newRegisterFile = registers_->availableSlotsFrom(base) < f->numRegisters();
            if (newRegisterFile) {
                pushNewRegisterFile();
                base = registers_->begin();
            }
            // copy the arguments into the register file
            [[maybe_unused]] uint32_t * argPtr = base;
            ((*reinterpret_cast<Aliased<ARGS> *>(argPtr) = args, argPtr += sizeInSlots<ARGS>()), ...);
            // enter the function and execute it until it returns to the current call stack depth, which restores the VM state from before the call
            if constexpr (std::is_void_v<RET>) {
                runFunction(f, base, nullptr);
                if (newRegisterFile)
                    popRegisterFile();
            } else {
                uint32_t result[sizeInSlots<RET>()];
                runFunction(f, base, result);
                if (newRegisterFile)
                    popRegisterFile();
                return *reinterpret_cast<Aliased<RET> *>(result);
            }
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

        /** Enters the function and executes it until it returns.

            Saves the current state on the call stack so that it is restored after the function returns.
         */
        void runFunction(Function const * f, uint32_t * bp, uint32_t * returnValue) {
            size_t exitDepth = callStack_.size();
            enterFunction(f, bp, returnValue);
            loop(exitDepth);
            ASSERT(callStack_.size() == exitDepth);
        }

        /** Enters given function whose frame (starting with the arguments) begins at the given bp and whose return value will be stored at returnValue.

            The current state is pushed on the call stack.
         */
        void enterFunction(Function const * f, uint32_t * bp, uint32_t * returnValue) {
            callStack_.emplace_back(FunctionContext{*this});
            function_ = f;
            pc_ = function_->address();
            bp_ = bp;
            rr_ = returnValue;
            // if the frame does not fit, continue in a new register file
            uint32_t available = registers_->availableSlotsFrom(bp_);
            if (available < function_->numRegisters()) {
                pushNewRegisterFile();
                // copy the arguments from the previous context's register file to the new one. We do not know how many slots they occupy, but they were written by the caller so they must be within the old register file and copying its remainder is enough. This always fits as the remainder is smaller than the function's frame
                memcpy(registers_->begin(), bp_, available * sizeof(uint32_t));
                bp_ = registers_->begin();
            }
            // the whole frame must fit in a fresh register file
            ASSERT(function_->numRegisters() <= NUM_REGISTERS);
        }

        /** Pushes a new register file (the cached one if available) on top of the register files stack.
         */
        void pushNewRegisterFile() {
            RegisterFile * rf = cachedRegisters_ != nullptr ? cachedRegisters_ : new RegisterFile{NUM_REGISTERS};
            cachedRegisters_ = nullptr;
            rf->setParent(registers_);
            registers_ = rf;
        }

        /** Pops the top register file, keeping it as the cached one if there is none, deleting it otherwise.
         */
        void popRegisterFile() {
            RegisterFile * rf = registers_;
            ASSERT(rf->parent() != nullptr);
            registers_ = rf->parent();
            if (cachedRegisters_ == nullptr) {
                rf->setParent(nullptr);
                cachedRegisters_ = rf;
            } else {
                delete rf;
            }
        }

        /** Leaves the current function, restoring the state saved by enterFunction().
         */
        void leaveFunction() {
            ASSERT(function_ != nullptr);
            ASSERT(!callStack_.empty());
            FunctionContext const & ctx = callStack_.back();
            // if the function we are leaving created a new register file, pop it to get back to the caller's one
            if (ctx.registers != registers_) {
                ASSERT(registers_->parent() == ctx.registers);
                popRegisterFile();
            }
            function_ = ctx.function;
            pc_ = ctx.pc;
            bp_ = ctx.bp;
            rr_ = ctx.rr;
            callStack_.pop_back();
        }

        /** Interpreter main loop.

            Executes instructions until a function returns and the call stack drops to the given exit depth, i.e. until the function entered by run() returns.
         */
        void loop(size_t exitDepth) {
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
        
        RegisterFile * cachedRegisters_ = nullptr;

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


    }; // vm::VM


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

} // namespace kiddo::dolang::vm

