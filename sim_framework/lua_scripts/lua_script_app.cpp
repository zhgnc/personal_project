#include "lua_script_app.hpp"

#include "lua_script.hpp"
#include "lua_script_run.hpp"

// The base gets no config file, because a script has no yaml
LuaScriptApp::LuaScriptApp(const std::string& name, int priority, const std::string& path_to_script)
: AppBase(name, priority, "") {
    script = std::make_shared<const LuaScript>(path_to_script);
}

LuaScriptApp::LuaScriptApp(const LuaScriptApp& other) : AppBase(other), script(other.script) {}

LuaScriptApp::~LuaScriptApp() = default;

void LuaScriptApp::check_script(const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const {
    script->check(command_registry, io_registry, report);
}

void LuaScriptApp::start_script(CommandRegistry& command_registry, const IoRegistry& io_registry, const double& sim_time_sec, uint64_t run_number) {
    script_run = std::make_unique<LuaScriptRun>(*script, name(), command_registry, io_registry, sim_time_sec, run_number);
}

void LuaScriptApp::step(SimControl& sim_ctrl) {
    std::string error = script_run->step(sim_ctrl);

    if (error.empty() == false) {
        sim_ctrl.end_sim(StopType::AfterCycle, StopReason::LuaScriptFailure, name() + ": " + error);
    }
}

void LuaScriptApp::teardown(SimControl&) {
    script_run.reset();
}
