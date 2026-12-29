#include "lua_script.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "lua_arguments.hpp"
#include "lua_script_run.hpp"
#include "lua_state.hpp"

static std::string location(const LuaFile& file, std::size_t line) {
    return file.label + ":" + std::to_string(line) + ": ";
}

// Lua works out the value of the text, e.g. "1e-4 / 2". False when it has no value
static bool push_constant(lua_State* L, std::string_view text) {
    std::string code = "return " + std::string(text);

    return luaL_loadbufferx(L, code.data(), code.size(), "constant", "t") == LUA_OK && lua_pcall(L, 0, 1, 0) == LUA_OK;
}

static std::string text_in_quotes(std::string_view quoted_text) {
    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

    push_constant(state.get(), quoted_text);

    return lua_tostring(state.get(), -1);
}

LuaScript::LuaScript(const std::string& path_to_script) {
    std::filesystem::path path(path_to_script);

    folder = path.parent_path().generic_string();
    add_file("", path.filename().generic_string(), "");

    if (stored_file_count == 1) {
        check_last_line();
    }

    for (std::size_t i = 0; i < stored_file_count; i++) { // Grows as each file asks for more
        add_required_files(i);
    }
}

void LuaScript::add_file(const std::string& module_name, const std::string& label, const std::string& requested_at) {
    std::string path = (std::filesystem::path(folder) / label).generic_string();
    std::ifstream stream(path, std::ios::binary);

    if (stream.is_open() == false) {
        load_report.record_error(requested_at + "Cannot read the script file '" + path + "'");
        return;
    }

    if (stored_file_count >= SimConfig::max_files_per_script) {
        throw std::logic_error(SimConfig::capacity_message("[LUA SCRIPTS] Files used by script '" + main_file().label + "'",
                                                           "max_files_per_script", SimConfig::max_files_per_script));
    }

    std::ostringstream contents;
    contents << stream.rdbuf();

    LuaFile& file    = files[stored_file_count];
    file.module_name = module_name;
    file.label       = label;
    file.text        = contents.str();

    if (file.text.starts_with("\xEF\xBB\xBF") == true) { // Some Windows editors put this in front of UTF-8 text
        file.text.erase(0, 3);
    }

    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

    bool syntax_is_valid = luaL_loadbufferx(state.get(), file.text.data(), file.text.size(), ("@" + label).c_str(), "t") == LUA_OK;

    if (syntax_is_valid == false) {
        load_report.record_error(lua_tostring(state.get(), -1));
        return;
    }

    stored_file_count++;
}

// Lua allows nothing after a return, so when these two are the last ones they are not inside an if or a function
void LuaScript::check_last_line() {
    LuaTokenizer tokenizer(main_file().text);
    LuaToken before_last;
    LuaToken last;
    last.line = 1;

    for (LuaToken token = tokenizer.next(); token.kind != LuaTokenKind::End; token = tokenizer.next()) {
        before_last = last;
        last        = token;
    }

    std::string ending;

    if (before_last.text == "return" && last.kind == LuaTokenKind::String) {
        ending = text_in_quotes(last.text);
    }

    if (ending != repeat_ending && ending != done_ending) {
        load_report.record_error(location(main_file(), last.line) + "The last line of a script must be return \"" + repeat_ending +
                                 "\" (start over on the next step) or return \"" + done_ending + "\"");
    }
}

// require("modes.safe") loads modes/safe.lua from the script's folder
void LuaScript::add_required_files(std::size_t file_index) {
    const LuaFile& file = files[file_index];
    LuaTokenizer tokenizer(file.text);
    LuaToken previous;

    for (LuaToken token = tokenizer.next(); token.kind != LuaTokenKind::End; token = tokenizer.next()) {
        bool is_field = previous.text == "." || previous.text == ":";
        previous      = token;

        if (token.kind != LuaTokenKind::Word || token.text != "require" || is_field == true) {
            continue;
        }

        LuaCallReader call(tokenizer);
        LuaArgumentText argument;

        if (call.next_argument(argument) == false || argument.is_quoted_name == false) {
            load_report.record_error(location(file, token.line) + "require() must be called with a file name in quotes, e.g. "
                                                                  "require(\"helpers\"), so that the file can be checked");
            continue;
        }

        std::string module_name = text_in_quotes(argument.text);

        if (has_module(module_name) == true) {
            continue;
        }

        std::string label = module_name;
        std::replace(label.begin(), label.end(), '.', '/');

        add_file(module_name, label + ".lua", location(file, token.line));
    }
}

bool LuaScript::has_module(const std::string& module_name) const {
    for (std::size_t i = 1; i < stored_file_count; i++) {
        if (files[i].module_name == module_name) {
            return true;
        }
    }

    return false;
}

void LuaScript::check(const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const {
    report.record_errors_of(load_report);

    for (std::size_t i = 0; i < stored_file_count; i++) {
        LuaTokenizer tokenizer(files[i].text);
        LuaToken previous;

        for (LuaToken token = tokenizer.next(); token.kind != LuaTokenKind::End; token = tokenizer.next()) {
            bool takes_a_name = token.text == "cmd" || token.text == "cmd_sim_time" ||
                                token.text == "get_tlm" || token.text == "end_sim";
            bool is_field     = previous.text == "." || previous.text == ":";
            bool is_redefined = previous.text == "function";
            bool is_table_key = (previous.text == "{" || previous.text == ",") && LuaTokenizer(tokenizer).next().text == "=";
            previous          = token;

            if (token.kind != LuaTokenKind::Word || takes_a_name == false || is_field == true || is_table_key == true) {
                continue;
            }

            if (is_redefined == true) {
                report.record_error(location(files[i], token.line) + "'" + std::string(token.text) + "' is already the name of a sim function");
                continue;
            }

            check_call(files[i], token, tokenizer, command_registry, io_registry, report);
        }
    }
}

void LuaScript::check_call(const LuaFile& file, const LuaToken& function, const LuaTokenizer& after_function,
                           const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const {
    std::string function_name = std::string(function.text);
    std::string call_form     = "cmd(\"app_name.command_name\", ...)";

    if (function_name == "cmd_sim_time") {
        call_form = "cmd_sim_time(sim_time_sec, \"app_name.command_name\", ...)";
    } else if (function_name == "get_tlm") {
        call_form = "get_tlm(\"app_name.tlm_name\")";
    } else if (function_name == "end_sim") {
        call_form = "end_sim(\"type\", \"reason\", \"message\")";
    }

    LuaCallReader call(after_function);
    LuaArgumentText argument;

    if (call.is_a_call() == false) {
        report.record_error(location(file, function.line) + "'" + function_name + "' can only be called directly, as " +
                            call_form + ", so that it can be checked");
        return;
    }

    bool has_argument = call.next_argument(argument);

    if (function_name == "cmd_sim_time" && has_argument == true) {
        std::string time_error = check_sim_time(argument);

        if (time_error.empty() == false) {
            report.record_error(location(file, function.line) + time_error);
            return;
        }

        has_argument = call.next_argument(argument);
    }

    if (has_argument == false || argument.is_quoted_name == false) {
        report.record_error(location(file, function.line) + "The name must be written in quotes, as " + call_form +
                            ", so that it can be checked");
        return;
    }

    std::string name = text_in_quotes(argument.text);
    std::string error;

    if (function_name == "end_sim") {
        error = check_stop_names(name, call);
    } else if (function_name != "get_tlm") {
        error = check_arguments(name, call, command_registry);
    } else if (io_registry.find_tlm(name) == nullptr) {
        error = io_registry.unknown_tlm_message(name);
    }

    if (error.empty() == false) {
        report.record_error(location(file, function.line) + error);
    }
}

std::string LuaScript::check_sim_time(const LuaArgumentText& argument) {
    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

    if (argument.is_constant == false || push_constant(state.get(), argument.text) == false) {
        return "";
    }

    bool is_a_number = lua_type(state.get(), -1) == LUA_TNUMBER;

    if (is_a_number == false) {
        return "cmd_sim_time() takes a sim time in seconds first, got " + std::string(argument.text);
    }

    return "";
}

std::string LuaScript::check_stop_names(const std::string& type_name, const LuaCallReader& call) {
    LuaCallReader reason_call = call;
    LuaArgumentText argument;
    std::string reason_name = LuaScriptRun::default_stop_reason;

    if (reason_call.next_argument(argument) == true && argument.text != "nil") {
        if (argument.is_quoted_name == false) {
            return "The reason must be written in quotes, as end_sim(\"type\", \"reason\", \"message\"), so that it can be checked";
        }

        reason_name = text_in_quotes(argument.text);
    }

    StopType type;
    StopReason reason;

    return LuaScriptRun::find_stop(type_name, reason_name, type, reason);
}

std::string LuaScript::check_arguments(const std::string& command_name, const LuaCallReader& call, const CommandRegistry& registry) {
    LuaCallReader counted_call = call;
    LuaArgumentText argument;
    std::size_t argument_count = 0;

    while (counted_call.next_argument(argument) == true) {
        argument_count++;
    }

    // f() can return nothing, so a call at the end may add no arguments
    bool count_can_match = argument.may_be_many == true && registry.has_command(command_name) == true &&
                           argument_count <= registry.argument_count(command_name) + 1;

    if (count_can_match == false) {
        std::string count_error = registry.check_argument_count(command_name, argument_count);

        if (count_error.empty() == false) {
            return count_error;
        }
    }

    LuaCallReader checked_call = call;
    LuaArguments arguments(registry);

    for (std::size_t i = 0; i < registry.argument_count(command_name) && checked_call.next_argument(argument) == true; i++) {
        std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

        if (argument.is_constant == false || push_constant(state.get(), argument.text) == false) {
            continue;
        }

        arguments.clear();
        std::string problem = arguments.add(state.get(), -1);

        if (problem.empty() == false) {
            return "Argument " + std::to_string(i + 1) + " of '" + command_name + "' " + problem;
        }

        std::string type_error = registry.check_argument(command_name, i, arguments.last_value());

        if (type_error.empty() == false) {
            return type_error;
        }
    }

    return "";
}
