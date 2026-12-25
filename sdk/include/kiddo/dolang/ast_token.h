#pragma once

#include <kiddo/kiddo.h>
#include <kiddo/string.h>

#include <kiddo/dolang/ast_symbol.h>
#include <kiddo/dolang/ast_location.h>

namespace kiddo::dolang2::ast {

    enum class TokenKind {
        EndOfFile,
        Newline,
        Indent,
        Dedent,
        /** Invalid input, carries the message explaining why as interned text literal. The lexer never raises errors itself, it returns the invalid token and it is up to the parser to raise the error when it rejects the token (no grammar rule accepts it). */
        Invalid,

        Identifier, 
        Number,
        Text,
        Comment,

        opAdd,
        opSub,
        opMul,
        opDiv,
        opAssign,
        opAddAssign,
        opSubAssign,
        opMulAssign,
        opDivAssign,
        opColon,
        opComma,
        opDot,
        opArrow,
        opParOpen,
        opParClose,
        opSquareOpen,
        opSquareClose,
        opCurlyOpen,
        opCurlyClose,
        opEquals,
        opNotEquals,
        opLess,
        opLessEquals,
        opGreater,
        opGreaterEquals,
        opNot, // reserved, not used in language

        kwAnd, 
        kwAs,
        kwBool, 
        kwBreak, 
        kwClone, 
        kwConst, 
        kwConstructor, 
        kwContinue, 
        kwDiv, 
        kwDo, 
        kwElse, 
        kwEnum, 
        kwEvent, 
        kwExtends, 
        kwFalse, 
        kwFor, 
        kwFun, 
        kwGlobal, 
        kwIf, 
        kwIn, 
        kwInt, 
        kwIs, 
        kwLet, 
        kwMatch, 
        kwMod, 
        kwNone, 
        kwNot, 
        kwNum, 
        kwOptional, 
        kwOr, 
        kwOrElse,
        kwReturn, 
        kwSelf, 
        kwStep, 
        kwTest, 
        kwText, 
        kwThen, 
        kwTrue, 
        kwType, 
        kwUnderscore, // any value in patterns
        kwUse, 
        kwWhen, 
        kwWhile, 
        kwWrite, 
        kwXor, // reserved
    }; // kiddo::dolang::TokenKind

    /** Prints the token kind, operators and keywords as they appear in the source code. 
     */
    void write(Writer & w, TokenKind kind);

    class Token {
    public:
        TokenKind kind; 
        int32_t payload = 0;
        int32_t payload2 = 0;
        Location loc;

        Token(): kind{TokenKind::EndOfFile} { }
        Token(Token const & other) = default;

        /** Invalid token carrying the message explaining why. The message must be interned by the context (see Lexer::invalid() and Parser::invalid()). */
        static Token invalid(Location loc, TextLiteral msg) {
            return Token{TokenKind::Invalid, loc, msg};
        }

        Token(TokenKind kind, Location loc, int32_t payload = 0, int32_t payload2 = 0): 
            kind{kind}, payload{payload}, payload2{payload2}, loc{loc} { }

        Token(TokenKind kind, Location loc, Symbol symbol): 
            kind{kind}, payload{static_cast<int32_t>(symbol.id_)}, loc{loc} { }

        Token(TokenKind kind, Location loc, TextLiteral text): 
            kind{kind}, payload{static_cast<int32_t>(text.id_)}, loc{loc} { }

        /** Number literals carry their float value (bit-cast into the payload). 
         
            This is a named function and not a constructor, because a float constructor would make Token{kind, loc, someInt} ambiguous on platforms where int32_t is not int.
         */
        static Token number(Location loc, float value) {
            Token result{TokenKind::Number, loc};
            std::memcpy(& result.payload, & value, sizeof(float));
            return result;
        }

        static Token invalid(Location loc, String msg) {
            return Token::invalid(loc, TextLiteral{static_cast<uint32_t>(reinterpret_cast<uintptr_t>(msg.c_str()))});
        }

        bool operator == (TokenKind k) const { return kind == k; }
        bool operator != (TokenKind k) const { return kind != k; }

        bool isKeyword() const { return isKeyword(kind); }
        bool isBinaryOperator() const { return isBinaryOperator(kind); }
        bool isUnaryOperator() const { return isUnaryOperator(kind); }
        bool isAssignmentOperator() const { return isAssignmentOperator(kind); }

        static bool isKeyword(TokenKind k) { 
            return k >= TokenKind::kwAnd && k <= TokenKind::kwXor; 
        }

        static bool isBinaryOperator(TokenKind k) {
            switch (k) {
                case TokenKind::opAdd:
                case TokenKind::opSub:
                case TokenKind::opMul:
                case TokenKind::opDiv:
                case TokenKind::opAssign:
                case TokenKind::opAddAssign:
                case TokenKind::opSubAssign:
                case TokenKind::opMulAssign:
                case TokenKind::opDivAssign:
                case TokenKind::kwDiv:
                case TokenKind::kwMod:
                case TokenKind::opEquals:
                case TokenKind::opNotEquals:
                case TokenKind::opLess:
                case TokenKind::opLessEquals:
                case TokenKind::opGreater:
                case TokenKind::opGreaterEquals:
                case TokenKind::opSquareOpen:
                case TokenKind::kwAnd:
                case TokenKind::kwOr:
                case TokenKind::kwIs:
                case TokenKind::kwAs:
                    return true;
                default:
                    return false;
            }
        }

        static bool isUnaryOperator(TokenKind k) {
            switch (k) {
                case TokenKind::opNot:
                case TokenKind::opSub:
                case TokenKind::kwNot:
                case TokenKind::kwClone:
                    return true;
                default:
                    return false;
            }
        }

        static bool isAssignmentOperator(TokenKind k) {
            switch (k) {
                case TokenKind::opAssign:
                case TokenKind::opAddAssign:
                case TokenKind::opSubAssign:
                case TokenKind::opMulAssign:
                case TokenKind::opDivAssign:
                    return true;
                default:
                    return false;
            }
        }

        /** Identifiers and keywords carry the symbol of their name. */
        Symbol asSymbol() const {
            ASSERT(kind == TokenKind::Identifier || isKeyword());
            return Symbol{static_cast<uint32_t>(payload)};
        }

        /** Text literals and comments carry their text (comments including the leading #), invalid tokens their message. */
        char const * asText() const {
            ASSERT(kind == TokenKind::Text || kind == TokenKind::Comment || kind == TokenKind::Invalid);
            return asTextLiteral().c_str();
        }

        /** Text literals, comments and invalid tokens carry their text as interned literal. */
        TextLiteral asTextLiteral() const {
            ASSERT(kind == TokenKind::Text || kind == TokenKind::Comment || kind == TokenKind::Invalid);
            return TextLiteral{static_cast<uint32_t>(payload)};
        }

        float asNum() const {
            ASSERT(kind == TokenKind::Number);
            float result;
            std::memcpy(& result, & payload, sizeof(float));
            return result;
        }

        /** Indentation (number of leading spaces) of the line that starts with this newline token. */
        int32_t indent() const {
            ASSERT(kind == TokenKind::Newline);
            return payload;
        }

    }; 

}