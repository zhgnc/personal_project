// configure_model() reads app_config values, and initialize() runs in priority order with inputs copied in
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace app_config_tests {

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

static std::atomic<int> runs_with_right_values{0};
static std::atomic<int> configure_model_calls{0};
static std::atomic<int> follower_saw_leader_start{0};
static std::atomic<int> initialize_order_wrong{0};
static std::atomic<int> initialize_count{0};

class ConfigApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    bool enabled_flag = false;
    int count         = 0;
    double gain       = 0.0;
    std::string label;
    quat<double> attitude;
    vector<double, 3> offsets{};
    double trim           = 0.0;
    int retries           = 0;
    uint64_t seed         = 0;
    static inline std::atomic<uint64_t> seeds_seen{0};
    static inline std::atomic<int> runs_with_defaults{0};
    static inline std::atomic<int> runs_with_file_trim{0};

    void configure_model(ConfigDeclarations& config) override {
        configure_model_calls++;
        config.map("enabled_flag", enabled_flag);
        config.map("count",        count);
        config.map("gain",         gain);
        config.map("label",        label);
        config.map("attitude",     attitude);
        config.map("offsets",      offsets);

        config.map_optional("trim",    trim,    1);
        config.map_optional("retries", retries, 3);

        seed = config.get_seed(1);
    }
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {
        std::array<double, 4> q = attitude;
        bool right = enabled_flag == true && count == 7 && gain == 2.5 && label == "hello" &&
                     q[0] == 0.0 && q[1] == 0.0 && q[2] == 0.6 && q[3] == 0.8 &&
                     offsets(0) == 1.0 && offsets(1) == -2.0 && offsets(2) == 3.5;
        runs_with_right_values += right ? 1 : 0;
        runs_with_defaults     += trim == 1.0 && retries == 3 ? 1 : 0;
        for (uint64_t run = 1; run < 64; run++) {
            seeds_seen |= seed == RandomStream::app_seed(0, run, priority(), 1) ? (uint64_t{1} << run) : 0;
        }
        runs_with_file_trim    += trim == 0.25 && retries == 3 ? 1 : 0;
    }
};

// Sets its output in initialize(); the follower reads it in its own initialize()
// Checks its own value in configure_model(), the way the fake dynamics checks its periods
class StrictApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double gain = 0.0;
    void configure_model(ConfigDeclarations& config) override {
        config.map("gain", gain);
        if (gain <= 0.0) { throw std::runtime_error("StrictApp: gain must be positive"); }
    }
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

class LeaderApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double start_value = 0.0;
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override { io.tlm("start_value", start_value); }
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {
        initialize_order_wrong += initialize_count.load() % 2 == 0 ? 0 : 1;
        initialize_count++;
        start_value = 42.0;
    }
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

class FollowerApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double leader_start = -1.0;
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override { io.sub("leader_start", leader_start); }
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {
        initialize_order_wrong += initialize_count.load() % 2 == 1 ? 0 : 1;
        initialize_count++;
        follower_saw_leader_start += leader_start == 42.0 ? 1 : 0;
    }
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

static std::string sim_config(const std::string& name, const std::string& manifest_path) {
    std::filesystem::create_directories(dir + "/" + name + "_out");
    return write_file(name + "_sim.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 1.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 3\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest_path + "\"\n");
}

static std::string run_config_app(const std::string& name, const std::string& app_config_text, const AppClassList& apps) {
    write_file(name + "/cfg_app.yaml", "input_mapping: []\napp_config:\n" + app_config_text);
    std::string manifest = write_file(name + "/manifest.yaml",
        "apps:\n  - { name: cfg_app, class: ConfigApp, enabled: true, priority: 1, execution_rate_hz: 5.0, "
        "tlm_level: off, tlm_rate_hz: 1.0, config_file: cfg_app.yaml }\n");
    std::string message;
    try {
        SimManager manager(sim_config(name, manifest), apps);
        manager.run();
    } catch (const std::exception& error) {
        message = error.what();
    }
    return message;
}

TEST(AppConfig, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/app_config";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    AppClassList available_apps = {
        make_app_class_factory<ConfigApp>("ConfigApp"),
        make_app_class_factory<LeaderApp>("LeaderApp"),
        make_app_class_factory<FollowerApp>("FollowerApp"),
        make_app_class_factory<StrictApp>("StrictApp"),
    };

    std::string good_config =
        "  enabled_flag: true\n  count: 7\n  gain: 2.5\n  label: hello\n"
        "  attitude: [0.0, 0.0, 0.6, 0.8]\n  offsets: [1.0, -2.0, 3.5]\n";

    // ---- every supported type reaches the app in every run ----
    {
        std::string error = run_config_app("good", good_config, available_apps);
        expect(error.empty() == true && runs_with_right_values == 3,
               "bool, int, double, string, quat, and vector values reach every Monte Carlo run's app");
        expect(configure_model_calls == 4, "configure_model() runs once in the check before the threads, then every run (1 + 3)");
        expect(ConfigApp::seeds_seen == 0b1110, "config.get_seed(1) is RandomStream::app_seed(initial seed, run, priority, 1) in runs 1, 2, and 3");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
    }

    expect(ConfigApp::runs_with_defaults == 3, "an optional value missing from the file takes its default in every run");
    {
        std::string error = run_config_app("optional_set", good_config + "  trim: 0.25\n", available_apps);
        expect(error.empty() == true && ConfigApp::runs_with_file_trim == 3,
               "an optional value in the file overrides its default");
        std::string wrong = run_config_app("optional_wrong", good_config + "  retries: lots\n", available_apps);
        expect(wrong.find("The value of 'retries' must be a whole number, got 'lots'") != std::string::npos,
               "an optional value in the file is still type checked");
    }

    // ---- config problems ----
    {
        std::string missing = run_config_app("missing", "  enabled_flag: true\n  count: 7\n  label: hello\n"
                                             "  attitude: [0.0, 0.0, 0.6, 0.8]\n  offsets: [1.0, -2.0, 3.5]\n", available_apps);
        expect(contains(missing, "[APP CONFIG] cfg_app (") && contains(missing, "Entry is missing required key 'gain'"),
               "a missing value names the app, the file, and the key");
    }
    {
        std::string wrong = run_config_app("wrong_type", "  enabled_flag: maybe\n  count: 7.5\n  gain: fast\n  label: hello\n"
                                           "  attitude: [0.0, 0.0, 0.6, 0.8]\n  offsets: [1.0, -2.0, 3.5]\n", available_apps);
        expect(contains(wrong, "Line 3: The value of 'enabled_flag' must be true or false, got 'maybe'") &&
               contains(wrong, "Line 4: The value of 'count' must be a whole number, got '7.5'") &&
               contains(wrong, "Line 5: The value of 'gain' must be a number, got 'fast'"),
               "wrong types report the value's own line");
    }
    {
        std::string lists = run_config_app("lists", "  enabled_flag: true\n  count: 7\n  gain: 2.5\n  label: hello\n"
                                           "  attitude: [0.0, x, 0.6, 0.8]\n  offsets: [1.0, -2.0]\n", available_apps);
        expect(contains(lists, "Item 2 of 'attitude' must be a number, got 'x'") &&
               contains(lists, "The value of 'offsets' must be a list of 3 numbers"),
               "a non-number item and a list of the wrong length are both reported");
    }
    {
        std::string unknown = run_config_app("unknown", good_config + "  gian: 2.5\n", available_apps);
        expect(contains(unknown, "Line 9: Unknown key 'gian' in `app_config:` (valid keys: enabled_flag, count, gain, "
                                 "label, attitude, offsets, trim, retries)"),
               "a key the app never reads is rejected and every key the app does read is listed");
        std::printf("      %s\n", unknown.substr(unknown.find("1. ")).c_str());
    }
    {
        std::string many = run_config_app("many", "  enabled_flag: maybe\n  count: 7\n  label: hello\n"
                                          "  attitude: [0.0, 0.0, 0.6]\n  offsets: [1.0, -2.0, 3.5]\n  stray: 1\n", available_apps);
        expect(contains(many, "4 error(s)") && contains(many, "enabled_flag") && contains(many, "'gain'") &&
               contains(many, "attitude") && contains(many, "stray"),
               "every problem in an app's config is reported at once");
    }

    // ---- an app's own checks in configure_model() ----
    {
        write_file("strict/negative.yaml", "input_mapping: []\napp_config:\n  gain: -1.0\n");
        write_file("strict/missing.yaml", "input_mapping: []\napp_config: {}\n");
        std::string negative_manifest = write_file("strict/negative_manifest.yaml", "apps:\n"
            "  - { name: strict, class: StrictApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: negative.yaml }\n");
        std::string missing_manifest = write_file("strict/missing_manifest.yaml", "apps:\n"
            "  - { name: strict, class: StrictApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: missing.yaml }\n");
        std::string negative;
        std::string missing;
        try { SimManager manager(sim_config("strict_negative", negative_manifest), available_apps); manager.run(); }
        catch (const std::exception& error) { negative = error.what(); }
        try { SimManager manager(sim_config("strict_missing", missing_manifest), available_apps); manager.run(); }
        catch (const std::exception& error) { missing = error.what(); }
        expect(contains(negative, "StrictApp: gain must be positive"),
               "an app's own error in configure_model() is caught in the check, before any thread starts");
        expect(contains(missing, "Entry is missing required key 'gain'") && contains(missing, "must be positive") == false,
               "when the app throws because a value is missing, the config error is reported instead");
    }

    // ---- initialize() order and inputs ----
    {
        write_file("order/leader.yaml", "input_mapping: []\napp_config: {}\n");
        write_file("order/follower.yaml", "input_mapping:\n  - { input_port_name: leader_start, from_app_name: leader, from_port_name: start_value }\n"
                                          "app_config: {}\n");
        std::string manifest = write_file("order/manifest.yaml", "apps:\n"
            "  - { name: follower, class: FollowerApp, enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: follower.yaml }\n"
            "  - { name: leader,   class: LeaderApp,   enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: leader.yaml }\n");
        SimManager manager(sim_config("order", manifest), available_apps);
        manager.run();
        expect(initialize_order_wrong == 0 && initialize_count == 6,
               "initialize() runs for every app in priority order, every run");
        expect(follower_saw_leader_start == 3,
               "an app's inputs are copied in before its initialize(), so it starts from what earlier apps set up");
    }

}

}
