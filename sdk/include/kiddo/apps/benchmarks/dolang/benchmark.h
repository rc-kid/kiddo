#pragma once

#include <kiddo/stream.h>
#include <kiddo/ui/app.h>
#include <kiddo/ui/tile_grid.h>
#include <kiddo/error.h>
#include <kiddo/dolang/ast_parser.h>
#include <kiddo/dolang/ast_typechecker.h>
#include <kiddo/dolang/compiler.h>
#include <kiddo/dolang/vm.h>

namespace kiddo {

    /** Source code of the doLang benchmark programs. 
     
        The program consists of given number of identical units, each of which has UNIT_LINES lines of code. The units only differ in the names of their functions and globals. The source is generated as it is being read so that it does not occupy any memory. 

        All numbers in the program have the specified type (num or int) and the program does not use any other language features that would be specific to either of them, so that the same program can be used for both types. This means that all literals must be stored in variables of given type first as doLang literals are num otherwise. All values are whole and small enough to be represented exactly by both types so both versions calculate the same results.
     */
    class DoLangBenchmarkSource : public ReadStream {
    public:

        static constexpr uint32_t UNIT_LINES = 100;

        /** Number of functions in each unit, the last one of which is the unit's entry point. It takes no arguments and returns a number of the benchmarked type.
         */
        static constexpr uint32_t UNIT_FUNCTIONS = 8;

        /** Creates the source with given number of units and name of the numeric type to use. 
         */
        DoLangBenchmarkSource(uint32_t numUnits, char const * type):
            numUnits_{numUnits}, 
            type_{type} {
            updateUnitName();
        }

        uint32_t read(uint8_t * buffer, uint32_t bufferSize) override {
            uint32_t result = 0;
            while (result < bufferSize && ! eof()) {
                // if we are inside of a placeholder, use its value first
                if (*placeholder_ != 0) {
                    buffer[result++] = static_cast<uint8_t>(*(placeholder_++));
                    continue;
                }
                char c = *(pos_++);
                switch (c) {
                    case '#':
                        placeholder_ = unitName_;
                        break;
                    case '$':
                        placeholder_ = type_;
                        break;
                    default:
                        buffer[result++] = static_cast<uint8_t>(c);
                        break;
                }
                // the unit always ends with a new line, so there is never a placeholder left here
                if (*pos_ == 0) {
                    ++unit_;
                    pos_ = UNIT;
                    updateUnitName();
                }
            }
            return result;
        }

        bool eof() const override { return unit_ >= numUnits_; }

    private:

        /** Converts the unit index to text. 
         */
        void updateUnitName() {
            // the placeholder may still point to the end of the previous name, which can be in the middle of the new one
            placeholder_ = "";
            ASSERT(unit_ <= 9999);
            char * x = unitName_ + sizeof(unitName_) - 1;
            *x = 0;
            uint32_t value = unit_;
            do {
                *(--x) = '0' + value % 10;
                value /= 10;
            } while (value != 0);
            memmove(unitName_, x, unitName_ + sizeof(unitName_) - x);
        }

        /** Single unit of the program, # is replaced with the unit index and $ with the numeric type. 
         */
        static constexpr char const * UNIT = 
            "global total#: $ = 0\n"
            // arithmetic
            "fun poly#(x: $, y: $) -> $\n"
            "  let two: $ = 2\n"
            "  let three: $ = 3\n"
            "  let a = x * two + y * three\n"
            "  let b = (x + y) * (x - y) + a\n"
            "  let c = -b + a * two\n"
            "  if c == a then\n"
            "    c += three\n"
            "  else\n"
            "    c -= y\n"
            "  return c\n"
            // simple loop
            "fun sum#(n: $) -> $\n"
            "  let one: $ = 1\n"
            "  let i: $ = 0\n"
            "  let s: $ = 0\n"
            "  while true do\n"
            "    if i == n then\n"
            "      break\n"
            "    let sq = i * i\n"
            "    s = s + sq - i\n"
            "    i += one\n"
            "  return s\n"
            // recursion
            "fun fib#(n: $) -> $\n"
            "  let zero: $ = 0\n"
            "  let one: $ = 1\n"
            "  if n == zero then\n"
            "    return zero\n"
            "  if n == one then\n"
            "    return one\n"
            "  return fib#(n - one) + fib#(n - one - one)\n"
            // nested loops with calls
            "fun grid#(w: $, h: $) -> $\n"
            "  let one: $ = 1\n"
            "  let count: $ = 0\n"
            "  let y: $ = 0\n"
            "  while true do\n"
            "    if y == h then\n"
            "      break\n"
            "    let x: $ = 0\n"
            "    while true do\n"
            "      if x == w then\n"
            "        break\n"
            "      if x == y then\n"
            "        count += one\n"
            "      else\n"
            "        count += poly#(x, y) - poly#(y, x)\n"
            "      x += one\n"
            "    y += one\n"
            "  return count\n"
            // multiplication in a loop
            "fun power#(n: $) -> $\n"
            "  let one: $ = 1\n"
            "  let x: $ = 2\n"
            "  let i: $ = 0\n"
            "  let r = one\n"
            "  while true do\n"
            "    if i == n then\n"
            "      break\n"
            "    r *= x\n"
            "    i += one\n"
            "  return r\n"
            // booleans
            "fun odd#(n: $) -> $\n"
            "  let one: $ = 1\n"
            "  let i: $ = 0\n"
            "  let count: $ = 0\n"
            "  let odd = false\n"
            "  while true do\n"
            "    if i == n then\n"
            "      break\n"
            "    if odd then\n"
            "      odd = false\n"
            "      count += one\n"
            "    else\n"
            "      odd = true\n"
            "    i += one\n"
            "  return count\n"
            // scopes
            "fun scopes#(n: $) -> $\n"
            "  let one: $ = 1\n"
            "  let r = n\n"
            "  if n == one then\n"
            "    let s = r + one\n"
            "    r = s * s\n"
            "  else\n"
            "    let s = r - one\n"
            "    let t = s * s\n"
            "    r = t + s\n"
            "  return r\n"
            // entry point, uses globals
            "fun unit#() -> $\n"
            "  let a: $ = 10\n"
            "  let b: $ = 20\n"
            "  total# += sum#(b)\n"
            "  total# += fib#(a)\n"
            "  total# += grid#(a, b)\n"
            "  total# += power#(a)\n"
            "  total# += odd#(b)\n"
            "  total# += scopes#(b)\n"
            "  total# -= a\n"
            "  let r = poly#(a, b)\n"
            "  if r == total# then\n"
            "    return a\n"
            "  return total# + r\n";

        uint32_t numUnits_;
        char const * type_;
        uint32_t unit_ = 0;
        char const * pos_ = UNIT;
        char const * placeholder_ = "";
        char unitName_[5];

    }; // kiddo::DoLangBenchmarkSource

    /** Benchmark of the doLang frontend, compiler and virtual machine. 
     
        Parses, typechecks, compiles and executes programs of increasing size (100 to 10000 lines) and displays the time and memory each phase took. Whether the programs use num, or int is determined by the template argument (float for num, int32_t for int).

        The time is in milliseconds for each phase: parsing (P), typechecking (T), compilation (C) and execution (E). Parsing time includes generating the source code, which is never in memory. 

        The memory is the actual number of heap bytes used (including the allocator overhead), displayed in kilobytes, by:

        - ast::Program after it has been typechecked, before the compilation (AST)
        - vm::Program after the ast::Program has been deleted (VM)

        The program is executed after the AST is deleted. Memory used by the execution itself (registers, globals, call stack) is not included. 

        Running out of memory is a fatal error, so before each program, the memory it needs is estimated from the previous one, as it grows linearly with the program size. If there is not enough, the program and all the larger ones are skipped. 

        Single phase is executed per frame so that the progress is visible. Press A to run again, B to exit.
     */
    template<typename T>
    class DoLangBenchmark : public ui::App<void> {
    public:

        static_assert(std::is_same_v<T, float> || std::is_same_v<T, int32_t>, "only num (float) and int (int32_t) are supported");

        static constexpr char const * TYPE_NAME = std::is_same_v<T, float> ? "num" : "int";

        String name() const override { return STR("dolang-" << TYPE_NAME); }

        DoLangBenchmark() {
            using namespace ui;
            text_ = addChild(new ui::TileGrid{40, 15, Palette256})
                << SetRect(Rect::WH(320, 240));
            tg_ = & text_->contents();
            tg_->text(0, 0) << "doLang benchmark - " << TYPE_NAME;
            tg_->text(COLUMNS[0], 1) << "Time [ms]";
            tg_->text(COLUMNS[NUM_PHASES], 1) << "Mem [kB]";
            tg_->text(0, 2) << "lines";
            for (uint32_t i = 0; i < NUM_COLUMNS; ++i)
                tg_->text(COLUMNS[i], 2) << COLUMN_NAMES[i];
            for (uint32_t i = 0; i < NUM_PROGRAMS; ++i)
                tg_->text(0, FIRST_ROW + i) << (PROGRAM_UNITS[i] * DoLangBenchmarkSource::UNIT_LINES);
            tg_->text(0, 14) << "A: run again   B: exit";
            restart();
        }

    protected:

        void loop() override {
            ui::App<void>::loop();
            if (btnPressed(Btn::B))
                return exit();
            if (btnPressed(Btn::A))
                return restart();
            if (program_ >= NUM_PROGRAMS)
                return;
            // results from previous frame are now visible, so we can block for the next phase
            if (phase_ == 0 && ! checkMemory()) {
                program_ = NUM_PROGRAMS;
                return;
            }
            runPhase();
            if (++phase_ == NUM_PHASES) {
                phase_ = 0;
                ++program_;
            }
        }

    private:

        static constexpr uint32_t NUM_PROGRAMS = 8;
        static constexpr uint32_t NUM_PHASES = 4;
        static constexpr uint32_t PROGRAM_UNITS[NUM_PROGRAMS] = { 1, 5, 10, 20, 30, 40, 50, 100 };
        static constexpr char const * PHASE_NAMES[NUM_PHASES] = { "parse", "typecheck", "compile", "execute" };

        // time for each phase, followed by the memory of ast::Program and vm::Program
        static constexpr uint32_t NUM_COLUMNS = NUM_PHASES + 2;
        static constexpr uint32_t COLUMN_AST = NUM_PHASES;
        static constexpr uint32_t COLUMN_VM = NUM_PHASES + 1;
        static constexpr char const * COLUMN_NAMES[NUM_COLUMNS] = { "P", "T", "C", "E", "AST", "VM" };
        static constexpr uint32_t COLUMNS[NUM_COLUMNS] = { 6, 12, 18, 24, 30, 35 };

        static constexpr uint32_t FIRST_ROW = 3;
        static constexpr uint32_t MESSAGE_ROW = 11;

        /** Memory that must stay free for the stack and temporary allocations. 
         */
        static constexpr uint32_t RESERVE = 24 * 1024;

        /** Displays the value (us or bytes) of the current program converted to larger unit (ms or kB), with one decimal digit if it is smaller than 100. 
         */
        void drawValue(uint32_t column, uint32_t value, uint32_t unit) {
            Writer w = tg_->text(COLUMNS[column], FIRST_ROW + program_);
            uint32_t tenths = (value * 10ull + unit / 2) / unit;
            if (tenths < 1000)
                w << (tenths / 10) << '.' << (tenths % 10);
            else
                w << ((tenths + 5) / 10);
        }

        void restart() {
            ast_ = nullptr;
            code_ = nullptr;
            program_ = 0;
            phase_ = 0;
            lastMemory_ = 0;
            for (uint32_t p = 0; p < NUM_PROGRAMS; ++p)
                tg_->text(COLUMNS[0], FIRST_ROW + p) << "                                  ";
            clearRows(MESSAGE_ROW, MESSAGE_ROW + 2);
        }

        /** Returns the number of bytes the heap can still grow. 
         
            On the device the heap grows towards the stack, in which case only the memory below the current stack frame is available. 
         */
        static uint32_t freeMemory() {
            uint8_t stackMarker;
            uintptr_t start = reinterpret_cast<uintptr_t>(hal::memory::heapStart());
            uintptr_t end = reinterpret_cast<uintptr_t>(hal::memory::heapEnd());
            uintptr_t stack = reinterpret_cast<uintptr_t>(& stackMarker);
            if (stack > start && stack < end)
                end = stack;
            return static_cast<uint32_t>(end - start) - Heap::reservedBytes();
        }

        /** Returns true if there is enough memory for the next program, displays an error and returns false otherwise.
         */
        bool checkMemory() {
            if (program_ == 0)
                return true;
            uint32_t needed = lastMemory_ / PROGRAM_UNITS[program_ - 1] * PROGRAM_UNITS[program_];
            uint32_t available = freeMemory();
            lastMemory_ = 0;
            if (needed + RESERVE <= available)
                return true;
            for (uint32_t p = program_; p < NUM_PROGRAMS; ++p)
                for (uint32_t i = 0; i < NUM_COLUMNS; ++i)
                    tg_->text(COLUMNS[i], FIRST_ROW + p) << "-";
            tg_->text(0, MESSAGE_ROW) << "No memory: needs ~" << (needed / 1024) << "kB, free " << (available / 1024) << "kB";
            return false;
        }

        /** Reports the error in the current program and stops the benchmark. 
         
            Displays the phase, the error itself and the offending source line, all of which are also logged.
         */
        void reportError() {
            dolang::ast::Location loc = ast_->errorLocation();
            String msg = STR(PHASE_NAMES[phase_] << " error, " << (PROGRAM_UNITS[program_] * DoLangBenchmarkSource::UNIT_LINES) << " lines " << loc << ": " << ast_->errorMessage());
            // the source is not kept in memory, so generate it again to get to the line
            DoLangBenchmarkSource source{PROGRAM_UNITS[program_], TYPE_NAME};
            String line;
            for (int32_t i = 0; i < static_cast<int32_t>(loc.line) && ! source.eof(); ++i)
                line = source.readString('\n');
            LOG(LL_ERROR, msg);
            LOG(LL_ERROR, "source: " << line);
            // the message can take two rows
            clearRows(MESSAGE_ROW, MESSAGE_ROW + 2);
            tg_->text(0, MESSAGE_ROW) << msg.substr(0, 80);
            tg_->text(0, MESSAGE_ROW + 2) << line.substr(0, 40);
            ast_ = nullptr;
            program_ = NUM_PROGRAMS;
        }

        void clearRows(uint32_t from, uint32_t to) {
            for (uint32_t i = from; i <= to; ++i)
                tg_->text(0, i) << "                                        ";
        }

        void runPhase() {
            uint32_t numUnits = PROGRAM_UNITS[program_];
            uint64_t start = time::uptimeUs();
            uint64_t end = 0;
            switch (phase_) {
                case 0: {
                    baseMemory_ = Heap::usedBytes();
                    start = time::uptimeUs();
                    DoLangBenchmarkSource source{numUnits, TYPE_NAME};
                    ast_ = std::make_unique<dolang::ast::Program>(dolang::ast::Parser::parse(source));
                    end = time::uptimeUs();
                    if (ast_->hasError())
                        return reportError();
                    break;
                }
                case 1:
                    dolang::ast::Typechecker::typecheck(*ast_);
                    end = time::uptimeUs();
                    if (ast_->hasError())
                        return reportError();
                    drawValue(COLUMN_AST, Heap::usedBytes() - baseMemory_, 1024);
                    break;
                case 2:
                    code_ = dolang::Compiler::compile(*ast_);
                    end = time::uptimeUs();
                    // both programs exist now, which is when the most memory is needed
                    lastMemory_ = Heap::usedBytes() - baseMemory_;
                    ast_ = nullptr;
                    drawValue(COLUMN_VM, Heap::usedBytes() - baseMemory_, 1024);
                    break;
                case 3: {
                    {
                        dolang::vm::VM vm{*code_};
                        vm.runStaticInitializer();
                        for (uint32_t i = 1; i <= numUnits; ++i)
                            sink_ = vm.run<T>(i * DoLangBenchmarkSource::UNIT_FUNCTIONS - 1);
                        end = time::uptimeUs();
                    }
                    code_ = nullptr;
                    break;
                }
                default:
                    UNREACHABLE;
            }
            drawValue(phase_, static_cast<uint32_t>(end - start), 1000);
        }

        ui::TileGrid * text_;
        TileGrid * tg_;

        // currently executed program and its phase
        uint32_t program_ = 0;
        uint32_t phase_ = 0;
        // heap bytes used before the current program was parsed
        uint32_t baseMemory_ = 0;
        // heap bytes used by both the AST and the compiled program of the last program
        uint32_t lastMemory_ = 0;

        unique_ptr<dolang::ast::Program> ast_;
        unique_ptr<dolang::vm::Program> code_;

        // makes sure the results are used
        volatile T sink_ = 0;

    }; // kiddo::DoLangBenchmark

} // namespace kiddo
