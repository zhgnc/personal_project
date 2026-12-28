#ifndef SIM_CONFIG_HPP
#define SIM_CONFIG_HPP

#include <cstddef>
#include <string>

// Every fixed-capacity limit in the sim framework lives here. The framework
// uses `std::array` + a count member variable instead of `std::vector` so no
// container allocates during a run and these constants are the capacities
// of those arrays. The values are arbitrary and safe to raise and if the
// capacity is exceeded the result is a startup error that names the constant
// to increase (see `capacity_message()`).
//
// This header sits at the framework root rather than inside a folder because
// every part of the framework depends on it
struct SimConfig {
    static constexpr std::size_t max_app_number    = 50; // Apps in one simulation, counting Lua scripts and the built-in `sim` app
    static constexpr std::size_t max_thread_number = 32; // Monte Carlo worker threads

    static constexpr std::size_t max_port_number           = 512; // Declared ports per run, all apps
    static constexpr std::size_t max_connection_number     = 256; // Input connections per run, all apps
    static constexpr std::size_t max_app_input_number      = 64;  // Subscribed inputs for one app
    static constexpr std::size_t max_app_output_number     = 64;  // Published ports for one app
    static constexpr std::size_t max_app_config_key_number = 64;  // app_config values one app reads
    static constexpr std::size_t max_config_value_elements = 64;  // Elements in one app_config value (e.g. an 8x8 matrix)
    static constexpr std::size_t max_wiring_report_number  = 64;  // Stored errors per report

    static constexpr std::size_t max_cmds_for_all_apps = 128; // Defined commands per run, all apps
    static constexpr std::size_t max_cmd_name_length   = 128; // Characters in 'app_name.command_name'

    static constexpr std::size_t max_files_per_script     = 64;         // A Lua script and the files it loads with require()
    static constexpr int max_script_instructions_per_step = 10'000'000; // More than this without a wait() is an endless loop

    static std::string capacity_message(const std::string& what_exceeded_limit, const char* limit_name, std::size_t limit_value) {
        return what_exceeded_limit + " exceeds SimConfig::" + limit_name + " (" + std::to_string(limit_value) +
               ")!!!\n Increase the limit in sim_config.hpp!!!";
    }
};

#endif
