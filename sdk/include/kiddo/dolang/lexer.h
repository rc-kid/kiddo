#pragma once 

#include <kiddo/kiddo.h>
#include <kiddo/stream.h>

#include <cmath>
#include <cstring>

#include <kiddo/dolang/metadata.h>

namespace kiddo::dolang {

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
        kwUse, 
        kwWhen, 
        kwWhile, 
        kwWrite, 
        kwXor, // reserved
    }; // kiddo::dolang::TokenKind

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

    class Lexer {
    public:
        /** Creates lexer reading from given stream. Symbols and text literals of the tokens are interned in the given context, which must outlive the tokens. */
        Lexer(ReadStream & from, meta::Context & ctx): from_{from}, ctx_{ctx} {}

        Token next() {
            // if we are at the beginning of the input, always parse newline telling the initial indent
            if (loc_.line == 0) {
                loc_.line = 1;
                return parseNewline(true);
            }
            Location l = loc_;
            if (eof())
                return Token{TokenKind::EndOfFile, l};
            while (! eof()) {
                char c = pop();
                ASSERT(c != '\0');
                switch (c) {
                    // operators
                    case '+':
                        return condPop('=') ? Token{TokenKind::opAddAssign, l} : Token{TokenKind::opAdd, l};
                    case '-':
                        if (condPop('>'))
                            return Token{TokenKind::opArrow, l};
                        else if (condPop('='))
                            return Token{TokenKind::opSubAssign, l};
                        else
                            return Token{TokenKind::opSub, l};
                    case '*':
                        return condPop('=') ? Token{TokenKind::opMulAssign, l} : Token{TokenKind::opMul, l};
                    case '/':
                        return condPop('=') ? Token{TokenKind::opDivAssign, l} : Token{TokenKind::opDiv, l};
                    case '=':
                        return condPop('=') ? Token{TokenKind::opEquals, l} : Token{TokenKind::opAssign, l};
                    case ':':
                        return Token{TokenKind::opColon, l};
                    case ',':
                        return Token{TokenKind::opComma, l};
                    case '.':
                        return Token{TokenKind::opDot, l};
                    case '(':
                        return Token{TokenKind::opParOpen, l};
                    case ')':
                        return Token{TokenKind::opParClose, l};
                    case '[':
                        return Token{TokenKind::opSquareOpen, l};
                    case ']':
                        return Token{TokenKind::opSquareClose, l};
                    case '{':
                        return Token{TokenKind::opCurlyOpen, l};
                    case '}':
                        return Token{TokenKind::opCurlyClose, l};
                    case '!':
                        return condPop('=') ? Token{TokenKind::opNotEquals, l} : Token{TokenKind::opNot, l};
                    case '<':
                        return condPop('=') ? Token{TokenKind::opLessEquals, l} : Token{TokenKind::opLess, l};
                    case '>':
                        return condPop('=') ? Token{TokenKind::opGreaterEquals, l} : Token{TokenKind::opGreater, l};
                    // text literal  
                    case '"':
                        return parseText(l);
                    // comment
                    case '#':
                        return parseComment(l);
                    // newline 
                    case '\n':
                        return parseNewline();
                    // whitespace, which we simply ignore (indentation whitespace is handled in parseNewline)
                    case ' ':
                    case '\t':
                        l = loc_;
                        break;
                    // otherwise it can be either numeric literal, identifier, or keyword
                    default:
                        if (isDigit(c))
                           return parseNumber(c, l); 
                        else if (isIdentifierStart(c))
                            return parseIdentifier(c, l);
                        else
                            return invalid(l, STR("Invalid token start  - char " << c));
                }
            }
            return Token{TokenKind::EndOfFile, l};
        }

        static bool isIdentifierStart(char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        }

        static bool isIdentifierPart(char c) {
            return isIdentifierStart(c) || isDigit(c);
        }

        static bool isDigit(char c) {
            return (c >= '0' && c <= '9');
        }

        static bool isWhitespace(char c) {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n';
        }

    private:

        /** End of input is only reached when there is no lookahead character stored either. */
        bool eof() { return last_ == '\0' && from_.eof(); }

        char readNext() {
            auto c = from_.readByte();
            if (!c)
                return '\0';
            return c.value();
        }

        char pop() {
            char result = last_;
            last_ = '\0';
            if (result == '\0')
                result = readNext();
            if (result == '\r') {
                last_ = readNext();
                if (last_ == '\n')
                    last_ = '\0';
                result = '\n';
            }
            if (result == '\n') {
                loc_.line++;
                loc_.col = 1;
            } else {
                loc_.col++;
            }
            return result;
        }

        /** Returns the next character withouut consuming it
         */
        char top() {
            if (last_ == '\0')
                last_ = readNext();
            // convert all newlines to single \n character
            return last_ == '\r' ? '\n' : last_;
        }

        bool condPop(char expected) {
            if (top() == expected) {
                pop();
                return true;
            }
            return false;
        }

        /** Parses the newline character. 
         
            The trick is that newline followed by an indentation (spaces) has different meaning based on the context of the lexer. 
         */
        Token parseNewline(bool force = false) {
            while (! eof()) {
                // we should be at the beginning of a line, so column should be 1
                ASSERT(loc_.col == 1);
                // determine the indent, i.e. the number of continuous spaces before anything else
                int32_t indent = 0;
                while (condPop(' '))
                    indent++;
                // a line with only spaces at the end of input is not a new line
                if (eof())
                    break;
                // if the next character is newline, we ignore the empty line and parse the next one
                if (condPop('\n'))
                    continue;
                // if next character is whitespace, its an error as only spaces can be used to indent
                if (isWhitespace(top()))
                    return invalid(loc_, STR("Invalid whitespace character " << top() << " at the beginning of a line"));
                // if next character is # (comment start), we just parse the comment, or ignore the line
                if ((top() == '#')  && ! force) {
                    if (parseComments_) {
                        Location l = loc_;
                        pop();
                        return parseComment(l);
                    }
                    // skip the comment line here instead of in parseComment() to avoid recursion over consecutive comment lines
                    while (! eof() && top() != '\n')
                        pop();
                    condPop('\n');
                    continue;
                }
                // otherwise simply emit the newline token with indent as payload - the parser will then translate those tokens into the indent/dedent pairs, etc.
                return Token{TokenKind::Newline, loc_, indent};
            }
            if (force)
                return Token{TokenKind::Newline, loc_, loc_.col - 1};
            else
                return Token{TokenKind::EndOfFile, loc_};
        }

        Token parseComment(Location loc) {
            if (parseComments_) {
                StringBuilder str;
                str.appendChar('#');
                while (! eof() && top() != '\n')
                    str.appendChar(pop());
                return Token{TokenKind::Comment, loc, ctx_.literal(str.str())};
            } else {
                while (! eof() && top() != '\n') {
                    pop();
                }
                return next();
            }
        }

        /** Parses the text literal, whose opening quote at loc has already been popped.

            Errors point to where the problem is: escape errors to the backslash starting the escape, newline to the end of the line it terminates (i.e. the location of the newline character itself, not the start of the next line, which is where loc_ is after popping it) and unterminated text to the opening quote.
         */
        Token parseText(Location loc) {
            StringBuilder str;
            while (! eof()) {
                // location of the character about to be popped
                Location cl = loc_;
                char c = pop();
                switch (c) {
                    case '\\':
                        if (eof())
                            return invalid(cl, "unterminated escape sequence");
                        c = pop();
                        switch (c) {
                            case 'n':
                                str.appendChar('\n');
                                break;
                            case 'r':
                                str.appendChar('\r');
                                break;
                            case 't':
                                str.appendChar('\t');
                                break;
                            case '"':
                                str.appendChar('"');
                                break;
                            case '\\':
                                str.appendChar('\\');
                                break;
                            default:
                                return invalid(cl, STR("Invalid escape sequence \\" << c));
                        }
                        break;
                    case '\n':
                        return invalid(cl, "Unexpected newline in text literal");
                    case '"':
                        return Token{TokenKind::Text, loc, ctx_.literal(str.str())};
                    default:
                        str.appendChar(c);
                }
            }
            return invalid(loc, "Unterminated text literal");
        }

        /** Parses a decimal number literal (digits, optionally followed by `.` and more digits, `_` can separate digits) into a float.

            The digits are accumulated in a 64bit mantissa with a decimal exponent, which is then converted to the closest float by Writer::floatFromDecimal(), the same conversion the writer uses, so that printed floats read back as the same values. Digits beyond the 18 that fit into the mantissa are way past the float precision, so they only count towards the exponent (integer part) or are ignored (fractional part).
         */
        Token parseNumber(char first, Location loc) {
            constexpr uint32_t MAX_DIGITS = 18;
            uint64_t mantissa = 0;
            int32_t exp10 = 0;
            uint32_t digits = 0;
            auto addDigit = [&](char c, bool fraction) {
                if (digits < MAX_DIGITS) {
                    mantissa = mantissa * 10 + static_cast<uint64_t>(c - '0');
                    // leading zeros are not significant
                    if (mantissa != 0)
                        ++digits;
                    if (fraction)
                        --exp10;
                } else if (! fraction) {
                    ++exp10;
                }
            };
            addDigit(first, false);
            while (! eof() && (isDigit(top()) || top() == '_')) {
                if (condPop('_'))
                    continue;
                addDigit(pop(), false);
            }
            if (condPop('.')) {
                // points to where the digit should be, i.e. right after the dot
                if (! isDigit(top()))
                    return invalid(loc_, "Expected digit after decimal point");
                while (! eof() && (isDigit(top()) || top() == '_')) {
                    if (condPop('_'))
                        continue;
                    addDigit(pop(), true);
                }
            }
            float value = Writer::floatFromDecimal(mantissa, exp10);
            if (std::isinf(value))
                return invalid(loc, "Number literal is too large");
            return Token::number(loc, value);
        }

        Token parseIdentifier(char first, Location loc) {
            StringBuilder str;
            str.appendChar(first);
            while (isIdentifierPart(top()))
                str.appendChar(pop());
            // check if the identifier is a keyword
            auto i = keywords_.find(str.str());
            if (i != keywords_.end())
                return Token{i->second, loc, ctx_.symbol(str.str())};
            // it's identifier
            return Token{TokenKind::Identifier, loc, ctx_.symbol(str.str())};
        }

        /** Invalid token with given message, interned in the context. */
        Token invalid(Location loc, String msg) {
            return Token::invalid(loc, ctx_.literal(std::move(msg)));
        }

        ReadStream & from_;
        meta::Context & ctx_;
        Location loc_{0, 1};
        char last_ = '\0';
        bool parseComments_ = true;

        std::unordered_map<String, TokenKind> keywords_ = {
            {"and", TokenKind::kwAnd},
            {"as", TokenKind::kwAs},
            {"bool", TokenKind::kwBool},
            {"break", TokenKind::kwBreak},
            {"clone", TokenKind::kwClone},
            {"const", TokenKind::kwConst},
            {"constructor", TokenKind::kwConstructor},
            {"continue", TokenKind::kwContinue},
            {"div", TokenKind::kwDiv},
            {"do", TokenKind::kwDo},
            {"else", TokenKind::kwElse},
            {"enum", TokenKind::kwEnum},
            {"event", TokenKind::kwEvent},
            {"extends", TokenKind::kwExtends},
            {"false", TokenKind::kwFalse},
            {"for", TokenKind::kwFor},
            {"fun", TokenKind::kwFun},
            {"global", TokenKind::kwGlobal},
            {"if", TokenKind::kwIf},
            {"in", TokenKind::kwIn},
            {"int", TokenKind::kwInt},
            {"is", TokenKind::kwIs},
            {"let", TokenKind::kwLet},
            {"match", TokenKind::kwMatch},
            {"mod", TokenKind::kwMod},
            {"none", TokenKind::kwNone},
            {"not", TokenKind::kwNot},
            {"num", TokenKind::kwNum},
            {"optional", TokenKind::kwOptional},
            {"or", TokenKind::kwOr},
            {"orelse", TokenKind::kwOrElse},
            {"return", TokenKind::kwReturn},
            {"self", TokenKind::kwSelf},
            {"step", TokenKind::kwStep},
            {"test", TokenKind::kwTest},
            {"text", TokenKind::kwText},
            {"then", TokenKind::kwThen},
            {"true", TokenKind::kwTrue},
            {"type", TokenKind::kwType},
            {"use", TokenKind::kwUse},
            {"when", TokenKind::kwWhen},
            {"while", TokenKind::kwWhile},
            {"write", TokenKind::kwWrite},
            {"xor", TokenKind::kwXor}
        };

    }; // kiddo::dolang::Lexer

    inline void write(Writer & w, TokenKind kind) {
        switch (kind) {
            case TokenKind::EndOfFile: w << "EOF"; break;
            case TokenKind::Newline: w << "Newline"; break;
            case TokenKind::Indent: w << "Indent"; break;
            case TokenKind::Dedent: w << "Dedent"; break;
            case TokenKind::Invalid: w << "Invalid"; break;
            case TokenKind::Identifier: w << "Identifier"; break;
            case TokenKind::Number: w << "Number"; break;
            case TokenKind::Text: w << "Text"; break;
            case TokenKind::Comment: w << "Comment"; break;
            case TokenKind::opAdd: w << '+'; break;
            case TokenKind::opSub: w << '-'; break;
            case TokenKind::opMul: w << '*'; break;
            case TokenKind::opDiv: w << '/'; break;
            case TokenKind::opAssign: w << '='; break;
            case TokenKind::opAddAssign: w << "+="; break;
            case TokenKind::opSubAssign: w << "-="; break;
            case TokenKind::opMulAssign: w << "*="; break;
            case TokenKind::opDivAssign: w << "/="; break;
            case TokenKind::opColon: w << ':'; break;
            case TokenKind::opComma: w << ','; break;
            case TokenKind::opDot: w << '.'; break;
            case TokenKind::opArrow: w << "->"; break;
            case TokenKind::opParOpen: w << '('; break;
            case TokenKind::opParClose: w << ')'; break;
            case TokenKind::opSquareOpen: w << '['; break;
            case TokenKind::opSquareClose: w << ']'; break;
            case TokenKind::opCurlyOpen: w << '{'; break;
            case TokenKind::opCurlyClose: w << '}'; break;
            case TokenKind::opEquals: w << "=="; break;
            case TokenKind::opNotEquals: w << "!="; break;
            case TokenKind::opLess: w << '<'; break;
            case TokenKind::opLessEquals: w << "<="; break;
            case TokenKind::opGreater: w << '>'; break;
            case TokenKind::opGreaterEquals: w << ">="; break;
            case TokenKind::opNot: w << '!'; break;
            case TokenKind::kwAnd: w << "and"; break;
            case TokenKind::kwAs: w << "as"; break;
            case TokenKind::kwBool: w << "bool"; break;
            case TokenKind::kwBreak: w << "break"; break;
            case TokenKind::kwClone: w << "clone"; break;
            case TokenKind::kwConst: w << "const"; break;
            case TokenKind::kwConstructor: w << "constructor"; break;
            case TokenKind::kwContinue: w << "continue"; break;
            case TokenKind::kwDiv: w << "div"; break;
            case TokenKind::kwDo: w << "do"; break;
            case TokenKind::kwElse: w << "else"; break;
            case TokenKind::kwEnum: w << "enum"; break;
            case TokenKind::kwEvent: w << "event"; break;
            case TokenKind::kwExtends: w << "extends"; break;
            case TokenKind::kwFalse: w << "false"; break;
            case TokenKind::kwFor: w << "for"; break;
            case TokenKind::kwFun: w << "fun"; break;
            case TokenKind::kwGlobal: w << "global"; break;
            case TokenKind::kwIf: w << "if"; break;
            case TokenKind::kwIn: w << "in"; break;
            case TokenKind::kwInt: w << "int"; break;
            case TokenKind::kwIs: w << "is"; break;
            case TokenKind::kwLet: w << "let"; break;
            case TokenKind::kwMatch: w << "match"; break;
            case TokenKind::kwMod: w << "mod"; break;
            case TokenKind::kwNone: w << "none"; break;
            case TokenKind::kwNot: w << "not"; break;
            case TokenKind::kwNum: w << "num"; break;
            case TokenKind::kwOptional: w << "optional"; break;
            case TokenKind::kwOr: w << "or"; break;
            case TokenKind::kwOrElse: w << "orelse"; break;
            case TokenKind::kwReturn: w << "return"; break;
            case TokenKind::kwSelf: w << "self"; break;
            case TokenKind::kwStep: w << "step"; break;
            case TokenKind::kwTest: w << "test"; break;
            case TokenKind::kwText: w << "text"; break;
            case TokenKind::kwThen: w << "then"; break;
            case TokenKind::kwTrue: w << "true"; break;
            case TokenKind::kwType: w << "type"; break;
            case TokenKind::kwUse: w << "use"; break;
            case TokenKind::kwWhen: w << "when"; break;
            case TokenKind::kwWhile: w << "while"; break;
            case TokenKind::kwWrite: w << "write"; break;
            case TokenKind::kwXor: w << "xor"; break;
        }
    }

    inline void write(Writer & w, Token const & t) {
        w << "Token(" << t.kind << ", " << t.payload << ", " << t.payload2 << ", (" << t.loc.line << ":" << t.loc.col << "))";
    }

} // namespace kiddo::dolang