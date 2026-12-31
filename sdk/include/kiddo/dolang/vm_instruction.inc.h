#ifndef INS  
#error "INS macro must be defined before including this file"
#endif

/** No operation.
 
    Here because we can. Also might serve as a placeholder for some future extended instructions.
 */
INS(NOP, OpcodeOnly, 
    {}
)

/** Calls the function in the source1 register. The arguments start at source2 register. 
 
    CALL targetReg, funReg, argStartReg
 */
INS(CALL, Reg_Reg_Reg, 
    uint32_t fIndex = r<uint32_t>(ins.source1());
    if (fIndex & 1) {
        UNIMPLEMENTED; // TODO this is a function with capture, we need to load the closure and then call it
    } else {
        enterFunction(program_->function(fIndex >> 1), bp_ + ins.source2(), bp_ + ins.target());
    }
)

/** Returns from a void function with no value returned.

    If the function was entered from native code via VM::run(), the interpreter loop exits.
 */
INS(RET, OpcodeOnly,
    leaveFunction();
    if (callStack_.size() == exitDepth)
        goto loopExit;
)

/** Returns from a function returning a copyable 32-bit value. 
 */
INS(RETV, Reg,
    ASSERT(rr_ != nullptr);
    *rr_ = r<uint32_t>(ins.source1());
    leaveFunction();
    if (callStack_.size() == exitDepth)
        goto loopExit;
)

/** Calls given native function with dolang's calling convetion.
 
    CALL_NATIVE targetReg, funIndexReg, argStartReg
 
    The native function is a C++ function that is stored in the constant pool. 
 */
INS(CALL_NATIVE, Reg_Reg_Reg, 
    NativeFunction const & f = program_->nativeFunction(r<uint32_t>(ins.source1()));
    f.call(*this, ins.target(), f.funcPtr(), ins.source2());
)

/** Unconditional relative jump. 
 */
INS(BR, I16, 
    pc_ += ins.imm_i16();
)

/** Branchg if Integer is True.
 */
INS(BRIT, Reg_I16,
    if (r<int32_t>(ins.target()) != 0)
        pc_ += ins.imm_i16();
)

/** Branch if Integer is False.
 */
INS(BRIF, Reg_I16,
    if (r<int32_t>(ins.target()) == 0)
        pc_ += ins.imm_i16();
)

/** Branch if 32bit values are identical.
 */
INS(BREQ, Reg_Reg_I8,
    if (r<uint32_t>(ins.source1()) == r<uint32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if 32bit values are not identical.
 */
INS(BRNE, Reg_Reg_I8,
    if (r<uint32_t>(ins.source1()) != r<uint32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branches if two float values are identical. 
 
    We cannot use the raw BREQ because -0 and 0 shold return true.
 */
INS(BREQF, Reg_Reg_I8,
    if (r<float>(ins.source1()) == r<float>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branches if two float values are not identical. 
 
    We cannot use the raw BRNE because -0 and 0 shold return false.
 */
INS(BRNEF, Reg_Reg_I8,
    if (r<float>(ins.source1()) != r<float>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if integer less than. 
 */
INS(BRLTI, Reg_Reg_I8,
    if (r<int32_t>(ins.source1()) < r<int32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if integer less than or equal to. 
 */
INS(BRLTEI, Reg_Reg_I8,
    if (r<int32_t>(ins.source1()) <= r<int32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if integer greater than. 
 */
INS(BRGTI, Reg_Reg_I8,
    if (r<int32_t>(ins.source1()) > r<int32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if integer greater than or equal to. 
 */
INS(BRGTEI, Reg_Reg_I8,
    if (r<int32_t>(ins.source1()) >= r<int32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if float is less than. 
 */
INS(BRLTF, Reg_Reg_I8,
    if (r<float>(ins.source1()) < r<float>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if float less than or equal to. 
 */
INS(BRLTEF, Reg_Reg_I8,
    if (r<float>(ins.source1()) <= r<float>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if float greater than. 
 */
INS(BRGTF, Reg_Reg_I8,
    if (r<float>(ins.source1()) > r<float>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if float greater than or equal to. 
 */
INS(BRGTEF, Reg_Reg_I8,
    if (r<float>(ins.source1()) >= r<float>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Copies value from one register to another.
 */
INS(MOV, Reg_Reg,
    r<uint32_t>(ins.target()) = r<uint32_t>(ins.source1());
)

/** Loads an integer immediate value into an integer register. 
 
    The immediate value is a 16bit signed integer, which is sign-extended to 32bit when loaded into the register. Larger values can be loaded using the LOAD_CONST32 instruction. 
  */
INS(LOADI, Reg_I16,
    r<int32_t>(ins.target()) = ins.imm_i16();
)

/** Loads the integer immediate value as a float into a float register. 
 
    The immediate value is a 16bit signed integer, which we cast to a float.
 */
INS(LOADF, Reg_I16,
    r<float>(ins.target()) = static_cast<float>(ins.imm_i16());
)

/** Loads constant from constant pool into a register.
 */
INS(LOAD_CONST, Reg_U16,
    r<uint32_t>(ins.target()) = cp<uint32_t>(ins.imm_u16());
)

/** Loads copyable global value at given index to local register.
 */
INS(LOAD_GLOBAL, Reg_U16,
    r<uint32_t>(ins.target()) = gp<uint32_t>(ins.imm_u16());
)

/** Stores a 32bit value from a local register to a global location.
 
    Note that due to the encoding simplicity, the target register is used to store the source value(!).
 */
INS(STORE_GLOBAL, Reg_U16,
    gp<uint32_t>(ins.imm_u16()) = r<uint32_t>(ins.target());
)

/** Loads and stores of values from an extended register (above 255) to a short local register.
 
    This is to ensure that we can compile functions that would require more than 255 local slots, albeit at the costs of a lot more instructions for this copying. 

    Note that due to the encoding simplicity, the target register of store instructions is used to store the source value(!).

 */
INS(LOAD_EXT, Reg_U16,
    r<uint32_t>(ins.target()) = r<uint32_t>(ins.imm_u16());
)

INS(STORE_EXT, Reg_U16,
    r<uint32_t>(ins.imm_u16()) = r<uint32_t>(ins.target());
)

/** Converts float register to integer value. 
 
    The float value must be whole, otherwise the conversion is not valid (and NaN is never whole). Use the FLOOR, CEIL or ROUND instructions first to convert non-whole float values. This is the only instruction that converts floats to integers.

    Values above or below the int32_t range (including infinities) are clamped to INT32_MAX and INT32_MIN respectively. 
    
    TODO We might want to revisit the clamping and make out of range values a runtime error instead.
 */
INS(FTOI, Reg_Reg,
    float f = r<float>(ins.source1());
    int32_t i;
    // the range check must come first, as casting out of range float to int is undefined behavior. Note that -2^31 is exactly representable and in range, while 2^31 is not
    if (f >= 2147483648.0f) {
        i = INT32_MAX;
    } else if (f < -2147483648.0f) {
        i = INT32_MIN;
    } else {
        // NaN fails both range checks above and gets here, but then fails the whole check below as NaN != NaN
        i = static_cast<int32_t>(f);
        // TODO runtime error, the number is not whole
        if (static_cast<float>(i) != f)
            UNIMPLEMENTED;
    }
    r<int32_t>(ins.target()) = i;
)

/** Converts an integer register to a float value. 
 
    TODO integers above ~16m cannot be represented exactly as float and will loose precision. We might want to check for that and throw a runtime error perhaps.
 */
INS(ITOF, Reg_Reg,
    r<float>(ins.target()) = static_cast<float>(r<int32_t>(ins.source1()));
)

/** Rounds a float down to the largest whole number not greater than it, i.e. floor(2.7) == 2 and floor(-2.3) == -3. 
 
    The result is still a float, use FTOI to convert it to integer.
 */
INS(FLOOR, Reg_Reg,
    r<float>(ins.target()) = std::floor(r<float>(ins.source1()));
)

/** Rounds a float up to the smallest whole number not less than it, i.e. ceil(2.3) == 3 and ceil(-2.7) == -2.

    The result is still a float, use FTOI to convert it to integer.
 */
INS(CEIL, Reg_Reg,
    r<float>(ins.target()) = std::ceil(r<float>(ins.source1()));
)

/** Rounds a float to the nearest whole number, halves are rounded away from zero (as in school), i.e. round(2.5) == 3 and round(-2.5) == -3. 

    The result is still a float, use FTOI to convert it to integer.
  */
INS(ROUND, Reg_Reg,
    r<float>(ins.target()) = std::round(r<float>(ins.source1()));
)

/** Equality operators */
INS(CMPEQI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<uint32_t>(ins.source1()) == r<uint32_t>(ins.source2()));
)

INS(CMPEQF, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<float>(ins.source1()) == r<float>(ins.source2()));
)

/** Comparsion Operators or Integers
 */
INS(LTI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<int32_t>(ins.source1()) < r<int32_t>(ins.source2()));
)
INS(LTEI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<int32_t>(ins.source1()) <= r<int32_t>(ins.source2()));
)
INS(GTI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<int32_t>(ins.source1()) > r<int32_t>(ins.source2()));
)
INS(GTEI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<int32_t>(ins.source1()) >= r<int32_t>(ins.source2()));
)

/** Comparison Operators for Floats
 */
INS(LTF, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<float>(ins.source1()) < r<float>(ins.source2()));
)
INS(LTEF, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<float>(ins.source1()) <= r<float>(ins.source2()));
)
INS(GTF, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<float>(ins.source1()) > r<float>(ins.source2()));
)
INS(GTEF, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = (r<float>(ins.source1()) >= r<float>(ins.source2()));
)

/** Logic operators (on integers only) 
 */
INS(ANDI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) && r<int32_t>(ins.source2());
)
INS(ORI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) || r<int32_t>(ins.source2());
)

/** Bitwise logic operators (on integers only) */
INS(BIT_AND, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) & r<int32_t>(ins.source2());
)
INS(BIT_OR, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) | r<int32_t>(ins.source2());
)
INS(BIT_XOR, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) ^ r<int32_t>(ins.source2());
)
    
/** Integer Arithmetics. 
 */
INS(ADDI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) + r<int32_t>(ins.source2());
)
INS(SUBI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) - r<int32_t>(ins.source2());
)
INS(MULI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) * r<int32_t>(ins.source2());
)

/** Integer negation. 
 
    INT32_MIN overflows and wraps around to itself, as all other integer arithmetic does.
 */
INS(NEGI, Reg_Reg, 
    // negating INT32_MIN is undefined behavior in C++, so negate as unsigned to wrap around 
    r<int32_t>(ins.target()) = static_cast<int32_t>(0u - r<uint32_t>(ins.source1()));
)

/** Integer division and remainder.
 
    Unlike C++, the division rounds down (towards negative infinity) and the remainder has the sign of the divisor, so that a == (a div b) * b + (a mod b) holds and mod can be used for wrapping around, i.e. -7 div 2 == -4 and -7 mod 2 == 1. 

    INT32_MIN div -1 overflows and wraps around to INT32_MIN (its mod is 0), as all other integer arithmetic does.
 */
INS(DIVI, Reg_Reg_Reg, 
    int32_t a = r<int32_t>(ins.source1());
    int32_t b = r<int32_t>(ins.source2());
    // TODO runtime error
    if (b == 0)
        UNIMPLEMENTED;
    if (b == -1) {
        // a / -1 is undefined behavior for INT32_MIN in C++, so negate as unsigned to wrap around 
        r<int32_t>(ins.target()) = static_cast<int32_t>(0u - static_cast<uint32_t>(a));
    } else {
        int32_t q = a / b;
        // C++ rounds towards zero, so if there is a remainder and the signs differ, the result is one more than it should be
        if ((a % b != 0) && ((a < 0) != (b < 0)))
            --q;
        r<int32_t>(ins.target()) = q;
    }
)
INS(MODI, Reg_Reg_Reg, 
    int32_t a = r<int32_t>(ins.source1());
    int32_t b = r<int32_t>(ins.source2());
    // TODO runtime error
    if (b == 0)
        UNIMPLEMENTED;
    if (b == -1) {
        // anything mod -1 is 0, but INT32_MIN % -1 is undefined behavior in C++
        r<int32_t>(ins.target()) = 0;
    } else {
        int32_t m = a % b;
        // C++ remainder has the sign of the dividend, adjust it to have the sign of the divisor
        if (m != 0 && ((m < 0) != (b < 0)))
            m += b;
        r<int32_t>(ins.target()) = m;
    }
)

/** FLoat Arithmetics. 
 */
INS(ADDF, Reg_Reg_Reg, 
    r<float>(ins.target()) = r<float>(ins.source1()) + r<float>(ins.source2());
)
INS(SUBF, Reg_Reg_Reg, 
    r<float>(ins.target()) = r<float>(ins.source1()) - r<float>(ins.source2());
)
INS(MULF, Reg_Reg_Reg, 
    r<float>(ins.target()) = r<float>(ins.source1()) * r<float>(ins.source2());
)

/** Float negation.
 
    Only flips the sign, so unlike 0 - x, negating 0 gives -0.
 */
INS(NEGF, Reg_Reg, 
    r<float>(ins.target()) = - r<float>(ins.source1());
)

/** Float division, i.e. the `/` operator.
 
    Division by zero is a runtime error (and not infinity or NaN).
 */
INS(DIVF, Reg_Reg_Reg, 
    float b = r<float>(ins.source2());
    // TODO runtime error
    if (b == 0)
        UNIMPLEMENTED;
    r<float>(ins.target()) = r<float>(ins.source1()) / b;
)

/** Integer division of floats, i.e. the `div` operator on numbers. 
 
    The result is a whole number (still float), rounded down (towards negative infinity), the same as DIVI, i.e. -7 div 2 == -4. Works for non-whole numbers as well, i.e. 7.5 div 2 == 3. 

    Computed from the remainder (see MODF) as (a - a mod b) / b, which is exact for whole numbers, while floor(a / b) could be off by one when a / b rounds up to the next whole number. The final round only removes the rounding error for non-whole numbers.
 */
INS(IDIVF, Reg_Reg_Reg, 
    float a = r<float>(ins.source1());
    float b = r<float>(ins.source2());
    // TODO runtime error
    if (b == 0)
        UNIMPLEMENTED;
    float m = std::fmod(a, b);
    if (m != 0 && ((m < 0) != (b < 0)))
        m += b;
    r<float>(ins.target()) = std::round((a - m) / b);
)

/** Remainder of float division, i.e. the `mod` operator on numbers. 
 
    The result has the sign of the divisor, the same as MODI, i.e. -7 mod 2 == 1 and so that a == (a div b) * b + (a mod b). Works for non-whole numbers as well, i.e. 7.5 mod 2 == 1.5 and -90 mod 360 == 270.

    Uses fmod, which is exact, and adjusts the sign. Note that for tiny negative a, the adjusted remainder may round to b itself (e.g. -1e-10 mod 360 == 360).
 */
INS(MODF, Reg_Reg_Reg, 
    float a = r<float>(ins.source1());
    float b = r<float>(ins.source2());
    // TODO runtime error
    if (b == 0)
        UNIMPLEMENTED;
    float m = std::fmod(a, b);
    if (m != 0 && ((m < 0) != (b < 0)))
        m += b;
    r<float>(ins.target()) = m;
)

#undef INS