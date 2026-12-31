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

static bool ends_a_block(const LuaToken& token) {
    return token.kind == LuaTokenKind::End || token.text == ";" || token.text == "end" || token.text == "else" ||
           token.text == "elseif" || token.text == "until";
}

LuaScript::LuaScript(const std::string& path_to_script) {
    std::filesystem::path path(path_to_script);

    folder = path.parent_path().generic_string();
    add_file("", path.filename().generic_string(), "");

    if (stored_file_count == 1) {
        check_last_line();
        check_early_returns();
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

    if (stored_file_count == files.size()) {
        throw std::logic_error(SimConfig::capacity_message("[LUA SCRIPTS] Files loaded by script '" + main_file().label + "'",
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

// The last line is checked above, but a script can also return earlier. A function in it can return anything
void LuaScript::check_early_returns() {
    LuaWordReader words(main_file().text);

    while (words.next() == true) {
        if (words.word().text != "return" || words.is_in_function() == true) {
            continue;
        }

        LuaTokenizer rest   = words.text_after();
        LuaToken value      = rest.next();
        LuaToken after      = rest.next();
        bool is_written_out = value.kind == LuaTokenKind::String || value.kind == LuaTokenKind::Number ||
                              value.text == "true" || value.text == "false" || value.text == "nil";

        bool returns_nothing = value.kind != LuaTokenKind::End && ends_a_block(value) == true;
        bool returns_a_value = after.kind != LuaTokenKind::End && ends_a_block(after) == true && is_written_out == true;
        std::string ending;

        if (returns_a_value == true && value.kind == LuaTokenKind::String) {
            ending = text_in_quotes(value.text);
        }

        if ((returns_nothing == true || returns_a_value == true) && ending != repeat_ending && ending != done_ending) {
            load_report.record_error(location(main_file(), words.word().line) + "The script can only return \"" + repeat_ending +
                                     "\" or \"" + done_ending + "\"");
        }
    }
}

// require("modes.safe") loads modes/safe.lua from the script's folder
void LuaScript::add_required_files(std::size_t file_index) {
    const LuaFile& file = files[file_index];
    LuaWordReader words(file.text);

    while (words.next() == true) {
        if (words.word().text != "require" || words.is_field() == true || words.is_table_key() == true) {
            continue;
        }

        std::string place = location(file, words.word().line);
        LuaCallReader call(words.text_after());
        LuaArgumentText argument;

        if (call.next_argument(argument) == false || argument.is_quoted_name == false) {
            load_report.record_error(place + "require() must be called with a file name in quotes, e.g. require(\"helpers\"), "
                                             "so that the file can be checked");
            continue;
        }

        std::string module_name = text_in_quotes(argument.text);

        if (has_module(module_name) == true) {
            continue;
        }

        if (is_library(module_name) == true) {
            load_report.record_error(place + "'" + module_name + "' is the name of one of Lua's own libraries, so require() "
                                             "cannot load a file with this name");
            continue;
        }

        std::string label = module_name;
        std::replace(label.begin(), label.end(), '.', '/');

        add_file(module_name, label + ".lua", place);
    }
}

bool LuaScript::is_library(const std::string& module_name) {
    std::unique_ptr<lua_State, LuaStateCloser> state = LuaScriptRun::make_script_state();

    lua_getfield(state.get(), LUA_REGISTRYINDEX, LUA_LOADED_TABLE);

    return lua_getfield(state.get(), -1, module_name.c_str()) != LUA_TNIL;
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
        LuaWordReader words(files[i].text);

        while (words.next() == true) {
            std::string_view word = words.word().text;
            bool is_sim_function  = word == "cmd" || word == "cmd_sim_time" || word == "get_tlm" || word == "wait" || word == "end_sim";

            if (is_sim_function == false || words.is_field() == true || words.is_table_key() == true || words.is_label() == true) {
                continue;
            }

            std::string error = check_call(std::string(word), words, command_registry, io_registry);

            if (error.empty() == false) {
                report.record_error(location(files[i], words.word().line) + error);
            }
        }
    }

    check_names(report);
}

// A misspelled function, or one that scripts do not have, would only fail when the script gets to it. Anything the
// script could be giving a value to is left alone, so this never stops a script that works
void LuaScript::check_names(ErrorReport& report) const {
    std::unique_ptr<lua_State, LuaStateCloser> state = LuaScriptRun::make_script_state();
    lua_State* L = state.get();
    lua_newtable(L); // At 1: the fields the script gives a value to, e.g. `function string.trim(text)`

    for (std::size_t i = 0; i < stored_file_count; i++) {
        LuaWordReader words(files[i].text);

        while (words.next() == true) {
            if (words.word().text == "_G" || words.word().text == "_ENV") {
                return; // The script can use these to add a name without writing it
            }

            if (words.is_called_or_indexed() == true || words.is_label() == true) {
                continue;
            }

            std::string name = std::string(words.word().text);
            lua_pushboolean(L, 1);

            if (words.is_field() == true) {
                lua_setfield(L, 1, name.c_str());
            } else {
                lua_setglobal(L, name.c_str());
            }
        }
    }

    for (std::size_t i = 0; i < stored_file_count; i++) {
        LuaWordReader words(files[i].text);
        std::string library; // The word before, when it is one of Lua's libraries

        while (words.next() == true) {
            std::string name = std::string(words.word().text);
            std::string missing_name;
            lua_settop(L, 1);

            if (name == "__gc") {
                report.record_error(location(files[i], words.word().line) + "__gc is not available in scripts");
            }

            if (words.is_called_or_indexed() == false) {
                library.clear();
                continue;
            }

            if (words.is_field() == false) {
                int type = lua_getglobal(L, name.c_str());
                library.clear();

                if (type == LUA_TNIL) {
                    missing_name = name;
                } else if (type == LUA_TTABLE && words.token_after().text == ".") {
                    library = name;
                }
            } else if (library.empty() == false) {
                lua_getglobal(L, library.c_str());

                if (lua_getfield(L, -1, name.c_str()) == LUA_TNIL && lua_getfield(L, 1, name.c_str()) == LUA_TNIL) {
                    missing_name = library + "." + name;
                }

                library.clear();
            }

            if (missing_name.empty() == false) {
                report.record_error(location(files[i], words.word().line) + "There is no '" + missing_name +
                                    "' in scripts, and this script does not define it");
            }
        }
    }
}

std::string LuaScript::check_call(const std::string& function_name, const LuaWordReader& function,
                                  const CommandRegistry& command_registry, const IoRegistry& io_registry) {
    std::string call_form = "cmd(\"app_name.command_name\", ...)";

    if (function_name == "cmd_sim_time") {
        call_form = "cmd_sim_time(sim_time_sec, \"app_name.command_name\", ...)";
    } else if (function_name == "get_tlm") {
        call_form = "get_tlm(\"app_name.tlm_name\")";
    } else if (function_name == "wait") {
        call_form = "wait(seconds)";
    } else if (function_name == "end_sim") {
        call_form = "end_sim(\"type\", \"reason\", \"message\")";
    }

    bool is_redefined = function.token_before().text == "function" || function.token_before().text == "local" ||
                        function.token_after().text == "=" || function.token_after().text == "in";

    if (is_redefined == true) {
        return "'" + function_name + "' is already the name of a sim function";
    }

    LuaCallReader call(function.text_after());
    LuaArgumentText argument;

    if (call.is_a_call() == false) {
        return "'" + function_name + "' can only be called directly, as " + call_form + ", so that it can be checked. "
               "Nothing else can have this name";
    }

    bool has_argument = call.next_argument(argument);

    if (function_name == "wait") {
        LuaArgumentText extra_argument;

        if (has_argument == false || call.next_argument(extra_argument) == true) {
            return "wait() only takes a number of seconds";
        }

        return check_seconds(function_name, argument);
    }

    if (function_name == "cmd_sim_time" && has_argument == true) {
        std::string time_error = check_seconds(function_name, argument);

        if (time_error.empty() == false) {
            return time_error;
        }

        has_argument = call.next_argument(argument);
    }

    if (has_argument == false || argument.is_quoted_name == false) {
        return "The name must be written in quotes, as " + call_form + ", so that it can be checked";
    }

    std::string name = text_in_quotes(argument.text);

    if (function_name == "end_sim") {
        return check_end_sim(name, call);
    }

    if (function_name != "get_tlm") {
        return check_arguments(name, call, command_registry);
    }

    if (io_registry.find_tlm(name) == nullptr) {
        return io_registry.unknown_tlm_message(name);
    }

    if (call.next_argument(argument) == true) {
        return "get_tlm() only takes a name";
    }

    return "";
}

std::string LuaScript::check_seconds(const std::string& function_name, const LuaArgumentText& argument) {
    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();
    std::string text = std::string(argument.text);

    if (argument.is_constant == false) {
        return "";
    }

    if (push_constant(state.get(), text) == false || lua_type(state.get(), -1) != LUA_TNUMBER) {
        if (function_name == "wait") {
            return "wait() takes a number of seconds, got " + text;
        }

        return "cmd_sim_time() takes a sim time in seconds first, got " + text;
    }

    double seconds = lua_tonumber(state.get(), -1);

    if (LuaScriptRun::is_a_time(seconds) == false) {
        return text + " is not a time in seconds";
    }

    if (function_name == "wait" && seconds < 0.0) {
        return "wait() cannot wait " + text + " seconds";
    }

    return "";
}

std::string LuaScript::check_end_sim(const std::string& type_name, const LuaCallReader& call) {
    LuaCallReader other_arguments = call;
    LuaArgumentText argument;
    std::string reason_name = LuaScriptRun::default_stop_reason;

    if (other_arguments.next_argument(argument) == true && argument.text != "nil") {
        if (argument.is_quoted_name == false) {
            return "The reason must be written in quotes, as end_sim(\"type\", \"reason\", \"message\"), so that it can be checked";
        }

        reason_name = text_in_quotes(argument.text);
    }

    if (other_arguments.next_argument(argument) == true && argument.is_constant == true && argument.text != "nil") {
        std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

        if (push_constant(state.get(), argument.text) == false || lua_isstring(state.get(), -1) == 0) { // Also true for a number
            return "The message of end_sim() must be text, got " + std::string(argument.text);
        }
    }

    if (other_arguments.next_argument(argument) == true) {
        return "end_sim() only takes a type, a reason and a message";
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

        if (argument.is_constant == false) {
            continue;
        }

        if (push_constant(state.get(), argument.text) == false) {
            return "Argument " + std::to_string(i + 1) + " of '" + command_name + "' has no value: " + std::string(argument.text);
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
