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
            CASE(LetDecl)
            CASE(Break)
            CASE(Continue)
            CASE(Return)
            CASE(If)
            // CASE(MatchCase)
            // CASE(Match)
            CASE(While)
            // CASE(For)
            CASE(Assign)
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
        for (ast::Node * child : *pgm_.root())
            compile(child);
    }

    uint32_t Compiler::compileBlock(ast::Block const * n) {
        for (ast::Node * child : *n) {
            compile(child);
            f_->resetTemporaries();
        }
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileIdentifier(ast::Identifier const * n) {
        return f_->getVariableSlot(n->symbol());
    }

    uint32_t Compiler::compileNumber(ast::Number const * n) {
        uint32_t slot = f_->getTempSlot(pgm_.numType());
        if (n->isInt16()) {
            *f_ << Instruction::LOADF(slot, static_cast<int16_t>(n->num()));
        } else {
            UNIMPLEMENTED;
        }
        return slot;
    }

    uint32_t Compiler::compileBoolean(ast::Boolean const * n) {
        uint32_t slot = f_->getTempSlot(pgm_.boolType());
        *f_ << Instruction::LOADI(slot, n->value());
        return slot;
    }

    uint32_t Compiler::compileFunction(ast::Function const * n) {
        Context fun{this, n};
        // TODO remember function index in the global scope        
        compile(n->body());
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileLetDecl(ast::LetDecl const * n) {
        // the slot for the variable is already reserved in the context, so we simply need to compile the initializer and store it in the variable's slot
        uint32_t slot = f_->getVariableSlot(n->name()->symbol());
        auto value = compile(n->value());
        *f_ << Instruction::MOV(slot, value);
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileBreak(ast::Break const * n) {
        ASSERT(f_->breakLabel() != nullptr);
        *f_ << Instruction::BR(f_->breakLabel()->use());
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileContinue(ast::Continue const * n) {
        ASSERT(f_->continueLabel() != nullptr);
        *f_ << Instruction::BR(f_->continueLabel()->use());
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

    uint32_t Compiler::compileAssign(ast::Assign const * n) {
        store(n->dest(), n->src());
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileWhile(ast::While const * n) {
        Label lBreak{f_};
        Label lContinue{f_};
        LoopGuard guard{this, lBreak, lContinue};
        lContinue.set();
        auto condSlot = compile(n->condition());
        // branch if false to the break label
        *f_ << Instruction::BRIF(condSlot, lBreak.use());
        compile(n->body());
        // jump back to the continue label to evaluate the condition again
        *f_ << Instruction::BR(lContinue.use());
        lBreak.set();
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileBinaryOp(ast::BinaryOp const * n) {
        uint32_t left = compile(n->left());
        uint32_t right = compile(n->right());
        // emit casts if necessary
        left = implicitCast(left, n->left()->type(), n->type());
        right = implicitCast(right, n->right()->type(), n->type());

        uint32_t result = f_->getTempSlot(n->type());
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

    // LValue compilation

    Compiler::LValue Compiler::compileLValue(ast::Node const * node) {
        switch (node->kind()) {
            case ast::Kind::Identifier: {
                auto * id = static_cast<ast::Identifier const *>(node);
                auto slot = f_->getVariableSlot(id->symbol());
                return LValue::local(slot);
            }
            case ast::Kind::Member:
                UNIMPLEMENTED;
            default:
                UNREACHABLE;
        }
    }

    void Compiler::store(ast::Node * dest, ast::Node * src) {
        auto target = compileLValue(dest);
        auto value = compile(src);
        // emit casts if necessary
        value = implicitCast(value, src->type(), dest->type());
        switch (target.kind()) {
            case LValue::Kind::Local:
                switch (dest->type()->numSlots()) {
                    case 1:
                        *f_ << Instruction::MOV(target.slot(), value);
                        break;
                    default:
                        UNIMPLEMENTED;
                }
                break;
            case LValue::Kind::Global:
                UNIMPLEMENTED;
            case LValue::Kind::Pointer:
                UNIMPLEMENTED;
        }
    }

    uint32_t Compiler::implicitCast(uint32_t slot, ast::Type const * from, ast::Type const * to) {
        if (from == to)
            return slot;
        UNIMPLEMENTED;
    }

} // namespace kiddo::dolang
