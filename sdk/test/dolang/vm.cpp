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
TEST(dolang, vm_encoding_negativeImmediates) {
    EXPECT(Instruction::LOADI(3, -1).imm_i16(), -1);
    EXPECT(Instruction::LOADI(3, -32768).imm_i16(), -32768);
    EXPECT(Instruction::LOADI(3, 32767).imm_i16(), 32767);
    EXPECT(Instruction::LOADI(3, -1).target(), 3);
    EXPECT(Instruction::BR(-5).imm_i16(), -5);
    Instruction ins = Instruction::BREQ32(-3, 7, 9);
    EXPECT(ins.imm_i8(), -3);
    EXPECT(ins.source1(), 7);
    EXPECT(ins.source2(), 9);
    ins = Instruction::BREQ32(-128, 255, 254);
    EXPECT(ins.imm_i8(), -128);
    EXPECT(ins.source1(), 255);
    EXPECT(ins.source2(), 254);
    EXPECT(Instruction::BREQ32(127, 1, 2).imm_i8(), 127);
}

TEST(dolang, vm_loadi_negative) {
    Program p;
    p << Function{
        Instruction::LOADI(0, -42),
        Instruction::HALT()
    };
    EXPECT(run<int32_t>(p), -42);
}

TEST(dolang, vm_function_largestRegister_branch) {
    Function f{
        Instruction::LOADI(0, 1),
        Instruction::BRLTI(-1, 3, 10),
        Instruction::HALT()
    };
    EXPECT(f.numRegisters(), 11);
}

TEST(dolang, vm_backwardBranch_i16) {
    // r0 = 0, r1 = 3, r2 = 1; do { r0 += r2; r1 -= r2; } while (r1)
    Program p;
    p << Function{
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 3),
        Instruction::LOADI(2, 1),
        Instruction::ADDI(0, 0, 2),
        Instruction::SUBI(1, 1, 2),
        Instruction::BRIT(1, -3),
        Instruction::HALT()
    };
    EXPECT(run<int32_t>(p), 3);
}

TEST(dolang, vm_backwardBranch_i8) {
    // sum of 5..1 using compare & branch
    Program p;
    p << Function{
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::LOADI(3, 1),
        Instruction::ADDI(0, 0, 1),
        Instruction::SUBI(1, 1, 3),
        Instruction::BRGTI(-3, 1, 2),
        Instruction::HALT()
    };
    EXPECT(run<int32_t>(p), 15);
}

TEST(dolang, vm_ret64) {
    Program p;
    p << Function{
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 0),
        Instruction::LOADI(2, 1),
        Instruction::CALL(0, 2, 3),
        Instruction::HALT()
    };
    p << Function{
        Instruction::LOADI(0, 1),
        Instruction::LOADI(1, 2),
        Instruction::RET64(0)
    };
    EXPECT(run<uint64_t>(p), (uint64_t{2} << 32) | 1);
}

TEST(dolang, vm_globals_above255) {
    Program p;
    p.addGlobalSlots(300);
    p << Function{
        Instruction::LOADI(1, 11),
        Instruction::LOADI(2, 22),
        Instruction::STORE_GLOBAL32(1, 0),
        Instruction::STORE_GLOBAL32(2, 256),
        Instruction::LOAD_GLOBAL32(3, 0),
        Instruction::LOAD_GLOBAL32(4, 256),
        Instruction::SUBI(0, 4, 3),
        Instruction::HALT()
    };
    EXPECT(run<int32_t>(p), 11);
}
