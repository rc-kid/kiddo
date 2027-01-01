#pragma once

#include <cstring>

#include <kiddo/dolang/ast_token.h>
#include <kiddo/dolang/ast_lexer.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang::ast {

    class Parser {
    public:

        static ast::Program parse(String const & source) {
            MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source.c_str()), static_cast<uint32_t>(source.size())}};
            return parse(stream);
        }

        static ast::Program parse(char const * source) {
            MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
            return parse(stream);
        }   

        static ast::Program parse(ReadStream & from) {
            Parser p{from};
            p.PROGRAM();
            return std::move(p.root_);
        }

    protected:

        class FunctionGuard {
        public:
            FunctionGuard(Parser & parser, Function * fun): 
                parser_{parser}, 
                oldFunction_{parser.f_} 
            {
                parser_.f_ = fun;
            }

            ~FunctionGuard() {
                parser_.f_ = oldFunction_;
            }
        private:
            Parser & parser_;
            Function * oldFunction_;

        }; // Parser::FunctionGuard


        /** PROGRAM := [ TOP_DECL { newline TOP_DECL } ] 
         */
        void PROGRAM();

        /** LIST(X) := [ X { ',' X } [ ',' ] ]
                     |= indent LINE(X) { [ ',' ] newline LINE(X) } [ ',' ] dedent

            Parses list of X into the given list node (likely a descendant). Returns the list node itself, or nullptr if the parsing failed. The result is not necessary as we also take list aas argument, but using it allows to use the TRY macro used inside the parser.

            When parseChild returns nullptr without raising an error, the item has been parsed, but is not added to the list (e.g. the constructor in TYPE_DECL).
         */
        template<typename T>
        List<T> * LIST(List<T> * list, std::function<bool(TokenKind)> isListEnd, std::function<unique_ptr<T>()> parseChild) {
            markBlockStart();
            if (top() == TokenKind::Indent) {
                pop();
                while (true) {
                    auto x = parseChild();
                    if (root_.hasError())
                        return nullptr;
                    if (x != nullptr)
                        list->addChild(std::move(x));
                    bool comma = condPop(TokenKind::opComma);
                    if (condPop(TokenKind::Newline))
                        continue;
                    if (condPop(TokenKind::Dedent))
                        return list;
                    if (! comma) {
                        unexpectedTokenError(top(), STR("Expected , or new line, got " << top().kind));
                        return nullptr;
                    }
                }
            } else {
                if (isListEnd(top().kind))
                    return list;
                while (true) {
                    auto x = parseChild();
                    if (root_.hasError())
                        return nullptr;
                    if (x != nullptr)
                        list->addChild(std::move(x));
                    if (! condPop(TokenKind::opComma))
                        return list;
                    if (isListEnd(top().kind))
                        return list;
                }
            }
        }
        
        template<typename T>
        List<T> * LIST(List<T> * list, TokenKind close, std::function<unique_ptr<T>()> parseChild) {
            return LIST<T>(list, [close](TokenKind k) { return k == close; }, parseChild);
        }



        /** BLOCK := indent STATEMENT { newline STATEMENT } dedent

            Sets the block start flag itself, so that the next line indented more is the indent of the block. This must happen before the first top() call as that is where the newline is translated.

            Blocks inside single line lists are discouraged, but this is not checked.
         */
        unique_ptr<Block> BLOCK();

        // top level statements

        /** TOP_DECL := USE_DECL | GLOBAL_DECL | CONST_DECL | FUN_DECL | TYPE_DECL | ENUM_DECL | EXPR_STMT

            Anything that does not start with a declaration keyword is parsed as expression statement. Only event assignments are valid at the top level, but that is a semantic check.
         */
        unique_ptr<Node> TOP_DECL();

        /** USE_DECL := 'use' ident
         */
        unique_ptr<Node> USE_DECL();

        /** GLOBAL_DECL := 'global' ident [ ':' TYPE ] [ '=' EXPR ]
         */
        unique_ptr<GlobalDecl> GLOBAL_DECL();

        /** CONST_DECL := 'const' ident [ ':' TYPE ] [ '=' EXPR ]
         */
        unique_ptr<ConstDecl> CONST_DECL();


        /** FUN_DECL := 'fun' ident [ '.' ident ] SIGNATURE BLOCK
         */
        unique_ptr<Node> FUN_DECL();

        /** SIGNATURE := ARGS [ '->' [ 'optional' ] TYPE ]

            Parses the arguments and the return type into the given function. Shared by function declarations and function types. As with LIST, returns the function itself, or nullptr if the parsing failed.
         */
        FunDecl * SIGNATURE(FunDecl * fun);

        /** ARGS := '(' LIST(ARG) ')'
            ARG := ident ':' TYPE [ '=' EXPR ]

            Parses the arguments into the given list. Returns the list itself, or nullptr if the parsing failed.
         */
        List<Arg> * ARGS(List<Arg> * list);

        /** TYPE_DECL := 'type' ident [ 'extends' ident ] '=' '(' LIST(FIELD_DECL) ')'
            FIELD_DECL := ident [ ':' TYPE ] [ '=' EXPR ]
                       |= 'constructor' '=' LAMBDA

            There can be at most one constructor and it must be the last item in the list.

            Note that the constructor lambda cannot have any arguments, which we check later in the typechecker. 
         */
        unique_ptr<Node> TYPE_DECL();

        /** ENUM_DECL := 'enum' ident '=' LIST(ENUM_VALUE)
            ENUM_VALUE := ident

            The values are a list without brackets. When the values start right after the `=`, the list is in the single line form and ends with the line. When the line ends after the `=` and the values follow on lines indented more, it is in the multi-line form, which ends with the dedent. As there is no closing bracket, the end of the line serves as one for the single line form. There must be at least one value.
         */
        unique_ptr<Node> ENUM_DECL();

        // statements

        /** STATEMENT := LET_DECL | CONST_DECL | IF_STMT | MATCH_STMT | WHILE_STMT | FOR_STMT | RETURN_STMT
                       |= 'break' | 'continue' | 'write' EXPR | 'test' EXPR | EXPR_STMT
         */
        unique_ptr<Node> STATEMENT();

        /** LET_DECL := 'let' ident [ ':' TYPE ] [ '=' EXPR ]
         */
        unique_ptr<LetDecl> LET_DECL();

        /** IF_STMT := 'if' EXPR 'then' BLOCK [ 'else' ( IF_STMT | BLOCK ) ]

            The `else if` chain must be on the same line, `if` on the next line is a statement of the else block. A line starting with `else` produces no newline, so the else follows the dedent of the block directly.
         */
        unique_ptr<If> IF_STMT();

        /** MATCH_STMT := 'match' EXPR 'when' indent MATCH_STMT_CASES dedent
            MATCH_STMT_CASES := CASE_STMT { newline CASE_STMT } [ 'else' BLOCK ]
                             |= 'else' BLOCK
            CASE_STMT := is PATTERN then BLOCK

            There must be at least one case, which can be the else case. A line starting with `else` produces no newline, so the else case follows the last case directly.
         */
        unique_ptr<Match> MATCH_STMT();

        /** WHILE_STMT := 'while' EXPR 'do' BLOCK
         */
        unique_ptr<While> WHILE_STMT();

        /** FOR_STMT := 'for' ident [ ',' ident ] 'in' EXPR [ 'step' EXPR ] 'do' BLOCK
         */
        unique_ptr<For> FOR_STMT();

        /** RETURN_STMT := 'return' [ EXPR ]

            There is no value when the next token is newline, or dedent.
         */
        unique_ptr<Return> RETURN_STMT();

        /** EXPR_STMT := EXPR [ ( '=' | '+=' | '-=' | '*=' | '/=' ) EXPR ]
         
            Expression statement is expression which may be optionally followed by an assignment operator and the value as in dolang assignments cannot be chained and can only appear in statements.
         */
        unique_ptr<Node> EXPR_STMT();

        // expressions

        /** EXPR := OR_EXPR [ 'is' PATTERN ] [ 'as' TYPE [ 'orelse' OR_EXPR ] ]

            The `is` operator has lower precedence than all others but `as` and is non-associative, so it can only appear at the top of an expression, or inside parentheses. It evaluates to bool. The `is not` form is `is` followed by a negated pattern, as `not` is part of the PATTERN.

            The `as` operator has even lower precedence and is non-associative too. Its fallback is the same as that of the calls (see POSTFIX_EXPR). That the fallback is present when the cast can fail is a semantic check.

            The if, match, return, break and continue expressions are parsed as PRIMARY.
         */
        unique_ptr<Node> EXPR();

        /** OR_EXPR := AND_EXPR { 'or' AND_EXPR }
         */
        unique_ptr<Node> OR_EXPR();
        /** AND_EXPR := NOT_EXPR { 'and' NOT_EXPR }
         */
        unique_ptr<Node> AND_EXPR();

        /** NOT_EXPR := 'not' NOT_EXPR | PRIMARY
         */
        unique_ptr<Node> NOT_EXPR();

        /** EQ_EXPR := CMP_EXPR { '==' CMP_EXPR }
                     |= CMP_EXPR { '!=' CMP_EXPR }

            Mixing == and != in a single chain is an error.
         */
        unique_ptr<Node> EQ_EXPR();

        /** CMP_EXPR := ADD_EXPR { ( '<' | '<=' | '>' | '>=' ) ADD_EXPR }
         */
        unique_ptr<Node> CMP_EXPR();

        /** ADD_EXPR := MUL_EXPR { ( '+' | '-' ) MUL_EXPR }
         */
        unique_ptr<Node> ADD_EXPR();

        /** MUL_EXPR := UNARY_EXPR { ( '*' | '/' | 'div' | 'mod' ) UNARY_EXPR }
         */
        unique_ptr<Node> MUL_EXPR();

        /** UNARY_EXPR := ( '-' | 'clone' ) UNARY_EXPR | POSTFIX_EXPR
         */
        unique_ptr<Node> UNARY_EXPR();

        /** POSTFIX_EXPR := PRIMARY { '.' ident | '[' EXPR ']' | CALL_EXPR [ 'orelse' OR_EXPR ] }
            CALL_EXPR := '(' LIST(CALL_ARG) ')'
            CALL_ARG := [ ident '=' ] EXPR

            orelse can only follow a call. Its right hand side takes everything except the `is` operator, so the postfix expression always ends with it. That the call returns an optional value is a semantic check.
         */
        unique_ptr<Node> POSTFIX_EXPR();

        /** PRIMARY := LITERAL | ident | 'self' | 'none'
                    |= PAREN_OR_TUPLE | IF_EXPR | MATCH_EXPR | RETURN_STMT | 'break' | 'continue'
            LITERAL := number | string | 'true' | 'false'
                    |= ARRAY_LITERAL | MAP_LITERAL | LAMBDA

            Parenthesized expression and tuple literal both start with '(' so they are parsed together, see PAREN_OR_TUPLE.
         */
        unique_ptr<Node> PRIMARY();

        /** PAREN_OR_TUPLE := '(' EXPR ')'
                           |= '(' LIST(TUPLE_FIELD) ')'
            TUPLE_FIELD = ident '=' EXPR

            Empty parentheses are an error, as tuples must have at least one field.
         */
        unique_ptr<Node> PAREN_OR_TUPLE();

        /** ARRAY_LITERAL := '[' LIST(EXPR) ']'
         */
        unique_ptr<Node> ARRAY_LITERAL();

        /** MAP_LITERAL := '{' LIST(MAP_ITEM) '}'
            MAP_ITEM := EXPR '->' EXPR
         */
        unique_ptr<Node> MAP_LITERAL();

        /** LAMBDA := 'fun' [ SIGNATURE(LAMBDA_ARG) ] BLOCK 
            LAMBDA_ARG := ident [ ':' TYPE ] [ 'is' PATTERN ]
         
            The signature is optional, `(` starts it and `indent` starts the body. When the signature is missing, hasExplicitSignature() of the lambda is false, which is different from the empty arguments list (`fun()`).
         */
        unique_ptr<Lambda> LAMBDA();

        /** IF_EXPR := 'if' EXPR 'then' EXPR 'else' EXPR

            Cases are expressions only. As the block start flag is not set, line breaks inside are continuations.
         */
        unique_ptr<Node> IF_EXPR();

        /** MATCH_EXPR := 'match' EXPR 'when' MATCH_EXPR_CASES
            MATCH_EXPR_CASES := CASE_EXPR { CASE_EXPR } [ 'else' EXPR ]
                             |= 'else' EXPR
            CASE_EXPR := 'is' PATTERN 'then' OR_EXPR

            Same as in IF_EXPR, cases are expressions only and line breaks inside are continuations. The case values are OR_EXPR, so they cannot contain the `is` operator (unless in parentheses) and `is` always starts the next case. That the cases are exhaustive, or that there is the else case is a semantic check.
         */
        unique_ptr<Node> MATCH_EXPR();

        // type declarations

        /** TYPE := POD_TYPE | ARRAY_TYPE | TUPLE_TYPE | MAP_TYPE | FUN_TYPE | EVENT_TYPE
         */
        unique_ptr<Node> TYPE();

        /** POD_TYPE := 'num' | 'int' | 'bool' | 'text' | ident
         */
        unique_ptr<Identifier> POD_TYPE();

        /** ARRAY_TYPE := '[' TYPE ']'
         */
        unique_ptr<ArrayType> ARRAY_TYPE();

        /** TUPLE_TYPE := '(' LIST(TUPLE_FIELD_TYPE) ')'
            TUPLE_FIELD_TYPE := ident ':' TYPE

            There must be at least one field.
         */
        unique_ptr<TupleType> TUPLE_TYPE();

        /** MAP_TYPE := '{' POD_TYPE '->' TYPE '}'
         */
        unique_ptr<MapType> MAP_TYPE();

        /** FUN_TYPE := 'fun' SIGNATURE

            Function type is a function declaration without name and body.
         */
        unique_ptr<FunDecl> FUN_TYPE();

        /** EVENT_TYPE := 'event' ARGS
         */
        unique_ptr<EventType> EVENT_TYPE();

        // patterns



        /** PATTERN       := NOT_PATTERN { 'or' NOT_PATTERN }
            NOT_PATTERN   := { 'not' } PATTERN_ITEM
            PATTERN_ITEM  := text | 'true' | 'false'
                        |= NUM_PATTERN | TYPE_PATTERN
                        |= TUPLE_PATTERN | ARRAY_PATTERN | '(' PATTERN ')'
            TYPE_PATTERN  := ident TUPLE_PATTERN
            TUPLE_PATTERN := '(' LIST(TUPLE_ITEM) ')'
            TUPLE_ITEM    := ident 'is' ( PATTERN | '_' ) | '*'
            ARRAY_PATTERN := '[' LIST(PATTERN | '_' | '*') ']'
            NUM_PATTERN   := MUL_PATTERN { ( '+' | '-' ) MUL_PATTERN }
            MUL_PATTERN   := UNARY_PATTERN { ( '*' | '/' | 'div' | 'mod' ) UNARY_PATTERN }
            UNARY_PATTERN := { '-' } ( number | NAME | '(' NUM_PATTERN ')' )
            NAME          := ident { '.' ident }

            Patterns are effectively a simplified expresson language that can describe values with some extra features such as the _ and * matchers.

            The grammar is not LL(1), as both NAME and `(` can start multiple pattern items. This is solved without backtracking: tuples are recognized by looking at the two tokens after the `(`, while a NAME, or a group in parentheses is parsed first and then passed to NUM_PATTERN as its first operand (see PATTERN_ITEM and PAREN_PATTERN).

            Names are either constants, or enum values, which the parser cannot tell apart. Name of a type is only valid in the type pattern. That the names used in arithmetics are numbers is a semantic check.
         */
        unique_ptr<Node> PATTERN();
        unique_ptr<Node> NOT_PATTERN();
        unique_ptr<Node> PATTERN_ITEM();

        /** PATTERN | '_'

            `_` is a keyword, but it is returned as Identifier. As nothing else can be named `_`, such Identifier always means any value.
         */
        unique_ptr<Node> PATTERN_OR_ANY();

        /** Parses everything that starts with `(`, i.e. TUPLE_PATTERN, '(' PATTERN ')' and NUM_PATTERN whose first operand is in parentheses. 
         */
        unique_ptr<Node> PAREN_PATTERN();

        /** The opening parenthesis has already been popped by the caller. l is the location of the pattern, i.e. of the parenthesis, or of the type name in type patterns. 
         */
        unique_ptr<TuplePattern> TUPLE_PATTERN(Location l);

        unique_ptr<ArrayPattern> ARRAY_PATTERN();

        /** If first is given, it is the already parsed first operand. Returned as is if no operator follows. Same for MUL_PATTERN. 
         */
        unique_ptr<Node> NUM_PATTERN(unique_ptr<Node> first = nullptr);
        unique_ptr<Node> MUL_PATTERN(unique_ptr<Node> first = nullptr);
        unique_ptr<Node> UNARY_PATTERN();
        unique_ptr<Node> NAME();

        /** True if the parsed pattern can be an operand in NUM_PATTERN, i.e. it is a number, name, or arithmetics on these. 
         */
        static bool isNumPattern(Node const * node);

    private:

        /** Creates the parser and reads the initial newline, whose indent is the indent of the top level.
         */
        Parser(ReadStream & from):
            lexer_{from, root_, /* parseComments */ false}
        {
            Token t = lexer_.next();
            if (t == TokenKind::Newline) {
                indentStack_.push_back(t.indent());
            } else {
                ASSERT(t == TokenKind::Invalid);
                indentStack_.push_back(0);
                root_.error(t.loc, t.asText());
            }
        }

        /** Raises error for unexpected token. 
         
            If the actual token is invalid, instead of using the rejection string message, uses the text literal embedded in the invalid token (as this is a case when the error actually happened during the lexer).
            
            Returns nullptr so that it can be used in return statements of parsing functions.
         */
        std::nullptr_t unexpectedTokenError(Token const & t, String msg) {
            if (t == TokenKind::Invalid)
                root_.error(t.loc, t.asText());
            else
                root_.error(t.loc, std::move(msg));
            return nullptr;
        }

        /** Returns true if we are at the end of the input, i.e. if the top token is EndOfFile.
         */
        bool eof() {
            return top() == TokenKind::EndOfFile;
        }

        /** \name Layout

            The lexer emits a Newline token carrying the indent of the line it starts and knows nothing about blocks. The parser translates the newlines to the layout tokens the grammar uses:

            - a newline indented more than the current block is an Indent when a block is expected (atBlockStart_), otherwise the line continues the previous one and the newline is skipped
            - a newline indented less is a Dedent, repeated until the indent matches an enclosing block (and invalid if it matches none). End of input closes all open blocks the same way
            - a newline at the same indent is the end of statement, unless the next line starts with `else` or a closing bracket, which continue the statement, so the newline is skipped

            The raw tokens are kept in a three token window (the newline and the token after it, which decides whether the newline is skipped, and one more for the lookahead in PAREN_PATTERN). top() computes the next token from the window and the current state without changing either, so the grammar can peek at any time, even right before a block starts. All decisions are made in pop(), which also consumes the raw tokens.
         */
        //@{

        /** Returns the next token without consuming it.

            Never raises errors: invalid input (from the lexer, or wrong indentation) is returned as TokenKind::Invalid, which no rule accepts, so the rule that gets it raises the error via unexpectedTokenError().
         */
        Token top() {
            Token const & t = raw(0);
            if (t == TokenKind::EndOfFile)
                return indentStack_.size() > 1 ? dedent(t) : t;
            if (t != TokenKind::Newline)
                return t;
            int32_t current = indentStack_.back();
            if (t.indent() > current)
                return atBlockStart_ ? layout(t, TokenKind::Indent, t.indent()) : raw(1);
            if (t.indent() < current)
                return dedent(t);
            Token const & n = raw(1);
            if (n == TokenKind::kwElse || n == TokenKind::opParClose || n == TokenKind::opSquareClose || n == TokenKind::opCurlyClose)
                return n;
            return t;
        }

        /** Consumes and returns the next token (see top()).

            Indent opens a block and Dedent closes it. Dedent does not consume the newline, as there may be more dedents in it. A token returned instead of a skipped newline consumes the newline as well.
         */
        Token pop() {
            Token x = top();
            atBlockStart_ = false;
            switch (x.kind) {
                case TokenKind::Indent:
                    indentStack_.push_back(x.payload);
                    consume(1);
                    break;
                case TokenKind::Dedent:
                    indentStack_.pop_back();
                    break;
                case TokenKind::EndOfFile:
                    break;
                // either invalid token from the lexer, or wrong indentation (where only the newline is buffered). Parsing ends with an error, so there is no need to consume it
                case TokenKind::Invalid:
                    break;
                default:
                    consume((raw(0) == TokenKind::Newline && x != TokenKind::Newline) ? 2 : 1);
                    break;
            }
            return x;
        }

        /** Tells the layout that a block is expected, so that the next newline indented more is the Indent opening it. Must be called before the Indent is popped, peeking before that is fine.
         */
        void markBlockStart() { atBlockStart_ = true; }

        bool condPop(TokenKind kind) {
            if (top() == kind) {
                pop();
                return true;
            } else {
                return false;
            }
        }

        /** Returns the i-th raw token (0 to 2) from the lexer, reading it if not buffered yet.
         */
        Token const & raw(uint32_t i) {
            ASSERT(i < 3);
            while (buffered_ <= i)
                window_[buffered_++] = lexer_.next();
            return window_[i];
        }

        /** Removes the first n raw tokens from the window.
         */
        void consume(uint32_t n) {
            ASSERT(n <= buffered_);
            for (uint32_t i = n; i < buffered_; ++i)
                window_[i - n] = window_[i];
            buffered_ -= n;
        }

        /** Layout token of given kind and payload at the location of t.
         */
        static Token layout(Token const & t, TokenKind kind, int32_t payload) {
            return Token{kind, t.loc, payload};
        }

        /** Dedent to the enclosing block, or invalid token if the newline's indent is deeper than the enclosing block (i.e. matches no open block). End of input always dedents.
         */
        Token dedent(Token const & t) {
            if (indentStack_.size() == 1 || (t == TokenKind::Newline && t.indent() > indentStack_[indentStack_.size() - 2]))
                return Token::invalid(t.loc, root_.literal("Unexpected dedent"));
            return layout(t, TokenKind::Dedent, indentStack_[indentStack_.size() - 2]);
        }

        //@}

        Program root_;
        Function * f_ = nullptr;
        Lexer lexer_;

        /** Raw tokens from the lexer, see raw(). */
        Token window_[3];
        uint32_t buffered_ = 0;

        /** Indents of the open blocks, the first one is the top level. */
        std::vector<int32_t> indentStack_;
        /** Set when a block is expected, so that the next newline indented more opens it. Cleared by every pop(). */
        bool atBlockStart_ = false;

    }; 

}