#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/parser.h>
#include <kiddo/dolang/context.h>
#include <kiddo/dolang/typechecker.h>
#include <kiddo/dolang/vm_compiler.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    /** Parses, typechecks and compiles the source, returning the compiled program, or nullptr if any of the stages fails.
     */
    unique_ptr<Program> compile(char const * source, Context & ctx) {
        MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
        Parser parser{stream, ctx};
        auto ast = TRY_ORELSE(parser.parse(),
            LOG(LL_ERROR, kiddo::getError());
            ctx.clearError();
            return nullptr; // we were not expecting to fail in parser
        );
        TRY_ORELSE(Typechecker::check(ast.get(), ctx),
            LOG(LL_ERROR, kiddo::getError());
            ctx.clearError();
            return nullptr; // we were not expecting to fail in typechecker
        );
        ast::Program const * program = ast->as<ast::Program>();
        ASSERT(program != nullptr);
        // compilation must succeed, failure here is a bug in the compiler
        return Compiler::compile(program, ctx);
    }

    /** Compares the compiled function against the expected one, printing both if they differ.
     */
    bool sameFunction(Function const * actual, Function const & expected) {
        if (*actual == expected)
            return true;
        LOG(LL_ERROR, "Function mismatch, expected:\n    " << expected << "\ngot:\n    " << *actual);
        return false;
    }

} // anonymous namespace

TEST(dolang, compiler_empty) {
    Context ctx;
    auto program = compile("\n", ctx);
    EXPECT(program != nullptr);
}

TEST(dolang, compiler_voidFunction_noArgs) {
    Context ctx;
    auto program = compile("fun f()\n  return\n", ctx);
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), Function{0, {
        Instruction::RET()
    }}));
}

TEST(dolang, compiler_numFunction_noArgs) {
    Context ctx;
    auto program = compile("fun f() -> num\n  return 42 + 23\n", ctx);
    CHECK(program != nullptr);
    CHECK(program->numFunctions() == 1u);
    EXPECT(sameFunction(program->function(0), Function{0, {
        Instruction::LOADF(0, 42),
        Instruction::LOADF(1, 23),
        Instruction::ADDF(2, 0, 1),
        Instruction::RETV(2)
    }}));
}
