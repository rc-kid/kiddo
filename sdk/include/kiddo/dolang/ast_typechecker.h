#pragma once

#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast_type.h>

namespace kiddo::dolang2::ast {

    class Typechecker {
    public:

        static void typecheck(Program & program) {
            Typechecker t{program};
            t.checkNode(program.root());
        }

    private:

        Typechecker(Program & program):
            pgm_{program} {
        }

        /** Normal program typechecks.
         */
        Type const * checkNode(Node * node);
        Type const * checkBlock(Block * node);
        Type const * checkFunction(Function * node);

        /** Type definition typechecks
         */

        Type const * checkType(Node * node);


        /** Pattern typechecks
         */
        Type const * checkPattern(Node * node);

        


        Program & pgm_;

    }; // ast::Typechecker

} // namespace kiddo::dolang2::ast