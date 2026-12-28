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

        static bool isAssignable(Type const * to, Type const * from);

    private:

        class FunctionContext {
        public:
            FunctionContext(Typechecker * tc, Function * f):
                tc_{tc},
                old_{tc->f_} {
                tc_->f_ = f;
            }

            ~FunctionContext() {
                tc_->f_ = old_;
            }

            FunctionContext(FunctionContext const &) = delete;
            FunctionContext & operator = (FunctionContext const &) = delete;

        private:
            Typechecker * tc_;
            Function * old_;

        }; // Typechecker::FunctionContext

        Typechecker(Program & program):
            pgm_{program} {
        }

        /** Normal program typechecks.
         */
        Type const * checkNode(Node * node);
        Type const * checkBlock(Block * node);
        Type const * checkIdentifier(Identifier * node);
        Type const * checkNumber(Number * node);
        Type const * checkText(Text * node);
        Type const * checkArg(Arg * node);
        Type const * checkFunction(Function * node);
        Type const * checkReturn(Return * node);
        Type const * checkBinaryOp(BinaryOp * node);
        /** Type definition typechecks
         */

        Type const * checkType(Node * node);
        Type const * checkTypeIdentifier(Identifier * node);


        /** Pattern typechecks
         */
        Type const * checkPattern(Node * node);

        



        Type const * lookupVariable(Symbol name, Node * node);

        nullptr_t error(Location loc, String msg) {
            pgm_.error(loc, std::move(msg));
            return nullptr;
        }


        Program & pgm_;
        Function * f_ = nullptr;

    }; // ast::Typechecker

} // namespace kiddo::dolang2::ast