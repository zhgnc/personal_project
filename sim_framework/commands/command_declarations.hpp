#ifndef COMMAND_DECLARATIONS_HPP
#define COMMAND_DECLARATIONS_HPP

// What a sim app is handed inside declare_commands().
//
//   cmd.def("set_arw", [this](double sigma) {
//       if (sigma < 0.0) {
//           return false; // Rejected
//       }
//
//       gyro.config.arw_1_sigma = sigma;
//       return true;      // Accepted
//   });

#include <string>

#include "command_registry.hpp"

class CommandDeclarations {
public:
    explicit CommandDeclarations(CommandRegistry& registry) : wrapped_registry(registry) {}

    template<typename Function>
    void def(const std::string& command_name, const Function& command_code) {
        wrapped_registry.def(command_name, command_code);
    }

private:
    CommandRegistry& wrapped_registry;
};

#endif
