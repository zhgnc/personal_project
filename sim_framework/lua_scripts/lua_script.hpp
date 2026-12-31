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
//   - cmd, cmd_sim_time, get_tlm, wait and end_sim are called directly, with their names in quotes
//   - require() is given a file name in quotes
//
// Every command, telemetry point, stop type, stop reason and function must exist, the number of
// arguments must match, and a value that is written out (not computed) must be one the function
// takes. Computed values are checked when they are used.
//
// Read once at startup and then never changed, so every run can share it.

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "../commands/command_registry.hpp"
#include "../utilities/error_report.hpp"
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
    void check_early_returns();
    void add_required_files(std::size_t file_index);
    std::size_t find_file(const std::string& module_name) const; // stored_file_count when it is not there
    void check_loading_loops();
    static bool is_library(const std::string& module_name);

    void check_names(ErrorReport& report) const;

    // These return what is wrong, or nothing
    static std::string check_call(const std::string& function_name, const LuaWordReader& function,
                                  const CommandRegistry& command_registry, const IoRegistry& io_registry);
    static std::string check_seconds(const std::string& function_name, const LuaArgumentText& argument);
    static std::string check_end_sim(const std::string& type_name, const LuaCallReader& call);
    static std::string check_arguments(const std::string& command_name, const LuaCallReader& call, const CommandRegistry& registry);

    static constexpr std::size_t max_file_count = SimConfig::max_files_per_script + 1; // The script, then the files it loads

    std::string folder;
    std::array<LuaFile, max_file_count> files;
    std::size_t stored_file_count = 0;
    bool every_file_was_read      = true;

    std::array<std::array<std::size_t, max_file_count>, max_file_count> loaded_on_line = {}; // [file][file it loads], 0 when it does not

    ErrorReport load_report;
};

#endif
