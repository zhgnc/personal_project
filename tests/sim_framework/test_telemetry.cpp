// The telemetry recorder: tlm levels, rates, groups, and the HDF5 it writes
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"
#include "sim_framework/data_logging/read_hdf5_data.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace telemetry_tests {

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

class Publisher : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double value       = 0.0;
    double debug_value = 0.0;
    int steps          = 0;
    void configure_model(ConfigDeclarations&) override {}
    void initialize(SimControl& sim_ctrl) override {
        sim_ctrl.write_attribute("gain", 2.5);
        sim_ctrl.write_attribute("offset", 7.0);
        sim_ctrl.write_attribute("units_scale", 1.0);
        sim_ctrl.write_attribute("units_scale", 3.0);
    }
    void declare_io(IoDeclarations& io) override {
        io.tlm("value", value);
        io.tlm_debug("debug_value", debug_value);
    }
    void declare_commands(CommandDeclarations&) override {}
    void step(SimControl&) override { steps++; value = steps; debug_value = -steps; }
    void teardown(SimControl&) override {}
};

class Subscriber : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double value = 0.0;
    double seen  = 0.0;
    bool flag    = false;
    void configure_model(ConfigDeclarations&) override {}
    void initialize(SimControl&) override {}
    void declare_io(IoDeclarations& io) override {
        io.sub("value", value);
        io.tlm_debug("seen", seen);
        io.tlm("flag", flag);
    }
    void declare_commands(CommandDeclarations&) override {}
    void step(SimControl&) override { seen = value; flag = true; }
    void teardown(SimControl&) override {}
};

class Spare : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double value = 0.0;
    void configure_model(ConfigDeclarations&) override {}
    void initialize(SimControl&) override {}
    void declare_io(IoDeclarations& io) override { io.tlm("value", value); }
    void declare_commands(CommandDeclarations&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

// Types the original fixed-list recorder could not store
class VectorApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    vector<double, 6> six{};
    quat<double> attitude{};
    void configure_model(ConfigDeclarations&) override {}
    void initialize(SimControl&) override {}
    void declare_io(IoDeclarations& io) override {
        io.tlm("six", six);
        io.tlm("attitude", attitude);
    }
    void declare_commands(CommandDeclarations&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

static std::string sim_config(const std::string& name, const std::string& manifest_path) {
    std::filesystem::create_directories(dir + "/" + name + "_out");
    return write_file(name + "_sim.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 2.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 1\nnumber_of_threads: 1\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest_path + "\"\n");
}

static std::string entry(const char* name, const char* cls, const char* priority, const char* rate,
                         const char* tlm_level, const char* tlm_rate, const char* config) {
    return std::string("  - { name: ") + name + ", class: " + cls + ", enabled: true, priority: " + priority +
           ", execution_rate_hz: " + rate + ", tlm_level: " + tlm_level + ", tlm_rate_hz: " + tlm_rate + ", config_file: " + config + " }\n";
}

static std::string run_error(const std::string& name, const std::string& manifest_text, const AppClassList& apps) {
    std::string manifest = write_file(name + "/manifest.yaml", manifest_text);
    std::string message;
    try {
        SimManager manager(sim_config(name, manifest), apps);
        manager.run();
    } catch (const std::exception& error) {
        message = error.what();
    }
    return message;
}

TEST(Telemetry, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/telemetry";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    AppClassList available_apps = {
        make_app_class_factory<Publisher>("Publisher"),
        make_app_class_factory<Subscriber>("Subscriber"),
        make_app_class_factory<Spare>("Spare"),
        make_app_class_factory<VectorApp>("VectorApp"),
    };

    // ---- a full run, then read back the HDF5 file ----
    {
        write_file("e2e/empty.yaml", "input_mapping: []\napp_config: {}\n");
        write_file("e2e/sub.yaml", "input_mapping:\n  - { input_port_name: value, from_app_name: pub, from_port_name: value }\napp_config: {}\n");
        std::string manifest = write_file("e2e/manifest.yaml", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "5.0", "required", "1.0", "empty.yaml") +
            entry("sub", "Subscriber", "2", "1.0", "debug", "1.0", "sub.yaml") +
            entry("spare", "Spare", "3", "5.0", "off", "3.0", "empty.yaml") +
            entry("vec", "VectorApp", "4", "5.0", "required", "5.0", "empty.yaml"));

        SimManager manager(sim_config("e2e", manifest), available_apps);
        manager.run();

        std::string file_path = dir + "/e2e_out/e2e_RUN_00001.hdf5";
        H5::H5File file(file_path, H5F_ACC_RDONLY);

        expect(file.nameExists("/pub/value") == true && file.nameExists("/pub/debug_value") == false,
               "required level records tlm ports but not tlm_debug ports");
        expect(file.nameExists("/sub/seen") == true && file.nameExists("/sub/flag") == true,
               "debug level records tlm and tlm_debug ports");
        expect(file.nameExists("/sub/value") == false, "inputs are never recorded");
        expect(file.nameExists("/spare") == false, "an app at tlm_level off gets no group (its 3 Hz rate is not checked)");
        expect(file.nameExists("/vec/six") == true && file.nameExists("/vec/attitude") == true,
               "vector<double, 6> and quat<double> record with no type list");
        expect(file.nameExists("/sim/current_sim_time_sec") == true, "the sim's own datasets are still written");
        file.close();

        std::vector<double> values = read_hdf5_dataset<double>(file_path, "/pub/value");
        bool values_are_right = values.size() == 3 && values[0] == 1.0 && values[1] == 6.0 && values[2] == 11.0;
        expect(values_are_right, "recorded values are sampled at tlm_rate_hz (1 Hz of a 5 Hz app: 1, 6, 11)");
        std::printf("      /pub/value = [");
        for (std::size_t i = 0; i < values.size(); i++) { std::printf("%s%g", i == 0 ? "" : ", ", values[i]); }
        std::printf("]\n");

        double gain = read_hdf5_attribute<double>(file_path, "/pub", "gain");
        double rate = read_hdf5_attribute<double>(file_path, "/pub/value", "Logging Rate Hz");
        expect(gain == 2.5, "an attribute written in configure_model() lands on the app's group");

        double offset      = read_hdf5_attribute<double>(file_path, "/pub", "offset");
        double units_scale = read_hdf5_attribute<double>(file_path, "/pub", "units_scale");
        H5::H5File reopened(file_path, H5F_ACC_RDONLY);
        bool datasets_kept = reopened.nameExists("/pub/value") == true;
        reopened.close();
        expect(gain == 2.5 && offset == 7.0 && datasets_kept == true,
               "several attributes on one group all survive, and the recorder's datasets join the same group");
        expect(units_scale == 3.0, "writing the same attribute name twice keeps the second value");
        expect(rate == 1.0, "each dataset is tagged with its recording rate");
    }

    // ---- manifest and rate errors ----
    {
        std::string level = run_error("bad_level", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "5.0", "loud", "1.0", "empty.yaml"), available_apps);
        expect(contains(level, "Line 2: Value 'loud' of key 'tlm_level' must be off, required, or debug"),
               "an unknown tlm_level lists the valid levels");
    }
    {
        std::string rate = run_error("zero_rate", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "5.0", "required", "0.0", "empty.yaml"), available_apps);
        expect(contains(rate, "tlm_rate_hz") && contains(rate, "greater than zero"), "a zero tlm_rate_hz is rejected");
    }
    {
        std::string missing = run_error("missing_key", "apps:\n"
            "  - { name: pub, class: Publisher, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_rate_hz: 1.0, config_file: e.yaml }\n",
            available_apps);
        expect(contains(missing, "Entry is missing required key 'tlm_level'"), "tlm_level is a required key");
    }
    {
        write_file("not_whole/empty.yaml", "input_mapping: []\napp_config: {}\n");
        std::string not_whole = run_error("not_whole", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "5.0", "required", "3.0", "empty.yaml"), available_apps);
        expect(contains(not_whole, "pub: tlm_rate_hz of 3 Hz (period 333333 usec) does not fit its execution_rate_hz of 5 Hz"),
               "a tlm_rate_hz that is not a whole number of app steps is rejected before the threads start");
    }
    {
        write_file("too_fast/empty.yaml", "input_mapping: []\napp_config: {}\n");
        std::string too_fast = run_error("too_fast", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "5.0", "required", "10.0", "empty.yaml"), available_apps);
        expect(contains(too_fast, "pub: tlm_rate_hz of 10 Hz is faster than its execution_rate_hz of 5 Hz"),
               "a tlm_rate_hz faster than the app is rejected");
    }
    {
        // 1 Hz is a whole number of 5 Hz sim steps but not of 2.5 Hz app steps
        write_file("between_steps/empty.yaml", "input_mapping: []\napp_config: {}\n");
        std::string between_steps = run_error("between_steps", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "2.5", "required", "1.0", "empty.yaml"), available_apps);
        expect(contains(between_steps, "pub: tlm_rate_hz of 1 Hz (period 1000000 usec) does not fit its execution_rate_hz of 2.5 Hz "
                                       "(period 400000 usec). The period must be a whole multiple of 400000 usec"),
               "a tlm_rate_hz that fits the sim but lands between the app's steps is rejected");
        std::printf("      %s\n", between_steps.c_str());
    }
    {
        write_file("on_app_steps/empty.yaml", "input_mapping: []\napp_config: {}\n");
        std::string on_app_steps = run_error("on_app_steps", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "2.5", "required", "1.25", "empty.yaml"), available_apps);
        expect(on_app_steps.empty() == true, "a tlm_rate_hz that lands on every other app step runs cleanly");
    }
    {
        write_file("app_fast/empty.yaml", "input_mapping: []\napp_config: {}\n");
        std::string app_fast = run_error("app_fast", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "10.0", "off", "1.0", "empty.yaml"), available_apps);
        write_file("app_misfit/empty.yaml", "input_mapping: []\napp_config: {}\n");
        std::string app_misfit = run_error("app_misfit", std::string("apps:\n") +
            entry("pub", "Publisher", "1", "3.0", "off", "1.0", "empty.yaml"), available_apps);
        expect(contains(app_fast, "pub: execution_rate_hz of 10 Hz is faster than the sim rate of 5 Hz") &&
               contains(app_misfit, "pub: execution_rate_hz of 3 Hz (period 333333 usec) does not fit the sim rate of 5 Hz "
                                    "(period 200000 usec). The period must be a whole multiple of 200000 usec"),
               "the same check rejects an app rate that is faster than, or does not fit, the sim rate");
        std::printf("      %s\n", app_misfit.c_str());
    }

}

}
