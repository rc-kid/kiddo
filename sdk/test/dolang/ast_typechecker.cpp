#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    ast::Program typecheck(String const & source, bool expectError = false) {
        ast::Program pgm = ast::Parser::parse(source);
        ASSERT(! pgm.hasError());
        ast::Typechecker::typecheck(pgm);
        if (expectError && ! pgm.hasError())
            LOG(LL_ERROR, "Expected error, but got none");
        if (! expectError && pgm.hasError())
            LOG(LL_ERROR, "Unexpected error: " << pgm.errorMessage() << " at " << pgm.errorLocation());
        return pgm;
    }


}

TEST(dolang, typechecker_emptyProgram) {
    ast::Program pgm = typecheck("");
    EXPECT(! pgm.hasError());
    EXPECT(pgm.voidType() != nullptr);
    EXPECT(pgm.root()->type() == pgm.voidType());
}

TEST(dolang, typechecker_voidFunction_noArgs) {
    ast::Program pgm = typecheck("fun f()\n  return\n");
    EXPECT(! pgm.hasError());
    EXPECT(pgm.voidType() != nullptr);
    EXPECT(pgm.root()->type() == pgm.voidType());
}

TEST(dolang, typechecker_voidFunction_noArgs_returnValue) {
    ast::Program pgm = typecheck("fun f()\n  return 42\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.root()->type() == nullptr);
}

TEST(dolang, typechecker_voidFunction_withArgs) {
    {
        ast::Program pgm = typecheck("fun f(x: num, y: num) -> num\n  return 6\n");
        EXPECT(! pgm.hasError());
        EXPECT(pgm.voidType() != nullptr);
        EXPECT(pgm.root()->type() == pgm.voidType());
    }
    {
        ast::Program pgm = typecheck("fun f(x: num, y: num) -> num\n  return x\n");
        EXPECT(! pgm.hasError());
        EXPECT(pgm.voidType() != nullptr);
        EXPECT(pgm.root()->type() == pgm.voidType());
    }
}

TEST(dolang, typechecker_numFunction_missingReturnValue) {
    ast::Program pgm = typecheck("fun f() -> num\n  return\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "Must return value of type num");
    EXPECT(pgm.errorLocation() == ast::Location{2, 3});
}

TEST(dolang, typechecked_missingReturn) {
    ast::Program pgm = typecheck("fun f() -> num\n  if true then\n    return 42\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "Function body must always return a value of type num");
    EXPECT(pgm.errorLocation() == ast::Location{2, 3});
}

TEST(dolang, typechecker_boolean) {
    for (char const * source : {"fun f() -> bool\n  return true\n", "fun f() -> bool\n  return false\n"}) {
        ast::Program pgm = typecheck(source);
        EXPECT(! pgm.hasError());
        EXPECT(pgm.root()->type() == pgm.voidType());
    }
    ast::Program pgm = typecheck("fun f() -> num\n  return true\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "Must return value of type num, but got bool");
}

TEST(dolang, program_moveKeepsTypes) {
    ast::Program pgm = typecheck("fun f(x: num) -> num\n  return x\n");
    CHECK(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    ast::Program moved{std::move(pgm)};
    // the types are owned by the new program, so the ast still refers to the interned ones
    EXPECT(moved.root()->child(0)->type() == fType);
    EXPECT(moved.functionType(moved.numType(), {moved.numType()}) == fType);
}
