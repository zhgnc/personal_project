#ifndef APP_CONFIG_READER_HPP
#define APP_CONFIG_READER_HPP

// Reads one app's `app_config:` section into the members its configure_model()
// names. Runs once on each app's prototype before any thread starts, and every
// problem in the section is reported at once: a missing key, the wrong type,
// a list of the wrong length, or a key in the file that the app never reads.

#include <array>
#include <cstddef>
#include <string>
#include <type_traits>

#include <yaml-cpp/yaml.h>

#include "../utilities/yaml_parsing/yaml_parser_utilities.hpp"
#include "../../math/math.hpp"
#include "../sim_config.hpp"

class AppConfigReader {
public:
    AppConfigReader(const std::string& app_name, const std::string& path_to_config);

    void read(const std::string& key, bool& value);
    void read(const std::string& key, int& value);
    void read(const std::string& key, double& value);
    void read(const std::string& key, std::string& value);
    void read(const std::string& key, quat<double>& value);

    template<std::size_t N>
    void read(const std::string& key, vector<double, N>& value);

    // Reads the value when the file has the key, otherwise uses `default_value`
    template<typename T>
    void read_optional(const std::string& key, T& value, const std::type_identity_t<T>& default_value);

    // Records an error for every key in `app_config:` that no read() asked for
    void check_unread_keys();
    void throw_if_errors() const;

private:
    void record_read_key(const std::string& key);
    std::size_t line_of_key(const std::string& key) const;
    std::string list_read_keys() const;

    YamlParserUtilities yaml_utilities;
    YAML::Node app_config;

    std::array<std::string, SimConfig::max_app_config_key_number> read_keys;
    std::size_t read_key_count = 0;
};

#include "app_config_reader.tpp"

#endif
