#ifndef APP_RUNNER_HPP
#define APP_RUNNER_HPP

// Runs one app for SimSingleRun: checks its rates and config, configures it, wires its IO, and steps it on
// schedule. Function does not live in SimAppBase so users cannot call any of it.

#include <cstdint>
#include <string>

#include "../apps/sim_app_base.hpp"

class AppRunner {
public:
    AppRunner() = default; 
    explicit AppRunner(SimAppBase& app_to_run);

    void check_rates(double sim_rate_hz, const AppTlmSettings& tlm_settings) const;
    void check_config(uint64_t max_seeds_per_app);
    void configure_app(uint64_t run_seed_start, uint64_t max_seeds_per_app);
    void initialize_app(SimControl& sim_ctrl);
    void attach_io(IoRegistry& registry, const AppIoInfo& plan);
    void check_step(const uint64_t& sim_time_usec, SimControl& sim_ctrl);

private:
    void throw_if_rate_does_not_fit(const std::string& dependent_label,
                                    double dependent_rate_hz,
                                    uint64_t dependent_dt_usec,
                                    const std::string& driving_label,
                                    double driving_rate_hz,
                                    uint64_t driving_dt_usec) const;

    SimAppBase* app          = nullptr;
    uint64_t app_dt_usec     = 0;
    IoRegistry* io_registry  = nullptr;
    const AppIoInfo* io_plan = nullptr;

    static constexpr double sec2usec = 1e6;
};

#endif
