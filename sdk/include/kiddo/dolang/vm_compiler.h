#pragma once

#include <kiddo/dolang/context.h>
#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang {

    /** Takes typechecked AST and compiles it down to a bytecode.

     */
    class Compiler {
    public:

        static unique_ptr<Program> compile(ast::Program const * program, Context & ctx) {
            Compiler c{ctx};
            c.compile(program);
            return std::make_unique<Program>(std::move(c.p_));
        }

    private:

        static constexpr uint32_t INVALID_SLOT = static_cast<uint32_t>(-1);

        Compiler(Context & ctx):
            ctx_{ctx} {
        }

        uint32_t compile(ast::Node const * node);

        uint32_t compileProgram(ast::Program const * n);
        uint32_t compileNamedFunction(ast::NamedFunction const * n);
        uint32_t compileBlock(ast::Block const * n);
        uint32_t compileReturn(ast::Return const * n);
        uint32_t compileBinaryOp(ast::BinaryOp const * n);
        uint32_t compileNumber(ast::Number const * n);


        uint32_t implicitCast(uint32_t slot, Type const * from, Type const * to);

        /** Compile time function context
         */
        class FunctionContext {
        public:
            FunctionContext * parent;
            Function f;
            std::vector<uint32_t> argSlots;

            FunctionContext(FunctionType const * type, FunctionContext * parent):
                parent{parent},
                // TODO this is wrong, we need to figure out how many slots each argument occupies, which is not necessarily 1 for each argument, and then we need to figure out how many slots are occupied by the arguments that are not used in the function body, which still occupy their slots in the frame
                f{type->numArgs()},
                argSlots{type->numArgs()} {
            }

            FunctionContext & operator << (Instruction const & ins) {
                f.addInstruction(ins);
                return *this;
            }

            uint32_t getFreeSlot(uint32_t numSlots = 1) {
                uint32_t result = f.numRegisters();
                f.addRegisters(numSlots);
                return result;
            }

            uint32_t getVariableSlot(Symbol name) {
                auto it = locals_.find(name);
                ASSERT(it != locals_.end());
                return it->second;
            }

            uint32_t addVariable(Symbol name, uint32_t numSlots = 1) {
                ASSERT(locals_.find(name) == locals_.end());
                uint32_t slot = getFreeSlot(numSlots);
                locals_[name] = slot;
                return slot;
            }

        private:

            std::unordered_map<Symbol, uint32_t> locals_;

        };

        Context & ctx_;

        Program p_;

        FunctionContext * f_ = nullptr;

    }; // dolang::Compiler

} // namespace kiddo::dolang
