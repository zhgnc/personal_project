#include "lua_script.hpp"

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

    std::unique_ptr<lua_State, LuaStateCloser> state = make_lua_state();

    bool syntax_is_valid = luaL_loadbufferx(state.get(), file.text.data(), file.text.size(), ("@" + file.label).c_str(), "t") == LUA_OK;

    if (syntax_is_valid == false) {
        load_error = lua_tostring(state.get(), -1);
    }
}

void LuaScript::check(ErrorReport& report) const {
    if (load_error.empty() == false) {
        report.record_error(load_error);
    }
}
