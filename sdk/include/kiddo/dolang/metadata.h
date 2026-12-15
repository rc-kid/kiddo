#pragma once

#include <unordered_map>

#include <kiddo/kiddo.h>
#include <kiddo/dolang/symbol.h>
#include <kiddo/dolang/ast.h>

/** Dolang metadata descriptors 
 */
namespace kiddo::dolang::meta {

    class FunctionType;

    class Type {
    public:

        /** Returns the built-in void type. 
         
            The void type cannot be created or referenced by dolang itself, but is used internally for void returning functions. Internally it reads as a named type with empty name.
         */
        static Type const * Void();

        /** Returns the built-in int type.
         */
        static Type const * Int();

        /** Returns the built-in num type. 
         */
        static Type const * Num();

        /** Returns the built-in bool type.
         */
        static Type const * Bool();

        /** Returns the built-in text type.
         */
        static Type const * Text();

        /** Returns type corresponding to array of given items.
         */
        static Type const * Array(Type const * item);

        /** Returns type corresponding to a map from given keys to values.
         */
        static Type const * Map(Type const * key, Type const * value);

        /** Returns type corresponding to a function. 
         */
        static FunctionType const * Function(Type const * ret, std::vector<Type const *> args);

    }; // kiddo::dolang::type

    class NamedType : public Type {
    public:
        Symbol name;

        static NamedType * getOrCreate(Symbol name, std::function<void(NamedType *)> atInsert = nullptr) {
            auto i = instances_.find(name);
            if (i == instances_.end()) {
                NamedType * x = new NamedType{name};
                if (atInsert != nullptr)
                    atInsert(x);
                i = instances_.insert(std::make_pair(name, x)).first;
            }
            return i->second;
        }

        static void clear() {
            // TODO
        }

    private:
        friend class Type;

        NamedType(Symbol name):
            name{name} {
        }

        static inline std::unordered_map<Symbol, NamedType *> instances_;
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

        Type const * ret_;
        std::vector<Type const *> args_;

        FunctionType(Type const * ret, std::vector<Type const *> args):
            ret_{ret},
            args_{std::move(args)} {
        }

        FunctionType(FunctionType &&) = default;

        static FunctionType const * getOrCreate(Type const * ret, std::vector<Type const *> args) {
            // create on stack first
            FunctionType candidate{ret, std::move(args)};
            auto i = instances_.find(&candidate);
            if (i != instances_.end())
                return *i;
            FunctionType * result = new FunctionType{std::move(candidate)};
            instances_.insert(result);
            return result;
        }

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

        static inline std::unordered_set<FunctionType *, Hash, Eq> instances_;
        
    };

    class EventType : public Type {

    };





    /** POD type singletons.
     
        Simply keep the POD type as 
     */

    inline Type const * Type::Void() {
        return NamedType::getOrCreate(Symbol{""});
    }

    inline Type const * Type::Int() {
        return NamedType::getOrCreate(Symbol{"int"});
    }

    inline Type const * Type::Num() {
        return NamedType::getOrCreate(Symbol{"num"});
    }

    inline Type const * Type::Bool() {
        return NamedType::getOrCreate(Symbol{"bool"});
    }

    inline Type const * Type::Text() {
        return NamedType::getOrCreate(Symbol{"text"});
    }

    inline Type const * Type::Array(Type const * item) {
        UNIMPLEMENTED;
    }   

    inline Type const * Type::Map(Type const * key, Type const * value) {
        UNIMPLEMENTED;
    }

    inline FunctionType const * Type::Function(Type const * ret, std::vector<Type const *> args) {
        return FunctionType::getOrCreate(ret, std::move(args));
    }

} // namespace kiddo::dolang