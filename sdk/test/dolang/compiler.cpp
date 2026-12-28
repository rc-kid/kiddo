#include <platform/tests.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>
#include <kiddo/dolang/compiler.h>

using namespace kiddo;
using namespace kiddo::dolang2;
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

TEST(dolang2, compiler_empty) {
    auto program = compile("\n");
    EXPECT(program != nullptr);
}

TEST(dolang2, compiler_voidFunction_noArgs) {
    auto program = compile("fun f()\n  return\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{0, {
        Instruction::RET()
    }}));
}

TEST(dolang2, compiler_numFunction_noArgs) {
    auto program = compile("fun f() -> num\n  return 42 + 23\n");
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), vm::Function{0, {
        Instruction::LOADF(0, 42),
        Instruction::LOADF(1, 23),
        Instruction::ADDF(2, 0, 1),
        Instruction::RETV(2)
    }}));
}
