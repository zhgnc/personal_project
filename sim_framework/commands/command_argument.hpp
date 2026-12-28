#ifndef COMMAND_ARGUMENT_HPP
#define COMMAND_ARGUMENT_HPP

// Converts a sent CommandValue to the C++ type a command's argument is written
// with, and describes that type so a value can be checked before it is converted.

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <type_traits>

#include "command_data.hpp"
#include "../messaging/port_type_name.hpp"
#include "../../math/math.hpp"

template<typename T>
struct CommandArgument {
    static_assert(std::is_arithmetic_v<T> == true, "Command arguments must be numbers, bools, or math types (vector, matrix, quat, rot_vec)");

    using Element = T;

    static constexpr std::size_t rows    = 1;
    static constexpr std::size_t columns = 1;

    static T build(const CommandValue& value) { return static_cast<T>(value.numbers[0]); }
};

template<typename E, std::size_t R, std::size_t C>
struct CommandArgument<matrix<E, R, C>> {
    using Element = E;

    static constexpr std::size_t rows    = R;
    static constexpr std::size_t columns = C;

    static matrix<E, R, C> build(const CommandValue& value) {
        matrix<E, R, C> argument;

        for (std::size_t row = 0; row < R; row++) {
            for (std::size_t column = 0; column < C; column++) {
                argument(row, column) = static_cast<E>(value.numbers[row * C + column]);
            }
        }

        return argument;
    }
};

template<typename T, typename E, std::size_t N>
struct ColumnArgument {
    using Element = E;

    static constexpr std::size_t rows    = N;
    static constexpr std::size_t columns = 1;

    static T build(const CommandValue& value) {
        T argument;

        for (std::size_t i = 0; i < N; i++) {
            argument(i) = static_cast<E>(value.numbers[i]);
        }

        return argument;
    }
};

template<typename E, std::size_t N>
struct CommandArgument<vector<E, N>> : ColumnArgument<vector<E, N>, E, N> {};

template<typename E>
struct CommandArgument<quat<E>> : ColumnArgument<quat<E>, E, 4> {};

template<typename E>
struct CommandArgument<rot_vec<E>> : ColumnArgument<rot_vec<E>, E, 3> {};

template<typename T>
CommandArgumentType describe_command_argument() {
    using Element = typename CommandArgument<T>::Element;

    CommandArgumentType type;

    type.type_name     = PortTypeName<T>::get();
    type.rows          = CommandArgument<T>::rows;
    type.columns       = CommandArgument<T>::columns;
    type.is_bool       = std::is_same_v<Element, bool>;
    type.whole_numbers = std::is_integral_v<Element>;

    if constexpr (std::is_integral_v<Element> == true) {
        constexpr double largest_whole_number = 9007199254740992.0; // Values are sent as doubles, which are exact up to 2^53

        type.lowest  = std::max(static_cast<double>(std::numeric_limits<Element>::lowest()), -largest_whole_number);
        type.highest = std::min(static_cast<double>(std::numeric_limits<Element>::max()), largest_whole_number);
    }

    return type;
}

// Made once for each list of argument types, then only read, so every run can share it
template<typename... Arguments>
std::span<const CommandArgumentType> describe_command_arguments() {
    static const std::array<CommandArgumentType, sizeof...(Arguments)> types = {describe_command_argument<Arguments>()...};

    return types;
}

#endif
