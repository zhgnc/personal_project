// The app manifest parser and manifest-driven SimManager runs
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace app_manifest_tests {

static std::string dir;

static void expect(bool condition, const char* what) {
    EXPECT_TRUE(condition) << what;
}

static bool contains(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

static std::string write_file(const std::string& name, const std::string& text) {
    std::string path = dir + "/" + name;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << text;
    return path;
}

static std::string parse_manifest(const std::string& text, const char* name, AppManifest& app_manifest_out) {
    try {
        AppManifestParser parser(write_file(name, text));
        app_manifest_out = parser.parse();
    } catch (const IoWiringError& error) {
        return error.what();
    }
    return "";
}

static std::atomic<int> subscriber_saw_wrong_value{0};
static std::atomic<int> subscriber_steps{0};

class Publisher : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double value = 0.0;
    int steps    = 0;
    void configure_model(ConfigDeclarations&) override {}
    void initialize(SimControl&) override {}
    void declare_io(IoDeclarations& io) override { io.tlm("value", value); }
    void declare_commands(CommandDeclarations&) override {}
    void step(SimControl&) override { steps++; value = steps; }
    void teardown(SimControl&) override {}
};

class Subscriber : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double value = -1.0;
    int steps    = 0;
    void configure_model(ConfigDeclarations&) override {}
    void initialize(SimControl&) override {}
    void declare_io(IoDeclarations& io) override { io.sub("value", value); }
    void declare_commands(CommandDeclarations&) override {}
    void step(SimControl&) override {
        double expected = 1.0 + 5.0 * steps;
        subscriber_saw_wrong_value += value == expected ? 0 : 1;
        steps++;
        subscriber_steps++;
    }
    void teardown(SimControl&) override {}
};

static std::string sim_config(const std::string& name, const std::string& manifest_path) {
    std::filesystem::create_directories(dir + "/" + name + "_out");
    return write_file(name + "_sim.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 2.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 3\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest_path + "\"\n");
}

TEST(AppManifest, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/app_manifest";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    AppClassList available_apps = {
        make_app_class_factory<Publisher>("Publisher"),
        make_app_class_factory<Subscriber>("Subscriber"),
    };

    {
        write_file("e2e/pub.yaml", "input_mapping: []\napp_config: {}\n");
        write_file("e2e/sub.yaml", "input_mapping:\n  - { input_port_name: value, from_app_name: pub, from_port_name: value }\napp_config: {}\n");
        std::string manifest = write_file("e2e/manifest.yaml",
            "apps:\n"
            "  - { name: sub, class: Subscriber, enabled: true, priority: 2, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: sub.yaml }\n"
            "  - { name: pub, class: Publisher, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: pub.yaml }\n");
        SimManager manager(sim_config("e2e", manifest), available_apps);
        manager.run();
        expect(subscriber_steps == 9 && subscriber_saw_wrong_value == 0,
               "manifest apps run in priority order and the YAML connection carries values (3 runs x 3 steps)");
    }
    {
        std::string manifest = write_file("missing/manifest.yaml",
            "apps:\n  - { name: pub, class: Publsher, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: pub.yaml }\n");
        std::string message;
        try { SimManager manager(sim_config("missing", manifest), available_apps); }
        catch (const IoWiringError& error) { message = error.what(); }

        std::string expected = "App 'pub' uses class 'Publsher', which is not in this project's AppClassList "
                               "(available classes: LuaScriptApp, Publisher, Subscriber)";

        expect(contains(message, expected), "a class missing from the AppClassList lists every available class");
    }
    {
        write_file("disabled/sub.yaml", "input_mapping:\n  - { input_port_name: value, from_app_name: pub, from_port_name: value }\napp_config: {}\n");
        write_file("disabled/sub_2.yaml", "input_mapping:\n  - { input_port_name: value, from_app_name: pub, from_port_name: value }\napp_config: {}\n");
        std::string manifest = write_file("disabled/manifest.yaml",
            "apps:\n"
            "  - { name: sub_2, class: Subscriber, enabled: true, priority: 3, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: sub_2.yaml }\n"
            "  - { name: sub, class: Subscriber, enabled: true, priority: 2, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: sub.yaml }\n"
            "  - { name: pub, class: Publisher, enabled: false, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: pub.yaml }\n");
        SimManager manager(sim_config("disabled", manifest), available_apps);
        std::string message;
        try { manager.run(); } catch (const IoWiringError& error) { message = error.what(); }
        expect(contains(message, "sub.yaml:2: sub.value: Source app 'pub' is disabled in the app manifest") &&
               contains(message, "sub_2.yaml:2: sub_2.value: Source app 'pub' is disabled in the app manifest"),
               "every connection to a disabled app is reported at once");
    }
    {
        std::string config = write_file("no_key_sim.yaml", "sim_start_time_sec: 0.0\nsim_stop_time_sec: 2.0\n"
            "simulation_rate_hz: 5.0\nnumber_of_monte_carlo_runs: 1\nnumber_of_threads: 1\ninitial_random_seed: 0\n"
            "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\nprint_app_io: false\nprint_app_cmds: false\n"
            "sim_stats_report_level: 1\nbase_logging_file_name: \"x\"\nlogging_file_save_directory: \"" + dir + "\"\n");
        std::string message;
        try { SimManager manager(config, available_apps); } catch (const std::exception& error) { message = error.what(); }
        expect(contains(message, "app_manifest"), "a sim config without `app_manifest` is an error naming the key");
    }

    // ---- the manifest parser on its own ----
    AppManifest app_manifest;
    {
        std::string error = parse_manifest("apps:\n"
            "  - { name: gyro_app, class: GyroSimApp, enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: gyro.yaml }\n"
            "  - { name: spare, class: Spare, enabled: false, priority: 2, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: spare.yaml }\n"
            "  - { name: abs_app, class: Spare, enabled: true, priority: 3, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: \"/configs/abs.yaml\" }\n",
            "parse_dir/clean.yaml", app_manifest);
        const AppManifestEntry& gyro = app_manifest.entries[0];
        expect(error.empty() && app_manifest.count == 3 && gyro.instance_name == "gyro_app" &&
               gyro.class_name == "GyroSimApp" && gyro.enabled == true && gyro.priority == 2 && gyro.execution_rate_hz == 5.0 &&
               gyro.line == 2 && gyro.config_file == dir + "/parse_dir/gyro.yaml" &&
               app_manifest.entries[2].config_file == "/configs/abs.yaml",
               "a clean manifest returns every field and line; relative config resolves to the manifest folder, absolute kept");
        expect(app_manifest.entries[1].enabled == false && app_manifest.entries[1].priority == 2,
               "a disabled app may reuse an enabled app's priority");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
    }
    {
        std::string error = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: \"\" }\n", "empty_config.yaml", app_manifest);
        expect(contains(error, "Line 2: `config_file` is empty. Every app needs a config file"), "`config_file: \"\"` is rejected at its line");
    }
    {
        std::string error = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro, enabled: maybe, priority: 1.5, execution_rate_hz: fast, config_file: g.yaml }\n", "types.yaml", app_manifest);
        expect(contains(error, "Line 2: The value of 'enabled' must be true or false, got 'maybe'") &&
               contains(error, "The value of 'priority' must be a whole number, got '1.5'") &&
               contains(error, "The value of 'execution_rate_hz' must be a number, got 'fast'"),
               "wrong types for bool, int, and double each name the key and the value");
    }
    {
        std::string zero = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 0.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "zero.yaml", app_manifest);
        expect(contains(zero, "`execution_rate_hz` must be greater than zero"), "a zero rate is rejected");
    }
    {
        std::string spaced = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro App, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "class_space.yaml", app_manifest);
        std::string upper = parse_manifest(std::string("apps:\n") +
            "  - { name: Gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "name_upper.yaml", app_manifest);
        expect(contains(spaced, "Value 'Gyro App' of key 'class' is invalid: contains a space") &&
               upper.empty() == true,
               "class names go through NameRules, and names may use uppercase letters");
    }
    {
        std::string app_digit = parse_manifest(std::string("apps:\n") +
            "  - { name: 2gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "app_digit.yaml", app_manifest);
        std::string class_digit = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: 2Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "class_digit.yaml", app_manifest);
        std::string digit_inside = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro_2, class: Gyro2, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "digit_inside.yaml", app_manifest);
        std::string port_digit;
        try {
            ConnectionYamlParser parser("filter", write_file("port_digit.yaml",
                "input_mapping:\n  - { input_port_name: 3axis, from_app_name: gyro, from_port_name: x }\napp_config: {}\n"));
            parser.parse_input_mapping();
        } catch (const IoWiringError& error) { port_digit = error.what(); }
        expect(contains(app_digit, "Value '2gyro' of key 'name' is invalid: starts with a digit; names must start with a letter") &&
               contains(class_digit, "Value '2Gyro' of key 'class' is invalid: starts with a digit; names must start with a letter") &&
               contains(port_digit, "Value '3axis' of key 'input_port_name' is invalid: starts with a digit; names must start with a letter") &&
               digit_inside.empty() == true,
               "app, class, and port names cannot start with a digit, but may contain one");
        std::printf("      %s\n", app_digit.substr(app_digit.find("1. ")).c_str());
    }
    {
        std::string app_underscore = parse_manifest(std::string("apps:\n") +
            "  - { name: _gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "app_underscore.yaml", app_manifest);
        std::string class_underscore = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: _Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "class_underscore.yaml", app_manifest);
        std::string underscore_inside = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro_app, class: Gyro_Sim, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "underscore_inside.yaml", app_manifest);
        std::string port_underscore;
        try {
            ConnectionYamlParser parser("filter", write_file("port_underscore.yaml",
                "input_mapping:\n  - { input_port_name: delta, from_app_name: gyro, from_port_name: _x }\napp_config: {}\n"));
            parser.parse_input_mapping();
        } catch (const IoWiringError& error) { port_underscore = error.what(); }
        expect(contains(app_underscore, "Value '_gyro' of key 'name' is invalid: starts with an underscore; names must start with a letter") &&
               contains(class_underscore, "Value '_Gyro' of key 'class' is invalid: starts with an underscore") &&
               contains(port_underscore, "Value '_x' of key 'from_port_name' is invalid: starts with an underscore") &&
               underscore_inside.empty() == true,
               "app, class, and port names cannot start with an underscore, but may contain one");
    }
    {
        std::string app_trailing = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro_, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "app_trailing.yaml", app_manifest);
        std::string class_trailing = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro_, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "class_trailing.yaml", app_manifest);
        std::string port_trailing;
        try {
            ConnectionYamlParser parser("filter", write_file("port_trailing.yaml",
                "input_mapping:\n  - { input_port_name: delta_, from_app_name: gyro, from_port_name: x }\napp_config: {}\n"));
            parser.parse_input_mapping();
        } catch (const IoWiringError& error) { port_trailing = error.what(); }
        expect(contains(app_trailing, "Value 'gyro_' of key 'name' is invalid: ends with an underscore; names must end with a letter or a digit") &&
               contains(class_trailing, "Value 'Gyro_' of key 'class' is invalid: ends with an underscore") &&
               contains(port_trailing, "Value 'delta_' of key 'input_port_name' is invalid: ends with an underscore"),
               "app, class, and port names cannot end with an underscore");
    }
    {
        std::string names = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n"
            "  - { name: gyro, class: Gyro, enabled: false, priority: 2, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n", "dup_name.yaml", app_manifest);
        std::string priorities = parse_manifest(std::string("apps:\n") +
            "  - { name: gyro, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n"
            "  - { name: star, class: Star, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: s.yaml }\n", "dup_priority.yaml", app_manifest);
        expect(contains(names, "Line 3: App name 'gyro' is used more than once (first used at line 2)") &&
               contains(priorities, "Line 3: App 'star' has priority 1, already used by 'gyro' at line 2"),
               "repeated names (even on a disabled app) and repeated enabled priorities name both lines");
    }
    {
        std::string error = parse_manifest("other: 1\n", "no_apps.yaml", app_manifest);
        std::string as_map = parse_manifest("apps:\n  name: gyro\n", "apps_map.yaml", app_manifest);
        std::string typo = parse_manifest("apps:\n  - { name: gyro, clas: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n",
                                          "typo.yaml", app_manifest);
        expect(contains(error, "Missing required `apps:` list") &&
               contains(error, "Line 1: Unknown key 'other' (valid keys: apps)") &&
               contains(as_map, "`apps:` must be a list") &&
               contains(typo, "Unknown key 'clas' (valid keys: name, class, enabled, priority, execution_rate_hz, tlm_level, tlm_rate_hz, config_file)") &&
               contains(typo, "Entry is missing required key 'class'"),
               "missing or misshapen lists and misspelled keys are reported");
    }
    {
        std::string error = parse_manifest(std::string("apps:\n") +
            "  - { name: Bad Name, class: Gyro, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: g.yaml }\n"
            "  - { name: star, class: Star, enabled: nope, priority: 2, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: \"\" }\nstray: 1\n",
            "many.yaml", app_manifest);
        expect(contains(error, "Bad Name") && contains(error, "nope") && contains(error, "`config_file` is empty") &&
               contains(error, "stray"),
               "every problem in the manifest is reported at once");
    }
    {
        std::string error = parse_manifest("apps: []\n", "empty.yaml", app_manifest);
        expect(error.empty() && app_manifest.count == 0, "`apps: []` is a clean manifest with no apps");
    }
    {
        std::string error;
        try {
            AppManifestParser parser(dir + "/does_not_exist.yaml");
            parser.parse();
        } catch (const IoWiringError& caught) { error = caught.what(); }
        expect(contains(error, "[APP MANIFEST] App manifest: Cannot read config file"), "an unreadable manifest says so");
    }

}

}
