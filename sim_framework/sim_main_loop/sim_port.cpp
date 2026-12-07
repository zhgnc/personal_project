#include "sim_port.hpp"

void SimPort::declare(IoRegistry& registry) {
    registry.add_app(app_name);

    registry.tlm("sim_elapsed_time_sec",  sim_elapsed_time_sec);
    registry.tlm("sim_elapsed_time_usec", sim_elapsed_time_usec);
    registry.tlm("sim_step_count",        sim_step_count);
    registry.tlm("app_step_count",        app_step_count);
}
