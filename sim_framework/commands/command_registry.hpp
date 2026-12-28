#ifndef COMMAND_REGISTRY_HPP
#define COMMAND_REGISTRY_HPP

// Holds every command the apps of one simulation run define in
// declare_commands(), and runs one when it is sent by its full name,
// 'app_name.command_name'.
//
// A sent command runs right away and returns true (accepted) or false
// (rejected). A command that does not exist, or arguments that do not match it,
// is a mistake in the sender and throws instead.
//
// Like IoRegistry, each Monte Carlo run has its own instance.

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>

#include "command_argument.hpp"
#include "command_data.hpp"
#include "../messaging/error_report.hpp"
#include "../sim_config.hpp"
#include "../telemetry/command_log.hpp"
#include "../utilities/name_rules.hpp"

class CommandRegistry {
public:
    // Declaration API (called from an app's declare_commands())
    template<typename Function>
    void def(const std::string& command_name, const Function& command_code);

    // Sim Framework API
    void add_app(const std::string& app_name); // Every command defined after this call belongs to this app
    void throw_if_errors() const;
    void attach_log(CommandLog& log);
    void end_run(); // Called before the log's file closes. Sending after this is a mistake in the sender

    std::string check_command(const std::string& full_name, const CommandArguments& arguments) const; // Empty when it can be sent
    bool send_command(const std::string& full_name, const CommandArguments& arguments);

    // The parts of check_command(), for a sender that does not know every value yet
    bool has_command(const std::string& full_name) const;
    std::size_t argument_count(const std::string& full_name) const; // 0 when there is no such command
    std::string check_argument_count(const std::string& full_name, std::size_t sent_argument_count) const;
    std::string check_argument(const std::string& full_name, std::size_t argument_index, const CommandValue& value) const;

    // The most any one command takes, for a sender's buffers
    std::size_t largest_argument_count() const;
    std::size_t largest_number_count() const;

    std::size_t command_count() const { return command_record_count; }
    std::string command_report() const;

private:
    template<typename Return, typename... Arguments>
    void add_command(const std::string& command_name, const std::function<Return(Arguments...)>& command_code);

    template<typename Return, typename... Arguments, std::size_t... indices>
    static Return run_command_code(const std::function<Return(Arguments...)>& command_code, const CommandArguments& arguments,
                                   std::index_sequence<indices...>);

    // Definition checks
    void throw_if_command_storage_full(const std::string& command_name) const;
    bool check_command_name_is_valid(const std::string& command_name);
    bool check_command_name_is_unique(const std::string& command_name);
    bool check_command_name_fits(const std::string& command_name);

    // Sending checks
    std::size_t find_command_index(const std::string& full_name) const; // Command count when not found
    std::string unknown_command_message(const std::string& full_name) const;
    static std::string check_value(const CommandArgumentType& type, const CommandValue& value);

    // Text for messages and the report
    static std::string signature_of(const CommandRecord& record);
    static std::string describe_value(const CommandValue& value);
    static std::string number_text(const CommandValue& value, std::size_t index);

    std::array<CommandRecord, SimConfig::max_cmds_for_all_apps> command_records;
    std::size_t command_record_count = 0;

    std::array<std::string, SimConfig::max_app_number> declared_app_names;
    std::size_t declared_app_count = 0;

    ErrorReport definition_report;
    CommandLog* command_log = nullptr;
    bool run_has_ended      = false;
};

#include "command_registry.tpp"

#endif
