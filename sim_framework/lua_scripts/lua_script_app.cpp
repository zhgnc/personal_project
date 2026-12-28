#include "lua_script_app.hpp"

#include "lua_script.hpp"
#include "lua_script_run.hpp"

// The base gets no config file, because a script has no yaml
LuaScriptApp::LuaScriptApp(const std::string& name, int priority, const std::string& path_to_script)
: SimAppBase(name, priority, "") {
    script = std::make_shared<const LuaScript>(path_to_script);
}

LuaScriptApp::LuaScriptApp(const LuaScriptApp& other) : SimAppBase(other), script(other.script) {}

LuaScriptApp::~LuaScriptApp() = default;

void LuaScriptApp::check_script(const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const {
    script->check(command_registry, io_registry, report);
}

void LuaScriptApp::start_run(CommandRegistry& command_registry, const IoRegistry& io_registry, const double& sim_time_sec, uint64_t run_number) {
    script_run = std::make_unique<LuaScriptRun>(*script, name(), command_registry, io_registry, sim_time_sec, run_number, random_seed);
}

void LuaScriptApp::configure_model(ConfigDeclarations& config) {
    random_seed = config.get_seed(1);
}

void LuaScriptApp::step(SimControl& sim_ctrl) {
    std::string error = script_run->step();

    if (error.empty() == false) {
        sim_ctrl.end_sim(StopType::AfterCycle, StopReason::LuaScriptFailure, name() + ": " + error);
    }
}

void LuaScriptApp::teardown(SimControl&) {
    script_run.reset();
}
