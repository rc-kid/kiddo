#include "../tests.h"
#include "../writer.h"

namespace {

    /** Writes the float into a static buffer and returns it (only valid until the next call).
     */
    char const * str(float x) {
        static char buffer[64];
        uint32_t n = 0;
        Writer w{[&](char c) { if (n < sizeof(buffer) - 1) buffer[n++] = c; }};
        w << x;
        buffer[n] = 0;
        return buffer;
    }

    bool writes(float x, char const * expected) {
        return std::strcmp(str(x), expected) == 0;
    }

    /** Parses the decimal number (no exponent) the same way the writer verifies it reads back. 
     */
    float parse(char const * c) {
        bool negative = (*c == '-');
        if (negative)
            ++c;
        uint64_t mantissa = 0;
        int32_t exp10 = 0;
        bool fraction = false;
        for (; *c != 0; ++c) {
            if (*c == '.') {
                fraction = true;
                continue;
            }
            // only keep 18 digits, the integer ones beyond count to the exponent
            if (mantissa >= 100000000000000000ull) {
                if (! fraction)
                    ++exp10;
                continue;
            }
            mantissa = mantissa * 10 + static_cast<uint64_t>(*c - '0');
            if (fraction)
                --exp10;
        }
        float result = Writer::floatFromDecimal(mantissa, exp10);
        return negative ? -result : result;
    }

}

TEST(platform, writer_floatFromDecimal) {
    EXPECT(Writer::floatFromDecimal(0, 0) == 0.0f);
    EXPECT(Writer::floatFromDecimal(0, -5) == 0.0f);
    EXPECT(Writer::floatFromDecimal(7, 0) == 7.0f);
    EXPECT(Writer::floatFromDecimal(15, -1) == 1.5f);
    EXPECT(Writer::floatFromDecimal(1, -3) == 0.001f);
    EXPECT(Writer::floatFromDecimal(1567, -3) == 1.567f);
    EXPECT(Writer::floatFromDecimal(1, 6) == 1000000.0f);
    // trailing zeros do not change the value
    EXPECT(Writer::floatFromDecimal(1000, -3) == 1.0f);
    EXPECT(Writer::floatFromDecimal(15000, -4) == 1.5f);
    // out of float range
    EXPECT(std::isinf(Writer::floatFromDecimal(1, 39)));
    EXPECT(Writer::floatFromDecimal(1, -60) == 0.0f);
    EXPECT(std::isinf(Writer::floatFromDecimal(1, 100000)));
    EXPECT(Writer::floatFromDecimal(1, -100000) == 0.0f);
}

TEST(platform, writer_floatWhole) {
    EXPECT(writes(0.0f, "0"));
    EXPECT(writes(-0.0f, "0"));
    EXPECT(writes(1.0f, "1"));
    EXPECT(writes(7.0f, "7"));
    EXPECT(writes(-7.0f, "-7"));
    EXPECT(writes(10.0f, "10"));
    EXPECT(writes(123.0f, "123"));
    EXPECT(writes(16777216.0f, "16777216"));
    EXPECT(writes(1e10f, "10000000000"));
    EXPECT(writes(3.4028235e38f, "340282350000000000000000000000000000000"));
}

TEST(platform, writer_floatFraction) {
    EXPECT(writes(1.5f, "1.5"));
    EXPECT(writes(-1.5f, "-1.5"));
    EXPECT(writes(0.1f, "0.1"));
    EXPECT(writes(0.25f, "0.25"));
    EXPECT(writes(0.001f, "0.001"));
    EXPECT(writes(1.567f, "1.567"));
    EXPECT(writes(1.05f, "1.05"));
    EXPECT(writes(1000.0001f, "1000.0001"));
    EXPECT(writes(1.0f / 3.0f, "0.33333334"));
    EXPECT(writes(2.0f / 3.0f, "0.6666667"));
    EXPECT(writes(3.14159265f, "3.1415927"));
    EXPECT(writes(1e-10f, "0.0000000001"));
}

TEST(platform, writer_floatSpecial) {
    EXPECT(writes(INFINITY, "inf"));
    EXPECT(writes(-INFINITY, "-inf"));
    EXPECT(writes(NAN, "nan"));
}

TEST(platform, writer_floatReadsBack) {
    for (int32_t i = -1000; i <= 1000; ++i) {
        for (float x : { static_cast<float>(i) / 7.0f, static_cast<float>(i) * 0.37f, static_cast<float>(i) * 12345.678f, static_cast<float>(i) / 98765.43f })
            EXPECT(parse(str(x)) == x);
    }
    // smallest normal and largest float
    EXPECT(parse(str(1.17549435e-38f)) == 1.17549435e-38f);
    EXPECT(parse(str(3.4028235e38f)) == 3.4028235e38f);
}
