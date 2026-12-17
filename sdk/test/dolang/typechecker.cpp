#include <cstring>

#include <platform/tests.h>
#include <kiddo/dolang/parser.h>
#include <kiddo/dolang/metadata.h>
#include <kiddo/dolang/typechecker.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    /** Parses the source
     */
    unique_ptr<ast::Node> parse(char const * source, meta::Context & ctx) {
        MemoryReadStream stream{immutable_ptr<uint8_t>{reinterpret_cast<uint8_t const *>(source), static_cast<uint32_t>(std::strlen(source))}};
        Parser parser{stream, ctx};
        return parser.parse();
    }

    /** Parses and typechecks the source, returning the typechecked ast.
     */
    unique_ptr<ast::Node> typecheck(char const * source, meta::Context & ctx) {
        auto result = parse(source, ctx);
        Typechecker::check(result.get(), ctx);
        return result;
    }

} // anonymous namespace

TEST(dolang, typechecker_empty) {
    meta::Context ctx;
    auto program = typecheck("\n", ctx);
    EXPECT(program->type == ctx.voidType());
}

TEST(dolang, typechecker_emptyFunction) {
    meta::Context ctx;
    auto program = typecheck("fun f()\n  return\n", ctx);
    EXPECT(program->type == ctx.voidType());
    auto p = program->as<ast::Program>();
    CHECK(p != nullptr);
    EXPECT(p->size(), 1u);
    ast::Node * f = p->child(0);
    EXPECT(f->is<ast::NamedFunction>());
    // no arguments and void return
    EXPECT(f->type == ctx.function(ctx.voidType(), {}));
}

TEST(dolang, typechecker_numFunction_noArgs) {
    meta::Context ctx;
    auto program = typecheck("fun f() -> num\n  return 42\n", ctx);
    EXPECT(program->type == ctx.voidType());
    auto p = program->as<ast::Program>();
    CHECK(p != nullptr);
    EXPECT(p->size(), 1u);
    ast::Node * f = p->child(0);
    EXPECT(f->is<ast::NamedFunction>());
    // no arguments and num return
    EXPECT(f->type == ctx.function(ctx.numType(), {}));
}
