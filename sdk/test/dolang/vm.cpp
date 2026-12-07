#include <platform/tests.h>
#include <kiddo/dolang/vm.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {
    template<typename T>
    T run(Program const & program) {
        VM vm;
        vm.run(& program);
        return vm.r<T>(0);
    }

    int32_t nativeAdd(int32_t a, int32_t b) {
        return a + b;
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
    Program p;
    p << Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::ADDI(0, 1, 2),
        Instruction::HALT()
    };
    EXPECT(run<int32_t>(p), 3);
}

TEST(dolang, vm_subi) {
    Program p;
    p << Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::SUBI(0, 1, 2),
        Instruction::HALT()
    };
    EXPECT(run<int32_t>(p), -1);
}

TEST(dolang, vm_call) {
    Program p{};
    p << Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 4),
        Instruction::LOADI(3, 3),
        Instruction::CALL(0, 1, 2),
        Instruction::HALT()
    };
    p << Function{
        Instruction::ADDI(2, 0, 1),
        Instruction::RET32(2)
    };
    EXPECT(run<int32_t>(p), 7);
}

TEST(dolang, vm_nativeCall) {

    Program p;
    p << Function{
        Instruction::LOADI(1, 3),
        Instruction::LOADI(2, 33),
        Instruction::LOADI(3, 0),
        Instruction::CALL_NATIVE(0, 3, 1),
        Instruction::HALT()
    };
    p << NativeFunction{nativeAdd};
    EXPECT(run<int32_t>(p), 36);
}