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

    class Type::Function : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Function;

    }; 

} // namespace kiddo::dolang
