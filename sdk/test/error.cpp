#include <platform/tests.h>
#include <kiddo/error.h>

using namespace kiddo;

/** Tests for the sticky error state and the TRY / TRY_ORELSE macros.

    All errors raised here are static strings, so that setError() does not try to free them. Every test must leave the error state cleared, otherwise the TRY macros in subsequent tests would assert.
 */
namespace {

    constexpr char const * ERR_A = "ERR_A";
    constexpr char const * ERR_B = "ERR_B";

    /** Returns 2 * x, or raises ERR_A and returns 0 for negative x. */
    int parse(int x) {
        if (x < 0) {
            setError(ERR_A);
            return 0;
        }
        return x * 2;
    }

    /** Raises ERR_A for negative x, counts successful calls. */
    int calls = 0;
    void doit(int x) {
        if (x < 0)
            setError(ERR_A);
        else
            ++calls;
    }

    /** Move-only type to check that TRY_ORELSE does not require copies. */
    struct MoveOnly {
        int value;
        explicit MoveOnly(int v): value{v} {}
        MoveOnly(MoveOnly const &) = delete;
        MoveOnly(MoveOnly &&) = default;
        MoveOnly & operator = (MoveOnly const &) = delete;
        MoveOnly & operator = (MoveOnly &&) = default;
    };

    MoveOnly makeMoveOnly(int x) {
        if (x < 0)
            setError(ERR_A);
        return MoveOnly{x};
    }

    int add(int a, int b) { return a + b; }

    // propagation helpers

    bool parseOrReturn(int x, int & out) {
        out = TRY_ORELSE(parse(x), return false);
        return true;
    }

    int parseTwoLevels(int x) {
        // propagates the error raised in parse() through parseOrReturn() to our caller
        int v = 0;
        TRY(parseOrReturn(x, v), return -1);
        return v;
    }

    bool doitOrReturn(int x) {
        TRY(doit(x), return false);
        return true;
    }

} // anonymous namespace

TEST(error, setAndClear) {
    EXPECT(getError() == nullptr);
    setError(ERR_A);
    EXPECT(getError() == ERR_A);
    clearError();
    EXPECT(getError() == nullptr);
}

// TRY_ORELSE

TEST(error, tryOrElseNoError) {
    int fallbacks = 0;
    int x = TRY_ORELSE(parse(5), ++fallbacks; 42);
    EXPECT(x == 10);
    EXPECT(fallbacks == 0);
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseValueFallback) {
    int x = TRY_ORELSE(parse(-5), 42);
    EXPECT(x == 42);
    // value fallback handles the error
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseFallbackSeesError) {
    char const * seen = nullptr;
    int x = TRY_ORELSE(parse(-5), seen = getError(); 7);
    EXPECT(x == 7);
    EXPECT(seen == ERR_A);
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseFallbackWithCommas) {
    // the fallback is variadic so unparenthesized commas work
    int x = TRY_ORELSE(parse(-5), add(3, 4));
    EXPECT(x == 7);
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseFallbackConverts) {
    float f = TRY_ORELSE(static_cast<float>(parse(-5)), 3);
    EXPECT(f == 3.0f);
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseReturnPropagates) {
    int out = 0;
    EXPECT(parseOrReturn(3, out) == true);
    EXPECT(out == 6);
    EXPECT(getError() == nullptr);
    out = 123;
    EXPECT(parseOrReturn(-3, out) == false);
    // the assignment never happened
    EXPECT(out == 123);
    // return keeps the error set for the caller
    EXPECT(getError() == ERR_A);
    clearError();
}

TEST(error, tryOrElseMoveOnly) {
    MoveOnly a = TRY_ORELSE(makeMoveOnly(5), MoveOnly{0});
    EXPECT(a.value == 5);
    MoveOnly b = TRY_ORELSE(makeMoveOnly(-5), MoveOnly{42});
    EXPECT(b.value == 42);
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseNested) {
    // inner TRY_ORELSE handles its error before the outer one checks
    int x = TRY_ORELSE(parse(TRY_ORELSE(parse(-1), 3)), 99);
    EXPECT(x == 6);
    EXPECT(getError() == nullptr);
    // inner succeeds, outer fails
    int y = TRY_ORELSE(parse(TRY_ORELSE(parse(1), 3) - 10), 99);
    EXPECT(y == 99);
    EXPECT(getError() == nullptr);
}

TEST(error, tryOrElseInLoop) {
    int sum = 0;
    for (int i : {1, -1, 2, -2, 3}) {
        int v = TRY_ORELSE(parse(i), clearError(); continue);
        sum += v;
    }
    EXPECT(sum == 12);
    EXPECT(getError() == nullptr);
    sum = 0;
    for (int i : {1, 2, -1, 3}) {
        int v = TRY_ORELSE(parse(i), clearError(); break);
        sum += v;
    }
    EXPECT(sum == 6);
    EXPECT(getError() == nullptr);
}

// TRY

TEST(error, tryNoError) {
    calls = 0;
    int fallbacks = 0;
    TRY(doit(1), ++fallbacks);
    EXPECT(calls == 1);
    EXPECT(fallbacks == 0);
    EXPECT(getError() == nullptr);
}

TEST(error, tryFallbackHandles) {
    char const * seen = nullptr;
    TRY(doit(-1), seen = getError());
    EXPECT(seen == ERR_A);
    // falling through the fallback handles the error
    EXPECT(getError() == nullptr);
}

TEST(error, tryReturnPropagates) {
    EXPECT(doitOrReturn(1) == true);
    EXPECT(getError() == nullptr);
    EXPECT(doitOrReturn(-1) == false);
    EXPECT(getError() == ERR_A);
    clearError();
}

TEST(error, tryNonVoidExpression) {
    // the result is discarded
    TRY(parse(-1), (void)0);
    EXPECT(getError() == nullptr);
}

TEST(error, tryFallbackCanReraise) {
    // fallback can replace the error, but falling through still clears it
    TRY(doit(-1), setError(ERR_B));
    EXPECT(getError() == nullptr);
}

TEST(error, tryInLoop) {
    calls = 0;
    int handled = 0;
    for (int i : {1, -1, 2, -2, 3}) {
        TRY(doit(i), ++handled; clearError(); continue);
    }
    EXPECT(calls == 3);
    EXPECT(handled == 2);
    EXPECT(getError() == nullptr);
    calls = 0;
    for (int i : {1, 2, -1, 3}) {
        TRY(doit(i), clearError(); break);
    }
    EXPECT(calls == 2);
    EXPECT(getError() == nullptr);
}

TEST(error, tryAsIfBranch) {
    // must behave as a single statement for if / else
    calls = 0;
    bool elseTaken = false;
    if (true)
        TRY(doit(1), return);
    else
        elseTaken = true;
    EXPECT(calls == 1);
    EXPECT(!elseTaken);
}

// propagation through multiple levels

TEST(error, propagationTwoLevels) {
    EXPECT(parseTwoLevels(4) == 8);
    EXPECT(getError() == nullptr);
    EXPECT(parseTwoLevels(-4) == -1);
    // the original error survives both levels
    EXPECT(getError() == ERR_A);
    clearError();
}

TEST(error, propagationHandledByCaller) {
    int v = 0;
    int x = TRY_ORELSE(parseOrReturn(-1, v) ? v : 0, -1);
    EXPECT(x == -1);
    EXPECT(getError() == nullptr);
}
