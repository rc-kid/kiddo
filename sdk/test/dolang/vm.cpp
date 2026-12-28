#include <cmath>

#include <platform/tests.h>
#include <kiddo/dolang/vm.h>

using namespace kiddo;
using namespace kiddo::dolang2::vm;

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

    /** Runs a single instruction that takes its operand in r0 and stores the result to r1, returns r1.
     */
    template<typename RET, typename ARG>
    RET unary(Instruction ins, ARG a) {
        Program p;
        p << Function(1, {
            ins,
            Instruction::RETV(1)
        });
        VM vm{p};
        return vm.run<RET>(0, a);
    }

    /** Runs a single instruction that takes its operands in r0 and r1 and stores the result to r2, returns r2.
     */
    template<typename RET, typename ARG>
    RET binary(Instruction ins, ARG a, ARG b) {
        Program p;
        p << Function(2, {
            ins,
            Instruction::RETV(2)
        });
        VM vm{p};
        return vm.run<RET>(0, a, b);
    }

    /** Runs a branch instruction comparing r0 and r1 (which must jump over 2 instructions) and returns whether the branch was taken.
     */
    template<typename ARG>
    bool branches(Instruction br, ARG a, ARG b) {
        Program p;
        p << Function(2, {
            br,
            Instruction::LOADI(2, 0),
            Instruction::RETV(2),
            Instruction::LOADI(2, 1),
            Instruction::RETV(2)
        });
        VM vm{p};
        return vm.run<int32_t>(0, a, b) == 1;
    }

    bool isNegativeZero(float x) { return x == 0 && std::signbit(x); }

}

TEST(dolang2, vm_function_largestRegister) {
    Function f{0, {
        Instruction::NOP(),
        Instruction::LOADI(0, 1),
        Instruction::LOADI(1, 2),
        Instruction::ADDI(3,4,5),
        Instruction::RET()
    }};
    EXPECT(f.numRegisters(), 6);
}

TEST(dolang2, vm_addi) {
    Program p;
    p << Function{0, {
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::ADDI(0, 1, 2),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), 3);
}

TEST(dolang2, vm_subi) {
    Program p;
    p << Function{0, {
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::SUBI(0, 1, 2),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), -1);
}

TEST(dolang2, vm_call) {
    Program p{};
    p << Function{0, {
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 4),
        Instruction::LOADI(3, 3),
        Instruction::CALL(0, 1, 2),
        Instruction::RETV(0)
    }};
    p << Function(2, {
        Instruction::ADDI(2, 0, 1),
        Instruction::RETV(2)
    });
    EXPECT(run<int32_t>(p), 7);
}

TEST(dolang2, vm_nativeCall) {

    Program p;
    p << Function{0, {
        Instruction::LOADI(1, 3),
        Instruction::LOADI(2, 33),
        Instruction::LOADI(3, 0),
        Instruction::CALL_NATIVE(0, 3, 1),
        Instruction::RETV(0)
    }};
    p << NativeFunction{nativeAdd};
    EXPECT(run<int32_t>(p), 36);
}
TEST(dolang2, vm_encoding_negativeImmediates) {
    EXPECT(Instruction::LOADI(3, -1).imm_i16(), -1);
    EXPECT(Instruction::LOADI(3, -32768).imm_i16(), -32768);
    EXPECT(Instruction::LOADI(3, 32767).imm_i16(), 32767);
    EXPECT(Instruction::LOADI(3, -1).target(), 3);
    EXPECT(Instruction::BR(-5).imm_i16(), -5);
    Instruction ins = Instruction::BREQ(-3, 7, 9);
    EXPECT(ins.imm_i8(), -3);
    EXPECT(ins.source1(), 7);
    EXPECT(ins.source2(), 9);
    ins = Instruction::BREQ(-128, 255, 254);
    EXPECT(ins.imm_i8(), -128);
    EXPECT(ins.source1(), 255);
    EXPECT(ins.source2(), 254);
    EXPECT(Instruction::BREQ(127, 1, 2).imm_i8(), 127);
}

TEST(dolang2, vm_loadi_negative) {
    Program p;
    p << Function{0, {
        Instruction::LOADI(0, -42),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), -42);
}

TEST(dolang2, vm_function_largestRegister_branch) {
    Function f{0, {
        Instruction::LOADI(0, 1),
        Instruction::BRLTI(-1, 3, 10),
        Instruction::RET()
    }};
    EXPECT(f.numRegisters(), 11);
}

TEST(dolang2, vm_backwardBranch_i16) {
    // r0 = 0, r1 = 3, r2 = 1; do { r0 += r2; r1 -= r2; } while (r1)
    Program p;
    p << Function{0, {
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 3),
        Instruction::LOADI(2, 1),
        Instruction::ADDI(0, 0, 2),
        Instruction::SUBI(1, 1, 2),
        Instruction::BRIT(1, -3),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), 3);
}

TEST(dolang2, vm_backwardBranch_i8) {
    // sum of 5..1 using compare & branch
    Program p;
    p << Function{0, {
        Instruction::LOADI(0, 0),
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::LOADI(3, 1),
        Instruction::ADDI(0, 0, 1),
        Instruction::SUBI(1, 1, 3),
        Instruction::BRGTI(-3, 1, 2),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), 15);
}

TEST(dolang2, vm_globals_above255) {
    Program p;
    p.addGlobalSlots(300);
    p << Function{0, {
        Instruction::LOADI(1, 11),
        Instruction::LOADI(2, 22),
        Instruction::STORE_GLOBAL(1, 0),
        Instruction::STORE_GLOBAL(2, 256),
        Instruction::LOAD_GLOBAL(3, 0),
        Instruction::LOAD_GLOBAL(4, 256),
        Instruction::SUBI(0, 4, 3),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), 11);
}

TEST(dolang2, vm_run_args) {
    Program p;
    p << Function(2, {
        Instruction::SUBI(2, 0, 1),
        Instruction::RETV(2)
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{10}, int32_t{3}), 7);
    EXPECT(vm.run<int32_t>(0, int32_t{3}, int32_t{10}), -7);
}

TEST(dolang2, vm_run_nonZeroFunction) {
    Program p;
    p << Function{0, {
        Instruction::LOADI(0, 1),
        Instruction::RETV(0)
    }};
    p << Function{0, {
        Instruction::LOADI(0, 2),
        Instruction::RETV(0)
    }};
    VM vm{p};
    EXPECT(vm.run<int32_t>(1), 2);
    EXPECT(vm.run<int32_t>(0), 1);
}

TEST(dolang2, vm_run_void_globalsPersist) {
    // void inc() { ++g; }  int get() { return g; }
    Program p;
    p.addGlobalSlots(1);
    p << Function{0, {
        Instruction::LOAD_GLOBAL(0, 0),
        Instruction::LOADI(1, 1),
        Instruction::ADDI(0, 0, 1),
        Instruction::STORE_GLOBAL(0, 0),
        Instruction::RET()
    }};
    p << Function{0, {
        Instruction::LOAD_GLOBAL(0, 0),
        Instruction::RETV(0)
    }};
    VM vm{p};
    EXPECT(vm.run<int32_t>(1), 0);
    vm.run(0);
    vm.run(0);
    vm.run(0);
    EXPECT(vm.run<int32_t>(1), 3);
}

TEST(dolang2, vm_run_nested) {
    // function called from run() calls another dolang function
    Program p;
    p << Function(2, {
        Instruction::LOADI(3, 1),
        Instruction::CALL(2, 3, 0),
        Instruction::RETV(2)
    });
    p << Function(2, {
        Instruction::ADDI(2, 0, 1),
        Instruction::RETV(2)
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{20}, int32_t{22}), 42);
    EXPECT(vm.run<int32_t>(0, int32_t{1}, int32_t{2}), 3);
}

TEST(dolang2, vm_run_reentrant) {
    // main: r3 = 100, r0 = nativeCallback(5), return r0 + r3
    // nativeCallback(x) calls back into the VM with f1(x, 2) = x * 2
    Program p;
    p << Function{0, {
        Instruction::LOADI(3, 100),
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::ADDI(0, 0, 3),
        Instruction::RETV(0)
    }};
    p << Function(2, {
        // uses r3 as scratch, which would clobber main's r3 if the nested frame overlapped it
        Instruction::MULI(3, 0, 1),
        Instruction::RETV(3)
    });
    p << NativeFunction{nativeCallback};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 110);
    callbackVM = nullptr;
}

TEST(dolang2, vm_function_numRegisters_ext) {
    EXPECT((Function{0, {Instruction::LOAD_EXT(0, 300), Instruction::RET() }}.numRegisters()), 301);
    EXPECT((Function{0, {Instruction::STORE_EXT(0, 300), Instruction::RET() }}.numRegisters()), 301);
    // immediates of other Reg_U16 instructions are not registers
    EXPECT((Function{0, {Instruction::LOAD_GLOBAL(0, 300), Instruction::RET() }}.numRegisters()), 1);
}

TEST(dolang2, vm_function_numRegisters_callTarget) {
    // the call target width is not known from the call itself, it is counted as single slot
    EXPECT((Function{0, {Instruction::CALL(4, 0, 1), Instruction::RET() }}.numRegisters()), 5);
    EXPECT((Function{0, {Instruction::CALL_NATIVE(4, 0, 1), Instruction::RET() }}.numRegisters()), 5);
}

TEST(dolang2, vm_function_numArgSlots) {
    EXPECT((Function{0, { Instruction::RET() }}.numArgSlots()), 0);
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
            Instruction::BRNE(1, 0, 2),          // if n != 0, skip the return
            Instruction::RETV(1),
            Instruction::LOADI(3, 0),              // function index of itself
            Instruction::LOADI(4, 1),
            Instruction::SUBI(a0, 0, 4),           // n - 1
            Instruction::ADDI(a1, 1, 0),           // acc + n
            Instruction::CALL(2, 3, a0),
            Instruction::RETV(2)
        });
    }

    /** Native function that calls back into the VM with f1(x, 3).
     */
    int32_t nativeCallbackSum(int32_t x) {
        return callbackVM->run<int32_t>(1, x, int32_t{3});
    }

}

TEST(dolang2, vm_registerFiles_recursion) {
    // 200 slots per frame, so recursion of 50 crosses about 10 register files, each crossing copies the arguments
    Program p;
    p << recursiveSum(200);
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, int32_t{50}, int32_t{0}), 50 * 51 / 2);
    // and again, now with the cached register file in place
    EXPECT(vm.run<int32_t>(0, int32_t{10}, int32_t{7}), 10 * 11 / 2 + 7);
}

TEST(dolang2, vm_registerFiles_boundaryLoop) {
    // the callee's frame is padded so that it only fits at the very beginning of a register file, so every call crosses the boundary
    // main: r0 = 0, r1 = 100; do { r0 = add(r0, 1) ; r1 -= 1 } while (r1)
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 2;
    p << Function{0, {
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
        Instruction::RETV(0)
    }};
    p << Function(2, {
        Instruction::ADDI(2, 0, 1),
        Instruction::STORE_EXT(2, pad),          // pads the frame
        Instruction::RETV(2)
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0), 100);
}

TEST(dolang2, vm_registerFiles_reentrant) {
    // main's frame ends just before the end of the register file, so that the arguments laid out by the native callback fit, but the called function's frame does not and must be moved to a new register file together with its arguments
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 3;
    p << Function{0, {
        Instruction::LOADI(1, 11),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::STORE_EXT(0, pad),          // pads the frame
        Instruction::RETV(0)
    }};
    p << Function(2, {
        Instruction::MULI(2, 0, 1),
        Instruction::LOADI(10, 0),                 // makes the frame larger than the remaining slots
        Instruction::RETV(2)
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

TEST(dolang2, vm_registerFiles_reentrantArgsDoNotFit) {
    // main's frame leaves only 2 free slots at the end of the register file, so the 3 arguments of the callback cannot be placed after it and the called function starts in a new register file straight away
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 3;
    p << Function{0, {
        Instruction::LOADI(1, 10),
        Instruction::LOADI(2, 0),
        Instruction::LOADI(3, 1000),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::STORE_EXT(3, pad),          // pads the frame
        Instruction::ADDI(0, 0, 3),                // main's registers must survive the call
        Instruction::RETV(0)
    }};
    p << Function(3, {
        Instruction::ADDI(3, 0, 1),
        Instruction::ADDI(3, 3, 2),
        Instruction::RETV(3)
    });
    p << NativeFunction{nativeCallbackSum3};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 10 + 11 + 12 + 1000);
    // again with the register file cached from the first run
    EXPECT(vm.run<int32_t>(0), 10 + 11 + 12 + 1000);
    callbackVM = nullptr;
}

TEST(dolang2, vm_registerFiles_reentrantNoSlotsLeft) {
    // main's frame fills the whole register file
    Program p;
    uint32_t pad = VM::NUM_REGISTERS - 1;
    p << Function{0, {
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::STORE_EXT(0, pad),          // pads the frame
        Instruction::RETV(0)
    }};
    p << Function(3, {
        Instruction::ADDI(3, 0, 1),
        Instruction::ADDI(3, 3, 2),
        Instruction::RETV(3)
    });
    p << NativeFunction{nativeCallbackSum3};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 5 + 6 + 7);
    callbackVM = nullptr;
}

TEST(dolang2, vm_registerFiles_voidCall) {
    // void callee(x) stores x in a global from a new register file, caller registers below the arguments are intact afterwards
    Program p;
    p.addGlobalSlots(1);
    p << Function{0, {
        Instruction::LOADI(2, 100),
        Instruction::LOADI(4, 1),
        Instruction::LOADI(5, 42),
        Instruction::CALL(3, 4, 5),
        Instruction::LOAD_GLOBAL(0, 0),
        Instruction::ADDI(0, 0, 2),
        Instruction::RETV(0)
    }};
    p << Function(1, {
        Instruction::STORE_GLOBAL(0, 0),
        Instruction::STORE_EXT(0, VM::NUM_REGISTERS - 2),  // pads the frame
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

TEST(dolang2, vm_registerFiles_reentrantNestedCrossing) {
    // main fills the whole register file, so run() from the native callback pushes a second register file for f1, which then calls f2 whose frame does not fit and is moved to a third register file
    Program p;
    p << Function{0, {
        Instruction::LOADI(3, 1000),
        Instruction::LOADI(1, 5),
        Instruction::LOADI(2, 0),
        Instruction::CALL_NATIVE(0, 2, 1),
        Instruction::ADDI(0, 0, 3),
        Instruction::STORE_EXT(3, VM::NUM_REGISTERS - 1),  // pads the frame
        Instruction::RETV(0)
    }};
    // f1(x) = f2(x + x)
    p << Function(1, {
        Instruction::LOADI(1, 2),
        Instruction::ADDI(3, 0, 0),
        Instruction::CALL(2, 1, 3),
        Instruction::RETV(2)
    });
    // f2(x) = x + 1
    p << Function(1, {
        Instruction::LOADI(1, 1),
        Instruction::ADDI(0, 0, 1),
        Instruction::STORE_EXT(0, VM::NUM_REGISTERS - 2),  // pads the frame
        Instruction::RETV(0)
    });
    p << NativeFunction{nativeCallbackF1};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 1011);
    // again, with the register files popped and cached in the meantime
    EXPECT(vm.run<int32_t>(0), 1011);
    callbackVM = nullptr;
}

TEST(dolang2, vm_registerFiles_nativeCallbackFromSecondFile) {
    // main calls f1 whose frame fills a whole register file, so it runs in a second one, f1 calls a native function that calls back into the VM with f2, for which there is no space left after f1, so it gets a third register file
    Program p;
    p << Function{0, {
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 7),
        Instruction::CALL(0, 1, 2),
        Instruction::RETV(0)
    }};
    // f1(x) = native(x) + x
    p << Function(1, {
        Instruction::LOADI(1, 0),
        Instruction::CALL_NATIVE(2, 1, 0),
        Instruction::ADDI(2, 2, 0),
        Instruction::STORE_EXT(2, VM::NUM_REGISTERS - 1),  // pads the frame
        Instruction::RETV(2)
    });
    // f2(x) = x * 3
    p << Function(1, {
        Instruction::LOADI(1, 3),
        Instruction::MULI(0, 0, 1),
        Instruction::RETV(0)
    });
    p << NativeFunction{nativeCallbackF2};
    VM vm{p};
    callbackVM = & vm;
    EXPECT(vm.run<int32_t>(0), 28);
    EXPECT(vm.run<int32_t>(0), 28);
    callbackVM = nullptr;
}


// ------------------------------------------------------------------------------------------------
// floats & conversions
// ------------------------------------------------------------------------------------------------

TEST(dolang2, vm_loadf) {
    Program p;
    p << Function{0, {
        Instruction::LOADF(0, -5),
        Instruction::RETV(0)
    }};
    EXPECT(run<float>(p) == -5.0f);
}

TEST(dolang2, vm_floatArithmetic) {
    EXPECT(binary<float>(Instruction::ADDF(2, 0, 1), 7.5f, 2.0f) == 9.5f);
    EXPECT(binary<float>(Instruction::SUBF(2, 0, 1), 7.5f, 2.0f) == 5.5f);
    EXPECT(binary<float>(Instruction::MULF(2, 0, 1), 7.5f, 2.0f) == 15.0f);
    EXPECT(binary<float>(Instruction::DIVF(2, 0, 1), 7.5f, 2.0f) == 3.75f);
    // division is the school one
    EXPECT(binary<float>(Instruction::DIVF(2, 0, 1), 7.0f, 2.0f) == 3.5f);
    EXPECT(binary<float>(Instruction::DIVF(2, 0, 1), 2.0f, 3.0f) == 2.0f / 3.0f);
    EXPECT(binary<float>(Instruction::DIVF(2, 0, 1), -2.0f, 3.0f) == -2.0f / 3.0f);
}

TEST(dolang2, vm_ftoi) {
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 3.0f), 3);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), -3.0f), -3);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 0.0f), 0);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), -0.0f), 0);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 16777216.0f), 16777216);
    // largest and smallest floats in range
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 2147483520.0f), 2147483520);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), -2147483648.0f), INT32_MIN);
}

TEST(dolang2, vm_ftoi_outOfRangeClamps) {
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 2147483648.0f), INT32_MAX);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 1e10f), INT32_MAX);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), 3.4e38f), INT32_MAX);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), INFINITY), INT32_MAX);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), -2147483904.0f), INT32_MIN);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), -1e10f), INT32_MIN);
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), -INFINITY), INT32_MIN);
}

TEST(dolang2, vm_itof) {
    EXPECT(unary<float>(Instruction::ITOF(1, 0), int32_t{7}) == 7.0f);
    EXPECT(unary<float>(Instruction::ITOF(1, 0), int32_t{-7}) == -7.0f);
    EXPECT(unary<float>(Instruction::ITOF(1, 0), int32_t{16777216}) == 16777216.0f);
    // precision is lost above 2^24
    EXPECT(unary<float>(Instruction::ITOF(1, 0), int32_t{16777217}) == 16777216.0f);
    EXPECT(unary<float>(Instruction::ITOF(1, 0), INT32_MAX) == 2147483648.0f);
    EXPECT(unary<float>(Instruction::ITOF(1, 0), INT32_MIN) == -2147483648.0f);
}

TEST(dolang2, vm_floor) {
    EXPECT(unary<float>(Instruction::FLOOR(1, 0), 2.7f) == 2.0f);
    EXPECT(unary<float>(Instruction::FLOOR(1, 0), 2.0f) == 2.0f);
    EXPECT(unary<float>(Instruction::FLOOR(1, 0), -2.3f) == -3.0f);
    EXPECT(unary<float>(Instruction::FLOOR(1, 0), -2.0f) == -2.0f);
    EXPECT(unary<float>(Instruction::FLOOR(1, 0), 0.5f) == 0.0f);
    // stays float, so values outside of int range are fine
    EXPECT(unary<float>(Instruction::FLOOR(1, 0), 1e10f) == 1e10f);
}

TEST(dolang2, vm_ceil) {
    EXPECT(unary<float>(Instruction::CEIL(1, 0), 2.3f) == 3.0f);
    EXPECT(unary<float>(Instruction::CEIL(1, 0), 2.0f) == 2.0f);
    EXPECT(unary<float>(Instruction::CEIL(1, 0), -2.7f) == -2.0f);
    EXPECT(unary<float>(Instruction::CEIL(1, 0), -2.0f) == -2.0f);
    EXPECT(unary<float>(Instruction::CEIL(1, 0), 1e10f) == 1e10f);
}

TEST(dolang2, vm_round) {
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 2.4f) == 2.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 2.6f) == 3.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), -2.4f) == -2.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), -2.6f) == -3.0f);
    // halves are rounded away from zero, as in school (and not to even)
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 0.5f) == 1.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 1.5f) == 2.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 2.5f) == 3.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), -2.5f) == -3.0f);
    // the largest float below 0.5 must not round up
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 0.49999997f) == 0.0f);
    EXPECT(unary<float>(Instruction::ROUND(1, 0), 1e10f) == 1e10f);
}

TEST(dolang2, vm_roundThenFtoi) {
    // the way the compiler converts non-whole numbers to integers
    Program p;
    p << Function(1, {
        Instruction::ROUND(1, 0),
        Instruction::FTOI(1, 1),
        Instruction::RETV(1)
    });
    VM vm{p};
    EXPECT(vm.run<int32_t>(0, 2.5f), 3);
    EXPECT(vm.run<int32_t>(0, -7.2f), -7);
}

// ------------------------------------------------------------------------------------------------
// div & mod
// ------------------------------------------------------------------------------------------------

TEST(dolang2, vm_divi) {
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{7}, int32_t{2}), 3);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{-7}, int32_t{2}), -4);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{7}, int32_t{-2}), -4);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{-7}, int32_t{-2}), 3);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{6}, int32_t{3}), 2);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{-6}, int32_t{3}), -2);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{0}, int32_t{-3}), 0);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{-1}, int32_t{3}), -1);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), int32_t{5}, int32_t{-1}), -5);
    // overflows and wraps around, as all other integer arithmetic
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), INT32_MIN, int32_t{-1}), INT32_MIN);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), INT32_MIN, int32_t{2}), INT32_MIN / 2);
    EXPECT(binary<int32_t>(Instruction::DIVI(2, 0, 1), INT32_MAX, int32_t{-2}), -1073741824);
}

TEST(dolang2, vm_modi) {
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{7}, int32_t{2}), 1);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{-7}, int32_t{2}), 1);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{7}, int32_t{-2}), -1);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{-7}, int32_t{-2}), -1);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{6}, int32_t{3}), 0);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{-6}, int32_t{3}), 0);
    // wrapping around
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{-1}, int32_t{10}), 9);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), int32_t{5}, int32_t{-1}), 0);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), INT32_MIN, int32_t{-1}), 0);
    EXPECT(binary<int32_t>(Instruction::MODI(2, 0, 1), INT32_MIN, int32_t{3}), 1);
}

TEST(dolang2, vm_divModIdentity) {
    // a == (a div b) * b + (a mod b) and the remainder has the sign of the divisor and is smaller than it
    for (int32_t a = -20; a <= 20; ++a) {
        for (int32_t b = -7; b <= 7; ++b) {
            if (b == 0)
                continue;
            int32_t q = binary<int32_t>(Instruction::DIVI(2, 0, 1), a, b);
            int32_t m = binary<int32_t>(Instruction::MODI(2, 0, 1), a, b);
            EXPECT(q * b + m == a);
            EXPECT(b > 0 ? (m >= 0 && m < b) : (m <= 0 && m > b));
            // the float versions give the same results for whole numbers
            float fa = static_cast<float>(a);
            float fb = static_cast<float>(b);
            EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), fa, fb) == static_cast<float>(q));
            EXPECT(binary<float>(Instruction::MODF(2, 0, 1), fa, fb) == static_cast<float>(m));
        }
    }
}

TEST(dolang2, vm_idivf) {
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), 7.0f, 2.0f) == 3.0f);
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), -7.0f, 2.0f) == -4.0f);
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), 7.0f, -2.0f) == -4.0f);
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), -7.0f, -2.0f) == 3.0f);
    // non-whole numbers
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), 7.5f, 2.0f) == 3.0f);
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), -0.5f, 1.0f) == -1.0f);
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), 1.0f, 0.25f) == 4.0f);
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), -90.0f, 360.0f) == -1.0f);
    // whole result even when the division is not exact in floats
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), 1.0f, 0.1f) == 9.0f);
    // results outside of the exact range stay whole
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), 1e10f, 3.0f) == std::floor(1e10f / 3.0f));
}

TEST(dolang2, vm_modf) {
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), 7.0f, 2.0f) == 1.0f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), -7.0f, 2.0f) == 1.0f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), 7.0f, -2.0f) == -1.0f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), -7.0f, -2.0f) == -1.0f);
    // non-whole numbers
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), 7.5f, 2.0f) == 1.5f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), -0.5f, 1.0f) == 0.5f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), 5.25f, 0.5f) == 0.25f);
    // angles
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), -90.0f, 360.0f) == 270.0f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), 450.0f, 360.0f) == 90.0f);
    EXPECT(binary<float>(Instruction::MODF(2, 0, 1), 360.0f, 360.0f) == 0.0f);
    // the identity holds for non-whole numbers as well
    EXPECT(binary<float>(Instruction::IDIVF(2, 0, 1), -7.5f, 2.0f) * 2.0f + binary<float>(Instruction::MODF(2, 0, 1), -7.5f, 2.0f) == -7.5f);
}

// ------------------------------------------------------------------------------------------------
// float comparisons & branches
// ------------------------------------------------------------------------------------------------

TEST(dolang2, vm_floatComparisons) {
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), 1.0f, 2.0f), 1);
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), 2.0f, 1.0f), 0);
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), 2.0f, 2.0f), 0);
    EXPECT(binary<int32_t>(Instruction::LTEF(2, 0, 1), 2.0f, 2.0f), 1);
    EXPECT(binary<int32_t>(Instruction::LTEF(2, 0, 1), 3.0f, 2.0f), 0);
    EXPECT(binary<int32_t>(Instruction::GTF(2, 0, 1), 2.0f, 1.0f), 1);
    EXPECT(binary<int32_t>(Instruction::GTF(2, 0, 1), 2.0f, 2.0f), 0);
    EXPECT(binary<int32_t>(Instruction::GTEF(2, 0, 1), 2.0f, 2.0f), 1);
    EXPECT(binary<int32_t>(Instruction::GTEF(2, 0, 1), 1.0f, 2.0f), 0);
    // negative numbers, where comparing the bits as integers would give wrong results
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), -2.0f, -1.0f), 1);
    EXPECT(binary<int32_t>(Instruction::GTF(2, 0, 1), -2.0f, -1.0f), 0);
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), -1.0f, 0.5f), 1);
    // -0 and 0 are the same
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), -0.0f, 0.0f), 0);
    EXPECT(binary<int32_t>(Instruction::GTEF(2, 0, 1), -0.0f, 0.0f), 1);
    // NaN is not comparable
    EXPECT(binary<int32_t>(Instruction::LTF(2, 0, 1), NAN, 1.0f), 0);
    EXPECT(binary<int32_t>(Instruction::GTEF(2, 0, 1), NAN, 1.0f), 0);
}

TEST(dolang2, vm_floatComparisonsAreBools) {
    // results of float and integer comparisons can be combined
    Program p;
    p << Function{0, {
        Instruction::LOADI(1, 1),
        Instruction::LOADI(2, 2),
        Instruction::LTI(3, 1, 2),
        Instruction::LOADF(1, 1),
        Instruction::LOADF(2, 2),
        Instruction::LTF(4, 1, 2),
        Instruction::ANDI(0, 3, 4),
        Instruction::RETV(0)
    }};
    EXPECT(run<int32_t>(p), 1);
}

TEST(dolang2, vm_floatBranches) {
    EXPECT(branches(Instruction::BREQF(2, 0, 1), 1.5f, 1.5f));
    EXPECT(! branches(Instruction::BREQF(2, 0, 1), 1.5f, 2.5f));
    EXPECT(branches(Instruction::BRNEF(2, 0, 1), 1.5f, 2.5f));
    EXPECT(! branches(Instruction::BRNEF(2, 0, 1), 1.5f, 1.5f));
    EXPECT(branches(Instruction::BRLTF(2, 0, 1), -2.0f, -1.0f));
    EXPECT(! branches(Instruction::BRLTF(2, 0, 1), -1.0f, -1.0f));
    EXPECT(branches(Instruction::BRLTEF(2, 0, 1), -1.0f, -1.0f));
    EXPECT(! branches(Instruction::BRLTEF(2, 0, 1), 0.5f, -1.0f));
    EXPECT(branches(Instruction::BRGTF(2, 0, 1), 0.5f, -1.0f));
    EXPECT(! branches(Instruction::BRGTF(2, 0, 1), -2.0f, -1.0f));
    EXPECT(branches(Instruction::BRGTEF(2, 0, 1), -1.0f, -1.0f));
    EXPECT(! branches(Instruction::BRGTEF(2, 0, 1), -2.0f, -1.0f));
}

TEST(dolang2, vm_floatBranchesZeroAndNaN) {
    // -0 and 0 are equal as floats, but not as bits
    EXPECT(branches(Instruction::BREQF(2, 0, 1), -0.0f, 0.0f));
    EXPECT(! branches(Instruction::BRNEF(2, 0, 1), -0.0f, 0.0f));
    EXPECT(! branches(Instruction::BREQ(2, 0, 1), -0.0f, 0.0f));
    // NaN is not equal to anything, including itself
    EXPECT(! branches(Instruction::BREQF(2, 0, 1), NAN, NAN));
    EXPECT(branches(Instruction::BRNEF(2, 0, 1), NAN, NAN));
    EXPECT(! branches(Instruction::BRLTF(2, 0, 1), NAN, 1.0f));
    EXPECT(! branches(Instruction::BRGTEF(2, 0, 1), NAN, 1.0f));
}

TEST(dolang2, vm_floatNegativeZero) {
    // FLOOR, CEIL & ROUND keep the sign of zero, which is fine as -0 == 0 and is printed as 0
    EXPECT(isNegativeZero(unary<float>(Instruction::CEIL(1, 0), -0.5f)));
    EXPECT(unary<int32_t>(Instruction::FTOI(1, 0), unary<float>(Instruction::CEIL(1, 0), -0.5f)), 0);
}
