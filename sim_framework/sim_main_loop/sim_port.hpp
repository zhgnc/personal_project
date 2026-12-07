#ifndef SIM_PORT_HPP
#define SIM_PORT_HPP

// The sim's own values, published as the outputs of a built-in app named `sim`. An app
// reads them like any other output by listing them in its input_mapping:
//
//   - { input_port_name: current_time_sec, from_app_name: sim, from_port_name: sim_time_sec }

#include <cstdint>

#include "../messaging/io_registry.hpp"

struct SimPort {
    double   sim_time_sec         = 0.0;
    uint64_t sim_time_usec        = 0;
    double   sim_elapsed_time_sec = 0.0; // sim_time_sec - sim_start_time_sec
    uint64_t sim_step_count       = 0;
    uint64_t app_step_count       = 0; // Each AppRunner writes its own app's count here before copying its inputs

    void declare(IoRegistry& registry);

    static constexpr const char* app_name = "sim";
};

#endif
