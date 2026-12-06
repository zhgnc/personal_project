#include "recorder.hpp"

void Recorder::configure(Logger& logger, 
                         const IoRegistry& io_registry, 
                         const std::array<AppTlmSettings, SimConfig::max_app_number>& tlm_settings) {

    // Every app that is not off gets a group, so the file always says how it was recorded
    for (std::size_t i = 0; i < io_registry.app_count(); i++) {
        bool recording_is_off = tlm_settings[i].level == AppTlmLevel::Off;

        if (recording_is_off == true) {
            continue;
        }

        add_app_group(logger, "/" + io_registry.app_name_at(i), tlm_settings[i]);
    }

    for (std::size_t i = 0; i < io_registry.port_count(); i++) {
        const PortRecord& record       = io_registry.port_at(i);
        const AppTlmSettings& settings = tlm_settings[record.owner_app_numerical_index];

        bool port_is_recorded = should_record(record, settings);

        if (port_is_recorded == false) {
            continue;
        }

        record.add_dataset(logger, record, "/" + record.owner_app, settings.rate_hz);
    }
}

void Recorder::add_app_group(Logger& logger, const std::string& group_path, const AppTlmSettings& settings) {
    logger.add_group(group_path);
    logger.write_attribute(group_path, "class",             settings.class_name);
    logger.write_attribute(group_path, "execution_rate_hz", settings.execution_rate_hz);
    logger.write_attribute(group_path, "tlm_level",         tlm_level_to_string(settings.level));
    logger.write_attribute(group_path, "tlm_rate_hz",       settings.rate_hz);
}

// Inputs are never recorded because the output feeding them already is
bool Recorder::should_record(const PortRecord& record, const AppTlmSettings& settings) {
    bool port_is_input       = record.is_input() == true;
    bool recording_is_off    = settings.level == AppTlmLevel::Off;
    bool debug_port_excluded = record.kind == PortKind::TlmDebug && settings.level != AppTlmLevel::Debug;

    bool record_port = port_is_input == false && 
                       recording_is_off == false && 
                       debug_port_excluded == false;

    return record_port;
}
