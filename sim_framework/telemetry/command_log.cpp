#include "command_log.hpp"

CommandLog::CommandLog(Logger& shared_sim_logger, const double& current_sim_time_sec)
    : logger(shared_sim_logger)  // Reference members cannot be assigned in the constructor body
{
    logger.add_group(group_path);
    logger.add_event_dataset("sim_time_sec", group_path, current_sim_time_sec);
    logger.add_event_dataset("command",      group_path, command);
    logger.add_event_dataset("arguments",    group_path, arguments);
    logger.add_event_dataset("accepted",     group_path, accepted);
}

void CommandLog::record(const std::string& full_name, const std::string& arguments_text, bool was_accepted) {
    command   = full_name;
    arguments = arguments_text;
    accepted  = was_accepted;

    logger.log_event(group_path);
}
