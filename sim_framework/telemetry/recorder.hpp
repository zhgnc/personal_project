#ifndef RECORDER_HPP
#define RECORDER_HPP

// Records app outputs to HDF5 with no logging code in the apps: one group per
// app, one dataset per port, named exactly as declared in declare_io(). Each
// app's tlm_level picks the ports and its tlm_rate_hz sets how often they are
// sampled. Each group's attributes hold the app's class, execution_rate_hz,
// tlm_level, and tlm_rate_hz from the manifest
//
//   off       no group
//   required  tlm ports
//   debug     tlm and tlm_debug ports

#include <array>
#include <cstddef>
#include <string>

#include "../messaging/io_registry.hpp"
#include "../data_logging/logger.hpp"
#include "../sim_config.hpp"

class Recorder {
public:
    // Reads the resolved port records, so it runs after the wiring resolves.
    // `tlm_settings` is in the order the apps were added to the registry
    static void configure(Logger& logger, const IoRegistry& io_registry,
                          const std::array<AppTlmSettings, SimConfig::max_app_number>& tlm_settings);

private:
    static void add_app_group(Logger& logger, const std::string& group_path, const AppTlmSettings& settings);
    static bool should_record(const PortRecord& record, const AppTlmSettings& settings);
};

#endif
