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

        Context & ctx_;

        Program p_;

    }; // dolang::Compiler

} // namespace kiddo::dolang
