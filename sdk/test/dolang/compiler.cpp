#include <platform/tests.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>
#include <kiddo/dolang/compiler.h>

using namespace kiddo;
using namespace kiddo::dolang;
using vm::Instruction;

namespace {

    /** Parses, typechecks and compiles the source, returning the compiled program, or nullptr if any of the stages fails.
     */
    unique_ptr<vm::Program> compile(char const * source) {
        ast::Program pgm = ast::Parser::parse(source);
        if (! pgm.hasError())
            ast::Typechecker::typecheck(pgm);
        if (pgm.hasError()) {
            // we were not expecting to fail in parser or typechecker
            LOG(LL_ERROR, "Unexpected error: " << pgm.errorMessage() << " at " << pgm.errorLocation());
            return nullptr;
        }
        // compilation must succeed, failure here is a bug in the compiler
        return Compiler::compile(pgm);
    }

    /** Compares the compiled function against the expected one, printing both if they differ.
     */
    bool sameFunction(vm::Function const * actual, vm::Function const & expected) {
        if (*actual == expected)
            return true;
        LOG(LL_ERROR, "Function mismatch, expected:\n    " << expected << "\ngot:\n    " << *actual);
        return false;
    }

} // anonymous namespace

TEST(dolang, compiler_empty) {
    auto program = compile("\n");
    EXPECT(program != nullptr);
}

TEST(dolang, compiler_voidFunction_noArgs) {
    auto program = compile("fun f()\n  return\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::RET()
    }));
}

TEST(dolang, compiler_numFunction_noArgs) {
    auto program = compile("fun f() -> num\n  return 42 + 23\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::LOADF(1, 42),
        Instruction::LOADF(2, 23),
        Instruction::ADDF(0, 1, 2),
        Instruction::RETV(0)
    }));
}

TEST(dolang, compiler_numFunction_args) {
    auto program = compile("fun f(a : num, b : num) -> num\n  return a + b\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::ADDF(2, 0, 1),
        Instruction::RETV(2)
    }));
}

TEST(dolang, compiler_emitImplicitReturn) {
    auto program = compile("fun f()\n  42 + 23\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::LOADF(1, 42),
        Instruction::LOADF(2, 23),
        Instruction::ADDF(0, 1, 2),
        Instruction::RET()
    }));
}

TEST(dolang, compiler_if) {
    auto program = compile("fun f(a : bool)\n  if a then\n    return\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    // branch offsets are relative to the instruction after the branch
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::BRIF(0, 2),    // to the implicit return
        Instruction::RET(),
        Instruction::BR(0),         // to the implicit return
        Instruction::RET()
    }));
}

TEST(dolang, compiler_ifElse) {
    auto program = compile("fun f(a : bool) -> num\n  if a then\n    1\n  else\n    2\n  return 3\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::BRIF(0, 2),    // to the else case
        Instruction::LOADF(1, 1),
        Instruction::BR(1),         // after the else case
        Instruction::LOADF(1, 2),
        Instruction::LOADF(1, 3),
        Instruction::RETV(1)
    }));
}

TEST(dolang, compiler_while) {
    auto program = compile("fun f(a : bool)\n  while a do\n    1\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::BRIF(0, 2),    // after the loop
        Instruction::LOADF(1, 1),
        Instruction::BR(-3),        // back to the condition
        Instruction::RET()
    }));
}

TEST(dolang, compiler_while_conditionIsReevaluated) {
    auto program = compile("fun f()\n  while true do\n    1\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::LOADI(0, 1),
        Instruction::BRIF(0, 2),    // after the loop
        Instruction::LOADF(0, 1),    // reuses the register of the condition
        Instruction::BR(-4),        // back to the code calculating the condition, not just to the branch
        Instruction::RET()
    }));
}

TEST(dolang, compiler_while_breakContinue) {
    auto program = compile("fun f(a : bool, b : bool)\n  while a do\n    if b then\n      break\n    else\n      continue\n    1\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::BRIF(0, 6),    // after the loop
        Instruction::BRIF(1, 2),    // to the else case
        Instruction::BR(4),         // break, after the loop
        Instruction::BR(1),         // after the else case
        Instruction::BR(-5),        // continue, back to the condition
        Instruction::LOADF(2, 1),
        Instruction::BR(-7),        // back to the condition
        Instruction::RET()
    }));
}

TEST(dolang, compiler_while_nested) {
    // break and continue always belong to the innermost loop, and to the outer one again after the inner loop ends
    {
        auto program = compile("fun f(a : bool, b : bool)\n  while a do\n    while b do\n      break\n    break\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::BRIF(0, 5),    // after the outer loop
            Instruction::BRIF(1, 2),    // after the inner loop
            Instruction::BR(1),         // inner break, after the inner loop
            Instruction::BR(-3),        // back to the inner condition
            Instruction::BR(1),         // outer break, after the outer loop
            Instruction::BR(-6),        // back to the outer condition
            Instruction::RET()
        }));
    }
    {
        auto program = compile("fun f(a : bool, b : bool)\n  while a do\n    while b do\n      continue\n    continue\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::BRIF(0, 5),    // after the outer loop
            Instruction::BRIF(1, 2),    // after the inner loop
            Instruction::BR(-2),        // inner continue, back to the inner condition
            Instruction::BR(-3),        // back to the inner condition
            Instruction::BR(-5),        // outer continue, back to the outer condition
            Instruction::BR(-6),        // back to the outer condition
            Instruction::RET()
        }));
    }
}

TEST(dolang, compiler_scopes_reuse_slots) {
    auto program = compile("fun f(a : bool) -> num\n  if a then\n    let x = 1\n  else\n    let y = 2\n  let z = 3\n  return z\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::BRIF(0, 2),    // to the else case
        Instruction::LOADF(1, 1),
        Instruction::BR(1),         // after the else case
        Instruction::LOADF(1, 2),
        Instruction::LOADF(1, 3),
        Instruction::RETV(1)
    }));
}

TEST(dolang, compiler_let) {
    {
        // literals are loaded directly to the variable
        auto program = compile("fun f() -> num\n  let x : num = 42\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(0, 42),
            Instruction::RETV(0)
        }));
    }
    {
        // other types than num
        auto program = compile("fun f() -> bool\n  let x : bool = true\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADI(0, 1),
            Instruction::RETV(0)
        }));
    }
    {
        // copying another variable needs a move
        auto program = compile("fun f(a : num) -> num\n  let x : num = a\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::MOV(1, 0),
            Instruction::RETV(1)
        }));
    }
    {
        // globals are loaded directly to the variable
        auto program = compile("global g : num = 5\nfun f() -> num\n  let x : num = g\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOAD_GLOBAL(0, 0),
            Instruction::RETV(0)
        }));
    }
    {
        // only the result goes to the variable, operands use temporaries
        auto program = compile("fun f(a : num) -> num\n  let x : num = 1 - a\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(2, 1),
            Instruction::SUBF(1, 2, 0),
            Instruction::RETV(1)
        }));
    }
    {
        // same for nested expressions
        auto program = compile("fun f(a : num) -> num\n  let x : num = (a + 1) * (a + 2)\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(3, 1),
            Instruction::ADDF(2, 0, 3),
            Instruction::LOADF(4, 2),
            Instruction::ADDF(3, 0, 4),
            Instruction::MULF(1, 2, 3),
            Instruction::RETV(1)
        }));
    }
}

TEST(dolang, compiler_const) {
    {
        // literals are loaded directly to the variable
        auto program = compile("fun f() -> num\n  const x : num = 42\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(0, 42),
            Instruction::RETV(0)
        }));
    }
    {
        // other types than num
        auto program = compile("fun f() -> bool\n  const x : bool = true\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADI(0, 1),
            Instruction::RETV(0)
        }));
    }
    {
        // copying another variable needs a move
        auto program = compile("fun f(a : num) -> num\n  const x : num = a\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::MOV(1, 0),
            Instruction::RETV(1)
        }));
    }
    {
        // globals are loaded directly to the variable
        auto program = compile("global g : num = 5\nfun f() -> num\n  const x : num = g\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOAD_GLOBAL(0, 0),
            Instruction::RETV(0)
        }));
    }
    {
        // only the result goes to the variable, operands use temporaries
        auto program = compile("fun f(a : num) -> num\n  const x : num = 1 - a\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(2, 1),
            Instruction::SUBF(1, 2, 0),
            Instruction::RETV(1)
        }));
    }
    {
        // same for nested expressions
        auto program = compile("fun f(a : num) -> num\n  const x : num = (a + 1) * (a + 2)\n  return x\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(3, 1),
            Instruction::ADDF(2, 0, 3),
            Instruction::LOADF(4, 2),
            Instruction::ADDF(3, 0, 4),
            Instruction::MULF(1, 2, 3),
            Instruction::RETV(1)
        }));
    }
}

TEST(dolang, compiler_assign) {
    {
        // the target is read before it is overwritten, no extra move is needed
        auto program = compile("fun f(a : num) -> num\n  a = 1 - a\n  return a\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(1, 1),
            Instruction::SUBF(0, 1, 0),
            Instruction::RETV(0)
        }));
    }
}

TEST(dolang, compiler_compound_assign) {
    {
        // locals are updated in place
        auto program = compile("fun f(a : num) -> num\n  a -= 1\n  return a\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOADF(1, 1),
            Instruction::SUBF(0, 0, 1),
            Instruction::RETV(0)
        }));
    }
    {
        // globals are loaded, updated and stored back
        auto program = compile("global x = 5\nfun f()\n  x -= 1\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::LOAD_GLOBAL(0, 0),
            Instruction::LOADF(1, 1),
            Instruction::SUBF(2, 0, 1),
            Instruction::STORE_GLOBAL(2, 0),
            Instruction::RET()
        }));
    }
}

TEST(dolang, compiler_unary_minus) {
    {
        // the operand is a local variable, so the result must go to a temporary
        auto program = compile("fun f(a : num) -> num\n  return -a\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::NEGF(1, 0),
            Instruction::RETV(1)
        }));
    }
    {
        // integers use integer instructions
        auto program = compile("fun f(a : int) -> int\n  return -a\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::NEGI(1, 0),
            Instruction::RETV(1)
        }));
    }
    {
        // assigning back to the operand is done in place
        auto program = compile("fun f(a : num) -> num\n  a = -a\n  return a\n");
        CHECK(program != nullptr);
        CHECK(program->numFunctions() == 1u);
        EXPECT(sameFunction(program->function(0), vm::Function{
            Instruction::NEGF(0, 0),
            Instruction::RETV(0)
        }));
    }
}

/*

TEST(dolang, compiler_recursiveFunction) {
    auto program = compile("fun fact(a : num) -> num\n  if a == 0 then\n    return 1\n  else\n    return a * fact(a - 1)\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{
        Instruction::LOADF(2, 0),
        //Instruction::EQF(3, 0, 2),
        //Instruction::JUMPZ(3, 5),
        //Instruction::LOADF(4, 1),
        //Instruction::RETV(4),
        //Instruction::LOADF(5, 1),
        //Instruction::SUBF(6, 0, 5),
        //Instruction::CALLF(7, 0, 6),
        //Instruction::MULF(8, 0, 7),
        Instruction::RETV(8)
    }));
}
*/

