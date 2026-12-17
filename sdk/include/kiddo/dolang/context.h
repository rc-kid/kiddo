#pragma once

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <kiddo/kiddo.h>
#include <kiddo/memory.h>
#include <kiddo/dolang/location.h>
#include <kiddo/dolang/symbol.h>
#include <kiddo/dolang/types.h>

namespace kiddo::dolang {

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
            for (auto * s : signatures_)
                delete s;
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

        /** Returns the interned function signature for the given function type and AST node.
         */
        FunctionSignature const * functionSignature(FunctionType const * type, ast::FunType const * ast) {
            FunctionSignature candidate{type, ast};
            auto i = signatures_.find(&candidate);
            if (i != signatures_.end())
                return *i;
            FunctionSignature * result = new FunctionSignature{std::move(candidate)};
            signatures_.insert(result);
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
        std::unordered_set<FunctionSignature *, FunctionSignature::Hash, FunctionSignature::Eq> signatures_;

        NamedType const * void_;
        NamedType const * int_;
        NamedType const * num_;
        NamedType const * bool_;
        NamedType const * text_;

        /** Message of the last error raised by the context (owned by the SDK error), used to tell whether the current SDK error is ours. */
        char const * errorMsg_ = nullptr;
        Location errorLoc_{0, 0};

    }; // Context

} // namespace kiddo::dolang
