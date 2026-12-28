#include "command_registry.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <sstream>
#include <stdexcept>

#include "../utilities/describe_exception.hpp"

void CommandRegistry::add_app(const std::string& app_name) {
    bool app_storage_is_full = declared_app_count >= SimConfig::max_app_number;

    if (app_storage_is_full == true) {
        throw std::logic_error(SimConfig::capacity_message("CommandRegistry: Adding app '" + app_name + "'",
                                                           "max_app_number", SimConfig::max_app_number));
    }

    declared_app_names[declared_app_count] = app_name;
    declared_app_count++;
}

void CommandRegistry::throw_if_errors() const {
    definition_report.throw_if_errors("[COMMANDS] Command definitions:");
}

void CommandRegistry::attach_log(CommandLog& log) {
    command_log = &log;
}

void CommandRegistry::end_run() {
    run_has_ended = true;
    command_log   = nullptr;
}

bool CommandRegistry::send_command(const std::string& full_name, const CommandArguments& arguments) {
    std::string error = check_command(full_name, arguments);

    if (error.empty() == false) {
        throw std::runtime_error("[COMMANDS] " + error);
    }

    const CommandRecord& record = command_records[find_command_index(full_name)];
    bool command_was_accepted   = false;

    try {
        command_was_accepted = record.command_code(arguments); // User defined code
    } catch (...) {
        if (command_log != nullptr) {
            command_log->record_failure(full_name);
        }

        throw std::runtime_error("[COMMANDS] Command '" + full_name + "' failed: " + describe_exception());
    }

    if (command_log != nullptr) {
        command_log->record(full_name, command_was_accepted);
    }

    return command_was_accepted;
}

std::string CommandRegistry::check_command(const std::string& full_name, const CommandArguments& arguments) const {
    if (run_has_ended == true) {
        return "Command '" + full_name + "' was sent after the run ended";
    }

    std::string error = check_argument_count(full_name, arguments.values.size());

    for (std::size_t i = 0; i < arguments.values.size() && error.empty() == true; i++) {
        error = check_argument(full_name, i, arguments.values[i]);
    }

    return error;
}

bool CommandRegistry::has_command(const std::string& full_name) const {
    return find_command_index(full_name) != command_record_count;
}

std::size_t CommandRegistry::argument_count(const std::string& full_name) const {
    if (has_command(full_name) == false) {
        return 0;
    }

    return command_records[find_command_index(full_name)].argument_types.size();
}

std::string CommandRegistry::check_argument_count(const std::string& full_name, std::size_t sent_argument_count) const {
    if (has_command(full_name) == false) {
        return unknown_command_message(full_name);
    }

    if (sent_argument_count != argument_count(full_name)) {
        return signature_of(command_records[find_command_index(full_name)]) + " takes " + std::to_string(argument_count(full_name)) +
               " argument(s), got " + std::to_string(sent_argument_count);
    }

    return "";
}

// check_argument_count() has already passed
std::string CommandRegistry::check_argument(const std::string& full_name, std::size_t argument_index, const CommandValue& value) const {
    const CommandRecord& record = command_records[find_command_index(full_name)];
    std::string value_error     = check_value(record.argument_types[argument_index], value);

    if (value_error.empty() == true) {
        return "";
    }

    return signature_of(record) + ": Argument " + std::to_string(argument_index + 1) + " must be " + value_error;
}

std::size_t CommandRegistry::largest_argument_count() const {
    std::size_t largest = 0;

    for (std::size_t i = 0; i < command_record_count; i++) {
        largest = std::max(largest, command_records[i].argument_types.size());
    }

    return largest;
}

std::size_t CommandRegistry::largest_number_count() const {
    std::size_t largest = 0;

    for (std::size_t i = 0; i < command_record_count; i++) {
        std::size_t number_count = 0;

        for (const CommandArgumentType& type : command_records[i].argument_types) {
            number_count += type.rows * type.columns;
        }

        largest = std::max(largest, number_count);
    }

    return largest;
}

std::string CommandRegistry::check_value(const CommandArgumentType& type, const CommandValue& value) {
    bool kind_matches  = value.is_bool == type.is_bool;
    bool shape_matches = value.rows == type.rows && value.columns == type.columns;

    if (kind_matches == false || shape_matches == false) {
        return type.type_name + ", got a " + describe_value(value);
    }

    bool number_count_matches = value.numbers.size() == value.rows * value.columns; // Otherwise build() would read past the end

    if (number_count_matches == false) {
        return type.type_name + ", got " + std::to_string(value.numbers.size()) + " number(s) for a " +
               std::to_string(value.rows) + "x" + std::to_string(value.columns) + " value";
    }

    if (type.is_bool == true) {
        return "";
    }

    for (std::size_t i = 0; i < type.rows * type.columns; i++) {
        bool number_is_finite   = std::isfinite(value.numbers[i]);
        bool number_is_whole    = std::floor(value.numbers[i]) == value.numbers[i];
        bool number_is_in_range = value.numbers[i] >= type.lowest && value.numbers[i] <= type.highest;

        if (number_is_finite == false) {
            return type.type_name + ", got " + number_text(value, i) + ", which is not a finite number";
        }

        if (type.whole_numbers == true && number_is_whole == false) {
            return type.type_name + ", got " + number_text(value, i) + ", which is not a whole number";
        }

        if (number_is_in_range == false) {
            return type.type_name + ", got " + number_text(value, i) + ", which is outside " +
                   std::format("{} to {}", type.lowest, type.highest);
        }
    }

    return "";
}

void CommandRegistry::throw_if_command_storage_full(const std::string& command_name) const {
    bool command_storage_is_full = command_record_count >= SimConfig::max_cmds_for_all_apps;

    if (command_storage_is_full == true) {
        throw std::logic_error(SimConfig::capacity_message(
            "CommandRegistry: Defining command '" + declared_app_names[declared_app_count - 1] + "." + command_name + "'",
            "max_cmds_for_all_apps", SimConfig::max_cmds_for_all_apps));
    }
}

bool CommandRegistry::check_command_name_is_valid(const std::string& command_name) {
    NameViolation name_violation = NameRules::violation(command_name);

    if (name_violation != NameViolation::None) {
        definition_report.record_error(declared_app_names[declared_app_count - 1] + ": Command name '" + command_name +
                                       "' is invalid: " + NameRules::message(name_violation));
        return false;
    }

    return true;
}

bool CommandRegistry::check_command_name_is_unique(const std::string& command_name) {
    const std::string& app_name       = declared_app_names[declared_app_count - 1];
    bool command_name_already_defined = find_command_index(app_name + "." + command_name) != command_record_count;

    if (command_name_already_defined == true) {
        definition_report.record_error(app_name + ": Command '" + command_name + "' is defined more than once");
        return false;
    }

    return true;
}

// The command log stores full names in a fixed number of characters
bool CommandRegistry::check_command_name_fits(const std::string& command_name) {
    std::string full_name = declared_app_names[declared_app_count - 1] + "." + command_name;
    bool name_is_too_long = full_name.size() > SimConfig::max_cmd_name_length;

    if (name_is_too_long == true) {
        definition_report.record_error(SimConfig::capacity_message("Command name '" + full_name + "'", "max_cmd_name_length",
                                                                   SimConfig::max_cmd_name_length));
        return false;
    }

    return true;
}

std::size_t CommandRegistry::find_command_index(const std::string& full_name) const {
    for (std::size_t i = 0; i < command_record_count; i++) {
        if (command_records[i].full_name == full_name) {
            return i;
        }
    }

    return command_record_count;
}

std::string CommandRegistry::unknown_command_message(const std::string& full_name) const {
    std::string message  = "There is no command '" + full_name + "'";
    std::string app_name = full_name.substr(0, full_name.find('.'));

    bool app_exists = false;

    for (std::size_t i = 0; i < declared_app_count; i++) {
        if (declared_app_names[i] == app_name) {
            app_exists = true;
        }
    }

    if (app_exists == false) {
        return message + ": No enabled app is named '" + app_name + "' (commands are sent as 'app_name.command_name')";
    }

    std::string app_commands;

    for (std::size_t i = 0; i < command_record_count; i++) {
        if (command_records[i].owner_app != app_name) {
            continue;
        }

        if (app_commands.empty() == false) {
            app_commands += ", ";
        }

        app_commands += command_records[i].command_name;
    }

    if (app_commands.empty() == true) {
        return message + ": App '" + app_name + "' defines no commands";
    }

    return message + " (commands of '" + app_name + "': " + app_commands + ")";
}

std::string CommandRegistry::command_report() const {
    std::ostringstream out;

    out << "[COMMANDS] " << command_record_count << " command(s)\n\n";

    for (std::size_t i = 0; i < command_record_count; i++) {
        out << "    " << signature_of(command_records[i]) << "\n";
    }

    return out.str();
}

std::string CommandRegistry::signature_of(const CommandRecord& record) {
    std::string signature = record.full_name + "(";

    for (std::size_t i = 0; i < record.argument_types.size(); i++) {
        if (i > 0) {
            signature += ", ";
        }

        signature += record.argument_types[i].type_name;
    }

    return signature + ")";
}

std::string CommandRegistry::describe_value(const CommandValue& value) {
    std::string element = "number";

    if (value.is_bool == true) {
        element = "bool";
    }

    if (value.columns > 1) {
        return std::to_string(value.rows) + "x" + std::to_string(value.columns) + " matrix of " + element + "s";
    }

    if (value.rows > 1) {
        return "list of " + std::to_string(value.rows) + " " + element + "s";
    }

    return element;
}

std::string CommandRegistry::number_text(const CommandValue& value, std::size_t index) {
    if (value.is_bool == true) {
        return std::format("{}", value.numbers[index] != 0.0);
    }

    return std::format("{}", value.numbers[index]);
}
