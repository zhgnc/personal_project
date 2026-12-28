#ifndef COMMAND_ARGUMENT_HPP
#define COMMAND_ARGUMENT_HPP

// Converts a sent CommandValue to the C++ type a command's argument is written
// with, and describes that type so a value can be checked before it is converted.

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <string>
#include <type_traits>

#include "command_data.hpp"
#include "../messaging/port_type_name.hpp"
#include "../../math/math.hpp"

// E is the type of one number in the argument
template<typename E>
CommandArgumentType describe_argument(const std::string& type_name, std::size_t rows, std::size_t columns) {
    CommandArgumentType type;

    type.type_name     = type_name;
    type.rows          = rows;
    type.columns       = columns;
    type.is_bool       = std::is_same_v<E, bool>;
    type.whole_numbers = std::is_integral_v<E>;

    // Values are sent as doubles, which hold every whole number up to 2^53
    long double largest_number = std::numeric_limits<double>::max();

    if constexpr (std::is_integral_v<E> == true) {
        largest_number = 9007199254740992.0L;
    }

    type.lowest  = static_cast<double>(std::max(static_cast<long double>(std::numeric_limits<E>::lowest()), -largest_number));
    type.highest = static_cast<double>(std::min(static_cast<long double>(std::numeric_limits<E>::max()), largest_number));

    return type;
}

template<typename T>
struct CommandArgument {
    static_assert(std::is_arithmetic_v<T> == true, "Command arguments must be numbers, bools, or math types (vector, matrix, quat, rot_vec)");

    static CommandArgumentType describe() { return describe_argument<T>(PortTypeName<T>::get(), 1, 1); }

    static T build(const CommandValue& value) { return static_cast<T>(value.numbers[0]); }
};

template<typename E, std::size_t R, std::size_t C>
struct CommandArgument<matrix<E, R, C>> {
    static CommandArgumentType describe() { return describe_argument<E>(PortTypeName<matrix<E, R, C>>::get(), R, C); }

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
    static CommandArgumentType describe() { return describe_argument<E>(PortTypeName<T>::get(), N, 1); }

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

// Made once for each list of argument types, then only read, so every run can share it
template<typename... Arguments>
std::span<const CommandArgumentType> describe_command_arguments() {
    static const std::array<CommandArgumentType, sizeof...(Arguments)> types = {CommandArgument<Arguments>::describe()...};

    return types;
}

#endif
