#ifndef COMMAND_DATA_HPP
#define COMMAND_DATA_HPP

// The data structures of the sim framework's commands. Nothing here depends on
// the language a command is sent from: every sender fills in CommandArguments.

#include <array>
#include <cstddef>
#include <functional>
#include <string>

#include "../sim_config.hpp"

// One argument as it was sent, before it is converted to the command's own type
struct CommandValue {
    bool is_bool        = false;
    std::size_t rows    = 1;
    std::size_t columns = 1;
    std::array<double, SimConfig::max_command_argument_elements> numbers{}; // Row by row. A bool is 0 or 1
};

struct CommandArguments {
    std::array<CommandValue, SimConfig::max_command_argument_number> values;
    std::size_t count = 0;
};

// What one argument of a command accepts
struct CommandArgumentType {
    std::string type_name;
    std::size_t rows    = 1;
    std::size_t columns = 1;
    bool is_bool        = false;
    bool whole_numbers  = false;
    double lowest       = 0.0; // Only checked for whole numbers
    double highest      = 0.0;
};

struct CommandRecord {
    std::string owner_app;
    std::string command_name;
    std::string full_name; // 'app_name.command_name'
    std::array<CommandArgumentType, SimConfig::max_command_argument_number> argument_types;
    std::size_t argument_count = 0;
    std::function<bool(const CommandArguments&)> command_code; // Converts the arguments, then runs the app's code
};

#endif
