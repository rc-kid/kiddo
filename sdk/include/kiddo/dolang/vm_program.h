#pragma once

#include <vector>

#include <kiddo/dolang/vm_instruction.h>

namespace kiddo::dolang::vm {

        class VM;

    /** Function code. 
     
        Each function represents a sequence of instructions and the associated metadata required at runtime, which is currently only the number of registers and their types necessary for the garbage collector.

        The function's frame starts with its arguments, laid out by the caller using the dolang calling convention. The VM does not need to know how many slots they occupy, the compiler makes sure they are included in the number of registers.
     */
    class Function {
    public:

        Instruction const * address() const { return instructions_.data(); }

        uint32_t numInstructions() const { return instructions_.size(); }

        uint32_t numRegisters() const { return numRegisters_; }

        /** Updates the number of registers used by the function.
         
            This number includes the registers used for arguments, which appear as local variables.
         */
        void updateNumRegisters(uint32_t num) {
            if (numRegisters_ < num)
                numRegisters_ = num;
        }

        /** Creates an empty function with no registers.
         */
        Function() = default;

        /** Creates a function with the given instructions.

            NOTE the number of registers is computed from the instructions, so trailing arguments that are never accessed are not included.
         */
        Function(std::initializer_list<Instruction> instructions):
            instructions_{instructions}
        {
            // TODO this is a quick hack for now
            numRegisters_ = computeNumRegisters();
        }

        Function(Function && other):
            instructions_{std::move(other.instructions_)},
            numRegisters_{other.numRegisters_} 
        {
            // shrink the instructions to fit to conserve memory footprint
            instructions_.shrink_to_fit();
        }

        Function & operator = (Function && other) {
            if (& other == this)
                return *this;
            instructions_ = std::move(other.instructions_);
            numRegisters_ = other.numRegisters_;
            return *this;
        }

        void addInstruction(Instruction ins) {
            instructions_.push_back(ins);
        }

        /** Two functions are equal if they have the same instructions and metadata. Used mostly in tests to compare compiled functions against the expected ones.
         */
        bool operator == (Function const & other) const {
            return numRegisters_ == other.numRegisters_ && instructions_ == other.instructions_;
        }

        bool operator != (Function const & other) const { return ! (*this == other); }

        Instruction & at(uint32_t index) {
            ASSERT(index < instructions_.size());
            return instructions_[index];
        }

        /** Writes the function metadata followed by its instructions, one per line.
         */
        friend void write(Writer & w, Function const & f) {
            w << "registers: " << f.numRegisters_;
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

        Program() {
            // make sure the default static initiakizer is a valid function that does nothing
            staticInitializer_.addInstruction(Instruction::RET());
        }

        Program(Program && other):
            functions_{std::move(other.functions_)},
            nativeFunctions_{std::move(other.nativeFunctions_)},
            staticInitializer_{std::move(other.staticInitializer_)},
            numGlobalSlots_{other.numGlobalSlots_} 
        {
            // shrink the vectors to fit to conserve memory footprint
            functions_.shrink_to_fit();
            nativeFunctions_.shrink_to_fit();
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

        void setFunction(uint32_t index, Function function) {
            ASSERT(index < functions_.size());
            functions_[index] = std::move(function);
        }

        uint32_t addFunction(Function function) {
            functions_.emplace_back(std::move(function));
            return functions_.size() - 1;
        }

        // TODO delete this - use addFunction above
        Program & operator << (Function function) {
            functions_.emplace_back(std::move(function));
            return *this;
        }

        // TODO delete this, use addNativeCall instead
        Program & operator << (NativeFunction nativeFunction) {
            nativeFunctions_.emplace_back(std::move(nativeFunction));
            return *this;
        }

        /** Returns the static initializer function. 
         */
        Function const * staticInitializer() const { return & staticInitializer_; }

        void setStaticInitializer(Function f, uint32_t numGlobalSlots) { 
            staticInitializer_ = std::move(f); 
            numGlobalSlots_ = numGlobalSlots;
        }

    private:

        std::vector<Function> functions_;
        std::vector<NativeFunction> nativeFunctions_;
        // function containing the static initialization code
        Function staticInitializer_; 
        uint32_t numGlobalSlots_ = 0;
    };

} // namespace kiddo::dolang::vm