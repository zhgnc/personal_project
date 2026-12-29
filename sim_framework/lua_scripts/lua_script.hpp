#ifndef LUA_SCRIPT_HPP
#define LUA_SCRIPT_HPP

// The text of one script. Read once at startup and then never changed, so every run can share it.
//
// The last line of every script must be one of these, so that a script always says what happens
// when it gets there:
//
//   return "repeat"    start over from the top on the next step
//   return "done"      do nothing for the rest of the run

#include <string>

#include "../messaging/error_report.hpp"

struct LuaFile {
    std::string label; // Its file name, which Lua's messages start with
    std::string text;
};

class LuaScript {
public:
    static constexpr const char* repeat_ending = "repeat";
    static constexpr const char* done_ending   = "done";

    explicit LuaScript(const std::string& path_to_script);

    void check(ErrorReport& report) const; // Records why the script cannot run, e.g. a syntax error

    const LuaFile& main_file() const { return file; }

private:
    std::string find_syntax_error(const std::string& text) const; // Empty when there is none
    std::string check_last_line() const;

    LuaFile file;
    std::string load_error; // Kept until check(), so every script's problems are reported together
};

#endif
