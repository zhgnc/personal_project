#ifndef FIXED_TEXT_HPP
#define FIXED_TEXT_HPP

// Text for datasets. HDF5 writes a buffer of these as one block, while it stores
// every std::string separately, which is slow enough to notice in the step loop.

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

template<std::size_t length>
struct FixedText {
    std::array<char, length + 1> characters{}; // Plus 1 for the '\0' that ends the text

    // Text past `length` characters is cut off, so callers check the length first
    void set(const std::string& text) {
        std::size_t copied_length = std::min(text.size(), length);

        characters.fill('\0');
        std::copy_n(text.begin(), copied_length, characters.begin());
    }

    std::string str() const { return std::string(characters.data()); }
};

#endif
