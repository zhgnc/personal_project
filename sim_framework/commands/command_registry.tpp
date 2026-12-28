#ifndef COMMAND_REGISTRY_TPP
#define COMMAND_REGISTRY_TPP

#include "command_registry.hpp"

template<typename Function>
void CommandRegistry::def(const std::string& command_name, const Function& command_code) {
    constexpr bool arguments_have_types = requires { std::function(command_code); };

    static_assert(arguments_have_types == true, "cmd.def() takes a lambda with a written out type for every argument, not `auto`");

    if constexpr (arguments_have_types == true) {
        add_command(command_name, std::function(command_code)); // std::function works out the lambda's return and argument types
    }
}

template<typename Return, typename... Arguments>
void CommandRegistry::add_command(const std::string& command_name, const std::function<Return(Arguments...)>& command_code) {
    static_assert(std::is_same_v<Return, bool> == true, "Commands must return true (accepted) or false (rejected)");
    static_assert(sizeof...(Arguments) <= SimConfig::max_command_argument_number, "Increase SimConfig::max_command_argument_number");

    throw_if_command_storage_full(command_name);

    if (check_command_name_is_valid(command_name) == false) {
        return;
    }

    if (check_command_name_is_unique(command_name) == false) {
        return;
    }

    if (check_command_name_fits(command_name) == false) {
        return;
    }

    CommandRecord& record = command_records[command_record_count];

    record.owner_app      = declared_app_names[declared_app_count - 1];
    record.command_name   = command_name;
    record.full_name      = record.owner_app + "." + command_name;
    record.argument_types = {describe_command_argument<std::decay_t<Arguments>>()...};
    record.argument_count = sizeof...(Arguments);

    record.command_code = [command_code](const CommandArguments& arguments) -> bool {
        return run_command_code(command_code, arguments, std::index_sequence_for<Arguments...>{});
    };

    command_record_count++;
}

template<typename Return, typename... Arguments, std::size_t... indices>
Return CommandRegistry::run_command_code(const std::function<Return(Arguments...)>& command_code,
                                         [[maybe_unused]] const CommandArguments& arguments, std::index_sequence<indices...>) {
    return command_code(CommandArgument<std::decay_t<Arguments>>::build(arguments.values[indices])...);
}

#endif
