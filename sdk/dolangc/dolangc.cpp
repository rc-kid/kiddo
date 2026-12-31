#include <cstring>
#include <fstream>
#include <iostream>

#include <kiddo/kiddo.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>
#include <kiddo/dolang/compiler.h>
#include <kiddo/dolang/vm.h>

namespace kiddo::hal::device {
    void initializeNoWindow();
}

using namespace kiddo;

unique_ptr<uint8_t> readFile(char const * path, size_t & size) {
    std::ifstream f{path, std::ios::binary | std::ios::ate};
    if (!f)
        return nullptr;
    size = static_cast<size_t>(f.tellg());
    f.seekg(0, std::ios::beg);
    unique_ptr<uint8_t> data = unique_ptr<uint8_t>(new uint8_t[size]);
    if (!f.read(reinterpret_cast<char *>(data.get()), size)) {
        return nullptr;
    }
    return data;
}

/** Finds top-level function of given name. Returns nullptr if there is none, otherwise also sets the index of the function in the compiled program.
 
    The compiler assigns the indices to top level functions in the order of their declaration. 
 */
dolang::ast::Function const * findFunction(dolang::ast::Program const & ast, char const * name, uint32_t & index) {
    index = 0;
    for (dolang::ast::Node const * child : *ast.root()) {
        if (child->kind() != dolang::ast::Kind::Function)
            continue;
        auto f = static_cast<dolang::ast::Function const *>(child);
        if (std::strcmp(f->name()->symbol().c_str(), name) == 0)
            return f;
        ++index;
    }
    return nullptr;
}

/** doLang standalone compiler for language experiments & testing.
 
    Usage: dolangc <source file>

    Compiles the program and prints its AST and bytecode. Then initializes the globals and if there is a function called main, runs it and prints its result. NOTE that the main function is only a convention of this tool, the language itself has none. 
 */
int main(int argc, char * argv[]) {
    hal::device::initializeNoWindow();
    std::cout << "dolang compiler version 0.1.0" << std::endl;
    if (argc != 2) {
        std::cerr << "Usage: dolangc <source file>" << std::endl;
        return 1;
    }
    // process the source file - first load the entire file into memory, then create memory stream for the dolang frontend to read from
    size_t size = 0;
    auto file = readFile(argv[1], size);
    if (file == nullptr) {
        std::cerr << "Error: Could not open file " << argv[1] << std::endl;
        return 1;
    }
    MemoryStream s{std::move(file), static_cast<uint32_t>(size)};

    dolang::ast::Program ast = dolang::ast::Parser::parse(s);
    if (ast.hasError()) {
        std::cerr << STR("Parse error " << ast.errorLocation() << ": " << ast.errorMessage()).c_str() << std::endl;
        return 1;
    }
    dolang::ast::Typechecker::typecheck(ast);
    if (ast.hasError()) {
        std::cerr << STR("Type error " << ast.errorLocation() << ": " << ast.errorMessage()).c_str() << std::endl;
        return 1;
    }

    StringBuilder sb;
    Writer w = sb.writer();
    static_cast<dolang::ast::Node const *>(ast.root())->printTo(w);
    std::cout << sb.str().c_str() << std::endl;

    auto program = dolang::Compiler::compile(ast);
    std::cout << "Compiled " << program->numFunctions() << " functions" << std::endl;
    std::cout << STR("static initializer, " << *program->staticInitializer()).c_str() << std::endl;
    for (uint32_t i = 0; i < program->numFunctions(); ++i)
        std::cout << STR("function " << i << ", " << *program->function(i)).c_str() << std::endl;

    // run the program
    dolang::vm::VM vm{*program};
    vm.runStaticInitializer();
    uint32_t mainIndex;
    auto main = findFunction(ast, "main", mainIndex);
    if (main == nullptr) {
        std::cout << "No main function, nothing to run" << std::endl;
        return 0;
    }
    if (main->numChildren() != 0) {
        std::cerr << "Error: The main function must not have any arguments" << std::endl;
        return 1;
    }
    auto returnType = main->type()->as<dolang::ast::Type::Function>()->returnType();
    if (returnType == ast.voidType()) {
        vm.run(mainIndex);
        std::cout << "main finished" << std::endl;
    } else if (returnType == ast.numType()) {
        std::cout << "main returned " << vm.run<float>(mainIndex) << std::endl;
    } else if (returnType == ast.intType()) {
        std::cout << "main returned " << vm.run<int32_t>(mainIndex) << std::endl;
    } else if (returnType == ast.boolType()) {
        std::cout << "main returned " << (vm.run<int32_t>(mainIndex) != 0 ? "true" : "false") << std::endl;
    } else {
        std::cerr << STR("Error: Cannot print main result of type " << *returnType).c_str() << std::endl;
        return 1;
    }

    return 0;
}    
