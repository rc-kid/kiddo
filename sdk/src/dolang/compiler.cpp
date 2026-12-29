#include <kiddo/dolang/compiler.h>

namespace kiddo::dolang {

    using vm::Instruction;

    uint32_t Compiler::compile(ast::Node const * node) {   
        switch (node->kind()) {
#define CASE(TYPE) case ast::TYPE::KIND: return compile ## TYPE(static_cast<ast::TYPE const *>(node)); break;
            CASE(Block)
            CASE(Identifier)
            CASE(Number)
            CASE(Boolean)
            // CASE(Text)
            // CASE(ArrayLiteral)
            // CASE(TupleItem)
            // CASE(TupleLiteral)
            // CASE(MapItem)
            // CASE(MapLiteral)
            // CASE(LambdaArg)
            // CASE(Lambda)
            // CASE(Arg)
            // CASE(FunDecl)
            CASE(Function)
            // CASE(Method)
            // CASE(UseDecl)
            // CASE(GlobalDecl)
            // CASE(ConstDecl)
            // CASE(TypeField)
            // CASE(TypeDecl)
            // CASE(EnumDecl)
            // CASE(LetDecl)
            // CASE(Break)
            // CASE(Continue)
            CASE(Return)
            CASE(If)
            // CASE(MatchCase)
            // CASE(Match)
            // CASE(While)
            // CASE(For)
            // CASE(Assign)
            // CASE(Test)
            // CASE(Write)
            CASE(BinaryOp)
            // CASE(UnaryOp)
            // CASE(Is)
            // CASE(As)
            // CASE(Member)
            // CASE(CallArg)
            // CASE(Call)
            // CASE(OrElse)
            // CASE(ArrayPattern)
            // CASE(TuplePattern)
            // CASE(ArrayType)
            // CASE(TupleFieldType)
            // CASE(TupleType)
            // CASE(MapType)
            // CASE(EventType)
#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind());
                UNIMPLEMENTED;
                return INVALID_SLOT;
        }
   }

    void Compiler::compileProgram() {
        compile(pgm_.root());
    }

    uint32_t Compiler::compileBlock(ast::Block const * n) {
        for (ast::Node * child : *n)
            compile(child);
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileIdentifier(ast::Identifier const * n) {
        return f_->getVariableSlot(n->symbol());
    }

    uint32_t Compiler::compileNumber(ast::Number const * n) {
        uint32_t slot = f_->getFreeSlot();
        if (n->isInt16()) {
            *f_ << Instruction::LOADF(slot, static_cast<int16_t>(n->num()));
        } else {
            UNIMPLEMENTED;
        }
        return slot;
    }

    uint32_t Compiler::compileBoolean(ast::Boolean const * n) {
        uint32_t slot = f_->getFreeSlot();
        *f_ << Instruction::LOADI(slot, n->value());
        return slot;
    }

    uint32_t Compiler::compileFunction(ast::Function const * n) {
        f_ = new FunctionContext(n, f_);

        compile(n->body());

        p_ << std::move(f_->f);
        auto old = f_;
        f_ = f_->parent;
        delete old;
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileReturn(ast::Return const * n) {
        if (n->type() == pgm_.voidType()) {
            *f_ << Instruction::RET();
        } else {
            uint32_t slot = compile(n->value());
            *f_ << Instruction::RETV(slot);
        }
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileIf(ast::If const * n) {
        auto condSlot = compile(n->condition());
        Label afterIf{f_};
        Label elseCase{f_};
        // branch if false to the else case
        *f_ << Instruction::BRIF(condSlot, elseCase.use());
        // emit true case
        compile(n->thenCase());
        // emit jump to after else case
        *f_ << Instruction::BR(afterIf.use());
        // emit else case (if exists)
        elseCase.set();
        if (n->elseCase() != nullptr)
            compile(n->elseCase());
        // no need to jump to after if, we just fall through to it
        afterIf.set();
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileBinaryOp(ast::BinaryOp const * n) {
        uint32_t left = compile(n->left());
        uint32_t right = compile(n->right());
        // emit casts if necessary
        left = implicitCast(left, n->left()->type(), n->type());
        right = implicitCast(right, n->right()->type(), n->type());

        uint32_t result = f_->getFreeSlot();
        if (n->type() == pgm_.numType()) {
            // TODO this is a hack for now, we need to figure out how to handle the types properly
            switch (n->op()) {
                case ast::TokenKind::opAdd:
                    *f_ << Instruction::ADDF(result, left, right);
                    break;
                case ast::TokenKind::opSub:
                    *f_ << Instruction::SUBF(result, left, right);
                    break;
                case ast::TokenKind::opMul:
                    *f_ << Instruction::MULF(result, left, right);
                    break;
                case ast::TokenKind::opDiv:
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

    uint32_t Compiler::implicitCast(uint32_t slot, ast::Type const * from, ast::Type const * to) {
        if (from == to)
            return slot;
        UNIMPLEMENTED;
    }

} // namespace kiddo::dolang
