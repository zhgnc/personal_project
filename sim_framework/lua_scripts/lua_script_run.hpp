#ifndef LUA_SCRIPT_RUN_HPP
#define LUA_SCRIPT_RUN_HPP

// Runs one script during one simulation run, in its own Lua interpreter. The script is a
// coroutine: step() lets it carry on until it waits, so it reads top to bottom like a
// procedure while the sim keeps stepping around it.
//
// Only the parts of Lua that give the same answer every time are available. `os`, `io`,
// `debug`, `load`, `loadfile`, `dofile` and math.random() are left out: they read the clock, end
// the whole program, run code that is not in the script, or change from run to run. `xpcall` and
// __gc are left out because the instruction limit cannot stop a loop inside them.

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

#include "../commands/command_registry.hpp"
#include "../messaging/io_registry.hpp"
#include "../sim_main_loop/sim_control.hpp"
#include "lua_arguments.hpp"
#include "lua_script.hpp"
#include "lua_state.hpp"

struct StopTypeName {
    const char* name;
    StopType type;
};

struct StopReasonName {
    const char* name;
    StopReason reason;
};

class LuaScriptRun {
public:
    LuaScriptRun(const LuaScript& script_to_run, const std::string& script_app_name, CommandRegistry& command_registry,
                 const IoRegistry& telemetry_registry, const double& current_sim_time_sec, uint64_t current_run_number);

    std::string step(SimControl& app_sim_ctrl); // Empty, or the error that ended the script

    // LuaScript also uses these, to find mistakes before the sim starts
    static std::unique_ptr<lua_State, LuaStateCloser> make_script_state(); // With every function a script can use
    static bool is_a_time(double seconds) { return std::abs(seconds) < 1e12; } // Also false for NaN
    static std::string find_stop(const std::string& type_name, const std::string& reason_name, StopType& type_out, StopReason& reason_out); // Empty, or what is wrong with the names
    static constexpr const char* default_stop_reason = "NotSpecified";

private:
    static void open_libraries(lua_State* L);
    void add_required_files(const LuaScript& script_to_run);
    void start_from_the_top();
    std::string read_ending();

    // What a script can call. A Lua error, or a wait, jumps out of these without destroying their
    // C++ objects, so they have none: text is kept in `message` and send_command() and request_stop() do the C++ work
    static int cmd(lua_State* L);
    static int cmd_sim_time(lua_State* L);
    static int get_tlm(lua_State* L);
    static int wait(lua_State* L);
    static int end_sim(lua_State* L);
    static int print(lua_State* L);
    static int setmetatable(lua_State* L);

    static LuaScriptRun& run_of(lua_State* L);
    static double take_seconds(lua_State* L);
    static int finish_waiting(lua_State* L, int status, lua_KContext context);
    static void stop_endless_step(lua_State* L, lua_Debug* info);

    static void check_can_wait(lua_State* L);
    static int send(lua_State* L);
    bool send_command(lua_State* L); // `message` says what went wrong, or is empty
    void read_arguments(lua_State* L, const std::string& command_name);
    const PortRecord* find_tlm(const char* tlm_name); // nullptr when `message` says what went wrong
    static void push_tlm(lua_State* L, const PortRecord& port);
    static void push_number(lua_State* L, const PortRecord& port, std::size_t row, std::size_t column);
    void request_stop(const char* type_name, const char* reason_name, const char* stop_message); // `message` says what went wrong, or is empty
    int64_t now_usec() const;
    bool is_due(int64_t time_usec) const;

    static constexpr int instructions_per_check = 10'000;

    // What end_sim() accepts
    static constexpr std::array<StopTypeName, 2> stop_types = {{
        {"AfterApp",   StopType::AfterApp},
        {"AfterCycle", StopType::AfterCycle}
    }};

    static constexpr std::array<StopReasonName, 10> stop_reasons = {{
        {"ReachedConfiguredStopTime", StopReason::ReachedConfiguredStopTime},
        {"ReachedEndObjective",       StopReason::ReachedEndObjective},
        {"AlgorithmFailure",          StopReason::AlgorithmFailure},
        {"SoftwareFailure",           StopReason::SoftwareFailure},
        {"HardwareFailure",           StopReason::HardwareFailure},
        {"NumericalFailure",          StopReason::NumericalFailure},
        {"ConvergenceFailure",        StopReason::ConvergenceFailure},
        {"ViolatedConstraint",        StopReason::ViolatedConstraint},
        {"LuaScriptFailure",          StopReason::LuaScriptFailure},
        {"NotSpecified",              StopReason::NotSpecified}
    }};

    std::string app_name;
    CommandRegistry* registry;
    const IoRegistry* io_registry;
    const double* sim_time_sec;
    SimControl* sim_ctrl = nullptr;
    uint64_t run_number;

    std::unique_ptr<lua_State, LuaStateCloser> main_state;
    lua_State* script = nullptr; // The coroutine, which main_state owns
    LuaArguments arguments;
    std::string message;

    // Whole microseconds, because 0.1 + 0.2 seconds is not exactly 0.3 and would wait a step too long
    int64_t wake_time_usec     = 0;
    int instructions_this_step = 0;
    bool script_has_ended      = false;

    LuaScriptRun(const LuaScriptRun&) = delete;
    LuaScriptRun& operator=(const LuaScriptRun&) = delete;
};

#endif
