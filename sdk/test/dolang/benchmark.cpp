#include <platform/tests.h>
#include <kiddo/apps/benchmarks/dolang/benchmark.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {

    /** Runs all units of the benchmark program and returns the sum of their results. 
     */
    template<typename T>
    T runBenchmark(uint32_t numUnits, char const * type) {
        DoLangBenchmarkSource source{numUnits, type};
        ast::Program pgm = ast::Parser::parse(source);
        if (! pgm.hasError())
            ast::Typechecker::typecheck(pgm);
        if (pgm.hasError())
            throw std::runtime_error(STR("Unexpected error: " << pgm.errorMessage() << " at " << pgm.errorLocation()).c_str());
        auto code = Compiler::compile(pgm);
        ASSERT(code->numFunctions() == numUnits * DoLangBenchmarkSource::UNIT_FUNCTIONS);
        vm::VM vm{*code};
        vm.runStaticInitializer();
        T result = 0;
        for (uint32_t i = 1; i <= numUnits; ++i)
            result += vm.run<T>(i * DoLangBenchmarkSource::UNIT_FUNCTIONS - 1);
        return result;
    }
}

TEST(dolang, benchmark_source) {
    for (uint32_t units : {1, 5, 100}) {
        DoLangBenchmarkSource source{units, "num"};
        uint32_t lines = 0;
        while (auto c = source.readByte())
            if (*c == '\n')
                ++lines;
        EXPECT(lines == units * DoLangBenchmarkSource::UNIT_LINES);
    }
}

TEST(dolang, benchmark_source_unit_names) {
    // the names change their length between units 9 and 10
    DoLangBenchmarkSource source{100, "num"};
    for (uint32_t unit = 0; unit < 100; ++unit) {
        EXPECT(source.readString('\n') == STR("global total" << unit << ": num = 0"));
        EXPECT(source.readString('\n') == STR("fun poly" << unit << "(x: num, y: num) -> num"));
        for (uint32_t i = 2; i < DoLangBenchmarkSource::UNIT_LINES; ++i)
            source.readString('\n');
    }
    EXPECT(source.eof());
}

TEST(dolang, benchmark_num_int_same_result) {
    for (uint32_t units : {1, 5, 12}) {
        float n = runBenchmark<float>(units, "num");
        int32_t i = runBenchmark<int32_t>(units, "int");
        EXPECT(i != 0);
        EXPECT(static_cast<int32_t>(n) == i);
    }
}
