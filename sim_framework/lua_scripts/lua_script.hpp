#ifndef LUA_SCRIPT_HPP
#define LUA_SCRIPT_HPP

// The text of one script and of every file it loads with require(), and the check that runs
// before the sim starts. A misspelled name would otherwise stay hidden until the script
// reaches that line, which can be hours into a run or in only a few of the runs.
//
// The last line of every script must be one of these, so that a script always says what happens
// when it gets there. A file loaded with require() does not need one:
//
//   return "repeat"    start over from the top on the next step
//   return "done"      do nothing for the rest of the run
//
// The check reads the text instead of running it, so it needs to see each name:
//   - cmd, cmd_sim_time, get_tlm and end_sim are called directly, with the name in quotes
//   - require() is given a file name in quotes
//
// Every command, telemetry point, stop type and stop reason must exist, the number of arguments
// must match, and a value that is written out (not computed) must be one the command takes.
// Computed values are checked when they are sent.
//
// Read once at startup and then never changed, so every run can share it.

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "../commands/command_registry.hpp"
#include "../messaging/error_report.hpp"
#include "../messaging/io_registry.hpp"
#include "../sim_config.hpp"
#include "lua_tokenizer.hpp"

struct LuaFile {
    std::string module_name; // What require() calls it. Empty for the script itself
    std::string label;       // Its path from the script's folder, which Lua's messages start with
    std::string text;
};

class LuaScript {
public:
    static constexpr const char* repeat_ending = "repeat";
    static constexpr const char* done_ending   = "done";

    explicit LuaScript(const std::string& path_to_script);

    // Records every problem in the script, including the ones found while reading it
    void check(const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const;

    const LuaFile& main_file() const { return files[0]; }
    const LuaFile& file_at(std::size_t index) const { return files[index]; }
    std::size_t file_count() const { return stored_file_count; }

private:
    void add_file(const std::string& module_name, const std::string& label, const std::string& requested_at);
    void check_last_line();
    void add_required_files(std::size_t file_index);
    bool has_module(const std::string& module_name) const;

    void check_call(const LuaFile& file, const LuaToken& function, const LuaTokenizer& after_function,
                    const CommandRegistry& command_registry, const IoRegistry& io_registry, ErrorReport& report) const;
    static std::string check_sim_time(const LuaArgumentText& argument);
    static std::string check_stop_names(const std::string& type_name, const LuaCallReader& call);
    static std::string check_arguments(const std::string& command_name, const LuaCallReader& call, const CommandRegistry& registry);

    std::string folder;
    std::array<LuaFile, SimConfig::max_files_per_script> files;
    std::size_t stored_file_count = 0;

    ErrorReport load_report;
};

#endif
