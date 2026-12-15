#pragma once

#include <kiddo/dolang/metadata.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang {



    /** Dolang Typechecker. 
     
        Assigns a type to each and every ast node. 
     */
    class Typechecker {
    public:

        static meta::Type const * check(ast::Node * node) {
            Typechecker t;
            return t.getTypeFor(node);
        }

    private:

        meta::Type const * getTypeFor(ast::Node * node);

    }; 

} // namespace kiddo::dolang