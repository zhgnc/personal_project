#include "lua_script.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "lua_state.hpp"

LuaScript::LuaScript(const std::string& path_to_script) {
    std::ifstream stream(path_to_script, std::ios::binary);

    if (stream.is_open() == false) {
        load_error = "Cannot read the script file '" + path_to_script + "'";
        return;
    }

    std::ostringstream contents;
    contents << stream.rdbuf();

    file.label = std::filesystem::path(path_to_script).filename().generic_string();
    file.text  = contents.str();

    if (file.text.starts_with("\xEF\xBB\xBF") == true) { // Some Windows editors put this in front of UTF-8 text
        file.text.erase(0, 3);
    }

    load_error = find_syntax_error(file.text);

    if (load_error.empty() == true) {
        load_error = check_last_line();
    }
}

void LuaScript::check(ErrorReport& report) const {
    if (load_error.empty() == false) {
        report.record_error(load_error);
    }
}

std::string LuaScript::find_syntax_error(const std::string& text) const {
    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

    bool syntax_is_valid = luaL_loadbufferx(state.get(), text.data(), text.size(), ("@" + file.label).c_str(), "t") == LUA_OK;

    if (syntax_is_valid == true) {
        return "";
    }

    return lua_tostring(state.get(), -1);
}

// Blank lines and one line comments can follow the last line
std::string LuaScript::check_last_line() const {
    std::istringstream lines(file.text);
    std::string line;
    std::string last_line;
    std::size_t line_number      = 0;
    std::size_t last_line_number = 1;

    while (std::getline(lines, line)) {
        line_number++;
        line.erase(std::min(line.find("--"), line.size()));
        line.erase(0, line.find_first_not_of(" \t\r"));
        line.erase(line.find_last_not_of(" \t\r") + 1);

        if (line.empty() == false) {
            last_line        = line;
            last_line_number = line_number;
        }
    }

    std::replace(last_line.begin(), last_line.end(), '\'', '"');

    bool line_is_valid = last_line == std::string("return \"") + repeat_ending + "\"" || last_line == std::string("return \"") + done_ending + "\"";

    // Lua allows nothing after a return, so if more code can follow then the line is inside a block comment
    bool line_is_code = find_syntax_error(file.text + "\nlocal after_return").empty() == false;

    if (line_is_valid == true && line_is_code == true) {
        return "";
    }

    return file.label + ":" + std::to_string(last_line_number) + ": The last line of a script must be return \"" + repeat_ending +
           "\" (start over on the next step) or return \"" + done_ending + "\"";
}
