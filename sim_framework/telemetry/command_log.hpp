#ifndef COMMAND_LOG_HPP
#define COMMAND_LOG_HPP

// Records every command sent during a run in /sim/commands, one row per command
// in the order they were sent.

#include <string>

#include "../data_logging/logger.hpp"

class CommandLog {
public:
    CommandLog(Logger& shared_sim_logger, const double& current_sim_time_sec);

    void record(const std::string& full_name, const std::string& arguments_text, bool was_accepted);

private:
    Logger& logger;

    // The datasets read these when record() is called
    std::string command;
    std::string arguments;
    bool accepted = false;

    static constexpr const char* group_path = "/sim/commands";

    CommandLog(const CommandLog&) = delete;
    CommandLog& operator=(const CommandLog&) = delete;
};

#endif
