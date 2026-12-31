#pragma once

#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast_type.h>

namespace kiddo::dolang::ast {

    /** doLang typechecker 
     
        Determines type for every AST node. If type cannot be found, the offending node is left with nullptr and the ast::Program is marked as having an error together with the error message and location. Modifiers the program and its associated AST in place. 
    */
    class Typechecker {
    public:

        static void typecheck(Program & program) {
            Typechecker t{program};
            Context globals{& t};
            t.checkProgram();
        }

    private:

        class LoopGuard;

        /** Typechecker context. 
         
            Provides information about local variables (and their liveness & types), current function and the availability of break and continue statements. Contexts are nested per function and per block scope so that variables are only visible in the scope they are defined in. Contexts are created and destroyed in RAII fashion as the typechecker traverses the AST, hence all contexts live on stack, and the typechecker has pointer to the current context at all times. 
         */
        class Context {
        public:

            /** Creates new context on top of the existing one. 
             
                This constructor is used for block, non-function scopes. The new context inherits the current function and the break/continue availability from the parent context.
             */
            Context(Typechecker * tc):
                tc_{tc},
                parent_{tc->ctx_} 
            {
                if (parent_ != nullptr) {
                    function_ = parent_->function_;
                    allowBreak_ = parent_->allowBreak_;
                    allowContinue_ = parent_->allowContinue_;
                }
                tc_->ctx_ = this;
            }

            /** Creates new context for given function. 
             
                This constructor is used for function scopes. The new context is initialized with the given function and has no parent context.
             */
            Context(Typechecker * tc,Function * f):
                tc_{tc},
                parent_{tc->ctx_},
                function_{f} 
            {
                tc_->ctx_ = this;
            }

            /** Destroys the context and restores the parent context.
             */
            ~Context() {
                tc_->ctx_ = parent_;
            }

            /** Returns true if break statements are allowed in the current context (i.e. we are inside match or loop body. 
             */
            bool allowBreak() const { return allowBreak_; }

            /** Returns true if continue statements are allowed in the current context (i.e. we are inside a loop body).
             */
            bool allowContinue() const { return allowContinue_; }

            /** Returns the parent context, or nullptr if we are at the global scope.
             */
            Context * parent() const { return parent_; }

            /** Returns the current function, or nullptr if at the global scope. 
             
                Note the function may come from a parent context transitively if we in a block context instead.
             */
            Function * function() const { return function_; }
            
            /** Returns the type of the variable with the given name, or nullptr if not found.
             */
            Type const * getVariable(Symbol name) const {
                auto decl = getDeclaration(name);
                return decl == nullptr ? nullptr :decl->type();
            }

            /** Returns the declaration ast of the variable with the given name, or nullptr if not found.
             */
            Node const * getDeclaration(Symbol name) const {
                Context const * ctx = this;
                while (ctx != nullptr) {
                    auto i = ctx->declarations_.find(name);
                    if (i != ctx->declarations_.end())
                        return i->second;
                    ctx = ctx->parent_;
                }
                return nullptr;
            }

            /** Adds a new variable to the context.
             
                Returns the type of the variable if successful. Takes the name of the variable, the declaring node and the type of the variable as arguments. 
             */
            Type const * addVariable(Symbol name, Node * node, Type const * type) {
                if (declarations_.find(name) != declarations_.end())
                    return tc_->error(node->loc(), STR("Variable " << name << " already defined in this scope"));
                declarations_[name] = node;
                return type;
            }

        private:

            friend class LoopGuard;

            Typechecker * tc_ = nullptr;
            Context * parent_ = nullptr;
            Function * function_ = nullptr;

            bool allowBreak_ = false;
            bool allowContinue_ = false;

            // we store the declaration so that we can get to the AST information, particularly useful for function calls
            std::unordered_map<Symbol, Node const *> declarations_;

        }; // Typechecker::Context

        /** RAII guard for loop context information.
         
            Enables loop context when created and restores previous values when destroyed. This is used to allow break and continue statements inside loops, but not outside.
         */
        class LoopGuard {
        public:

            LoopGuard(Context * ctx):
                ctx_{ctx},
                oldAllowBreak_{ctx->allowBreak_},
                oldAllowContinue_{ctx->allowContinue_} {
                ctx_->allowBreak_ = true;
                ctx_->allowContinue_ = true;
            }

            ~LoopGuard() {
                ASSERT(ctx_->allowBreak_ == true);
                ASSERT(ctx_->allowContinue_ == true);
                ctx_->allowBreak_ = oldAllowBreak_;
                ctx_->allowContinue_ = oldAllowContinue_;
            }

        private:

            Context * ctx_;
            bool oldAllowBreak_;
            bool oldAllowContinue_;
        }; // Typechecker::LoopGuard

        Typechecker(Program & program):
            pgm_{program} {
        }

        /** Checks the whole program. 
         
            Very similar to a block, but also checks that all top-level definitions are valid.
         */
        void checkProgram();

        /** Normal program typechecks.
         */
        Type const * checkNode(Node * node);
        Type const * checkBlock(Block * node);
        Type const * checkIdentifier(Identifier * node);
        Type const * checkNumber(Number * node);
        Type const * checkBoolean(Boolean * node);
        Type const * checkText(Text * node);
        Type const * checkArrayLiteral(ArrayLiteral * node);
        Type const * checkArg(Arg * node);
        Type const * checkFunction(Function * node);
        Type const * checkVarDecl(VarDecl * node);
        Type const * checkGlobalDecl(GlobalDecl * node);
        Type const * checkConstDecl(ConstDecl * node);
        Type const * checkLetDecl(LetDecl * node);
        Type const * checkBreak(Break * node);
        Type const * checkContinue(Continue * node);
        Type const * checkReturn(Return * node);
        Type const * checkIf(If * node);
        Type const * checkWhile(While * node);
        Type const * checkFor(For * node);
        Type const * checkAssign(Assign * node);
        Type const * checkTest(Test * node);
        Type const * checkBinaryOp(BinaryOp * node);
        Type const * checkUnaryOp(UnaryOp * node);
        Type const * checkCall(Call * node);

        /** Type definition typechecks
         */
        Type const * checkType(Node * node);
        Type const * checkTypeIdentifier(Identifier * node);
        Type const * checkTypeArrayType(ArrayType * node);

        /** Pattern typechecks
         */
        Type const * checkPattern(Node * node);

        


        bool isAssignable(Type const * to, Type const * from) const;

        /** Returns true if already typechecked value is l-value, ie. can be assigned to.
         */
        Type const * checkLValue(Node * node);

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