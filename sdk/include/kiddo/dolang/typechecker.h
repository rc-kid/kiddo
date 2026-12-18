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
            FunctionContext(Typechecker * tc, FunctionSignature const * f):
                tc_{tc},
                old_{tc->f_} {
                tc_->f_ = f;
            }

            ~FunctionContext() {
                tc_->f_ = old_;
            }

        private:
            Typechecker * tc_;
            FunctionSignature const * old_;
        }; 

        friend class FunctionContext;

        Typechecker(Context & ctx): 
            ctx_{ctx} {
        }

        Type const * typecheck(ast::Node * node);

        /** Like typecheck, but expects we are constructing a type name
         */
        Type const * getTypeFor(ast::Node * node);

        Type const * getTypeForNamedFunction(ast::NamedFunction * n);

        Type const * getTypeForNamedMethod(ast::NamedFunction * n);

        Type const * getTypeForFunctionArguments(ast::Node * node, std::vector<Type const *> & args);

        Type const * getTypeForVariable(Symbol name, ast::Node * node);

        // current context, used for interning symbols and literals and for creating types
        Context & ctx_;

        // current function
        FunctionSignature const * f_ = nullptr;

    }; 

} // namespace kiddo::dolang