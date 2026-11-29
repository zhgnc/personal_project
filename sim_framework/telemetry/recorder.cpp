#include "recorder.hpp"

void Recorder::configure(Logger& logger, 
                         const IoRegistry& io_registry, 
                         const std::array<AppTlmSettings, SimConfig::max_app_number>& tlm_settings) {

    for (std::size_t i = 0; i < io_registry.port_count(); i++) {
        const PortRecord& record       = io_registry.port_at(i);
        const AppTlmSettings& settings = tlm_settings[record.owner_app_numerical_index];

        bool port_is_recorded = should_record(record, settings);

        if (port_is_recorded == false) {
            continue;
        }

        // Only apps with a recorded port get a group, so the file has no empty groups
        std::string group_path = "/" + record.owner_app;

        logger.add_group(group_path);
        record.add_dataset(logger, record, group_path, settings.rate_hz);
    }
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
