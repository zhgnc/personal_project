#ifndef LUA_SCRIPT_APP_HPP
#define LUA_SCRIPT_APP_HPP

// The app that runs a Lua script, which is how command and tlm/event monitoring are intended to 
// be done. It is part of the framework, so it is never in a project's AppClassList. A sim can 
// have any number of Lua scripts, and each runs the file in the manifest's folder that has its 
// name. Here is an example of how to add a Lua script to the app_manifest.yaml
//
//   - { name: ex_lua_script, class: LuaScriptApp, enabled: true, priority: 1, execution_rate_hz: 5.0 }
//
//   or
//
//   - { name: ex_lua_script, class: LuaScriptApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: , tlm_rate_hz: , config_file:  } 
//
// The script is plain Lua, without random numbers, the clock or files, and with five sim api functions:
//
//   cmd("app.command", ...)                         send a command now
//   cmd_sim_time(sim_time_sec, "app.command", ...)  send command at this sim time, or now if it has passed
//   get_tlm("app.tlm_name")                         return the value of any tlm or tlm_debug variable in the sim
//   wait(seconds)                                   pause the script, at least until its next step
//   end_sim("type", "reason", "message")            stop this run, like SimControl::end_sim()
//
// Both cmd* functions return true (accepted) or false (rejected). A number or a bool is the same
// in Lua, a vector, quat or rot_vec is a list { 1, 2, 3 }, and a matrix is a list of rows. Lists
// count from 1, so an app's bias(0) is get_tlm("gyro.bias")[1].
//
// The last line of every script says what happens next. return "done" is for a script that runs once:
//
//   cmd_sim_time(10.0, "gyro.set_bias", { 1e-5, 0, 0 })
//   wait(5.0)
//
//   if not cmd("gyro.reset") then
//       error("the gyro did not reset")    -- fails the run with this message
//   end
//
//   return "done"
//
// return "repeat" starts it over from the top on its next step, e.g. to monitor telemetry:
//
//   if get_tlm("star_tracker.error_deg") > 0.1 then
//       cmd("star_tracker.reset")
//   end
//
//   return "repeat"
//
// A local variable starts over too. One without `local` keeps its value until the run ends.
//
// An app that runs before the script (a lower priority) has already stepped when its telemetry
// is read, and one that runs after it has not, so its value is from the step before.
//
// end_sim() takes the names in StopType and StopReason. The reason and message can be left out:
//
//   end_sim("AfterCycle", "ReachedEndObjective", "the filter converged")
//
// Scripts can share functions through a file that is not in the manifest. require("helpers") runs
// helpers.lua from the script's folder and gives back what it returns, and require("modes.safe")
// uses modes/safe.lua. The functions in it can wait, but the file cannot wait while it is loading.
//
// Lua's math, string, table, utf8 and coroutine libraries are always there, e.g. math.sqrt(2).
// os, io and debug are not, and neither is math.random, so that every run can be repeated.
//
// Any Lua error ends the run with StopReason::LuaScriptFailure and the file and line. See
// lua_script.hpp for what is checked before the sim starts.

#include <cstdint>
#include <memory>
#include <string>

#include "../apps/app_base.hpp"

class LuaScript;
class LuaScriptRun;

class LuaScriptApp : public AppBase {
public:
    static constexpr const char* class_name = "LuaScriptApp"; // In the app manifest

    LuaScriptApp(const std::string& name, int priority, const std::string& path_to_script);
    LuaScriptApp(const LuaScriptApp& other); // Used to create independent lua file instances for every run 
    ~LuaScriptApp() override;

    void check_script(const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const override;
    void start_script(CommandRegistry& command_registry, const IoRegistry& io_registry, const double& sim_time_sec, uint64_t run_number) override;

    // Overriding AppBase capabilities with nothing since the Lua scripts only need check_script and start_script
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl& sim_ctrl) override;
    void teardown(SimControl& sim_ctrl) override;

private:
    std::shared_ptr<const LuaScript> script;
    std::unique_ptr<LuaScriptRun> script_run;
};

#endif
