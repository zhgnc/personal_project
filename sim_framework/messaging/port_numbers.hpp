#ifndef PORT_NUMBERS_HPP
#define PORT_NUMBERS_HPP

// Reads a port one number at a time, for a Lua script, which cannot know the port's C++ type.
// IoRegistry stores PortNumbersOf<T>::describe() on every port while its type is still known.

#include <cstddef>
#include <type_traits>

#include "port_data.hpp"
#include "../../math/math.hpp"

// A number or a bool
template<typename T>
struct PortNumbersOf {
    static_assert(std::is_arithmetic_v<T> == true, "Scripts cannot read this port type. Add a PortNumbersOf for it");

    static PortNumbers describe() { return {PortShape::SingleValue, 1, 1, std::is_same_v<T, bool>, read}; }

    static double read(const void* port_data, std::size_t, std::size_t) {
        return static_cast<double>(*static_cast<const T*>(port_data));
    }
};

template<typename E, std::size_t R, std::size_t C>
struct PortNumbersOf<matrix<E, R, C>> {
    static PortNumbers describe() { return {PortShape::Rows, R, C, std::is_same_v<E, bool>, read}; }

    static double read(const void* port_data, std::size_t row, std::size_t column) {
        return static_cast<double>((*static_cast<const matrix<E, R, C>*>(port_data))(row, column));
    }
};

template<typename T, typename E, std::size_t N>
struct ListPortNumbers {
    static PortNumbers describe() { return {PortShape::List, N, 1, std::is_same_v<E, bool>, read}; }

    static double read(const void* port_data, std::size_t row, std::size_t) {
        return static_cast<double>((*static_cast<const T*>(port_data))(row));
    }
};

template<typename E, std::size_t N>
struct PortNumbersOf<vector<E, N>> : ListPortNumbers<vector<E, N>, E, N> {};

template<typename E>
struct PortNumbersOf<quat<E>> : ListPortNumbers<quat<E>, E, 4> {};

template<typename E>
struct PortNumbersOf<rot_vec<E>> : ListPortNumbers<rot_vec<E>, E, 3> {};

#endif
