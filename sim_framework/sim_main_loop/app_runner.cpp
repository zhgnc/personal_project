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

// Runs configure_model() on the prototype before the threads start, so every config
// problem is reported up front
void AppRunner::check_config(uint64_t max_seeds_per_app) {
    AppConfigReader config_reader(app->name(), app->config_file(), nullptr);
    ConfigDeclarations declare(config_reader, 0, max_seeds_per_app);

    // A bad value is recorded rather than thrown so the whole file is reported at once,
    // which means the app's code keeps running with a member that was never filled. If
    // the app's own checks then throw (e.g. a missing period left at 0 fails "period
    // must be positive"), the catch reports the recorded config errors instead, since
    // they are the real cause. With no config errors, the app's exception is rethrown
    try {
        app->configure_model(declare); // User defined code
    } catch (...) {
        config_reader.throw_if_errors();
        throw;
    }

    config_reader.check_unread_keys();
    config_reader.throw_if_errors();
}

// The config was checked before the threads started, so this run's read cannot fail.
// Slot 0 of the app's seed slice seeds its dispersions, in the order it reads them
void AppRunner::configure_app(uint64_t run_seed_start, uint64_t max_seeds_per_app) {
    uint64_t app_seed_start = run_seed_start + static_cast<uint64_t>(app->priority() - 1) * max_seeds_per_app;

    RandomStream dispersion_stream(app_seed_start);
    AppConfigReader config_reader(app->name(), app->config_file(), &dispersion_stream);
    ConfigDeclarations declare(config_reader, app_seed_start, max_seeds_per_app);

    app->configure_model(declare); // User defined code
}

// Inputs are copied in first, so the app starts from what the apps before it set up
void AppRunner::initialize_app(SimControl& sim_ctrl) {
    io_registry->copy_data(*io_plan);
    app->initialize(sim_ctrl); // User defined code
}

// Function to check that the dependent rate is less than or equal to the driving rate 
// and if it is slower its period must land on the driving rates steps
void AppRunner::throw_if_rate_does_not_fit(const std::string& dependent_label,
                                           double dependent_rate_hz,
                                           uint64_t dependent_dt_usec,
                                           const std::string& driving_label,
                                           double driving_rate_hz,
                                           uint64_t driving_dt_usec) const {

    bool dependent_is_faster_than_driving  = dependent_dt_usec < driving_dt_usec;
    bool period_is_not_whole_driving_steps = dependent_dt_usec % driving_dt_usec != 0;

    std::ostringstream message;
    message << app->name() << ": " << dependent_label << " of " << dependent_rate_hz << " Hz ";

    if (dependent_is_faster_than_driving == true) {
        message << "is faster than " << driving_label << " of " << driving_rate_hz << " Hz";
        throw std::logic_error(message.str());
    }

    if (period_is_not_whole_driving_steps == true) {
        message << "(period " << dependent_dt_usec << " usec) does not fit " << driving_label << " of "
                << driving_rate_hz << " Hz (period " << driving_dt_usec << " usec). The period must be a whole "
                << "multiple of " << driving_dt_usec << " usec";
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
