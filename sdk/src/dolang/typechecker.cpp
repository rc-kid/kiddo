#include <kiddo/dolang/typechecker.h>

namespace kiddo::dolang {

    Type const * Typechecker::typecheck(ast::Node * node) {
        Type const * t = nullptr;
        switch (node->kind) {
#define CASE(TYPE) case ast::TYPE::KIND: t = check ## TYPE(static_cast<ast::TYPE *>(node)); break;
            CASE(Program)
            CASE(Number)
            CASE(Block)
            CASE(Return)
            CASE(SymbolName)
            CASE(NamedFunction)
            CASE(BinaryOp)
#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        node->type = t;
        return t;
    }

    /** Program simply checks all statements in it and then returns void, if everything in the program typechecks.
     */
    Type const * Typechecker::checkProgram(ast::Program * n) {
        for (ast::Node * child : *n)
            TRY_ORELSE(typecheck(child), return nullptr);
        return ctx_.voidType();
    }

    Type const * Typechecker::checkNumber(ast::Number *) {
        return ctx_.numType();
    }

    Type const * Typechecker::checkBlock(ast::Block * n) {
        Type const * last = ctx_.voidType();
        for (ast::Node * child : *n)
            last = TRY_ORELSE(typecheck(child), return nullptr);
        return last;
    }

    Type const * Typechecker::checkReturn(ast::Return * n) {
        // TODO mark the block as returning a value so that we can disallow any statements after return?
        ASSERT(f_ != nullptr);
        Type const * expected = f_->type->as<FunctionType>()->ret();
        if (n->value == nullptr) {
            // TODO type printing
            if (! isAssignable(expected, ctx_.voidType()))
                return ctx_.error(n->loc, STR("Must return value of type "));
            return ctx_.voidType();
        } else {
            auto retType = TRY_ORELSE(typecheck(n->value.get()), return nullptr);
            // TODO type printing
            if (! isAssignable(expected, retType))
                return ctx_.error(n->loc, STR("Must return value of type "));
            return retType;
        }
    }

    Type const * Typechecker::checkSymbolName(ast::SymbolName * n) {
        return lookupVariable(n->name, n);
    }

    Type const * Typechecker::checkNamedFunction(ast::NamedFunction * n) {
        if (n->isMethod())
            return checkNamedMethod(n);
        // resolve the signature and store it in the node before checking the body so that the body can see it (on failure typecheck() resets the type to nullptr)
        Type const * funType = TRY_ORELSE(funTypeToType(n), return nullptr);
        n->type = funType;
        {
            FunctionContext _{this, n};
            // TODO check that body returns the correct type
            TRY_ORELSE(typecheck(n->body.get()), return nullptr);
        }
        return funType;
    }

    Type const * Typechecker::checkNamedMethod(ast::NamedFunction * n) {
        UNIMPLEMENTED;
    }

    Type const * Typechecker::checkBinaryOp(ast::BinaryOp * n) {
        auto lhs = TRY_ORELSE(typecheck(n->left.get()), return nullptr);
        auto rhs = TRY_ORELSE(typecheck(n->right.get()), return nullptr);
        switch (n->op()) {
            case TokenKind::opAdd:
            case TokenKind::opSub:
            case TokenKind::opMul:
            case TokenKind::opDiv:
                if (lhs == ctx_.numType() && rhs == ctx_.numType())
                    return ctx_.numType();
                UNIMPLEMENTED;
                break;
            default:
                UNIMPLEMENTED;
        }
        UNREACHABLE;
    }

    Type const * Typechecker::toType(ast::Node * node) {
        Type const * t = nullptr;
        switch (node->kind) {
            case ast::SymbolName::KIND: {
                Symbol name = static_cast<ast::SymbolName *>(node)->name;
                t = ctx_.namedType(name);
                if (t == nullptr)
                    return ctx_.error(node->loc, STR("Unknown type " << name));
                break;
            }
            case ast::FunType::KIND:
                t = funTypeToType(static_cast<ast::FunType *>(node));
                break;
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        node->type = t;
        return t;
    }

    Type const * Typechecker::funTypeToType(ast::FunType * n) {
        // get return type, which may be void
        Type const * returnType = ctx_.voidType();
        if (n->returnType)
            returnType = TRY_ORELSE(toType(n->returnType.get()), return nullptr);
        // typecheck arguments, which may be empty
        std::vector<Type const *> args;
        TRY_ORELSE(argsToTypes(n->args.get(), args), return nullptr);
        return ctx_.function(returnType, std::move(args));
    }

    Type const * Typechecker::argsToTypes(ast::Node * node, std::vector<Type const *> & args) {
        // empty arguments, nothing to do
        if (node != nullptr) {
            ast::List * l = node->as<ast::List>();
            ASSERT(l != nullptr);
            for (ast::Node * child : *l) {
                ast::Arg * arg = child->as<ast::Arg>();
                ASSERT(arg != nullptr);
                arg->type = TRY_ORELSE(toType(arg->typeAst.get()), return nullptr);
                args.push_back(arg->type);
            }
        }
        return ctx_.voidType();
    }

    Type const * Typechecker::lookupVariable(Symbol name, ast::Node * node) {
        // TODO this only works for local variables now, must be extended with globals and should also be extended from figuring out captured variables and struff, which we can then embed in the ast itself
        ASSERT(f_ != nullptr);
        ast::Arg const * arg = f_->getArg(name);
        if (arg == nullptr)
            return ctx_.error(node->loc, STR("Unknown variable " << name));
        return arg->type;
    }

    bool Typechecker::isAssignable(Type const * to, Type const * from) const {
        // TODO for now types must match exactly, extend with conversions (int -> num), optionals, etc.
        return to == from;
    }

} // namespace kiddo::dolang
