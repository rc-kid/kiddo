#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/ast_parser.h>

using namespace kiddo;
using namespace kiddo::dolang;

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

TEST(dolang, parser_empty) {
    EXPECT(parsesAs("", 
        "Block@(1:1)"
    ));
}

TEST(dolang, parser_use) {
    EXPECT(parsesAs("use foo", 
        "Block@(1:1)\n"
        "    UseDecl@(1:1) foo"
    ));
}

TEST(dolang, parser_multipleDeclarations) {
    EXPECT(parsesAs("use foo\nuse bar\nglobal x : num", 
        "Block@(1:1)\n"
        "    UseDecl@(1:1) foo\n"
        "    UseDecl@(2:1) bar\n"
        "    GlobalDecl@(3:8) x\n"
        "        Identifier@(3:12) num\n"
        "        null"
    ));
}

TEST(dolang, parser_globalPodType) {
    EXPECT(parsesAs("global x : int", 
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) x\n"
        "        Identifier@(1:12) int\n"
        "        null"
    ));
}

TEST(dolang, parser_constUserType) {
    EXPECT(parsesAs("const p : Point", 
        "Block@(1:1)\n"
        "    ConstDecl@(1:7) p\n"
        "        Identifier@(1:11) Point\n"
        "        null"
    ));
}

TEST(dolang, parser_arrayType) {
    EXPECT(parsesAs("global xs : [[text]]", 
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) xs\n"
        "        ArrayType@(1:13)\n"
        "            ArrayType@(1:14)\n"
        "                Identifier@(1:15) text\n"
        "        null"
    ));
}

TEST(dolang, parser_mapType) {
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

TEST(dolang, parser_errorMissingName) {
    EXPECT(failsWith("use 42", ast::Location{1, 5}, "Expected Identifier, got Number"));
}

TEST(dolang, parser_errorMissingType) {
    EXPECT(failsWith("global x :", ast::Location{1, 11}, "Expected type, got EOF"));
}

TEST(dolang, parser_errorMapKeyNotPod) {
    EXPECT(failsWith("global m : {[int] -> num}", ast::Location{1, 13}, "Expected POD type, got ["));
}

TEST(dolang, parser_errorUnclosedArray) {
    EXPECT(failsWith("global xs : [num", ast::Location{1, 17}, "Expected ], got EOF"));
}

// expressions

TEST(dolang, parser_exprNumber) {
    EXPECT(parsesAs("42",
        "Block@(1:1)\n"
        "    Number@(1:1) 42"
    ));
}

TEST(dolang, parser_exprIdentifier) {
    EXPECT(parsesAs("x",
        "Block@(1:1)\n"
        "    Identifier@(1:1) x"
    ));
}

TEST(dolang, parser_exprKeywordPrimaries) {
    EXPECT(parsesAs("true\nfalse\nnone\nself",
        "Block@(1:1)\n"
        "    Boolean@(1:1) true\n"
        "    Boolean@(2:1) false\n"
        "    Identifier@(3:1) none\n"
        "    Identifier@(4:1) self"
    ));
}

TEST(dolang, parser_exprText) {
    EXPECT(parsesAs("\"hello\"",
        "Block@(1:1)\n"
        "    Text@(1:1) hello"
    ));
}

TEST(dolang, parser_exprAdd) {
    EXPECT(parsesAs("1 + 2",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) +\n"
        "        Number@(1:1) 1\n"
        "        Number@(1:5) 2"
    ));
}

TEST(dolang, parser_exprMulOverAdd) {
    EXPECT(parsesAs("1 + 2 * 3",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) +\n"
        "        Number@(1:1) 1\n"
        "        BinaryOp@(1:7) *\n"
        "            Number@(1:5) 2\n"
        "            Number@(1:9) 3"
    ));
}

TEST(dolang, parser_exprLeftAssociative) {
    EXPECT(parsesAs("a - b - c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:7) -\n"
        "        BinaryOp@(1:3) -\n"
        "            Identifier@(1:1) a\n"
        "            Identifier@(1:5) b\n"
        "        Identifier@(1:9) c"
    ));
}

TEST(dolang, parser_exprDivMod) {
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

TEST(dolang, parser_exprUnaryMinus) {
    EXPECT(parsesAs("-a * b",
        "Block@(1:1)\n"
        "    BinaryOp@(1:4) *\n"
        "        UnaryOp@(1:1) -\n"
        "            Identifier@(1:2) a\n"
        "        Identifier@(1:6) b"
    ));
}

TEST(dolang, parser_exprUnaryNested) {
    EXPECT(parsesAs("- clone x",
        "Block@(1:1)\n"
        "    UnaryOp@(1:1) -\n"
        "        UnaryOp@(1:3) clone\n"
        "            Identifier@(1:9) x"
    ));
}

TEST(dolang, parser_exprComparison) {
    EXPECT(parsesAs("a + 1 < b",
        "Block@(1:1)\n"
        "    BinaryOp@(1:7) <\n"
        "        BinaryOp@(1:3) +\n"
        "            Identifier@(1:1) a\n"
        "            Number@(1:5) 1\n"
        "        Identifier@(1:9) b"
    ));
}

TEST(dolang, parser_exprEqualityOverComparison) {
    EXPECT(parsesAs("a < b == c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:7) ==\n"
        "        BinaryOp@(1:3) <\n"
        "            Identifier@(1:1) a\n"
        "            Identifier@(1:5) b\n"
        "        Identifier@(1:10) c"
    ));
}

TEST(dolang, parser_exprEqualityChain) {
    EXPECT(parsesAs("a != b != c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:8) !=\n"
        "        BinaryOp@(1:3) !=\n"
        "            Identifier@(1:1) a\n"
        "            Identifier@(1:6) b\n"
        "        Identifier@(1:11) c"
    ));
}

TEST(dolang, parser_exprNotOverEquality) {
    EXPECT(parsesAs("not a == b",
        "Block@(1:1)\n"
        "    UnaryOp@(1:1) not\n"
        "        BinaryOp@(1:7) ==\n"
        "            Identifier@(1:5) a\n"
        "            Identifier@(1:10) b"
    ));
}

TEST(dolang, parser_exprLogical) {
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

TEST(dolang, parser_exprAndOverOr) {
    EXPECT(parsesAs("a or b and c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:3) or\n"
        "        Identifier@(1:1) a\n"
        "        BinaryOp@(1:8) and\n"
        "            Identifier@(1:6) b\n"
        "            Identifier@(1:12) c"
    ));
}

TEST(dolang, parser_exprMember) {
    EXPECT(parsesAs("a.b",
        "Block@(1:1)\n"
        "    Member@(1:3) b\n"
        "        Identifier@(1:1) a"
    ));
}

TEST(dolang, parser_exprMemberChain) {
    EXPECT(parsesAs("a.b.c",
        "Block@(1:1)\n"
        "    Member@(1:5) c\n"
        "        Member@(1:3) b\n"
        "            Identifier@(1:1) a"
    ));
}

TEST(dolang, parser_exprIndex) {
    EXPECT(parsesAs("a[i + 1]",
        "Block@(1:1)\n"
        "    BinaryOp@(1:2) [\n"
        "        Identifier@(1:1) a\n"
        "        BinaryOp@(1:5) +\n"
        "            Identifier@(1:3) i\n"
        "            Number@(1:7) 1"
    ));
}

TEST(dolang, parser_exprIndexOverUnary) {
    EXPECT(parsesAs("-a[0]",
        "Block@(1:1)\n"
        "    UnaryOp@(1:1) -\n"
        "        BinaryOp@(1:3) [\n"
        "            Identifier@(1:2) a\n"
        "            Number@(1:4) 0"
    ));
}

TEST(dolang, parser_assignment) {
    EXPECT(parsesAs("x = 1 + 2",
        "Block@(1:1)\n"
        "    Assign@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(1:7) +\n"
        "            Number@(1:5) 1\n"
        "            Number@(1:9) 2"
    ));
}

TEST(dolang, parser_compoundAssignment) {
    EXPECT(parsesAs("x += 1\ny -= 2\nz *= 3\nw /= 4",
        "Block@(1:1)\n"
        "    Assign@(1:3) +=\n"
        "        Identifier@(1:1) x\n"
        "        Number@(1:6) 1\n"
        "    Assign@(2:3) -=\n"
        "        Identifier@(2:1) y\n"
        "        Number@(2:6) 2\n"
        "    Assign@(3:3) *=\n"
        "        Identifier@(3:1) z\n"
        "        Number@(3:6) 3\n"
        "    Assign@(4:3) /=\n"
        "        Identifier@(4:1) w\n"
        "        Number@(4:6) 4"
    ));
}

TEST(dolang, parser_globalWithValue) {
    EXPECT(parsesAs("global x : num = 1",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) x\n"
        "        Identifier@(1:12) num\n"
        "        Number@(1:18) 1"
    ));
}

TEST(dolang, parser_constWithoutType) {
    EXPECT(parsesAs("const y = a * 2",
        "Block@(1:1)\n"
        "    ConstDecl@(1:7) y\n"
        "        null\n"
        "        BinaryOp@(1:13) *\n"
        "            Identifier@(1:11) a\n"
        "            Number@(1:15) 2"
    ));
}

TEST(dolang, parser_errorMissingOperand) {
    EXPECT(failsWith("1 +", ast::Location{1, 4}, "Expected primary expression, got EOF"));
}

TEST(dolang, parser_errorUnclosedIndex) {
    EXPECT(failsWith("a[1", ast::Location{1, 4}, "Expected ], got EOF"));
}

TEST(dolang, parser_errorMemberNotIdentifier) {
    EXPECT(failsWith("a.1", ast::Location{1, 3}, "Expected Identifier, got Number"));
}

TEST(dolang, parser_errorMixedEqualityChain) {
    // the grammar says mixing == and != in a single chain is an error
    EXPECT(failsWith("a == b != c", ast::Location{1, 8}, "Expected end of line, got !="));
}

TEST(dolang, parser_errorTrailingTokens) {
    // two expressions on one line are not a valid statement
    EXPECT(failsWith("a b", ast::Location{1, 3}, "Expected end of line, got Identifier"));
}

TEST(dolang, parser_errorChainedAssignment) {
    // assignments cannot be chained
    EXPECT(failsWith("a = b = c", ast::Location{1, 7}, "Expected end of line, got ="));
}


// parentheses

TEST(dolang, parser_exprParen) {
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

TEST(dolang, parser_exprParenNested) {
    EXPECT(parsesAs("((x)).a",
        "Block@(1:1)\n"
        "    Member@(1:7) a\n"
        "        Identifier@(1:3) x"
    ));
}

TEST(dolang, parser_exprParenMultiLine) {
    EXPECT(parsesAs("(\n    a +\n    b\n)\nc",
        "Block@(1:1)\n"
        "    BinaryOp@(2:7) +\n"
        "        Identifier@(2:5) a\n"
        "        Identifier@(3:5) b\n"
        "    Identifier@(5:1) c"
    ));
}

TEST(dolang, parser_errorUnclosedParen) {
    EXPECT(failsWith("(1", ast::Location{1, 3}, "Expected ')' or '=', got EOF"));
}

TEST(dolang, parser_errorEmptyParen) {
    // there are no empty tuples
    EXPECT(failsWith("()", ast::Location{1, 2}, "Tuple must have at least one field"));
    EXPECT(failsWith("x = (\n)", ast::Location{2, 1}, "Tuple must have at least one field"));
}

// tuple literals

TEST(dolang, parser_tupleSingle) {
    EXPECT(parsesAs("(x = 1)",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            Number@(1:6) 1"
    ));
}

TEST(dolang, parser_tupleMultiple) {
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

TEST(dolang, parser_tupleTrailingComma) {
    EXPECT(parsesAs("(x = 1,)",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            Number@(1:6) 1"
    ));
}

TEST(dolang, parser_tupleMultiLine) {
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

TEST(dolang, parser_tupleNested) {
    EXPECT(parsesAs("(x = (y = 1))",
        "Block@(1:1)\n"
        "    TupleLiteral@(1:2)\n"
        "        TupleItem@(1:2) x\n"
        "            TupleLiteral@(1:7)\n"
        "                TupleItem@(1:7) y\n"
        "                    Number@(1:11) 1"
    ));
}

TEST(dolang, parser_errorTupleUnclosed) {
    EXPECT(failsWith("(x = 1", ast::Location{1, 7}, "Expected ',' or ')', got EOF"));
}

TEST(dolang, parser_errorTupleMissingComma) {
    // the comma can only be omitted at the end of line
    EXPECT(failsWith("(x = 1 y = 2)", ast::Location{1, 8}, "Expected ',' or ')', got Identifier"));
    EXPECT(failsWith("(x = 1, y = 2 z = 3)", ast::Location{1, 15}, "Expected ), got Identifier"));
}

TEST(dolang, parser_errorTupleFieldWithoutName) {
    EXPECT(failsWith("(x = 1, 2)", ast::Location{1, 9}, "Expected Identifier, got Number"));
}

TEST(dolang, parser_errorTupleFieldNotIdentifier) {
    EXPECT(failsWith("(1 = 2)", ast::Location{1, 2}, "Expected simple identifier"));
    EXPECT(failsWith("(a.b = 2)", ast::Location{1, 2}, "Expected simple identifier"));
}

TEST(dolang, parser_errorTupleFieldKeyword) {
    // keyword primaries are identifier nodes too, but they are not valid names
    EXPECT(failsWith("(true = 1)", ast::Location{1, 2}, "Expected simple identifier"));
}

TEST(dolang, parser_errorTupleFieldParenthesized) {
    // the inner parentheses leave just the identifier node
    EXPECT(failsWith("((x) = 1)", ast::Location{1, 2}, "Expected simple identifier"));
}

// array literals

TEST(dolang, parser_arrayEmpty) {
    EXPECT(parsesAs("[]",
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)"
    ));
}

TEST(dolang, parser_arrayElements) {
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

TEST(dolang, parser_arrayTrailingComma) {
    EXPECT(parsesAs("[1, 2,]",
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)\n"
        "        Number@(1:2) 1\n"
        "        Number@(1:5) 2"
    ));
}

TEST(dolang, parser_arrayMultiLine) {
    char const * expected = 
        "Block@(1:1)\n"
        "    ArrayLiteral@(1:1)\n"
        "        Number@(2:5) 1\n"
        "        Number@(3:5) 2\n"
        "    Identifier@(5:1) a";
    EXPECT(parsesAs("[\n    1,\n    2,\n]\na", expected));
    EXPECT(parsesAs("[\n    1\n    2\n]\na", expected));
}

TEST(dolang, parser_arrayIndexed) {
    // the first bracket is a literal, the second one the index operator
    EXPECT(parsesAs("[1][0]",
        "Block@(1:1)\n"
        "    BinaryOp@(1:4) [\n"
        "        ArrayLiteral@(1:1)\n"
        "            Number@(1:2) 1\n"
        "        Number@(1:5) 0"
    ));
}

TEST(dolang, parser_errorArrayUnclosed) {
    EXPECT(failsWith("[1, 2", ast::Location{1, 6}, "Expected ], got EOF"));
}

TEST(dolang, parser_errorArrayMissingComma) {
    EXPECT(failsWith("[1 2]", ast::Location{1, 4}, "Expected ], got Number"));
}

TEST(dolang, parser_errorArrayOnlyComma) {
    EXPECT(failsWith("[,]", ast::Location{1, 2}, "Expected primary expression, got ,"));
}

// map literals

TEST(dolang, parser_mapEmpty) {
    EXPECT(parsesAs("{}",
        "Block@(1:1)\n"
        "    MapLiteral@(1:1)"
    ));
}

TEST(dolang, parser_mapItems) {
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

TEST(dolang, parser_mapMultiLine) {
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

TEST(dolang, parser_errorMapMissingArrow) {
    EXPECT(failsWith("{1, 2}", ast::Location{1, 3}, "Expected ->, got ,"));
}

TEST(dolang, parser_errorMapMissingValue) {
    EXPECT(failsWith("{1 ->}", ast::Location{1, 6}, "Expected primary expression, got }"));
}

TEST(dolang, parser_errorMapUnclosed) {
    EXPECT(failsWith("{1 -> 2", ast::Location{1, 8}, "Expected }, got EOF"));
}

// calls

TEST(dolang, parser_callNoArgs) {
    EXPECT(parsesAs("f()",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f"
    ));
}

TEST(dolang, parser_callArgs) {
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

TEST(dolang, parser_callNamedArgs) {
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

TEST(dolang, parser_callMultiLine) {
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

TEST(dolang, parser_callNested) {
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

TEST(dolang, parser_callPostfixChain) {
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

TEST(dolang, parser_callInExpression) {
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

TEST(dolang, parser_errorCallUnclosed) {
    EXPECT(failsWith("f(1", ast::Location{1, 4}, "Expected ), got EOF"));
}

TEST(dolang, parser_errorCallArgNameNotIdentifier) {
    EXPECT(failsWith("f(1 = 2)", ast::Location{1, 3}, "Expected simple identifier"));
    EXPECT(failsWith("f(a.b = 2)", ast::Location{1, 3}, "Expected simple identifier"));
}

TEST(dolang, parser_errorCallArgNameKeyword) {
    EXPECT(failsWith("f(true = 1)", ast::Location{1, 3}, "Expected simple identifier"));
    EXPECT(failsWith("f((x) = 1)", ast::Location{1, 3}, "Expected simple identifier"));
}

// orelse

TEST(dolang, parser_orElse) {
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

TEST(dolang, parser_orElseChain) {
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

TEST(dolang, parser_orElseIs) {
    // is is not part of the fallback, unless in parentheses
    EXPECT(parsesAs("f() orelse a is 1\nf() orelse (a is 1)",
        "Block@(1:1)\n"
        "    Is@(1:14)\n"
        "        OrElse@(1:5)\n"
        "            Call@(1:2)\n"
        "                Identifier@(1:1) f\n"
        "            Identifier@(1:12) a\n"
        "        Number@(1:17) 1\n"
        "    OrElse@(2:5)\n"
        "        Call@(2:2)\n"
        "            Identifier@(2:1) f\n"
        "        Is@(2:15)\n"
        "            Identifier@(2:13) a\n"
        "            Number@(2:18) 1"
    ));
}

TEST(dolang, parser_orElseControlFlow) {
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

TEST(dolang, parser_errorOrElseWithoutCall) {
    EXPECT(failsWith("a orelse 1", ast::Location{1, 3}, "Expected end of line, got orelse"));
    EXPECT(failsWith("a[0] orelse 1", ast::Location{1, 6}, "Expected end of line, got orelse"));
}

// if expression

TEST(dolang, parser_ifExpr) {
    EXPECT(parsesAs("x = if a < 1 then b else c + 2",
        "Block@(1:1)\n"
        "    Assign@(1:3) =\n"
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

TEST(dolang, parser_ifExprElseIf) {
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

TEST(dolang, parser_ifExprMultiLine) {
    EXPECT(parsesAs("if a then\n    1\nelse\n    2\nb",
        "Block@(1:1)\n"
        "    If@(1:1)\n"
        "        Identifier@(1:4) a\n"
        "        Number@(2:5) 1\n"
        "        Number@(4:5) 2\n"
        "    Identifier@(5:1) b"
    ));
}

TEST(dolang, parser_errorIfExprMissingThen) {
    EXPECT(failsWith("if a 1 else 2", ast::Location{1, 6}, "Expected then, got Number"));
}

TEST(dolang, parser_errorIfExprMissingElse) {
    EXPECT(failsWith("if a then 1", ast::Location{1, 12}, "Expected else, got EOF"));
}

// match expression

TEST(dolang, parser_matchExpr) {
    // the children are the value, the cases and the else case
    EXPECT(parsesAs("match x when is 1 then a is 2 or 3 then b + 1 else c",
        "Block@(1:1)\n"
        "    Match@(1:1)\n"
        "        Identifier@(1:7) x\n"
        "        MatchCase@(1:14)\n"
        "            Number@(1:17) 1\n"
        "            Identifier@(1:24) a\n"
        "        MatchCase@(1:26)\n"
        "            BinaryOp@(1:31) or\n"
        "                Number@(1:29) 2\n"
        "                Number@(1:34) 3\n"
        "            BinaryOp@(1:43) +\n"
        "                Identifier@(1:41) b\n"
        "                Number@(1:45) 1\n"
        "        Identifier@(1:52) c"
    ));
}

TEST(dolang, parser_matchExprMultiLine) {
    // line breaks are continuations
    EXPECT(parsesAs("a = match x when\n    is 1 then b\n    is 2 then\n        c\n    else d\ne",
        "Block@(1:1)\n"
        "    Assign@(1:3) =\n"
        "        Identifier@(1:1) a\n"
        "        Match@(1:5)\n"
        "            Identifier@(1:11) x\n"
        "            MatchCase@(2:5)\n"
        "                Number@(2:8) 1\n"
        "                Identifier@(2:15) b\n"
        "            MatchCase@(3:5)\n"
        "                Number@(3:8) 2\n"
        "                Identifier@(4:9) c\n"
        "            Identifier@(5:10) d\n"
        "    Identifier@(6:1) e"
    ));
}

TEST(dolang, parser_matchExprWithoutElse) {
    EXPECT(parsesAs("match x when is 1 then a",
        "Block@(1:1)\n"
        "    Match@(1:1)\n"
        "        Identifier@(1:7) x\n"
        "        MatchCase@(1:14)\n"
        "            Number@(1:17) 1\n"
        "            Identifier@(1:24) a\n"
        "        null"
    ));
}

TEST(dolang, parser_matchExprOnlyElse) {
    EXPECT(parsesAs("match x when else a",
        "Block@(1:1)\n"
        "    Match@(1:1)\n"
        "        Identifier@(1:7) x\n"
        "        Identifier@(1:19) a"
    ));
}

TEST(dolang, parser_matchExprIsInValue) {
    // is operator must be in parentheses in the case values, but not in the else value
    EXPECT(parsesAs("match x when is 1 then (a is 2) else b is 3",
        "Block@(1:1)\n"
        "    Match@(1:1)\n"
        "        Identifier@(1:7) x\n"
        "        MatchCase@(1:14)\n"
        "            Number@(1:17) 1\n"
        "            Is@(1:27)\n"
        "                Identifier@(1:25) a\n"
        "                Number@(1:30) 2\n"
        "        Is@(1:40)\n"
        "            Identifier@(1:38) b\n"
        "            Number@(1:43) 3"
    ));
}

TEST(dolang, parser_matchExprNested) {
    // without the parentheses the inner match would take the remaining cases
    EXPECT(parsesAs("match x when is 1 then (match y when is 2 then a) is 3 then b",
        "Block@(1:1)\n"
        "    Match@(1:1)\n"
        "        Identifier@(1:7) x\n"
        "        MatchCase@(1:14)\n"
        "            Number@(1:17) 1\n"
        "            Match@(1:25)\n"
        "                Identifier@(1:31) y\n"
        "                MatchCase@(1:38)\n"
        "                    Number@(1:41) 2\n"
        "                    Identifier@(1:48) a\n"
        "                null\n"
        "        MatchCase@(1:51)\n"
        "            Number@(1:54) 3\n"
        "            Identifier@(1:61) b\n"
        "        null"
    ));
}

TEST(dolang, parser_matchExprOrElse) {
    // the is after the fallback starts the next case
    EXPECT(parsesAs("match x when is 1 then f() orelse a is 2 then b",
        "Block@(1:1)\n"
        "    Match@(1:1)\n"
        "        Identifier@(1:7) x\n"
        "        MatchCase@(1:14)\n"
        "            Number@(1:17) 1\n"
        "            OrElse@(1:28)\n"
        "                Call@(1:25)\n"
        "                    Identifier@(1:24) f\n"
        "                Identifier@(1:35) a\n"
        "        MatchCase@(1:37)\n"
        "            Number@(1:40) 2\n"
        "            Identifier@(1:47) b\n"
        "        null"
    ));
}

TEST(dolang, parser_matchExprInExpressions) {
    EXPECT(parsesAs("f(match x when is 1 then a else b, c)",
        "Block@(1:1)\n"
        "    Call@(1:2)\n"
        "        Identifier@(1:1) f\n"
        "        CallArg@(1:3)\n"
        "            Match@(1:3)\n"
        "                Identifier@(1:9) x\n"
        "                MatchCase@(1:16)\n"
        "                    Number@(1:19) 1\n"
        "                    Identifier@(1:26) a\n"
        "                Identifier@(1:33) b\n"
        "        CallArg@(1:36)\n"
        "            Identifier@(1:36) c"
    ));
}

TEST(dolang, parser_matchExprInStatement) {
    // match at the start of a statement is always the statement, elsewhere it is the expression
    EXPECT(parsesAs("fun foo()\n    let a = match x when\n        is 1 then b\n        else c\n    match a when\n        is 2 then\n            d",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) a\n"
        "                null\n"
        "                Match@(2:13)\n"
        "                    Identifier@(2:19) x\n"
        "                    MatchCase@(3:9)\n"
        "                        Number@(3:12) 1\n"
        "                        Identifier@(3:19) b\n"
        "                    Identifier@(4:14) c\n"
        "            Match@(5:5)\n"
        "                Identifier@(5:11) a\n"
        "                MatchCase@(6:9)\n"
        "                    Number@(6:12) 2\n"
        "                    Block@(7:13)\n"
        "                        Identifier@(7:13) d\n"
        "                null"
    ));
}

TEST(dolang, parser_errorMatchExpr) {
    EXPECT(failsWith("match x when", ast::Location{1, 13}, "Expected is, got EOF"));
    EXPECT(failsWith("match x is 1 then a", ast::Location{1, 14}, "Expected when, got then"));
    EXPECT(failsWith("match x when 1 then a", ast::Location{1, 14}, "Expected is, got Number"));
    EXPECT(failsWith("match x when is 1 a", ast::Location{1, 19}, "Expected then, got Identifier"));
    EXPECT(failsWith("match x when is 1 then", ast::Location{1, 23}, "Expected primary expression, got EOF"));
    EXPECT(failsWith("match x when else a is 1 then b", ast::Location{1, 26}, "Expected end of line, got then"));
}

TEST(dolang, parser_errorMatchExprStmt) {
    // expression cases cannot be used in match statement
    EXPECT(failsWith("fun foo()\n    match x when is 1 then a", ast::Location{2, 18}, "Expected Indent, got is"));
}

// functions

TEST(dolang, parser_function) {
    // no arguments and no return type
    EXPECT(parsesAs("fun foo()\n    a",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Identifier@(2:5) a"
    ));
}

TEST(dolang, parser_functionArgs) {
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

TEST(dolang, parser_functionArgsMultiLine) {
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

TEST(dolang, parser_functionOptionalReturn) {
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

TEST(dolang, parser_functionBodyStatements) {
    // the declaration after the body belongs to the top level again
    EXPECT(parsesAs("fun foo()\n    let a = 1\n    a = 2\n\n    return\nuse bar",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) a\n"
        "                null\n"
        "                Number@(2:13) 1\n"
        "            Assign@(3:7) =\n"
        "                Identifier@(3:5) a\n"
        "                Number@(3:9) 2\n"
        "            Return@(5:5)\n"
        "                null\n"
        "    UseDecl@(6:1) bar"
    ));
}

TEST(dolang, parser_method) {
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

TEST(dolang, parser_errorFunctionMissingBody) {
    EXPECT(failsWith("fun foo()", ast::Location{1, 10}, "Expected Indent, got EOF"));
    EXPECT(failsWith("fun foo()\na", ast::Location{2, 1}, "Expected Indent, got Newline"));
    // the body must start on its own line
    EXPECT(failsWith("fun foo() a", ast::Location{1, 11}, "Expected Indent, got Identifier"));
}

TEST(dolang, parser_errorFunctionSignature) {
    EXPECT(failsWith("fun ()\n    a", ast::Location{1, 5}, "Expected Identifier, got ("));
    EXPECT(failsWith("fun foo\n    a", ast::Location{2, 5}, "Expected (, got Identifier"));
    EXPECT(failsWith("fun Point.(x : num)\n    a", ast::Location{1, 11}, "Expected Identifier, got ("));
    EXPECT(failsWith("fun foo(a : num\n    a", ast::Location{2, 5}, "Expected ), got Identifier"));
    EXPECT(failsWith("fun foo() ->\n    a b", ast::Location{2, 7}, "Expected Indent, got Identifier"));
}

TEST(dolang, parser_errorFunctionArgPattern) {
    // patterns are only allowed in lambdas
    EXPECT(failsWith("fun foo(a : num is 1)\n    a", ast::Location{1, 17}, "Expected ), got is"));
}

// lambdas

TEST(dolang, parser_lambdaImplicitSignature) {
    EXPECT(parsesAs("x = fun\n    return 1",
        "Block@(1:1)\n"
        "    Assign@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        Lambda@(1:5) implicit\n"
        "            null\n"
        "            Block@(2:5)\n"
        "                Return@(2:5)\n"
        "                    Number@(2:12) 1"
    ));
}

TEST(dolang, parser_lambdaEmptySignature) {
    // not the same as the implicit signature
    EXPECT(parsesAs("x = fun()\n    a",
        "Block@(1:1)\n"
        "    Assign@(1:3) =\n"
        "        Identifier@(1:1) x\n"
        "        Lambda@(1:5)\n"
        "            null\n"
        "            Block@(2:5)\n"
        "                Identifier@(2:5) a"
    ));
}

TEST(dolang, parser_lambdaArgs) {
    // types are optional, the second child of the argument is the pattern
    EXPECT(parsesAs("x += fun(a, b : num) -> optional num\n    a",
        "Block@(1:1)\n"
        "    Assign@(1:3) +=\n"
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

TEST(dolang, parser_lambdaArgPatterns) {
    // the pattern follows the optional type
    EXPECT(parsesAs("b.onPress = fun(x is 1 or 2, y : num is (a is 1, *), z)\n    a",
        "Block@(1:1)\n"
        "    Assign@(1:11) =\n"
        "        Member@(1:3) onPress\n"
        "            Identifier@(1:1) b\n"
        "        Lambda@(1:13)\n"
        "            LambdaArg@(1:17) x\n"
        "                null\n"
        "                BinaryOp@(1:24) or\n"
        "                    Number@(1:22) 1\n"
        "                    Number@(1:27) 2\n"
        "            LambdaArg@(1:30) y\n"
        "                Identifier@(1:34) num\n"
        "                TuplePattern@(1:41) *\n"
        "                    null\n"
        "                    TupleItem@(1:42) a\n"
        "                        Number@(1:47) 1\n"
        "            LambdaArg@(1:54) z\n"
        "                null\n"
        "                null\n"
        "            null\n"
        "            Block@(2:5)\n"
        "                Identifier@(2:5) a"
    ));
}

TEST(dolang, parser_lambdaInDeclarations) {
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

TEST(dolang, parser_lambdaNested) {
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

TEST(dolang, parser_lambdaAsCallArg) {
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

TEST(dolang, parser_errorLambdaMissingBody) {
    EXPECT(failsWith("x = fun", ast::Location{1, 8}, "Expected Indent, got EOF"));
    EXPECT(failsWith("x = fun()\na", ast::Location{2, 1}, "Expected Indent, got Newline"));
    EXPECT(failsWith("x = fun a", ast::Location{1, 9}, "Expected Indent, got Identifier"));
}

TEST(dolang, parser_errorLambdaDefaultValue) {
    // lambda arguments cannot have default values
    EXPECT(failsWith("x = fun(a = 1)\n    a", ast::Location{1, 11}, "Expected ), got ="));
    EXPECT(failsWith("x = fun(a : num = 1)\n    a", ast::Location{1, 17}, "Expected ), got ="));
}

// loops

TEST(dolang, parser_while) {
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

TEST(dolang, parser_for) {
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

TEST(dolang, parser_forTwoVariablesAndStep) {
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

TEST(dolang, parser_errorLoopMissingDo) {
    EXPECT(failsWith("fun foo()\n    while a\n        b", ast::Location{3, 9}, "Expected do, got Identifier"));
    EXPECT(failsWith("fun foo()\n    for i in a\n        b", ast::Location{3, 9}, "Expected do, got Identifier"));
}

// type constructors

TEST(dolang, parser_typeConstructor) {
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

TEST(dolang, parser_errorTypeConstructorNotLast) {
    EXPECT(failsWith("type P = (\n    constructor = fun\n        a\n    x = 1\n)", ast::Location{4, 5}, "Constructor must be last in the type declaration"));
}

TEST(dolang, parser_errorTypeConstructor) {
    EXPECT(failsWith("type P = (\n    constructor fun\n        a\n)", ast::Location{2, 17}, "Expected =, got fun"));
    EXPECT(failsWith("type P = (\n    constructor = 1\n)", ast::Location{2, 19}, "Expected fun, got Number"));
    EXPECT(failsWith("type P = (\n    constructor = fun\n        a\n    constructor = fun\n        b\n)", ast::Location{4, 5}, "Type can only have one constructor"));
}

// tuple types

TEST(dolang, parser_tupleType) {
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

TEST(dolang, parser_tupleTypeTrailingComma) {
    EXPECT(parsesAs("global t : (a : num,)",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) t\n"
        "        TupleType@(1:12)\n"
        "            TupleFieldType@(1:13) a\n"
        "                Identifier@(1:17) num\n"
        "        null"
    ));
}

TEST(dolang, parser_tupleTypeMultiLine) {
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

TEST(dolang, parser_tupleTypeNested) {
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

TEST(dolang, parser_tupleTypeWithValue) {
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

TEST(dolang, parser_tupleTypeInSignature) {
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

TEST(dolang, parser_errorTupleTypeMissingFieldType) {
    // field types are mandatory
    EXPECT(failsWith("global t : (a)", ast::Location{1, 14}, "Expected :, got )"));
    EXPECT(failsWith("global t : (a : num, b)", ast::Location{1, 23}, "Expected :, got )"));
    EXPECT(failsWith("global t : (a :)", ast::Location{1, 16}, "Expected type, got )"));
}

TEST(dolang, parser_errorTupleTypeMissingFieldName) {
    EXPECT(failsWith("global t : (num, text)", ast::Location{1, 13}, "Expected Identifier, got num"));
}

TEST(dolang, parser_errorTupleTypeDefaultValue) {
    // only object fields can have default values
    EXPECT(failsWith("global t : (a : num = 1)", ast::Location{1, 21}, "Expected ), got ="));
}

TEST(dolang, parser_errorTupleTypeSeparators) {
    EXPECT(failsWith("global t : (a : num b : num)", ast::Location{1, 21}, "Expected ), got Identifier"));
    EXPECT(failsWith("global t : (a : num", ast::Location{1, 20}, "Expected ), got EOF"));
}

TEST(dolang, parser_errorTupleTypeEmpty) {
    EXPECT(failsWith("global t : ()", ast::Location{1, 13}, "Tuple must have at least one field"));
    EXPECT(failsWith("global t : (\n)", ast::Location{2, 1}, "Tuple must have at least one field"));
}

// function types

TEST(dolang, parser_funType) {
    // function declaration without a body, the last two children are the return type and the body
    EXPECT(parsesAs("global f : fun(a : num, b : text) -> bool",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        FunDecl@(1:12)\n"
        "            Arg@(1:16) a\n"
        "                Identifier@(1:20) num\n"
        "                null\n"
        "            Arg@(1:25) b\n"
        "                Identifier@(1:29) text\n"
        "                null\n"
        "            Identifier@(1:38) bool\n"
        "            null\n"
        "        null"
    ));
}

TEST(dolang, parser_funTypeNoReturn) {
    EXPECT(parsesAs("global f : fun()",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        FunDecl@(1:12)\n"
        "            null\n"
        "            null\n"
        "        null"
    ));
}

TEST(dolang, parser_funTypeOptionalReturn) {
    EXPECT(parsesAs("global f : fun() -> optional num",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        FunDecl@(1:12) optional\n"
        "            Identifier@(1:30) num\n"
        "            null\n"
        "        null"
    ));
}

TEST(dolang, parser_funTypeWithValue) {
    // the first = is the default value of the argument, the second one the value of the variable
    EXPECT(parsesAs("global f : fun(x : num = 1) -> num = inc",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        FunDecl@(1:12)\n"
        "            Arg@(1:16) x\n"
        "                Identifier@(1:20) num\n"
        "                Number@(1:26) 1\n"
        "            Identifier@(1:32) num\n"
        "            null\n"
        "        Identifier@(1:38) inc"
    ));
}

TEST(dolang, parser_funTypeMultiLine) {
    // commas are optional at the end of line
    char const * expected =
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        FunDecl@(1:12)\n"
        "            Arg@(2:5) a\n"
        "                Identifier@(2:9) num\n"
        "                null\n"
        "            Arg@(3:5) b\n"
        "                Identifier@(3:9) num\n"
        "                null\n"
        "            Identifier@(4:6) num\n"
        "            null\n"
        "        null\n"
        "    UseDecl@(5:1) bar";
    EXPECT(parsesAs("global f : fun(\n    a : num,\n    b : num\n) -> num\nuse bar", expected));
    EXPECT(parsesAs("global f : fun(\n    a : num\n    b : num\n) -> num\nuse bar", expected));
}

TEST(dolang, parser_funTypeNested) {
    // functions can be both arguments and return values
    EXPECT(parsesAs("global f : fun(cb : fun(a : num)) -> fun() -> num",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        FunDecl@(1:12)\n"
        "            Arg@(1:16) cb\n"
        "                FunDecl@(1:21)\n"
        "                    Arg@(1:25) a\n"
        "                        Identifier@(1:29) num\n"
        "                        null\n"
        "                    null\n"
        "                    null\n"
        "                null\n"
        "            FunDecl@(1:38)\n"
        "                Identifier@(1:47) num\n"
        "                null\n"
        "            null\n"
        "        null"
    ));
}

TEST(dolang, parser_funTypeInTypes) {
    EXPECT(parsesAs("global f : [fun()]\nglobal g : {text -> fun()}\nglobal h : (a : fun())",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) f\n"
        "        ArrayType@(1:12)\n"
        "            FunDecl@(1:13)\n"
        "                null\n"
        "                null\n"
        "        null\n"
        "    GlobalDecl@(2:8) g\n"
        "        MapType@(2:12)\n"
        "            Identifier@(2:13) text\n"
        "            FunDecl@(2:21)\n"
        "                null\n"
        "                null\n"
        "        null\n"
        "    GlobalDecl@(3:8) h\n"
        "        TupleType@(3:12)\n"
        "            TupleFieldType@(3:13) a\n"
        "                FunDecl@(3:17)\n"
        "                    null\n"
        "                    null\n"
        "        null"
    ));
}

TEST(dolang, parser_funTypeInSignature) {
    // the body belongs to the declaration, not to the returned function type
    EXPECT(parsesAs("fun foo(cb : fun(a : num) -> num) -> fun()\n    cb",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        Arg@(1:9) cb\n"
        "            FunDecl@(1:14)\n"
        "                Arg@(1:18) a\n"
        "                    Identifier@(1:22) num\n"
        "                    null\n"
        "                Identifier@(1:30) num\n"
        "                null\n"
        "            null\n"
        "        FunDecl@(1:38)\n"
        "            null\n"
        "            null\n"
        "        Block@(2:5)\n"
        "            Identifier@(2:5) cb"
    ));
}

TEST(dolang, parser_funTypeWithLambda) {
    EXPECT(parsesAs("fun foo()\n    let f : fun(a : num) = fun\n        a",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) f\n"
        "                FunDecl@(2:13)\n"
        "                    Arg@(2:17) a\n"
        "                        Identifier@(2:21) num\n"
        "                        null\n"
        "                    null\n"
        "                    null\n"
        "                Lambda@(2:28) implicit\n"
        "                    null\n"
        "                    Block@(3:9)\n"
        "                        Identifier@(3:9) a"
    ));
}

TEST(dolang, parser_errorFunType) {
    EXPECT(failsWith("global f : fun", ast::Location{1, 15}, "Expected (, got EOF"));
    EXPECT(failsWith("global f : fun(num)", ast::Location{1, 16}, "Expected Identifier, got num"));
    EXPECT(failsWith("global f : fun(a : num", ast::Location{1, 23}, "Expected ), got EOF"));
    EXPECT(failsWith("global f : fun() ->", ast::Location{1, 20}, "Expected type, got EOF"));
    EXPECT(failsWith("global f : fun foo()", ast::Location{1, 16}, "Expected (, got Identifier"));
}

TEST(dolang, parser_errorArgWithoutType) {
    // argument types are mandatory in function declarations, function types and event types, but not in lambdas (see lambdaArgs)
    EXPECT(failsWith("fun foo(a)\n    b", ast::Location{1, 10}, "Expected :, got )"));
    EXPECT(failsWith("fun foo(a = 1)\n    b", ast::Location{1, 11}, "Expected :, got ="));
    EXPECT(failsWith("global f : fun(Point) -> num", ast::Location{1, 21}, "Expected :, got )"));
    EXPECT(failsWith("global e : event(a : num, b)", ast::Location{1, 28}, "Expected :, got )"));
}

// event types

TEST(dolang, parser_eventType) {
    EXPECT(parsesAs("global e : event(a : num, b : num = 1)",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) e\n"
        "        EventType@(1:12)\n"
        "            Arg@(1:18) a\n"
        "                Identifier@(1:22) num\n"
        "                null\n"
        "            Arg@(1:27) b\n"
        "                Identifier@(1:31) num\n"
        "                Number@(1:37) 1\n"
        "        null"
    ));
}

TEST(dolang, parser_eventTypeNoArgs) {
    EXPECT(parsesAs("global e : event()",
        "Block@(1:1)\n"
        "    GlobalDecl@(1:8) e\n"
        "        EventType@(1:12)\n"
        "        null"
    ));
}

TEST(dolang, parser_eventTypeInTypeDecl) {
    EXPECT(parsesAs("type Button = (\n    name : text\n    onPress : event(pressed : bool)\n    onDraw : fun() -> num = draw\n)",
        "Block@(1:1)\n"
        "    TypeDecl@(1:6) Button\n"
        "        null\n"
        "        null\n"
        "        TypeField@(2:5) name\n"
        "            Identifier@(2:12) text\n"
        "            null\n"
        "        TypeField@(3:5) onPress\n"
        "            EventType@(3:15)\n"
        "                Arg@(3:21) pressed\n"
        "                    Identifier@(3:31) bool\n"
        "                    null\n"
        "            null\n"
        "        TypeField@(4:5) onDraw\n"
        "            FunDecl@(4:14)\n"
        "                Identifier@(4:23) num\n"
        "                null\n"
        "            Identifier@(4:29) draw"
    ));
}

TEST(dolang, parser_errorEventType) {
    // events cannot return values
    EXPECT(failsWith("global e : event", ast::Location{1, 17}, "Expected (, got EOF"));
    EXPECT(failsWith("global e : event() -> num", ast::Location{1, 20}, "Expected end of line, got ->"));
    EXPECT(failsWith("global e : event(num)", ast::Location{1, 18}, "Expected Identifier, got num"));
}

// enums

TEST(dolang, parser_enum) {
    char const * expected =
        "Block@(1:1)\n"
        "    EnumDecl@(1:6) A\n"
        "        Identifier@(1:10) X\n"
        "        Identifier@(1:13) Y\n"
        "    UseDecl@(2:1) bar";
    EXPECT(parsesAs("enum A = X, Y\nuse bar", expected));
    EXPECT(parsesAs("enum A = X, Y,\nuse bar", expected));
}

TEST(dolang, parser_enumMultiLine) {
    // one or more values per line, commas are optional at the end of line
    char const * expected =
        "Block@(1:1)\n"
        "    EnumDecl@(1:6) A\n"
        "        Identifier@(2:5) X\n"
        "        Identifier@(2:8) Y\n"
        "        Identifier@(3:5) Z\n"
        "    UseDecl@(4:1) bar";
    EXPECT(parsesAs("enum A =\n    X, Y\n    Z\nuse bar", expected));
    EXPECT(parsesAs("enum A =\n    X, Y,\n    Z,\nuse bar", expected));
}

TEST(dolang, parser_errorEnumEmpty) {
    // there must be at least one value
    EXPECT(failsWith("enum A =", ast::Location{1, 6}, "Enum must have at least one value"));
    EXPECT(failsWith("enum A =\nuse bar", ast::Location{1, 6}, "Enum must have at least one value"));
}

TEST(dolang, parser_errorEnum) {
    EXPECT(failsWith("enum A = X Y", ast::Location{1, 12}, "Expected end of line, got Identifier"));
    EXPECT(failsWith("enum A X", ast::Location{1, 8}, "Expected =, got Identifier"));
    EXPECT(failsWith("enum A = 1", ast::Location{1, 10}, "Expected Identifier, got Number"));
}

// type declarations

TEST(dolang, parser_typeFields) {
    // the children are the parent type, the constructor and the fields, whose types can be omitted
    char const * expected =
        "Block@(1:1)\n"
        "    TypeDecl@(1:6) P\n"
        "        Identifier@(1:16) Q\n"
        "        null\n"
        "        TypeField@(1:21) x\n"
        "            Identifier@(1:25) num\n"
        "            null\n"
        "        TypeField@(1:30) y\n"
        "            null\n"
        "            Number@(1:34) 1\n"
        "        TypeField@(1:37) z\n"
        "            Identifier@(1:41) num\n"
        "            Number@(1:47) 2";
    EXPECT(parsesAs("type P extends Q = (x : num, y = 1, z : num = 2)", expected));
    EXPECT(parsesAs("type P extends Q = (x : num, y = 1, z : num = 2,)", expected));
}

// simple statements

TEST(dolang, parser_localDeclarations) {
    EXPECT(parsesAs("fun foo()\n    let a : num\n    const b : int = 1",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) a\n"
        "                Identifier@(2:13) num\n"
        "                null\n"
        "            ConstDecl@(3:11) b\n"
        "                Identifier@(3:15) int\n"
        "                Number@(3:21) 1"
    ));
}

TEST(dolang, parser_writeAndTest) {
    EXPECT(parsesAs("fun foo()\n    write a + 1\n    test a == 1",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Write@(2:5)\n"
        "                BinaryOp@(2:13) +\n"
        "                    Identifier@(2:11) a\n"
        "                    Number@(2:15) 1\n"
        "            Test@(3:5)\n"
        "                BinaryOp@(3:12) ==\n"
        "                    Identifier@(3:10) a\n"
        "                    Number@(3:15) 1"
    ));
}

TEST(dolang, parser_exprClone) {
    // clone applies to the entire postfix expression
    EXPECT(parsesAs("clone a.b + c",
        "Block@(1:1)\n"
        "    BinaryOp@(1:11) +\n"
        "        UnaryOp@(1:1) clone\n"
        "            Member@(1:9) b\n"
        "                Identifier@(1:7) a\n"
        "        Identifier@(1:13) c"
    ));
}

// if statement

TEST(dolang, parser_ifStmt) {
    // the children are the condition, the then case and the else case
    EXPECT(parsesAs("fun foo()\n    if a then\n        b\n        c\n    d",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            If@(2:5)\n"
        "                Identifier@(2:8) a\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) b\n"
        "                    Identifier@(4:9) c\n"
        "                null\n"
        "            Identifier@(5:5) d"
    ));
}

TEST(dolang, parser_ifStmtElse) {
    EXPECT(parsesAs("fun foo()\n    if a then\n        b\n    else\n        c\n    d",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            If@(2:5)\n"
        "                Identifier@(2:8) a\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) b\n"
        "                Block@(5:9)\n"
        "                    Identifier@(5:9) c\n"
        "            Identifier@(6:5) d"
    ));
}

TEST(dolang, parser_ifStmtElseIf) {
    EXPECT(parsesAs("fun foo()\n    if a then\n        b\n    else if c then\n        d\n    else\n        e",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            If@(2:5)\n"
        "                Identifier@(2:8) a\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) b\n"
        "                If@(4:10)\n"
        "                    Identifier@(4:13) c\n"
        "                    Block@(5:9)\n"
        "                        Identifier@(5:9) d\n"
        "                    Block@(7:9)\n"
        "                        Identifier@(7:9) e"
    ));
}

TEST(dolang, parser_ifStmtNested) {
    // the else belongs to the if statement at the same indentation
    EXPECT(parsesAs("fun foo()\n    if a then\n        if b then\n            c\n    else\n        d",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            If@(2:5)\n"
        "                Identifier@(2:8) a\n"
        "                Block@(3:9)\n"
        "                    If@(3:9)\n"
        "                        Identifier@(3:12) b\n"
        "                        Block@(4:13)\n"
        "                            Identifier@(4:13) c\n"
        "                        null\n"
        "                Block@(6:9)\n"
        "                    Identifier@(6:9) d"
    ));
}

TEST(dolang, parser_ifStmtInElseBlock) {
    // if on its own line after the else is a statement in the else block, not else if
    EXPECT(parsesAs("fun foo()\n    if a then\n        b\n    else\n        if c then\n            d\n        else\n            e\n        f",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            If@(2:5)\n"
        "                Identifier@(2:8) a\n"
        "                Block@(3:9)\n"
        "                    Identifier@(3:9) b\n"
        "                Block@(5:9)\n"
        "                    If@(5:9)\n"
        "                        Identifier@(5:12) c\n"
        "                        Block@(6:13)\n"
        "                            Identifier@(6:13) d\n"
        "                        Block@(8:13)\n"
        "                            Identifier@(8:13) e\n"
        "                    Identifier@(9:9) f"
    ));
}

TEST(dolang, parser_errorIfStmt) {
    // the cases must be blocks
    EXPECT(failsWith("fun foo()\n    if a\n        b", ast::Location{3, 9}, "Expected then, got Identifier"));
    EXPECT(failsWith("fun foo()\n    if a then b", ast::Location{2, 15}, "Expected Indent, got Identifier"));
    EXPECT(failsWith("fun foo()\n    if a then\n        b\n    else c", ast::Location{4, 10}, "Expected Indent, got Identifier"));
}

// match statement

TEST(dolang, parser_match) {
    // the children are the value, the cases and the else case
    EXPECT(parsesAs("fun foo()\n    match x when\n        is 1 then\n            a\n            b\n        is 2 or 3 then\n            c\n    d",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Match@(2:5)\n"
        "                Identifier@(2:11) x\n"
        "                MatchCase@(3:9)\n"
        "                    Number@(3:12) 1\n"
        "                    Block@(4:13)\n"
        "                        Identifier@(4:13) a\n"
        "                        Identifier@(5:13) b\n"
        "                MatchCase@(6:9)\n"
        "                    BinaryOp@(6:14) or\n"
        "                        Number@(6:12) 2\n"
        "                        Number@(6:17) 3\n"
        "                    Block@(7:13)\n"
        "                        Identifier@(7:13) c\n"
        "                null\n"
        "            Identifier@(8:5) d"
    ));
}

TEST(dolang, parser_matchElse) {
    // the else case is inside the block of cases
    EXPECT(parsesAs("fun foo()\n    match x when\n        is 1 then\n            a\n        else\n            b\n    c",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Match@(2:5)\n"
        "                Identifier@(2:11) x\n"
        "                MatchCase@(3:9)\n"
        "                    Number@(3:12) 1\n"
        "                    Block@(4:13)\n"
        "                        Identifier@(4:13) a\n"
        "                Block@(6:13)\n"
        "                    Identifier@(6:13) b\n"
        "            Identifier@(7:5) c"
    ));
}

TEST(dolang, parser_matchOnlyElse) {
    EXPECT(parsesAs("fun foo()\n    match x when\n        else\n            a",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Match@(2:5)\n"
        "                Identifier@(2:11) x\n"
        "                Block@(4:13)\n"
        "                    Identifier@(4:13) a"
    ));
}

TEST(dolang, parser_matchNested) {
    EXPECT(parsesAs("fun foo()\n    match x when\n        is 1 then\n            match y when\n                is 2 then\n                    a\n                else\n                    b\n        else\n            c",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            Match@(2:5)\n"
        "                Identifier@(2:11) x\n"
        "                MatchCase@(3:9)\n"
        "                    Number@(3:12) 1\n"
        "                    Block@(4:13)\n"
        "                        Match@(4:13)\n"
        "                            Identifier@(4:19) y\n"
        "                            MatchCase@(5:17)\n"
        "                                Number@(5:20) 2\n"
        "                                Block@(6:21)\n"
        "                                    Identifier@(6:21) a\n"
        "                            Block@(8:21)\n"
        "                                Identifier@(8:21) b\n"
        "                Block@(10:13)\n"
        "                    Identifier@(10:13) c"
    ));
}

TEST(dolang, parser_errorMatchCases) {
    // there must be at least one case and all cases must be in an indented block
    EXPECT(failsWith("fun foo()\n    match x when", ast::Location{2, 17}, "Expected Indent, got Dedent"));
    EXPECT(failsWith("fun foo()\n    match x when\n    a", ast::Location{3, 5}, "Expected Indent, got Newline"));
    EXPECT(failsWith("fun foo()\n    match x when is 1 then\n        a", ast::Location{2, 18}, "Expected Indent, got is"));
}

TEST(dolang, parser_errorMatchElse) {
    // else must be the last case and at the same column as the other cases
    EXPECT(failsWith("fun foo()\n    match x when\n        is 1 then\n            a\n    else\n        b", ast::Location{5, 5}, "Expected Dedent, got else"));
    EXPECT(failsWith("fun foo()\n    match x when\n        else\n            a\n        is 1 then\n            b", ast::Location{5, 9}, "Expected Dedent, got Newline"));
}

TEST(dolang, parser_errorMatch) {
    // without the when, the first case continues the value, i.e. x is 1
    EXPECT(failsWith("fun foo()\n    match x\n        is 1 then\n            a", ast::Location{3, 14}, "Expected when, got then"));
    EXPECT(failsWith("fun foo()\n    match x when\n        1 then\n            a", ast::Location{3, 9}, "Expected is, got Number"));
    EXPECT(failsWith("fun foo()\n    match x when\n        is 1\n            a", ast::Location{4, 13}, "Expected then, got Identifier"));
    EXPECT(failsWith("fun foo()\n    match x when\n        is 1 then a", ast::Location{3, 19}, "Expected Indent, got Identifier"));
}

// is operator

TEST(dolang, parser_is) {
    EXPECT(parsesAs("x is 1",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        Number@(1:6) 1"
    ));
}

TEST(dolang, parser_isPrecedence) {
    // is has lower precedence than all other operators
    EXPECT(parsesAs("a or b + 1 is 2",
        "Block@(1:1)\n"
        "    Is@(1:12)\n"
        "        BinaryOp@(1:3) or\n"
        "            Identifier@(1:1) a\n"
        "            BinaryOp@(1:8) +\n"
        "                Identifier@(1:6) b\n"
        "                Number@(1:10) 1\n"
        "        Number@(1:15) 2"
    ));
}

TEST(dolang, parser_isInParentheses) {
    EXPECT(parsesAs("(x is 1) and y",
        "Block@(1:1)\n"
        "    BinaryOp@(1:10) and\n"
        "        Is@(1:4)\n"
        "            Identifier@(1:2) x\n"
        "            Number@(1:7) 1\n"
        "        Identifier@(1:14) y"
    ));
}

TEST(dolang, parser_isInStatements) {
    EXPECT(parsesAs("fun foo()\n    let a = x is 1\n    if x is not 2 then\n        b",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) a\n"
        "                null\n"
        "                Is@(2:15)\n"
        "                    Identifier@(2:13) x\n"
        "                    Number@(2:18) 1\n"
        "            If@(3:5)\n"
        "                Is@(3:10)\n"
        "                    Identifier@(3:8) x\n"
        "                    UnaryOp@(3:13) not\n"
        "                        Number@(3:17) 2\n"
        "                Block@(4:9)\n"
        "                    Identifier@(4:9) b\n"
        "                null"
    ));
}

TEST(dolang, parser_errorIsChained) {
    // is is not associative
    EXPECT(failsWith("a is 1 is 2", ast::Location{1, 8}, "Expected end of line, got is"));
}

// as operator

TEST(dolang, parser_as) {
    // the right side is a type, not an expression
    EXPECT(parsesAs("x as Circle\nx as [num]",
        "Block@(1:1)\n"
        "    As@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        Identifier@(1:6) Circle\n"
        "    As@(2:3)\n"
        "        Identifier@(2:1) x\n"
        "        ArrayType@(2:6)\n"
        "            Identifier@(2:7) num"
    ));
}

TEST(dolang, parser_asPrecedence) {
    // as has the lowest precedence, even lower than is
    EXPECT(parsesAs("a or b + 1 as int\na is 1 as T",
        "Block@(1:1)\n"
        "    As@(1:12)\n"
        "        BinaryOp@(1:3) or\n"
        "            Identifier@(1:1) a\n"
        "            BinaryOp@(1:8) +\n"
        "                Identifier@(1:6) b\n"
        "                Number@(1:10) 1\n"
        "        Identifier@(1:15) int\n"
        "    As@(2:8)\n"
        "        Is@(2:3)\n"
        "            Identifier@(2:1) a\n"
        "            Number@(2:6) 1\n"
        "        Identifier@(2:11) T"
    ));
}

TEST(dolang, parser_asOrElse) {
    // the fallback takes everything but is and as
    EXPECT(parsesAs("x as Circle orelse a or b\nx as Circle orelse return",
        "Block@(1:1)\n"
        "    OrElse@(1:13)\n"
        "        As@(1:3)\n"
        "            Identifier@(1:1) x\n"
        "            Identifier@(1:6) Circle\n"
        "        BinaryOp@(1:22) or\n"
        "            Identifier@(1:20) a\n"
        "            Identifier@(1:25) b\n"
        "    OrElse@(2:13)\n"
        "        As@(2:3)\n"
        "            Identifier@(2:1) x\n"
        "            Identifier@(2:6) Circle\n"
        "        Return@(2:20)\n"
        "            null"
    ));
}

TEST(dolang, parser_asInParentheses) {
    EXPECT(parsesAs("(s as Circle orelse c).r + 1",
        "Block@(1:1)\n"
        "    BinaryOp@(1:26) +\n"
        "        Member@(1:24) r\n"
        "            OrElse@(1:14)\n"
        "                As@(1:4)\n"
        "                    Identifier@(1:2) s\n"
        "                    Identifier@(1:7) Circle\n"
        "                Identifier@(1:21) c\n"
        "        Number@(1:28) 1"
    ));
}

TEST(dolang, parser_asChained) {
    EXPECT(parsesAs("x as A orelse (x as B orelse c)",
        "Block@(1:1)\n"
        "    OrElse@(1:8)\n"
        "        As@(1:3)\n"
        "            Identifier@(1:1) x\n"
        "            Identifier@(1:6) A\n"
        "        OrElse@(1:23)\n"
        "            As@(1:18)\n"
        "                Identifier@(1:16) x\n"
        "                Identifier@(1:21) B\n"
        "            Identifier@(1:30) c"
    ));
}

TEST(dolang, parser_asAfterCallOrElse) {
    // the first orelse belongs to the call, the second one to the cast
    EXPECT(parsesAs("f() orelse a as T orelse b",
        "Block@(1:1)\n"
        "    OrElse@(1:19)\n"
        "        As@(1:14)\n"
        "            OrElse@(1:5)\n"
        "                Call@(1:2)\n"
        "                    Identifier@(1:1) f\n"
        "                Identifier@(1:12) a\n"
        "            Identifier@(1:17) T\n"
        "        Identifier@(1:26) b"
    ));
}

TEST(dolang, parser_asInStatements) {
    EXPECT(parsesAs("fun foo()\n    let c = s as Circle orelse return\n    if (s as Circle orelse c) is Circle(*) then\n        a",
        "Block@(1:1)\n"
        "    Function@(1:1) foo\n"
        "        null\n"
        "        Block@(2:5)\n"
        "            LetDecl@(2:9) c\n"
        "                null\n"
        "                OrElse@(2:25)\n"
        "                    As@(2:15)\n"
        "                        Identifier@(2:13) s\n"
        "                        Identifier@(2:18) Circle\n"
        "                    Return@(2:32)\n"
        "                        null\n"
        "            If@(3:5)\n"
        "                Is@(3:31)\n"
        "                    OrElse@(3:21)\n"
        "                        As@(3:11)\n"
        "                            Identifier@(3:9) s\n"
        "                            Identifier@(3:14) Circle\n"
        "                        Identifier@(3:28) c\n"
        "                    TuplePattern@(3:34) *\n"
        "                        Identifier@(3:34) Circle\n"
        "                Block@(4:9)\n"
        "                    Identifier@(4:9) a\n"
        "                null"
    ));
}

TEST(dolang, parser_errorAs) {
    EXPECT(failsWith("x as", ast::Location{1, 5}, "Expected type, got EOF"));
    EXPECT(failsWith("x as 1", ast::Location{1, 6}, "Expected type, got Number"));
    EXPECT(failsWith("x as A as B", ast::Location{1, 8}, "Expected end of line, got as"));
    EXPECT(failsWith("x as A is 1", ast::Location{1, 8}, "Expected end of line, got is"));
    EXPECT(failsWith("x as A orelse", ast::Location{1, 14}, "Expected primary expression, got EOF"));
    EXPECT(failsWith("x as A orelse x as B", ast::Location{1, 17}, "Expected end of line, got as"));
}

// patterns

TEST(dolang, parser_patternLiterals) {
    EXPECT(parsesAs("x is 1\nx is \"a\"\nx is true\nx is false",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        Number@(1:6) 1\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) x\n"
        "        Text@(2:6) a\n"
        "    Is@(3:3)\n"
        "        Identifier@(3:1) x\n"
        "        Boolean@(3:6) true\n"
        "    Is@(4:3)\n"
        "        Identifier@(4:1) x\n"
        "        Boolean@(4:6) false"
    ));
}

TEST(dolang, parser_patternNames) {
    // constants and enum values, qualified or not
    EXPECT(parsesAs("x is Left\nx is Dir.Left\nx is _foo",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        Identifier@(1:6) Left\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) x\n"
        "        Member@(2:10) Left\n"
        "            Identifier@(2:6) Dir\n"
        "    Is@(3:3)\n"
        "        Identifier@(3:1) x\n"
        "        Identifier@(3:6) _foo"
    ));
}

TEST(dolang, parser_patternOrNot) {
    // not binds tighter than or
    EXPECT(parsesAs("x is not 5 or 6",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(1:12) or\n"
        "            UnaryOp@(1:6) not\n"
        "                Number@(1:10) 5\n"
        "            Number@(1:15) 6"
    ));
}

TEST(dolang, parser_patternGroup) {
    EXPECT(parsesAs("x is not (5 or 6)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        UnaryOp@(1:6) not\n"
        "            BinaryOp@(1:13) or\n"
        "                Number@(1:11) 5\n"
        "                Number@(1:16) 6"
    ));
}

TEST(dolang, parser_patternArithmetics) {
    EXPECT(parsesAs("x is -1 + 2 * MAX",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(1:9) +\n"
        "            UnaryOp@(1:6) -\n"
        "                Number@(1:7) 1\n"
        "            BinaryOp@(1:13) *\n"
        "                Number@(1:11) 2\n"
        "                Identifier@(1:15) MAX"
    ));
}

TEST(dolang, parser_patternArithmeticsGroup) {
    // numeric group can be both the first and any other operand
    EXPECT(parsesAs("x is (MAX - 1) * 2\nx is 2 * (MAX - 1)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(1:16) *\n"
        "            BinaryOp@(1:11) -\n"
        "                Identifier@(1:7) MAX\n"
        "                Number@(1:13) 1\n"
        "            Number@(1:18) 2\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) x\n"
        "        BinaryOp@(2:8) *\n"
        "            Number@(2:6) 2\n"
        "            BinaryOp@(2:15) -\n"
        "                Identifier@(2:11) MAX\n"
        "                Number@(2:17) 1"
    ));
}

TEST(dolang, parser_patternDivMod) {
    EXPECT(parsesAs("x is 7 div 2 mod 3 / 4 - 1",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(1:24) -\n"
        "            BinaryOp@(1:20) /\n"
        "                BinaryOp@(1:14) mod\n"
        "                    BinaryOp@(1:8) div\n"
        "                        Number@(1:6) 7\n"
        "                        Number@(1:12) 2\n"
        "                    Number@(1:18) 3\n"
        "                Number@(1:22) 4\n"
        "            Number@(1:26) 1"
    ));
}

TEST(dolang, parser_patternTuple) {
    // the first child is the type name, which plain tuples do not have
    char const * expected =
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) p\n"
        "        TuplePattern@(1:6)\n"
        "            null\n"
        "            TupleItem@(1:7) x\n"
        "                Number@(1:12) 1\n"
        "            TupleItem@(1:15) y\n"
        "                Identifier@(1:20) _";
    EXPECT(parsesAs("p is (x is 1, y is _)", expected));
    EXPECT(parsesAs("p is (x is 1, y is _,)", expected));
}

TEST(dolang, parser_patternTupleSingle) {
    // a name followed by is makes it a tuple, otherwise it is a group
    EXPECT(parsesAs("p is (x is 1)\np is (x)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) p\n"
        "        TuplePattern@(1:6)\n"
        "            null\n"
        "            TupleItem@(1:7) x\n"
        "                Number@(1:12) 1\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) p\n"
        "        Identifier@(2:7) x"
    ));
}

TEST(dolang, parser_patternTupleRest) {
    // the rest is not a child, but a flag of the tuple
    EXPECT(parsesAs("p is (x is 1 or 2, *)\np is (*)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) p\n"
        "        TuplePattern@(1:6) *\n"
        "            null\n"
        "            TupleItem@(1:7) x\n"
        "                BinaryOp@(1:14) or\n"
        "                    Number@(1:12) 1\n"
        "                    Number@(1:17) 2\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) p\n"
        "        TuplePattern@(2:6) *\n"
        "            null"
    ));
}

TEST(dolang, parser_patternTupleMultiLine) {
    // commas are optional at the end of line. The * after the first item must not be parsed as multiplication
    char const * expected =
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) p\n"
        "        TuplePattern@(1:6) *\n"
        "            null\n"
        "            TupleItem@(2:5) x\n"
        "                Number@(2:10) 1\n"
        "    Identifier@(5:1) a";
    EXPECT(parsesAs("p is (\n    x is 1,\n    *\n)\na", expected));
    EXPECT(parsesAs("p is (\n    x is 1\n    *\n)\na", expected));
}

TEST(dolang, parser_patternTupleNested) {
    EXPECT(parsesAs("p is (\n    a is (\n        b is 1\n        *\n    )\n    c is 2\n)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) p\n"
        "        TuplePattern@(1:6)\n"
        "            null\n"
        "            TupleItem@(2:5) a\n"
        "                TuplePattern@(2:10) *\n"
        "                    null\n"
        "                    TupleItem@(3:9) b\n"
        "                        Number@(3:14) 1\n"
        "            TupleItem@(6:5) c\n"
        "                Number@(6:10) 2"
    ));
}

TEST(dolang, parser_patternGroupMultiLine) {
    // lines in a group are continuations, so here the * is multiplication
    EXPECT(parsesAs("x is (\n    a\n    * 2\n)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) x\n"
        "        BinaryOp@(3:5) *\n"
        "            Identifier@(2:5) a\n"
        "            Number@(3:7) 2"
    ));
}

TEST(dolang, parser_patternType) {
    // the location is that of the type name
    EXPECT(parsesAs("s is Circle(*)\ns is Point(x is 1, y is _)\ns is Empty()",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) s\n"
        "        TuplePattern@(1:6) *\n"
        "            Identifier@(1:6) Circle\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) s\n"
        "        TuplePattern@(2:6)\n"
        "            Identifier@(2:6) Point\n"
        "            TupleItem@(2:12) x\n"
        "                Number@(2:17) 1\n"
        "            TupleItem@(2:20) y\n"
        "                Identifier@(2:25) _\n"
        "    Is@(3:3)\n"
        "        Identifier@(3:1) s\n"
        "        TuplePattern@(3:6)\n"
        "            Identifier@(3:6) Empty"
    ));
}

TEST(dolang, parser_patternTypeOrNot) {
    EXPECT(parsesAs("s is not Circle(*) or Square(*)",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) s\n"
        "        BinaryOp@(1:20) or\n"
        "            UnaryOp@(1:6) not\n"
        "                TuplePattern@(1:10) *\n"
        "                    Identifier@(1:10) Circle\n"
        "            TuplePattern@(1:23) *\n"
        "                Identifier@(1:23) Square"
    ));
}

TEST(dolang, parser_patternArray) {
    EXPECT(parsesAs("a is []\na is [1, _, 2 or 3]\na is [1, *]\na is [*]",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) a\n"
        "        ArrayPattern@(1:6)\n"
        "    Is@(2:3)\n"
        "        Identifier@(2:1) a\n"
        "        ArrayPattern@(2:6)\n"
        "            Number@(2:7) 1\n"
        "            Identifier@(2:10) _\n"
        "            BinaryOp@(2:15) or\n"
        "                Number@(2:13) 2\n"
        "                Number@(2:18) 3\n"
        "    Is@(3:3)\n"
        "        Identifier@(3:1) a\n"
        "        ArrayPattern@(3:6) *\n"
        "            Number@(3:7) 1\n"
        "    Is@(4:3)\n"
        "        Identifier@(4:1) a\n"
        "        ArrayPattern@(4:6) *"
    ));
}

TEST(dolang, parser_patternArrayMultiLine) {
    // commas are optional at the end of line
    char const * expected =
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) a\n"
        "        ArrayPattern@(1:6) *\n"
        "            Number@(2:5) 1";
    EXPECT(parsesAs("a is [\n    1,\n    *,\n]", expected));
    EXPECT(parsesAs("a is [\n    1\n    *\n]", expected));
}

TEST(dolang, parser_patternArrayNested) {
    EXPECT(parsesAs("a is [Circle(*), (x is [1]), *]",
        "Block@(1:1)\n"
        "    Is@(1:3)\n"
        "        Identifier@(1:1) a\n"
        "        ArrayPattern@(1:6) *\n"
        "            TuplePattern@(1:7) *\n"
        "                Identifier@(1:7) Circle\n"
        "            TuplePattern@(1:18)\n"
        "                null\n"
        "                TupleItem@(1:19) x\n"
        "                    ArrayPattern@(1:24)\n"
        "                        Number@(1:25) 1"
    ));
}

TEST(dolang, parser_errorPatternRestNotLast) {
    EXPECT(failsWith("a is [*, 1]", ast::Location{1, 10}, "* must be last in the array pattern"));
    EXPECT(failsWith("p is (*, x is 1)", ast::Location{1, 10}, "* must be last in the tuple pattern"));
    EXPECT(failsWith("p is (x is 1, *, y is 2)", ast::Location{1, 18}, "* must be last in the tuple pattern"));
    EXPECT(failsWith("p is P(*, *)", ast::Location{1, 11}, "* must be last in the tuple pattern"));
}

TEST(dolang, parser_errorPatternUnderscore) {
    // _ can only be an entire array element, or tuple field
    EXPECT(failsWith("x is _", ast::Location{1, 6}, "Expected pattern, got _"));
    EXPECT(failsWith("a is [1 or _]", ast::Location{1, 12}, "Expected pattern, got _"));
    EXPECT(failsWith("a is [_ or 1]", ast::Location{1, 9}, "Expected ], got or"));
    EXPECT(failsWith("x is 1 + _", ast::Location{1, 10}, "Expected number, or constant, got _"));
}

TEST(dolang, parser_errorPatternArithmetics) {
    // only numbers and constants can be used in arithmetics
    EXPECT(failsWith("x is (5 or 6) * 2", ast::Location{1, 15}, "Expected end of line, got *"));
    EXPECT(failsWith("x is [1] + 2", ast::Location{1, 10}, "Expected end of line, got +"));
    EXPECT(failsWith("x is 2 * (1 or 2)", ast::Location{1, 13}, "Expected ), got or"));
    EXPECT(failsWith("x is -\"a\"", ast::Location{1, 7}, "Expected number, or constant, got Text"));
    EXPECT(failsWith("a is [1 *]", ast::Location{1, 10}, "Expected number, or constant, got ]"));
}

TEST(dolang, parser_errorPatternTuple) {
    EXPECT(failsWith("p is ()", ast::Location{1, 7}, "Tuple pattern must have at least one field"));
    EXPECT(failsWith("p is (x is 1, 2)", ast::Location{1, 15}, "Expected Identifier, got Number"));
    EXPECT(failsWith("p is (x is 1 y is 2)", ast::Location{1, 14}, "Expected ), got Identifier"));
    EXPECT(failsWith("p is (x = 1)", ast::Location{1, 9}, "Expected ), got ="));
    EXPECT(failsWith("p is (x is 1", ast::Location{1, 13}, "Expected ), got EOF"));
}

TEST(dolang, parser_errorPatternTupleFieldName) {
    // the name must be a simple identifier
    EXPECT(failsWith("p is (a.b is 1)", ast::Location{1, 11}, "Expected ), got is"));
    EXPECT(failsWith("p is ((x) is 1)", ast::Location{1, 11}, "Expected ), got is"));
    EXPECT(failsWith("p is (true is 1)", ast::Location{1, 12}, "Expected ), got is"));
}

TEST(dolang, parser_errorPatternType) {
    // the type name must be a simple identifier and its fields must be named
    EXPECT(failsWith("s is m.Point(*)", ast::Location{1, 13}, "Type name in pattern must be simple identifier"));
    EXPECT(failsWith("s is (Point)(*)", ast::Location{1, 13}, "Expected end of line, got ("));
    EXPECT(failsWith("s is Point(1)", ast::Location{1, 12}, "Expected Identifier, got Number"));
    EXPECT(failsWith("s is -Point(*)", ast::Location{1, 12}, "Expected end of line, got ("));
}

TEST(dolang, parser_errorPattern) {
    // there are no comparisons, and, calls, or indexing in patterns
    EXPECT(failsWith("x is", ast::Location{1, 5}, "Expected pattern, got EOF"));
    EXPECT(failsWith("x is 1 or", ast::Location{1, 10}, "Expected pattern, got EOF"));
    EXPECT(failsWith("x is < 1", ast::Location{1, 6}, "Expected pattern, got <"));
    EXPECT(failsWith("x is 1 and 2", ast::Location{1, 8}, "Expected end of line, got and"));
    EXPECT(failsWith("x is a[1]", ast::Location{1, 7}, "Expected end of line, got ["));
}

// _ keyword

TEST(dolang, parser_errorUnderscoreName) {
    // _ is a keyword, so nothing can be named so
    EXPECT(failsWith("global _ = 1", ast::Location{1, 8}, "Expected Identifier, got _"));
    EXPECT(failsWith("_ + 1", ast::Location{1, 1}, "Expected primary expression, got _"));
    EXPECT(failsWith("fun foo()\n    for _, a in b do\n        c", ast::Location{2, 9}, "Expected Identifier, got _"));
}

// indentation

TEST(dolang, parser_errorIndentation) {
    // the indentation must match one of the open blocks
    EXPECT(failsWith("fun foo()\n    if a then\n            b\n        c", ast::Location{4, 9}, "Unexpected dedent"));
    EXPECT(failsWith("fun foo()\n    a\n  b", ast::Location{3, 3}, "Unexpected dedent"));
    EXPECT(failsWith("a = [\n    1\n  2\n]", ast::Location{3, 3}, "Unexpected dedent"));
}

TEST(dolang, parser_comments) {
    for (char const * source : {
        // before the first declaration
        "# c\nglobal x = 1\nglobal y = 2\n",
        "\n# c\n\n  # d\n# e\nglobal x = 1\nglobal y = 2\n",
        // after code, on its own line and at the end
        "global x = 1 # c\n# d\nglobal y = 2 # e\n# f",
        // inside blocks, where the indentation of the comment is ignored
        "fun f() # c\n# d\n  let x = 1 # e\n      # f\n  return # g\n # h\nglobal y = 2\n",
    }) {
        ast::Program pgm = ast::Parser::parse(source);
        EXPECT(! pgm.hasError());
        EXPECT(pgm.root()->numChildren() == 2u);
    }
    // only comments
    ast::Program pgm = ast::Parser::parse("# c\n# d\n");
    EXPECT(! pgm.hasError());
    EXPECT(pgm.root()->numChildren() == 0u);
}
