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
    EXPECT(failsWith("a == b != c", ast::Location{1, 8}, "Expected end of line, got !="));
}

TEST(dolang2, parser_errorTrailingTokens) {
    // two expressions on one line are not a valid statement
    EXPECT(failsWith("a b", ast::Location{1, 3}, "Expected end of line, got Identifier"));
}

TEST(dolang2, parser_errorChainedAssignment) {
    // assignments cannot be chained
    EXPECT(failsWith("a = b = c", ast::Location{1, 7}, "Expected end of line, got ="));
}


// parentheses

TEST(dolang2, parser_exprParen) {
    // parentheses leave no node, only change the precedence
    EXPECT(parsesAs("(1 + 2) * 3",
        "Block@(1:1)\n"
        "    BinaryOp@(1:9) *\n"
        "        BinaryOp@(1:4) +\n"
        "            Number@(1:2) 1\n"
        "            Number@(1:6) 2\n"
        "        Number@(1:11) 3"
    ));
}

TEST(dolang2, parser_exprParenNested) {
    EXPECT(parsesAs("((x)).a",
        "Block@(1:1)\n"
        "    Member@(1:7) a\n"
        "        Identifier@(1:3) x"
    ));
}

TEST(dolang2, parser_exprParenMultiLine) {
    EXPECT(parsesAs("(\n    a +\n    b\n)\nc",
        "Block@(1:1)\n"
        "    BinaryOp@(2:7) +\n"
        "        Identifier@(2:5) a\n"
        "        Identifier@(3:5) b\n"
        "    Identifier@(5:1) c"
    ));
}

TEST(dolang2, parser_errorUnclosedParen) {
    EXPECT(failsWith("(1", ast::Location{1, 3}, "Expected ')' or '=', got EOF"));
}

TEST(dolang2, parser_errorEmptyParen) {
    // there are no empty tuples
    EXPECT(failsWith("()", ast::Location{1, 2}, "Tuple must have at least one field"));
    EXPECT(failsWith("x = (\n)", ast::Location{2, 1}, "Tuple must have at least one field"));
}

// tuple literals

TEST(dolang2, parser_tupleSingle) {
    EXPECT(parsesAs("(x = 1)",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            Number@(1:6) 1"
    ));
}

TEST(dolang2, parser_tupleMultiple) {
    EXPECT(parsesAs("(x = 1, y = a + 2, z = \"foo\")",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            Number@(1:6) 1\n"
        "        TupleItem@(1:9) y\n"
        "            BinaryOp@(1:15) +\n"
        "                Identifier@(1:13) a\n"
        "                Number@(1:17) 2\n"
        "        TupleItem@(1:20) z\n"
        "            Text@(1:24) foo"
    ));
}

TEST(dolang2, parser_tupleTrailingComma) {
    EXPECT(parsesAs("(x = 1,)",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            Number@(1:6) 1"
    ));
}

TEST(dolang2, parser_tupleMultiLine) {
    // commas are optional at the end of line
    char const * expected = 
        "Block@(1:1)\n"
        "    TupleLiteral@(2:5)\n"
        "        TupleItem@(2:5) x\n"
        "            Number@(2:9) 1\n"
        "        TupleItem@(3:5) y\n"
        "            Number@(3:9) 2\n"
        "        TupleItem@(4:5) z\n"
        "            Number@(4:9) 3\n"
        "    Identifier@(6:1) a";
    EXPECT(parsesAs("(\n    x = 1,\n    y = 2,\n    z = 3\n)\na", expected));
    EXPECT(parsesAs("(\n    x = 1\n    y = 2\n    z = 3\n)\na", expected));
}

TEST(dolang2, parser_tupleNested) {
    EXPECT(parsesAs("(x = (y = 1))",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            TupleLiteral@(1:7)\n"
        "                TupleItem@(1:7) y\n"
        "                    Number@(1:11) 1"
    ));
}

TEST(dolang2, parser_errorTupleUnclosed) {
    EXPECT(failsWith("(x = 1", ast::Location{1, 7}, "Expected ',' or ')', got EOF"));
}

TEST(dolang2, parser_errorTupleMissingComma) {
    // the comma can only be omitted at the end of line
    EXPECT(failsWith("(x = 1 y = 2)", ast::Location{1, 8}, "Expected ',' or ')', got Identifier"));
    EXPECT(failsWith("(x = 1, y = 2 z = 3)", ast::Location{1, 15}, "Expected ), got Identifier"));
}

TEST(dolang2, parser_errorTupleFieldWithoutName) {
    EXPECT(failsWith("(x = 1, 2)", ast::Location{1, 9}, "Expected Identifier, got Number"));
}

TEST(dolang2, parser_errorTupleFieldNotIdentifier) {
    EXPECT(failsWith("(1 = 2)", ast::Location{1, 2}, "Expected simple identifier"));
    EXPECT(failsWith("(a.b = 2)", ast::Location{1, 2}, "Expected simple identifier"));
}

TEST(dolang2, parser_errorTupleFieldKeyword) {
    // keyword primaries are identifier nodes too, but they are not valid names
    EXPECT(failsWith("(true = 1)", ast::Location{1, 2}, "Expected simple identifier"));
}

TEST(dolang2, parser_errorTupleFieldParenthesized) {
    // the inner parentheses leave just the identifier node
    EXPECT(failsWith("((x) = 1)", ast::Location{1, 2}, "Expected simple identifier"));
}

// array literals

TEST(dolang2, parser_arrayEmpty) {
    EXPECT(parsesAs("[]",
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)"
    ));
}

TEST(dolang2, parser_arrayElements) {
    EXPECT(parsesAs("[1, a + 2, [b]]",
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)\n"
        "        Number@(1:2) 1\n"
        "        BinaryOp@(1:7) +\n"
        "            Identifier@(1:5) a\n"
        "            Number@(1:9) 2\n"
        "        ArrayLiteral@(1:12)\n"
        "            Identifier@(1:13) b"
    ));
}

TEST(dolang2, parser_arrayTrailingComma) {
    EXPECT(parsesAs("[1, 2,]",
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)\n"
        "        Number@(1:2) 1\n"
        "        Number@(1:5) 2"
    ));
}

TEST(dolang2, parser_arrayMultiLine) {
    char const * expected = 
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)\n"
        "        Number@(2:5) 1\n"
        "        Number@(3:5) 2\n"
        "    Identifier@(5:1) a";
    EXPECT(parsesAs("[\n    1,\n    2,\n]\na", expected));
    EXPECT(parsesAs("[\n    1\n    2\n]\na", expected));
}

TEST(dolang2, parser_arrayIndexed) {
    // the first bracket is a literal, the second one the index operator
    EXPECT(parsesAs("[1][0]",
        "Block@(1:1)\n"
        "    BinaryOp@(1:4) [\n"
        "        ArrayLiteral@(1:1)\n"
        "            Number@(1:2) 1\n"
        "        Number@(1:5) 0"
    ));
}

TEST(dolang2, parser_errorArrayUnclosed) {
    EXPECT(failsWith("[1, 2", ast::Location{1, 6}, "Expected ], got EOF"));
}

TEST(dolang2, parser_errorArrayMissingComma) {
    EXPECT(failsWith("[1 2]", ast::Location{1, 4}, "Expected ], got Number"));
}

TEST(dolang2, parser_errorArrayOnlyComma) {
    EXPECT(failsWith("[,]", ast::Location{1, 2}, "Expected primary expression, got ,"));
}

// map literals

TEST(dolang2, parser_mapEmpty) {
    EXPECT(parsesAs("{}",
        "Block@(1:1)\n"
        "    MapLiteral@(1:1)"
    ));
}

TEST(dolang2, parser_mapItems) {
    EXPECT(parsesAs("{\"a\" -> 1, b -> [2]}",
        "Block@(1:1)\n"
        "    MapLiteral@(1:1)\n"
        "        MapItem@(1:2)\n"
        "            Text@(1:2) a\n"
        "            Number@(1:9) 1\n"
        "        MapItem@(1:12)\n"
        "            Identifier@(1:12) b\n"
        "            ArrayLiteral@(1:17)\n"
        "                Number@(1:18) 2"
    ));
}

TEST(dolang2, parser_mapMultiLine) {
    char const * expected = 
        "Block@(1:1)\n"
        "    MapLiteral@(1:1)\n"
        "        MapItem@(2:5)\n"
        "            Number@(2:5) 1\n"
        "            Identifier@(2:10) a\n"
        "        MapItem@(3:5)\n"
        "            Number@(3:5) 2\n"
        "            Identifier@(3:10) b\n"
        "    Identifier@(5:1) c";
    EXPECT(parsesAs("{\n    1 -> a,\n    2 -> b,\n}\nc", expected));
    EXPECT(parsesAs("{\n    1 -> a\n    2 -> b\n}\nc", expected));
}

TEST(dolang2, parser_errorMapMissingArrow) {
    EXPECT(failsWith("{1, 2}", ast::Location{1, 3}, "Expected ->, got ,"));
}

TEST(dolang2, parser_errorMapMissingValue) {
    EXPECT(failsWith("{1 ->}", ast::Location{1, 6}, "Expected primary expression, got }"));
}

TEST(dolang2, parser_errorMapUnclosed) {
    EXPECT(failsWith("{1 -> 2", ast::Location{1, 8}, "Expected }, got EOF"));
}

// calls

TEST(dolang2, parser_callNoArgs) {
    EXPECT(parsesAs("f()",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f"
    ));
}

TEST(dolang2, parser_callArgs) {
    EXPECT(parsesAs("f(1, a + 2)",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f\n"
        "        CallArg@(1:3)\n"
        "            Number@(1:3) 1\n"
        "        CallArg@(1:8)\n"
        "            BinaryOp@(1:8) +\n"
        "                Identifier@(1:6) a\n"
        "                Number@(1:10) 2"
    ));
}

TEST(dolang2, parser_callNamedArgs) {
    EXPECT(parsesAs("f(1, x = 2)",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f\n"
        "        CallArg@(1:3)\n"
        "            Number@(1:3) 1\n"
        "        CallArg@(1:10) x\n"
        "            Number@(1:10) 2"
    ));
}

TEST(dolang2, parser_callMultiLine) {
    EXPECT(parsesAs("f(\n    1,\n    x = 2\n)\na",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f\n"
        "        CallArg@(2:5)\n"
        "            Number@(2:5) 1\n"
        "        CallArg@(3:9) x\n"
        "            Number@(3:9) 2\n"
        "    Identifier@(5:1) a"
    ));
}

TEST(dolang2, parser_callNested) {
    EXPECT(parsesAs("f(g(1))",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f\n"
        "        CallArg@(1:4)\n"
        "            Call@(1:4)\n"
        "                Identifier@(1:3) g\n"
        "                CallArg@(1:5)\n"
        "                    Number@(1:5) 1"
    ));
}

TEST(dolang2, parser_callPostfixChain) {
    EXPECT(parsesAs("a.b(1)[2].c()",
        "Block@(1:1)\n"
        "    Call@(1:12)\n"
        "        Member@(1:11) c\n"
        "            BinaryOp@(1:7) [\n"
        "                Call@(1:4)\n"
        "                    Member@(1:3) b\n"
        "                        Identifier@(1:1) a\n"
        "                    CallArg@(1:5)\n"
        "                        Number@(1:5) 1\n"
        "                Number@(1:8) 2"
    ));
}

TEST(dolang2, parser_callInExpression) {
    EXPECT(parsesAs("f(1) + g()",
        "Block@(1:1)\n"
        "    BinaryOp@(1:6) +\n"
        "        Call@(1:2)\n"
        "            Identifier@(1:1) f\n"
        "            CallArg@(1:3)\n"
        "                Number@(1:3) 1\n"
        "        Call@(1:9)\n"
        "            Identifier@(1:8) g"
    ));
}

TEST(dolang2, parser_errorCallUnclosed) {
    EXPECT(failsWith("f(1", ast::Location{1, 4}, "Expected ), got EOF"));
}

TEST(dolang2, parser_errorCallArgNameNotIdentifier) {
    EXPECT(failsWith("f(1 = 2)", ast::Location{1, 3}, "Expected simple identifier"));
    EXPECT(failsWith("f(a.b = 2)", ast::Location{1, 3}, "Expected simple identifier"));
}

TEST(dolang2, parser_errorCallArgNameKeyword) {
    EXPECT(failsWith("f(true = 1)", ast::Location{1, 3}, "Expected simple identifier"));
    EXPECT(failsWith("f((x) = 1)", ast::Location{1, 3}, "Expected simple identifier"));
}

// orelse

TEST(dolang2, parser_orElse) {
    // the right hand side takes everything
    EXPECT(parsesAs("f() orelse 1 + 2",
        "Block@(1:1)\n"
        "    OrElse@(1:5)\n"
        "        Call@(1:2)\n"
        "            Identifier@(1:1) f\n"
        "        BinaryOp@(1:14) +\n"
        "            Number@(1:12) 1\n"
        "            Number@(1:16) 2"
    ));
}

TEST(dolang2, parser_orElseChain) {
    EXPECT(parsesAs("f() orelse g() orelse 1",
        "Block@(1:1)\n"
        "    OrElse@(1:5)\n"
        "        Call@(1:2)\n"
        "            Identifier@(1:1) f\n"
        "        OrElse@(1:16)\n"
        "            Call@(1:13)\n"
        "                Identifier@(1:12) g\n"
        "            Number@(1:23) 1"
    ));
}

TEST(dolang2, parser_orElseControlFlow) {
    EXPECT(parsesAs("f() orelse return\nf() orelse return 1\nf() orelse break\nf() orelse continue",
        "Block@(1:1)\n"
        "    OrElse@(1:5)\n"
        "        Call@(1:2)\n"
        "            Identifier@(1:1) f\n"
        "        Return@(1:12)\n"
        "            null\n"
        "    OrElse@(2:5)\n"
        "        Call@(2:2)\n"
        "            Identifier@(2:1) f\n"
        "        Return@(2:12)\n"
        "            Number@(2:19) 1\n"
        "    OrElse@(3:5)\n"
        "        Call@(3:2)\n"
        "            Identifier@(3:1) f\n"
        "        Break@(3:12)\n"
        "    OrElse@(4:5)\n"
        "        Call@(4:2)\n"
        "            Identifier@(4:1) f\n"
        "        Continue@(4:12)"
    ));
}

TEST(dolang2, parser_errorOrElseWithoutCall) {
    EXPECT(failsWith("a orelse 1", ast::Location{1, 3}, "Expected end of line, got orelse"));
    EXPECT(failsWith("a[0] orelse 1", ast::Location{1, 6}, "Expected end of line, got orelse"));
}

// if expression

TEST(dolang2, parser_ifExpr) {
    EXPECT(parsesAs("x = if a < 1 then b else c + 2",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        If@(1:5)\n"
        "            BinaryOp@(1:10) <\n"
        "                Identifier@(1:8) a\n"
        "                Number@(1:12) 1\n"
        "            Identifier@(1:19) b\n"
        "            BinaryOp@(1:28) +\n"
        "                Identifier@(1:26) c\n"
        "                Number@(1:30) 2"
    ));
}

TEST(dolang2, parser_ifExprElseIf) {
    EXPECT(parsesAs("if a then 1 else if b then 2 else 3",
        "Block@(1:1)\n"
        "    If@(1:1)\n"
        "        Identifier@(1:4) a\n"
        "        Number@(1:11) 1\n"
        "        If@(1:18)\n"
        "            Identifier@(1:21) b\n"
        "            Number@(1:28) 2\n"
        "            Number@(1:35) 3"
    ));
}

TEST(dolang2, parser_ifExprMultiLine) {
    EXPECT(parsesAs("if a then\n    1\nelse\n    2\nb",
        "Block@(1:1)\n"
        "    If@(1:1)\n"
        "        Identifier@(1:4) a\n"
        "        Number@(2:5) 1\n"
        "        Number@(4:5) 2\n"
        "    Identifier@(5:1) b"
    ));
}

TEST(dolang2, parser_errorIfExprMissingThen) {
    EXPECT(failsWith("if a 1 else 2", ast::Location{1, 6}, "Expected then, got Number"));
}

TEST(dolang2, parser_errorIfExprMissingElse) {
    EXPECT(failsWith("if a then 1", ast::Location{1, 12}, "Expected else, got EOF"));
}


// functions

TEST(dolang2, parser_function) {
    // no arguments and no return type
    EXPECT(parsesAs("fun foo()\n    a",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Identifier@(2:5) a"
    ));
}

TEST(dolang2, parser_functionArgs) {
    EXPECT(parsesAs("fun inc(x : num, by : num = 1) -> num\n    return x + by",
        "Block@(1:1)\n"
        "    Function@(1:1) inc\n"
        "        Arg@(1:9) x\n"
        "            Identifier@(1:13) num\n"
        "            null\n"
        "        Arg@(1:18) by\n"
        "            Identifier@(1:23) num\n"
        "            Number@(1:29) 1\n"
        "        Identifier@(1:35) num\n"
        "        Block@(2:5)\n"
        "            Return@(2:5)\n"
        "                BinaryOp@(2:14) +\n"
        "                    Identifier@(2:12) x\n"
        "                    Identifier@(2:16) by"
    ));
}

TEST(dolang2, parser_functionArgsMultiLine) {
    char const * expected =
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        Arg@(2:5) a\n"
        "            Identifier@(2:9) num\n"
        "            null\n"
        "        Arg@(3:5) b\n"
        "            Identifier@(3:9) text\n"
        "            null\n"
        "        Identifier@(4:6) num\n"
        "        Block@(5:5)\n"
        "            Identifier@(5:5) c";
    EXPECT(parsesAs("fun foo(\n    a : num,\n    b : text\n) -> num\n    c", expected));
    EXPECT(parsesAs("fun foo(\n    a : num\n    b : text\n) -> num\n    c", expected));
}

TEST(dolang2, parser_functionOptionalReturn) {
    EXPECT(parsesAs("fun foo() -> optional [num]\n    return none",
        "Block@(1:1)\n"
        "    Function@(1:1) foo optional\n"
        "        ArrayType@(1:23)\n"
        "            Identifier@(1:24) num\n"
        "        Block@(2:5)\n"
        "            Return@(2:5)\n"
        "                Identifier@(2:12) none"
    ));
}

TEST(dolang2, parser_functionBodyStatements) {
    // the declaration after the body belongs to the top level again
    EXPECT(parsesAs("fun foo()\n    let a = 1\n    a = 2\n\n    return\nuse bar",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) a\n"
        "                null\n"
        "                Number@(2:13) 1\n"
        "            BinaryOp@(3:7) =\n"
        "                Identifier@(3:5) a\n"
        "                Number@(3:9) 2\n"
        "            Return@(5:5)\n"
        "                null\n"
        "    UseDecl@(6:1) bar"
    ));
}

TEST(dolang2, parser_method) {
    // object type name comes first, then the method name
    EXPECT(parsesAs("fun Point.move(by : Point)\n    a",
        "Block@(1:1)\n"
        "    Method@(1:1) Point.move\n"
        "        Arg@(1:16) by\n"
        "            Identifier@(1:21) Point\n"
        "            null\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Identifier@(2:5) a"
    ));
}

TEST(dolang2, parser_errorFunctionMissingBody) {
    EXPECT(failsWith("fun foo()", ast::Location{1, 10}, "Expected Indent, got EOF"));
    EXPECT(failsWith("fun foo()\na", ast::Location{2, 1}, "Expected Indent, got Newline"));
    // the body must start on its own line
    EXPECT(failsWith("fun foo() a", ast::Location{1, 11}, "Expected Indent, got Identifier"));
}

TEST(dolang2, parser_errorFunctionSignature) {
    EXPECT(failsWith("fun ()\n    a", ast::Location{1, 5}, "Expected Identifier, got ("));
    EXPECT(failsWith("fun foo\n    a", ast::Location{2, 5}, "Expected (, got Identifier"));
    EXPECT(failsWith("fun Point.(x : num)\n    a", ast::Location{1, 11}, "Expected Identifier, got ("));
    EXPECT(failsWith("fun foo(a : num\n    a", ast::Location{2, 5}, "Expected ), got Identifier"));
    EXPECT(failsWith("fun foo() ->\n    a b", ast::Location{2, 7}, "Expected Indent, got Identifier"));
}

TEST(dolang2, parser_errorFunctionArgPattern) {
    // patterns are only allowed in lambdas
    EXPECT(failsWith("fun foo(a is 1)\n    a", ast::Location{1, 11}, "Expected ), got is"));
}

// lambdas

TEST(dolang2, parser_lambdaImplicitSignature) {
    EXPECT(parsesAs("x = fun\n    return 1",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        Lambda@(1:5) implicit\n"
        "            null\n"
        "            Block@(2:5)\n"
        "                Return@(2:5)\n"
        "                    Number@(2:12) 1"
    ));
}

TEST(dolang2, parser_lambdaEmptySignature) {
    // not the same as the implicit signature
    EXPECT(parsesAs("x = fun()\n    a",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        Lambda@(1:5)\n"
        "            null\n"
        "            Block@(2:5)\n"
        "                Identifier@(2:5) a"
    ));
}

TEST(dolang2, parser_lambdaArgs) {
    // types are optional, the second child of the argument is the pattern
    // TODO test patterns when PATTERN is implemented
    EXPECT(parsesAs("x += fun(a, b : num) -> optional num\n    a",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) +=\n"
        "        Identifier@(1:1) x\n"
        "        Lambda@(1:6) optional\n"
        "            LambdaArg@(1:10) a\n"
        "                null\n"
        "                null\n"
        "            LambdaArg@(1:13) b\n"
        "                Identifier@(1:17) num\n"
        "                null\n"
        "            Identifier@(1:34) num\n"
        "            Block@(2:5)\n"
        "                Identifier@(2:5) a"
    ));
}

TEST(dolang2, parser_lambdaInDeclarations) {
    EXPECT(parsesAs("global f = fun(a : num)\n    a\nuse bar",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        null\n"
        "        Lambda@(1:12)\n"
        "            LambdaArg@(1:16) a\n"
        "                Identifier@(1:20) num\n"
        "                null\n"
        "            null\n"
        "            Block@(2:5)\n"
        "                Identifier@(2:5) a\n"
        "    UseDecl@(3:1) bar"
    ));
}

TEST(dolang2, parser_lambdaNested) {
    // both blocks end at the same line
    EXPECT(parsesAs("fun foo()\n    let f = fun\n        a\n    b",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) f\n"
        "                null\n"
        "                Lambda@(2:13) implicit\n"
        "                    null\n"
        "                    Block@(3:9)\n"
        "                        Identifier@(3:9) a\n"
        "            Identifier@(4:5) b"
    ));
}

TEST(dolang2, parser_lambdaAsCallArg) {
    // the end of the body also separates the arguments
    EXPECT(parsesAs("f(\n    fun(x)\n        a\n    1\n)\nb",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f\n"
        "        CallArg@(2:5)\n"
        "            Lambda@(2:5)\n"
        "                LambdaArg@(2:9) x\n"
        "                    null\n"
        "                    null\n"
        "                null\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) a\n"
        "        CallArg@(4:5)\n"
        "            Number@(4:5) 1\n"
        "    Identifier@(6:1) b"
    ));
}

TEST(dolang2, parser_errorLambdaMissingBody) {
    EXPECT(failsWith("x = fun", ast::Location{1, 8}, "Expected Indent, got EOF"));
    EXPECT(failsWith("x = fun()\na", ast::Location{2, 1}, "Expected Indent, got Newline"));
    EXPECT(failsWith("x = fun a", ast::Location{1, 9}, "Expected Indent, got Identifier"));
}

TEST(dolang2, parser_errorLambdaDefaultValue) {
    // lambda arguments cannot have default values
    EXPECT(failsWith("x = fun(a = 1)\n    a", ast::Location{1, 11}, "Expected ), got ="));
    EXPECT(failsWith("x = fun(a : num = 1)\n    a", ast::Location{1, 17}, "Expected ), got ="));
}

// loops

TEST(dolang2, parser_while) {
    EXPECT(parsesAs("fun foo()\n    while a < 1 do\n        break\n    b",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            While@(2:5)\n"
        "                BinaryOp@(2:13) <\n"
        "                    Identifier@(2:11) a\n"
        "                    Number@(2:15) 1\n"
        "                Block@(3:9)\n"
        "                    Break@(3:9)\n"
        "            Identifier@(4:5) b"
    ));
}

TEST(dolang2, parser_for) {
    // the children are the variables, the container, the step and the body
    EXPECT(parsesAs("fun foo()\n    for i in xs do\n        i\n    b",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            For@(2:5)\n"
        "                Identifier@(2:9) i\n"
        "                null\n"
        "                Identifier@(2:14) xs\n"
        "                null\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) i\n"
        "            Identifier@(4:5) b"
    ));
}

TEST(dolang2, parser_forTwoVariablesAndStep) {
    EXPECT(parsesAs("fun foo()\n    for v, k in m step 2 do\n        v",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            For@(2:5)\n"
        "                Identifier@(2:9) v\n"
        "                Identifier@(2:12) k\n"
        "                Identifier@(2:17) m\n"
        "                Number@(2:24) 2\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) v"
    ));
}

TEST(dolang2, parser_errorLoopMissingDo) {
    EXPECT(failsWith("fun foo()\n    while a\n        b", ast::Location{3, 9}, "Expected do, got Identifier"));
    EXPECT(failsWith("fun foo()\n    for i in a\n        b", ast::Location{3, 9}, "Expected do, got Identifier"));
}

// type constructors

TEST(dolang2, parser_typeConstructor) {
    // the children are the parent type, the constructor and the fields
    EXPECT(parsesAs("type P = (\n    x : num\n    constructor = fun\n        a\n)\nuse bar",
        "Block@(1:1)\n"
        "    TypeDecl@(1:6) P\n"
        "        null\n"
        "        Lambda@(3:19) implicit\n"
        "            null\n"
        "            Block@(4:9)\n"
        "                Identifier@(4:9) a\n"
        "        TypeField@(2:5) x\n"
        "            Identifier@(2:9) num\n"
        "            null\n"
        "    UseDecl@(6:1) bar"
    ));
}

TEST(dolang2, parser_errorTypeConstructorNotLast) {
    EXPECT(failsWith("type P = (\n    constructor = fun\n        a\n    x = 1\n)", ast::Location{4, 5}, "Constructor must be last in the type declaration"));
}

TEST(dolang2, parser_errorTypeConstructor) {
    EXPECT(failsWith("type P = (\n    constructor fun\n        a\n)", ast::Location{2, 17}, "Expected =, got fun"));
    EXPECT(failsWith("type P = (\n    constructor = 1\n)", ast::Location{2, 19}, "Expected fun, got Number"));
    EXPECT(failsWith("type P = (\n    constructor = fun\n        a\n    constructor = fun\n        b\n)", ast::Location{4, 5}, "Type can only have one constructor"));
}

// tuple types

TEST(dolang2, parser_tupleType) {
    EXPECT(parsesAs("global t : (a : num, b : Point)",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) t\n"
        "        TupleType@(1:12)\n"
        "            TupleFieldType@(1:13) a\n"
        "                Identifier@(1:17) num\n"
        "            TupleFieldType@(1:22) b\n"
        "                Identifier@(1:26) Point\n"
        "        null"
    ));
}

TEST(dolang2, parser_tupleTypeTrailingComma) {
    EXPECT(parsesAs("global t : (a : num,)",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) t\n"
        "        TupleType@(1:12)\n"
        "            TupleFieldType@(1:13) a\n"
        "                Identifier@(1:17) num\n"
        "        null"
    ));
}

TEST(dolang2, parser_tupleTypeMultiLine) {
    // commas are optional at the end of line
    char const * expected =
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) t\n"
        "        TupleType@(1:12)\n"
        "            TupleFieldType@(2:5) a\n"
        "                Identifier@(2:9) num\n"
        "            TupleFieldType@(3:5) b\n"
        "                Identifier@(3:9) text\n"
        "        null\n"
        "    UseDecl@(5:1) bar";
    EXPECT(parsesAs("global t : (\n    a : num,\n    b : text,\n)\nuse bar", expected));
    EXPECT(parsesAs("global t : (\n    a : num\n    b : text\n)\nuse bar", expected));
}

TEST(dolang2, parser_tupleTypeNested) {
    // any type can be a field type and tuples can be part of other types
    EXPECT(parsesAs("global t : [(a : (b : num), c : {num -> (d : bool)})]",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) t\n"
        "        ArrayType@(1:12)\n"
        "            TupleType@(1:13)\n"
        "                TupleFieldType@(1:14) a\n"
        "                    TupleType@(1:18)\n"
        "                        TupleFieldType@(1:19) b\n"
        "                            Identifier@(1:23) num\n"
        "                TupleFieldType@(1:29) c\n"
        "                    MapType@(1:33)\n"
        "                        Identifier@(1:34) num\n"
        "                        TupleType@(1:41)\n"
        "                            TupleFieldType@(1:42) d\n"
        "                                Identifier@(1:46) bool\n"
        "        null"
    ));
}

TEST(dolang2, parser_tupleTypeWithValue) {
    EXPECT(parsesAs("global t : (a : num) = (a = 1)",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) t\n"
        "        TupleType@(1:12)\n"
        "            TupleFieldType@(1:13) a\n"
        "                Identifier@(1:17) num\n"
        "        TupleLiteral@(1:25)\n"
        "            TupleItem@(1:25) a\n"
        "                Number@(1:29) 1"
    ));
}

TEST(dolang2, parser_tupleTypeInSignature) {
    EXPECT(parsesAs("fun foo(p : (a : num)) -> (b : num)\n    p",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        Arg@(1:9) p\n"
        "            TupleType@(1:13)\n"
        "                TupleFieldType@(1:14) a\n"
        "                    Identifier@(1:18) num\n"
        "            null\n"
        "        TupleType@(1:27)\n"
        "            TupleFieldType@(1:28) b\n"
        "                Identifier@(1:32) num\n"
        "        Block@(2:5)\n"
        "            Identifier@(2:5) p"
    ));
}

TEST(dolang2, parser_errorTupleTypeMissingFieldType) {
    // field types are mandatory
    EXPECT(failsWith("global t : (a)", ast::Location{1, 14}, "Expected :, got )"));
    EXPECT(failsWith("global t : (a : num, b)", ast::Location{1, 23}, "Expected :, got )"));
    EXPECT(failsWith("global t : (a :)", ast::Location{1, 16}, "Expected type, got )"));
}

TEST(dolang2, parser_errorTupleTypeMissingFieldName) {
    EXPECT(failsWith("global t : (num, text)", ast::Location{1, 13}, "Expected Identifier, got num"));
}

TEST(dolang2, parser_errorTupleTypeDefaultValue) {
    // only object fields can have default values
    EXPECT(failsWith("global t : (a : num = 1)", ast::Location{1, 21}, "Expected ), got ="));
}

TEST(dolang2, parser_errorTupleTypeSeparators) {
    EXPECT(failsWith("global t : (a : num b : num)", ast::Location{1, 21}, "Expected ), got Identifier"));
    EXPECT(failsWith("global t : (a : num", ast::Location{1, 20}, "Expected ), got EOF"));
}

TEST(dolang2, parser_errorTupleTypeEmpty) {
    EXPECT(failsWith("global t : ()", ast::Location{1, 13}, "Tuple must have at least one field"));
    EXPECT(failsWith("global t : (\n)", ast::Location{2, 1}, "Tuple must have at least one field"));
}
