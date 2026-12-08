#pragma once

#include <cmath>
#include <cstring>
#include <cstdint>
#include <string>
#include <type_traits>
#include <functional>

/** Abysmally simple and extensible formatter. 
 
    The writer is created with a closure that knows how to write a single character at a time, the task of the writer is then to break down various data types into series of characters. 
 */
class Writer {
public:
    using PutCharCallback = std::function<void(char)>;

    class Converter{};

    explicit Writer(PutCharCallback putChar): putChar_{putChar} {}

    /** Raw bits of a value for the hex and bin converters: pointers as addresses, integers sign extended, anything else (enums, small structs) as its bytes in memory.
     */
    template<typename T>
    static typename std::enable_if<std::is_pointer<T>::value, uint64_t>::type rawBits(T what) {
        return static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(what));
    }

    template<typename T>
    static typename std::enable_if<std::is_integral<T>::value, uint64_t>::type rawBits(T what) {
        return static_cast<uint64_t>(static_cast<int64_t>(what));
    }

    template<typename T>
    static typename std::enable_if<!std::is_pointer<T>::value && !std::is_integral<T>::value, uint64_t>::type rawBits(T const & what) {
        static_assert(sizeof(T) <= sizeof(uint64_t), "value too large for hex or bin");
        uint64_t result = 0;
        memcpy(& result, & what, sizeof(T));
        return result;
    }

    /** Returns 10^e for e >= 0. Exact for e <= 22, as all the intermediate values are exact in double.
     */
    static double pow10(int32_t e) {
        double result = 1;
        while (e-- > 0)
            result *= 10;
        return result;
    }

    /** Returns the float closest to mantissa * 10^exp10, or infinity if the value is too large for a float.

        This is the conversion of decimal numbers (without exponent) to floats that the float writer uses to check that the written text reads back as the same float, so anyone reading floats written by the writer (such as the doLang lexer) should use it as well. The value is computed in double and then rounded to float, which is correctly rounded whenever the mantissa fits in 53 bits and |exp10| <= 22, i.e. for all reasonable numbers.
     */
    static float floatFromDecimal(uint64_t mantissa, int32_t exp10) {
        // exponents beyond this are outside of float range for any 64bit mantissa, so we do not loop for ages for silly inputs
        constexpr int32_t MAX_EXP10 = 400;
        if (mantissa == 0)
            return 0;
        // normalize so that the same value is always computed the same way regardless of trailing zeros
        while (mantissa % 10 == 0) {
            mantissa /= 10;
            ++exp10;
        }
        if (exp10 > MAX_EXP10)
            return INFINITY;
        if (exp10 < -MAX_EXP10)
            return 0;
        double x = static_cast<double>(mantissa);
        if (exp10 >= 0)
            x *= pow10(exp10);
        else
            x /= pow10(-exp10);
        return static_cast<float>(x);
    }

    void putChar(char c) { putChar_(c); }

private:
    PutCharCallback putChar_;
}; 

/** Provides the << operator for all possible writers (&, &&). The operator simply translates to calling the write function, which data types that can write themselves must override.
 */
template<typename W, typename T>
typename std::enable_if<std::is_same<typename std::decay<W>::type, Writer>::value, W&&>::type
operator << (W&& w, T const & arg) {
    write(w, arg);
    return std::forward<W>(w);
}

inline void write(Writer & w, unsigned long long x) {
    uint64_t order = 1000000000000000000ull;
    while (x < order && order > 1)
        order = order / 10;
    while (order >= 10) {
        w.putChar(static_cast<char>((x / order)) + '0');
        x = x % order;
        order = order / 10;
    }
    w.putChar(static_cast<char>(x) + '0');
}

inline void write(Writer & w, unsigned x) {
    uint32_t order = 1000000000;
    while (x < order && order > 1)
        order = order / 10;
    while (order >= 10) {
        w.putChar(static_cast<char>((x / order)) + '0');
        x = x % order;
        order = order / 10;
    }
    w.putChar(static_cast<char>(x) + '0');
}

inline void write(Writer & w, unsigned long value) { 
    if (sizeof(unsigned long) == 4)
        w << static_cast<unsigned>(value);
    else 
        w << static_cast<unsigned long long>(value);
}

inline void write(Writer & w, unsigned short value) {
    w << static_cast<unsigned>(value);
}

inline void write(Writer & w, unsigned char value) {
    w << static_cast<unsigned>(value);
}

inline void write(Writer & w, long long value) { 
    if (value < 0) {
        w.putChar('-');
        value *= -1;
    }
    w << static_cast<unsigned long long>(value);
}   

inline void write(Writer & w, int value) { 
    if (value < 0) {
        w.putChar('-');
        value *= -1;
    }
    w << static_cast<unsigned>(value);
}

inline void write(Writer & w, long value) {
    if (sizeof(long) == 4)
        w << static_cast<int>(value);
    else
        w << static_cast<long long>(value);
}

inline void write(Writer & w, short value) {
    w << static_cast<int>(value);
}

inline void write(Writer & w, signed char value) {
    w << static_cast<int>(value);
}

inline void write(Writer & w, char c) {
    w.putChar(c);
}

inline void write(Writer & w, char const * str) {
    while (*str != 0)
        w.putChar( *(str++) );
}

inline void write(Writer & w, bool b) {
    w.putChar(b ? 'T' : 'F');
}

/** Writes a float as the shortest decimal number that reads back as the same float.

    No exponent is ever used, so very large and very small numbers are written with all their zeros (3.4e38 has 39 digits). Whole numbers are written without the decimal point (`3` and not `3.0`), negative zero is written as `0`, infinities as `inf` and `-inf` and NaN as `nan`. 

    The digits are found by trying 1 to 9 significant digits (9 is always enough for a float) until the decimal number converts back to the same float (see Writer::floatFromDecimal()). The computation is done in doubles.
 */
inline void write(Writer & w, float x) {
    if (std::isnan(x)) {
        w << "nan";
        return;
    }
    if (x == 0) {
        w.putChar('0');
        return;
    }
    if (x < 0) {
        w.putChar('-');
        x = -x;
    }
    if (std::isinf(x)) {
        w << "inf";
        return;
    }
    double a = x;
    // find e such that 10^e <= a < 10^(e+1), log10 may be off by one at the boundaries, so fix it
    auto power = [](int32_t e) { return e >= 0 ? Writer::pow10(e) : 1 / Writer::pow10(-e); };
    int32_t e = static_cast<int32_t>(std::floor(std::log10(a)));
    while (power(e) > a)
        --e;
    while (power(e + 1) <= a)
        ++e;
    uint64_t mantissa = 0;
    int32_t exp10 = 0;
    for (int32_t digits = 1; digits <= 9; ++digits) {
        exp10 = e - digits + 1;
        double scaled = exp10 >= 0 ? a / Writer::pow10(exp10) : a * Writer::pow10(-exp10);
        mantissa = static_cast<uint64_t>(std::llround(scaled));
        if (Writer::floatFromDecimal(mantissa, exp10) == x)
            break;
    }
    // remove trailing zeros, so that there are none in the fractional part (and whole numbers have no decimal point)
    while (mantissa % 10 == 0) {
        mantissa /= 10;
        ++exp10;
    }
    char digits[24];
    int32_t n = 0;
    while (mantissa != 0) {
        digits[n++] = static_cast<char>('0' + mantissa % 10);
        mantissa /= 10;
    }
    // digits are in reverse order now, i.e. digits[n - 1] is the most significant
    if (exp10 >= 0) {
        while (n > 0)
            w.putChar(digits[--n]);
        while (exp10-- > 0)
            w.putChar('0');
        return;
    }
    int32_t intDigits = n + exp10;
    if (intDigits <= 0) {
        w.putChar('0');
        w.putChar('.');
        while (intDigits++ < 0)
            w.putChar('0');
    } else {
        while (intDigits-- > 0)
            w.putChar(digits[--n]);
        w.putChar('.');
    }
    while (n > 0)
        w.putChar(digits[--n]);
}

template<typename T>
typename std::enable_if<std::is_base_of<Writer::Converter, T>::value, void>::type write(Writer & w, T && conv) {
    conv(w);
}

template<typename T>
typename std::enable_if<std::is_base_of<Writer::Converter, T>::value, void>::type write(Writer & w, T & conv) {
    conv(w);
}

/** Converter that displays numbers in hexadecimal. 
    
    The numbers are aligned based on their size and by default contain the `0x` prefix, which can be disabled for more compact output
 */
template<typename T>
class Hex : public Writer::Converter {
public:
    Hex(T what, bool header = true): what_{what}, header_{header} {}

    void operator () (Writer & writer) const {
        if (header_)
            writer << '0' << 'x';
        int bits = sizeof(T) * 8;
        uint64_t what = Writer::rawBits(what_);
        for (int shift = bits - 4; shift >= 0; shift -= 4)
            writer << "0123456789abcdef"[(what >> shift) & 0xf];
    }

private:
    T what_;
    bool header_;
}; // Hex

template<typename T>
Hex<T> hex(T what, bool header = true) { return Hex<T>{what, header}; }

/** Hex writer for a single byte that always uses 2 digits and emits no header. 
 */
class hex2 : public Writer::Converter {
public:
    hex2(uint8_t what): what_{what} {}

    void operator () (Writer & writer) const {
        writer << "0123456789abcdef"[(what_ >> 4) & 0xf];
        writer << "0123456789abcdef"[what_ & 0xf];
    }
private:
    uint8_t what_;
}; // hex2

/** Converter that displays numbers in binary. 
    
    The numbers are aligned based on their size and by default contain the `0b` prefix, which can be disabled for more compact output
 */
template<typename T>
class Bin : public Writer::Converter {
public:
    Bin(T what, bool header = true): what_{what}, header_{header} {}

    void operator () (Writer & writer) const {
        if (header_)
            writer << '0' << 'b';
        int bits = sizeof(T) * 8;
        uint64_t what = Writer::rawBits(what_);
        for (int shift = bits - 1; shift >= 0; shift -= 1)
            writer << "01"[(what >> shift) & 0x1];
    }

private:
    T what_;
    bool header_;
}; // Bin

template<typename T>
Bin<T> bin(T what, bool header = true) { return Bin<T>{what, header}; }

inline void write(Writer & w, void * ptr) {
    w << hex(ptr);
}
template<typename T>
class AlignRight : public Writer::Converter {
public:
    AlignRight(T value, size_t width, char pad = ' ') : value_{value}, width_{width}, pad_{pad} {}

    void operator () (Writer & writer) const {
        switch (width_) {
            default:
            // TODO more & signed
                // fall through
            case 5: 
                if (value_ < 10000)
                    writer << pad_;
                // fall through
            case 4: 
                if (value_ < 1000)
                    writer << pad_;
                // fall through
            case 3: 
                if (value_ < 100)
                    writer << pad_;
                // fall through
            case 2:
                if (value_ < 10)
                    writer << pad_;
                // fall through
            case 1:
                break;
        }
        writer << value_;
    }

private:
    T value_;
    size_t width_;
    char pad_;
}; // AlignRight

template<typename T>
AlignRight<T> alignRight(T value, size_t width, char pad = ' ') { return AlignRight<T>{value, width, pad}; }

template<typename T>
class NonZero : public Writer::Converter {
public:
    NonZero(T value, char const * separator = ""): value_{value}, separator_{separator} {}

    void operator () (Writer & writer) const {
        if (value_ != 0)
            writer << value_ << separator_;
    }

private:
    T value_;
    char const * separator_;
}; // NonZero

template<typename T>
NonZero<T> nonZero(T value, char const * separator = "") { return NonZero<T>{value, separator}; }
