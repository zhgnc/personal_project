#include "app_runner.hpp"

#include <cmath>
#include <sstream>
#include <stdexcept>

AppRunner::AppRunner(AppBase& app_to_run, double execution_rate_hz, double simulation_rate_hz) {
    app                    = &app_to_run;
    app_rate_hz            = execution_rate_hz;
    app_dt_sec             = 1.0 / execution_rate_hz;
    sim_rate_hz            = simulation_rate_hz;
    sim_steps_per_app_step = static_cast<uint64_t>(std::llround(sim_rate_hz / app_rate_hz));
}

void AppRunner::check_rates(const AppTlmSettings& tlm_settings) const {
    throw_if_rate_does_not_fit("execution_rate_hz", app_rate_hz, "the sim rate", sim_rate_hz);

    bool recording_is_off = tlm_settings.level == AppTlmLevel::Off;

    if (recording_is_off == true) {
        return;
    }

    throw_if_rate_does_not_fit("tlm_rate_hz", tlm_settings.rate_hz, "its execution_rate_hz", app_rate_hz);

    // A rate rounded to a few decimals can pass both checks and still log just before the app steps
    uint64_t sim_steps_per_log = static_cast<uint64_t>(std::llround(sim_rate_hz / tlm_settings.rate_hz));

    if (sim_steps_per_log % sim_steps_per_app_step != 0) {
        std::ostringstream message;
        message << app->name() << ": tlm_rate_hz of " << tlm_settings.rate_hz << " Hz would log every " << sim_steps_per_log
                << " sim steps, but the app steps every " << sim_steps_per_app_step << ". Write the rates with more decimal places";
        throw std::logic_error(message.str());
    }
}

// Runs configure_model() on the prototype before the threads start, so every config
// problem is reported up front
void AppRunner::check_config() {
    AppConfigReader config_reader(app->name(), app->config_file(), nullptr, sim_config_values(0));
    ConfigDeclarations config(config_reader, 0, 0, app->priority());

    // A bad value is recorded rather than thrown so the whole file is reported at once,
    // which means the app's code keeps running with a member that was never filled. If
    // the app's own checks then throw (e.g. a missing period left at 0 fails "period
    // must be positive"), the catch reports the recorded config errors instead, since
    // they are the real cause. With no config errors, the app's exception is rethrown
    try {
        app->configure_model(config); // User defined code
    } catch (...) {
        config_reader.throw_if_errors();
        throw;
    }

    config_reader.check_unread_keys();
    config_reader.throw_if_errors();
}

// The config was checked before the threads started, so this run's read cannot fail.
// Seed index 0 seeds the app's dispersions, drawn in the order it reads them
void AppRunner::configure_app(uint64_t initial_seed, uint64_t run_number) {
    uint64_t dispersion_seed = RandomStream::app_seed(initial_seed, run_number, app->priority(), 0);

    RandomStream dispersion_stream(dispersion_seed);
    AppConfigReader config_reader(app->name(), app->config_file(), &dispersion_stream, sim_config_values(run_number));
    ConfigDeclarations config(config_reader, initial_seed, run_number, app->priority());

    app->configure_model(config); // User defined code
}

// What an app_config value can name, e.g. `dt_sec: sim.app_dt_sec`. The run number is 0 during the check
SimConfigValues AppRunner::sim_config_values(uint64_t run_number) const {
    SimConfigValues values;

    values.app_rate_hz = app_rate_hz;
    values.app_dt_sec  = app_dt_sec;
    values.run_number  = run_number;

    return values;
}

void AppRunner::create_sim_control(const EndSimFunction& end_sim_func, Logger& logger) {
    sim_ctrl = SimControl(app->name(), end_sim_func, logger);
}

// Inputs are copied in first, so the app starts from what the apps before it set up
void AppRunner::initialize_app() {
    sim_port->app_step_count = step_count;
    io_registry->copy_data(*io_plan);
    app->initialize(sim_ctrl); // User defined code
}

// Function to check that the dependent rate is less than or equal to the driving rate 
// and if it is slower it must land on the driving rates steps
void AppRunner::throw_if_rate_does_not_fit(const std::string& dependent_label,
                                           double dependent_rate_hz,
                                           const std::string& driving_label,
                                           double driving_rate_hz) const {

    double driving_steps = driving_rate_hz / dependent_rate_hz;
    double whole_steps   = std::round(driving_steps);

    // A thousandth of a step lets a rate be written as 33.3333 Hz
    if (whole_steps >= 1.0 && std::abs(driving_steps - whole_steps) < 0.001) {
        return;
    }

    bool dependent_is_faster_than_driving = driving_steps < 1.0;

    std::ostringstream message;
    message << app->name() << ": " << dependent_label << " of " << dependent_rate_hz << " Hz ";

    if (dependent_is_faster_than_driving == true) {
        message << "is faster than " << driving_label << " of " << driving_rate_hz << " Hz";
        throw std::logic_error(message.str());
    }

    message << "does not fit " << driving_label << " of " << driving_rate_hz << " Hz, because "
            << driving_rate_hz << " / " << dependent_rate_hz << " is not a whole number";
    throw std::logic_error(message.str());
}

void AppRunner::attach_io(IoRegistry& registry, const AppIoInfo& plan, SimPort& port) {
    io_registry = &registry;
    io_plan     = &plan;
    sim_port    = &port;
}

void AppRunner::check_step(const uint64_t& sim_time_usec) {
    bool time_to_step = sim_port->sim_step_count % sim_steps_per_app_step == 0;

    if (time_to_step == false) {
        return;
    }

    sim_port->app_step_count = step_count;
    io_registry->copy_data(*io_plan);
    app->step(sim_ctrl); // User defined code
    io_registry->time_stamp_outputs(*io_plan, sim_time_usec);
    step_count++;
}

void AppRunner::teardown_app() {
    app->teardown(sim_ctrl); // User defined code
}
