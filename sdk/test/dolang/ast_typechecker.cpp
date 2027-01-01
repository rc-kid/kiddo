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

TEST(dolang, typechecker_functionCall) {
    ast::Program pgm = typecheck("fun f(x: num) -> num\n  return x\nfun g() -> num\n  return f(42)\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    ast::Type const * gType = pgm.root()->child(1)->type();
    EXPECT(fType != nullptr);
    EXPECT(gType != nullptr);
    EXPECT(fType->is<ast::Type::Function>());
    EXPECT(gType->is<ast::Type::Function>());
    EXPECT(fType->as<ast::Type::Function>()->returnType() == pgm.numType());
    EXPECT(gType->as<ast::Type::Function>()->returnType() == pgm.numType());
}

TEST(dolang, typechecker_recursiveFunction) {
    ast::Program pgm = typecheck("fun f(x: num) -> num\n  if x == 0 then\n    return 1\n  else\n    return x * f(x - 1)\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    EXPECT(fType != nullptr);
    EXPECT(fType->is<ast::Type::Function>());
    EXPECT(fType->as<ast::Type::Function>()->returnType() == pgm.numType());
}

TEST(dolang, typechecker_break_outside_of_loop) {
    ast::Program pgm = typecheck("fun f() -> num\n  break\n  return 0\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "break statement must be inside a loop");
    EXPECT(pgm.errorLocation() == ast::Location{2, 3});
}

TEST(dolang, typechecker_break_inside_loop) {
    ast::Program pgm = typecheck("fun f() -> num\n  while true do\n    break\n  return 0\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    EXPECT(fType != nullptr);
}

TEST(dolang, typechecker_continue_outside_of_loop) {
    ast::Program pgm = typecheck("fun f() -> num\n  continue\n  return 0\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "continue statement must be inside a loop");
    EXPECT(pgm.errorLocation() == ast::Location{2, 3});
}

TEST(dolang, typechecker_continue_inside_loop) {
    ast::Program pgm = typecheck("fun f() -> num\n  while true do\n    if true then\n      continue\n  return 0\n");
    EXPECT(! pgm.hasError());
}

TEST(dolang, typechecker_break_after_loop) {
    // still allowed after the inner loop ends
    ast::Program pgm = typecheck("fun f()\n  while true do\n    while true do\n      break\n    break\n");
    EXPECT(! pgm.hasError());
    // but not after the outer one does
    ast::Program pgm2 = typecheck("fun f()\n  while true do\n    break\n  break\n", true);
    EXPECT(pgm2.hasError());
    EXPECT(pgm2.errorMessage() == "break statement must be inside a loop");
    EXPECT(pgm2.errorLocation() == ast::Location{4, 3});
}

TEST(dolang, typechecker_local_variable) {
    ast::Program pgm = typecheck("fun f() -> num\n  let x: num = 42\n  return x\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    EXPECT(fType != nullptr);
    EXPECT(fType->is<ast::Type::Function>());
    EXPECT(fType->as<ast::Type::Function>()->returnType() == pgm.numType());
}

TEST(dolang, typechecker_nested_scopes) {
    ast::Program pgm = typecheck("fun f() -> num\n  let x: num = 42\n  if true then\n    let y: num = x\n    return y\n  else\n    return x\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    EXPECT(fType != nullptr);
    EXPECT(fType->is<ast::Type::Function>());
    EXPECT(fType->as<ast::Type::Function>()->returnType() == pgm.numType());
}

TEST(dolang, typechecker_nested_scopes_invalid) {
    ast::Program pgm = typecheck("fun f() -> num\n  let x: num = 42\n  if true then\n    let y: num = x\n    return y\n  else\n    return y\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "Unknown variable y");
    EXPECT(pgm.errorLocation() == ast::Location{7, 12});
}

TEST(dolang, typechecker_shadowing) {
    char const * tests[] = {
        // local in outer scope, the initializer still sees the outer variable
        "fun f()\n  let x = 1\n  if true then\n    let x = x == 1\n    x = false\n  x = 2\n",
        // sibling scopes
        "fun f()\n  if true then\n    let x = 1\n  else\n    let x = true\n  let x = 2\n",
        // globals and functions, by both locals and arguments
        "global x = 1\nfun f()\n  let x = true\n  let f = 1\n",
        "global x = 1\nfun f(x: bool)\n  x = true\n",
        // arguments of other functions
        "fun f(x: num)\n  return\nfun g()\n  let x = true\n",
    };
    for (char const * source : tests) {
        ast::Program pgm = typecheck(source);
        EXPECT(! pgm.hasError());
    }
}

TEST(dolang, typechecker_shadowing_invalid) {
    struct {
        char const * source;
        ast::Location loc;
        char const * message;
    } tests[] = {
        {"fun f()\n  let x = 1\n  let x = 2\n", {3, 7}, "Variable x already defined in this scope"},
        {"fun f()\n  if true then\n    let x = 1\n    let x = 2\n", {4, 9}, "Variable x already defined in this scope"},
        // leaving the inner scope restores the outer one
        {"fun f()\n  let x = 1\n  if true then\n    let x = 2\n  let x = 3\n", {5, 7}, "Variable x already defined in this scope"},
        {"global x = 1\nconst x = 2\n", {2, 7}, "Variable x already defined in this scope"},
        {"global f = 1\nfun f()\n  return\n", {2, 1}, "Variable f already defined in this scope"},
        // arguments cannot be shadowed by locals, no matter how deep
        {"fun f(x: num)\n  let x = 1\n", {2, 7}, "Variable x shadows function argument"},
        {"fun f(x: num)\n  while true do\n    const x = 1\n", {3, 11}, "Variable x shadows function argument"},
    };
    for (auto const & t : tests) {
        ast::Program pgm = typecheck(t.source, true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == t.message);
        EXPECT(pgm.errorLocation() == t.loc);
    }
}

TEST(dolang, typechecker_int_literal) {
    ast::Program pgm = typecheck("fun f() -> int\n  let x : int = 1\n  return x + x\n");
    EXPECT(! pgm.hasError());
    // not whole, and no conversion from other num values yet
    ast::Program pgm2 = typecheck("fun f()\n  let x : int = 1.5\n", true);
    EXPECT(pgm2.hasError());
    ast::Program pgm3 = typecheck("fun f()\n  let y = 1\n  let x : int = y\n", true);
    EXPECT(pgm3.hasError());
}

TEST(dolang, typechecker_array_literal) {
    {
        ast::Program pgm = typecheck("fun f() -> [num]\n  return [1, 2, 3]\n");
        EXPECT(! pgm.hasError());
        ast::Type const * fType = pgm.root()->child(0)->type();
        EXPECT(fType != nullptr);
        EXPECT(fType->is<ast::Type::Function>());
        EXPECT(fType->as<ast::Type::Function>()->returnType()->is<ast::Type::Array>());
        EXPECT(fType->as<ast::Type::Function>()->returnType()->as<ast::Type::Array>()->elementType() == pgm.numType());
    }
}

TEST(dolang, typechecker_program_move) {
    // types created by the typechecker must survive moving the program and the destruction of the original
    auto original = std::make_unique<ast::Program>(typecheck("fun f() -> [num]\n  return [1, 2, 3]\n"));
    EXPECT(! original->hasError());
    ast::Program pgm{std::move(*original)};
    original.reset();
    ast::Type const * arrayType = pgm.root()->child(0)->type()->as<ast::Type::Function>()->returnType();
    EXPECT(arrayType->is<ast::Type::Array>());
    EXPECT(arrayType->as<ast::Type::Array>()->elementType() == pgm.numType());
    // and the moved program must know about them
    EXPECT(pgm.getOrCreateArrayType(pgm.numType()) == arrayType);
}

TEST(dolang, typechecker_local_assign) {
    ast::Program pgm = typecheck("fun f() -> num\n  let x: num = 42\n  x = 43\n  return x\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    EXPECT(fType != nullptr);
    EXPECT(fType->is<ast::Type::Function>());
    EXPECT(fType->as<ast::Type::Function>()->returnType() == pgm.numType());
}

TEST(dolang, typechecker_const_assign_invalid) {
    ast::Program pgm = typecheck("fun f() -> num\n  const x: num = 42\n  x = 43\n  return x\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "Cannot assign to constant x");
    EXPECT(pgm.errorLocation() == ast::Location{3, 3});
}

TEST(dolang, typechecker_function_call) {
    ast::Program pgm = typecheck("fun f(x: num) -> num\n  return x\nfun g() -> num\n  return f(42)\n");
    EXPECT(! pgm.hasError());
    ast::Type const * fType = pgm.root()->child(0)->type();
    ast::Type const * gType = pgm.root()->child(1)->type();
    EXPECT(fType != nullptr);
    EXPECT(gType != nullptr);
    EXPECT(fType->is<ast::Type::Function>());
    EXPECT(gType->is<ast::Type::Function>());
    EXPECT(fType->as<ast::Type::Function>()->returnType() == pgm.numType());
    EXPECT(gType->as<ast::Type::Function>()->returnType() == pgm.numType());
}

TEST(dolang, typechecker_void_variable_invalid) {
    for (char const * source : {
        "fun s()\n  return\nfun g()\n  let x = s()\n",
        "fun s()\n  return\nfun g()\n  const x = s()\n",
        "fun s()\n  return\nglobal x = s()\n",
        "fun s()\n  return\nconst x = s()\n",
    }) {
        ast::Program pgm = typecheck(source, true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == "Variable declaration cannot have type void");
    }
}

TEST(dolang, typechecker_function_assign_invalid) {
    ast::Program pgm = typecheck("fun f() -> num\n  return 42\nfun g()\n  f = f\n", true);
    EXPECT(pgm.hasError());
    EXPECT(pgm.errorMessage() == "Cannot assign to function f");
    EXPECT(pgm.errorLocation() == ast::Location{4, 3});
}

TEST(dolang, typechecker_function_variable_assign) {
    // unlike functions themselves, variables holding functions can be assigned
    ast::Program pgm = typecheck("fun f() -> num\n  return 42\nfun g()\n  let h = f\n  h = f\n");
    EXPECT(! pgm.hasError());
}

TEST(dolang, typechecker_compound_assign) {
    for (char const * source : {
        "fun f(x : num)\n  x += 1\n",
        "fun f(x : num)\n  x -= 1\n",
        "fun f(x : num)\n  x *= 2\n",
        "fun f(x : num)\n  x /= 2\n",
        // text only supports addition
        "fun f(x : text)\n  x += \"a\"\n",
    }) {
        ast::Program pgm = typecheck(source);
        EXPECT(! pgm.hasError());
    }
}

TEST(dolang, typechecker_compound_assign_invalid) {
    struct {
        char const * source;
        char const * error;
    } tests[] = {
        {"fun f(x : bool)\n  x += true\n", "Cannot perform addition assignment on variable of type bool"},
        {"fun f(x : bool)\n  x *= true\n", "Cannot perform arithmetic assignment on variable of type bool"},
        {"fun f(x : text)\n  x -= \"a\"\n", "Cannot perform arithmetic assignment on variable of type text"},
        {"fun f(x : num)\n  x += true\n", "Cannot assign value of type bool to variable of type num"},
        {"const x = 1\nfun f()\n  x += 1\n", "Cannot assign to constant x"},
    };
    for (auto const & t : tests) {
        ast::Program pgm = typecheck(t.source, true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == t.error);
    }
}

TEST(dolang, typechecker_unary_minus) {
    for (char const * source : {
        "fun f() -> num\n  return -42\n",
        "fun f(x : num) -> num\n  return -x\n",
        "fun f(x : num) -> num\n  return - -x\n",
        // the type of the operand is preserved
        "fun f(x : int) -> int\n  return -x\n",
    }) {
        ast::Program pgm = typecheck(source);
        EXPECT(! pgm.hasError());
    }
}

TEST(dolang, typechecker_unary_minus_invalid) {
    struct {
        char const * source;
        char const * error;
    } tests[] = {
        {"fun f(x : bool)\n  -x\n", "Cannot get negative value of type bool"},
        {"fun f(x : text)\n  -x\n", "Cannot get negative value of type text"},
        // errors in the operand are propagated
        {"fun f()\n  -y\n", "Unknown variable y"},
    };
    for (auto const & t : tests) {
        ast::Program pgm = typecheck(t.source, true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == t.error);
    }
}

TEST(dolang, typechecker_top_level_declarations) {
    ast::Program pgm = typecheck("global x = 1\nconst y = 2\nfun f()\n  x = y\n  f()\nglobal z = 3\n");
    EXPECT(! pgm.hasError());
}

TEST(dolang, typechecker_top_level_invalid) {
    // the invalid statement is always on the last line. TODO event assignments will be valid once we have events
    struct {
        char const * source;
        ast::Location loc;
        char const * found;
    } tests[] = {
        {"fun f()\n  return\nf()\n", {3, 2}, "Call"},
        {"global x = 1\nx\n", {2, 1}, "Identifier"},
        {"global x = 1\nx + 1\n", {2, 3}, "BinaryOp"},
        {"global x = 1\nx = 2\n", {2, 3}, "Assign"},
        {"global x = 1\nx += 2\n", {2, 3}, "Assign"},
        // not even function variables can be assigned
        {"fun f()\n  return\nglobal g = f\ng = f\n", {4, 3}, "Assign"},
    };
    for (auto const & t : tests) {
        ast::Program pgm = typecheck(t.source, true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == STR("Only global variable and function declarations are allowed at the top level, found " << t.found));
        EXPECT(pgm.errorLocation() == t.loc);
    }
}

TEST(dolang, typechecker_arrays) {
    {
        ast::Program pgm = typecheck("fun f() -> [num]\n  return [1, 2, 3]\n");
        EXPECT(! pgm.hasError());
    }
    {
        ast::Program pgm = typecheck("fun f() -> [num]\n  let x: [num] = [1, 2, 3]\n  return x\n");
        EXPECT(! pgm.hasError());
    }
    {
        ast::Program pgm = typecheck("fun f() -> [num]\n  let x: [num] = [1, true, 3]\n  return x\n", true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == "Incompatible element types in array literal");
    }
    { 
        ast::Program pgm = typecheck("fun f(x : [num]) -> [num]\n  return x\n");
        EXPECT(! pgm.hasError());
    }
    {
        ast::Program pgm = typecheck("fun f(x : [num]) -> num\n  return x[0]\n");
        EXPECT(! pgm.hasError());
    }
    {
        ast::Program pgm = typecheck("fun f(x : [num]) -> [num]\n  let y: [bool] = x\n  return y\n", true);
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == "Declared type [bool] is not assignable from value of type [num]");
    }
    {
        ast::Program pgm = typecheck("fun f(x : [[num]]) -> num\n  return x[2][3]\n");
        EXPECT(!pgm.hasError());
    }
    {
        ast::Program pgm = typecheck("fun f(x : [num]) -> num\n  x[3] = 67\n  return x[0]\n");
        EXPECT(!pgm.hasError());
    }
    {
        ast::Program pgm = typecheck("fun f(x : [num]) -> num\n  x[3] = [67]\n  return x[0]\n");
        EXPECT(pgm.hasError());
        EXPECT(pgm.errorMessage() == "Cannot assign value of type [num] to variable of type num");
    }
    /*
    {
        ast::Program pgm = typecheck("fun f() -> [num]\n  let x: [num] = []\n  return x\n");
        EXPECT(! pgm.hasError());
    }
        */
}
