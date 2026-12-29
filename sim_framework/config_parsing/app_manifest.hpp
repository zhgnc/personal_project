#ifndef APP_MANIFEST_HPP
#define APP_MANIFEST_HPP

// Parses the app manifest, the one file that says which apps run. One line
// per app
//
//   apps:
//     - { name: gyro_app, class: GyroSimApp, enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: debug, tlm_rate_hz: 1.0, config_file: gyro_config.yaml }
//
// `priority` sets the execution order (lower steps first) and must be unique
// among enabled apps. `config_file` is relative to the manifest's own folder, and
// every app needs one. `tlm_level` is off, required, or debug (see recorder.hpp).
// Every problem in the file is reported at once.
//
// A Lua script only has the first five keys, and runs the file in the manifest's
// folder that has its name, here pointing_script.lua:
//
//     - { name: pointing_script, class: LuaScriptApp, enabled: true, priority: 5, execution_rate_hz: 5.0 }

#include <array>
#include <cstddef>
#include <string>
#include <filesystem>
#include <stdexcept>
#include <yaml-cpp/yaml.h>

#include "../utilities/yaml_parsing/yaml_parser_utilities.hpp"
#include "../messaging/port_data.hpp"
#include "../sim_config.hpp"

struct AppManifestEntry {
    std::string instance_name;
    std::string class_name;
    bool        enabled           = false;
    int         priority          = 0;
    double      execution_rate_hz = 0.0;
    AppTlmLevel tlm_level         = AppTlmLevel::Off;
    double      tlm_rate_hz       = 0.0;
    std::string config_file;
    std::size_t line = 0; // Manifest line, for error messages
};

// Every app in the manifest, in manifest order
struct AppManifest {
    std::array<AppManifestEntry, SimConfig::max_app_number> entries;
    std::size_t count = 0;
};

class AppManifestParser {
public:
    explicit AppManifestParser(const std::string& path_to_manifest);

    // Returns every app in the manifest, or throws IoWiringError listing every problem in the file
    AppManifest parse();

private:
    bool check_apps_is_a_list(const YAML::Node& apps);
    AppManifest read_apps(const YAML::Node& apps);
    bool parse_entry(const YAML::Node& entry, std::size_t entry_number, AppManifestEntry& app_out);
    bool extract_app_settings(const YAML::Node& entry, std::size_t line, AppManifestEntry& app_out);
    bool fill_in_script_settings(const YAML::Node& entry, std::size_t line, AppManifestEntry& app_out);
    bool extract_priority(const YAML::Node& entry, std::size_t line, int& priority_out);
    bool extract_rate(const YAML::Node& entry, std::size_t line, const char* key, double& rate_out);
    bool extract_tlm_level(const YAML::Node& entry, std::size_t line, AppTlmLevel& level_out);
    bool extract_config_file(const YAML::Node& entry, std::size_t line, std::string& config_file_out);
    std::string resolve_config_path(const std::string& config_path) const;
    bool check_name_not_reserved(const AppManifestEntry& app);
    bool check_name_not_already_used(const AppManifest& app_manifest, const AppManifestEntry& app);
    bool check_priority_not_already_used(const AppManifest& app_manifest, const AppManifestEntry& app);

    YamlParserUtilities yaml_utilities;

    const std::array<std::string, 1> root_keys  = {"apps"};
    const std::array<std::string, 8> entry_keys = {"name", "class", "enabled", "priority", "execution_rate_hz", "tlm_level", "tlm_rate_hz", "config_file"};
};

#endif
