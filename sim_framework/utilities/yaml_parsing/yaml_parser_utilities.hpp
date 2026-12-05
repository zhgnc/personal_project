#ifndef YAML_PARSER_UTILITIES_HPP
#define YAML_PARSER_UTILITIES_HPP

// Tools the framework's config file parsers are built from: line-numbered
// errors collected into one report, and field extraction that names exactly
// what is wrong with a field.

#include <array>
#include <cstddef>
#include <string>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

#include "../../messaging/error_report.hpp"
#include "../name_rules.hpp"
#include "yaml_utilities.hpp"

class YamlParserUtilities {
public:
    YamlParserUtilities() = default;

    // `config_step` opens the thrown report (e.g. "[IO CONFIG]") and
    // `file_owner` says whose file this is
    YamlParserUtilities(const std::string& config_step, const std::string& file_owner, const std::string& path_to_file);

    YAML::Node load_root();
    void record_error(const std::string& message);
    void throw_if_errors() const;

    // Record a specific error and return false when the field is missing,
    // empty, not a single value, the wrong type, or breaks the name rule
    bool extract_string(const YAML::Node& entry, std::size_t line, const char* key, std::string& value_out);
    bool extract_name(const YAML::Node& entry, std::size_t line, const char* key, std::string& value_out);
    bool extract_bool(const YAML::Node& entry, std::size_t line, const char* key, bool& value_out);
    bool extract_int(const YAML::Node& entry, std::size_t line, const char* key, int& value_out);
    bool extract_double(const YAML::Node& entry, std::size_t line, const char* key, double& value_out);

    template<std::size_t N>
    bool extract_double_list(const YAML::Node& entry, std::size_t line, const char* key,
                             std::array<double, N>& values_out);

    // Records an error for every unknown key and every key that appears more
    // than once in one map entry
    template<std::size_t N>
    void check_map_keys(const YAML::Node& map_node, std::size_t line, const std::array<std::string, N>& valid_keys);

    const std::string& owner() const { return file_owner; }
    const std::string& path() const { return file_path; }

    static std::size_t line_of(const YAML::Node& node);
    static std::string joined_map_keys(const YAML::Node& map_node);
    static std::string line_label(std::size_t line);

private:
    bool extract_single_value(const YAML::Node& entry, std::size_t line, const char* key, YAML::Node& node_out);

    std::string config_step;
    std::string file_owner;
    std::string file_path;
    ErrorReport parse_report;
};

#include "yaml_parser_utilities.tpp"

#endif
