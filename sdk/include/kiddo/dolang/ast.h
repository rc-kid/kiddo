#pragma once

#include <cmath>
#include <limits>
#include <vector>

#include <kiddo/kiddo.h>
#include <kiddo/memory.h>
#include <kiddo/dolang/ast_token.h>

namespace kiddo::dolang::ast {

    class Type;
    class Typechecker;

    enum class Kind {
        Block,
        Identifier,
        Number,
        Boolean,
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

    /** Boolean literal, i.e. `true` or `false`.
     */
    class Boolean : public Node {
    public:

        static constexpr Kind KIND = Kind::Boolean;

        Boolean(Token const & t): 
            Node{KIND, t.loc}, 
            value_{t.kind == TokenKind::kwTrue} {
            ASSERT(t.kind == TokenKind::kwTrue || t.kind == TokenKind::kwFalse);
        }

        bool value() const { return value_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " " << (value_ ? "true" : "false");
        }

    private:

        bool value_;

    }; // ast::Boolean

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

        /** Adds a variable to the function's list of variables.
         */
        void addVariable(Node * variable) {
            ASSERT(variable != nullptr);
            variables_.push_back(variable);
        }

        /** Returns the iterable list of variables declared in the function body.
         */
        std::vector<Node *> const & variables() const { return variables_; }

    protected:

        Function(Kind kind, Location loc, std::unique_ptr<Identifier> name): 
            FunDecl{kind, loc}, 
            name_{name.release()} { 
        }

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            if (name_ != nullptr)
                w << " " << name_->symbol();
            printSignature(w, indent);
        }

    private:
        Identifier * name_ = nullptr;

        // a non-owning list of variables declared in the function body. This is filled by the typechecker and later used by compiler to allocate local variable slots.
        std::vector<Node *> variables_;
    }; 

    /** Method. 
     
        Has method name, object type name and body. Inherits from Function as the entire function machinery is essentially the same, this only adds the class name.
     */
    class Method : public Function {
    public:

        static constexpr Kind KIND = Kind::Method;

        Method(Location loc, std::unique_ptr<Identifier> name, std::unique_ptr<Identifier> className): 
            Function{KIND, loc, std::move(name)}, 
            className_{className.release()} { 
        }

        ~Method() override {
            delete className_;
        }

        Identifier * className() const { return className_; }

    protected:

        void printTo(Writer & w, uint32_t indent) const override {
            printBase(w, indent);
            w << " ";
            if (className_ != nullptr)
                w << className_->symbol() << ".";
            if (name() != nullptr)
                w << name()->symbol();
            printSignature(w, indent);
        }

    private:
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