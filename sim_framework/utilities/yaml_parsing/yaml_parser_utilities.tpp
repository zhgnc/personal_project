#ifndef YAML_PARSER_UTILITIES_TPP
#define YAML_PARSER_UTILITIES_TPP

#include "yaml_parser_utilities.hpp"

// Without this a misspelled or stray key would be silently ignored: the file looks right and the setting does nothing
template<std::size_t N>
void YamlParserUtilities::check_map_keys(const YAML::Node& map_node, std::size_t line,
                                         const std::array<const char*, N>& valid_keys) {
    std::string valid_key_list;

    for (std::size_t i = 0; i < valid_keys.size(); i++) {
        bool first_key = i == 0;

        if (first_key == false) {
            valid_key_list += ", ";
        }

        valid_key_list += valid_keys[i];
    }

    for (YAML::const_iterator it = map_node.begin(); it != map_node.end(); it++) {
        bool key_is_not_a_name = it->first.IsScalar() == false;

        if (key_is_not_a_name == true) {
            parse_report.record_error(line_label(line_of(it->first)) + "Entry contains a key that is not a plain name");
            continue;
        }

        std::string key = it->first.as<std::string>();
        bool key_is_known = false;

        for (std::size_t i = 0; i < valid_keys.size(); i++) {
            key_is_known = key_is_known || key == valid_keys[i];
        }

        if (key_is_known == false) {
            parse_report.record_error(line_label(line_of(it->first)) + "Unknown key '" + key + "' (valid keys: " +
                                      valid_key_list + ")");
        }
    }

    for (std::size_t i = 0; i < valid_keys.size(); i++) {
        std::size_t occurrences = 0;

        for (YAML::const_iterator it = map_node.begin(); it != map_node.end(); ++it) {
            bool is_this_key = it->first.IsScalar() == true && it->first.as<std::string>() == valid_keys[i];

            if (is_this_key == true) {
                occurrences++;
            }
        }

        bool key_is_repeated = occurrences > 1;

        if (key_is_repeated == true) {
            parse_report.record_error(line_label(line) + "Key '" + std::string(valid_keys[i]) + "' appears " +
                                      std::to_string(occurrences) + " times in one entry");
        }
    }
}

#endif
