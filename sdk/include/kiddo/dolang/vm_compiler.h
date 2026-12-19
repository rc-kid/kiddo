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

        Compiler(Context & ctx):
            ctx_{ctx} {
        }

        void compile(ast::Node const * node);

        void compileProgram(ast::Program const * n);
        void compileNamedFunction(ast::NamedFunction const * n);
        void compileBlock(ast::Block const * n);
        void compileReturn(ast::Return const * n);


        /** Compile time function context.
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
        };

        Context & ctx_;

        Program p_;

        FunctionContext * f_ = nullptr;

    }; // dolang::Compiler

} // namespace kiddo::dolang
