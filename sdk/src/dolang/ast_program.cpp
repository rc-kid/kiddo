#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang2::ast {

    Program::Program():
        root_{new ast::Block{Location{1, 1}}}
    { 

    }

    Program::~Program() {
        delete root_;
    }

}