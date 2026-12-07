#ifndef SIM_APP_BASE_HPP
#define SIM_APP_BASE_HPP

// SimAppBase is the class every simulation app inherits from. An app wraps one
// model, tells the framework what data it needs and produces, and advances the
// model each time its turn comes around.

#include <string>

#include "../sim_main_loop/sim_control.hpp"
#include "../messaging/io_declarations.hpp"
#include "../config_parsing/config_declarations.hpp"

// Derived apps override the five virtuals below. Everything the framework does
// to run an app lives in AppRunner, which apps never see.
//
// All five run every Monte Carlo run, in order: configure_model() builds the
// model from its `app_config:` values and the run's seeds and dispersions,
// declare_io() binds ports to the model's members, and the framework resolves
// the wiring. Then every app's initialize() runs in priority order with its
// inputs already copied in, so an app can start from what the apps before it
// set up. step() runs every frame the app's rate calls for, and teardown() runs
// once at the end.
//
// configure_model() and declare_io() also run once on each app before the
// threads start, so config and wiring problems are reported up front.
//
// initialize() may assign new values to the model but must not reallocate it:
// ports point at the model's members.
//
// Apps are cloned for every Monte Carlo run, so an app must keep all of its
// state in members. Anything shared between runs would break run isolation.
class SimAppBase {
public:
    SimAppBase(std::string app_of_name,
               double execution_rate_hz,
               int schedule_priority,
               const std::string& path_to_config);

    virtual ~SimAppBase() = default;

    // Virtual functions user defines
    virtual void configure_model(ConfigDeclarations& config) = 0;
    virtual void declare_io(IoDeclarations& io) = 0;
    virtual void initialize(SimControl& sim_ctrl) = 0;
    virtual void step(SimControl& sim_ctrl) = 0;
    virtual void teardown(SimControl& sim_ctrl) = 0;

    // Getters for class variables
    const std::string& name() const { return app_name; }
    int priority() const { return app_priority; }
    double rate_hz() const { return app_rate_hz; }
    double dt_sec() const { return app_dt_sec; }
    const std::string& config_file() const { return config_path; }

private:
    std::string config_path;
    int app_priority;
    double app_rate_hz;
    double app_dt_sec;
    std::string app_name;
};

#endif
