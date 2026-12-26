#pragma once

#include <functional>
#include <vector>

#include <kiddo/dolang/ast_symbol.h>

/** Dolang metadata descriptors 
 */
namespace kiddo::dolang2::ast {

    class Program;

    enum class TypeKind {
        Named,
        Array,
        Map,
        Tuple,
        Function,
    };

    class Type {
    public:
        class Named;
        class Array;
        class Map;
        class Tuple;
        class Function;

        TypeKind kind() const { return kind_; }

    protected:
        Type(TypeKind kind): kind_{kind} { }

    private:

        TypeKind const kind_;
    }; // ast::Type

    class Type::Named : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Named;

        Symbol name() const { return name_; }


    private:

        friend class Program;

        Named(Symbol name):
            Type{KIND},
            name_{name} {
        }

        Symbol name_;
    }; 

    class Type::Array : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Array;

    }; 

    class Type::Map : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Map;

    }; 

    class Type::Tuple : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Tuple;

    };

    /** Canonical function type. 
     
        Keeps no names or default values and verifies assignments between function calls.  
     */
    class Type::Function : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Function;

        Type const * ret() const { return ret_; }

        uint32_t numArgs() const { return static_cast<uint32_t>(args_.size()); }

    private:

        friend class Program;

        Function(Type const * ret, std::vector<Type const *> args):
            Type{KIND},
            ret_{ret},
            args_{std::move(args)} {
        }

        Function(Function &&) = default;

        Type const * ret_;
        std::vector<Type const *> args_;

        struct Hash {
            size_t operator()(Type::Function const * t) const {
                size_t h = std::hash<Type const *>{}(t->ret_);
                for (auto const & arg : t->args_)
                    h = h * 31 + std::hash<Type const *>{}(arg);
                return h;
            }
        };

        struct Eq {
            bool operator()(Type::Function const * a, Type::Function const * b) const {
                return a->ret_ == b->ret_ && a->args_ == b->args_;
            }            
        };
    }; 

} // namespace kiddo::dolang
