#ifndef COMMAND_LOG_HPP
#define COMMAND_LOG_HPP

// Records every command sent during a run in /cmds. Each command adds one row to
// every dataset, in the order they were sent:
//
//   sim_time_sec   when it was sent
//   command        its full name, 'app_name.command_name'
//   accept_count   commands accepted so far, including this one
//   reject_count   commands rejected so far, including this one

#include <cstdint>
#include <string>

#include "../data_logging/logger.hpp"
#include "../sim_config.hpp"

class CommandLog {
public:
    CommandLog(Logger& shared_sim_logger, const double& current_sim_time_sec);

    void record(const std::string& full_name, bool was_accepted);

    static constexpr const char* group_name = "cmds";

private:
    Logger& logger;
    std::string group_path;

    // The datasets read these when record() is called
    FixedText<SimConfig::max_command_name_length> command;
    uint64_t accept_count = 0;
    uint64_t reject_count = 0;

    CommandLog(const CommandLog&) = delete;
    CommandLog& operator=(const CommandLog&) = delete;
};

#endif
