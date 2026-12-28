#include "command_registry.hpp"

#include <cmath>
#include <format>
#include <sstream>
#include <stdexcept>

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

bool CommandRegistry::send_command(const std::string& full_name, const CommandArguments& arguments) {
    std::string error = check_command(full_name, arguments);

    if (error.empty() == false) {
        throw std::runtime_error("[COMMANDS] " + error);
    }

    const CommandRecord& record = command_records[find_command_index(full_name)];
    bool command_was_accepted   = record.command_code(arguments); // User defined code

    if (command_log != nullptr) {
        command_log->record(full_name, arguments_text(arguments), command_was_accepted);
    }

    return command_was_accepted;
}

std::string CommandRegistry::check_command(const std::string& full_name, const CommandArguments& arguments) const {
    std::size_t command_index  = find_command_index(full_name);
    bool command_was_not_found = command_index == command_record_count;

    if (command_was_not_found == true) {
        return unknown_command_message(full_name);
    }

    const CommandRecord& record = command_records[command_index];

    if (arguments.count != record.argument_count) {
        return signature_of(record) + " takes " + std::to_string(record.argument_count) + " argument(s), got " +
               std::to_string(arguments.count);
    }

    for (std::size_t i = 0; i < record.argument_count; i++) {
        std::string argument_error = check_argument(record.argument_types[i], arguments.values[i]);

        if (argument_error.empty() == false) {
            return signature_of(record) + ": Argument " + std::to_string(i + 1) + " must be " + argument_error;
        }
    }

    return "";
}

std::string CommandRegistry::check_argument(const CommandArgumentType& type, const CommandValue& value) {
    bool kind_matches  = value.is_bool == type.is_bool;
    bool shape_matches = value.rows == type.rows && value.columns == type.columns;

    if (kind_matches == false || shape_matches == false) {
        return type.type_name + ", got a " + describe_value(value);
    }

    if (type.whole_numbers == false || type.is_bool == true) {
        return "";
    }

    for (std::size_t i = 0; i < type.rows * type.columns; i++) {
        bool number_is_whole    = std::floor(value.numbers[i]) == value.numbers[i];
        bool number_is_in_range = value.numbers[i] >= type.lowest && value.numbers[i] <= type.highest;

        if (number_is_whole == false) {
            return type.type_name + ", got " + number_text(value, i) + ", which is not a whole number";
        }

        if (number_is_in_range == false) {
            return type.type_name + ", got " + number_text(value, i) + ", which is outside " +
                   std::format("{:.0f} to {:.0f}", type.lowest, type.highest);
        }
    }

    return "";
}

void CommandRegistry::throw_if_command_storage_full(const std::string& command_name) const {
    bool command_storage_is_full = command_record_count >= SimConfig::max_command_number;

    if (command_storage_is_full == true) {
        throw std::logic_error(SimConfig::capacity_message(
            "CommandRegistry: Defining command '" + declared_app_names[declared_app_count - 1] + "." + command_name + "'",
            "max_command_number", SimConfig::max_command_number));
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

    for (std::size_t i = 0; i < record.argument_count; i++) {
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

std::string CommandRegistry::value_text(const CommandValue& value) {
    bool value_is_one_number = value.rows == 1 && value.columns == 1;
    bool value_is_matrix     = value.columns > 1;

    if (value_is_one_number == true) {
        return number_text(value, 0);
    }

    std::string text = "{";

    for (std::size_t row = 0; row < value.rows; row++) {
        if (row > 0) {
            text += ", ";
        }

        if (value_is_matrix == true) {
            text += "{";
        }

        for (std::size_t column = 0; column < value.columns; column++) {
            if (column > 0) {
                text += ", ";
            }

            text += number_text(value, row * value.columns + column);
        }

        if (value_is_matrix == true) {
            text += "}";
        }
    }

    return text + "}";
}

std::string CommandRegistry::arguments_text(const CommandArguments& arguments) {
    std::string text;

    for (std::size_t i = 0; i < arguments.count; i++) {
        if (i > 0) {
            text += ", ";
        }

        text += value_text(arguments.values[i]);
    }

    return text;
}
