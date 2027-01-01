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
        // explicitly run the static initializers
        vm.runStaticInitializer();
        // call the last function in the program
        return vm.run<RET>(program->numFunctions() - 1);
    }
}

TEST(dolang, eval_const_num) {
    EXPECT(eval<float>("fun f() -> num\n  return 42\n"), 42.0f);
    EXPECT(eval<float>("fun f() -> num\n  return 2 + 10\n"), 12.0f);
}

TEST(dolang, eval_if_stmt) {
    EXPECT(eval<float>("fun f() -> num\n  if true then\n    return 1\n  else\n    return 2\n"), 1.0f);
    EXPECT(eval<float>("fun f() -> num\n  if false then\n    return 1\n  else\n    return 2\n"), 2.0f);
}

TEST(dolang, eval_while_stmt) {
    // never entered
    EXPECT(eval<float>("fun f() -> num\n  while false do\n    return 1\n  return 2\n"), 2.0f);
    // return from inside the loop
    EXPECT(eval<float>("fun f() -> num\n  while true do\n    return 1\n  return 2\n"), 1.0f);
    // break, skips the rest of the body
    EXPECT(eval<float>("fun f() -> num\n  while true do\n    break\n    return 1\n  return 2\n"), 2.0f);
    EXPECT(eval<float>("fun f() -> num\n  while true do\n    if true then\n      break\n    return 1\n  return 2\n"), 2.0f);
}

TEST(dolang, eval_while_stmt_nested) {
    // inner break only leaves the inner loop
    EXPECT(eval<float>("fun f() -> num\n  while true do\n    while true do\n      break\n    return 1\n  return 2\n"), 1.0f);
    // and the break after it leaves the outer one
    EXPECT(eval<float>("fun f() -> num\n  while true do\n    while true do\n      break\n    break\n  return 2\n"), 2.0f);
}

TEST(dolang, eval_assignment) {
    EXPECT(eval<float>("fun f() -> num\n  let x: num = 0\n  x = 42\n  return x\n"), 42.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x: num = 0\n  let y: num = 0\n  x = 42\n  y = x + 1\n  return y\n"), 43.0f);
}

TEST(dolang, global_variable_read) {
    EXPECT(eval<float>("global x : num = 42\nfun f() -> num\n  return x\n"), 42.0f);
}

TEST(dolang, global_variable_write) {
    EXPECT(eval<float>("global x : num = 5\nfun f() -> num\n  x = 67\n  return x\n"), 67.0f);
}

TEST(dolang, eval_const_global) {
    EXPECT(eval<float>("const x : num = 42\nfun f() -> num\n  return x\n"), 42.0f);
    // globals and constants can be initialized from the previous ones
    EXPECT(eval<float>("const x : num = 40\nglobal y : num = x + 2\nfun f() -> num\n  return y\n"), 42.0f);
}

TEST(dolang, eval_const_local) {
    EXPECT(eval<float>("fun f() -> num\n  const x : num = 42\n  return x\n"), 42.0f);
}

TEST(dolang, eval_declaration_first_in_block) {
    // the temporary used by the condition must be released before the body declares its variables
    EXPECT(eval<float>("fun f() -> num\n  if true then\n    let x : num = 1\n    return x\n  return 2\n"), 1.0f);
    EXPECT(eval<float>("fun f() -> num\n  if false then\n    return 1\n  else\n    let x : num = 2\n    return x\n"), 2.0f);
    EXPECT(eval<float>("fun f() -> num\n  while true do\n    let x : num = 1\n    return x\n  return 2\n"), 1.0f);
    EXPECT(eval<float>("fun f() -> num\n  if true then\n    const x : num = 1\n    return x\n  return 2\n"), 1.0f);
}

TEST(dolang, eval_int) {
    EXPECT(eval<int32_t>("fun f() -> int\n  let x : int = 42\n  return x\n"), 42);
    EXPECT(eval<int32_t>("global x : int = 42\nfun f() -> int\n  const y : int = 2\n  return x * y - y + x\n"), 124);
    EXPECT(eval<int32_t>("fun f() -> int\n  let x : int = 3\n  x += x\n  x *= x\n  return -x\n"), -36);
    EXPECT(eval<int32_t>("fun f() -> bool\n  let x : int = 3\n  let y : int = 3\n  return x == y\n"), 1);
}

TEST(dolang, eval_shadowing) {
    // the outer variable is not affected by the inner one
    EXPECT(eval<float>("fun f() -> num\n  let x = 1\n  if true then\n    let x = 2\n    x = 3\n  return x\n"), 1.0f);
    // the inner one is used in its scope
    EXPECT(eval<float>("fun f() -> num\n  let x = 1\n  if true then\n    let x = 2\n    return x\n  return x\n"), 2.0f);
    // the initializer still sees the outer variable
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  if true then\n    let x = x + 1\n    return x\n  return x\n"), 6.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  if true then\n    const x = (x + 1) * (x - 1)\n    return x\n  return x\n"), 24.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  if true then\n    let x = x\n    x = 6\n  return x\n"), 5.0f);
    // globals, including in the initializer
    EXPECT(eval<float>("global x = 5\nfun f() -> num\n  let x = x + 1\n  return x\n"), 6.0f);
}

TEST(dolang, eval_sibling_scopes) {
    // same name in both cases and after them
    EXPECT(eval<float>("fun f() -> num\n  let r = 0\n  if false then\n    let x = 1\n    r = x\n  else\n    let x = 2\n    r = x\n  let x = 10\n  return r + x\n"), 12.0f);
    // variables declared after the scope reuse its slots, but not those of the outer variables
    EXPECT(eval<float>("fun f(a : num) -> num\n  let x = 1\n  if true then\n    let y = 2\n    let z = 3\n  let w = 4\n  return x * 10 + w\nfun g() -> num\n  return f(0)\n"), 14.0f);
    // the variable is initialized in every iteration
    EXPECT(eval<float>("fun f() -> num\n  let i = 0\n  let r = 0\n  while true do\n    let x = 1\n    x = x + i\n    r = r + x\n    i = i + 1\n    if i == 3 then\n      break\n  return r\n"), 6.0f);
}

TEST(dolang, eval_assignment_reads_target) {
    // the assigned variable must not be overwritten before the whole right hand side is evaluated
    EXPECT(eval<float>("fun f() -> num\n  let x : num = 5\n  x = x - 1\n  return x\n"), 4.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x : num = 5\n  x = 1 - x\n  return x\n"), -4.0f);
}

TEST(dolang, eval_function_call) {
    EXPECT(eval<float>("fun f() -> num\n  return 42\nfun g() -> num\n  return f()\n"), 42.0f);
}

TEST(dolang, eval_function_call_not_first) {
    // the called function must not be the first one, whose function value is 0 regardless of the encoding
    EXPECT(eval<float>("fun a() -> num\n  return 1\nfun f() -> num\n  return 42\nfun g() -> num\n  return f()\n"), 42.0f);
}

TEST(dolang, eval_function_call_args) {
    // subtraction, so that swapped arguments are detected
    EXPECT(eval<float>("fun f(a : num, b : num) -> num\n  return a - b\nfun g() -> num\n  return f(50, 8)\n"), 42.0f);
    // the target is also the argument
    EXPECT(eval<float>("fun f(a : num) -> num\n  return a + 1\nfun g() -> num\n  let x : num = 5\n  x = f(x)\n  return x\n"), 6.0f);
}

TEST(dolang, eval_function_call_nested) {
    EXPECT(eval<float>("fun f(a : num, b : num) -> num\n  return a - b\nfun g() -> num\n  return f(f(50, 1), f(10, 3))\n"), 42.0f);
    // results of the previous calls must survive the next ones
    EXPECT(eval<float>("fun f(a : num) -> num\n  return a + 1\nfun g() -> num\n  return f(1) + f(2) * f(3)\n"), 14.0f);
}

TEST(dolang, eval_function_call_void) {
    EXPECT(eval<float>("global y : num = 1\nfun f()\n  y = 42\nfun g() -> num\n  f()\n  return y\n"), 42.0f);
}

TEST(dolang, eval_function_call_in_global_initializer) {
    EXPECT(eval<float>("fun f() -> num\n  return 42\nglobal y : num = f()\nfun g() -> num\n  return y\n"), 42.0f);
}

TEST(dolang, eval_return_void) {
    // the returned void expression must still be evaluated
    EXPECT(eval<float>("global y : num = 1\nfun s()\n  y = 42\nfun f()\n  return s()\nfun g() -> num\n  f()\n  return y\n"), 42.0f);
    // return without value leaves the function early
    EXPECT(eval<float>("global y : num = 42\nfun f()\n  if true then\n    return\n  y = 1\nfun g() -> num\n  f()\n  return y\n"), 42.0f);
}

TEST(dolang, eval_recursive_function) {
    EXPECT(eval<float>("fun f(x: num) -> num\n  if x == 0 then\n    return 1\n  else\n    return x * f(x - 1)\nfun g() -> num\n  return f(5)\n"), 120.0f);
}

TEST(dolang, eval_compound_assignment) {
    // values are chosen so that each operator gives a different result and swapped operands are detected
    EXPECT(eval<float>("fun f() -> num\n  let x = 12\n  x += 4\n  return x\n"), 16.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 12\n  x -= 4\n  return x\n"), 8.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 12\n  x *= 4\n  return x\n"), 48.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 12\n  x /= 4\n  return x\n"), 3.0f);
    // division of nums is never integer division
    EXPECT(eval<float>("fun f() -> num\n  let x = 7\n  x /= 2\n  return x\n"), 3.5f);
}

TEST(dolang, eval_compound_assignment_global) {
    EXPECT(eval<float>("global x = 12\nfun f() -> num\n  x += 4\n  return x\n"), 16.0f);
    EXPECT(eval<float>("global x = 12\nfun f() -> num\n  x -= 4\n  return x\n"), 8.0f);
    EXPECT(eval<float>("global x = 12\nfun f() -> num\n  x *= 4\n  return x\n"), 48.0f);
    EXPECT(eval<float>("global x = 12\nfun f() -> num\n  x /= 4\n  return x\n"), 3.0f);
}

TEST(dolang, eval_compound_assignment_arg) {
    // the argument is a copy, so the caller's variable must not change (5 * 100 + 6)
    EXPECT(eval<float>("fun f(a : num) -> num\n  a += 1\n  return a\nfun g() -> num\n  let x = 5\n  let y = f(x)\n  return x * 100 + y\n"), 506.0f);
}

TEST(dolang, eval_compound_assignment_reads_target) {
    // the whole right hand side is a single operand, i.e. x - (x - 1) and not x - x - 1
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  x -= x - 1\n  return x\n"), 1.0f);
    EXPECT(eval<float>("global x = 5\nfun f() -> num\n  x -= x - 1\n  return x\n"), 1.0f);
    // both operands are the target
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  x *= x\n  return x\n"), 25.0f);
    // the target must survive a call on the right hand side
    EXPECT(eval<float>("fun f(a : num) -> num\n  return a + 1\nfun g() -> num\n  let x = 5\n  x *= f(x)\n  return x\n"), 30.0f);
    // same as x = x + f(), the target is read before the right hand side changes it
    EXPECT(eval<float>("global x = 1\nfun f() -> num\n  x = 10\n  return 5\nfun g() -> num\n  x += f()\n  return x\n"), 6.0f);
}

TEST(dolang, eval_compound_assignment_loop) {
    // sum of 1..10
    EXPECT(eval<float>("fun f() -> num\n  let n = 10\n  let sum = 0\n  while true do\n    if n == 0 then\n      break\n    sum += n\n    n -= 1\n  return sum\n"), 55.0f);
}

TEST(dolang, eval_unary_minus) {
    EXPECT(eval<float>("fun f() -> num\n  return -42\n"), -42.0f);
    EXPECT(eval<float>("fun f() -> num\n  return - -42\n"), 42.0f);
    EXPECT(eval<float>("fun f() -> num\n  return -(2 - 10)\n"), 8.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  return -x\n"), -5.0f);
    EXPECT(eval<float>("global x = 5\nfun f() -> num\n  return -x\n"), -5.0f);
    EXPECT(eval<float>("global x = -5\nfun f() -> num\n  return x\n"), -5.0f);
}

TEST(dolang, eval_unary_minus_in_expression) {
    // binds tighter than the binary operators
    EXPECT(eval<float>("fun f() -> num\n  return -2 + 10\n"), 8.0f);
    EXPECT(eval<float>("fun f() -> num\n  return 10 - -2\n"), 12.0f);
    EXPECT(eval<float>("fun f() -> num\n  return 3 * -2\n"), -6.0f);
    // but not than a call
    EXPECT(eval<float>("fun f(a : num) -> num\n  return a + 1\nfun g() -> num\n  return -f(5)\n"), -6.0f);
    EXPECT(eval<float>("fun f(a : num) -> num\n  return a + 1\nfun g() -> num\n  return f(-5)\n"), -4.0f);
}

TEST(dolang, eval_unary_minus_keeps_operand) {
    // negating a variable must not change the variable itself
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  let y = -x\n  return x\n"), 5.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  let y = -x\n  return y\n"), -5.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  let y = 0\n  y = -x\n  return x * 100 + y\n"), 495.0f);
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  return x - -x\n"), 10.0f);
    EXPECT(eval<float>("global x = 5\nfun f() -> num\n  let y = -x\n  return x\n"), 5.0f);
    // unless it is assigned back
    EXPECT(eval<float>("fun f() -> num\n  let x = 5\n  x = -x\n  return x\n"), -5.0f);
}
