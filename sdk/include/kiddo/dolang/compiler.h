#pragma once

#include <unordered_map>
#include <vector>

#include <kiddo/dolang/ast.h>
#include <kiddo/dolang/ast_program.h>
#include <kiddo/dolang/ast_type.h>
#include <kiddo/dolang/vm_program.h>

namespace kiddo::dolang {

    /** Takes typechecked AST and compiles it down to a bytecode.

        A rather simple compiler that takes the typechecked AST and compiles it down to a bytecode representation of the program. The compiler is not very smart and does very little optimizations. This should not hurt as much because the whole VM is fairly inefficient and most of performant code should be done with native functions anyway.

        NOTE should this ever become a problem, we can add optimizers which take vm::Function and convert it to an optimizer version. 
     */
    class Compiler {
    public:

        static unique_ptr<vm::Program> compile(ast::Program const & program) {
            Compiler c{program};
            c.compileProgram();
            return std::make_unique<vm::Program>(std::move(c.p_));
        }

    private:

        static constexpr uint32_t INVALID_SLOT = static_cast<uint32_t>(-1);

        static constexpr ast::Function * STATIC_INITIALIZER = nullptr; 

        class Label;
        class LoopGuard;
        class LocalsGuard;
        class TemporarySlotsGuard;

        /** Slot metadata information consisting of the slot index and the type of the variable stored in that slot. 

            This is used to keep track of local variables and their slots in the function's local variable map. The type is necessary to determine the slot size (number of consecutive slots) as well as the type of the variable stored in there for a potential GC stack map.
         */
        class SlotInfo {
        public:
            uint32_t index;
            ast::Type const * type;

            SlotInfo(): index{INVALID_SLOT}, type{nullptr} { }

            SlotInfo(uint32_t index, ast::Type const * type): index{index}, type{type} { }
        }; 

        /** Compiler context
         
            Keeps track of the function being compiled, the local variables and their slots and the temporary slots used by the function. Also keeps track of the break and continue labels for the current loop or match context, if any.
            
            Local variables are added every time a new const or let declaration is found, as well as for all arguments of the function at the beginning. Temporary slots are allocated *after* local variables and are cleared after every statement. This means that we can add local variables as we go as long as we do it before any temporaries are allocated for the statement, which is straightforward to enforce.  

            Lexical scopes within the function are handled by the LocalsGuard, which removes the variables declared in the scope and frees their slots for reuse. This means that a single slot can hold values of different types in different parts of the function.
         */
        class Context {
        public:
            Context(Compiler * c, ast::Function const * ast):
                c_{c},
                ast_{ast},
                parent_{c->f_} 
            {
                c_->f_ = this;
                if (ast != STATIC_INITIALIZER) {
                    // add arguments to the local variables
                    for (auto * arg : *ast) {
                        locals_.push_back(Local{arg->name()->symbol(), SlotInfo{localSlots_, arg->type()}});
                        localSlots_ += arg->type()->numSlots();
                    }
                }
                // update number of registers used by the function to include the local variables
                f_.updateNumRegisters(localSlots_);
            }

            ~Context() {
                // if we are staticinilizer, set the static initializer function of the program
                if (ast_ == STATIC_INITIALIZER) {
                    c_->p_.setStaticInitializer(std::move(f_), c_->globalSlots_);
                // if this is top level function declaration, set the function with corresponding index in the program to the compiled function
                } else if (ast_->kind() == ast::Kind::Function) {
                    c_->p_.setFunction(c_->functions_[ast_->name()->symbol()].index, std::move(f_));

                // otherwise just add the function itself to the program
                } else {
                     c_->p_ << std::move(f_);
                }
                // restore the parent context
                c_->f_ = parent_;
            }

            /** Returns the current bytecode function into which new instructions are being added.
             */
            vm::Function & f() { return f_; }

            /** Returns the break label for the current context.
             */
            Label * breakLabel() const { return breakLabel_; }

            /** Returns the continue label for the current context.
             */
            Label * continueLabel() const { return continueLabel_; }

            /** Returns slot corresponding to the given local variable. 
             */
            uint32_t getVariableSlot(ast::Symbol name) {
                // search from the most recently added variable so that inner scopes shadow the outer ones
                for (auto it = locals_.rbegin(); it != locals_.rend(); ++it)
                    if (it->name == name)
                        return it->slot.index;
                return INVALID_SLOT;
            }

            /** Reserves slot(s) for a new local variable of given type and returns the first one.
             
                The variable is not visible until it is added via addVariable(). This allows compiling its initializer directly to the slot while the variable's name still refers to the variable it shadows, if any. 
             */
            uint32_t reserveVariableSlot(ast::Type const * type) {
                ASSERT(tempSlots_ == 0); // we do not support adding local variables after temporaries have been allocated
                uint32_t slot = localSlots_;
                localSlots_ += type->numSlots();
                f_.updateNumRegisters(localSlots_);
                return slot;
            }

            /** Adds variable stored in already reserved slot to the current scope. 
             
                The typechecker has already verified that the name is unique in the scope.
             */
            void addVariable(ast::Symbol name, uint32_t slot, ast::Type const * type) {
                ASSERT(slot + type->numSlots() <= localSlots_);
                locals_.push_back(Local{name, SlotInfo{slot, type}});
            }

            /** Reserves temporary slot(s) for the given type. 
             */
            uint32_t getTempSlot(ast::Type const * type) {
                if (type == c_->compileToType_) {
                    c_->compileToType_ = nullptr;
                    return c_->compileToSlot_;
                }
                uint32_t result = localSlots_ + tempSlots_;
                ASSERT(result <= 255); // we do not support more than 256 registers for now
                temp_.push_back(type);
                uint32_t numSlots = type->numSlots();
                tempSlots_ += numSlots;
                f_.updateNumRegisters(result + numSlots);
                return result;
            }

            /** Returns the number of temporary slots currently in use.
             */
            uint32_t numTempSlots() const { return tempSlots_; }

            /** Adds an instruction to the current function.
             */
            Context & operator << (vm::Instruction const & ins) {
                f_.addInstruction(ins);
                return *this;
            }

        private:

            friend class LoopGuard;
            friend class LocalsGuard;
            friend class TemporarySlotsGuard;

            /** Clears temporary slots up to a specified number, allowing their reuse.
             
                Only to be used by the TemporarySlotsGuard, which makes sure that the temporaries are always released in the opposite order to their allocation. 
             */
            void resetTemporariesTo(uint32_t numSlots) {
                ASSERT(numSlots <= tempSlots_);
                uint32_t valuesToKeep = 0;
                uint32_t usedSlots = 0;
                for (ast::Type const * type : temp_) {
                    if (usedSlots >= numSlots)
                        break;
                    usedSlots += type->numSlots();
                    ++valuesToKeep;
                }
                ASSERT(usedSlots == numSlots);
                temp_.resize(valuesToKeep);
                tempSlots_ = numSlots;
            }

            Compiler * c_;
            ast::Function const * ast_;
            Context * parent_ = nullptr;

            vm::Function f_;

            Label * breakLabel_ = nullptr;
            Label * continueLabel_ = nullptr;

            /** Local variable, i.e. its name and the slot(s) it occupies. 
             */
            struct Local {
                ast::Symbol name;
                SlotInfo slot;
            };

            // currently visible local variables and their slots in the order of their declaration (and therefore also in the order of their slots). There are at most 256 registers so linear search is fine
            std::vector<Local> locals_;
            // number of local slots (after this is where we take temporary registers from)
            uint32_t localSlots_ = 0;

            // temporary slot types (this can be used as a stack map for GC)
            std::vector<ast::Type const *> temp_;
            // total number of temporary slots used (currently)
            uint32_t tempSlots_ = 0;
        }; // compiler::Context

        /** A label in the generated code.
         
            The label keeps track of its relocations via the use() method, which returns the label's offset if known, or a placeholder offset and a stores a relocation if not known yet. When the label is destroyed, its relocations are applied. 
         */
        class Label {
        public:

            static constexpr uint32_t INVALID_ADDRESS = static_cast<uint32_t>(-1);

            Label(Context * f):
                f_{f->f()} {
            }

            ~Label() {
                applyRelocations();
            }

            /** Returns true of the label is valid, i.e. has known address. 
             */
            bool valid() const { return address_ != INVALID_ADDRESS; }

            /** Returns the address of the label. Will return INVALID_ADDRESS if the label has not been set yet.
             */
            uint32_t address() const { return address_; }

            /** Sets the address of the label. 
             
                Each label can only be set once and must be set before it is destroyed, otherwise the relocations will not be applied and the generated code will be invalid.
             */
            void setAddress(uint32_t address) {
                ASSERT(address_ == INVALID_ADDRESS);
                address_ = address;
            }

            /** Sets the label to the current position in the function.
             */
            void set() {
                address_ = f_.numInstructions();
            }

            /** Records that the next emitted instruction jumps to the label and returns a placeholder offset for it.

                The real offset is filled in (and checked that it fits in the instruction) by applyRelocations(), for both forward and backward jumps.
            */
            int32_t use() {
                relocations_.emplace_back(f_.numInstructions());
                return 0;
            }

            /** Applies the label's relocations. Can only be called on valid labels. 
             */
            void applyRelocations() {
                ASSERT(valid());
                // the offsets are relative to the instruction after the jump, as the VM increments pc before executing the instruction
                for (uint32_t insIndex : relocations_)
                    f_.at(insIndex).relocate(static_cast<int32_t>(address_) - static_cast<int32_t>(insIndex + 1));
                relocations_.clear();
            }

        private:

            vm::Function & f_;

            uint32_t address_ = INVALID_ADDRESS;

            std::vector<uint32_t> relocations_;
            
        };   

        /** RAII guard for temporary slots.
         
            Takes reading of current number of temporary slots and restores it when destroyed. This is the only way to release temporary slots. Slots that must outlive the guard, such as the result of an expression, have to be reserved before the guard is created.
         */
        class TemporarySlotsGuard {
        public:
            TemporarySlotsGuard(Context * ctx):
                ctx_{ctx},
                saved_{ctx->numTempSlots()} {
            }

            TemporarySlotsGuard(TemporarySlotsGuard const &) = delete;
            TemporarySlotsGuard & operator = (TemporarySlotsGuard const &) = delete;

            ~TemporarySlotsGuard() {
                ctx_->resetTemporariesTo(saved_);
            }

        private:
            Context * ctx_;
            uint32_t saved_;
        }; // Compiler::TemporarySlotsGuard
        
        /** RAII guard for lexical scopes.
         
            When destroyed, removes all local variables declared since its creation and releases their slots. There must be no temporaries in use at that point as they are allocated after the local variables.
         */
        class LocalsGuard {
        public:
            LocalsGuard(Context * ctx):
                ctx_{ctx},
                oldNumLocals_{ctx->locals_.size()},
                oldLocalSlots_{ctx->localSlots_} {
            }

            LocalsGuard(LocalsGuard const &) = delete;
            LocalsGuard & operator = (LocalsGuard const &) = delete;

            ~LocalsGuard() {
                ASSERT(ctx_->tempSlots_ == 0);
                ASSERT(oldNumLocals_ <= ctx_->locals_.size());
                ctx_->locals_.erase(ctx_->locals_.begin() + oldNumLocals_, ctx_->locals_.end());
                ctx_->localSlots_ = oldLocalSlots_;
            }

        private:
            Context * ctx_;
            size_t oldNumLocals_;
            uint32_t oldLocalSlots_;
        }; // Compiler::LocalsGuard

        /** RAII guard for loop context information.
         
            Enables loop context when created and restores previous values when destroyed. This is used to allow break and continue statements inside loops, but not outside.
         */
        class LoopGuard {
        public:

            LoopGuard(Compiler * c, Label & breakLabel, Label & continueLabel):
                ctx_{c->f_},
                oldBreakLabel_{ctx_->breakLabel_},
                oldContinueLabel_{ctx_->continueLabel_} {
                ctx_->breakLabel_ = &breakLabel;
                ctx_->continueLabel_ = &continueLabel;
            }

            ~LoopGuard() {
                ctx_->breakLabel_ = oldBreakLabel_;
                ctx_->continueLabel_ = oldContinueLabel_;
            }

        private:
            Compiler::Context * ctx_;
            Label * oldBreakLabel_;
            Label * oldContinueLabel_;
        };

        /** LValue (storable value) 
         
            Traces the type of the lvalue as well as the slot (and base for GC) where the lvalue is stored.

         */
        class LValue {
        public:

            enum class Kind {
                Local, 
                Global,
                Pointer,
            }; // LValue::Kind

            static LValue local(uint32_t slot) { return LValue{slot, KIND_LOCAL}; }
            static LValue global(uint32_t slot) { return LValue{slot, KIND_GLOBAL}; }


            Kind kind() const { 
                switch (base_) {
                    case KIND_LOCAL: return Kind::Local;
                    case KIND_GLOBAL: return Kind::Global;
                    default: return Kind::Pointer;
                }
            }

            uint32_t slot() const { return slot_; }

            uint32_t base() const { return base_; }

        private:

            static constexpr uint32_t KIND_LOCAL = static_cast<uint32_t>(-1);
            static constexpr uint32_t KIND_GLOBAL = static_cast<uint32_t>(-2);

            LValue(uint32_t slot, uint32_t base): slot_{slot}, base_{base} {}
            
            uint32_t slot_; 
            uint32_t base_ = KIND_LOCAL;
        }; 


        Compiler(ast::Program const & program):
            pgm_{program} {
        }

        uint32_t compile(ast::Node const * node);

        /** Compiles the given node and stores the result in the specified slot. 
         
            This is used to avoid unnecessary MOV instructions when the result of the compilation can be stored directly in the desired slot. The type of the node must match the type of the slot, otherwise an assertion will fail.

            It's accomplished either by the compileToSlot hint, or if the hint fails, for whatever reason, will emit the MOV instruction as a fallback. 
         */
        uint32_t compileTo(ast::Node const * node, uint32_t slot) {
            ASSERT(compileToType_ == nullptr);
            compileToType_ = node->type();
            compileToSlot_ = slot;
            uint32_t result = compile(node);
            if (result != slot) {
                if (node->type()->numSlots() == 1) {
                    // if the result is not in the requested slot, we need to move it there
                    *f_ << vm::Instruction::MOV(slot, result);
                    result = slot;
                } else {
                    UNIMPLEMENTED;
                }
            }
            compileToType_ = nullptr;
            return result;
        }

        void compileProgram();
        uint32_t compileBlock(ast::Block const * n);
        uint32_t compileIdentifier(ast::Identifier const * n);
        uint32_t compileBoolean(ast::Boolean const * n);
        uint32_t compileNumber(ast::Number const * n);
        uint32_t compileFunction(ast::Function const * n);
        uint32_t compileGlobalDecl(ast::GlobalDecl const * n);
        uint32_t compileLocalDecl(ast::VarDecl const * n);
        uint32_t compileConstDecl(ast::ConstDecl const * n);
        uint32_t compileLetDecl(ast::LetDecl const * n);
        uint32_t compileBreak(ast::Break const * n);
        uint32_t compileContinue(ast::Continue const * n);
        uint32_t compileReturn(ast::Return const * n);
        uint32_t compileIf(ast::If const * n);
        uint32_t compileAssign(ast::Assign const * n);
        uint32_t compileWhile(ast::While const * n);
        uint32_t compileFor(ast::For const * n);
        uint32_t compileBinaryOpArithmetic(ast::BinaryOp const * n);
        uint32_t compileBinaryOpEquals(ast::BinaryOp const * n);
        uint32_t compileBinaryOp(ast::BinaryOp const * n);
        uint32_t compileUnaryOp(ast::UnaryOp const * n);
        uint32_t compileCall(ast::Call const * n);

        /** Compiles given node as an lvalue. 
         
            Note that this must be possible (lvalue compatibility has already been checked by the typechecker). The lvalue can then be used to store values as it contains the place where the value exists, as well as the kind of the place, which is necessary to determine the insructions to use for storing the value and/or the GC stack map for the value. 

            To load the value stored in the lvalue, use the load() method. 
         */
        LValue compileLValue(ast::Node const * node);

        /** Loads the value of already compiled l-value and returns the slot it is in.

            Local variables are not copied, their own slot is returned instead.
         */
        uint32_t load(LValue const & from, ast::Type const * type);

        /** Stores the value in given slot to already compiled l-value.

            The value must already be of the given type, i.e. the type of the l-value. Does nothing if the value already is in the local variable's slot.
         */
        void store(LValue const & target, ast::Type const * type, uint32_t value);

        /** Compiles the assignment dest = src, including any implicit casts.
         */
        void store(ast::Node * dest, ast::Node * src);

        /** Emits the instruction for given arithmetic operator, or its compound assignment version (i.e. both + and +=).

            Both operands must already be of the given type.
            TODO how to deal with implicit casts etc? 
         */
        void emitArithmetic(ast::TokenKind op, ast::Type const * type, uint32_t dest, uint32_t left, uint32_t right);

        uint32_t implicitCast(uint32_t slot, ast::Type const * from, ast::Type const * to);

        uint32_t getGlobalSlot(ast::Symbol name) {
            auto it = globals_.find(name);
            if (it == globals_.end())
                return INVALID_SLOT;
            return it->second.index;
        }

        /** The typechecked program being compiled. 
         */
        ast::Program const & pgm_;

        /** The resulting bytecode. 
         */
        vm::Program p_;

        /** Mapping from global variables to their slot numbers and types. 
         */
        std::unordered_map<ast::Symbol, SlotInfo> globals_;
        uint32_t globalSlots_ = 0;

        /** Function indices of top level functions so that the functions can be added properly to their place in the program. */
        std::unordered_map<ast::Symbol, SlotInfo> functions_;

        /** The context for the current function being compiled. 
         */
        Context * f_ = nullptr;

        /** Slot hint for cases when we want to store the result of a compilatin directly into a specific slot. 
         
            This works by the next free slot request checking if the requested type is identical and if yes, using this value instead of reserving new slot. 
         */
        ast::Type const * compileToType_ = nullptr;
        uint32_t compileToSlot_ = INVALID_SLOT;

    }; // dolang::Compiler

} // namespace kiddo::dolang
