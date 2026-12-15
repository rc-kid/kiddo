#include <kiddo/dolang/typechecker.h>

namespace kiddo::dolang {

    meta::Type const * Typechecker::getTypeFor(ast::Node * node) {
        switch (node->kind) {
#define CASE(TYPE, ...) case TYPE::KIND: { auto n = static_cast<TYPE const *>(node); __VA_ARGS__ break; }
            CASE(ast::Error,
            )
#undef CASE
            default:
                UNIMPLEMENTED;
        }
        return nullptr;
    }

} // namespace kiddo::dolang