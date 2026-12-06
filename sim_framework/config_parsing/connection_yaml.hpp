#ifndef CONNECTION_YAML_HPP
#define CONNECTION_YAML_HPP

// Parses one app's config file. The file has exactly two top-level sections,
// both required so nothing is ever left to a default:
//
//   input_mapping:      # one line per subscribed input, [] for none
//     - { input_port_name: delta_angles, from_app_name: gyro_app, from_port_name: measured_delta_angles }
//     - { input_port_name: rate_dps, from_app_name: imu_app, from_port_name: rate_rps, scaling_factor: 57.3 }
//
//   `scaling_factor:` is optional and multiplies the input every time it is copied in.
//
//   app_config:         # model parameters for configure_model(), {} for none
//     angle_random_walk_1_sigma: 3.14e-7
//
// Every problem in the file is reported at once with line numbers.

#include <array>
#include <cstddef>
#include <optional>
#include <string>

#include <yaml-cpp/yaml.h>

#include "../utilities/yaml_parsing/yaml_parser_utilities.hpp"
#include "../messaging/port_data.hpp"

// One app's connections, in the order its config file lists them
struct AppConnections {
    std::array<IoConfigSpec, SimConfig::max_app_input_number> specs;
    std::size_t count = 0;
};

class ConnectionYamlParser {
public:
    ConnectionYamlParser(const std::string& owning_app_name, const std::string& path_to_config);

    // Returns this app's connections, or throws IoWiringError listing every
    // problem in the file
    AppConnections parse_input_mapping();

private:
    bool check_input_mapping_is_a_list(const YAML::Node& input_mapping);
    AppConnections read_connections(const YAML::Node& input_mapping);
    bool parse_entry(const YAML::Node& entry, std::size_t entry_number, IoConfigSpec& spec_out);
    bool extract_scaling(const YAML::Node& entry, std::size_t line, std::optional<double>& scaling_out);
    void check_app_config(const YAML::Node& app_config);

    YamlParserUtilities yaml_utilities;

    const std::array<std::string, 2> section_keys = {"input_mapping", "app_config"};
    const std::array<std::string, 4> entry_keys   = {"input_port_name", "from_app_name", "from_port_name",
                                                     "scaling_factor"};
};

#endif
