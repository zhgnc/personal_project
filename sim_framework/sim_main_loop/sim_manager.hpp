#ifndef SIM_MANAGER_HPP
#define SIM_MANAGER_HPP

#include <array>
#include <memory>
#include <string>
#include <cstdint>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <mutex>
#include <limits>
#include <stdexcept>

#include "sim_structs.hpp"
#include "sim_single_run.hpp"
#include "app_runner.hpp"
#include "../config_parsing/connection_yaml.hpp"
#include "../apps/app_class_list.hpp"
#include "../utilities/yaml_parsing/yaml_utilities.hpp"

class SimManager {
public:
    // Builds every enabled app in the manifest named by the sim config's `app_manifest` key
    SimManager(const std::string& path_to_sim_config, const AppClassList& available_apps);

    void run();

private:
    void build_apps_from_manifest(const YAML::Node& config, const AppClassList& available_apps);
    void add_manifest_apps(const AppManifest& app_manifest, const AppClassList& available_apps, const std::string& manifest_path);
    void sort_apps_by_priority();
    void load_app_config_files();
    void add_app_connections(const AppConnections& app_connections, ErrorReport& disabled_app_report);
    bool app_is_disabled(const std::string& app_name) const;
    void validate_apps();
    void validate_rates();
    void validate_io(IoRegistry& io_registry);
    void validate_commands(CommandRegistry& command_registry);
    void validate_scripts(const CommandRegistry& command_registry, const IoRegistry& io_registry);
    void run_monte_carlo_batch();
    static bool compare_by_priority(const SimAppPrototype& app_A, const SimAppPrototype& app_B);
    void thread_job();
    SimRunStats execute_single_run(std::size_t run_number);
    void display_sorted_app_info();
    void record_run_stats(const SimRunStats& run_stats);
    void record_failed_run(std::size_t run_number, const std::string& message);
    void display_run_summary();
    void report_failed_runs();
    SimSingleRunConfig build_single_run_config(std::size_t run_number);

    // ---------------- App prototype storage ----------------
    std::array<SimAppPrototype, SimConfig::max_app_number> app_prototypes;

    std::size_t app_count;
    std::size_t num_threads;

    std::array<std::string, SimConfig::max_app_number> disabled_app_names;
    std::size_t disabled_app_count;
    std::mutex mutex;

    std::array<IoConfigSpec, SimConfig::max_connection_number> io_connection_specs;
    std::size_t io_connection_spec_count;

    // ---------------- Simulation config ----------------
    double start_time_sec;
    double stop_time_sec;
    double sim_rate_hz;
    std::size_t num_mc_runs;
    std::size_t current_run_number;
    uint64_t init_seed;

    std::string base_logging_file_name;
    std::string output_directory;

    bool print_hdf5_file_tree;
    bool print_file_attributes;
    bool print_app_io;
    bool print_app_cmds;

    uint8_t sim_stats_report_level;

    // ---------------- Batch summary statistics ----------------
    std::size_t completed_run_count;
    std::size_t reached_stop_time_count;
    std::size_t num_threads_used;

    double total_sim_time_sec;
    double total_run_wall_clock_sec;
    double parallel_wall_clock_sec;
    double sim_to_real_time_ratio_sum;

    double fastest_run_wall_clock_sec;
    double slowest_run_wall_clock_sec;
    std::size_t fastest_run_number;
    std::size_t slowest_run_number;

    std::array<std::string, SimConfig::max_app_number> early_stop_reports;
    std::size_t early_stop_report_count;

    std::array<std::string, SimConfig::max_app_number> failed_run_reports;
    std::size_t failed_run_report_count;
    std::size_t failed_run_count;
};

#endif
