#pragma once

#include <functional>
#include <vector>

#include <kiddo/dolang/ast_symbol.h>

/** Dolang metadata descriptors 
 */
namespace kiddo::dolang::ast {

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

        virtual ~Type() = default;

        TypeKind kind() const { return kind_; }

        /** Returns the number of VM slots required to store value of given type. 
         
            Each slot is 4 bytes wide.
         */
        virtual uint32_t numSlots() const { 
            return 1; 
        }

        template<typename T>
        bool is() const { return kind_ == T::KIND; }

        template<typename T>
        T const * as() const {
            ASSERT(is<T>());
            return static_cast<T const *>(this);
        }

        template<typename T>
        T * as() {
            ASSERT(is<T>());
            return static_cast<T *>(this);
        }

        virtual void printTo(Writer & w) const = 0;

    protected:
        Type(TypeKind kind): kind_{kind} { }

    private:

        TypeKind const kind_;
    }; // ast::Type

    class Type::Named : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Named;

        Symbol name() const { return name_; }

        void printTo(Writer & w) const override {
            w << name_;
        }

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

        void printTo(Writer & w) const override {
            w << "[" << *elementType_ << "]";
        }

        Type const * elementType() const { return elementType_; }

    private:

        Array(Type const * elementType):
            Type{KIND},
            elementType_{elementType} {
        }

        Type const * elementType_ = nullptr;

        friend class Program;
    }; 

    class Type::Map : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Map;

        void printTo(Writer & w) const override {
            UNIMPLEMENTED;
        }
    }; 

    class Type::Tuple : public Type {
    public:
        static constexpr TypeKind KIND = TypeKind::Tuple;

        void printTo(Writer & w) const override {
            UNIMPLEMENTED;
        }
    };

    /** Canonical function type. 
     
        Keeps no names or default values and verifies assignments between function calls.  
     */
    class Type::Function : public Type {
    public:

        using iterator = typename std::vector<Type const *>::iterator;
        using const_iterator = typename std::vector<Type const *>::const_iterator;

        static constexpr TypeKind KIND = TypeKind::Function;

        Type const * returnType() const { return ret_; }

        uint32_t numArgs() const { return static_cast<uint32_t>(args_.size()); }

        void printTo(Writer & w) const override {
            w << "fun(";
            for (uint32_t i = 0; i < args_.size(); ++i) {
                if (i > 0)
                    w << ", ";
                w << (*args_[i]);
            }
            w << ") -> " << (*ret_);
        }

        Type const * arg(uint32_t index) const {
            ASSERT(index < args_.size());
            return args_[index];
        }

        iterator begin() { return args_.begin(); }
        iterator end() { return args_.end(); }

        const_iterator begin() const { return args_.begin(); }
        const_iterator end() const { return args_.end(); }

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

} // namespace kiddo::dolang::ast

inline void write(Writer & w, kiddo::dolang::ast::Type const & t) {
    t.printTo(w);
}
