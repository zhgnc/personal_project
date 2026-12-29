// The sim's time, and which steps each app and its telemetry run on, at rates whose steps are not a whole
// number of microseconds

#include "sim_framework/sim_includes.hpp"
#include "sim_framework/data_logging/read_hdf5_data.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace sim_clock_tests {

class ClockApp : public SimAppBase {
public:
    ClockApp(const std::string& name, int priority, const std::string& config_file) : SimAppBase(name, priority, config_file) {}
    double time_sec      = 0.0;
    double step_time_sec = 0.0;
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override {
        io.sub("time_sec", time_sec);
        io.tlm("step_time_sec", step_time_sec);
    }
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override { step_time_sec = time_sec; }
    void teardown(SimControl&) override {}
};

struct Rates {
    double sim_hz;
    double app_hz;
    double tlm_hz;
};

struct SimResult {
    std::string error;
    std::string file;
};

// Steps cut to whole microseconds take 7 minutes at 60 Hz to fall far enough behind for the sim to run an extra step
static constexpr double run_time_sec = 600.0;

static SimResult run_sim(const Rates& rates, double start_time_sec = 0.0) {
    std::string folder = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/sim_clock/" + testing::UnitTest::GetInstance()->current_test_info()->name();
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder + "/out");

    std::ofstream(folder + "/app.yaml") << "input_mapping:\n  - { input_port_name: time_sec, from_app_name: sim, from_port_name: sim_time_sec }\napp_config: {}\n";
    std::ofstream(folder + "/manifest.yaml") << "apps:\n  - { name: app, class: ClockApp, enabled: true, priority: 1, execution_rate_hz: " << rates.app_hz
        << ", tlm_level: required, tlm_rate_hz: " << rates.tlm_hz << ", config_file: app.yaml }\n";
    std::ofstream(folder + "/sim.yaml") <<
        "sim_start_time_sec: " << start_time_sec << "\nsim_stop_time_sec: " << start_time_sec + run_time_sec << "\nsimulation_rate_hz: " << rates.sim_hz << "\n"
        "number_of_monte_carlo_runs: 1\nnumber_of_threads: 1\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"clock\"\nlogging_file_save_directory: \"" << folder << "/out\"\n"
        "app_manifest: \"" << folder << "/manifest.yaml\"\n";

    AppClassList available_apps = { make_app_class_factory<ClockApp>("ClockApp") };
    SimResult result;
    result.file = folder + "/out/clock_RUN_00001.hdf5";

    testing::internal::CaptureStdout();
    try {
        SimManager manager(folder + "/sim.yaml", available_apps);
        manager.run();
    } catch (const std::exception& error) {
        result.error = error.what();
    }
    testing::internal::GetCapturedStdout();

    return result;
}

TEST(SimClock, TimeNeverFallsBehind) {
    for (double rate : {3.0, 5.0, 7.0, 11.0, 13.0, 60.0}) {
        for (double start : {0.0, 0.1, 10.0}) {
            SimResult result = run_sim({rate, rate, rate}, start);
            ASSERT_EQ(result.error, "") << rate << " Hz";

            std::vector<double> seconds        = read_hdf5_dataset<double>(result.file, "/sim/current_sim_time_sec");
            std::vector<uint64_t> microseconds = read_hdf5_dataset<uint64_t>(result.file, "/sim/current_sim_time_usec");

            ASSERT_EQ(seconds.size(), static_cast<std::size_t>(run_time_sec * rate) + 1) << rate << " Hz from " << start << ": the last step is at the stop time";

            for (std::size_t i = 0; i < seconds.size(); i++) {
                ASSERT_DOUBLE_EQ(seconds[i], start + static_cast<double>(i) / rate) << rate << " Hz, step " << i;
                ASSERT_NEAR(static_cast<double>(microseconds[i]), seconds[i] * 1e6, 0.51) << rate << " Hz, step " << i;
            }

            EXPECT_EQ(read_hdf5_dataset<double>(result.file, "/app/step_time_sec"), seconds) << "the app steps on every sim step";
        }
    }
}

TEST(SimClock, SlowerAppsAndTelemetryLandOnTheirSteps) {
    std::vector<Rates> all_rates = {{21, 7, 7}, {21, 3, 1}, {33, 11, 11}, {33, 3, 1}, {77, 11, 1}, {60, 20, 0.5}, {7, 3.5, 3.5}, {100, 33.3333, 33.3333}};

    for (const Rates& rates : all_rates) {
        SimResult result = run_sim(rates, 0.1);
        ASSERT_EQ(result.error, "") << rates.sim_hz << " / " << rates.app_hz << " / " << rates.tlm_hz;

        std::vector<double> times = read_hdf5_dataset<double>(result.file, "/app/step_time_sec");
        double sim_steps_per_log  = std::round(rates.sim_hz / rates.tlm_hz);

        ASSERT_EQ(times.size(), static_cast<std::size_t>(run_time_sec * rates.sim_hz / sim_steps_per_log) + 1) << rates.sim_hz << " / " << rates.app_hz;

        for (std::size_t i = 0; i < times.size(); i++) {
            ASSERT_DOUBLE_EQ(times[i], 0.1 + static_cast<double>(i) * sim_steps_per_log / rates.sim_hz) << rates.sim_hz << " / " << rates.app_hz;
        }
    }
}

TEST(SimClock, RatesThatDoNotFitAreRejected) {
    EXPECT_EQ(run_sim({60, 45, 45}).error, "app: execution_rate_hz of 45 Hz does not fit the sim rate of 60 Hz, because 60 / 45 is not a whole number");
    EXPECT_EQ(run_sim({60, 30, 20}).error, "app: tlm_rate_hz of 20 Hz does not fit its execution_rate_hz of 30 Hz, because 30 / 20 is not a whole number");
    EXPECT_EQ(run_sim({60, 61, 61}).error, "app: execution_rate_hz of 61 Hz is faster than the sim rate of 60 Hz");
}

// 0.027778 Hz is once every 36 seconds, rounded. At 2000 Hz it would log a step early and miss the app's newest value
TEST(SimClock, TelemetryNeverLogsBetweenAppSteps) {
    EXPECT_EQ(run_sim({2000, 1, 0.027778}).error, "app: tlm_rate_hz of 0.027778 Hz would log every 71999 sim steps, but the app steps every 2000. "
                                                  "Write the rates with more decimal places");

    for (const Rates& rates : std::vector<Rates>{{2000, 1, 0.0277778}, {1000, 1, 0.027778}}) {
        SimResult result = run_sim(rates);
        ASSERT_EQ(result.error, "") << rates.sim_hz << " Hz";

        std::vector<double> times = read_hdf5_dataset<double>(result.file, "/app/step_time_sec");
        ASSERT_EQ(times.size(), 17u) << rates.sim_hz << " Hz";

        for (std::size_t i = 0; i < times.size(); i++) {
            EXPECT_DOUBLE_EQ(times[i], 36.0 * static_cast<double>(i)) << rates.sim_hz << " Hz";
        }
    }
}

}
