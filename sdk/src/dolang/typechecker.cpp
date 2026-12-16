#include <kiddo/dolang/typechecker.h>

namespace kiddo::dolang {


    meta::Type const * Typechecker::getTypeFor(ast::Node * node) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE *>(node); __VA_ARGS__ break; }
            // Program simply checks all statements in it and then returns void, if everything in the program typechecks
            CASE(ast::Program,
                for (ast::Node * child : *n)
                    TRY_ORELSE(getTypeFor(child), return nullptr);
                node->type = ctx_.voidType();
            )
            CASE(ast::Block,
                meta::Type const * last = ctx_.voidType();
                for (ast::Node * child : *n)
                    last = TRY_ORELSE(getTypeFor(child), return nullptr);
                node->type = last;
            )
            CASE(ast::Return, 
                if (n->value == nullptr)
                    n->type = ctx_.voidType();
                else
                    n->type = TRY_ORELSE(getTypeFor(n->value.get()), return nullptr);
                // TODO mark the block as returning a value so that we can disallow any statements after return? 
            )
            // named function or method
            CASE(ast::NamedFunction,
                TRY_ORELSE(n->isMethod() ? getTypeForNamedMethod(n) : getTypeForNamedFunction(n), return nullptr);
            )
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        return node->type;
    }

    meta::Type const * Typechecker::getTypeForNamedFunction(ast::NamedFunction * n) {
        // get return type, which may be void
        meta::Type const * returnType = ctx_.voidType();
        if (n->returnType)
            returnType = TRY_ORELSE(getTypeFor(n->returnType.get()), return nullptr);
        // typecheck arguments, which may be empty 
        // TODO also make sure we parse the signature itself with the argument names
        std::vector<meta::Type const *> args;
        TRY_ORELSE(getTypeForFunctionArguments(n->args.get(), args), return nullptr);
        meta::FunctionType const * funType = ctx_.function(returnType, std::move(args));
        // TODO add the function type to the context so that we can typecheck the arguments
        // typecheck the body itself
        // TODO check that body returns the correct type
        TRY_ORELSE(getTypeFor(n->body.get()), return nullptr);

        n->type = funType;
        return funType;
    }

    meta::Type const * Typechecker::getTypeForNamedMethod(ast::NamedFunction * n) {
        UNIMPLEMENTED;
    }


    meta::Type const * Typechecker::getTypeForFunctionArguments(ast::Node * node, std::vector<meta::Type const *> & args) {
        // empty arguments, nothing to do
        if (node != nullptr) {
            ASSERT(node->kind == ast::Kind::List);
            ast::List * l = static_cast<ast::List *>(node);
            for (ast::Node * child : *l) {
                auto arg = dynamic_cast<ast::Arg const *>(child);
                if (arg == nullptr) {
                    LOG(LL_ERROR, "Expected argument node, got " << child->kind);
                    UNIMPLEMENTED;
                }
                args.push_back(TRY_ORELSE(getTypeFor(arg->type.get()), return nullptr));
            }
        }
        return ctx_.voidType();
    }


} // namespace kiddo::dolang