#pragma once

#include <utility>

#include <platform.h>

/** \name Error Handling
 
    
 */

#define UNIMPLEMENTED do { kiddo::hal::device::fatalError(__FILE__, __LINE__, "UNIMPLEMENTED"); } while (false)
#define UNREACHABLE do { kiddo::hal::device::fatalError(__FILE__, __LINE__,  "UNREACHABLE"); } while (false)

#define ASSERT(...) do { if (!(__VA_ARGS__)) kiddo::hal::device::fatalError(__FILE__, __LINE__, "ASSERT"); } while (false)

#define FATAL_ERROR(...) do {kiddo::hal::device::fatalError(__FILE__, __LINE__, __VA_ARGS__ ); } while (false)

/** Evaluates EXPR and, if it raised an error, evaluates the fallback instead.

    The fallback (the variadic part, so that it may contain unparenthesized commas) is a sequence of statements that ends either with a value, which then becomes the result of the whole macro, or with a jump. The error is still set while the fallback runs, so it can be inspected via getError().

    Returning from the enclosing function is the *only* fallback action that keeps the error set: the error then propagates to the caller. Every other outcome means the error has been handled: it is cleared and normal execution resumes. When the fallback ends with a value, the macro clears the error itself. When it leaves via break or continue, the macro cannot tell this apart from return, so the fallback must call clearError() before the jump (otherwise the next TRY / TRY_ORELSE asserts):

        int x = TRY_ORELSE(parse(s), 42);
        int y = TRY_ORELSE(parse(s), return false);
        int z = TRY_ORELSE(parse(s), log(getError()); 0);
        for (...) { int v = TRY_ORELSE(parse(s), clearError(); continue); ... }

    TRY_ORELSE must not be used while an error is already set (asserted), so that any error observed after EXPR is known to come from EXPR.

    How it works:

    - The whole macro is a GCC/clang statement expression `({ ... })`: a block that can be used as an expression, whose value is the value of its last statement. This is what allows declaring a temporary and using `if` inside an expression.
    - The fallback is wrapped in another statement expression. If its last statement is an expression (`42`), the statement expression has that value. If its last statement is `return ...`, the statement expression has type void (and control never gets past it anyway).
    - To handle both cases without the caller telling us which one it is, the fallback is the right operand of a comma whose left operand is an OrElseSink. For a non-void fallback, overload resolution picks kiddo::error::operator, (found via ADL as OrElseSink lives in kiddo::error), which assigns the fallback value to the result variable. For a void fallback no user-defined operator can be called (void cannot be a function argument), so the built-in comma is used, which accepts void operands and does nothing.
    - The clearError() after the comma is only reached when the fallback did not jump anywhere, i.e. when it handled the error by providing a value.
    - The result is std::move'd because the value of a statement expression is copy-initialized from its last expression, so a plain variable name would not compile for move-only types.

    EXPR must not be void, as its value is stored in a variable.
 */
#define TRY_ORELSE(EXPR, ...) ({ \
    ASSERT(!::kiddo::getError()); \
    auto kiddo_orelse_v_ = (EXPR); \
    if (::kiddo::getError()) { \
        (::kiddo::error::OrElseSink<decltype(kiddo_orelse_v_)>{kiddo_orelse_v_}, ({ __VA_ARGS__; })); \
        ::kiddo::clearError(); \
    } \
    std::move(kiddo_orelse_v_); })

/** Variant of TRY_ORELSE for void expressions (or when the result is not needed).

    Evaluates EXPR and if it raised an error, executes the fallback statements. The same rules as for TRY_ORELSE apply: returning from the enclosing function is the only action that keeps the error set (propagating it to the caller), everything else handles the error, clears it and resumes normal execution. Falling through the end of the fallback clears the error automatically, break and continue must be preceded by an explicit clearError():

        TRY(file.write(data), return false);
        TRY(wifi.connect(), log(getError()));
        for (...) { TRY(process(item), clearError(); continue); }

    Like TRY_ORELSE, must not be used while an error is already set. The macro is a statement expression rather than the usual do { } while (false) so that break and continue in the fallback apply to the enclosing loop.
 */
#define TRY(EXPR, ...) ({ \
    ASSERT(!::kiddo::getError()); \
    (EXPR); \
    if (::kiddo::getError()) { \
        __VA_ARGS__; \
        ::kiddo::clearError(); \
    } \
    })

extern "C" {
    /** printf-like wrapper around the debugWrite() kiddo function so that third party libraries can be used seamlessly.
     */
    void debug_printf(char const * fmt, ...);
}

namespace kiddo {
    namespace hal {
        namespace device {
            [[noreturn]] void fatalError(char const * file, uint32_t line, char const * msg_);
            [[noreturn]] void fatalError(char const * file, uint32_t line, char const * msg_, uint32_t payload);
        } // namespace kiddo::hal::device
    } // namespace kiddo::hal

    namespace error {
        constexpr char const * HW_FAIL = "HW_FAIL";

        /** Helper for TRY_ORELSE, holds reference to the variable the fallback value should be assigned to. Not to be used directly.
         */
        template<typename T> struct OrElseSink { T & v; };

        /** Assigns the fallback value to the TRY_ORELSE result. Only selected when the fallback has a value, for void fallbacks (ending with return) the built-in comma operator is used instead. See TRY_ORELSE for details.
         */
        template<typename T, typename U>
        T & operator , (OrElseSink<T> s, U && u) { return s.v = std::forward<U>(u); }
    } // namespace kiddo::error

    /** Returns current error message, or nullptr of there is no error.
     */
    char const * getError();

    /** Sets the error state and error message.
     
        The error message must either be nullptr, which clears the error, or a string that is either a static or heap allocated. If heap allocated, ownership is transferred to the error system and can only be freed by clearing the error. 
     */
    void setError(char const * msg);

    class String;

    /** Sets the error state, taking ownership of the message string.

        The string's buffer is released to the error system, i.e. a heap allocated message is freed when the error is cleared (or replaced), while a literal is never freed. This is the preferred way to raise errors with messages created at runtime (such as via STR()).
     */
    void setError(String msg);

    /** Clears the error state (sets nullptr error message).
     */
    inline void clearError() { setError(nullptr); }

} // namespace kiddo
