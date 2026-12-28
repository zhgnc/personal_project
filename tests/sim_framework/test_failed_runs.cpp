// A run that throws is reported, and the other runs still finish
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"
#include "sim_framework/data_logging/read_hdf5_data.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string>

namespace failed_run_tests {

static bool contains(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

// Fails at its own step 3 in the way its config names, in every run from first_bad_run to last_bad_run
class FailingApp : public SimAppBase {
public:
    FailingApp(const std::string& name, int priority, const std::string& config_file) : SimAppBase(name, priority, config_file) {}
    int run           = 0;
    int first_bad_run = 0;
    int last_bad_run  = 0;
    int failure       = 0;
    int steps         = 0;
    double value      = 0.0;
    void configure_model(ConfigDeclarations& config) override {
        config.map("run",           run);
        config.map("first_bad_run", first_bad_run);
        config.map("last_bad_run",  last_bad_run);
        config.map("failure",       failure);
    }
    void declare_io(IoDeclarations& io) override { io.tlm("value", value); }
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {
        steps++;
        value = steps;

        if (steps != 3 || run < first_bad_run || run > last_bad_run) { return; }
        if (failure == 0) { throw std::runtime_error("the gyro is upside down"); }
        if (failure == 1) { throw H5::FileIException("H5Dwrite", "disk is full"); }
        throw 5;
    }
    void teardown(SimControl&) override {}
};

struct SimResult {
    std::string error;
    std::string console;
    std::string output_dir;
};

static SimResult run_sim(const std::string& name, int runs, int first_bad_run, int last_bad_run, int failure) {
    std::string dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/failed_runs/" + name;
    SimResult result;
    result.output_dir = dir + "/out";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(result.output_dir);

    std::ofstream(dir + "/app.yaml") << "input_mapping: []\napp_config:\n  run: sim.run_number\n"
        "  first_bad_run: " << first_bad_run << "\n  last_bad_run: " << last_bad_run << "\n  failure: " << failure << "\n";
    std::ofstream(dir + "/manifest.yaml") << "apps:\n  - { name: app, class: FailingApp, enabled: true, priority: 1, "
        "execution_rate_hz: 5.0, tlm_level: debug, tlm_rate_hz: 5.0, config_file: app.yaml }\n";
    std::ofstream(dir + "/sim.yaml") <<
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 2.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: " << runs << "\nnumber_of_threads: 3\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"batch\"\nlogging_file_save_directory: \"" << result.output_dir << "\"\n"
        "app_manifest: \"" << dir << "/manifest.yaml\"\n";

    AppClassList available_apps = { make_app_class_factory<FailingApp>("FailingApp") };

    testing::internal::CaptureStdout();
    try {
        SimManager manager(dir + "/sim.yaml", available_apps);
        manager.run();
    } catch (const std::exception& error) {
        result.error = error.what();
    }
    result.console = testing::internal::GetCapturedStdout();

    return result;
}

static std::size_t logged_rows(const SimResult& result, int run) {
    return read_hdf5_dataset<double>(result.output_dir + std::format("/batch_RUN_{:05}.hdf5", run), "/app/value").size();
}

TEST(FailedRuns, OtherRunsStillFinish) {
    SimResult result = run_sim("one_of_eight", 8, 3, 3, 0);

    EXPECT_EQ(result.error, "[SimManager] 1 of 8 run(s) failed. First failure: Run #3 failed: the gyro is upside down");
    EXPECT_TRUE(contains(result.console, "[SimManager] 1 of 8 run(s) FAILED\n  |- Run #3 failed: the gyro is upside down\n")) << result.console;

    for (int run = 1; run <= 8; run++) {
        std::size_t rows = logged_rows(result, run);

        if (run == 3) {
            EXPECT_EQ(rows, 2u) << "the failed run keeps what it logged before it failed";
        } else {
            EXPECT_EQ(rows, 11u) << "run " << run;
        }
    }
}

TEST(FailedRuns, ExceptionsThatAreNotStdExceptions) {
    SimResult hdf5_result = run_sim("hdf5_error", 3, 1, 1, 1);
    EXPECT_TRUE(contains(hdf5_result.error, "Run #1 failed: HDF5 error in H5Dwrite: disk is full")) << hdf5_result.error;
    EXPECT_EQ(logged_rows(hdf5_result, 3), 11u);

    SimResult other_result = run_sim("unknown_error", 3, 1, 1, 2);
    EXPECT_TRUE(contains(other_result.error, "Run #1 failed: Unknown exception")) << other_result.error;
    EXPECT_EQ(logged_rows(other_result, 3), 11u);
}

// More failures than are stored, and no run to summarize
TEST(FailedRuns, EveryRunFails) {
    SimResult result = run_sim("all", 60, 1, 60, 0);

    EXPECT_TRUE(contains(result.error, "60 of 60 run(s) failed")) << result.error;
    EXPECT_TRUE(contains(result.console, "no runs were completed")) << result.console;
    EXPECT_TRUE(contains(result.console, "(only the first 50 failed-run reports are stored)")) << result.console;
}

TEST(FailedRuns, NothingIsReportedWhenEveryRunFinishes) {
    SimResult result = run_sim("none", 3, 0, 0, 0);

    EXPECT_EQ(result.error, "");
    EXPECT_FALSE(contains(result.console, "FAILED")) << result.console;
}

}
