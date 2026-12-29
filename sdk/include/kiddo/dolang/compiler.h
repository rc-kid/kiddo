#pragma once

#include <unordered_map>
#include <vector>

#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast_type.h>
#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang {

    /** Takes typechecked AST and compiles it down to a bytecode.

     */
    class Compiler {
    public:

        static unique_ptr<vm::Program> compile(ast::Program const & program) {
            Compiler c{program};
            c.compileProgram();
            return std::make_unique<vm::Program>(std::move(c.p_));
        }

    private:

        static constexpr uint32_t INVALID_SLOT = static_cast<uint32_t>(-1);

        Compiler(ast::Program const & program):
            pgm_{program} {
        }

        uint32_t compile(ast::Node const * node);

        void compileProgram();
        uint32_t compileBlock(ast::Block const * n);
        uint32_t compileIdentifier(ast::Identifier const * n);
        uint32_t compileBoolean(ast::Boolean const * n);
        uint32_t compileNumber(ast::Number const * n);
        uint32_t compileFunction(ast::Function const * n);
        uint32_t compileReturn(ast::Return const * n);
        uint32_t compileIf(ast::If const * n);
        uint32_t compileBinaryOp(ast::BinaryOp const * n);


        uint32_t implicitCast(uint32_t slot, ast::Type const * from, ast::Type const * to);

        class Label;

        /** TODO */
        class Context {
        public:
            Context(Compiler * c):
                c_{c} {
            }

            ~Context() {
                // Restore the parent context
                UNIMPLEMENTED;
            }

            Label * breakLabel() const { return breakLabel_; }
            Label * continueLabel() const { return continueLabel_; }

        private:
            Compiler * c_;
            Context * parent_ = nullptr;

            Label * breakLabel_ = nullptr;
            Label * continueLabel_ = nullptr;
        }; 


        /** Compile time function context
         */
        class FunctionContext {
        public:
            FunctionContext * parent;
            vm::Function f;

            /** Creates the context and allocates the function's arguments. 
             
                The arguments must be allocated first so that they are at the beginning of the frame, where the caller puts them.
             */
            FunctionContext(ast::FunDecl const * decl, FunctionContext * parent):
                parent{parent} 
            {
                for (ast::Arg const * arg : *decl)
                    addVariable(arg->name()->symbol(), arg->type());
            }

            FunctionContext & operator << (vm::Instruction const & ins) {
                f.addInstruction(ins);
                return *this;
            }

            uint32_t getFreeSlot(uint32_t numSlots = 1) {
                uint32_t result = f.numRegisters();
                f.addRegisters(numSlots);
                ASSERT(result <= 255); // we do not support more than 256 registers for now
                return result;
            }

            uint32_t getVariableSlot(ast::Symbol name) {
                auto it = locals_.find(name);
                ASSERT(it != locals_.end());
                return it->second;
            }

            uint32_t addVariable(ast::Symbol name, ast::Type const * type) {
                ASSERT(locals_.find(name) == locals_.end());
                uint32_t slot = getFreeSlot(type->numSlots());
                locals_[name] = slot;
                return slot;
            }

        private:

            std::unordered_map<ast::Symbol, uint32_t> locals_;

        };

    class Label {
    public:

        Label(FunctionContext * f):
            f_{f->f} {
        }

        ~Label() {
            applyRelocations();
        }

        bool valid() const { return address_ != INVALID_ADDRESS; }

        uint32_t address() const { return address_; }

        void setAddress(uint32_t address) {
            ASSERT(address_ == INVALID_ADDRESS);
            address_ = address;
        }

        void set() {
            address_ = f_.numInstructions();
        }

        /** Records that the next emitted instruction jumps to the label and returns a placeholder offset for it.

            The real offset is filled in (and checked that it fits in the instruction) by applyRelocations(), for both forward and backward jumps.
         */
        int32_t use() {
            relocations_.emplace_back(f_.numInstructions());
            return 0;
        }

        void applyRelocations() {
            ASSERT(valid());
            // the offsets are relative to the instruction after the jump, as the VM increments pc before executing the instruction
            for (uint32_t insIndex : relocations_)
                f_.at(insIndex).relocate(static_cast<int32_t>(address_) - static_cast<int32_t>(insIndex + 1));
        }

    private:

        static constexpr uint32_t INVALID_ADDRESS = static_cast<uint32_t>(-1);

        vm::Function & f_;

        uint32_t address_ = INVALID_ADDRESS;

        std::vector<uint32_t> relocations_;
        
    };         

        /** The typechecked program being compiled. 
         */
        ast::Program const & pgm_;

        /** The resulting bytecode. 
         */
        vm::Program p_;

        FunctionContext * f_ = nullptr;

    }; // dolang::Compiler

} // namespace kiddo::dolang
