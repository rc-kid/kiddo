#pragma once

#include <unordered_map>
#include <vector>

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
            t.checkProgram();
        }

    private:

        static constexpr Function * STATIC_INITIALIZER = nullptr;

        class LoopGuard;
        class LocalsGuard;

        /** Typechecker context. 
         
            Provides information about the function being checked, its local variables and the availability of break and continue statements. There is one context per function, plus one for the static initializer, i.e. the initializers of top level declarations, which has no function associated with it. Lexical scopes within the function are handled by the LocalsGuard and global variables and functions are kept in the typechecker itself.
            
            Contexts are created and destroyed in RAII fashion as the typechecker traverses the AST, hence all contexts live on stack, and the typechecker has pointer to the current context at all times. 
         */
        class Context {
        public:

            /** Creates new context for given function, or for the static initializer, if the function is STATIC_INITIALIZER. 
             */
            Context(Typechecker * tc, Function * f):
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

            /** Returns the parent context, or nullptr if this is the static initializer.
             */
            Context * parent() const { return parent_; }

            /** Returns the current function, or nullptr if in the static initializer. 
             */
            Function * function() const { return function_; }

            /** Returns the declaration of the local variable with the given name visible in the current scope, or nullptr if not found. 
             
                Only searches the current function, see Typechecker::getDeclaration() for the full lookup.
             */
            Node const * getLocalDeclaration(Symbol name) const {
                // search from the most recently added variable so that inner scopes shadow the outer ones
                for (auto it = locals_.rbegin(); it != locals_.rend(); ++it)
                    if (it->name == name)
                        return it->decl;
                return nullptr;
            }

            /** Adds a new local variable to the current scope.
             
                Returns the type of the variable if successful. Takes the name of the variable, the declaring node and the type of the variable as arguments. Variables from outer scopes can be shadowed, but function arguments cannot.
             */
            Type const * addVariable(Symbol name, Node const * node, Type const * type) {
                for (size_t i = 0; i < locals_.size(); ++i) {
                    if (locals_[i].name != name)
                        continue;
                    if (i >= scopeStart_)
                        return tc_->error(node->loc(), STR("Variable " << name << " already defined in this scope"));
                    if (locals_[i].decl->kind() == Kind::Arg)
                        return tc_->error(node->loc(), STR("Variable " << name << " shadows function argument"));
                }
                locals_.push_back(Local{name, node});
                return type;
            }

        private:

            friend class LoopGuard;
            friend class LocalsGuard;

            /** Local variable, i.e. its name and declaration. 
             */
            struct Local {
                Symbol name;
                Node const * decl;
            };

            Typechecker * tc_ = nullptr;
            Context * parent_ = nullptr;
            Function * function_ = nullptr;

            bool allowBreak_ = false;
            bool allowContinue_ = false;

            // function arguments and currently visible local variables in the order of their declaration
            std::vector<Local> locals_;
            // index of the first local variable that belongs to the current scope
            size_t scopeStart_ = 0;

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

        /** RAII guard for lexical scopes.
         
            Starts new scope in the given context when created. When destroyed, removes all local variables declared in the scope and returns to the previous one.
         */
        class LocalsGuard {
        public:

            LocalsGuard(Context * ctx):
                ctx_{ctx},
                oldScopeStart_{ctx->scopeStart_} {
                ctx_->scopeStart_ = ctx_->locals_.size();
            }

            LocalsGuard(LocalsGuard const &) = delete;
            LocalsGuard & operator = (LocalsGuard const &) = delete;

            ~LocalsGuard() {
                ASSERT(ctx_->scopeStart_ <= ctx_->locals_.size());
                ctx_->locals_.erase(ctx_->locals_.begin() + ctx_->scopeStart_, ctx_->locals_.end());
                ctx_->scopeStart_ = oldScopeStart_;
            }

        private:

            Context * ctx_;
            size_t oldScopeStart_;
        }; // Typechecker::LocalsGuard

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

        /** Returns the declaration of the variable or function with the given name, or nullptr if not found.
         
            Searches the local variables of the current function first, then those of the enclosing functions and finally the globals.
         */
        Node const * getDeclaration(Symbol name) const {
            for (Context const * ctx = ctx_; ctx != nullptr; ctx = ctx->parent()) {
                Node const * decl = ctx->getLocalDeclaration(name);
                if (decl != nullptr)
                    return decl;
            }
            auto it = globals_.find(name);
            return it == globals_.end() ? nullptr : it->second;
        }

        /** Adds new global variable, constant or function. 
         
            Returns the type of the global if successful.
         */
        Type const * addGlobal(Symbol name, Node const * node, Type const * type) {
            if (! globals_.emplace(name, node).second)
                return error(node->loc(), STR("Variable " << name << " already defined in this scope"));
            return type;
        }

        /** Returns true if the given node always returns from a function, i.e. if all paths on it are terminated with return statements. 
         */
        bool alwaysReturns(Node * node); 

        nullptr_t error(Location loc, String msg) {
            pgm_.error(loc, std::move(msg));
            return nullptr;
        }

        Program & pgm_;

        /** Declarations of global variables, constants and functions. 
         
            We store the declaration so that we can get to the AST information, particularly useful for function calls.
         */
        std::unordered_map<Symbol, Node const *> globals_;

        /** The context for the current function being checked. 
         */
        Context * ctx_ = nullptr;

    }; // ast::Typechecker

} // namespace kiddo::dolang::ast