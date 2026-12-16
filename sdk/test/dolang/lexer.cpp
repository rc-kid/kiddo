#include <cstring>
#include <vector>

#include <platform/tests.h>
#include <kiddo/dolang/lexer.h>
#include <kiddo/dolang/metadata.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    /** Context for a single test. Creates the meta context used by the helpers below for the duration of the test, so that all symbols, literals and types are released at the end of the test and the heap is left as it was found (tests of other modules check exact heap usage).
     */
    class TestContext {
    public:
        TestContext() { ASSERT(current_ == nullptr); current_ = & ctx; }
        /** Clears any error the test left behind, so that it does not leak into the following tests. */
        ~TestContext() { ctx.clearError(); current_ = nullptr; }

        static meta::Context & current() { ASSERT(current_ != nullptr); return *current_; }

        meta::Context ctx;

    private:
        static inline meta::Context * current_ = nullptr;
    };

    /** Lexes the given source until the end of file and returns all tokens (without the final EndOfFile), including the initial newline.
     */
    std::vector<Token> lexAll(char const * source) {
        MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
        Lexer lexer{stream, TestContext::current()};
        std::vector<Token> result;
        // the limit guards against a lexer stuck in an infinite loop
        while (result.size() < 1000) {
            Token t = lexer.next();
            if (t == TokenKind::EndOfFile)
                break;
            result.push_back(t);
        }
        return result;
    }

    /** Lexes the given source and returns all tokens after the initial newline, which the lexer always emits first (it gives the indentation of the first line).

        If the initial newline is missing, returns a single EndOfFile token instead (which the lexer never returns as part of the tokens), so that any test using the helper fails.
     */
    std::vector<Token> lex(char const * source) {
        std::vector<Token> result = lexAll(source);
        if (result.empty() || result[0] != TokenKind::Newline)
            return { Token{TokenKind::EndOfFile, Location{0, 0}} };
        result.erase(result.begin());
        return result;
    }

    /** Returns the initial newline token of the source (or EndOfFile if there are no tokens at all).
     */
    Token initial(char const * source) {
        auto tokens = lexAll(source);
        return tokens.empty() ? Token{TokenKind::EndOfFile, Location{0, 0}} : tokens[0];
    }

    /** Returns the kinds of all tokens in the source, for checking token sequences.
     */
    std::vector<TokenKind> kinds(char const * source) {
        std::vector<TokenKind> result;
        for (Token const & t : lex(source))
            result.push_back(t.kind);
        return result;
    }

    /** Read stream over a null terminated text that does not take ownership of it, for lexing texts that are not literals. 
     */
    class BufferStream : public ReadStream {
    public:
        BufferStream(char const * text): text_{text} {}

        uint32_t read(uint8_t * buffer, uint32_t bufferSize) override {
            uint32_t n = 0;
            while (n < bufferSize && *text_ != 0)
                buffer[n++] = static_cast<uint8_t>(*text_++);
            return n;
        }

        bool eof() const override { return *text_ == 0; }

    private:
        char const * text_;
    };

    /** Returns the first invalid token in the source, or EndOfFile if there is none.
     */
    Token firstInvalid(char const * source) {
        for (Token const & t : lexAll(source))
            if (t == TokenKind::Invalid)
                return t;
        return Token{TokenKind::EndOfFile, Location{0, 0}};
    }

    /** True if the source contains an invalid token. The lexer itself never raises errors (the parser does when it rejects the invalid token).
     */
    bool fails(char const * source) {
        bool result = firstInvalid(source) == TokenKind::Invalid;
        // the lexer must never raise errors
        if (getError() != nullptr) {
            std::cout << std::endl << "    lexer raised error " << getError() << std::endl;
            clearError();
            return false;
        }
        return result;
    }

    /** True if the first invalid token in the source is at given location.
     */
    bool failsAt(char const * source, Location loc) {
        Token t = firstInvalid(source);
        if (t != TokenKind::Invalid) {
            std::cout << std::endl << "    expected invalid token, none found" << std::endl;
            return false;
        }
        if (t.loc != loc) {
            std::cout << std::endl << "    expected invalid token at " << loc.line << ":" << loc.col << ", got " << t.loc.line << ":" << t.loc.col << " " << t.asText() << std::endl;
            return false;
        }
        return true;
    }

    /** Returns the first token of the source.
     */
    Token first(char const * source) {
        auto tokens = lex(source);
        return tokens.empty() ? Token{TokenKind::EndOfFile, Location{0, 0}} : tokens[0];
    }

    /** True if the source consists of exactly one token of given kind.
     */
    bool single(char const * source, TokenKind kind) {
        auto tokens = lex(source);
        return tokens.size() == 1 && tokens[0] == kind;
    }

    bool isIdentifier(Token const & t, char const * name) {
        return t == TokenKind::Identifier && t.asSymbol() == TestContext::current().symbol(name);
    }

    bool isNumber(Token const & t, float value) {
        return t == TokenKind::Number && t.asNum() == value;
    }

    bool isText(Token const & t, char const * text) {
        return t == TokenKind::Text && std::strcmp(t.asText(), text) == 0;
    }

    bool isComment(Token const & t, char const * text) {
        return t == TokenKind::Comment && std::strcmp(t.asText(), text) == 0;
    }

    bool isNewline(Token const & t, int32_t indent) {
        return t == TokenKind::Newline && t.indent() == indent;
    }

    bool isAt(Token const & t, uint16_t line, uint16_t col) {
        return t.loc == Location{line, col};
    }


} // anonymous namespace

TEST(dolang, lexer_isIdentifierStart) {
    EXPECT(Lexer::isIdentifierStart('a'));
    EXPECT(Lexer::isIdentifierStart('Z'));
    EXPECT(Lexer::isIdentifierStart('_'));
    EXPECT(!Lexer::isIdentifierStart('1'));
    EXPECT(!Lexer::isIdentifierStart('-'));
}

// ------------------------------------------------------------------------------------------------
// single tokens
// ------------------------------------------------------------------------------------------------

TEST(dolang, lexer_empty) {
    TestContext ctx_;
    EXPECT(lex("").empty());
    EXPECT(lex("   ").empty());
}

TEST(dolang, lexer_operators) {
    TestContext ctx_;
    EXPECT(single("+", TokenKind::opAdd));
    EXPECT(single("-", TokenKind::opSub));
    EXPECT(single("*", TokenKind::opMul));
    EXPECT(single("/", TokenKind::opDiv));
    EXPECT(single("=", TokenKind::opAssign));
    EXPECT(single("+=", TokenKind::opAddAssign));
    EXPECT(single("-=", TokenKind::opSubAssign));
    EXPECT(single("*=", TokenKind::opMulAssign));
    EXPECT(single("/=", TokenKind::opDivAssign));
    EXPECT(single(":", TokenKind::opColon));
    EXPECT(single(",", TokenKind::opComma));
    EXPECT(single(".", TokenKind::opDot));
    EXPECT(single("->", TokenKind::opArrow));
    EXPECT(single("==", TokenKind::opEquals));
    EXPECT(single("!=", TokenKind::opNotEquals));
    EXPECT(single("<", TokenKind::opLess));
    EXPECT(single("<=", TokenKind::opLessEquals));
    EXPECT(single(">", TokenKind::opGreater));
    EXPECT(single(">=", TokenKind::opGreaterEquals));
    EXPECT(single("!", TokenKind::opNot));
}

TEST(dolang, lexer_brackets) {
    TestContext ctx_;
    EXPECT(single("(", TokenKind::opParOpen));
    EXPECT(single(")", TokenKind::opParClose));
    EXPECT(single("[", TokenKind::opSquareOpen));
    EXPECT(single("]", TokenKind::opSquareClose));
    EXPECT(single("{", TokenKind::opCurlyOpen));
    EXPECT(single("}", TokenKind::opCurlyClose));
}

TEST(dolang, lexer_identifiers) {
    TestContext ctx_;
    EXPECT(isIdentifier(first("foo"), "foo"));
    EXPECT(isIdentifier(first("_bar"), "_bar"));
    EXPECT(isIdentifier(first("a1_b2"), "a1_b2"));
    EXPECT(isIdentifier(first("CamelCase"), "CamelCase"));
    // the same name is always the same symbol
    EXPECT(first("foo").asSymbol() == first("foo").asSymbol());
    EXPECT(first("foo").asSymbol() != first("bar").asSymbol());
}

TEST(dolang, lexer_keywords) {
    TestContext ctx_;
    EXPECT(single("if", TokenKind::kwIf));
    EXPECT(single("then", TokenKind::kwThen));
    EXPECT(single("else", TokenKind::kwElse));
    EXPECT(single("let", TokenKind::kwLet));
    EXPECT(single("fun", TokenKind::kwFun));
    EXPECT(single("match", TokenKind::kwMatch));
    EXPECT(single("when", TokenKind::kwWhen));
    EXPECT(single("is", TokenKind::kwIs));
    EXPECT(single("as", TokenKind::kwAs));
    EXPECT(single("orelse", TokenKind::kwOrElse));
    EXPECT(single("xor", TokenKind::kwXor));
    EXPECT(single("div", TokenKind::kwDiv));
    EXPECT(single("mod", TokenKind::kwMod));
    EXPECT(single("int", TokenKind::kwInt));
    // keywords carry their name as symbol as well
    EXPECT(first("while").asSymbol() == TestContext::current().symbol("while"));
}

TEST(dolang, lexer_keywordLookalikes) {
    TestContext ctx_;
    // keywords are case sensitive and must match the whole identifier
    EXPECT(isIdentifier(first("orElse"), "orElse"));
    EXPECT(isIdentifier(first("If"), "If"));
    EXPECT(isIdentifier(first("iffy"), "iffy"));
    EXPECT(isIdentifier(first("ask"), "ask"));
    EXPECT(isIdentifier(first("if_"), "if_"));
}

TEST(dolang, lexer_integers) {
    TestContext ctx_;
    EXPECT(isNumber(first("0"), 0.0f));
    EXPECT(isNumber(first("7"), 7.0f));
    EXPECT(isNumber(first("42"), 42.0f));
    EXPECT(isNumber(first("007"), 7.0f));
    EXPECT(isNumber(first("1_000"), 1000.0f));
    EXPECT(isNumber(first("16777216"), 16777216.0f));
    // all numbers are floats, so larger integers lose precision, but are fine
    EXPECT(isNumber(first("2147483648"), 2147483648.0f));
    EXPECT(isNumber(first("123456789012345678901234567890"), 123456789012345678901234567890.0f));
}

TEST(dolang, lexer_numberTooLarge) {
    TestContext ctx_;
    EXPECT(isNumber(first("340282350000000000000000000000000000000"), 3.4028235e38f));
    EXPECT(fails("1000000000000000000000000000000000000000"));
}

TEST(dolang, lexer_decimals) {
    TestContext ctx_;
    EXPECT(isNumber(first("1.5"), 1.5f));
    EXPECT(isNumber(first("0.25"), 0.25f));
    EXPECT(isNumber(first("1.567"), 1.567f));
    EXPECT(isNumber(first("0.001"), 0.001f));
    EXPECT(isNumber(first("1.05"), 1.05f));
    EXPECT(isNumber(first("2.0"), 2.0f));
    EXPECT(isNumber(first("0.0"), 0.0f));
    EXPECT(isNumber(first("1_000.000_1"), 1000.0001f));
    EXPECT(isNumber(first("3.14159265358979323846"), 3.14159265358979323846f));
    // digits beyond the precision are ignored
    EXPECT(isNumber(first("0.333333333333333333333333333333"), 1.0f / 3.0f));
    EXPECT(isNumber(first("0.000000000000000000000000000001"), 1e-30f));
}

TEST(dolang, lexer_printedFloatsReadBack) {
    // the platform writer prints floats so that the lexer reads them back as the same value
    TestContext ctx_;
    auto readsBack = [](float x) {
        StringBuilder sb;
        sb.writer() << x;
        String text{sb.str()};
        // the text is not a literal, so it cannot go through MemoryReadStream (which would free it), see BufferStream
        BufferStream stream{text.c_str()};
        Lexer lexer{stream, TestContext::current()};
        if (lexer.next() != TokenKind::Newline)
            return false;
        Token t = lexer.next();
        return t == TokenKind::Number && t.asNum() == x;
    };
    for (int32_t i = 0; i <= 1000; ++i) {
        EXPECT(readsBack(static_cast<float>(i) / 7.0f));
        EXPECT(readsBack(static_cast<float>(i) * 0.37f));
        EXPECT(readsBack(static_cast<float>(i) * 12345.678f));
        EXPECT(readsBack(static_cast<float>(i) / 98765.43f));
    }
    EXPECT(readsBack(1.17549435e-38f));
    EXPECT(readsBack(3.4028235e38f));
}

TEST(dolang, lexer_decimalNeedsDigitsAfterDot) {
    TestContext ctx_;
    EXPECT(fails("1."));
    EXPECT(fails("1.x"));
}

TEST(dolang, lexer_text) {
    TestContext ctx_;
    EXPECT(isText(first("\"hello\""), "hello"));
    EXPECT(isText(first("\"\""), ""));
    EXPECT(isText(first("\"with spaces and # not a comment\""), "with spaces and # not a comment"));
}

TEST(dolang, lexer_textEscapes) {
    TestContext ctx_;
    EXPECT(isText(first("\"a\\nb\""), "a\nb"));
    EXPECT(isText(first("\"a\\rb\""), "a\rb"));
    EXPECT(isText(first("\"a\\tb\""), "a\tb"));
    EXPECT(isText(first("\"say \\\"hi\\\"\""), "say \"hi\""));
    EXPECT(isText(first("\"back\\\\slash\""), "back\\slash"));
}

TEST(dolang, lexer_textErrors) {
    TestContext ctx_;
    // unterminated
    EXPECT(fails("\"abc"));
    // text cannot span multiple lines
    EXPECT(fails("\"ab\ncd\""));
    EXPECT(fails("\"ab\r\ncd\""));
    // unknown escape
    EXPECT(fails("\"\\q\""));
}

TEST(dolang, lexer_comments) {
    TestContext ctx_;
    EXPECT(isComment(first("# hello"), "# hello"));
    EXPECT(isComment(first("#"), "#"));
}

TEST(dolang, lexer_invalidCharacters) {
    TestContext ctx_;
    EXPECT(fails("@"));
    EXPECT(fails("$"));
    // pipe is not used, enum values are a list
    EXPECT(fails("|"));
}

// ------------------------------------------------------------------------------------------------
// whitespace, newlines & locations
// ------------------------------------------------------------------------------------------------

TEST(dolang, lexer_whitespaceIsIgnored) {
    TestContext ctx_;
    EXPECT(kinds("a   +\tb") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opAdd, TokenKind::Identifier});
    EXPECT(kinds("a+b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opAdd, TokenKind::Identifier});
}

TEST(dolang, lexer_locationsOnLine) {
    TestContext ctx_;
    auto t = lex("foo += 12 \"x\"");
    CHECK(t.size() == 4);
    EXPECT(isAt(t[0], 1, 1));
    EXPECT(isAt(t[1], 1, 5));
    EXPECT(isAt(t[2], 1, 8));
    EXPECT(isAt(t[3], 1, 11));
}

TEST(dolang, lexer_newline) {
    TestContext ctx_;
    auto t = lex("a\nb");
    CHECK(t.size() == 3);
    EXPECT(isIdentifier(t[0], "a"));
    EXPECT(isNewline(t[1], 0));
    EXPECT(isIdentifier(t[2], "b"));
    EXPECT(isAt(t[2], 2, 1));
}

TEST(dolang, lexer_newlineIndent) {
    TestContext ctx_;
    auto t = lex("a\n    b");
    CHECK(t.size() == 3);
    EXPECT(isNewline(t[1], 4));
    // the newline token is located at the first token of the new line
    EXPECT(isAt(t[1], 2, 5));
    EXPECT(isAt(t[2], 2, 5));
}

TEST(dolang, lexer_emptyLinesAreIgnored) {
    TestContext ctx_;
    auto t = lex("a\n\n\nb");
    CHECK(t.size() == 3);
    EXPECT(isNewline(t[1], 0));
    EXPECT(isAt(t[2], 4, 1));
}

TEST(dolang, lexer_linesWithOnlySpacesAreIgnored) {
    TestContext ctx_;
    auto t = lex("a\n      \n  b");
    CHECK(t.size() == 3);
    EXPECT(isNewline(t[1], 2));
    EXPECT(isAt(t[2], 3, 3));
}

TEST(dolang, lexer_crlf) {
    TestContext ctx_;
    auto t = lex("a\r\nb\r\n\r\nc");
    CHECK(t.size() == 5);
    EXPECT(isNewline(t[1], 0));
    EXPECT(isAt(t[2], 2, 1));
    EXPECT(isNewline(t[3], 0));
    EXPECT(isAt(t[4], 4, 1));
}

TEST(dolang, lexer_crOnly) {
    TestContext ctx_;
    auto t = lex("a\rb\r\rc");
    CHECK(t.size() == 5);
    EXPECT(isAt(t[2], 2, 1));
    EXPECT(isAt(t[4], 4, 1));
}

TEST(dolang, lexer_mixedLineEndings) {
    TestContext ctx_;
    auto t = lex("a\n\r\n\rb");
    CHECK(t.size() == 3);
    EXPECT(isNewline(t[1], 0));
    EXPECT(isAt(t[2], 4, 1));
}

TEST(dolang, lexer_trailingNewlines) {
    TestContext ctx_;
    // newlines at the end of input do not produce newline tokens
    EXPECT(kinds("a\n") == std::vector<TokenKind>{TokenKind::Identifier});
    EXPECT(kinds("a\n\n\n") == std::vector<TokenKind>{TokenKind::Identifier});
    EXPECT(kinds("a\n    ") == std::vector<TokenKind>{TokenKind::Identifier});
    EXPECT(kinds("a\r\n") == std::vector<TokenKind>{TokenKind::Identifier});
}

// ------------------------------------------------------------------------------------------------
// initial newline
// ------------------------------------------------------------------------------------------------

TEST(dolang, lexer_initialNewline) {
    TestContext ctx_;
    // the first token is always a newline with the indentation of the first line, located at its first token
    EXPECT(isNewline(initial("a"), 0));
    EXPECT(isAt(initial("a"), 1, 1));
    EXPECT(isNewline(initial("  a"), 2));
    EXPECT(isAt(initial("  a"), 1, 3));
    // the first token after it is where it actually is
    auto t = lex("  a");
    CHECK(t.size() == 1);
    EXPECT(isAt(t[0], 1, 3));
}

TEST(dolang, lexer_initialNewlineOfEmptyInput) {
    TestContext ctx_;
    EXPECT(initial("") == TokenKind::Newline);
    EXPECT(initial("   ") == TokenKind::Newline);
    EXPECT(initial("\n\n") == TokenKind::Newline);
    EXPECT(lexAll("").size() == 1);
    EXPECT(lexAll("   ").size() == 1);
    EXPECT(lexAll("\n\n").size() == 1);
}

TEST(dolang, lexer_leadingEmptyLines) {
    TestContext ctx_;
    // empty lines before the first one do not count, the initial newline gives the indentation of the first non-empty line
    EXPECT(isNewline(initial("\n\n  a"), 2));
    EXPECT(isAt(initial("\n\n  a"), 3, 3));
    EXPECT(isNewline(initial("    \n    a"), 4));
    auto t = lex("\n\n  a");
    CHECK(t.size() == 1);
    EXPECT(isIdentifier(t[0], "a"));
    EXPECT(isAt(t[0], 3, 3));
}

TEST(dolang, lexer_leadingCommentDefinesIndent) {
    TestContext ctx_;
    // if the first non-empty line is a comment, its indentation is the top level indentation
    EXPECT(isNewline(initial("    # c\n    a"), 4));
    EXPECT(isNewline(initial("\n  # c\na"), 2));
    auto t = lex("  # c\n  a");
    CHECK(t.size() == 3);
    EXPECT(isComment(t[0], "# c"));
    EXPECT(isNewline(t[1], 2));
    EXPECT(isIdentifier(t[2], "a"));
}

TEST(dolang, lexer_tabIndentIsError) {
    TestContext ctx_;
    EXPECT(fails("\ta"));
    EXPECT(fails("  \ta"));
    // the lexer continues after the invalid token
    EXPECT(kinds("a\n\tb") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::Invalid, TokenKind::Identifier});
    EXPECT(kinds("a\n  \tb") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::Invalid, TokenKind::Identifier});
}

TEST(dolang, lexer_commentAfterCode) {
    TestContext ctx_;
    auto t = lex("a # note\nb");
    CHECK(t.size() == 4);
    EXPECT(isIdentifier(t[0], "a"));
    EXPECT(isComment(t[1], "# note"));
    EXPECT(isAt(t[1], 1, 3));
    EXPECT(isNewline(t[2], 0));
    EXPECT(isAt(t[3], 2, 1));
}

TEST(dolang, lexer_commentLinesDoNotAffectLayout) {
    TestContext ctx_;
    // the comment line has its own indentation, but only the line after it produces the newline token
    auto t = lex("a\n        # note\n  b");
    CHECK(t.size() == 4);
    EXPECT(isComment(t[1], "# note"));
    EXPECT(isAt(t[1], 2, 9));
    EXPECT(isNewline(t[2], 2));
    EXPECT(isAt(t[3], 3, 3));
}

TEST(dolang, lexer_lineCountingAcrossEverything) {
    TestContext ctx_;
    // text, comments, empty lines and CRLF all keep the line count right
    auto t = lex("\"x\" # c\r\n\n# only comment\nlet a = 1\r\n    b");
    CHECK(t.size() == 10);
    EXPECT(isText(t[0], "x"));
    EXPECT(isAt(t[0], 1, 1));
    EXPECT(isComment(t[1], "# c"));
    EXPECT(isAt(t[1], 1, 5));
    EXPECT(isComment(t[2], "# only comment"));
    EXPECT(isAt(t[2], 3, 1));
    EXPECT(isNewline(t[3], 0));
    EXPECT(t[4] == TokenKind::kwLet);
    EXPECT(isAt(t[4], 4, 1));
    EXPECT(isNumber(t[7], 1.0f));
    EXPECT(isAt(t[7], 4, 9));
    EXPECT(isNewline(t[8], 4));
    EXPECT(isIdentifier(t[9], "b"));
    EXPECT(isAt(t[9], 5, 5));
}

// ------------------------------------------------------------------------------------------------
// token sequences
// ------------------------------------------------------------------------------------------------

TEST(dolang, lexer_letStatement) {
    TestContext ctx_;
    EXPECT(kinds("let x = 1 + 2") == std::vector<TokenKind>{
        TokenKind::kwLet, TokenKind::Identifier, TokenKind::opAssign, TokenKind::Number, TokenKind::opAdd, TokenKind::Number
    });
}

TEST(dolang, lexer_longestOperatorWins) {
    TestContext ctx_;
    EXPECT(kinds("a->b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opArrow, TokenKind::Identifier});
    EXPECT(kinds("a-b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opSub, TokenKind::Identifier});
    EXPECT(kinds("a- >b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opSub, TokenKind::opGreater, TokenKind::Identifier});
    EXPECT(kinds("a<=b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opLessEquals, TokenKind::Identifier});
    EXPECT(kinds("a!=b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opNotEquals, TokenKind::Identifier});
    EXPECT(kinds("a==b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opEquals, TokenKind::Identifier});
    EXPECT(kinds("a===b") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opEquals, TokenKind::opAssign, TokenKind::Identifier});
}

TEST(dolang, lexer_division) {
    TestContext ctx_;
    auto t = lex("x += 2/3");
    CHECK(t.size() == 5);
    EXPECT(t[1] == TokenKind::opAddAssign);
    EXPECT(isNumber(t[2], 2.0f));
    EXPECT(t[3] == TokenKind::opDiv);
    EXPECT(isNumber(t[4], 3.0f));
}

TEST(dolang, lexer_divMod) {
    TestContext ctx_;
    EXPECT(kinds("a div b mod 2") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::kwDiv, TokenKind::Identifier, TokenKind::kwMod, TokenKind::Number});
    // only whole words
    EXPECT(isIdentifier(first("divide"), "divide"));
    EXPECT(isIdentifier(first("model"), "model"));
    EXPECT(isIdentifier(first("integer"), "integer"));
}

TEST(dolang, lexer_memberAccess) {
    TestContext ctx_;
    EXPECT(kinds("a.b.c") == std::vector<TokenKind>{TokenKind::Identifier, TokenKind::opDot, TokenKind::Identifier, TokenKind::opDot, TokenKind::Identifier});
}

TEST(dolang, lexer_functionSignature) {
    TestContext ctx_;
    EXPECT(kinds("fun(a : num, b : text) -> bool") == std::vector<TokenKind>{
        TokenKind::kwFun, TokenKind::opParOpen, TokenKind::Identifier, TokenKind::opColon, TokenKind::kwNum, TokenKind::opComma,
        TokenKind::Identifier, TokenKind::opColon, TokenKind::kwText, TokenKind::opParClose, TokenKind::opArrow, TokenKind::kwBool
    });
}

TEST(dolang, lexer_mapLookup) {
    TestContext ctx_;
    auto t = lex("m(1) orelse \"none\"");
    CHECK(t.size() == 6);
    EXPECT(isIdentifier(t[0], "m"));
    EXPECT(t[1] == TokenKind::opParOpen);
    EXPECT(isNumber(t[2], 1.0f));
    EXPECT(t[3] == TokenKind::opParClose);
    EXPECT(t[4] == TokenKind::kwOrElse);
    EXPECT(isText(t[5], "none"));
}

TEST(dolang, lexer_ifElseBlock) {
    TestContext ctx_;
    auto t = lex(
        "if a <= 10 then\n"
        "    write \"small\"\n"
        "else\n"
        "    write \"big\"\n"
    );
    CHECK(t.size() == 13);
    EXPECT(t[0] == TokenKind::kwIf);
    EXPECT(isIdentifier(t[1], "a"));
    EXPECT(t[2] == TokenKind::opLessEquals);
    EXPECT(isNumber(t[3], 10.0f));
    EXPECT(t[4] == TokenKind::kwThen);
    EXPECT(isNewline(t[5], 4));
    EXPECT(t[6] == TokenKind::kwWrite);
    EXPECT(isText(t[7], "small"));
    EXPECT(isNewline(t[8], 0));
    EXPECT(t[9] == TokenKind::kwElse);
    EXPECT(isNewline(t[10], 4));
    EXPECT(t[11] == TokenKind::kwWrite);
    EXPECT(isText(t[12], "big"));
    EXPECT(isAt(t[12], 4, 11));
}

TEST(dolang, lexer_mapLiteral) {
    TestContext ctx_;
    EXPECT(kinds(
        "let m = {\n"
        "    1 -> \"foo\",\n"
        "    2 -> \"bar\"\n"
        "}"
    ) == std::vector<TokenKind>{
        TokenKind::kwLet, TokenKind::Identifier, TokenKind::opAssign, TokenKind::opCurlyOpen, TokenKind::Newline,
        TokenKind::Number, TokenKind::opArrow, TokenKind::Text, TokenKind::opComma, TokenKind::Newline,
        TokenKind::Number, TokenKind::opArrow, TokenKind::Text, TokenKind::Newline,
        TokenKind::opCurlyClose
    });
}

TEST(dolang, lexer_errorLocations) {
    TestContext ctx_;
    // invalid character points to the character
    EXPECT(failsAt("a = @", Location{1, 5}));
    EXPECT(failsAt("a\nb $", Location{2, 3}));
    // invalid indentation whitespace points to the whitespace character
    EXPECT(failsAt("a\n\tb", Location{2, 1}));
    EXPECT(failsAt("  \ta", Location{1, 3}));
    // missing digit after decimal point points to where the digit should be
    EXPECT(failsAt("x = 1.", Location{1, 7}));
    EXPECT(failsAt("x = 1.y", Location{1, 7}));
    // too large number points to the start of the number
    EXPECT(failsAt("x = 1000000000000000000000000000000000000000", Location{1, 5}));
    // escape errors point to the backslash starting the escape
    EXPECT(failsAt("x = \"a\\q\"", Location{1, 7}));
    EXPECT(failsAt("x = \"a\\", Location{1, 7}));
    // newline in text points to the end of the line with the newline, not the next line
    EXPECT(failsAt("x = \"ab\ncd\"", Location{1, 8}));
    EXPECT(failsAt("x = \"ab\r\ncd\"", Location{1, 8}));
    // unterminated text points to the opening quote
    EXPECT(failsAt("x = \"abc", Location{1, 5}));
}

TEST(dolang, lexer_invalidMessage) {
    TestContext ctx_;
    Token t = first("@");
    EXPECT(t == TokenKind::Invalid);
    EXPECT(String{t.asText()} == "Invalid token start  - char @");
    // the lexer never raises errors itself
    EXPECT(getError() == nullptr);
}

TEST(dolang, context_errorFirstWins) {
    TestContext ctx_;
    // the error raised first is kept, later errors are ignored
    ctx_.ctx.error(Location{1, 1}, "first");
    ctx_.ctx.error(Location{2, 2}, "second");
    EXPECT(String{getError()} == "first");
    EXPECT(ctx_.ctx.errorLocation() == Location{1, 1});
    ctx_.ctx.clearError();
}

TEST(dolang, context_ignoresForeignErrors) {
    TestContext ctx_;
    // errors not raised by the context have no location and are not cleared by it
    setError("FOREIGN");
    EXPECT(! ctx_.ctx.hasError());
    ctx_.ctx.error(Location{1, 1}, "ignored");
    EXPECT(String{getError()} == "FOREIGN");
    ctx_.ctx.clearError();
    EXPECT(String{getError()} == "FOREIGN");
    clearError();
}
