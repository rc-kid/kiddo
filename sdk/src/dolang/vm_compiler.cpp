#include <kiddo/dolang/vm_compiler.h>

namespace kiddo::dolang {

    void Compiler::compile(ast::Node const * node) {   
        switch (node->kind) {
#define CASE(TYPE) case ast::TYPE::KIND: compile ## TYPE(static_cast<ast::TYPE const *>(node)); break;
            CASE(Program)
            CASE(NamedFunction)
            CASE(Block)
            CASE(Return)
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

    void Compiler::compileNamedFunction(ast::NamedFunction const * n) {
        f_ = new FunctionContext(static_cast<FunctionType const *>(n->type), f_);

        compile(n->body.get());

        p_ << std::move(f_->f);
        auto old = f_;
        f_ = f_->parent;
        delete old;
    }

    void Compiler::compileBlock(ast::Block const * n) {
        for (ast::Node * child : *n)
            compile(child);
    }

    void Compiler::compileReturn(ast::Return const * n) {
        if (n->type == ctx_.voidType()) {
            *f_ << Instruction::RET();
            return;
        }
        UNIMPLEMENTED;
    }

} // namespace kiddo::dolang
