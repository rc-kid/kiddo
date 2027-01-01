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
            CASE(GlobalDecl)
            CASE(ConstDecl)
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
            CASE(For)
            CASE(Assign)
            // CASE(Test)
            // CASE(Write)
            CASE(BinaryOp)
            CASE(UnaryOp)
            // CASE(Is)
            // CASE(As)
            // CASE(Member)
            // CASE(CallArg)
            CASE(Call)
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
        // check all using directives and resolve their symbols and types, pulling up their definitions into the current program
        // TODO maybe this should happen already at the parser/typechecker stage - most likely like c includes
        // then process top level declarations and definitions
        { 
            Context staticInitializer{this, nullptr};
            // go over all top level functions and reserve their slots in the program, initializing their global variables to the fuinction indices
            for (ast::Node * child : *pgm_.root()) {
                switch (child->kind()) {
                    case ast::Kind::Function: {
                        ast::Function const * fun = static_cast<ast::Function const *>(child);
                        // add the placeholder function
                        uint32_t functionIndex = p_.addFunction(vm::Function{});
                        functions_[fun->name()->symbol()] = SlotInfo(functionIndex, fun->type());
                        break;
                    }
                    default:
                        break;
                }
            }
            // first make sure we have all top-level declarations processed so that we can resolve the symbols and types properly
            for (ast::Node * child : *pgm_.root()) {
                switch (child->kind()) {
                    case ast::Kind::GlobalDecl:
                    case ast::Kind::ConstDecl: {
                        TemporarySlotsGuard g{f_};
                        ast::VarDecl const * decl = static_cast<ast::VarDecl const *>(child);
                        uint32_t globalSlot = globalSlots_;
                        globals_[decl->name()->symbol()] = SlotInfo(globalSlot, decl->type());
                        globalSlots_ += decl->type()->numSlots();
                        // also ensure that we run the initializer expression, i.e. we need to compile it to the static init function
                        uint32_t slot = compile(decl->value());
                        *f_ << Instruction::STORE_GLOBAL(slot, globalSlot);
                        break;
                    }
                    default:
                        break;
                }; 
            }
            *f_ << Instruction::RET();
        }
        // and now compile the rest
        for (ast::Node * child : *pgm_.root()) {
            switch (child->kind()) {
                // already compiled in the static initializer above
                case ast::Kind::GlobalDecl:
                case ast::Kind::ConstDecl:
                    break;
                default:
                    compile(child);
            }
        }
    }

    uint32_t Compiler::compileBlock(ast::Block const * n) {
        // there must be no temporaries when entering the block so that its statements can declare local variables
        ASSERT(f_->numTempSlots() == 0);
        // variables declared in the block are only visible inside it
        LocalsGuard scope{f_};
        for (ast::Node * child : *n) {
            TemporarySlotsGuard g{f_};
            compile(child);
        }
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileIdentifier(ast::Identifier const * n) {
        uint32_t result = f_->getVariableSlot(n->symbol());
        if (result == INVALID_SLOT) {
            uint32_t globalSlot = getGlobalSlot(n->symbol());
            if (globalSlot != INVALID_SLOT) {
                result = f_->getTempSlot(n->type());
                *f_ << Instruction::LOAD_GLOBAL(result, globalSlot);
            }
        }
        if (result == INVALID_SLOT) {
            auto i = functions_.find(n->symbol());
            ASSERT(i != functions_.end()); // we have typechecked, so there must be something under the symbol
            result = f_->getTempSlot(i->second.type);
            // we need to shift by 1 bit to denote this is function without capture 
            *f_ << Instruction::LOADI(result, (i->second.index << 1));
        }
        ASSERT(result != INVALID_SLOT);
        return result;
    }

    uint32_t Compiler::compileNumber(ast::Number const * n) {
        // the literal is num, unless the typechecker determined it is used as int
        uint32_t slot = f_->getTempSlot(n->type());
        if (n->isInt16()) {
            if (n->type() == pgm_.intType())
                *f_ << Instruction::LOADI(slot, static_cast<int16_t>(n->num()));
            else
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

    uint32_t Compiler::compileGlobalDecl([[maybe_unused]] ast::GlobalDecl const * n) {
        // globals are only allowed at the top level, where compileProgram() compiles them to the static initializer
        UNREACHABLE;
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileLocalDecl(ast::VarDecl const * n) {
        // reserve the slot first so that any temporaries used by the initializer are allocated after it
        uint32_t slot = f_->reserveVariableSlot(n->type());
        // the typechecker does not allow implicit casts in declarations yet
        ASSERT(n->type() == n->value()->type());
        compileTo(n->value(), slot);
        // only make the variable visible after its initializer, which may refer to a variable of the same name from an outer scope
        f_->addVariable(n->name()->symbol(), slot, n->type());
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileConstDecl(ast::ConstDecl const * n) {
        // this is always a local constant, top-level ones are compiled to the static initializer by compileProgram()
        return compileLocalDecl(n);
    }

    uint32_t Compiler::compileLetDecl(ast::LetDecl const * n) {
        return compileLocalDecl(n);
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
        uint32_t slot = INVALID_SLOT;
        if (n->value() != nullptr) {
            slot = compile(n->value());
            if (n->value()->type() != pgm_.voidType()) {
                *f_ << Instruction::RETV(slot);
                return INVALID_SLOT;
            }
        }
        *f_ << Instruction::RET();
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileIf(ast::If const * n) {
        Label afterIf{f_};
        Label elseCase{f_};
        {
            // the condition's temporaries must be released before the cases are compiled
            TemporarySlotsGuard g{f_};
            auto condSlot = compile(n->condition());
            // branch if false to the else case
            *f_ << Instruction::BRIF(condSlot, elseCase.use());
        }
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
        if (n->op() == ast::TokenKind::opAssign) {
            store(n->dest(), n->src());
        } else {
            // the target must be compiled only once, so that any side effects in it are not repeated, i.e. a[next()] += 1
            auto target = compileLValue(n->dest());
            auto read = load(target, n->dest()->type());
            auto value = compile(n->src());
            // locals can be updated in place, anything else needs a temporary for the result
            uint32_t result = target.kind() == LValue::Kind::Local ? target.slot() : f_->getTempSlot(n->dest()->type());
            emitArithmetic(n->op(), n->dest()->type(), result, read, value);
            store(target, n->dest()->type(), result);
        }
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileWhile(ast::While const * n) {
        Label lBreak{f_};
        Label lContinue{f_};
        LoopGuard guard{this, lBreak, lContinue};
        lContinue.set();
        {
            // the condition's temporaries must be released before the body is compiled
            TemporarySlotsGuard g{f_};
            auto condSlot = compile(n->condition());
            // branch if false to the break label
            *f_ << Instruction::BRIF(condSlot, lBreak.use());
        }
        compile(n->body());
        // jump back to the continue label to evaluate the condition again
        *f_ << Instruction::BR(lContinue.use());
        lBreak.set();
        return INVALID_SLOT;
    }

    uint32_t Compiler::compileFor(ast::For const * n) {
        UNIMPLEMENTED;
    }

    uint32_t Compiler::compileBinaryOpArithmetic(ast::BinaryOp const * n) {
        // the result slot must be requested before compiling the operands, otherwise the slot requested by compileTo() would be used by an operand, overwriting the target too early (x = 1 - x)
        uint32_t result = f_->getTempSlot(n->type());
        // the operands are not needed once we have the result
        TemporarySlotsGuard g{f_};
        uint32_t left = compile(n->left());
        uint32_t right = compile(n->right());
        // emit casts if necessary
        left = implicitCast(left, n->left()->type(), n->type());
        right = implicitCast(right, n->right()->type(), n->type());

        emitArithmetic(n->op(), n->type(), result, left, right);
        return result;
    }

    uint32_t Compiler::compileBinaryOpEquals(ast::BinaryOp const * n) {
        // TODO compiling multiple equalities after one another
        uint32_t result = f_->getTempSlot(n->type());
        // the operands are not needed once we have the result
        TemporarySlotsGuard g{f_};
        uint32_t left = compile(n->left());
        uint32_t right = compile(n->right());
        // emit casts if necessary
        ASSERT(n->left()->type() == n->right()->type()); // unimplemented for now
        if (n->left()->type() == pgm_.numType())
            *f_ << Instruction::CMPEQF(result, left, right);
        else if (n->left()->type()->numSlots() == 1)
            *f_ << Instruction::CMPEQI(result, left, right);
        else
            UNIMPLEMENTED;
        return result;
    }

    uint32_t Compiler::compileBinaryOp(ast::BinaryOp const * n) {
        switch (n->op()) {
            case ast::TokenKind::opAdd:
            case ast::TokenKind::opSub:
            case ast::TokenKind::opMul:
            case ast::TokenKind::opDiv:
                return compileBinaryOpArithmetic(n);
            case ast::TokenKind::opEquals:
                return compileBinaryOpEquals(n);
            default:
                UNIMPLEMENTED;
        }
    }

    uint32_t Compiler::compileUnaryOp(ast::UnaryOp const * n) {
        // the result slot must be requested before compiling the operand, see compileBinaryOpArithmetic()
        uint32_t result = f_->getTempSlot(n->type());
        // the operands are not needed once we have the result
        TemporarySlotsGuard g{f_};
        uint32_t operand = compile(n->operand());
        switch (n->op()) {
            case ast::TokenKind::opSub:
                if (n->type() == pgm_.numType()) {
                    *f_ << Instruction::NEGF(result, operand);
                } else {
                    ASSERT(n->type() == pgm_.intType());
                    *f_ << Instruction::NEGI(result, operand);
                }
                break;
            default:
                UNIMPLEMENTED;
        }
        return result;
    }

    uint32_t Compiler::compileCall(ast::Call const * n) {
        // reserve slot for the result of the call
        uint32_t result = n->type() == pgm_.voidType() ? INVALID_SLOT : f_->getTempSlot(n->type());
        // everything else we reserve is only needed for the call itself, release it afterwards as calls may grow quickly
        TemporarySlotsGuard callGuard{f_};
        // then get the callee
        uint32_t callee = f_->getTempSlot(n->callee()->type());
        {
            TemporarySlotsGuard g{f_};
            compileTo(n->callee(), callee);
        }
        // get the arguments, make sure that the argument slots are consecutive and allocated after the caller
        uint32_t argStart = callee + n->callee()->type()->numSlots();
        for (ast::CallArg * arg : *n) {
            // TODO deal with casts - although this should probably be done by the typechecker 
            uint32_t argSlot = f_->getTempSlot(arg->value()->type());
            // keep the argument slot, but release any temporaries used to calculate its value
            TemporarySlotsGuard g{f_};
            compileTo(arg->value(), argSlot);
        }
        // we can now emit the call instruction, which will consume the argument slots and the callee slot, and produce the result slot - if the function returns void, we are passing callee as the result slot which is safer than 255 to which the result slot would be truncated. And technically it does not matter as the result is not used anyway
        *f_ << Instruction::CALL(result == INVALID_SLOT ? callee : result, callee, argStart);
        return result;
    }

    // LValue compilation

    Compiler::LValue Compiler::compileLValue(ast::Node const * node) {
        switch (node->kind()) {
            case ast::Kind::Identifier: {
                auto * id = static_cast<ast::Identifier const *>(node);
                auto slot = f_->getVariableSlot(id->symbol());
                if (slot == INVALID_SLOT) {
                    uint32_t globalSlot = getGlobalSlot(id->symbol());
                    if (globalSlot != INVALID_SLOT)
                        return LValue::global(globalSlot);
                }
                ASSERT(slot != INVALID_SLOT);
                return LValue::local(slot);
            }
            case ast::Kind::Member:
                UNIMPLEMENTED;
            default:
                UNREACHABLE;
        }
    }

    uint32_t Compiler::load(LValue const & from, ast::Type const * type) {
        switch (from.kind()) {
            case LValue::Kind::Local:
                return from.slot();
            case LValue::Kind::Global: {
                uint32_t result = f_->getTempSlot(type);
                switch (type->numSlots()) {
                    case 1:
                        *f_ << Instruction::LOAD_GLOBAL(result, from.slot());
                        break;
                    default:
                        UNIMPLEMENTED;
                }
                return result;
            }
            case LValue::Kind::Pointer:
                UNIMPLEMENTED;
        }
        UNREACHABLE;
        return INVALID_SLOT;
    }

    void Compiler::store(ast::Node * dest, ast::Node * src) {
        auto target = compileLValue(dest);
        if (dest->type() == src->type() && target.kind() == LValue::Kind::Local) {
            // we can optimize this case by simply moving the value from one slot to another
            compileTo(src, target.slot());
            return;
        }
        auto value = compile(src);
        // emit casts if necessary
        value = implicitCast(value, src->type(), dest->type());
        store(target, dest->type(), value);
    }

    void Compiler::store(LValue const & target, ast::Type const * type, uint32_t value) {
        switch (target.kind()) {
            case LValue::Kind::Local:
                // nothing to do if the value is already in place
                if (target.slot() == value)
                    break;
                switch (type->numSlots()) {
                    case 1:
                        *f_ << Instruction::MOV(target.slot(), value);
                        break;
                    default:
                        UNIMPLEMENTED;
                }
                break;
            case LValue::Kind::Global:
                switch (type->numSlots()) {
                    case 1:
                        *f_ << Instruction::STORE_GLOBAL(value, target.slot());
                        break;
                    default:
                        UNIMPLEMENTED;
                }
                break;
            case LValue::Kind::Pointer:
                UNIMPLEMENTED;
        }
    }

    void Compiler::emitArithmetic(ast::TokenKind op, ast::Type const * type, uint32_t dest, uint32_t left, uint32_t right) {
        if (type == pgm_.numType()) {
            switch (op) {
                case ast::TokenKind::opAdd:
                case ast::TokenKind::opAddAssign:
                    *f_ << Instruction::ADDF(dest, left, right);
                    break;
                case ast::TokenKind::opSub:
                case ast::TokenKind::opSubAssign:
                    *f_ << Instruction::SUBF(dest, left, right);
                    break;
                case ast::TokenKind::opMul:
                case ast::TokenKind::opMulAssign:
                    *f_ << Instruction::MULF(dest, left, right);
                    break;
                case ast::TokenKind::opDiv:
                case ast::TokenKind::opDivAssign:
                    *f_ << Instruction::DIVF(dest, left, right);
                    break;
                default:
                    UNIMPLEMENTED;
            }
        } else if (type == pgm_.intType()) {
            switch (op) {
                case ast::TokenKind::opAdd:
                case ast::TokenKind::opAddAssign:
                    *f_ << Instruction::ADDI(dest, left, right);
                    break;
                case ast::TokenKind::opSub:
                case ast::TokenKind::opSubAssign:
                    *f_ << Instruction::SUBI(dest, left, right);
                    break;
                case ast::TokenKind::opMul:
                case ast::TokenKind::opMulAssign:
                    *f_ << Instruction::MULI(dest, left, right);
                    break;
                case ast::TokenKind::opDiv:
                case ast::TokenKind::opDivAssign:
                    // TODO the result of / is always num, so the operands must be converted first. DIVI cannot be used as it is the integer division (div)
                    UNIMPLEMENTED;
                    break;
                default:
                    UNIMPLEMENTED;
            }
        } else {
            UNIMPLEMENTED;
        }
    }

    uint32_t Compiler::implicitCast(uint32_t slot, ast::Type const * from, ast::Type const * to) {
        if (from == to)
            return slot;
        UNIMPLEMENTED;
    }

} // namespace kiddo::dolang
