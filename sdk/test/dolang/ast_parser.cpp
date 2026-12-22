#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/ast_parser.h>

using namespace kiddo;
using namespace kiddo::dolang2;

namespace {

    /** Parses the source into a program. The program owns the AST as well as the interned symbols, so it must outlive any use of the tree.
     */
    ast::Program parse(char const * source) {
        MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
        return ast::Parser::parse(source);
    }

    /** Returns the debug print of the program's root block.
     */
    String print(ast::Program & pgm) {
        StringBuilder sb;
        // the derived classes override the protected printTo(w, indent), which hides the public overload, so call it through the base
        Writer w = sb.writer();
        static_cast<ast::Node const *>(pgm.root())->printTo(w);
        return String{sb.str()};
    }

    /** True if the source parses and its debug print is the expected text. Prints both otherwise (or the parse error), so that the failure can be seen in the test output.
     */
    bool parsesAs(char const * source, char const * expected) {
        ast::Program pgm = parse(source);
        if (pgm.hasError()) {
            ast::Location loc = pgm.errorLocation();
            std::cout << std::endl << "    parse error at " << loc.line << ":" << loc.col << ": " << pgm.errorMessage().c_str() << std::endl;
            return false;
        }
        String result = print(pgm);
        if (result == expected)
            return true;
        std::cout << std::endl << "    expected:" << std::endl << expected << std::endl << "    actual:" << std::endl << result.c_str() << std::endl;
        return false;
    }

    /** True if parsing the source fails, regardless of where and why. For errors whose message is not settled yet.
     */
    bool fails(char const * source) {
        ast::Program pgm = parse(source);
        if (pgm.hasError())
            return true;
        std::cout << std::endl << "    expected error, parsed as:" << std::endl << print(pgm).c_str() << std::endl;
        return false;
    }

    /** True if parsing the source fails at the given location with the given message. Prints the actual outcome otherwise.
     */
    bool failsWith(char const * source, ast::Location loc, char const * msg) {
        ast::Program pgm = parse(source);
        if (! pgm.hasError()) {
            std::cout << std::endl << "    expected error, parsed as:" << std::endl << print(pgm).c_str() << std::endl;
            return false;
        }
        if (pgm.errorLocation() == loc && pgm.errorMessage() == msg)
            return true;
        ast::Location actual = pgm.errorLocation();
        std::cout << std::endl << "    expected error at " << loc.line << ":" << loc.col << ": " << msg << std::endl << "    actual error at   " << actual.line << ":" << actual.col << ": " << pgm.errorMessage().c_str() << std::endl;
        return false;
    }

} // anonymous namespace

TEST(dolang2, parser_empty) {
    EXPECT(parsesAs("", 
        "Block@(1:1)"
    ));
}

TEST(dolang2, parser_use) {
    EXPECT(parsesAs("use foo", 
        "Block@(1:1)\n"
        "    UseDecl@(1:1) foo"
    ));
}

TEST(dolang2, parser_multipleDeclarations) {
    EXPECT(parsesAs("use foo\nuse bar\nglobal x : num", 
        "Block@(1:1)\n"
        "    UseDecl@(1:1) foo\n"
        "    UseDecl@(2:1) bar\n"
        "    GlobalDecl@(3:8) x\n"
        "        Identifier@(3:12) num\n"
        "        null"
    ));
}

TEST(dolang2, parser_globalPodType) {
    EXPECT(parsesAs("global x : int", 
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) x\n"
        "        Identifier@(1:12) int\n"
        "        null"
    ));
}

TEST(dolang2, parser_constUserType) {
    EXPECT(parsesAs("const p : Point", 
        "Block@(1:1)\n"
        "    ConstDecl@(1:7) p\n"
        "        Identifier@(1:11) Point\n"
        "        null"
    ));
}

TEST(dolang2, parser_arrayType) {
    EXPECT(parsesAs("global xs : [[text]]", 
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) xs\n"
        "        ArrayType@(1:13)\n"
        "            ArrayType@(1:14)\n"
        "                Identifier@(1:15) text\n"
        "        null"
    ));
}

TEST(dolang2, parser_mapType) {
    EXPECT(parsesAs("global m : {text -> [num]}", 
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) m\n"
        "        MapType@(1:12)\n"
        "            Identifier@(1:13) text\n"
        "            ArrayType@(1:21)\n"
        "                Identifier@(1:22) num\n"
        "        null"
    ));
}

TEST(dolang2, parser_errorMissingName) {
    EXPECT(failsWith("use 42", ast::Location{1, 5}, "Expected Identifier, got Number"));
}

TEST(dolang2, parser_errorMissingType) {
    EXPECT(failsWith("global x :", ast::Location{1, 11}, "Expected type, got EOF"));
}

TEST(dolang2, parser_errorMapKeyNotPod) {
    EXPECT(failsWith("global m : {[int] -> num}", ast::Location{1, 13}, "Expected POD type, got ["));
}

TEST(dolang2, parser_errorUnclosedArray) {
    EXPECT(failsWith("global xs : [num", ast::Location{1, 17}, "Expected ], got EOF"));
}

// expressions

TEST(dolang2, parser_exprNumber) {
    EXPECT(parsesAs("42",
        "Block@(1:1)\n"
        "    Number@(1:1) 42"
    ));
}

TEST(dolang2, parser_exprIdentifier) {
    EXPECT(parsesAs("x",
        "Block@(1:1)\n"
        "    Identifier@(1:1) x"
    ));
}

TEST(dolang2, parser_exprKeywordPrimaries) {
    EXPECT(parsesAs("true\nfalse\nnone\nself",
        "Block@(1:1)\n"
        "    Identifier@(1:1) true\n"
        "    Identifier@(2:1) false\n"
        "    Identifier@(3:1) none\n"
        "    Identifier@(4:1) self"
    ));
}

TEST(dolang2, parser_exprText) {
    EXPECT(parsesAs("\"hello\"",
        "Block@(1:1)\n"
        "    Text@(1:1) hello"
    ));
}

TEST(dolang2, parser_exprAdd) {
    EXPECT(parsesAs("1 + 2",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) +\n"
        "        Number@(1:1) 1\n"
        "        Number@(1:5) 2"
    ));
}

TEST(dolang2, parser_exprMulOverAdd) {
    EXPECT(parsesAs("1 + 2 * 3",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) +\n"
        "        Number@(1:1) 1\n"
        "        BinaryOp@(1:7) *\n"
        "            Number@(1:5) 2\n"
        "            Number@(1:9) 3"
    ));
}

TEST(dolang2, parser_exprLeftAssociative) {
    EXPECT(parsesAs("a - b - c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:7) -\n"
        "        BinaryOp@(1:3) -\n"
        "            Identifier@(1:1) a\n"
        "            Identifier@(1:5) b\n"
        "        Identifier@(1:9) c"
    ));
}

TEST(dolang2, parser_exprDivMod) {
    EXPECT(parsesAs("a div b mod c / d",
        "Block@(1:1)\n"
        "    BinaryOp@(1:15) /\n"
        "        BinaryOp@(1:9) mod\n"
        "            BinaryOp@(1:3) div\n"
        "                Identifier@(1:1) a\n"
        "                Identifier@(1:7) b\n"
        "            Identifier@(1:13) c\n"
        "        Identifier@(1:17) d"
    ));
}

TEST(dolang2, parser_exprUnaryMinus) {
    EXPECT(parsesAs("-a * b",
        "Block@(1:1)\n"
        "    BinaryOp@(1:4) *\n"
        "        UnaryOp@(1:1) -\n"
        "            Identifier@(1:2) a\n"
        "        Identifier@(1:6) b"
    ));
}

TEST(dolang2, parser_exprUnaryNested) {
    EXPECT(parsesAs("- clone x",
        "Block@(1:1)\n"
        "    UnaryOp@(1:1) -\n"
        "        UnaryOp@(1:3) clone\n"
        "            Identifier@(1:9) x"
    ));
}

TEST(dolang2, parser_exprComparison) {
    EXPECT(parsesAs("a + 1 < b",
        "Block@(1:1)\n"
        "    BinaryOp@(1:7) <\n"
        "        BinaryOp@(1:3) +\n"
        "            Identifier@(1:1) a\n"
        "            Number@(1:5) 1\n"
        "        Identifier@(1:9) b"
    ));
}

TEST(dolang2, parser_exprEqualityOverComparison) {
    EXPECT(parsesAs("a < b == c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:7) ==\n"
        "        BinaryOp@(1:3) <\n"
        "            Identifier@(1:1) a\n"
        "            Identifier@(1:5) b\n"
        "        Identifier@(1:10) c"
    ));
}

TEST(dolang2, parser_exprEqualityChain) {
    EXPECT(parsesAs("a != b != c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:8) !=\n"
        "        BinaryOp@(1:3) !=\n"
        "            Identifier@(1:1) a\n"
        "            Identifier@(1:6) b\n"
        "        Identifier@(1:11) c"
    ));
}

TEST(dolang2, parser_exprNotOverEquality) {
    EXPECT(parsesAs("not a == b",
        "Block@(1:1)\n"
        "    UnaryOp@(1:1) not\n"
        "        BinaryOp@(1:7) ==\n"
        "            Identifier@(1:5) a\n"
        "            Identifier@(1:10) b"
    ));
}

TEST(dolang2, parser_exprLogical) {
    EXPECT(parsesAs("not a and b or c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:13) or\n"
        "        BinaryOp@(1:7) and\n"
        "            UnaryOp@(1:1) not\n"
        "                Identifier@(1:5) a\n"
        "            Identifier@(1:11) b\n"
        "        Identifier@(1:16) c"
    ));
}

TEST(dolang2, parser_exprAndOverOr) {
    EXPECT(parsesAs("a or b and c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) or\n"
        "        Identifier@(1:1) a\n"
        "        BinaryOp@(1:8) and\n"
        "            Identifier@(1:6) b\n"
        "            Identifier@(1:12) c"
    ));
}

TEST(dolang2, parser_exprMember) {
    EXPECT(parsesAs("a.b",
        "Block@(1:1)\n"
        "    Member@(1:3) b\n"
        "        Identifier@(1:1) a"
    ));
}

TEST(dolang2, parser_exprMemberChain) {
    EXPECT(parsesAs("a.b.c",
        "Block@(1:1)\n"
        "    Member@(1:5) c\n"
        "        Member@(1:3) b\n"
        "            Identifier@(1:1) a"
    ));
}

TEST(dolang2, parser_exprIndex) {
    EXPECT(parsesAs("a[i + 1]",
        "Block@(1:1)\n"
        "    BinaryOp@(1:2) [\n"
        "        Identifier@(1:1) a\n"
        "        BinaryOp@(1:5) +\n"
        "            Identifier@(1:3) i\n"
        "            Number@(1:7) 1"
    ));
}

TEST(dolang2, parser_exprIndexOverUnary) {
    EXPECT(parsesAs("-a[0]",
        "Block@(1:1)\n"
        "    UnaryOp@(1:1) -\n"
        "        BinaryOp@(1:3) [\n"
        "            Identifier@(1:2) a\n"
        "            Number@(1:4) 0"
    ));
}

TEST(dolang2, parser_assignment) {
    EXPECT(parsesAs("x = 1 + 2",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(1:7) +\n"
        "            Number@(1:5) 1\n"
        "            Number@(1:9) 2"
    ));
}

TEST(dolang2, parser_compoundAssignment) {
    EXPECT(parsesAs("x += 1\ny -= 2\nz *= 3\nw /= 4",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) +=\n"
        "        Identifier@(1:1) x\n"
        "        Number@(1:6) 1\n"
        "    BinaryOp@(2:3) -=\n"
        "        Identifier@(2:1) y\n"
        "        Number@(2:6) 2\n"
        "    BinaryOp@(3:3) *=\n"
        "        Identifier@(3:1) z\n"
        "        Number@(3:6) 3\n"
        "    BinaryOp@(4:3) /=\n"
        "        Identifier@(4:1) w\n"
        "        Number@(4:6) 4"
    ));
}

TEST(dolang2, parser_globalWithValue) {
    EXPECT(parsesAs("global x : num = 1",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) x\n"
        "        Identifier@(1:12) num\n"
        "        Number@(1:18) 1"
    ));
}

TEST(dolang2, parser_constWithoutType) {
    EXPECT(parsesAs("const y = a * 2",
        "Block@(1:1)\n"
        "    ConstDecl@(1:7) y\n"
        "        null\n"
        "        BinaryOp@(1:13) *\n"
        "            Identifier@(1:11) a\n"
        "            Number@(1:15) 2"
    ));
}

TEST(dolang2, parser_errorMissingOperand) {
    EXPECT(failsWith("1 +", ast::Location{1, 4}, "Expected primary expression, got EOF"));
}

TEST(dolang2, parser_errorUnclosedIndex) {
    EXPECT(failsWith("a[1", ast::Location{1, 4}, "Expected ], got EOF"));
}

TEST(dolang2, parser_errorMemberNotIdentifier) {
    EXPECT(failsWith("a.1", ast::Location{1, 3}, "Expected Identifier, got Number"));
}

TEST(dolang2, parser_errorMixedEqualityChain) {
    // the grammar says mixing == and != in a single chain is an error
    EXPECT(fails("a == b != c"));
}

TEST(dolang2, parser_errorTrailingTokens) {
    // two expressions on one line are not a valid statement
    EXPECT(fails("a b"));
}

TEST(dolang2, parser_errorChainedAssignment) {
    // assignments cannot be chained
    EXPECT(fails("a = b = c"));
}
