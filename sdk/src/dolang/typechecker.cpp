#include <kiddo/dolang/typechecker.h>

namespace kiddo::dolang {

#define TRY(X) ({ auto result = X; if (! result) return nullptr; std::move(result); })


    meta::Type const * Typechecker::getTypeFor(ast::Node * node) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE const *>(node); __VA_ARGS__ break; }
            CASE(ast::Error,
            )
            // Program simply checks all statements in it and then returns void, if everything in the program typechecks
            CASE(ast::Program,
                for (ast::Node * child : *n)
                    TRY(getTypeFor(child));
                node->type = ctx_.voidType();
            )
            // named function
            CASE(ast::NamedFunction,
                if (n->isMethod()) {
                    // is there a valid object for the method? 
                    UNIMPLEMENTED;
                }
                // get return type, which may be void
                if (n->returnType) {
                    TRY(getTypeFor(n->returnType.get()));
                }
                TRY(getTypeFor(n->args.get()));

                UNIMPLEMENTED;
            )
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        return node->type;
    }

} // namespace kiddo::dolang