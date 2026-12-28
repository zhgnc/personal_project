#ifndef COMMAND_DATA_HPP
#define COMMAND_DATA_HPP

// The data structures of the sim framework's commands. Nothing here depends on
// the language a command is sent from: every sender fills in CommandArguments.

#include <cstddef>
#include <functional>
#include <span>
#include <string>

// One argument as it was sent, before it is converted to the command's own type
struct CommandValue {
    bool is_bool        = false;
    std::size_t rows    = 1;
    std::size_t columns = 1;
    std::span<const double> numbers; // rows * columns of them, row by row. A bool is 0 or 1
};

// These only point at the sender's values and numbers, so a command can have any number of
// arguments of any size without allocating. Both must exist until send_command() returns
using CommandArguments = std::span<const CommandValue>;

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
    std::span<const CommandArgumentType> argument_types; // Points at describe_command_arguments()
    std::function<bool(const CommandArguments&)> command_code; // Converts the arguments, then runs the app's code
};

#endif
