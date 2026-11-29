#include "app_runner.hpp"

#include <sstream>
#include <stdexcept>

AppRunner::AppRunner(SimAppBase& app_to_run) {
    app         = &app_to_run;
    app_dt_usec = static_cast<uint64_t>(sec2usec * app_to_run.dt_sec());
}

void AppRunner::check_rates(double sim_rate_hz, const AppTlmSettings& tlm_settings) const {
    double app_rate_hz   = 1.0 / app->dt_sec();
    uint64_t sim_dt_usec = static_cast<uint64_t>((1.0 / sim_rate_hz) * sec2usec);

    throw_if_rate_does_not_fit("Rate", app_rate_hz, app_dt_usec, "the sim rate", sim_rate_hz, sim_dt_usec);

    bool recording_is_off = tlm_settings.level == AppTlmLevel::Off;

    if (recording_is_off == true) {
        return;
    }

    uint64_t tlm_dt_usec = static_cast<uint64_t>(sec2usec / tlm_settings.rate_hz);

    throw_if_rate_does_not_fit("tlm_rate_hz", tlm_settings.rate_hz, tlm_dt_usec, "its rate", app_rate_hz, app_dt_usec);
}

void AppRunner::initialize(SimControl& sim_ctrl) {
    app->configure_model(app->config_file(), sim_ctrl); // User defined code
}

// A rate depends on a slower base rate: the app on the sim, its recording on the app.
// It cannot be faster than the base, and its period has to land on the base's steps
void AppRunner::throw_if_rate_does_not_fit(const std::string& rate_label, 
                                           double rate_hz, 
                                           uint64_t dt_usec,
                                           const std::string& base_label, 
                                           double base_rate_hz, 
                                           uint64_t base_dt_usec) const {
    
    bool rate_is_faster_than_base       = dt_usec < base_dt_usec;
    bool period_is_not_whole_base_steps = dt_usec % base_dt_usec != 0;

    std::ostringstream message;
    message << app->name() << ": " << rate_label << " of " << rate_hz << " Hz ";

    if (rate_is_faster_than_base == true) {
        message << "is faster than " << base_label << " of " << base_rate_hz << " Hz";
        throw std::logic_error(message.str());
    }

    if (period_is_not_whole_base_steps == true) {
        message << "(period " << dt_usec << " usec) does not fit " << base_label << " of " << base_rate_hz
                << " Hz (period " << base_dt_usec << " usec). The period must be a whole multiple of "
                << base_dt_usec << " usec";
        throw std::logic_error(message.str());
    }
}

void AppRunner::attach_io(IoRegistry& registry, const AppIoInfo& plan) {
    io_registry = &registry;
    io_plan     = &plan;
}

void AppRunner::check_step(const uint64_t& sim_time_usec, SimControl& sim_ctrl) {
    bool time_to_step = sim_time_usec % app_dt_usec == 0;

    if (time_to_step == false) {
        return;
    }

    io_registry->copy_data(*io_plan);
    app->step(sim_ctrl); // User defined code
    io_registry->time_stamp_outputs(*io_plan, sim_time_usec);
}
