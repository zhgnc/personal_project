// The `sim` app's ports, the sim values app_config can name, and each app's own SimControl
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

namespace sim_control_tests {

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

static std::string sim_config(const std::string& name, const std::string& manifest_path, const std::string& rate_hz,
                              const std::string& start_time_sec, const std::string& stop_time_sec, int runs) {
    std::filesystem::create_directories(dir + "/" + name + "_out");
    return write_file(name + "_sim.yaml",
        "sim_start_time_sec: " + start_time_sec + "\nsim_stop_time_sec: " + stop_time_sec + "\nsimulation_rate_hz: " + rate_hz + "\n"
        "number_of_monte_carlo_runs: " + std::to_string(runs) + "\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_io_report: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest_path + "\"\n");
}

static std::string run_sim(const std::string& config_path, const AppClassList& apps) {
    std::string message;
    try {
        SimManager manager(config_path, apps);
        manager.run();
    } catch (const std::exception& error) {
        message = error.what();
    }
    return message;
}

static std::atomic<int> clock_steps{0};
static std::atomic<int> clock_wrong{0};
static std::atomic<int> fast_steps{0};
static std::atomic<int> fast_wrong{0};

// Steps at 1 Hz in a 5 Hz sim that starts at start_sec, so its step k is at start_sec + k seconds,
// k seconds after the start, sim step 5k, and its own step k
class ClockApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double start_sec   = 0.0;
    double time_sec    = -1.0;
    uint64_t time_usec = 1;
    double elapsed_sec = -1.0;
    uint64_t sim_steps = 1;
    uint64_t own_steps = 1;
    uint64_t expected  = 0;
    void configure_model(ConfigDeclarations& config) override { config.map("start_sec", start_sec); }
    void declare_io(IoDeclarations& io) override {
        io.sub("sim_time_sec",         time_sec);
        io.sub("sim_time_usec",        time_usec);
        io.sub("sim_elapsed_time_sec", elapsed_sec);
        io.sub("sim_step_count",       sim_steps);
        io.sub("app_step_count",       own_steps);
    }
    void initialize(SimControl&) override {
        bool right = time_sec == start_sec && time_usec == static_cast<uint64_t>(start_sec) * 1000000 &&
                     elapsed_sec == 0.0 && sim_steps == 0 && own_steps == 0;
        clock_wrong += right ? 0 : 1;
    }
    void step(SimControl&) override {
        double now_sec = start_sec + static_cast<double>(expected);
        bool right = time_sec == now_sec && time_usec == static_cast<uint64_t>(now_sec) * 1000000 &&
                     elapsed_sec == static_cast<double>(expected) && sim_steps == 5 * expected && own_steps == expected;
        clock_wrong += right ? 0 : 1;
        expected++;
        clock_steps++;
    }
    void teardown(SimControl&) override {}
};

// Steps every frame, so its own count matches the sim's even though ClockApp's does not
class FastApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    uint64_t sim_steps = 1;
    uint64_t own_steps = 1;
    uint64_t expected  = 0;
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override {
        io.sub("sim_step_count", sim_steps);
        io.sub("app_step_count", own_steps);
    }
    void initialize(SimControl&) override {}
    void step(SimControl&) override {
        bool right = sim_steps == expected && own_steps == expected;
        fast_wrong += right ? 0 : 1;
        expected++;
        fast_steps++;
    }
    void teardown(SimControl&) override {}
};

static std::atomic<int> sim_values_wrong{0};
static std::atomic<int> run_numbers_seen{0};

class SimValuesApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double rate_hz = 0.0;
    double dt_sec  = 0.0;
    int run        = -1;
    vector<double, 3> offsets{};
    void configure_model(ConfigDeclarations& config) override {
        config.map("rate_hz", rate_hz);
        config.map("dt_sec",  dt_sec);
        config.map("run",     run);
        config.map_optional("offsets", offsets, vector<double, 3>{});

        bool right = rate_hz == 49.0 && dt_sec == 1.0 / 49.0;
        sim_values_wrong += right ? 0 : 1;
        if (run >= 0) { run_numbers_seen |= 1 << run; }
    }
    void declare_io(IoDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

static std::atomic<int> counter_steps{0};

// Ends the sim at its own step 2 with the StopType from its config
class StopperApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    uint64_t own_steps = 0;
    int stop_after_app = 0;
    void configure_model(ConfigDeclarations& config) override { config.map("stop_after_app", stop_after_app); }
    void declare_io(IoDeclarations& io) override { io.sub("app_step_count", own_steps); }
    void initialize(SimControl&) override {}
    void step(SimControl& sim_ctrl) override {
        StopType type = StopType::AfterCycle;
        if (stop_after_app == 1) { type = StopType::AfterApp; }
        if (own_steps == 2) { sim_ctrl.end_sim(type, StopReason::ReachedEndObjective, "done"); }
    }
    void teardown(SimControl&) override {}
};

class CounterApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override { counter_steps++; }
    void teardown(SimControl&) override {}
};

TEST(SimControl, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/sim_control";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    AppClassList available_apps = {
        make_app_class_factory<ClockApp>("ClockApp"),
        make_app_class_factory<FastApp>("FastApp"),
        make_app_class_factory<SimValuesApp>("SimValuesApp"),
        make_app_class_factory<StopperApp>("StopperApp"),
        make_app_class_factory<CounterApp>("CounterApp"),
    };

    // ---- the `sim` app's ports ----
    {
        write_file("ports/clock.yaml", "input_mapping:\n"
            "  - { input_port_name: sim_time_sec,         from_app_name: sim, from_port_name: sim_time_sec }\n"
            "  - { input_port_name: sim_time_usec,        from_app_name: sim, from_port_name: sim_time_usec }\n"
            "  - { input_port_name: sim_elapsed_time_sec, from_app_name: sim, from_port_name: sim_elapsed_time_sec }\n"
            "  - { input_port_name: sim_step_count,       from_app_name: sim, from_port_name: sim_step_count }\n"
            "  - { input_port_name: app_step_count,       from_app_name: sim, from_port_name: app_step_count }\n"
            "app_config:\n  start_sec: 10.0\n");
        write_file("ports/fast.yaml", "input_mapping:\n"
            "  - { input_port_name: sim_step_count, from_app_name: sim, from_port_name: sim_step_count }\n"
            "  - { input_port_name: app_step_count, from_app_name: sim, from_port_name: app_step_count }\n"
            "app_config: {}\n");
        std::string manifest = write_file("ports/manifest.yaml", "apps:\n"
            "  - { name: clock, class: ClockApp, enabled: true, priority: 1, execution_rate_hz: 1.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: clock.yaml }\n"
            "  - { name: fast,  class: FastApp,  enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: fast.yaml }\n");
        std::string error = run_sim(sim_config("ports", manifest, "5.0", "10.0", "12.0", 2), available_apps);
        expect(error.empty() == true && clock_steps == 6 && clock_wrong == 0,
               "with the sim starting at 10 s, sim_time_sec/usec are the sim's clock, sim_elapsed_time_sec counts from 0, and "
               "the step counts are right at initialize() and every step of a 1 Hz app (2 runs x 3 steps)");
        expect(fast_steps == 22 && fast_wrong == 0,
               "app_step_count is each subscriber's own count: a 5 Hz app's matches sim_step_count (2 runs x 11 steps)");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
    }
    {
        std::string message;
        try {
            AppManifestParser parser(write_file("reserved/manifest.yaml", "apps:\n"
                "  - { name: sim, class: FastApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: fast.yaml }\n"));
            parser.parse();
        } catch (const std::exception& error) { message = error.what(); }
        expect(contains(message, "Line 2: App name 'sim' is reserved for the sim's own values (input_mapping `from_app_name: sim`)"),
               "an app cannot be named `sim`");
    }

    // ---- sim values in app_config ----
    {
        write_file("values/values.yaml", "input_mapping: []\napp_config:\n"
            "  rate_hz: sim.app_rate_hz\n  dt_sec: sim.app_dt_sec\n  run: sim.run_number\n");
        std::string manifest = write_file("values/manifest.yaml", "apps:\n"
            "  - { name: values, class: SimValuesApp, enabled: true, priority: 1, execution_rate_hz: 49.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: values.yaml }\n");
        std::string error = run_sim(sim_config("values", manifest, "49.0", "0.0", "0.1", 2), available_apps);
        expect(error.empty() == true && sim_values_wrong == 0,
               "sim.app_rate_hz is the manifest's exact rate (49 Hz, which 1 / dt_sec does not give back) and sim.app_dt_sec is 1 / rate");
        expect(run_numbers_seen == 0b111, "sim.run_number is 0 in the check before the threads, then 1 and 2");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
    }
    {
        write_file("bad_values/values.yaml", "input_mapping: []\napp_config:\n"
            "  rate_hz: sim.app_rate\n  dt_sec: sim.app_dt_sec\n  run: sim.app_dt_sec\n  offsets: sim.app_rate_hz\n");
        std::string manifest = write_file("bad_values/manifest.yaml", "apps:\n"
            "  - { name: values, class: SimValuesApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: values.yaml }\n");
        std::string error = run_sim(sim_config("bad_values", manifest, "5.0", "0.0", "1.0", 1), available_apps);
        expect(contains(error, "Line 3: The value of 'rate_hz' names 'sim.app_rate', which is not a sim value "
                               "(available: sim.app_rate_hz, sim.app_dt_sec, sim.run_number)"),
               "an unknown sim value is rejected at its line and every sim value is listed");
        expect(contains(error, "Line 5: The value of 'run' names 'sim.app_dt_sec', which is not a whole number, but the member is int"),
               "a sim value that is not whole cannot fill an int");
        expect(contains(error, "Line 6: The value of 'offsets' names 'sim.app_rate_hz', which is one number, but the member is vector<double, 3>"),
               "a sim value cannot fill a vector");
    }

    // ---- end_sim() through each app's own SimControl ----
    {
        write_file("stop/cycle.yaml", "input_mapping:\n"
            "  - { input_port_name: app_step_count, from_app_name: sim, from_port_name: app_step_count }\n"
            "app_config:\n  stop_after_app: 0\n");
        write_file("stop/app.yaml", "input_mapping:\n"
            "  - { input_port_name: app_step_count, from_app_name: sim, from_port_name: app_step_count }\n"
            "app_config:\n  stop_after_app: 1\n");
        write_file("stop/counter.yaml", "input_mapping: []\napp_config: {}\n");
        std::string cycle_manifest = write_file("stop/cycle_manifest.yaml", "apps:\n"
            "  - { name: stopper, class: StopperApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: cycle.yaml }\n"
            "  - { name: counter, class: CounterApp, enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: counter.yaml }\n");
        std::string app_manifest = write_file("stop/app_manifest.yaml", "apps:\n"
            "  - { name: stopper, class: StopperApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: app.yaml }\n"
            "  - { name: counter, class: CounterApp, enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: counter.yaml }\n");

        std::string cycle_error = run_sim(sim_config("stop_cycle", cycle_manifest, "5.0", "0.0", "10.0", 1), available_apps);
        int after_cycle_steps = counter_steps.exchange(0);
        std::string app_error = run_sim(sim_config("stop_app", app_manifest, "5.0", "0.0", "10.0", 1), available_apps);
        int after_app_steps = counter_steps.exchange(0);

        expect(cycle_error.empty() == true && after_cycle_steps == 3,
               "end_sim(AfterCycle) at the stopper's step 2 lets the rest of that cycle run, then stops");
        expect(app_error.empty() == true && after_app_steps == 2,
               "end_sim(AfterApp) stops before the next app in the same cycle steps");
    }
}

}
