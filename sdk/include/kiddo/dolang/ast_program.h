#pragma once

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <kiddo/kiddo.h>
#include <kiddo/string.h>
#include <kiddo/dolang/ast_token.h>
#include <kiddo/dolang/ast_type.h>

namespace kiddo::dolang::ast {

    class Node;
    class Block;

    /** AST Program and all of its associated metadata. 
     
        
     */
    class Program {
    public:

        Program();
        ~Program();

        Program(Program const &) = delete;
        Program & operator = (Program const &) = delete;

        /** The root block is owned by the program, so the moved from program must forget it, otherwise both would delete it. 
         */
        Program(Program && other):
            root_{other.root_},
            error_{std::move(other.error_)},
            errorLoc_{other.errorLoc_},
            symbols_{std::move(other.symbols_)},
            literals_{std::move(other.literals_)},
            void_{other.void_},
            int_{other.int_},
            num_{other.num_},
            bool_{other.bool_},
            text_{other.text_},
            named_{std::move(other.named_)},
            arrays_{std::move(other.arrays_)},
            functions_{std::move(other.functions_)},
            globals_{std::move(other.globals_)} {
            other.root_ = nullptr;
        }

        Program & operator = (Program && other) = delete;

        /** Returns the interned symbol for the given name. The empty name is always the default (empty) symbol.
         */
        Symbol symbol(String name) { return Symbol{intern(symbols_, std::move(name))}; }

        /** Returns the interned text literal for the given text. The empty text is always the default (empty) literal.
         */
        TextLiteral literal(String text) { return TextLiteral{intern(literals_, std::move(text))}; }

        /** Returns the root block of the program, which contains all the top-level definitions. 
         */
        Block const * root() const { return root_; }
        Block * root() { return root_; }


        bool hasError() const { return error_.empty() == false; }

        String const & errorMessage() const { return error_; }
        Location errorLocation() const { return errorLoc_; }

        void error(Token const & t, String msg) {
            errorLoc_ = t.loc;
            error_ = std::move(msg);
        }

        void error(Location loc, String msg) {
            errorLoc_ = loc;
            error_ = std::move(msg);
        }

        /** \name Types
        */
        //@{

        Type const * voidType() const { return void_; }
        Type const * intType() const { return int_; }
        Type const * numType() const { return num_; }
        Type const * boolType() const { return bool_; }
        Type const * textType() const { return text_; }
    
        /** Return type corresponding to the given name, or nullptr if not found.
         */
        Type const * getNamedType(Symbol name) const {
            auto i = named_.find(name);
            return i == named_.end() ? nullptr : i->second;
        }
    
        Type const * getOrCreateNamedType(Symbol name) {
           auto i = named_.find(name);
           if (i == named_.end()) {
               Type::Named * x = new Type::Named{name};
               i = named_.insert(std::make_pair(name, x)).first;
           }
           return i->second;
        }

        Type const * getOrCreateArrayType(Type const * elementType) {
            auto i = arrays_.find(elementType);
            if (i == arrays_.end()) {
                Type::Array * x = new Type::Array{elementType};
                i = arrays_.insert(std::make_pair(elementType, x)).first;
            }
            return i->second;
        }

        Type::Function const * functionType(Type const * ret, std::vector<Type const *> args) {
            Type::Function candidate{ret, std::move(args)};
            auto i = functions_.find(&candidate);
            if (i != functions_.end())
                return *i;
            Type::Function * result = new Type::Function{std::move(candidate)};
            functions_.insert(result);
            return result;
        }

        /** Adds global declaration to the program. 
         */
        void addGlobalDeclaration(Node * decl) {
            globals_.push_back(decl);
        }

       //@}

    private:

        /** Interns the value in the given pool and returns its id (which happens to be the pointer to the interned c_str). 

            TODO on fantasy, no heap strings must be interned to heap, but this is not necessary on the device, so we are wasting a bit of memory here. 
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



        Block * root_;

        String error_;
        Location errorLoc_;

        // metadata

        std::unordered_set<String> symbols_;
        std::unordered_set<String> literals_;

        Type const * void_;
        Type const * int_;
        Type const * num_;
        Type const * bool_;
        Type const * text_;

        std::unordered_map<Symbol, Type::Named *> named_;
        std::unordered_map<Type const *, Type::Array *> arrays_;
        std::unordered_set<Type::Function *, Type::Function::Hash, Type::Function::Eq> functions_;
        // non-ownling list of global declarations so that we can determine how many global slots we need
        std::vector<Node*> globals_; 
    }; 


} // namespace kiddo::dolang::ast