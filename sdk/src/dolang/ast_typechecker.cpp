#include <kiddo/dolang/ast_typechecker.h>

#undef TRY 
/** Tries the given expression. Returns null immediately if it fails.
 */
#define TRY(EXPR) ({ auto kiddo_try_result = EXPR; if (pgm_.hasError()) return nullptr; std::move(kiddo_try_result); })


namespace kiddo::dolang2::ast {

    bool Typechecker::isAssignable(Type const * to, Type const * from) {
        if (to == from)
            return true;
        return false;
    }

    // normal ast

    Type const * Typechecker::checkNode(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = check ## TYPE(static_cast<ast::TYPE *>(node)); break;
            CASE(Block)
            CASE(Identifier)
            CASE(Number)
            CASE(Text)
            // CASE(ArrayLiteral)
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
            // CASE(GlobalDecl)
            // CASE(ConstDecl)
            // CASE(TypeField)
            // CASE(TypeDecl)
            // CASE(EnumDecl)
            // CASE(LetDecl)
            // CASE(Break)
            // CASE(Continue)
            CASE(Return)
            // CASE(If)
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
        }
        node->type_ = t;
        return t;
    }

    Type const * Typechecker::checkBlock(Block * node) {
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

    Type const * Typechecker::checkText([[maybe_unused]] Text * node) {
        return pgm_.textType();
    }

    Type const * Typechecker::checkArg(Arg * node) {
        return TRY(checkType(node->typeAst()));
    }

    Type const * Typechecker::checkFunction(Function * node) {
        // resolve the signature - first the return type, then the arguments
        Type const * returnType = pgm_.voidType();
        if (node->returnTypeAst() != nullptr)
            returnType = TRY(checkType(node->returnTypeAst()));
        // args
        std::vector<Type const *> args;
        for (Arg * arg : * node) {
            args.push_back(TRY(checkNode(arg)));
        }
        Type::Function const * fType = pgm_.functionType(returnType, std::move(args));
        // tentatively set the return type of the function so that it can be accessed from the body - if there is failure, the returned nullptr will override this value to propagate the error
        node->type_ = fType;
        // enter the function, typecheck the body
        {
            FunctionContext ctx{this, node};
            TRY(checkBlock(node->body()));
        }
        // and return
        return fType;
    }

    Type const * Typechecker::checkReturn(Return * node) {
        ASSERT(f_ != nullptr);
        Type const * expected = f_->type()->as<Type::Function>()->ret();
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
                UNIMPLEMENTED;
                break;
            default:
                UNIMPLEMENTED;
        }
        UNREACHABLE;
    }

    // types 

    Type const * Typechecker::checkType(Node * node) {
        Type const * t = nullptr;
        switch (node->kind()) {
#define CASE(TYPE) case TYPE::KIND: t = checkType ## TYPE(static_cast<ast::TYPE *>(node)); break;
                CASE(Identifier)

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

    Type const * Typechecker::lookupVariable(Symbol name, Node * node) {
        // TODO this only works for local variables now, must be extended with globals and should also be extended from figuring out captured variables and struff, which we can then embed in the ast itself
        ASSERT(f_ != nullptr);
        ast::Arg const * arg = f_->getArg(name);
        if (arg == nullptr)
            return error(node->loc(), STR("Unknown variable " << name));
        return arg->type();

    }



} // namespace kiddo::dolang2::ast
