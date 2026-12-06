#ifndef INPUT_SCALING_HPP
#define INPUT_SCALING_HPP

// Multiplies an input by its input_mapping `scaling_factor:`, one element at a time, so a
// publisher can keep its own units. Any number type except bool can be scaled, and
// so can vectors, matrices, and rot_vecs of numbers. An integer is rounded to the
// nearest whole number and held at its type's limits.

#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>

#include "../../math/math.hpp"

template<typename T>
struct InputScaling {
    static constexpr bool supported = std::is_arithmetic_v<T> == true && std::is_same_v<T, bool> == false;

    static void apply(const T& from, T& to, double scaling_factor) {
        if constexpr (std::is_floating_point_v<T> == true) {
            to = static_cast<T>(from * scaling_factor);
        } else {
            double scaled  = std::round(static_cast<double>(from) * scaling_factor);
            double lowest  = static_cast<double>(std::numeric_limits<T>::lowest());
            double highest = static_cast<double>(std::numeric_limits<T>::max());

            if (scaled <= lowest) {
                to = std::numeric_limits<T>::lowest();
            } else if (scaled >= highest) {
                to = std::numeric_limits<T>::max();
            } else {
                to = static_cast<T>(scaled);
            }
        }
    }
};

template<typename E, std::size_t R, std::size_t C>
struct InputScaling<matrix<E, R, C>> {
    static constexpr bool supported = InputScaling<E>::supported;

    static void apply(const matrix<E, R, C>& from, matrix<E, R, C>& to, double scaling_factor) {
        for (std::size_t row = 0; row < R; row++) {
            for (std::size_t column = 0; column < C; column++) {
                InputScaling<E>::apply(from(row, column), to(row, column), scaling_factor);
            }
        }
    }
};

// Vectors and rotation vectors are one-column matrices
template<typename E, std::size_t N>
struct InputScaling<vector<E, N>> : InputScaling<matrix<E, N, 1>> {};

template<typename E>
struct InputScaling<rot_vec<E>> : InputScaling<matrix<E, 3, 1>> {};

#endif
