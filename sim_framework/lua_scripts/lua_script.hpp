#ifndef LUA_SCRIPT_HPP
#define LUA_SCRIPT_HPP

// The text of one script. Read once at startup and then never changed, so every run can share it

#include <string>

#include "../messaging/error_report.hpp"

struct LuaFile {
    std::string label; // Its file name, which Lua's messages start with
    std::string text;
};

class LuaScript {
public:
    explicit LuaScript(const std::string& path_to_script);

    void check(ErrorReport& report) const; // Records why the script cannot run, e.g. a syntax error

    const LuaFile& main_file() const { return file; }

private:
    LuaFile file;
    std::string load_error; // Kept until check(), so every script's problems are reported together
};

#endif
