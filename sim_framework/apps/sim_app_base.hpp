#ifndef SIM_APP_BASE_HPP
#define SIM_APP_BASE_HPP

// SimAppBase is the class every C++ simulation app inherits from. An app wraps one
// model, tells the framework what data it needs and produces, and advances the
// model each time its turn comes around.

#include <cstdint>
#include <string>

#include "app_base.hpp"

// Derived apps override the six virtuals below. Everything the framework does
// to run an app lives in AppRunner, which apps never see.
//
// All six run every Monte Carlo run, in order: configure_model() builds the
// model from its `app_config:` values and the run's seeds and dispersions,
// declare_io() binds ports to the model's members, and the framework resolves
// the wiring. declare_commands() defines the commands a script can send the
// app. Then every app's initialize() runs in priority order with its
// inputs already copied in, so an app can start from what the apps before it
// set up. step() runs every frame the app's rate calls for, and teardown() runs
// once at the end.
//
// configure_model(), declare_io(), and declare_commands() also run once on each
// app before the threads start, so their problems are reported up front.
//
// initialize() may assign new values to the model but must not reallocate it:
// ports point at the model's members.
//
// Apps are cloned for every Monte Carlo run, so an app must keep all of its
// state in members. Anything shared between runs would break run isolation.
class SimAppBase : public AppBase {
public:
    SimAppBase(std::string app_of_name, int schedule_priority, const std::string& path_to_config)
        : AppBase(app_of_name, schedule_priority, path_to_config) {}

    // Virtual functions user defines
    void configure_model(ConfigDeclarations& config) override = 0;
    void declare_io(IoDeclarations& io)              override = 0;
    void declare_commands(CommandDeclarations& cmd)  override = 0;
    void initialize(SimControl& sim_ctrl)            override = 0;
    void step(SimControl& sim_ctrl)                  override = 0;
    void teardown(SimControl& sim_ctrl)              override = 0;

private:
    // `final` stops an app from overriding these because these feature are only used by lua scripts
    void check_script(const CommandRegistry&, const IoRegistry&, ErrorReport&) const final {}
    void start_script(CommandRegistry&, const IoRegistry&, const double&, uint64_t) final {}
};

#endif
