#ifndef LUA_SCRIPT_APP_HPP
#define LUA_SCRIPT_APP_HPP

// The app that runs a Lua script, which is how commands are sent. It is part of the framework,
// so it is never in a project's AppClassList, and its `config_file` is the script. A sim can
// have any number of them:
//
//   - { name: pointing_script, class: LuaScriptApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: pointing.lua }
//
// The script is plain Lua with three more functions:
//
//   cmd("app.command", ...)                         send a command now
//   cmd_sim_time(sim_time_sec, "app.command", ...)  send it at this sim time, or now if it has passed
//   wait(seconds)                                   pause the script, at least until its next step
//
// Both cmd functions return true (accepted) or false (rejected). An argument is a number, a
// bool, a list { 1, 2, 3 } for a vector or a quat, or a list of rows for a matrix.
//
//   cmd_sim_time(10.0, "gyro.set_bias", { 1e-5, 0, 0 })
//   wait(5.0)
//
//   if not cmd("gyro.reset") then
//       error("the gyro did not reset")    -- fails the run with this message
//   end
//
// Any Lua error ends the run with StopReason::LuaScriptFailure and the file and line. See
// lua_script.hpp for what is checked before the sim starts.

#include <cstdint>
#include <memory>
#include <string>

#include "../apps/sim_app_base.hpp"

class LuaScript;
class LuaScriptRun;

class LuaScriptApp : public SimAppBase {
public:
    LuaScriptApp(const std::string& name, int priority, const std::string& path_to_script);
    LuaScriptApp(const LuaScriptApp& other); // Shares the script's text, but every run starts its own Lua
    ~LuaScriptApp() override;

    // Called by the framework, because apps cannot send commands
    void check_script(const CommandRegistry& registry, ErrorReport& report) const;
    void start_run(CommandRegistry& registry, const double& sim_time_sec, uint64_t run_number);

    void configure_model(ConfigDeclarations& config) override;
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl& sim_ctrl) override;
    void teardown(SimControl& sim_ctrl) override;

private:
    std::shared_ptr<const LuaScript> script;
    std::unique_ptr<LuaScriptRun> script_run;
    uint64_t random_seed = 0;
};

#endif
