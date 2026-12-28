#include "command_log.hpp"

CommandLog::CommandLog(Logger& shared_sim_logger, const double& current_sim_time_sec)
    : logger(shared_sim_logger)  // Reference members cannot be assigned in the constructor body
{
    group_path = "/" + std::string(group_name);

    logger.add_group(group_path);
    logger.add_event_dataset("sim_time_sec",     group_path, current_sim_time_sec);
    logger.add_event_dataset("cmd_name",         group_path, cmd_name);
    logger.add_event_dataset("cmd_accept_count", group_path, cmd_accept_count);
    logger.add_event_dataset("cmd_reject_count", group_path, cmd_reject_count);
}

void CommandLog::record(const std::string& full_name, bool was_accepted) {
    cmd_name.set(full_name);

    if (was_accepted == true) {
        cmd_accept_count++;
    } else {
        cmd_reject_count++;
    }

    logger.log_event(group_path);
}

void CommandLog::record_failure(const std::string& full_name) {
    cmd_name.set(full_name);
    logger.log_event(group_path);
}
