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
 */
INS(CALL, Reg_Reg_Reg, 
)

/** Calls the native function in the source1 register. The arguments start at source2 register. 
 
    The native function is a C++ function that is stored in the constant pool. 
 */
INS(CALL_NATIVE, Reg_Reg_Reg, 
)



/** Loads an integer immediate value into an integer register. 
 
    The immediate value is a 16bit signed integer, which is sign-extended to 32bit when loaded into the register. Larger values can be loaded using the LOAD_CONST32 instruction. 
  */
INS(LOADI, Reg_I16,
    r<int32_t>(ins.target()) = ins.imm_i16();
)

INS(LOAD_CONST32, Reg_U16,
    r<uint32_t>(ins.target()) = cp<uint32_t>(ins.imm_u16());
)

INS(LOAD_CONST64, Reg_U16,
    r<uint64_t>(ins.target()) = cp<uint64_t>(ins.imm_u16());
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