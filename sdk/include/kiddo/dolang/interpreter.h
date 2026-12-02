#pragma once

#include <kiddo/dolang/value.h>

namespace kiddo::dolang {


    /** Register File for the doLang interpreter.
     
        Contains a sequence of registers that are used by the interpreter to store values - function arguments, local variables and temporary variables. 
     */
    class RegisterFile {
    public:


    private:

        Value * registers_;
        uint32_t numRegisters_ = 0;

    }; // dolang::RegisterFile


    class FunctionContext {
    private:
        // base pointer
        uint32_t bp_ = 0;
    }; // dolang::FunctionContext

    /** doLang interpreter. 
     */
    class Interpreter {

    }; // dolang::Interpreter

} // namespace kiddo::dolang

