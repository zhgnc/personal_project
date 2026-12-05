#ifndef APP_CONFIG_READER_TPP
#define APP_CONFIG_READER_TPP

#include "app_config_reader.hpp"

template<typename T, std::size_t N>
void AppConfigReader::read(const std::string& key, vector<T, N>& value) {
    static_assert(std::is_same_v<T, double> || std::is_same_v<T, int>, "Config vectors hold double or int");
    static_assert(N <= SimConfig::max_config_value_elements, "Increase SimConfig::max_config_value_elements");

    ValueShape shape;
    shape.rows             = N;
    shape.columns          = 1;
    shape.integer_elements = std::is_same_v<T, int>;
    shape.type_name        = PortTypeName<vector<T, N>>::get();

    ElementValues numbers;

    bool valid_value = read_numbers(key, shape, numbers);

    if (valid_value == false) {
        return;
    }

    for (std::size_t i = 0; i < N; i++) {
        value(i) = static_cast<T>(numbers[i]);
    }
}

template<typename T, std::size_t R, std::size_t C>
void AppConfigReader::read(const std::string& key, matrix<T, R, C>& value) {
    static_assert(std::is_same_v<T, double> || std::is_same_v<T, int>, "Config matrices hold double or int");
    static_assert(R * C <= SimConfig::max_config_value_elements, "Increase SimConfig::max_config_value_elements");

    ValueShape shape;
    shape.rows             = R;
    shape.columns          = C;
    shape.integer_elements = std::is_same_v<T, int>;
    shape.type_name        = PortTypeName<matrix<T, R, C>>::get();

    ElementValues numbers;

    bool valid_value = read_numbers(key, shape, numbers);

    if (valid_value == false) {
        return;
    }

    for (std::size_t row = 0; row < R; row++) {
        for (std::size_t column = 0; column < C; column++) {
            value(row, column) = static_cast<T>(numbers[row * C + column]);
        }
    }
}

template<typename T>
void AppConfigReader::read_optional(const std::string& key, T& value, const std::type_identity_t<T>& default_value) {
    bool key_is_in_file = app_config[key].IsDefined() == true;

    if (key_is_in_file == true) {
        read(key, value);
        return;
    }

    record_read_key(key);
    value = default_value;
}

#endif
