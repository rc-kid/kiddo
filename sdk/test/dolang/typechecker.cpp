#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/parser.h>
#include <kiddo/dolang/context.h>
#include <kiddo/dolang/typechecker.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    /** Parses the source
     */
    unique_ptr<ast::Node> parse(char const * source, Context & ctx) {
        MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
        Parser parser{stream, ctx};
        return parser.parse();
    }

    /** Parses and typechecks the source, returning the typechecked ast.
     */
    unique_ptr<ast::Node> typecheck(char const * source, Context & ctx) {
        auto result = TRY_ORELSE(parse(source, ctx), 
            LOG(LL_ERROR, kiddo::getError());
            ctx.clearError();
            return nullptr; // we were not expecting to fail in parser
        );
        TRY_ORELSE(Typechecker::check(result.get(), ctx), 
            LOG(LL_ERROR, kiddo::getError());
            ctx.clearError();
            return nullptr; // we were not expecting to fail in typechecker
        );
        return result;
    }

    bool fails(char const * source, Context & ctx) {
        auto result = TRY_ORELSE(parse(source, ctx), 
            ctx.clearError();
            return false; // we were not expecting to fail in parser
        );
        TRY_ORELSE(Typechecker::check(result.get(), ctx), 
            ctx.clearError();
            return true;
        );
        return false;
    }

} // anonymous namespace

TEST(dolang, typechecker_empty) {
    Context ctx;
    auto program = typecheck("\n", ctx);
    EXPECT(program->type == ctx.voidType());
}

TEST(dolang, typechecker_voidFunction_noArgs) {
    Context ctx;
    auto program = typecheck("fun f()\n  return\n", ctx);
    EXPECT(program->type == ctx.voidType());
    auto p = program->as<ast::Program>();
    CHECK(p != nullptr);
    EXPECT(p->size(), 1u);
    ast::Node * f = p->child(0);
    EXPECT(f->is<ast::NamedFunction>());
    // no arguments and void return
    EXPECT(f->type->as<FunctionSignature>()->type() == ctx.function(ctx.voidType(), {}));
    // returning number is an error
    EXPECT(fails("fun f()\n  return 42\n", ctx));
}

TEST(dolang, typechecker_numFunction_noArgs) {
    Context ctx;
    auto program = typecheck("fun f() -> num\n  return 42\n", ctx);
    EXPECT(program->type == ctx.voidType());
    auto p = program->as<ast::Program>();
    CHECK(p != nullptr);
    EXPECT(p->size(), 1u);
    ast::Node * f = p->child(0);
    EXPECT(f->is<ast::NamedFunction>());
    // no arguments and num return
    EXPECT(f->type->as<FunctionSignature>()->type() == ctx.function(ctx.numType(), {}));
    // expect failure when returning void from a function that returns num
    EXPECT(fails("fun f() -> num\n  return\n", ctx));
}

TEST(dolang, typechecker_numFunction_withArgs) {
    Context ctx;
    auto program = typecheck("fun f(a: num, b: num) -> num\n  return a\n", ctx);
    EXPECT(program->type == ctx.voidType());
    auto p = program->as<ast::Program>();
    CHECK(p != nullptr);
    EXPECT(p->size(), 1u);
    ast::Node * f = p->child(0);
    EXPECT(f->is<ast::NamedFunction>());
    // two arguments and num return
    EXPECT(f->type->as<FunctionSignature>()->type() == ctx.function(ctx.numType(), {ctx.numType(), ctx.numType()}));
}
