#include <platform/tests.h>
#include <kiddo/dolang/vm.h>
#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>
#include <kiddo/dolang/compiler.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    template<typename RET> 
    RET eval(char const * source) {
        ast::Program pgm = ast::Parser::parse(source);
        if (pgm.hasError())
            throw std::runtime_error(STR("Unexpected parser error: " << pgm.errorMessage() << " at " << pgm.errorLocation()).c_str());
        ast::Typechecker::typecheck(pgm);
        if (pgm.hasError())
            throw std::runtime_error(STR("Unexpected type error: " << pgm.errorMessage() << " at " << pgm.errorLocation()).c_str());
        auto program = Compiler::compile(pgm);
        ASSERT(program != nullptr);
        vm::VM vm{*program};
        return vm.run<RET>(0);
    }
}

TEST(dolang, eval_const_num) {
    EXPECT(eval<float>("fun f() -> num\n  return 42\n"), 42.0f);
    EXPECT(eval<float>("fun f() -> num\n  return 2 + 10\n"), 12.0f);
}

TEST(dolang, if_stmt) {
    EXPECT(eval<float>("fun f() -> num\n  if true then\n    return 1\n  else\n    return 2\n"), 1.0f);
    EXPECT(eval<float>("fun f() -> num\n  if false then\n    return 1\n  else\n    return 2\n"), 2.0f);
}