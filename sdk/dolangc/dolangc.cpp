#include <iostream>

#include <kiddo/kiddo.h>
#include <kiddo/dolang/parser.h>
#include <kiddo/dolang/pretty_printer.h>
#include <kiddo/dolang/typechecker.h>
#include <kiddo/dolang/vm_compiler.h>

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

/** doLang standalone compiler for language experiments & testing.
 
    Usage: dolangc <source file>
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

    dolang::Context ctx;

    dolang::Parser parser{s, ctx};
    
    auto ast = parser.parse();
    if (ast == nullptr) {
        StringBuilder sb;
        sb.writer() << "Parse error " << ctx.errorLocation() << ": " << getError();
        std::cerr << sb.str().c_str() << std::endl;
        return 1;
    }
    if (dolang::Typechecker::check(ast.get(), ctx) == nullptr) {
        StringBuilder sb;
        if (ctx.hasError())
            sb.writer() << "Type error " << ctx.errorLocation() << ": " << getError();
        else
            sb.writer() << "Type error: " << getError();
        std::cerr << sb.str().c_str() << std::endl;
        return 1;
    }

    StringBuilder sb;
    dolang::ast::PrettyPrinter::print(sb.writer(), ast.get());
    std::cout << sb.str().c_str() << std::endl;

    auto program = dolang::Compiler::compile(ast->as<dolang::ast::Program>(), ctx);
    if (program == nullptr) {
        StringBuilder sb;
        sb.writer() << "Compiler error: " << (getError() != nullptr ? getError() : "unknown error");
        std::cerr << sb.str().c_str() << std::endl;
        return 1;
    }
    std::cout << "Compiled " << program->numFunctions() << " functions" << std::endl;

    return 0;
}    
