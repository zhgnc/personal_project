// The attitude filter's sensor apps run on ports and log through the recorder
#include <gtest/gtest.h>

#include "projects/attitude_filter/sim_files/fake_dynamics_sim_app.hpp"
#include "projects/attitude_filter/sim_files/gyro_sim_app.hpp"
#include "projects/attitude_filter/sim_files/star_tracker_sim_app.hpp"
#include "sim_framework/data_logging/read_hdf5_data.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace sensor_apps_tests {

static std::string dir;

static void expect(bool condition, const char* what) {
    EXPECT_TRUE(condition) << what;
}

static std::string write_file(const std::string& name, const std::string& text) {
    std::string path = dir + "/" + name;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << text;
    return path;
}

TEST(SensorApps, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/sensor_apps";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    std::string manifest = write_file("cfg/app_manifest.yaml",
        "apps:\n"
        "  - { name: fake_dynamics_app, class: FakeDynamicsSimApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: debug, tlm_rate_hz: 5.0, config_file: " PROJECT_SOURCE_DIR "/projects/attitude_filter/config_files/fake_dynamics_config.yaml }\n"
        "  - { name: gyro_app,          class: GyroSimApp,         enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: debug, tlm_rate_hz: 1.0, config_file: " PROJECT_SOURCE_DIR "/projects/attitude_filter/config_files/gyro_config.yaml }\n"
        "  - { name: star_tracker_app,  class: StarTrackerSimApp,  enabled: true, priority: 3, execution_rate_hz: 1.0, tlm_level: required, tlm_rate_hz: 1.0, config_file: " PROJECT_SOURCE_DIR "/projects/attitude_filter/config_files/star_tracker_config.yaml }\n");
    std::filesystem::create_directories(dir + "/out");
    std::string sim_config = write_file("cfg/sim_config.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 20.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 2\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: true\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"sensors\"\nlogging_file_save_directory: \"" + dir + "/out\"\n"
        "app_manifest: \"" + manifest + "\"\n");

    AppClassList available_apps = {
        make_app_class_factory<FakeDynamicsSimApp>("FakeDynamicsSimApp"),
        make_app_class_factory<GyroSimApp>("GyroSimApp"),
        make_app_class_factory<StarTrackerSimApp>("StarTrackerSimApp"),
    };

    SimManager manager(sim_config, available_apps);
    manager.run();

    std::string file_path = dir + "/out/sensors_RUN_00001.hdf5";
    H5::H5File file(file_path, H5F_ACC_RDONLY);

    expect(file.nameExists("/fake_dynamics_app/q_j2000_to_body_true") == true &&
           file.nameExists("/fake_dynamics_app/body_rates") == true &&
           file.nameExists("/fake_dynamics_app/rot_vec_attitude") == true,
           "fake dynamics records its truth outputs, plus its debug output at tlm_level debug");
    expect(file.nameExists("/gyro_app/measured_delta_angles") == true &&
           file.nameExists("/gyro_app/measurement_valid") == true &&
           file.nameExists("/gyro_app/rate_biases") == true &&
           file.nameExists("/gyro_app/seed") == true,
           "the gyro records its measurements and its debug outputs");
    expect(file.nameExists("/star_tracker_app/q_j2000_to_star_tracker_meas") == true &&
           file.nameExists("/star_tracker_app/measurement_error_rad") == false,
           "the star tracker at tlm_level required records tlm ports only");
    expect(file.nameExists("/gyro_app/q_j2000_to_body_true") == false &&
           file.nameExists("/star_tracker_app/body_rates_true_rps") == false,
           "the apps' subscribed inputs are not recorded");
    file.close();

    std::vector<double> gyro_times = read_hdf5_dataset<double>(file_path, "/gyro_app/measurement_time");
    std::vector<double> star_times = read_hdf5_dataset<double>(file_path, "/star_tracker_app/measurement_time");
    bool gyro_times_right = gyro_times.size() == 21 && gyro_times[0] == 0.0 && gyro_times[20] == 20.0;
    bool star_times_right = star_times.size() == 21 && star_times[5] == 5.0;
    expect(gyro_times_right == true && star_times_right == true,
           "both sensors step on schedule and are sampled at 1 Hz over 20 s (21 samples, times 0..20)");

    // The truth attitude rotates, so the sensors only see it change if the
    // connections carry the fake dynamics output into their inputs
    std::vector<vector<double, 3>> deltas = read_hdf5_dataset<vector<double, 3>>(file_path, "/gyro_app/measured_delta_angles");
    // read_hdf5_dataset counts 21 x 3 as 63 entries; only the first 21 are real samples
    double largest_delta = 0.0;
    for (std::size_t i = 0; i < 21 && i < deltas.size(); i++) {
        for (std::size_t k = 0; k < 3; k++) {
            largest_delta = std::fmax(largest_delta, std::fabs(deltas[i](k)));
        }
    }
    expect(deltas.size() >= 21 && largest_delta > 1e-4,
           "the gyro measures the rotating truth attitude through its connection");
    std::printf("      largest gyro delta angle component: %g rad\n", largest_delta);

    std::vector<uint64_t> seeds_run_1 = read_hdf5_dataset<uint64_t>(file_path, "/gyro_app/seed");
    std::vector<uint64_t> seeds_run_2 = read_hdf5_dataset<uint64_t>(dir + "/out/sensors_RUN_00002.hdf5", "/gyro_app/seed");
    expect(seeds_run_1.empty() == false && seeds_run_2.empty() == false && seeds_run_1[0] != seeds_run_2[0],
           "each Monte Carlo run gets its own gyro seed");

}

}
