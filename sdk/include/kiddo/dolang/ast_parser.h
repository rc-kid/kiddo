#pragma once

#include <kiddo/dolang/ast_token.h>
#include <kiddo/dolang/ast_lexer.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang2::ast {

    class Parser {
    public:

        /* TODO 
        static ast2::Program parse(String const & source, Context & ctx) {
        }
        */

        static ast::Program parse(ReadStream & from) {
            Parser p{from};

            return std::move(p.root_);
        }

        /** PROGRAM := [ TOP_DECL { newline TOP_DECL } ] 
         */
        void PROGRAM();

        /** LIST(X) := [ X { ',' X } [ ',' ] ]
                     |= indent LINE(X) { [ ',' ] newline LINE(X) } [ ',' ] dedent

            Parses list of X into the given list node (likely a descendant). Returns the list node itself, or nullptr if the parsing failed. The result is not necessary as we also take list aas argument, but using it allows to use the TRY macro used inside the parser.
         */
        template<typename T>
        List<T> * LIST(List<T> * list, std::function<unique_ptr<T>()> parseChild) {
            UNIMPLEMENTED;
        }

        /** BLOCK := indent STATEMENT { newline STATEMENT } dedent

            Sets the block start flag itself, so that the next line indented more is the indent of the block. This must happen before the first top() call as that is where the newline is translated.

            Blocks are not allowed inside single line lists (layoutAllowed_ is false there).
         */
        unique_ptr<Block> BLOCK();

        // top level statements

        /** TOP_DECL := USE_DECL | GLOBAL_DECL | CONST_DECL | FUN_DECL | TYPE_DECL | ENUM_DECL | EXPR_STMT

            Anything that does not start with a declaration keyword is parsed as expression statement. Only event and function variable assignments are valid at the top level, but that is a semantic check.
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


        /** FUN_DECL := 'fun' ident [ '.' ident ] SIGNATURE(FUN_ARG) BLOCK
            FUN_ARG := ident [ ':' TYPE ] [ '=' EXPR ]
         */
        unique_ptr<Node> FUN_DECL();

        /** TYPE_DECL := 'type' ident [ 'extends' ident ] '=' '(' LIST(FIELD_DECL) ')'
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

        /** IF_STMT := 'if' EXPR 'then' BLOCK [ 'else' BLOCK ]

            `else if` chains are the single statement form of BLOCK. A line starting with `else` produces no newline, so the else follows the dedent of the block directly.
         */
        unique_ptr<If> IF_STMT();

        /** MATCH_STMT := 'match' EXPR 'when' indent MATCH_STMT_CASES dedent
            MATCH_STMT_CASES := CASE_STMT { newline CASE_STMT } [ 'else' BLOCK ]
                             |= 'else' BLOCK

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


        unique_ptr<Node> EXPR();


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

        /** TUPLE_TYPE := '(' LIST(FIELD_TYPE) ')'
         */
        unique_ptr<TupleType> TUPLE_TYPE();

        /** MAP_TYPE := '{' POD_TYPE '->' TYPE '}'
         */
        unique_ptr<MapType> MAP_TYPE();



    private:

        Parser(ReadStream & from):
            lexer_{from, root_}
        {
            Token t = lexer_.next();
            if (t.kind != TokenKind::Newline) {
                ASSERT(t.kind == TokenKind::Invalid);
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

        /** Returns the next token without consuming it.

            Never raises errors: invalid input (from the lexer, or wrong indentation) is returned as TokenKind::Invalid, which no rule accepts, so the rule that gets it raises the error via unexpected().

            The function is rather complicated because it needs to translate newlines into indents and dedents, which is done by comparing the indentation of the newline with the current indentation level (top of the indent stack).

            If the indentation is lower than current level, we are at the end of a block and we should start emitting dedents for as many levels as needed to reach the indentation of the newline. 
            
            If the indentation is equal to the current level, we are at the end of a statement and we return the newline as is. 

            If the indentation is greater than the current level, then the situation is more complicated as we can be be both at the beginning of a block, or in the middle of a statement that continues on the next line. This is determined by the atBlockStart_ flag, so when set we will emit indent instead of the newline. Otherwise we put the newline into pending slot and return the *next* token. The newline stays in pending because it might be the case that we will learn of the fact that we are at the beginning of a block only after this call. 
         */
        Token top() {
            if (next_.kind == TokenKind::EndOfFile)
                next_ = lexer_.next();
            while (next_.kind == TokenKind::Newline) {
                // if the indentation of the newline is the same as the current indentation, we emit it as it is the end of statement, unless the next line starts with else, which continues the if (or match) statement, or a closing bracket, which closes the list
                if (next_.payload == indentStack_.back()) {
                    if (pending_ == TokenKind::EndOfFile)
                        pending_ = lexer_.next();
                    if (pending_ == TokenKind::kwElse || pending_ == TokenKind::opParClose || pending_ == TokenKind::opSquareClose || pending_ == TokenKind::opCurlyClose) {
                        next_ = pending_;
                        pending_.kind = TokenKind::EndOfFile;
                    }
                    return next_;
                // if the indentation is greater than the current indentation, we are either converting the newline to indent if we are at the beginning of a block expecting statement, or we are swallowing the newline as it is a continuation of the previous statement
                } else if (next_.payload > indentStack_.back()) {
                    if (atBlockStart_) {
                        next_.kind = TokenKind::Indent;
                        return next_;
                    } else {
                        // swallow the newline
                        pending_ = next_;
                        next_ = lexer_.next();
                        continue;
                    } 
                // if the the indentation is less than the current indentation, we are converting it to dedents. The issue is that multiple dedents can be generated for a single newline, so we need to manufacture the enough number of dedents
                } else if (next_.payload < indentStack_.back()) {
                    // first check we can actually dedent
                    if (indentStack_.size() == 1) {
                        // we are at the top level, so this is an error
                        next_ = Token::invalid(next_.loc, "Unexpected dedent");
                        return next_;
                    }
                    Token result{next_};
                    result.kind = TokenKind::Dedent;
                    result.payload =  indentStack_[indentStack_.size() - 2];
                    // if the level to which we are dedenting will be smaller than the newline indentation, its an error
                    if (next_.payload > result.payload) {
                        next_ = Token::invalid(next_.loc, "Unexpected dedent");
                        return next_;
                    }
                    return result;
                }
            }
            // if next token is end of file *and* there are still indents on the stack, we need to manufacture dedents until we reach the top level
            if (next_.kind == TokenKind::EndOfFile && indentStack_.size() > 1) {
                Token result{next_};
                result.kind = TokenKind::Dedent;
                result.payload =  indentStack_[indentStack_.size() - 2];
                return result;
            }
            // non-newline token, just return it
            return next_;
        }

        Token pop() {
            Token x = top();
            atBlockStart_ = false;
            switch (x.kind) {
                case TokenKind::Indent:
                    indentStack_.push_back(x.payload);
                    break;
                case TokenKind::Dedent:
                    indentStack_.pop_back();
                    // return immediately so that we dn't consume the next token as there might be another dedent coming from it
                    return x;
                    break;
                default:
                    break;
            }
            // if we have popped newline (or indent) and have the token after it in pending, it becomes the next token, otherwise next top will reload fresh
            if ((x == TokenKind::Indent || x == TokenKind::Newline) && pending_ != TokenKind::EndOfFile)
                next_ = pending_;
            else
                next_.kind = TokenKind::EndOfFile;
            pending_.kind = TokenKind::EndOfFile;
            return x;
        }

        bool condPop(TokenKind kind) {
            if (top() == kind) {
                pop();
                return true;
            } else {
                return false;
            }
        }

        /** Tells the parser we are at the beginning of a block. 
         
            If there is newline pending, we will swap it with the next token so that the next top call will convert the pending newline into indent. 
         */
        void markBlockStart() {
            atBlockStart_ = true;
            if (pending_ == TokenKind::Newline) {
                // swap the pending and next tokens so that next top will process the newline into indent
                std::swap(pending_, next_);
            }
        }

        ast::Program root_;
        Lexer lexer_;

        Token next_; 
        Token pending_;

        std::vector<int32_t> indentStack_;
        bool atBlockStart_ = false;



    }; 

}