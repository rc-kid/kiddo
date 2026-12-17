#pragma once

#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <kiddo/kiddo.h>
#include <kiddo/memory.h>

namespace kiddo::dolang {

    namespace meta {
        class Context;
    }

    class Location {
    public:
        uint16_t line;
        uint16_t col;

        bool operator == (Location const & other) const { 
            return line == other.line && col == other.col; 
        }
        bool operator != (Location const & other) const { 
            return line != other.line || col != other.col; 
        }
        
    } __attribute__((packed)); // kiddo::dolang::Location

    static_assert(sizeof(Location) == 4, "Location should be 4 bytes");

    inline void write(Writer & w, Location const & loc) {
        w << "(" << loc.line << ":" << loc.col << ")";
    }

    /** Interned string, parametrized by the pool.

        Wraps around an id that uniquely identifies the string in its pool. The pools themselves are owned by the meta::Context, which is the only one that can create non-empty values (see Context::symbol() and Context::literal()). The values are valid as long as the context that created them is alive and values from different contexts must never be compared.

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

    }; // kiddo::dolang::Interner

    /** Interned identifier (names of variables, functions, types, fields, etc. and keywords).
     */
    class Symbol : public Interner<Symbol> {
    public:
        Symbol() = default;

    private:
        friend class Token;
        friend class meta::Context;

        explicit Symbol(uint32_t id): Interner{id} { }
    }; // kiddo::dolang::Symbol

    static_assert(sizeof(Symbol) == 4, "Symbol should be 4 bytes");

    /** Interned text (text literals, comments and error messages).
     */
    class TextLiteral : public Interner<TextLiteral> {
    public:
        TextLiteral() = default;

    private:
        friend class Token;
        friend class meta::Context;

        explicit TextLiteral(uint32_t id): Interner{id} { }
    }; // kiddo::dolang::TextLiteral

    static_assert(sizeof(TextLiteral) == 4, "TextLiteral should be 4 bytes");

} // namespace kiddo::dolang

namespace std {

    template<>
    struct hash<kiddo::dolang::Symbol> {
        size_t operator () (kiddo::dolang::Symbol const & s) const { return s.hash(); }
    };

    template<>
    struct hash<kiddo::dolang::TextLiteral> {
        size_t operator () (kiddo::dolang::TextLiteral const & s) const { return s.hash(); }
    };

}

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

    /** Container for all metadata of a compilation.

        Owns the interning pools of symbols and text literals and all types. Everything created by the context (symbols, literals, types and so also the ast nodes that refer to them) is only valid while the context is alive. Values from different contexts must never be compared.
     */
    class Context {
    public:

        Context() {
            void_ = getOrCreate(Symbol{});
            int_ = getOrCreate(symbol("int"));
            num_ = getOrCreate(symbol("num"));
            bool_ = getOrCreate(symbol("bool"));
            text_ = getOrCreate(symbol("text"));
        }

        /** Deletes all types created by the context and clears the interning pools. Any symbols, literals and types obtained from it (including those stored in the ast nodes) are invalid afterwards.
         */
        ~Context() {
            for (auto & i : named_)
                delete i.second;
            for (auto * f : functions_)
                delete f;
            // assigning empty sets releases the bucket arrays as well, which clear() would keep
            symbols_ = std::unordered_set<String>{};
            literals_ = std::unordered_set<String>{};
        }

        /** The context owns the types and pools, so copying it would delete them twice.
         */
        Context(Context const &) = delete;
        Context & operator = (Context const &) = delete;

        /** Returns the interned symbol for the given name. The empty name is always the default (empty) symbol.
         */
        Symbol symbol(String name) { return Symbol{intern(symbols_, std::move(name))}; }

        /** Returns the interned text literal for the given text. The empty text is always the default (empty) literal.
         */
        TextLiteral literal(String text) { return TextLiteral{intern(literals_, std::move(text))}; }

        Type const * intType() const { return int_; }
        Type const * numType() const { return num_; }
        Type const * boolType() const { return bool_; }
        Type const * textType() const { return text_; }
        Type const * voidType() const { return void_; }

        FunctionType const * function(Type const * ret, std::vector<Type const *> args) {
            FunctionType candidate{ret, std::move(args)};
            auto i = functions_.find(&candidate);
            if (i != functions_.end())
                return *i;
            FunctionType * result = new FunctionType{std::move(candidate)};
            functions_.insert(result);
            return result;
        }

        /** \name Errors

            The doLang frontend uses the SDK error state (see kiddo::setError()) for its errors. The context adds the location in the source to it: error() raises the SDK error with the given message (whose ownership goes to the SDK error) and remembers the location. As the SDK error can also be raised by others (such as the stream the lexer reads from), the location is only valid while the SDK error is the one raised by the context (see hasError()).

            Errors are raised only right before the failing function returns (`return ctx_.error(...)`), so that the TRY / TRY_ORELSE macros are never entered while an error is set. The lexer therefore never raises errors, it returns TokenKind::Invalid tokens and the parser raises the error when it rejects them.

            The first error wins: if an error is already set, error() does nothing, so that an earlier error is never replaced.
         */
        //@{

        /** Raises the error with given message at given location, unless an error is already set. Always returns nullptr, so that parser rules can fail with a single `return ctx_.error(...)`.
         */
        std::nullptr_t error(Location loc, String msg) {
            if (::kiddo::getError() != nullptr)
                return nullptr;
            ::kiddo::setError(std::move(msg));
            errorMsg_ = ::kiddo::getError();
            errorLoc_ = loc;
            return nullptr;
        }

        /** True if the SDK error is set and was raised by this context.
         */
        bool hasError() const { return errorMsg_ != nullptr && ::kiddo::getError() == errorMsg_; }

        /** Location of the error raised by the context. Only valid when hasError() is true.
         */
        Location errorLocation() const {
            ASSERT(hasError());
            return errorLoc_;
        }

        /** Clears the error, if it was raised by the context. SDK errors raised by others are left intact.
         */
        void clearError() {
            if (hasError())
                ::kiddo::clearError();
            errorMsg_ = nullptr;
        }
        //@}

        NamedType * getOrCreate(Symbol name) {
            auto i = named_.find(name);
            if (i == named_.end()) {
                NamedType * x = new NamedType{name};
                i = named_.insert(std::make_pair(name, x)).first;
            }
            return i->second;
        }

        NamedType const * get(Symbol name) const {
            auto i = named_.find(name);
            if (i == named_.end())
                return nullptr;
            return i->second;
        }

    private:

        /** Interns the value in the given pool and returns its id (heap offset of the interned string, 0 for the empty string).

            Ids must fit in 32 bits, which on fantasy platforms means the strings must be on the heap, so non-heap strings are copied there first.
         */
        static uint32_t intern(std::unordered_set<String> & pool, String value) {
            if (value.empty())
                return 0;
            auto i = pool.find(value);
            if (i == pool.end()) {
                if constexpr (sizeof(void*) != 4) {
                    if (! Heap::contains(value.c_str()))
                        value = String{value.c_str(), value.size() + 1}; // copy to heap if not already on heap
                }
                i = pool.insert(std::move(value)).first;
            }
            uint32_t result = Heap::ptrToOffset(i->c_str());
            ASSERT(result != 0); // reserved for the empty string
            return result;
        }

        // TODO this likely wastes memory and we should use dense sets in the future
        std::unordered_set<String> symbols_;
        std::unordered_set<String> literals_;

        std::unordered_map<Symbol, NamedType *> named_;
        std::unordered_set<FunctionType *, FunctionType::Hash, FunctionType::Eq> functions_;

        NamedType const * void_;
        NamedType const * int_;
        NamedType const * num_;
        NamedType const * bool_;
        NamedType const * text_;

        /** Message of the last error raised by the context (owned by the SDK error), used to tell whether the current SDK error is ours. */
        char const * errorMsg_ = nullptr;
        Location errorLoc_{0, 0};

    }; // meta::Context



} // namespace kiddo::dolang