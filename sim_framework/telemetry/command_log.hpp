#ifndef COMMAND_LOG_HPP
#define COMMAND_LOG_HPP

// Records every command sent during a run in /cmds. Each command adds one row to
// every dataset, in the order they were sent:
//
//   sim_time_sec       when it was sent
//   cmd_name           its full name, 'app_name.command_name'
//   cmd_accept_count   commands accepted so far, including this one
//   cmd_reject_count   commands rejected so far, including this one
//
// Neither count goes up for a command whose code threw an exception.

#include <cstdint>
#include <string>

#include "../data_logging/logger.hpp"
#include "../sim_config.hpp"

class CommandLog {
public:
    CommandLog(Logger& shared_sim_logger, const double& current_sim_time_sec);

    void record(const std::string& full_name, bool was_accepted);
    void record_failure(const std::string& full_name); // Its code threw an exception

    static constexpr const char* group_name = "cmds";

private:
    Logger& logger;
    std::string group_path;

    // The datasets read these when record() is called
    FixedText<SimConfig::max_cmd_name_length> cmd_name;
    uint64_t cmd_accept_count = 0;
    uint64_t cmd_reject_count = 0;

    CommandLog(const CommandLog&) = delete;
    CommandLog& operator=(const CommandLog&) = delete;
};

#endif
