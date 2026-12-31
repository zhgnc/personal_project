#include "lua_script_run.hpp"

#include <iostream>

#include "../utilities/console_mutex.hpp"
#include "../utilities/describe_exception.hpp"

LuaScriptRun::LuaScriptRun(const LuaScript& script_to_run, const std::string& script_app_name, CommandRegistry& command_registry,
                           const IoRegistry& telemetry_registry, const double& current_sim_time_sec, uint64_t current_run_number)
: arguments(command_registry) {
    app_name     = script_app_name;
    registry     = &command_registry;
    io_registry  = &telemetry_registry;
    sim_time_sec = &current_sim_time_sec;
    run_number   = current_run_number;
    main_state   = make_script_state();

    lua_State* L = main_state.get();

    // Every coroutine starts with a copy of these two
    *static_cast<LuaScriptRun**>(lua_getextraspace(L)) = this;
    lua_sethook(L, stop_endless_step, LUA_MASKCOUNT, instructions_per_check);

    add_required_files(script_to_run);

    script = lua_newthread(L);

    const LuaFile& file = script_to_run.main_file();
    luaL_loadbufferx(script, file.text.data(), file.text.size(), ("@" + file.label).c_str(), "t"); // Checked before the runs started
    start_from_the_top();
}

std::unique_ptr<lua_State, LuaStateCloser> LuaScriptRun::make_script_state() {
    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();
    lua_State* L = state.get();

    open_libraries(L);
    lua_register(L, "cmd",          cmd);
    lua_register(L, "cmd_sim_time", cmd_sim_time);
    lua_register(L, "get_tlm",      get_tlm);
    lua_register(L, "wait",         wait);
    lua_register(L, "end_sim",      end_sim);
    lua_register(L, "print",        print);

    return state;
}

void LuaScriptRun::open_libraries(lua_State* L) {
    luaL_requiref(L, LUA_GNAME,       luaopen_base,      1);
    luaL_requiref(L, LUA_LOADLIBNAME, luaopen_package,   1);
    luaL_requiref(L, LUA_COLIBNAME,   luaopen_coroutine, 1);
    luaL_requiref(L, LUA_TABLIBNAME,  luaopen_table,     1);
    luaL_requiref(L, LUA_STRLIBNAME,  luaopen_string,    1);
    luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8,      1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math,      1);

    for (const char* name : {"random", "randomseed"}) {
        lua_pushnil(L);
        lua_setfield(L, -2, name);
    }

    lua_settop(L, 0);

    for (const char* name : {"load", "loadfile", "dofile", "xpcall", "package"}) {
        lua_pushnil(L);
        lua_setglobal(L, name);
    }

    lua_getglobal(L, "setmetatable");
    lua_pushcclosure(L, setmetatable, 1);
    lua_setglobal(L, "setmetatable");
}

// require() finds the files here by name, so it never looks on the disk
void LuaScriptRun::add_required_files(const LuaScript& script_to_run) {
    lua_State* L = main_state.get();

    luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);

    for (std::size_t i = 1; i < script_to_run.file_count(); i++) {
        const LuaFile& file = script_to_run.file_at(i);

        luaL_loadbufferx(L, file.text.data(), file.text.size(), ("@" + file.label).c_str(), "t");
        lua_setfield(L, -2, file.module_name.c_str());
    }

    lua_pop(L, 1);
}

// The script's function stays at the bottom of its stack, so that it can run again
void LuaScriptRun::start_from_the_top() {
    lua_settop(script, 1);
    lua_pushvalue(script, 1);
}

std::string LuaScriptRun::step(SimControl& app_sim_ctrl) {
    if (script_has_ended == true || is_due(wake_time_usec) == false) {
        return "";
    }

    sim_ctrl               = &app_sim_ctrl;
    instructions_this_step = 0;

    int result_count = 0;
    int status       = lua_resume(script, main_state.get(), 0, &result_count);

    if (status == LUA_YIELD) {
        lua_pop(script, result_count);
        return "";
    }

    script_has_ended = true;

    if (status == LUA_OK) {
        return read_ending();
    }

    const char* error = lua_tostring(script, -1);

    if (error == nullptr) {
        return std::string("error() was called with a ") + luaL_typename(script, -1) + " instead of a message";
    }

    return error;
}

// The last line was checked before the runs started, but a script can also return earlier
std::string LuaScriptRun::read_ending() {
    std::string ending;

    if (lua_type(script, 2) == LUA_TSTRING) {
        ending = lua_tostring(script, 2);
    }

    if (ending == LuaScript::done_ending) {
        return "";
    }

    if (ending == LuaScript::repeat_ending) {
        script_has_ended = false;
        start_from_the_top();
        return "";
    }

    return app_name + ".lua: The script can only return \"" + LuaScript::repeat_ending + "\" or \"" + LuaScript::done_ending + "\"";
}

int LuaScriptRun::cmd(lua_State* L) {
    return send(L);
}

int LuaScriptRun::cmd_sim_time(lua_State* L) {
    luaL_checknumber(L, 1);
    luaL_checkstring(L, 2);

    int64_t send_time_usec = std::llround(take_seconds(L) * 1e6);

    if (run_of(L).is_due(send_time_usec) == true) {
        return send(L);
    }

    check_can_wait(L);
    run_of(L).wake_time_usec = send_time_usec;

    return lua_yieldk(L, 0, 0, finish_waiting);
}

int LuaScriptRun::get_tlm(lua_State* L) {
    const PortRecord* port = run_of(L).find_tlm(luaL_checkstring(L, 1));

    if (port == nullptr) {
        return luaL_error(L, "%s", run_of(L).message.c_str());
    }

    push_tlm(L, *port);

    return 1;
}

int LuaScriptRun::wait(lua_State* L) {
    if (lua_gettop(L) > 1) {
        return luaL_error(L, "wait() only takes a number of seconds");
    }

    double seconds = take_seconds(L);

    if (seconds < 0.0) {
        return luaL_error(L, "wait() cannot wait %f seconds", seconds);
    }

    check_can_wait(L);
    run_of(L).wake_time_usec = run_of(L).now_usec() + std::llround(seconds * 1e6);

    return lua_yield(L, 0); // Even wait(0) lasts until the next step, so the sim can move on
}

int LuaScriptRun::end_sim(lua_State* L) {
    const char* type_name    = luaL_checkstring(L, 1);
    const char* reason_name  = luaL_optstring(L, 2, default_stop_reason);
    const char* stop_message = luaL_optstring(L, 3, "None Provided");

    run_of(L).request_stop(type_name, reason_name, stop_message);

    if (run_of(L).message.empty() == false) {
        return luaL_error(L, "%s", run_of(L).message.c_str());
    }

    return 0;
}

// Lua's own print() writes to the console in pieces, which mix with the other runs' text
int LuaScriptRun::print(lua_State* L) {
    LuaScriptRun& run  = run_of(L);
    int argument_count = lua_gettop(L);

    luaL_Buffer text; // Lua's own, because converting a value can run script code that also prints
    luaL_buffinit(L, &text);

    for (int i = 1; i <= argument_count; i++) {
        if (i > 1) {
            luaL_addchar(&text, '\t');
        }

        luaL_tolstring(L, i, nullptr);
        luaL_addvalue(&text);
    }

    luaL_pushresult(&text);

    std::lock_guard<std::mutex> lock(console_mutex);
    std::cout << "[" << run.app_name << "] Run #" << run.run_number << " at " << *run.sim_time_sec << " sec: " << lua_tostring(L, -1) << "\n";

    return 0;
}

// Lua's own setmetatable(), without __gc. Lua runs a __gc function whenever it frees memory, even in the middle of cmd()
int LuaScriptRun::setmetatable(lua_State* L) {
    if (lua_type(L, 2) == LUA_TTABLE) {
        lua_pushstring(L, "__gc");

        if (lua_rawget(L, 2) != LUA_TNIL) {
            return luaL_error(L, "__gc is not available in scripts");
        }

        lua_pop(L, 1);
    }

    lua_CFunction original_function = lua_tocfunction(L, lua_upvalueindex(1));

    return original_function(L);
}

LuaScriptRun& LuaScriptRun::run_of(lua_State* L) {
    return **static_cast<LuaScriptRun**>(lua_getextraspace(L));
}

// Removes the time, so the command's name is first like it is for cmd()
double LuaScriptRun::take_seconds(lua_State* L) {
    double seconds = luaL_checknumber(L, 1);

    if (is_a_time(seconds) == false) {
        luaL_error(L, "%f is not a time in seconds", seconds);
    }

    lua_remove(L, 1);
    return seconds;
}

void LuaScriptRun::check_can_wait(lua_State* L) {
    if (L != run_of(L).script) {
        luaL_error(L, "A coroutine made by the script cannot wait, only the script itself can");
    }

    if (lua_isyieldable(L) == 0) {
        luaL_error(L, "The script cannot wait inside a function that Lua calls");
    }
}

int LuaScriptRun::finish_waiting(lua_State* L, int, lua_KContext) {
    return send(L);
}

int LuaScriptRun::send(lua_State* L) {
    luaL_checkstring(L, 1);

    LuaScriptRun& run         = run_of(L);
    bool command_was_accepted = run.send_command(L);

    if (run.message.empty() == false) {
        return luaL_error(L, "%s", run.message.c_str());
    }

    lua_pushboolean(L, command_was_accepted);

    return 1;
}

bool LuaScriptRun::send_command(lua_State* L) {
    message.clear();

    bool command_was_accepted = false;

    try {
        std::string command_name = lua_tostring(L, 1);
        read_arguments(L, command_name);

        if (message.empty() == true) {
            command_was_accepted = registry->send_command(command_name, arguments.sent());
        }
    } catch (...) {
        message = describe_exception();
    }

    return command_was_accepted;
}

void LuaScriptRun::read_arguments(lua_State* L, const std::string& command_name) {
    int argument_count = lua_gettop(L) - 1;

    arguments.clear();
    message = registry->check_argument_count(command_name, static_cast<std::size_t>(argument_count));

    for (int i = 1; i <= argument_count && message.empty() == true; i++) {
        std::string problem = arguments.add(L, i + 1);

        if (problem.empty() == false) {
            message = "Argument " + std::to_string(i) + " of '" + command_name + "' " + problem;
        }
    }
}

const PortRecord* LuaScriptRun::find_tlm(const char* tlm_name) {
    const PortRecord* port = nullptr;

    try {
        port = io_registry->find_tlm(tlm_name);

        if (port == nullptr) {
            message = io_registry->unknown_tlm_message(tlm_name);
        }
    } catch (...) {
        message = describe_exception();
    }

    return port;
}

// The same shapes cmd() takes, so a value that was read can also be sent
void LuaScriptRun::push_tlm(lua_State* L, const PortRecord& port) {
    if (port.numbers.shape == PortShape::SingleValue) {
        push_number(L, port, 0, 0);
        return;
    }

    lua_createtable(L, static_cast<int>(port.numbers.rows), 0);

    for (std::size_t row = 0; row < port.numbers.rows; row++) {
        if (port.numbers.shape == PortShape::List) {
            push_number(L, port, row, 0);
        } else {
            lua_createtable(L, static_cast<int>(port.numbers.columns), 0);

            for (std::size_t column = 0; column < port.numbers.columns; column++) {
                push_number(L, port, row, column);
                lua_rawseti(L, -2, static_cast<lua_Integer>(column + 1));
            }
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(row + 1));
    }
}

void LuaScriptRun::push_number(lua_State* L, const PortRecord& port, std::size_t row, std::size_t column) {
    double number = port.numbers.read(port.data_ptr, row, column);

    if (port.numbers.is_bool == true) {
        lua_pushboolean(L, number != 0.0);
    } else {
        lua_pushnumber(L, number);
    }
}

// A loop that never waits would otherwise hang the run, and the batch with it
void LuaScriptRun::stop_endless_step(lua_State* L, lua_Debug*) {
    LuaScriptRun& run          = run_of(L);
    run.instructions_this_step = run.instructions_this_step + instructions_per_check;

    if (run.instructions_this_step < SimConfig::max_script_instructions_per_step) {
        return;
    }

    // Fails every instruction from now on, so neither pcall() nor a coroutine can keep the script alive
    lua_sethook(L, stop_endless_step, LUA_MASKCOUNT, 1);
    lua_sethook(run.script, stop_endless_step, LUA_MASKCOUNT, 1);

    luaL_where(L, 0);
    lua_pushfstring(L, "The script ran %d instructions without waiting. Add a wait() to its loop, or replace the loop with return \"%s\" "
                       "as the last line to start over on every step", SimConfig::max_script_instructions_per_step, LuaScript::repeat_ending);
    lua_concat(L, 2);
    lua_error(L);
}

std::string LuaScriptRun::find_stop(const std::string& type_name, const std::string& reason_name, StopType& type_out, StopReason& reason_out) {
    const StopTypeName* type     = nullptr;
    const StopReasonName* reason = nullptr;
    std::string type_names;
    std::string reason_names;

    for (const StopTypeName& listed : stop_types) {
        type_names += std::string(" ") + listed.name;

        if (listed.name == type_name) {
            type = &listed;
        }
    }

    for (const StopReasonName& listed : stop_reasons) {
        reason_names += std::string(" ") + listed.name;

        if (listed.name == reason_name) {
            reason = &listed;
        }
    }

    if (type == nullptr) {
        return "end_sim() has no stop type '" + type_name + "' (choose from:" + type_names + ")";
    }

    if (reason == nullptr) {
        return "end_sim() has no stop reason '" + reason_name + "' (choose from:" + reason_names + ")";
    }

    type_out   = type->type;
    reason_out = reason->reason;

    return "";
}

void LuaScriptRun::request_stop(const char* type_name, const char* reason_name, const char* stop_message) {
    message.clear();

    try {
        StopType type;
        StopReason reason;
        message = find_stop(type_name, reason_name, type, reason);

        if (message.empty() == false) {
            return;
        }

        std::string full_message = stop_message;

        if (reason == StopReason::LuaScriptFailure) {
            full_message = app_name + ": " + stop_message; // Like the message of a Lua error
        }

        sim_ctrl->end_sim(type, reason, full_message);
    } catch (...) {
        message = describe_exception();
    }
}

int64_t LuaScriptRun::now_usec() const {
    return std::llround(*sim_time_sec * 1e6);
}

// Every time is rounded to a whole microsecond, so two that should be equal can be 1 apart, e.g. at 60 Hz
bool LuaScriptRun::is_due(int64_t time_usec) const {
    return time_usec <= now_usec() + 1;
}
