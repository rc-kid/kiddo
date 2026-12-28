#pragma once

#include <kiddo/kiddo.h>
#include <kiddo/dolang/symbol.h>
#include <kiddo/dolang/lexer.h>
#include <kiddo/dolang/ast_token.h>

namespace kiddo::dolang {
    class Type;
}

namespace kiddo::dolang::ast {

    enum class Kind {
        Program,
        Block,
        SymbolName,
        Number,
        Text,
        UseDecl,
        VarDecl,
        Function,
        NamedFunction,
        Arg,
        TypeDecl,
        EnumDecl,


        ArrayType,
        TupleType,
        FieldType,
        MapType,
        FunType,
        EventType,



        Assign,
        BinaryOp,
        UnaryOp,
        Member,
        Call,
        NamedValue,
        TupleLiteral,
        Orelse,
        Paren,
        Is,
        As,
        TuplePattern,
        ArrayPattern,
        TypePattern,
        AnyPattern,
        RestPattern,
        List,
        ArrayLiteral,
        MapLiteral,
        MapItem,

        Break,
        Continue,
        Test,
        Write,
        Return,
        If,
        While,
        For,
        Match,
        MatchCase,

    };
    
    class Node {
    public:
        Node(Kind kind, Location loc): kind{kind}, loc{loc} { }
        Kind kind;
        Location loc;

        Type const * type = nullptr;

        virtual ~Node() = default;

        Node * parent() const { return parent_; }

        /** Stores the child in the given slot of this node and makes this node its parent. Any previous child in the slot is deleted. The slot must be a child field of this node (`n->setChild(n->value, ...)`).

            Child fields are public for reading, but must only be written through setChild and releaseChild, so that the parent pointers stay valid.
         */
        template<typename T, typename U>
        void setChild(unique_ptr<T> & slot, unique_ptr<U> child) {
            markAsChild(child.get());
            slot = std::move(child);
        }

        /** Moves the child out of the given slot of this node and returns it without a parent, so that it can be adopted by another node. The slot is left empty.
         */
        template<typename T>
        unique_ptr<T> releaseChild(unique_ptr<T> & slot) {
            unmarkAsChild(slot.get());
            return std::move(slot);
        }

        /** Returns true if this node is of the given type.
         */
        template<typename T>
        bool is() const { return kind == T::KIND; }

        /** Converts the node to given type, or returns nullptr if type mismatch.
         
            This is similar to dynamic_cast but unlike it does not check subtypes as well, i.e. the cast must be to the actual type of the node. 
         */
        template<typename T>
        T * as() { 
            if (kind == T::KIND)
                return static_cast<T*>(this);
            else
                return nullptr;
        }

        template<typename T>
        T const * as() const { 
            if (kind == T::KIND)
                return static_cast<T const *>(this);
            else
                return nullptr;
        }

    protected:

        void markAsChild(Node * child) {
            if (child == nullptr)
                return;
            ASSERT(child->parent_ == nullptr);
            child->parent_ = this;
        }

        /** Clears the parent of a child that is being moved out of this node, so that it can be adopted by another one. 
         */
        void unmarkAsChild(Node * child) {
            if (child == nullptr)
                return;
            ASSERT(child->parent_ == this);
            child->parent_ = nullptr;
        }

        Node * parent_ = nullptr;
    };


    class SequenceNode : public Node {
    public:
        SequenceNode(Kind kind, Location loc): Node{kind, loc} { }

        using Node::releaseChild;

        void addChild(unique_ptr<Node> child) {
            // sequences never have empty items, a nullptr here is a parser rule that failed without raising the error
            ASSERT(child != nullptr);
            markAsChild(child.get());
            children_.push_back(std::move(child));
        }

        uint32_t size() const { return static_cast<uint32_t>(children_.size()); }

        Node * child(uint32_t i) const { return children_[i].get(); }

        /** Iterator over the children. Dereferences to the raw child pointer, so that the children can be read (and modified), but not moved out of the sequence, which must go through releaseChild to keep the parent pointers valid.
         */
        class Iterator {
        public:
            Node * operator * () const { return i_->get(); }
            Iterator & operator ++ () { ++i_; return *this; }
            bool operator == (Iterator const & other) const { return i_ == other.i_; }
            bool operator != (Iterator const & other) const { return i_ != other.i_; }
        private:
            friend class SequenceNode;
            using Base = std::vector<unique_ptr<Node>>::const_iterator;
            Iterator(Base i): i_{i} { }
            Base i_;
        };

        Iterator begin() const { return Iterator{children_.begin()}; }
        Iterator end() const { return Iterator{children_.end()}; }

        /** Removes the i-th child from the sequence and returns it, without a parent.
         */
        unique_ptr<Node> releaseChild(uint32_t i) {
            unique_ptr<Node> result = std::move(children_[i]);
            children_.erase(children_.begin() + i);
            unmarkAsChild(result.get());
            return result;
        }

    protected:
        
        std::vector<unique_ptr<Node>> children_;
    }; 

    class Program : public SequenceNode {
    public:

        static constexpr Kind KIND = Kind::Program;

        Program(Location loc): SequenceNode{Kind::Program, loc} { }
    };

    class Block : public SequenceNode {
    public:
        static constexpr Kind KIND = Kind::Block;

        Block(Location loc): SequenceNode{Kind::Block, loc} { }
    };

    /** Items of a bracketed list. 
     
        Remembers whether the list was written in the multi-line form, so that it can be pretty printed in the same form (one item per line). Prints only the items. Nodes that are lists themselves (array literal, tuple type, etc.) inherit from List, provide their own kind and print the brackets around the items. Nodes that contain a list as one of their parts (function arguments, etc.) embed a plain List and print the brackets themselves. In the multi-line form, the items are printed on their own lines indented from the parent and the output ends with a new line at the parent's indentation, so that the closing bracket follows.
     */
    class List : public SequenceNode {
    public:
        static constexpr Kind KIND = Kind::List;

        List(Location loc): SequenceNode{Kind::List, loc} { }

        bool multiLine = false;

    protected:
        List(Kind kind, Location loc): SequenceNode{kind, loc} { }
    };

    class SymbolName : public Node {
    public:
        static constexpr Kind KIND = Kind::SymbolName;

        SymbolName(Location loc, Symbol name): Node{Kind::SymbolName, loc}, name{name} { }
        Symbol name;

        SymbolName(Token const & t): 
            Node{Kind::SymbolName, t.loc}, 
            name{t.asSymbol()} {
        }
    };

    class Number : public Node {
    public:
        static constexpr Kind KIND = Kind::Number;
        
        Number(Location loc, float num): Node{Kind::Number, loc}, num{num} { }

        Number(Token const & t): 
            Node{Kind::Number, t.loc}, 
            num{t.asNum()} {
        }

        float num;

        bool isInteger() const { return std::floor(num) == num; }

        bool isInt16() const { return isInteger() && num >= std::numeric_limits<int16_t>::min() && num <= std::numeric_limits<int16_t>::max(); }

    };         

    class Text : public Node {
    public:
        static constexpr Kind KIND = Kind::Text;
        
        Text(Location loc, TextLiteral text): Node{Kind::Text, loc}, text{text} { }

        Text(Token const & t): 
            Node{Kind::Text, t.loc}, 
            text{t.asTextLiteral()} {
        }
        
        TextLiteral text;
    }; 

    class UseDecl : public Node {
    public:
        static constexpr Kind KIND = Kind::UseDecl;

        UseDecl(Location loc, Symbol module): Node{Kind::UseDecl, loc}, module{module} { }
        Symbol module;

   };

    class VarDecl : public Node {
    public:
        static constexpr Kind KIND = Kind::VarDecl;

        VarDecl(TokenKind binding, Location loc, Symbol name): 
            Node{Kind::VarDecl, loc}, 
            binding{binding}, 
            name{name} {
        }

        TokenKind binding;
        Symbol name;

        unique_ptr<Node> typeAst;
        unique_ptr<Node> value;
    };

    class Arg;

    /** Function type, i.e. the signature of a function without a body: arguments (a List of Arg nodes) and optional return type. Base class for function literals, named functions and event types, which all print and store the signature the same way. 

        The arguments list is null for function literals with implicit signature (just `fun` followed by the body), where the whole signature comes from the expected type.
     */
    class FunType : public Node {
    public:
        static constexpr Kind KIND = Kind::FunType;

        FunType(Location loc): Node{Kind::FunType, loc} { }

        unique_ptr<List> args;
        unique_ptr<Node> returnType;

        bool optionalReturn() const { return optionalReturn_; }
        void setOptionalReturn(bool optional) { optionalReturn_ = optional; }

        Arg const * getArg(Symbol name) const;
        Arg const * getArg(uint32_t i) const;

    protected:

        FunType(Location loc, Kind kind): Node{kind, loc} { }

        bool optionalReturn_ = false;
    };

    /** Function literal (lambda), i.e. function type with body. 
     */
    class Function : public FunType {
    public:
        static constexpr Kind KIND = Kind::Function;

        Function(Location loc): FunType{loc, Kind::Function} { }

        unique_ptr<Block> body;

    protected:

        Function(Location loc, Kind kind): FunType{loc, kind} { }
    };

    /** Named function, or method declaration. Unlike function literals, always has the arguments list.
     */
    class NamedFunction : public Function {
    public:

        static constexpr Kind KIND = Kind::NamedFunction;

        NamedFunction(Location loc, Symbol name): Function{loc, Kind::NamedFunction}, name_{name} {}

        Symbol name() const { return name_; }
        Symbol className() const { return className_; }

        bool isMethod() const { return className_ != Symbol{}; }

        void setMethodName(Symbol methodName) {
            className_ = name_;
            name_ = methodName; 
        }

    protected:
        Symbol name_;
        Symbol className_;
    };

    /** Named argument (or field). Used for arguments of named functions, function and event types (name, type and default value), arguments of function literals (name, type and the pattern of event handlers after `is`) and fields of type declarations (name, type and default value). Which of the parts can be present is decided by the parser rule that creates the argument. 
     */
    class Arg : public Node {
    public:
        static constexpr Kind KIND = Kind::Arg;

        Arg(Token const & name): Node{Kind::Arg, name.loc}, name_{name.asSymbol()} { }
        Arg(Location loc, Symbol name): Node{Kind::Arg, loc}, name_{name} { }

        Symbol name() const { return name_; }

        unique_ptr<Node> typeAst;

        /** Default value. 
         */
        unique_ptr<Node> value;

        /** Pattern the argument must match for event handlers. 
         */
        unique_ptr<Node> pattern;

    protected:
        Symbol name_;
    };

    /** Type declaration, i.e. the name, the optional base type it extends and the list of fields (Arg nodes). The constructor is also in the fields list, as an Arg named `constructor` whose value is the function literal. As constructor is a keyword, it cannot clash with a field name.
     */
    class TypeDecl : public Node {
    public:
        static constexpr Kind KIND = Kind::TypeDecl;

        TypeDecl(Location loc, Symbol name): Node{Kind::TypeDecl, loc}, name_{name} { } 

        Symbol name() const { return name_; }

        /** Name of the type this one extends, or empty symbol if none. 
         */
        Symbol base() const { return base_; }
        void setBase(Symbol base) { base_ = base; }
        bool hasBase() const { return base_ != Symbol{}; }

        unique_ptr<List> fields;

    private:
        Symbol name_;
        Symbol base_;
    };

    /** Enum declaration, i.e. the name and the list of values (SymbolName nodes). The values list has no brackets, its multi-line form is printed as a block of values, one per line. 
     */
    class EnumDecl : public Node {
    public:
        static constexpr Kind KIND = Kind::EnumDecl;

        EnumDecl(Location loc, Symbol name): Node{Kind::EnumDecl, loc}, name_{name} { }

        Symbol name() const { return name_; }

        unique_ptr<List> values;

    private:
        Symbol name_;
    };

    class ArrayType : public Node {
    public:
        static constexpr Kind KIND = Kind::ArrayType;

        ArrayType(Location loc): Node{Kind::ArrayType, loc} { }

        unique_ptr<Node> elementType;
    };

    class TupleType : public List {
    public:
        static constexpr Kind KIND = Kind::TupleType;

        TupleType(Location loc): List{Kind::TupleType, loc} { }
    };

    class FieldType : public Node {
    public:
        static constexpr Kind KIND = Kind::FieldType;

        FieldType(Token const & name): Node{Kind::FieldType, name.loc}, name{name.asSymbol()} { }
        
        Symbol name;

        unique_ptr<Node> typeAst;
    }; 

    class MapType : public Node {
    public:
        static constexpr Kind KIND = Kind::MapType;

        MapType(Location loc): Node{Kind::MapType, loc} { }

        unique_ptr<Node> keyType;
        unique_ptr<Node> valueType;
    };

    /** Event type is a function type without the return value, printed with the `event` keyword (see FunType).
     */
    class EventType : public FunType {
    public:
        static constexpr Kind KIND = Kind::EventType;

        EventType(Location loc): FunType{loc, Kind::EventType} { }
    };

    class Assign : public Node {
    public:
        static constexpr Kind KIND = Kind::Assign;

        Assign(Token const & op): 
            Node{Kind::Assign, op.loc},
            op_{op.kind}
        {
            ASSERT(op.isAssignmentOperator());
        }

        TokenKind op() const { return op_; }

        unique_ptr<Node> left;
        unique_ptr<Node> right;

    private:
        TokenKind op_;
    };

    class BinaryOp : public Node {
    public:
        static constexpr Kind KIND = Kind::BinaryOp;

        BinaryOp(Token const & op): 
            Node{Kind::BinaryOp, op.loc},
            op_{op.kind} 
        { 
            ASSERT(op.isBinaryOperator());
        }

        BinaryOp(Token const & op, unique_ptr<Node> leftOperand): 
            Node{Kind::BinaryOp, op.loc},
            op_{op.kind}
        { 
            ASSERT(op.isBinaryOperator());
            setChild(left, std::move(leftOperand));
        }

        TokenKind op() const { return op_; }

        unique_ptr<Node> left;
        unique_ptr<Node> right;

    protected:
        TokenKind op_;
    }; 

    class UnaryOp : public Node {
    public:
        static constexpr Kind KIND = Kind::UnaryOp;

        UnaryOp(Token const & op): 
            Node{Kind::UnaryOp, op.loc},
            op_{op.kind} 
        { 
            ASSERT(op.isUnaryOperator());
        }

        TokenKind op() const { return op_; }

        unique_ptr<Node> operand;

    protected:
        TokenKind op_;
    }; 

    class Member : public Node {
    public:
        static constexpr Kind KIND = Kind::Member;

        Member(Location loc, unique_ptr<Node> obj, Symbol memberName): Node{Kind::Member, loc}, memberName_(memberName) { 
            setChild(object, std::move(obj));
        }

        unique_ptr<Node> object;

        Symbol memberName() const { return memberName_; }
        void setMemberName(Symbol name) { memberName_ = name; }

    private:
        Symbol memberName_;
    }; 

    /** Call of the callee with the arguments, which are the list items. Positional arguments are plain expressions, named arguments are NamedValue nodes. 
     */
    class Call : public List {
    public:
        static constexpr Kind KIND = Kind::Call;

        Call(Location loc, unique_ptr<Node> fn): List{Kind::Call, loc} { 
            setChild(callee, std::move(fn));
        }

        unique_ptr<Node> callee;
    };

    /** `name = value`, used for named call arguments and for the items of tuple literals.
     */
    class NamedValue : public Node {
    public:
        static constexpr Kind KIND = Kind::NamedValue;

        NamedValue(Location loc, Symbol name): Node{Kind::NamedValue, loc}, name_{name} { }

        Symbol name() const { return name_; }

        unique_ptr<Node> value;

    private:
        Symbol name_;
    };

    /** Tuple literal, i.e. list of NamedValue items in parentheses. 
     */
    class TupleLiteral : public List {
    public:
        static constexpr Kind KIND = Kind::TupleLiteral;

        TupleLiteral(Location loc): List{Kind::TupleLiteral, loc} { }
    };

    /** `CALL orelse VALUE`, the value is used when the call returns no value. 
     */
    class Orelse : public Node {
    public:
        static constexpr Kind KIND = Kind::Orelse;

        Orelse(Location loc, unique_ptr<Node> callExpr): Node{Kind::Orelse, loc} { 
            setChild(call, std::move(callExpr));
        }

        unique_ptr<Node> call;
        unique_ptr<Node> value;
    };

    /** Parenthesized expression. Kept in the tree so that the pretty print preserves the grouping (and with it the meaning) of the source. 
     */
    class Paren : public Node {
    public:
        static constexpr Kind KIND = Kind::Paren;

        Paren(Location loc): Node{Kind::Paren, loc} { }

        unique_ptr<Node> value;
    };

    /** The `X is PATTERN` test. Evaluates to bool. 
     */
    class Is : public Node {
    public:
        static constexpr Kind KIND = Kind::Is;

        Is(Token const & t): 
            Node{Kind::Is, t.loc} 
        {
            ASSERT(t == TokenKind::kwIs);
        }

        unique_ptr<Node> value;
        unique_ptr<Node> pattern;
    };

    /** The typecast (X as type) expression. 
     */
    class As : public Node {
    public:
        static constexpr Kind KIND = Kind::As;

        As(Token const & t): 
            Node{Kind::As, t.loc} 
        {
            ASSERT(t == TokenKind::kwAs);
        }

        unique_ptr<Node> source;
        unique_ptr<Node> targetType;
        unique_ptr<Node> orElse;
    }; 

    /** Tuple pattern, i.e. list of fields (Arg nodes with name and pattern) in parentheses, optionally ending with the rest pattern (`*`). Also used for the fields of the type pattern.
     */
    class TuplePattern : public List {
    public:
        static constexpr Kind KIND = Kind::TuplePattern;

        TuplePattern(Location loc): List{Kind::TuplePattern, loc} { }
    };

    /** Array pattern, i.e. list of patterns matching the array elements by their positions, optionally ending with the rest pattern (`*`). 
     */
    class ArrayPattern : public List {
    public:
        static constexpr Kind KIND = Kind::ArrayPattern;

        ArrayPattern(Location loc): List{Kind::ArrayPattern, loc} { }
    };

    /** Type pattern, i.e. the (qualified) name of an object type (SymbolName, or Member) followed by the tuple pattern of its fields (`Point(x is 1, *)`). 
     */
    class TypePattern : public Node {
    public:
        static constexpr Kind KIND = Kind::TypePattern;

        TypePattern(Location loc, unique_ptr<Node> name): Node{Kind::TypePattern, loc} {
            setChild(typeName, std::move(name));
        }

        unique_ptr<Node> typeName;
        unique_ptr<TuplePattern> fields;
    };

    /** The `_` (any value, Kind::AnyPattern) and `*` (rest of the tuple, or array, Kind::RestPattern) patterns. 
     */
    class Wildcard : public Node {
    public:
        Wildcard(Kind kind, Location loc): Node{kind, loc} {
            ASSERT(kind == Kind::AnyPattern || kind == Kind::RestPattern);
        }
    };

    class ArrayLiteral : public List {
    public:
        static constexpr Kind KIND = Kind::ArrayLiteral;

        ArrayLiteral(Location loc): List{Kind::ArrayLiteral, loc} { }
    };

    class MapLiteral : public List {
    public:
        static constexpr Kind KIND = Kind::MapLiteral;

        MapLiteral(Location loc): List{Kind::MapLiteral, loc} { }
    };

    /** Single key -> value pair of a map literal. The location is that of the arrow.
     */
    class MapItem : public Node {
    public:
        static constexpr Kind KIND = Kind::MapItem;

        MapItem(Location loc): Node{Kind::MapItem, loc} { }

        unique_ptr<Node> key;
        unique_ptr<Node> value;
    };

    class Break : public Node {
    public:
        static constexpr Kind KIND = Kind::Break;

        Break(Location loc): Node{Kind::Break, loc} { }
        Break(Token const & t): 
            Node{Kind::Break, t.loc} 
        {
            ASSERT(t == TokenKind::kwBreak);
        }
    };

    class Continue : public Node {
    public:
        static constexpr Kind KIND = Kind::Continue;

        Continue(Location loc): Node{Kind::Continue, loc} { }
        Continue(Token const & t): 
            Node{Kind::Continue, t.loc} 
        {
            ASSERT(t == TokenKind::kwContinue);
        }
    };

    class Return : public Node {
    public:
        static constexpr Kind KIND = Kind::Return;

        Return(Location loc): Node{Kind::Return, loc} { }

        unique_ptr<Node> value;
    };

    class If : public Node {
    public:
        static constexpr Kind KIND = Kind::If;

        If(Location loc): Node{Kind::If, loc} { }

        unique_ptr<Node> condition;
        unique_ptr<Node> thenCase;
        unique_ptr<Node> elseCase;
    }; 

    class Match : public Node {
    public:
        static constexpr Kind KIND = Kind::Match;

        Match(Location loc): Node{Kind::Match, loc} { }

        unique_ptr<Node> value;
        unique_ptr<Node> elseCase;

        void addCase(unique_ptr<Node> child) {
            markAsChild(child.get());
            cases_.push_back(std::move(child));
        }

        uint32_t numCases() const { return static_cast<uint32_t>(cases_.size()); }
        Node * caseAt(uint32_t i) const { return cases_[i].get(); }

    private:
        std::vector<std::unique_ptr<Node>> cases_;
    }; 

    class MatchCase : public Node {
    public:
        static constexpr Kind KIND = Kind::MatchCase;

        MatchCase(Location loc): Node{Kind::MatchCase, loc} { }

        unique_ptr<Node> pattern;
        unique_ptr<Node> body;
    };

    class While : public Node {
    public:
        static constexpr Kind KIND = Kind::While;

        While(Location loc): Node{Kind::While, loc} { }

        unique_ptr<Node> condition;
        unique_ptr<Node> body;
    };

    class For : public Node {
    public:
        static constexpr Kind KIND = Kind::For;

        For(Location loc): Node{Kind::For, loc} { }

        Symbol iter;
        Symbol iter2;

        unique_ptr<Node> container;
        unique_ptr<Node> step;
        unique_ptr<Node> body;
    };

    class Test : public Node {
    public:
        static constexpr Kind KIND = Kind::Test;

        Test(Location loc): Node{Kind::Test, loc} { }

        unique_ptr<Node> value;
    };

    class Write : public Node {
    public:
        static constexpr Kind KIND = Kind::Write;

        Write(Location loc): Node{Kind::Write, loc} { }

        unique_ptr<Node> value;
    }; 

    /** Prints the AST as an indented tree, one node per line with its kind, location and the attributes not represented by the children, which follow on their own lines indented from the parent. Used for tests and debugging where the structure of the tree matters. 

        There is no newline after the last child, so that the nodes can nest, except for the Program, which as the root ends with a newline. 
     */
    class DebugPrinter {
    public:
        static void print(Writer & w, Node const * node, uint32_t indent = 0) {
            DebugPrinter{w}.visit(node, indent);
        }

        static void print(Writer && w, Node const * node, uint32_t indent = 0) {
            print(static_cast<Writer &>(w), node, indent);
        }

    private:
        explicit DebugPrinter(Writer & w): w_{w} { }

        void visit(Node const * node, uint32_t indent);

        /** Prints the indentation, kind and location of the node. 
         */
        void header(Node const * node, uint32_t indent);

        /** Prints the child on a new line, indented from the parent. 
         */
        void child(Node const * node, uint32_t indent);

        void children(SequenceNode const * node, uint32_t indent);

        /** Prints the optional return flag on the node's line, followed by the arguments and the return type as children. 
         */
        void signature(FunType const * node, uint32_t indent);

        Writer & w_;
    };

} // namespace kiddo::dolang::ast

inline void write(Writer & w, kiddo::dolang::ast::Kind kind) {
    using namespace kiddo::dolang::ast;
    switch (kind) {
        case Kind::ArrayType: w << "ArrayType"; break;
        case Kind::Assign: w << "Assign"; break;
        case Kind::BinaryOp: w << "BinaryOp"; break;
        case Kind::Block: w << "Block"; break;
        case Kind::Break: w << "Break"; break;
        case Kind::Continue: w << "Continue"; break;
        case Kind::EventType: w << "EventType"; break;
        case Kind::Function: w << "Function"; break;
        case Kind::NamedFunction: w << "NamedFunction"; break;
        case Kind::Arg: w << "Arg"; break;
        case Kind::FunType: w << "FunType"; break;
        case Kind::MapType: w << "MapType"; break;
        case Kind::Program: w << "Program"; break;
        case Kind::Return: w << "Return"; break;
        case Kind::SymbolName: w << "SymbolName"; break;
        case Kind::FieldType: w << "FieldType"; break;
        case Kind::Test: w << "Test"; break;
        case Kind::TupleType: w << "TupleType"; break;
        case Kind::TypeDecl: w << "TypeDecl"; break;
        case Kind::UnaryOp: w << "UnaryOp"; break;
        case Kind::Member: w << "Member"; break;
        case Kind::Call: w << "Call"; break;
        case Kind::NamedValue: w << "NamedValue"; break;
        case Kind::TupleLiteral: w << "TupleLiteral"; break;
        case Kind::Orelse: w << "Orelse"; break;
        case Kind::Paren: w << "Paren"; break;
        case Kind::Is: w << "Is"; break;
        case Kind::As: w << "As"; break;
        case Kind::TuplePattern: w << "TuplePattern"; break;
        case Kind::ArrayPattern: w << "ArrayPattern"; break;
        case Kind::TypePattern: w << "TypePattern"; break;
        case Kind::AnyPattern: w << "AnyPattern"; break;
        case Kind::RestPattern: w << "RestPattern"; break;
        case Kind::List: w << "List"; break;
        case Kind::ArrayLiteral: w << "ArrayLiteral"; break;
        case Kind::MapLiteral: w << "MapLiteral"; break;
        case Kind::MapItem: w << "MapItem"; break;
        case Kind::UseDecl: w << "UseDecl"; break;
        case Kind::VarDecl: w << "VarDecl"; break;
        case Kind::Write: w << "Write"; break;
        case Kind::If: w << "If"; break;
        case Kind::While: w << "While"; break;
        case Kind::For: w << "For"; break;
        case Kind::Match: w << "Match"; break;
        case Kind::MatchCase: w << "MatchCase"; break;
        case Kind::Number: w << "Number"; break;
        case Kind::Text: w << "Text"; break;
        case Kind::EnumDecl: w << "EnumDecl"; break;
        default: w << "unknown (id " << static_cast<int>(kind) << ")"; break;
    }
}

inline void write(Writer & w, kiddo::dolang::ast::Node const * node) {
    kiddo::dolang::ast::DebugPrinter::print(w, node);
}


// new below

namespace kiddo::dolang2::ast {

    class Type;
    class Typechecker;

    enum class Kind {
        Block,
        Identifier,
        Number,
        Text,
        ArrayLiteral,
        TupleItem,
        TupleLiteral,
        MapItem,
        MapLiteral,
        LambdaArg,
        Lambda,
        Arg,
        FunDecl,
        Function,
        Method,
        // top level statements
        UseDecl,
        GlobalDecl,
        ConstDecl,
        TypeField,
        TypeDecl, 
        EnumDecl,
        // statements
        LetDecl,
        Break,
        Continue,
        Return,
        If,
        MatchCase,
        Match,
        While,
        For,
        Assign,
        Test,
        Write,




        // expressions
        BinaryOp,
        UnaryOp,
        Is,
        As,
        Member,
        CallArg,
        Call,
        OrElse,

        // patterns
        ArrayPattern,
        TuplePattern,

        // types
        ArrayType,
        TupleFieldType,
        TupleType,
        MapType,
        EventType,

    }; 

    /** Prints the ast node kind as string. 
     */
    void write(Writer & w, Kind kind);

    /** Template for an AST node. 
     
        Each node has source code location and a kind, which we use for RTTI. Note that the kind corresponds to the actual type of the node, not its semantic meaning.
     */
    class Node {
    public:
        virtual ~Node() = default;

        Node(Node const &) = delete;
        Node & operator = (Node const &) = delete;

        Kind kind() const { return kind_; }

        Location loc() const { return loc_; }

        void printTo(Writer & w) const {
            printTo(w, 0);
        }

        Type const * type() const { return type_; }

    protected:
        Node(Kind kind, Location loc): kind_{kind}, loc_{loc} { }

        virtual void printTo(Writer & w, uint32_t indent) const = 0;

        void printBase(Writer & w, uint32_t indent) const {
            for (uint32_t i = 0; i < indent; ++i)
                w << "  ";
            w << kind_ << "@" << loc_;
        }

        /** Prints the child on a new line, indented from the parent whose indent is given. Does nothing if the child is nullptr, so that optional children can be passed directly. 
         */
        static void printChild(Writer & w, Node const * child, uint32_t indent) {
            w << "\n";
            if (child == nullptr) {
                for (uint32_t i = 0; i < indent + 2; ++i)
                    w << "  ";
                w << "null";
            } else {
                child->printTo(w, indent + 2);
            }
        }

    private:
        friend class Typechecker;

        Kind kind_;
        Location loc_;
        Type const * type_ = nullptr;
    }; 

    template<typename T>
    class List : public Node {
    public:

        List(List<T> && other):
            Node{other.kind(), other.loc()},
            children_{std::move(other.children_)} {
        }

        ~List() override {
            for (Node * child : children_)
                delete child;
        }

        using iterator = typename std::vector<T *>::iterator;
        using const_iterator = typename std::vector<T *>::const_iterator;

        uint32_t numChildren() const { return static_cast<uint32_t>(children_.size()); }

        iterator begin() { return children_.begin(); }
        iterator end() { return children_.end(); }

        const_iterator begin() const { return children_.begin(); }
        const_iterator end() const { return children_.end(); }

        T * child(uint32_t i) const {
            ASSERT(i < children_.size());
            return children_[i];
        }

        /** Appends given node to the list. 
         */
        T * addChild(unique_ptr<T> child) {
            ASSERT(child != nullptr);
            T * result = child.release();
            children_.push_back(result);
            return result;
        }

        bool multiline() const {
            // TODO we can figure this out from the location information in the children, useful only for printing really
            UNIMPLEMENTED;
        }

    protected:

        List(Kind kind, Location loc): Node{kind, loc} { }

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChildren(w, indent);
        }

        void printChildren(Writer & w, uint32_t indent) const {
            for (Node const * child : children_)
                printChild(w, child, indent);
        }

    private:
        std::vector<T *> children_;
    };


    /** Block statement which is simply a sequence of statements. 
     */
    class Block : public List<Node> {
    public:
        static constexpr Kind KIND = Kind::Block;

        Block(Location l): List<Node>(KIND, l) {}
    }; 

    /** Identifier is simple AST node holding just a symbol. 
     
        It is used inside expressions as well as in more complex forms, such as function calls where we also want to preserve the symbol location (which the symbol alone would not give).
     */
    class Identifier : public Node {
    public:

        static constexpr Kind KIND = Kind::Identifier;

        Identifier(Symbol symbol, Location l) : 
            Node{KIND, l}, 
            symbol_{symbol} {
        }

        Identifier(Token const & t): 
            Node{KIND, t.loc}, 
            symbol_{t.asSymbol()} {
        }

        Symbol symbol() const { return symbol_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << symbol_;
        }

    private:
        Symbol symbol_;
    };

    /** Numeric literal. 
     
        All numeric literals are floats under the hood.
     */
    class Number : public Node {
    public:

        static constexpr Kind KIND = Kind::Number;

        Number(Token const & t): 
            Node{KIND, t.loc}, 
            num_{t.asNum()} {
        }

        float num() const { return num_; }

        bool isInteger() const { return std::floor(num_) == num_; }

        bool isInt16() const { 
            return isInteger() && num_ >= std::numeric_limits<int16_t>::min() && num_ <= std::numeric_limits<int16_t>::max(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << num_;
        }

    private:

        float num_;

    };

    /** Text literal.
     
        Contains the internalized string.
     */
    class Text : public Node {
    public:
        static constexpr Kind KIND = Kind::Text;

        Text(Token const & t): 
            Node{KIND, t.loc}, 
            text_{t.asTextLiteral()} {
        }

        TextLiteral text() const { return text_; }
    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << text_;
        }

    private:
        TextLiteral text_;
    }; // ast::Text

    class ArrayLiteral : public List<Node> {
    public:
        static constexpr Kind KIND = Kind::ArrayLiteral;

        ArrayLiteral(Location l): List<Node>(KIND, l) {}
    }; // ast::ArrayLiteral

    class TupleItem : public Node {
    public:
        static constexpr Kind KIND = Kind::TupleItem;

        TupleItem(Token const & t): 
            Node{KIND, t.loc}, 
            name_{new Identifier{t}} 
        {
            ASSERT(t.kind == TokenKind::Identifier);
        }

        ~TupleItem() override {
            delete name_;
            delete value_;
        }

        Identifier * name() const { return name_; }
        Node * value() const { return value_; }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

    protected:
        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, value_, indent);
        }

    private:

        Identifier * name_;
        Node * value_ = nullptr;
    }; // ast::TupleItem

    class TupleLiteral : public List<TupleItem> {
    public:
        static constexpr Kind KIND = Kind::TupleLiteral;    

        TupleLiteral(Location l): List<TupleItem>(KIND, l) {}

    }; // ast::TupleLiteral

    class MapItem : public Node {
    public:
        static constexpr Kind KIND = Kind::MapItem;

        MapItem(Location l): Node{KIND, l} {}

        ~MapItem() override {
            delete key_;
            delete value_;
        }

        Node * key() const { return key_; }
        Node * value() const { return value_; }

        void setKey(unique_ptr<Node> key) { 
            ASSERT(key_ == nullptr);
            key_ = key.release(); 
        }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

    protected:
    
        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, key_, indent);
            printChild(w, value_, indent);
        }

    private:
        Node * key_ = nullptr;
        Node * value_ = nullptr;
    }; // ast::MapItem

    class MapLiteral : public List<MapItem> {
    public:
        static constexpr Kind KIND = Kind::MapLiteral;

        MapLiteral(Location l): List<MapItem>(KIND, l) {}

    }; // ast:MapLiteral


    /** Function argument, which contains the argument name, type and defualt value. 
     
        Type and default value are optional. In such case the type must be inferred by the typechecker.
     */
    class LambdaArg : public Node {
    public:

        static constexpr Kind KIND = Kind::LambdaArg;

        LambdaArg(Token const & name): 
            Node{KIND, name.loc}, 
            name_{new Identifier{name}} {
        }

        ~LambdaArg() override {
            delete name_;
            delete typeAst_;
            delete pattern_;
        }

        Identifier * name() const { return name_; }
        Node * typeAst() const { return typeAst_; }
        Node * pattern() const { return pattern_; }

        void setTypeAst(unique_ptr<Node> typeAst) { 
            ASSERT(typeAst_ == nullptr);
            typeAst_ = typeAst.release(); 
        }

        void setPattern(unique_ptr<Node> pattern) { 
            ASSERT(pattern_ == nullptr);
            pattern_ = pattern.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, typeAst_, indent);
            printChild(w, pattern_, indent);
        }

    private:

        Identifier * name_;
        Node * typeAst_ = nullptr;
        Node * pattern_ = nullptr;

    };

    /** Lambda (anonymous function). 
     
        Has body only and *may* leave the arguments and the return type implicit, in which case theyt are inferred from the expected type (i.e. where we are storing them lambda). If the lambda is not stored anywhere, or is stored in a variable with no hints, the arguments and return type must be explicit.
     */
    class Lambda : public List<LambdaArg> {
    public:

        static constexpr Kind KIND = Kind::Lambda;

        Lambda(Location l): List<LambdaArg>{KIND, l} {}

        ~Lambda() override {
            delete returnTypeAst_;
            delete body_;
        }

        /** True if the lambda has its own signature (`fun(...)`), false if the whole signature comes from the expected type (`fun`). Distinguishes `fun` from `fun()`, as neither has any arguments. 
         */
        bool hasExplicitSignature() const { return explicitSignature_; }

        void setExplicitSignature(bool value) { explicitSignature_ = value; }

        Node * returnTypeAst() const { return returnTypeAst_; }
        bool returnOptional() const { return returnOptional_; }

        void setReturnTypeAst(unique_ptr<Node> returnType) { 
            ASSERT(returnTypeAst_ == nullptr);
            returnTypeAst_ = returnType.release(); 
        }

        void setReturnOptional(bool optional) { returnOptional_ = optional; }

        Block * body() const { return body_; }

        void setBody(unique_ptr<Block> body) {
            ASSERT(body_ == nullptr);
            body_ = body.release();
        }

    protected:

        Lambda(Kind kind, Location loc): List<LambdaArg>{kind, loc} { }

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            if (! explicitSignature_)
                w << " implicit";
            if (returnOptional_)
                w << " optional";
            printChildren(w, indent);
            printChild(w, returnTypeAst_, indent);
            printChild(w, body_, indent);
        }

    private:

        Node * returnTypeAst_ = nullptr;
        bool returnOptional_ = false;
        bool explicitSignature_ = false;
        Block * body_ = nullptr;
    };


    /** Function argument, which contains the argument name, type and defualt value. 
     
        The type is mandatory, the default value is optional. Lambda arguments, whose types can be omitted, are LambdaArg.
     */
    class Arg : public Node {
    public:

        static constexpr Kind KIND = Kind::Arg;

        Arg(Token const & name): 
            Node{KIND, name.loc}, 
            name_{new Identifier{name}} {
        }

        ~Arg() override {
            delete name_;
            delete typeAst_;
            delete defaultValue_;
        }

        Identifier * name() const { return name_; }
        Node * typeAst() const { return typeAst_; }
        Node * defaultValue() const { return defaultValue_; }

        void setTypeAst(unique_ptr<Node> typeAst) { 
            ASSERT(typeAst_ == nullptr);
            typeAst_ = typeAst.release(); 
        }

        void setDefaultValue(unique_ptr<Node> defaultValue) { 
            ASSERT(defaultValue_ == nullptr);
            defaultValue_ = defaultValue.release(); 
        }

        bool hasDefaultValue() const { return defaultValue_ != nullptr; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, typeAst_, indent);
            printChild(w, defaultValue_, indent);
        }

    private:

        Identifier * name_;
        Node * typeAst_ = nullptr;
        Node * defaultValue_ = nullptr;

    };

    /** Function declaration.  
      
        Consists of the arguments and the return type. Provides iterators over the arguments. Base template for the actual function nodes (Function, Method and Lambda) defined below. 
        
        This is also the AST used for function types (`fun(x : num) -> num`), in which case there is no body.
     */
    class FunDecl : public List<Arg> {
    public:

        static constexpr Kind KIND = Kind::FunDecl;

        FunDecl(Location l): List<Arg>{KIND, l} {}

        ~FunDecl() override {
            delete returnTypeAst_;
            delete body_;
        }

        Node * returnTypeAst() const { return returnTypeAst_; }
        bool returnOptional() const { return returnOptional_; }

        void setReturnTypeAst(unique_ptr<Node> returnType) { 
            ASSERT(returnTypeAst_ == nullptr);
            returnTypeAst_ = returnType.release(); 
        }

        void setReturnOptional(bool optional) { returnOptional_ = optional; }

        Block * body() const { return body_; }

        void setBody(unique_ptr<Block> body) {
            ASSERT(body_ == nullptr);
            body_ = body.release();
        }

        /** Returns function argument by name, or nullptr if not found.
         */
        Arg * getArg(Symbol name) const {
            for (Arg * arg : *this) {
                if (arg->name()->symbol() == name)
                    return arg;
            }
            return nullptr;
        }

    protected:
        FunDecl(Kind kind, Location l): List<Arg>{kind, l} {}

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printSignature(w, indent);
        }

        /** Prints the optional return flag on the node's line, followed by the arguments and the return type as children. 
         */
        void printSignature(Writer & w, uint32_t indent) const {
            if (returnOptional_)
                w << " optional";
            printChildren(w, indent);
            printChild(w, returnTypeAst_, indent);
            printChild(w, body_, indent);
        }

    private:

        Node * returnTypeAst_ = nullptr;
        bool returnOptional_ = false;
        Block * body_ = nullptr;
    };

    /** Named function. 
     
        Has function name and body.
     */
    class Function : public FunDecl {
    public:

        static constexpr Kind KIND = Kind::Function;

        Function(Location loc, std::unique_ptr<Identifier> name): 
            FunDecl{Kind::Function, loc}, 
            name_{name.release()} { 
        }

        ~Function() override {
            delete name_;
        }

        Identifier * name() const { return name_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            if (name_ != nullptr)
                w << " " << name_->symbol();
            printSignature(w, indent);
        }

    private:
        Identifier * name_ = nullptr;
    }; 

    /** Method. 
     
        Has method name, object type name and body. 
     */
    class Method : public FunDecl {
    public:

        static constexpr Kind KIND = Kind::Method;

        Method(Location loc, std::unique_ptr<Identifier> name, std::unique_ptr<Identifier> className): 
            FunDecl{Kind::Method, loc}, 
            name_{name.release()}, 
            className_{className.release()} { 
        }

        ~Method() override {
            delete name_;
            delete className_;
        }

        Identifier * name() const { return name_; }
        Identifier * className() const { return className_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " ";
            if (className_ != nullptr)
                w << className_->symbol() << ".";
            if (name_ != nullptr)
                w << name_->symbol();
            printSignature(w, indent);
        }

    private:
        Identifier * name_ = nullptr;
        Identifier * className_ = nullptr;
    };

    /** Use declaration which takes as argument the library name. 
     */
    class UseDecl : public Node {
    public:
        static constexpr Kind KIND = Kind::UseDecl;

        UseDecl(Location loc, Token const & name): 
            Node{KIND, loc}, 
            name_{new Identifier{name}} {
            ASSERT(name == TokenKind::Identifier);
        }

        ~UseDecl() override {
            delete name_;
        }

        Identifier * name() const { return name_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
        }

    private:
        Identifier * name_;
    }; // ast::UseDecl

    /** Base template for variable declarations. 
     
        Inherited by the GlobalDecl, ConstDecl and LetDecl nodes which do not add any functionality, but determine the binding type of the variable. The location points at the variable name to be declared as this is where the errors should be reported. The type and value are optional, in which case they must be inferred by the typechecker.
     */
    class VarDecl : public Node {
    public:

        Identifier * name() const { return name_; }
        Node * typeAst() const { return typeAst_; }
        Node * value() const { return value_; }

        void setTypeAst(unique_ptr<Node> typeAst) { 
            ASSERT(typeAst_ == nullptr);
            typeAst_ = typeAst.release(); 
        }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

    protected: 
        VarDecl(Kind kind, Token const & t): 
            Node{kind, t.loc}, 
            name_{new Identifier{t}} { 
            ASSERT(t == TokenKind::Identifier);
        }

        ~VarDecl() override {
            delete name_;
            delete typeAst_;
            delete value_;
        }

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, typeAst_, indent);
            printChild(w, value_, indent);
        }

    private:
        Identifier * name_;
        Node * typeAst_ = nullptr;
        Node * value_ = nullptr;
    };

    /** Global variable declaration (global scope only)
     
        The location points at the variable name to be declared, as that is where the errors should be reported.
     */
    class GlobalDecl : public VarDecl {
    public:
        static constexpr Kind KIND = Kind::GlobalDecl;

        GlobalDecl(Token const & t): VarDecl{KIND, t} {}
    };

    /** Const variable declaration (global or local scope)
     
        The location points at the variable name to be declared, as that is where the errors should be reported.
     */
    class ConstDecl : public VarDecl {
    public:
        static constexpr Kind KIND = Kind::ConstDecl;
        
        ConstDecl(Token const & t): VarDecl{KIND, t} {}
    };

    /** Declaratio of a type field. 
     
        Unlike functrion arguments, type fields are not optional. 
     */
    class TypeField : public Node {
    public:

        static constexpr Kind KIND = Kind::TypeField;

        TypeField(Token const & t): 
            Node{KIND, t.loc}, 
            name_{new Identifier{t}} {
            ASSERT(t == TokenKind::Identifier);
        }

        ~TypeField() override {
            delete name_;
            delete typeAst_;
            delete defaultValue_;
        }

        Identifier * name() const { return name_; }
        Node * typeAst() const { return typeAst_; }
        Node * defaultValue() const { return defaultValue_; }

        void setTypeAst(unique_ptr<Node> typeAst) { 
            ASSERT(typeAst_ == nullptr);
            typeAst_ = typeAst.release(); 
        }

        void setDefaultValue(unique_ptr<Node> defaultValue) { 
            ASSERT(defaultValue_ == nullptr);
            defaultValue_ = defaultValue.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, typeAst_, indent);
            printChild(w, defaultValue_, indent);
        }

    private:
        Identifier * name_;
        Node * typeAst_ = nullptr;
        Node * defaultValue_ = nullptr;
    }; // ast::TypeField

    class TypeDecl : public List<TypeField> {
    public:

        TypeDecl(Token const & t): 
            List{Kind::TypeDecl, t.loc},
            name_{new Identifier{t}} 
        {
            ASSERT(t == TokenKind::Identifier);
        }

        ~TypeDecl() override {
            delete name_;
            delete extends_;
            delete constructor_;
        }

        Identifier * name() const { return name_; }
        Identifier * extends() const { return extends_; }
        Lambda * constructor() const { return constructor_; }

        void setExtends(unique_ptr<Identifier> extends) { 
            ASSERT(extends_ == nullptr);
            extends_ = extends.release(); 
        }

        void setConstructor(unique_ptr<Lambda> constructor) { 
            ASSERT(constructor_ == nullptr);
            constructor_ = constructor.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, extends_, indent);
            printChild(w, constructor_, indent);
            printChildren(w, indent);
        }

    private:
        Identifier * name_; 
        Identifier * extends_ = nullptr;
        Lambda * constructor_ = nullptr;

    }; // ast::TypeDecl

    class EnumDecl : public List<Identifier> {
    public:
        static constexpr Kind KIND = Kind::EnumDecl;

        EnumDecl(Token const & t): 
            List{KIND, t.loc}, 
            name_{new Identifier{t}} {
            ASSERT(t == TokenKind::Identifier);
        }

        ~EnumDecl() override {
            delete name_;
        }

        Identifier * name() const { return name_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChildren(w, indent);
        }

    private:
        Identifier * name_;

    }; // ast::EnumDecl


    /** Local variable declaration (local scope only)
     
        The location points at the variable name to be declared, as that is where the errors should be reported.
     */
    class LetDecl : public VarDecl {
    public:
        static constexpr Kind KIND = Kind::LetDecl;

        LetDecl(Token const & t): VarDecl{KIND, t} {}
    };

    /** Break statement.
     */
    class Break : public Node {
    public:
        static constexpr Kind KIND = Kind::Break;

        Break(Location loc): Node{Kind::Break, loc} { }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
        }
    };  // ast::Break

    /** Continue statement.
     */
    class Continue : public Node {
    public:
        static constexpr Kind KIND = Kind::Continue;

        Continue(Location loc): Node{Kind::Continue, loc} { }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
        }
    }; // ast::Continue

    /** Return statement.
     
        With optional value. 
     */
    class Return : public Node {
    public:
        static constexpr Kind KIND = Kind::Return;

        Return(Location loc): Node{Kind::Return, loc} { }

        ~Return() override {
            delete value_;
        }

        Node * value() const { return value_; }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, value_, indent);
        }

    private:
        Node * value_ = nullptr;
    }; // ast::Return

    /** If statement with condition and true & false cases.
     
        The if statement doubles also as the if expression and hence the true and false cases are Nodes not Blocks.
     */
    class If : public Node {
    public:
        static constexpr Kind KIND = Kind::If;

        If(Location loc): Node{Kind::If, loc} { }

        ~If() override {
            delete condition_;
            delete thenCase_;
            delete elseCase_;
        }

        Node * condition() const { return condition_; }
        Node * thenCase() const { return thenCase_; }
        Node * elseCase() const { return elseCase_; }

        void setCondition(unique_ptr<Node> condition) { 
            ASSERT(condition_ == nullptr);
            condition_ = condition.release(); 
        }

        void setThenCase(unique_ptr<Node> thenCase) { 
            ASSERT(thenCase_ == nullptr);
            thenCase_ = thenCase.release(); 
        }

        void setElseCase(unique_ptr<Node> elseCase) { 
            ASSERT(elseCase_ == nullptr);
            elseCase_ = elseCase.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, condition_, indent);
            printChild(w, thenCase_, indent);
            printChild(w, elseCase_, indent);
        }

    private:
        Node * condition_ = nullptr;
        Node * thenCase_ = nullptr;
        Node * elseCase_ = nullptr;
    }; // ast::If

    /** Match cases consist of a pattern and a body. 
     */
    class MatchCase : public Node {
    public:
        static constexpr Kind KIND = Kind::MatchCase;

        MatchCase(Location loc): Node{Kind::MatchCase, loc} { }

        ~MatchCase() override {
            delete pattern_;
            delete body_;
        }

        Node * pattern() const { return pattern_; }
        Node * body() const { return body_; }

        void setPattern(unique_ptr<Node> pattern) { 
            ASSERT(pattern_ == nullptr);
            pattern_ = pattern.release(); 
        }

        void setBody(unique_ptr<Node> body) { 
            ASSERT(body_ == nullptr);
            body_ = body.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, pattern_, indent);
            printChild(w, body_, indent);
        }

    private:
        Node * pattern_ = nullptr;
        Node * body_ = nullptr;
    }; // ast::MatchCase

    /** Match statement, which is the value matched,  list of match cases and an optional else case. 
     */
    class Match : public List<MatchCase> {
    public:
        static constexpr Kind KIND = Kind::Match;

        Match(Location loc): List<MatchCase>{KIND, loc} { }

        ~Match() override {
            delete value_;
            delete elseCase_;
        }

        Node * value() const { return value_; }
        Node * elseCase() const { return elseCase_; }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

        void setElseCase(unique_ptr<Node> elseCase) { 
            ASSERT(elseCase_ == nullptr);
            elseCase_ = elseCase.release(); 
        }

    protected:

        /** Prints the matched value first, followed by the cases and the optional else case.
         */
        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, value_, indent);
            printChildren(w, indent);
            printChild(w, elseCase_, indent);
        }

    private:
        Node * value_ = nullptr;
        Node * elseCase_ = nullptr;
    }; // ast::Match

    /** While loop. 
     */
    class While : public Node {
    public:
        static constexpr Kind KIND = Kind::While;

        While(Location loc): Node{Kind::While, loc} { }

        ~While() override {
            delete condition_;
            delete body_;
        }

        Node * condition() const { return condition_; }
        Node * body() const { return body_; }

        void setCondition(unique_ptr<Node> condition) { 
            ASSERT(condition_ == nullptr);
            condition_ = condition.release(); 
        }

        void setBody(unique_ptr<Node> body) { 
            ASSERT(body_ == nullptr);
            body_ = body.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, condition_, indent);
            printChild(w, body_, indent);
        }

    private:
        Node * condition_ = nullptr;
        Node * body_ = nullptr;
    }; // ast::While

    class For : public Node {
    public:
        static constexpr Kind KIND = Kind::For;

        For(Location loc): Node{Kind::For, loc} { }

        ~For() override {
            delete iter_;
            delete iter2_;
            delete container_;
            delete step_;
            delete body_;
        }

        Identifier * iter() const { return iter_; }
        Identifier * iter2() const { return iter2_; }

        Node * container() const { return container_; }
        Node * step() const { return step_; }
        Node * body() const { return body_; }

        void setIter(unique_ptr<Identifier> iter) { 
            ASSERT(iter_ == nullptr);
            iter_ = iter.release(); 
        }

        void setIter2(unique_ptr<Identifier> iter2) { 
            ASSERT(iter2_ == nullptr);
            iter2_ = iter2.release(); 
        }

        void setContainer(unique_ptr<Node> container) { 
            ASSERT(container_ == nullptr);
            container_ = container.release(); 
        }

        void setStep(unique_ptr<Node> step) { 
            ASSERT(step_ == nullptr);
            step_ = step.release(); 
        }

        void setBody(unique_ptr<Node> body) { 
            ASSERT(body_ == nullptr);
            body_ = body.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, iter_, indent);
            printChild(w, iter2_, indent);
            printChild(w, container_, indent);
            printChild(w, step_, indent);
            printChild(w, body_, indent);
        }

    private:
        Identifier * iter_ = nullptr;
        Identifier * iter2_ = nullptr;
        Node * container_ = nullptr;
        Node * step_ = nullptr;
        Node * body_ = nullptr;
    }; // ast::For

    /** Assignment statement. 
     
        Covers both the plain assignment and the compound ones (`+=`, `-=`, `*=` and `/=`), distinguished by the operator. 
     */
    class Assign : public Node {
    public:

        static constexpr Kind KIND = Kind::Assign;

        Assign(Token const & op, unique_ptr<Node> left): 
            Node{KIND, op.loc}, 
            op_{op.kind}, 
            left_{left.release()} 
        {
            ASSERT(op.isAssignmentOperator());
        }

        ~Assign() override {
            delete left_;
            delete right_;
        }

        TokenKind op() const { return op_; }
        Node * left() const { return left_; }
        Node * right() const { return right_; }

        void setRight(unique_ptr<Node> right) { 
            ASSERT(right_ == nullptr);
            right_ = right.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << op_;
            printChild(w, left_, indent);
            printChild(w, right_, indent);
        }

    private:
        TokenKind op_;
        Node * left_;
        Node * right_ = nullptr;
    }; // ast::Assign

    /** Test statement. 
     
        Simply verifies that the value evaluates to true at runtime, otherwise stops the program with an error. Useful for testing and debugging.
     */
    class Test : public Node {
    public:
        static constexpr Kind KIND = Kind::Test;

        Test(Location loc): Node{Kind::Test, loc} { }

        ~Test() override {
            delete value_;
        }

        Node * value() const { return value_; }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, value_, indent);
        }

    private:
        Node * value_ = nullptr;
    }; // ast::Test

    /** Writes given value to the debug console output. Useful for testing and debugging.
     */
    class Write : public Node {
    public:
        static constexpr Kind KIND = Kind::Write;

        Write(Location loc): Node{Kind::Write, loc} { }

        ~Write() override {
            delete value_;
        }

        Node * value() const { return value_; }

        void setValue(unique_ptr<Node> value) { 
            ASSERT(value_ == nullptr);
            value_ = value.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, value_, indent);
        }

    private:
        Node * value_ = nullptr;
    }; // ast::Write

    /** Binary operator. 
     
        Takes the binary operator kind and left and right operands. 
     */
    class BinaryOp : public Node {
    public:

        static constexpr Kind KIND = Kind::BinaryOp;

        BinaryOp(Token const & op, std::unique_ptr<Node> left): 
            Node{Kind::BinaryOp, op.loc}, 
            op_{op.kind}, 
            left_{left.release()} 
        {
            ASSERT(op.isBinaryOperator());
        }

        ~BinaryOp() override {
            delete left_;
            delete right_;
        }

        TokenKind op() const { return op_; }
        Node * left() const { return left_; }
        Node * right() const { return right_; }

        void setRight(unique_ptr<Node> right) { 
            ASSERT(right_ == nullptr);
            right_ = right.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << op_;
            printChild(w, left_, indent);
            printChild(w, right_, indent);
        }

    private:
        TokenKind op_;
        Node * left_;
        Node * right_ = nullptr;
    }; // ast::BinaryOp

    /** Unary operator. 
     
        Takes the unary operator kind and the operand. 
     */
    class UnaryOp : public Node {
    public:

        static constexpr Kind KIND = Kind::UnaryOp;

        UnaryOp(Token const & op): 
            Node{Kind::UnaryOp, op.loc}, 
            op_{op.kind} {
            ASSERT(op.isUnaryOperator());
        }

        ~UnaryOp() override {
            delete operand_;
        }

        TokenKind op() const { return op_; }
        Node * operand() const { return operand_; }

        void setOperand(unique_ptr<Node> operand) { 
            ASSERT(operand_ == nullptr);
            operand_ = operand.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << op_;
            printChild(w, operand_, indent);
        }

    private:

        TokenKind op_;
        Node * operand_ = nullptr;
    }; // ast::UnaryOp

    /** Pattern test (`value is pattern`).
     */
    class Is : public Node {
    public:

        static constexpr Kind KIND = Kind::Is;

        Is(Location loc, unique_ptr<Node> value): 
            Node{KIND, loc}, 
            value_{value.release()} {
        }

        ~Is() override {
            delete value_;
            delete pattern_;
        }

        Node * value() const { return value_; }
        Node * pattern() const { return pattern_; }

        void setPattern(unique_ptr<Node> pattern) { 
            ASSERT(pattern_ == nullptr);
            pattern_ = pattern.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, value_, indent);
            printChild(w, pattern_, indent);
        }

    private:
        Node * value_;
        Node * pattern_ = nullptr;
    }; // ast::Is

    /** Type cast (`value as type`). 
     
        The optional `orelse` branch is not part of the cast, but wraps it (see OrElse).
     */
    class As : public Node {
    public:

        static constexpr Kind KIND = Kind::As;

        As(Location loc, unique_ptr<Node> value): 
            Node{KIND, loc}, 
            value_{value.release()} {
        }

        ~As() override {
            delete value_;
            delete typeAst_;
        }

        Node * value() const { return value_; }
        Node * typeAst() const { return typeAst_; }

        void setTypeAst(unique_ptr<Node> typeAst) { 
            ASSERT(typeAst_ == nullptr);
            typeAst_ = typeAst.release(); 
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, value_, indent);
            printChild(w, typeAst_, indent);
        }

    private:
        Node * value_;
        Node * typeAst_ = nullptr;
    }; // ast::As

    /** Member access. 
     
        Member access holds a node for the object itself and an identifier for the member. Corresponds to the `.` operator in the source code.
     */
    class Member : public Node {
    public:

        static constexpr Kind KIND = Kind::Member;

        Member(unique_ptr<Node> object, Token const & name):
            Node{Kind::Member, name.loc}, 
            object_{object.release()}, 
            name_{new Identifier{name}} 
        {
            ASSERT(name == TokenKind::Identifier);
        }

        ~Member() override {
            delete name_;
            delete object_;
        }

        Node * object() const { return object_; }
        Identifier * name() const { return name_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, object_, indent);
        }

    private:
        Node * object_ = nullptr;
        Identifier * name_;

    }; // ast::Member


    /** Function call argument. 
     
        As the functions can be called with positional, or named arguments, the call argument contains *always* the value, and optionally the name of the argument as well. Empty symbol denotes no value name presented
     */
    class CallArg : public Node {
    public:

        static constexpr Kind KIND = Kind::CallArg;

        CallArg(Location loc, unique_ptr<Node> value, unique_ptr<Identifier> name): 
            Node{Kind::CallArg, loc}, 
            value_{value.release()}, 
            name_{name.release()} {
        }

        ~CallArg() override {
            delete value_;
            delete name_;
        }

        Node * value() const { return value_; }
        Identifier * name() const { return name_; }

    protected:

        /** Prints the argument name (if any) on the node's line, followed by the value. 
         */
        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            if (name_ != nullptr)
                w << " " << name_->symbol();
            printChild(w, value_, indent);
        }

    private:
        Node * value_ = nullptr;
        Identifier * name_ = nullptr;

    }; 

    /** Function or method call. 
     
        Call holds the callee, which is any node that evaluates to a function or method, and the arguments over which it can iterate. Each argument holds the value itself and optionally its name for keyword matching. 
     */
    class Call : public List<CallArg> {
    public:

        static constexpr Kind KIND = Kind::Call;

        Call(Location loc, unique_ptr<Node> callee): 
            List{Kind::Call, loc}, 
            callee_{callee.release()} {
        }
    
        ~Call() override {
            delete callee_;
        }

        Node * callee() const { return callee_; }

    protected:

        /** The callee is printed as the first child, followed by the arguments.
         */
        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, callee_, indent);
            printChildren(w, indent);
        }

    private:
        Node * callee_ = nullptr;
    }; 

    /** The `orelse` operator, whose left side is either a call returning optional value, or a cast (`as`), and the right side is the fallback. 
     */
    class OrElse : public Node {
    public:
    
        static constexpr Kind KIND = Kind::OrElse;

        OrElse(Location loc, unique_ptr<Node> left): 
            Node{Kind::OrElse, loc},
            left_{left.release()} {
        }

        ~OrElse() override {
            delete left_;
            delete orElse_;
        }

        Node * left() const { return left_; }
        Node * right() const { return orElse_; }

        void setOrElse(unique_ptr<Node> orElse) { 
            ASSERT(orElse_ == nullptr);
            orElse_ = orElse.release(); 
        }

    protected:
    
        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, left_, indent);
            printChild(w, orElse_, indent);
        }

    private:
    
        Node * left_ = nullptr;
        Node * orElse_ = nullptr;    

    }; // ast::OrElse


    // types

    /** Array pattern, i.e. list of patterns that match the array elements by their positions. 
     
        When the pattern ends with `*`, the array can have extra elements, which are ignored. The `*` is not an element of the list, see hasRest().
     */
    class ArrayPattern : public List<Node> {
    public:
        static constexpr Kind KIND = Kind::ArrayPattern;

        ArrayPattern(Location loc): List<Node>{KIND, loc} { }

        bool hasRest() const { return hasRest_; }

        void setHasRest(bool value) { hasRest_ = value; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            if (hasRest_)
                w << " *";
            printChildren(w, indent);
        }

    private:
        bool hasRest_ = false;
    }; // ast::ArrayPattern

    /** Tuple pattern, which matches the fields of a tuple, or of an object by their names. The values of the items are the patterns the fields must match.
     
        When the type name is given, this is the type pattern (`Point(x is 1, *)`), which only matches objects of the given type (or its subtypes). For plain tuple patterns the type name is nullptr. 

        When the pattern ends with `*`, the fields that are not listed are ignored. The `*` is not an element of the list, see hasRest().
     */
    class TuplePattern : public List<TupleItem> {
    public:
        static constexpr Kind KIND = Kind::TuplePattern;

        TuplePattern(Location loc): List<TupleItem>{KIND, loc} { }

        ~TuplePattern() override {
            delete typeName_;
        }

        Identifier * typeName() const { return typeName_; }

        void setTypeName(unique_ptr<Identifier> typeName) { 
            ASSERT(typeName_ == nullptr);
            typeName_ = typeName.release(); 
        }

        bool hasRest() const { return hasRest_; }

        void setHasRest(bool value) { hasRest_ = value; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            if (hasRest_)
                w << " *";
            printChild(w, typeName_, indent);
            printChildren(w, indent);
        }

    private:
        Identifier * typeName_ = nullptr;
        bool hasRest_ = false;
    }; // ast::TuplePattern

    /** Array type simply holds in it the type of the elements it contains. 
     */
    class ArrayType : public Node {
    public:
        static constexpr Kind KIND = Kind::ArrayType;

        ArrayType(Location loc): Node{Kind::ArrayType, loc} { }

        ~ArrayType() override {
            delete elementType_;
        }

        Node * elementType() const { return elementType_; } 

        void setElementType(unique_ptr<Node> type) {
            ASSERT(elementType_ == nullptr);
            elementType_ = type.release();
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, elementType_, indent);
        }

    private:

        Node * elementType_ = nullptr;

    }; // ast::ArrayType

    class TupleFieldType : public Node {
    public:
        static constexpr Kind KIND = Kind::TupleFieldType;

        TupleFieldType(Token const & t): 
            Node{Kind::TupleFieldType, t.loc}, 
            name_{new Identifier{t}} 
        {
            ASSERT(t == TokenKind::Identifier);
        }

        ~TupleFieldType() override {
            delete name_;
            delete typeAst_;
        }

        Identifier * name() const { return name_; }
        Node * typeAst() const { return typeAst_; }

        void setTypeAst(unique_ptr<Node> type) {
            ASSERT(typeAst_ == nullptr);
            typeAst_ = type.release();
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << name_->symbol();
            printChild(w, typeAst_, indent);
        }

    private:
        Identifier * name_;
        Node * typeAst_ = nullptr;
    }; // ast::FieldType

    class TupleType : public List<TupleFieldType> {
    public:

        static constexpr Kind KIND = Kind::TupleType;

        TupleType(Location loc): List{Kind::TupleType, loc} { }

    }; // ast::TupleType

    class MapType : public Node {
    public:
        static constexpr Kind KIND = Kind::MapType;

        MapType(Location loc): Node{Kind::MapType, loc} { }

        ~MapType() override {
            delete keyType_;
            delete valueType_;
        }

        Node * keyType() const { return keyType_; }
        Node * valueType() const { return valueType_; }

        void setKeyType(unique_ptr<Node> type) {
            ASSERT(keyType_ == nullptr);
            keyType_ = type.release();
        }

        void setValueType(unique_ptr<Node> type) {
            ASSERT(valueType_ == nullptr);
            valueType_ = type.release();
        }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            printChild(w, keyType_, indent);
            printChild(w, valueType_, indent);
        }

    private:
        Node * keyType_ = nullptr;
        Node * valueType_ = nullptr;

    }; // ast::MapType

    /** Event type, which is a list of the event arguments. Unlike functions, events do not return anything. 
     
        There is no node for function types, which use FunDecl without a body. 
     */
    class EventType : public List<Arg> {
    public:
        static constexpr Kind KIND = Kind::EventType;

        EventType(Location loc): List<Arg>{KIND, loc} { }

    }; // ast::EventType

}