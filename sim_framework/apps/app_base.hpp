#ifndef APP_BASE_HPP
#define APP_BASE_HPP

// AppBase is what the framework stores and runs. Two kinds of app inherit from it:
//
//   SimAppBase    the C++ apps in a project. See sim_app_base.hpp for how to write one
//   LuaScriptApp  runs a Lua script, and is the only app that can send commands

#include <cstdint>
#include <string>

#include "../sim_main_loop/sim_control.hpp"
#include "../messaging/error_report.hpp"
#include "../messaging/io_declarations.hpp"
#include "../commands/command_declarations.hpp"
#include "../config_parsing/config_declarations.hpp"

class AppBase {
public:
    AppBase(std::string app_of_name, int schedule_priority, const std::string& path_to_config);

    virtual ~AppBase() = default;

    // Every app has these
    virtual void configure_model(ConfigDeclarations& config) = 0;
    virtual void declare_io(IoDeclarations& io) = 0;
    virtual void declare_commands(CommandDeclarations& cmd) = 0;
    virtual void initialize(SimControl& sim_ctrl) = 0;
    virtual void step(SimControl& sim_ctrl) = 0;
    virtual void teardown(SimControl& sim_ctrl) = 0;

    // Only LuaScriptApp does anything with these
    virtual void check_script(const CommandRegistry&, const IoRegistry&, ErrorReport&) const {}
    virtual void start_script(CommandRegistry&, const IoRegistry&, const double&, uint64_t) {}

    // Getters for class variables
    const std::string& name() const { return app_name; }
    int priority() const { return app_priority; }
    const std::string& config_file() const { return config_path; }

private:
    std::string config_path;
    int app_priority;
    std::string app_name;
};

#endif
