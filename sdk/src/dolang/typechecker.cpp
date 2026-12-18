#include <kiddo/dolang/typechecker.h>

namespace kiddo::dolang {


    Type const * Typechecker::typecheck(ast::Node * node) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE *>(node); __VA_ARGS__ break; }
            // Program simply checks all statements in it and then returns void, if everything in the program typechecks
            CASE(ast::Program,
                for (ast::Node * child : *n)
                    TRY_ORELSE(typecheck(child), return nullptr);
                node->type = ctx_.voidType();
            )
            CASE(ast::Number,
                node->type = ctx_.numType();
            )
            CASE(ast::Block,
                Type const * last = ctx_.voidType();
                for (ast::Node * child : *n)
                    last = TRY_ORELSE(typecheck(child), return nullptr);
                node->type = last;
            )
            CASE(ast::Return, 
                if (n->value == nullptr) {
                    ASSERT(f_ != nullptr);
                    if (f_->type()->ret() != ctx_.voidType()) {
                        // TODO type printing
                        ctx_.error(n->loc, STR("Must return value of type "));
                        return nullptr;
                    }
                    n->type = ctx_.voidType();
                } else {
                    auto retType = TRY_ORELSE(typecheck(n->value.get()), return nullptr);
                    if (f_->type()->ret() != retType) {
                        // TODO type printing
                        ctx_.error(n->loc, STR("Must return value of type "));
                        return nullptr;
                    }
                    n->type = TRY_ORELSE(typecheck(n->value.get()), return nullptr);
                }
                // TODO mark the block as returning a value so that we can disallow any statements after return? 
            )
            CASE(ast::SymbolName,
                node->type = TRY_ORELSE(getTypeForVariable(n->name, n), return nullptr);
            )
            // named function or method
            CASE(ast::NamedFunction,
                TRY_ORELSE(n->isMethod() ? getTypeForNamedMethod(n) : getTypeForNamedFunction(n), return nullptr);
            )
#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        return node->type;
    }

    Type const * Typechecker::getTypeFor(ast::Node * node) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE *>(node); __VA_ARGS__ break; }
            CASE(ast::SymbolName,
                node->type = ctx_.get(n->name);
                // TODO if node type is nullptr the type was not found
            )
#undef CASE
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        return node->type;
    }


    Type const * Typechecker::getTypeForNamedFunction(ast::NamedFunction * n) {
        // get return type, which may be void
        Type const * returnType = ctx_.voidType();
        if (n->returnType)
            returnType = TRY_ORELSE(getTypeFor(n->returnType.get()), return nullptr);
        // typecheck arguments, which may be empty 
        // TODO also make sure we parse the signature itself with the argument names
        std::vector<Type const *> args;
        TRY_ORELSE(getTypeForFunctionArguments(n->args.get(), args), return nullptr);
        FunctionType const * funType = ctx_.function(returnType, std::move(args));
        FunctionSignature const * funSig = ctx_.functionSignature(funType, n);
        // TODO add the function type to the context so that we can typecheck the arguments
        // typecheck the body itself
        {
            FunctionContext _{this, funSig};
            // TODO check that body returns the correct type
            TRY_ORELSE(typecheck(n->body.get()), return nullptr);
        }
        n->type = funSig;
        return funType;
    }

    Type const * Typechecker::getTypeForNamedMethod(ast::NamedFunction * n) {
        UNIMPLEMENTED;
    }

    Type const * Typechecker::getTypeForFunctionArguments(ast::Node * node, std::vector<Type const *> & args) {
        // empty arguments, nothing to do
        if (node != nullptr) {
            ast::List * l = node->as<ast::List>();
            ASSERT(l != nullptr);
            for (ast::Node * child : *l) {
                ast::Arg * arg = child->as<ast::Arg>();
                ASSERT(arg != nullptr);
                arg->type = TRY_ORELSE(getTypeFor(arg->typeAst.get()), return nullptr);
                args.push_back(arg->type);
            }
        }
        return ctx_.voidType();
    }

    Type const * Typechecker::getTypeForVariable(Symbol name, ast::Node * node) {
        // TODO this only works for local variables now, must be extended with globals and should also be extended from figuring out captured variables and struff, which we can then embed in the ast itself
        ASSERT(f_ != nullptr);
        ast::Arg const * arg = f_->ast()->getArg(name);
        if (arg == nullptr) {
            ctx_.error(node->loc, STR("Unknown variable " << name));  
            return nullptr;
        }
        return arg->type;
    }

} // namespace kiddo::dolang