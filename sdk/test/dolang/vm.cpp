#include <platform/tests.h>
#include <kiddo/dolang/vm.h>

using namespace kiddo;
using namespace kiddo::dolang;

namespace {
    template<typename T>
    T run(Program const & program) {
        VM vm{program};
        return vm.run<T>(0);
    }

    int32_t nativeAdd(int32_t a, int32_t b) {
        return a + b;
    }

    /** VM used by native functions that call back into the VM.
     */
    VM * callbackVM = nullptr;

    int32_t nativeCallback(int32_t x) {
        return callbackVM->run<int32_t>(1, x, int32_t{2});
    }

    int32_t nativeCallbackVoid(int32_t) {
        callbackVM->run(1);
        return 0;
    }

}

TEST(dolang, vm_function_largestRegister) {
    Function f{
        Instruction::NOP(),
        Instruction::LOADI(0, 1),
        Instruction::LOADI(1, 2),
        Instruction::ADDI(3,4,5),
        Instruction::RET()
    };
    EXPECT(f.numRegisters(), 6);
}

TEST(dolang, vm_addi) {
    Program p;
    p << Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::ADDI(0, 1, 2),
        Instruction::RET32(0)
    };
    EXPECT(run<int32_t>(p), 3);
}

TEST(dolang, vm_subi) {
    Program p;
    p << Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::SUBI(0, 1, 2),
        Instruction::RET32(0)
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
        Instruction::RET32(0)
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
        Instruction::RET32(0)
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
        Instruction::RET32(0)
    };
    EXPECT(run<int32_t>(p), -42);
}

TEST(dolang, vm_function_largestRegister_branch) {
    Function f{
        Instruction::LOADI(0, 1),
        Instruction::BRLTI(-1, 3, 10),
        Instruction::RET()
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
        Instruction::RET32(0)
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
        Instruction::RET32(0)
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
        Instruction::RET64(0)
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
        Instruction::RET32(0)
    };
    EXPECT(run<int32_t>(p), 11);
}

TEST(dolang, vm_run_args) {
    Program p;
    p << Function{
        Instruction::SUBI(2, 0, 1),
        Instruction::RET32(2)
    };
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{10}, int32_t{3}), 7);
    EXPECT(vm.run<int32_t>(0, int32_t{3}, int32_t{10}), -7);
}

TEST(dolang, vm_run_args64) {
    // f(uint64_t a, int32_t b) returns a (a is in r0-r1, b in r2)
    Program p;
    p << Function{
        Instruction::RET64(0)
    };
    VM vm{p};
    uint64_t x = (uint64_t{0xdeadbeef} << 32) | 0x12345678;
    EXPECT(vm.run<uint64_t>(0, x, int32_t{5}), x);
}

TEST(dolang, vm_run_nonZeroFunction) {
    Program p;
    p << Function{
        Instruction::LOADI(0, 1),
        Instruction::RET32(0)
    };
    p << Function{
        Instruction::LOADI(0, 2),
        Instruction::RET32(0)
    };
    VM vm{p};
    EXPECT(vm.run<int32_t>(1), 2);
    EXPECT(vm.run<int32_t>(0), 1);
}

TEST(dolang, vm_run_void_globalsPersist) {
    // void inc() { ++g; }  int get() { return g; }
    Program p;
    p.addGlobalSlots(1);
    p << Function{
        Instruction::LOAD_GLOBAL32(0, 0),
        Instruction::LOADI(1, 1),
        Instruction::ADDI(0, 0, 1),
        Instruction::STORE_GLOBAL32(0, 0),
        Instruction::RET()
    };
    p << Function{
        Instruction::LOAD_GLOBAL32(0, 0),
        Instruction::RET32(0)
    };
    VM vm{p};
    EXPECT(vm.run<int32_t>(1), 0);
    vm.run(0);
    vm.run(0);
    vm.run(0);
    EXPECT(vm.run<int32_t>(1), 3);
}

TEST(dolang, vm_run_nested) {
    // function called from run() calls another dolang function
    Program p;
    p << Function{
        Instruction::LOADI(3, 1),
        Instruction::CALL(2, 3, 0),
        Instruction::RET32(2)
    };
    p << Function{
        Instruction::ADDI(2, 0, 1),
        Instruction::RET32(2)
    };
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{20}, int32_t{22}), 42);
    EXPECT(vm.run<int32_t>(0, int32_t{1}, int32_t{2}), 3);
}

TEST(dolang, vm_run_reentrant) {
    // main: r3 = 100, r0 = nativeCallback(5), return r0 + r3
    // nativeCallback(x) calls back into the VM with f1(x, 2) = x * 2
    Program p;
    p << Function{
        Instruction::LOADI(3, 100),
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::ADDI(0, 0, 3),
        Instruction::RET32(0)
    };
    p << Function{
        // uses r3 as scratch, which would clobber main's r3 if the nested frame overlapped it
        Instruction::MULI(3, 0, 1),
        Instruction::RET32(3)
    };
    p << NativeFunction{nativeCallback};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 110);
    callbackVM = nullptr;
}

TEST(dolang, vm_function_numRegisters_64bit) {
    EXPECT((Function{ Instruction::LOAD_GLOBAL64(4, 0), Instruction::RET() }.numRegisters()), 6);
    EXPECT((Function{ Instruction::LOAD_CONST64(4, 0), Instruction::RET() }.numRegisters()), 6);
    EXPECT((Function{ Instruction::STORE_GLOBAL64(4, 0), Instruction::RET() }.numRegisters()), 6);
    EXPECT((Function{ Instruction::BREQ64(1, 2, 4), Instruction::RET() }.numRegisters()), 6);
    EXPECT((Function{ Instruction::BRNE64(1, 4, 2), Instruction::RET() }.numRegisters()), 6);
    EXPECT((Function{ Instruction::RET64(4) }.numRegisters()), 6);
    // 32bit variants are still a single slot
    EXPECT((Function{ Instruction::LOAD_GLOBAL32(4, 0), Instruction::RET() }.numRegisters()), 5);
    EXPECT((Function{ Instruction::RET32(4) }.numRegisters()), 5);
}

TEST(dolang, vm_function_numRegisters_ext) {
    EXPECT((Function{ Instruction::LOAD_EXT32(0, 300), Instruction::RET() }.numRegisters()), 301);
    EXPECT((Function{ Instruction::STORE_EXT32(0, 300), Instruction::RET() }.numRegisters()), 301);
    EXPECT((Function{ Instruction::LOAD_EXT64(0, 300), Instruction::RET() }.numRegisters()), 302);
    EXPECT((Function{ Instruction::STORE_EXT64(0, 300), Instruction::RET() }.numRegisters()), 302);
    // immediates of other Reg_U16 instructions are not registers
    EXPECT((Function{ Instruction::LOAD_GLOBAL32(0, 300), Instruction::RET() }.numRegisters()), 1);
}

TEST(dolang, vm_function_numRegisters_callTarget) {
    // the call target width is not known from the call itself, it is counted as single slot
    EXPECT((Function{ Instruction::CALL(4, 0, 1), Instruction::RET() }.numRegisters()), 5);
    EXPECT((Function{ Instruction::CALL_NATIVE(4, 0, 1), Instruction::RET() }.numRegisters()), 5);
    // but a wide return value is accounted for by the instructions that use it
    EXPECT((Function{ Instruction::CALL(4, 0, 1), Instruction::RET64(4) }.numRegisters()), 6);
}

TEST(dolang, vm_run_reentrant_preserves64bitTop) {
    // main keeps a 64bit global value in r2-r3 (its top registers, r3 only touched as the upper half) across a native call that calls back into the VM, f1 clobbers its r0
    Program p;
    p.addGlobalSlots(2);
    p << Function{
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 0),
        Instruction::LOAD_GLOBAL64(2, 0),
        Instruction::CALL_NATIVE(0, 0, 1),
        Instruction::RET64(2)
    };
    p << Function{
        Instruction::LOADI(0, 77),
        Instruction::RET()
    };
    // init(uint64_t x) stores x in the global
    p << Function{
        Instruction::STORE_GLOBAL64(0, 0),
        Instruction::RET()
    };
    p << NativeFunction{nativeCallbackVoid};
    VM vm{p};
    callbackVM = & vm;
    uint64_t x = (uint64_t{2} << 32) | 1;
    vm.run(2, x);
    EXPECT(vm.run<uint64_t>(0), x);
    callbackVM = nullptr;
}
