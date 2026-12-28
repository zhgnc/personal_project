#ifndef LUA_SCRIPT_RUN_HPP
#define LUA_SCRIPT_RUN_HPP

// Runs one script during one simulation run, in its own Lua interpreter. The script is a
// coroutine: step() lets it carry on until it waits, so it reads top to bottom like a
// procedure while the sim keeps stepping around it.
//
// Only the parts of Lua that give the same answer every time are available. `os`, `io`,
// `debug`, `load`, `loadfile` and `dofile` are left out: they read the clock, end the whole
// program, or run code that is not in the script. math.random() is seeded by the run.

#include <cstdint>
#include <memory>
#include <string>

#include "../commands/command_registry.hpp"
#include "../messaging/io_registry.hpp"
#include "lua_arguments.hpp"
#include "lua_script.hpp"
#include "lua_state.hpp"

class LuaScriptRun {
public:
    LuaScriptRun(const LuaScript& script_to_run, const std::string& script_app_name, CommandRegistry& command_registry,
                 const IoRegistry& telemetry_registry, const double& current_sim_time_sec, uint64_t current_run_number, uint64_t random_seed);
    ~LuaScriptRun();

    std::string step(); // Empty, or the error that ended the script

private:
    void open_libraries(uint64_t random_seed);
    void add_required_files(const LuaScript& script_to_run);

    // What a script can call. A Lua error, or a wait, jumps out of these without destroying their
    // C++ objects, so they have none: text is kept in `message` and send_command() does the C++ work
    static int cmd(lua_State* L);
    static int cmd_sim_time(lua_State* L);
    static int get_tlm(lua_State* L);
    static int wait(lua_State* L);
    static int print(lua_State* L);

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
    int64_t now_usec() const;

    static constexpr int instructions_per_check = 10'000;

    std::string app_name;
    CommandRegistry* registry; // nullptr once the run has ended
    const IoRegistry* io_registry;
    const double* sim_time_sec;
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
