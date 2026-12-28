#pragma once

#include <vector>

#include <kiddo/dolang/vm_instruction.h>

namespace kiddo::dolang2::vm {

        class VM;

    /** Function code. 
     
        Each function represents a sequence of instructions and the associated metadata required at runtime, which is currently only the number of registers and their types necessary for the garbage collector.

        The function's frame starts with its arguments, laid out by the caller using the dolang calling convention. The number of slots they occupy is part of the function metadata, as it cannot be inferred from the instructions (an argument the function never reads still occupies its slots) and the VM needs it to copy the arguments when the function's frame does not fit in the current register file.
     */
    class Function {
    public:

        Instruction const * address() const { return instructions_.data(); }

        uint32_t numInstructions() const { return instructions_.size(); }

        uint32_t numRegisters() const { return numRegisters_; }

        void addRegisters(uint32_t num) {
            numRegisters_ += num;
        }

        /** Returns the number of slots occupied by the function's arguments, which are at the beginning of its frame.
         */
        uint32_t numArgSlots() const { return numArgSlots_; }

        Function(uint32_t numArgSlots):
            numArgSlots_{numArgSlots},
            numRegisters_{numArgSlots} {
        }

        /** Creates a function whose arguments occupy the given number of slots.

            NOTE use parentheses, i.e. Function(2, { ... }), as with braces the initializer list constructor would be preferred.
         */
        Function(uint32_t numArgSlots, std::initializer_list<Instruction> instructions):
            instructions_{instructions},
            numArgSlots_{numArgSlots}
        {
            // TODO this is a quick hack for now
            numRegisters_ = computeNumRegisters();
        }

        Function(Function && other):
            instructions_{std::move(other.instructions_)},
            numRegisters_{other.numRegisters_},
            numArgSlots_{other.numArgSlots_} {
        }

        void addInstruction(Instruction ins) {
            instructions_.push_back(ins);
        }

        /** Two functions are equal if they have the same instructions and metadata. Used mostly in tests to compare compiled functions against the expected ones.
         */
        bool operator == (Function const & other) const {
            return numArgSlots_ == other.numArgSlots_ && numRegisters_ == other.numRegisters_ && instructions_ == other.instructions_;
        }

        bool operator != (Function const & other) const { return ! (*this == other); }

        /** Writes the function metadata followed by its instructions, one per line.
         */
        friend void write(Writer & w, Function const & f) {
            w << "args: " << f.numArgSlots_ << ", registers: " << f.numRegisters_;
            for (Instruction const & ins : f.instructions_)
                w << "\n    " << ins;
        }

    private:

        /** Returns the number of register slots used by the function.

            This is one past the last slot accessed by any instruction, taking into account 64bit values (which occupy two slots) and extended registers accessed by the LOAD_EXT and STORE_EXT instructions.

            Call return values are counted as a single slot, as their width is not known from the call instruction. Wider return values are accounted for by the instructions that use them, so this undercounts only when a wide return value is never used.

            TODO eventually the compiler will generate this information together with the rest of the function metadata.
         */
        uint32_t computeNumRegisters() const;

        std::vector<Instruction> instructions_;
        uint32_t numRegisters_ = 0;
        uint32_t numArgSlots_ = 0;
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

            NOTE this is specialized inside vm.h where the VM class internals required for the implementation are avilable. 
         */
        template<size_t I, typename... Ts>
        struct ArgOffset;

        /** Native call wrapper implementation. 

            NOTE this is specialized inside vm.h where the VM class internals required for the implementation are avilable. 
         */
        template<typename RET, typename... ARGS, size_t... I>
        static void wrapperImpl(VM & vm, uint32_t retIndex, RET (*func)(ARGS...), uint32_t argIndex, std::index_sequence<I...>);
    }; 

    /** Whole program code.

        The program is simply a collection of functions and a constant pool, together with its type metadata for the garbage collector. 
     */
    class Program {
    public:

        Program() = default;

        Program(Program && other):
            functions_{std::move(other.functions_)},
            nativeFunctions_{std::move(other.nativeFunctions_)},
            numGlobalSlots_{other.numGlobalSlots_} {
        }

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

        /** Returns the number of global slots required by the program. 
         
            TODO eventually this is constructed from the global variables metadata (type map required for the GC). 
         */
        uint32_t numGlobalSlots() const {
            return numGlobalSlots_;
        }

        // TODO remove this and replace with proper global variable metadata.
        void addGlobalSlots(uint32_t num) {
            numGlobalSlots_ += num;
        }

        Program & operator << (Function function) {
            functions_.emplace_back(std::move(function));
            return *this;
        }

        Program & operator << (NativeFunction nativeFunction) {
            nativeFunctions_.emplace_back(std::move(nativeFunction));
            return *this;
        }

    private:
        std::vector<Function> functions_;
        std::vector<NativeFunction> nativeFunctions_;
        uint32_t numGlobalSlots_ = 0;
    };


} // namespace kiddo::dolang2::vm