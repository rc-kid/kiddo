#pragma once

#include <functional>

#include <kiddo/kiddo.h>
#include <kiddo/memory.h>

namespace kiddo::dolang2::ast {

    class Program;
    class Token;

    /** Interned string, parametrized by the pool.

        Wraps around an id that uniquely identifies the string in its pool. The pools themselves are owned by the Context, which is the only one that can create non-empty values (see Context::symbol() and Context::literal()). The values are valid as long as the context that created them is alive and values from different contexts must never be compared.

        The id is the heap offset of the interned string, so that the values are 4 bytes across fantasy and device platforms and c_str() does not need the context. Id 0 is reserved for the empty string, which is the default value and needs no pool.
     */
    template<typename POOL>
    class Interner {
    public:

        Interner() = default;

        char const * c_str() const {
            return id_ == 0 ? "" : Heap::offsetToPtr<char const>(id_);
        }

        bool empty() const { return id_ == 0; }

        bool operator == (Interner const & other) const { return id_ == other.id_; }
        bool operator != (Interner const & other) const { return id_ != other.id_; }

        /** Hash of the interned value. As the id is unique for each interned string, the id itself is used, i.e. hashing is O(1) regardless of the string length. */
        size_t hash() const { return std::hash<uint32_t>{}(id_); }

    protected:

        explicit Interner(uint32_t id): id_{id} { }

        uint32_t id_ = 0;

    private:

        friend class Token;
        friend class Program;;

    }; // kiddo::dolang2::ast::Interner

    /** Interned identifier (names of variables, functions, types, fields, etc. and keywords).
     */
    class Symbol : public Interner<Symbol> {
    public:
        Symbol() = default;

    private:
        friend class Token;
        friend class Program;

        explicit Symbol(uint32_t id): Interner{id} { }
    }; // kiddo::dolang2::ast::Symbol

    static_assert(sizeof(Symbol) == 4, "Symbol should be 4 bytes");

    /** Interned text (text literals, comments and error messages).
     */
    class TextLiteral : public Interner<TextLiteral> {
    public:
        TextLiteral() = default;

    private:
        friend class Token;
        friend class Program;

        explicit TextLiteral(uint32_t id): Interner{id} { }
    }; // kiddo::dolang2::ast::TextLiteral

    static_assert(sizeof(TextLiteral) == 4, "TextLiteral should be 4 bytes");

} // namespace kiddo::dolang2::ast

template<typename POOL>
inline void write(Writer & w, kiddo::dolang2::ast::Interner<POOL> s) {
    write(w, s.c_str());
}

namespace std {

    template<>
    struct hash<kiddo::dolang2::ast::Symbol> {
        size_t operator () (kiddo::dolang2::ast::Symbol const & s) const { return s.hash(); }
    };

    template<>
    struct hash<kiddo::dolang2::ast::TextLiteral> {
        size_t operator () (kiddo::dolang2::ast::TextLiteral const & s) const { return s.hash(); }
    };

}
