#ifndef APP_CONFIG_READER_HPP
#define APP_CONFIG_READER_HPP

// Reads one app's `app_config:` section into the members its configure_model()
// names. A number, vector or matrix value is either a constant or a dispersion
// that is drawn again every Monte Carlo run:
//
//   max_rate_rps: 0.0524
//   turn_on_bias_rps: { dispersion: gaussian, mean: 0.0, std: 0.00175, limit_sigma: 3.0 }
//   misalignment_rad: { dispersion: gaussian, mean: 0.0, std: 0.001 }   (no limit_sigma: not cut off)
//
// A number can also name one of the sim's constants in SimConfigValues:
//
//   dt_sec: sim.app_dt_sec
//
// The member's type sets the shape and element type. Each dispersion field is one
// number for every element or a list matching that shape. Every problem in the
// section is reported at once with its line.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

#include <yaml-cpp/yaml.h>

#include "../utilities/yaml_parsing/yaml_parser_utilities.hpp"
#include "../dispersions/random_stream.hpp"
#include "../messaging/port_type_name.hpp"
#include "../../math/math.hpp"
#include "../sim_config.hpp"

// The shape of a member, for reading its numbers and naming it in errors
struct ValueShape {
    std::size_t rows      = 1;
    std::size_t columns   = 1;
    bool integer_elements = false;
    std::string type_name;
};

using ElementValues = std::array<double, SimConfig::max_config_value_elements>;

struct SimConfigValues {
    double   app_rate_hz = 0.0;
    double   app_dt_sec  = 0.0;
    uint64_t run_number  = 0;
};

enum class FieldRule {
    NotNegative,
    Positive,
    AtLeastOne
};

class AppConfigReader {
public:
    // `dispersion_stream` is nullptr during the check before the threads start.
    // A dispersed value is then its placeholder: the mean, midpoint, median, ...
    AppConfigReader(const std::string& app_name, const std::string& path_to_config, RandomStream* stream,
                    const SimConfigValues& sim_config_values);

    void read(const std::string& key, bool& value);
    void read(const std::string& key, std::string& value);
    void read(const std::string& key, int& value);
    void read(const std::string& key, double& value);
    void read(const std::string& key, quat<double>& value);

    template<typename T, std::size_t N>
    void read(const std::string& key, vector<T, N>& value);

    template<typename T, std::size_t R, std::size_t C>
    void read(const std::string& key, matrix<T, R, C>& value);

    // Reads the value when the file has the key, otherwise uses `default_value`
    template<typename T>
    void read_optional(const std::string& key, T& value, const std::type_identity_t<T>& default_value);

    // Records an error for every key in `app_config:` that no read() asked for
    void check_unread_keys();
    void throw_if_errors() const;

    bool checking_before_runs() const { return dispersion_stream == nullptr; }
    const std::string& app_name() const { return yaml_utilities.owner(); }

private:
    bool read_numbers(const std::string& key, const ValueShape& shape, ElementValues& values_out);
    bool read_sim_value(const std::string& reference, std::size_t line, const std::string& key, const ValueShape& shape,
                        ElementValues& values_out);
    bool read_number_list(const YAML::Node& node, std::size_t line, const std::string& label, const ValueShape& shape,
                          bool one_number_for_all, bool whole_numbers, ElementValues& values_out);
    bool read_number(const YAML::Node& node, std::size_t line, const std::string& label, bool whole_number,
                     double& value_out);

    bool read_dispersion(const YAML::Node& spec, std::size_t line, const std::string& key, const ValueShape& shape,
                         ElementValues& values_out);
    bool read_gaussian(const YAML::Node& spec, std::size_t line, const std::string& key, const ValueShape& shape,
                       ElementValues& values_out);
    bool read_uniform(const YAML::Node& spec, std::size_t line, const std::string& key, const ValueShape& shape,
                      ElementValues& values_out);
    bool read_uniform_percent(const YAML::Node& spec, std::size_t line, const std::string& key,
                              const ValueShape& shape, ElementValues& values_out);
    bool read_chi_squared(const YAML::Node& spec, std::size_t line, const std::string& key, const ValueShape& shape,
                          ElementValues& values_out);
    bool read_log_normal(const YAML::Node& spec, std::size_t line, const std::string& key, const ValueShape& shape,
                         ElementValues& values_out);
    bool read_poisson(const YAML::Node& spec, std::size_t line, const std::string& key, const ValueShape& shape,
                      ElementValues& values_out);
    void read_random_quat(const YAML::Node& spec, std::size_t line, const std::string& key, quat<double>& value);

    bool read_dispersion_field(const YAML::Node& spec, std::size_t line, const std::string& key, const char* field,
                               const ValueShape& shape, bool whole_numbers, ElementValues& values_out);
    bool check_field(const ElementValues& values, const ValueShape& shape, std::size_t line, const std::string& key,
                     const char* field, FieldRule rule);
    bool check_floating_member(std::size_t line, const std::string& key, const char* dispersion, const ValueShape& shape);
    bool check_integer_member(std::size_t line, const std::string& key, const char* dispersion, const ValueShape& shape);

    void record_read_key(const std::string& key);
    std::size_t line_of_key(const std::string& key) const;
    std::string list_read_keys() const;

    static std::size_t element_count(const ValueShape& shape);
    static std::string describe_shape(const ValueShape& shape, bool one_number_for_all);

    YamlParserUtilities yaml_utilities;
    YAML::Node app_config;
    RandomStream* dispersion_stream = nullptr;
    SimConfigValues sim_values;

    std::array<std::string, SimConfig::max_app_config_key_number> read_keys;
    std::size_t read_key_count = 0;
};

#include "app_config_reader.tpp"

#endif
