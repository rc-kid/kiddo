#pragma once

#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast_type.h>

namespace kiddo::dolang::ast {

    class Typechecker {
    public:

        static void typecheck(Program & program) {
            Typechecker t{program};
            Context globals{& t};
            t.checkNode(program.root());
        }

    private:

        class Context {
        public:

            Context(Typechecker * tc):
                tc_{tc},
                parent_{tc->ctx_},
                function_{parent_ == nullptr ? nullptr : parent_->function_} {
                tc_->ctx_ = this;
            }

            Context(Typechecker * tc,Function * f):
                tc_{tc},
                parent_{tc->ctx_},
                function_{f} 
            {
                tc_->ctx_ = this;
            }

            ~Context() {
                tc_->ctx_ = parent_;
            }

            bool isGlobal() const { return parent_ == nullptr; }

            Context * parent() const { return parent_; }

            Function * function() const { return function_; }
            
            Type const * getVariable(Symbol name) const {
                Context const * ctx = this;
                while (ctx != nullptr) {
                    auto i = ctx->variables_.find(name);
                    if (i != ctx->variables_.end())
                        return i->second;
                    ctx = ctx->parent_;
                }
                return nullptr;
            }

            Type const * addVariable(Symbol name, Node * node, Type const * type) {
                if (variables_.find(name) != variables_.end())
                    return tc_->error(node->loc(), STR("Variable " << name << " already defined in this scope"));
                variables_[name] = type;
                return type;
            }

        public:
            Typechecker * tc_ = nullptr;
            Context * parent_ = nullptr;
            Function * function_ = nullptr;

            std::unordered_map<Symbol, Type const *> variables_;

        }; // Typechecker::Context

        Typechecker(Program & program):
            pgm_{program} {
        }

        /** Normal program typechecks.
         */
        Type const * checkNode(Node * node);
        Type const * checkBlock(Block * node);
        Type const * checkIdentifier(Identifier * node);
        Type const * checkNumber(Number * node);
        Type const * checkBoolean(Boolean * node);
        Type const * checkText(Text * node);
        Type const * checkArg(Arg * node);
        Type const * checkFunction(Function * node);
        Type const * checkReturn(Return * node);
        Type const * checkIf(If * node);
        Type const * checkWhile(While * node);
        Type const * checkFor(For * node);
        Type const * checkTest(Test * node);
        Type const * checkBinaryOp(BinaryOp * node);
        Type const * checkCall(Call * node);
        /** Type definition typechecks
         */

        Type const * checkType(Node * node);
        Type const * checkTypeIdentifier(Identifier * node);


        /** Pattern typechecks
         */
        Type const * checkPattern(Node * node);

        


        bool isAssignable(Type const * to, Type const * from) const;

        /** Returns true if given type can be implicitly converted to boolean, i.e. if it can be used in conditional expressions. 
         */
        bool convertsToBool(Type const * t) const; 

        Type const * lookupVariable(Symbol name, Node * node);

        /** Returns true if the given node always returns from a function, i.e. if all paths on it are terminated with return statements. 
         */
        bool alwaysReturns(Node * node); 

        nullptr_t error(Location loc, String msg) {
            pgm_.error(loc, std::move(msg));
            return nullptr;
        }

        Program & pgm_;
        Context * ctx_ = nullptr;

    }; // ast::Typechecker

} // namespace kiddo::dolang::ast