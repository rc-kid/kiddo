#pragma once

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <kiddo/kiddo.h>
#include <kiddo/dolang/symbol.h>
#include <kiddo/dolang/ast.h>

/** Dolang metadata descriptors 
 */
namespace kiddo::dolang::meta {




    class FunctionType;

    class Type {
    public:

    }; // kiddo::dolang::type

    class NamedType : public Type {
    public:
        Symbol name;

    private:
        friend class Type;
        friend class Context;

        NamedType(Symbol name):
            name{name} {
        }
    }; 

    class ArrayType : public Type {

    };

    class MapType: public Type {

    };

    class TupleType : public Type {

    };

    /** Canonical function type. 
     
        Keeps no names or default values and verifies assignments between function calls.  
     */
    class FunctionType : public Type {
    public:
        Type const * ret() const { return ret_; }

        
    private:

        friend class Type;
        friend class Context;

        Type const * ret_;
        std::vector<Type const *> args_;

        FunctionType(Type const * ret, std::vector<Type const *> args):
            ret_{ret},
            args_{std::move(args)} {
        }

        FunctionType(FunctionType &&) = default;

        struct Hash {
            size_t operator()(FunctionType const * t) const {
                size_t h = std::hash<Type const *>{}(t->ret_);
                for (auto const & arg : t->args_)
                    h = h * 31 + std::hash<Type const *>{}(arg);
                return h;
            }
        };

        struct Eq {
            bool operator()(FunctionType const * a, FunctionType const * b) const {
                return a->ret_ == b->ret_ && a->args_ == b->args_;
            }            
        };

    };

    /** Container for all metadata
     */
    class Context {
    public:

        Context() {
            named_.insert(std::make_pair(Symbol{""}, new NamedType{Symbol{""}}));
            named_.insert(std::make_pair(Symbol{"int"}, new NamedType{Symbol{"int"}}));
            named_.insert(std::make_pair(Symbol{"num"}, new NamedType{Symbol{"num"}}));
            named_.insert(std::make_pair(Symbol{"bool"}, new NamedType{Symbol{"bool"}}));
            named_.insert(std::make_pair(Symbol{"text"}, new NamedType{Symbol{"text"}}));
        }

        /** Deletes all types created by the context. Any type pointers obtained from it (including those stored in the ast nodes) are invalid afterwards.
         */
        ~Context() {
            for (auto & i : named_)
                delete i.second;
            for (auto * f : functions_)
                delete f;
        }

        /** The context owns the types, so copying it would delete them twice.
         */
        Context(Context const &) = delete;
        Context & operator = (Context const &) = delete;

        Type const * integer() { return named_[Symbol{"int"}]; }
        Type const * number() { return named_[Symbol{"num"}]; }
        Type const * boolean() { return named_[Symbol{"bool"}]; }
        Type const * text() { return named_[Symbol{"text"}]; }
        Type const * voidType() { return named_[Symbol{""}]; }

        FunctionType const * function(Type const * ret, std::vector<Type const *> args) {
            FunctionType candidate{ret, std::move(args)};
            auto i = functions_.find(&candidate);
            if (i != functions_.end())
                return *i;
            FunctionType * result = new FunctionType{std::move(candidate)};
            functions_.insert(result);
            return result;
        }

        NamedType * getOrCreate(Symbol name) {
            auto i = named_.find(name);
            if (i == named_.end()) {
                NamedType * x = new NamedType{name};
                i = named_.insert(std::make_pair(name, x)).first;
            }
            return i->second;
        }

    private:

        std::unordered_map<Symbol, NamedType *> named_;
        std::unordered_set<FunctionType *, FunctionType::Hash, FunctionType::Eq> functions_;

    }; // meta::Context



} // namespace kiddo::dolang