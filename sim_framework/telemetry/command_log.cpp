#include "command_log.hpp"

CommandLog::CommandLog(Logger& shared_sim_logger, const double& current_sim_time_sec)
    : logger(shared_sim_logger)  // Reference members cannot be assigned in the constructor body
{
    group_path = "/" + std::string(group_name);

    logger.add_group(group_path);
    logger.add_event_dataset("sim_time_sec", group_path, current_sim_time_sec);
    logger.add_event_dataset("command",      group_path, command);
    logger.add_event_dataset("accept_count", group_path, accept_count);
    logger.add_event_dataset("reject_count", group_path, reject_count);
}

void CommandLog::record(const std::string& full_name, bool was_accepted) {
    command.set(full_name);

    if (was_accepted == true) {
        accept_count++;
    } else {
        reject_count++;
    }

    logger.log_event(group_path);
}
