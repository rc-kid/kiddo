#include <kiddo/dolang/vm_compiler.h>

namespace kiddo::dolang {

    uint32_t Compiler::compile(ast::Node const * node) {   
        switch (node->kind) {
#define CASE(TYPE) case ast::TYPE::KIND: return compile ## TYPE(static_cast<ast::TYPE const *>(node)); break;
            CASE(Program)
            CASE(NamedFunction)
            CASE(Block)
            CASE(Return)
            CASE(BinaryOp)
            CASE(Number)
#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
                return INVALID_SLOT;
        }
   }

    uint32_t Compiler::compileProgram(ast::Program const * n) {
        for (ast::Node * child : *n)
            compile(child);
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileNamedFunction(ast::NamedFunction const * n) {
        f_ = new FunctionContext(static_cast<FunctionType const *>(n->type), f_);

        compile(n->body.get());

        p_ << std::move(f_->f);
        auto old = f_;
        f_ = f_->parent;
        delete old;
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileBlock(ast::Block const * n) {
        for (ast::Node * child : *n)
            compile(child);
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileReturn(ast::Return const * n) {
        if (n->type == ctx_.voidType()) {
            *f_ << Instruction::RET();
        } else {
            uint32_t slot =compile(n->value.get());
            *f_ << Instruction::RETV(slot);
        }
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileBinaryOp(ast::BinaryOp const * n) {
        uint32_t left = compile(n->left.get());
        uint32_t right = compile(n->right.get());
        // emit casts if necessary
        left = implicitCast(left, n->left->type, n->type);
        right = implicitCast(right, n->right->type, n->type);

        uint32_t result = f_->getFreeSlot();
        if (n->type == ctx_.numType()) {
            // TODO this is a hack for now, we need to figure out how to handle the types properly
            switch (n->op()) {
                case TokenKind::opAdd:
                    *f_ << Instruction::ADDF(result, left, right);
                    break;
                case TokenKind::opSub:
                    *f_ << Instruction::SUBF(result, left, right);
                    break;
                case TokenKind::opMul:
                    *f_ << Instruction::MULF(result, left, right);
                    break;
                case TokenKind::opDiv:
                    *f_ << Instruction::DIVF(result, left, right);
                    break;
                default:
                    UNIMPLEMENTED;
            }
        } else {
            UNIMPLEMENTED;
        }
        return result;
    }

    uint32_t Compiler::compileNumber(ast::Number const * n) {
        uint32_t slot = f_->getFreeSlot();
        if (n->isInt16()) {
            *f_ << Instruction::LOADF(slot, static_cast<int16_t>(n->num));
        } else {
            UNIMPLEMENTED;
        }
        return slot;
    }

    uint32_t Compiler::implicitCast(uint32_t slot, Type const * from, Type const * to) {
        if (from == to)
            return slot;
        UNIMPLEMENTED;
    }

} // namespace kiddo::dolang
