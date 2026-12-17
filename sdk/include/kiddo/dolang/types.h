#pragma once

#include <functional>
#include <vector>

#include <kiddo/dolang/symbol.h>

namespace kiddo::dolang::ast {
    class FunType;
}

/** Dolang metadata descriptors 
 */
namespace kiddo::dolang {

    class Context;

    class FunctionType;

    /** Kinds of types, one for each concrete type class (see Type::is() and Type::as()).
     */
    enum class TypeKind {
        Named,
        Array,
        Map,
        Tuple,
        Function,
        FunctionSignature,
    };

    /** Base class of all types. 

        Types are created and owned by the Context and are immutable, so they are always used as `Type const *`. The kind identifies the concrete class of the type, which can be checked with is() and converted to with as().
     */
    class Type {
    public:
        TypeKind const kind;

        /** Returns true if this type is of the given class.
         */
        template<typename T>
        bool is() const { return kind == T::KIND; }

        /** Converts the type to given class, or returns nullptr if the class does not match.

            Similar to ast::Node::as(), this only checks the exact class, i.e. the cast must be to the actual class of the type.
         */
        template<typename T>
        T const * as() const {
            if (kind == T::KIND)
                return static_cast<T const *>(this);
            else
                return nullptr;
        }

    protected:
        Type(TypeKind kind): kind{kind} { }

    }; // Type

    class NamedType : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Named;

        Symbol name;

    private:
        friend class Type;
        friend class Context;

        NamedType(Symbol name):
            Type{KIND},
            name{name} {
        }
    }; // NamedType

    class ArrayType : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Array;

    private:
        friend class Context;

        ArrayType(): Type{KIND} { }
    }; // ArrayType

    class MapType: public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Map;

    private:
        friend class Context;

        MapType(): Type{KIND} { }
    }; // MapType

    class TupleType : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Tuple;

    private:
        friend class Context;

        TupleType(): Type{KIND} { }
    }; // TupleType

    /** Canonical function type. 
     
        Keeps no names or default values and verifies assignments between function calls.  
     */
    class FunctionType : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Function;

        Type const * ret() const { return ret_; }

        
    private:

        friend class Type;
        friend class Context;

        Type const * ret_;
        std::vector<Type const *> args_;

        FunctionType(Type const * ret, std::vector<Type const *> args):
            Type{KIND},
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

    };  // FunctionType

    /** Function Type with attribute names and default values. 
     */
    class FunctionSignature : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::FunctionSignature;

        FunctionType const * type() const { return type_; }
        ast::FunType const * ast() const { return ast_; }

    private:
        friend class Type;
        friend class Context;

        FunctionSignature(FunctionType const * type, ast::FunType const * ast):
            Type{KIND},
            type_{type},
            ast_{ast} {
        }

        // actual function type, which is canonical and can be used for type checking
        FunctionType const * type_;
        // AST node that describes the full signature (argument names, default values, etc.)
        ast::FunType const * ast_;

        struct Hash {
            size_t operator()(FunctionSignature const * t) const {
                size_t h = std::hash<FunctionType const *>{}(t->type_);
                h = h * 31 + std::hash<ast::FunType const *>{}(t->ast_);
                return h;
            }
        };

        struct Eq {
            bool operator()(FunctionSignature const * a, FunctionSignature const * b) const {
                return (a->type_ == b->type_) && (a->ast_ == b->ast_);
            }            
        };


    }; // FunctionSignature

} // namespace kiddo::dolang
