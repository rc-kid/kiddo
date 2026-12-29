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
        uint32_t compileNumber(ast::Number const * n);
        uint32_t compileFunction(ast::Function const * n);
        uint32_t compileReturn(ast::Return const * n);
        uint32_t compileIf(ast::If const * n);
        uint32_t compileBinaryOp(ast::BinaryOp const * n);


        uint32_t implicitCast(uint32_t slot, ast::Type const * from, ast::Type const * to);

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

        /** The typechecked program being compiled. 
         */
        ast::Program const & pgm_;

        /** The resulting bytecode. 
         */
        vm::Program p_;

        FunctionContext * f_ = nullptr;

    }; // dolang::Compiler

} // namespace kiddo::dolang
