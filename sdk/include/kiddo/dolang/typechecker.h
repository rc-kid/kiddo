#pragma once

#include <kiddo/dolang/metadata.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang {



    /** Dolang Typechecker. 
     
        Assigns a type to each and every ast node. 
     */
    class Typechecker {
    public:

        static meta::Type const * check(ast::Node * node, meta::Context & ctx) {
            Typechecker t{ctx};
            return t.typecheck(node);
        }

    private:

        Typechecker(meta::Context & ctx): 
            ctx_{ctx} {
        }

        meta::Type const * typecheck(ast::Node * node);

        /** Like typecheck, but expects we are constructing a type name
         */
        meta::Type const * getTypeFor(ast::Node * node);

        meta::Type const * getTypeForNamedFunction(ast::NamedFunction * n);

        meta::Type const * getTypeForNamedMethod(ast::NamedFunction * n);

        meta::Type const * getTypeForFunctionArguments(ast::Node * node, std::vector<meta::Type const *> & args);

        meta::Context & ctx_;

    }; 

} // namespace kiddo::dolang