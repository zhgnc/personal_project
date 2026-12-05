#include "app_config_reader.hpp"

#include <stdexcept>

// The connection parser has already checked that the file has an `app_config:` map
AppConfigReader::AppConfigReader(const std::string& app_name, const std::string& path_to_config) {
    yaml_utilities = YamlParserUtilities("[APP CONFIG]", app_name, path_to_config);

    YAML::Node root = yaml_utilities.load_root();

    app_config = root["app_config"];
}

void AppConfigReader::read(const std::string& key, bool& value) {
    record_read_key(key);
    yaml_utilities.extract_bool(app_config, line_of_key(key), key.c_str(), value);
}

void AppConfigReader::read(const std::string& key, int& value) {
    record_read_key(key);
    yaml_utilities.extract_int(app_config, line_of_key(key), key.c_str(), value);
}

void AppConfigReader::read(const std::string& key, double& value) {
    record_read_key(key);
    yaml_utilities.extract_double(app_config, line_of_key(key), key.c_str(), value);
}

void AppConfigReader::read(const std::string& key, std::string& value) {
    record_read_key(key);
    yaml_utilities.extract_string(app_config, line_of_key(key), key.c_str(), value);
}

void AppConfigReader::read(const std::string& key, quat<double>& value) {
    record_read_key(key);

    std::array<double, 4> numbers;

    bool valid_list = yaml_utilities.extract_double_list(app_config, line_of_key(key), key.c_str(), numbers);

    if (valid_list == true) {
        value = numbers;
    }
}

// Without this a misspelled key in the file would be silently ignored: the file
// looks right and the setting does nothing
void AppConfigReader::check_unread_keys() {
    for (YAML::const_iterator it = app_config.begin(); it != app_config.end(); it++) {
        bool key_is_not_a_name = it->first.IsScalar() == false;

        if (key_is_not_a_name == true) {
            yaml_utilities.record_error(yaml_utilities.line_label(yaml_utilities.line_of(it->first)) +
                                        "`app_config:` contains a key that is not a plain name");
            continue;
        }

        std::string key  = it->first.as<std::string>();
        bool key_is_read = false;

        for (std::size_t i = 0; i < read_key_count; i++) {
            key_is_read = key_is_read || read_keys[i] == key;
        }

        if (key_is_read == false) {
            yaml_utilities.record_error(yaml_utilities.line_label(yaml_utilities.line_of(it->first)) + "Unknown key '" +
                                        key + "' in `app_config:` (valid keys: " + list_read_keys() + ")");
        }
    }
}

void AppConfigReader::throw_if_errors() const {
    yaml_utilities.throw_if_errors();
}

void AppConfigReader::record_read_key(const std::string& key) {
    bool key_storage_is_full = read_key_count >= SimConfig::max_app_config_key_number;

    if (key_storage_is_full == true) {
        throw std::logic_error(SimConfig::capacity_message("[APP CONFIG] " + yaml_utilities.owner() +
                                                           ": values read in configure_model()",
                                                           "max_app_config_key_number",
                                                           SimConfig::max_app_config_key_number));
    }

    read_keys[read_key_count] = key;
    read_key_count++;
}

// The value's own line when the key is in the file, otherwise the section's line
std::size_t AppConfigReader::line_of_key(const std::string& key) const {
    YAML::Node value = app_config[key];

    bool key_is_in_file = value.IsDefined() == true;

    if (key_is_in_file == true) {
        return yaml_utilities.line_of(value);
    }

    return yaml_utilities.line_of(app_config);
}

std::string AppConfigReader::list_read_keys() const {
    bool no_keys_read = read_key_count == 0;

    if (no_keys_read == true) {
        return "none, this app reads no config values";
    }

    std::string joined = read_keys[0];

    for (std::size_t i = 1; i < read_key_count; i++) {
        joined += ", " + read_keys[i];
    }

    return joined;
}
