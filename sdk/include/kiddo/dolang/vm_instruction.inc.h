#ifndef INS  
#error "INS macro must be defined before including this file"
#endif

/** No operation.
 
    Here because we can. Also might serve as a placeholder for some future extended instructions.
 */
INS(NOP, OpcodeOnly, 
    {}
)

/** Halts the execution and exits the VM loop. 
 
    Mostly useful for debugging purposes, not really in games, where the VM loop can be exitted by returning from the top function via the RET instruction.
 */
INS(HALT, OpcodeOnly,
    goto loopExit;
)

/** Calls the function in the source1 register. The arguments start at source2 register. 
 
    CALL targetReg, funReg, argStartReg
 */
INS(CALL, Reg_Reg_Reg, 
    enterFunction(program_->function(r<uint32_t>(ins.source1())), ins.source2(), bp_ + ins.target());
)

/** Returns from a void function with no value returned.
 */
INS(RET, OpcodeOnly,
    leaveFunction();
)

/** Returns from a function returning a copyable 32-bit value. 
 */
INS(RET32, Reg,
    ASSERT(rr_ != nullptr);
    *rr_ = r<uint32_t>(ins.source1());
    leaveFunction();
)

/** Returns from a function returning a copyable 64-bit value. 
 */
INS(RET64, Reg,
    ASSERT(rr_ != nullptr);
    *reinterpret_cast<Aliased<uint64_t> *>(rr_) = r<uint64_t>(ins.source1());
    leaveFunction();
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
INS(BREQ32, Reg_Reg_I8,
    if (r<uint32_t>(ins.source1()) == r<uint32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if 64bit values are identical. 
 */
INS(BREQ64, Reg_Reg_I8,
    if (r<uint64_t>(ins.source1()) == r<uint64_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if 32bit values are not identical.
 */
INS(BRNE32, Reg_Reg_I8,
    if (r<uint32_t>(ins.source1()) != r<uint32_t>(ins.source2()))
        pc_ += ins.imm_i8();
)

/** Branch if 64bit values are not identical. 
 */
INS(BRNE64, Reg_Reg_I8,
    if (r<uint64_t>(ins.source1()) != r<uint64_t>(ins.source2()))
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

/** Loads an integer immediate value into an integer register. 
 
    The immediate value is a 16bit signed integer, which is sign-extended to 32bit when loaded into the register. Larger values can be loaded using the LOAD_CONST32 instruction. 
  */
INS(LOADI, Reg_I16,
    r<int32_t>(ins.target()) = ins.imm_i16();
)

/** Loads  32bit constant from constant pool into a register.
 */
INS(LOAD_CONST32, Reg_U16,
    r<uint32_t>(ins.target()) = cp<uint32_t>(ins.imm_u16());
)

/** Loads a 64bit constant from the constant pool into a register.
 */
INS(LOAD_CONST64, Reg_U16,
    r<uint64_t>(ins.target()) = cp<uint64_t>(ins.imm_u16());
)

/** Loads copyable global value at given index to local register.
 */
INS(LOAD_GLOBAL32, Reg_U16,
    r<uint32_t>(ins.target()) = gp<uint32_t>(ins.imm_u16());
)

/** Loads a 64bit global value at the given index to a local register.
 */
INS(LOAD_GLOBAL64, Reg_U16,
    r<uint64_t>(ins.target()) = gp<uint64_t>(ins.imm_u16());
)

/** Stores a 32bit value from a local register to a global location.
 
    Note that due to the encoding simplicity, the target register is used to store the source value(!).
 */
INS(STORE_GLOBAL32, Reg_U16,
    gp<uint32_t>(ins.imm_u16()) = r<uint32_t>(ins.target());
)

/** Stores a 64bit value from a local register to a global location.
 
    Note that due to the encoding simplicity, the target register is used to store the source value(!).
 */
INS(STORE_GLOBAL64, Reg_U16,
    gp<uint64_t>(ins.imm_u16()) = r<uint64_t>(ins.target());
)

/** Loads and stores of values from an extended register (above 255) to a short local register.
 
    This is to ensure that we can compile functions that would require more than 255 local slots, albeit at the costs of a lot more instructions for this copying. 

    Note that due to the encoding simplicity, the target register of store instructions is used to store the source value(!).

 */
INS(LOAD_EXT32, Reg_U16,
    r<uint32_t>(ins.target()) = r<uint32_t>(ins.imm_u16());
)

INS(LOAD_EXT64, Reg_U16,
    r<uint64_t>(ins.target()) = r<uint64_t>(ins.imm_u16());
)

INS(STORE_EXT32, Reg_U16,
    r<uint32_t>(ins.imm_u16()) = r<uint32_t>(ins.target());
)

INS(STORE_EXT64, Reg_U16,
    r<uint64_t>(ins.imm_u16()) = r<uint64_t>(ins.target());
)

/** Creates a bitwise copy of a 32bit long value from source to target regster.
 */
INS(MOV32, Reg_Reg, 
    r<uint32_t>(ins.target()) = r<uint32_t>(ins.source1());
)

/** Creates a bitwise copy of a 64bit long value from source to target register.
 */
INS(MOV64, Reg_Reg, 
    r<uint64_t>(ins.target()) = r<uint64_t>(ins.source1());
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

/** Logic operators (on integers only) 
 */
INS(ANDI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) & r<int32_t>(ins.source2());
)
INS(ORI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) | r<int32_t>(ins.source2());
)
INS(XORI, Reg_Reg_Reg, 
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
INS(DIVI, Reg_Reg_Reg, 
    r<int32_t>(ins.target()) = r<int32_t>(ins.source1()) / r<int32_t>(ins.source2());
)

#undef INS