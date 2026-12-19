#include <kiddo/dolang/vm_compiler.h>

namespace kiddo::dolang {

    void Compiler::compile(ast::Node const * node) {   
        switch (node->kind) {
#define CASE(TYPE) case ast::TYPE::KIND: compile ## TYPE(static_cast<ast::TYPE const *>(node)); break;
            CASE(Program)
#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
    }

    void Compiler::compileProgram(ast::Program const * n) {
        for (ast::Node * child : *n)
            compile(child);
    }

} // namespace kiddo::dolang
