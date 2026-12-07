#include "sim_app_base.hpp"

SimAppBase::SimAppBase(std::string app_of_name,
                       int schedule_priority,
                       const std::string& path_to_config) {
    app_name     = app_of_name;
    app_priority = schedule_priority;
    config_path  = path_to_config;
}
