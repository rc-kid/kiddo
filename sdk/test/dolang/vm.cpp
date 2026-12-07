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
    p << Function(2, {
        Instruction::ADDI(2, 0, 1),
        Instruction::RET32(2)
    });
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
    p << Function(2, {
        Instruction::SUBI(2, 0, 1),
        Instruction::RET32(2)
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{10}, int32_t{3}), 7);
    EXPECT(vm.run<int32_t>(0, int32_t{3}, int32_t{10}), -7);
}

TEST(dolang, vm_run_args64) {
    // f(uint64_t a, int32_t b) returns a (a is in r0-r1, b in r2)
    Program p;
    p << Function(3, {
        Instruction::RET64(0)
    });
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
    p << Function(2, {
        Instruction::LOADI(3, 1),
        Instruction::CALL(2, 3, 0),
        Instruction::RET32(2)
    });
    p << Function(2, {
        Instruction::ADDI(2, 0, 1),
        Instruction::RET32(2)
    });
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
    p << Function(2, {
        // uses r3 as scratch, which would clobber main's r3 if the nested frame overlapped it
        Instruction::MULI(3, 0, 1),
        Instruction::RET32(3)
    });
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
    p << Function(2, {
        Instruction::STORE_GLOBAL64(0, 0),
        Instruction::RET()
    });
    p << NativeFunction{nativeCallbackVoid};
    VM vm{p};
    callbackVM = & vm;
    uint64_t x = (uint64_t{2} << 32) | 1;
    vm.run(2, x);
    EXPECT(vm.run<uint64_t>(0), x);
    callbackVM = nullptr;
}

TEST(dolang, vm_function_numArgSlots) {
    EXPECT((Function{ Instruction::RET() }.numArgSlots()), 0);
    EXPECT((Function(3, { Instruction::RET() }).numArgSlots()), 3);
}

namespace {

    /** Recursive sum(n, acc) = n == 0 ? acc : sum(n - 1, acc + n) with the given frame size.

        The arguments of the recursive call are placed in the last two registers of the frame, so each nested frame starts frameSize - 2 slots after its caller's and only a few frames fit in a single register file.
     */
    Function recursiveSum(uint8_t frameSize) {
        uint8_t a0 = frameSize - 2;
        uint8_t a1 = frameSize - 1;
        return Function(2, {
            Instruction::LOADI(2, 0),
            Instruction::BRNE32(1, 0, 2),          // if n != 0, skip the return
            Instruction::RET32(1),
            Instruction::LOADI(3, 0),              // function index of itself
            Instruction::LOADI(4, 1),
            Instruction::SUBI(a0, 0, 4),           // n - 1
            Instruction::ADDI(a1, 1, 0),           // acc + n
            Instruction::CALL(2, 3, a0),
            Instruction::RET32(2)
        });
    }

    /** Native function that calls back into the VM with f1(x, 3).
     */
    int32_t nativeCallbackSum(int32_t x) {
        return callbackVM->run<int32_t>(1, x, int32_t{3});
    }

}

TEST(dolang, vm_registerFiles_recursion) {
    // 200 slots per frame, so recursion of 50 crosses about 10 register files, each crossing copies the arguments
    Program p;
    p << recursiveSum(200);
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{50}, int32_t{0}), 50 * 51 / 2);
    // and again, now with the cached register file in place
    EXPECT(vm.run<int32_t>(0, int32_t{10}, int32_t{7}), 10 * 11 / 2 + 7);
}

TEST(dolang, vm_registerFiles_boundaryLoop) {
    // the callee's frame is padded so that it only fits at the very beginning of a register file, so every call crosses the boundary
    // main: r0 = 0, r1 = 100; do { r0 = add(r0, 1) ; r1 -= 1 } while (r1)
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 2;
    p << Function{
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 100),
        Instruction::LOADI(2, 1),
        Instruction::LOADI(3, 1),                  // function index of add
        Instruction::LOADI(6, 0),
        Instruction::ADDI(4, 0, 6),                // arguments: r0, 1
        Instruction::ADDI(5, 2, 6),
        Instruction::CALL(0, 3, 4),
        Instruction::SUBI(1, 1, 2),
        Instruction::BRIT(1, -5),
        Instruction::RET32(0)
    };
    p << Function(2, {
        Instruction::ADDI(2, 0, 1),
        Instruction::STORE_EXT32(2, pad),          // pads the frame
        Instruction::RET32(2)
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0), 100);
}

TEST(dolang, vm_registerFiles_reentrant) {
    // main's frame ends just before the end of the register file, so that the arguments laid out by the native callback fit, but the called function's frame does not and must be moved to a new register file together with its arguments
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 3;
    p << Function{
        Instruction::LOADI(1, 11),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::STORE_EXT32(0, pad),          // pads the frame
        Instruction::RET32(0)
    };
    p << Function(2, {
        Instruction::MULI(2, 0, 1),
        Instruction::LOADI(10, 0),                 // makes the frame larger than the remaining slots
        Instruction::RET32(2)
    });
    p << NativeFunction{nativeCallbackSum};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 33);
    callbackVM = nullptr;
}

namespace {

    /** Native function that calls back into the VM with f1(x, x + 1, x + 2), i.e. with more arguments than there are slots left after its caller's frame.
     */
    int32_t nativeCallbackSum3(int32_t x) {
        return callbackVM->run<int32_t>(1, x, x + 1, x + 2);
    }

}

TEST(dolang, vm_registerFiles_reentrantArgsDoNotFit) {
    // main's frame leaves only 2 free slots at the end of the register file, so the 3 arguments of the callback cannot be placed after it and the called function starts in a new register file straight away
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 3;
    p << Function{
        Instruction::LOADI(1, 10),
        Instruction::LOADI(2, 0),
        Instruction::LOADI(3, 1000),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::STORE_EXT32(3, pad),          // pads the frame
        Instruction::ADDI(0, 0, 3),                // main's registers must survive the call
        Instruction::RET32(0)
    };
    p << Function(3, {
        Instruction::ADDI(3, 0, 1),
        Instruction::ADDI(3, 3, 2),
        Instruction::RET32(3)
    });
    p << NativeFunction{nativeCallbackSum3};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 10 + 11 + 12 + 1000);
    // again with the register file cached from the first run
    EXPECT(vm.run<int32_t>(0), 10 + 11 + 12 + 1000);
    callbackVM = nullptr;
}

TEST(dolang, vm_registerFiles_reentrantNoSlotsLeft) {
    // main's frame fills the whole register file
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 1;
    p << Function{
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::STORE_EXT32(0, pad),          // pads the frame
        Instruction::RET32(0)
    };
    p << Function(3, {
        Instruction::ADDI(3, 0, 1),
        Instruction::ADDI(3, 3, 2),
        Instruction::RET32(3)
    });
    p << NativeFunction{nativeCallbackSum3};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 5 + 6 + 7);
    callbackVM = nullptr;
}

TEST(dolang, vm_registerFiles_call64bitArgs) {
    // callee(uint64_t a, int32_t b) returns a + b, its frame only fits at the beginning of a register file, so all 3 argument slots must be copied, and the 64bit result returned to the caller's register file
    Program p;
    p << Function{
        Instruction::LOADI(4, 7),                  // a low
        Instruction::LOADI(5, 9),                  // a high
        Instruction::LOADI(6, 3),                  // b
        Instruction::LOADI(3, 1),
        Instruction::CALL(0, 3, 4),
        Instruction::RET64(0)
    };
    p << Function(3, {
        Instruction::ADDI(0, 0, 2),
        Instruction::STORE_EXT32(2, VM::NUM_REGISTERS - 2),  // pads the frame
        Instruction::RET64(0)
    });
    VM vm{p};
    EXPECT(vm.run<uint64_t>(0), (uint64_t{9} << 32) | 10);
    EXPECT(vm.run<uint64_t>(0), (uint64_t{9} << 32) | 10);
}

TEST(dolang, vm_registerFiles_voidCall) {
    // void callee(x) stores x in a global from a new register file, caller registers below the arguments are intact afterwards
    Program p;
    p.addGlobalSlots(1);
    p << Function{
        Instruction::LOADI(2, 100),
        Instruction::LOADI(4, 1),
        Instruction::LOADI(5, 42),
        Instruction::CALL(3, 4, 5),
        Instruction::LOAD_GLOBAL32(0, 0),
        Instruction::ADDI(0, 0, 2),
        Instruction::RET32(0)
    };
    p << Function(1, {
        Instruction::STORE_GLOBAL32(0, 0),
        Instruction::STORE_EXT32(0, VM::NUM_REGISTERS - 2),  // pads the frame
        Instruction::RET()
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0), 142);
}

namespace {

    int32_t nativeCallbackF1(int32_t x) {
        return callbackVM->run<int32_t>(1, x);
    }

    int32_t nativeCallbackF2(int32_t x) {
        return callbackVM->run<int32_t>(2, x);
    }

}

TEST(dolang, vm_registerFiles_reentrantNestedCrossing) {
    // main fills the whole register file, so run() from the native callback pushes a second register file for f1, which then calls f2 whose frame does not fit and is moved to a third register file
    Program p;
    p << Function{
        Instruction::LOADI(3, 1000),
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::ADDI(0, 0, 3),
        Instruction::STORE_EXT32(3, VM::NUM_REGISTERS - 1),  // pads the frame
        Instruction::RET32(0)
    };
    // f1(x) = f2(x + x)
    p << Function(1, {
        Instruction::LOADI(1, 2),
        Instruction::ADDI(3, 0, 0),
        Instruction::CALL(2, 1, 3),
        Instruction::RET32(2)
    });
    // f2(x) = x + 1
    p << Function(1, {
        Instruction::LOADI(1, 1),
        Instruction::ADDI(0, 0, 1),
        Instruction::STORE_EXT32(0, VM::NUM_REGISTERS - 2),  // pads the frame
        Instruction::RET32(0)
    });
    p << NativeFunction{nativeCallbackF1};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 1011);
    // again, with the register files popped and cached in the meantime
    EXPECT(vm.run<int32_t>(0), 1011);
    callbackVM = nullptr;
}

TEST(dolang, vm_registerFiles_nativeCallbackFromSecondFile) {
    // main calls f1 whose frame fills a whole register file, so it runs in a second one, f1 calls a native function that calls back into the VM with f2, for which there is no space left after f1, so it gets a third register file
    Program p;
    p << Function{
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 7),
        Instruction::CALL(0, 1, 2),
        Instruction::RET32(0)
    };
    // f1(x) = native(x) + x
    p << Function(1, {
        Instruction::LOADI(1, 0),
        Instruction::CALL_NATIVE(2, 1, 0),
        Instruction::ADDI(2, 2, 0),
        Instruction::STORE_EXT32(2, VM::NUM_REGISTERS - 1),  // pads the frame
        Instruction::RET32(2)
    });
    // f2(x) = x * 3
    p << Function(1, {
        Instruction::LOADI(1, 3),
        Instruction::MULI(0, 0, 1),
        Instruction::RET32(0)
    });
    p << NativeFunction{nativeCallbackF2};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 28);
    EXPECT(vm.run<int32_t>(0), 28);
    callbackVM = nullptr;
}
