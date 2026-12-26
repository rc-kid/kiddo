#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>

using namespace kiddo;
using namespace kiddo::dolang2;

TEST(dolang2, typechecker_emptyProgram) {
    ast::Program pgm = ast::Parser::parse("");
    EXPECT(! pgm.hasError());
    ast::Typechecker::typecheck(pgm);
    EXPECT(! pgm.hasError());
    EXPECT(pgm.voidType() != nullptr);
    EXPECT(pgm.root()->type() == pgm.voidType());
}

TEST(dolang2, typechecker_voidFunction_noArgs) {
    ast::Program pgm = ast::Parser::parse("fun f()\n  return\n");
    EXPECT(! pgm.hasError());
    ast::Typechecker::typecheck(pgm);
    EXPECT(! pgm.hasError());
    EXPECT(pgm.voidType() != nullptr);
    EXPECT(pgm.root()->type() == pgm.voidType());
}
