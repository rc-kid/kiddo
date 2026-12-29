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
        Instruction::LOADF(0, 42),
        Instruction::LOADF(1, 23),
        Instruction::ADDF(2, 0, 1),
        Instruction::RETV(2)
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
        Instruction::LOADF(0, 42),
        Instruction::LOADF(1, 23),
        Instruction::ADDF(2, 0, 1),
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
        Instruction::LOADF(2, 2),
        Instruction::LOADF(3, 3),
        Instruction::RETV(3)
    }));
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

