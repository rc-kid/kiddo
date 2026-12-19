#pragma once

#include <kiddo/dolang/context.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang {

    /** Dolang Typechecker.

        Assigns a type to each and every ast node.
     */
    class Typechecker {
    public:

        static Type const * check(ast::Node * node, Context & ctx) {
            Typechecker t{ctx};
            return t.typecheck(node);
        }

    private:

        /** RAII wrapper for setting function context.
         */
        class FunctionContext {
        public:
            FunctionContext(Typechecker * tc, ast::FunType const * f):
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
            ast::FunType const * old_;
        };

        Typechecker(Context & ctx):
            ctx_{ctx} {
        }

        /** Typechecks the node, stores its type in the node and returns it.

            This is the only place where node types are assigned (with the exception of checkNamedFunction() which stores the function type before checking the body so that the body can see it), the per-kind check methods below only compute and return the type. Returns nullptr and raises error if the node does not typecheck.
         */
        Type const * typecheck(ast::Node * node);

        Type const * checkProgram(ast::Program * n);
        Type const * checkNumber(ast::Number * n);
        Type const * checkBlock(ast::Block * n);
        Type const * checkReturn(ast::Return * n);
        Type const * checkSymbolName(ast::SymbolName * n);
        Type const * checkNamedFunction(ast::NamedFunction * n);
        Type const * checkNamedMethod(ast::NamedFunction * n);
        Type const * checkBinaryOp(ast::BinaryOp * n);

        /** Converts ast in a type specification position (argument types, return types, etc.) to the type it represents. Stores the type in the node and returns it. Unlike typecheck, must only be used on asts in type specification position.
         */
        Type const * toType(ast::Node * node);

        /** Converts function signature (argument types and return type) to its canonical function type.
         */
        Type const * funTypeToType(ast::FunType * n);

        /** Converts the argument list of a function signature to the types of its arguments, which are appended to args. Each Arg node gets its type assigned as well.
         */
        Type const * argsToTypes(ast::Node * node, std::vector<Type const *> & args);

        /** Returns the type of the variable with given name, raising error at node's location if there is no such variable.
         */
        Type const * lookupVariable(Symbol name, ast::Node * node);

        /** Returns true if value of type from can be assigned to (stored in, returned as, passed as argument of) type to.
         */
        bool isAssignable(Type const * to, Type const * from) const;

        // current context, used for interning symbols and literals and for creating types
        Context & ctx_;

        // function whose body is being typechecked, its type is already resolved (see checkNamedFunction())
        ast::FunType const * f_ = nullptr;

    };

} // namespace kiddo::dolang
