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
            return t.getTypeFor(node);
        }

    private:

        Typechecker(meta::Context & ctx): 
            ctx_{ctx} {
        }

        meta::Type const * getTypeFor(ast::Node * node);

        meta::Context & ctx_;

    }; 

} // namespace kiddo::dolang