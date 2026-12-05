#ifndef APP_CONFIG_READER_TPP
#define APP_CONFIG_READER_TPP

#include "app_config_reader.hpp"

template<std::size_t N>
void AppConfigReader::read(const std::string& key, vector<double, N>& value) {
    record_read_key(key);

    std::array<double, N> numbers;

    bool valid_list = yaml_utilities.extract_double_list(app_config, line_of_key(key), key.c_str(), numbers);

    if (valid_list == false) {
        return;
    }

    for (std::size_t i = 0; i < N; i++) {
        value(i) = numbers[i];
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
