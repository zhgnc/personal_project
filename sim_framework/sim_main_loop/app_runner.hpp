#ifndef APP_RUNNER_HPP
#define APP_RUNNER_HPP

// Runs one app for SimSingleRun: checks its rates and config, configures it, wires its IO, and steps it on
// schedule. Function does not live in SimAppBase so users cannot call any of it.

#include <cstdint>
#include <string>

#include "../apps/sim_app_base.hpp"
#include "sim_port.hpp"

class AppRunner {
public:
    AppRunner() = default; 
    AppRunner(SimAppBase& app_to_run, double execution_rate_hz);

    void check_rates(double sim_rate_hz, const AppTlmSettings& tlm_settings) const;
    void check_config();
    void configure_app(uint64_t initial_seed, uint64_t run_number);
    void create_sim_control(const EndSimFunction& end_sim_func, Logger& logger);
    void initialize_app();
    void attach_io(IoRegistry& registry, const AppIoInfo& plan, SimPort& port);
    void check_step(const uint64_t& sim_time_usec);
    void teardown_app();

private:
    SimConfigValues sim_config_values(uint64_t run_number) const;

    void throw_if_rate_does_not_fit(const std::string& dependent_label,
                                    double dependent_rate_hz,
                                    uint64_t dependent_dt_usec,
                                    const std::string& driving_label,
                                    double driving_rate_hz,
                                    uint64_t driving_dt_usec) const;

    SimAppBase* app          = nullptr;
    double app_rate_hz       = 0.0;
    double app_dt_sec        = 0.0;
    uint64_t app_dt_usec     = 0;
    IoRegistry* io_registry  = nullptr;
    const AppIoInfo* io_plan = nullptr;
    SimPort* sim_port        = nullptr;
    uint64_t step_count      = 0;
    SimControl sim_ctrl;

    static constexpr double sec2usec = 1e6;
};

#endif
