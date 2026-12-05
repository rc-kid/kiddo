#include <platform/tests.h>
#include <kiddo/dolang/vm.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {
    template<typename T>
    T run(Program const & program) {
        VM vm;
        vm.run(& program);
        return vm.getRegister<T>(0);
    }
}

TEST(dolang, vm_function_largestRegister) {
    Function f{
        Instruction::NOP(),
        Instruction::LOADI(0, 1),
        Instruction::LOADI(1, 2),
        Instruction::ADDI(3,4,5),
        Instruction::HALT()
    };
    EXPECT(f.numRegisters(), 6);
}

TEST(dolang, vm_addi) {
    Program p{Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::ADDI(0, 1, 2),
        Instruction::HALT()
    }};
    EXPECT(run<int32_t>(p), 3);
}

TEST(dolang, vm_subi) {
    Program p{Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::SUBI(0, 1, 2),
        Instruction::HALT()
    }};
    EXPECT(run<int32_t>(p), -1);
}