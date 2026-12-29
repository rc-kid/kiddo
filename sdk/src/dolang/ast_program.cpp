#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast.h>

namespace kiddo::dolang::ast {

    Program::Program():
        root_{new ast::Block{Location{1, 1}}}
    { 
        void_ = getOrCreateNamedType(symbol("void"));
        int_ = getOrCreateNamedType(symbol("int"));
        num_ = getOrCreateNamedType(symbol("num"));
        bool_ = getOrCreateNamedType(symbol("bool"));
        text_ = getOrCreateNamedType(symbol("text"));
    }

    Program::~Program() {
        delete root_;
        for (auto & i : named_)
            delete i.second;
        for (auto & i : arrays_)
            delete i.second;
        for (auto * f : functions_)
            delete f;
    }

}