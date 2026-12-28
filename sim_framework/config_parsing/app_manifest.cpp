#include "app_manifest.hpp"

#include "../lua_scripts/lua_script_app.hpp"
#include "../sim_main_loop/sim_port.hpp"
#include "../telemetry/command_log.hpp"

AppManifestParser::AppManifestParser(const std::string& path_to_manifest) {
    yaml_utilities = YamlParserUtilities("[APP MANIFEST]", "App manifest", path_to_manifest);
}

AppManifest AppManifestParser::parse() {
    YAML::Node root = yaml_utilities.load_root();

    bool file_is_not_a_map = root.IsMap() == false;

    if (file_is_not_a_map == true) {
        yaml_utilities.record_error("The manifest must be a map with a single `apps:` list");
        yaml_utilities.throw_if_errors();
    }

    yaml_utilities.check_map_keys(root, yaml_utilities.line_of(root), root_keys);

    YAML::Node apps = root["apps"];

    AppManifest app_manifest;

    bool apps_is_a_list = check_apps_is_a_list(apps);

    if (apps_is_a_list == true) {
        app_manifest = read_apps(apps);
    }

    yaml_utilities.throw_if_errors();

    return app_manifest;
}

bool AppManifestParser::check_apps_is_a_list(const YAML::Node& apps) {
    bool apps_is_missing = apps.IsDefined() == false || apps.IsNull() == true;

    if (apps_is_missing == true) {
        yaml_utilities.record_error("Missing required `apps:` list. Use `apps: []` for a manifest with no apps");
        return false;
    }

    if (apps.IsSequence() == false) {
        yaml_utilities.record_error(yaml_utilities.line_label(yaml_utilities.line_of(apps)) +
                                    "`apps:` must be a list, one entry per app");
        return false;
    }

    return true;
}

AppManifest AppManifestParser::read_apps(const YAML::Node& apps) {
    AppManifest app_manifest;

    for (std::size_t i = 0; i < apps.size(); i++) {
        AppManifestEntry app;

        bool valid_entry = parse_entry(apps[i], i + 1, app);

        if (valid_entry == false) {
            continue;
        }

        bool name_is_allowed = check_name_not_reserved(app);
        bool name_is_new     = check_name_not_already_used(app_manifest, app);
        bool priority_is_new = check_priority_not_already_used(app_manifest, app);

        if (name_is_allowed == false || name_is_new == false || priority_is_new == false) {
            continue;
        }

        bool app_storage_is_full = app_manifest.count >= SimConfig::max_app_number;

        if (app_storage_is_full == true) {
            throw std::logic_error(SimConfig::capacity_message("[APP MANIFEST] Number of apps",
                                                               "max_app_number", SimConfig::max_app_number));
        }

        app_manifest.entries[app_manifest.count] = app;
        app_manifest.count++;
    }

    return app_manifest;
}

// Every field is checked even after one fails so the report lists them all. Returns app entry data by reference via `app_out`
bool AppManifestParser::parse_entry(const YAML::Node& entry, std::size_t entry_number, AppManifestEntry& app_out) {
    std::size_t line = yaml_utilities.line_of(entry);

    bool entry_is_not_a_map = entry.IsMap() == false;

    if (entry_is_not_a_map == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "App entry " + std::to_string(entry_number) +
                                    " is not a set of named fields; each entry needs the keys "
                                    "name, class, enabled, priority, execution_rate_hz, tlm_level, tlm_rate_hz, config_file");
        return false;
    }

    yaml_utilities.check_map_keys(entry, line, entry_keys);

    app_out.line = line;

    bool name_valid     = yaml_utilities.extract_name(entry, line, "name", app_out.instance_name);
    bool class_valid    = yaml_utilities.extract_name(entry, line, "class", app_out.class_name);
    bool enabled_valid  = yaml_utilities.extract_bool(entry, line, "enabled", app_out.enabled);
    bool priority_valid = extract_priority(entry, line, app_out.priority);
    bool rate_valid     = extract_rate(entry, line, "execution_rate_hz", app_out.execution_rate_hz);
    bool settings_valid = false;

    if (app_out.class_name == LuaScriptApp::class_name) {
        settings_valid = fill_in_script_settings(entry, line, app_out);
    } else {
        settings_valid = extract_app_settings(entry, line, app_out);
    }

    bool valid_entry = name_valid     == true &&
                       class_valid    == true &&
                       enabled_valid  == true &&
                       priority_valid == true &&
                       rate_valid     == true &&
                       settings_valid == true;

    return valid_entry;
}

bool AppManifestParser::extract_app_settings(const YAML::Node& entry, std::size_t line, AppManifestEntry& app_out) {
    bool tlm_level_valid = extract_tlm_level(entry, line, app_out.tlm_level);
    bool tlm_rate_valid  = extract_rate(entry, line, "tlm_rate_hz", app_out.tlm_rate_hz);
    bool config_valid    = extract_config_file(entry, line, app_out.config_file);

    return tlm_level_valid == true && tlm_rate_valid == true && config_valid == true;
}

// A script has no telemetry or config file of its own, so these keys are left out or left empty
bool AppManifestParser::fill_in_script_settings(const YAML::Node& entry, std::size_t line, AppManifestEntry& app_out) {
    std::string script_file = app_out.instance_name + ".lua";
    bool settings_are_empty = true;

    for (const char* key : {"tlm_level", "tlm_rate_hz", "config_file"}) {
        YAML::Node value  = entry[key];
        bool key_is_empty = value.IsDefined() == false || value.IsNull() == true || (value.IsScalar() == true && value.Scalar().empty() == true);

        if (key_is_empty == true) {
            continue;
        }

        yaml_utilities.record_error(yaml_utilities.line_label(line) + "`" + key + "` must be left empty for a " + LuaScriptApp::class_name +
                                    ". This one runs '" + script_file + "' from the manifest's folder");
        settings_are_empty = false;
    }

    app_out.config_file = resolve_config_path(script_file);
    return settings_are_empty;
}

bool AppManifestParser::extract_priority(const YAML::Node& entry, std::size_t line, int& priority_out) {
    if (yaml_utilities.extract_int(entry, line, "priority", priority_out) == false) {
        return false;
    }

    bool priority_is_below_one = priority_out < 1;

    if (priority_is_below_one == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "`priority` must be at least 1, got " +
                                    std::to_string(priority_out));
        return false;
    }

    return true;
}

bool AppManifestParser::extract_rate(const YAML::Node& entry, std::size_t line, const char* key, double& rate_out) {
    if (yaml_utilities.extract_double(entry, line, key, rate_out) == false) {
        return false;
    }

    bool rate_is_not_positive = rate_out <= 0.0;

    if (rate_is_not_positive == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "`" + std::string(key) +
                                    "` must be greater than zero (True value:  " + std::to_string(rate_out) + " Hz)");
        return false;
    }

    return true;
}

bool AppManifestParser::extract_tlm_level(const YAML::Node& entry, std::size_t line, AppTlmLevel& level_out) {
    std::string level_text;

    if (yaml_utilities.extract_string(entry, line, "tlm_level", level_text) == false) {
        return false;
    }

    bool level_is_known = tlm_level_from_string(level_text, level_out);

    if (level_is_known == false) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "Value '" + level_text +
                                    "' of key 'tlm_level' must be off, required, or debug");
        return false;
    }

    return true;
}

// Every app needs a config file with `input_mapping:` and `app_config:`
bool AppManifestParser::extract_config_file(const YAML::Node& entry, std::size_t line, std::string& config_file_out) {
    if (yaml_utilities.extract_string(entry, line, "config_file", config_file_out) == false) {
        return false;
    }

    bool config_file_is_empty = config_file_out.empty() == true;

    if (config_file_is_empty == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "`config_file` is empty. Every app needs a config "
                                    "file with `input_mapping:` and `app_config:` sections");
        return false;
    }

    config_file_out = resolve_config_path(config_file_out);
    return true;
}

// Relative to the manifest so the project folder can move. Absolute paths are kept
std::string AppManifestParser::resolve_config_path(const std::string& config_path) const {
    std::filesystem::path written_path(config_path);

    bool path_is_absolute = written_path.is_absolute();

    if (path_is_absolute == true) {
        return written_path.generic_string();
    }

    std::filesystem::path manifest_directory = std::filesystem::path(yaml_utilities.path()).parent_path();
    std::filesystem::path config_file_path   = manifest_directory / written_path;

    return config_file_path.generic_string();
}

// `sim` is the built-in app that publishes the sim's own values (sim_port.hpp), and
// `cmds` is the HDF5 group of the command log (command_log.hpp)
bool AppManifestParser::check_name_not_reserved(const AppManifestEntry& app) {
    bool name_is_reserved = app.instance_name == SimPort::app_name;

    if (name_is_reserved == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(app.line) + "App name '" + app.instance_name +
                                    "' is reserved for the sim's own values (input_mapping `from_app_name: sim`)");
        return false;
    }

    bool name_is_command_log = app.instance_name == CommandLog::group_name;

    if (name_is_command_log == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(app.line) + "App name '" + app.instance_name +
                                    "' is reserved for the command log's HDF5 group");
        return false;
    }

    return true;
}

// Connections address ports as app_name.port_name, so app names must be unique
bool AppManifestParser::check_name_not_already_used(const AppManifest& app_manifest, const AppManifestEntry& app) {
    for (std::size_t i = 0; i < app_manifest.count; i++) {
        const AppManifestEntry& previous_app = app_manifest.entries[i];

        bool name_already_used = previous_app.instance_name == app.instance_name;

        if (name_already_used == true) {
            yaml_utilities.record_error(yaml_utilities.line_label(app.line) + "App name '" + app.instance_name +
                                        "' is used more than once (first used at line " +
                                        std::to_string(previous_app.line) + ")");
            return false;
        }
    }

    return true;
}

// Disabled apps never step, so only enabled apps need unique priorities
bool AppManifestParser::check_priority_not_already_used(const AppManifest& app_manifest, const AppManifestEntry& app) {
    if (app.enabled == false) {
        return true;
    }

    for (std::size_t i = 0; i < app_manifest.count; i++) {
        const AppManifestEntry& previous_app = app_manifest.entries[i];

        bool priority_already_used = previous_app.enabled == true && previous_app.priority == app.priority;

        if (priority_already_used == true) {
            yaml_utilities.record_error(yaml_utilities.line_label(app.line) + "App '" + app.instance_name +
                                        "' has priority " + std::to_string(app.priority) + ", already used by '" +
                                        previous_app.instance_name + "' at line " + std::to_string(previous_app.line) +
                                        ": enabled apps need unique priorities so the execution order is unambiguous");
            return false;
        }
    }

    return true;
}
