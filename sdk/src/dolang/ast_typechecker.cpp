#include <kiddo/dolang/ast_typechecker.h>

#undef TRY 
/** Tries the given expression. Returns null immediately if it fails.
 */
#define TRY(EXPR) ({ auto kiddo_try_result = EXPR; if (pgm_.hasError()) return nullptr; std::move(kiddo_try_result); })


namespace kiddo::dolang::ast {

    void Typechecker::checkProgram() {
        Context staticInitializer{this, STATIC_INITIALIZER};
        for (Node * child : * pgm_.root()) {
            if (pgm_.hasError())
                return;
            switch (child->kind()) {
                case Kind::UseDecl: 
                case Kind::GlobalDecl: 
                case Kind::ConstDecl:
                case Kind::Function: 
                case Kind::Method: 
                case Kind::TypeDecl: 
                case Kind::EnumDecl:
                    break;
                // TODO enable when we have events
               // case Kind::BinaryOp: 
                    // only event assignments are allowed at the top level
                //    UNIMPLEMENTED;
                default:
                    error(child->loc(), STR("Only global variable and function declarations are allowed at the top level, found " << child->kind()));
                    return;
            }
            checkNode(child);
        }
        if (! pgm_.hasError())
                pgm_.root()->type_ = pgm_.voidType();        
    }

    // normal ast

    Type const * Typechecker::checkNode(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = check ## TYPE(static_cast<ast::TYPE *>(node)); break;
            CASE(Block)
            CASE(Identifier)
            CASE(Number)
            CASE(Boolean)
            CASE(Text)
            CASE(ArrayLiteral)
            // CASE(TupleItem)
            // CASE(TupleLiteral)
            // CASE(MapItem)
            // CASE(MapLiteral)
            // CASE(LambdaArg)
            // CASE(Lambda)
            CASE(Arg)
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
            CASE(Test)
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
        }
        node->type_ = t;
        return t;
    }

    Type const * Typechecker::checkBlock(Block * node) {
        // open new scope for variables within the block
        LocalsGuard _{ctx_};
        for (Node * child : * node)
            TRY(checkNode(child));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkIdentifier(Identifier * node) {
        return lookupVariable(node->symbol(), node);
    }

    Type const * Typechecker::checkNumber([[maybe_unused]] Number * node) {
        return pgm_.numType();   
    }

    Type const * Typechecker::checkBoolean([[maybe_unused]] Boolean * node) {
        return pgm_.boolType();
    }

    Type const * Typechecker::checkText([[maybe_unused]] Text * node) {
        return pgm_.textType();
    }

    Type const * Typechecker::checkArrayLiteral(ArrayLiteral * node) {
        if (node->numChildren() == 0)
            UNIMPLEMENTED; // this requires hint from the context which we do not have yet
        Type const * elementType = nullptr;
        for (auto * e : *node) {
            auto t = TRY(checkNode(e));
            if (elementType == nullptr) {
                elementType = t;
            } else if (elementType != t) {
                return error(node->loc(), "Incompatible element types in array literal");
            }
        }
        return pgm_.getOrCreateArrayType(elementType);
    }

    Type const * Typechecker::checkArg(Arg * node) {
        return TRY(checkType(node->typeAst()));
    }

    Type const * Typechecker::checkFunction(Function * node) {
        // resolve the signature - first the return type, then the arguments
        Type const * returnType = pgm_.voidType();
        if (node->returnTypeAst() != nullptr)
            returnType = TRY(checkType(node->returnTypeAst()));
        // start function context so that we can fill it with the arguments and typecheck the body
        Context ctx{this, node};
        // args
        std::vector<Type const *> args;
        for (Arg * arg : * node) {
            args.push_back(TRY(checkNode(arg)));
            TRY(ctx.addVariable(arg->name()->symbol(), arg, arg->type()));
        }
        Type::Function const * fType = pgm_.functionType(returnType, std::move(args));
        // now that we have the function type, add it to the globals 
        TRY(addGlobal(node->name()->symbol(), node, fType));
        // tentatively set the return type of the function so that it can be accessed from the body - if there is failure, the returned nullptr will override this value to propagate the error
        node->type_ = fType;
        // typecheck the body
        TRY(checkBlock(node->body()));
        // verify that the function always returns. If not, and the function should return void we fix this by emitting an empty return statement, otherwise error
        if (! alwaysReturns(node->body())) {
            if (fType->returnType() != pgm_.voidType())
                return error(node->body()->loc(), STR("Function body must always return a value of type " << (*returnType)));
            auto ret = node->body()->addChild(std::make_unique<Return>(node->body()->loc()));
            ret->type_ = pgm_.voidType();
        }
        // and return
        return fType;
    }

    Type const * Typechecker::checkVarDecl(VarDecl * node) {
        // TODO decide whether declarations without a value (let x : num) are allowed. If they are, the compiler must initialize them to a default value, if not, this should be a proper error (perhaps already in the parser)
        ASSERT(node->value() != nullptr);
        Type const * valueType = nullptr;
        if (node->value() != nullptr)
            valueType = TRY(checkNode(node->value()));
        Type const * declaredType = nullptr;
        if (node->typeAst() != nullptr)
            declaredType = TRY(checkType(node->typeAst()));
        else
            declaredType = valueType;
        if (declaredType == nullptr)
            return error(node->loc(), "Variable declaration must have either a type or a value");
        if (declaredType == pgm_.voidType())
            return error(node->loc(), "Variable declaration cannot have type void");
        // whole number literals can be used to initialize int variables directly 
        // TODO this is just a special case of the implicit num to int cast, which we do not have yet
        if (declaredType == pgm_.intType() && node->value()->kind() == Kind::Number && static_cast<Number *>(node->value())->isInteger()) {
            node->value()->type_ = pgm_.intType();
            valueType = pgm_.intType();
        }
        // if both are present, verify that the value type is assignable to the declared type
        if (! isAssignable(declaredType, valueType))
            return error(node->loc(), STR("Declared type " << (*declaredType) << " is not assignable from value of type " << (*valueType)));
        // always use the declared type now
        // declarations outside of functions are globals
        if (ctx_->function() == STATIC_INITIALIZER)
            TRY(addGlobal(node->name()->symbol(), node, declaredType));
        else
            TRY(ctx_->addVariable(node->name()->symbol(), node, declaredType));
        return declaredType;
    }

    Type const * Typechecker::checkGlobalDecl(GlobalDecl * node) {
        return TRY(checkVarDecl(node));
    }

    Type const * Typechecker::checkConstDecl(ConstDecl * node) {
        return TRY(checkVarDecl(node));
    }

    Type const * Typechecker::checkLetDecl(LetDecl * node) {
        return TRY(checkVarDecl(node));
    }

    Type const * Typechecker::checkBreak(Break * node) {
        if (! ctx_->allowBreak())
            return error(node->loc(), STR("break statement must be inside a loop"));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkContinue(Continue * node) {
        if (! ctx_->allowContinue())
            return error(node->loc(), STR("continue statement must be inside a loop"));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkReturn(Return * node) {
        auto f = ctx_->function();
        ASSERT(f != nullptr);
        Type const * expected = f->type()->as<Type::Function>()->returnType();
        // if there is no value returned, the function must return void
        if (node->value() == nullptr) {
            if (expected != pgm_.voidType())
                return error(node->loc(), STR("Must return value of type " << (*expected)));
            return pgm_.voidType();
        }
        // otherwise the type of the value must be convertible to the function's return type
        Type const * valueType = TRY(checkNode(node->value()));
        if (! isAssignable(expected, valueType))
            return error(node->loc(), STR("Must return value of type " << (*expected) << ", but got " << (*valueType)));
        return valueType;
    }

    Type const * Typechecker::checkIf(If * node) {
        Type const * cond = TRY(checkNode(node->condition()));
        if (! convertsToBool(cond))
            return error(node->condition()->loc(), STR("Condition must be convertible to bool, but got " << (*cond)));
        TRY(checkNode(node->thenCase()));
        if (node->elseCase() != nullptr)
            TRY(checkNode(node->elseCase()));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkWhile(While * node) {
        Type const * cond = TRY(checkNode(node->condition()));
        if (! convertsToBool(cond))
            return error(node->condition()->loc(), STR("Condition must be convertible to bool, but got " << (*cond)));
        LoopGuard _{ctx_};
        TRY(checkNode(node->body()));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkFor(For * node) {
        UNIMPLEMENTED;
    }

    Type const * Typechecker::checkAssign(Assign * node) {
        Type const * destType = TRY(checkNode(node->dest()));
        Type const * srcType = TRY(checkNode(node->src()));
        if (! isAssignable(destType, srcType))
            return error(node->loc(), STR("Cannot assign value of type " << (*srcType) << " to variable of type " << (*destType)));
        TRY(checkLValue(node->dest()));
        switch (node->op()) {
            // valid for all
            case TokenKind::opAssign:
                break;
            // valid for numbers (int, num and text) and for events
            case TokenKind::opAddAssign:
                // TODO events
                if (destType != pgm_.numType() && destType != pgm_.textType() && destType != pgm_.intType())
                    return error(node->loc(), STR("Cannot perform addition assignment on variable of type " << (*destType)));
                break;
            // valid for int and num only
            case TokenKind::opSubAssign:
            case TokenKind::opMulAssign:
            case TokenKind::opDivAssign:
                if (destType != pgm_.numType() && destType != pgm_.intType())
                    return error(node->loc(), STR("Cannot perform arithmetic assignment on variable of type " << (*destType)));
                break;
            default:
                UNREACHABLE;
        }
        return pgm_.voidType();
    }

    Type const * Typechecker::checkTest(Test * node) {
        auto valType = TRY(checkNode(node->value()));
        if (! convertsToBool(valType))
            return error(node->value()->loc(), STR("Test value must be convertible to bool, but got " << (*valType)));
        return pgm_.voidType();
    }

    Type const * Typechecker::checkBinaryOp(BinaryOp * node) {
        Type const * lhs = TRY(checkNode(node->left()));
        Type const * rhs = TRY(checkNode(node->right()));
        switch (node->op()) {
            case TokenKind::opAdd:
            case TokenKind::opSub:
            case TokenKind::opMul:
            case TokenKind::opDiv:
                if (lhs == pgm_.numType() && rhs == pgm_.numType())
                    return pgm_.numType();
                // TODO the result of / is always num, which needs the implicit casts
                if (lhs == pgm_.intType() && rhs == pgm_.intType() && node->op() != TokenKind::opDiv)
                    return pgm_.intType();
                UNIMPLEMENTED;
                break;
            case TokenKind::opEquals:
            case TokenKind::opNotEquals:
                if (isAssignable(lhs, rhs) || isAssignable(rhs, lhs))
                    return pgm_.boolType();
                return error(node->loc(), STR("Cannot compare values of type " << (*lhs) << " and " << (*rhs)));
            // subscript
            case TokenKind::opSquareOpen:
                if (lhs->is<Type::Array>()) {
                    if (rhs != pgm_.intType() && rhs != pgm_.numType())
                        return error(node->right()->loc(), STR("Array index must be number, but got " << (*rhs)));
                    return lhs->as<Type::Array>()->elementType();
                }
                return error(node->loc(), STR("Cannot index value of type " << (*lhs)));
            default:
                UNIMPLEMENTED;
        }
        UNREACHABLE;
    }

    Type const * Typechecker::checkUnaryOp(UnaryOp * node) {
        auto valType = TRY(checkNode(node->operand()));
        switch (node->op()) {
            case TokenKind::opSub:
                if (valType == pgm_.numType() || valType == pgm_.intType())
                    return valType;
                return error(node->loc(), STR("Cannot get negative value of type " << (*valType)));
            default:
                UNIMPLEMENTED;
        }
        UNREACHABLE;
    }

    Type const * Typechecker::checkCall(Call * node) {
        auto callee = TRY(checkNode(node->callee()));
        if (! callee->is<Type::Function>())
            return error(node->callee()->loc(), STR("Cannot call value of type " << (*callee)));
        auto fType = callee->as<Type::Function>();
        if (node->numChildren() != fType->numArgs())
            return error(node->loc(), STR("Function expects " << fType->numArgs() << " arguments, but got " << node->numChildren()));
        for (uint32_t i = 0; i < node->numChildren(); ++i) {
            if (node->child(i)->name() != nullptr)
                UNIMPLEMENTED; // TODO named arguments
            auto argType = TRY(checkNode(node->child(i)->value()));
            auto expectedType = fType->arg(i);
            if (! isAssignable(expectedType, argType))
                return error(node->child(i)->loc(), STR("Argument " << i << " must be of type " << (*expectedType) << ", but got " << (*argType)));
        }
        return fType->returnType();
    }


    // types 

    Type const * Typechecker::checkType(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = checkType ## TYPE(static_cast<ast::TYPE *>(node)); break;
                CASE(Identifier)
                CASE(ArrayType)

#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind());
                UNIMPLEMENTED;
        }
        node->type_ = t;
        return t;
    }

    Type const * Typechecker::checkTypeIdentifier(Identifier * node) {
        auto result = pgm_.getNamedType(node->symbol());
        if (result == nullptr)
            return error(node->loc(), STR("Unknown type " << node->symbol()));
        return result;
    }

    Type const * Typechecker::checkTypeArrayType(ArrayType * node) {
        auto elementType = TRY(checkType(node->elementType()));
        return pgm_.getOrCreateArrayType(elementType);
    }

    // patterns

    Type const * Typechecker::checkPattern(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = checkPattern ## TYPE(static_cast<ast::TYPE *>(node)); break;


#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind());
                UNIMPLEMENTED;
        }
        node->type_ = t;
        return t;
    }


    // helpers

    bool Typechecker::isAssignable(Type const * to, Type const * from) const {
        if (to == from)
            return true;
        return false;
    }

    Type const * Typechecker::checkLValue(Node * node) {
        switch (node->kind()) {
            // local or global variable, already checked to exist, we must only check that its not a constant
            case Kind::Identifier: {
                auto decl = getDeclaration(static_cast<Identifier *>(node)->symbol());
                ASSERT(decl != nullptr);
                switch (decl->kind()) {
                    case Kind::LetDecl:
                    case Kind::GlobalDecl:
                    case Kind::Arg:
                        break;
                    case Kind::ConstDecl:
                        return error(node->loc(), STR("Cannot assign to constant " << static_cast<Identifier *>(node)->symbol()));
                    case Kind::Function:
                        return error(node->loc(), STR("Cannot assign to function " << static_cast<Identifier *>(node)->symbol()));
                    default:
                        UNREACHABLE;
                }
                break;
            }
            // valid member of valid object is always an l-value
            case Kind::Member:
                break;;
            case Kind::BinaryOp:
                switch (static_cast<BinaryOp *>(node)->op()) {
                    case TokenKind::opSquareOpen:
                        break;
                    default:
                        return error(node->loc(), STR("Not assignable value of type " << (*node->type())));
                }                
                break;
            default:
                // TODO, maybe calls, etc etc. etc. 
                UNIMPLEMENTED;
                return error(node->loc(), STR("Not assignable value of type " << (*node->type())));
        }
        return node->type();
    }

    bool Typechecker::convertsToBool(Type const * t) const {
        if (t == pgm_.boolType())
            return true;
        if (t == pgm_.numType() || t == pgm_.intType())
            return true;
        if (t == pgm_.textType())
            return true;
        // TODO other types
        UNIMPLEMENTED;
        return false;
    }

    Type const * Typechecker::lookupVariable(Symbol name, Node * node) {
        auto decl = getDeclaration(name);
        auto type = decl == nullptr ? nullptr : decl->type();
        if (type == nullptr)
            return error(node->loc(), STR("Unknown variable " << name));
        return type;
    }

    bool Typechecker::alwaysReturns(Node * node) {
        switch (node->kind()) {
            case Kind::Return:
                return true;
            case Kind::Block: {
                Block * block = static_cast<Block *>(node);
                if (block->numChildren() == 0)
                    return false;
                return alwaysReturns(block->child(block->numChildren() - 1));
            }
            case Kind::If: {
                If * ifNode = static_cast<If *>(node);
                if (ifNode->elseCase() == nullptr)
                    return false;
                return alwaysReturns(ifNode->thenCase()) && alwaysReturns(ifNode->elseCase());
            }
            case Kind::Match: {
                UNIMPLEMENTED;
            }
            default:
                return false;
        }
    }



} // namespace kiddo::dolang::ast
