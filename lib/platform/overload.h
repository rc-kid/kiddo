#pragma once

/** Overload set built from lambdas, mainly for std::visit over a std::variant:

        std::variant<int, char const *> v = ...;
        std::visit(overload{
            [](int i) { ... },
            [](char const * s) { ... },
        }, v);

    overload inherits from all the lambdas it is given and brings their call operators into one overload set, so the visitor picks the lambda matching the type held by the variant. The deduction guide lets overload{...} be written without template arguments.

    Needs C++17 (pack expansion in using declarations and class template argument deduction). The platform headers are also compiled as C++11 by some users (e.g. the mk3 drivers), where overload is simply not available.
 */
#if (__cplusplus >= 201703L)

template<class... Ts> struct overload : Ts... { using Ts::operator()...; };
template<class... Ts> overload(Ts...) -> overload<Ts...>;

#endif
