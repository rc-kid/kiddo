#include <kiddo/dolang/typechecker.h>

namespace kiddo::dolang {

#define TRY(X) ({ auto result = X; if (! result) return nullptr; std::move(result); })


    meta::Type const * Typechecker::getTypeFor(ast::Node * node) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE const *>(node); __VA_ARGS__ break; }
            CASE(ast::Error,
            )
            CASE(ast::Program,
                for (ast::Node * child : *n)
                    TRY(getTypeFor(child));
                node->type = ctx_.voidType();
            )
            default:
                LOG(LL_ERROR, "Unhandled node kind " << node->kind);
                UNIMPLEMENTED;
        }
        return node->type;
    }

} // namespace kiddo::dolang